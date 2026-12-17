module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>
#include <mutex>
#include <unordered_map>

export module Hud;

import SplitScreen;

// The HUD. Every 2D layout is drawn in a 1280x720 space that the renderer fits into a centred 16:9 box on wider
// screens. The HUD layouts (cockpit: life gauges, ammo, partner, action buttons, prompts, saving notice) are spread to
// the box of MAIN.HudAspectRatioConstraint (Auto = the whole screen): each top-level element (one whose parents all
// sit at x 0) on the left third of the layout moves left by the box's extra margin, one on the right third moves
// right, the rest stays centred. The move is made in the element's own position before the game builds its world
// matrix, so its children and the texts the game places from that position move with it. Texts the game places from its
// own numbers beside such an element (chapter title, saving notice, button prompts, items to pick up) get the element's
// move. Markers projected from 3D positions keep their place. Menus and full screens (inventory, map, loading) stay in the 16:9 box. In split screen
// each player's HUD box is spread the same way within that player's view (SplitScreen); in a view taller than the split
// HUD box (side by side) the groups at the top or bottom of the box move to the top or bottom of the view.

namespace
{
    template<class T>
    T& Field(uintptr_t object, uint32_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    GameRef<uintptr_t> Screen;      // +0x50 width, +0x54 height
    GameRef<uintptr_t> Renderer;    // +0x4EE0 2D fit mode: 2 = fit height (16:9 box), 3 = fit width

    std::atomic<float> HudAspect{ 0.0f };   // 0 = Auto

    void ReadHudAspect()
    {
        const auto text = FixSettings().String("MAIN.HudAspectRatioConstraint");
        float value = 0.0f, w = 0.0f, h = 0.0f;
        if (sscanf_s(text.c_str(), "%f:%f", &w, &h) == 2 && w > 0.0f && h > 0.0f)
            value = w / h;
        else if (sscanf_s(text.c_str(), "%f", &w) == 1 && w > 0.0f)
            value = w;
        if (value > 0.0f)
            value = std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f);
        HudAspect = value;
    }

    // How far the element at x moves to the right, in layout units (1280 across the 16:9 box)
    float HudShift(float x)
    {
        if (!Screen.is_initialized() || !Screen || !Renderer.is_initialized() || !Renderer)
            return 0.0f;
        if (SplitScreen::IsActive())
            return SplitScreen::HudShift(x, HudAspect.load());
        const int width = Field<int32_t>(Screen, 0x50);
        const int height = Field<int32_t>(Screen, 0x54);
        if (width <= 0 || height <= 0)
            return 0.0f;
        const float screen = float(width) / float(height);
        const float box = Field<int32_t>(Renderer, 0x4EE0) == 2 ? 16.0f / 9.0f : screen;
        float target = HudAspect.load();
        if (target <= 0.0f || target > screen)
            target = screen;
        const float spread = (target / box - 1.0f) * 640.0f;
        return x < 1280.0f / 3.0f ? -spread : x > 1280.0f * 2.0f / 3.0f ? spread : 0.0f;
    }

    struct Element
    {
        bool hud = false;
        bool projected = false;
        bool shifted = false;
        bool shiftedY = false;
        float base = 0.0f;
        float written = 0.0f;
        float baseY = 0.0f;
        float writtenY = 0.0f;
        float low = 0.0f;           // a group's extent: its children's offsets from it, in layout units
        float high = 0.0f;
    };

    std::mutex Mutex;
    std::unordered_map<uintptr_t, Element> Elements;
    std::unordered_map<uintptr_t, uintptr_t> Containers;   // element list -> its items, registered once

    bool IsHudLayout(std::string_view name)
    {
        for (auto screen : { "cp_load", "cp_map" })
            if (name.find(screen) != name.npos)
                return false;
        // The inventory (slot\cp_bukislot) stays where the game draws it
        return name.find("\\cockpit\\") != name.npos;
    }

    // A layout (uLayoutSpr) updates its elements: the first time, its elements are registered as HUD or not
    SafetyHookInline LayoutMoveHook;
    void __fastcall LayoutMove(uintptr_t layout, void*)
    {
        if (const auto resource = Field<uintptr_t>(layout, 0x18))
        {
            const auto list = Field<uint8_t>(layout, 0x38) ? resource + 0x60 : layout + 0x1C;
            const auto count = Field<uint32_t>(list, 0x0C);
            const auto items = Field<uintptr_t>(list, 0x18);
            std::lock_guard lock(Mutex);
            auto& known = Containers[list];
            if (known != items + count)
            {
                known = items + count;
                const char* path = reinterpret_cast<const char*>(resource + 4);
                const bool hud = IsHudLayout(std::string_view(path, strnlen(path, 64)));
                for (uint32_t i = 0; i < count; ++i)
                {
                    if (const auto e = reinterpret_cast<uintptr_t*>(items)[i])
                    {
                        auto& state = Elements[e];
                        state = {};
                        state.hud = hud;
                    }
                }
            }
        }
        LayoutMoveHook.unsafe_thiscall(layout);
    }

    thread_local int Projecting = 0;

    uintptr_t Parent(uintptr_t e)
    {
        return Field<uintptr_t>(e, 0x144);
    }

    // The group an element belongs to: the ancestor right below the layout's root, when everything above that
    // group sits at 0, 0. Its children's offsets give the group's extent.
    uintptr_t Group(uintptr_t e, float& offset)
    {
        offset = 0.0f;
        for (auto child = e; const auto parent = Parent(child); child = parent)
        {
            bool top = true;
            for (auto p = parent; p; p = Parent(p))
            {
                if (Field<float>(p, 0x50) != 0.0f || Field<float>(p, 0x54) != 0.0f)
                {
                    top = false;
                    break;
                }
            }
            if (top)
                return child;
            offset += Field<float>(child, 0x54);
        }
        return 0;
    }

    struct Offset
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    // How far an element moves, from its position (+0x50 x, +0x54 y): the one the game gave it, or the one of our last
    // move. Elements at a projected position or outside of the HUD don't move.
    Offset ElementShift(uintptr_t e, Element& state)
    {
        const float x = Field<float>(e, 0x50);
        const float y = Field<float>(e, 0x54);
        // A position written by the game since our last move is the new base
        if (!state.shifted || x != state.written)
            state.base = x;
        if (!state.shiftedY || y != state.writtenY)
            state.baseY = y;

        Offset shift;
        // In split screen a player's view can be taller than the split HUD box: groups in the top or bottom quarter
        // of the box (by their extent) move to the top or bottom edge of the view
        if (const float spread = SplitScreen::HudShiftY(); spread >= 1.0f)
        {
            float offset = 0.0f;
            const auto group = Group(e, offset);
            if (group == e)
            {
                const float center = state.baseY + (state.low + state.high) * 0.5f;
                if (center < 360.0f / 4.0f)
                    shift.y = -spread;
                else if (center > 360.0f * 3.0f / 4.0f)
                    shift.y = spread;
            }
            else if (group)
            {
                if (auto g = Elements.find(group); g != Elements.end())
                {
                    g->second.low = std::min(g->second.low, offset);
                    g->second.high = std::max(g->second.high, offset);
                }
            }
        }

        // Only elements whose parents all sit at x 0: their position is a place on the layout
        for (auto parent = Parent(e); parent; parent = Parent(parent))
        {
            if (Field<float>(parent, 0x50) != 0.0f)
                return shift;
        }
        // A top-level element at x 0 is a group: its children are placed one by one
        if (state.base != 0.0f)
            shift.x = HudShift(state.base);
        return shift;
    }

    // An element right before its world matrix is built
    void PlaceElement(uintptr_t e)
    {
        std::lock_guard lock(Mutex);
        auto it = Elements.find(e);
        if (it == Elements.end() || !it->second.hud)
            return;
        auto& state = it->second;
        if (Projecting)
            state.projected = true;
        if (state.projected)
            return;

        const auto shift = ElementShift(e, state);
        state.written = Field<float>(e, 0x50) = state.base + shift.x;
        state.writtenY = Field<float>(e, 0x54) = state.baseY + shift.y;
        state.shifted = shift.x != 0.0f;
        state.shiftedY = shift.y != 0.0f;
    }

    // The move of the element a text belongs to
    Offset TextShift(uintptr_t e)
    {
        std::lock_guard lock(Mutex);
        auto it = Elements.find(e);
        if (it == Elements.end() || !it->second.hud || it->second.projected)
            return {};
        return ElementShift(e, it->second);
    }

    template<class T>
    void MoveText(uintptr_t position, uintptr_t e)
    {
        const auto shift = TextShift(e);
        auto coordinate = reinterpret_cast<T*>(position);
        coordinate[0] += T(shift.x);
        coordinate[1] += T(shift.y);
    }

    thread_local uintptr_t NoticeBox = 0;   // the bar behind the chapter title or the saving notice, placed last
    thread_local uintptr_t PromptIcon = 0;  // the button of the prompt being placed, 0 when it has none

    uintptr_t(__fastcall* FindPromptElement)(uintptr_t layouts, void*, uint32_t layout, uint32_t id) = nullptr;
    uintptr_t __fastcall FindPromptIcon(uintptr_t layouts, void* edx, uint32_t layout, uint32_t id)
    {
        return PromptIcon = FindPromptElement(layouts, edx, layout, id);
    }

    void(__fastcall* MakeName)(uintptr_t* name, void*, const char* text) = nullptr;
    uintptr_t(__stdcall* FindElement)(uintptr_t name, uint32_t layout) = nullptr;   // frees the name

    void InitTexts()
    {
        // The bar is the element this call places, none when it is missing or hidden: one from an earlier call may
        // belong to a layout freed since
        auto notice = hook::pattern("8B 41 18 83 F8 5C 56 0F 83 87 00 00 00 50 8B 44 24 0C 51 8B CC 50 E8");
        static SafetyHookMid NoticeStartHook = safetyhook::create_mid(notice.get_first(), [](SafetyHookContext&) { NoticeBox = 0; });
        static SafetyHookMid NoticeHook = safetyhook::create_mid(notice.get_first(0x8F), [](SafetyHookContext& regs) { NoticeBox = regs.esi; });

        // Both lines of the chapter title, the saving notice at the right and at the left: size, x, y, ...
        constexpr auto MoveNotice = [](SafetyHookContext& regs) { MoveText<int32_t>(regs.esp + 4, NoticeBox); };
        auto line1 = hook::pattern("57 55 8B CE E8 ? ? ? ? 83 7E 40 01 7E 1E");
        auto line2 = hook::pattern("57 55 8B CE E8 ? ? ? ? 5F 5E 5D 5B 59");
        auto right = hook::pattern("50 51 8B CE E8 ? ? ? ? 5F 5E 5D 5B 83 C4 30");
        auto left = hook::pattern("51 55 8B CE E8 ? ? ? ? 5F 5E 5D 5B 83 C4 30");
        static SafetyHookMid TitleHook1 = safetyhook::create_mid(line1.get_first(4), MoveNotice);
        static SafetyHookMid TitleHook2 = safetyhook::create_mid(line2.get_first(4), MoveNotice);
        static SafetyHookMid SavingHook1 = safetyhook::create_mid(right.get_first(4), MoveNotice);
        static SafetyHookMid SavingHook2 = safetyhook::create_mid(left.get_first(4), MoveNotice);

        // Button prompts: font, message, x, y, ...
        auto prompt = hook::pattern("55 8B EC 83 E4 F0 83 EC 64 A1 ? ? ? ? 8B 80 2C 04 01 00 8B 40 58 85 C0 53 8B 5D 08");
        auto icon = hook::pattern("8B 84 88 80 0B 00 00 8B 54 24 2C 8B 0D ? ? ? ? 50 8B 42 08 50 E8 ? ? ? ? 8B F0");
        auto text = hook::pattern("57 C6 40 03 00 8B 0D ? ? ? ? 6A 00 E8 ? ? ? ? 5F 5E 5B");
        static SafetyHookMid PromptHook = safetyhook::create_mid(prompt.get_first(), [](SafetyHookContext&) { PromptIcon = 0; });
        FindPromptElement = reinterpret_cast<decltype(FindPromptElement)>(injector::GetBranchDestination(icon.get_first(22)).as_int());
        injector::MakeCALL(icon.get_first(22), FindPromptIcon, true);
        static SafetyHookMid PromptTextHook = safetyhook::create_mid(text.get_first(13), [](SafetyHookContext& regs)
        {
            MoveText<float>(regs.esp + 8, PromptIcon);
        });

        // The name of an item to pick up, next to the item's picture: font, message, x, y, ...
        auto item = hook::pattern("8B 0D ? ? ? ? 52 6A 01 E8 ? ? ? ? 8B 5C 24 10 8B 43 08 50 51 8B CC 68");
        MakeName = reinterpret_cast<decltype(MakeName)>(injector::GetBranchDestination(item.get_first(30)).as_int());
        FindElement = reinterpret_cast<decltype(FindElement)>(injector::GetBranchDestination(item.get_first(41)).as_int());
        static SafetyHookMid ItemTextHook = safetyhook::create_mid(item.get_first(9), [](SafetyHookContext& regs)
        {
            const auto prompts = *reinterpret_cast<uintptr_t*>(regs.esp + 0x44);
            uintptr_t name = 0;
            MakeName(&name, nullptr, "null_item");
            MoveText<float>(regs.esp + 8, FindElement(name, Field<uint32_t>(prompts, 0x08)));
        });
    }

    SafetyHookInline ProjectHooks[3];
    uint8_t __fastcall Project0(uintptr_t unit, void*)
    {
        ++Projecting;
        const auto result = ProjectHooks[0].unsafe_thiscall<uint8_t>(unit);
        --Projecting;
        return result;
    }

    template<int N>
    uint8_t __fastcall Project(uintptr_t unit, void*, int player)
    {
        ++Projecting;
        const auto result = ProjectHooks[N].unsafe_thiscall<uint8_t>(unit, player);
        --Projecting;
        return result;
    }
}

export namespace Hud
{
    void Init()
    {
        ReadHudAspect();
        FixSettings().OnChange("MAIN.HudAspectRatioConstraint", [] { ReadHudAspect(); });

        // The black side panels of the menus on screens wider than 16:9 (uSidePanel) are given in pixels but drawn in
        // the 2D layout's units, so at most screen sizes they cover only part of the sides: they get the whole side
        // margin and height in layout units
        auto panels = hook::pattern("DB 44 24 08 68 00 01 00 00 6A 00 68 ? ? ? ? D9 54 24 14");
        static SafetyHookMid PanelsHook = safetyhook::create_mid(panels.get_first(), [](SafetyHookContext& regs)
        {
            auto& width = *reinterpret_cast<int32_t*>(regs.esp + 8);
            auto& height = *reinterpret_cast<float*>(regs.esp + 0x14);
            if (height <= 0.0f)
                return;
            width = int32_t(std::ceil(float(width) * 720.0f / height)) + 1;
            height = 720.0f;
            regs.esi = uint32_t(width);
        });

        auto screen = hook::pattern("A1 ? ? ? ? 8B 70 50 8B 78 54 A1 ? ? ? ? 8B 88 2C 04 01 00 E8");
        auto renderer = hook::pattern("8B 0D ? ? ? ? 5F 5E 5D C7 81 E0 4E 00 00 02 00 00 00");
        auto move = hook::pattern("56 8B F1 8B 46 14 83 E8 00 74 07 83 E8 01 74 0F EB 50");
        auto animated = hook::pattern("F3 0F 10 46 68 F3 0F 59 05 ? ? ? ? 0F 5A C0 F2 0F 11 44 24 78 E8");
        auto placed = hook::pattern("F3 0F 10 46 50 F3 0F 11 44 24 40 F3 0F 10 46 54 F3 0F 11 44 24 44 F3 0F 10 46 58");

        Screen.SetAddress(*screen.get_first<uintptr_t*>(1));
        Renderer.SetAddress(*renderer.get_first<uintptr_t*>(2));

        // Markers placed from 3D positions on the screen (partner, targets, items)
        const char* projectors[] = {
            "55 8B EC 83 E4 F0 81 EC B4 00 00 00 53 56 57 8B F9 8B 9F A0 01 00 00 8B 0D",
            "55 8B EC 83 E4 F0 81 EC 84 00 00 00 53 56 8B F1 0F B6 86 A8 01 00 00 8B 0D",
            "55 8B EC 83 E4 F0 83 EC 44 53 56 57 8B F9 0F B6 87 A8 01 00 00 8B 0D",
        };
        void* handlers[] = { reinterpret_cast<void*>(Project0), reinterpret_cast<void*>(Project<1>), reinterpret_cast<void*>(Project<2>) };
        for (int i = 0; i < 3; ++i)
        {
            auto pattern = hook::pattern(projectors[i]);
            ProjectHooks[i] = safetyhook::create_inline(pattern.get_first(), handlers[i]);
        }

        LayoutMoveHook = safetyhook::create_inline(move.get_first(), LayoutMove);
        static SafetyHookMid AnimatedHook = safetyhook::create_mid(animated.get_first(), [](SafetyHookContext& regs) { PlaceElement(regs.esi); });
        static SafetyHookMid PlacedHook = safetyhook::create_mid(placed.get_first(), [](SafetyHookContext& regs) { PlaceElement(regs.esi); });
        InitTexts();
    }
}
