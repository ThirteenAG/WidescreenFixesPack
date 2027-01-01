#include "ps2/runtime.hpp"
#include "ps2/game_abi.hpp"
#include "Shared/Console/GtaRw/Projection.hpp"
#include "Shared/Console/PS2Display.hpp"
#include "Shared/Console/PS2Settings.hpp"
#include "Shared/Console/Cutscene.hpp"
#include <cstdio>
#include <initializer_list>

#include "Sites.hpp"
#include "Cheats.hpp"
#include "Camera.hpp"
#include "Prompts.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif

PCSX2F_CFG_SETTINGS()
PCSX2F_STATE_LOAD_GENERATION()
PCSX2F_EFFECTIVE_ASPECT()

extern "C"
{
    char FrameLimitUnthrottle;
    int CompatibleCRCList[] = { 0x5E115FB6 };
    int PCSX2Data[PCSX2Data_Size] = { 1 };
    char OSDText[OSDStringNum][OSDStringSize] = { { 1 } };
}

#include "Menu.hpp"
#include "Timing.hpp"
#include "World.hpp"

namespace
{
    using namespace console;
    using gta::ViewWindow;
    constexpr float width = 640.0f, height = 448.0f, base = 4.0f / 3.0f;

    ps2settings::Value options[] = {
        { "MAIN", "ForceAspectRatio", "Auto" },
        { "MAIN", "HudAspectRatioConstraint", "Auto" },
        { "MAIN", "HudScale", "1.0" },
        { "MAIN", "FOVFactor", "1.0" },
        { "MAIN", "CutsceneBorders", "3" },
        { "MAIN", "DisableBlur", "1" },
        { "MAIN", "SkipIntro", "1" },
        { "MAIN", "UnthrottleEmuDuringLoading", "1" },
        { "CONTROLS", "PCControlScheme", "0" },
        { "CONTROLS", "ModernControlScheme", "1" },
        { "MAIN", "MouseSensitivity", "1.0" },
        { "MAIN", "InvertMouseY", "0" },
        { "MAIN", "GamepadCameraSpeed", "1.0" },
        { "MAIN", "InvertGamepadY", "0" },
        { "CONTROLS", "HoldVehicleCamera", "0" },
        { "MAIN", "FPSLimit", "30" },
        { "MAIN", "SubtitlesScale", "1.0" },
        { "MAIN", "LockRadioStation", "0" },
        { "MAIN", "GamepadIcons", "0" },
        { "MISC", "VCSCamShake", "0" },
        { "GRAPHICS", "NearLightSquares", "1" },
        { "MISC", "ReplaceTextShadowWithOutline", "0" }
    };
    float aspect = base, forced, constraint, scale = 1.0f, factor = 1.0f;
    int borders = 3;
    pcsx2::Patch trails;
    bool hud, drawingRadar, drawingSplash, fastLoading;
    pcsx2::GameFunction<void()> stopTimer, updateTimer;
    pcsx2::GameCallback<void()> islandStart, islandEnd;
    pcsx2::GameFunction<int()> initialise;
    pcsx2::GameCallback<int()> startup;

    pcsx2::GameFunction<void(const void*)> loadScene;
    pcsx2::GameCallback<void(const void*)> sceneCallback;
    pcsx2::GameFunction<void()> restart;
    pcsx2::GameCallback<void()> restartCallback;

    void Scene(const void* position)
    {
        const auto saved = FrameLimitUnthrottle;
        FrameLimitUnthrottle = fastLoading;
        loadScene(position);
        FrameLimitUnthrottle = saved;
    }

    void Restart()
    {
        FrameLimitUnthrottle = fastLoading;
        restart();
        FrameLimitUnthrottle = false;
    }

    void BeginIsland()
    {
        stopTimer();
        FrameLimitUnthrottle = fastLoading;
    }

    void FinishIsland()
    {
        FrameLimitUnthrottle = false;
        updateTimer();
    }

    int Initialise()
    {
        FrameLimitUnthrottle = fastLoading;
        int result = initialise();
        FrameLimitUnthrottle = false;
        return result;
    }

    pcsx2::GameFunction<void()> drawMap, drawBlips;
    pcsx2::GameCallback<void()> mapCallback, blipsCallback;

    pcsx2::GameFunction<void(uintptr_t, float)> shake;
    pcsx2::Patch lightAlpha;
    bool shakeAtSpeed, outline, lightsReady;
    bool hideRadar;
    void Map()
    {
        drawingRadar = true;
        auto active = *reinterpret_cast<uint8_t*>(0x4E3694);
        auto mode = *reinterpret_cast<int16_t*>(0x4E2EC0 + active * 0x29C);
        hideRadar = mode == 7 || mode == 8;
        if (!hideRadar)
            drawMap();
    }

    void Blips()
    {
        if (!hideRadar)
            drawBlips();
        drawingRadar = false;
    }

    void Pads()
    {
        controls::updatePads();
        bool ready = *reinterpret_cast<volatile uintptr_t*>(0x510380) &&
            !*reinterpret_cast<volatile uint8_t*>(0x4169CC) &&
            !*reinterpret_cast<volatile uint8_t*>(0x4169D0) &&
            !*reinterpret_cast<volatile uint8_t*>(0x417080);
#ifdef WFP_CONSOLE_DEBUG
        if (debug::Sample(ready))
            ready = false;
#endif
        controls::Sample(ready);
        if (ready && controls::inVehicle && shakeAtSpeed && !*reinterpret_cast<uint8_t*>(0x4F1913))
        {
            auto car = world::findVehicle();
            if (car)
            {
                auto velocity = reinterpret_cast<const controls::Vector*>(car + 0x94);
                float speed = std::sqrt(velocity->x * velocity->x + velocity->y * velocity->y);
                if (speed > 0.65f)
                    shake(0x4E2DF0, bounded((speed - 0.65f) * 0.1f, 0.0f, 0.12f, 0.0f));
            }
        }
        controls::typed.tick(ready && controls::pc && !*reinterpret_cast<uint8_t*>(controls::pad + 0x5D), CheatString, CheatStringV2, controls::Match);
    }

    Transform text;
    float subtitles = 1.0f;
    pcsx2::GameFunction<void(float, float)> fontScale;
    pcsx2::GameFunction<void(float)> centreSize;
    pcsx2::GameFunction<int(float, float, const uint16_t*)> lines;

    constexpr CutsceneFrame frame{ base };

    float Number(unsigned index, float low, float high)
    {
        char* end;
        float value = std::strtof(options[index].value, &end);
        return end == options[index].value || *end ? 1.0f : bounded(value, low, high, 1.0f);
    }

    void Settings()
    {
        forced = parse_forced_aspect(options[0].value);
        constraint = parse_hud_aspect(options[1].value);
        scale = Number(2, 0.5f, 1.5f);
        factor = Number(3, 0.5f, 2.0f);
        long value;
        borders = ps2settings::integer(options[4], value) && value >= 0 && value <= 3 ? int(value) : 3;
        controls::pc = ps2settings::boolean(options[8], false);
        controls::modern = ps2settings::boolean(options[9], true);
        controls::sensitivity = Number(10, 0.05f, 10.0f) * 0.002f;
        controls::invertMouse = ps2settings::boolean(options[11], false);
        controls::padSpeed = Number(12, 0.25f, 4.0f);
        controls::invertPad = ps2settings::boolean(options[13], false);
        controls::hold = ps2settings::boolean(options[14], false);
        controls::family = ps2settings::integer(options[18], value) && value >= 0 && value <= 3 ? int(value) : 0;
        shakeAtSpeed = ps2settings::boolean(options[19], false);
        outline = ps2settings::boolean(options[21], false);
        if (lightsReady)
        {
            if (ps2settings::boolean(options[20], true))
                lightAlpha.disable();
            else
                lightAlpha.enable();
        }
        world::keepRadio = ps2settings::boolean(options[17], false);
        subtitles = Number(16, 0.5f, 2.0f);
        timing::Set(ps2settings::integer(options[15], value) && value == 60);
        fastLoading = ps2settings::boolean(options[7], true);
        if (trails)
        {
            if (ps2settings::boolean(options[5], true))
                trails.enable();
            else
                trails.disable();
        }
    }

    template<class T> T Read(uintptr_t address)
    {
        return *reinterpret_cast<volatile T*>(address);
    }

    pcsx2::GameFunction<void*(void*, const ViewWindow*)> setWindow;
    pcsx2::GameCallback<void*(void*, const ViewWindow*)> windowCallback;

    void* Window(void* camera, const ViewWindow* window)
    {
        static ps2settings::LiveValues<sizeof(options) / sizeof(*options)> live(options);
        if (live.update(Read<uint32_t>(0x4169AC)))
        {
            Settings();
            if (controls::pc)
                controls::Bindings(false);
        }
        aspect = forced > 0.0f ? forced : ps2Aspect(PCSX2Data);
        const bool cinematic = Read<uint8_t>(0x4F1913) || Read<uint8_t>(0x417080);
        const unsigned active = Read<uint8_t>(0x4E3694);
        const auto mode = Read<int16_t>(0x4E2EC0 + 0x29C * active);
        const bool gameplay = (mode == 3 || mode == 4 || mode == 18 || mode == 22) && !cinematic && !Read<uint8_t>(0x4169CC) && !Read<uint8_t>(0x4169D0);
        auto view = gta::Project(window->x, aspect, gameplay ? factor : 1.0f, false);
        if (cinematic)
        {
            view.x = window->x * frame.fovAspect(aspect) / frame.aspect;
            view.y = view.x / aspect;
        }
#ifdef WFP_CONSOLE_DEBUG
        if (emu_debug::playing && (emu_debug::receiver.current.flags & emu_debug::Flying))
        {
            view.x = std::tan(emu_debug::lens(Read<float>(0x413438)) * 0.00872664626f);
            view.y = view.x / aspect;
        }
#endif
        return setWindow(camera, &view);
    }

    pcsx2::GameFunction<void()> buildList;
    pcsx2::GameCallback<void()> listCallback;

    void BuildList()
    {
        // ScanWorld and RequestObjectsInFrustum use the RW view window. The separate
        // CCamera::IsSphereVisible test still uses the original four plane normals.
        const auto camera = Read<uintptr_t>(0x415CFC);
        if (camera)
        {
            auto normals = reinterpret_cast<controls::Vector*>(0x4F1A00);
            const float x = Read<float>(camera + 0x68);
            const float y = Read<float>(camera + 0x6C);
            // Keep the original conservative margin on axes which already cover the view.
            if (x > 0 && x * normals[0].x > -normals[0].y)
            {
                const float c = 1.0f / std::sqrt(1.0f + x * x);
                normals[0] = { c, -x * c, 0 };
                normals[1] = { -c, -x * c, 0 };
            }
            if (y > 0 && y * normals[3].z > -normals[3].y)
            {
                const float c = 0.7f / std::sqrt(1.0f + y * y);
                normals[2] = { 0, -y * c, -c };
                normals[3] = { 0, -y * c, c };
            }
        }
        buildList();
    }

    pcsx2::GameFunction<void(void*)> blur;
    pcsx2::GameCallback<void(void*)> blurCallback;
    void Blur(void* camera)
    {
        auto* tint = reinterpret_cast<int*>(static_cast<char*>(camera) + 0xEB40);
        const int original[] = { tint[0], tint[1], tint[2], tint[3] };
        if (tint[4] == 2 && *reinterpret_cast<const short*>(0x41714C) == 1 && !tint[5])
        {
            // Stationary gain of the feedback loop: (1-a)/(1-a*c).
            // The second draw mixes in the unmodulated texture at 15/128.
            // Use a single fixed opacity and encode the gain in RGB.
            const float a = (tint[0] / 2) / 128.0f;
            tint[0] = 128;
            for (int i = 1; i <= 3; ++i)
            {
                const float c = (original[i] / 2) / 128.0f;
                const float loss = a * (1 - c) / (1 - a * c);
                const int value = int(128 * (1 - loss * (256.0f / 113)) + 0.5f);
                tint[i] = value < 0 ? 0 : value > 127 ? 254 : value * 2;
            }
        }

        // Sky chooses the camera texture by parity. Bind this frame only.
        auto& frame = *reinterpret_cast<volatile unsigned*>(0x41316C);
        const auto saved = frame;
        frame = saved ^ 1;
        blur(camera);
        frame = saved;
        for (int i = 0; i < 4; ++i)
            tint[i] = original[i];
    }

    pcsx2::GameFunction<void(const Rect*, const uint32_t*)> drawRect;
    pcsx2::GameCallback<void(void*)> borderCallback;
    bool drawingMask;
    pcsx2::GameCallback<void(const Rect*, const uint32_t*)> maskCallback;

    void Mask(const Rect* rect, const uint32_t* color)
    {
        const auto layout = Transform::contained(base, aspect, width, height);
        // Keep the outside edges at the screen bounds. The inside edges meet the sight.
        Rect area = layout.rect(*rect);
        if (rect->left == 0)
            area.left = 0;
        if (rect->right == width)
            area.right = width;
        if (rect->top == 0)
            area.top = 0;
        if (rect->bottom == height)
            area.bottom = height;
        drawingMask = true;
        drawRect(&area, color);
        drawingMask = false;
    }

    void Borders(void* camera)
    {
        CutsceneBorderAnimation animation;
        animation.amount = bounded(Read<float>(uintptr_t(camera) + 0xEB28) / 30.0f, 0.0f, 1.0f, 0.0f);
        auto target = frame.window(aspect, width, height);
        // Keep the original letterbox inside the centred 4:3 image. The side
        // masks must bypass HUD anchoring, including during the transition.
        const float inset = (target.bottom - target.top) * (0.15f - 8.0f / height);
        target.top += inset;
        target.bottom -= inset;
        drawingMask = true;
        animation.draw(target, width, height, [](Rect rect)
        {
            const uint32_t black = 0xFF000000;
            drawRect(&rect, &black);
        }, borders);
        drawingMask = false;
    }

    Transform Layout(float x, float y)
    {
        if (!hud)
            return Transform::contained(base, aspect, width, height);
        float ax = x < 200 ? 0 : x > 440 ? width : width / 2;
        float ay = y < 160 ? 0 : y > 288 ? height : height / 2;
        if (drawingRadar)
        {
            auto result = gta::Hud(width, aspect, constraint, scale, 0, height);
            // The ring spans x = 38..138 and y = 334..410.93 on the 640x448 canvas.
            const float size = (410.93333f - 334.0f) * width / (100.0f * height);
            result.offsetX += 38.0f * result.scaleX * (1.0f - size / base);
            result.scaleX *= size / base;
            return result;
        }
        return gta::Hud(width, aspect, constraint, scale, ax, ay);
    }

    safetymips::GameInline<void(float, float, const uint16_t*)> print;
    using Character = void(float, float, int);
    pcsx2::GameFunction<Character> character;
    pcsx2::GameCallback<Character> characterCallback;
    void CharacterIcon(float x, float y, int glyph)
    {
        // Keep all width and wrapping lookups inside the original font table.
        if (glyph != '_' - 32 || icons::next == icons::count)
        {
            auto& offset = *reinterpret_cast<int16_t*>(0x5EB6A0);
            if (!outline || !hud || !offset)
                return character(x, y, glyph);
            auto& color = *reinterpret_cast<uint32_t*>(0x5EB670);
            const auto saved = color;
            const auto shadow = offset;
            offset = 0;
            std::memcpy(&color, reinterpret_cast<const void*>(0x5EB6A2), 4);
            const float distance = shadow * 0.5f;
            character(x - distance, y, glyph);
            character(x + distance, y, glyph);
            character(x, y - distance, glyph);
            character(x, y + distance, glyph);
            color = saved;
            character(x, y, glyph);
            offset = shadow;
            return;
        }
        auto image = icons::queue[icons::next++];
        auto raster = icons::Raster(image);
        if (!raster)
            return character(x, y, glyph);
        const uintptr_t* texture = &raster;
        // The underscore reserves 37 or 39 units in all three font banks.
        const float row = 20 * Read<float>(0x5EB678);
        const float limit = 37 * Read<float>(0x5EB674);
        const float ratio = float(image.content) / 64 * (640.0f / 448) / base;
        const float h = row * ratio > limit ? limit / ratio : row;
        const float w = h * ratio;
        x += (limit - w) * 0.5f;
        y += (row - h) * 0.5f;
        auto rect = text.rect({ x, y + h, x + w, y });
        const uint32_t white = 0xFFFFFFFF;
        drawingMask = true;
        icons::draw(&texture, &rect, &white);
        drawingMask = false;
    }

    void Print(float x, float y, const uint16_t* string)
    {
        const auto previous = text;
        text = Layout(x, y);
        if (uintptr_t(string) == 0x5EB720)
        {
            float box = constraint > 0.0f && constraint < aspect ? constraint : aspect;
            float size = scale * subtitles;
            // CFont clips against its 640-unit bank before the glyph transform runs.
            float wrap = 534.0f;
            if (!Read<uint8_t>(0x4F1913) && !Read<uint8_t>(0x417080))
            {
                // In play the radar occupies the first 138 canvas units plus padding.
                const float available = width * (box > base ? box / base : 1.0f) - 302.0f * scale;
                if (wrap > available)
                    wrap = available > 300.0f ? available : 300.0f;
            }
            int rows;
            do
            {
                fontScale(0.48f * size, 1.12f * size);
                centreSize(wrap);
                rows = lines(x, y, string);
                if (rows <= 3 || size <= 0.6f)
                    break;
                size *= 0.9f;
            } while (true);
            text = gta::Hud(width, aspect, constraint, 1.0f, width / 2, height);
            float top = height - 23.0f - rows * size * 24.0f;
            if (top < y)
                y = top;
        }
        const auto label = frontend::Text(string);
        const bool settings = frontend::level == 2 && !hud && Read<uint8_t>(0x4169CC);
        const bool longTitle = settings && label == reinterpret_cast<const uint16_t*>(frontend::labels[frontend::language][2]);
        const float sx = Read<float>(0x5EB674), sy = Read<float>(0x5EB678);
        if (longTitle)
            fontScale(sx * 0.76f, sy * 0.76f);
        print.call(x, y, controls::Prompt(label, !hud && Read<uint8_t>(0x4169CC)));
        if (longTitle)
            fontScale(sx, sy);
        icons::count = icons::next = 0;
        text = previous;
    }

    using Rectangle = Rect*(Rect*, float, float, float, float);
    pcsx2::GameCallback<Rectangle> glyphCallback, splashCallback, sightCallback;
    bool drawingSight;
    Rect* Sight(Rect* rect, float left, float top, float right, float bottom)
    {
        drawingSight = true;
        *rect = { left, bottom, right, top };
        return rect;
    }

    using Glow = void(float, float, float, float, float, int, int, int, int, float, int);
    pcsx2::GameFunction<Glow> drawGlow;
    pcsx2::GameCallback<Glow> glowCallback;

    void Rocket(float x, float y, float z, float w, float h, int r, int g, int b, int alpha, float reciprocal, int fade)
    {
        drawGlow(x, y, z, w * width / (height * aspect), h, r, g, b, alpha, reciprocal, fade);
    }

    Rect* Splash(Rect* rect, float left, float top, float right, float bottom)
    {
        drawingSplash = true;
        *rect = { left, bottom, right, top };
        return rect;
    }

    Rect* Glyph(Rect* rect, float left, float top, float right, float bottom)
    {
        *rect = text.rect({ left, bottom, right, top });
        return rect;
    }

    struct Vertex
    {
        float x, y;
        float other[14];
    };
    static_assert(sizeof(Vertex) == 64);
    using Primitive = int(int, Vertex*, int);
    pcsx2::GameFunction<Primitive> primitive;
    pcsx2::GameCallback<Primitive> spriteCallback, radarCallback;

    int TransformVertices(int type, Vertex* vertices, int count, Transform transform)
    {
        for (int i = 0; i < count; ++i)
        {
            vertices[i].x = transform.x(vertices[i].x);
            vertices[i].y = transform.y(vertices[i].y);
        }
        return primitive(type, vertices, count);
    }

    int Sprite(int type, Vertex* vertices, int count)
    {
        if (drawingRadar && hideRadar)
            return 1;
        if (drawingMask)
            return primitive(type, vertices, count);
        if (drawingSplash || drawingSight)
        {
            // Four mirrored sight quarters share the same centre irrespective of HUD scale.
            drawingSplash = drawingSight = false;
            return TransformVertices(type, vertices, count, Transform::contained(base, aspect, width, height));
        }
        if (count != 4)
            return primitive(type, vertices, count);
        float x = 0, y = 0, left = width, right = 0;
        for (int i = 0; i < 4; ++i)
        {
            x += vertices[i].x;
            y += vertices[i].y;
            if (vertices[i].x < left)
                left = vertices[i].x;
            if (vertices[i].x > right)
                right = vertices[i].x;
        }
        if (right - left >= width - 2)
            return primitive(type, vertices, count);
        return TransformVertices(type, vertices, count, Layout(x / 4, y / 4));
    }

    int Radar(int type, Vertex* vertices, int count)
    {
        return TransformVertices(type, vertices, count, Layout(0, height));
    }

    pcsx2::GameFunction<void()> render, afterFade;
    pcsx2::GameCallback<void()> renderCallback, afterCallback;
    void Render()
    {
        hud = true;
        render();
        if (controls::aiming && !Read<uint8_t>(0x4F1913))
        {
            drawingMask = true;
            const auto view = Transform::contained(base, aspect, width, height);
            for (int i = 2; i > 0; --i)
            {
                const float radius = float(i);
                const auto dot = view.rect({ 320 - radius, 224 + radius, 320 + radius, 224 - radius });
                const uint32_t color = i == 2 ? 0xD0000000 : 0xFFFFFFFF;
                drawRect(&dot, &color);
            }
            drawingMask = false;
        }
        hud = false;
    }

    void AfterFade()
    {
        hud = true;
        afterFade();
        hud = false;
    }

    using ScreenCoords = int(const void*, void*, float*, float*, int);
    safetymips::GameInline<ScreenCoords> projectSprite;

    int ProjectSprite(const void* world, void* screen, float* w, float* h, int clip)
    {
        int visible = projectSprite.call(world, screen, w, h, clip);
        // CalcScreenCoors uses the view matrix for the centre but fixed canvas dimensions for size.
        if (visible)
            *w *= base / aspect;
        return visible;
    }

    void Rejected(pcsx2_hook_status status)
    {
        std::snprintf(OSDText[0], OSDStringSize, "GTA III patch failed (%u)", unsigned(status));
    }
}

extern "C" void init()
{
    if (injector::InitializeCheckedRuntime(Rejected) != PCSX2_HOOK_OK)
        return;
    if (auto address = sites::Mismatch())
    {
        std::snprintf(OSDText[0], OSDStringSize, "GTA III: unexpected code at %08X", unsigned(address));
        return;
    }
    world::Install();
    timing::Install();
    shake.bind(0x247F30);
    static constexpr uint32_t transparent = 0x24070000;
    lightsReady = lightAlpha.create(injector::detail::backend, 0x31BA68, &transparent, 1) == PCSX2_HOOK_OK;
    controls::PrepareBindings();
    constexpr unsigned count = sizeof(options) / sizeof(*options);
    static_assert(count == frontend::count);
    static console::ps2settings::Value startupValues[count + sizeof(controls::entries) / sizeof(*controls::entries)];
    std::memcpy(startupValues, options, sizeof(options));
    std::memcpy(startupValues + count, controls::entries, sizeof(controls::entries));
    if (console::ps2settings::load(startupValues))
    {
        std::memcpy(options, startupValues, sizeof(options));
        std::memcpy(controls::entries, startupValues + count, sizeof(controls::entries));
    }
    Settings();
    aspect = forced > 0 ? forced : console::ps2Aspect(PCSX2Data);
    if (console::ps2settings::boolean(options[6], true))
    {
        injector::MakeNOP(0x27EF10);
        injector::MakeNOP(0x27EF20);
    }
    initialise.bind(0x27B3F0);
    startup.bind(Initialise);
    injector::MakeCALL(0x27C7B0, startup.address());
    stopTimer.bind(0x2A1B90);
    updateTimer.bind(0x2A1C10);
    restart.bind(0x27AAE0);
    restartCallback.bind(Restart);
    injector::MakeCALL(0x27CF90, restartCallback.address());
    loadScene.bind(0x2DDF60);
    sceneCallback.bind(Scene);
    for (auto address : { 0x27ABC4, 0x2CA67C, 0x2CA9F4, 0x2CAC54, 0x35B928 })
        injector::MakeCALL(address, sceneCallback.address());
    islandStart.bind(BeginIsland);
    islandEnd.bind(FinishIsland);
    injector::MakeCALL(0x1934C8, islandStart.address());
    injector::MakeCALL(0x1935D0, islandEnd.address());
    sightCallback.bind(Sight);
    for (auto address : { 0x2CF81C, 0x2CF97C, 0x2CFA00, 0x2CFA88, 0x2CFB18 })
        injector::MakeCALL(address, sightCallback.address());
    drawGlow.bind(0x18D260);
    glowCallback.bind(Rocket);
    injector::MakeCALL(0x2CF934, glowCallback.address());
    splashCallback.bind(Splash);
    injector::MakeCALL(0x27E350, splashCallback.address());
    injector::MakeCALL(0x27D354, splashCallback.address());
    injector::MakeCALL(0x27D58C, splashCallback.address());
    setWindow.bind(0x123E68);
    windowCallback.bind(Window);
    injector::MakeCALL(0x183C88, windowCallback.address());
    buildList.bind(0x29F1B0);
    listCallback.bind(BuildList);
    injector::MakeCALL(0x27CAF0, listCallback.address());
    blur.bind(0x247390);
    blurCallback.bind(Blur);
    const uint32_t tintCall = 0x0C000000 | (blurCallback.address() >> 2);
    const auto tintStatus = trails.create(injector::detail::backend, 0x27CD94, &tintCall, 1);
    if (tintStatus != PCSX2_HOOK_OK)
        Rejected(tintStatus);
    else if (console::ps2settings::boolean(options[5], true))
        trails.enable();
    drawRect.bind(0x2D2810);
    maskCallback.bind(Mask);
    for (auto address : { 0x27C578, 0x27C5A8, 0x27C5DC, 0x27C60C, 0x27C638, 0x27C66C })
        injector::MakeCALL(address, maskCallback.address());
    borderCallback.bind(Borders);
    injector::MakeCALL(0x27C4C0, borderCallback.address());
    render.bind(0x27C460);
    renderCallback.bind(Render);
    injector::MakeCALL(0x27CD9C, renderCallback.address());
    afterFade.bind(0x2CE5C0);
    afterCallback.bind(AfterFade);
    injector::MakeCALL(0x27CE68, afterCallback.address());
    fontScale.bind(0x2CC700);
    centreSize.bind(0x2CC5A0);
    lines.bind(0x2CCFB0);
    projectSprite.create(0x18DF90, ProjectSprite);
    print.create(0x2CD3D0, Print);
    icons::Install();
    character.bind(0x2CDD20);
    characterCallback.bind(CharacterIcon);
    injector::MakeCALL(0x2CD728, characterCallback.address());
    injector::MakeCALL(0x2CDAB0, characterCallback.address());
    controls::footLabels.bind(0x275380);
    controls::vehicleLabels.bind(0x274500);
    controls::footCallback.bind(controls::Diagram<false>);
    controls::vehicleCallback.bind(controls::Diagram<true>);
    for (auto address : { 0x27358C, 0x273688, 0x27376C, 0x276B54, 0x276C98 })
        injector::MakeCALL(address, controls::footCallback.address());
    for (auto address : { 0x27359C, 0x273698, 0x27377C, 0x276DC8, 0x276EF8 })
        injector::MakeCALL(address, controls::vehicleCallback.address());
    glyphCallback.bind(Glyph);
    for (auto address : { 0x2CDF34, 0x2CE004, 0x2CE0B8 })
        injector::MakeCALL(address, glyphCallback.address());
    primitive.bind(0x128B98);
    spriteCallback.bind(Sprite);
    for (auto address : { 0x2D2764, 0x2D27DC, 0x2D28A0, 0x2D4258, 0x2D42D4, 0x2D434C, 0x2D43D0 })
        injector::MakeCALL(address, spriteCallback.address());
    radarCallback.bind(Radar);
    injector::MakeCALL(0x2962D8, radarCallback.address());
    injector::MakeCALL(0x296644, radarCallback.address());
    drawMap.bind(0x29A730);
    drawBlips.bind(0x298470);
    mapCallback.bind(Map);
    blipsCallback.bind(Blips);
    injector::MakeCALL(0x2D1874, mapCallback.address());
    injector::MakeCALL(0x2D1928, blipsCallback.address());
    frontend::Install(options, Settings);
    controls::Bindings(true);
    controls::InstallCamera();
    controls::addButton.bind(0x2820F0);
    controls::updatePads.bind(0x282010);
    controls::updateCallback.bind(Pads);
    injector::MakeCALL(0x27A6F8, controls::updateCallback.address());
#ifdef WFP_CONSOLE_DEBUG
    debug::Install();
#endif
    injector::FlushCaches();
}

extern "C" int main()
{
    return 0;
}
