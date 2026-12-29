#include "Game.hpp"
#include "../Shared/Console/RenderWareImage.hpp"

namespace shsm
{
    namespace
    {
        injector::hook_back<int(uintptr_t, int, int, int, uintptr_t, int, int, int, int, int, int)> copy;
        injector::game_fn<void(int, int, int, int, uintptr_t)> setTexture;
        injector::game_fn<void()> flushTexture;
        injector::game_fn<void(int, int, int, int)> textureMode;
        injector::game_fn<void(int, int)> textureFilter, textureFunction;
        injector::game_fn<void(int)> disable, enable;
        injector::game_fn<uintptr_t(int)> allocate;
        injector::game_fn<int(int, int, int, uintptr_t, uintptr_t)> draw;
        uintptr_t renderState;

        struct Vertex
        {
            float u, v;
            uint32_t color;
            float x, y, z;
        };

        // Movies are copied over the whole picture. On other screens the movie
        // is drawn in its own proportions with black around it.
        int ShowMovie(uintptr_t frame, int stride, int, int, uintptr_t target, int targetStride, int, int, int width,
                      int height, int bytes)
        {
            RefreshAspect();
            const auto layout = Contained();
            if (layout.scaleX == 1.0f && layout.scaleY == 1.0f)
                return copy.fun(frame, stride, 0, 0, target, targetStride, 0, 0, width, height, bytes);
            enum State { AlphaTest, DepthTest, Scissor, Stencil, Blend, Texture = 9 };
            constexpr int sprites = 6, format = 0x80019F;
            for (const int state : {AlphaTest, DepthTest, Stencil, Blend, Texture})
                disable(state);
            const auto quad = [&](float left, float top, float right, float bottom, uint32_t color) {
                const auto vertices = allocate(2 * sizeof(Vertex));
                at<Vertex>(vertices) = {0.0f, 0.0f, color, left, top, 0.0f};
                at<Vertex>(vertices + sizeof(Vertex)) = {float(width), float(height), color, right, bottom, 0.0f};
                draw(sprites, format, 2, 0, vertices);
            };
            quad(0.0f, 0.0f, screenWidth, screenHeight, 0xFF000000);
            enable(Texture);
            textureMode(3, 0, 0, 0);
            setTexture(0, 512, 512, stride, frame);
            flushTexture();
            textureFilter(1, 1);
            textureFunction(0, 0);
            quad(layout.x(0.0f), layout.y(0.0f), layout.x(screenWidth), layout.y(screenHeight), 0xFFFFFFFF);
            textureFunction(0, 1);
            // The game expects these to be on after anything drawn past the engine.
            for (const int state : {AlphaTest, DepthTest, Blend})
                enable(state);
            at<uint32_t>(renderState) |= 0x7AF;
            return 0;
        }

        // The copyright notice shown while the game starts is put on the screen as
        // it is read, so the picture itself is brought into proportion.
        injector::hook_back<console::rwimage::Image*(uintptr_t)> readNotice;
        console::rwimage::Image* ReadNotice(uintptr_t stream)
        {
            const auto image = readNotice.fun(stream);
            RefreshAspect();
            if (image)
                console::rwimage::Fit(*image, Contained());
            return image;
        }

        // Startup screens: {type, picture or movie, seconds, skippable after, ...}, closed by type 4.
        struct StartupScreen
        {
            int type;
            const char* name;
            float seconds, skippable;
            int next[2];
            uintptr_t fadeIn, fadeOut;
        };
        static_assert(sizeof(StartupScreen) == 32);
        enum { Black, Picture, Movie, Preload, End };

        // The notices normally cover the loading of the title menu, and closing
        // the startup screens drops a load in progress. The last one stays black
        // until the menu is there.
        SafetyMipsInline loadMenuHook;
        injector::hook_back<int(uintptr_t)> loadMenu;
        StartupScreen *startupScreens, *lastScreen;
        uintptr_t menuLoading;
        unsigned loadingOffset;
        int LoadMenu(uintptr_t menu)
        {
            menuLoading = menu + loadingOffset;
            return loadMenu.fun(menu);
        }
    } // namespace

    void InstallMovies()
    {
        const auto call = [](unsigned offset) {
            return injector::GetBranchDestination(sites::copyImage + offset).as_int();
        };
        setTexture = reinterpret_cast<decltype(setTexture)::pointer>(call(0x54));
        flushTexture = reinterpret_cast<decltype(flushTexture)::pointer>(call(0x5C));
        textureMode = reinterpret_cast<decltype(textureMode)::pointer>(call(0xB0));
        textureFilter = reinterpret_cast<decltype(textureFilter)::pointer>(call(0xBC));
        textureFunction = reinterpret_cast<decltype(textureFunction)::pointer>(call(0xC8));
        disable = reinterpret_cast<decltype(disable)::pointer>(call(0xD0));
        enable = reinterpret_cast<decltype(enable)::pointer>(call(0xE0));
        allocate = reinterpret_cast<decltype(allocate)::pointer>(call(0xE8));
        draw = reinterpret_cast<decltype(draw)::pointer>(
            injector::GetBranchDestination(sites::drawPrimitive + 0x148).as_int());
        renderState = Absolute(sites::drawPrimitive + 0x44);
        copy.fun = injector::MakeCALL(sites::movieFrame + 0x108, ShowMovie).get();
        readNotice.fun = injector::MakeCALL(sites::readNotice, ReadNotice).get();
        loadingOffset = injector::ReadMemory<uint16_t>(sites::loadMenu + 0xC);
        loadMenuHook = safetymips::create_inline(sites::loadMenu, LoadMenu);
        loadMenu.fun = loadMenuHook.original<decltype(loadMenu.fun)>();
        startupScreens = reinterpret_cast<StartupScreen*>(Absolute(sites::startupScreens + 8));
        if (skipIntro)
        {
            // The title screen begins with the developer's logo. When that movie
            // is not there the game goes on to the one that repeats.
            static const char none[] = "";
            constexpr unsigned logoMovie = 1;
            injector::WriteMemory(Absolute(sites::titleMovies, 0, 8) + logoMovie * 4, uintptr_t(none), true);

            // The notices and the publisher's movie end at once; the loading
            // that runs between them is untouched.
            auto screen = startupScreens;
            for (; screen->type != End; ++screen)
            {
                if (screen->type == Preload)
                    continue;
                // The movie's entry also clears the fade that covers the title screen.
                if (screen->type == Movie)
                    lastScreen = screen;
                else
                    injector::WriteMemory(&screen->fadeIn, uintptr_t(0), true);
                injector::WriteMemory(&screen->seconds, screen->type == Movie ? 600.0f : 0.001f, true);
                injector::WriteMemory(&screen->type, int(Black), true);
                injector::WriteMemory(&screen->fadeOut, uintptr_t(0), true);
            }
        }
    }

    // One of the notices before the title screen is shown.
    bool StartupPicture()
    {
        // The game keeps the running startup screens right before their list.
        constexpr unsigned current = 16;
        const auto running = at<uintptr_t>(uintptr_t(startupScreens) - sizeof(uintptr_t));
        return running && startupScreens[at<int>(running + current)].type == Picture;
    }

    bool PausedPicture(uintptr_t texture)
    {
        constexpr unsigned pictures = 4, stride = 24, used = 200, first = 216, second = 220;
        const auto menu = menuLoading ? menuLoading - loadingOffset : 0;
        for (unsigned i = 0; menu && texture && i < pictures; ++i)
        {
            const auto entry = menu + stride * i;
            if (at<int>(entry + used) && (at<uintptr_t>(entry + first) == texture || at<uintptr_t>(entry + second) == texture))
                return true;
        }
        return false;
    }

    bool MenuLoading()
    {
        return menuLoading && at<int>(menuLoading);
    }

    void UpdateStartup()
    {
        if (menuLoading && lastScreen && !at<int>(menuLoading))
        {
            lastScreen->seconds = 0.001f;
            lastScreen = nullptr;
        }
    }
} // namespace shsm
