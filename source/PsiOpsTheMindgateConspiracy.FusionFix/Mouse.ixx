module;

#include <stdafx.h>
#include <intrin.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include "FixSettings.hpp"
#include "Shared/DirectInputRawMouse.hpp"

export module Mouse;

import ComVars;
import Pad;

// Mouse look. The game turns the view by the mouse movement times the length of the frame, drops the smallest movements and
// lets the camera follow with a limited speed. Here the same movement always gives the same turn, the one the game has at 60
// frames per second, and the camera follows at once.

namespace
{
    constexpr float ReferenceFrame = 1.0f / 60.0f;

    SafetyHookInline shRegisterRawInputDevices{};
    std::atomic<float> fSensitivity{ 1.0f };
    bool isMoved{};     // the mouse or the controller (as a mouse, through Xidi) has moved in this frame
    uint32_t frameCount{};
    float lookX{};      // the movement times the mouse speed
    float lookY{};
    float aimX{};
    float aimY{};

    template<class T = float>
    T& Field(uintptr_t object, int offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    bool IsMouse()
    {
        return isMoved && !PsiOpsPad::Pad();
    }

    // Gives a look direction the value that turns as far as the movement does at 60 frames per second
    void Turn(float& value, float look, float frame)
    {
        if (value == 0.0f || !isMoved || frame <= 0.0f)
            return;
        value = std::copysign(look * ReferenceFrame / frame, value);
        if (IsMouse())
            value *= fSensitivity.load(std::memory_order_relaxed);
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

    void InstallRawInput()
    {
        DirectInputRawMouse::Start();
        shRegisterRawInputDevices = safetyhook::create_inline(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "RegisterRawInputDevices"), RegisterMouse);
    }

    // The game reads the mouse through Xidi, which adds the controller's movement and buttons; with raw input the mouse
    // itself comes from the reader
    void InstallReading()
    {
        auto pattern = hook::pattern("51 FF 52 24 89 45 F8 83 7D F8 00 7D 57 8B 45 E0 8B 88 3C 01 00 00");
        static auto ReadHook = safetyhook::create_mid(pattern.get_first(4), [](SafetyHookContext& regs)
        {
            ++frameCount;
            if (static_cast<int32_t>(regs.eax) < 0)
                return;
            const auto state = &Field<DIMOUSESTATE>(Field<uintptr_t>(regs.ebp, -0x20), 0x120);
            if (DirectInputRawMouse::Active())
            {
                const auto totals = DirectInputRawMouse::Take();
                state->lX += totals.x;
                state->lY += totals.y;
                state->lZ += totals.wheel;
                for (int i = 0; i < 4; ++i)
                {
                    if ((totals.down | totals.pressed) & (1u << i))
                        state->rgbButtons[i] |= 0x80;
                }
            }
            isMoved = state->lX != 0 || state->lY != 0;
        });

        // The four look directions: the movement times the mouse speed. The game takes values below a tenth for none
        pattern = hook::pattern("D9 5D D8 8B 45 D0 89 45 D4 8B 4D D8 89 4D DC E9");
        static auto LookHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
        {
            constexpr float Smallest = 0.101f;
            const auto keep = [](float& value, float& look)
            {
                look = std::fabs(value);
                if (look > 0.0f && look < Smallest)
                    value = std::copysign(Smallest, value);
            };
            keep(Field(regs.ebp, -0x30), lookX);
            keep(Field(regs.ebp, -0x28), lookY);
        });
    }

    // The camera's turns: the game multiplies them by its look speed options and by the frame's length
    void InstallTurns()
    {
        // Normal play. [esp] = level, [esp+4] = up and down, [esp+8] = the frame's length
        auto pattern = hook::pattern("D8 8D D0 FE FF FF 51 D9 1C 24 8B 8D D4 FC FF FF E8");
        static auto PlayHook = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
        {
            const float frame = Field(regs.esp, 8);
            Turn(Field(regs.esp, 0), lookX, frame);
            Turn(Field(regs.esp, 4), lookY, frame);
        });

        // Aiming
        pattern = hook::pattern("D9 5D C4 0F B6 55 E7 85 D2 75 0C D9 45 9C");
        static auto AimHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
        {
            const float frame = Field(regs.ebp, 8);
            Turn(Field(regs.ebp, -0x64), lookX, frame);
            Turn(Field(regs.ebp, -0x3C), lookY, frame);
            aimX = std::fabs(Field(regs.ebp, -0x64));
            aimY = std::fabs(Field(regs.ebp, -0x3C));
        });

        // The player's weapon goes up and down with the view. [ebp-4] = the turn of this frame
        pattern = hook::pattern("8B 55 E0 D9 45 FC D8 82 44 07 00 00");
        static auto WeaponHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Turn(Field(regs.ebp, -4), lookY, 1.0f);
        });

        // The aim directions have gone through a curve made for a stick
        pattern = hook::pattern("D9 5D 9C 68 33 33 73 3F 68 33 33 73 BF");
        static auto pShape = static_cast<uintptr_t>(injector::GetBranchDestination(pattern.get_first(-5)).as_int());
        static auto pScope = *hook::get_pattern<const uint8_t*>("C6 05 ? ? ? ? 01 6A 34", 2);
        static constexpr auto Straighten = [](float& value, float aim, uintptr_t camera)
        {
            if (value == 0.0f || !IsMouse())
                return;
            const float speed = *pScope ? injector::thiscall<float(uintptr_t, float)>::call(pShape, Field<uintptr_t>(camera, 0x2A0), 1.0f) : 1.0f;
            value = std::copysign(aim * speed, value);
        };
        static auto AimLevelHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
        {
            Straighten(Field(regs.ebp, -0x64), aimX, Field<uintptr_t>(regs.ebp, -0x32C));
        });
        pattern = hook::pattern("8B 8D A4 FC FF FF 89 4D C4 8B 55 9C 52");
        static auto AimHeightHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Straighten(Field(regs.ebp, -0x35C), aimY, Field<uintptr_t>(regs.ebp, -0x32C));
        });
    }

    // The camera follows its place behind the player with a limited speed. The mouse takes it along at once
    void InstallFollowing()
    {
        // [ebp-70h] = the camera's last place, [ebp-3Ch] = the place it goes to, [ebp-80h] = its target
        auto pattern = hook::pattern("8D 4D 80 51 8D 55 E4 52 8D 4D 90 E8 ? ? ? ? 8B 45 0C 50 8D 4D C4 51");
        static auto FollowHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            struct Vector
            {
                float x, y, z;

                Vector operator+(const Vector& v) const { return { x + v.x, y + v.y, z + v.z }; }
                Vector operator-(const Vector& v) const { return { x - v.x, y - v.y, z - v.z }; }
                Vector Turned(float angle) const
                {
                    return { x * std::cos(angle) + z * std::sin(angle), y, z * std::cos(angle) - x * std::sin(angle) };
                }
            };

            static uintptr_t last{};
            static uint32_t lastFrame{};
            static float lastYaw{};
            static float lastPitch{};
            static Vector lastGoal{};   // from the target

            const auto camera = Field<uintptr_t>(Field<uintptr_t>(regs.ebp, -0x240), 0);
            const auto& target = Field<Vector>(regs.ebp, -0x80);
            const Vector goal = Field<Vector>(regs.ebp, -0x3C) - target;
            const float yaw = Field(camera, 728) - lastYaw;
            const bool isLevel = Field(camera, 732) == lastPitch;
            // Not in the first frame after a cutscene, which has a place of its own
            if (last == camera && frameCount - lastFrame == 1 && IsMouse())
            {
                auto& place = Field<Vector>(regs.ebp, -0x70);
                place = target + (place - target).Turned(yaw);
                if (!isLevel)
                {
                    const Vector step = goal - lastGoal.Turned(yaw);
                    place = place + step;
                    Field(camera, 352) += step.y;   // the height it has looked down from
                }
            }
            last = camera;
            lastFrame = frameCount;
            lastYaw = Field(camera, 728);
            lastPitch = Field(camera, 732);
            lastGoal = goal;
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
            InstallReading();
            InstallTurns();
            InstallFollowing();
            BindLiveSetting("MAIN.MouseSensitivity", fSensitivity);
        };
    }
} Mouse;
