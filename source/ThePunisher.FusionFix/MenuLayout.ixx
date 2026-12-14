module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module MenuLayout;


export namespace PunMenuLayout
{
    inline SafetyHookInline WidthHook, HeightHook, WidgetDrawHook;
    inline thread_local bool Drawing = false;
    inline int Width{}, Height{}, CanvasWidth{}, CanvasHeight{}, Left{}, Top{};
    inline void(__cdecl* Viewport)(int, int, int, int){};
    inline void(__cdecl* GetViewport)(int*, int*, int*, int*){};
    inline void(__cdecl* Colour)(int, int, int, int){};
    inline int(__cdecl* Fill)(int, int, int, int, int, int){};

    inline int __cdecl GetWidth()
    {
        return Drawing ? CanvasWidth : WidthHook.ccall<int>();
    }

    inline int __cdecl GetHeight()
    {
        return Drawing ? CanvasHeight : HeightHook.ccall<int>();
    }

    inline int __cdecl GetCanvasWidth()
    {
        return CanvasWidth;
    }

    inline int __cdecl GetCanvasHeight()
    {
        return CanvasHeight;
    }

    struct Scope
    {
        int x{}, y{}, width{}, height{};
        int* widget{};
        int widgetX{}, widgetY{};
        bool active{}, clipped{};
        explicit Scope(uintptr_t root)
        {
            if (Drawing) return;
            Drawing = active = true;
            if (CanvasWidth == Width && CanvasHeight == Height) return;
            // The parts of the menu are clipped relative to its root. The mouse tests between the drawing expect the root at 0, 0.
            widget = reinterpret_cast<int*>(root);
            widgetX = widget[11];
            widgetY = widget[12];
            widget[11] = Left;
            widget[12] = Top;
            widget[13] = CanvasWidth;
            widget[14] = CanvasHeight;
            GetViewport(&x, &y, &width, &height);
            Viewport(0, 0, Width, Height);
            Colour(0, 0, 0, 255);
            if (Left > 0)
                Fill(0, 0, Left, Height, 96, 0);
            if (Left + CanvasWidth < Width)
                Fill(Left + CanvasWidth, 0, Width - Left - CanvasWidth, Height, 96, 0);
            if (Top > 0)
                Fill(0, 0, Width, Top, 96, 0);
            if (Top + CanvasHeight < Height)
                Fill(0, Top + CanvasHeight, Width, Height - Top - CanvasHeight, 96, 0);
            Viewport(Left, Top, CanvasWidth, CanvasHeight);
            clipped = true;
        }
        ~Scope()
        {
            if (!active) return;
            Drawing = false;
            if (clipped)
            {
                Viewport(x, y, width, height);
                widget[11] = widgetX;
                widget[12] = widgetY;
            }
        }
    };

    // Every menu screen is the root of its widgets. Some screens draw more after their common parts: the enlarged
    // photos and clippings, the equipped weapons, the version number. All of it belongs on the canvas.
    inline uintptr_t ScreenFrame{};
    inline bool IsScreen(void* widget)
    {
        constexpr int parent = 10, frame = 11;
        return static_cast<uintptr_t*>(widget)[parent] == 0 && (*static_cast<uintptr_t**>(widget))[frame] == ScreenFrame;
    }

    inline uintptr_t __fastcall DrawWidget(void* widget, void*)
    {
        if (Drawing || !IsScreen(widget))
            return WidgetDrawHook.fastcall<uintptr_t>(widget, nullptr);
        Scope layout(reinterpret_cast<uintptr_t>(widget));
        return WidgetDrawHook.fastcall<uintptr_t>(widget, nullptr);
    }

    inline void Init(int width, int height)
    {
        auto widgetDraw = hook::pattern("83 EC 34 53 56 57 8D 44 24 10 50 8B F1 8D 4C 24 18 51");
        ScreenFrame = reinterpret_cast<uintptr_t>(hook::pattern("A0 ? ? ? ? 84 C0 56 8B F1 74 16 68 F9 00 00 00").get_first());
        auto screen = hook::pattern("A1 ? ? ? ? C3 CC CC CC CC CC CC CC CC CC CC A1 ? ? ? ? C3 CC CC CC CC CC CC CC CC CC CC 83 EC 44 A1 ? ? ? ? 89 44 24 40");
        auto viewport = hook::pattern("8B 4C 24 0C 8B 54 24 04 8B 44 24 10 83 EC 18 53 8B 5C 24 24 55 56");
        auto getViewport = hook::pattern("8B 0D ? ? ? ? 8B 44 24 04 8B 54 24 08 89 08 A1 ? ? ? ? 8B 4C 24 0C 89 02");
        auto colour = hook::pattern("8A 44 24 04 8A 4C 24 08 8A 54 24 0C A2 ? ? ? ? 8A 44 24");
        auto fill = hook::pattern("8B 4C 24 0C 8B 44 24 04 8B 54 24 08 81 EC 84 00 00 00 85 C9 53 55 56 57");
        Width = width;
        Height = height;
        CanvasWidth = std::min(width, static_cast<int>(std::lround(height * (4.0 / 3.0))));
        CanvasHeight = std::min(height, static_cast<int>(std::lround(width * (3.0 / 4.0))));
        Left = (width - CanvasWidth) / 2;
        Top = (height - CanvasHeight) / 2;
        Viewport = reinterpret_cast<decltype(Viewport)>(viewport.get_first());
        GetViewport = reinterpret_cast<decltype(GetViewport)>(getViewport.get_first());
        Colour = reinterpret_cast<decltype(Colour)>(colour.get_first());
        Fill = reinterpret_cast<decltype(Fill)>(fill.get_first());
        WidthHook = safetyhook::create_inline(screen.get_first(), GetWidth);
        HeightHook = safetyhook::create_inline(screen.get_first(16), GetHeight);
        WidgetDrawHook = safetyhook::create_inline(widgetDraw.get_first(), DrawWidget);
    }
}
