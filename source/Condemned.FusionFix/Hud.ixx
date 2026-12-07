module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include <charconv>
#include <limits>
#include <cmath>
#include <utility>
#include <format>
#include <string>
#include <algorithm>
#include <vector>

export module Hud;


// The HUD is laid out in an interface rectangle (left, top, right, bottom as parts of the screen) that the game fits
// to a 16:9 design box. It covers the whole screen instead (MAIN.HudAspectRatioConstraint Auto), or a centred box
// of the chosen aspect.
export namespace CondemnedHud
{
    inline std::atomic<float> constraint{ 0.0f };
    inline SafetyHookInline rectangleHook;
    inline float notebookRight = 0.0f;  // where the forensic notebook's pages end, in pixels

    inline float Number(std::string_view text)
    {
        while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
        while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
        float value = 0.0f;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
        if (text.empty() || parsed.ec != std::errc() || parsed.ptr != text.data() + text.size() || !std::isfinite(value) || value <= 0.0f)
            return 0.0f;
        return value;
    }

    // "Auto" (or anything unreadable) = 0, the whole screen; "W:H" or a decimal, clamped to 4:3 to 32:9
    inline float ParseAspect(std::string_view text)
    {
        const auto colon = text.find(':');
        float value = Number(colon == std::string_view::npos ? text : text.substr(0, colon));
        if (colon != std::string_view::npos)
        {
            const auto height = Number(text.substr(colon + 1));
            value = height > 0.0f ? value / height : 0.0f;
        }
        return std::isfinite(value) && value > 0.0f ? std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f) : 0.0f;
    }

    inline float* LayOut(float* rectangle, float width, float height)
    {
        rectangle[0] = rectangle[1] = 0.0f;
        rectangle[2] = rectangle[3] = 1.0f;
        const float box = constraint;
        if (!(width > 0.0f) || !(height > 0.0f) || box <= 0.0f)
            return rectangle;
        const float screen = width / height;
        if (box < screen)
        {
            rectangle[0] = (1.0f - box / screen) * 0.5f;
            rectangle[2] = 1.0f - rectangle[0];
        }
        else
        {
            rectangle[1] = (1.0f - screen / box) * 0.5f;
            rectangle[3] = 1.0f - rectangle[1];
        }
        return rectangle;
    }

    // A changed setting lays the HUD out again on the game's thread, as after a resolution change
    inline std::atomic<bool> relayout{ false };
    inline uint8_t** interfaceManager = nullptr;
    inline uint32_t hudOffset = 0;

    inline void Frame()
    {
        if (!relayout.exchange(false) || !interfaceManager || !*interfaceManager)
            return;
        const auto hud = *interfaceManager + hudOffset;
        using UpdateLayout = void(__thiscall*)(void*);
        reinterpret_cast<UpdateLayout>((*reinterpret_cast<void***>(hud))[6])(hud);
    }

    // Menus, loading screens, credits and subtitles have a 640x480 layout space that the game stretches to the screen,
    // made for 16:9. On wider screens their code reads a layout of its own with the size of a 16:9 area, so texts wrap,
    // centre and end as at 16:9, and their drawing and the mouse are moved to the centred area.
    struct Layout
    {
        uint32_t unused[4];
        float scaleX, scaleY;
        uint32_t width, height;
    };

    inline Layout menuLayout{ {}, 1.0f, 1.0f, 0, 0 };
    inline Layout* menuLayoutPointer = &menuLayout;
    inline float menuLeft = 0.0f;   // the area's left edge on the screen, in pixels
    inline thread_local int menuDepth = 0;
    inline SafetyHookInline ScreenSizeHook;

    // The game takes over the screen size; its menus may ask for it through their own layout
    inline void __fastcall ScreenSize(Layout* layout, void*)
    {
        ScreenSizeHook.unsafe_thiscall<void>(layout);
        const auto width = layout->width;
        menuLayout.width = (std::min)(width, uint32_t(std::lround(layout->height * (16.0f / 9.0f))));
        menuLayout.height = layout->height;
        menuLayout.scaleX = float(menuLayout.width) / 640.0f;
        menuLayout.scaleY = layout->scaleY;
        menuLeft = std::floor(float(width - menuLayout.width) * 0.5f);
    }

    // The screen-space transform's x row (scale, offset) of a draw inside the menus
    inline void MenuTransform(float scaleX, float& offsetX)
    {
        if (menuDepth > 0)
            offsetX += scaleX * menuLeft;
    }

    inline SafetyHookInline WindowMessageHook;

    inline LRESULT CALLBACK WindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message >= WM_MOUSEMOVE && message <= WM_RBUTTONDBLCLK)
            lParam = MAKELPARAM(short(LOWORD(lParam)) - int(menuLeft), HIWORD(lParam));
        return WindowMessageHook.unsafe_stdcall<LRESULT>(window, message, wParam, lParam);
    }

    // What draws in the 16:9 area: the screen manager (front end), the menu managers and their menus (in game), the
    // message box, the loading screen and the credits
    template<int Tag>
    struct MenuDraw
    {
        static inline SafetyHookInline hook;

        static uintptr_t __fastcall Draw(void* self, void*)
        {
            ++menuDepth;
            const auto result = hook.unsafe_thiscall<uintptr_t>(self);
            --menuDepth;
            return result;
        }

        static void Install(void* function)
        {
            hook = safetyhook::create_inline(function, &Draw);
        }
    };

    // Messages the game shows while it is busy ("rebinding textures"): drawn with the screen's own layout
    inline SafetyHookInline BusyMessageHook;

    inline int __fastcall BusyMessage(Layout* layout, void*, const wchar_t* text, int size)
    {
        const auto scale = std::exchange(layout->scaleX, menuLayout.scaleX);
        ++menuDepth;
        const auto result = BusyMessageHook.unsafe_thiscall<int>(layout, text, size);
        --menuDepth;
        layout->scaleX = scale;
        return result;
    }

    // Untextured quads over the whole area (the darkening behind the in-game menus, fades) cover the whole screen
    template<int Stride>
    bool Widen(float* quads, int count)
    {
        bool widened = false;
        const float width = float(menuLayout.width);
        for (float* quad = quads; quad != quads + count * 4 * Stride; quad += 4 * Stride)
        {
            float minX = quad[0], maxX = quad[0];
            bool flat = true;
            for (int v = 1; v < 4; ++v)
            {
                const float* vertex = quad + v * Stride;
                minX = (std::min)(minX, vertex[0]);
                maxX = (std::max)(maxX, vertex[0]);
                if constexpr (Stride > 4)
                    flat = flat && vertex[4] == quad[4] && vertex[5] == quad[5];
            }
            if (!flat || minX > 0.5f || maxX < width - 0.5f)
                continue;
            for (int v = 0; v < 4; ++v)
                quad[v * Stride] = quad[v * Stride] == minX ? -menuLeft - 1.0f : width + menuLeft + 1.0f;
            widened = true;
        }
        return widened;
    }

    using DrawFlatQuads = int(__thiscall*)(void*, float*, int);
    inline DrawFlatQuads DrawFlatQuadsOriginal = nullptr;

    // Position (3), colour
    inline int __fastcall FlatQuads(void* drawPrim, void*, float* quads, int count)
    {
        if (menuDepth > 0 && menuLeft > 0.0f)
            Widen<4>(quads, count);
        return DrawFlatQuadsOriginal(drawPrim, quads, count);
    }

    // Movie screens (menu backgrounds, extras, credits) place their video on the whole screen
    inline SafetyHookInline MovieFrameHook;

    inline void __stdcall MovieFrame(void* video)
    {
        const auto depth = std::exchange(menuDepth, 0);
        MovieFrameHook.unsafe_stdcall<void>(video);
        menuDepth = depth;
    }

    // The notebook's spine is at the right edge of the rectangle; its pages end a little inside it, behind the spine
    inline float* __stdcall Rectangle(float* rectangle, float width, float height)
    {
        LayOut(rectangle, width, height);
        notebookRight = rectangle[2] * width - height * 0.01f;
        return rectangle;
    }

    using DrawQuads = int(__thiscall*)(void*, float*, int);
    inline DrawQuads DrawQuadsOriginal = nullptr;

    // The forensic notebook: its closed pages lie beyond the spine, which the screen edge hid. They show in a HUD box
    // narrower than the screen, so they are cut off behind the spine.
    inline SafetyHookInline NotebookHook;
    inline uint32_t notebookItems = 0;
    inline uint8_t itemQuad = 0;
    inline thread_local const float* notebookSpine = nullptr;

    inline void __fastcall Notebook(uint8_t* notebook, void*)
    {
        notebookSpine = reinterpret_cast<const float*>(notebook + notebookItems + itemQuad);
        NotebookHook.unsafe_thiscall<void>(notebook);
        notebookSpine = nullptr;
    }

    // Cuts upright quads off at the given left and right edges; the caller's quads stay as they are
    inline float* CutQuads(float* quads, int count, float left, float right)
    {
        constexpr int stride = 6;   // per vertex: position (3), colour, u, v
        bool inside = true;
        for (int v = 0; v < count * 4; ++v)
            inside = inside && quads[v * stride] >= left && quads[v * stride] <= right;
        if (inside)
            return quads;
        static std::vector<float> cut;
        cut.assign(quads, quads + size_t(count) * 4 * stride);
        for (float* quad = cut.data(); quad != cut.data() + cut.size(); quad += 4 * stride)
        {
            const float* minimum = quad;
            const float* maximum = quad;
            for (int v = 1; v < 4; ++v)
            {
                const float* vertex = quad + v * stride;
                if (vertex[0] < minimum[0]) minimum = vertex;
                if (vertex[0] > maximum[0]) maximum = vertex;
            }
            const float x0 = minimum[0], x1 = maximum[0], u0 = minimum[4], u1 = maximum[4];
            if (x0 == x1)
                continue;
            for (int v = 0; v < 4; ++v)
            {
                float* vertex = quad + v * stride;
                if (vertex[0] != x0 && vertex[0] != x1)
                    continue;
                // Quads beyond an edge collapse on it
                const float x = (std::clamp)(vertex[0], left, right);
                vertex[4] = u0 + (u1 - u0) * (x - x0) / (x1 - x0);
                vertex[0] = x;
            }
        }
        return cut.data();
    }

    inline int __fastcall Quads(void* drawPrim, void*, float* quads, int count)
    {
        if (notebookSpine && quads != notebookSpine)
            quads = CutQuads(quads, count, std::numeric_limits<float>::lowest(), notebookRight);
        else if (menuDepth > 0 && menuLeft > 0.0f && !Widen<6>(quads, count))
            quads = CutQuads(quads, count, 0.0f, float(menuLayout.width));  // the menus park entries beyond the screen's edge
        return DrawQuadsOriginal(drawPrim, quads, count);
    }

    // Full-screen overlay effects (the death screen) without an aspect ratio of their own take the screen's, which
    // stretches them. Beyond 16:9 they keep the 16:9 shape, large enough to cover the screen.
    inline void InitOverlays()
    {
        auto pattern = hook::pattern(GetModuleHandleW(L"ClientFx.fxd"), "D8 74 24 38 D9 5C 24 5C 8B 77 3C 8B 06 83 C7 3C 48 50");
        static auto OverlayHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
        {
            const auto value = [&regs](uint32_t offset) -> float& { return *reinterpret_cast<float*>(regs.esp + offset); };
            const float screen = value(0x34) / value(0x30);
            if ((value(0x74) != 0.0f && value(0x38) != 0.0f) || screen <= 16.0f / 9.0f)
                return;
            value(0x5C) = 16.0f / 9.0f;
            value(0x44) *= screen / (16.0f / 9.0f);
        }); //0x100194F9
    }

    // An engine interface instance by its registered name ("ILTDrawPrim.Default", ...)
    inline void** EngineInterface(const char* name)
    {
        const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto sections = IMAGE_FIRST_SECTION(pe);
        const auto data = std::find_if(sections, sections + pe->FileHeader.NumberOfSections,
            [](const IMAGE_SECTION_HEADER& section) { return std::memcmp(section.Name, ".rdata", 6) == 0; });
        std::string bytes;
        for (const char* c = name; ; ++c)
        {
            bytes += std::format("{:02X} ", uint8_t(*c));
            if (!*c)
                break;
        }
        const auto start = base + data->VirtualAddress;
        const auto text = reinterpret_cast<uintptr_t>(hook::range_pattern(start, start + data->Misc.VirtualSize, bytes).get_first());
        const auto registration = std::format("6A 00 68 {:02X} {:02X} {:02X} {:02X} 68 ? ? ? ? E8 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 83 C4 10 C3",
            text & 0xFF, (text >> 8) & 0xFF, (text >> 16) & 0xFF, (text >> 24) & 0xFF);
        return *hook::pattern(registration).get_first<void**>(8);
    }

    inline void InitMenus(HMODULE gameClient)
    {
        auto drawPrim = *reinterpret_cast<void***>(EngineInterface("ILTDrawPrim.Default"));
        DrawQuadsOriginal = reinterpret_cast<DrawQuads>(drawPrim[17]);
        injector::WriteMemory(&drawPrim[17], &Quads, true);
        DrawFlatQuadsOriginal = reinterpret_cast<DrawFlatQuads>(drawPrim[16]);
        injector::WriteMemory(&drawPrim[16], &FlatQuads, true);

        const auto function = [gameClient](std::string_view bytes) { return hook::pattern(gameClient, bytes).get_first(); };
        ScreenSizeHook = safetyhook::create_inline(function("A1 ? ? ? ? 81 EC 98 00 00 00 85 C0 56 8B F1 74 ? 8D 4C 24 08 51 FF 50 40 DB 84 24"), &ScreenSize); //0x10073310

        // The code that reads the layout for the 16:9 area: from each of these functions on, over the given length
        struct Area
        {
            std::string_view first;
            uintptr_t length;
        };
        static constexpr Area areas[]
        {
            { "83 EC 08 56 57 8B F1 E8 ? ? ? ? 8D BE ? ? ? ? 8B CF E8 ? ? ? ? 8A 44 24 14 84 C0 74 6C", 0x8000 },   // menus and screens
            { "83 EC 40 57 8B F9 8B 47 08 85 C0 75 07 32 C0 5F 83 C4 40 C3", 0x400 },                               // credits
            { "83 EC 14 56 57 8B F1 E8 ? ? ? ? DB 86 ? ? ? ? A1 ? ? ? ? 8D BE", 0x400 },                            // finishing moves
            { "83 EC 30 8B 44 24 34 53 55 56 57 50 8B F1 E8 ? ? ? ? 8B CE E8 ? ? ? ? 33 ED", 0x400 },               // HUD messages
            { "51 53 56 8B F1 8B 86 ? ? ? ? DB 86 ? ? ? ? 85 C0 57 7D ? D8 05 ? ? ? ? 8B 3D", 0x1000 },             // subtitles
            { "81 EC 10 02 00 00 A1 ? ? ? ? 8B 40 08 53 8B 9C 24", 0x8000 },                                        // loading screen, in-game menus, message box
            { "81 EC 14 01 00 00 53 55 56 57 68 ? ? ? ? 8B E9 E8 ? ? ? ? 8B 45 08", 0x6000 },                       // display, extras and help screens
            { "83 EC 64 56 8B F1 8B 86 ? ? ? ? 50 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 11 6A 02 FF 52 2C", 0x1000 },         // screen manager
            { "55 8B EC 83 E4 F8 81 EC 54 04 00 00 8A 45 08 84 C0", 0x1000 },                                       // loaded ("press any key")
        };
        const auto layout = *hook::pattern(gameClient, "89 35 ? ? ? ? 89 5E 18 89 5E 1C B8 00 00 80 3F").get_first<uint32_t>(2); //0x1016F528
        auto references = hook::pattern(gameClient, std::format("{:02X} {:02X} {:02X} {:02X}", layout & 0xFF, (layout >> 8) & 0xFF, (layout >> 16) & 0xFF, layout >> 24));
        for (const auto& area : areas)
        {
            const auto first = reinterpret_cast<uintptr_t>(function(area.first));
            references.for_each_result([&](hook::pattern_match match)
            {
                const auto reference = match.get<Layout**>();
                if (reinterpret_cast<uintptr_t>(reference) - first < area.length)
                    injector::WriteMemory(reference, &menuLayoutPointer, true);
            });
        }

        auto pattern = hook::pattern(gameClient, "C7 06 ? ? ? ? 33 DB 57 8D 4E 74 89 5E 68");
        MenuDraw<0>::Install((*pattern.get_first<void**>(2))[23]);  // the screen manager's table, from its constructor
        MenuDraw<1>::Install(function("8A 41 30 84 C0 74 ? 8B 41 08 85 C0 74 ? 8B C8 8B 01 FF 60 10 C3"));
        MenuDraw<2>::Install(function("56 8B F1 8A 46 42 84 C0 74 ? 8A 86 ? ? ? ? 84 C0"));
        MenuDraw<3>::Install(function("8A 81 ? ? ? ? 84 C0 74 09 8B 41 2C 83 C1 2C FF 60 10 C3")); //0x1007D460
        MenuDraw<4>::Install(function("A1 ? ? ? ? 83 EC 08 56 8B F1 8B 88 ? ? ? ? 51 8D 4C 24 0C E8 ? ? ? ? 8B 46 28 83 F8 03 74")); //0x10077CB0
        MenuDraw<5>::Install(function("56 57 8B F9 8B 77 04 3B 77 08 74 1C 8D 64 24 00 8B 0E 8A 41 10")); //0x1003EAB0
        BusyMessageHook = safetyhook::create_inline(function("A1 ? ? ? ? 83 EC 20 53 33 DB 3B C3 57 8B F9 0F 84"), &BusyMessage); //0x10073760
        MovieFrameHook = safetyhook::create_inline(function("81 EC 94 00 00 00 53 8B 9C 24 9C 00 00 00 57 33 FF 3B DF 0F 84"), &MovieFrame); //0x100CC0C0
        WindowMessageHook = safetyhook::create_inline(function("56 8B 74 24 0C 81 FE 02 02 00 00 57 8B 7C 24 14 0F 87"), &WindowMessage); //0x1004BEB0

        // A subtitle on screen while the HUD is laid out again keeps its place; the game would centre it and move it down
        injector::WriteMemory<uint8_t>(hook::pattern(gameClient, "8A 8E ? ? ? ? 33 C0 3A C8 75 ? 89 44 24 18 DD D8").get_first(10), 0xEB, true); // jnz -> jmp, 0x10067F20

        // The extras viewer fits its pictures to the size it asks the renderer for
        static auto ExtrasPictureHook = safetyhook::create_mid(hook::pattern(gameClient, "FF 52 0C 8B 5C 24 18 8B 6C 24 1C 8B D3 69 D2 D0 02 00 00").get_first(3), [](SafetyHookContext& regs)
        {
            *reinterpret_cast<uint32_t*>(regs.esp + 0x18) = menuLayout.width;
            *reinterpret_cast<uint32_t*>(regs.esp + 0x1C) = menuLayout.height;
        }); //0x100C2E86
    }

    inline void Init(HMODULE gameClient)
    {
        InitMenus(gameClient);
        CallbackHandler::RegisterModuleLoadCallback(L"ClientFx.fxd", InitOverlays);
        auto pattern = hook::pattern(gameClient, "83 EC 08 8B 0D ? ? ? ? 85 C9 C7 44 24 04 00 00 10 3F C7 04 24 39 8E E3 3F");
        const auto refresh = []() { constraint = ParseAspect(FixSettings().String("MAIN.HudAspectRatioConstraint")); };
        refresh();
        FixSettings().OnChange("MAIN.HudAspectRatioConstraint", [refresh]()
        {
            refresh();
            relayout = true;
        });
        rectangleHook = safetyhook::create_inline(pattern.get_first(), Rectangle); //0x1006D5C0

        // The notebook's drawing with its items (the spine is the first one), and where an item keeps its quad
        pattern = hook::pattern(gameClient, "56 57 8B F9 8B 07 FF 50 2C 33 F6 EB ? 8D 49 00 8B 8E ? ? ? ? 69 C9 ? ? ? ? 8D 94 39");
        notebookItems = *pattern.get_first<uint32_t>(31);
        NotebookHook = safetyhook::create_inline(pattern.get_first(), &Notebook); //0x1005E4D0
        pattern = hook::pattern(gameClient, "83 EC 1C 56 8B 74 24 24 8B 86 ? ? ? ? 85 C0 74 ? 8B 0D ? ? ? ? 8B 11 50 FF 52 1C 8B 0D ? ? ? ? 8B 01 6A 01 8D 56 ? 52");
        itemQuad = *pattern.get_first<uint8_t>(42);

        pattern = hook::pattern(gameClient, "88 9E ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 8B 91 ? ? ? ? 81 C1 ? ? ? ? 6A 03 FF 52 3C");
        interfaceManager = *pattern.get_first<uint8_t**>(13);
        hudOffset = *pattern.get_first<uint32_t>(19);
    }
}
