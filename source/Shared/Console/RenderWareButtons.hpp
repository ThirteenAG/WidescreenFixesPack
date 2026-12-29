#pragma once
#include "PadButtonArtwork.hpp"
#include <cstring>

// Controller button pictures for RenderWare games that look their textures up
// by name. The artwork is put into the texture a lookup returns, so everything
// that draws it shows the new picture and nothing is done per frame.
namespace console::rwbuttons
{
    struct Raster
    {
        Raster* parent;
        uint8_t *pixels, *palette;
        int width, height, depth, stride;
    };
    struct Texture
    {
        Raster* raster;
        void* dictionary;
        Texture *next, *previous;
        char name[32], mask[32];
    };
    struct Picture
    {
        const char* name;
        padbuttons::Button button;
    };

    // A button's place in a picture that holds several of them.
    struct Place
    {
        uint8_t x, y, width, height;
        padbuttons::Button button;
    };

    // MAIN.GamepadIcons: 0 and 1 Xbox, 2 the game's own, 3 Nintendo.
    inline int Family(int setting)
    {
        return setting == 2 ? -1 : int(setting == 3 ? padbuttons::Family::Nintendo : padbuttons::Family::Xbox);
    }

    // A color of the artwork, with alpha up to 128.
    inline const uint8_t* Color(const uint8_t* artwork, unsigned x, unsigned y)
    {
        constexpr unsigned size = padbuttons::size;
        // The palette is stored in blocks: bits 3 and 4 of the index change places.
        const unsigned index = artwork[y * size + x];
        return artwork + size * size + ((index & ~0x18u) | ((index & 8) << 1) | ((index & 16) >> 1)) * 4;
    }

    // `opaque` is the console's full alpha, 128 or 255.
    inline void Paint(Raster& raster, const uint8_t* artwork, unsigned opaque)
    {
        constexpr unsigned size = padbuttons::size;
        for (unsigned y = 0; y < size; ++y)
        {
            auto line = raster.pixels + y * raster.stride;
            for (unsigned x = 0; x < size; ++x, line += 4)
            {
                const uint8_t* const color = Color(artwork, x, y);
                std::memcpy(line, color, 3);
                line[3] = uint8_t(color[3] * opaque / 128);
            }
        }
    }

    // Engine: create(width, height, depth, format), lock(raster, level, mode), unlock(raster), destroy(raster).
    template <class Engine, unsigned count>
    void Replace(Texture* texture, const Picture (&pictures)[count], int family, unsigned opaque, Engine& engine)
    {
        constexpr int size = padbuttons::size, format = 0x504 /*texture, 8888*/, write = 5 /*write, keep nothing*/;
        if (!texture || family < 0 || std::strncmp(texture->name, "UI_", 3))
            return;
        for (const auto& picture : pictures)
        {
            if (std::strcmp(texture->name, picture.name))
                continue;
            // Already done at an earlier lookup.
            if (texture->raster->width == size)
                return;
            Raster* const raster = engine.create(size, size, 32, format);
            if (!raster)
                return;
            if (!engine.lock(raster, 0, write))
            {
                engine.destroy(raster);
                return;
            }
            Paint(*raster, padbuttons::artwork[family][unsigned(picture.button)], opaque);
            engine.unlock(raster);
            engine.destroy(texture->raster);
            texture->raster = raster;
            return;
        }
    }

    // Draws the artwork as large as it fits into its place.
    inline void Paint(Raster& raster, const Place& place, const uint8_t* artwork, unsigned opaque)
    {
        constexpr unsigned size = padbuttons::size;
        unsigned left = size, top = size, right = 0, bottom = 0;
        for (unsigned y = 0; y < size; ++y)
            for (unsigned x = 0; x < size; ++x)
                if (Color(artwork, x, y)[3] >= 16)
                {
                    left = x < left ? x : left;
                    right = x >= right ? x + 1 : right;
                    top = y < top ? y : top;
                    bottom = y + 1;
                }
        if (left >= right)
            return;
        const float width = float(right - left), height = float(bottom - top);
        const float across = width / place.width, down = height / place.height, step = across > down ? across : down;
        const float firstX = left + (width - place.width * step) * 0.5f, firstY = top + (height - place.height * step) * 0.5f;
        constexpr int samples = 4;
        for (unsigned y = 0; y < place.height; ++y)
        {
            auto pixel = raster.pixels + (place.y + y) * raster.stride + place.x * 4;
            for (unsigned x = 0; x < place.width; ++x, pixel += 4)
            {
                unsigned sum[4] = {};
                for (int sample = 0; sample < samples * samples; ++sample)
                {
                    const int u = int(firstX + (x + (sample % samples + 0.5f) / samples) * step);
                    const int v = int(firstY + (y + (sample / samples + 0.5f) / samples) * step);
                    if (u < int(left) || v < int(top) || u >= int(right) || v >= int(bottom))
                        continue;
                    const uint8_t* const color = Color(artwork, u, v);
                    for (int i = 0; i < 3; ++i)
                        sum[i] += color[i] * color[3];
                    sum[3] += color[3];
                }
                for (int i = 0; i < 3; ++i)
                    pixel[i] = uint8_t(sum[3] ? sum[i] / sum[3] : 0);
                pixel[3] = uint8_t(sum[3] * opaque / (128 * samples * samples));
            }
        }
    }

    // A picture that holds several buttons. `read(raster, x, y)` returns a color
    // of the original, which stays outside of the places.
    template <class Engine, class Read, unsigned count>
    void ReplaceSheet(Texture* texture, const Place (&places)[count], int family, unsigned opaque, Engine& engine, Read read)
    {
        constexpr int format = 0x504, write = 5;
        if (family < 0 || texture->raster->depth == 32)
            return;
        Raster& original = *texture->raster;
        Raster* const raster = engine.create(original.width, original.height, 32, format);
        if (!raster)
            return;
        if (!engine.lock(raster, 0, write))
        {
            engine.destroy(raster);
            return;
        }
        for (int y = 0; y < original.height; ++y)
            for (int x = 0; x < original.width; ++x)
            {
                const uint32_t color = read(original, x, y);
                std::memcpy(raster->pixels + y * raster->stride + x * 4, &color, 4);
            }
        for (const auto& place : places)
            Paint(*raster, place, padbuttons::artwork[family][unsigned(place.button)], opaque);
        engine.unlock(raster);
        engine.destroy(&original);
        texture->raster = raster;
    }

    // A round key drawn on a model, with the button's symbol inside a glowing ring.
    // `x` and `y` are its middle; the symbol gives way to the letter of the same button.
    struct Key
    {
        uint8_t x, y, plain; // `plain` is a row that shows the key's surface in the middle
        padbuttons::Button button;
    };

    // Pixels: get(x, y), put(x, y, index) and color(index) of a picture with a palette.
    template <class Pixels>
    void PaintKey(Pixels& pixels, const Key& key, int family)
    {
        // The picture lies on its side: the letter's top is at the right, and a pixel
        // is about twice as wide as it is high once it is on the model.
        constexpr int width = 12, height = 9;
        constexpr float insideX = 6.7f, insideY = 13.0f;
        static constexpr char letters[2][height][width + 1] = {
            {".....##.....", "....####....", "...o#oo#o...", "...##..##...", "..o#....#o..", "..########..", ".o#o....o#o.", ".##......##.", "##o......o##"},
            {"##########..", "##......o##.", "##.......##.", "##......o##.", "##########..", "##......o##.", "##.......o##", "##......o##.", "##########.."}};
        const auto nearest = [&pixels](int red, int green, int blue)
        {
            unsigned best = 0;
            int distance = 0x7FFFFFFF;
            for (unsigned i = 0; i < pixels.colors; ++i)
            {
                const uint8_t* const color = pixels.color(i);
                const int r = color[0] - red, g = color[1] - green, b = color[2] - blue, d = r * r + g * g + b * b;
                if (d < distance)
                {
                    distance = d;
                    best = i;
                }
            }
            return best;
        };
        const unsigned bright = nearest(31, 196, 222), dim = nearest(35, 138, 158), surface = pixels.get(key.x, key.plain);
        // The two layouts have A and B the other way around.
        const bool nintendo = family == int(padbuttons::Family::Nintendo);
        const auto& letter = letters[(key.button == padbuttons::Button::Circle) != nintendo];
        for (int y = -int(insideY); y <= int(insideY); ++y)
            for (int x = -int(insideX); x <= int(insideX); ++x)
            {
                if (x * x / (insideX * insideX) + y * y / (insideY * insideY) > 1.0f)
                    continue;
                const int column = y + width / 2, row = height / 2 - x;
                const char dot = column >= 0 && column < width && row >= 0 && row < height ? letter[row][column] : '.';
                pixels.put(key.x + x, key.y + y, dot == '#' ? bright : dot == 'o' ? dim : surface);
            }
    }
} // namespace console::rwbuttons
