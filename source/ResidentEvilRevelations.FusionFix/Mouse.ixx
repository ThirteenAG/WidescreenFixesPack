module;

#include <stdafx.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <intrin.h>
#include "FixSettings.hpp"
#include "Shared/DirectInputRawMouse.hpp"
#include "rawinput.hpp"

export module Mouse;

import ComVars;
import PlayerControls;

// Mouse look and aim. The game turns the mouse movement of a frame into a stick position: slow movements disappeared, fast
// ones reached the end of the stick, the turn depended on the frame rate, and standing still the turning animation turned
// the character, and the camera followed with a delay. Here every count turns the view by the same angle, the one of the
// game at 60 FPS, in the same frame.

namespace
{
    using namespace RevPlayer;

    enum Turn
    {
        Look,
        Aim
    };

    struct Vector
    {
        float x{};
        float y{};
    };

    GameRef<uintptr_t> pBindings;       // camera up, down, left and right at +0xA5C, 0 = the mouse
    const float* fDivisors{};           // counts for a full stick, for the ten steps of the game's mouse sensitivity
    SafetyHookInline shRegisterRawInputDevices{};
    std::atomic<float> fSensitivity{ 1.0f };
    Vector turn[2];                     // the turn by the mouse in this frame, as stick position x time step
    bool viewTurned[2]{};               // the mouse turned the view in this frame, sideways and up or down
    uintptr_t turningPlayer{};          // turns on the spot by the mouse: the animation only moves the legs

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

        // After the game's own read of the DirectInput mouse
        auto pattern = hook::pattern("80 7C 24 38 00 66 0F 6E 44 24 2C 0F 5B C0 F3 0F 59 87 9C 00 00 00");
        static auto ReadHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (!DirectInputRawMouse::Active())
                return;
            auto& state = *reinterpret_cast<DIMOUSESTATE2*>(regs.esp + 0x2C);
            const auto totals = DirectInputRawMouse::Take();
            state.lX = totals.x;
            state.lY = totals.y;
            state.lZ = totals.wheel;
            for (size_t i = 0; i < std::size(state.rgbButtons); ++i)
                state.rgbButtons[i] = ((totals.down | totals.pressed) & (1u << i)) ? 0x80 : 0;
        });
    }

    bool MouseTurnsX(float x)
    {
        return Field<int>(pBindings, x < 0.0f ? 0xA64 : 0xA68) == 0;
    }

    bool MouseTurnsY(float y)
    {
        return Field<int>(pBindings, y > 0.0f ? 0xA5C : 0xA60) == 0;
    }

    // The control of the player who uses the keyboard and mouse
    uintptr_t MouseControl()
    {
        const auto pad = pPad.get();
        const auto slot = Field<uint32_t>(pad, 0x870);
        const auto control = pad + 0x628 + slot * 0x90;
        return slot < 2 && Field<uint8_t>(pad, 0x882) && Field<int>(control, 16) == 6 ? control : 0;
    }

    Vector MouseMovement()
    {
        const auto mouse = pGameMouse.get();
        const auto scale = fSensitivity.load(std::memory_order_relaxed) / fDivisors[Field<int>(mouse, 0xB4)];
        auto x = static_cast<float>(Field<int>(mouse, 0x2C)) * scale;
        auto y = static_cast<float>(Field<int>(mouse, 0x30)) * -scale;
        const auto invert = Field<uint32_t>(mouse, 0xB8);
        if (!MouseTurnsX(x))
            x = 0.0f;
        else if (invert & 2)
            x = -x;
        if (!MouseTurnsY(y))
            y = 0.0f;
        else if (invert & 1)
            y = -y;
        return { x, y };
    }

    void AddMouse(uintptr_t player)
    {
        const auto base = Field<Vector>(player, 4416);
        const auto movement = Field<Vector>(player, 4408);
        const auto state = Lower(player);
        if (base.x != 0.0f || movement.x != 0.0f || movement.y != 0.0f || state < 1 || state > 5)
            turningPlayer = 0;

        turn[Look] = turn[Aim] = {};
        const auto control = Offline(player) ? MouseControl() : 0;
        const auto step = Field<float>(player, 28);
        if (!control || step <= 0.0f)
        {
            turningPlayer = 0;
            return;
        }

        const auto mouse = MouseMovement();
        viewTurned[0] = mouse.x != 0.0f;
        viewTurned[1] = mouse.y != 0.0f;
        const auto slowdown = Field<float>(control, 80);
        // The game's stick speeds, over its time step of 0.5 at 60 FPS; aiming as fast as the stick at a normal hand speed
        const auto aimSpeed = 0.5f * 6.0f * (slowdown > 0.0f ? 0.476f * (1.0f - slowdown) + 0.1f : 0.576f);
        const auto lookSpeed = Field<int>(player, 3848) == 4 ? aimSpeed / 1.2f : 0.5f * 8.0f;
        for (const auto kind : { Look, Aim })
        {
            const auto speed = kind == Look ? lookSpeed : aimSpeed;
            turn[kind] = { mouse.x * speed, mouse.y * speed };
            if (kind == Aim && (Field<uint32_t>(player, 3900) & 0x4000))
                continue;
            auto rate = Field<Vector>(player, 4416 + kind * sizeof(Vector));
            rate.x += turn[kind].x / step;
            rate.y += turn[kind].y / step;
            Write(player, 4416 + kind * sizeof(Vector), rate);
        }
    }

    // Take back the rotation of the turning animation (the last part of the character's rotation)
    void KeepRotation(uintptr_t player)
    {
        const auto x = Field<float>(player, 0x50), y = Field<float>(player, 0x54);
        const auto z = Field<float>(player, 0x58), w = Field<float>(player, 0x5C);
        const auto ax = -Field<float>(player, 0xD10), ay = -Field<float>(player, 0xD14);
        const auto az = -Field<float>(player, 0xD18), aw = Field<float>(player, 0xD1C);
        Write(player, 0x50, w * ax + x * aw + y * az - z * ay);
        Write(player, 0x54, w * ay - x * az + y * aw + z * ax);
        Write(player, 0x58, w * az + x * ay - y * ax + z * aw);
        Write(player, 0x5C, w * aw - x * ax - y * ay - z * az);
        Write(player, 0xD10, Vector{ 0.0f, 0.0f });
        Write(player, 0xD18, Vector{ 0.0f, 1.0f });
    }

    // The camera's last filter mixes the new view with the one it drew before, which delays every turn. Its old view is
    // turned along with the mouse, so that only the other movements of the camera are smoothed
    void TurnSmoothedView(uintptr_t filter)
    {
        static float lastYaw{};
        static float lastPitch{};

        struct Vector3
        {
            float x, y, z;
        };
        const auto eye = Field<Vector3>(filter, 208);
        const auto target = Field<Vector3>(filter, 240);
        const auto dx = target.x - eye.x, dz = target.z - eye.z;
        const auto yaw = std::atan2(dx, dz);
        const auto pitch = std::atan2(target.y - eye.y, std::hypot(dx, dz));
        const auto turnedX = std::exchange(viewTurned[0], false) ? yaw - lastYaw : 0.0f;
        const auto turnedY = std::exchange(viewTurned[1], false) ? pitch - lastPitch : 0.0f;
        lastYaw = yaw;
        lastPitch = pitch;
        if (turnedX == 0.0f && turnedY == 0.0f)
            return;

        auto oldEye = Field<Vector3>(filter, 32);
        auto oldTarget = Field<Vector3>(filter, 64);
        Vector3 direction{ oldTarget.x - oldEye.x, oldTarget.y - oldEye.y, oldTarget.z - oldEye.z };
        auto up = Field<Vector3>(filter, 48);

        const auto sinX = std::sin(turnedX), cosX = std::cos(turnedX);
        auto turnSideways = [&](Vector3& v)
        {
            v = { v.x * cosX + v.z * sinX, v.y, v.z * cosX - v.x * sinX };
        };
        const auto player = Field<Vector3>(filter, 480);
        oldEye = { oldEye.x - player.x, oldEye.y, oldEye.z - player.z };
        turnSideways(oldEye);
        oldEye.x += player.x;
        oldEye.z += player.z;
        turnSideways(direction);
        turnSideways(up);

        if (const auto length = std::hypot(direction.x, direction.z); length > 0.001f)
        {
            // Up and down around the axis to the side of the view
            const auto forwardX = direction.x / length, forwardZ = direction.z / length;
            const auto sinY = std::sin(turnedY), cosY = std::cos(turnedY);
            auto turnUpwards = [&](Vector3& v)
            {
                const auto forward = v.x * forwardX + v.z * forwardZ;
                const auto change = forward * cosY - v.y * sinY - forward;
                v = { v.x + forwardX * change, v.y * cosY + forward * sinY, v.z + forwardZ * change };
            };
            turnUpwards(direction);
            turnUpwards(up);
        }

        Write(filter, 32, oldEye);
        Write(filter, 48, up);
        Write(filter, 64, Vector3{ oldEye.x + direction.x, oldEye.y + direction.y, oldEye.z + direction.z });
    }

    void InstallCamera()
    {
        auto pattern = hook::pattern("8B 0D ? ? ? ? 8B 91 60 0A 00 00 F3 0F 10 46 30");
        pBindings.SetAddress(*pattern.get_first<uintptr_t*>(2));
        pattern = hook::pattern("8B 81 B4 00 00 00 D9 04 85 ? ? ? ? C3");
        fDivisors = *pattern.get_first<const float*>(9);

        // esi = the control. What the mouse did to the sticks, before the speeds and the sway of the hands are applied
        pattern = hook::pattern("8B 46 10 83 F8 04 0F 85 B4 00 00 00 8B 56 08 C1 EA 03 F6 C2 01");
        static auto StickHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (Field<int>(regs.esi, 16) != 6 || IsOnline(pSystem))
                return;
            for (const auto offset : { 48u, 56u })
            {
                if (MouseTurnsX(Field<float>(regs.esi, offset)))
                    Write(regs.esi, offset, 0.0f);
                if (MouseTurnsY(Field<float>(regs.esi, offset + 4)))
                    Write(regs.esi, offset + 4, 0.0f);
            }
        });

        // esi = the player, after the sticks and the run and aim buttons were read
        pattern = hook::pattern("88 86 51 11 00 00 8D 44 24");
        static auto PlayerInputHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
        {
            if (Local(regs.esi))
                AddMouse(regs.esi);
        });

        // esi = the filter, with the new view and the player's old position still in it
        pattern = hook::pattern("8B 4E 50 8B 81 38 01 00 00 8B D0 D1 EA 57 F6 C2 01 75 ? 32 C0 5F 5E 5B 8B E5 5D C2 04 00 C1 E8 13");
        static auto ViewFilterHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            TurnSmoothedView(regs.esi);
        });

        // xmm3 = the speed of the turning animation
        pattern = hook::pattern("F3 0F 59 C2 88 5C 24 37 F3 0F 11 5C 24 20");
        static auto AnimationSpeedHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            regs.xmm3.f32[0] = (std::min)(regs.xmm3.f32[0], 4.0f);
        });

        // On the spot the game drops the calculated turn (xmm0 = 0) and leaves it to the animation
        pattern = hook::pattern("F3 0F 11 44 24 5C 0F 86 8A 00 00 00 80 BE 51 11 00 00");
        static auto TurnOnTheSpotHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            const auto kind = Field<uint8_t>(regs.esi, 4433) ? Aim : Look;
            if (Local(regs.esi) && turn[kind].x != 0.0f)
                turningPlayer = regs.esi;
            if (turningPlayer == regs.esi)
                regs.xmm0.f32[0] = *reinterpret_cast<const float*>(regs.esp + 0x5C);
        });
        pattern = hook::pattern("83 BE B0 02 00 00 00 74 ? F7 86 DC 02 00 00 00 02 00 00 75");
        static auto AnimationMoveHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (regs.esi == turningPlayer)
                KeepRotation(regs.esi);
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
            RevPlayer::Init();
            // The window thread empties its message queue in one go; a fast mouse (8 kHz) keeps the queue filled
            MessagePumpGuard::Install(GetModuleHandleW(nullptr));
            if (FixSettings().Bool("MAIN.RawInputMouse"))
                InstallRawInput();
            InstallCamera();
            auto apply = []()
            {
                fSensitivity.store(std::strtof(FixSettings().Get("MAIN.MouseSensitivity").c_str(), nullptr), std::memory_order_relaxed);
            };
            FixSettings().OnChange("MAIN.MouseSensitivity", apply);
            apply();
        };
    }
} Mouse;
