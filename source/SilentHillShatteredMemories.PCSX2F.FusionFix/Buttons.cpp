#include "Game.hpp"
#include "../Shared/Console/RenderWareButtons.hpp"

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
        };

        // The buttons within lines of text.
        constexpr char sheet[] = "Font_EUR";
        constexpr Place places[] = {
            {0, 38, 20, 20, Button::Square}, {30, 30, 20, 20, Button::Circle}, {85, 29, 20, 20, Button::Cross},
            {116, 26, 27, 16, Button::R1}, {147, 0, 29, 22, Button::Start}, {177, 0, 26, 24, Button::R2},
            {204, 0, 26, 24, Button::L2}, {203, 25, 27, 16, Button::L1}, {231, 0, 20, 20, Button::Cross},
            {231, 21, 20, 20, Button::Circle}, {203, 42, 20, 20, Button::Triangle}, {224, 42, 20, 20, Button::Square},
        };
        // The keys of the phone Harry holds.
        constexpr Key keys[] = {{65, 79, 68, Button::Cross}, {65, 218, 219, Button::Circle}};

        // Pictures with a palette are kept in the order the graphics memory has.
        uint8_t& Pixel(const Raster& raster, unsigned x, unsigned y)
        {
            const unsigned block = (y & ~15u) * raster.width + (x & ~15u) * 2;
            const unsigned swap = (((y + 2) >> 2) & 1) * 4, line = (((y & ~3u) >> 1) + (y & 1)) & 7;
            return raster.pixels[block + line * raster.width * 2 + ((x + swap) & 7) * 4 + ((y >> 1) & 1) + ((x >> 2) & 2)];
        }
        const uint8_t* PaletteColor(const Raster& raster, unsigned index)
        {
            return raster.palette + ((index & ~0x18u) | ((index & 8) << 1) | ((index & 16) >> 1)) * 4;
        }
        uint32_t Read(const Raster& raster, unsigned x, unsigned y)
        {
            uint32_t color;
            std::memcpy(&color, PaletteColor(raster, Pixel(raster, x, y)), sizeof(color));
            return color;
        }
        struct PhonePixels
        {
            static constexpr unsigned colors = 256;
            const Raster& raster;
            unsigned get(unsigned x, unsigned y) const { return Pixel(raster, x, y); }
            void put(unsigned x, unsigned y, unsigned index) { Pixel(raster, x, y) = uint8_t(index); }
            const uint8_t* color(unsigned index) const { return PaletteColor(raster, index); }
        };

        struct
        {
            pcsx2::GameFunction<Raster*(int, int, int, int)> create;
            pcsx2::GameFunction<uint8_t*(Raster*, int, int)> lock;
            pcsx2::GameFunction<Raster*(Raster*)> unlock;
            pcsx2::GameFunction<int(Raster*)> destroy;
        } engine;
        int family;

        safetymips::GameInline<Texture*(const char*, int)> find;
        Texture* Find(const char* name, int reference)
        {
            Texture* const texture = find.call(name, reference);
            if (texture && !std::strcmp(texture->name, sheet))
                ReplaceSheet(texture, places, family, 128, engine, Read);
            else
                Replace(texture, pictures, family, 128, engine);
            return texture;
        }

        // The game looks the phone up once, when it loads Harry.
        pcsx2::GameCallback<Texture*(uintptr_t, const char*)> phoneCallback;
        injector::hook_back<Texture*(uintptr_t, const char*)> findPhone;
        Texture* FindPhone(uintptr_t dictionary, const char* name)
        {
            Texture* const texture = findPhone.fun(dictionary, name);
            if (texture && texture->raster->depth == 8)
            {
                PhonePixels pixels{*texture->raster};
                for (const auto& key : keys)
                    PaintKey(pixels, key, family);
            }
            return texture;
        }
    } // namespace

    bool InstallButtons(int setting)
    {
        family = Family(setting);
        if (family < 0)
            return true;
        const auto create = pattern.get(0, "90 FF BD 27 ? ? 02 3C ? ? 42 8C 40 00 B2 7F", 0);
        const auto lock = pattern.get(0, "FF 00 A3 30 E0 FF BD 27 ? ? 05 3C", 0);
        const auto unlock = pattern.get(0, "E0 FF BD 27 ? ? 03 3C 10 00 B0 7F 2D 30 00 00 2D 80 80 00 ? ? 62 8C 00 00 BF FF 2D 28 00 02 09 F8 40 00 2D 20 00 00 2D 10 00 02", 0);
        const auto destroy = pattern.get(0, "D0 FF BD 27 10 00 B1 7F 2D 88 80 00 20 00 B0 7F ? ? 04 3C 00 00 BF FF 2D 28 20 02", 0);
        const auto lookup = pattern.get(0, "D0 FF BD 27 00 00 A4 AF 20 00 B0 7F", 0);
        const auto phone = pattern.get(0, "2D 20 00 02 ? ? ? ? 2D 28 60 02 2D 88 40 00 2D 20 00 02 ? ? 02 3C", 4);
        if (!create || !lock || !unlock || !destroy || !lookup || !phone)
            return false;
        engine.create.bind(create);
        engine.lock.bind(lock);
        engine.unlock.bind(unlock);
        engine.destroy.bind(destroy);
        if (phoneCallback.bind(FindPhone) != PCSX2_HOOK_OK)
            return false;
        findPhone.fun = injector::MakeCALL(phone, phoneCallback.address()).get();
        find = safetymips::create_inline_game(lookup, Find);
        return true;
    }
} // namespace shsm
