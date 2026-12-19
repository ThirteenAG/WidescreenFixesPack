module;

#include <stdafx.h>
#include "common.h"
#include "FixSettings.hpp"

export module Sprite2d;

import Skeleton;
import Camera;
import Draw;
import Timer;
import Menu;
import TransparentMenu;

using RwIm2DVertex = void;

class CSprite2d
{
public:
    RwTexture* m_pTexture;
};

export bool g_noBorderAnim = false;
float s_bordersMult = 0.0f;
float s_topBar = 0.0f;
float s_bottomBar = 0.0f;
float s_pillarWidth = 0.0f;
float s_cameraZoom = 1.0f;
bool s_hasPillar = false;
bool s_hasLetterbox = false;
uint32_t s_lastActiveMs = 0;
uint32_t s_lastTickMs = 0;
uint32_t s_lastExitDrawMs = 0;
constexpr float BORDER_ANIM_SECS = 0.35f;

// vanilla 4:3 cutscene window geometry (8px top/bottom border insets cancel out)
constexpr float VANILLA_WINDOW_FRACTION = 0.7f;
// vanilla content window sits this many px above the screen center at 4:3
constexpr float VANILLA_CENTER_FUDGE_Y = 8.0f;
// minimum visible top border (fraction of the bottom border height) in letterbox mode
constexpr float MIN_TOP_BAR_BOTTOM_RATIO = 0.2f;

export bool g_isMouseCursor = false;
bool g_skipXCorrection = false;
bool g_isFullscreen = false;
bool g_hasTexture = false;
uint8_t g_alpha = 255;
CRect g_contentRect = {};
bool g_drawingBars = false;
bool bFullscreenMenuBackground = true;
bool g_drawingMenuBackground = false;
CSprite2d* SniperScopeSprite = nullptr;
bool g_drawingScopeQuarter = false;

int32_t (__cdecl* RwRenderStateSet)(int32_t state, void* value) = nullptr;
int32_t (__cdecl* RwRenderStateGet)(int32_t state, void* value) = nullptr;
constexpr intptr_t rwTEXTUREADDRESSCLAMP = 3;

// The game draws sprites with the wrapping texture addressing its frame setup leaves behind, so bilinear filtering
// blends a sprite's outermost pixels with the opposite edge of its texture: a line of the weapon icon's yellow frame
// under it whenever its bottom edge doesn't land on a whole pixel (HUD scale, many resolutions). A sprite's texture
// covers it once, so its edges are clamped while it draws, as the game already does for its loading screens.
class ClampedSpriteEdges
{
public:
    explicit ClampedSpriteEdges(CSprite2d* sprite)
    {
        if (!sprite->m_pTexture)
            return;
        RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSU, &addressU);
        RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSV, &addressV);
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void*)rwTEXTUREADDRESSCLAMP);
        clamped = true;
    }

    ~ClampedSpriteEdges()
    {
        if (!clamped)
            return;
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSU, addressU);
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSV, addressV);
    }

private:
    void* addressU = nullptr;
    void* addressV = nullptr;
    bool clamped = false;
};

static inline float CorrectX(float x)
{
    #if 0
    float arScale = DEFAULT_ASPECT_RATIO / SCREEN_ASPECT_RATIO;
    float offset = (SCREEN_WIDTH - SCREEN_WIDTH * arScale) / 2.0f;
    return offset + x * arScale;
    #endif

    return x;
}

static inline bool IsFullscreen(const CRect* r)
{
    return r->left <= 0.5f
        && r->top <= 0.5f
        && r->right >= SCREEN_WIDTH - 0.5f
        && r->bottom >= SCREEN_HEIGHT - 0.5f;
}

export bool g_wantsToMoveHudLeft = false;
export bool g_wantsToMoveHudRight = false;

static inline float GetHudOffset()
{
    if (g_wantsToMoveHudLeft)  return -fWidescreenHudOffset;
    if (g_wantsToMoveHudRight) return  fWidescreenHudOffset;
    return 0.0f;
}

static inline CRect* ScaleRect(CRect* r)
{
    if (g_drawingMenuBackground)
        return r;

    float offset = GetHudOffset();
    if (g_skipXCorrection)
    {
        *r = CRect(r->left + offset, r->bottom, r->right + offset, r->top);
        return r;
    }

    *r = CRect(CorrectX(r->left) + offset, r->bottom, CorrectX(r->right) + offset, r->top);
    return r;
}

static CRect ComputeContentRect(CSprite2d* sprite2d, const CRect* rect)
{
    float w = DEFAULT_ASPECT_RATIO, h = 1.0f; // default 4:3

    RwRaster* pRaster = RwTextureGetRaster(sprite2d->m_pTexture);
    if (pRaster)
    {
        int32_t texW = RwRasterGetWidth(pRaster);
        int32_t texH = RwRasterGetHeight(pRaster);
        if (texW > 0 && texH > 0 && texW != texH && static_cast<int64_t>(texW) != 2LL * texH)
        {
            w = (float)texW;
            h = (float)texH;
        }
    }

    // Fit by height; a picture wider than the screen (16:9 artwork on 4:3) fits by width instead, so nothing near its
    // edges is cut off
    float aspect = w / h;
    float halfW = SCREEN_HEIGHT * aspect / 2.0f;
    float halfH = (rect->bottom - rect->top) / 2.0f;
    if (halfW * 2.0f > SCREEN_WIDTH + 0.5f)
    {
        halfW = SCREEN_WIDTH / 2.0f;
        halfH = std::min(halfH, halfW / aspect);
    }
    float centerX = SCREEN_WIDTH / 2.0f;
    float centerY = (rect->bottom + rect->top) / 2.0f;

    return CRect(centerX - halfW, centerY + halfH, centerX + halfW, centerY - halfH);
}

static CRect ComputeCoverRect(CSprite2d* sprite2d, const CRect* rect)
{
    float w = DEFAULT_ASPECT_RATIO, h = 1.0f;

    RwRaster* pRaster = RwTextureGetRaster(sprite2d->m_pTexture);
    if (pRaster)
    {
        int32_t texW = RwRasterGetWidth(pRaster);
        int32_t texH = RwRasterGetHeight(pRaster);
        if (texW > 0 && texH > 0)
        {
            w = (float)texW;
            h = (float)texH;
        }
    }

    float aspect = w / h;
    float scaledH = SCREEN_WIDTH / aspect;
    float centerY = SCREEN_HEIGHT / 2.0f;
    float halfH = scaledH / 2.0f;

    return CRect(0.0f, centerY + halfH, SCREEN_WIDTH, centerY - halfH);
}

export SafetyHookInline shDrawRect1 = {};
// Covers the screen outside the picture; the drawn rect can't be used, the vertex hooks have moved it onto the picture
static void DrawPillarBars(const CRect& content)
{
    g_drawingBars = true;

    const float top = 0.0f;
    const float bottom = SCREEN_HEIGHT;

    uint8_t black[4] = { 0, 0, 0, g_alpha };
    CRect left (0.0f, top, content.left, bottom);
    CRect right(content.right, top, SCREEN_WIDTH, bottom);

    shDrawRect1.unsafe_ccall(&left, black);
    shDrawRect1.unsafe_ccall(&right, black);

    // Letterbox bars of a picture fitted by width
    if (content.top > top + 0.5f)
    {
        CRect upper(content.left, top, content.right, content.top);
        shDrawRect1.unsafe_ccall(&upper, black);
    }
    if (content.bottom < bottom - 0.5f)
    {
        CRect lower(content.left, content.bottom, content.right, bottom);
        shDrawRect1.unsafe_ccall(&lower, black);
    }

    g_drawingBars = false;
}

void TickBorderAnim(uint32_t now, bool active)
{
    if (!s_lastTickMs) { s_lastTickMs = now; return; }
    float dt = std::min((now - s_lastTickMs) / 1000.0f, 0.1f);
    s_lastTickMs = now;
    if (active)
        s_bordersMult = std::min(s_bordersMult + dt / BORDER_ANIM_SECS, 1.0f);
    else
        s_bordersMult = std::max(s_bordersMult - dt / BORDER_ANIM_SECS, 0.0f);
}

void RenderBorderBars()
{
    g_drawingBars = true;
    float m = s_bordersMult;

    if (s_hasLetterbox)
    {
        CRect top(0.0f, s_topBar * m, SCREEN_WIDTH, 0.0f);
        CRect bottom(0.0f, SCREEN_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT - s_bottomBar * m);
        CRGBA black(0, 0, 0, 255);
        shDrawRect1.unsafe_ccall(&top, &black);
        shDrawRect1.unsafe_ccall(&bottom, &black);
    }

    if (s_hasPillar)
    {
        float w = s_pillarWidth * m;
        CRect left(0.0f, 0.0f, w, SCREEN_HEIGHT);
        CRect right(SCREEN_WIDTH - w, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT);
        CRGBA black(0, 0, 0, 255);
        shDrawRect1.unsafe_ccall(&left, &black);
        shDrawRect1.unsafe_ccall(&right, &black);
    }

    g_drawingBars = false;
}

export CRect GetCurrentCutsceneContentRect()
{
    float m = s_bordersMult;
    float left = s_hasPillar ? s_pillarWidth * m : 0.0f;
    float right = s_hasPillar ? SCREEN_WIDTH - left : SCREEN_WIDTH;

    float y1 = 0.0f;
    float y2 = SCREEN_HEIGHT;
    if (s_hasLetterbox)
    {
        y1 = s_topBar * m;
        y2 = SCREEN_HEIGHT - s_bottomBar * m;
    }

    return CRect(left, y1, right, y2);
}

export bool AreCutsceneBordersVisible()
{
    if (s_bordersMult <= 0.01f)
        return false;

    auto pref = CMenuManager::m_PrefsUseWideScreen.get();
    if (pref == CutsceneBordersMode::Letterbox)
        return s_hasLetterbox;
    if (pref == CutsceneBordersMode::Pillarbox)
        return s_hasPillar;
    if (pref == CutsceneBordersMode::Both)
        return s_hasLetterbox || s_hasPillar;
    return false;
}

struct MenuBackgroundSplit
{
    std::string_view name;
    int originalColumn;
    int widescreenColumn;
};

// Columns inside artwork-free vertical strips in the original 512x512 textures
// (authored for 4:3) and textures/GTA3/models/menu's 1920x1080 replacements.
constexpr MenuBackgroundSplit menuBackgroundSplits[] = {
    { "mainmenu24",      197,  794 },
    { "singleplayer24",  112,  446 },
    { "multiplayer24",   357, 1136 },
    { "hostgame24",      149,  552 },
    { "findgame24",       86,  378 },
    { "connection24",    381, 1430 },
    { "Playersetup24",    96,  400 },
};

static const MenuBackgroundSplit* FindMenuBackground(CSprite2d* sprite)
{
    if (sprite->m_pTexture)
        for (const auto& split : menuBackgroundSplits)
            if (std::string_view(sprite->m_pTexture->name) == split.name)
                return &split;
    return nullptr;
}

SafetyHookInline shDraw3 = {};
static bool DrawMenuBackground(CSprite2d* sprite, void* edx, const CRect* rect, CRGBA* color, const MenuBackgroundSplit& split)
{
    auto raster = RwTextureGetRaster(sprite->m_pTexture);
    if (!raster || !shDraw3)
        return false;

    const auto width = RwRasterGetWidth(raster);
    const auto height = RwRasterGetHeight(raster);
    float aspect, u;
    if (width == 512 && height == 512)
    {
        aspect = DEFAULT_ASPECT_RATIO;
        u = (split.originalColumn + 0.5f) / width;
    }
    else if (width == 1920 && height == 1080)
    {
        aspect = 1920.0f / 1080.0f;
        u = (split.widescreenColumn + 0.5f) / width;
    }
    else
        return false;

    // Preserve both edges at the authored aspect when expanding. On narrower
    // screens fit the complete image instead of overlapping or cropping artwork.
    const float contentWidth = std::min(SCREEN_WIDTH, (rect->bottom - rect->top) * aspect);
    const float leftEnd = contentWidth * u;
    const float gap = SCREEN_WIDTH - contentWidth;
    const float rightStart = leftEnd + gap;
    g_isFullscreen = false;
    g_drawingMenuBackground = true;
    auto drawSlice = [&](float left, float right, float uLeft, float uRight)
    {
        CRect slice(left, rect->bottom, right, rect->top);
        shDraw3.unsafe_fastcall(sprite, edx, &slice, color,
            uLeft, 0.0f, uRight, 0.0f, uLeft, 1.0f, uRight, 1.0f);
    };
    // Constant U repeats the same texel column across the entire gap, including
    // its yellow stripe and frame, with no per-pixel draw calls or alpha overlap.
    if (gap > 0.0f)
    {
        drawSlice(0.0f, leftEnd, 0.0f, u);
        drawSlice(leftEnd, rightStart, u, u);
        drawSlice(rightStart, SCREEN_WIDTH, u, 1.0f);
    }
    else
        drawSlice(0.0f, SCREEN_WIDTH, 0.0f, 1.0f);
    g_drawingMenuBackground = false;
    return true;
}

SafetyHookInline shDraw1 = {};
void __fastcall Draw1(CSprite2d* sprite2d, void* edx, CRect* rect, CRGBA* col)
{
    ClampedSpriteEdges clamp(sprite2d);
    CRect backgroundRect;
    std::optional<MenuCanvas::Suspend> physicalBackground;
    if (MenuCanvas::Depth && IsFullscreen(rect) && FindMenuBackground(sprite2d))
    {
        backgroundRect = *rect;
        physicalBackground.emplace();
        backgroundRect.left = 0.0f;
        backgroundRect.right = SCREEN_WIDTH;
        rect = &backgroundRect;
    }
    g_isFullscreen = IsFullscreen(rect);
    g_hasTexture = sprite2d->m_pTexture != nullptr;

    if (const auto background = g_isFullscreen ? FindMenuBackground(sprite2d) : nullptr)
    {
        if (gTransparentMenuCanRender ||
            (bFullscreenMenuBackground && DrawMenuBackground(sprite2d, edx, rect, col, *background)))
        {
            g_isFullscreen = false;
            g_hasTexture = false;
            return;
        }
    }

    g_alpha = reinterpret_cast<uint8_t*>(col)[3];
    if (g_isFullscreen && g_hasTexture) g_contentRect = ComputeContentRect(sprite2d, rect);
    shDraw1.unsafe_fastcall(sprite2d, edx, rect, col);
    if (g_isFullscreen && g_hasTexture) DrawPillarBars(g_contentRect);
    g_isFullscreen = false; g_hasTexture = false;
}

SafetyHookInline shDraw2 = {};
void __fastcall Draw2(CSprite2d* sprite2d, void* edx, CRect* rect, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom)
{
    ClampedSpriteEdges clamp(sprite2d);
    g_isFullscreen = IsFullscreen(rect);
    g_hasTexture = sprite2d->m_pTexture != nullptr;
    g_alpha = reinterpret_cast<uint8_t*>(colorLeft)[3];
    if (g_isFullscreen && g_hasTexture) g_contentRect = ComputeContentRect(sprite2d, rect);
    shDraw2.unsafe_fastcall(sprite2d, edx, rect, colorLeft, colorTop, colorRight, colorBottom);
    if (g_isFullscreen && g_hasTexture) DrawPillarBars(g_contentRect);
    g_isFullscreen = false; g_hasTexture = false;
}

void __fastcall Draw3(CSprite2d* sprite2d, void* edx, CRect* rect, CRGBA* col,
    float u0, float v0, float u1, float v1, float u3, float v3, float u2, float v2)
{
    ClampedSpriteEdges clamp(sprite2d);
    g_isFullscreen = IsFullscreen(rect);
    g_hasTexture = sprite2d->m_pTexture != nullptr;
    g_alpha = reinterpret_cast<uint8_t*>(col)[3];
    if (g_isFullscreen && g_hasTexture) g_contentRect = ComputeContentRect(sprite2d, rect);
    g_drawingScopeQuarter = sprite2d == SniperScopeSprite;
    shDraw3.unsafe_fastcall(sprite2d, edx, rect, col, u0, v0, u1, v1, u3, v3, u2, v2);
    g_drawingScopeQuarter = false;
    if (g_isFullscreen && g_hasTexture) DrawPillarBars(g_contentRect);
    g_isFullscreen = false; g_hasTexture = false;
}

SafetyHookInline shDraw4 = {};
void __fastcall Draw4(CSprite2d* sprite2d, void* edx, float x, float y, float w, float h, CRGBA* color)
{
    ClampedSpriteEdges clamp(sprite2d);
    g_hasTexture = sprite2d->m_pTexture != nullptr;
    shDraw4.unsafe_fastcall(sprite2d, edx, x, y, w, h, color);
    g_hasTexture = false;
}

SafetyHookInline shDraw5 = {};
void __fastcall Draw5(CSprite2d* sprite2d, void* edx, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, CRGBA* color)
{
    ClampedSpriteEdges clamp(sprite2d);
    g_hasTexture = sprite2d->m_pTexture != nullptr;
    shDraw5.unsafe_fastcall(sprite2d, edx, x1, y1, x2, y2, x3, y3, x4, y4, color);
    g_hasTexture = false;
}

void __cdecl DrawRect1(CRect* r, CRGBA* col)
{
    g_hasTexture = false;
    g_isFullscreen = IsFullscreen(r);
    shDrawRect1.unsafe_ccall(r, col);
    g_isFullscreen = false;
}

SafetyHookInline shDrawRect2 = {};
void __cdecl DrawRect2(CRect* r, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom)
{
    g_hasTexture = false;
    g_skipXCorrection = true;
    shDrawRect2.unsafe_ccall(r, colorLeft, colorTop, colorRight, colorBottom);
    g_skipXCorrection = false;
}

SafetyHookInline shDrawRectXLU = {};
void __cdecl DrawRectXLU(CRect* r, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom)
{
    g_hasTexture = false;
    g_skipXCorrection = true;
    shDrawRectXLU.unsafe_ccall(r, colorLeft, colorTop, colorRight, colorBottom);
    g_skipXCorrection = false;
}

SafetyHookInline shAddSpriteToBank = {};
void __cdecl AddSpriteToBank(int index, CRect* r, CRGBA* color, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4)
{
    return shAddSpriteToBank.unsafe_ccall(index, r, color, x1, y1, x2, y2, x3, y3, x4, y4);
}

// The scope's four quarters meet at the screen centre, on a row and a column of pixel centres. With multisampling both
// quarters shade those pixels and the crosshair line on the texture's edge comes out twice as thick. The shared edges
// go between two pixels instead, with the texture coordinates following them, so every pixel shows what it shows
// without multisampling. Corners: (left, top) u1 v1, (right, top) u2 v2, (left, bottom) u3 v3, (right, bottom) u4 v4.
static void SnapScopeQuarter(CRect* r, float& u1, float& v1, float& u2, float& v2, float& u3, float& v3, float& u4, float& v4)
{
    const float seamX = float(RsGlobal->width / 2) - 0.5f;
    const float seamY = float(RsGlobal->height / 2) - 0.5f;
    const CRect o = *r;
    const float ou1 = u1, ov1 = v1, ou2 = u2, ov2 = v2, ou3 = u3, ov3 = v3, ou4 = u4, ov4 = v4;
    auto snap = [](float& edge, float target) -> float
    {
        if (std::abs(edge - (target + 0.5f)) >= 0.25f)
            return 0.0f;
        const float moved = target - edge;
        edge = target;
        return moved;
    };

    if (float t = snap(r->left, seamX) / (o.right - o.left); t != 0.0f)
    {
        u1 += t * (ou2 - ou1); v1 += t * (ov2 - ov1);
        u3 += t * (ou4 - ou3); v3 += t * (ov4 - ov3);
    }
    if (float t = snap(r->right, seamX) / (o.right - o.left); t != 0.0f)
    {
        u2 += t * (ou2 - ou1); v2 += t * (ov2 - ov1);
        u4 += t * (ou4 - ou3); v4 += t * (ov4 - ov3);
    }
    if (float t = snap(r->top, seamY) / (o.bottom - o.top); t != 0.0f)
    {
        u1 += t * (ou3 - ou1); v1 += t * (ov3 - ov1);
        u2 += t * (ou4 - ou2); v2 += t * (ov4 - ov2);
    }
    if (float t = snap(r->bottom, seamY) / (o.bottom - o.top); t != 0.0f)
    {
        u3 += t * (ou3 - ou1); v3 += t * (ov3 - ov1);
        u4 += t * (ou4 - ou2); v4 += t * (ov4 - ov2);
    }
}

SafetyHookInline shSetVertices1 = {};
void __cdecl SetVertices1(CRect* posn, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom, float u1, float v1, float u2, float v2, float u3, float v3, float u4, float v4)
{
    if (g_isFullscreen && g_hasTexture)
        *posn = g_contentRect;
    else
        ScaleRect(posn);

    if (g_drawingScopeQuarter)
        SnapScopeQuarter(posn, u1, v1, u2, v2, u3, v3, u4, v4);
    return shSetVertices1.unsafe_ccall(posn, colorLeft, colorTop, colorRight, colorBottom, u1, v1, u2, v2, u3, v3, u4, v4);
}

SafetyHookInline shSetVertices2 = {};
void __cdecl SetVertices2(CRect* posn, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom, unsigned int _far)
{
    if (g_isMouseCursor)
    {
        return shSetVertices2.unsafe_ccall(posn, colorLeft, colorTop, colorRight, colorBottom, _far);
    }

    if (g_drawingBars)
    {
        // bar rects already in screen space, pass through
    }
    else if (g_isFullscreen && g_hasTexture)
    {
        // textured fullscreen: apply texture-aspect-derived rect
        *posn = g_contentRect;
    }
    else if (!g_isFullscreen)
    {
        // normal UI element: scale
        ScaleRect(posn);
    }
    // else: untextured fullscreen (fade/overlay): stretch, don't touch
    return shSetVertices2.unsafe_ccall(posn, colorLeft, colorTop, colorRight, colorBottom, _far);
}

SafetyHookInline shSetVertices3 = {};
void __cdecl SetVertices3(RwIm2DVertex* vertices, CRect* posn, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom, float u1, float v1, float u2, float v2, float u3, float v3, float u4, float v4)
{
    return shSetVertices3.unsafe_ccall(vertices, ScaleRect(posn), colorLeft, colorTop, colorRight, colorBottom, u1, v1, u2, v2, u3, v3, u4, v4);
}

SafetyHookInline shSetVertices4 = {};
void __cdecl SetVertices4(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, CRGBA* colorLeft, CRGBA* colorTop, CRGBA* colorRight, CRGBA* colorBottom)
{
    float off = GetHudOffset();
    return shSetVertices4.unsafe_ccall(CorrectX(x1) + off, y1, CorrectX(x2) + off, y2, CorrectX(x3) + off, y3, CorrectX(x4) + off, y4, colorLeft, colorTop, colorRight, colorBottom);
}

SafetyHookInline shSetVertices5 = {};
void __cdecl SetVertices5(int numVerts, float* posn, float* texCoors, CRGBA* color)
{
    float off = GetHudOffset();
    for (int i = 0; i < numVerts; i++)
        posn[i * 2] = CorrectX(posn[i * 2]) + off;
    return shSetVertices5.unsafe_ccall(numVerts, posn, texCoors, color);
}

SafetyHookInline shSetMaskVertices = {};
void __cdecl SetMaskVertices(int numVerts, float* posn)
{
    float off = GetHudOffset();
    for (int i = 0; i < numVerts; i++)
        posn[i * 2] = CorrectX(posn[i * 2]) + off;
    return shSetMaskVertices.unsafe_ccall(numVerts, posn);
}

SafetyHookInline shShowRadarTrace{};
void __cdecl ShowRadarTrace(float x, float y, unsigned int size, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
{
    g_skipXCorrection = true;
    shShowRadarTrace.unsafe_ccall(CorrectX(x), y, size, red, green, blue, alpha);
    g_skipXCorrection = false;
}

SafetyHookInline shDrawBordersForWideScreen{};
void __fastcall DrawBordersForWideScreen(CCamera* camera, void* edx)
{
    g_skipXCorrection = true;

    uint32_t now = CTimer::m_snTimeInMilliseconds;

    bool widescreenOn = camera->m_WideScreenOn;
    bool isFading = camera->GetFading();
    float fadeAlpha = camera->m_fFLOATingFade;

    static bool  s_prevIsFading = false;

    bool fadeJustStarted = !s_prevIsFading && isFading;

    // screen faded but m_bFading already cleared (zero-timeout fades get processed
    // by ProcessFade before rendering, so their fade start edge is never seen here)
    bool isFadedScreen = !isFading && fadeAlpha > 50.0f;

    // sudden fades remove the borders immediately; gradual black fades animate
    // them out via TickBorderAnim below. m_FadeTargetIsSplashScreen is set by
    // SetFadeColour only for black (0,0,0) fades, so any non-black fade (white
    // flash etc.) counts as sudden even with a non-zero duration
    bool isFlashFade = fadeAlpha > 50.0f || camera->m_fTimeToFadeOut == 0.0f
        || !camera->m_FadeTargetIsSplashScreen;

    if ((fadeJustStarted && isFlashFade) || isFadedScreen)
    {
        s_bordersMult = 0.0f;
    }

    bool shouldBeActive = widescreenOn && !isFading && !isFadedScreen;

    if (g_noBorderAnim)
        s_bordersMult = widescreenOn ? 1.0f : 0.0f;
    else
        TickBorderAnim(now, shouldBeActive);

    // compute geometry whenever the cutscene is active, even during fades, so
    // the cutscene zoom is correct from the first frame (no FOV jump later)
    bool shouldComputeGeometry = widescreenOn;
    if (shouldComputeGeometry)
    {
        const float screenAspect = (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT;
        const float contentAspect = DEFAULT_ASPECT_RATIO / VANILLA_WINDOW_FRACTION;

        s_hasLetterbox = false;
        s_hasPillar = false;
        s_topBar = 0.0f;
        s_bottomBar = 0.0f;
        s_pillarWidth = 0.0f;
        s_cameraZoom = 1.0f;

        if (screenAspect > contentAspect)
        {
            // Pillarbox
            s_hasPillar = true;
            float contentWidth = SCREEN_HEIGHT * contentAspect;
            s_pillarWidth = (SCREEN_WIDTH - contentWidth) * 0.5f;
            s_cameraZoom = VANILLA_WINDOW_FRACTION * screenAspect / DEFAULT_ASPECT_RATIO;
        }
        else
        {
            // Letterbox
            s_hasLetterbox = true;
            float contentFractionTarget = screenAspect / contentAspect;
            s_cameraZoom = std::max(1.0f,
                contentFractionTarget + 1.5f * VANILLA_CENTER_FUDGE_Y * screenAspect / 480.0f
                    * (1.0f + MIN_TOP_BAR_BOTTOM_RATIO) / (1.0f - MIN_TOP_BAR_BOTTOM_RATIO));
            float contentFraction = contentFractionTarget / s_cameraZoom;
            float windowCenter = 0.5f - 0.75f * VANILLA_CENTER_FUDGE_Y * screenAspect / (480.0f * s_cameraZoom);
            s_topBar = std::max(windowCenter - contentFraction * 0.5f, 0.0f) * SCREEN_HEIGHT;
            s_bottomBar = std::max(1.0f - windowCenter - contentFraction * 0.5f, 0.0f) * SCREEN_HEIGHT;
        }

        if (camera->m_BlurType == MOTION_BLUR_NONE || camera->m_BlurType == MOTION_BLUR_LIGHT_SCENE)
            camera->m_imotionBlurAddAlpha = 80;

        s_lastActiveMs = now;
    }

    // Render whenever the animation multiplier is still visible
    auto pref = CMenuManager::m_PrefsUseWideScreen.get();
    bool canRender = s_bordersMult > 0.01f && (shouldComputeGeometry || !g_noBorderAnim);
    if (pref && canRender)
    {
        bool renderBorders = false;
        if (pref == CutsceneBordersMode::Letterbox && s_hasLetterbox)
            renderBorders = true;
        else if (pref == CutsceneBordersMode::Pillarbox && s_hasPillar)
            renderBorders = true;
        else if (pref == CutsceneBordersMode::Both)
            renderBorders = true;

        if (renderBorders)
            RenderBorderBars();
    }

    s_prevIsFading = isFading;

    // apply the cutscene FOV instantly, no animation
    g_cutsceneCameraZoom = s_cameraZoom;

    g_skipXCorrection = false;
}

class Sprite2d
{
public:
    Sprite2d()
    {
        WFP::onGameInitEvent() += []()
        {
            bFullscreenMenuBackground = FixSettings().Bool("GRAPHICS.FullscreenMenuBackground");
            OnSettingChange("GRAPHICS.FullscreenMenuBackground", []() { bFullscreenMenuBackground = FixSettings().Bool("GRAPHICS.FullscreenMenuBackground"); });

            {
                auto pattern = hook::pattern("E8 ? ? ? ? 89 D9 83 C4 34");
                shSetVertices1 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetVertices1);

                pattern = hook::pattern("E8 ? ? ? ? 89 D9 83 C4 ? E8 ? ? ? ? 6A ? 68 ? ? ? ? 6A ? E8 ? ? ? ? 83 C4 ? 83 C4");
                shSetVertices2 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetVertices2);

                pattern = hook::pattern("E8 ? ? ? ? 8B 04 9D ? ? ? ? FF 04 9D");
                shSetVertices3 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetVertices3);

                pattern = hook::pattern("E8 ? ? ? ? 89 D9 83 C4 30");
                shSetVertices4 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetVertices4);

                pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 83 7C 24 ? ? 7E");
                shSetVertices5 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetVertices5);

                pattern = hook::pattern("E8 ? ? ? ? 59 59 6A ? 68 ? ? ? ? 6A ? E8 ? ? ? ? 43");
                shSetMaskVertices = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetMaskVertices);
            }

            {
                auto pattern = find_pattern("A1 ? ? ? ? 83 EC 08 83 38 00 75 26 6A 10", "83 EC 14 A1 ? ? ? ? 8B 10 85 D2 74 16 8B 54 24 18");
                RwRenderStateSet = (decltype(RwRenderStateSet))pattern.get_first();

                pattern = find_pattern("8B 15 ? ? ? ? FF 62 24", "83 EC 08 8B 44 24 10 8B 54 24 0C 89 44 24 04 A1 ? ? ? ? 89 14 24 FF 50 24");
                RwRenderStateGet = (decltype(RwRenderStateGet))pattern.get_first();
            }

            {
                auto pattern = hook::pattern("E8 ? ? ? ? EB ? 8D 44 20 ? B9");
                shDraw1 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), Draw1);

                pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? FF 35 ? ? ? ? FF 35 ? ? ? ? E8 ? ? ? ? 59 59 E8 ? ? ? ? E8 ? ? ? ? FF 35");
                shDraw2 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), Draw2);

                pattern = hook::pattern("E8 ? ? ? ? E9 ? ? ? ? 89 C0 8D 40 ? 8D 8C 24 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? ? ? ? ? ? ? ? ? ? ? 50");
                shDraw3 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), Draw3);

                // CHud::Sprites[20] is a quarter of the sniper scope
                pattern = hook::pattern("BD ? ? ? ? C6 05 ? ? ? ? ? C6 05 ? ? ? ? ? 8B 04 DD");
                SniperScopeSprite = *pattern.get_first<CSprite2d*>(1) + 20;

                pattern = hook::pattern("E8 ? ? ? ? 8D 4C 24 ? 68 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 8D 44 24 ? 8D 8B");
                shDraw4 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), Draw4);

                pattern = hook::pattern("FF 74 24 ? E8 ? ? ? ? 83 C4 ? 5D 5E");
                shDraw5 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(4)).as_int(), Draw5);

                pattern = hook::pattern("E8 ? ? ? ? 59 59 6A ? 6A ? E8 ? ? ? ? 59 59 6A ? 6A ? E8 ? ? ? ? 8B 83 ? ? ? ? 59 48");
                shDrawRect1 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), DrawRect1);

                pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? E9 ? ? ? ? 0F BF B4 24");
                shDrawRect2 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), DrawRect2);

                pattern = hook::pattern("E8 ? ? ? ? 8B 0D ? ? ? ? 83 C4 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? DF E0");
                shDrawRectXLU = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), DrawRectXLU);

                pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? ? ? ? ? ? ? ? ? ? ? ? ? 50 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 50");
                shAddSpriteToBank = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), AddSpriteToBank);
            }

            {
                auto pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? E9 ? ? ? ? 8D 84 20 ? ? ? ? FF 74 24");
                shShowRadarTrace = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), ShowRadarTrace);
            }

            {
                auto pattern = hook::pattern("74 ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 85 C0");
                injector::MakeNOP(pattern.get_first(), 2, true);

                pattern = hook::pattern("74 ? B9 ? ? ? ? E8 ? ? ? ? 8B 35");
                injector::MakeNOP(pattern.get_first(), 2, true);

                pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? 85 C0 74 ? 0F BE 90");
                shDrawBordersForWideScreen = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), DrawBordersForWideScreen);
            }

            {
                // Draw black border for sniper and rocket launcher
                auto pattern = hook::pattern("E8 ? ? ? ? 59 59 B9 ? ? ? ? E8");
                static auto Render2dStuff = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    CRGBA black(0, 0, 0, 255);
                    g_skipXCorrection = true;
                    g_drawingBars = true;

                    // Sniper
                    CRect t1(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT / 2 - SCREEN_SCALE_Y(210));
                    CRect t2(0.0f, SCREEN_HEIGHT / 2 + SCREEN_SCALE_Y(210), SCREEN_WIDTH, SCREEN_HEIGHT);
                    CRect t3(0.0f, 0.0f, SCREEN_WIDTH / 2 - SCREEN_SCALE_X(210), SCREEN_HEIGHT);
                    CRect t4(SCREEN_WIDTH / 2 + SCREEN_SCALE_X(210), 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT);
                    shDrawRect1.unsafe_ccall(&t1, &black);
                    shDrawRect1.unsafe_ccall(&t2, &black);
                    shDrawRect1.unsafe_ccall(&t3, &black);
                    shDrawRect1.unsafe_ccall(&t4, &black);

                    g_drawingBars = false;
                    g_skipXCorrection = false;
                });
            }
        };
    }
} Sprite2d;
