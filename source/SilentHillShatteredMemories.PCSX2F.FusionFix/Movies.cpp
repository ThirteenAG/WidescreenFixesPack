#include "Game.hpp"
#include "../Shared/Console/RenderWareImage.hpp"

namespace shsm
{
    namespace
    {
        pcsx2::GameFunction<uintptr_t(int)> beginPacket;
        pcsx2::GameFunction<uintptr_t(int, uint64_t)> writeRegister;
        pcsx2::GameFunction<uintptr_t(int)> endPacket;
        pcsx2::GameCallback<int(uintptr_t, int)> showCallback;
        injector::hook_back<int(uintptr_t, int)> show;
        uintptr_t frameRegister, depthRegister, offsetRegister, scissorRegister;

        enum Register { Prim, Color, TexelPosition = 3, Position = 5, Texture = 6, Filter = 20, Offset = 24,
                        TextureFlush = 63, Scissor = 64, Test = 71, Frame = 76, Depth = 78 };

        void Sprite(float left, float top, float right, float bottom, float from, float to)
        {
            const auto fixed = [](float x, float y) { return uint64_t(int(x * 16.0f)) | uint64_t(int(y * 16.0f)) << 16; };
            writeRegister(TexelPosition, fixed(from, 0.0f));
            writeRegister(Position, fixed(left, top));
            writeRegister(TexelPosition, fixed(to, screenHeight));
            writeRegister(Position, fixed(right, bottom));
        }

        // Movies fill the picture. On other screens the movie is copied through
        // the depth buffer, unused while it plays, and drawn in its own
        // proportions with black around it. That buffer has half the picture's
        // size and textures follow it, so the halves are moved one by one.
        int ShowMovie(uintptr_t image, int size)
        {
            const int result = show.fun(image, size);
            display.refresh();
            const auto layout = display.contained();
            if (layout.scaleX == 1.0f && layout.scaleY == 1.0f)
                return result;
            constexpr uint64_t page = 0x1FF, noDepthWrites = 0x100000000ull, white = 0x80808080u, black = 0x80000000u;
            constexpr int sprite = 6, texturedSprite = 0x116;
            const auto frame = at<uint64_t>(frameRegister), depth = at<uint64_t>(depthRegister);
            constexpr float half = screenWidth * 0.5f;
            const auto texture = [](uint64_t base, unsigned widthBits)
            {
                constexpr uint64_t heightBits = 9, useAlpha = 1;
                return base << 5 | uint64_t(1u << (widthBits - 6)) << 14 | uint64_t(widthBits) << 26 | heightBits << 30 | useAlpha << 34;
            };
            const auto picture = frame & 0xFFFFFFFFull;
            const auto copy = (depth & page) | uint64_t(int(half) / 64) << 16;
            beginPacket(1);
            writeRegister(Depth, depth | noDepthWrites);
            writeRegister(Offset, 0);
            writeRegister(Scissor, 0x1BF000001FF0000ull);
            writeRegister(Test, 0x30002);
            // The right half starts a little earlier and covers the edge of the left one.
            constexpr float overlap = 2.0f;
            for (float side = 0.0f; side < screenWidth; side += half)
            {
                const float edge = side > 0.0f ? overlap : 0.0f, start = side - edge, last = half - 0.5f;
                // Picture to depth buffer.
                writeRegister(Prim, texturedSprite);
                writeRegister(Color, white);
                writeRegister(Filter, 0x201);
                writeRegister(TextureFlush, 0);
                writeRegister(Texture, texture(frame & page, 9));
                writeRegister(Frame, copy);
                Sprite(0.0f, 0.0f, half, screenHeight, start, start + half);
                // Black, then the movie in its place. The last half texel would blend with the first one.
                writeRegister(Prim, sprite);
                writeRegister(Color, black);
                writeRegister(Frame, picture);
                Sprite(side, 0.0f, side + half, screenHeight, 0.0f, 0.0f);
                writeRegister(Prim, texturedSprite);
                writeRegister(Color, white);
                writeRegister(Filter, 0x261);
                writeRegister(TextureFlush, 0);
                writeRegister(Texture, texture(depth & page, 8));
                Sprite(layout.x(start + edge * 0.5f), layout.y(0.0f), layout.x(start + last), layout.y(screenHeight), edge * 0.5f, last);
            }
            writeRegister(Frame, picture);
            writeRegister(Depth, depth);
            writeRegister(Offset, at<uint64_t>(offsetRegister));
            writeRegister(Scissor, at<uint64_t>(scissorRegister));
            endPacket(0);
            return result;
        }

        // The copyright notice shown while the game starts is put on the screen as
        // it is read, so the picture itself is brought into proportion.
        using console::rwimage::Image;
        pcsx2::GameCallback<int(uintptr_t, Image*)> noticeCallback;
        injector::hook_back<int(uintptr_t, Image*)> setNotice;

        int SetNotice(uintptr_t raster, Image* image)
        {
            console::rwimage::Fit(*image, display.contained());
            return setNotice.fun(raster, image);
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
        safetymips::GameInline<int64_t(int64_t)> loadMenuHook;
        StartupScreen *startupScreens, *lastScreen;
        uintptr_t menuLoading, loadingOffset;
        int64_t LoadMenu(int64_t menu)
        {
            menuLoading = uintptr_t(menu) + loadingOffset;
            return loadMenuHook.call(menu);
        }
    } // namespace

    bool InstallMovies(bool skipIntro)
    {
        const auto showCall = pattern.get(0, "2D 20 00 02 ? ? ? 0C 02 01 05 24", 4);
        // The game's own 4:3 crop of a movie: its register packet and the registers it restores.
        const auto crop = pattern.get(0, "? ? 02 DE 00 80 05 34 78 2C 05 00 4E 00 04 24 ? ? 10 3C", -0x54);
        const auto startup = pattern.get(0, "A0 FE BD 27 ? ? 02 3C 50 01 B0 7F 04 00 04 24 ? ? 43 8C ? ? 50 24 40 01 B1 7F 30 01 B2 7F 20 01 B3 7F 10 01 B4 7F 17 00 64 10", 0);
        const auto loadMenu = pattern.get(0, "F0 FF BD 27 01 00 02 24 00 00 BF FF ? ? 03 3C", 0);
        const auto notice = pattern.get(0, "? ? ? 0C 2D 20 00 02 ? ? ? 0C 2D 20 60 02 ? ? ? 0C 2D 20 60 02 60 00 71 8E", 0);
        const auto titleMovies = pattern.get(0, "? ? 02 3C 80 18 10 00 ? ? 42 24 2B 28 12 00 21 18 62 00 ? ? ? 0C 00 00 64 8C", 0);
        if (!showCall || !crop || !startup || !loadMenu || !notice || !titleMovies)
            return false;
        const auto call = [&](unsigned offset) { return injector::GetBranchDestination(crop + offset).as_int(); };
        beginPacket.bind(call(0x4C));
        writeRegister.bind(call(0x6C));
        endPacket.bind(call(0x204));
        depthRegister = Absolute(crop + 0x10, crop + 0x54);
        frameRegister = Absolute(crop + 0x64, crop + 0xD4);
        offsetRegister = (depthRegister & 0xFFFF0000u) + at<int16_t>(crop + 0x1F0);
        scissorRegister = (depthRegister & 0xFFFF0000u) + at<int16_t>(crop + 0x200);
        if (showCallback.bind(ShowMovie) != PCSX2_HOOK_OK || noticeCallback.bind(SetNotice) != PCSX2_HOOK_OK)
            return false;
        setNotice.fun = injector::MakeCALL(notice, noticeCallback.address()).get();
        show.fun = injector::MakeCALL(showCall, showCallback.address()).get();
        loadingOffset = at<uint16_t>(loadMenu + 0x10);
        loadMenuHook = safetymips::create_inline_game(loadMenu, LoadMenu);
        startupScreens = reinterpret_cast<StartupScreen*>(Absolute(startup + 4, startup + 0x14));
        if (skipIntro)
        {
            // The title screen begins with the developer's logo. When that movie
            // is not there the game goes on to the one that repeats.
            static const char none[] = "";
            constexpr unsigned logoMovie = 1;
            injector::WriteMemory(Absolute(titleMovies, titleMovies + 8) + logoMovie * 4, uintptr_t(none));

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
                    injector::WriteMemory(&screen->fadeIn, uintptr_t(0));
                injector::WriteMemory(&screen->seconds, screen->type == Movie ? 600.0f : 0.001f);
                injector::WriteMemory(&screen->type, int(Black));
                injector::WriteMemory(&screen->fadeOut, uintptr_t(0));
            }
        }
        return true;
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
        constexpr unsigned pictures = 4, stride = 24, used = 236, first = 252, second = 256;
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
