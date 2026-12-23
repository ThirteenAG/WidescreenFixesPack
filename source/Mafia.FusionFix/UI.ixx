module;

#include <stdafx.h>
#include <cmath>
#include <map>

export module UI;

import ComVars;
import Multisampling;

struct UIVertex
{
    float x, y, z, rhw;
    uint32_t color, specular;
    float u, v;
};
static_assert(sizeof(UIVertex) == 32);
SafetyHookInline uiDrawHook;

// The graphics pointer precedes the packed resolution fields in all three versions
void* Graph()
{
    return *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(nResolutionWidth.get_ptr()) - 6);
}

// The game's full-screen images start at 0, the centre of the first row and column of pixels. With multisampling they
// miss the samples on the outer side of those centres, where the scene behind stays visible as a bright line. Vertices
// there move to the outer edge of the pixels. Returns nullptr when there are none.
const UIVertex* CoverScreenEdge(int type, int count, const UIVertex* vertices)
{
    constexpr float pixelEdge = -0.5f;
    const auto atEdge = [](float position) { return position > pixelEdge && position <= 0.0f; };
    const size_t vertexCount = type == 3 ? static_cast<size_t>(count) * 3 : static_cast<size_t>(count) + 2;
    if (std::none_of(vertices, vertices + vertexCount, [&](const UIVertex& vertex) { return atEdge(vertex.x) || atEdge(vertex.y); }))
        return nullptr;
    static std::vector<UIVertex> covering;
    covering.assign(vertices, vertices + vertexCount);
    for (auto& vertex : covering)
    {
        if (atEdge(vertex.x)) vertex.x = pixelEdge;
        if (atEdge(vertex.y)) vertex.y = pixelEdge;
    }
    return covering.data();
}

uint32_t __stdcall DrawUI(void* graph, int type, int count, const UIVertex* vertices, int flags)
{
    if (flags == 1 && type >= 3 && type <= 5 && count > 0 && vertices && Multisampling::Active())
    {
        if (const auto* covering = CoverScreenEdge(type, count, vertices))
            vertices = covering;
        return uiDrawHook.stdcall<uint32_t>(graph, type, count, vertices, flags);
    }

    float scale = Screen.fHeight / 600.0f;
    if (flags != 1 || (type != 1 && type != 2) || count <= 0 || count > 65536 || !vertices || scale <= 1.0f)
        return uiDrawHook.stdcall<uint32_t>(graph, type, count, vertices, flags);

    // D3D8 lines have a fixed one-pixel width. Submit each UI line as two
    // triangles, retaining the original positions, colors, UVs and depth.
    std::vector<UIVertex> triangles;
    triangles.reserve(static_cast<size_t>(count) * 6);
    for (int i = 0; i < count; ++i)
    {
        auto a = vertices[type == 1 ? i * 2 : i];
        auto b = vertices[type == 1 ? i * 2 + 1 : i + 1];
        float dx = b.x - a.x, dy = b.y - a.y;
        float length = std::sqrt(dx * dx + dy * dy);
        if (!std::isfinite(length))
            return uiDrawHook.stdcall<uint32_t>(graph, type, count, vertices, flags);
        UIVertex tl = a, tr = b, bl = a, br = b;
        if (length <= 1.5f)
        {
            // The dot crosshair is a one-pixel diagonal. Give it a square
            // footprint without changing its aiming position.
            float x = (a.x + b.x) * 0.5f, y = (a.y + b.y) * 0.5f;
            tl.x = bl.x = x - scale * 0.5f;
            tr.x = br.x = x + scale * 0.5f;
            tl.y = tr.y = y - scale * 0.5f;
            bl.y = br.y = y + scale * 0.5f;
        }
        else
        {
            float x = -dy * scale * 0.5f / length, y = dx * scale * 0.5f / length;
            tl.x -= x; tl.y -= y;
            tr.x -= x; tr.y -= y;
            bl.x += x; bl.y += y;
            br.x += x; br.y += y;
        }
        triangles.insert(triangles.end(), {tl, tr, bl, tr, br, bl});
    }
    return uiDrawHook.stdcall<uint32_t>(graph, 3, count * 2, triangles.data(), flags);
}

// The line under the selected menu row. The game draws two faint lines, one pixel each at any resolution; this is one
// solid red bar, as thick for the size of the text as on PlayStation 2.
SafetyHookMid underlineHook;
uintptr_t afterUnderline;
void DrawUnderline(SafetyHookContext& context)
{
    const auto stack = [&](size_t offset) { return *reinterpret_cast<float*>(context.esp + offset); };
    constexpr uint8_t underlined = 1;
    if (!(*reinterpret_cast<uint8_t*>(context.esp + 0x3910) & underlined)) return;
    const float size = stack(0x14), left = stack(0x38FC), right = stack(0x10) + stack(0x74);
    const float top = std::round(stack(0x3900) + size * (context.edi ? 0.8f : 0.9f));
    const float bottom = top + std::max(2.0f, std::round(size * 0.2f));
    constexpr uint32_t red = 0xFFFA0000;
    const UIVertex vertices[] =
    {
        { left, top, 0.0f, 1.0f, red, 0, 0.0f, 0.0f }, { right, top, 0.0f, 1.0f, red, 0, 0.0f, 0.0f },
        { left, bottom, 0.0f, 1.0f, red, 0, 0.0f, 0.0f }, { right, bottom, 0.0f, 1.0f, red, 0, 0.0f, 0.0f },
    };
    auto* graph = Graph();
    auto* table = *reinterpret_cast<uintptr_t**>(graph);
    reinterpret_cast<void(__stdcall*)(void*, void*)>(table[12 / sizeof(uintptr_t)])(graph, nullptr);
    reinterpret_cast<uint32_t(__stdcall*)(void*, int, int, const UIVertex*, int)>(table[88 / sizeof(uintptr_t)])(graph, 5, 2, vertices, 1);
    context.eip = afterUnderline;
}

export HCURSOR WINAPI LoadCursorHook(HINSTANCE instance, LPCSTR name)
{
    auto cursor = LoadCursorA(instance, name);
    if (!instance && name == MAKEINTRESOURCEA(32512) && nResolutionHeight.is_initialized() && nResolutionHeight > 0)
    {
        float scale = static_cast<float>(nResolutionHeight) / 600.0f;
        int width = std::max(1, static_cast<int>(std::lround(GetSystemMetrics(SM_CXCURSOR) * scale)));
        int height = std::max(1, static_cast<int>(std::lround(GetSystemMetrics(SM_CYCURSOR) * scale)));
        // Shared stock cursors ignore requested sizes once cached. Copy the
        // actual themed cursor and retain each copy for the window-class lifetime.
        static std::map<std::pair<int, int>, HCURSOR> cursors;
        auto& scaledCursor = cursors[{width, height}];
        if (!scaledCursor)
            scaledCursor = static_cast<HCURSOR>(CopyImage(cursor, IMAGE_CURSOR, width, height, 0));
        if (scaledCursor) return scaledCursor;
    }
    return cursor;
}

export void InitUnderline()
{
    auto underline = hook::pattern("F6 84 24 10 39 00 00 01 0F 84");
    const auto test = reinterpret_cast<uintptr_t>(underline.get_first());
    afterUnderline = injector::ReadRelativeOffset(test + 10).as_int();
    underlineHook = safetyhook::create_mid(test, DrawUnderline);
}

// The engine creates its graphics object after the first resolution is set, so this waits for it
export void InitUIScaling()
{
    static bool installed = false;
    auto graph = Graph();
    if (installed || !graph) return;
    installed = true;
    // Use the object's native Draw method, including renamed engines.
    // The engine can register its window class before the resolution hook
    // runs. Refresh its cached cursor once the actual game size is known;
    // intercepting LoadCursorA alone only affects future class registrations.
    using GetWindow = HWND(__stdcall*)(void*);
    auto window = reinterpret_cast<GetWindow>((*reinterpret_cast<uintptr_t**>(graph))[16 / sizeof(uintptr_t)])(graph);
    if (window)
        SetClassLongPtrW(window, GCLP_HCURSOR, reinterpret_cast<LONG_PTR>(LoadCursorHook(nullptr, MAKEINTRESOURCEA(32512))));
    auto draw = (*reinterpret_cast<uintptr_t**>(graph))[88 / sizeof(uintptr_t)];
    uiDrawHook = safetyhook::create_inline(reinterpret_cast<void*>(draw), DrawUI);
}

