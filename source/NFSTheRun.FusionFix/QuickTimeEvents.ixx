module;

#include <stdafx.h>
#ifdef DEBUG
#include "overlay/Overlay.hpp"
#endif

export module QuickTimeEvents;

import Options;

// Debug builds: a switch in the developer overlay that passes every quick time event. While a prompt is on screen, its
// button is added to the buttons the scene's animation reads from the player, the way the prompt asks for it: held
// down, or pressed and let go again and again, so presses and mashing count at any frame rate and with any device.
#ifdef DEBUG
namespace
{
    constexpr uint32_t PromptIconKey = 0x4D829886;      // UI data: icon of the prompt on screen, empty when none

    // The prompt's button and how it's to be used, as the HUD shows them
    enum PromptButton { ButtonA = 1, ButtonB = 2, ButtonLT = 16, ButtonRT = 17, ButtonX = 26, ButtonY = 27, ButtonLTRT = 28 };
    enum PromptAction { Mash = 0, Press = 1, Hold = 2 };

    bool bComplete = false;
    std::atomic<int> nButton{ 0 };
    std::atomic<int> nAction{ 0 };

    // The buttons of the scene's animation
    uint32_t AnimationButtons(int button)
    {
        switch (button)
        {
            case ButtonA: return 0x10;
            case ButtonB: return 0x80;
            case ButtonX: return 0x40;
            case ButtonY: return 0x20;
            case ButtonLT: return 0x4000;
            case ButtonRT: return 0x8000;
            case ButtonLTRT: return 0x4000 | 0x8000;
            default: return 0;
        }
    }
}
#endif

class QuickTimeEvents
{
public:
    QuickTimeEvents()
    {
#ifdef DEBUG
        WFP::onInitEvent() += []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Quick time events", [](asi_overlay::OverlayUI& ui)
            {
                ui.Toggle("Complete quick time events", bComplete, "Presses, holds and mashes the button of every prompt");
            });

            // HUD: a prompt is shown (id, button, action, ...)
            auto show = hook::pattern("55 8B EC 83 E4 F0 51 8B 45 18 53 56 57 8B F9 8B 4D 08 50 51 8B CF E8");
            static auto ShowPromptHook = safetyhook::create_mid(show.get_first(), [](SafetyHookContext& regs)
            {
                const int button = *(int*)(regs.esp + 8);
                if (AnimationButtons(button))
                {
                    nButton = button;
                    nAction = *(int*)(regs.esp + 12);
                }
            });

            // The player's buttons, sticks and triggers for the scene's animation; the buttons are a mask on the stack
            auto buttons = hook::pattern("8D 4C 24 18 51 8B 8E 50 01 00 00 E8 ? ? ? ? 8B CB E8");
            static auto ButtonsHook = safetyhook::create_mid(buttons.get_first(), [](SafetyHookContext& regs)
            {
                if (!bComplete)
                    return;
                std::string shown;
                if (!GameUI::GetString(PromptIconKey, shown) || shown.empty())
                    return;

                // Held for a hold; otherwise down and up again every 50 ms, longer than an update at 30 frames per
                // second, so every update in between sees the change
                bool down = nAction == Hold;
                if (!down)
                    down = (GetTickCount64() / 50) % 2 == 0;
                if (down)
                    *(uint32_t*)(regs.esp + 0x18) |= AnimationButtons(nButton);
            });
        };
#endif
    }
} QuickTimeEvents;
