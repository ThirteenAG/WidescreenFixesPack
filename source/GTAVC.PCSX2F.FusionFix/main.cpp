#include "ps2/runtime.hpp"
#include "ps2/game_abi.hpp"
#include "Shared/Console/PS2Display.hpp"
#include "Shared/Console/PS2Settings.hpp"
#include "Shared/Console/GtaRw/Projection.hpp"
#include <cstdio>
#include "Shared/Console/Text.hpp"
#include "Cheats.hpp"
#include "Controls.hpp"
namespace { bool Calls(uintptr_t site, uintptr_t target); }
#include "Camera.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif

PCSX2F_EFFECTIVE_ASPECT()
PCSX2F_CFG_SETTINGS()
PCSX2F_STATE_LOAD_GENERATION()

extern "C"
{
    char FrameLimitUnthrottle;
    int CompatibleCRCList[] = { 0x248E6126 };
    int PCSX2Data[PCSX2Data_Size] = { 1 };
    char OSDText[OSDStringNum][OSDStringSize] = { { 1 } };
}

namespace
{
    constexpr unsigned optionCount = 25;
    static_assert(optionCount + vc::bindingCount <= 64);
    console::ps2settings::Value settings[optionCount + vc::bindingCount] = {
        { "MAIN", "SkipIntro", "1" },
        { "MAIN", "ForceAspectRatio", "Auto" },
        { "MAIN", "HudScale", "1.0" },
        { "MAIN", "HudAspectRatioConstraint", "Auto" },
        { "MAIN", "FOVFactor", "1.0" },
        { "MAIN", "CutsceneBorders", "3" },
        { "MAIN", "DisableBlur", "1" },
        { "MAIN", "UnthrottleEmuDuringLoading", "1" },
        { "CONTROLS", "ModernControlScheme", "1" },
        { "CONTROLS", "PCControlScheme", "0" },
        { "MAIN", "FPSLimit", "30" },
        { "MAIN", "GamepadCameraSpeed", "1.0" },
        { "MAIN", "InvertGamepadY", "0" },
        { "CONTROLS", "HoldVehicleCamera", "0" },
        { "MAIN", "MouseSensitivity", "1.0" },
        { "MAIN", "InvertMouseY", "0" },
        { "MAIN", "SubtitlesScale", "1.0" },
        { "MAIN", "GamepadIcons", "0" },
        { "MAIN", "LockRadioStation", "0" },
        { "MAIN", "TextLanguage", "auto" },
        { "MISC", "VCSCamShake", "0" },
        { "MISC", "VCSCamShakeMinSpeed", "117" },
        { "MISC", "VCSCamShakeIntensity", "100" },
        { "MISC", "ReplaceTextShadowWithOutline", "0" },
        { "GRAPHICS", "NearLightSquares", "0" }
    };
    float forcedAspect, menuAspect;
    bool wideBackground, tiledMenu;
    bool inGame;
    int borders, iconFamily;
    float factor, spriteScale = 1.0f;
    constexpr float nativeAspect = 4.0f / 3.0f;
    pcsx2::GameCallback<void(float)> setFov;
    pcsx2::GameCallback<float()> calculateAspect;

    float MenuCanvas(float aspect)
    {
        if (!wideBackground || aspect <= nativeAspect)
            return nativeAspect;
        return menuAspect > 0 && menuAspect < aspect ? menuAspect : aspect;
    }

    float DisplayAspect()
    {
        return forcedAspect > 0.0f ? forcedAspect : console::ps2Aspect(PCSX2Data);
    }

    // The movie player builds its own GS packets for each field. XYZ2 uses
    // 12.4 coordinates about (2048, 2048) on a 640 by 240 field.
    pcsx2::GameCallback<void(uint64_t**, uint32_t)> movieStart, movieEnd;

    template<int Side>
    void MovieVertex(uint64_t** cursor, uint32_t reg)
    {
        const float aspect = DisplayAspect();
        const float sx = aspect > nativeAspect ? nativeAspect / aspect : 1.0f;
        const float sy = aspect < nativeAspect ? aspect / nativeAspect : 1.0f;
        const unsigned x = 0x8000 + Side * int(320 * 16 * sx + 0.5f);
        const unsigned y = 0x8000 + Side * int(120 * 16 * sy + 0.5f);
        *(*cursor)++ = x | (y << 16);
        *(*cursor)++ = reg;
    }

    float CalculateAspect()
    {
        // The letterboxed camera uses 5:4 in the original 4:3 presentation.
        const bool letterbox = *reinterpret_cast<const uint8_t*>(0x5BAF75) != 0;
        const float aspect = DisplayAspect() * (letterbox ? 15.0f / 16.0f : 1.0f);
        *reinterpret_cast<float*>(0x4B9ED8) = aspect;
        return aspect;
    }

    bool Scripted()
    {
        return *reinterpret_cast<const uint8_t*>(0x4BB3BC) ||
            *reinterpret_cast<const int*>(0x5BAFD8) == 1;
    }

    bool Letterbox()
    {
        return *reinterpret_cast<const uint8_t*>(0x5BAF75) != 0;
    }

    bool Menu()
    {
        return *reinterpret_cast<const uint8_t*>(0x5BC0CD) != 0;
    }

    void SetFov(float degrees)
    {
        inGame = true;
        const float aspect = DisplayAspect();
        float fov = aspect == nativeAspect ? degrees :
            console::horizontal_fov(degrees, nativeAspect, aspect);
        if (!Scripted() && !Letterbox() && !Menu())
            fov = console::bounded(fov * factor, 1.0f, fov > 150.0f ? fov : 150.0f, fov);
#ifdef WFP_CONSOLE_DEBUG
        fov = emu_debug::lens(fov);
#endif
        *reinterpret_cast<float*>(0x4B4268) = fov;
        // CalcScreenCoors scales sprite extents by 70 / horizontal FOV.
        // Remove the contribution from widening the view, preserving zoom.
        spriteScale = degrees > 0.0f ? fov / degrees : 1.0f;
    }

    using Rectangle = void(const console::Rect*, const uint32_t*);
    pcsx2::GameFunction<Rectangle> rectangle;
    pcsx2::GameCallback<Rectangle> letterboxRect, fadeRect;
    pcsx2::GameFunction<void()> fade, pads;
    pcsx2::GameCallback<void()> fadeCallback, padCallback;
    pcsx2::GameFunction<void(int)> gameInit;
    pcsx2::GameCallback<void(int)> loadCallback;
    bool raw;

    bool animateBorders, submittedBars;
    float barProgress, sideProgress;
    console::Rect topBar, bottomBar;

    void DrawLetterbox(const console::Rect* rect, const uint32_t* color)
    {
        if (!(borders & 1))
            return;
        if (!animateBorders)
            return rectangle(rect, color);
        // The native constructor stores f13 at +12 and f15 at +4.
        if (rect->bottom == 0)
            topBar = *rect;
        else
            bottomBar = *rect;
        submittedBars = true;
    }

    void DrawFade(const console::Rect*, const uint32_t* color)
    {
        const console::Rect full{ 0, 448, 640, 0 };
        raw = true;
        rectangle(&full, color);
        raw = false;
    }

    void Fade()
    {
        fade();
        const bool splash = *reinterpret_cast<const uint8_t*>(0x4B9EE8) &&
            *reinterpret_cast<const uint8_t*>(0x5BAF7C);
        const bool sides = (borders & 2) && (Scripted() || Letterbox());
        if (animateBorders && !Menu() && !splash)
        {
            // The game timestep uses 50 units per second. Take a quarter
            // second to travel the full distance, including on reversal.
            const float step = console::bounded(*reinterpret_cast<const float*>(0x4BAB64) * 0.08f, 0, 1, 0);
            auto advance = [step](float value, bool opening) {
                value += opening ? step : -step;
                return value < 0 ? 0.0f : value > 1 ? 1.0f : value;
            };
            barProgress = (borders & 1) ? advance(barProgress, submittedBars) : 0;
            sideProgress = (borders & 2) ? advance(sideProgress, sides) : 0;
            if (barProgress > 0)
            {
                const uint32_t black = 0xFF000000;
                auto top = topBar, bottom = bottomBar;
                top.top *= barProgress;
                bottom.bottom = 448 - (448 - bottom.bottom) * barProgress;
                raw = true;
                rectangle(&top, &black);
                rectangle(&bottom, &black);
                raw = false;
            }
        }
        else if (!animateBorders)
        {
            barProgress = 0;
            sideProgress = sides ? 1 : 0;
        }
        submittedBars = false;
        if (Menu() || splash || sideProgress > 0)
        {
            const float aspect = DisplayAspect();
            const float canvas = tiledMenu && Menu() && !splash ? MenuCanvas(aspect) : nativeAspect;
            tiledMenu = false;
            const float edge = console::Transform::contained(canvas, aspect, 640, 448).offsetX *
                (Menu() || splash ? 1.0f : sideProgress);
            if (edge > 0.0f)
            {
                const uint32_t black = 0xFF000000;
                const console::Rect left{ 0, 448, edge, 0 }, right{ 640 - edge, 448, 640, 0 };
                raw = true;
                rectangle(&left, &black);
                rectangle(&right, &black);
                raw = false;
            }
        }
    }

    void BeginLoading(int stage)
    {
        FrameLimitUnthrottle = console::ps2settings::boolean(settings[7], true);
        gameInit(stage);
    }

    void Refresh();
    void UpdateMenuBackground();

    void UpdatePads()
    {
        FrameLimitUnthrottle = 0;
        Refresh();
        pads();
        UpdateMenuBackground();
        bool ready = inGame && !Menu() && !Scripted() && !Letterbox() &&
            !*reinterpret_cast<const uint16_t*>(vc::pad + 0x6E);
#ifdef WFP_CONSOLE_DEBUG
        if (vc::debug::Sample(ready))
            ready = false;
        else
            vc::Controls(ready, Menu());
#else
        vc::Controls(ready, Menu());
#endif
        vc::camera::Sample(ready);
        // The camera consumes the physical stick before keyboard turret
        // commands are mapped onto the same two controller axes.
        if (ready && vc::keyboard)
        {
            auto& controller = *reinterpret_cast<vc::Controller*>(vc::pad);
            if (vc::turretX) controller.rightX = vc::turretX;
            if (vc::turretY) controller.rightY = vc::turretY;
        }
        vc::typed.tick(ready, CheatString, CheatStringV2, vc::Match);
    }

    void Rejected(pcsx2_hook_status status)
    {
        std::snprintf(OSDText[0], OSDStringSize, "Vice City patch failed (%u)", unsigned(status));
    }

    bool Calls(uintptr_t site, uintptr_t target)
    {
        return *reinterpret_cast<const uint32_t*>(site) == (0x0C000000u | (target >> 2));
    }

    struct Vertex
    {
        float x, y;
        float attributes[14];
    };
    static_assert(sizeof(Vertex) == 64);

    using Draw = int(int, Vertex*, int);
    using DrawIndexed = int(int, Vertex*, int, const uint16_t*, int);
    pcsx2::GameFunction<Draw> draw;
    pcsx2::GameFunction<DrawIndexed> drawIndexed;
    pcsx2::GameCallback<Draw> sprites, solids, radar;
    pcsx2::GameCallback<DrawIndexed> fonts;
    float hudScale, hudAspect, subtitleScale;
    bool creditsActive, dialogue, helpMessage, lowerRight, upperRight, centeredHud;

    float hudWidth = 1, hudHeight = 1, radarWidth = 1, radarHeight = 1;

    void ScaleAt(console::Transform& t, float x, float y, float width, float height)
    {
        t.offsetX += x * t.scaleX * (1 - width);
        t.offsetY += y * t.scaleY * (1 - height);
        t.scaleX *= width;
        t.scaleY *= height;
    }

    console::Transform HudLayout(float aspect, float x, float y)
    {
        auto t = console::gta::Hud(640, aspect, hudAspect, hudScale, x, y);
        ScaleAt(t, x, y, hudWidth, hudHeight);
        return t;
    }

    console::Transform Layout(float x, float y, bool map = false)
    {
        const float aspect = DisplayAspect();
        if (lowerRight || upperRight)
            return HudLayout(aspect, 640, lowerRight ? 448 : 0);
        if (centeredHud)
            return HudLayout(aspect, 320, 224);
        if (creditsActive || dialogue || !inGame || Menu() || Scripted() || Letterbox())
            return console::Transform::contained(nativeAspect, aspect, 640.0f, 448.0f);

        // A help line can cross the automatic HUD anchor boundary. Its
        // background, all glyphs and any button pictures share one origin.
        if (helpMessage)
            return HudLayout(aspect, 0, 0);

        if (map || (x < 168.0f && y > 282.0f))
        {
            auto transform = console::gta::Hud(640, aspect, hudAspect, hudScale, 0, 448);
            // The ring spans (36, 328) to (138, 412) on the 640 by 448 canvas.
            const float ratio = (84.0f * 640.0f) / (102.0f * 448.0f * nativeAspect);
            ScaleAt(transform, 36, 412, ratio * radarWidth, radarHeight);
            return transform;
        }
        if (x > 388.0f && y < 150.0f)
            return HudLayout(aspect, 640, 0);
        if (x < 218.0f && y < 150.0f)
            return HudLayout(aspect, 0, 0);
        return HudLayout(aspect, 320, 224);
    }

    void Transform(Vertex* vertices, int count, bool solid, bool map)
    {
        float left = vertices[0].x, right = left, top = vertices[0].y, bottom = top;
        for (int i = 1; i < count; ++i)
        {
            const auto& v = vertices[i];
            if (v.x < left) left = v.x;
            if (v.x > right) right = v.x;
            if (v.y < top) top = v.y;
            if (v.y > bottom) bottom = v.y;
        }
        if (solid && left <= 1.0f && right >= 639.0f)
            return;
        const auto transform = Layout((left + right) * 0.5f, (top + bottom) * 0.5f, map);
        for (int i = 0; i < count; ++i)
        {
            vertices[i].x = transform.x(vertices[i].x);
            vertices[i].y = transform.y(vertices[i].y);
        }
    }

    namespace rim
    {
        bool enabled;
        pcsx2::GameFunction<int(int, uintptr_t)> setState;
        pcsx2::GameCallback<Draw> submit;
        constexpr unsigned segments = 96;
        alignas(16) Vertex strip[2 * (segments + 1)];

        int Ring(const Vertex& sample, float centerY, float inner, float outer, bool pink)
        {
            const auto t = Layout(87, centerY, true);
            const float cx = t.x(87), cy = t.y(centerY);
            const float sx = t.scaleX * (51.0f / 42.0f), sy = t.scaleY;
            Vertex point = sample;
            // CSprite2d::SetVertices stores floating-point RGBA at +20h.
            point.attributes[6] = pink ? 255 : 0;
            point.attributes[7] = pink ? 184 : 0;
            point.attributes[8] = pink ? 249 : 0;
            float x = 1, y = 0;
            for (unsigned i = 0; i < segments; ++i)
            {
                point.x = cx + x * sx * outer;
                point.y = cy + y * sy * outer;
                strip[2*i] = point;
                point.x = cx + x * sx * inner;
                point.y = cy + y * sy * inner;
                strip[2*i+1] = point;
                // Rotate by one 96th of a circle. Close with the first pair.
                const float next = x * 0.997858923f - y * 0.065403129f;
                y = x * 0.065403129f + y * 0.997858923f;
                x = next;
            }
            strip[2*segments] = strip[0];
            strip[2*segments+1] = strip[1];
            return draw(4, strip, 2 * (segments + 1));
        }

        int Submit(int type, Vertex* v, int count)
        {
            // The ring and its drop shadow use the four-colour sprite
            // overload at 2DBCF8 and 2DBC50. Leave the radar mask intact.
            if (enabled && count == 4 && type == 5 && v[0].x == 36 &&
                (v[0].y == 328 || v[0].y == 330) && v[2].x == 138 &&
                v[2].y == v[0].y + 84 && inGame && !Menu() && !raw)
            {
                const auto texture = *reinterpret_cast<const uintptr_t*>(0x698058);
                if (texture)
                {
                    setState(1, 0);
                    const bool face = v[0].y == 328;
                    int result = Ring(v[0], v[0].y + 42, 35, 42, false);
                    if (face)
                        result = Ring(v[0], 370, 36, 41, true);
                    setState(1, *reinterpret_cast<const uintptr_t*>(texture));
                    return result;
                }
            }
            if (!raw && count > 0)
                Transform(v, count, false, false);
            return draw(type, v, count);
        }
    }

    template<bool Solid, bool Map>
    int DrawSprite(int type, Vertex* vertices, int count)
    {
        if (!raw && count > 0)
            Transform(vertices, count, Solid, Map);
        return draw(type, vertices, count);
    }

    int DrawFont(int type, Vertex* vertices, int count, const uint16_t* indices, int indexCount)
    {
        // The bank is reset after submission. Explicit HUD batches and
        // native canvases share one anchor, independent of glyph position.
        if (lowerRight || upperRight || centeredHud || helpMessage || creditsActive ||
            dialogue || !inGame || Menu() || Scripted() || Letterbox())
        {
            const auto layout = Layout(0, 0);
            for (int i = 0; i < count; ++i)
            {
                vertices[i].x = layout.x(vertices[i].x);
                vertices[i].y = layout.y(vertices[i].y);
            }
        }
        else
        {
            for (int i = 0; i + 4 <= count; i += 4)
                Transform(vertices + i, 4, false, false);
        }
        return drawIndexed(type, vertices, count, indices, indexCount);
    }

    pcsx2::GameFunction<void()> renderCredits;
    pcsx2::GameCallback<void()> creditsCallback;

    void DrawCredits()
    {
        // The credits flush their own glyphs at 393DC0. Keep each whole
        // line on the original canvas even as it crosses a HUD boundary.
        const bool previous = creditsActive;
        creditsActive = true;
        renderCredits();
        creditsActive = previous;
    }

    void InstallDrawing()
    {
        constexpr uintptr_t spriteSites[] = { 0x2DF524, 0x2DF59C, 0x2DF618, 0x2DF688, 0x2DF714 };
        constexpr uintptr_t solidSites[] = { 0x2DDEE8, 0x2DDF7C, 0x2DE038, 0x2DF488 };
        constexpr uintptr_t mapSites[] = { 0x296D08, 0x2971E4 };
        constexpr uintptr_t fontSites[] = { 0x2DF764, 0x2DF860 };
        constexpr uintptr_t primitive = 0x3A5D80, indexed = 0x3A5DA8;
        bool valid = true;
        for (auto site : spriteSites)
            valid = valid && Calls(site, primitive);
        for (auto site : solidSites)
            valid = valid && Calls(site, primitive);
        for (auto site : mapSites)
            valid = valid && Calls(site, primitive);
        for (auto site : fontSites)
            valid = valid && Calls(site, indexed);
        if (!valid)
        {
            std::snprintf(OSDText[2], OSDStringSize, "Vice City drawing code differs");
            return;
        }

        if (Calls(0x277B60, 0x38EBC0) && Calls(0x393DC0, 0x2D5310))
        {
            renderCredits.bind(0x38EBC0);
            creditsCallback.bind(DrawCredits);
            injector::MakeCALL(0x277B60, creditsCallback.address());
        }
        else
            std::strcpy(OSDText[2], "Vice City credits code differs");
        draw.bind(primitive);
        drawIndexed.bind(indexed);
        sprites.bind(DrawSprite<false, false>);
        solids.bind(DrawSprite<true, false>);
        radar.bind(DrawSprite<false, true>);
        fonts.bind(DrawFont);
        const bool ring = Calls(0x2DBC50, 0x2DF540) && Calls(0x2DBCF8, 0x2DF540) &&
            Calls(0x2DF588, 0x3A5CD0) && rim::setState.bind(0x3A5CD0) == PCSX2_HOOK_OK &&
            rim::submit.bind(rim::Submit) == PCSX2_HOOK_OK;
        for (auto site : spriteSites)
            injector::MakeCALL(site, ring && site == 0x2DF59C ? rim::submit.address() : sprites.address());
        for (auto site : solidSites)
            injector::MakeCALL(site, solids.address());
        for (auto site : mapSites)
            injector::MakeCALL(site, radar.address());
        for (auto site : fontSites)
            injector::MakeCALL(site, fonts.address());
    }
}

#include "Timing.hpp"
#include "Radio.hpp"
#include "Menu.hpp"

namespace
{
    pcsx2::GameFunction<void(uintptr_t)> renderBlur;
    pcsx2::GameCallback<void(uintptr_t)> renderTint;

    // Each GS draw halves the vertex colour. The first uses double RGB
    // and alpha 30, then two additive draws use the regular colour.
    // In a still scene the old frame contributes b * output, so the
    // required gain is (1 - alpha) / (1 - b). All three draws sample
    // the same source texture when reading the current frame.
    int TintChannel(int channel)
    {
        constexpr float alpha = 15.0f / 128.0f;
        const float b = ((channel & ~1) + alpha * channel) / 128.0f;
        const float gain = (1 - alpha) / (1 - b);
        // A GS modulate truncates each additive contribution separately.
        // Round to the nearest representable pair and allow one extra
        // modulation step for the two truncated products. Keep black exact.
        const float amount = (gain - (1 - alpha)) * 128 / (1 + alpha);
        const int pair = int(amount * 0.5f + 0.5f);
        return channel == 0 ? 0 : pair >= 62 ? 126 : (pair + 1) * 2;
    }

    void RenderTint(uintptr_t camera)
    {
        auto* rgb = reinterpret_cast<int*>(camera + 0x9C);
        const int type = rgb[3];
        if (!type)
            return;
        const int original[] = { rgb[0], rgb[1], rgb[2] };
        // The second quad is shifted by two native pixels for the trail.
        // Match the first quad's XY without changing UVs or special effects.
        auto* full = reinterpret_cast<const float*>(0x6CEB40);
        auto* shifted = reinterpret_cast<float*>(0x6CEC40);
        float xy[8];
        const bool normal = type == 2 && *reinterpret_cast<const uint8_t*>(0x4B8B94);
        if (normal)
        {
            for (int i = 0; i < 4; ++i)
                for (int axis = 0; axis < 2; ++axis)
                {
                    const int index = i * 16 + axis;
                    xy[i * 2 + axis] = shifted[index];
                    shifted[index] = full[index];
                }
            for (int i = 0; i < 3; ++i)
                if (unsigned(rgb[i]) < 100)
                    rgb[i] = TintChannel(rgb[i]);
        }

        // Sky's camera subraster selects the display buffer by frame parity
        // at texture bind. Use the draw buffer just for this pass.
        auto& frame = *reinterpret_cast<volatile unsigned*>(0x4B9A04);
        const auto saved = frame;
        frame = saved ^ 1;
        renderBlur(camera);
        frame = saved;
        if (normal)
            for (int i = 0; i < 4; ++i)
                for (int axis = 0; axis < 2; ++axis)
                    shifted[i * 16 + axis] = xy[i * 2 + axis];
        for (int i = 0; i < 3; ++i)
            rgb[i] = original[i];
    }
}
#include "Scope.hpp"
#include "Subtitles.hpp"
#include "Prompts.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "DebugPanel.hpp"
#endif

extern "C" void init()
{
    if (injector::InitializeCheckedRuntime(Rejected) != PCSX2_HOOK_OK)
        return;

    vc::Bindings<false>(settings + optionCount);
    console::ps2settings::load(settings);
    console::ps2settings::load(editor);
    vc::Bindings<true>(settings + optionCount);
    forcedAspect = console::parse_forced_aspect(settings[1].value);
    constexpr uintptr_t aspectCalls[] = { 0x277884, 0x277928, 0x277AB0, 0x278AFC };
    bool valid = Calls(0x2485DC, 0x1324C0);
    for (auto site : aspectCalls)
        valid = valid && Calls(site, 0x132450);

    if (valid)
    {
        setFov.bind(SetFov);
        calculateAspect.bind(CalculateAspect);
        injector::MakeCALL(0x2485DC, setFov.address());
        for (auto site : aspectCalls)
            injector::MakeCALL(site, calculateAspect.address());
    }
    else
    {
        std::snprintf(OSDText[0], OSDStringSize, "Vice City camera code differs");
    }

    if (settings[0].value[0] == '1')
    {
        if (Calls(0x2799B0, 0x2792C0))
            injector::MakeNOP(0x2799B0);
        else
            std::snprintf(OSDText[1], OSDStringSize, "Vice City intro code differs");
    }
    else if (Calls(0x38AE5C, 0x389D30) && Calls(0x38AEA8, 0x389D30) &&
        *reinterpret_cast<const uint32_t*>(0x38AE60) == 0x34466C00 &&
        *reinterpret_cast<const uint32_t*>(0x38AEAC) == 0x34469400)
    {
        if (movieStart.bind(MovieVertex<-1>) == PCSX2_HOOK_OK &&
            movieEnd.bind(MovieVertex<1>) == PCSX2_HOOK_OK)
        {
            injector::MakeCALL(0x38AE5C, movieStart.address());
            injector::MakeCALL(0x38AEA8, movieEnd.address());
        }
    }
    InstallDrawing();
    if (Calls(0x24AE90, 0x2DDFB0) && Calls(0x24AF00, 0x2DDFB0) &&
        Calls(0x278A2C, 0x2DDFB0) && Calls(0x277B48, 0x278740))
    {
        rectangle.bind(0x2DDFB0);
        InstallScope();
        letterboxRect.bind(DrawLetterbox);
        fadeRect.bind(DrawFade);
        fade.bind(0x278740);
        fadeCallback.bind(Fade);
        injector::MakeCALL(0x24AE90, letterboxRect.address());
        injector::MakeCALL(0x24AF00, letterboxRect.address());
        injector::MakeCALL(0x278A2C, fadeRect.address());
        injector::MakeCALL(0x277B48, fadeCallback.address());
    }
    else
    {
        std::snprintf(OSDText[0], OSDStringSize, "Vice City border code differs");
    }
    if (Calls(0x277A84, 0x246370))
    {
        renderBlur.bind(0x246370);
        renderTint.bind(RenderTint);
        const uint32_t call = 0x0C000000 | (renderTint.address() >> 2);
        auto status = blur.create(injector::detail::backend, 0x277A84, &call, 1);
        if (status != PCSX2_HOOK_OK)
            Rejected(status);
    }
    // CBrightLights::Render filters types 4..11 before this branch.
    // Change only the alpha below distance 15, keeping the 15..30 fade.
    if (Calls(0x33B48C, 0x337BD0) &&
        *reinterpret_cast<const uint32_t*>(0x337FBC) == 0x3C044170 &&
        *reinterpret_cast<const uint32_t*>(0x337FDC) == 0x6402001F &&
        *reinterpret_cast<const uint32_t*>(0x337FE0) == 0x3C0441F0)
    {
        static constexpr uint32_t transparent = 0x64020000;
        auto status = nearLights.create(injector::detail::backend, 0x337FDC, &transparent, 1);
        if (status != PCSX2_HOOK_OK)
            Rejected(status);
    }
    InstallTiming();
    Apply();
    if (Calls(0x27507C, 0x27D020) && Calls(0x27B9E0, 0x27D100))
    {
        vc::vehicle.bind(0x28FB40);
        vc::radio::Install();
        InstallMenu();
        if (print && fontScale)
        {
            InstallSubtitles();
            if (flushText)
                prompts::Install();
        }
        if (Calls(0x246F20, 0x25D0B0) && Calls(0x2485D4, 0x246AA0))
        {
            if (Calls(0x24813C, 0x2ADA90))
                vc::camera::trace.bind(0x2ADA90);
            vc::camera::InstallAim();
            vc::camera::derive.bind(0x246AA0);
            vc::camera::derivedCallback.bind(vc::camera::Derive);
            injector::MakeCALL(0x2485D4, vc::camera::derivedCallback.address());
            vc::camera::original.bind(0x25D0B0);
            vc::camera::callback.bind(vc::camera::Process);
            injector::MakeCALL(0x246F20, vc::camera::callback.address());
        }
        vc::addButton.bind(0x27D100);
        pads.bind(0x27D020);
        padCallback.bind(UpdatePads);
        injector::MakeCALL(0x27507C, padCallback.address());
        if (Calls(0x2799B8, 0x278C20))
        {
            gameInit.bind(0x278C20);
            loadCallback.bind(BeginLoading);
            injector::MakeCALL(0x2799B8, loadCallback.address());
        }
        else
            std::snprintf(OSDText[0], OSDStringSize, "Vice City loading code differs");
#ifdef WFP_CONSOLE_DEBUG
        if (Calls(0x248658, 0x3A7A28))
        {
            vc::debug::Install();
            vc::debug::InstallPanel();
        }
#endif
    }
    else
    {
        std::snprintf(OSDText[0], OSDStringSize, "Vice City pad code differs");
    }
    injector::FlushCaches();
}

extern "C" int main()
{
    return 0;
}
