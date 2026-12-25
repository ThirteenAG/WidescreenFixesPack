module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module MouseSmoothing;

// MAIN.MouseSmoothing (live): the player's camera moves toward its new position over several frames.
//
// The controller of a camera (esi) has an object at +0x380 that keeps a part of the remaining way each frame:
// +0x5D0 is that part for the position. With +0x533 set, which is only so for the normal player camera, the rotation
// around the player is smoothed separately with a part of its own at +0x5C0. With the setting off both are cleared for a
// player on mouse and keyboard, which puts the camera on its new position at once; controllers keep the smoothing.
// The hook is only in place while the setting is off.

namespace
{
    SafetyHookMid SmoothingHook;
    GameRef<uintptr_t> pInput; // the device each player uses at +0x364: 0x10000 mouse and keyboard, else the pad's bit

    bool Skipped[2]; // the last frame of each player's camera had no smoothing

    void SkipSmoothing(uintptr_t camera)
    {
        constexpr uint32_t MouseAndKeyboard = 0x10000;
        constexpr float RotationPart = 0.7f;

        auto& smoothRotation = *(bool*)(camera + 0x533);
        if (!smoothRotation)
            return;
        const auto controls = *(uintptr_t*)(*(uintptr_t*)(camera + 0x80) + 0x4E50);
        if (!controls)
            return;
        const auto index = *(uint32_t*)(controls + 0xCEC);
        if (index >= std::size(Skipped))
            return;

        if (*(uint32_t*)(pInput.get() + 0x364 + index * 4) == MouseAndKeyboard)
        {
            smoothRotation = false;
            *(float*)(camera + 0x5D0) = 0.0f;
            Skipped[index] = true;
        }
        else if (std::exchange(Skipped[index], false))
        {
            // Without the rotation's own smoothing the game sets its part to 0.9, which takes seconds to settle again
            *(float*)(camera + 0x5C0) = RotationPart;
        }
    }

    void Apply()
    {
        const bool smooth = FixSettings().Int("MAIN.MouseSmoothing") != 0;
        (void)(smooth ? SmoothingHook.disable() : SmoothingHook.enable());
    }
}

class MouseSmoothing
{
public:
    MouseSmoothing()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("8B 47 0C 8B 0D ? ? ? ? 50 E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 8B CE E8 ? ? ? ? 80 B8 04 08 00 00 00");
            pInput.SetAddress(*pattern.get_first<uintptr_t*>(5));

            // uCameraCtrl_Move, before the smoothing; +0x80 is the player
            pattern = hook::pattern("8B 50 54 83 EC 08 F3 0F 11 44 24 04 F3 0F 10 45 08 8D 8E 80 03 00 00");
            SmoothingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                SkipSmoothing(regs.esi);
            }, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("MAIN.MouseSmoothing", [] { Apply(); });
        };
    }
} MouseSmoothing;
