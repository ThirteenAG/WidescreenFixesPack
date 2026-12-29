#include "Game.hpp"
#include <algorithm>
#include <utility>

// Text, panels, prompts and the phone reach the screen through three routines
// that take 480x272 positions and round them to whole pixels. They are replaced
// by versions that keep the layout's proportions and pass exact positions on.
namespace shsm
{
    namespace
    {
        struct Vertex
        {
            float u, v;
            uint32_t color;
            float x, y, z;
        };
        static_assert(sizeof(Vertex) == 24);

        struct Output
        {
            int16_t u, v;
            uint32_t color;
            float x, y, z;
        };
        static_assert(sizeof(Output) == 20);
        // 16-bit texels, 32-bit colour, float position, screen space; with 16-bit indices.
        constexpr int format = 0x80019E, indexedFormat = format | 0x1000;

        SafetyMipsInline primitiveHook, indexedHook, lineHook, bordersHook, handHook;
        injector::hook_back<void(uintptr_t, uintptr_t)> drawBorders;
        injector::hook_back<void(uintptr_t, uintptr_t)> drawHand;
        // The hand cursor, while the game draws it.
        uintptr_t hand;
        // The next primitive shows a paused picture.
        bool picture;
        SafetyMipsMid spriteHook, mapLimitHook;
        // The two bars of the game's cutscene borders, while it draws them.
        int borderBars;
        float drawnBorders;
        injector::game_fn<void(int)> beginScreenSpace;
        injector::game_fn<void()> applyState;
        injector::game_fn<uintptr_t(int)> allocate;
        injector::game_fn<int(int, int, int, uintptr_t, uintptr_t)> draw;
        injector::hook_back<int(uintptr_t, uintptr_t)> placeMap;
        uintptr_t currentTexture, primitiveTypes, engine;

        // The phone's display and printed pages are drawn into a texture first.
        // Their layout has the texture's size and stays as it is.
        bool OnScreen()
        {
            constexpr unsigned frameBuffer = 96, rasterType = 32;
            constexpr uint8_t screenRaster = 2;
            const auto camera = at<uintptr_t>(at<uintptr_t>(engine));
            const auto raster = camera ? at<uintptr_t>(camera + frameBuffer) : 0;
            return !raster || (at<uint8_t>(raster + rasterType) & 7) == screenRaster;
        }

        console::Transform ScreenLayout()
        {
            auto layout = Contained();
            if (hudScale != 1.0f)
            {
                layout.scaleX *= hudScale;
                layout.scaleY *= hudScale;
                layout.offsetX = screenWidth * 0.5f * (1.0f - layout.scaleX);
                layout.offsetY = screenHeight * 0.5f * (1.0f - layout.scaleY);
            }
            return layout;
        }

        console::Transform Layout()
        {
            return OnScreen() ? ScreenLayout() : console::Transform{};
        }

        // How much of the street map one screen shows. The game stops moving the
        // map where its edge meets the edge of the screen.
        void LimitMap(SafetyMipsContext& regs)
        {
            const float mapWidth = regs.f13, mapHeight = regs.f14;
            const auto layout = ScreenLayout();
            regs.f22 = std::min(screenWidth / layout.scaleX, mapWidth);
            regs.f20 = std::min(screenHeight / layout.scaleY, mapHeight);
        }

        struct Batch
        {
            console::Transform layout;
            float width = 1.0f, height = 1.0f;
            bool acrossX = false, acrossY = false;

            Batch(const Vertex* source, int count)
                : layout(Layout())
            {
                if (const auto texture = at<uintptr_t>(currentTexture))
                {
                    width = float(at<int>(texture + 12));
                    height = float(at<int>(texture + 16));
                }
                float left = screenWidth, right = 0.0f, top = screenHeight, bottom = 0.0f;
                for (int i = 0; i < count; ++i)
                {
                    left = std::min(left, source[i].x);
                    right = std::max(right, source[i].x);
                    top = std::min(top, source[i].y);
                    bottom = std::max(bottom, source[i].y);
                }
                if (!OnScreen())
                    return;
                // Fades, bars and backgrounds that span the screen keep doing so.
                // The tape lines of the pause menu stop two pixels short of the sides.
                acrossX = left <= 2.5f && right >= screenWidth - 2.5f;
                acrossY = top <= 0.5f && bottom >= screenHeight - 0.5f;
            }

            static float Edge(float x)
            {
                return x <= 2.5f ? 0.0f : x >= screenWidth - 2.5f ? screenWidth : x;
            }

            void write(Output& target, const Vertex& source) const
            {
                target = {int16_t(source.u * width), int16_t(source.v * height), source.color,
                          acrossX ? Edge(source.x) : layout.x(source.x),
                          acrossY || (acrossX && (source.y <= 0.5f || source.y >= screenHeight - 0.5f)) ? source.y : layout.y(source.y),
                          float(int(source.z))};
            }
        };

        void Emit(int type, const Vertex* source, int count, const Batch& batch)
        {
            const auto output = allocate(int(sizeof(Output)) * count);
            for (int i = 0; i < count; ++i)
                batch.write(at<Output>(output + sizeof(Output) * i), source[i]);
            draw(at<int>(primitiveTypes + 4 * type), format, count, 0, output);
        }

        // The game's bars cover the top and bottom of a 16:9 picture. The borders keep
        // that picture on every screen: bars above and below, and at the sides.
        void DrawBars(int type, const Vertex* source)
        {
            const float shape = nativeAspect / targetAspect, height = (source[1].y - source[0].y) / screenHeight;
            float bar = 0.0f, side = 0.0f;
            if (cutsceneBorders & 1)
                bar = shape < 1.0f ? height : (1.0f - (1.0f - 2.0f * height) / shape) * 0.5f;
            if ((cutsceneBorders & 2) && shape < 1.0f)
                side = (1.0f - shape) * 0.5f;
            bar *= screenHeight;
            side *= screenWidth;
            const float hidden = 1.0f - drawnBorders;
            const auto fill = [&](float left, float top, float right, float bottom)
            {
                Vertex corners[] = {source[0], source[1], source[2], source[3]};
                corners[0].x = corners[1].x = left;
                corners[2].x = corners[3].x = right;
                corners[0].y = corners[2].y = top;
                corners[1].y = corners[3].y = bottom;
                Batch whole(corners, 4);
                whole.layout = {};
                whole.acrossX = whole.acrossY = false;
                Emit(type, corners, 4, whole);
            };
            if (bar > 0.0f)
            {
                fill(0.0f, -bar * hidden, screenWidth, bar * drawnBorders);
                fill(0.0f, screenHeight - bar * drawnBorders, screenWidth, screenHeight + bar * hidden);
            }
            if (side > 0.0f)
            {
                const float top = bar * drawnBorders, bottom = screenHeight - top;
                fill(-side * hidden, top, side * drawnBorders, bottom);
                fill(screenWidth - side * drawnBorders, top, screenWidth + side * hidden, bottom);
            }
        }

        void DrawBorders(uintptr_t borders, uintptr_t message)
        {
            constexpr unsigned direction = 8, amount = 12;
            const float moving = at<float>(borders + direction);
            if (!animatedBorders && moving != 0.0f)
                at<float>(borders + amount) = moving > 0.0f ? 1.0f : 0.0f;
            borderBars = 2;
            drawBorders.fun(borders, message);
            borderBars = 0;
        }

        // What the hand points at is looked up in the widened view, from the hand's
        // place on the whole screen. It stays there and only keeps its shape.
        void DrawHand(uintptr_t cursor, uintptr_t camera)
        {
            hand = cursor;
            drawHand.fun(cursor, camera);
            hand = 0;
        }

        console::Transform HandLayout()
        {
            constexpr unsigned positionX = 28, positionY = 32;
            const auto shape = Contained();
            return {shape.scaleX, shape.scaleY, at<float>(hand + positionX) * (1.0f - shape.scaleX), at<float>(hand + positionY) * (1.0f - shape.scaleY)};
        }

        void DrawSprite(SafetyMipsContext& regs)
        {
            picture = PausedPicture(uintptr_t(regs.a1));
        }

        int DrawPrimitive(int type, const Vertex* source, int count)
        {
            const bool sprite = std::exchange(picture, false) || StartupPicture();
            beginScreenSpace(1);
            applyState();
            if (borderBars > 0)
            {
                // Both bars come with the same colour; the first call draws everything.
                if (--borderBars == 1)
                {
                    drawnBorders = float(source->color >> 24) / 255.0f;
                    DrawBars(type, source);
                }
                return 1;
            }
            Batch batch(source, count);
            // Light glows are the only fans. They follow a place in the scene,
            // and their size already comes from the widened view.
            constexpr int triangleFan = 5;
            if (type == triangleFan)
                batch.layout = {};
            else if (hand)
                batch.layout = HandLayout();
            // The paused tape behind the menus and the startup notices are pictures of the whole screen.
            else if (sprite && batch.acrossX && batch.acrossY)
            {
                batch.acrossX = batch.acrossY = false;
                batch.layout = Contained();
            }
            Emit(type, source, count, batch);
            return 1;
        }

        // The lens flare: one quad per element, placed along a line from the light
        // through the middle of the screen. Its centre stays, its shape is kept.
        int DrawIndexed(int type, const Vertex* source, int count, const uint16_t* indices, int indexCount)
        {
            beginScreenSpace(1);
            applyState();
            const auto shape = Contained();
            const auto output = allocate(int(sizeof(Output)) * count + 2 * indexCount);
            for (int i = 0; i < count; ++i)
            {
                const auto& corner = source[i & ~3];
                Batch batch(&corner, 4);
                batch.acrossX = batch.acrossY = false;
                const float x = (corner.x + source[(i & ~3) + 2].x) * 0.5f, y = (corner.y + source[(i & ~3) + 2].y) * 0.5f;
                batch.layout = {shape.scaleX, shape.scaleY, x * (1.0f - shape.scaleX), y * (1.0f - shape.scaleY)};
                batch.write(at<Output>(output + sizeof(Output) * i), source[i]);
            }
            const auto list = output + sizeof(Output) * count;
            std::memcpy(reinterpret_cast<void*>(list), indices, 2 * indexCount);
            draw(at<int>(primitiveTypes + 4 * type), indexedFormat, indexCount, list, output);
            return 1;
        }

        int DrawLine(const Vertex* source, int, int first, int second)
        {
            const Vertex ends[] = {source[first], source[second]};
            constexpr int lineList = 1;
            beginScreenSpace(1);
            applyState();
            const Batch batch(ends, 2);
            const auto output = allocate(2 * sizeof(Output));
            batch.write(at<Output>(output), ends[0]);
            batch.write(at<Output>(output + sizeof(Output)), ends[1]);
            draw(lineList, format, 2, 0, output);
            return 1;
        }

        // The street map's points on the screen, before the game drops what lies outside.
        int PlaceMap(uintptr_t map, uintptr_t matrix)
        {
            constexpr unsigned pointCount = 44, points = 52;
            const int result = placeMap.fun(map, matrix);
            const auto layout = Layout();
            auto point = at<float*>(map + points);
            for (int i = at<int>(map + pointCount); i > 0; --i, point += 2)
            {
                point[0] = layout.x(point[0]);
                point[1] = layout.y(point[1]);
            }
            return result;
        }
    } // namespace

    void InstallScreen()
    {
        const auto call = [](uintptr_t at) { return reinterpret_cast<void*>(injector::GetBranchDestination(at).as_int()); };
        beginScreenSpace = reinterpret_cast<decltype(beginScreenSpace)::pointer>(call(sites::drawPrimitive + 0x34));
        applyState = reinterpret_cast<decltype(applyState)::pointer>(call(sites::drawPrimitive + 0x3C));
        currentTexture = Absolute(sites::drawPrimitive + 0x44) + 4;
        allocate = reinterpret_cast<decltype(allocate)::pointer>(call(sites::drawLine + 0x3C));
        primitiveTypes = Absolute(sites::drawPrimitive + 0x128, 0, 8);
        draw = reinterpret_cast<decltype(draw)::pointer>(call(sites::drawPrimitive + 0x148));
        engine = Absolute(sites::drawMap + 4, 0, 4);
        placeMap.fun = injector::MakeCALL(sites::placeMap, PlaceMap).get();
        mapLimitHook = safetymips::create_mid<&LimitMap>(sites::limitMap);
        // The place of the player and other marks on the map are left out a tenth of
        // the screen outside of the original picture. Wider and taller screens show more.
        constexpr uint16_t twoScreens = 0x4000;
        injector::WriteMemory(sites::limitPlayer, twoScreens, true);
        injector::WriteMemory(sites::limitMarks, twoScreens, true);
        // Letters are drawn wherever they are: the names on the map come into view there.
        injector::WriteMemory(sites::limitLetters, uint16_t(0), true);
        bordersHook = safetymips::create_inline(sites::drawBorders, DrawBorders);
        drawBorders.fun = bordersHook.original<decltype(drawBorders.fun)>();
        handHook = safetymips::create_inline(sites::drawHand, DrawHand);
        drawHand.fun = handHook.original<decltype(drawHand.fun)>();
        spriteHook = safetymips::create_mid<&DrawSprite>(sites::drawSprite);
        primitiveHook = safetymips::create_inline(sites::drawPrimitive, DrawPrimitive);
        indexedHook = safetymips::create_inline(sites::drawIndexed, DrawIndexed);
        lineHook = safetymips::create_inline(sites::drawLine, DrawLine);
    }
} // namespace shsm
