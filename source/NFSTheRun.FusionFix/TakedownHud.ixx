module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module TakedownHud;

import ComVars;
import Camera;

// MAIN.HideTakedownHud: while the camera shows a takedown, the HUD draws its widgets as if the race didn't want them,
// except the messages with the XP for it.
// MAIN.HideAutolog: the same for the widget with the Autolog comparison, the time against the stage's leader or the
// closest friend.
// What the race and the level set for each widget stays as it is.
// MAIN.TakedownCutscenes: off leaves a takedown without its cutscene.
namespace
{
    struct Widget
    {
        bool hidden;    // by the level
        bool wanted;    // by the race
        uint8_t movieClip[22];
    };
    static_assert(sizeof(Widget) == 24);

    constexpr int WidgetCount = 22;
    constexpr uint32_t MessageWidgets = 1u << 2 | 1u << 3;      // a message such as "Clean Pass", and the XP below it
    constexpr uint32_t AutologWidget = 1u << 8;

    std::atomic<uint32_t> Hidden{ 0 };      // the widgets hidden now
    bool HidingTakedown = false;

    Widget* Widgets(uintptr_t hud)
    {
        return *reinterpret_cast<Widget**>(hud + 0x70);
    }

    // Every change of a widget goes through here, and it shows or hides the widget's movie clip
    SafetyHookInline SetWantedHook;
    void __fastcall SetWanted(uintptr_t hud, void* edx, int index, bool wanted)
    {
        SetWantedHook.unsafe_thiscall<void>(hud, index, wanted && !(Hidden & 1u << index));
        Widgets(hud)[index].wanted = wanted;
    }

    // How far the black bars are in. The takedown ends a second before the view is back behind the player's car, which is
    // when the bars start to leave.
    std::atomic<float> Letterbox{ 0.0f };

    SafetyHookMid LetterboxHook;
    void PublishLetterbox(SafetyHookContext& regs)
    {
        constexpr int FrameTypeLetterbox = 3;
        const auto screenEffect = *reinterpret_cast<const uintptr_t*>(regs.esi + 0x5C);
        Letterbox = *reinterpret_cast<const int*>(screenEffect + 0x10) == FrameTypeLetterbox ? regs.xmm0.f32[0] : 0.0f;
    }

    SafetyHookMid UpdateHook;
    void Update(SafetyHookContext& regs)
    {
        HidingTakedown = FixSettings().Bool("MAIN.HideTakedownHud") &&
                         (IsTakedownCamera() || (HidingTakedown && HasTakedownCamera() && Letterbox >= 1.0f));
        const auto hidden = (HidingTakedown ? ~MessageWidgets : 0u) | (FixSettings().Bool("MAIN.HideAutolog") ? AutologWidget : 0u);
        if (Hidden == hidden)
            return;

        Hidden = hidden;
        for (int i = 0; i < WidgetCount; ++i)
            SetWanted(regs.ecx, nullptr, i, Widgets(regs.ecx)[i].wanted);
    }

    // The hooks are only in place while one of the settings is on. Switched off while widgets are hidden, the update still
    // has to bring them back.
    void Apply()
    {
        const auto takedown = FixSettings().Bool("MAIN.HideTakedownHud");
        const auto on = takedown || FixSettings().Bool("MAIN.HideAutolog");
        (void)(takedown ? LetterboxHook.enable() : LetterboxHook.disable());
        (void)(on || Hidden ? SetWantedHook.enable() : SetWantedHook.disable());
        (void)(on || Hidden ? UpdateHook.enable() : UpdateHook.disable());
    }

    // Every level has the same small piece of level logic for takedowns. The pursuit reports a wrecked police car to it, it
    // checks that the finish is more than 350 m away, and an event gate lets that start the cutscene: the camera, the slow
    // motion, the black bars, the sound mix, and the AI steering the player's car. The gate is closed while one plays.
    // Nothing else starts this cutscene and nothing waits for it: the wreck, the XP, the messages, the crash sound and the
    // chase get the pursuit's report themselves. Without the event at the gate, a takedown goes on like one near the finish.
    // Scenes of the story have cameras and logic of their own.
    constexpr uint32_t EventIn = 0x597302;
    constexpr uint32_t TakedownGate[4] = { 0x0D6BD9E6, 0x4A05BC27, 0xC8F62392, 0xAC66BF94 };

    // The level data has each object's id in front of it
    SafetyHookInline GateEventHook;
    void __fastcall GateEvent(uintptr_t gate, void* edx, uintptr_t event)
    {
        const auto data = *reinterpret_cast<const uintptr_t*>(gate + 0x10);
        if (*reinterpret_cast<const uint32_t*>(event + 4) == EventIn &&
            !std::memcmp(reinterpret_cast<const void*>(data - sizeof(TakedownGate)), TakedownGate, sizeof(TakedownGate)))
            return;

        GateEventHook.unsafe_thiscall<void>(gate, event);
    }

    void ApplyCutscenes()
    {
        (void)(FixSettings().Bool("MAIN.TakedownCutscenes") ? GateEventHook.disable() : GateEventHook.enable());
    }
}

class TakedownHud
{
public:
    TakedownHud()
    {
        WFP::onInitEventAsync() += []()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 F0 8B 45 08 8B 49 70 81 EC FC 00 00 00 8D 14 40");
            SetWantedHook = safetyhook::create_inline(pattern.get_first(), SetWanted, SafetyHookInline::StartDisabled);

            // The HUD's update, once per frame
            pattern = hook::pattern("53 56 8B F1 33 DB 38 5E 68 74 07 E8 ? ? ? ? EB 18 38 5E 69 74 07");
            UpdateHook = safetyhook::create_mid(pattern.get_first(), Update, SafetyHookMid::StartDisabled);

            // The visual environment's values go to the renderer
            pattern = hook::pattern("F3 0F 11 83 B4 0A 00 00 8B 46 5C F3 0F 7E 00 66 0F D6 83 90 06 00 00");
            LetterboxHook = safetyhook::create_mid(pattern.get_first(), PublishLetterbox, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("MAIN.HideTakedownHud", []() { Apply(); });
            FixSettings().OnChange("MAIN.HideAutolog", []() { Apply(); });

            // The events of an event gate: In, Close and Open
            pattern = hook::pattern("8B 54 24 04 8B 42 04 3D 02 73 59 00 74 ? 3D 53 88 AC 0C 74 ? 3D B1 BE 83 7C 75 ? C6 41 14 01");
            GateEventHook = safetyhook::create_inline(pattern.get_first(), GateEvent, SafetyHookInline::StartDisabled);

            ApplyCutscenes();
            FixSettings().OnChange("MAIN.TakedownCutscenes", []() { ApplyCutscenes(); });
        };
    }
} TakedownHud;
