module;

#include "stdafx.h"
#include <Xinput.h>

export module Gamepad;

import Engine;

// The game takes the dead zones recommended for the sticks as the sides of a square and leaves out its whole diagonal:
// more than a third of the way did nothing. The recommended radius is used instead, and the rest of the way still
// goes from nothing to full speed.

class Gamepad
{
public:
    Gamepad()
    {
        WFP::onInitEvent() += []()
        {
            auto left = hook::pattern("F3 0F 5C 3D ? ? ? ? 0F 2F FE 73 ? 0F 28 FE F3 0F 59 3D");
            auto right = hook::pattern("F3 44 0F 5C 05 ? ? ? ? 44 0F 2F C6 73 ? 44 0F 28 C6 F3 44 0F 59 05");

            auto set = [](void* offset, void* scale, float zone)
            {
                constexpr float FullTilt = 32767.0f;
                zone /= FullTilt;
                injector::WriteMemory(Engine::Operand<float>(offset), zone, true);
                injector::WriteMemory(Engine::Operand<float>(scale), 1.0f / (1.0f - zone), true);
            };
            set(left.get_first(4), left.get_first(20), XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            set(right.get_first(5), right.get_first(24), XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
        };
    }
} Gamepad;
