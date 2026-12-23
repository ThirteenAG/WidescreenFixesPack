#include "Game.hpp"
#include <cmath>
#include <cstring>
extern "C"
{
#include <pspdisplay.h>
}

// 2D output is corrected in framebuffer space, after the game has laid it out
// for 480x272 and scaled it to the 512x320 buffer. Two paths reach the GE:
//  - Transformed geometry (immediate-mode quads, HUD meshes, Flash shapes and text)
//    is placed by the viewport the engine emits; its GE viewport and scissor
//    words are rewritten as the engine emits them.
//  - Through-mode sprites, rectangles and glyph runs carry screen coordinates;
//    their freshly written vertices are rewritten in place.
// A transform is only active while a HUD element or a Flash movie draws, so
// the 3D scene and the full-screen post-processing passes are never touched.
namespace mcdub
{
namespace
{
uintptr_t context;         // GE context: +8 command cursor, +12 vertex top (grows downward)
uintptr_t currentViewport; // address of the engine's current-viewport pointer
SafetyMipsInline viewportHook, spriteHook, glyphHook, rectHook, movieHook, shapeHook, pageHook, promptHook, arrowHook, messagesHook, mapHook, frameHook;
SafetyMipsMid elementHooks[maxHudElementHooks];
injector::hook_back<uint32_t(uintptr_t)> applyViewport;
injector::hook_back<uint32_t(int, int, int, int, int, int, int, int, unsigned, int, int, int)> sprite;
injector::hook_back<uint32_t(uintptr_t, uintptr_t, uintptr_t, int, unsigned)> glyphs;
injector::hook_back<uint32_t(int, int, int, int, unsigned, int)> rect;
injector::hook_back<uint32_t(uintptr_t, int)> movie;
injector::hook_back<void(uintptr_t, uintptr_t)> shape;
injector::hook_back<uint32_t(uintptr_t)> page;
injector::hook_back<void(uintptr_t)> prompt;
injector::hook_back<void(uintptr_t)> arrow;
injector::hook_back<void(uintptr_t, int)> messages;
injector::hook_back<uint32_t(uintptr_t)> fullMap;
injector::hook_back<void()> endFrame;
float stageWidth, stageHeight; // of the Flash movie being drawn
bool menuLayout;               // the centred transform of a menu page or movie is active

// The engine's GE OFFSET places buffer pixel 0 at 2048-256 / 2048-160.
constexpr float originX = 1792.0f, originY = 1888.0f;
constexpr int lastX = int(bufferWidth) - 1, lastY = int(bufferHeight) - 1;

float Float24(uint32_t word)
{
    const uint32_t bits = word << 8;
    float value;
    std::memcpy(&value, &bits, 4);
    return value;
}
uint32_t Word24(uint32_t word, float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return (word & 0xFF000000u) | (bits >> 8);
}
int Clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high
                                            : value;
}

uintptr_t& Cursor()
{
    return at<uintptr_t>(context + 8);
}
uintptr_t& VertexTop()
{
    return at<uintptr_t>(context + 12);
}

void PatchViewport(uintptr_t begin, uintptr_t end)
{
    const auto& t = screen;
    for (auto p = begin; p + 4 <= end; p += 4)
    {
        auto& word = at<uint32_t>(p);
        switch (word >> 24)
        {
            case 0x42:
                word = Word24(word, Float24(word) * t.ax);
                break;
            case 0x43:
                word = Word24(word, Float24(word) * t.ay);
                break;
            case 0x45:
                word = Word24(word, t.x(Float24(word) - originX) + originX);
                break;
            case 0x46:
                word = Word24(word, t.y(Float24(word) - originY) + originY);
                break;
            // Extended shapes are only bounded by the buffer.
            case 0xD4: {
                if (t.wholeScreen)
                {
                    word &= 0xFF000000u;
                    break;
                }
                const int x = Clamp(int(std::floor(t.x(float(word & 0x3FF)))), 0, lastX);
                const int y = Clamp(int(std::floor(t.y(float((word >> 10) & 0x3FF)))), 0, lastY);
                word = (word & 0xFF000000u) | unsigned(x) | (unsigned(y) << 10);
                break;
            }
            case 0xD5: {
                if (t.wholeScreen)
                {
                    word = (word & 0xFF000000u) | unsigned(lastX) | (unsigned(lastY) << 10);
                    break;
                }
                const int x = Clamp(int(std::ceil(t.x(float((word & 0x3FF) + 1)))) - 1, 0, lastX);
                const int y = Clamp(int(std::ceil(t.y(float(((word >> 10) & 0x3FF) + 1)))) - 1, 0, lastY);
                word = (word & 0xFF000000u) | unsigned(x) | (unsigned(y) << 10);
                break;
            }
        }
    }
}

// Through-mode vertices of sprites, rectangles and glyph runs: u16 u, v; s16 x, y, z.
// Masks (Expand) cover every pixel the transformed scissor admits: corner
// pairs round outward, so stencil clears never leave a stale edge row.
template <bool Expand>
void PatchVertices(uintptr_t begin, uintptr_t end)
{
    constexpr unsigned Stride = 10, Position = 4;
    const auto& t = screen;
    unsigned index = 0;
    for (auto p = begin; p + Stride <= end; p += Stride, ++index)
    {
        auto& x = at<int16_t>(p + Position);
        auto& y = at<int16_t>(p + Position + 2);
        const float tx = t.x(float(x)), ty = t.y(float(y));
        if (Expand)
        {
            const bool last = index & 1;
            x = int16_t(last ? std::ceil(tx) : std::floor(tx));
            y = int16_t(last ? std::ceil(ty) : std::floor(ty));
        }
        else
        {
            x = int16_t(std::lround(tx));
            y = int16_t(std::lround(ty));
        }
    }
}

uint32_t ApplyViewport(uintptr_t viewport)
{
    if (!screen.active)
        return applyViewport.fun(viewport);
    const auto begin = Cursor();
    const auto result = applyViewport.fun(viewport);
    const auto end = Cursor();
    if (end > begin && end - begin < 0x100)
        PatchViewport(begin, end);
    return result;
}

// Re-emit the current viewport so the GE state follows a transform change.
void Reapply()
{
    const auto viewport = at<uintptr_t>(currentViewport);
    if (!viewport)
        return;
    at<uint32_t>(viewport + 0x130) |= 1;
    ApplyViewport(viewport);
}

void SetTransform(const ScreenTransform& value)
{
    const bool changed = screen.active || value.active;
    screen = value;
    if (changed)
        Reapply();
}

template <bool Expand = false, class Draw>
uint32_t Through(bool fullWidth, Draw draw)
{
    if (!screen.active || fullWidth)
        return draw();
    const auto top = VertexTop();
    const auto result = draw();
    const auto bottom = VertexTop();
    if (bottom < top && top - bottom < 0x10000)
        PatchVertices<Expand>(bottom, top);
    return result;
}

// Sprites and rectangles take buffer pixels when their last argument is set.
int Width(int raw)
{
    return uint8_t(raw) ? int(bufferWidth) : int(screenWidth);
}

uint32_t Sprite(int x0, int y0, int x1, int y1, int u0, int v0, int u1, int v1, unsigned color, int a10, int a11, int raw)
{
    // Full-width fills and fades keep covering the whole screen.
    return Through(x0 <= 0 && x1 >= Width(raw), [&] { return sprite.fun(x0, y0, x1, y1, u0, v0, u1, v1, color, a10, a11, raw); });
}
uint32_t Glyphs(uintptr_t origin, uintptr_t positions, uintptr_t uvs, int count, unsigned color)
{
    return Through(false, [&] { return glyphs.fun(origin, positions, uvs, count, color); });
}
uint32_t Rect(int x, int y, int w, int h, unsigned color, int raw)
{
    return Through<true>(x <= 0 && x + w >= Width(raw), [&] { return rect.fun(x, y, w, h, color, raw); });
}

// Black bars outside the centered native frame: sides on wide screens
// (pillarbox, bit 1), top and bottom on narrow ones (letterbox, bit 0).
void ClearOutside(int bars)
{
    const float k = Widening();
    constexpr unsigned black = 0xFF000000u;
    constexpr int width = int(bufferWidth), height = int(bufferHeight);
    if (k > 1.001f && (bars & 2))
    {
        const int side = int(std::ceil((bufferWidth - bufferWidth / k) * 0.5f));
        rect.fun(0, 0, side, height, black, 1);
        rect.fun(width - side, 0, side, height, black, 1);
    }
    else if (k < 0.999f && (bars & 1))
    {
        const int band = int(std::ceil((bufferHeight - bufferHeight * k) * 0.5f));
        rect.fun(0, 0, width, band, black, 1);
        rect.fun(0, height - band, width, band, black, 1);
    }
}

// Loading screens draw no 3D scene and no full-screen clear: the area beside
// the centered layout would keep the last 3D frame.
bool HasScene()
{
    return sceDisplayGetVcount() - sceneVcount <= 4;
}
void ClearWithoutScene()
{
    if (!HasScene())
        ClearOutside(3);
}

// Bounds of a Flash shape on its stage. The shape is a list of 16-bit
// commands: 1 line, 2 strip, 3 pen, 4 fill, 5 line style, 0 end.
struct Bounds
{
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    int sides = 0;
    bool textured = false;
};
Bounds ShapeBounds(uintptr_t object, uintptr_t state)
{
    Bounds b;
    const auto matrix = &at<float>(state + 24);
    auto command = at<const int16_t*>(object + 16);
    while (const auto code = uint16_t(*command++))
    {
        if (code == 1 || code == 2)
        {
            for (int count = *command++; count > 0; --count, command += 2)
            {
                constexpr float twip = 1.0f / 20.0f;
                const float u = command[0] * twip, v = command[1] * twip;
                const float x = u * matrix[0] + v * matrix[2] + matrix[4];
                const float y = u * matrix[1] + v * matrix[3] + matrix[5];
                if (x < b.left - 0.1f)
                    b.sides = 1;
                else if (x < b.left + 0.1f)
                    ++b.sides;
                b.left = std::fmin(b.left, x);
                b.right = std::fmax(b.right, x);
                b.top = std::fmin(b.top, y);
                b.bottom = std::fmax(b.bottom, y);
            }
        }
        else if (code == 3)
            command += 2;
        else if (code == 4)
        {
            // Fill styles are 40 bytes each, the bitmap is at +32.
            if (const int style = *command++)
                b.textured |= at<uintptr_t>(at<uintptr_t>(object + 8) + 40 * (style - 1) + 32) != 0;
        }
        else if (code == 5)
            ++command;
    }
    return b;
}

// Panels, bands and fills that run off the stage end at the real sides of the
// display: their outer vertices are moved there while the shape is drawn.
class Extension
{
    struct Saved
    {
        int16_t* where;
        int16_t value;
    };
    static constexpr int capacity = 96;
    Saved saved[capacity];
    int count = 0;
    bool open = false;
    static constexpr float edge = 3.0f; // bands end up to this far from the stage side
    void Move(int16_t& value, float scale, float offset, float size, float low, float high)
    {
        const float current = value * scale / 20.0f + offset;
        float target = current;
        if (current <= edge)
            target = std::fmin(current, low);
        else if (current >= size - edge)
            target = std::fmax(current, high);
        if (target == current || count == capacity)
            return;
        saved[count++] = { &value, value };
        value = int16_t(Clamp(int((target - offset) * 20.0f / scale), -32768, 32767));
    }

public:
    Extension(uintptr_t object, uintptr_t state, const Bounds& bounds)
    {
        const auto matrix = &at<float>(state + 24);
        if (bounds.textured)
            return;
        const float width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
        // What waits beside the stage stays hidden, except the rest of a row of
        // stripes that was just drawn on it.
        static uintptr_t row;
        const bool visible = bounds.right > edge && bounds.left < stageWidth - edge && bounds.bottom > edge && bounds.top < stageHeight - edge;
        open = width >= stageWidth * 0.12f && height >= stageHeight * 0.08f && (visible || row == object);
        row = open ? object : 0;
        if (std::fabs(matrix[1]) > 0.001f || std::fabs(matrix[2]) > 0.001f || matrix[0] == 0.0f || matrix[3] == 0.0f)
            return;
        // A small piece counts when it has a straight side along the edge, like a panel corner.
        const bool corner = bounds.sides > 1 && height >= stageHeight * 0.08f && bounds.left <= edge && bounds.left > -edge * 8.0f;
        if (width < stageWidth * 0.35f && height < stageHeight * 0.9f && !corner)
            return;
        const bool horizontal = screen.ax < 1.0f;
        if (!horizontal && (bounds.left > edge || bounds.right < stageWidth - edge))
            return;
        const float size = horizontal ? stageWidth : stageHeight;
        const float first = horizontal ? bounds.left : bounds.top, last = horizontal ? bounds.right : bounds.bottom;
        if (last <= edge || first >= size - edge || (first > edge && last < size - edge))
            return;
        open = true;
        const float side = horizontal ? screenWidth : screenHeight;
        const float a = horizontal ? screen.ax : screen.ay, b = horizontal ? screen.bx : screen.by;
        const float low = -b / a * size / side, high = (side - b) / a * size / side;
        const float scale = matrix[horizontal ? 0 : 3], offset = matrix[horizontal ? 4 : 5];
        auto command = at<int16_t*>(object + 16);
        while (const auto code = uint16_t(*command++))
        {
            if (code == 1 || code == 2)
            {
                for (int points = *command++; points > 0; --points, command += 2)
                    Move(command[horizontal ? 0 : 1], scale, offset, size, low, high);
            }
            else
                command += code == 3 ? 2 : code <= 5 ? 1
                                                     : 0;
        }
    }
    ~Extension()
    {
        while (count)
        {
            --count;
            *saved[count].where = saved[count].value;
        }
    }
    explicit operator bool() const
    {
        return open;
    }
};

void Shape(uintptr_t object, uintptr_t state)
{
    if (!menuLayout || !screen.active || stageWidth <= 0.0f || !HasScene())
        return shape.fun(object, state);
    const Extension extension(object, state, ShapeBounds(object, state));
    if (!extension)
        return shape.fun(object, state);
    const auto centred = screen;
    auto open = centred;
    open.wholeScreen = true;
    SetTransform(open);
    shape.fun(object, state);
    SetTransform(centred);
}

// Flash menus, loading screens and overlays keep their proportions, centred.
uint32_t Movie(uintptr_t object, int flag)
{
    const auto player = at<uintptr_t>(object + 4);
    const auto stage = player ? at<uintptr_t>(player + 4) : 0;
    stageWidth = stage ? at<float>(stage + 28) : 0.0f;
    stageHeight = stage ? at<float>(stage + 36) : 0.0f;
    if (screen.active)
    {
        if (screen.wholeScreen)
        {
            auto centred = screen;
            centred.wholeScreen = false;
            SetTransform(centred);
        }
        return movie.fun(object, flag);
    }
    RefreshAspect();
    ClearWithoutScene();
    menuLayout = true;
    SetTransform(ScreenTransform::around(240.0f, 136.0f, 1.0f));
    const auto result = movie.fun(object, flag);
    menuLayout = false;
    SetTransform({});
    return result;
}

// Menu pages: the Flash frame and the native-font items drawn over it.
uint32_t Page(uintptr_t widget)
{
    if (screen.active)
        return page.fun(widget);
    MenuFrame();
    RefreshAspect();
    ClearWithoutScene();
    menuLayout = true;
    SetTransform(ScreenTransform::around(240.0f, 136.0f, 1.0f));
    const auto result = page.fun(widget);
    menuLayout = false;
    SetTransform({});
    return result;
}

// The navigation page: its Flash frame with the city map, markers and labels over it.
uint32_t FullMap(uintptr_t object)
{
    if (screen.active)
        return fullMap.fun(object);
    RefreshAspect();
    ClearWithoutScene();
    menuLayout = true;
    auto t = ScreenTransform::around(240.0f, 136.0f, 1.0f);
    t.wholeScreen = t.active; // until the Flash frame
    SetTransform(t);
    // The tiled backdrop is a quad around the middle: size at +8, texture corners at +32.
    const auto backdrop = at<uintptr_t>(object + 580);
    float saved[2][3];
    for (int axis = 0; axis < 2; ++axis)
    {
        const float scale = 1.0f / (axis ? t.ay : t.ax);
        const uintptr_t fields[] = { backdrop + 8 + 4 * axis, backdrop + 32 + 4 * axis, backdrop + 40 + 4 * axis };
        for (int i = 0; i < 3; ++i)
        {
            saved[axis][i] = at<float>(fields[i]);
            at<float>(fields[i]) *= scale;
        }
    }
    const auto result = fullMap.fun(object);
    for (int axis = 0; axis < 2; ++axis)
    {
        at<float>(backdrop + 8 + 4 * axis) = saved[axis][0];
        at<float>(backdrop + 32 + 4 * axis) = saved[axis][1];
        at<float>(backdrop + 40 + 4 * axis) = saved[axis][2];
    }
    menuLayout = false;
    SetTransform({});
    return result;
}

// "To skip/pause camera" prompt: text in the bottom left corner.
// During the opening fly-by it stays inside the bordered picture.
void Prompt(uintptr_t object)
{
    if (screen.active)
        return prompt.fun(object);
    RefreshAspect();
    const float box = hudAspect;
    const bool framed = Cutscene();
    if (framed && (cutsceneBorders & 2) && (box == 0.0f || box > nativeAspect))
        hudAspect = nativeAspect;
    auto t = ScreenTransform::around(0.0f, 272.0f, hudScale, true);
    hudAspect = box;
    const float k = Widening();
    if (framed && (cutsceneBorders & 1) && k < 0.999f)
    {
        t.by -= std::ceil((screenHeight - screenHeight * k) * 0.5f);
        t.active = true;
    }
    SetTransform(t);
    prompt.fun(object);
    SetTransform({});
}

// End of the frame's display list: the opening fly-by gets its borders over
// everything drawn this frame.
void EndFrame()
{
    RefreshDisplayOptions();
    BeginFramePacing();
    if (Cutscene())
    {
        RefreshAspect();
        ClearOutside(cutsceneBorders);
    }
    endFrame.fun();
    EndFramePacing();
}

// HUD elements are laid out by the engine's split-screen layout: relative
// position between two screen sides, with minimum/maximum side distances.
ScreenTransform ElementTransform(uintptr_t object)
{
    float anchorX = 240.0f, anchorY = 136.0f;
    bool known = false;
    const auto layout = at<uintptr_t>(object + 24);
    const int index = at<int>(object + 28);
    if (layout && index >= 0 && index < 16)
    {
        const auto entry = layout + 156 + 24 * index;
        const float rx = at<float>(entry), ry = at<float>(entry + 12);
        const int mx = at<int>(entry + 8), my = at<int>(entry + 20);
        if (rx >= 0.0f && rx <= 1.0f && ry >= 0.0f && ry <= 1.0f)
        {
            known = true;
            // An unbounded side distance means the element spans that axis
            // (full-screen overlays, the centred mirror): keep it centred.
            if (mx < 1000)
                anchorX = rx < 0.4f ? 0.0f : rx > 0.6f ? 480.0f
                                                       : 240.0f;
            if (my < 1000)
                anchorY = ry < 0.4f ? 0.0f : ry > 0.6f ? 272.0f
                                                       : 136.0f;
            // Counters of the two top corners share their entries, so the
            // position on screen tells the side.
            const int x = at<int>(object + 16);
            if (anchorX != 240.0f && x < 480)
                anchorX = x > 200 ? screenWidth : 0.0f;
        }
    }
    if (!known)
    {
        const int x = at<int>(object + 16), y = at<int>(object + 20);
        anchorX = x < 160 ? 0.0f : x > 320 ? 480.0f
                                           : 240.0f;
        anchorY = y < 90 ? 0.0f : y > 182 ? 272.0f
                                          : 136.0f;
    }
    return ScreenTransform::around(anchorX, anchorY, hudScale, true);
}

void DrawElement(uintptr_t object, uintptr_t function)
{
    if (screen.active)
    {
        injector::cstd<void(uintptr_t)>::call(function, object);
        return;
    }
    RefreshAspect();
    SetTransform(ElementTransform(object));
    injector::cstd<void(uintptr_t)>::call(function, object);
    SetTransform({});
}

// The 3D arrow above the car has a viewport and a camera of its own.
void Arrow(uintptr_t object)
{
    hudCamera = true;
    if (screen.active)
    {
        arrow.fun(object);
    }
    else
    {
        RefreshAspect();
        SetTransform(ScreenTransform::around(240.0f, 0.0f, hudScale, true));
        arrow.fun(object);
        SetTransform({});
    }
    hudCamera = false;
}

// Race messages are laid out around the middle of the screen.
void Messages(uintptr_t object, int visible)
{
    if (screen.active)
        return messages.fun(object, visible);
    RefreshAspect();
    SetTransform(ScreenTransform::around(240.0f, 136.0f, hudScale, true));
    messages.fun(object, visible);
    SetTransform({});
}
} // namespace

void InstallHud()
{
    const auto rectSite = pattern.get_first("FF 00 2A 31 ?? ?? 09 3C 19 00 40 15", 0);
    const auto viewportSite = pattern.get_first("E0 FF BD 27 30 01 85 8C 10 00 B0 AF 25 80 80 00 01 00 A4 30", 0);
    const auto selectSite = pattern.get_first("E0 FF BD 27 ?? ?? 85 8F 10 00 BF AF 06 00 85 50", 0);
    const auto spriteSite = pattern.get_first("F0 FF BD 27 1C 00 A2 8F FF 00 43 30", 0);
    const auto glyphSite = pattern.get_first("00 00 90 C4 04 00 8F C4 80 41 04 3C", 0);
    const auto movieSite = pattern.get_first("B0 FF BD 27 04 00 86 8C 2C 00 B2 AF", 0);
    const auto shapeSite = pattern.get_first("B0 FF BD 27 25 30 80 00 2C 00 B1 AF", 0);
    const auto pageSite = pattern.get_first("E0 FF BD 27 44 00 85 8C 10 00 BF AF 01 00 A6 30", 0);
    const auto promptSite = pattern.get_first("70 FF BD 27 7C 00 B0 AF 25 80 80 00", 0);
    const auto arrowSite = pattern.get_first("20 FD BD 27 0C 00 85 90 B4 02 B4 E7", 0);
    const auto messagesSite = pattern.get_first("B0 FF BD 27 84 00 86 90 38 00 B7 AF", 0);
    const auto mapSite = pattern.get_first("50 FF BD 27 A6 02 85 90 80 3F 06 3C", 0);
    const auto manager = pattern.get_first(hudManagerPattern, 0);
    const auto frameSite = pattern.get_first("B0 FF BD 27 38 00 B2 AF ?? ?? 12 3C ?? ?? 52 26 38 00 44 8E", 0);
    context = Absolute(rectSite, 4, 12);
    raceDirector = gameGP + int16_t(injector::ReadMemory<uint16_t>(promptSite + 12));
    currentViewport = gameGP + int16_t(injector::ReadMemory<uint16_t>(selectSite + 4));

    const auto hook = [](SafetyMipsInline& target, auto& original, uintptr_t site, auto replacement) {
        target = safetymips::create_inline(site, replacement);
        original.fun = target.template original<decltype(original.fun)>();
    };
    hook(viewportHook, applyViewport, viewportSite, ApplyViewport);
    hook(spriteHook, sprite, spriteSite, Sprite);
    hook(glyphHook, glyphs, glyphSite, Glyphs);
    hook(rectHook, rect, rectSite, Rect);
    hook(movieHook, movie, movieSite, Movie);
    hook(shapeHook, shape, shapeSite, Shape);
    hook(pageHook, page, pageSite, Page);
    hook(promptHook, prompt, promptSite, Prompt);
    hook(arrowHook, arrow, arrowSite, Arrow);
    hook(messagesHook, messages, messagesSite, Messages);
    hook(mapHook, fullMap, mapSite, FullMap);
    hook(frameHook, endFrame, frameSite, EndFrame);

    // Each HUD element draw is a virtual call: lw a1,4(a1); jalr a1; addu a0,a2.
    // The wrapper performs the same call inside the element's transform.
    safetymips::Options replace;
    replace.execute_original = false;
    replace.instructions = 3;
    replace.preserve = 0; // a call site: caller-saved FPU/VFPU state is dead here
    unsigned count = 0;
    for (; count < maxHudElementHooks; ++count)
    {
        const auto site = range_pattern.get(count, manager, hudManagerSize, hudElementPattern, 0);
        if (!site)
            break;
        elementHooks[count] = safetymips::create_mid(site, [](SafetyMipsContext& regs) { DrawElement(regs.a0 + regs.a2, at<uintptr_t>(regs.a1 + 4)); }, replace);
    }
#ifndef NDEBUG
    logger.WriteF("HUD: context %08X viewport %08X elements %u", unsigned(context), unsigned(currentViewport), count);
#endif
}
} // namespace mcdub
