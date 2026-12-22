module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <dolphin/plugin.h>
#include "module/ModuleData.h"
#include "module/ModuleCode.h"

export module Game;

// Resident Evil 2 for GameCube in Dolphin. The places to change are found here by pattern; the
// module in the game's memory (module/Module.cpp, compiled for the console's processor; see dolphin/plugin.h) hooks the
// game there. It reads the settings when it is called, so they apply at once.
// - MAIN.SkipIntro: the game goes past the violence warning and the title movie to the title screen.
// - MAIN.DoorSkip: the door animations end at once.
// - MAIN.UnthrottleEmuDuringDoorSkip: while the module reports that the game loads the next room, Dolphin runs
//   without its speed limit.
// - The player's health for the LIGHTSYNC module.

export namespace Game
{
    // Big-endian; the poison state follows at +0xC2
    int16_t* sPlayerHealth = nullptr;

    // The Japanese game has no health lighting
    bool Detect(bool lightSync = false)
    {
        auto id = Dolphin::GameID();
        return id == "GHAE08" || id == "GHAP08" || (!lightSync && id == "GHAJ08");
    }
}

namespace
{
    using namespace DolphinGame;

    uint32_t convert(uint32_t n)
    {
        auto ptr = (unsigned char*)&n;
        return (ptr[1] << 24) | (ptr[0] << 16) | 0 | 0;
    };

    class GamePlugin : public DolphinPlugin<ModuleData>
    {
        uint32_t* doorPhase = nullptr;
        uint32_t* memcheck = nullptr;
        uint32_t bytes = 0;

        void SkipDoors()
        {
            // cmplwi r0, 0: whether the door has an animation
            auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "28 ? 00 00 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 54 00 03 9c 28 00 00 00 ? ? ? ? 38 00 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 48 00 ? ? 48 00");
            if (pattern.empty())
                return;
            Data().doorAnimationCheck = Address(pattern.get(0).get<void>(0));
            SetHooks();
        }

        void FindGame(bool needsDoor)
        {
            using namespace powerpc;

            // The door phase flag
            auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "38 ? 00 01 3c 60 ? ? 38 ? ? ? 90 ? ? ? 3c ? ? ? 38 63 ? ? 80 63 00 00 88 ? 00 09 28 ? 00 0b ? ? ? ? 3c 60 ? ? 38 ? ? ? 54 ? ? ? 7c ? ? ? 7c");
            if (pattern.size() >= 1)
            {
                memcheck = pattern.get(0).get<uint32_t>(4);
                bytes = injector::ReadMemory<uint32_t>(memcheck, true);
                uint16_t a = swap16(*pattern.get(0).get<uint16_t>(6));
                uint16_t b = swap16(*pattern.get(0).get<uint16_t>(10));
                uint16_t c = swap16(*pattern.get(0).get<uint16_t>(14));
                if (a != 0 && b != 0)
                    doorPhase = (uint32_t*)((convert(a) - int16_t(0 - b) + c) - Dolphin::ImageBase + Dolphin::GameMemoryStart);
            }

            if (lightSync)
            {
                auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "3c 60 ? ? 38 63 ? ? ? ? ? ? 2c 00 00 00 ? ? ? ? 38 00 ? ? 3c 60 ? ? 38 63 ? ? ? ? ? ? 3c 60 ? ? 38 63 ? ? ? ? ? ? 54 00 02 94");
                if (pattern.size() >= 1)
                {
                    uint16_t a = swap16(*pattern.get(0).get<uint16_t>(2));
                    uint16_t b = swap16(*pattern.get(0).get<uint16_t>(6));
                    uint16_t c = swap16(*pattern.get(0).get<uint16_t>(10));
                    if (a != 0 && b != 0)
                        Game::sPlayerHealth = (int16_t*)((convert(a) + b + c) - Dolphin::ImageBase + Dolphin::GameMemoryStart);
                }
            }

            if (needsDoor)
                SkipDoors();
        }

        // Every address in the list is hooked; the unused ones at the end are 0
        template <size_t Size>
        static bool AllHooked(const GameWord (&addresses)[Size])
        {
            return std::all_of(std::begin(addresses), std::end(addresses), [](const GameWord& address) { return !address || Dolphin::IsHooked(address); });
        }

        template <size_t Size>
        static void SetAddresses(GameWord (&addresses)[Size], const std::vector<uint32_t>& found)
        {
            for (size_t i = 0; i < Size; ++i)
                addresses[i] = i < found.size() ? found[i] : 0;
        }

        bool IntroHooked() override
        {
            auto& data = Data();
            return data.startupFadeCalls[0] && AllHooked(data.startupFadeCalls) && Dolphin::IsHooked(data.movieStateCall);
        }

        void FindIntro() override
        {
            using namespace powerpc;

            auto& data = Data();
            // This code is in the main program, at the start of the memory. The warning appears right after the game has
            // started, so only this part is searched, and each of the two is used as soon as it is there.
            const auto programEnd = Dolphin::GameMemoryStart + 0x200000;
            // The violence warning and the licence notice are shown for 120 frames each
            auto warning = hook::pattern(Dolphin::GameMemoryStart, programEnd, "38 00 00 78 3c 60 ? ? 38 63 ? ? 90 03 00 2c");
            // The title movie stops when START is pressed
            auto movie = hook::pattern(Dolphin::GameMemoryStart, programEnd, "54 00 04 e6 28 00 00 00 41 82 00 08 3b e0 00 00 2c 1f 00 00 40 82");
            if (warning.empty())
            {
                data.startupScreens = 0;
            }
            else
            {
                // lis r3, hi / addi r3, r3, lo: the start-up screens' state
                // The warning and the notice share the code: two matches
                const uint16_t hi = swap16(*warning.get(0).get<uint16_t>(6));
                const uint16_t lo = swap16(*warning.get(0).get<uint16_t>(10));
                data.startupScreens = (uint32_t(hi) << 16) + int32_t(int16_t(lo));
                std::vector<uint32_t> fades;
                warning.for_each_result([&](hook::pattern_match match)
                {
                    // The fade in and the fade out of the screen: li r4, -0x400 or 0x400, the call five instructions later
                    auto w = match.get<uint32_t>(0);
                    for (int i = 1; i < 48; ++i)
                    {
                        if ((Word(w + i) == 0x3880FC00 || Word(w + i) == 0x38800400) && CallTarget(w + i + 5))
                            fades.push_back(Address(w + i + 5));
                    }
                });
                SetAddresses(data.startupFadeCalls, fades);
            }
            if (!movie.empty())
                data.movieStateCall = Address(movie.get_first<void>(-0x20));
            if (!warning.empty() || !movie.empty())
                SetHooks();
        }

        bool Detect() override
        {
            return Game::Detect();
        }

        void Forget() override
        {
            doorPhase = nullptr;
            memcheck = nullptr;
            bytes = 0;
            Game::sPlayerHealth = nullptr;
        }

        // The game loads its room code only when a game starts
        void UpdateRooms(bool moduleLoaded, bool retry) override
        {
            const bool found = doorPhase && Dolphin::MemoryAddrValid(doorPhase) && Dolphin::MemoryAddrValid(memcheck) && *memcheck == bytes;
            const bool needsDoor = doorSkip && moduleLoaded && !Dolphin::IsHooked(Data().doorAnimationCheck);
            if (!found || needsDoor)
            {
                if (!found)
                {
                    doorPhase = nullptr;
                    Game::sPlayerHealth = nullptr;
                }
                if (retry)
                    FindGame(needsDoor);
            }
            if (moduleLoaded)
            {
                Data().doorPhaseLoading = 1;
                Data().doorPhase = doorPhase ? Address(doorPhase) : 0;
            }
        }
    };
}

export namespace Game
{
    void Init()
    {
        static auto& plugin = *new GamePlugin;
        plugin.Start(FixSettings(), Module);
    }
}
