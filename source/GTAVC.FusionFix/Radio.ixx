module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Radio;

import Main;

// The mouse wheel turns the radio both ways: with the next station on one wheel direction, the other direction
// tunes back to the previous station.
namespace Radio
{
    constexpr int ChangeRadioStationAction = 18;
    constexpr int MouseWheelUp = 4;
    constexpr int MouseWheelDown = 5;
    constexpr int Stations = 11;            // nine stations, the MP3 player and off
    constexpr uint8_t MP3Player = 9;
    constexpr uint8_t RadioOff = 10;

    struct CMouseControllerState
    {
        bool LMB, RMB, MMB, WHEELUP, WHEELDN, MXB1, MXB2;
    };

    CMouseControllerState* NewMouseState = nullptr;
    CMouseControllerState* OldMouseState = nullptr;
    void* ControlsManager = nullptr;
    int (__fastcall* GetMouseButtonAssociatedWithAction)(void* manager, void* edx, int action) = nullptr;
    bool (__fastcall* ChangeStationJustDown)(void* pad, void* edx) = nullptr;
    bool (__fastcall* IsMP3RadioChannelAvailable)(void* audio, void* edx) = nullptr;
    void* DMAudio = nullptr;
    int32_t* NumRetunePresses = nullptr;
    bool Previous = false;

    bool PreviousStationJustDown()
    {
        switch (GetMouseButtonAssociatedWithAction(ControlsManager, nullptr, ChangeRadioStationAction))
        {
        case MouseWheelUp:
            return NewMouseState->WHEELDN && !OldMouseState->WHEELDN;
        case MouseWheelDown:
            return NewMouseState->WHEELUP && !OldMouseState->WHEELUP;
        default:
            return false;
        }
    }

    bool __fastcall ChangeStation(void* pad, void* edx)
    {
        Previous = false;
        if (ChangeStationJustDown(pad, edx))
            return true;

        // CPad::m_bDisablePlayerControls, as the pad's own check reads it
        Previous = !*reinterpret_cast<uint16_t*>(uintptr_t(pad) + 0xF0) && PreviousStationJustDown();
        return Previous;
    }
}

// Lock Radio Station: every vehicle with a radio of its own choice plays the station the player listened to last.
// Police and taxi radios, the vehicles with a fixed station and stations set by missions stay as the game has them.
namespace LockStation
{
    constexpr ptrdiff_t VehicleModel = 0x5C;
    constexpr ptrdiff_t VehicleStation = 0x23C;

    bool Enabled = false;
    int32_t Remembered = -1;
    uintptr_t Tuned = 0;    // the player's vehicle whose radio was last set up

    // V-Rock in the Hunter, Angel and Freeway; no radio in the RC toys, Caddy, Top Fun and Baggage
    bool HasFixedStation(uintptr_t vehicle)
    {
        switch (*reinterpret_cast<int16_t*>(vehicle + VehicleModel))
        {
        case 155: case 166: case 193:
        case 171: case 187: case 189: case 194: case 195: case 215: case 231:
            return true;
        default:
            return false;
        }
    }

    injector::hook_back<uint32_t(__fastcall*)(void*, void*)> hbGetNextCarTuning;
    uint32_t __fastcall GetNextCarTuning(void* music, void* edx)
    {
        // The player tuned the radio
        const auto station = hbGetNextCarTuning.fun(music, edx);
        if (Enabled && station <= Radio::RadioOff)
            Remembered = station;
        return station;
    }
}

class RadioInit
{
public:
    RadioInit()
    {
        WFP::onInitEvent() += []()
        {
            using namespace Radio;

            auto pattern = hook::pattern("80 3D ? ? ? ? 00 74 12 31 C0 80 3D ? ? ? ? 00 75 01 40");
            NewMouseState = *pattern.get_first<CMouseControllerState*>(2);
            OldMouseState = *pattern.get_first<CMouseControllerState*>(13);

            pattern = hook::pattern("E8 ? ? ? ? B9 ? ? ? ? 89 C6 6A 08 E8");
            ControlsManager = *pattern.get_first<void*>(6);
            GetMouseButtonAssociatedWithAction = reinterpret_cast<decltype(GetMouseButtonAssociatedWithAction)>(injector::GetBranchDestination(pattern.get_first()).as_int());

            // cMusicManager::GetNextCarTuning
            pattern = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00 0F B6 83 3C 02 00 00");
            DMAudio = *pattern.get_first<void*>(1);
            IsMP3RadioChannelAvailable = reinterpret_cast<decltype(IsMP3RadioChannelAvailable)>(injector::GetBranchDestination(pattern.get_first(5)).as_int());

            // cMusicManager::ServiceGameMode
            pattern = hook::pattern("89 C1 E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 85 F6 0F 84");
            ChangeStationJustDown = reinterpret_cast<decltype(ChangeStationJustDown)>(injector::GetBranchDestination(pattern.get_first(2)).as_int());
            injector::MakeCALL(pattern.get_first(2), ChangeStation, true);

            // A press counts one station on; a previous station press counts the whole round less one. Without
            // the MP3 player the station name display steps over its slot forwards, so step over it backwards here
            pattern = hook::pattern("FF 05 ? ? ? ? C7 05 ? ? ? ? 14 00 00 00 C6 05");
            NumRetunePresses = *pattern.get_first<int32_t*>(2);
            static auto RetuneHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (!Previous)
                    return;

                // The player's vehicle, with its station at +0x23C
                uint8_t station = *reinterpret_cast<uint8_t*>(regs.esi + 0x23C);
                if (station > RadioOff)
                    station = RadioOff;

                int presses = Stations - 1;
                if ((station + *NumRetunePresses + presses) % Stations == MP3Player && !IsMP3RadioChannelAvailable(DMAudio, nullptr))
                    --presses;

                *NumRetunePresses = (*NumRetunePresses + presses - 1) % Stations;
            });

            using namespace LockStation;

            Enabled = FixSettings().Bool("MAIN.LockRadioStation");
            OnSettingChange("MAIN.LockRadioStation", []() { Enabled = FixSettings().Bool("MAIN.LockRadioStation"); });

            // cMusicManager::ServiceGameMode, the radio starting in the player's vehicle (on getting in, after a pause):
            // the station chosen for the vehicle (ebx) in eax
            pattern = hook::pattern("89 85 84 39 00 00 E9 ? ? ? ? C7 85 84 39 00 00 08 00 00 00");
            static auto StartStationHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (!Enabled || !regs.ebx || regs.ebx == Tuned)
                    return;

                Tuned = regs.ebx;
                if (regs.eax > RadioOff || HasFixedStation(regs.ebx))
                    return;

                if (Remembered < 0)
                {
                    Remembered = regs.eax;
                    return;
                }

                if (Remembered == MP3Player && !IsMP3RadioChannelAvailable(DMAudio, nullptr))
                    return;

                *reinterpret_cast<uint8_t*>(regs.ebx + VehicleStation) = static_cast<uint8_t>(Remembered);
                regs.eax = Remembered;
            });

            // A mission sets the station of the player's vehicle (esi): it keeps it until the player gets out
            pattern = hook::pattern("8A 85 79 39 00 00 88 86 3C 02 00 00").count(2);
            static std::vector<SafetyHookMid> ScriptStationHooks;
            pattern.for_each_result([](hook::pattern_match match)
            {
                ScriptStationHooks.push_back(safetyhook::create_mid(match.get<void>(), [](SafetyHookContext& regs)
                {
                    Tuned = regs.esi;
                }));
            });

            pattern = hook::pattern("89 E9 E8 ? ? ? ? 89 85 84 39 00 00 8B 85 84 39 00 00");
            hbGetNextCarTuning.fun = injector::MakeCALL(pattern.get_first(2), LockStation::GetNextCarTuning, true).get();

            WFP::onGameProcessEvent() += []()
            {
                if (Enabled && Tuned && !FindPlayerVehicle())
                    Tuned = 0;
            };
        };
    }
} RadioInit;
