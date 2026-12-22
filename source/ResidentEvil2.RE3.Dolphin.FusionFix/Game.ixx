module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <dolphin/plugin.h>
#include "module/ModuleData.h"
#include "module/ModuleCode.h"

export module Game;

// Resident Evil 2 and 3 for GameCube in Dolphin. The places to change are found here by pattern; the
// module in the game's memory (module/Module.cpp, compiled for the console's processor; see dolphin/plugin.h) hooks the
// game there. It reads the settings when it is called, so they apply at once.
// - MAIN.SkipIntro: Resident Evil 2 goes past the violence warning and the title movie, Resident Evil 3 past the
//   warning, the Nintendo licence notice, the Capcom logo and the title movie, to the title screen.
// - MAIN.DoorSkip: the door animations end at once.
// - MAIN.UnthrottleEmuDuringDoorSkip: while the module reports that the game loads the next room, Dolphin runs
//   without its speed limit.
// - The player's health for the LIGHTSYNC module.

export enum GameVersion
{
    UNDEFINED,
    RE2,
    RE3,
};

export namespace Game
{
    // Big-endian; the poison state follows at +0xC2 (RE2) or in +0x6 (RE3)
    int16_t* sPlayerHealth = nullptr;

    // bLightSync: the Japanese RE2 has no health lighting
    GameVersion Detect(bool bLightSync = false)
    {
        auto id = Dolphin::GameID();
        if (id == "GHAE08" || id == "GHAP08" || (!bLightSync && id == "GHAJ08"))
            return RE2;
        if (id == "GLEE08" || id == "GLEJ08" || id == "GLEP08")
            return RE3;
        return UNDEFINED;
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

        static bool DoorHooked(GameVersion gameVersion)
        {
            return Dolphin::IsHooked(gameVersion == RE3 ? Data().doorTask : Data().doorAnimationCheck);
        }

        void SkipDoors(GameVersion gameVersion)
        {
            if (gameVersion == RE3)
            {
                auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "94 21 ff f0 7c 08 02 a6 ? ? ? ? ? ? ? ? 38 60 00 01 ? ? ? ? 3c 60 ? ? 38 63 ? ? 80 ? ? ? 54 ? ? ? 28 ? 00 00");
                if (pattern.empty())
                    return;
                Data().doorTask = Address(pattern.get(0).get<void>(0));
                SetHooks();
            }
            else if (gameVersion == RE2)
            {
                // cmplwi r0, 0: whether the door has an animation
                auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "28 ? 00 00 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 54 00 03 9c 28 00 00 00 ? ? ? ? 38 00 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 48 00 ? ? 48 00");
                if (pattern.empty())
                    return;
                Data().doorAnimationCheck = Address(pattern.get(0).get<void>(0));
                SetHooks();
            }
        }

        void FindGame(GameVersion gameVersion, bool needsDoor)
        {
            using namespace powerpc;

            // The door phase flag
            auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "38 ? 00 01 3c 60 ? ? 38 ? ? ? 90 ? ? ? 3c ? ? ? 38 63 ? ? 80 63 00 00 88 ? 00 09 28 ? 00 0b ? ? ? ? 3c 60 ? ? 38 ? ? ? 54 ? ? ? 7c ? ? ? 7c");
            if (gameVersion == RE3)
                pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "38 00 00 01 3c 60 ? ? 38 63 ? ? 98 03 00 00 3c 60 ? ? 38 63 ? ? 93 83 21 58 3c 60");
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
                if (gameVersion == RE3)
                {
                    auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "7c 7e 1b 78 7c 9d 23 78 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 2c 03 00 00 ? ? ? ? 2c 1e 00 0a ? ? ? ? 2c 1e 00 64 ? ? ? ? 3b de 00 0a");
                    if (pattern.size() >= 1)
                    {
                        uint16_t a = swap16(*pattern.get(0).get<uint16_t>(10));
                        uint16_t b = swap16(*pattern.get(0).get<uint16_t>(14));
                        uint16_t c = swap16(*pattern.get(0).get<uint16_t>(18));
                        uint16_t d = swap16(*pattern.get(0).get<uint16_t>(54));
                        if (a != 0 && b != 0)
                            Game::sPlayerHealth = (int16_t*)((convert(a) + b + c + d) - Dolphin::ImageBase + Dolphin::GameMemoryStart);
                    }
                }
                else if (gameVersion == RE2)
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
            }

            if (needsDoor)
                SkipDoors(gameVersion);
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
            if (Game::Detect() == RE2)
                return data.startupFadeCalls[0] && AllHooked(data.startupFadeCalls) && Dolphin::IsHooked(data.movieStateCall);
            return data.fadeCalls[0] && AllHooked(data.fadeCalls) && AllHooked(data.noticeFrames) && AllHooked(data.logoFrames) &&
                Dolphin::IsHooked(data.waitCall) && Dolphin::IsHooked(data.titleMovieCall);
        }

        void FindIntro() override
        {
            using namespace powerpc;

            auto& data = Data();
            if (Game::Detect() == RE2)
            {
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
                return;
            }

            data.startupScreens = 0;
            // RE3. The title's first state waits for the warning screen, then fades the Capcom logo in, shows it for 120
            // frames and fades it out at the first start, then plays the title movie
            auto title = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "38 00 00 02 3c 60 ? ? 38 63 ? ? 98 03 ? ? 38 60 00 01 ? ? ? ? 3b e0 00 00");
            // The warning screen waits for the title in steps of 60 frames, then fades out, shows the licence notice for
            // 120 frames and fades to black
            auto wait = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "38 60 00 3c ? ? ? ? 3c 60 ? ? 38 63 ? ? 88 03 ? ? 28 00 00 02 40 82 ff e8");
            if (title.empty() || wait.empty())
                return;

            // The last argument of the fades (li r9) and the frames the notice and the logo stay (li r30 or r31)
            std::vector<uint32_t> fades, notices, logos;
            auto screen = [&](uint32_t* p)
            {
                if ((Word(p) == 0x3920001E || Word(p) == 0x39200032) && CallTarget(p + 1))
                    fades.push_back(Address(p + 1));
                else if (Word(p) == 0x3BC00078)
                    notices.push_back(Address(p));
                else if (Word(p) == 0x3BE00078)
                    logos.push_back(Address(p));
            };
            auto t = title.get_first<uint32_t>(0);
            for (int i = 7; i < 200; ++i)
            {
                screen(t + i);
                // START pressed: no title movie, otherwise the task that plays it is started
                if (Word(t + i) == 0x54000630 && Word(t + i + 1) == 0x28000000 && Word(t + i + 2) == 0x40820030)
                {
                    data.titleMovieCall = Address(t + i + 4);
                    break;
                }
            }
            auto w = wait.get_first<uint32_t>(0);
            data.waitCall = Address(w + 1);
            for (int i = -14; i < 46 + 64; ++i)
            {
                const bool fadeToBlack = i > 45 && Word(w + i) == 0x3920001E;
                screen(w + i);
                if (fadeToBlack)
                    break;
            }
            SetAddresses(data.fadeCalls, fades);
            SetAddresses(data.noticeFrames, notices);
            SetAddresses(data.logoFrames, logos);
            SetHooks();
        }

        bool Detect() override
        {
            return Game::Detect() != UNDEFINED;
        }

        void Forget() override
        {
            doorPhase = nullptr;
            memcheck = nullptr;
            bytes = 0;
            Game::sPlayerHealth = nullptr;
        }

        // Resident Evil 2 loads its room code only when a game starts
        void UpdateRooms(bool moduleLoaded, bool retry) override
        {
            const auto gameVersion = Game::Detect();
            const bool found = doorPhase && Dolphin::MemoryAddrValid(doorPhase) && Dolphin::MemoryAddrValid(memcheck) && *memcheck == bytes;
            const bool needsDoor = doorSkip && moduleLoaded && !DoorHooked(gameVersion);
            if (!found || needsDoor)
            {
                if (!found)
                {
                    doorPhase = nullptr;
                    Game::sPlayerHealth = nullptr;
                }
                if (retry)
                    FindGame(gameVersion, needsDoor);
            }
            if (moduleLoaded)
            {
                // The door phase is a byte in RE3 and a word in RE2
                Data().doorPhaseLoading = gameVersion == RE3 ? 0x01000000 : 1;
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
