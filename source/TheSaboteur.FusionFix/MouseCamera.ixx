module;

#include <stdafx.h>
#include "RuntimeBridge.hpp"
#include "Timing.hpp"
#include <algorithm>
#include <cmath>

export module MouseCamera;

import ComVars;

// The game treats mouse movement as a stick: it filters it, multiplies it by the frame time and lets the camera follow
// over a quarter of a second. Here every movement turns the camera by its full angle in the frame it arrives.
namespace MouseTurn
{
    struct Angles
    {
        float Yaw = 0.0f;
        float Pitch = 0.0f;
    };

    static float AxisFrameTime = 0.0f; // the frame time the mouse axes were scaled with
    static bool Moved = false;         // the mouse moved in this frame
    static bool MovedBefore = false;   // the mouse moved in the previous frame
    static bool PlayerSeat = false;    // the vehicle that is being updated is the one the player sits in
    static float AxisX = 0.0f;         // this frame's movement, as the game's stick value
    static float AxisY = 0.0f;
    static Angles Pending;             // turned by the player's update, not yet shown by the camera
    static Angles Frame;               // turned by the camera in this frame
    static double AxisScale = 0.04;
    static float* PreviousX = nullptr;
    static float* PreviousY = nullptr;

    static SafetyHookInline TurnPlayerHook;
    static SafetyHookInline TurnSeatHook;
    static SafetyHookInline UpdateCameraHook;

    static float Difference(float to, float from)
    {
        return std::remainder(to - from, 6.283185307f);
    }

    static float Heading(const float* axis)
    {
        return std::atan2(axis[0], axis[2]);
    }

    static float Elevation(const float* axis)
    {
        return std::asin(std::clamp(axis[1] / std::hypot(axis[0], axis[1], axis[2]), -1.0f, 1.0f));
    }

    static void UseFrameTime(float& x, float& y, float frameTime)
    {
        if (!Moved || frameTime <= 0.0f)
            return;
        x *= AxisFrameTime / frameTime;
        y *= AxisFrameTime / frameTime;
    }

    static void __fastcall TurnPlayer(uintptr_t player, void*, float x, float y, float frameTime)
    {
        const auto& pitch = *reinterpret_cast<float*>(player + 4180);
        const auto facing = reinterpret_cast<const float*>(player + 4184);
        const auto oldPitch = pitch;
        const auto oldYaw = Heading(facing);
        UseFrameTime(x, y, frameTime);
        TurnPlayerHook.thiscall<void>(player, x, y, frameTime);
        if (Moved)
        {
            Pending.Yaw += Difference(Heading(facing), oldYaw);
            Pending.Pitch += Difference(pitch, oldPitch);
        }
    }

    // The camera of a vehicle or a mounted gun. The game runs this for everybody who sits in one.
    static void __fastcall TurnSeat(uintptr_t seat, void*, float frameTime, float yawSpeed, float pitchSpeed)
    {
        const auto& yaw = *reinterpret_cast<float*>(seat + 436);
        const auto& pitch = *reinterpret_cast<float*>(seat + 432);
        const auto oldYaw = yaw;
        const auto oldPitch = pitch;
        PlayerSeat = false;
        TurnSeatHook.thiscall<void>(seat, frameTime, yawSpeed, pitchSpeed);
        if (PlayerSeat && Moved)
        {
            Pending.Yaw += Difference(yaw, oldYaw);
            Pending.Pitch += Difference(pitch, oldPitch);
        }
    }

    static void __fastcall UpdateCamera(void* camera, void*, float frameTime)
    {
        Frame = Pending;
        Pending = {};
        UpdateCameraHook.thiscall<void>(camera, frameTime);
    }

    // Moves the shown angle along with the mouse, but never past the angle the game aims for (its own limits stay).
    static float Advance(float current, float target, float turn)
    {
        const auto rest = Difference(target, current);
        return turn > 0.0f ? std::clamp(rest, 0.0f, turn) : std::clamp(rest, turn, 0.0f);
    }

    static void TurnCamera(float* current, const float* target)
    {
        if (Frame.Pitch != 0.0f)
        {
            const auto turn = Advance(Elevation(current + 8), Elevation(target + 8), Frame.Pitch);
            const auto s = std::sin(turn);
            const auto c = std::cos(turn);
            for (int i = 0; i < 3; ++i)
            {
                const auto up = current[4 + i];
                const auto at = current[8 + i];
                current[4 + i] = up * c - at * s;
                current[8 + i] = at * c + up * s;
            }
        }
        if (Frame.Yaw != 0.0f)
        {
            const auto turn = Advance(Heading(current + 8), Heading(target + 8), Frame.Yaw);
            const auto s = std::sin(turn);
            const auto c = std::cos(turn);
            for (int i = 0; i < 12; i += 4)
            {
                const auto x = current[i];
                const auto z = current[i + 2];
                current[i] = x * c + z * s;
                current[i + 2] = z * c - x * s;
            }
        }
    }
}

class MouseCamera
{
public:
    MouseCamera()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("D9 86 2C 02 00 00 DD 05 ? ? ? ? DC C9");
            injector::WriteMemory<double*>(pattern.get_first<double*>(8), &MouseTurn::AxisScale, true);
            static auto MouseAxesHook = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
            {
                MouseTurn::AxisFrameTime = *reinterpret_cast<float*>(regs.esp + 0x18);
                MouseTurn::AxisScale = SaboteurTiming::MouseScale(MouseTurn::AxisFrameTime);
            });
            static auto MouseMovedHook = safetyhook::create_mid(pattern.get_first(52), [](SafetyHookContext& regs)
            {
                MouseTurn::MovedBefore = MouseTurn::Moved;
                MouseTurn::AxisX = *reinterpret_cast<float*>(regs.esi + 0x1AA0);
                MouseTurn::AxisY = *reinterpret_cast<float*>(regs.esi + 0x1AA4);
                MouseTurn::Moved = MouseTurn::AxisX != 0.0f || MouseTurn::AxisY != 0.0f;
            });

            // Each axis keeps a tenth of its previous value. That stays for the stick.
            pattern = hook::pattern("F6 05 ? ? ? ? 08 D9 47 10 D9 05 ? ? ? ? D9 C0 DE EA D9 05 ? ? ? ? D9 C0 DE CB D9 CA DE C1 D9 5C 24 24 D9 44 24 24 D9 57 10 D9 47 0C D9 05");
            MouseTurn::PreviousX = *pattern.get_first<float*>(12);
            MouseTurn::PreviousY = *pattern.get_first<float*>(50);
            static auto AxisFilterHook = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
            {
                if (MouseTurn::Moved || MouseTurn::MovedBefore)
                {
                    *MouseTurn::PreviousX = *reinterpret_cast<float*>(regs.edi + 0x10);
                    *MouseTurn::PreviousY = *reinterpret_cast<float*>(regs.edi + 0x0C);
                }
            });

            // The first used control decides which device the game listens to. A stick that doesn't rest exactly in its center
            // kept the controller selected all the time, and then the mouse hardly turned the camera.
            pattern = hook::pattern("84 DB 75 10 38 9E 18 22 00 00 75 08 B3 01 88 96 5C 30 00 00");
            static auto SkipDevice = reinterpret_cast<uintptr_t>(pattern.get_first(20));
            static auto SelectDeviceHook = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext& regs)
            {
                static constexpr uint8_t MouseAndKeyboard = 0;
                static constexpr uint8_t FirstController = 2;
                static constexpr float StickRest = 0.25f;
                const auto device = static_cast<uint8_t>(regs.edx);
                if (device < FirstController)
                    return;
                if (MouseTurn::Moved)
                {
                    *reinterpret_cast<uint8_t*>(regs.esi + 0x305C) = MouseAndKeyboard;
                    regs.ebx = (regs.ebx & ~0xFFu) | 1u;
                    regs.eip = SkipDevice;
                    return;
                }
                const auto control = *reinterpret_cast<uint16_t*>(regs.edi);
                const auto controls = regs.esi + ((control >> 8) == 0 ? 0x2234 : 0x15E4);
                if (*reinterpret_cast<float*>(controls + (control & 0xFF) * 20) < StickRest)
                    regs.eip = SkipDevice;
            });

            pattern = hook::pattern("D9 44 24 04 83 EC 0C D9 C0 56 DA E9 8B F1");
            MouseTurn::TurnPlayerHook = safetyhook::create_inline(pattern.get_first(), MouseTurn::TurnPlayer);

            pattern = hook::pattern("83 EC 08 53 55 56 8B F1 8B 06 8B 50 14 57 32 DB FF D2 8B F8 A1");
            static auto Player = *pattern.get_first<uintptr_t*>(21);
            MouseTurn::TurnSeatHook = safetyhook::create_inline(pattern.get_first(), MouseTurn::TurnSeat);

            // Only reached for the player. The seat may be updated before or after the input was passed on to it, so a movement
            // could be used twice or not at all. Here it takes the movement of this frame.
            pattern = hook::pattern("8B 06 8B 40 74 8D 4C 24 14 51 8D 54 24 14 52 8B CE FF D0 84 DB");
            static auto PlayerSeatHook = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
            {
                MouseTurn::PlayerSeat = true;
                if (!MouseTurn::Moved && !MouseTurn::MovedBefore)
                    return;
                const auto frameTime = *reinterpret_cast<float*>(regs.esp + 0x1C);
                const auto inverted = *reinterpret_cast<uint8_t*>(*Player + 0x16C4) != 0;
                auto yawSpeed = -MouseTurn::AxisX;
                auto pitchSpeed = inverted ? MouseTurn::AxisY : -MouseTurn::AxisY;
                MouseTurn::UseFrameTime(yawSpeed, pitchSpeed, frameTime);
                *reinterpret_cast<float*>(regs.esp + 0x20) = yawSpeed;
                *reinterpret_cast<float*>(regs.esp + 0x24) = pitchSpeed;
            });

            pattern = hook::pattern("55 8B EC 83 EC 54 89 4D AC 8B 45 AC D9 80 04 12 00 00");
            MouseTurn::UpdateCameraHook = safetyhook::create_inline(pattern.get_first(), MouseTurn::UpdateCamera);

            // The two places where the shown direction (ebx) follows the wanted one (first argument on the stack).
            pattern = hook::pattern("8D 9E 90 00 00 00 53 E8");
            auto turnCamera = [](SafetyHookContext& regs)
            {
                MouseTurn::TurnCamera(reinterpret_cast<float*>(regs.ebx), *reinterpret_cast<const float**>(regs.esp));
            };
            static auto BlendedCameraHook = safetyhook::create_mid(pattern.count(2).get(0).get<void>(6), turnCamera);
            static auto CameraHook = safetyhook::create_mid(pattern.count(2).get(1).get<void>(6), turnCamera);
        };
    }
} MouseCamera;
