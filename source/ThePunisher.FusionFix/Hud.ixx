module;

#include <stdafx.h>
#include <atomic>
#ifdef _DEBUG
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#endif

export module Hud;

import NativeMenu;
import ComVars;
import MenuLayout;

export
{
#ifdef _DEBUG
std::map<uintptr_t, uint32_t> retXmap;
std::map<uintptr_t, uint32_t> retYmap;
#endif


enum HudCoords
{
    HEALTH_CLUSTER_COORDS_RELATIVE_TO_HEALTH_CLUSTER_BACKGROUND,
    HEALTH_CLUSTER_BACKGROUND_COORDS__SET_ME_TO_MOVE_HEALTHSLAUGHTER_HUD,
    HEALTH_BAR_COORDS_RELATIVE_TO_HEALTH_CLUSTER_BACKGROUND,
    HEALTH_BAR_WIDTH_HEIGHT_NEED_IT_SINCE_HEALTH_AND_ARMOR_ARE_IN_THE_SAME_METER,
    SLAUGHTER_METER_COORDS_RELATIVE_TO_HEALTH_CLUSTER_BACKGROUND,
    SKULL_ICON_RELATIVE_TO_HEALTH_CLUSTER_BACKGROUND,
    USE_MESSAGE,
    MAIN_WEAPON_UPPER_LEFT_CORNER,
    WEAPON_ICON_OFFSET_FROM_UPPER_LEFT_CORNER_OF_BOX,
    AMMO_COUNTER_OFFSET_FROM_UPPER_LEFT_CORNER_OF_BOX,
    RESERVE_AMMO_BAR_OFFSET_FROM_UPPER_LEFT_CORNER_OF_BOX,
    RETICLE_OFFSETS_FROM_CENTER_OF_SCREEN,
    HUMAN_SHIELD,
    THE_INTERROGATE_INTERACTIVE_HUD_ELEMENT,
    THE_INTERROGATE_CONTROL_EXPLAINATION,
    AMMO_PICKUP_MESSAGES,
    HUD_PERSONA_BACKGROUND,
    HUD_PERSONA_HEAD,
    FRONT_DAMAGE_INDICATOR_CENTER,
    LEFT_DAMAGE_INDICATOR_CENTER,
    BACK_DAMAGE_INDICATOR_CENTER,
    RIGHT_DAMAGE_INDICATOR_CENTER,
    HUD_MESSAGE_LOG_TEXT_AREA_WIDTH_HEIGHT_IGNORED,
    HUD_COUNTDOWN_TIMER,
    GENERIC_MESSAGE_BACKGROUND_BITMAP_COORDINATES,
    GENERIC_MESSAGE_TEXT_LOCATION,
    GENERIC_MESSAGE_TEXT_WIDTH_IN_PIXELS_LINE_1,
    POSITION_OF_OBJECTIVES_POPUP_FRAME,
    COMBO_SCORE_DISPLAY,
    LOADING_PROGRESS_BAR_NOTE_NOT_A_HUD_ITEM,
    TUTORIAL_MESSAGE,
    TUTORIAL_MESSAGE_WIDTH_Y_IS_IGNORED,
    CHALLENGE_MODE_TEXT_X_IGNORED_CAUSE_ITS_CENTERED_ON_THE_SCREEN,
    PUNISHMENT_MODE_TEXT_X_IGNORED,
    PUNISHMENT_MODE_COUNTER,
    SECONDARY_HEALTH_BAR_X_IGNORED,
    SUBTITLE_YPOS_X_IS_USED_TO_LIMIT_WIDTH_MESSAGE_WIDTH__SCREEN_WIDTH__2X
};



std::atomic<float> RequestedHudAspect{ 0.0f };
std::atomic<float> RequestedHudScale{ 1.0f };
std::atomic<float> RequestedSubtitleScale{ 1.0f };
std::atomic<float> RequestedCrosshairScale{ 1.0f };
std::atomic_bool HudLayoutPending{ false };
}

// All four layouts of hud.tbl use the same artwork and fonts at the same pixel size, so only the 640x480 one shows the
// HUD at its intended share of the screen. The HUD is laid out for a canvas of about that height with the shape of the
// screen, and the game's 2D functions enlarge it to the screen's resolution.
namespace HudCanvas
{
    constexpr int LayoutWidth = 640;
    constexpr int LayoutHeight = 480;
    constexpr size_t Rows = SUBTITLE_YPOS_X_IS_USED_TO_LIMIT_WIDTH_MESSAGE_WIDTH__SCREEN_WIDTH__2X + 1;

    struct Point
    {
        int32_t x, y;
    };
    using Table = std::array<Point, Rows>;

    struct Canvas
    {
        bool scaled{};
        int width{}, height{};
        float scaleX{ 1.0f }, scaleY{ 1.0f };
        float left{};
        Table table{};
    };

    using PunMenuLayout::Transform;
    using PunMenuLayout::Current;

    Canvas Hud, Subtitles;
    Table Layout;
    Table* GameTable{};
    const Table* ShownTable{};
    float* MessageSlides[3]{};
    float LockOnSpeed = 600.0f;

    struct Vertex
    {
        float x, y, z;
        uint32_t colour;
        float u, v, u2, v2;
    };

    int(__cdecl* TextureSize)(int, int*, int*){};
    int(__cdecl* SetState)(int, int, int, int, int, int){};
    int(__cdecl* DrawVertices)(int, int, const Vertex*, int, int, int){};
    bool(__cdecl* InCutscene)(){};
    GameRef<float> TextureScaleU, TextureScaleV;
    GameRef<int> DialogType;
    // The smallest x and y the game's fill may start at
    GameRef<int> FillClipLeft, FillClipTop;
    GameRef<int> SightTop, SightBottom, SlaughterBackground;

    SafetyHookInline SelectLayoutHook, MessageSlidesHook, RegionHook, BitmapHook, QuadHook, LineHook, FillHook, ProjectHook, MouseHook;
    SafetyHookInline HudHook, MessagesHook, MessageHook, HealthBarHook, ReticleHook, ScopeHook, PointerHook;
    injector::hook_back<int(__cdecl*)()> DialogInput, DialogDraw;
    injector::hook_back<int(__cdecl*)(int, int, int, int, int)> MountedReticle;

    Point Fit(size_t kind, int32_t x, int32_t y, const Canvas& canvas, float requested)
    {
        const float screenWidth = static_cast<float>(canvas.width);
        const float aspect = requested > 0 ? ClampHudAspectRatio(requested, Screen.fAspectRatio) : Screen.fAspectRatio;
        const float width = std::min(screenWidth, canvas.height * aspect);
        const float left = (screenWidth - width) * 0.5f;
        const auto leftAligned = [&]() { return static_cast<int32_t>(std::lround(left + x)); };
        const auto rightAligned = [&]() { return static_cast<int32_t>(std::lround(screenWidth - left - (LayoutWidth - x))); };
        const auto centred = [&]() { return static_cast<int32_t>(std::lround((screenWidth - LayoutWidth) * 0.5f + x)); };
        const auto middle = [&]() { return y + (canvas.height - LayoutHeight) / 2; };
        const auto bottom = [&]() { return canvas.height - (LayoutHeight - y); };
        switch (kind)
        {
            case HEALTH_CLUSTER_BACKGROUND_COORDS__SET_ME_TO_MOVE_HEALTHSLAUGHTER_HUD:
            case HUMAN_SHIELD:
            case HUD_PERSONA_BACKGROUND:
            case HUD_PERSONA_HEAD:
            case SUBTITLE_YPOS_X_IS_USED_TO_LIMIT_WIDTH_MESSAGE_WIDTH__SCREEN_WIDTH__2X:
                return { leftAligned(), bottom() };
            case AMMO_PICKUP_MESSAGES:
            case MAIN_WEAPON_UPPER_LEFT_CORNER:
                return { rightAligned(), bottom() };
            case COMBO_SCORE_DISPLAY:
            case HUD_COUNTDOWN_TIMER:
            case THE_INTERROGATE_CONTROL_EXPLAINATION:
                return { rightAligned(), y };
            case FRONT_DAMAGE_INDICATOR_CENTER:
                return { centred(), y };
            case LEFT_DAMAGE_INDICATOR_CENTER:
            case POSITION_OF_OBJECTIVES_POPUP_FRAME:
                return { leftAligned(), middle() };
            case RIGHT_DAMAGE_INDICATOR_CENTER:
                return { rightAligned(), middle() };
            // The prompts are above the panels of the lower corners when these come closer together than in the layout
            case USE_MESSAGE:
                return { centred(), bottom() - (width < LayoutWidth - 1 ? 25 : 0) };
            case BACK_DAMAGE_INDICATOR_CENTER:
            case GENERIC_MESSAGE_BACKGROUND_BITMAP_COORDINATES:
                return { centred(), bottom() };
            case THE_INTERROGATE_INTERACTIVE_HUD_ELEMENT:
                return { centred(), middle() };
            case GENERIC_MESSAGE_TEXT_LOCATION:
            case PUNISHMENT_MODE_COUNTER:
                return { leftAligned(), y };
            case GENERIC_MESSAGE_TEXT_WIDTH_IN_PIXELS_LINE_1:
            case TUTORIAL_MESSAGE_WIDTH_Y_IS_IGNORED:
                return { std::min(x, static_cast<int32_t>(x * width / LayoutWidth)), y };
            default:
                return { x, y };
        }
    }

    void Build(Canvas& canvas, float setting, float aspect)
    {
        const float scale = std::min(Screen.fWidth / LayoutWidth, Screen.fHeight / LayoutHeight) * setting;
        canvas.scaled = std::abs(scale - 1.0f) >= 0.001f;
        if (!canvas.scaled)
        {
            canvas.width = Screen.Width;
            canvas.height = Screen.Height;
        }
        else
        {
            // An even size keeps the middle of the canvas on the middle of the screen
            canvas.width = std::max(1, static_cast<int>(std::lround(Screen.fWidth / scale * 0.5f))) * 2;
            canvas.height = std::max(1, static_cast<int>(std::lround(Screen.fHeight / scale * 0.5f))) * 2;
        }
        canvas.scaleX = Screen.fWidth / canvas.width;
        canvas.scaleY = Screen.fHeight / canvas.height;
        for (size_t i = 0; i < Rows; ++i)
            canvas.table[i] = i == LOADING_PROGRESS_BAR_NOTE_NOT_A_HUD_ITEM ? Layout[i] : Fit(i, Layout[i].x, Layout[i].y, canvas, aspect);
        canvas.left = static_cast<float>(canvas.table[SUBTITLE_YPOS_X_IS_USED_TO_LIMIT_WIDTH_MESSAGE_WIDTH__SCREEN_WIDTH__2X].x
            - Layout[SUBTITLE_YPOS_X_IS_USED_TO_LIMIT_WIDTH_MESSAGE_WIDTH__SCREEN_WIDTH__2X].x);
    }

    void Show(const Table& table)
    {
        if (ShownTable == &table)
            return;
        *GameTable = table;
        ShownTable = &table;
    }

    // How far spoken lines and notes slide in from the left of the screen
    float SlideFromLeft(const Canvas& canvas)
    {
        return static_cast<float>(canvas.table[GENERIC_MESSAGE_TEXT_WIDTH_IN_PIXELS_LINE_1].x + canvas.table[GENERIC_MESSAGE_TEXT_LOCATION].x);
    }

    void Rebuild()
    {
        const float aspect = RequestedHudAspect.load(std::memory_order_relaxed);
        Build(Hud, RequestedHudScale.load(std::memory_order_relaxed), aspect);
        Build(Subtitles, RequestedSubtitleScale.load(std::memory_order_relaxed), aspect);
        ShownTable = nullptr;
        Show(Hud.table);
        // How far messages slide in from outside the screen
        *MessageSlides[0] = SlideFromLeft(Hud);
        *MessageSlides[1] = static_cast<float>(Hud.height - Hud.table[USE_MESSAGE].y);
        *MessageSlides[2] = static_cast<float>(Hud.width - Hud.table[THE_INTERROGATE_CONTROL_EXPLAINATION].x);
    }

    void Apply(const Canvas& canvas)
    {
        const bool changed = dword_913250 != canvas.width || dword_913254 != canvas.height;
        Current = { canvas.scaled, canvas.scaleX, canvas.scaleY };
        Show(canvas.table);
        if (!changed)
            return;
        dword_913250 = canvas.width;
        dword_913254 = canvas.height;
        PunMenuLayout::Viewport(0, 0, canvas.width, canvas.height);
    }

    // The game draws on a canvas until the end of the scope
    class Scope
    {
    public:
        Scope()
        {
            if (HudLayoutPending.exchange(false, std::memory_order_acquire))
                Rebuild();
            transform = Current;
            table = ShownTable;
            width = dword_913250;
            height = dword_913254;
            PunMenuLayout::GetViewport(&viewport[0], &viewport[1], &viewport[2], &viewport[3]);
        }
        explicit Scope(const Canvas& canvas) : Scope()
        {
            Apply(canvas);
        }
        ~Scope()
        {
            Current = transform;
            Show(*table);
            if (dword_913250 == width && dword_913254 == height)
                return;
            dword_913250 = width;
            dword_913254 = height;
            PunMenuLayout::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        Transform transform;
        const Table* table{};
        int width{}, height{};
        std::array<int, 4> viewport{};
    };

    // The half pixel puts texels on pixel centres, as the game does for its own bitmaps
    float ToScreenX(float x) { return x * Current.scaleX + Current.offsetX - 0.5f; }
    float ToScreenY(float y) { return y * Current.scaleY + Current.offsetY - 0.5f; }

    int DrawBitmap(int texture, int x, int y, int width, int height, int sourceX, int sourceY, int sourceWidth, int sourceHeight, bool flipX, bool flipY, int mode, int state)
    {
        int textureWidth{}, textureHeight{};
        TextureSize(texture, &textureWidth, &textureHeight);
        sourceWidth = std::min(sourceWidth, textureWidth - sourceX);
        sourceHeight = std::min(sourceHeight, textureHeight - sourceY);
        if (width < 1 || height < 1 || sourceWidth < 1 || sourceHeight < 1)
            return 1;

        // Binding the texture updates the scale of its coordinates
        SetState(mode, state, texture, -1, -1, -1);
        const float unitU = TextureScaleU / textureWidth;
        const float unitV = TextureScaleV / textureHeight;
        // Filtering must not reach the neighbours of a glyph or a tile
        const float insetU = width * Current.scaleX != sourceWidth ? 0.5f * unitU : 0.0f;
        const float insetV = height * Current.scaleY != sourceHeight ? 0.5f * unitV : 0.0f;
        float u0 = sourceX * unitU + insetU, u1 = (sourceX + sourceWidth) * unitU - insetU;
        float v0 = sourceY * unitV + insetV, v1 = (sourceY + sourceHeight) * unitV - insetV;
        if (flipX)
            std::swap(u0, u1);
        if (flipY)
            std::swap(v0, v1);

        int originX{}, originY{}, viewportWidth{}, viewportHeight{};
        PunMenuLayout::GetViewport(&originX, &originY, &viewportWidth, &viewportHeight);
        const float left = static_cast<float>(originX + x), top = static_cast<float>(originY + y);
        float x0, y0, x1, y1;
        if (Current.anchored)
        {
            const float anchorX = Current.anchorKnown ? Current.anchorX : left + width * 0.5f;
            const float anchorY = Current.anchorKnown ? Current.anchorY : top + height * 0.5f;
            x0 = anchorX + (left - anchorX) * Current.scaleX - 0.5f;
            y0 = anchorY + (top - anchorY) * Current.scaleY - 0.5f;
            x1 = x0 + width * Current.scaleX;
            y1 = y0 + height * Current.scaleY;
        }
        else
        {
            x0 = ToScreenX(left);
            y0 = ToScreenY(top);
            x1 = ToScreenX(left + width);
            y1 = ToScreenY(top + height);
        }
        const float xs[]{ x0, x1, x1, x0 }, ys[]{ y0, y0, y1, y1 };
        const float us[]{ u0, u1, u1, u0 }, vs[]{ v0, v0, v1, v1 };
        return QuadHook.ccall<int>(texture, xs, ys, us, vs, mode, state);
    }

    // The rifle scope and the glow of Slaughter Mode are one quarter of a 4:3 picture, mirrored to the other quarters of the
    // screen. Keep the proportions of the picture and continue its outer columns to the sides of a wider screen.
    int DrawQuarter(int texture, int x, int y, int width, int height, int pictureWidth, int sourceX, int sourceY, int sourceWidth, int sourceHeight, bool right, bool flipY, int mode, int state)
    {
        const int side = width - pictureWidth;
        if (side > 0)
            DrawBitmap(texture, right ? x + pictureWidth : x, y, side, height, sourceX, sourceY, 1, sourceHeight, right, flipY, mode, state);
        return DrawBitmap(texture, right ? x : x + side, y, pictureWidth, height, sourceX, sourceY, sourceWidth, sourceHeight, right, flipY, mode, state);
    }

    int __cdecl DrawRegion(int texture, int x, int y, int width, int height, int sourceX, int sourceY, int sourceWidth, int sourceHeight, int flipX, int flipY, int mode, int state)
    {
        if (texture != -1 && (texture == SightTop || texture == SightBottom || texture == SlaughterBackground))
        {
            const float share = static_cast<float>(dword_913254 * LayoutWidth) / (dword_913250 * LayoutHeight);
            const int pictureWidth = static_cast<int>(std::lround(width * share));
            if (pictureWidth != width)
                return DrawQuarter(texture, x, y, width, height, pictureWidth, sourceX, sourceY, sourceWidth, sourceHeight, (flipX & 0xFF) != 0, (flipY & 0xFF) != 0, mode, state);
        }
        if (!Current.active || texture == -1)
            return RegionHook.ccall<int>(texture, x, y, width, height, sourceX, sourceY, sourceWidth, sourceHeight, flipX, flipY, mode, state);
        return DrawBitmap(texture, x, y, width, height, sourceX, sourceY, sourceWidth, sourceHeight, (flipX & 0xFF) != 0, (flipY & 0xFF) != 0, mode, state);
    }

    int __cdecl DrawNativeSize(int texture, int x, int y, int mode, int state)
    {
        if (!Current.active || texture == -1)
            return BitmapHook.ccall<int>(texture, x, y, mode, state);
        int width{}, height{};
        TextureSize(texture, &width, &height);
        return DrawBitmap(texture, x, y, width, height, 0, 0, width, height, false, false, mode, state);
    }

    int __cdecl DrawQuad(int texture, const float* xs, const float* ys, const float* us, const float* vs, int mode, int state)
    {
        if (!Current.active || texture == -1)
            return QuadHook.ccall<int>(texture, xs, ys, us, vs, mode, state);
        float screenX[4], screenY[4];
        for (size_t i = 0; i < 4; ++i)
        {
            screenX[i] = ToScreenX(xs[i]);
            screenY[i] = ToScreenY(ys[i]);
        }
        return QuadHook.ccall<int>(texture, screenX, screenY, us, vs, mode, state);
    }

    int DrawPolygon(const std::array<std::pair<float, float>, 4>& points, int mode, int state)
    {
        int originX{}, originY{}, width{}, height{};
        PunMenuLayout::GetViewport(&originX, &originY, &width, &height);
        std::array<Vertex, 4> vertices{};
        for (size_t i = 0; i < vertices.size(); ++i)
        {
            vertices[i].x = ToScreenX(originX + points[i].first);
            vertices[i].y = ToScreenY(originY + points[i].second);
            vertices[i].z = 1.0f;
        }
        return DrawVertices(-1, 4, vertices.data(), mode, state, 0);
    }

    // A fill starts on the edge of its first pixel, where Direct3D 9 puts the pixel's centre: with multisampling the
    // samples of that pixel before the centre stay uncovered, and the first row and column come out darker under the
    // game's grey over the picture and its fades. Fills from the edge of the screen start a pixel further out.
    int GameFill(int x, int y, int width, int height, int mode, int state)
    {
        const int left = FillClipLeft;
        const int top = FillClipTop;
        const bool fromLeft = x == 0 && left == 0 && width > 0;
        const bool fromTop = y == 0 && top == 0 && height > 0;
        if (!fromLeft && !fromTop)
            return FillHook.ccall<int>(x, y, width, height, mode, state);
        if (fromLeft)
        {
            FillClipLeft = -1;
            x = -1;
            ++width;
        }
        if (fromTop)
        {
            FillClipTop = -1;
            y = -1;
            ++height;
        }
        const int result = FillHook.ccall<int>(x, y, width, height, mode, state);
        FillClipLeft = left;
        FillClipTop = top;
        return result;
    }

    // Pixels of the screen outside the menus' canvas, which clips everything drawn on it
    int FillScreen(int left, int top, int right, int bottom, int mode, int state)
    {
        const auto transform = Current;
        const int width = dword_913250, height = dword_913254;
        int viewport[4]{};
        PunMenuLayout::GetViewport(&viewport[0], &viewport[1], &viewport[2], &viewport[3]);
        Current = {};
        dword_913250 = Screen.Width;
        dword_913254 = Screen.Height;
        PunMenuLayout::Viewport(0, 0, Screen.Width, Screen.Height);
        const int result = GameFill(left, top, right - left, bottom - top, mode, state);
        dword_913250 = width;
        dword_913254 = height;
        Current = transform;
        PunMenuLayout::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        return result;
    }

    int __cdecl DrawFill(int x, int y, int width, int height, int mode, int state)
    {
        if (!Current.active)
            return GameFill(x, y, width, height, mode, state);
        // A negative size extends to the left or to the top and includes the first pixel
        const auto [left, right] = std::minmax({ x, width > 0 ? x + width - 1 : x + width + 1 });
        const auto [top, bottom] = std::minmax({ y, height > 0 ? y + height - 1 : y + height + 1 });
        // The shading and the bars of the paused game's menus cover the screen, not only the menus' canvas
        if (Current.menu)
        {
            int originX{}, originY{}, viewportWidth{}, viewportHeight{};
            PunMenuLayout::GetViewport(&originX, &originY, &viewportWidth, &viewportHeight);
            const bool wide = originX + left <= 0 && originX + right + 1 >= PunMenuLayout::CanvasWidth;
            const bool tall = originY + top <= 0 && originY + bottom + 1 >= PunMenuLayout::CanvasHeight;
            const auto screenX = [](int x) { return static_cast<int>(std::lround(x * Current.scaleX + Current.offsetX)); };
            const auto screenY = [](int y) { return static_cast<int>(std::lround(y * Current.scaleY + Current.offsetY)); };
            if (wide || tall)
                return FillScreen(wide ? 0 : screenX(originX + left), tall ? 0 : screenY(originY + top),
                    wide ? Screen.Width : screenX(originX + right + 1), tall ? Screen.Height : screenY(originY + bottom + 1), mode, state);
        }
        const float x0 = static_cast<float>(left), x1 = right + 1.0f;
        const float y0 = static_cast<float>(top), y1 = bottom + 1.0f;
        return DrawPolygon({ { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } } }, mode, state);
    }

    // Direct3D lines are always one pixel wide, so a scaled one is drawn as a narrow rectangle
    int __cdecl DrawLine(float x0, float y0, float x1, float y1, int mode, int state)
    {
        if (!Current.active)
            return LineHook.ccall<int>(x0, y0, x1, y1, mode, state);
        const float length = std::hypot(x1 - x0, y1 - y0);
        if (length <= 0.0f)
            return 1;
        const float dx = (x1 - x0) / length * 0.5f, dy = (y1 - y0) / length * 0.5f;
        x0 += 0.5f - dx;
        y0 += 0.5f - dy;
        x1 += 0.5f + dx;
        y1 += 0.5f + dy;
        return DrawPolygon({ { { x0 + dy, y0 - dx }, { x1 + dy, y1 - dx }, { x1 - dy, y1 + dx }, { x0 - dy, y0 + dx } } }, mode, state);
    }

    // World positions arrive in pixels of the screen, less the origin of the game's viewport
    bool __cdecl Project(const float* position, float* x, float* y, float* depth, int clampToScreen)
    {
        const bool visible = ProjectHook.ccall<bool>(position, x, y, depth, clampToScreen);
        if (!visible || !Current.active || Current.anchored)
            return visible;
        int originX{}, originY{}, width{}, height{};
        PunMenuLayout::GetViewport(&originX, &originY, &width, &height);
        *x = (*x + originX - Current.offsetX) / Current.scaleX - originX;
        *y = (*y + originY - Current.offsetY) / Current.scaleY - originY;
        return visible;
    }

    bool DialogActive = false;

    int __cdecl MousePosition(int* x, int* y, int* wheel)
    {
        const int result = MouseHook.ccall<int>(x, y, wheel);
        if (Current.active)
        {
            *x = static_cast<int>(std::floor((*x - Current.offsetX) / Current.scaleX));
            *y = static_cast<int>(std::floor((*y - Current.offsetY) / Current.scaleY));
        }
        else if (!DialogActive)
        {
            // Apart from the question window, only the menus read the pointer, and they place their parts on their own canvas
            PunMenuLayout::ToCanvas(x, y);
        }
        return result;
    }

    // The loading screens' progress bar stays where the layout puts it, on the 640x480 canvas of the loading screens
    int __cdecl SelectLayout(int width)
    {
        const int result = SelectLayoutHook.ccall<int>(LayoutWidth);
        Layout = *GameTable;
        Rebuild();
        return result;
    }

    int __fastcall InitMessageSlides(void* self, void*)
    {
        const int result = MessageSlidesHook.fastcall<int>(self, nullptr);
        Rebuild();
        return result;
    }

    int __cdecl DrawHud(int player)
    {
        Scope scope(Hud);
        return HudHook.ccall<int>(player);
    }

    int __cdecl DrawMessages(int player)
    {
        Scope scope(Hud);
        return MessagesHook.ccall<int>(player);
    }

    int __cdecl DrawMessage(int player, uintptr_t message, int x, int y, int alpha)
    {
        constexpr uint32_t interrogation = 0x10, pickup = 0x80, speech = 0x200;
        const auto flags = *reinterpret_cast<uint32_t*>(message + 228);
        if ((flags & (interrogation | pickup | speech)) != speech)
            return MessageHook.ccall<int>(player, message, x, y, alpha);
        if (InCutscene())
        {
            y = Subtitles.table[SUBTITLE_YPOS_X_IS_USED_TO_LIMIT_WIDTH_MESSAGE_WIDTH__SCREEN_WIDTH__2X].y;
        }
        else
        {
            const float slide = (x - Hud.table[GENERIC_MESSAGE_TEXT_LOCATION].x) / SlideFromLeft(Hud);
            x = Subtitles.table[GENERIC_MESSAGE_TEXT_LOCATION].x + static_cast<int>(slide * SlideFromLeft(Subtitles));
            y = Subtitles.table[GENERIC_MESSAGE_TEXT_LOCATION].y;
        }
        Scope scope(Subtitles);
        return MessageHook.ccall<int>(player, message, x, y, alpha);
    }

    // This bar is sized as a share of the screen's width and height. Give it a centred 4:3 canvas, so it keeps its shape.
    int __cdecl DrawSecondaryHealthBar()
    {
        Scope scope(Hud);
        if (Hud.width != LayoutWidth || Hud.height != LayoutHeight)
        {
            Current.active = true;
            Current.offsetX = (Hud.width - LayoutWidth) * 0.5f * Hud.scaleX;
            dword_913250 = LayoutWidth;
            dword_913254 = LayoutHeight;
        }
        return HealthBarHook.ccall<int>();
    }

    int __fastcall DrawScope(void* weapon, void*)
    {
        Scope scope(Hud);
        return ScopeHook.fastcall<int>(weapon, nullptr);
    }

    // The reticle and the menus' pointer grow around their point of the screen. At 1.00 they have their share of a
    // 640x480 screen, independent of the HUD.
    Transform Crosshair(float scale)
    {
        scale *= RequestedCrosshairScale.load(std::memory_order_relaxed);
        Transform transform{ std::abs(scale - 1.0f) >= 0.001f, scale, scale };
        transform.anchored = true;
        return transform;
    }

    float ScreenScale()
    {
        return std::min(Screen.fWidth / LayoutWidth, Screen.fHeight / LayoutHeight);
    }

    // The player keeps the position of the lock-on markers in pixels of the screen, so only the size of the reticle changes
    int __cdecl DrawReticle(int player)
    {
        Scope scope;
        Current = Crosshair(ScreenScale());
        return ReticleHook.ccall<int>(player);
    }

    int __cdecl DrawMountedReticle(int texture, int x, int y, int mode, int state)
    {
        Scope scope;
        Current = Crosshair(ScreenScale());
        return DrawNativeSize(texture, x, y, mode, state);
    }

    int __cdecl DrawPointer(int texture)
    {
        Scope scope;
        Current = Crosshair(PunMenuLayout::Scale);
        return PointerHook.ccall<int>(texture);
    }

    // The same window shows the menus' questions and the tutorial messages of the game
    bool TutorialShown()
    {
        constexpr int tutorial = 10;
        return DialogType == tutorial;
    }

    int RunDialog(int(__cdecl* function)())
    {
        DialogActive = true;
        int result{};
        if (TutorialShown())
        {
            Scope scope(Hud);
            result = function();
        }
        else
        {
            // The questions of the menus belong on their canvas
            PunMenuLayout::Scope scope;
            result = function();
        }
        DialogActive = false;
        return result;
    }

    int __cdecl UpdateDialog()
    {
        return RunDialog(DialogInput.fun);
    }

    int __cdecl DrawDialog()
    {
        return RunDialog(DialogDraw.fun);
    }

    void Init()
    {
        auto selector = hook::pattern("8B 44 24 04 3D 20 03 00 00 56 57 7F ? 74 ? 3D 00 02 00 00 74 ? 3D 80 02 00 00 75 ? BE ? ? ? ? BF ? ? ? ? B9 4A 00 00 00 F3 A5");
        GameTable = *selector.get_first<Table*>(35);
        SelectLayoutHook = safetyhook::create_inline(selector.get_first(), SelectLayout);

        auto slides = hook::pattern("51 E8 ? ? ? ? A1 ? ? ? ? 8B 0D ? ? ? ? 03 C8 89 0C 24 DB 04 24 D9 1D");
        MessageSlides[0] = *slides.get_first<float*>(27);
        MessageSlides[1] = *slides.get_first<float*>(50);
        MessageSlides[2] = *slides.get_first<float*>(73);
        MessageSlidesHook = safetyhook::create_inline(slides.get_first(), InitMessageSlides);

        // Drawing
        TextureSize = reinterpret_cast<decltype(TextureSize)>(hook::pattern("8B 44 24 04 85 C0 7C 25 3B 05 ? ? ? ? 7D 1D 8B 54 24 08 6B C0 2C").get_first());
        auto state = hook::pattern("8B 44 24 0C 53 56 57 68 ? ? ? ? 68 ? ? ? ? 6A 00 50 E8");
        SetState = reinterpret_cast<decltype(SetState)>(state.get_first());
        TextureScaleV.SetAddress(*state.get_first<float*>(8));
        TextureScaleU.SetAddress(*state.get_first<float*>(13));
        DrawVertices = reinterpret_cast<decltype(DrawVertices)>(injector::GetBranchDestination(hook::pattern("D9 9C 24 90 00 00 00 E8 ? ? ? ? 83 C4 18 5F 5E 5D 5B").get_first(7)).as_int());
        RegionHook = safetyhook::create_inline(hook::pattern("8B 44 24 04 83 F8 FF 74 47 8B 4C 24 34 8B 54 24 30 6A 00").get_first(), DrawRegion);
        BitmapHook = safetyhook::create_inline(hook::pattern("83 EC 08 56 8B 74 24 10 8D 44 24 08 50 8D 4C 24 08 51 56 E8 ? ? ? ? 8B 44 24 10 83 C4 0C 85 C0 74 34").get_first(), DrawNativeSize);
        QuadHook = safetyhook::create_inline(hook::pattern("8B 44 24 04 83 F8 FF 74 29 8B 4C 24 1C 8B 54 24 18 6A 00").get_first(), DrawQuad);
        LineHook = safetyhook::create_inline(hook::pattern("83 EC 40 DB 05 ? ? ? ? 8B 44 24 58 D9 44 24 44").get_first(), DrawLine);
        auto fillClip = hook::pattern("3B 2D ? ? ? ? 0F 8F ? ? ? ? 8B 0D ? ? ? ? 3B F9 0F 8C ? ? ? ? 8B 15 ? ? ? ? 3B DA 0F 8F ? ? ? ? A1");
        FillClipLeft.SetAddress(*fillClip.get_first<int*>(14));
        FillClipTop.SetAddress(*fillClip.get_first<int*>(41));
        FillHook = safetyhook::create_inline(hook::pattern("8B 4C 24 0C 8B 44 24 04 8B 54 24 08 81 EC 84 00 00 00 85 C9 53 55 56 57").get_first(), DrawFill);
        ProjectHook = safetyhook::create_inline(hook::pattern("81 EC 6C 01 00 00 A1 ? ? ? ? 8B 08 56 57 8D 54 24 74 52 6A 02").get_first(), Project);
        MouseHook = safetyhook::create_inline(hook::pattern("A0 ? ? ? ? 84 C0 75 26 8B 44 24 08 8B 4C 24 04 C7 00 00 00 00 00").get_first(), MousePosition);

        // Before the rectangle goes to Direct3D; the game keeps its own copy in canvas units
        static auto SetViewport = safetyhook::create_mid(hook::pattern("8D 14 24 52 50 FF 91 A0 00 00 00 E8").get_first(), [](SafetyHookContext& regs)
        {
            if (!Current.active || Current.anchored)
                return;
            auto* rectangle = reinterpret_cast<int*>(regs.esp);
            int right = Screen.Width, bottom = Screen.Height;
            const bool whole = rectangle[0] == 0 && rectangle[1] == 0 && rectangle[2] == dword_913250 && rectangle[3] == dword_913254;
            if (!whole || Current.offsetX != 0.0f || Current.offsetY != 0.0f)
            {
                right = std::min(right, static_cast<int>(std::lround((rectangle[0] + rectangle[2]) * Current.scaleX + Current.offsetX)));
                bottom = std::min(bottom, static_cast<int>(std::lround((rectangle[1] + rectangle[3]) * Current.scaleY + Current.offsetY)));
                rectangle[0] = std::clamp(static_cast<int>(std::lround(rectangle[0] * Current.scaleX + Current.offsetX)), 0, right - 1);
                rectangle[1] = std::clamp(static_cast<int>(std::lround(rectangle[1] * Current.scaleY + Current.offsetY)), 0, bottom - 1);
            }
            rectangle[2] = right - rectangle[0];
            rectangle[3] = bottom - rectangle[1];
        });

        // Parts of the HUD
        InCutscene = reinterpret_cast<decltype(InCutscene)>(hook::pattern("A1 ? ? ? ? 85 C0 74 0C A0 ? ? ? ? 84 C0 75 03 B0 01 C3 32 C0 C3").get_first());
        HudHook = safetyhook::create_inline(hook::pattern("83 EC 08 A1 ? ? ? ? 57 8B 7C 24 10 57 89 44 24 0C E8 ? ? ? ? 83 C4 04 84 C0 0F 85 19 04 00 00").get_first(), DrawHud);
        MessagesHook = safetyhook::create_inline(hook::pattern("81 EC 8C 00 00 00 53 8B 9C 24 94 00 00 00 8B 83 20 0F 00 00").get_first(), DrawMessages);
        MessageHook = safetyhook::create_inline(hook::pattern("81 EC A4 00 00 00 55 8B AC 24 B0 00 00 00 8B 85 F8 00 00 00").get_first(), DrawMessage);
        HealthBarHook = safetyhook::create_inline(hook::pattern("A0 ? ? ? ? 83 EC 64 84 C0 0F 84").get_first(), DrawSecondaryHealthBar);
        ScopeHook = safetyhook::create_inline(hook::pattern("83 EC 14 53 8B D9 F6 43 0C 40 0F 84").get_first(), DrawScope);

        // Pictures of the whole screen
        SightTop.SetAddress(*hook::pattern("8B 0D ? ? ? ? 6A 00 6A 00 52 50 6A 00 6A 00 57 56 6A 00 6A 00 51 E8").get_first<int*>(2));
        SightBottom.SetAddress(*hook::pattern("8B 15 ? ? ? ? 6A 00 6A 00 50 51 6A 00 6A 00 57 56 57 6A 00 52 E8").get_first<int*>(2));
        SlaughterBackground.SetAddress(*hook::pattern("A1 ? ? ? ? 8D 4C 24 04 51 8D 54 24 0C 52 50 E8 ? ? ? ? 83 C4 0C E8").get_first<int*>(1));

        // The end of the messages draws the lines of a conversation; the canvas of the messages is restored by their scope
        static auto ConversationLines = safetyhook::create_mid(hook::pattern("A1 ? ? ? ? 6A 40 50 E8 ? ? ? ? 83 C4 08 85 C0 74 18 8B 0D").get_first(), [](SafetyHookContext&)
        {
            Apply(Subtitles);
        });

        // The interrogation meter has fixed positions of the 640x480 layout, at the left and in the middle of its height
        static auto InterrogationMeter = safetyhook::create_mid(hook::pattern("83 EC 28 A1 ? ? ? ? 89 44 24 24 8B 44 24 2C 8B 88 64 02 00 00").get_first(), [](SafetyHookContext&)
        {
            Current.offsetX = Hud.left * Hud.scaleX;
            Current.offsetY = (Hud.height - LayoutHeight) / 2 * Hud.scaleY;
            Current.active |= Current.offsetX != 0.0f || Current.offsetY != 0.0f;
        });
        static auto InterrogationPad = safetyhook::create_mid(hook::pattern("D9 05 ? ? ? ? 83 EC 40 D9 05 ? ? ? ? DA E9 DF E0 F6 C4 44 7A").get_first(), [](SafetyHookContext&)
        {
            Current.offsetX = Current.offsetY = 0.0f;
            Current.active = Hud.scaled;
        });

        // Reticle
        auto reticle = hook::pattern("81 EC 88 00 00 00 55 57 8B BC 24 94 00 00 00 8B 47 2C 50 E8");
        ReticleHook = safetyhook::create_inline(reticle.get_first(), DrawReticle);
        static auto ReticleCentre = safetyhook::create_mid(hook::pattern("57 89 6C 24 3C E8 ? ? ? ? 83 C4 04 84 C0 74 72 68 80 00 00 00").get_first(), [](SafetyHookContext& regs)
        {
            Current.anchorKnown = true;
            Current.anchorX = static_cast<float>(static_cast<int>(regs.ebx));
            Current.anchorY = static_cast<float>(static_cast<int>(regs.ebp));
        });
        auto mounted = hook::pattern("52 51 50 57 56 E8 ? ? ? ? 83 C4 24 5F 5E 83 C4 0C C3");
        MountedReticle.fun = injector::MakeCALL(mounted.get_first(5), DrawMountedReticle, true).get();

        // The markers move at most 600 pixels a second and grow when they move more than 5 pixels, on a screen of 480 lines
        const float lines = Screen.fHeight / LayoutHeight;
        LockOnSpeed *= lines;
        for (const char* step : { "D9 05 ? ? ? ? 2B C6 D8 0D ? ? ? ? 89 44 24 10", "D9 05 ? ? ? ? 2B C3 D8 0D ? ? ? ? 89 44 24 10" })
        {
            hook::pattern(step).for_each_result([](hook::pattern_match match)
            {
                injector::WriteMemory<const float*>(match.get<void>(10), &LockOnSpeed, true);
            });
        }
        for (const char* growth : { "83 F8 05 8D B7 64 05 00 00", "83 F8 05 8D 9F 54 05 00 00" })
            injector::WriteMemory<uint8_t>(hook::pattern(growth).get_first(2), static_cast<uint8_t>(std::clamp(std::lround(5 * lines), 1L, 127L)), true);

        PointerHook = safetyhook::create_inline(hook::pattern("A0 ? ? ? ? 83 EC 08 84 C0 53 56 57 75 06 33 FF 33 F6 EB 0C").get_first(), DrawPointer);

        // Tutorial messages
        DialogType.SetAddress(*hook::pattern("83 3D ? ? ? ? 0B 75").get_first<int*>(2));
        auto dialog = hook::pattern("A0 ? ? ? ? 84 C0 74 05 E8 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 83 F8 FF 74 07 50 E8");
        DialogInput.fun = injector::MakeCALL(dialog.get_first(9), UpdateDialog, true).get();
        DialogDraw.fun = injector::MakeCALL(dialog.get_first(14), DrawDialog, true).get();
    }
}

export
{
int32_t retX()
{
    DBGONLY(KEYPRESS(VK_F1) { spd::log()->info("retX addr: 0x{0:08x}", retXmap[((uintptr_t)_ReturnAddress() - 5)]); });

    return Screen.PresetWidth;
};

int32_t retY()
{
    DBGONLY(KEYPRESS(VK_F1) { spd::log()->info("retY addr: 0x{0:08x}", retYmap[((uintptr_t)_ReturnAddress() - 5)]); });

    return Screen.PresetHeight;
};



void InitHud()
{
    hook::pattern pattern;
    //Resolution
    pattern = hook::pattern("89 1D ? ? ? ? A3 ? ? ? ? 88 0D");
    dword_913250.SetAddress(*pattern.get_first<int32_t*>(2));
    dword_913254.SetAddress(*pattern.get_first<int32_t*>(7));
    struct SetResHook
    {
        void operator()(injector::reg_pack& regs)
        {
            dword_913250 = Screen.Width;
            dword_913254 = Screen.Height;
        }
    }; injector::MakeInline<SetResHook>(pattern.get_first(0), pattern.get_first(11));

    pattern = hook::pattern("C7 04 24 80 02 00 00"); //0x4DD6CB
    injector::MakeNOP(pattern.get_first(-2), 2, true);
    injector::WriteMemory<int32_t>(pattern.get_first<int32_t>(3), Screen.Width, true);

    pattern = hook::pattern("C7 44 24 04 E0 01 00 00"); //0x4DD6ED
    injector::MakeNOP(pattern.get_first(-2), 2, true);
    injector::WriteMemory<int32_t>(pattern.get_first<int32_t>(4), Screen.Height, true);

    // The HUD keeps the layout of its preset; the menus use the 640x480 layout of gui.tbl on their canvas.
    auto hudPreset = hook::pattern("E8 ? ? ? ? A3 ? ? ? ? E8 ? ? ? ? A3 ? ? ? ? A1 ? ? ? ? 50 E8 ? ? ? ? 6A 01");
    auto menuPreset = hook::pattern("E8 ? ? ? ? 50 E8 ? ? ? ? 50 8D 44 24 38 68 ? ? ? ? 50");
    injector::MakeCALL(hudPreset.get_first(), retX, true);
    injector::MakeCALL(hudPreset.get_first(10), retY, true);
    injector::MakeCALL(menuPreset.get_first(), PunMenuLayout::GetCanvasHeight, true);
    injector::MakeCALL(menuPreset.get_first(6), PunMenuLayout::GetCanvasWidth, true);
}

// Other parts of the fix find their functions by the bytes this replaces, so it comes after them
void InitHudScale()
{
    HudCanvas::Init();
}

}
