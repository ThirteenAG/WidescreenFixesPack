module;

#include <stdafx.h>

export module RaceWars;

class RaceWars
{
public:
    RaceWars()
    {
        WFP::onInitEvent() += []()
        {
            auto event = hook::pattern("A1 ? ? ? ? 85 C0 74 2E 83 B8 18 6A 00 00 03 75 25 8B 88 1C 6A 00 00 85 C9 74 1B E8");
            static auto raceStatus = *event.get_first<uint8_t**>(1);
            static auto getEventHash = (uint32_t(__thiscall*)(void*))injector::GetBranchDestination(event.get_first(28)).get();

            // Gold shares the Muscle Race Wars grid but requests a generic intro.
            static auto chooseIntro = safetyhook::create_mid(hook::pattern("8B 8E 8C 00 00 00 8B 7C 24 58 51 57 8B E8 E8").get_first(), [](SafetyHookContext& regs)
            {
                if (regs.eax != 1 || !*raceStatus)
                    return;

                auto race = *reinterpret_cast<void**>(*raceStatus + 0x6A1C);
                constexpr uint32_t goldRaceWars{ 0xD61BEE44 }; // cs.12.3
                if (race && getEventHash(race) == goldRaceWars)
                {
                    auto name = *reinterpret_cast<char**>(regs.esp + 0x58);
                    if (strcmp(name, "(Automatic)") == 0)
                        memcpy(name, "Intro19B", sizeof("Intro19B"));
                }
            });
        };
    }
} RaceWars;
