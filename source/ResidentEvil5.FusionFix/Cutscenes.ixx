module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>

export module Cutscenes;

// In-engine cutscenes. The game shows them in its cinema layout (game mode 7): on a 16:9 screen a full-width view with
// bars above and below (a 2.35:1 picture), on wider screens a centred 2.35:1 view. Its cutscene cameras keep their
// horizontal field of view, so the picture's height follows the view's shape. MAIN.CutsceneBorders chooses the
// borders as in the other Resident Evil fixes: Letterbox keeps the bars above and below, Pillarbox keeps the picture
// inside the 16:9 box on wider screens, Both looks like the game on a 16:9 screen, Off fills the screen. The picture
// keeps the vertical framing of the 2.35:1 view in every mode: without the bars it fills the height (nothing the bars
// hid is shown), wider views show more at the sides.

namespace
{
    constexpr float CinemaAspect = 16.0f / 9.0f * 1.3235294f;   // the game's cinema view: 2.353:1
    constexpr float BarTop = 0.12222222f;                       // the game's bars on a 16:9 screen, part of the height
    constexpr float BarBottom = 0.87777776f;

    struct Rect
    {
        int32_t left, top, right, bottom;
    };

    const int* pBorders = nullptr;
    GameRef<uintptr_t> Screen;      // +0x50 width, +0x54 height
    GameRef<uintptr_t> Main;        // +0x1042C game state, its +0x558 the game mode (7 = cutscene)
    std::atomic<uintptr_t> Views{ 0 };   // the view manager: +0x2F94 = set the views up again

    bool InCutscene()
    {
        if (!Main.is_initialized() || !Main)
            return false;
        const auto state = *reinterpret_cast<uintptr_t*>(Main + 0x1042C);
        return state && *reinterpret_cast<int32_t*>(state + 0x558) == 7;
    }

    int32_t SubtitleSize(uintptr_t messages)
    {
        const auto language = *reinterpret_cast<int32_t*>(messages + 0x2F644);
        return (language == 0 || language == 9 || language == 10) ? 40 : 36;
    }

    // The screen's shape against 16:9: below 1 = narrower
    float ScreenRatio()
    {
        return float(*reinterpret_cast<int32_t*>(Screen + 0x50)) / float(*reinterpret_cast<int32_t*>(Screen + 0x54)) * 9.0f / 16.0f;
    }

    // The top of the first line of gameplay dialogue, in the 720 units of the screen's height
    float GameplaySubtitleTop(float size)
    {
        const float ratio = (std::min)(ScreenRatio(), 1.0f);
        return 540.0f - size * 0.5f + (1.0f / ratio + 1.0f - ratio) * 85.0f;
    }

    // The end of the last line in cutscenes with the bars above and below, in the same units from the top of their view
    float CutsceneSubtitleBottom()
    {
        return 225.0f + (std::min)(ScreenRatio(), 1.0f) * 300.0f;
    }

    // The cutscene view for a screen of width x height
    Rect CinemaView(int32_t width, int32_t height, int borders)
    {
        float left = 0.0f, top = 0.0f, w = float(width), h = float(height);
        if ((borders & 2) && w / h > 16.0f / 9.0f)
        {
            w = h * 16.0f / 9.0f;
            left = (float(width) - w) / 2.0f;
        }
        if (borders & 1)
        {
            // the bars of a 16:9 frame of this width, or of the frame's height on narrower screens
            const float frame = (std::min)(h, w * 9.0f / 16.0f);
            top = (h - frame) / 2.0f + frame * BarTop;
            h = frame * (BarBottom - BarTop);
        }
        return { int32_t(left), int32_t(top), int32_t(left + w), int32_t(top + h) };
    }

    // The game's own placement of cutscene subtitles fits its bars on screens up to 16:9. On wider ones the game has a
    // view without bars, so its placement would be below the picture.
    bool KeepsGamePlacement()
    {
        return (*pBorders & 1) && ScreenRatio() < 1.01f;
    }

    // Left and top of a block of subtitles in the cutscene view. The 2D transform starts at the view's corner.
    void PlaceSubtitles(float* position, float size, float textWidth, float textHeight)
    {
        const auto width = *reinterpret_cast<int32_t*>(Screen + 0x50);
        const auto view = CinemaView(width, *reinterpret_cast<int32_t*>(Screen + 0x54), *pBorders);
        position[0] = 640.0f * float(view.right - view.left) / float(width) - textWidth * 0.5f;
        position[1] = (*pBorders & 1) ? CutsceneSubtitleBottom() - textHeight : GameplaySubtitleTop(size);
    }
}

export namespace Cutscenes
{
    bool IsActive()
    {
        return InCutscene();
    }

    void Init()
    {
        pBorders = &FixSettings().Int("MAIN.CutsceneBorders");
        FixSettings().OnChange("MAIN.CutsceneBorders", []()
        {
            if (const auto views = Views.load(std::memory_order_relaxed))
                *reinterpret_cast<uint8_t*>(views + 0x2F94) = 1;
        });

        auto screen = hook::pattern("A1 ? ? ? ? 8B 70 50 8B 78 54 A1 ? ? ? ? 8B 88 2C 04 01 00 E8");
        Screen.SetAddress(*screen.get_first<uintptr_t*>(1));
        Main.SetAddress(*screen.get_first<uintptr_t*>(12));

        // The cinema layout's view (left, top, right, bottom), passed to the view setup
        auto pattern = hook::pattern("89 44 24 28 89 54 24 2C 89 7C 24 30 E8");
        static auto ViewHook = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext& regs)
        {
            Views.store(regs.esi, std::memory_order_relaxed);
            if (!Screen)
                return;
            auto& rect = **reinterpret_cast<Rect**>(regs.esp + 4);
            rect = CinemaView(*reinterpret_cast<int32_t*>(Screen + 0x50), *reinterpret_cast<int32_t*>(Screen + 0x54), *pBorders);
        });

        // On screens up to 16:9 the cinema layout adds an edge mask: two thin black lines (3 of 720 units) over the
        // top and bottom edges of the view. The bottom one sits 545 units below the view's top, the height of the
        // game's 2.35:1 view on a 16:9 screen; on narrower screens it falls into the bottom bar. A taller view (no
        // letterbox) would get it across the lower part of the picture, so there the mask isn't drawn
        pattern = hook::pattern("83 EC 18 53 55 8B 6C 24 24 8B 45 08 56 57 8B F9 8B 88 FC 01 00 00");
        static SafetyHookInline EdgeMaskHook = safetyhook::create_inline(pattern.get_first(), static_cast<void(__fastcall*)(void*, void*, void*)>(
            [](void* mask, void*, void* context)
        {
            if (!Screen)
                return;
            const auto height = *reinterpret_cast<int32_t*>(Screen + 0x54);
            const auto view = CinemaView(*reinterpret_cast<int32_t*>(Screen + 0x50), height, *pBorders);
            if (float(view.top) + 545.0f * float(height) / 720.0f < float(view.bottom) - 1.0f)
                return;
            EdgeMaskHook.unsafe_thiscall(mask, context);
        }));

        // sEvent submits the dialogue of both the opening movie and in-engine scenes here. It measures the
        // whole block and places its last line above the lower bar. Gameplay radio dialogue instead anchors
        // the first line at 540 plus an aspect-dependent margin, with a larger font for languages 0, 9 and 10.
        // Leave the separate per-player message calls in split screen and the other event graphics alone.
        pattern = hook::pattern("68 00 24 00 00 8D 44 24 30 50 03 D5 52 6A 06 E8");
        static auto MeasureSubtitleHook = safetyhook::create_mid(pattern.get_first(15), [](SafetyHookContext& regs)
        {
            if (!InCutscene() || KeepsGamePlacement())
                return;
            auto font = reinterpret_cast<int32_t*>(regs.esp + 16);
            font[0] = font[1] = SubtitleSize(regs.ecx);
        });

        pattern = hook::pattern("68 00 24 00 00 83 EC 08 D9 5C 24 04 03 D5 D9 EE D9 1C 24 52 6A 06 E8");
        static auto SubtitleHook = safetyhook::create_mid(pattern.get_first(22), [](SafetyHookContext& regs)
        {
            if (!InCutscene() || KeepsGamePlacement())
                return;

            // Automatic centring (0x400) uses the original cinema frame. Centre the measured block in the actual view
            // instead.
            const float size = float(SubtitleSize(regs.ecx));
            auto font = reinterpret_cast<float*>(regs.esp + 24);
            *reinterpret_cast<uint32_t*>(regs.esp + 16) &= ~0x400u;
            PlaceSubtitles(reinterpret_cast<float*>(regs.esp + 8), size, *reinterpret_cast<float*>(regs.esp + 0x5C), *reinterpret_cast<float*>(regs.esp + 0x60));
            font[0] = font[1] = size;
            // Use the font's spacing as in the measurement and gameplay, including for the larger font.
            *reinterpret_cast<float*>(regs.esp + 36) = -1.0f;
        });

        // Scenes that only switch to a scripted camera (a look at a broken ladder, for example) use the cinema layout
        // too, but their dialogue is the radio dialogue of gameplay. On screens up to 2.35:1 the game moves that up in
        // the cinema layout, by the margin that puts it lower in gameplay. It gets the place of the other subtitles.
        // Message kind 5 is the text of files and notes with its own place.
        pattern = hook::pattern("A1 ? ? ? ? 8B 88 2C 04 01 00 E8 ? ? ? ? 83 F8 01 0F 85 ? ? ? ? F3 0F 2C 4C 24 14");
        static auto RadioSubtitleHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (!InCutscene() || *reinterpret_cast<uint8_t*>(regs.esi + 1) == 5)
                return;
            float position[2];
            PlaceSubtitles(position, *reinterpret_cast<float*>(regs.esp + 0x10), *reinterpret_cast<float*>(regs.esp + 0x38), *reinterpret_cast<float*>(regs.esp + 0x3C));
            *reinterpret_cast<float*>(regs.esp + 0x14) = position[0];
            *reinterpret_cast<float*>(regs.esp + 0x54) = position[1];
        });

        // The cutscene cameras' projection: with the horizontal field of view flag (+0x104) the game scales the
        // matrix by the view's aspect (+0x20); the fix keeps the vertical extent of the 2.35:1 view
        pattern = hook::pattern("F3 0F 59 46 20 F3 0F 11 47 14 5F 5E");
        static auto ProjectionHook = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
        {
            const auto camera = regs.esi;
            if (!*reinterpret_cast<uint32_t*>(camera + 0x104) || !InCutscene())
                return;
            const float aspect = *reinterpret_cast<float*>(camera + 0x20);
            if (!(aspect > 0.0f))
                return;
            auto matrix = reinterpret_cast<float*>(regs.edi);
            const float scale = CinemaAspect / aspect;
            matrix[0] *= scale;
            matrix[5] *= scale;
        });
    }
}
