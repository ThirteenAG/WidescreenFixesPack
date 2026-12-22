module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <dolphin/plugin.h>
#include "module/ModuleData.h"
#include "module/ModuleCode.h"

export module Game;

// Resident Evil Code: Veronica X for GameCube in Dolphin, both discs. The places to change are found here by pattern;
// the module in the game's memory (module/Module.cpp, compiled for the console's processor; see dolphin/plugin.h) hooks
// the game there. It reads the settings when it is called, so they apply at once.
// - MAIN.SkipIntro: past the licence notice, the violence warning, the logos and the title movie, to the title screen.
// - MAIN.DoorSkip: all doors are treated like the game's doors without an animation.
// - MAIN.UnthrottleEmuDuringDoorSkip: while the module reports that the game loads the next room, Dolphin runs
//   without its speed limit.
// - The player's health for the LIGHTSYNC module.

export namespace Game
{
    // Addresses in the running game of the pointers to its main structure and to the player, 0 until they are found
    std::atomic<uint32_t> statePointer;
    std::atomic<uint32_t> playerPointer;

    bool Detect()
    {
        return Dolphin::GameID() == "GCDE08";
    }
}

namespace
{
    using namespace DolphinGame;

    class GamePlugin : public DolphinPlugin<ModuleData>
    {
        // The program is loaded at the start of the memory and stays there
        static hook::pattern Find(std::string_view bytes)
        {
            return hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryStart + 0x500000, bytes);
        }

        // The base register of the game's variables: lis r13 / ori r13 at the start of the program
        static uint32_t VariablesBase()
        {
            auto base = Find("3D A0 ? ? 61 AD ? ? 4E 80 00 20");
            if (base.empty())
                return 0;
            const auto p = base.get_first<uint32_t>(0);
            return Word(p) << 16 | (Word(p + 1) & 0xFFFF);
        }

        // The variable a load relative to the base register reads
        static uint32_t Variable(uint32_t base, const uint32_t* load)
        {
            return base + int16_t(Word(load));
        }

        bool Detect() override
        {
            return Game::Detect();
        }

        void Forget() override
        {
            Game::statePointer = 0;
            Game::playerPointer = 0;
        }

        // While it shows the start-up screens the game divides its fourth heap in two and clears it, and the module is
        // loaded again. After that all five heaps are in use.
        static bool HeapsReady()
        {
            const auto heaps = Dolphin::Heaps();
            return heaps.size() == 5 && std::all_of(heaps.begin(), heaps.end(), [](const auto& heap) { return heap.size != 0; });
        }

        bool IntroHooked() override
        {
            return Dolphin::IsHooked(Data().openingMovieCall);
        }

        void FindIntro() override
        {
            const auto base = VariablesBase();
            // The game waits here until the start-up screens are over. The called function reads their state:
            // lwz r3, screens(r13), the fifth instruction.
            auto wait = Find("94 21 FF F0 7C 08 02 A6 90 01 00 14 ? ? ? ? 2C 03 00 01 41 82 FF F8");
            // The task of the logo and the title movie: the call after a check whether a demo follows
            auto opening = Find("80 0D ? ? 2C 00 00 00 40 82 00 24 ? ? ? ? 2C 03 00 00 41 82 00 5C 3C 60 00 30 38 03 00 08");
            if (!base || wait.empty() || opening.empty())
                return;
            const auto isShowing = CallTarget(wait.get_first<uint32_t>(12));
            const auto call = opening.get_first<uint32_t>(12);
            const auto function = CallTarget(call);
            if (!isShowing || !function)
                return;

            // lis r3 / addi r31, r3: the menu state, the sixth and seventh instruction of the movie's function
            const auto menu = Dolphin::Pointer<uint32_t>(function) + 5;
            if (Word(menu) >> 16 != 0x3C60 || Word(menu + 1) >> 16 != 0x3BE3)
                return;
            Data().menu = (Word(menu) << 16) + int16_t(Word(menu + 1));
            Data().startupScreens = Variable(base, Dolphin::Pointer<uint32_t>(isShowing) + 4);
            if (!HeapsReady())
                return;
            Data().openingMovieCall = Address(call);
            SetHooks();
        }

        void UpdateRooms(bool moduleLoaded, bool retry) override
        {
            const bool needsDoor = doorSkip && moduleLoaded && !Dolphin::IsHooked(Data().doorTask);
            if (retry && (!Game::statePointer || needsDoor) && HeapsReady())
                FindGame(needsDoor);
            if (moduleLoaded)
                Data().game = Game::statePointer;
        }

        void FindGame(bool needsDoor)
        {
            const auto base = VariablesBase();
            // The door task, from its sixth instruction: lwz r31, state(r13) / addis r30, r31, 3 /
            // lbz r0, doorStep(r30) / cmplwi r0, 11
            auto door = Find("83 ED ? ? 3F DF 00 03 88 1E A5 F0 28 00 00 0B");
            // The player's posture depends on the health: lwz r3, player(r13) / lwz r0, 0x40C(r3) / cmpwi r0, 120 /
            // blt / stb r5, 0x94(r30)
            auto player = Find("80 6D ? ? 80 03 04 0C 2C 00 00 78 41 80 00 10 98 BE 00 94");
            if (!base || door.empty() || player.empty())
                return;
            Game::playerPointer = Variable(base, player.get_first<uint32_t>(0));
            Game::statePointer = Variable(base, door.get_first<uint32_t>(0));
            if (!needsDoor)
                return;
            Data().game = Game::statePointer;
            Data().doorTask = Address(door.get_first<uint32_t>(-0x14));
            SetHooks();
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
