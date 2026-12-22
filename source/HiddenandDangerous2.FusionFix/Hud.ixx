module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <bit>

export module Hud;

import ComVars;

// The gameplay HUD is one scene drawn in a 4:3 frame. Its groups are moved to the screen edges (or the edges of the
// chosen HUD box) right after the engine builds their world matrices, so animations, children and the texts placed
// on them follow. The bottom panel is split: soldiers on the left, the weapon panel on the right. The scope
// masks keep the 4:3 frame with black sides; the damage overlay fills the screen. The pointer of the inventory and
// the tactical screen moves over the whole screen.

// Nesting depth of the game functions that build 2D scenes (menus, loading screens, HUD)

export namespace HD2Hud
{
    enum Anchor : int8_t { Center = 0, Left = -1, Right = 1 };

    inline uint8_t* owner{};
    inline uint8_t* panel{};
    inline float shift{};
    inline float fill{ 1.0f };
    inline float tall{ 1.0f };
    inline uint8_t* injury{};
    inline uint8_t* border{};
    inline std::atomic<float> boxAspect{};
    inline std::atomic<bool> dirty{};
    inline std::vector<std::pair<uint8_t*, int8_t>> anchors;
    inline SafetyHookInline worldMatrixHook;
    inline SafetyHookInline initHook;
    inline SafetyHookInline releaseHook;
    inline uint8_t* relayout{};
    inline uint8_t* masks[2]{};
    inline int sideWidth{};
    inline int screenWidth{};
    inline int screenHeight{};
    inline SafetyHookInline renderHook;

    // Pointer range in scene units, and how close to its ends the tactical camera starts to scroll
    struct PointerRange
    {
        float left{ 0.0f };
        float right{ 0.995f };
        float top{ 0.0f };
        float bottom{ -0.745f };
    };
    inline PointerRange pointer;
    inline PointerRange scrollEdge{ 0.01f, 0.99f, -0.01f, -0.74f };

    // The centred 4:3 frame in screen pixels
    struct FrameRect
    {
        float left;
        float top;
        float width;
    };

    inline FrameRect SceneFrame()
    {
        const auto width = static_cast<float>(screenWidth);
        const auto height = static_cast<float>(screenHeight);
        const auto frame = std::min(width, height * (4.0f / 3.0f));
        return { (width - frame) * 0.5f, (height - frame * 0.75f) * 0.5f, frame };
    }

    inline uint8_t* Model()
    {
        return owner ? *reinterpret_cast<uint8_t**>(owner + 8) : nullptr;
    }

    inline std::string_view Name(uint8_t* frame)
    {
        auto name = *reinterpret_cast<const char**>(frame + 232);
        if (!name)
            return {};
        if (auto dot = std::strrchr(name, '.'))
            name = dot + 1;
        return name;
    }

    inline int8_t Classify(std::string_view id, bool inPanel)
    {
        if (inPanel)
            return id == "tabl02" ? Right : Left;
        if (id == "kompas" || id == "inventory")
            return Left;
        if (id == "select_weapon" || id == "infosel" || id == "mp_scoretable" || id == "explosivetimer" ||
            id == "carnage_stats" || id.starts_with("info"))
            return Right;
        return Center;
    }

    inline int8_t AnchorOf(uint8_t* frame, bool inPanel)
    {
        for (auto& [known, anchor] : anchors)
        {
            if (known == frame)
                return anchor;
        }
        const auto name = Name(frame);
        if (!inPanel && name == "down_panel")
            panel = frame;
        const auto anchor = Classify(name, inPanel);
        anchors.emplace_back(frame, anchor);
        return anchor;
    }

    inline void __fastcall WorldMatrix(uint8_t* frame, void*)
    {
        worldMatrixHook.thiscall<void>(frame);
        auto model = Model();
        if (!model || (shift == 0.0f && fill == 1.0f))
            return;
        auto parent = *reinterpret_cast<uint8_t**>(frame + 264);
        if (parent != model && (!panel || parent != panel) && (!border || parent != border))
            return;
        auto matrix = reinterpret_cast<float*>(frame + 64);
        if (border && (frame == border || parent == border))
        {
            // The frame of the tactical view, which also limits the pointer while units are box-selected, is as wide
            // as the screen; the buttons in its bar keep their shape and place
            const auto scale = frame == border ? fill : 1.0f / fill;
            for (int i = 0; i < 3; ++i)
                matrix[i * 4] *= scale;
            matrix[12] = 0.5f + (matrix[12] - 0.5f) * scale;
            return;
        }
        if (frame == injury)
        {
            // The damage overlay covers the whole screen at its own aspect ratio, cropped above and below
            for (int i = 0; i < 3; ++i)
            {
                matrix[i] *= fill;
                matrix[4 + i] *= fill;
            }
            return;
        }
        if (const auto anchor = AnchorOf(frame, parent == panel))
            matrix[12] += anchor * shift;
    }

    // Scene units the side groups move outwards: the 4:3 frame is 1.0 wide
    inline void Update(float screenAspect)
    {
        const auto box = boxAspect.load(std::memory_order_relaxed);
        const auto width = box > 0.0f ? std::min(screenAspect, box) : screenAspect;
        const auto value = std::max(0.0f, (width / (4.0f / 3.0f) - 1.0f) * 0.5f);
        const auto cover = std::max(1.0f, screenAspect / (4.0f / 3.0f));
        const auto coverHeight = std::max(1.0f, (4.0f / 3.0f) / screenAspect);
        if (value != shift || cover != fill || coverHeight != tall)
        {
            shift = value;
            fill = cover;
            tall = coverHeight;
            const auto side = (fill - 1.0f) * 0.5f;
            const auto bar = (tall - 1.0f) * 0.375f;
            pointer = { -side, 0.995f + side, bar, -0.745f - bar };
            scrollEdge = { 0.01f - side, 0.99f + side, bar - 0.01f, -0.74f - bar };
            dirty.store(true, std::memory_order_release);
        }
    }

    inline void Invalidate(uint8_t* frame)
    {
        auto& flags = *reinterpret_cast<uint32_t*>(frame + 224);
        flags = (flags & 0xBFFFFEDFu) | 0x40000000u;
        auto table = *reinterpret_cast<uintptr_t**>(frame);
        reinterpret_cast<void(__stdcall*)(uint8_t*)>(table[9])(frame);
    }

    // Game thread: rebuild the HUD groups and place the panel texts again after a change
    inline void Frame(int width, int height)
    {
        screenWidth = width;
        screenHeight = height;
        sideWidth = std::max(0, (width - height * 4 / 3) / 2);
        Update(float(width) / float(height));
        if (!owner || !(*reinterpret_cast<uint32_t*>(owner + 12) & 1) || !dirty.exchange(false, std::memory_order_acq_rel))
            return;
        auto model = Model();
        if (!model)
            return;
        for (auto frame = *reinterpret_cast<uint8_t**>(model + 268); frame; frame = *reinterpret_cast<uint8_t**>(frame + 272))
        {
            Invalidate(frame);
            if (frame == panel || frame == border)
            {
                for (auto child = *reinterpret_cast<uint8_t**>(frame + 268); child; child = *reinterpret_cast<uint8_t**>(child + 272))
                    Invalidate(child);
            }
        }
        // Soldier panels, inventory, weapon panel and info list texts, as the game does when the bottom panel moves
        auto call = [](uint8_t* site, uint8_t* object)
        {
            reinterpret_cast<void(__thiscall*)(uint8_t*)>(injector::GetBranchDestination(site).as_int())(object);
        };
        for (int i = 5; i >= 0; --i)
            call(relayout + 19, owner + 0x107A0 - 0xC0 * (6 - i));
        call(relayout + 33, owner + 0x107E0);
        call(relayout + 44, owner + 0x2E80);
        call(relayout + 55, owner + 0x2F00);
        call(relayout + 66, owner + 0x1081C);
    }

    // The HUD scene is drawn after the world: a visible mask gets black sides first
    inline int __stdcall Render(uint8_t* scene, int flags)
    {
        if (owner && scene == *reinterpret_cast<uint8_t**>(owner) && sideWidth > 0 && HudDevice.get())
        {
            bool masked = false;
            for (auto mask : masks)
                masked |= mask && (*reinterpret_cast<uint32_t*>(mask + 224) & 1);
            if (masked)
            {
                const LONG rects[8]{ 0, 0, sideWidth, screenHeight, screenWidth - sideWidth, 0, screenWidth, screenHeight };
                using Clear = long(__stdcall*)(void*, DWORD, const LONG*, DWORD, DWORD, float, DWORD);
                auto object = HudDevice.get();
                reinterpret_cast<Clear>(reinterpret_cast<uintptr_t*>(*object)[36])(object, 2, rects, 1, 0xFF000000, 1.0f, 0);
            }
        }
        return renderHook.stdcall<int>(scene, flags);
    }

    inline void __fastcall PointerPixel(uint8_t* cursor, void*, int* x, int* y)
    {
        const auto frame = SceneFrame();
        *x = static_cast<int>(frame.left + *reinterpret_cast<float*>(cursor + 0x20) * frame.width);
        *y = static_cast<int>(frame.top - *reinterpret_cast<float*>(cursor + 0x24) * frame.width);
    }

    inline void InstallPointer()
    {
        auto move = hook::pattern("D9 02 D8 1D ? ? ? ? DF E0 F6 C4 05 7A 08 89 1A 89 9E D0 00 00 00 D9 41 24");
        static const auto moveDone = reinterpret_cast<uintptr_t>(move.get_first(0x70));
        static auto moveHook = safetyhook::create_mid(move.get_first(), [](SafetyHookContext& regs)
        {
            // The movement that would leave the range is dropped from the frame's input too
            const auto position = reinterpret_cast<float*>(regs.edx);
            const auto input = reinterpret_cast<float*>(regs.esi + 0xD0);
            const float limited[2]{ std::clamp(position[0], pointer.left, pointer.right),
                std::clamp(position[1], pointer.bottom, pointer.top) };
            for (int i = 0; i < 2; ++i)
            {
                if (position[i] != limited[i])
                {
                    position[i] = limited[i];
                    input[i] = 0.0f;
                }
            }
            regs.eip = moveDone;
        });

        auto drag = hook::pattern("D8 15 ? ? ? ? DF E0 F6 C4 05 7A 06 89 B2 D0 00 00 00 D9 44 24 14 D8 1D ? ? ? ? DF E0 25 00 41 00 00 75 06 89 B2 D4 00 00 00 D8 1D ? ? ? ? DF E0 25 00 41 00 00 75 06 89 B2 D0 00 00 00 D9 44 24 14 D8 1D");
        injector::WriteMemory(drag.get_first(2), &pointer.left, true);
        injector::WriteMemory(drag.get_first(25), &pointer.top, true);
        injector::WriteMemory(drag.get_first(46), &pointer.right, true);
        injector::WriteMemory(drag.get_first(69), &pointer.bottom, true);

        auto scroll = hook::pattern("D9 01 D8 1D ? ? ? ? DF E0 F6 C4 05 7A 0E 8B 4E 44 6A 07 E8 ? ? ? ? 5E C2 08 00 D9 01 D8 1D ? ? ? ? DF E0 25 00 41 00 00 75 0E 8B 4E 44 6A 08 E8 ? ? ? ? 5E C2 08 00 D9 41 04 D8 1D ? ? ? ? DF E0 25 00 41 00 00 75 0E 8B 4E 44 6A 09 E8 ? ? ? ? 5E C2 08 00 D9 41 04 D8 1D");
        injector::WriteMemory(scroll.get_first(4), &scrollEdge.left, true);
        injector::WriteMemory(scroll.get_first(33), &scrollEdge.right, true);
        injector::WriteMemory(scroll.get_first(65), &scrollEdge.top, true);
        injector::WriteMemory(scroll.get_first(97), &scrollEdge.bottom, true);

        // Whether the pointer is over the world: the bottom limit is the edge of the panels
        auto world = hook::pattern("8B 4C 24 04 D9 01 D8 1D ? ? ? ? DF E0 25 00 41 00 00 75 36 D9 01 D8 1D ? ? ? ? DF E0 F6 C4 05 7A 27 D9 41 04 D8 1D");
        injector::WriteMemory(world.get_first(8), &scrollEdge.left, true);
        injector::WriteMemory(world.get_first(25), &scrollEdge.right, true);
        injector::WriteMemory(world.get_first(41), &scrollEdge.top, true);

        // The game takes the scene for the whole screen when it converts between pointer and screen positions
        injector::MakeJMP(hook::pattern("83 EC 08 56 8B F1 E8 ? ? ? ? 8B 08 50 FF 51 18 89 44 24 04 DB 44 24 04 D9 5C 24 08 E8 ? ? ? ? 8B 10 50 FF 52 1C").get_first(), PointerPixel, true);
        auto ray = hook::pattern("D9 44 24 74 DC 0D ? ? ? ? D9 44 24 70 D8 4C 24 1C E8");
        static auto rayHook = safetyhook::create_mid(ray.get_first(), [](SafetyHookContext& regs)
        {
            const auto frame = SceneFrame();
            const auto position = reinterpret_cast<float*>(regs.esp + 0x70);
            position[0] = (frame.left + position[0] * frame.width) / static_cast<float>(screenWidth);
            position[1] = (position[1] * frame.width - frame.top) * 0.75f / static_cast<float>(screenHeight);
        });
        auto place = hook::pattern("8B 08 52 50 FF 91 98 00 00 00 E8 ? ? ? ? 8B 08 50 FF 51 18 89 44 24 0C DB 44 24 0C D9 5C 24 08");
        static auto placeHook = safetyhook::create_mid(place.get_first(10), [](SafetyHookContext& regs)
        {
            const auto frame = SceneFrame();
            const auto pixel = reinterpret_cast<float*>(regs.esp + 0x10);
            pixel[0] = (pixel[0] - frame.left) * static_cast<float>(screenWidth) / frame.width;
            pixel[1] = (pixel[1] - frame.top) * static_cast<float>(screenHeight) / (frame.width * 0.75f);
        });
    }

    inline char __fastcall Init(uint8_t* hud, void*)
    {
        owner = hud;
        panel = nullptr;
        border = nullptr;
        anchors.clear();

        ++UiDepth;
        const auto result = initHook.thiscall<char>(hud);
        --UiDepth;
        if (!result)
        {
            owner = nullptr;
            return result;
        }
        auto scene = *reinterpret_cast<uint8_t**>(hud);
        auto table = *reinterpret_cast<uintptr_t**>(scene);
        auto find = reinterpret_cast<uint8_t*(__stdcall*)(uint8_t*, const char*, int)>(table[31]);
        masks[0] = find(scene, "sniper", 0xFFFF);
        masks[1] = find(scene, "scope", 0xFFFF);
        injury = find(scene, "injury", 0xFFFF);
        border = find(scene, "Border", 0xFFFF);
        if (!renderHook)
            renderHook = safetyhook::create_inline(reinterpret_cast<void*>(table[30]), Render);
        return result;
    }

    inline char __fastcall Release(uint8_t* hud, void*)
    {
        if (hud == owner)
        {
            owner = nullptr;
            std::fill(std::begin(masks), std::end(masks), nullptr);
            injury = nullptr;
            border = nullptr;
            panel = nullptr;
            anchors.clear();
        }
        return releaseHook.thiscall<char>(hud);
    }

    inline void Install(void* init)
    {
        initHook = safetyhook::create_inline(init, Init);
        auto release = hook::pattern("56 8B F1 57 33 FF 8B 56 0C 33 C0 3B D7 0F 94 C0 A8 01 74 05 5F 32 C0 5E C3");
        releaseHook = safetyhook::create_inline(release.get_first(), Release);
        relayout = hook::pattern("8D BE A0 07 01 00 BB 06 00 00 00 81 EF C0 00 00 00 8B CF E8 ? ? ? ? 4B 75 F0 8D 8E E0 07 01 00 E8 ? ? ? ? 8D 8E 80 2E 00 00 E8 ? ? ? ? 8D 8E 00 2F 00 00 E8 ? ? ? ? 8D 8E 1C 08 01 00 E8").get_first<uint8_t>();
        HudDevice.SetAddress(*hook::module_pattern(GetModuleHandleW(L"LS3DF.dll"),
            "8B 0D ? ? ? ? 8B 11 56 8B 74 24 10 6A 00 56 8B 74 24 14 56 50 6A 00 6A 00 51 FF 92 90 00 00 00").get_first<uintptr_t**>(2));
        auto worldMatrix = hook::module_pattern(GetModuleHandleW(L"LS3DF.dll"),
            "55 8B EC 83 E4 F0 83 EC 44 53 8B D9 8B 83 E0 00 00 00 A8 10 56 57");
        worldMatrixHook = safetyhook::create_inline(worldMatrix.get_first(), WorldMatrix);

        InstallPointer();

        // The message lines (orders, contacts, "Load done") are drawn in screen pixels between a left and a right
        // limit inside the 4:3 frame; they move out to the edges of the HUD area like the other side groups
        auto messages = hook::pattern("8B 45 48 8B 4D 50 D9 45 4C 8B 55 54 D9 85 70 D3 00 00 D8 4D 44");
        static auto messageHook = safetyhook::create_mid(messages.get_first(12), [](SafetyHookContext& regs)
        {
            if (screenWidth <= 0 || screenHeight <= 0)
                return;
            const float width = static_cast<float>(screenWidth);
            const float frameWidth = std::min(width, static_cast<float>(screenHeight) * (4.0f / 3.0f));
            const auto box = boxAspect.load(std::memory_order_relaxed);
            const float areaWidth = box > 0.0f ? std::clamp(static_cast<float>(screenHeight) * box, frameWidth, width) : width;
            const float offset = (areaWidth - frameWidth) * 0.5f;
            if (offset <= 0.0f)
                return;
            regs.eax = std::bit_cast<uint32_t>(std::bit_cast<float>(static_cast<uint32_t>(regs.eax)) - offset);
            regs.ecx = std::bit_cast<uint32_t>(std::bit_cast<float>(static_cast<uint32_t>(regs.ecx)) + offset);
        });
    }
}
