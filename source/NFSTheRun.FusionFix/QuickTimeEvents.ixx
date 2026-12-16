module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module QuickTimeEvents;

import ComVars;
import Options;

// Automatic quick time events: the scenes out of the car play out by themselves like cutscenes. While a prompt is on
// screen, its button is added to the buttons the scene's animation reads from the player, the way the prompt asks for
// it: held down, or pressed and let go again and again, so presses and mashing count at any frame rate and with any
// device. Prompts with the stick get a direction too. The prompts and the objective and goal texts of these scenes are
// left out; their slow motion stays, as in cutscenes.
// The setting is taken over while a level loads, so it never changes in the middle of a scene.
namespace
{
    constexpr uint32_t PromptIconKey = 0x4D829886;      // UI data: icon of the prompt on screen, empty when none
    constexpr float OffScreen = -10000.0f;

    // The prompt's button and how it's to be used, as the HUD shows them
    enum PromptButton { ButtonA = 1, ButtonB = 2, ButtonLT = 16, ButtonRT = 17, ButtonX = 26, ButtonY = 27, ButtonLTRT = 28, ButtonStickA = 29, ButtonStickX = 30 };
    enum PromptAction { Mash = 0, Press = 1, Hold = 2 };

    // Directions of the scene's animation, as the stick sets them
    enum Direction : uint32_t { None = 0, Up = 1, Right = 8 };

    // The challenge (a part of a stage's event) being played, and its kind
    constexpr int StoryGame = 2;
    constexpr int OutOfCar = 3;
    uintptr_t* pGameFlow = nullptr;     // + 4: the kind of game
    uintptr_t* pStoryMode = nullptr;    // + 0x10: the challenge
    constexpr size_t ChallengeKind = 0x28;

    bool bWanted = false;       // the setting
    bool bActive = false;       // in effect since the last level was loaded

    std::atomic<int> nButton{ 0 };
    std::atomic<int> nAction{ 0 };
    std::atomic<uint32_t> nDirection{ None };
    std::atomic<int> nStickPrompts{ 0 };

    SafetyHookMid ShowPromptHook;
    SafetyHookMid ObjectiveHook;
    SafetyHookMid ObjectiveTextHook;
    SafetyHookInline XpMessageHook;
    SafetyHookMid PlayerInputHook;
    uintptr_t ObjectiveTextSkip = 0;

    uintptr_t Challenge()
    {
        const auto flow = *pGameFlow;
        const auto story = *pStoryMode;
        if (!flow || !story || *(int*)(flow + 4) != StoryGame)
            return 0;
        return *(uintptr_t*)(story + 0x10);
    }

    // Quick time event scenes: the challenges out of the car
    bool InScene()
    {
        const auto challenge = Challenge();
        return challenge && *(int*)(challenge + ChallengeKind) == OutOfCar;
    }

    // The buttons of the scene's animation
    uint32_t AnimationButtons(int button)
    {
        switch (button)
        {
            case ButtonA: case ButtonStickA: return 0x20;
            case ButtonB: return 0x80;
            case ButtonX: case ButtonStickX: return 0x40;
            case ButtonY: return 0x10;
            case ButtonLT: return 0x4000;
            case ButtonRT: return 0x8000;
            case ButtonLTRT: return 0x4000 | 0x8000;
            default: return 0;
        }
    }

    // HUD: a prompt is shown (esp + 4 id, + 8 button, + 0xC action, + 0x18 and + 0x1C position)
    void ShowPrompt(SafetyHookContext& regs)
    {
        // Prompts are only shown in these scenes
        if (!fb::Vehicle::bHasControl)
        {
            *(float*)(regs.esp + 0x18) = OffScreen;
            *(float*)(regs.esp + 0x1C) = OffScreen;
        }

        const int button = *(int*)(regs.esp + 8);
        if (!AnimationButtons(button))
            return;
        nButton = button;
        nAction = *(int*)(regs.esp + 12);

        // The stick prompts of a challenge: the first one up (the seatbelt), the next ones right (the window)
        if (button == ButtonStickA || button == ButtonStickX)
            nDirection = nStickPrompts++ == 0 ? Up : Right;
        else
            nDirection = None;
    }

    // A challenge starts with its objective (esi = the challenge)
    void Objective(SafetyHookContext& regs)
    {
        nStickPrompts = 0;
        if (regs.esi && *(int*)(regs.esi + ChallengeKind) == OutOfCar)
            regs.esi = 0;
    }

    // HUD prompt entity shown with a text: the objective of the scene
    void ObjectiveText(SafetyHookContext& regs)
    {
        if (InScene())
            regs.eip = ObjectiveTextSkip;
    }

    // The XP of a goal with its name ("Escaped") as a message; the XP is given anyway
    int __stdcall XpMessage(void* name, int xp)
    {
        if (InScene())
            return 0;
        return XpMessageHook.stdcall<int>(name, xp);
    }

    // The player's buttons and stick for the scene's animation: esp + 0x18 the buttons and directions,
    // + 0x20 the stick across, + 0x24 the stick up
    void PlayerInput(SafetyHookContext& regs)
    {
        std::string shown;
        if (!GameUI::GetString(PromptIconKey, shown) || shown.empty())
            return;

        // Only the prompt's own input, so buttons the player holds don't count as wrong ones
        auto& mask = *(uint32_t*)(regs.esp + 0x18);
        const uint32_t direction = nDirection;
        mask = direction;
        *(float*)(regs.esp + 0x20) = direction == Right ? 1.0f : 0.0f;
        *(float*)(regs.esp + 0x24) = direction == Up ? 1.0f : 0.0f;

        // Held for a hold; otherwise down and up again every 50 ms, longer than an update at 30 frames per second, so
        // every update in between sees the change
        bool down = nAction == Hold;
        if (!down)
            down = (GetTickCount64() / 50) % 2 == 0;
        if (down)
            mask |= AnimationButtons(nButton);
    }

    void Apply()
    {
        bActive = bWanted;
        nDirection = None;
        for (auto hook : { &ShowPromptHook, &ObjectiveHook, &ObjectiveTextHook, &PlayerInputHook })
            (void)(bActive ? hook->enable() : hook->disable());
        (void)(bActive ? XpMessageHook.enable() : XpMessageHook.disable());
    }
}

class QuickTimeEvents
{
public:
    QuickTimeEvents()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 F0 51 8B 45 18 53 56 57 8B F9 8B 4D 08 50 51 8B CF E8");
            ShowPromptHook = safetyhook::create_mid(pattern.get_first(), ShowPrompt, SafetyHookMid::StartDisabled);

            // The objective of the challenge that starts
            pattern = hook::pattern("A1 ? ? ? ? 8B 40 04 8B 0D ? ? ? ? 81 EC 44 01 00 00 53 8B 1D ? ? ? ? 56 83 F8 02");
            pGameFlow = *pattern.get_first<uintptr_t*>(1);
            pStoryMode = *pattern.get_first<uintptr_t*>(23);
            pattern = hook::pattern("85 F6 0F 84 ? ? ? ? 8B 56 2C 8B C2 57 8D 78 01");
            ObjectiveHook = safetyhook::create_mid(pattern.get_first(), Objective, SafetyHookMid::StartDisabled);

            // Reached when the prompt entity has a text; the jump before it skips the text
            pattern = hook::pattern("0F 84 ? ? ? ? 57 8D 4C 24 14 E8 ? ? ? ? 8B 86 A0 00 00 00");
            auto skip = (uintptr_t)pattern.get_first();
            ObjectiveTextSkip = skip + 6 + *(int32_t*)(skip + 2);
            ObjectiveTextHook = safetyhook::create_mid(pattern.get_first(6), ObjectiveText, SafetyHookMid::StartDisabled);

            pattern = hook::pattern("81 EC 44 01 00 00 56 57 8D 4C 24 0C E8 ? ? ? ? 8B B4 24 50 01 00 00 8B 06 8B 4E 04 2B C8");
            XpMessageHook = safetyhook::create_inline(pattern.get_first(), XpMessage, SafetyHookInline::StartDisabled);

            pattern = hook::pattern("8B 44 24 24 8B 4C 24 20 50 51 8B 8E 50 01 00 00 E8");
            PlayerInputHook = safetyhook::create_mid(pattern.get_first(), PlayerInput, SafetyHookMid::StartDisabled);

            bWanted = FixSettings().Bool("MAIN.AutoQuickTimeEvents");
            Apply();
            FixSettings().OnChange("MAIN.AutoQuickTimeEvents", []() { bWanted = FixSettings().Bool("MAIN.AutoQuickTimeEvents"); });

            // Taken over while a level loads
            WFP::onGameProcessEvent() += []()
            {
                if (bWanted == bActive)
                    return;
                auto inLoadScreen = fb::Settings::Field<bool>("ClientSettings", "InLoadScreen");
                if (inLoadScreen && *inLoadScreen)
                    Apply();
            };
        };
    }
} QuickTimeEvents;
