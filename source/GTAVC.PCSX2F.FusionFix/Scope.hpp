#pragma once

namespace
{
    using Quad = void(uintptr_t, const console::Rect*, const uint32_t*, float, float, float, float, float, float, float, float);
    using Sprite = void(float, float, float, float, float, float, int, int, int, int, int);
    pcsx2::GameFunction<Quad> quad;
    pcsx2::GameFunction<Sprite> sprite;
    pcsx2::GameCallback<Quad> scope;
    pcsx2::GameCallback<Sprite> weapon, rocket;
    pcsx2::GameCallback<Sprite> target;
    using Project = int(const float*, float*, float*, float*, int);
    pcsx2::GameFunction<Project> project;
    pcsx2::GameCallback<Project> projectEffect;

    int ProjectEffect(const float* world, float* screen, float* width, float* height, int checkFar)
    {
        const int visible = project(world, screen, width, height, checkFar);
        if (visible)
        {
            // Screen position already uses the widened camera matrix. The
            // returned extents instead use the fixed 640 and 448 constants.
            *width *= spriteScale / DisplayAspect();
            *height *= spriteScale;
        }
        return visible;
    }

    void Target(float x, float y, float z, float w, float h, float reciprocal,
        int red, int green, int blue, int alpha, int intensity)
    {
        sprite(x, y, z, w * (640.0f / 448) / DisplayAspect(), h, reciprocal,
            red, green, blue, alpha, intensity);
    }

    void InstallEffects()
    {
        constexpr uintptr_t sites[] = {
            0x2C4E70, // coronas and lens flares
            0x334558, 0x33486C, 0x334A20, 0x334D10, 0x334F04, 0x33555C, 0x335738 // sky
        };
        for (auto site : sites)
            if (!Calls(site, 0x13D3A0))
                return;
        if (project.bind(0x13D3A0) != PCSX2_HOOK_OK || projectEffect.bind(ProjectEffect) != PCSX2_HOOK_OK)
            return;
        for (auto site : sites)
            injector::MakeCALL(site, projectEffect.address());
        if (Calls(0x2D95A4, 0x13C3A0) && target.bind(Target) == PCSX2_HOOK_OK)
            injector::MakeCALL(0x2D95A4, target.address());
    }

    void Scope(uintptr_t texture, const console::Rect* rect, const uint32_t* color,
        float u0, float v0, float u1, float v1, float u2, float v2, float u3, float v3)
    {
        // Four mirrored quadrants meet at the optical centre. The camera viewfinder
        // is 512 x 384, the rifle sight is 420 x 420 on a non-square pixel grid.
        const bool camera = rect->right - rect->left > 230.0f;
        const float width = camera ? 256.0f : 210.0f;
        const float height = camera ? 192.0f : 210.0f;
        const float aspect = DisplayAspect();
        const float ratio = camera ? nativeAspect : 1.0f;
        const float size = aspect < ratio ? aspect / ratio : 1.0f;
        const float x = 320.0f * ratio * size / aspect;
        const float y = 224.0f * size;
        auto move = console::Transform::anchored(640.0f * ratio * height / (448.0f * width),
            aspect, y / height, 320, 224);
        auto r = move.rect(*rect);
        raw = true;
        if (rect->left < 320 && rect->top < 224)
        {
            const uint32_t black = 0xFF000000;
            const console::Rect bars[] = {
                { 0, 448, 320 - x, 0 }, { 320 + x, 448, 640, 0 },
                { 0, 224 - y, 640, 0 }, { 0, 448, 640, 224 + y }
            };
            for (const auto& bar : bars)
                if (bar.left < bar.right && bar.top < bar.bottom)
                    rectangle(&bar, &black);
        }
        quad(texture, &r, color, u0, v0, u1, v1, u2, v2, u3, v3);
        raw = false;
    }

    template<bool Weapon>
    void HudSprite(float x, float y, float z, float w, float h, float reciprocal,
        int red, int green, int blue, int alpha, int intensity)
    {
        auto t = Weapon ? Layout(x, y) : console::Transform::anchored(640.0f / 448, DisplayAspect(), 1, 320, 224);
        sprite(t.x(x), t.y(y), z, w * t.scaleX, h * t.scaleY, reciprocal, red, green, blue, alpha, intensity);
    }

    pcsx2::GameFunction<void()> drawHud;
    pcsx2::GameCallback<void()> hudCallback;

    void DrawHud()
    {
#ifdef WFP_CONSOLE_DEBUG
        if (vc::debug::hideHud)
            return;
#endif
        const auto index = *reinterpret_cast<const uint8_t*>(0x5BAF7E);
        const int mode = *reinterpret_cast<const int16_t*>(0x5BB0AC + index * 0x1CC);
        // CHud::Draw checks this flag before the map, ring and blips.
        auto& hide = *reinterpret_cast<uint8_t*>(0x4BAE98);
        const auto saved = hide;
        if (mode == 7 || mode == 8 || mode == 39 || mode == 40 || mode == 46)
            hide = 1;
        drawHud();
        hide = saved;
        if ((vc::camera::mouseAim || vc::camera::sideAim) && vc::camera::Follow(mode) && rectangle)
        {
            const float scale = 640.0f / (448.0f * DisplayAspect());
            raw = true;
            for (int pass = 0; pass < 2; ++pass)
            {
                const float r = pass ? 1.1f : 1.9f;
                const uint32_t color = pass ? 0xFFFFFFFF : 0xCF000000;
                const console::Rect dot{ 320 - r*scale, 224 + r, 320 + r*scale, 224 - r };
                rectangle(&dot, &color);
            }
            raw = false;
        }
    }

    void InstallScope()
    {
        constexpr uintptr_t sites[] = { 0x2D9304, 0x2D9380, 0x2D93F8, 0x2D9468 };
        constexpr uintptr_t masks[] = { 0x277484, 0x2774B4, 0x2774E0, 0x277514 };
        for (auto site : masks)
            if (!Calls(site, 0x2DDFB0))
                return;
        for (auto site : sites)
            if (!Calls(site, 0x2DF5C0))
                return;
        if (!Calls(0x2D9AA0, 0x13C3A0) || !Calls(0x2D91C0, 0x13C3A0))
            return;
        if (quad.bind(0x2DF5C0) != PCSX2_HOOK_OK || scope.bind(Scope) != PCSX2_HOOK_OK ||
            sprite.bind(0x13C3A0) != PCSX2_HOOK_OK || weapon.bind(HudSprite<true>) != PCSX2_HOOK_OK ||
            rocket.bind(HudSprite<false>) != PCSX2_HOOK_OK)
        {
            std::strcpy(OSDText[2], "Vice City scope bridge unavailable");
            return;
        }
        // Render2dStuff independently masks the original 420 x 420 box.
        // Scope now covers the rest of the window itself.
        for (auto site : masks)
            injector::MakeNOP(site);
        for (auto site : sites)
            injector::MakeCALL(site, scope.address());
        injector::MakeCALL(0x2D9AA0, weapon.address());
        injector::MakeCALL(0x2D91C0, rocket.address());
        if (Calls(0x277528, 0x2D8A10) && drawHud.bind(0x2D8A10) == PCSX2_HOOK_OK &&
            hudCallback.bind(DrawHud) == PCSX2_HOOK_OK)
            injector::MakeCALL(0x277528, hudCallback.address());
        InstallEffects();
    }
}
