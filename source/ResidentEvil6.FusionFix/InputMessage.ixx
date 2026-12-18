module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module InputMessage;

// MAIN.InputChangeMessage (live): the message in the middle of the screen when the input device changes ("Input device
// has been changed to mouse and keyboard mode." and the controller one).
//
// The input update notes the device in use (+0x364: 0x10000 mouse and keyboard, else the pad's bit). When it changes,
// a timer (+0x358) is set to 2 seconds, and while the timer runs the update counts it down and draws the message
// (mes_system 383 or 384). With the setting off the draw is skipped after the count down, so the device change itself
// (button prompts, controls) stays as it was. The hook is only in place while the setting is off.

namespace
{
    SafetyHookMid DrawHook;
    uintptr_t AfterDraw = 0; // where the update goes on when the timer has run out

    void Apply()
    {
        const bool shown = FixSettings().Int("MAIN.InputChangeMessage") != 0;
        (void)(shown ? DrawHook.disable() : DrawHook.enable());
    }
}

class InputMessage
{
public:
    InputMessage()
    {
        WFP::onInitEvent() += []()
        {
            // The timer: the jump past the message when it has run out, its count down, then the message's draw
            auto pattern = hook::pattern("F3 0F 10 81 58 03 00 00 33 F6 0F 2F C1 8D 7E 01 0F 86 ? ? ? ? 8B 15 ? ? ? ? F3 0F 5C 82 34 02 01 00 8B C1 F3 0F 11 80 58 03 00 00");
            AfterDraw = injector::ReadRelativeOffset(pattern.get_first(18), 4, true).as_int();
            DrawHook = safetyhook::create_mid(pattern.get_first(46), [](SafetyHookContext& regs)
            {
                regs.eip = AfterDraw;
            }, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("MAIN.InputChangeMessage", [] { Apply(); });
        };
    }
} InputMessage;
