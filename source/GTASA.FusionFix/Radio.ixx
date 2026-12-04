module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Radio;

// Lock Radio Station: every vehicle with a civilian radio plays the station the player listened to last, instead of
// its own. Emergency radios, vehicles without a radio and stations set by missions stay as the game has them.
namespace Radio
{
    // tVehicleAudioSettings
    constexpr ptrdiff_t SettingsStation = 0x1A;
    constexpr ptrdiff_t SettingsRadioType = 0x1B;
    constexpr uint8_t CivilianRadio = 0;

    // eRadioID: the stations, the user tracks and off; zero is the emergency radio
    constexpr int8_t FirstStation = 1;
    constexpr int8_t RadioOff = 13;

    bool Enabled = false;
    int8_t Remembered = -1;
    bool Scripted = false;          // a mission tuned the radio in this vehicle
    int32_t* SavedStation = nullptr; // the radio auto-tune's last station

    SafetyHookInline shStopRadio = {};
    uint8_t __fastcall StopRadio(void* radio, void* edx, uint8_t* settings, uint8_t duringPause)
    {
        // With the vehicle's settings, stopping hands the playing station to the vehicle: the player leaves it. A radio
        // stopped already (no station) hands over "off", which the player never chose
        const bool playing = *reinterpret_cast<int8_t*>(uintptr_t(radio) + 0xE9) >= 0;
        const auto result = shStopRadio.thiscall<uint8_t>(radio, settings, duringPause);
        if (Enabled && playing && settings && !Scripted && settings[SettingsRadioType] == CivilianRadio)
        {
            const auto station = static_cast<int8_t>(settings[SettingsStation]);
            if (station >= FirstStation && station <= RadioOff)
                Remembered = station;
        }
        return result;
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

            Enabled = FixSettings().Bool("MAIN.LockRadioStation");
            OnSettingChange("MAIN.LockRadioStation", []() { Enabled = FixSettings().Bool("MAIN.LockRadioStation"); });

            // CAEVehicleAudioEntity::TurnOffRadioForVehicle: CAudioEngine::StopRadio, AERadioTrackManager and its StopRadio
            auto pattern = hook::pattern("81 C1 80 00 00 00 56 51 B9 ? ? ? ? E8");
            auto engineStopRadio = injector::GetBranchDestination(pattern.get_first(13)).as_int();
            auto radioTrackManager = *reinterpret_cast<uintptr_t*>(engineStopRadio + 1);
            SavedStation = reinterpret_cast<int32_t*>(radioTrackManager + 0x74);
            shStopRadio = safetyhook::create_inline(injector::GetBranchDestination(engineStopRadio + 5).as_int(), StopRadio);

            // CAEVehicleAudioEntity::TurnOnRadioForVehicle: the player gets in; the vehicle's settings at +0x80
            pattern = hook::pattern("8B 41 04 8B 90 60 04 00 00 89 15");
            static auto TurnOnHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Scripted = false;
                if (!Enabled || Remembered < FirstStation)
                    return;

                auto settings = reinterpret_cast<uint8_t*>(regs.ecx + 0x80);
                if (settings[SettingsRadioType] != CivilianRadio)
                    return;

                settings[SettingsStation] = static_cast<uint8_t>(Remembered);
                // Radio Auto-Tune would pick the station of the last vehicle instead; it is the same one now
                *SavedStation = Remembered;
            });

            // CAERadioTrackManager::CheckForStationRetune: a mission's retune request, then the player's own presses
            pattern = hook::pattern("0F BE 96 AD 00 00 00 8B 4E 6C 2B C2 89 4E 70");
            static auto ScriptRetuneHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Scripted = true;
            });

            pattern = hook::pattern("8B 46 6C 89 46 70 40 89 46 6C");
            static auto NextStationHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Scripted = false;
            });

            pattern = hook::pattern("8B 46 6C 89 46 70 48 89 46 6C");
            static auto PreviousStationHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Scripted = false;
            });

            // CAERadioTrackManager::RetuneRadio while paused: the station chosen in the Audio Setup menu
            pattern = hook::pattern("0F BE D0 89 51 78 A1");
            static auto MenuRetuneHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Scripted = false;
            });
        };
    }
} RadioInit;
