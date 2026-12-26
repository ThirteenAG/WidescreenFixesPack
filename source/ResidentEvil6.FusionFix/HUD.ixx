module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>
#include <unordered_map>

export module HUD;

import ComVars;
import SplitScreen;

// The HUD and the 2D screens. The game lays them out in a 1280x720 space and stretches that to the screen. The fix
// scales them by the screen height instead and places them:
// - HUD sprites in the box of MAIN.HudAspectRatioConstraint (Auto = the whole screen width): sprites on the left
//   third of the layout stay at the box's left edge, sprites on the right third at its right edge, the rest centered.
//   Menus (the GUI units of the front end, options, records, results, loading screens) stay in the centered 16:9 box.
// - Full-screen backgrounds (pause, skills, weapon name strips) are widened to the whole screen.
// - Split screen: each player's HUD in that player's viewport; the game's split HUD is laid out for an 800x360 box.
// The native aspect compensation keeps sprite and font sizes uniform on narrow screens.

namespace
{
    float fAspectRatioInv = 1.0f / defaultAspectRatio;

    // The game moves the HUD gauges vertically for screens narrower than 16:9 by (16:9 / aspect - 1); on wider screens
    // that moved them towards the center. The fix gives those formulas max(16:9, aspect) instead of 16:9.
    float fCockpitAspectRef = defaultAspectRatio;
    std::atomic<float> fHudAspect{ 0.0f };   // MAIN.HudAspectRatioConstraint; 0 = Auto (the whole width)
    thread_local bool bMenuText = false;
    thread_local bool bSubtitlesNow = false; // the next HUD sprite is a cutscene subtitle: the game centers it on the screen

    constexpr float fSplitHudWidth = 800.0f;
    constexpr float fSplitHudHeight = 360.0f;

    // Narrow screens retain the native vertical aspect compensation.
    float GetHudDiff()
    {
        return (std::max)(GetDiff(), 1.0f);
    }

    // Parsed once per change: the setting is written by the live link while the render thread draws
    void UpdateHudAspect()
    {
        const std::string s = FixSettings().String("MAIN.HudAspectRatioConstraint");
        float value = 0.0f;
        float w = 0.0f, h = 0.0f;
        if (s.empty() || _stricmp(s.c_str(), "Auto") == 0)
            value = 0.0f;
        else if (sscanf_s(s.c_str(), "%f:%f", &w, &h) == 2 && w > 0.0f && h > 0.0f)
            value = w / h;
        else if (sscanf_s(s.c_str(), "%f", &w) == 1 && w > 0.0f)
            value = w;
        if (value > 0.0f)
            value = std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f);
        fHudAspect.store(value);
    }

    float GetHudAspectSetting()
    {
        return fHudAspect.load();
    }

    // Split screen with the side-by-side layout: the 800x360 split HUD fitted into the player's viewport
    float GetSideBySideHudScale()
    {
        return (std::min)((float)SplitScreen::GetCurrentResX() / fSplitHudWidth, (float)SplitScreen::GetCurrentResY() / fSplitHudHeight);
    }

    // Offset that centers the 16:9 layout on the screen (or the split HUD in a player's viewport)
    int32_t GetHudOffset()
    {
        if (IsSplitScreenActive())
        {
            if (IsSplitScreenVertical())
                return (int32_t)(((float)SplitScreen::GetCurrentResX() - fSplitHudWidth * GetSideBySideHudScale()) / 2.0f);
            return (int32_t)(((float)SplitScreen::GetCurrentResX() - (float)SplitScreen::GetNativeResX()) / 2.0f);
        }
        return (std::max)((int32_t)((GetResX() - (GetResY() * defaultAspectRatio)) / 2.0f), 0);
    }

    int32_t GetHudOffsetY()
    {
        if (!IsSplitScreenActive() || !IsSplitScreenVertical())
            return 0;
        return (int32_t)(((float)SplitScreen::GetCurrentResY() - fSplitHudHeight * GetSideBySideHudScale()) / 2.0f);
    }

    // Offset of a HUD sprite at x (in the 1280 wide layout) with edge anchoring in the MAIN.HudAspectRatioConstraint box
    int32_t GetAnchoredHudOffset(float layoutX)
    {
        const int32_t center = GetHudOffset();
        if (IsSplitScreenActive() || GetDiff() < 0.999f)
            return center;

        // A box narrower than the 16:9 layout moves the side elements inwards
        const float screenW = (float)GetResX();
        const float layoutW = (float)GetResY() * defaultAspectRatio;
        auto aspect = GetHudAspectSetting();
        const float boxW = aspect > 0.0f ? (std::min)(screenW, (float)GetResY() * aspect) : screenW;

        const float boxLeft = (screenW - boxW) / 2.0f;
        if (layoutX < 1280.0f / 3.0f)
            return (int32_t)boxLeft;
        if (layoutX > 1280.0f * 2.0f / 3.0f)
            return (int32_t)(boxLeft + boxW - layoutW);
        return center;
    }

    // ScaleX/ScaleY: 1280x720 layout units to screen pixels
    float __cdecl ScaleX(int x)
    {
        if (IsSplitScreenActive() && IsSplitScreenVertical())
            return (float)x * GetSideBySideHudScale();
        if (IsSplitScreenActive())
        {
            auto viewport = GetPlayerViewport(0);
            return (float)(viewport[2] - viewport[0]) * (float)x * (1.0f / (SplitScreen::GetRelativeResX() * GetDiff()));
        }
        return (float)(x * GetResX()) * ((1.0f / (GetRelativeResX() * GetHudDiff())));
    }

    float __cdecl ScaleY(int y)
    {
        if (IsSplitScreenActive() && IsSplitScreenVertical())
            return (float)y * GetSideBySideHudScale();
        if (IsSplitScreenActive())
        {
            auto viewport = GetPlayerViewport(0);
            return (float)(viewport[2] - viewport[0])
                * SplitScreen::GetRelativeResY()
                * (1.0f / (SplitScreen::GetRelativeResX() * GetDiff()))
                * (float)y
                * (1.0f / SplitScreen::GetRelativeResY());
        }
        return (float)(y * GetResY()) * (1.0f / GetRelativeResY());
    }

    float __stdcall ScaleX_stdcall(int x)
    {
        return ScaleX(x);
    }

    float __stdcall ScaleY_stdcall(int y)
    {
        return ScaleY(y);
    }

    // Centered in the 16:9 layout box
    float __cdecl ScaleX_center(int x)
    {
        return ScaleX(x) + GetHudOffset();
    }

    float __stdcall ScaleX_center_stdcall(int x)
    {
        return ScaleX(x) + GetHudOffset();
    }

    // The right edge of a full-screen background
    float __cdecl ScaleX_stretch(int x)
    {
        return ScaleX(x) + (GetHudOffset() * 2.0f);
    }

    float __stdcall ScaleX_stretch_stdcall(int x)
    {
        return ScaleX_stretch(x);
    }

    // The layer over the whole screen (the background of PAUSED): in split screen it covers both views
    float __stdcall ScaleX_layer_stdcall(int x)
    {
        return IsSplitScreenActive() ? (float)(x * GetResX()) / GetRelativeResX() : ScaleX(x);
    }

    float __stdcall ScaleX_layer_stretch_stdcall(int x)
    {
        return IsSplitScreenActive() ? ScaleX_layer_stdcall(x) : ScaleX_stretch(x);
    }

    // The class name of the GUI unit drawing a sprite: vtable slot 4 returns its type info, which holds the name at +4
    const char* GetUnitName(void* unit)
    {
        auto vtable = *(uintptr_t**)unit;
        auto dti = ((uintptr_t(__fastcall*)(void*))vtable[4])(unit);
        return dti ? *(const char**)(dti + 4) : nullptr;
    }

    // Menus, loading screens and result screens keep their 16:9 layout; everything else is HUD
    bool IsMenuUnit(void* unit)
    {
        static const std::string_view Menus[] =
        {
            "uIdStartUp", "uIdMenu", "uIdOption", "uIdTitle", "uIdAlert", "uIdCredit", "uIdStaff", "uIdRecord",
            "uIdLeaderboard", "uIdDogTag", "uIdCustomize", "uIdSkillSet", "uIdResult", "uIdSave00", "uIdSignIn",
            "uIdSpecial", "uIdExtra", "uIdTrial", "uIdNowLoading", "uIdCapLogo", "uIdEndlogo", "uIdGameover",
        };
        // Per thread: in split screen the game draws both players' HUDs at the same time
        static thread_local std::unordered_map<uintptr_t, bool> known;
        if (!unit)
            return false;
        const auto vtable = *(uintptr_t*)unit;
        if (auto it = known.find(vtable); it != known.end())
            return it->second;
        const auto name = GetUnitName(unit);
        if (!name)
            return false;
        const std::string_view view(name);
        const bool menu = std::any_of(std::begin(Menus), std::end(Menus), [&](std::string_view prefix) { return view.starts_with(prefix); });
        return known.emplace(vtable, menu).first->second;
    }

    // HudScale(x, y, sprite, keepAspect): places a HUD sprite
    void(__stdcall* HudScale)(int32_t* x, int32_t* y, int sprite, uint16_t keepAspect) = nullptr;
    void __stdcall HudScaleHook(int32_t* x, int32_t* y, int sprite, uint16_t keepAspect)
    {
        fAspectRatioInv = 1.0f / (std::max)(GetAspectRatio(), defaultAspectRatio);
        fCockpitAspectRef = (std::max)(GetAspectRatio(), defaultAspectRatio);

        // Sprites are placed by their left edge; text boxes have a width (+16)
        const float width = *(float*)(sprite + 16);
        const float layoutX = (float)*x + (width > 0.0f ? width / 2.0f : 0.0f);
        // x points to the drawing function's own argument; the GUI unit is its first argument, two slots before
        const bool menu = bMenuText || IsMenuUnit(*(void**)((uintptr_t)x - 8));
        int32_t offset = menu ? GetHudOffset() : bSubtitlesNow ? 0 : GetAnchoredHudOffset(layoutX);
        if (bMenuText) keepAspect = 1;
        bSubtitlesNow = false;

        HudScale(x, y, sprite, keepAspect);
        *x += offset;
        *y += GetHudOffsetY();
    }
}

namespace
{
    // The health and ammo gauges are 3D models drawn by the cockpit screens (uIdScreen, three slots of the cockpit
    // manager) with a perspective camera at a fixed distance from the screen's center. Moving the models sideways
    // would show them from the side; the fix shifts the screens' projection instead, so the gauges keep their look
    // and move by as much as the box is wider than 16:9: right-side gauges to the box's right edge, left-side ones
    // to its left edge. The objective markers share the screen and are moved back (ObjectiveMarker). The front end
    // draws its menus on these screens too: the shift applies only while the game places the gauges.
    uintptr_t* pCockpitManager = nullptr;
    std::atomic<bool> bCockpitLeft[2]{};         // the side of the gauges in each player's view; the first one without split screen
    std::atomic<uint64_t> nCockpitPlaced{ 0 };   // GetTickCount64 of the last gauge placement

    bool IsCockpitScreen(uintptr_t screen)
    {
        const auto manager = *pCockpitManager;
        if (!manager)
            return false;
        for (int i = 0; i < 3; ++i)
            if (*reinterpret_cast<uintptr_t*>(manager + 0x20 + i * 4) == screen)
                return true;
        return false;
    }

    // The projection's x shift in clip space
    // In split screen the gauges are laid out for the split HUD box, 800 of 1280x720 wide, about the middle of each
    // player's view. Their size follows the screen's height, so a view side by side can be narrower than the box: the
    // gauges move inwards then.
    float GetCockpitShift()
    {
        // A paused game keeps drawing the gauges where it placed them last
        if (!IsGamePaused() && GetTickCount64() - nCockpitPlaced.load(std::memory_order_relaxed) > 250)
            return 0.0f;
        float view = GetAspectRatio();
        float layout = defaultAspectRatio;
        if (IsSplitScreenActive())
        {
            view = (float)SplitScreen::GetCurrentResX() / (float)SplitScreen::GetCurrentResY();
            layout = fSplitHudWidth / 720.0f * (float)GetResY() / (float)SplitScreen::GetCurrentResY();
        }
        else if (GetDiff() < 0.999f)
            return 0.0f;
        const float aspect = GetHudAspectSetting();
        const float box = aspect > 0.0f ? (std::min)(view, aspect) : view;
        return (box - layout) / view;
    }

    // The side the game placed a player's gauges on: it depends on the player's HUD position option and aiming shoulder
    bool IsCockpitLeft(int player)
    {
        return bCockpitLeft[IsSplitScreenActive() && player == 1 ? 1 : 0].load(std::memory_order_relaxed);
    }

    // The player of a view (left, top, right, bottom)
    int GetViewPlayer(const int32_t* rect)
    {
        const auto second = GetPlayerViewport(1);
        return IsSplitScreenActive() && rect[0] == second[0] && rect[1] == second[1] ? 1 : 0;
    }

    // The gauges' position (x, y, z), after the game's sway with the camera: the side they are on
    SafetyHookInline shCockpitPosition = {};
    float* __fastcall CockpitPosition(void* unit, void* edx, float* position)
    {
        auto result = shCockpitPosition.unsafe_thiscall<float*>(unit, position);
        fCockpitAspectRef = (std::max)(GetAspectRatio(), defaultAspectRatio);
        // The unit's player at +0x60
        const int player = IsSplitScreenActive() && *reinterpret_cast<int32_t*>((uintptr_t)unit + 0x60) == GetViewportPlayer(1) ? 1 : 0;
        bCockpitLeft[player].store(position[0] < -1.0f, std::memory_order_relaxed);
        nCockpitPlaced.store(GetTickCount64(), std::memory_order_relaxed);
        return result;
    }
}

export class NativeMenuLayoutScope
{
    bool previous;
public:
    NativeMenuLayoutScope() : previous(bMenuText) { bMenuText = true; }
    ~NativeMenuLayoutScope() { bMenuText = previous; }
};

// Subtitles of cutscenes are placed by the game for the whole screen
export void SetSubtitlesNow()
{
    bSubtitlesNow = true;
}

// The cockpit screens' x shift in clip space (the objective markers drawn there move back by it)
export float GetCockpitProjectionShift(int player)
{
    const float shift = GetCockpitShift();
    return IsCockpitLeft(player) ? -shift : shift;
}

export float GetHudAspectRatioInv()
{
    return fAspectRatioInv;
}

class HUD
{
public:
    HUD()
    {
        WFP::onInitEvent() += []()
        {
            UpdateHudAspect();
            FixSettings().OnChange("MAIN.HudAspectRatioConstraint", UpdateHudAspect);

            // The layout's 9:16 factor, used to keep sprites with a fixed aspect square
            static const char* AspectRefs[] =
            {
                "D8 0D ? ? ? ? 6A 00 83 EC 08",
                "F3 0F 10 15 ? ? ? ? 2B C2",
                "F3 0F 10 05 ? ? ? ? F3 0F 5E C1 51 F3 0F 11 44 24",
                "F3 0F 10 05 ? ? ? ? F3 0F 5E C1 52",
                "F3 0F 59 05 ? ? ? ? F3 0F 11 44 24 ? F3 0F 10 05 ? ? ? ? F3 0F 11 44 24",
                "F3 0F 10 0D ? ? ? ? F3 0F 5E C8 0F 2F CB",
                "F3 0F 10 05 ? ? ? ? F3 0F 5E C1 F3 0F 11 44 24 ? F3 0F 11 44 24",
            };
            for (auto ref : AspectRefs)
            {
                auto pattern = hook::pattern(ref);
                injector::WriteMemory(pattern.get_first(ref[0] == 'D' ? 2 : 4), &fAspectRatioInv, true);
            }

            // HUD sprites
            auto pattern = hook::pattern("E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 54 24 24");
            auto pattern2 = hook::pattern("E8 ? ? ? ? 8B CE E8 ? ? ? ? 66 0F 6E 44 24 ? 8B 54 24 10");
            HudScale = (decltype(HudScale))injector::GetBranchDestination(pattern.get_first()).as_int();
            injector::MakeCALL(pattern.get_first(), HudScaleHook, true);
            injector::MakeCALL(pattern2.get_first(), HudScaleHook, true);

            // The layout scale functions
            pattern = hook::pattern("51 8B 0D ? ? ? ? E8 ? ? ? ? 83 F8 01 75 1F");
            injector::MakeJMP(pattern.get_first(), ScaleX, true);
            pattern = hook::pattern("8B 0D ? ? ? ? 83 EC 08 E8 ? ? ? ? 83 F8 01 75 2D");
            injector::MakeJMP(pattern.get_first(), ScaleY, true);
            pattern = hook::pattern("51 8B 0D ? ? ? ? E8 ? ? ? ? 83 F8 01 75 21");
            injector::MakeJMP(pattern.get_first(), ScaleX_stdcall, true);
            pattern = hook::pattern("8B 0D ? ? ? ? 83 EC 08 E8 ? ? ? ? 83 F8 01 75 2F");
            injector::MakeJMP(pattern.get_first(), ScaleY_stdcall, true);

            // Elements centered in the 16:9 box: panels
            static const char* CenteredX[] =
            {
                "E8 ? ? ? ? E8 ? ? ? ? 89 06 8B 74 24 18",
                "E8 ? ? ? ? D9 5E 10 F3 0F 2C 4E",
                "E8 ? ? ? ? D9 5C 24 3C 8B 45 0C",
            };
            for (auto ref : CenteredX)
            {
                pattern = hook::pattern(ref);
                injector::MakeCALL(pattern.get_first(), ScaleX_center, true);
            }

            // The dark background of messages (saving, confirmations): the width of the whole screen
            pattern = hook::pattern("E8 ? ? ? ? D9 5C 24 44 8B 4D 14");
            injector::MakeCALL(pattern.get_first(), ScaleX_stretch, true);

            // Rectangles: left edges stay, right edges of full-screen backgrounds go to the screen's right edge
            struct RectCall { const char* pattern; void* func; };
            static const RectCall RectCalls[] =
            {
                { "E8 ? ? ? ? D9 5E 04 8B 4C 24 14", ScaleX_stdcall },
                { "E8 ? ? ? ? D9 5E 0C 8B 44 24 1C", ScaleX_stretch_stdcall },
                { "E8 ? ? ? ? D9 5E 04 A1", ScaleX_layer_stdcall },               // pause background
                { "E8 ? ? ? ? D9 5E 0C A1", ScaleX_layer_stretch_stdcall },
                { "E8 ? ? ? ? D9 5E 04 8B 4C 24 18 51 8B CF E8 ? ? ? ? D9 5E 08 8B 54 24 1C 52 8B CF E8 ? ? ? ? D9 5E 0C", ScaleX_center_stdcall }, // weapon name background
                { "E8 ? ? ? ? D9 5E 0C 8B 44 24 20 50", ScaleX_stdcall },
                { "E8 ? ? ? ? D9 5E 04 8B 54 24 18 52 8B CF E8 ? ? ? ? D9 54 24 30", ScaleX_stdcall },
                { "E8 ? ? ? ? D9 56 0C DA 4C 24 20 8B 4C 24 24", ScaleX_stretch_stdcall },
                { "E8 ? ? ? ? D9 5E 04 8B 4C 24 18 51 8B CF E8 ? ? ? ? D9 5E 08 8B 54 24 1C 52 8B CF E8 ? ? ? ? D9 56 0C", ScaleX_stdcall },
                { "E8 ? ? ? ? D9 56 0C DA 4C 24 20 8B 4C 24 28", ScaleX_stretch_stdcall },
                { "E8 ? ? ? ? D9 5E 04 8B 54 24 18 52 8B CF E8 ? ? ? ? 83 EC 08", ScaleX_stdcall },
                { "E8 ? ? ? ? D9 5E 0C 8B 44 24 20 F3 0F 10 05", ScaleX_stretch_stdcall },
            };
            for (auto& call : RectCalls)
            {
                pattern = hook::pattern(call.pattern);
                injector::MakeCALL(pattern.get_first(), call.func, true);
            }

            // Pictures the game sizes by the screen's width, with a height that follows: the PAUSED text and the logo at
            // the start. On wider screens they were larger than on 16:9, and the overlay shader widens them.
            static auto FitWidth = [](SafetyHookContext& regs)
            {
                if (GetDiff() > 1.0f)
                    regs.esi = (uintptr_t)std::lround((float)(int32_t)regs.esi / GetDiff());
            };
            // After the height is known: the width before the shader widens it
            static auto KeepShape = [](SafetyHookContext& regs)
            {
                regs.esi = (uintptr_t)std::lround((float)(int32_t)regs.esi / GetOverlayScale());
            };
            pattern = hook::pattern("03 F2 8B CE C1 E1 04 2B CE 03 C9");
            static auto PausedTextHook = safetyhook::create_mid(pattern.get_first(2), FitWidth);
            pattern = hook::pattern("8B 91 38 45 00 00 8B C5 2B C6");
            static auto PausedTextShapeHook = safetyhook::create_mid(pattern.get_first(), KeepShape);
            pattern = hook::pattern("03 F2 8B C6 0F AF C5 99 F7 FF");
            static auto LogoHook = safetyhook::create_mid(pattern.get_first(2), FitWidth);
            pattern = hook::pattern("6A 00 55 57 6A 00 6A 00 51 8B 4C 24 48");
            static auto LogoShapeHook = safetyhook::create_mid(pattern.get_first(), KeepShape);

            // The gauges' position, after the game's sway with the camera
            pattern = hook::pattern("8B 81 0C 02 00 00 8B 80 24 33 00 00 85 C0 0F 84");
            shCockpitPosition = safetyhook::create_inline(pattern.get_first(), CockpitPosition);

            // The cockpit screens' projection, right after it is built: edi = the screen, the matrix at esp+0x50
            // (row vectors, w = -z): x' = x + shift * w
            pattern = hook::pattern("51 8B 0D ? ? ? ? F3 0F 11 04 24 56 E8 ? ? ? ? 46 83 FE 03");
            pCockpitManager = *pattern.get_first<uintptr_t*>(3);
            pattern = hook::pattern("E8 ? ? ? ? 85 DB 74 1E 83 7D 10 00 74 18");
            static auto CockpitProjectionHook = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
            {
                if (!IsCockpitScreen(regs.edi))
                    return;
                float shift = GetCockpitShift();
                if (shift == 0.0f)
                    return;
                // The view being drawn (the function's first argument): its rectangle at +0xBC
                const auto view = *reinterpret_cast<uintptr_t*>(regs.ebp + 8);
                if (IsCockpitLeft(GetViewPlayer(reinterpret_cast<const int32_t*>(view + 0xBC))))
                    shift = -shift;
                auto matrix = reinterpret_cast<float*>(regs.esp + 0x50);
                for (int row = 0; row < 4; ++row)
                    matrix[row * 4] += shift * matrix[row * 4 + 3];
            });

            // The gauges' vertical aspect compensation (16:9 / aspect): health and ammo of each character, their
            // digits and icons, and the radio messages
            static const struct { const char* pattern; size_t count; } AspectRefs16x9[] =
            {
                { "F3 0F 10 0D ? ? ? ? F3 0F 5E C8 F3 0F 5C 0D ? ? ? ? F3 0F 10 44 24 14 F3 0F 59 0D", 5 },
                { "F3 0F 10 15 ? ? ? ? F3 0F 5E D0 F3 0F 10 44 24 14 F3 0F 5C D1 F3 0F 59 15", 4 },
                { "F3 0F 10 25 ? ? ? ? F3 0F 5E E1 F3 0F 5C 25", 1 },
                { "F3 0F 10 15 ? ? ? ? 89 44 24 10 F3 0F 5E D1", 1 },
                { "F3 0F 10 15 ? ? ? ? F3 0F 5E D1 F3 0F 5C 15", 1 },
                { "F3 0F 10 15 ? ? ? ? F3 0F 5E D0 F3 0F 5C 15", 1 },
            };
            for (auto& ref : AspectRefs16x9)
            {
                pattern = hook::pattern(ref.pattern);
                pattern.count(ref.count).for_each_result([](hook::pattern_match match)
                {
                    const auto constant = *match.get<float*>(4);
                    if (*constant == defaultAspectRatio)
                        injector::WriteMemory(match.get<void>(4), &fCockpitAspectRef, true);
                });
            }
        };
    }
} HUD;
