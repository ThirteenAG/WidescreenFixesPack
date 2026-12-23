#include "Game.hpp"
#include <cmath>
#include <cstring>
extern "C" {
#include <pspdisplay.h>
}

// 2D output is corrected in framebuffer space, after the game has laid it out
// for 480x272. Two paths reach the GE:
//  - Transformed geometry (the immediate-mode quads, HUD meshes, Flash shapes)
//    is placed by the viewport the engine emits; its GE viewport and scissor
//    words are rewritten as the engine emits them.
//  - Through-mode sprites, rectangles and glyph runs carry screen coordinates;
//    their freshly written vertices are rewritten in place.
// A transform is only active while a HUD element or a Flash movie draws, so
// the 3D scene and the full-screen post-processing passes are never touched.
namespace mc3 {
namespace {
uintptr_t context;          // GE context: +8 command cursor, +12 vertex top (grows downward)
uintptr_t currentViewport;  // address of the engine's current-viewport pointer
SafetyMipsInline viewportHook, spriteHook, glyphHook, rectHook, movieHook, shapeHook, flashGlyphHook, pageHook, videoHook, promptHook, frameHook;
SafetyMipsMid elementHooks[maxHudElementHooks];
injector::hook_back<uint32_t(uintptr_t)> applyViewport;
injector::hook_back<uint32_t(int, int, int, int, int, int, int, int, unsigned, int, int, int)> sprite;
injector::hook_back<uint32_t(uintptr_t, uintptr_t, uintptr_t, int, unsigned)> glyphs;
injector::hook_back<uint32_t(int, int, int, int, unsigned, int)> rect;
injector::hook_back<uint32_t(uintptr_t, int)> movie;
injector::hook_back<void(uintptr_t, uintptr_t)> shape;
injector::hook_back<uint32_t(uintptr_t, int, int, int, float)> flashGlyph;
injector::hook_back<uint32_t(uintptr_t)> page;
injector::hook_back<uint32_t(unsigned)> video;
injector::hook_back<void(uintptr_t)> prompt;
injector::hook_back<void()> endFrame;
bool videoFrame;
float stageWidth, stageHeight; // of the Flash movie being drawn

// The engine's GE OFFSET places screen pixel 0 at 2048-240 / 2048-136.
constexpr float originX = 1808.0f, originY = 1912.0f;

float Float24(uint32_t word) {
    const uint32_t bits = word << 8; float value; std::memcpy(&value, &bits, 4); return value;
}
uint32_t Word24(uint32_t word, float value) {
    uint32_t bits; std::memcpy(&bits, &value, 4); return (word & 0xFF000000u) | (bits >> 8);
}
int Clamp(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

uintptr_t& Cursor() { return at<uintptr_t>(context + 8); }
uintptr_t& VertexTop() { return at<uintptr_t>(context + 12); }

void PatchViewport(uintptr_t begin, uintptr_t end) {
    const auto& t = screen;
    for (auto p = begin; p + 4 <= end; p += 4) {
        auto& word = at<uint32_t>(p);
        switch (word >> 24) {
        case 0x42: word = Word24(word, Float24(word) * t.ax); break;
        case 0x43: word = Word24(word, Float24(word) * t.ay); break;
        case 0x45: word = Word24(word, t.x(Float24(word) - originX) + originX); break;
        case 0x46: word = Word24(word, t.y(Float24(word) - originY) + originY); break;
        case 0xD4: {
            const int x = Clamp(int(std::floor(t.x(float(word & 0x3FF)))), 0, 479);
            const int y = Clamp(int(std::floor(t.y(float((word >> 10) & 0x3FF)))), 0, 271);
            word = (word & 0xFF000000u) | unsigned(x) | (unsigned(y) << 10);
            break;
        }
        case 0xD5: {
            const int x = Clamp(int(std::ceil(t.x(float((word & 0x3FF) + 1)))) - 1, 0, 479);
            const int y = Clamp(int(std::ceil(t.y(float(((word >> 10) & 0x3FF) + 1)))) - 1, 0, 271);
            word = (word & 0xFF000000u) | unsigned(x) | (unsigned(y) << 10);
            break;
        }
        }
    }
}

// Through-mode vertices with 16-bit positions. Sprites and glyph runs use
// u16 u, v; s16 x, y, z (10 bytes); Flash glyphs add a colour (16 bytes).
// Masks (Expand) cover every pixel the transformed scissor admits: corner
// pairs round outward, so stencil clears never leave a stale edge row.
template<unsigned Stride, unsigned Position, bool Expand>
void PatchVertices(uintptr_t begin, uintptr_t end) {
    const auto& t = screen;
    unsigned index = 0;
    for (auto p = begin; p + Stride <= end; p += Stride, ++index) {
        auto& x = at<int16_t>(p + Position);
        auto& y = at<int16_t>(p + Position + 2);
        const float tx = t.x(float(x)), ty = t.y(float(y));
        if (Expand) {
            const bool last = index & 1;
            x = int16_t(last ? std::ceil(tx) : std::floor(tx));
            y = int16_t(last ? std::ceil(ty) : std::floor(ty));
        } else {
            x = int16_t(std::lround(tx));
            y = int16_t(std::lround(ty));
        }
    }
}

uint32_t ApplyViewport(uintptr_t viewport) {
    if (!screen.active) return applyViewport.fun(viewport);
    const auto begin = Cursor();
    const auto result = applyViewport.fun(viewport);
    const auto end = Cursor();
    if (end > begin && end - begin < 0x100) PatchViewport(begin, end);
    return result;
}

// Re-emit the current viewport so the GE state follows a transform change.
void Reapply() {
    const auto viewport = at<uintptr_t>(currentViewport);
    if (!viewport) return;
    at<uint32_t>(viewport + 0x130) |= 1;
    ApplyViewport(viewport);
}

void SetTransform(const ScreenTransform& value) {
    const bool changed = screen.active || value.active;
    screen = value;
    if (changed) Reapply();
}

template<unsigned Stride = 10, unsigned Position = 4, bool Expand = false, class Draw> uint32_t Through(bool fullWidth, Draw draw) {
    if (!screen.active || fullWidth) return draw();
    const auto top = VertexTop();
    const auto result = draw();
    const auto bottom = VertexTop();
    if (bottom < top && top - bottom < 0x10000) PatchVertices<Stride, Position, Expand>(bottom, top);
    return result;
}

uint32_t Sprite(int x0, int y0, int x1, int y1, int u0, int v0, int u1, int v1, unsigned color, int a10, int a11, int a12) {
    if (videoFrame) {
        // Pillarboxed movie frame: clear the bars, then draw the frame narrowed.
        rect.fun(0, 0, 480, 272, 0xFF000000u, 1);
        return Through(false, [&] { return sprite.fun(x0, y0, x1, y1, u0, v0, u1, v1, color, a10, a11, a12); });
    }
    // Full-width fills and fades keep covering the whole screen.
    return Through(x0 <= 0 && x1 >= 480, [&] { return sprite.fun(x0, y0, x1, y1, u0, v0, u1, v1, color, a10, a11, a12); });
}
uint32_t Glyphs(uintptr_t origin, uintptr_t positions, uintptr_t uvs, int count, unsigned color) {
    return Through(false, [&] { return glyphs.fun(origin, positions, uvs, count, color); });
}
uint32_t Rect(int x, int y, int w, int h, unsigned color, int raw) {
    return Through<10, 4, true>(x <= 0 && x + w >= 480, [&] { return rect.fun(x, y, w, h, color, raw); });
}

uint32_t FlashGlyph(uintptr_t font, int x, int y, int glyph, float scale) {
    return Through<16, 8>(false, [&] { return flashGlyph.fun(font, x, y, glyph, scale); });
}

// Black bars outside the centered native frame: sides on wide screens
// (pillarbox, bit 1), top and bottom on narrow ones (letterbox, bit 0).
void ClearOutside(int bars) {
    const float k = Widening();
    constexpr unsigned black = 0xFF000000u;
    if (k > 1.001f && (bars & 2)) {
        const int side = int(std::ceil((screenWidth - screenWidth / k) * 0.5f));
        rect.fun(0, 0, side, 272, black, 1);
        rect.fun(480 - side, 0, side, 272, black, 1);
    } else if (k < 0.999f && (bars & 1)) {
        const int band = int(std::ceil((screenHeight - screenHeight * k) * 0.5f));
        rect.fun(0, 0, 480, band, black, 1);
        rect.fun(0, 272 - band, 480, band, black, 1);
    }
}

// Loading screens draw no 3D scene and no full-screen clear: the area beside
// the centered layout would keep the last 3D frame.
bool HasScene() {
    return sceDisplayGetVcount() - sceneVcount <= 4;
}
void ClearWithoutScene() {
    if (!HasScene()) ClearOutside(3);
}

// Bounds of a Flash shape on its stage. The shape is a list of 16-bit
// commands: 1 line, 2 strip, 3 pen, 4 fill, 5 line style, 0 end.
struct Bounds { float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f; bool textured = false; };
Bounds ShapeBounds(uintptr_t object, uintptr_t state) {
    Bounds b;
    const auto matrix = &at<float>(state + 24);
    auto command = at<const int16_t*>(object + 16);
    while (const auto code = uint16_t(*command++)) {
        if (code == 1 || code == 2) {
            for (int count = *command++; count > 0; --count, command += 2) {
                constexpr float twip = 1.0f / 20.0f;
                const float u = command[0] * twip, v = command[1] * twip;
                const float x = u * matrix[0] + v * matrix[2] + matrix[4];
                const float y = u * matrix[1] + v * matrix[3] + matrix[5];
                b.left = std::fmin(b.left, x); b.right = std::fmax(b.right, x);
                b.top = std::fmin(b.top, y); b.bottom = std::fmax(b.bottom, y);
            }
        } else if (code == 3) command += 2;
        else if (code == 4) {
            // Fill styles are 40 bytes each, the bitmap is at +32.
            if (const int style = *command++) b.textured |= at<uintptr_t>(at<uintptr_t>(object + 8) + 40 * (style - 1) + 32) != 0;
        } else if (code == 5) ++command;
    }
    return b;
}

// Plain and gradient fills drawn over the whole stage in front of the 3D scene cover the whole
// screen, everything else keeps the centred layout.
void Shape(uintptr_t object, uintptr_t state) {
    if (screen.active && stageWidth > 0.0f && HasScene()) {
        const auto bounds = ShapeBounds(object, state);
        const bool shade = !bounds.textured;
        const bool wide = shade && bounds.left <= 1.0f && bounds.right >= stageWidth - 1.0f;
        const bool tall = shade && bounds.top <= 1.0f && bounds.bottom >= stageHeight - 1.0f;
        const auto centred = screen;
        auto full = centred;
        if (wide) { full.ax = 1.0f; full.bx = 0.0f; }
        if (tall) { full.ay = 1.0f; full.by = 0.0f; }
        if (full.ax != centred.ax || full.ay != centred.ay) {
            SetTransform(full);
            shape.fun(object, state);
            SetTransform(centred);
            return;
        }
    }
    shape.fun(object, state);
}

// Flash menus, loading screens and overlays keep their proportions, centred.
uint32_t Movie(uintptr_t object, int flag) {
    const auto player = at<uintptr_t>(object + 4);
    const auto stage = player ? at<uintptr_t>(player + 4) : 0;
    stageWidth = stage ? at<float>(stage + 28) : 0.0f;
    stageHeight = stage ? at<float>(stage + 36) : 0.0f;
    if (screen.active) return movie.fun(object, flag);
    RefreshAspect();
    ClearWithoutScene();
    SetTransform(ScreenTransform::around(240.0f, 136.0f, 1.0f));
    const auto result = movie.fun(object, flag);
    SetTransform({});
    return result;
}

// Menu pages: the Flash frame and the native-font items drawn over it.
uint32_t Page(uintptr_t widget) {
    if (screen.active) return page.fun(widget);
    MenuFrame();
    RefreshAspect();
    ClearWithoutScene();
    SetTransform(ScreenTransform::around(240.0f, 136.0f, 1.0f));
    const auto result = page.fun(widget);
    SetTransform({});
    return result;
}

// Movie frames are drawn by the MPEG display thread with through-mode
// sprites only, so no viewport needs re-emitting.
uint32_t Video(unsigned texture) {
    RefreshAspect();
    const auto t = ScreenTransform::around(240.0f, 136.0f, 1.0f);
    if (screen.active || !t.active) return video.fun(texture);
    screen = t; videoFrame = true;
    const auto result = video.fun(texture);
    videoFrame = false; screen = {};
    return result;
}

// "To skip/pause camera" prompt: right-aligned text above the bottom edge.
// During the opening fly-by it stays inside the bordered picture.
void Prompt(uintptr_t object) {
    if (screen.active) return prompt.fun(object);
    RefreshAspect();
    const float box = hudAspect;
    const bool framed = Cutscene();
    if (framed && (cutsceneBorders & 2) && (box == 0.0f || box > nativeAspect)) hudAspect = nativeAspect;
    auto t = ScreenTransform::around(480.0f, 272.0f, hudScale, true);
    hudAspect = box;
    const float k = Widening();
    if (framed && (cutsceneBorders & 1) && k < 0.999f) {
        t.by -= std::ceil((screenHeight - screenHeight * k) * 0.5f);
        t.active = true;
    }
    SetTransform(t);
    prompt.fun(object);
    SetTransform({});
}

// End of the frame's display list: the opening fly-by gets its borders over
// everything drawn this frame.
void EndFrame() {
    RefreshDisplayOptions();
    if (Cutscene()) {
        RefreshAspect();
        ClearOutside(cutsceneBorders);
    }
    endFrame.fun();
}

// HUD elements are laid out by the engine's split-screen layout: relative
// position between two screen sides, with minimum/maximum side distances.
ScreenTransform ElementTransform(uintptr_t object) {
    float anchorX = 240.0f, anchorY = 136.0f;
    bool known = false;
    const auto layout = at<uintptr_t>(object + 24);
    const int index = at<int>(object + 28);
    if (layout && index >= 0 && index < 16) {
        const auto entry = layout + 156 + 24 * index;
        const float rx = at<float>(entry), ry = at<float>(entry + 12);
        const int mx = at<int>(entry + 8), my = at<int>(entry + 20);
        if (rx >= 0.0f && rx <= 1.0f && ry >= 0.0f && ry <= 1.0f) {
            known = true;
            // An unbounded side distance means the element spans that axis
            // (full-screen overlays, the centred mirror): keep it centred.
            if (mx < 1000) anchorX = rx < 0.4f ? 0.0f : rx > 0.6f ? 480.0f : 240.0f;
            if (my < 1000) anchorY = ry < 0.4f ? 0.0f : ry > 0.6f ? 272.0f : 136.0f;
            // The power-up icon shares the minimap's entry but sits beside
            // the speedometer.
            const int x = at<int>(object + 16);
            if (anchorX == 0.0f && x > 320 && x < 480) anchorX = screenWidth;
        }
    }
    if (!known) {
        const int x = at<int>(object + 16), y = at<int>(object + 20);
        anchorX = x < 160 ? 0.0f : x > 320 ? 480.0f : 240.0f;
        anchorY = y < 90 ? 0.0f : y > 182 ? 272.0f : 136.0f;
    }
    return ScreenTransform::around(anchorX, anchorY, hudScale, true);
}

void DrawElement(uintptr_t object, uintptr_t function) {
    if (screen.active) {
        injector::cstd<void(uintptr_t)>::call(function, object);
        return;
    }
    RefreshAspect();
    SetTransform(ElementTransform(object));
    injector::cstd<void(uintptr_t)>::call(function, object);
    SetTransform({});
}
}

void InstallHud() {
    const auto rectSite = pattern.get_first("FF 00 2A 31 ?? ?? 09 3C 1D 00 40 15 ?? ?? 29 25 40 52 04 00", 0);
    const auto viewportSite = pattern.get_first("F0 FF BD 27 30 01 85 8C 00 00 B0 AF 25 80 80 00 01 00 A4 30", 0);
    const auto selectSite = pattern.get_first("F0 FF BD 27 ?? ?? 85 8F 00 00 BF AF 05 00 85 10", 0);
    const auto spriteSite = pattern.get_first("0C 00 A2 8F 00 00 AC 8F FF 00 43 30", 0);
    const auto glyphSite = pattern.get_first("00 00 8F C4 00 49 07 00 80 50 07 00 04 00 8C C4", 0);
    const auto movieSite = pattern.get_first("D0 FF BD 27 0C 00 B1 AF FF 00 B1 30 04 00 85 8C", 0);
    const auto shapeSite = pattern.get_first("E0 FF BD 27 08 00 B2 AF 10 00 92 8C 18 00 A6 24 00 00 CC C4", 0);
    const auto flashGlyphSite = pattern.get_first("C0 FF BD 27 1C 00 B0 AF 25 80 80 00 20 00 B1 AF 25 88 A0 00 0C 00 04 8E", 0);
    const auto pageSite = pattern.get_first("F0 FF BD 27 44 00 85 8C 00 00 BF AF 01 00 A6 30 0B 00 C0 10 00 02 A5 30", 0);
    const auto videoSite = pattern.get_first("E0 FF BD 27 ?? ?? 05 3C 10 00 B0 AF ?? ?? B0 24 08 00 05 8E 00 CC 06 3C 00 00 A6 AC", 0);
    const auto promptSite = pattern.get_first("90 FF BD 27 54 00 B0 AF 25 80 80 00 ?? ?? 84 8F 7F 43 07 3C 04 00 86 8C", 0);
    const auto manager = pattern.get_first("D0 FF BD 27 0C 00 B1 AF ?? ?? 11 3C ?? ?? 31 26 08 00 25 8E 00 C9 06 3C", 0);
    const auto frameSite = pattern.get_first("F0 FF BD 27 04 00 B1 AF ?? ?? 11 3C ?? ?? 31 26 48 00 24 92 00 00 B0 AF 08 00 B2 AF", 0);
    context = Absolute(rectSite, 4, 12);
    raceDirector = gameGP + int16_t(injector::ReadMemory<uint16_t>(promptSite + 12));
    currentViewport = gameGP + int16_t(injector::ReadMemory<uint16_t>(selectSite + 4));

    viewportHook = safetymips::create_inline(viewportSite, ApplyViewport);
    applyViewport.fun = viewportHook.original<decltype(applyViewport.fun)>();
    spriteHook = safetymips::create_inline(spriteSite, Sprite);
    sprite.fun = spriteHook.original<decltype(sprite.fun)>();
    glyphHook = safetymips::create_inline(glyphSite, Glyphs);
    glyphs.fun = glyphHook.original<decltype(glyphs.fun)>();
    rectHook = safetymips::create_inline(rectSite, Rect);
    rect.fun = rectHook.original<decltype(rect.fun)>();
    movieHook = safetymips::create_inline(movieSite, Movie);
    movie.fun = movieHook.original<decltype(movie.fun)>();
    shapeHook = safetymips::create_inline(shapeSite, Shape);
    shape.fun = shapeHook.original<decltype(shape.fun)>();
    flashGlyphHook = safetymips::create_inline(flashGlyphSite, FlashGlyph);
    flashGlyph.fun = flashGlyphHook.original<decltype(flashGlyph.fun)>();
    pageHook = safetymips::create_inline(pageSite, Page);
    page.fun = pageHook.original<decltype(page.fun)>();
    videoHook = safetymips::create_inline(videoSite, Video);
    video.fun = videoHook.original<decltype(video.fun)>();
    promptHook = safetymips::create_inline(promptSite, Prompt);
    prompt.fun = promptHook.original<decltype(prompt.fun)>();
    frameHook = safetymips::create_inline(frameSite, EndFrame);
    endFrame.fun = frameHook.original<decltype(endFrame.fun)>();

    // Each HUD element draw is a virtual call: lw a1,4(a1); jalr a1; addu a0,a2.
    // The wrapper performs the same call inside the element's transform.
    safetymips::Options replace;
    replace.execute_original = false;
    replace.instructions = 3;
    replace.preserve = 0; // a call site: caller-saved FPU/VFPU state is dead here
    unsigned count = 0;
    for (size_t i = 0; count < sizeof(elementHooks) / sizeof(elementHooks[0]); ++i) {
        const auto site = range_pattern.get(i, manager, 0x7C0, "04 00 A5 8C 09 F8 A0 00 21 20 86 00", 0);
        if (!site) break;
        elementHooks[count++] = safetymips::create_mid(site, [](SafetyMipsContext& regs) {
            DrawElement(regs.a0 + regs.a2, at<uintptr_t>(regs.a1 + 4));
        }, replace);
    }
#ifndef NDEBUG
    logger.WriteF("HUD: context %08X viewport %08X elements %u", unsigned(context), unsigned(currentViewport), count);
#endif
}
}
