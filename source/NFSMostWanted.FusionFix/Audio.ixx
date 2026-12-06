module;

#include <stdafx.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ksmedia.h>
#include <wrl/client.h>

export module Audio;

import ComVars;

// Surround sound. The game's sound library mixes and pans for 4 and 6 speakers, but the PC version only ever asked it
// for mono or stereo: the Surround value of the Audio Mode option was left out. The option now has the third value of
// the console versions when the default sound device has surround speakers, and the library gets their layout.

namespace
{
    enum AudioMode : uint32_t
    {
        AudioModeMono,
        AudioModeStereo,
        AudioModeSurround,
    };

    // The output modes of the sound library
    enum OutputMode : int32_t
    {
        OutputModeStereo = 1,
        OutputModeQuad = 2,
        OutputMode51 = 3,
    };

    constexpr uint32_t TextStereo = 0x55DA8BF8;     // OPT_AUDIO_MODE_STEREO

    constexpr uint32_t MessageLeft = 0x9120409E;
    constexpr uint32_t MessageRight = 0xB5971BF1;

    constexpr ptrdiff_t SettingsAudioMode = 0x70;       // in the options settings
    constexpr ptrdiff_t OptionsLowFrequencyChannels = 0x40;     // in the sound library's options

    int32_t (__cdecl* SetOutputMode)(int32_t mode) = nullptr;

    // The speakers of the default sound device, 0 if it has none or can't be asked
    DWORD GetSpeakers()
    {
        DWORD speakers = 0;
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        {
            Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
            Microsoft::WRL::ComPtr<IMMDevice> device;
            Microsoft::WRL::ComPtr<IAudioClient> client;
            WAVEFORMATEX* format = nullptr;
            if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) &&
                SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
                SUCCEEDED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &client)) &&
                SUCCEEDED(client->GetMixFormat(&format)))
            {
                if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE)
                    speakers = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(format)->dwChannelMask;
                CoTaskMemFree(format);
            }
        }
        if (SUCCEEDED(initialized))
            CoUninitialize();
        return speakers;
    }

    bool HasSpeakers(DWORD speakers, DWORD wanted)
    {
        return (speakers & wanted) == wanted;
    }

    constexpr DWORD FrontSpeakers = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    constexpr DWORD BackSpeakers = SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT;
    constexpr DWORD SideSpeakers = SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT;

    bool HasSurround(DWORD speakers)
    {
        return HasSpeakers(speakers, FrontSpeakers) && (HasSpeakers(speakers, BackSpeakers) || HasSpeakers(speakers, SideSpeakers));
    }
}

// The text of the third value. The game's own one is the name of the GameCube version's matrix encoding.
export uint32_t SurroundText()
{
    static const uint32_t hash = bStringHash("WFP_AUDIO_SURROUND");
    return hash;
}

class Audio
{
public:
    Audio()
    {
        WFP::onInitEvent() += []()
        {
            // The audio mode -> the sound library's output mode, when the library starts and on game mode changes
            auto pattern = hook::pattern("83 E8 00 74 13 48 75 26 6A 08 E8");
            SetOutputMode = reinterpret_cast<decltype(SetOutputMode)>(injector::GetBranchDestination(pattern.get_first(10)).as_int());
            static auto RenderModeHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (regs.eax != AudioModeSurround)
                    return;
                const DWORD speakers = GetSpeakers();
                if (!HasSurround(speakers) ||
                    SetOutputMode(HasSpeakers(speakers, SPEAKER_FRONT_CENTER) ? OutputMode51 : OutputModeQuad) < 0)
                    regs.eax = AudioModeStereo;
            });

            // Stereo asked for the matrix encoding of the GameCube version, which the PC library refuses, so the sound
            // stayed mono after a change from Mono to Stereo. Now it asks for plain stereo.
            injector::WriteMemory<uint8_t>(pattern.get_first(9), OutputModeStereo, true);

            // The library kept the low frequency channel of 5.1 when it went on to mono
            pattern = hook::pattern("8B 45 08 C6 40 3F 01 33 C0");
            static auto MonoHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto options = *reinterpret_cast<uint8_t**>(regs.ebp + 8);
                options[OptionsLowFrequencyChannels] = 0;
            });

            // The sound buffer's speakers: the library places the surround channels behind, some devices at the sides
            pattern = hook::pattern("66 C7 45 B4 01 00 66 89 75 C4 A1");
            static auto BufferFormatHook = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
            {
                const auto channels = *reinterpret_cast<uint16_t*>(regs.ebp - 0x4A);
                auto& channelMask = *reinterpret_cast<DWORD*>(regs.ebp - 0x38);
                if (channels <= 2)
                    return;
                const DWORD speakers = GetSpeakers();
                if (HasSpeakers(speakers, SideSpeakers) && !HasSpeakers(speakers, BackSpeakers))
                    channelMask = (channelMask & ~BackSpeakers) | SideSpeakers;
            });

            // The Audio Mode option: left and right
            pattern = hook::pattern("40 83 F8 01 7E 02 33 C0 89 41 70 8B 06 52");
            static auto ChangeHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
            {
                const auto mode = *reinterpret_cast<uint32_t*>(regs.ecx + SettingsAudioMode);
                const uint32_t last = HasSurround(GetSpeakers()) ? AudioModeSurround : AudioModeStereo;
                const uint32_t shown = std::min(mode, last);
                if (regs.edx == MessageLeft)
                    regs.eax = shown == AudioModeMono ? last : shown - 1;
                else if (regs.edx == MessageRight)
                    regs.eax = shown == last ? AudioModeMono : shown + 1;
            });

            // Its text. A profile set to Surround plays and shows Stereo on a stereo device.
            pattern = hook::pattern("B8 F8 8B DA 55 EB 05 B8 5F A3 0F C5 8B 77 30 85 F6");
            static auto TextHook = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext& regs)
            {
                if (regs.eax == 0)
                    regs.eax = HasSurround(GetSpeakers()) ? SurroundText() : TextStereo;
            });

            // New profiles and the option's default follow the device
            pattern = hook::pattern("E8 ? ? ? ? 89 46 24 C7 46 28 01 00 00 00");
            injector::MakeCALL(pattern.get_first(), static_cast<uint32_t (__cdecl*)()>([]() -> uint32_t
            {
                return HasSurround(GetSpeakers()) ? AudioModeSurround : AudioModeStereo;
            }), true);
        };
    }
} Audio;
