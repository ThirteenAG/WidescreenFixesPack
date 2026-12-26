module;

#include <stdafx.h>
#include "Shared/Console/Viewport.hpp"


export module Hud;

import ComVars;
import ButtonIcons;
import Cutscene;

export namespace BullyHud
{
    SafetyHookInline ComponentHook, TextHook, FlushHook, PointHook, TitleHook;
    std::array<SafetyHookMid, 4> VertexHooks;
    std::array<SafetyHookMid, 8> HistoryHooks;
    thread_local std::array<float, 9> ButtonWidths{};
    thread_local std::array<std::vector<int>, 2> HistoryCenters;
    int* Width = nullptr;
    int* Height = nullptr;
    const std::string* Constraint = nullptr;
    thread_local int Anchor = 0;
    thread_local int TextDepth = 0;
    thread_local float PolygonOffset = 0.0f;

    // How far side-anchored elements move in, in pixels; inside a component that is anchored to a side
    float Offset()
    {
        if (!Anchor || !Width || !Height || *Width <= 0 || *Height <= 0 || !Constraint)
            return 0.0f;
        const float aspect = console::parse_hud_aspect(Constraint->c_str());
        float box = aspect > 0.0f ? std::min(float(*Width), *Height * aspect) : float(*Width);
        // During a pillarboxed cutscene the HUD stays inside the picture
        const auto cutscene = BullyCutscene::Calculate(BullyCutscene::Aspect ? *BullyCutscene::Aspect : float(*Width) / *Height);
        if (cutscene.side > 0.0f)
            box = std::min(box, *Width * (1.0f - cutscene.side / 320.0f));
        return (*Width - box) * 0.5f;
    }

    // The same in the native 640 units; elements left of the centre move right, the others left (the components'
    // own alignment doesn't say which side they sit on: the radar is left-aligned at the right edge)
    float Offset640(float x)
    {
        const float offset = Width && *Width > 0 ? Offset() * 640.0f / *Width : 0.0f;
        return x < 320.0f ? offset : -offset;
    }

    int Classify(uintptr_t component)
    {
        if (!component || !HudComponents.is_initialized())
            return 0;
        for (int i = 0; i < 48; ++i)
        {
            if (HudComponents[i] != component)
                continue;
            switch (i)
            {
                case 5: // projected entity health
                case 7: // newspaper
                case 14: // clothing
                case 16: // photography
                case 18: // barber
                case 19: // tattoo
                case 39: // monitor
                case 41: // world signs
                case 43: // screen fade
                case 44: // diary
                case 45: // inventory
                    return 0;
                case 11:
                    if (*reinterpret_cast<int*>(component + 59272) != 0)
                        return 0;
                    break;
            }
            // Centred components stay centred
            const int alignment = *reinterpret_cast<int*>(component + 12);
            return alignment == 1 ? 0 : 1;
        }
        return 0;
    }

    int __fastcall Draw(uintptr_t component, void*)
    {
        const int previous = std::exchange(Anchor, Classify(component));
        const int result = ComponentHook.thiscall<int>(component);
        Anchor = previous;
        return result;
    }

    char __cdecl Text(float x, float y, uintptr_t first, uintptr_t last, float spacing)
    {
        const float offset = TextDepth == 0 ? Offset640(x) : 0.0f;
        ++TextDepth;
        const char result = TextHook.ccall<char>(x + offset, y, first, last, spacing);
        --TextDepth;
        return result;
    }

    // The area title ("Welcome to Bullworth") is drawn outside the HUD components; it sits at the right side
    void __cdecl Title()
    {
        const int previous = std::exchange(Anchor, 1);
        TitleHook.ccall<void>();
        Anchor = previous;
    }

    void __cdecl Flush()
    {
        // Queued text already carries its component's translated origin.
        const int previous = std::exchange(Anchor, 0);
        FlushHook.ccall<void>();
        Anchor = previous;
    }

    // Sprite vertices are in screen units (0 to 1, the native 1/640 scale already applied)
    float NormalizedOffset(float x)
    {
        return Offset640(x * 640.0f) / 640.0f;
    }

    // Vertices of fans and strips (the radar), one at a time in 640 units
    void* __cdecl Point(float x, float y, int depth)
    {
        return PointHook.ccall<void*>(x + Offset640(x), y, depth);
    }

    void AdjustQuad()
    {
        if (Offset() == 0.0f || !HudQuads.is_initialized() || !HudQuadCount.is_initialized() || HudQuadCount < 0 || HudQuadCount >= 500)
            return;
        auto vertices = HudQuads.get().data() + HudQuadCount * 96;
        float minimumX = FLT_MAX, maximumX = -FLT_MAX, minimumY = FLT_MAX, maximumY = -FLT_MAX;
        for (int i = 0; i < 4; ++i)
        {
            const float x = *reinterpret_cast<float*>(vertices + i * 24);
            const float y = *reinterpret_cast<float*>(vertices + i * 24 + 4);
            if (!std::isfinite(x) || !std::isfinite(y))
                return;
            minimumX = std::min(minimumX, x);
            maximumX = std::max(maximumX, x);
            minimumY = std::min(minimumY, y);
            maximumY = std::max(maximumY, y);
        }
        if (minimumX <= 0.002f && maximumX >= 0.998f && minimumY <= 0.002f && maximumY >= 0.998f)
            return;
        const float offset = NormalizedOffset((minimumX + maximumX) * 0.5f);
        for (int i = 0; i < 4; ++i)
        {
            auto x = reinterpret_cast<float*>(vertices + i * 24);
            *x += offset;
        }
    }

    void AdjustPolygon(SafetyHookContext& regs)
    {
        if (regs.ecx == 1)
        {
            PolygonOffset = 0.0f;
            if (Offset() == 0.0f)
                return;
            if (regs.edi < 3 || regs.edi > 4096)
            {
                PolygonOffset = 0.0f;
                return;
            }
            auto points = reinterpret_cast<const float*>(regs.esi);
            float minimumX = FLT_MAX, maximumX = -FLT_MAX, minimumY = FLT_MAX, maximumY = -FLT_MAX;
            for (uint32_t i = 0; i < regs.edi; ++i)
            {
                const float x = points[i * 2], y = points[i * 2 + 1];
                if (!std::isfinite(x) || !std::isfinite(y))
                {
                    PolygonOffset = 0.0f;
                    return;
                }
                minimumX = std::min(minimumX, x);
                maximumX = std::max(maximumX, x);
                minimumY = std::min(minimumY, y);
                maximumY = std::max(maximumY, y);
            }
            if (minimumX > 0.2f || maximumX < 639.8f || minimumY > 0.2f || maximumY < 479.8f)
                PolygonOffset = NormalizedOffset((minimumX + maximumX) * 0.5f / 640.0f);
        }
        if (PolygonOffset != 0.0f)
        {
            auto x = reinterpret_cast<float*>(regs.eax - 32);
            *x += PolygonOffset;
        }
    }

    // Button history derives the width from the texture aspect and the scaled
    // height. Apply horizontal scaling to both the measurement and the draw.
    void ScaleButton(SafetyHookContext& regs)
    {
        regs.eax = uint32_t(regs.eax * Screen.fHudScale + 0.5f);
    }

    void CenterLabel(SafetyHookContext& regs)
    {
        const int left = *reinterpret_cast<int*>(regs.esp + 0x34);
        *reinterpret_cast<float*>(regs.esp) = left + ButtonWidths[regs.ebx] * 0.5f;
    }

    // The rolling display walks two circular buffers, then draws the labels
    // in a separate pass which assumes every texture is a square.
    void MeasureHistory(SafetyHookContext& regs)
    {
        ScaleButton(regs);
        auto& centers = HistoryCenters[(regs.ebx - regs.esi - 0x4C) / 0x14];
        const auto index = *reinterpret_cast<uint32_t*>(regs.esp + 0x14);
        if (index >= centers.size())
            centers.resize(*reinterpret_cast<uint32_t*>(regs.ebx - 8));
        auto& left = *reinterpret_cast<int*>(regs.esp + 0x18);
        // Leave room between consecutive Hold captions in the smaller history font.
        if (left != *reinterpret_cast<int*>(regs.esi + 0x20))
            left += int(6.0f * Screen.fHudScale + 0.5f);
        centers[index] = left + int(regs.eax / 2);
    }

    void CenterHistory(SafetyHookContext& regs, size_t index)
    {
        const auto& centers = HistoryCenters[(regs.edi - regs.esi - 0x4C) / 0x14];
        auto position = reinterpret_cast<int*>(regs.esp);
        position[0] = centers[index];
        position[1] -= 8;
    }

    void InstallHistory(HMODULE module)
    {
        auto measure = hook::module_pattern(module, "0F AF 7E 2C FF D0 8B C8 33 D2 8B C7 F7 F1 85 C0 89 44 24 58");
        auto draw = hook::module_pattern(module, "0F AF 7E 2C FF D0 8B C8 33 D2 8B C7 F7 F1 85 C0 89 44 24 14");
        auto rows = hook::module_pattern(module, "0F AF 6E 2C 8B CF FF D0 8B C8 33 D2 8B C5 F7 F1 85 C0 89 44 24 28").count(2);
        HistoryHooks[0] = safetyhook::create_mid(measure.get_first(14), [](SafetyHookContext& regs)
        {
            ScaleButton(regs);
            ButtonWidths[regs.ebx] = float(regs.eax);
        });
        HistoryHooks[1] = safetyhook::create_mid(draw.get_first(14), ScaleButton);
        HistoryHooks[2] = safetyhook::create_mid(rows.get(0).get<void>(16), MeasureHistory);
        HistoryHooks[3] = safetyhook::create_mid(rows.get(1).get<void>(16), MeasureHistory);

        // The last icon has no following gap, regardless of the number of buttons.
        auto gap = hook::module_pattern(module, "74 0F D9 44 24 1C DB 46 30 D8 CA DE E9 D9 5C 24 1C D8 4C 24 1C");
        injector::MakeNOP(gap.get_first(), 2, true);
        injector::MakeNOP(gap.get_first(9), 2, true);

        // Hold and Charge use left alignment in combinations. Centre them over
        // the actual key, including wide keyboard and mouse images.
        auto alignment = hook::module_pattern(module, "6A 00 E8 ? ? ? ? DB 44 24 30 83 C4 04 6A 01 D8 64 24 ?").count(2);
        for (size_t i = 0; i < 2; ++i)
            injector::WriteMemory<uint8_t>(alignment.get(i).get<void>(1), 2, true);
        auto hold = hook::module_pattern(module, "D9 1C 24 E8 ? ? ? ? 83 C4 10 80 7D 09 00 0F 84");
        auto charge = hook::module_pattern(module, "D9 1C 24 E8 ? ? ? ? 83 C4 10 83 3D ? ? ? ? 07 75 08 D9 44 24 18");
        HistoryHooks[4] = safetyhook::create_mid(hold.get_first(3), CenterLabel);
        HistoryHooks[5] = safetyhook::create_mid(charge.get_first(3), CenterLabel);

        auto tail = hook::module_pattern(module, "D1 F8 03 C3 50 E8 ? ? ? ? 8B 4C 24 40 83 C4 1C");
        auto head = hook::module_pattern(module, "D1 F8 51 03 C3 50 E8 ? ? ? ? 83 C4 1C 8B 56 28");
        HistoryHooks[6] = safetyhook::create_mid(tail.get_first(5), [](SafetyHookContext& regs)
        {
            CenterHistory(regs, regs.ebp);
        });
        HistoryHooks[7] = safetyhook::create_mid(head.get_first(6), [](SafetyHookContext& regs)
        {
            CenterHistory(regs, regs.ebp / 0x18);
        });
    }

    void ResetHooks()
    {
        ComponentHook.reset();
        PointHook.reset();
        TextHook.reset();
        FlushHook.reset();
        TitleHook.reset();
        for (auto& vertex : VertexHooks)
            vertex.reset();
        for (auto& history : HistoryHooks)
            history.reset();
    }

    void Install(int& width, int& height, const std::string& constraint, HMODULE module = GetModuleHandle(nullptr))
    {
        auto component = hook::module_pattern(module, "51 83 3D ? ? ? ? 07 D9 05 ? ? ? ? 56 D9 5C 24 04 8B F1 75 0C");
        auto table = hook::module_pattern(module, "89 04 B5 ? ? ? ? 83 C6 01 83 C4 04 83 FE 30 7C E8");
        auto text = hook::module_pattern(module, "66 A1 ? ? ? ? 83 EC 0C 66 3B 05 ? ? ? ? 74 13 E8");
        auto flush = hook::module_pattern(module, "55 8B EC 83 E4 F8 83 EC 48 81 3D ? ? ? ? ? ? ? ? 53 55 56 57 0F 84");
        auto pool = hook::module_pattern(module, "D9 98 ? ? ? ? 5E D9 C9 89 88 ? ? ? ? D9 98 ? ? ? ? 5B D9 98");
        auto rectangle = hook::module_pattern(module, "74 1F 8B 47 34 8B 48 24 8B 51 5C 83 05 ? ? ? ? 01 89 15");
        auto quad = hook::module_pattern(module, "74 1E 8B 40 34 8B 48 24 8B 51 5C 83 05 ? ? ? ? 01 89 15");
        auto batch = hook::module_pattern(module, "83 C6 01 89 35 ? ? ? ? 81 FE F4 01 00 00 5E 7C 08");
        auto polygon = hook::module_pattern(module, "D9 04 CE 83 C1 01 D8 0D ? ? ? ? 83 C0 18 D9 58 E0 D9 44 CE FC D8 0D");
        auto point = hook::module_pattern(module, "51 83 3D ? ? ? ? 00 74 71 D9 05 ? ? ? ? A1 ? ? ? ? D8 4C 24 08");
        auto title = hook::module_pattern(module, "D9 EE 83 EC 48 D9 C0 D9 05 ? ? ? ? DD E1 DF E0 DD D9 F6 C4 44 0F 8B ? ? ? ? 80 3D ? ? ? ? 00 75");
        Width = &width;
        Height = &height;
        Constraint = &constraint;
        InstallHistory(module);
        HudComponents.SetAddress(*table.get_first<uintptr_t*>(3));
        HudQuads.SetAddress(*pool.get_first<uint8_t*>(2));
        HudQuadCount.SetAddress(*rectangle.get_first<int*>(13));
        ComponentHook = safetyhook::create_inline(component.get_first(), Draw);
        TextHook = safetyhook::create_inline(text.get_first(), Text);
        FlushHook = safetyhook::create_inline(flush.get_first(), Flush);
        TitleHook = safetyhook::create_inline(title.get_first(), Title);
        VertexHooks[0] = safetyhook::create_mid(rectangle.get_first(), [](SafetyHookContext& regs)
        {
            regs.edi = BullyIcons::Texture(regs.edi);
            AdjustQuad();
        });
        VertexHooks[1] = safetyhook::create_mid(quad.get_first(), [](SafetyHookContext& regs)
        {
            regs.eax = BullyIcons::Texture(regs.eax);
            AdjustQuad();
        });
        VertexHooks[2] = safetyhook::create_mid(batch.get_first(), [](SafetyHookContext&)
        {
            AdjustQuad();
        });
        VertexHooks[3] = safetyhook::create_mid(polygon.get_first(18), AdjustPolygon);
        PointHook = safetyhook::create_inline(point.get_first(), Point);
    }
}
