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
// Each frame the player's camera (uCameraQFPS) adds the look input to its direction: +0x21DC is its angle in the world,
// in radians, which grows to the left. The turn is added there, so the game's own limits, walls and smoothing apply to
// it. The camera notes whether the player or a script turned the view in this frame: then it is left alone. It also is
// in every other view than the one behind a walking player. The hook is only in place while the setting is on.

namespace
{
    SafetyHookMid FollowHook;

    constexpr float TurnSpeed = 1.3f;       // radians per second when walking to the side
    constexpr float Response = 6.0f;        // how quickly the view gets to that speed
    constexpr float FramesPerSecond = 60.0f;    // the unit of the game's frame time

    constexpr size_t LocalPlayers = 2;
    constexpr int32_t Walking = 3;          // the player's action, also when running
    constexpr int32_t WalkingCrouched = 4;
    constexpr int32_t NormalView = 0;       // the state of his view
    constexpr int32_t CrouchedView = 3;
    constexpr uint32_t Aiming = 4;          // of the player's flags

    float TurnRate[LocalPlayers];           // of each player's view, in radians per second

    template <class T>
    T& Field(uintptr_t object, size_t offset)
    {
        return *(T*)(object + offset);
    }

    // The game still turns the view behind the player. Its own flag can stay set for longer: it also waits for the
    // height of the view, and never ends at half a turn, where the angle is 180 degrees on one side and -180 on the
    // other. So only the direction counts here, and a view that has it is left to the player's walk
    bool TurnsBehindPlayer(uintptr_t camera)
    {
        constexpr uint32_t Sideways = 1;
        constexpr float Arrived = 0.01f;        // radians, the game's own limit
        constexpr float FullTurn = 2.0f * 3.14159265358979323846f;

        if (!Field<bool>(camera, 0x2146))
            return false;
        if (Field<uint32_t>(camera, 0x2148))    // asked for in this frame, the direction is not known yet
            return true;
        auto& parts = Field<uint32_t>(camera, 0x214C);
        if (!(parts & Sideways))
            return false;
        if (std::fabs(std::remainder(Field<float>(camera, 0x21DC) - Field<float>(camera, 0x2154), FullTurn)) >= Arrived)
            return true;
        parts &= ~Sideways;
        return false;
    }

    void Follow(uintptr_t camera, uintptr_t player, int32_t state, bool untouched, float time)
    {
        constexpr float Radians = 3.14159265358979323846f / 180.0f;

        const auto control = Field<uintptr_t>(player, 0x78E0);
        const auto input = control ? Field<uintptr_t>(control, 0x4C0) : 0;
        if (!input)
            return;
        const auto index = Field<uint8_t>(player, 0x790C);
        if (index >= LocalPlayers)
            return;
        // The left stick: its direction in degrees from straight ahead, to the left, and how far it is tilted
        const float angle = Field<float>(input, 0xA1C), tilt = Field<float>(input, 0xA24);
        const auto action = Field<int32_t>(player, 0x1A54);
        auto& rate = TurnRate[index];
        const bool follows = untouched && !TurnsBehindPlayer(camera) &&
            ((action == Walking && state == NormalView) || (action == WalkingCrouched && state == CrouchedView)) && tilt > 0.0f &&
            !(Field<uint32_t>(player, 0x78E8) & Aiming) && !UsesMouseAndKeyboard();
        if (!follows)
        {
            rate = 0.0f;
            return;
        }
        const float wanted = TurnSpeed * std::sin(angle * Radians) * std::min(tilt, 1.0f);
        rate = std::lerp(wanted, rate, std::exp(-Response * time));
        Field<float>(camera, 0x21DC) += rate * time;
    }
}

class FollowCamera
{
public:
    FollowCamera()
    {
        WFP::onInitEvent() += []()
        {
            // uCameraQFPS (esi), the look input is added. Arguments: the player, the settings of his view (+0x24 is its
            // state) and the frame time. On the stack: nothing turned the view sideways in this frame
            auto pattern = hook::pattern("F3 0F 10 8E D8 21 00 00 F3 0F 10 05 ? ? ? ? 0F 2F C1 76 0C");
            FollowHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Follow(regs.esi, *(uintptr_t*)(regs.ebp + 0x08), *(int32_t*)(*(uintptr_t*)(regs.ebp + 0x0C) + 0x24),
                    *(bool*)(regs.esp + 0x18), *(float*)(regs.ebp + 0x10) / FramesPerSecond);
            }, SafetyHookMid::StartDisabled);

            BindLiveInt("MAIN.FollowCamera", [](int value)
            {
                (void)(value ? FollowHook.enable() : FollowHook.disable());
            });
        };
    }
} FollowCamera;
