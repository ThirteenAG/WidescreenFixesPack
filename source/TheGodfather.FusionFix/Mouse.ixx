module;

#include <stdafx.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <intrin.h>
#include <cwchar>
#include "FixSettings.hpp"
#include "FloatingPoint.hpp"
#include "Shared/DirectInputRawMouse.hpp"

export module Mouse;

import ComVars;

// Mouse look and aim. The game turned the movement of a frame into a stick position, squared it and smoothed it, so the turn
// depended on the speed of the hand and on the frame rate, and slow movements disappeared. Here every count turns the view
// by the same angle in the same frame: on foot and in a car the one the game reached at 60 FPS and a normal hand speed, while
// aiming the one on foot, scaled by the narrower lens.

namespace
{
    struct Turn
    {
        float yaw{};        // degrees to the left
        float pitch{};      // degrees upwards
    };

    constexpr float Radians = 0.017453292f;

    SafetyHookInline shRegisterRawInputDevices{};
    std::atomic<float> fSensitivity{ 1.0f };
    GameRef<uint8_t> bStickUpRaisesView, bStickRightTurnsRight;

    template<typename T>
    T& Field(uintptr_t object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // Only DirectInput's own registration goes to the reader. The game's folder can hold another library of the same name
    BOOL WINAPI RegisterMouse(PCRAWINPUTDEVICE devices, UINT count, UINT size)
    {
        HMODULE caller = nullptr;
        wchar_t path[MAX_PATH]{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller);
        const auto length = caller ? GetModuleFileNameW(caller, path, MAX_PATH) : 0;
        const auto name = length && length < MAX_PATH ? std::wcsrchr(path, L'\\') : nullptr;
        if (!name || _wcsicmp(name + 1, L"dinput8.dll") != 0)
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

        // Right after the game's own read of the DirectInput mouse, eax = its result
        auto pattern = hook::pattern("3B C7 0F 85 ? ? ? ? 8B 86 64 04 00 00 8B 98 B0 00 00 00 3B DF 0F 84");
        static auto ReadHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (!DirectInputRawMouse::Active())
                return;
            if (FAILED(regs.eax))
            {
                DirectInputRawMouse::Clear();
                return;
            }
            auto& state = *reinterpret_cast<DIMOUSESTATE2*>(regs.esp + 0x30);
            const auto totals = DirectInputRawMouse::Take();
            state.lX = totals.x;
            state.lY = totals.y;
            state.lZ = totals.wheel;
            for (size_t i = 0; i < std::size(state.rgbButtons); ++i)
                state.rgbButtons[i] = ((totals.down | totals.pressed) & (1u << i)) ? 0x80 : 0;
        });
    }

    // The turn by the mouse movement of this frame, for a camera with this turning speed
    Turn MouseTurn(float cameraSpeed)
    {
        const auto input = reinterpret_cast<uintptr_t>(GodfatherInputSlot.get());
        const auto x = Field<float>(input, 1252);
        const auto y = Field<float>(input, 1256);
        const auto speed = Field<float>(input, 1344);
        const auto angle = cameraSpeed * speed / (110.0f - 10.0f * speed) * fSensitivity.load(std::memory_order_relaxed);
        return { -x * angle, (Field<uint8_t>(input, 1341) ? y : -y) * angle };
    }

    // The follow and cover cameras turn the other way when the game's options for the stick say so
    Turn FollowTurn(float cameraSpeed)
    {
        auto turn = MouseTurn(cameraSpeed);
        if (!bStickRightTurnsRight)
            turn.yaw = -turn.yaw;
        if (!bStickUpRaisesView)
            turn.pitch = -turn.pitch;
        return turn;
    }

    // Behind the character, on foot and in a car
    namespace Follow
    {
        // The camera's own field for the speed of the pitch: unused while the stick sets the height of the view, and reset
        // with every return behind the character
        constexpr ptrdiff_t HeldPitch = 548;

        Turn turn;
        uintptr_t returning{};
        bool turnsFreely = false;

        void Install()
        {
            // esi = the camera, edi = its settings; the byte on the stack = the player moved the camera
            auto pattern = hook::pattern("55 8B CE E8 ? ? ? ? D9 54 24 60 D8 1D ? ? ? ? DF E0 F6 C4 41");
            static auto MoveHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Godfather::FloatingPointScope floatingPoint;
                const auto input = reinterpret_cast<uintptr_t>(GodfatherInputSlot.get());
                const auto controlled = Field<uint32_t>(regs.edi, 48) != 0 && Field<uint8_t>(input, 1349) != 0;
                // The turning speed of the stick: 2.5 on foot, 1.5 in a car
                turn = controlled ? FollowTurn(0.8f * Field<float>(regs.edi, 0)) : Turn{};
                turnsFreely = false;
                if (turn.yaw != 0.0f || turn.pitch != 0.0f)
                    Field<uint8_t>(regs.esp, 0x50) = 1;

                if (Field<uint8_t>(regs.esi, 532) || Field<uint8_t>(regs.esi, 540))
                {
                    // The view returns behind the character: the spring goes along instead of keeping the old height
                    Field<float>(regs.esi, 508) = Field<float>(regs.esi, 552);
                    Field<float>(regs.esi, 512) = 0.0f;
                    returning = regs.esi;
                }
            });

            // ebx = the height of the view that the slope and the stick ask for, before the limits
            pattern = hook::pattern("D9 03 D8 5C 24 10 DF E0 F6 C4 41 7A ? D9 44 24 10 EB ? D9 03 D8 5C 24 18");
            static auto PitchHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Godfather::FloatingPointScope floatingPoint;
                auto& wanted = *reinterpret_cast<float*>(regs.ebx);
                auto& current = Field<float>(regs.esi, 508);
                auto& held = Field<float>(regs.esi, HeldPitch);
                const auto lowest = Field<float>(regs.esp, 0x10);
                const auto highest = Field<float>(regs.esp, 0x18);

                if (std::exchange(returning, 0) == regs.esi)
                    held = turn.pitch != 0.0f || turn.yaw != 0.0f ? current - wanted : 0.0f;
                if (Field<float>(regs.esp, 0x54) != 0.0f)
                    held = 0.0f;
                if (turn.pitch != 0.0f)
                {
                    const auto before = std::clamp(wanted + held, lowest, highest);
                    const auto after = std::clamp(before - turn.pitch * Radians, lowest, highest);
                    held = after - wanted;
                    current += after - before;
                }
                wanted += held;
            });

            // Neither returning behind the character nor turned by the game
            pattern = hook::pattern("8B 8E 74 02 00 00 8B 96 20 02 00 00 51 52 8B CE E8 ? ? ? ? D9 5C 24 10 E9");
            static auto FreeHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                turnsFreely = true;
            });

            // The turn around the character in radians, on the stack
            pattern = hook::pattern("8B 4C 24 10 51 8D 54 24 28 68 ? ? ? ? 52 8B C2 50 E8 ? ? ? ? D9 44 24 34 D8 45 00");
            static auto YawHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (!turnsFreely)
                    return;
                Godfather::FloatingPointScope floatingPoint;
                Field<float>(regs.esp, 0x10) += turn.yaw * Radians;
            });
        }
    }

    // Over the shoulder with a drawn gun
    namespace Aim
    {
        void Install()
        {
            // The game's own mouse part: a stick position for the axes, and the clamped movement on top of it
            auto pattern = hook::pattern("83 FB 01 75 ? 8B 16 8D 44 24 10 50 8D 4C 24 18 51 8D 44 24 2C 50");
            injector::WriteMemory<uint8_t>(pattern.get_first(3), 0xEB, true);
            pattern = hook::pattern("84 C0 74 ? 8B 17 8D 44 24 20 50 8D 4C 24 28 51 8D 44 24 1C 50");
            injector::WriteMemory<uint8_t>(pattern.get_first(2), 0xEB, true);

            // esi = the camera, before the limits of the pitch
            pattern = hook::pattern("D8 96 0C 01 00 00 DF E0 F6 C4 05 7A ? D9 9E 0C 01 00 00 D9 86 04 01 00 00");
            static auto AimHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Godfather::FloatingPointScope floatingPoint;
                // The lens of the camera in radians; on foot it is 60 degrees
                const auto turn = MouseTurn(2.0f * std::tan(Field<float>(regs.esi, 36) * 0.5f) / std::tan(30.0f * Radians));
                Field<float>(regs.esi, 268) += turn.pitch;
                Field<float>(regs.esi, 272) += turn.yaw;
            });
        }
    }

    // Behind a wall
    namespace Cover
    {
        constexpr ptrdiff_t HeldPitch = 184;
        Turn turn;
        float turned = 0.0f;

        void Install()
        {
            // esi = the camera, before the limits of the turn; not while it returns behind the character
            auto pattern = hook::pattern("D9 86 B8 00 00 00 D8 9E F8 00 00 00 DF E0 F6 C4 41 75 ? D9 86 B0 00 00 00");
            static auto YawHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Godfather::FloatingPointScope floatingPoint;
                turn = FollowTurn(2.0f);
                if (turn.yaw == 0.0f && turn.pitch == 0.0f)
                    return;
                const auto limit = Field<float>(regs.esi, 252);
                auto& yaw = Field<float>(regs.esi, 188);
                const auto before = std::clamp(yaw, -limit, limit);
                yaw = std::clamp(before + turn.yaw, -limit, limit);
                turned = (yaw - before) * Radians;
                // The camera looks for free space again, as with the stick
                Field<uint32_t>(regs.esi, 196) = 0;
            });

            // The smoothed position and direction (esi + 132, esi + 124) turn along around esi + 144
            pattern = hook::pattern("D9 86 00 01 00 00 D9 05 ? ? ? ? 83 C4 10 84 DB D8 A6 A8 00 00 00");
            static auto SmoothingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                const auto angle = std::exchange(turned, 0.0f);
                if (angle == 0.0f)
                    return;
                Godfather::FloatingPointScope floatingPoint;
                const auto x = Field<float>(regs.esi, 132) - Field<float>(regs.esi, 144);
                const auto z = Field<float>(regs.esi, 140) - Field<float>(regs.esi, 152);
                const auto sine = std::sin(angle), cosine = std::cos(angle);
                Field<float>(regs.esi, 132) = Field<float>(regs.esi, 144) + x * cosine + z * sine;
                Field<float>(regs.esi, 140) = Field<float>(regs.esi, 152) + z * cosine - x * sine;
                Field<float>(regs.esi, 124) += angle;
            });

            // ecx = the camera; the height of the view that the stick asks for and its limit, both on the stack
            pattern = hook::pattern("8B 54 24 34 56 57 50 52 8D 41 60 50 8D 51 5C 52 8D 44 24 40 50 E8");
            static auto PitchHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Godfather::FloatingPointScope floatingPoint;
                auto& wanted = Field<float>(regs.esp, 0x28);
                auto& held = Field<float>(regs.ecx, HeldPitch);
                const auto limit = Field<float>(regs.esp, 0x30) * Radians;
                const auto pitch = std::exchange(turn, Turn{}).pitch;
                if (wanted != 0.0f)
                    held = 0.0f;
                if (pitch != 0.0f)
                {
                    const auto before = std::clamp(wanted + held * Radians, -limit, limit);
                    const auto after = std::clamp(before - pitch * Radians, -limit, limit);
                    held = (after - wanted) / Radians;
                    Field<float>(regs.ecx, 92) += after - before;
                }
                wanted += held * Radians;
            });
        }
    }
}

export namespace GodfatherMouse
{
    void Init()
    {
        if (FixSettings().Bool("MAIN.RawInputMouse"))
            InstallRawInput();

        // The stick position made of the mouse movement, for the follow and cover cameras
        auto pattern = hook::pattern("8A 87 45 05 00 00 84 C0 0F 84 ? ? ? ? 8B 16");
        injector::WriteMemory<uint16_t>(pattern.get_first(8), 0xE990, true);

        pattern = hook::pattern("A0 ? ? ? ? 84 C0 D8 0D ? ? ? ? D8 4C 24 4C 74 02 D9 E0");
        bStickRightTurnsRight.SetAddress(*pattern.get_first<uint8_t*>(1));
        pattern = hook::pattern("A0 ? ? ? ? D8 4C 24 54 84 C0 74 ? D8 C1 EB");
        bStickUpRaisesView.SetAddress(*pattern.get_first<uint8_t*>(1));

        Follow::Install();
        Aim::Install();
        Cover::Install();
        BindLiveSetting("MAIN.MouseSensitivity", fSensitivity);
    }
}
