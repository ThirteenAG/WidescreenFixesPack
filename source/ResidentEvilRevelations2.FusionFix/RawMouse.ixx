module;

#include <stdafx.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <intrin.h>
#include "FixSettings.hpp"
#include "Shared/DirectInputRawMouse.hpp"

export module RawMouse;

import ComVars;

// Mouse look and aim. The game divides the mouse movement by the frame time and averages it over the last 30 frames, so
// the camera turned too far or not far enough whenever the speed of the hand changed, and took a while to follow it.

namespace
{
    GameRef<uint8_t*> pInputMode;   // the input device in use at +0x15C4BC: 1 = keyboard and mouse
    SafetyHookInline shRegisterRawInputDevices = {};
    SafetyHookMid SmoothingHook = {};
    SafetyHookMid SensitivityHook = {};
    std::atomic<float> fSensitivity{ 1.0f };

    // Only DirectInput's own registration goes to the reader
    BOOL WINAPI RegisterMouse(PCRAWINPUTDEVICE devices, UINT count, UINT size)
    {
        HMODULE caller = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller);
        if (!caller || caller != GetModuleHandleW(L"dinput8.dll"))
            return shRegisterRawInputDevices.unsafe_stdcall<BOOL>(devices, count, size);
        return DirectInputRawMouse::RegisterDevices(devices, count, size, [](PCRAWINPUTDEVICE list, UINT entries, UINT bytes)
        {
            return shRegisterRawInputDevices.unsafe_stdcall<BOOL>(list, entries, bytes);
        });
    }

    void InstallRawInput()
    {
        DirectInputRawMouse::Start();
        shRegisterRawInputDevices = safetyhook::create_inline(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "RegisterRawInputDevices"), RegisterMouse);

        auto pattern = hook::pattern("A1 ? ? ? ? 83 B8 BC C4 15 00 01 0F 85 ? ? ? ? 8D 44 24 70");
        pInputMode.SetAddress(*pattern.get_first<uint8_t**>(1));

        // The camera ignores steps up to 0.0001 (xmm2), which are slow mouse movements at a low sensitivity
        pattern = hook::pattern("F6 86 00 22 00 00 01 74 32 F3 0F 10 8E F0 21 00 00");
        static auto CameraStepHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (*reinterpret_cast<const int32_t*>(pInputMode.get() + 0x15C4BC) == 1 && !IsSplitScreenActive())
                regs.xmm2.f32[0] = 0.0f;
        });
    }
}

export namespace Rev2Mouse
{
    // After the game's own read of the DirectInput mouse: the movement and buttons from the reader
    void Read(DIMOUSESTATE& state)
    {
        if (!DirectInputRawMouse::Active())
            return;
        const auto totals = DirectInputRawMouse::Take();
        state.lX = totals.x;
        state.lY = totals.y;
        state.lZ = totals.wheel;
        for (size_t i = 0; i < std::size(state.rgbButtons); ++i)
            state.rgbButtons[i] = ((totals.down | totals.pressed) & (1u << i)) ? 0x80 : 0;
    }
}

class RawMouse
{
public:
    RawMouse()
    {
        WFP::onInitEvent() += []()
        {
            if (FixSettings().Bool("MAIN.RawInputMouse"))
                InstallRawInput();

            // The average over an empty history is the current frame's movement (edi = the player's input)
            auto pattern = hook::pattern("8B 87 68 0B 00 00 F3 0F 11 94 87 EC 0A 00 00");
            SmoothingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                *reinterpret_cast<uint32_t*>(regs.edi + 0xB64) = 0; // number of frames
                *reinterpret_cast<uint32_t*>(regs.edi + 0xB68) = 0; // next one to write
            }, SafetyHookMid::StartDisabled);
            BindLiveInt("MAIN.MouseSmoothing", [](int value)
            {
                (void)(value ? SmoothingHook.disable() : SmoothingHook.enable());
            });

            // xmm0 = the multiplier of the game's own mouse sensitivity
            pattern = hook::pattern("F3 0F 59 44 24 10 F3 0F 59 C8 F3 0F 11 4C 24 10 EB 2F");
            SensitivityHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                regs.xmm0.f32[0] *= fSensitivity.load(std::memory_order_relaxed);
            }, SafetyHookMid::StartDisabled);
            BindLiveSetting("MAIN.MouseSensitivity", [](const std::string& value)
            {
                const float sensitivity = std::strtof(value.c_str(), nullptr);
                fSensitivity.store(sensitivity, std::memory_order_relaxed);
                (void)(sensitivity == 1.0f ? SensitivityHook.disable() : SensitivityHook.enable());
            });
        };
    }
} RawMouse;
