module;

#include <stdafx.h>
#include "FixSettings.hpp"


export module Cinema;

import ComVars;
import Window;

export namespace TrueCrimeCinema
{
    // Story scenes draw black bars whose picture height follows the screen width: 312 of 640 at full slide-in, so the
    // original 4:3 screen showed a 640:312 picture. Both keeps that framing at any aspect ratio (side bars on wider
    // screens), Pillarbox keeps the 4:3 view, Letterbox keeps the 4:3 bar height and widens the view.
    inline constexpr float CinemaAspect = 640.0f / 312.0f;
    inline constexpr int FullSlide = 68;

    inline SafetyHookInline LetterboxHook;
    inline thread_local int PictureWidth = 0;
    struct DrawNode
    {
        const DrawNode* next;
        const DrawNode* previous;
        const int* object;
    };
    inline const DrawNode* const* DrawList = nullptr;

    inline int Borders()
    {
        return std::clamp(ReadNumericSetting("MAIN.CutsceneBorders", 3), 0, 3);
    }

    inline bool Active()
    {
        const auto controller = Controller.get();
        if (!controller)
            return false;
        const auto bars = *reinterpret_cast<const int* const*>(controller + 0xE0);
        if (!bars || bars[1] == 2)
            return false;
        for (auto node = *DrawList; node && node->next; node = node->next)
        {
            if (node->object == bars)
                return true;
        }
        return false;
    }

    // Width of the picture area that shows the original framing (side bars cover the rest).
    inline float Width()
    {
        const auto width = static_cast<float>(TrueCrimeWindow::Width);
        const auto height = static_cast<float>(TrueCrimeWindow::Height);
        switch (Borders())
        {
            case 3:
                return std::min(width, height * CinemaAspect);
            case 2:
                return std::min(width, height * (4.0f / 3.0f));
            case 1:
                return width;
            default:
                return 0.0f;
        }
    }

    // Aspect ratio for the camera: Hor+ outside story scenes and with the borders off, otherwise the original
    // horizontal view across the picture area. Letterbox keeps the Hor+ view: its bars cover the same share of the
    // height as at 4:3, so the picture between them shows the original height and more at the sides.
    inline float CameraAspect(float aspect)
    {
        if (!Active() || Borders() == 1)
            return aspect;
        const float picture = Width();
        if (picture <= 0.0f)
            return aspect;
        return 4.0f / 3.0f * static_cast<float>(TrueCrimeWindow::Width) / picture;
    }

    // The game's 2D calls used by its bars
    inline void* Context = nullptr;
    inline uintptr_t (__fastcall* Begin)(void*, void*) = nullptr;
    inline void (__fastcall* Mode)(uintptr_t, void*, int) = nullptr;
    inline void (__fastcall* Blend)(uintptr_t, void*, int, int) = nullptr;
    inline void (__fastcall* Rectangle)(uintptr_t, void*, float, float, float, float, uint32_t, int) = nullptr;
    inline void (__fastcall* End)(uintptr_t, void*) = nullptr;

    inline void SideBars()
    {
        const auto width = static_cast<float>(TrueCrimeWindow::Width);
        const auto height = static_cast<float>(TrueCrimeWindow::Height);
        const float picture = Width();
        const float side = picture > 0.0f ? std::floor((width - picture) * 0.5f) : 0.0f;
        if (side <= 0.0f || !End)
            return;
        const auto renderer = Begin(Context, nullptr);
        Mode(renderer, nullptr, 2);
        Blend(renderer, nullptr, 7, 8);
        Rectangle(renderer, nullptr, 0.0f, 0.0f, side + 1.0f, height + 1.0f, 0xFF000000, 0);
        Rectangle(renderer, nullptr, width - side, 0.0f, width + 1.0f, height + 1.0f, 0xFF000000, 0);
        End(renderer, nullptr);
    }

    inline int __fastcall Letterbox(int* box, void*, int pass, int a2, int a3, int a4)
    {
        if (pass != 4)
            return LetterboxHook.thiscall<int>(box, pass, a2, a3, a4);
        // box[1]: 1 sliding in, 2 sliding out; box[2]: slide position
        if (FixSettings().Get("MAIN.AnimatedCutsceneBorders") == "0")
        {
            if (box[1] == 1)
                box[2] = FullSlide - 1;
            else if (box[1] == 2)
                box[2] = 1;
        }
        // The bar height is derived from the width the game reads: picture height = width * visible / 640. Letterbox
        // gives it the 4:3 width so the bars cover the same share of the height as in the original, Both the picture
        // width. Bars thinner than a pixel, or switched off, are moved off screen (an empty bar still draws a row).
        const int borders = Borders();
        const int state = box[1];
        const int slide = std::clamp(box[2] + (state == 1 ? 1 : state == 2 ? -1 : 0),
            0, FullSlide);
        const float visible = 448.0f - 2.0f * static_cast<float>(slide);
        const auto height = static_cast<float>(TrueCrimeWindow::Height);
        const int hidden = static_cast<int>(std::ceil((height + 4.0f) * 640.0f / visible));
        if (borders == 0 || borders == 2)
            PictureWidth = hidden;
        else if (borders == 1)
            PictureWidth = static_cast<int>(std::lround(height * (4.0f / 3.0f)));
        else
            PictureWidth = static_cast<int>(std::lround(Width()));
        if (static_cast<float>(PictureWidth) * visible / 640.0f > height - 2.0f)
            PictureWidth = std::max(PictureWidth, hidden);
        const int result = LetterboxHook.thiscall<int>(box, pass, a2, a3, a4);
        PictureWidth = 0;
        if (state != 2 || slide > 0)
            SideBars();
        return result;
    }

    // The bars' height is derived from the screen width read at this call
    inline int (__cdecl* ScreenWidth)() = nullptr;
    inline int __cdecl BarWidth()
    {
        return PictureWidth ? PictureWidth : ScreenWidth();
    }

    inline void Init()
    {
        // Story entry queues the controller's letterbox in the renderer's native draw list.
        auto queue = hook::pattern("C7 40 04 01 00 00 00 89 58 08 8B 8E E0 00 00 00 6A 01 51 B9 ? ? ? ? E8 ? ? ? ? 8B 44 24 38");
        DrawList = reinterpret_cast<const DrawNode* const*>(*queue.get_first<uintptr_t>(20) + 0x104);
        auto letterbox = hook::pattern("8B 44 24 04 83 EC 14 83 F8 04 56 8B F1 0F 85 ? ? ? ? 53 55 E8");
        auto at = [&](ptrdiff_t offset) { return letterbox.get_first<uint8_t>(offset); };
        uint8_t* width = nullptr;
        // Calls inside the bar drawing: renderer, mode, blending, rectangles, end
        if (!letterbox.empty()) // TrueCrime_.exe
        {
            width = at(0x90);
            Context = *reinterpret_cast<void**>(at(0xD2));
            Begin = reinterpret_cast<decltype(Begin)>(injector::GetBranchDestination(at(0xEC)).as_int());
            Mode = reinterpret_cast<decltype(Mode)>(injector::GetBranchDestination(at(0xF7)).as_int());
            Blend = reinterpret_cast<decltype(Blend)>(injector::GetBranchDestination(at(0x102)).as_int());
            Rectangle = reinterpret_cast<decltype(Rectangle)>(injector::GetBranchDestination(at(0x132)).as_int());
            End = reinterpret_cast<decltype(End)>(injector::GetBranchDestination(at(0x176)).as_int());
        }
        else // TrueCrimeMB.exe: the bars go through a rectangle helper that calls the float rectangle
        {
            letterbox = hook::pattern("8B 44 24 04 83 EC 18 83 F8 04 56 8B F1 75 ? 53 33 DB 57");
            width = at(0x9E);
            Context = *reinterpret_cast<void**>(at(0xE1));
            Begin = reinterpret_cast<decltype(Begin)>(injector::GetBranchDestination(at(0xFB)).as_int());
            Mode = reinterpret_cast<decltype(Mode)>(injector::GetBranchDestination(at(0x106)).as_int());
            Blend = reinterpret_cast<decltype(Blend)>(injector::GetBranchDestination(at(0x111)).as_int());
            const auto helper = injector::GetBranchDestination(at(0x123)).as_int();
            Rectangle = reinterpret_cast<decltype(Rectangle)>(injector::GetBranchDestination(helper + 0x58).as_int());
            End = reinterpret_cast<decltype(End)>(injector::GetBranchDestination(at(0x138)).as_int());
        }
        ScreenWidth = reinterpret_cast<decltype(ScreenWidth)>(injector::GetBranchDestination(width).as_int());
        injector::MakeCALL(width, BarWidth, true);
        LetterboxHook = safetyhook::create_inline(letterbox.get_first(), Letterbox);
    }
}
