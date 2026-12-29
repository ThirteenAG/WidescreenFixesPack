#include "Game.hpp"

// Text, panels, prompts and the phone reach the screen through four routines
// that take 512x448 positions. The positions are moved for the call, so the
// layout keeps its proportions on other screens.
namespace shsm
{
    namespace
    {
        struct Vertex
        {
            float x, y, z, unused0;
            float u, v, q, unused1;
            float color[4];
            float unused2[4];
        };
        static_assert(sizeof(Vertex) == 64);

        safetymips::GameInline<int(Vertex*, int, int, int)> lineHook;
        safetymips::GameInline<int(Vertex*, int, int, int, int)> triangleHook;
        safetymips::GameInline<int(int, Vertex*, int)> primitiveHook;
        safetymips::GameInline<int(int, Vertex*, int, const uint16_t*, int)> indexedHook;
        struct alignas(16) Matrix
        {
            float right[3];
            uint32_t flags;
            float up[4], depth[4], position[4];
        };
        static_assert(sizeof(Matrix) == 64);
        safetymips::GameInline<void(uintptr_t, const Matrix*)> mapHook;
        safetymips::GameInline<int(uintptr_t)> bordersHook;
        safetymips::GameInline<int(uintptr_t, uintptr_t)> handHook;
        SafetyMipsMid spriteHook, mapLimitHook;
        uintptr_t engine;
        // The hand cursor, while the game draws it.
        uintptr_t hand;
        // The street map moves as a whole, with the names of the streets.
        bool drawingMap;
        // The next primitive shows a paused picture.
        bool picture;
        // The two bars of the game's cutscene borders, while it draws them.
        int borderBars;

        // The phone's display and printed pages are drawn into a texture first.
        // Their layout has the texture's size and stays as it is.
        bool OnScreen()
        {
            constexpr unsigned frameBuffer = 96, rasterType = 32;
            constexpr uint8_t screenRaster = 2;
            const auto camera = at<uintptr_t>(engine);
            const auto raster = camera ? at<uintptr_t>(camera + frameBuffer) : 0;
            return !raster || (at<uint8_t>(raster + rasterType) & 7) == screenRaster;
        }

        console::Transform ScreenLayout()
        {
            auto layout = display.contained();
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
            return OnScreen() && !drawingMap ? ScreenLayout() : console::Transform{};
        }

        // How much of the street map one screen shows. The game stops moving the
        // map where its edge meets the edge of the screen.
        void LimitMap(SafetyMipsContext& regs)
        {
            const float mapWidth = regs.f0, mapHeight = regs.f1;
            const auto layout = ScreenLayout();
            regs.f5 = std::min(screenWidth / layout.scaleX, mapWidth);
            regs.f6 = std::min(screenHeight / layout.scaleY, mapHeight);
        }

        class Moved
        {
            Vertex* vertices;
            int count;
            console::Transform layout;
            bool active;

            void keep(Vertex& vertex)
            {
                vertex.unused0 = vertex.x;
                vertex.unused1 = vertex.y;
            }

        public:
            struct Flare {};
            // The lens flare: one quad per element, placed along a line from the light
            // through the middle of the screen. Its centre stays, its shape is kept.
            Moved(Vertex* source, int number, Flare)
                : vertices(source), count(number & ~3), layout(display.contained()), active(count > 0)
            {
                for (int i = 0; i < count; i += 4)
                {
                    const float x = (source[i].x + source[i + 2].x) * 0.5f, y = (source[i].y + source[i + 2].y) * 0.5f;
                    for (int corner = i; corner < i + 4; ++corner)
                    {
                        auto& vertex = source[corner];
                        keep(vertex);
                        vertex.x = x + (vertex.x - x) * layout.scaleX;
                        vertex.y = y + (vertex.y - y) * layout.scaleY;
                    }
                }
            }
            // Everything the same way, whatever it covers.
            Moved(Vertex* source, int number, const console::Transform& whole)
                : vertices(source), count(number), layout(whole), active(number > 0)
            {
                for (int i = 0; i < count; ++i)
                {
                    keep(vertices[i]);
                    vertices[i].x = layout.x(vertices[i].x);
                    vertices[i].y = layout.y(vertices[i].y);
                }
            }
            Moved(Vertex* source, int number)
                : vertices(source), count(number), layout(Layout()),
                  active(number > 0 && (layout.scaleX != 1.0f || layout.scaleY != 1.0f))
            {
                if (!active)
                    return;
                float left = screenWidth, right = 0.0f, top = screenHeight, bottom = 0.0f;
                for (int i = 0; i < count; ++i)
                {
                    left = std::min(left, vertices[i].x);
                    right = std::max(right, vertices[i].x);
                    top = std::min(top, vertices[i].y);
                    bottom = std::max(bottom, vertices[i].y);
                }
                // Fades, bars and backgrounds that span the screen keep doing so.
                // The tape lines of the pause menu stop two pixels short of the sides.
                const bool acrossX = left <= 2.5f && right >= screenWidth - 2.5f;
                const bool acrossY = top <= 0.5f && bottom >= screenHeight - 0.5f;
                for (int i = 0; i < count; ++i)
                {
                    auto& vertex = vertices[i];
                    keep(vertex);
                    const bool edge = vertex.y <= 0.5f || vertex.y >= screenHeight - 0.5f;
                    if (!acrossX)
                        vertex.x = layout.x(vertex.x);
                    else if (vertex.x <= 2.5f)
                        vertex.x = 0.0f;
                    else if (vertex.x >= screenWidth - 2.5f)
                        vertex.x = screenWidth;
                    if (!acrossY && !(acrossX && edge))
                        vertex.y = layout.y(vertex.y);
                }
            }
            ~Moved()
            {
                for (int i = 0; active && i < count; ++i)
                {
                    vertices[i].x = vertices[i].unused0;
                    vertices[i].y = vertices[i].unused1;
                }
            }
        };

        int DrawLine(Vertex* vertices, int, int first, int second)
        {
            Vertex ends[] = {vertices[first], vertices[second]};
            const Moved moved(ends, 2);
            return lineHook.call(ends, 2, 0, 1);
        }
        int DrawTriangle(Vertex* vertices, int, int first, int second, int third)
        {
            Vertex corners[] = {vertices[first], vertices[second], vertices[third]};
            const Moved moved(corners, 3);
            return triangleHook.call(corners, 3, 0, 1, 2);
        }
        // The game's bars cover the top and bottom of the original picture. The borders
        // keep that picture on wider screens with bars at the sides.
        void DrawBars(int type, const Vertex* source)
        {
            const float shown = source->color[3] / 255.0f, hidden = 1.0f - shown;
            const float bar = (cutsceneBorders & 1) ? source[1].y - source[0].y : 0.0f;
            const float side = (cutsceneBorders & 2) ? std::max(0.0f, 1.0f - display.native / display.aspect) * 0.5f * screenWidth : 0.0f;
            const auto fill = [&](float left, float top, float right, float bottom)
            {
                Vertex corners[] = {source[0], source[1], source[2], source[3]};
                corners[0].x = corners[1].x = left;
                corners[2].x = corners[3].x = right;
                corners[0].y = corners[2].y = top;
                corners[1].y = corners[3].y = bottom;
                primitiveHook.call(type, corners, 4);
            };
            if (bar > 0.0f)
            {
                fill(0.0f, -bar * hidden, screenWidth, bar * shown);
                fill(0.0f, screenHeight - bar * shown, screenWidth, screenHeight + bar * hidden);
            }
            if (side > 0.0f)
            {
                const float top = bar * shown, bottom = screenHeight - top;
                fill(-side * hidden, top, side * shown, bottom);
                fill(screenWidth - side * shown, top, screenWidth + side * hidden, bottom);
            }
        }

        int DrawBorders(uintptr_t borders)
        {
            constexpr unsigned direction = 8, amount = 12;
            const float moving = at<float>(borders + direction);
            if (!animatedBorders && moving != 0.0f)
                at<float>(borders + amount) = moving > 0.0f ? 1.0f : 0.0f;
            borderBars = 2;
            const int result = bordersHook.call(borders);
            borderBars = 0;
            return result;
        }

        // What the hand points at is looked up in the widened view, from the hand's
        // place on the whole screen. It stays there and only keeps its shape.
        int DrawHand(uintptr_t cursor, uintptr_t camera)
        {
            hand = cursor;
            const int result = handHook.call(cursor, camera);
            hand = 0;
            return result;
        }
        console::Transform HandLayout()
        {
            constexpr unsigned positionX = 28, positionY = 32;
            const auto shape = display.contained();
            return {shape.scaleX, shape.scaleY, at<float>(hand + positionX) * (1.0f - shape.scaleX), at<float>(hand + positionY) * (1.0f - shape.scaleY)};
        }

        void DrawSprite(SafetyMipsContext& regs)
        {
            picture = PausedPicture(uintptr_t(regs.a1));
        }
        bool CoversScreen(const Vertex* corners)
        {
            const auto [left, right] = std::minmax({corners[0].x, corners[1].x, corners[2].x, corners[3].x});
            const auto [top, bottom] = std::minmax({corners[0].y, corners[1].y, corners[2].y, corners[3].y});
            return left <= 2.5f && right >= screenWidth - 2.5f && top <= 0.5f && bottom >= screenHeight - 0.5f;
        }

        int DrawPrimitive(int type, Vertex* vertices, int count)
        {
            if (borderBars > 0)
            {
                // Both bars come with the same colour; the first call draws everything.
                if (--borderBars == 1)
                    DrawBars(type, vertices);
                return 1;
            }
            const bool sprite = std::exchange(picture, false);
            if (hand)
            {
                const Moved moved(vertices, count, HandLayout());
                return primitiveHook.call(type, vertices, count);
            }
            // The paused tape behind the menus is a picture of the whole screen.
            if (sprite && count == 4 && OnScreen() && CoversScreen(vertices))
            {
                const Moved moved(vertices, count, display.contained());
                return primitiveHook.call(type, vertices, count);
            }
            // A notice is a 4:3 picture between two strips that repeat its edges. The
            // game leaves the strips empty: it isn't in widescreen yet at that point.
            constexpr int noticeVertices = 8;
            if (count == noticeVertices && StartupPicture())
            {
                const float shape = 4.0f / 3.0f / display.aspect;
                const float width = std::min(shape, 1.0f), height = std::min(1.0f / shape, 1.0f);
                for (int i = 0; i < count; ++i)
                {
                    auto& vertex = vertices[i];
                    if (i >= 2 && i < 6)
                        vertex.x = screenWidth * (i < 4 ? 1.0f - width : 1.0f + width) * 0.5f;
                    vertex.y = screenHeight * 0.5f + (vertex.y - screenHeight * 0.5f) * height;
                }
                return primitiveHook.call(type, vertices, count);
            }
            const Moved moved(vertices, count);
            return primitiveHook.call(type, vertices, count);
        }
        int DrawIndexed(int type, Vertex* vertices, int count, const uint16_t* indices, int indexCount)
        {
            const Moved moved(vertices, count, Moved::Flare{});
            return indexedHook.call(type, vertices, count, indices, indexCount);
        }

        // The street map draws its lines and areas past those routines.
        void DrawMap(uintptr_t map, const Matrix* source)
        {
            const auto layout = Layout();
            Matrix moved = *source;
            for (float* axis : {moved.right, moved.up, moved.depth, moved.position})
            {
                axis[0] *= layout.scaleX;
                axis[1] *= layout.scaleY;
            }
            moved.position[0] += layout.offsetX;
            moved.position[1] += layout.offsetY;
            drawingMap = true;
            mapHook.call(map, &moved);
            drawingMap = false;
        }
    } // namespace

    bool InstallScreen()
    {
        const auto line = pattern.get(0, "? ? 82 93 F0 FF BD 27 00 00 BF FF 01 00 42 30 04 00 40 10 2D 18 80 00 ? ? 02 3C 03 00 00 10 ? ? 44 24 ? ? 02 3C ? ? 44 24 80 31 06 00 80 39 07 00 21 38 67 00", 0);
        const auto triangle = pattern.get(0, "? ? 82 93 F0 FF BD 27 00 00 BF FF 01 00 42 30 04 00 40 10 2D 18 80 00 ? ? 02 3C 03 00 00 10 ? ? 44 24 ? ? 02 3C ? ? 44 24 80 31 06 00 80 39 07 00 80 41 08 00", 0);
        const auto primitive = pattern.get(0, "? ? 82 93 F0 FF BD 27 00 00 BF FF 01 00 42 30 04 00 40 10 2D 38 C0 00", 0);
        const auto indexed = pattern.get(0, "? ? 82 93 F0 FF BD 27 01 00 42 30", 0);
        const auto borders = pattern.get(0, "50 FE BD 27 ? ? 02 3C 80 01 B0 7F 10 01 A5 27", 0);
        const auto map = pattern.get(0, "00 83 0C 34 ? ? 02 3C 23 E8 AC 03", 0);
        const auto cursor = pattern.get(0, "50 FE BD 27 90 01 B0 7F 50 01 B4 7F", 0);
        const auto sprite = pattern.get(0, "E0 FD BD 27 B0 01 B1 7F A0 01 B2 7F", 0);
        const auto mapLimit = pattern.get(0, "01 00 05 46 78 00 64 8E 41 08 06 46 C2 05 02 46", 0);
        if (!mapLimit || !cursor || !sprite || !line || !triangle || !primitive || !indexed || !map || !borders)
            return false;
        // The place of the player and other marks on the map are left out a little
        // outside of the original picture. Wider and taller screens show more.
        for (int i = 0; i < 2; ++i)
        {
            const auto limits = pattern.get(i, "0C 44 01 3C CD CC 21 34 00 00 81 44", 0);
            if (!limits)
                return false;
            constexpr uint16_t right = 0x44C0, left = 0xC480, bottom = 0x4480, top = 0xC400;
            int offset = 0;
            for (const auto limit : {right, left, bottom, top})
            {
                injector::WriteMemory(limits + offset, limit);
                offset += 0x20;
            }
        }
        engine = Absolute(map + 4, map + 0x18);
        mapLimitHook = safetymips::create_mid<&LimitMap>(mapLimit);
        bordersHook = safetymips::create_inline_game(borders, DrawBorders);
        handHook = safetymips::create_inline_game(cursor, DrawHand);
        spriteHook = safetymips::create_mid<&DrawSprite>(sprite);
        mapHook = safetymips::create_inline_game(map, DrawMap);
        lineHook = safetymips::create_inline_game(line, DrawLine);
        triangleHook = safetymips::create_inline_game(triangle, DrawTriangle);
        primitiveHook = safetymips::create_inline_game(primitive, DrawPrimitive);
        indexedHook = safetymips::create_inline_game(indexed, DrawIndexed);
        return true;
    }
} // namespace shsm
