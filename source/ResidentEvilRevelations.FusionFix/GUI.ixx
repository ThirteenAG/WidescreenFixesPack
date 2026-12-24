module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cmath>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <array>

export module GUI;

import ComVars;

namespace RevHudLayout
{
    enum class Mode
    {
        Center,
        Left,
        Right,
        Subtitles,
        Scanner,
        Vanilla,
        Hidden,
    };

    inline std::atomic<float> Aspect{ 0.0f };

    inline std::string_view Trim(std::string_view text)
    {
        const auto begin = text.find_first_not_of(" \t\r\n");
        if (begin == std::string_view::npos)
            return {};
        const auto end = text.find_last_not_of(" \t\r\n");
        return text.substr(begin, end - begin + 1);
    }

    inline float Number(std::string_view text)
    {
        text = Trim(text);
        if (text.empty())
            return 0.0f;
        float value = 0.0f;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
        if (parsed.ec != std::errc() || parsed.ptr != text.data() + text.size() || !std::isfinite(value) || value <= 0.0f)
            return 0.0f;
        return value;
    }

    inline float ParseAspect(std::string_view text)
    {
        text = Trim(text);
        const auto colon = text.find(':');
        float value = Number(colon == std::string_view::npos ? text : text.substr(0, colon));
        if (colon != std::string_view::npos)
        {
            const auto height = Number(text.substr(colon + 1));
            value = height > 0.0f ? value / height : 0.0f;
        }
        return std::isfinite(value) && value > 0.0f ? std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f) : 0.0f;
    }

    inline void SetAspect(std::string_view text)
    {
        Aspect.store(ParseAspect(text));
    }

    inline void Transform(float* constants, Mode mode, float screenAspect, float constraint)
    {
        if (!std::isfinite(screenAspect) || screenAspect <= 0.0f || mode == Mode::Vanilla || mode == Mode::Hidden)
            return;
        const float diff = screenAspect / (16.0f / 9.0f);
        const float scaleX = std::min(1.0f, 1.0f / diff);
        const float scaleY = std::min(1.0f, diff);
        switch (mode)
        {
            case Mode::Center:
            case Mode::Scanner:
                constants[0] *= scaleX;
                constants[2] *= scaleX;
                break;
            case Mode::Left:
            case Mode::Right:
            {
                const float box = std::isfinite(constraint) && constraint > 0.0f
                    ? std::min(1.0f, std::clamp(constraint, 4.0f / 3.0f, 32.0f / 9.0f) / screenAspect) : 1.0f;
                constants[0] *= scaleX;
                constants[2] = (constants[2] + 1.0f) * scaleX + (mode == Mode::Left ? -box : box - 2.0f * scaleX);
                break;
            }
            case Mode::Subtitles:
                constants[0] *= scaleX;
                constants[2] += 1.0f - scaleX;
                break;
            default:
                return;
        }
        constants[1] *= scaleY;
        constants[3] *= scaleY;
    }
}

// The HUD, menus and 2D screens. Every GUI object (uGUI...) is drawn through one function, which sets the transform
// from the object's 1280x720 layout to the screen in a vertex shader constant (scale x, scale y, offset x, offset y).
// The game stretches the layout over the whole screen; the fix keeps its 16:9 shape, per class:
// - Most objects: the 16:9 layout centered.
// - Equipment, objectives and the minimap: at the left or right edge of the chosen HUD box.
//   Unclassified widgets stay centered; Auto uses the whole screen width.
// - Subtitles: centered, the text as wide as on a 16:9 screen.
// - Full-screen layers (damage, pause blur): stretched over the whole screen as the game does.

namespace
{
    using RevHudLayout::Mode;

    struct ClassMode
    {
        std::string_view name;
        Mode mode;
    };

    constexpr std::array<ClassMode, 6> HudAnchors
    {{
        { "uGUI_MainEquipWin", Mode::Right },
        { "uGUI_MainEquipWinBlur", Mode::Right },
        { "uGUI_SubEquipWin", Mode::Left },
        { "uGUI_SubEquipWinBlur", Mode::Left },
        { "uGUI_GoalHint", Mode::Left },
        { "uGUI_GoalHintBlur", Mode::Left },
    }};

    GameRef<uintptr_t> pGameSystem;

    bool IsMinimap()
    {
        const auto gameSystem = pGameSystem.get();
        if (!gameSystem)
            return false;
        const auto manager = *reinterpret_cast<const uintptr_t*>(gameSystem + 44);
        if (!manager)
            return false;
        const auto map = *reinterpret_cast<const uintptr_t*>(manager + 72);
        if (!map)
            return false;
        const auto name = GetClassName(reinterpret_cast<void*>(map));
        if (!name || std::string_view(name) != "uGUI_Map")
            return false;
        // The map stores its original layout position before converting it to screen pixels each frame.
        const auto x = *reinterpret_cast<const float*>(map + 3800);
        const auto y = *reinterpret_cast<const float*>(map + 3804);
        return std::isfinite(x) && std::isfinite(y) && std::abs(x - 856.0f) < 0.01f && std::abs(y + 353.0f) < 0.01f;
    }

    void InitializeMapContext()
    {
        auto pattern = hook::pattern("8B 0D ? ? ? ? E8 ? ? ? ? 8B 48 48 85 C9 0F 84 ? ? ? ? F6 81 48 01 00 00 01 0F 84 ? ? ? ? E8 ? ? ? ? 3C 01");
        pGameSystem.SetAddress(*pattern.get_first<uintptr_t*>(2));
    }

    std::atomic<bool> disableDamageOverlay{ false };
    std::atomic<bool> scannerDrawn{ false };

    // GUI objects are drawn on several threads at once: the class being drawn is kept per thread.
    thread_local Mode nCurrentMode = Mode::Center;
    thread_local bool bRadarBlip = false;
    thread_local bool bKeepLayers = false;

    Mode GetClassMode(void* object)
    {
        thread_local std::unordered_map<uintptr_t, Mode> known;
        auto vtable = *(uintptr_t*)object;
        auto it = known.find(vtable);
        if (it != known.end())
            return it->second;

        Mode mode = Mode::Center;
        const auto name = GetClassName(object);
        if (!name)
            return mode;
        std::string_view n(name);
        if (n == "uGUI_Map" || n == "uGUI_MapBaseAndHerb" || n == "uGUI_MapBaseAndHerbBlur")
            return IsMinimap() ? Mode::Right : Mode::Center;
        if (n == "uGUISubtitles" || n == "uGUISubtitlesFix")
            mode = Mode::Subtitles;
        else if (n == "uGUI_GadgetScanner")
            mode = Mode::Scanner;
        else if (n == "uGUI_PauseBlurHD" || n == "uGUI_Damage" || n == "uGUI_DamageChoke")
            mode = Mode::Vanilla;
        else
        {
            for (auto& anchor : HudAnchors)
            {
                if (anchor.name == n)
                    mode = anchor.mode;
            }
        }
        known.emplace(vtable, mode);
        return mode;
    }

    bool IsDamageOverlay(void* object)
    {
        auto name = GetClassName(object);
        return name && (std::string_view(name) == "uGUI_Damage" || std::string_view(name) == "uGUI_DamageChoke");
    }

    // The title screen and the main menu are pictures of their own, with black beside them
    bool IsTitleScreen(void* object)
    {
        // object + 0xF0: its file, + 8 = the path
        const auto file = *reinterpret_cast<const uintptr_t*>(static_cast<uint8_t*>(object) + 0xF0);
        return file && std::string_view(reinterpret_cast<const char*>(file + 8)).find("20_title") != std::string_view::npos;
    }

    SafetyHookInline shDrawGUI = {};
    void __fastcall DrawGUI(void* object, void* edx, void* context)
    {
        auto mode = GetClassMode(object);
        if (mode == Mode::Vanilla && disableDamageOverlay.load(std::memory_order_relaxed) && IsDamageOverlay(object))
            return;
        if (mode == Mode::Scanner && GetAspectRatio() > defaultAspectRatio)
        {
            // Only the active native GUI object submits the scanner artwork.
            const auto bytes = static_cast<const uint8_t*>(object);
            if ((bytes[328] & 1) && *reinterpret_cast<const uintptr_t*>(bytes + 244))
                scannerDrawn.store(true, std::memory_order_relaxed);
        }
        const auto previous = nCurrentMode;
        const auto previousKeepLayers = bKeepLayers;
        nCurrentMode = mode;
        bKeepLayers = mode == Mode::Vanilla || IsTitleScreen(object);
        shDrawGUI.unsafe_fastcall(object, edx, context);
        nCurrentMode = previous;
        bKeepLayers = previousKeepLayers;
    }

    // Some layers (the rain behind the main menu) are laid out in screen pixels instead of the 1280x720 of their file. The
    // game fits them in at 16:9 from the left edge, so on wider screens they end before the others do.
    // object + 0x148: flags, 4 = the layout has the size of the file
    SafetyHookInline shDrawLayout = {};
    void __fastcall DrawLayout(void* object, void* edx, void* context)
    {
        *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(object) + 0x148) |= 4;
        shDrawLayout.unsafe_fastcall(object, edx, context);
    }

    // The transform the game just computed: constants c[0..3] = scale x, scale y, offset x, offset y (clip space).
    // The game's layout covers the whole screen width.
    void AdjustTransform(float* c, Mode mode)
    {
        RevHudLayout::Transform(c, mode, GetAspectRatio(), RevHudLayout::Aspect.load());
    }

    // The same at the write of the last of the four values: eax = the constants, xmm3 = the value
    void AdjustWrittenTransform(SafetyHookContext& regs, Mode mode)
    {
        const auto c = reinterpret_cast<float*>(regs.eax);
        c[3] = regs.xmm3.f32[0];
        AdjustTransform(c, mode);
        regs.xmm3.f32[0] = c[3];
    }

    // Dark layers behind menus are polygons over the whole 1280x720 layout, often one for each half. The centered layout
    // would end them at its sides: those over the whole height that reach a side go on to the edge of the screen,
    // but not on the title screen.
    // edi = the polygon, + 0x40 = its position; xmm3 and xmm4 = its left and right side, xmm1 and xmm2 = top and bottom,
    // from the position
    void WidenLayer(SafetyHookContext& regs)
    {
        const float wider = GetAspectRatio() / defaultAspectRatio;
        if (bKeepLayers || !(wider > 1.0f))
            return;
        const auto position = reinterpret_cast<const float*>(regs.edi + 0x40);
        const float top = position[1] + std::min(regs.xmm1.f32[0], regs.xmm2.f32[0]);
        const float bottom = position[1] + std::max(regs.xmm1.f32[0], regs.xmm2.f32[0]);
        if (top > 0.0f || bottom < 720.0f)
            return;
        if (position[0] + regs.xmm3.f32[0] <= 0.0f)
            regs.xmm3.f32[0] = 640.0f - 640.0f * wider - position[0];
        if (position[0] + regs.xmm4.f32[0] >= 1280.0f)
            regs.xmm4.f32[0] = 640.0f + 640.0f * wider - position[0];
    }

    // MAIN.HideInputMessage: the message that the controls changed to the controller or the keyboard is not shown
    SafetyHookInline shShowInputMessage;
    void __fastcall ShowInputMessage(void*, void*)
    {
    }

    void ApplyInputMessage()
    {
        (void)(FixSettings().Bool("MAIN.HideInputMessage") ? shShowInputMessage.enable() : shShowInputMessage.disable());
    }

    // World-map icons use a separate transform, with the same placement as the minimap.
    void(__cdecl* DrawRadarBlip)(void* context) = nullptr;
    void __cdecl DrawRadarBlipHook(void* context)
    {
        const auto previous = bRadarBlip;
        bRadarBlip = true;
        DrawRadarBlip(context);
        bRadarBlip = previous;
    }
}

export bool ConsumeScannerMask()
{
    return scannerDrawn.exchange(false, std::memory_order_relaxed);
}

class GUI
{
public:
    GUI()
    {
        WFP::onInitEvent() += []()
        {
            auto& settings = FixSettings();
            const auto update = []()
            {
                static std::mutex writers;
                const std::lock_guard lock(writers);
                RevHudLayout::SetAspect(FixSettings().Get("MAIN.HudAspectRatioConstraint"));
                disableDamageOverlay.store(FixSettings().Get("MAIN.DisableDamageOverlay") == "1", std::memory_order_relaxed);
            };
            settings.OnChange("MAIN.HudAspectRatioConstraint", update);
            settings.OnChange("MAIN.DisableDamageOverlay", update);
            update();
            InitializeMapContext();

            auto pattern = hook::pattern("56 8B F1 83 BE 78 02 00 00 00 74 ? A1 ? ? ? ? 83 B8 74 08 00 00 00 6A 03");
            shShowInputMessage = safetyhook::create_inline(pattern.get_first(), ShowInputMessage, SafetyHookInline::StartDisabled);
            ApplyInputMessage();
            settings.OnChange("MAIN.HideInputMessage", ApplyInputMessage);

            pattern = hook::pattern("83 EC 34 8B 44 24 38 53 55 56 8B 70 04");
            shDrawGUI = safetyhook::create_inline(pattern.get_first(), DrawGUI);

            pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC E4 02 00 00 53 56 8B F1 83 BE F4 00 00 00 00 57");
            shDrawLayout = safetyhook::create_inline(pattern.get_first(), DrawLayout);

            pattern = hook::pattern("84 9F CF 00 00 00 74 0E 8B 81 B0 00 00 00 03 87 C8 00 00 00 EB 02 33 C0 8B 8F D8 00 00 00");
            static auto WidenLayerHook = safetyhook::create_mid(pattern.get_first(), WidenLayer);
            // The corners are only computed again after a change of the polygon; the screen can change too
            pattern = hook::pattern("0F 84 ? ? ? ? 8B 97 A0 00 00 00 0F 57 C0 F3 0F 10 35 ? ? ? ? F3 0F 10 3D");
            injector::MakeNOP(pattern.get_first(), 6, true);

            // The transform's last value (xmm3) is about to be written: eax = the constants. The instruction after it is
            // where the game goes on without constants, so the hook can't be there.
            pattern = hook::pattern("F3 0F 11 58 0C 83 66 4C FD 4D 74 17 4D 74 0B");
            static auto TransformHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                // Full-screen layers draw several quads (the blurred picture, then its dark tint): all of them
                // keep the whole screen. Other objects use their class mode for their first transform only.
                const auto mode = nCurrentMode;
                if (mode != Mode::Vanilla)
                    nCurrentMode = Mode::Center;
                AdjustWrittenTransform(regs, mode);
            });

            pattern = hook::pattern("E8 ? ? ? ? 8B 86 ? ? ? ? 8B 0D ? ? ? ? 83 C4 04");
            DrawRadarBlip = (decltype(DrawRadarBlip))injector::GetBranchDestination(pattern.get_first()).as_int();
            injector::MakeCALL(pattern.get_first(), DrawRadarBlipHook, true);

            pattern = hook::pattern("F3 0F 11 58 0C 83 66 4C FD 8B CE E8 ? ? ? ? 8B 44 24 20");
            static auto RadarBlipTransformHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (bRadarBlip)
                    AdjustWrittenTransform(regs, IsMinimap() ? Mode::Right : Mode::Center);
            });
        };
    }
} GUI;
