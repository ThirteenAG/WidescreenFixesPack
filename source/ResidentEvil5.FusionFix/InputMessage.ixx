module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module InputMessage;

// MAIN.InputChangeMessage (live): the message at the top left when the input device changes ("Control scheme changed to
// controller." and the keyboard/mouse one).
//
// The pad system notes the device in use every frame (sPad +0x5F0: 1 controller, 0 mouse and keyboard). When it
// differs from the one shown last, a timer is set to 3 seconds, and while the timer runs the pad system draws the
// message and counts the timer down. With the setting off the draw is skipped and the timer still runs out, so the
// device change itself (button prompts, controls) stays as it was. The hook is only in place while the setting is off.

namespace
{
    SafetyHookMid DrawHook;
    uintptr_t CountDown = 0; // the timer's count down after the draw

    void Apply()
    {
        const bool shown = FixSettings().Int("MAIN.InputChangeMessage") != 0;
        (void)(shown ? DrawHook.disable() : DrawHook.enable());
    }
}

export namespace InputMessage
{
    void Init()
    {
        // While the timer runs: the message's place and text, its draw, then the count down (the jump to it skips the
        // draw when the view has no camera)
        auto pattern = hook::pattern("F3 0F 10 87 F8 05 00 00 0F 2F 05 ? ? ? ? 0F 86 ? ? ? ? 8B 0D ? ? ? ? 33 F6 E8 ? ? ? ? 85 C0 74 1E 0F B6 88 ? ? ? ? 51 8B 0D ? ? ? ? E8 ? ? ? ? 8B F0 83 FE FF 0F 84");
        CountDown = injector::ReadRelativeOffset(pattern.get_first(64), 4, true).as_int();
        DrawHook = safetyhook::create_mid(pattern.get_first(21), [](SafetyHookContext& regs)
        {
            regs.eip = CountDown;
        }, SafetyHookMid::StartDisabled);

        Apply();
        FixSettings().OnChange("MAIN.InputChangeMessage", [] { Apply(); });
    }
}
