module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module QuickTimeEvents;

import ComVars;
import Options;

// Automatic quick time events: the scenes play out by themselves like cutscenes. While a prompt is on screen,
// its button is added to the buttons the scene's animation reads from the player, the way the prompt asks for it: held
// down, or pressed and let go again and again, so presses and mashing count at any frame rate and with any device. The
// prompts, the objective text and the slow motion of these scenes are left out; slow motion elsewhere stays.
// The setting is taken over while a level loads, so it never changes in the middle of a scene.
namespace
{
    constexpr uint32_t PromptIconKey = 0x4D829886;      // UI data: icon of the prompt on screen, empty when none
    constexpr float OffScreen = -10000.0f;

    // The prompt's button and how it's to be used, as the HUD shows them
    enum PromptButton { ButtonA = 1, ButtonB = 2, ButtonLT = 16, ButtonRT = 17, ButtonX = 26, ButtonY = 27, ButtonLTRT = 28, ButtonStickA = 29, ButtonStickX = 30 };
    enum PromptAction { Mash = 0, Press = 1, Hold = 2 };

    // Events of the HUD's prompt entities
    constexpr int32_t ShowAnalogStick = 313186378;
    constexpr int32_t HideAnalogStick = 935359593;

    // Directions of the scene's animation, as the stick sets them
    enum Direction : uint32_t { None = 0, Up = 1, Right = 8 };

    bool bWanted = false;       // the setting
    bool bActive = false;       // in effect since the last level was loaded

    std::atomic<int> nButton{ 0 };
    std::atomic<int> nAction{ 0 };
    std::atomic<uint32_t> nDirection{ None };
    std::atomic<bool> bAfterStickChoice{ false };

    SafetyHookMid ShowPromptHook;
    SafetyHookMid PromptEventHook;
    SafetyHookMid ObjectiveTextHook;
    SafetyHookMid PlayerInputHook;
    SafetyHookMid TimeScaleHook;
    SafetyHookMid SlowMotionHook;
    uintptr_t ObjectiveTextSkip = 0;

    // Quick time event scenes: the player's character reads the player's buttons, and the player doesn't drive
    std::atomic<ULONGLONG> CharacterInputAt{ 0 };

    bool InScene()
    {
        return !fb::Vehicle::bHasControl && GetTickCount64() - CharacterInputAt < 500;
    }

    // The buttons of the scene's animation
    uint32_t AnimationButtons(int button)
    {
        switch (button)
        {
            case ButtonA: case ButtonStickA: return 0x10;
            case ButtonB: return 0x80;
            case ButtonX: case ButtonStickX: return 0x40;
            case ButtonY: return 0x20;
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

        // The seatbelt is undone with the stick up, and the press after it smashes the window with the stick right
        if (bAfterStickChoice && button == ButtonX && nAction == Press)
        {
            nDirection = Right;
            bAfterStickChoice = false;
        }
        else if (nDirection == Right)
            nDirection = None;
    }

    // HUD prompt entity events (esp + 4: the event, + 4 its id)
    void PromptEvent(SafetyHookContext& regs)
    {
        if (fb::Vehicle::bHasControl)
        {
            bAfterStickChoice = false;
            nDirection = None;
            return;
        }

        const int32_t event = *(int32_t*)(*(uintptr_t*)(regs.esp + 4) + 4);
        if (event == ShowAnalogStick)
        {
            nDirection = Up;
            bAfterStickChoice = false;
        }
        else if (event == HideAnalogStick && nDirection == Up)
        {
            nDirection = None;
            bAfterStickChoice = true;
        }
    }

    // HUD prompt entity shown with a text: the objective of the scene
    void ObjectiveText(SafetyHookContext& regs)
    {
        if (InScene())
            regs.eip = ObjectiveTextSkip;
    }

    // The player's buttons and stick for the scene's animation: esp + 0x18 the buttons and directions,
    // + 0x20 the stick across, + 0x24 the stick up
    void PlayerInput(SafetyHookContext& regs)
    {
        CharacterInputAt = GetTickCount64();

        std::string shown;
        if (!GameUI::GetString(PromptIconKey, shown) || shown.empty())
            return;

        auto& mask = *(uint32_t*)(regs.esp + 0x18);
        const uint32_t direction = nDirection;
        mask |= direction;
        if (direction == Up)
            *(float*)(regs.esp + 0x24) = 1.0f;
        else if (direction == Right)
            *(float*)(regs.esp + 0x20) = 1.0f;

        // Held for a hold; otherwise down and up again every 50 ms, longer than an update at 30 frames per second, so
        // every update in between sees the change
        bool down = nAction == Hold;
        if (!down)
            down = (GetTickCount64() / 50) % 2 == 0;
        if (down)
            mask |= AnimationButtons(nButton);
    }

    // Slow motion: a time scale between 0 and 1 (0 stops the game for a video or a message and stays)
    void FullSpeed(float& scale)
    {
        if (scale > 0.0f && scale < 1.0f && InScene())
            scale = 1.0f;
    }

    void Apply()
    {
        bActive = bWanted;
        nDirection = None;
        bAfterStickChoice = false;
        for (auto hook : { &ShowPromptHook, &PromptEventHook, &ObjectiveTextHook, &PlayerInputHook, &TimeScaleHook, &SlowMotionHook })
            (void)(bActive ? hook->enable() : hook->disable());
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

            pattern = hook::pattern("83 EC 48 55 56 8B 74 24 54 56 8B E9 E8 ? ? ? ? 8B 45 08 C1 E8 0F A8 01 0F 84");
            PromptEventHook = safetyhook::create_mid(pattern.get_first(), PromptEvent, SafetyHookMid::StartDisabled);

            // Reached when the prompt entity has a text; the jump before it skips the text
            pattern = hook::pattern("0F 84 ? ? ? ? 57 8D 4C 24 14 E8 ? ? ? ? 8B 86 A0 00 00 00");
            auto skip = (uintptr_t)pattern.get_first();
            ObjectiveTextSkip = skip + 6 + *(int32_t*)(skip + 2);
            ObjectiveTextHook = safetyhook::create_mid(pattern.get_first(6), ObjectiveText, SafetyHookMid::StartDisabled);

            pattern = hook::pattern("8B 44 24 24 8B 4C 24 20 50 51 8B 8E 50 01 00 00 E8");
            PlayerInputHook = safetyhook::create_mid(pattern.get_first(), PlayerInput, SafetyHookMid::StartDisabled);

            // The time scale of time dilation entities and scripts (esp + 4)
            pattern = hook::pattern("8B 15 ? ? ? ? 56 8B F1 85 D2 75 18 8B 0D ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 8B D0 89 15 ? ? ? ? F3 0F 10 42 38");
            TimeScaleHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                FullSpeed(*(float*)(regs.esp + 4));
            }, SafetyHookMid::StartDisabled);

            // The time scale of slow motion entities, just stored (eax = the game's time settings)
            pattern = hook::pattern("D9 46 14 D9 58 38 8B 4E 1C 85 C9");
            SlowMotionHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
            {
                FullSpeed(*(float*)(regs.eax + 0x38));
            }, SafetyHookMid::StartDisabled);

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
