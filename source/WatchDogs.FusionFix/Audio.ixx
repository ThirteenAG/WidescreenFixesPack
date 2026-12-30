module;

#include "stdafx.h"
#include <mmreg.h>
#include <objbase.h>
#include "FixSettings.hpp"

export module Audio;

import Engine;

// The game mixes everything into one 5.1 voice and plays it through a 5.1 mastering voice whatever the speakers are.
// On stereo output XAudio2 then folds the six channels into two with levels that keep the sum of all six from clipping:
// the front channels end up far below their level, and the centre, where the dialogue is, lower still. On stereo
// output the mastering voice is stereo instead, and the 5.1 mix is folded into it with the usual levels: front at full
// level, centre and surround at -3 dB, no LFE. Other speaker setups are left as they are.
//
// The game hears from the player's head, turned as the camera is. In a car the head is in the driver's seat, beside the
// engine: the engine sounds from the right while the camera looks ahead and from the left while it looks back. The
// game has a listener for vehicles, a set distance from the vehicle towards the camera, but never uses it. While the
// player rides in something, the player's listener is put where that one would be, so the engine sounds from where
// the camera looks at it.
//
// An intercepted conversation has a timer made from the lengths of its recorded lines. The panel stops the
// dialogue when the timer runs out, even if the last line is still playing. Its update also checks the actual
// dialogue, so use that result while the speaker is present.
//
// On board an L-Train the game fades the bus of the phone's music from +6 dB down to -6 dB. The setting changes the
// level it fades to. The fades and the other buses the train changes stay as they are.

// XAudio2 2.7, the version the game uses, from the DirectX SDK
namespace XAudio2
{
    constexpr CLSID CLSID_XAudio2 = { 0x5a508685, 0xa254, 0x4fba, { 0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf } };
    constexpr IID IID_IXAudio2 = { 0x8bcf1f58, 0x9fe7, 0x4583, { 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb } };

    struct DeviceDetails
    {
        wchar_t DeviceID[256];
        wchar_t DisplayName[256];
        uint32_t Role;
        WAVEFORMATEXTENSIBLE OutputFormat;
    };

    // IXAudio2
    constexpr size_t GetDeviceDetailsIndex = 4;
    constexpr size_t InitializeIndex = 5;
    constexpr size_t CreateSourceVoiceIndex = 8;
    constexpr size_t CreateMasteringVoiceIndex = 10;

    // IXAudio2Voice
    constexpr size_t SetOutputMatrixIndex = 16;
    constexpr size_t DestroyVoiceIndex = 18;

    constexpr uint32_t XAUDIO2_DEFAULT_PROCESSOR_ALL = 0xFFFFFFFF;

    using GetDeviceDetailsFn = HRESULT(__stdcall*)(void* engine, uint32_t index, DeviceDetails* details);
    using CreateSourceVoiceFn = HRESULT(__stdcall*)(void* engine, void** voice, const WAVEFORMATEX* format, uint32_t flags, float maxFrequencyRatio, void* callback, const void* sends, const void* effects);
    using CreateMasteringVoiceFn = HRESULT(__stdcall*)(void* engine, void** voice, uint32_t channels, uint32_t sampleRate, uint32_t flags, uint32_t deviceIndex, const void* effects);
    using SetOutputMatrixFn = HRESULT(__stdcall*)(void* voice, void* destination, uint32_t sourceChannels, uint32_t destinationChannels, const float* levels, uint32_t operationSet);

    void** Entry(void* object, size_t index)
    {
        return &(*reinterpret_cast<void***>(object))[index];
    }
}

namespace StereoMix
{
    // The mastering voice made stereo
    std::atomic<void*> pMasteringVoice = nullptr;

    // 5.1 (front left, front right, centre, LFE, back left, back right) into left and right
    constexpr float Downmix[2 * 6] =
    {
        1.0f, 0.0f, 0.70710678f, 0.0f, 0.70710678f, 0.0f,
        0.0f, 1.0f, 0.70710678f, 0.0f, 0.0f, 0.70710678f,
    };

    XAudio2::SetOutputMatrixFn SetOutputMatrix = nullptr;
    HRESULT __stdcall OnSetOutputMatrix(void* voice, void* destination, uint32_t sourceChannels, uint32_t destinationChannels, const float* levels, uint32_t operationSet)
    {
        // The game routes its 5.1 mix one channel to one channel, as for a 5.1 mastering voice
        auto master = pMasteringVoice.load();
        if (master && (destination == master || !destination) && sourceChannels == 6 && destinationChannels == 2)
        {
            levels = Downmix;
        }
        return SetOutputMatrix(voice, destination, sourceChannels, destinationChannels, levels, operationSet);
    }

    XAudio2::CreateMasteringVoiceFn CreateMasteringVoice = nullptr;
    HRESULT __stdcall OnCreateMasteringVoice(void* engine, void** voice, uint32_t channels, uint32_t sampleRate, uint32_t flags, uint32_t deviceIndex, const void* effects)
    {
        // The game asks for 5.1 on every device
        bool stereo = false;
        if (channels == 6)
        {
            XAudio2::DeviceDetails details{};
            auto GetDeviceDetails = reinterpret_cast<XAudio2::GetDeviceDetailsFn>(*XAudio2::Entry(engine, XAudio2::GetDeviceDetailsIndex));
            stereo = SUCCEEDED(GetDeviceDetails(engine, deviceIndex, &details)) && details.OutputFormat.Format.nChannels == 2;
        }

        auto result = CreateMasteringVoice(engine, voice, stereo ? 2 : channels, sampleRate, flags, deviceIndex, effects);
        if (SUCCEEDED(result) && channels == 6)
            pMasteringVoice = stereo ? *voice : nullptr;
        return result;
    }
}

namespace PlayerListener
{
    // CListener: its position, then its forward and right directions
    constexpr size_t fPosition = 9;
    constexpr size_t fForward = 15;
    constexpr size_t UpdateIndex = 3;
    constexpr size_t TableSize = 14;

    // The sound system: its listeners in order of priority, the one heard from last ({ listener, priority })
    constexpr ptrdiff_t pActiveListener = 56;

    // The player (CPlayer) and its entity, the entity's binding to what it rides in, and positions of entities
    constexpr ptrdiff_t pEntityHandle = 0x1D8;
    constexpr ptrdiff_t pHandleEntity = 8;
    constexpr ptrdiff_t pBinding = 0x80;
    constexpr ptrdiff_t pBindingParent = 0x30;
    constexpr ptrdiff_t fEntityPosition = 0x50;

    // SVehicleListenerSettings: the distance of the vehicle's listener from the vehicle
    constexpr ptrdiff_t fDistance = 0x20;

    using UpdateFn = void(__fastcall*)(float* listener);
    using SetPositionFn = void(__fastcall*)(float* listener, const float* position);

    uint8_t** ppSoundSystem = nullptr;
    uint8_t** ppPlayer = nullptr;
    uint8_t** ppVehicleSettings = nullptr;
    void** pPlayerTable = nullptr;
    UpdateFn Update = nullptr;
    SetPositionFn SetPosition = nullptr;

    // The table of the player's listener with the update replaced, and the entry before the table
    void* Table[TableSize + 1]{};

    template <typename T>
    T Read(const uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<const T*>(object + offset);
    }

    // What the player rides in, or null
    uint8_t* Ride()
    {
        auto player = *ppPlayer;
        auto handle = player ? Read<uint8_t*>(player, pEntityHandle) : nullptr;
        auto entity = handle ? Read<uint8_t*>(handle, pHandleEntity) : nullptr;
        auto binding = entity ? Read<uint8_t*>(entity, pBinding) : nullptr;
        auto parent = binding ? Read<uint8_t*>(binding, pBindingParent) : nullptr;
        return parent ? Read<uint8_t*>(parent, pHandleEntity) : nullptr;
    }

    void __fastcall OnUpdate(float* listener)
    {
        Update(listener);

        auto ride = Ride();
        auto settings = *ppVehicleSettings;
        if (!ride || !settings)
            return;

        // The vehicle's listener: from the vehicle towards the camera, which looks along the listener's forward direction
        auto distance = Read<float>(settings, fDistance);
        auto at = reinterpret_cast<const float*>(ride + fEntityPosition);
        const float position[3] =
        {
            at[0] - listener[fForward + 0] * distance,
            at[1] - listener[fForward + 1] * distance,
            at[2] - listener[fForward + 2] * distance,
        };
        SetPosition(listener, position);
    }

    // The player's listener is made with the sound system: the one heard from gets the table with the update replaced
    void OnGameProcess()
    {
        auto system = *ppSoundSystem;
        auto active = system ? Read<void***>(system, pActiveListener) : nullptr;
        auto listener = active ? *active : nullptr;
        if (listener && *listener == pPlayerTable)
            *listener = &Table[1];
    }
}

namespace VoiceActivity
{
    // SVoiceActivityPanelHandler, the speaker's entity handle and the result of the panel's dialogue check
    constexpr ptrdiff_t pSpeaker = 0x18;
    constexpr ptrdiff_t pHandleEntity = 8;
    constexpr ptrdiff_t bFinished = 0x34;

    using FinishedFn = bool(__fastcall*)(const uint8_t*);
    FinishedFn Finished = nullptr;

    bool __fastcall OnFinished(const uint8_t* panel)
    {
        if (panel[bFinished])
            return true;

        // The game skips the dialogue check when the speaker is gone. Keep its timeout in that case.
        auto handle = *reinterpret_cast<const uint8_t* const*>(panel + pSpeaker);
        return !*reinterpret_cast<void* const*>(handle + pHandleEntity) && Finished(panel);
    }
}

namespace TrainMusic
{
    constexpr int OriginalDrop = 12;

    // Ids in the game's sound data
    constexpr uint32_t PhoneMusicBus = 0x23482;
    constexpr uint32_t TrainPreset = 0xE3CB9;

    // A change of a bus's level by a preset: fades in, holds, fades out
    constexpr size_t TimeToNextStepIndex = 14;
    constexpr ptrdiff_t fFadeEnd = 100;
    constexpr ptrdiff_t nState = 112;
    constexpr ptrdiff_t nPreset = 152;
    constexpr ptrdiff_t fTarget = 176;
    constexpr ptrdiff_t fLevel = 180;
    constexpr ptrdiff_t fBaseLevel = 188;       // the bus's own level
    constexpr ptrdiff_t nBus = 192;
    constexpr ptrdiff_t nParameter = 196;       // 0 is the volume
    enum State { FadeIn = 1, Hold = 2 };

    // The sound engine, its buses ({ id, bus }) and the time of a bus's next volume step
    constexpr ptrdiff_t pBusOwner = 0x47980;
    constexpr size_t GetBusesIndex = 71;
    constexpr ptrdiff_t pFirstBus = 16;
    constexpr ptrdiff_t pLastBus = 24;
    constexpr ptrdiff_t fNextVolumeStep = 1112 + 288;

    struct Bus
    {
        uint32_t id;
        uint8_t* bus;
    };

    std::atomic<int> nDrop = OriginalDrop;
    uint8_t** ppSoundEngine = nullptr;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // Called for each change of a bus right before the bus takes over its level
    using TimeToNextStepFn = float(__fastcall*)(uint8_t* change);
    TimeToNextStepFn TimeToNextStep = nullptr;
    float __fastcall OnTimeToNextStep(uint8_t* change)
    {
        if (Field<uint32_t>(change, nBus) == PhoneMusicBus && Field<uint32_t>(change, nPreset) == TrainPreset && !Field<int>(change, nParameter))
        {
            auto target = Field<float>(change, fBaseLevel) - nDrop;
            auto state = Field<int>(change, nState);
            Field<float>(change, fTarget) = target;
            if (state == FadeIn)
                Field<float>(change, fFadeEnd) = target;
            else if (state == Hold)
                Field<float>(change, fLevel) = target;
        }
        return TimeToNextStep(change);
    }

    // A held level is not looked at again until its next step
    void StepNow()
    {
        auto engine = *ppSoundEngine;
        auto owner = engine ? Field<uint8_t*>(engine, pBusOwner) : nullptr;
        if (!owner)
            return;
        auto buses = (*reinterpret_cast<uint8_t* (***)(void*)>(owner))[GetBusesIndex](owner);
        for (auto entry = Field<Bus*>(buses, pFirstBus); entry != Field<Bus*>(buses, pLastBus); entry++)
        {
            if (entry->id == PhoneMusicBus)
                Field<float>(entry->bus, fNextVolumeStep) = 0.0f;
        }
    }

    void Apply()
    {
        static std::mutex mutex;
        std::lock_guard lock(mutex);
        nDrop = FixSettings().Int("AUDIO.TrainMusicDrop");
        if (!TimeToNextStep)
        {
            if (nDrop == OriginalDrop)
                return;
            auto engine = Engine::Pattern("48 8B 05 ? ? ? ? 48 8B 1B 48 8B 88 80 79 04 00 48 8B 01 FF 90 38 02 00 00");
            ppSoundEngine = injector::ReadRelativeOffset(engine.get_first(3), 4, true).get<uint8_t*>();
            auto create = Engine::Pattern("48 89 51 08 33 F6 48 8D 05 ? ? ? ? 48 89 01 48 89 71 10 48 89 71 18 C7 41 20 01 00 00 00 48 8D 05");
            auto table = injector::ReadRelativeOffset(create.get_first(9), 4, true).get<TimeToNextStepFn>();
            TimeToNextStep = table[TimeToNextStepIndex];
            injector::WriteMemory(&table[TimeToNextStepIndex], OnTimeToNextStep, true);
        }
        StepNow();
    }
}

class Audio
{
public:
    Audio()
    {
        WFP::onInitEventAsync() += []()
        {
            // Text messages and mail share the same timeout function. Only change the voice panel's table.
            auto voice = Engine::Pattern("8B 44 24 78 4C 8D 1D ? ? ? ? 89 47 54 4C 89 1F 48 8B 1B FF 4B 18");
            auto table = injector::ReadRelativeOffset(voice.get_first(7), 4, true).get<VoiceActivity::FinishedFn>();
            VoiceActivity::Finished = table[5];
            injector::WriteMemory(&table[5], VoiceActivity::OnFinished, true);

            // The sound system's start-up makes the player's listener and gives it to the sound system
            auto create = Engine::Pattern("BA 04 00 00 00 B9 30 01 00 00 E8 ? ? ? ? 48 8B D8 48 85 C0 74 14 48 8B C8 E8 ? ? ? ? 4C 8D 1D ? ? ? ? 4C 89 1B EB 03 49 8B DE 48 89 5E 10 E8");
            auto player = Engine::Pattern("39 48 18 74 02 33 DB 48 89 1D ? ? ? ? 48 8B C3 48 85 DB 74");
            auto settings = Engine::Pattern("48 8B 05 ? ? ? ? 0F 28 BC 24 ? ? ? ? 48 85 C0 74 05 F3 0F 10 70 20");
            auto setPosition = Engine::Pattern("48 8D 55 D0 48 8B CF E8 ? ? ? ? 48 8D 55 A0 48 8B CF E8 ? ? ? ? 4C 8D 9C 24 80 00 00 00");

            using namespace PlayerListener;
            pPlayerTable = injector::ReadRelativeOffset(create.get_first(34), 4, true).get<void*>();
            // The sound system's getter: mov rax, [rip + system]
            auto getSystem = injector::GetBranchDestination(create.get_first(50)).as_int();
            ppSoundSystem = injector::ReadRelativeOffset(getSystem + 3, 4, true).get<uint8_t*>();
            ppPlayer = injector::ReadRelativeOffset(player.get_first(10), 4, true).get<uint8_t*>();
            ppVehicleSettings = injector::ReadRelativeOffset(settings.get_first(3), 4, true).get<uint8_t*>();
            SetPosition = reinterpret_cast<SetPositionFn>(injector::GetBranchDestination(setPosition.get_first(7)).as_int());

            std::copy_n(pPlayerTable - 1, TableSize + 1, Table);
            Update = reinterpret_cast<UpdateFn>(Table[1 + UpdateIndex]);
            Table[1 + UpdateIndex] = reinterpret_cast<void*>(OnUpdate);
            WFP::onGameProcessEvent() += OnGameProcess;
        };

        WFP::onInitEventAsync() += []()
        {
            FixSettings().OnChange("AUDIO.TrainMusicDrop", TrainMusic::Apply);
            TrainMusic::Apply();
        };

        // The game makes its engine of XAudio2 well after the start, once its own start-up has run
        WFP::onInitEventAsync() += []()
        {
            // An engine of XAudio2 with a mastering voice and a source voice made here leads to the tables of functions
            // the game's engine and voices use. COM is set up on a thread of its own, so no other thread's apartment
            // changes.
            std::thread([]()
            {
                if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
                    return;

                IUnknown* engine = nullptr;
                void* master = nullptr;
                void* source = nullptr;
                if (SUCCEEDED(CoCreateInstance(XAudio2::CLSID_XAudio2, nullptr, CLSCTX_INPROC_SERVER, XAudio2::IID_IXAudio2, reinterpret_cast<void**>(&engine))))
                {
                    // XAudio2 stays loaded when COM lets go of it here
                    HMODULE module = nullptr;
                    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, static_cast<LPCWSTR>(*XAudio2::Entry(engine, 0)), &module);

                    auto Initialize = reinterpret_cast<HRESULT(__stdcall*)(void*, uint32_t, uint32_t)>(*XAudio2::Entry(engine, XAudio2::InitializeIndex));
                    auto CreateMaster = reinterpret_cast<XAudio2::CreateMasteringVoiceFn>(*XAudio2::Entry(engine, XAudio2::CreateMasteringVoiceIndex));
                    auto CreateSource = reinterpret_cast<XAudio2::CreateSourceVoiceFn>(*XAudio2::Entry(engine, XAudio2::CreateSourceVoiceIndex));
                    WAVEFORMATEX format{ WAVE_FORMAT_IEEE_FLOAT, 6, 48000, 48000 * 24, 24, 32, 0 };

                    // Without a device to play on there is nothing to fix
                    if (SUCCEEDED(Initialize(engine, 0, XAudio2::XAUDIO2_DEFAULT_PROCESSOR_ALL))
                        && SUCCEEDED(CreateMaster(engine, &master, 0, 0, 0, 0, nullptr))
                        && SUCCEEDED(CreateSource(engine, &source, &format, 0, 2.0f, nullptr, nullptr, nullptr)))
                    {
                        auto createMastering = XAudio2::Entry(engine, XAudio2::CreateMasteringVoiceIndex);
                        auto setOutputMatrix = XAudio2::Entry(source, XAudio2::SetOutputMatrixIndex);
                        StereoMix::CreateMasteringVoice = reinterpret_cast<XAudio2::CreateMasteringVoiceFn>(*createMastering);
                        StereoMix::SetOutputMatrix = reinterpret_cast<XAudio2::SetOutputMatrixFn>(*setOutputMatrix);

                        // Both tables are in XAudio2's read-only data: one change of protection for both
                        auto first = (std::min)(reinterpret_cast<uintptr_t>(createMastering), reinterpret_cast<uintptr_t>(setOutputMatrix));
                        auto last = (std::max)(reinterpret_cast<uintptr_t>(createMastering), reinterpret_cast<uintptr_t>(setOutputMatrix)) + sizeof(void*);
                        DWORD protection;
                        VirtualProtect(reinterpret_cast<void*>(first), last - first, PAGE_READWRITE, &protection);
                        *createMastering = reinterpret_cast<void*>(StereoMix::OnCreateMasteringVoice);
                        *setOutputMatrix = reinterpret_cast<void*>(StereoMix::OnSetOutputMatrix);
                        VirtualProtect(reinterpret_cast<void*>(first), last - first, protection, &protection);
                    }

                    if (source)
                        reinterpret_cast<void(__stdcall*)(void*)>(*XAudio2::Entry(source, XAudio2::DestroyVoiceIndex))(source);
                    if (master)
                        reinterpret_cast<void(__stdcall*)(void*)>(*XAudio2::Entry(master, XAudio2::DestroyVoiceIndex))(master);
                    engine->Release();
                }
                CoUninitialize();
            }).join();
        };
    }
} Audio;
