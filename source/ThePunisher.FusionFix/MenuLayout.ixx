module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module MenuLayout;

import ComVars;

export namespace PunMenuLayout
{
    // How the game's 2D functions place what they draw: canvas units to pixels of the screen
    struct Transform
    {
        bool active{};
        float scaleX{ 1.0f }, scaleY{ 1.0f };
        float offsetX{}, offsetY{};
        // The reticle grows around a point of the screen instead
        bool anchored{}, anchorKnown{};
        float anchorX{}, anchorY{};
        // Fills across the whole menu canvas continue to the edges of the screen
        bool menu{};
    };
    inline thread_local Transform Current;

    // All four layouts of gui.tbl use the same artwork and fonts at the same pixel size, so only the 640x480 one shows the
    // menus at their intended share of the screen. The menus are laid out for 640x480 and enlarged to the largest 4:3
    // frame in the middle of the screen.
    constexpr int CanvasWidth{ 640 };
    constexpr int CanvasHeight{ 480 };

    inline SafetyHookInline WidthHook, HeightHook, WidgetDrawHook;
    inline thread_local bool Drawing = false;
    inline int Width{}, Height{}, FrameWidth{}, FrameHeight{}, Left{}, Top{};
    inline float Scale{ 1.0f };
    inline void(__cdecl* Viewport)(int, int, int, int){};
    inline void(__cdecl* GetViewport)(int*, int*, int*, int*){};
    inline void(__cdecl* Colour)(int, int, int, int){};
    inline int(__cdecl* Fill)(int, int, int, int, int, int){};
    inline bool(__cdecl* InLevel)(){};
    // Set when a frame got black sides beside the canvas; the end of the frame takes it
    inline std::atomic_bool SidesFilled{};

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

    inline Transform MenuTransform()
    {
        Transform transform{ true, Scale, Scale, static_cast<float>(Left), static_cast<float>(Top) };
        transform.menu = true;
        return transform;
    }

    // A point of the screen on the menus' canvas
    inline void ToCanvas(int* x, int* y)
    {
        *x = static_cast<int>(std::floor((*x - Left) / Scale));
        *y = static_cast<int>(std::floor((*y - Top) / Scale));
    }

    struct Scope
    {
        int x{}, y{}, width{}, height{};
        int screenWidth{}, screenHeight{};
        int* widget{};
        int widgetX{}, widgetY{};
        Transform transform{};
        bool active{};
        // A menu screen, or the question windows over it without a root. The loading screens fill the sides themselves.
        explicit Scope(uintptr_t root = 0, bool sides = false)
        {
            if (Drawing) return;
            Drawing = active = true;
            GetViewport(&x, &y, &width, &height);
            widget = reinterpret_cast<int*>(root);
            if (widget)
            {
                // The parts of the menu are clipped relative to its root. The mouse tests between the drawing expect the root at 0, 0.
                widgetX = widget[11];
                widgetY = widget[12];
                widget[11] = 0;
                widget[12] = 0;
                widget[13] = CanvasWidth;
                widget[14] = CanvasHeight;
            }
            // Outside a level nothing else is drawn beside the frame. In a level the paused game shows there.
            if ((sides || (widget && !InLevel())) && (Left > 0 || Top > 0))
            {
                SidesFilled.store(true, std::memory_order_relaxed);
                Viewport(0, 0, Width, Height);
                Colour(0, 0, 0, 255);
                if (Left > 0)
                {
                    Fill(0, 0, Left, Height, 96, 0);
                    Fill(Left + FrameWidth, 0, Width - Left - FrameWidth, Height, 96, 0);
                }
                if (Top > 0)
                {
                    Fill(0, 0, Width, Top, 96, 0);
                    Fill(0, Top + FrameHeight, Width, Height - Top - FrameHeight, 96, 0);
                }
            }
            transform = Current;
            Current = MenuTransform();
            screenWidth = dword_913250;
            screenHeight = dword_913254;
            dword_913250 = CanvasWidth;
            dword_913254 = CanvasHeight;
            Viewport(0, 0, CanvasWidth, CanvasHeight);
        }
        ~Scope()
        {
            if (!active) return;
            Drawing = false;
            Current = transform;
            dword_913250 = screenWidth;
            dword_913254 = screenHeight;
            Viewport(x, y, width, height);
            if (widget)
            {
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
        // The menu screens ask this too, to put fills in place of the pictures of their top and bottom
        auto inLevel = hook::pattern("A0 ? ? ? ? 24 01 C3 CC");
        Width = width;
        Height = height;
        FrameHeight = std::min(height, static_cast<int>(std::lround(width * (3.0 / 4.0))));
        Scale = static_cast<float>(FrameHeight) / CanvasHeight;
        FrameWidth = std::min(width, static_cast<int>(std::lround(CanvasWidth * Scale)));
        Left = (width - FrameWidth) / 2;
        Top = (height - FrameHeight) / 2;
        Viewport = reinterpret_cast<decltype(Viewport)>(viewport.get_first());
        GetViewport = reinterpret_cast<decltype(GetViewport)>(getViewport.get_first());
        Colour = reinterpret_cast<decltype(Colour)>(colour.get_first());
        Fill = reinterpret_cast<decltype(Fill)>(fill.get_first());
        InLevel = reinterpret_cast<decltype(InLevel)>(inLevel.get_first());
        WidthHook = safetyhook::create_inline(screen.get_first(), GetWidth);
        HeightHook = safetyhook::create_inline(screen.get_first(16), GetHeight);
        WidgetDrawHook = safetyhook::create_inline(widgetDraw.get_first(), DrawWidget);
    }
}
