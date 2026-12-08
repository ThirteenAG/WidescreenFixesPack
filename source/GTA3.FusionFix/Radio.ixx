module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Radio;

import Main;

// The mouse wheel turns the radio both ways: with the next station on one wheel direction, the other direction
// tunes back to the previous station.
namespace Radio
{
    constexpr int ChangeRadioStationAction = 16;
    constexpr int MouseWheelUp = 4;
    constexpr int MouseWheelDown = 5;

    struct CMouseControllerState
    {
        bool LMB, RMB, MMB, WHEELUP, WHEELDN, MXB1, MXB2;
    };

    CMouseControllerState* NewMouseState = nullptr;
    CMouseControllerState* OldMouseState = nullptr;
    void* ControlsManager = nullptr;
    int (__fastcall* GetMouseButtonAssociatedWithAction)(void* manager, void* edx, int action) = nullptr;
    bool (__fastcall* ChangeStationJustDown)(void* pad, void* edx) = nullptr;
    bool (__fastcall* IsMP3RadioChannelAvailable)(void* sampleManager, void* edx) = nullptr;
    void* SampleManager = nullptr;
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
        Previous = !*reinterpret_cast<uint8_t*>(uintptr_t(pad) + 0xDF) && PreviousStationJustDown();
        return Previous;
    }
}

// Lock Radio Station: every vehicle with a radio plays the station the player listened to last. Police radios and
// stations set by missions stay as the game has them.
namespace LockStation
{
    constexpr ptrdiff_t VehicleStation = 0x229;
    constexpr uint8_t MP3Player = 9;
    constexpr uint8_t PoliceRadio = 10;
    constexpr uint8_t RadioOff = 11;

    bool Enabled = false;
    int32_t Remembered = -1;
    uintptr_t Tuned = 0;    // the player's vehicle whose radio was last set up

    bool IsStation(uint8_t station)
    {
        return station < PoliceRadio || station == RadioOff;
    }

    injector::hook_back<uint8_t(__fastcall*)(void*, void*)> hbGetCarTuning;
    uint8_t __fastcall GetCarTuning(void* music, void* edx)
    {
        // The radio starts in the player's vehicle: on getting in, and again after a pause
        auto station = hbGetCarTuning.fun(music, edx);
        const auto vehicle = reinterpret_cast<uintptr_t>(FindPlayerVehicle());
        if (!Enabled || !vehicle || vehicle == Tuned)
            return station;

        Tuned = vehicle;
        if (!IsStation(station))
            return station;

        if (Remembered < 0)
        {
            Remembered = station;
            return station;
        }

        // The MP3 check comes from the retune code, which is left alone when another mod (GInput) patched it
        if (Remembered == MP3Player && (!Radio::IsMP3RadioChannelAvailable || !Radio::IsMP3RadioChannelAvailable(Radio::SampleManager, nullptr)))
            return station;

        station = static_cast<uint8_t>(Remembered);
        *reinterpret_cast<uint8_t*>(vehicle + VehicleStation) = station;
        return station;
    }

    injector::hook_back<uint8_t(__fastcall*)(void*, void*)> hbGetNextCarTuning;
    uint8_t __fastcall GetNextCarTuning(void* music, void* edx)
    {
        // The player tuned the radio
        const auto station = hbGetNextCarTuning.fun(music, edx);
        if (Enabled && IsStation(station))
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

            // A press counts one station on; a previous station press counts the whole round less one.
            // GInput patches this code for its own radio controls; then the previous station press is left to it.
            auto retune = hook::pattern("C7 05 ? ? ? ? 1E 00 00 00 FF 05 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8");
            if (!retune.empty())
            {
                // cMusicManager::ServiceGameMode
                pattern = hook::pattern("89 C1 E8 ? ? ? ? 84 C0 74 72 80 3D ? ? ? ? 01 74 69 E8");
                ChangeStationJustDown = reinterpret_cast<decltype(ChangeStationJustDown)>(injector::GetBranchDestination(pattern.get_first(2)).as_int());
                injector::MakeCALL(pattern.get_first(2), ChangeStation, true);

                NumRetunePresses = *retune.get_first<int32_t*>(12);
                SampleManager = *retune.get_first<void*>(22);
                IsMP3RadioChannelAvailable = reinterpret_cast<decltype(IsMP3RadioChannelAvailable)>(injector::GetBranchDestination(retune.get_first(26)).as_int());
                static auto RetuneHook = safetyhook::create_mid(retune.get_first(10), [](SafetyHookContext& regs)
                {
                    if (!Previous)
                        return;

                    // Ten stations and off; the MP3 player makes it eleven
                    const int stations = IsMP3RadioChannelAvailable(SampleManager, nullptr) ? 11 : 10;
                    *NumRetunePresses = (*NumRetunePresses + stations - 2) % stations;
                });
            }

            using namespace LockStation;

            Enabled = FixSettings().Bool("MAIN.LockRadioStation");
            OnSettingChange("MAIN.LockRadioStation", []() { Enabled = FixSettings().Bool("MAIN.LockRadioStation"); });

            // cMusicManager::ServiceGameMode: the station of the vehicle the player sits in
            pattern = hook::pattern("89 E9 E8 ? ? ? ? 88 45 03 80 7D 03 0B 73");
            hbGetCarTuning.fun = injector::MakeCALL(pattern.get_first(2), LockStation::GetCarTuning, true).get();

            // A mission sets the station of the player's vehicle (eax): it keeps it until the player gets out
            pattern = hook::pattern("89 C6 89 E9 56 E8 ? ? ? ? 84 C0 74 06 C6 45 03 0A");
            static auto ScriptStationHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Tuned = regs.eax;
            });

            pattern = hook::pattern("88 45 04 E8 ? ? ? ? 88 45 03 8A 45 03 3C 0B");
            hbGetNextCarTuning.fun = injector::MakeCALL(pattern.get_first(3), LockStation::GetNextCarTuning, true).get();

            WFP::onGameProcessEvent() += []()
            {
                if (Enabled && Tuned && !FindPlayerVehicle())
                    Tuned = 0;
            };
        };
    }
} RadioInit;
