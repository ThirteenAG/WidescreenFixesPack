module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <algorithm>
#include <cmath>

export module FollowCamera;

import ComVars;

// MAIN.FollowCamera (live): with a controller, the view turns after a player who walks to the side, so he goes around a
// corner or in a circle with the left stick alone.
//
// Each frame the player's camera (uCameraQFPS) adds the look input to its direction: +0x294 is its angle in the world,
// in radians, which grows to the left. The turn is added there, so the game's own limits, walls and smoothing apply to
// it. The camera notes whether the player or a script turned the view in this frame: then it is left alone. It also is
// in every other view than the one behind a walking player. The hook is only in place while the setting is on.

namespace
{
    SafetyHookMid FollowHook;

    constexpr float TurnSpeed = 1.3f;       // radians per second when walking to the side
    constexpr float Response = 6.0f;        // how quickly the view gets to that speed
    constexpr float FramesPerSecond = 60.0f;    // the unit of the game's frame time

    constexpr int32_t Walking = 4;          // the player's action, at any speed of the stick
    constexpr uint32_t Aiming = 4;          // of the player's flags

    float TurnRate[LocalPlayers];           // of each player's view, in radians per second

    template <class T>
    T& Field(uintptr_t object, size_t offset)
    {
        return *(T*)(object + offset);
    }

    // The game still turns the view behind the player, as it does after a sprint. Its own flag can stay set for good: it
    // also waits for the height of the sprint's view, which the normal view holds at 0, and for a direction of half a
    // turn, where the angle is 180 degrees on one side and -180 on the other. So only the direction counts here, and a
    // view that has it is left to the player's walk
    bool TurnsBehindPlayer(uintptr_t camera)
    {
        constexpr uint32_t Sideways = 1;
        constexpr float Arrived = 0.01f;        // radians, the game's own limit
        constexpr float FullTurn = 2.0f * 3.14159265358979323846f;

        if (!Field<bool>(camera, 0x31B))
            return false;
        if (Field<uint32_t>(camera, 0x31C))     // asked for in this frame, the direction is not known yet
            return true;
        auto& parts = Field<uint32_t>(camera, 0x320);
        if (!(parts & Sideways))
            return false;
        if (std::fabs(std::remainder(Field<float>(camera, 0x294) - Field<float>(camera, 0x328), FullTurn)) >= Arrived)
            return true;
        parts &= ~Sideways;
        return false;
    }

    void Follow(uintptr_t camera, uintptr_t player, int32_t state, bool untouched, float time)
    {
        constexpr float Radians = 3.14159265358979323846f / 180.0f;

        const auto controls = Field<uintptr_t>(player, 0x4E50);
        if (!controls)
            return;
        const auto index = Field<uint32_t>(controls, 0xCEC);
        if (index >= LocalPlayers)
            return;

        auto& rate = TurnRate[index];
        const bool follows = untouched && state == 0 && !TurnsBehindPlayer(camera) &&
            Field<int32_t>(player, 0xF58) == Walking && Field<float>(controls, 0xEAC) > 0.0f && !(Field<uint32_t>(player, 0x4E68) & Aiming) && !UsesMouseAndKeyboard(index);
        if (!follows)
        {
            rate = 0.0f;
            return;
        }
        // The left stick: its direction in degrees from straight ahead, to the left, and how far it is tilted
        const float wanted = TurnSpeed * std::sin(Field<float>(controls, 0xEA4) * Radians) * std::min(Field<float>(controls, 0xEAC), 1.0f);
        rate = std::lerp(wanted, rate, std::exp(-Response * time));
        Field<float>(camera, 0x294) += rate * time;
    }

    void Apply()
    {
        const bool follow = FixSettings().Int("MAIN.FollowCamera") != 0;
        (void)(follow ? FollowHook.enable() : FollowHook.disable());
    }
}

class FollowCamera
{
public:
    FollowCamera()
    {
        WFP::onInitEvent() += []()
        {
            // uCameraQFPS (esi), the look input is added. Arguments: the player, the state of his camera (0 = normal) and
            // the frame time. On the stack: nothing turned the view sideways in this frame
            auto pattern = hook::pattern("F3 0F 10 86 90 02 00 00 F3 0F 10 0D ? ? ? ? 0F 2F C8 77 0D F3 0F 10 0D");
            FollowHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Follow(regs.esi, *(uintptr_t*)(regs.ebp + 0x08), *(int8_t*)(regs.ebp + 0x14), *(bool*)(regs.esp + 0x18),
                    *(float*)(regs.ebp + 0x1C) / FramesPerSecond);
            }, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("MAIN.FollowCamera", [] { Apply(); });
        };
    }
} FollowCamera;
