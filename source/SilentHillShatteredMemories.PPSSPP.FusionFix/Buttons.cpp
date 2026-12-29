#include "Game.hpp"
#include "Shared/Console/RenderWareButtons.hpp"

namespace shsm
{
    namespace
    {
        using namespace console::rwbuttons;
        using Button = console::padbuttons::Button;

        constexpr Picture pictures[] = {
            {"UI_X", Button::Cross}, {"UI_Square", Button::Square},
            {"UI_GestureCross", Button::Cross}, {"UI_GestureCircle", Button::Circle},
            {"UI_GestureSquare", Button::Square}, {"UI_GestureTriangle", Button::Triangle},
            {"UI_ButtonX", Button::Cross}, {"UI_ButtonCircle", Button::Circle},
            {"UI_ButtonSquare", Button::Square}, {"UI_ButtonTriangle", Button::Triangle},
        };

        // The buttons within lines of text.
        constexpr char sheet[] = "Font_EUR";
        constexpr Place places[] = {
            {120, 3, 35, 18, Button::Start}, {234, 3, 20, 15, Button::R1}, {120, 22, 17, 17, Button::Cross},
            {138, 22, 17, 17, Button::Circle}, {156, 25, 17, 17, Button::Cross}, {183, 22, 20, 16, Button::L1},
            {204, 22, 20, 16, Button::L1}, {234, 22, 20, 15, Button::R1}, {0, 30, 17, 17, Button::Circle},
            {18, 30, 17, 17, Button::Square}, {36, 30, 17, 17, Button::Triangle}, {54, 30, 17, 17, Button::Square},
        };
        // The keys of the phone Harry holds.
        constexpr Key keys[] = {{65, 79, 68, Button::Cross}, {65, 218, 219, Button::Circle}};

        // Pictures are kept in blocks of 16 by 8 bytes.
        uint32_t Read(const Raster& raster, unsigned x, unsigned y)
        {
            const unsigned index = raster.pixels[(y & ~7u) * raster.stride + (x & ~15u) * 8 + (y & 7) * 16 + (x & 15)];
            uint32_t color;
            std::memcpy(&color, raster.palette + index * 4, sizeof(color));
            return color;
        }

        // The phone has 16 colors, two pixels in a byte.
        struct PhonePixels
        {
            static constexpr unsigned colors = 16;
            const Raster& raster;
            uint8_t& pair(unsigned x, unsigned y)
            {
                const unsigned at = x / 2;
                return raster.pixels[(y & ~7u) * raster.stride + (at & ~15u) * 8 + (y & 7) * 16 + (at & 15)];
            }
            unsigned get(unsigned x, unsigned y) { return x & 1 ? pair(x, y) >> 4 : pair(x, y) & 15; }
            void put(unsigned x, unsigned y, unsigned index)
            {
                auto& both = pair(x, y);
                both = uint8_t(x & 1 ? (both & 15) | index << 4 : (both & 0xF0) | index);
            }
            const uint8_t* color(unsigned index) const { return raster.palette + index * 4; }
        };

        struct
        {
            injector::game_fn<Raster*(int, int, int, int)> create;
            injector::game_fn<uint8_t*(Raster*, int, int)> lock;
            injector::game_fn<Raster*(Raster*)> unlock;
            injector::game_fn<int(Raster*)> destroy;
        } engine;
        int family;

        SafetyMipsInline findHook;
        injector::hook_back<Texture*(const char*, int)> find;
        Texture* Find(const char* name, int reference)
        {
            Texture* const texture = find.fun(name, reference);
            if (texture && !std::strcmp(texture->name, sheet))
                ReplaceSheet(texture, places, family, 255, engine, Read);
            else
                Replace(texture, pictures, family, 255, engine);
            return texture;
        }

        // The game looks the phone up once, when it loads Harry.
        injector::hook_back<Texture*(uintptr_t, const char*)> findPhone;
        Texture* FindPhone(uintptr_t dictionary, const char* name)
        {
            Texture* const texture = findPhone.fun(dictionary, name);
            if (texture && texture->raster->depth == 4)
            {
                PhonePixels pixels{*texture->raster};
                for (const auto& key : keys)
                    PaintKey(pixels, key, family);
            }
            return texture;
        }
    } // namespace

    void InstallButtons()
    {
        family = Family(gamepadIcons);
        if (family < 0)
            return;
        engine.create = reinterpret_cast<decltype(engine.create)::pointer>(sites::createRaster);
        engine.lock = reinterpret_cast<decltype(engine.lock)::pointer>(sites::lockRaster);
        engine.unlock = reinterpret_cast<decltype(engine.unlock)::pointer>(sites::unlockRaster);
        engine.destroy = reinterpret_cast<decltype(engine.destroy)::pointer>(sites::destroyRaster);
        findHook = safetymips::create_inline(sites::findTexture, Find);
        findPhone.fun = injector::MakeCALL(sites::findPhone, FindPhone).get();
        find.fun = findHook.original<decltype(find.fun)>();
    }
} // namespace shsm
