#pragma once
#include "Shared/Console/PadButtonArtwork.hpp"
#include "Shared/Console/PCButtonArtwork.hpp"

namespace sa::icons
{
    namespace pad = console::padbuttons;
    using Draw = void(void*, const console::Rect*, const uint32_t*);
    inline pcsx2::GameFunction<Draw> draw;
    inline pcsx2::GameCallback<Draw> hook;
    inline int family{};
    inline bool installed{};
    inline bool drawing{};
    inline float widthScale = 1.0f;
    inline SafetyMipsMid advance;

    inline void AdvanceButton(SafetyMipsContext& registers)
    {
        // RenderFontBuffer advances past a button using its height and
        // an extra gap. Both must follow the corrected glyph width.
        registers.f1 = float(registers.f1) * widthScale;
        registers.f2 = float(registers.f2) * widthScale;
    }

    struct alignas(64) Picture
    {
        uint8_t upload[0x930];
        uint32_t raster[36];
        uint32_t texture[22];
        uint32_t* sprite;
        const uint8_t* artwork;
    };
    inline Picture pictures[14]{};
    inline Picture faceButtons[4]{};

    inline unsigned Pixel(unsigned x, unsigned y)
    {
        const unsigned block = (y & 16) * 32 + (x & 16) * 2;
        const unsigned line = (((y & ~3u) / 2 + (y & 1)) & 7) * 64;
        const unsigned column = ((x + (((y + 2) & 4) ? 4 : 0)) & 7) * 4;
        return block + line + column + ((y >> 1) & 1) + ((x >> 2) & 2);
    }

    inline bool Prepare(Picture& image, const uint8_t* data, unsigned width, unsigned content)
    {
        if (image.artwork == data)
            return true;
        // The native cross sprite supplies the GS upload layout for a 32x32 indexed raster.
        const auto texture = *reinterpret_cast<const uint32_t* const*>(0x7C2F14);
        if (!texture || !texture[0])
            return false;
        const auto raster = reinterpret_cast<const uint32_t*>(texture[0]);
        if (raster[3] != 32 || raster[4] != 32 || raster[5] != 8 || raster[1] != raster[9] + 0xE0 ||
            raster[2] != raster[1] + 0x450)
            return false;
        const auto source = reinterpret_cast<const uint32_t*>(raster[9]);
        if (source[1] != raster[9] + 0x90 || source[17] != source[1] || source[33] != raster[9] + 0x4E0)
            return false;

        std::memcpy(image.texture, texture, sizeof(image.texture));
        std::memcpy(image.raster, raster, sizeof(image.raster));
        std::memcpy(image.upload, source, 0xE0);
        std::memcpy(image.upload + 0x4E0, reinterpret_cast<const uint8_t*>(source) + 0x4E0, 0x50);
        auto* packet = reinterpret_cast<uint32_t*>(image.upload);
        const auto base = reinterpret_cast<uintptr_t>(packet);
        packet[1] = packet[17] = base + 0x90;
        packet[33] = base + 0x4E0;
        image.raster[0] = reinterpret_cast<uintptr_t>(image.raster);
        image.raster[1] = base + 0xE0;
        image.raster[2] = base + 0x530;
        image.raster[9] = base;
        // The last word belongs to the GS texture cache. A copied reference
        // can point at the previous icon after a device or family change.
        image.raster[35] = 0;
        image.texture[0] = image.raster[0];
        image.sprite = image.texture;
        for (unsigned y = 0; y < 32; ++y)
            for (unsigned x = 0; x < 32; ++x)
                image.upload[0xE0 + Pixel(x, y)] = data[(y * 2 + 1) * width + (x * content + content / 2) / 32];
        std::memcpy(image.upload + 0x530, data + width * 64, 1024);
        image.artwork = data;
        return true;
    }

    inline unsigned Key(unsigned index)
    {
        using namespace console::stories;
        if (*reinterpret_cast<const uint8_t*>(0x700508))
        {
            constexpr unsigned keys[] = { code::enter, code::back, 0, code::back, code::up, code::down, code::left, code::right };
            return index < 8 ? keys[index] : 0;
        }
        constexpr Action foot[] = { Sprint, Attack, Jump, EnterVehicle, NextRadio, PrevRadio, Left, Right,
            Phone, PrevWeapon, Crouch, Aim, NextWeapon, LookBehind };
        constexpr Action vehicle[] = { Accelerate, VehicleFire, Brake, EnterVehicle, NextRadio, PrevRadio, SteerLeft, SteerRight,
            VehicleFire, LookLeft, Horn, Handbrake, LookRight, Mission };
        return controls::bindings.primary(controls::drivingNow ? vehicle[index] : foot[index]);
    }

    inline void DrawDiagram()
    {
        if (!installed || family == 2)
            return;

        // The pad diagram has its own baked-in face symbols. Keep the
        // native leader lines and draw the selected pad over those symbols.
        constexpr pad::Button buttons[] = {
            pad::Button::Cross, pad::Button::Circle, pad::Button::Square, pad::Button::Triangle
        };
        constexpr float x[] = { 381.0f, 397.0f, 365.0f, 381.0f };
        constexpr float y[] = { 283.0f, 267.0f, 267.0f, 251.0f };
        constexpr uint32_t white = 0xFFFFFFFF;
        for (unsigned i = 0; i < 4; ++i)
        {
            const auto* data = pad::artwork[family == 3 ? 1 : 0][unsigned(buttons[i])];
            if (Prepare(faceButtons[i], data, 64, 64))
            {
                const console::Rect rect{ x[i] - 10, y[i] + 9.5f, x[i] + 10, y[i] - 9.5f };
                draw(&faceButtons[i].sprite, &rect, &white);
            }
        }
    }

    inline void DrawButton(void* sprite, const console::Rect* rect, const uint32_t* color)
    {
        constexpr pad::Button buttons[] = {
            pad::Button::Cross, pad::Button::Circle, pad::Button::Square, pad::Button::Triangle,
            pad::Button::Up, pad::Button::Down, pad::Button::Left, pad::Button::Right,
            pad::Button::L1, pad::Button::L2, pad::Button::L3, pad::Button::R1, pad::Button::R2, pad::Button::R3
        };
        const unsigned index = (reinterpret_cast<uintptr_t>(sprite) - 0x7C2F14) / 4;
        if (index >= 14)
            return draw(sprite, rect, color);

        auto& image = pictures[index];
        if (controls::keyboard && controls::usingKeys)
        {
            const auto* key = console::pcbuttons::Find(Key(index));
            if (key && Prepare(image, key->data, key->width, key->contentWidth))
                sprite = &image.sprite;
        }
        else if (family != 2)
        {
            const auto* data = pad::artwork[family == 3 ? 1 : 0][unsigned(buttons[index])];
            if (Prepare(image, data, 64, 64))
                sprite = &image.sprite;
        }
        // PrintChar uses the line's height for both axes. The font has
        // already positioned the cursor and scaled the line vertically.
        auto glyph = *rect;
        glyph.right = glyph.left + (glyph.right - glyph.left) * widthScale;
        drawing = true;
        draw(sprite, &glyph, color);
        drawing = false;
    }
}
