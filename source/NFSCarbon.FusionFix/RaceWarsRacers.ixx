module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module RaceWarsRacers;

class RaceWarsRacers
{
public:
    RaceWarsRacers()
    {
        WFP::onInitEvent() += []()
        {
            if (FixSettings().Int("MAIN.RaceWarsRacers") != 20)
                return;

            auto online = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? 84 C0 75 28 A1 ? ? ? ? 85 C0 74 0E");
            static auto game = *online.get_first<void*>(1);
            static auto isOnline = (bool(__thiscall*)(void*))injector::GetBranchDestination(online.get_first(5)).get();
            static auto isRaceWars = (bool(__thiscall*)(void*))injector::GetBranchDestination(hook::pattern("E8 ? ? ? ? 8B 4E 18 F6 D8 1B C0 25 00 00 10 00").get_first()).get();
            static auto eventHash = (uint32_t(__thiscall*)(void*))injector::GetBranchDestination(hook::pattern("A1 ? ? ? ? 85 C0 74 2E 83 B8 18 6A 00 00 03 75 25 8B 88 1C 6A 00 00 85 C9 74 1B E8").get_first(28)).get();

            static auto count = (int(__thiscall*)(void*))injector::GetBranchDestination(hook::pattern("8B CF 2B F0 E8 ? ? ? ? 3B C6 7D 08 8B E8 89 6C 24 10").get_first(4)).get();
            auto spawn = hook::pattern("56 8B CB E8 ? ? ? ? 50 8B CF E8 ? ? ? ? 46 3B F5 72 EB");
            static auto opponent = (void* (__thiscall*)(void*, int))injector::GetBranchDestination(spawn.get_first(3)).get();
            static auto addRacer = (void(__thiscall*)(void*, void*))injector::GetBranchDestination(spawn.get_first(11)).get();

            // Fill the grid after crew selection, before the game creates vehicles.
            auto stage = hook::pattern("8B 15 ? ? ? ? 8B 44 24 24 8B C8 C6 82 94 BC 00 00 01");
            static auto raceStatus = *stage.get_first<uint8_t**>(2);
            static auto fillGrid = safetyhook::create_mid(stage.get_first(), [](SafetyHookContext&)
            {
                auto status = *raceStatus;
                if (!status || isOnline(game))
                    return;

                auto race = *reinterpret_cast<void**>(status + 0x6A1C);
                auto racers = *reinterpret_cast<int*>(status + 0x6A08);
                constexpr uint32_t gold{ 0xD61BEE44 }; // cs.12.3 lacks the Race Wars flag.
                if (!race || racers < 1 || racers >= 20 || count(race) != 11 || (!isRaceWars(race) && eventHash(race) != gold))
                    return;

                // Reuse the event's opponent definitions without changing the vault.
                for (int i = racers; i < 20; ++i)
                    addRacer(status, opponent(race, (i - 1) % 11));
            });
        };
    }
} RaceWarsRacers;
