module;

#include "stdafx.h"
#include <mmreg.h>
#include <objbase.h>

export module Audio;

// The game mixes everything into one 5.1 voice and plays it through a 5.1 mastering voice whatever the speakers are.
// On stereo output XAudio2 then folds the six channels into two with levels that keep the sum of all six from clipping:
// the front channels end up far below their level, and the centre, where the dialogue is, lower still. On stereo
// output the mastering voice is stereo instead, and the 5.1 mix is folded into it with the usual levels: front at full
// level, centre and surround at -3 dB, no LFE. Other speaker setups are left as they are.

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

class Audio
{
public:
    Audio()
    {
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
