module;

#include <stdafx.h>
#include <intrin.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include "FixSettings.hpp"
#include "Shared/DirectInputRawMouse.hpp"
#include "Shared/PadInput.hpp"

export module Mouse;

import ComVars;

// Mouse look. The game turns the view by the mouse movement times the length of the frame, so the same movement went twice
// as far at 30 frames per second as at 60. Here it always goes as far as at 60.

namespace
{
    SafetyHookInline shRegisterRawInputDevices{};
    std::atomic<float> fSensitivity{ 1.0f };

    // Xidi turns the right stick into mouse movement
    bool IsStick()
    {
        static const auto LastActivity = reinterpret_cast<uint64_t(*)(unsigned int)>(
            GetProcAddress(GetModuleHandleW(L"Xidi.32.dll"), "XidiGetLastControllerActivity"));
        bool isUsed = false;
        for (unsigned int i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            isUsed |= LastActivity(i) != 0;
        XINPUT_STATE state{};
        DWORD slot = 0;
        if (!isUsed || !PadInput::Read(state, slot))
            return false;
        constexpr int DeadZone = 32767 * 8 / 100;
        return std::abs(state.Gamepad.sThumbRX) > DeadZone || std::abs(state.Gamepad.sThumbRY) > DeadZone;
    }

    // Only DirectInput's own registration goes to the reader
    BOOL WINAPI RegisterMouse(PCRAWINPUTDEVICE devices, UINT count, UINT size)
    {
        HMODULE caller = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller);
        // The system's DirectInput has the same name as the bundled Xidi
        wchar_t path[MAX_PATH]{};
        const auto length = caller ? GetModuleFileNameW(caller, path, MAX_PATH) : 0;
        const auto name = length ? wcsrchr(path, L'\\') : nullptr;
        if (!name || _wcsicmp(name + 1, L"dinput8.dll") != 0)
            return shRegisterRawInputDevices.unsafe_stdcall<BOOL>(devices, count, size);
        return DirectInputRawMouse::RegisterDevices(devices, count, size, [](PCRAWINPUTDEVICE list, UINT entries, UINT bytes)
        {
            return shRegisterRawInputDevices.unsafe_stdcall<BOOL>(list, entries, bytes);
        });
    }

    // The game reads the mouse through Xidi, which adds the controller's movement and buttons; the mouse itself comes from
    // the reader
    void InstallRawInput()
    {
        DirectInputRawMouse::Start();
        shRegisterRawInputDevices = safetyhook::create_inline(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "RegisterRawInputDevices"), RegisterMouse);

        // esi = the game's mouse, with the DirectInput state at +220h
        auto pattern = hook::pattern("57 6A 10 50 FF 51 24 85 C0 7D 2E");
        static auto ReadHook = safetyhook::create_mid(pattern.get_first(7), [](SafetyHookContext& regs)
        {
            if (static_cast<int32_t>(regs.eax) < 0 || !DirectInputRawMouse::Active())
                return;
            const auto state = reinterpret_cast<DIMOUSESTATE*>(regs.esi + 0x220);
            const auto totals = DirectInputRawMouse::Take();
            state->lX += totals.x;
            state->lY += totals.y;
            state->lZ += totals.wheel;
            for (int i = 0; i < 4; ++i)
            {
                if ((totals.down | totals.pressed) & (1u << i))
                    state->rgbButtons[i] |= 0x80;
            }
        });
    }
}

class Mouse
{
public:
    Mouse()
    {
        WFP::onInitEvent() += []()
        {
            if (FixSettings().Bool("MAIN.RawInputMouse"))
                InstallRawInput();

            // [esp+8] = the frame's length in sixtieths of a second, the factor of all four look directions
            auto pattern = hook::pattern("6A 08 E8 ? ? ? ? 8B C8 E8 ? ? ? ? D8 0D ? ? ? ? D9 5C 24 08 E8 ? ? ? ? F3 0F 10 80 A0 01 00 00");
            static auto LookHook = safetyhook::create_mid(pattern.get_first(24), [](SafetyHookContext& regs)
            {
                auto& frame = *reinterpret_cast<float*>(regs.esp + 8);
                if (frame <= 0.0f)
                    return;
                const float sensitivity = fSensitivity.load(std::memory_order_relaxed);
                frame = sensitivity != 1.0f && IsStick() ? 1.0f : sensitivity;
            });
            BindLiveSetting("MAIN.MouseSensitivity", fSensitivity);
        };
    }
} Mouse;
