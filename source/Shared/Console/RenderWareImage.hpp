#pragma once
#include "Viewport.hpp"
#include <cstdint>

// Brings a picture a RenderWare game has read from a file into proportion,
// for pictures that are put on the whole screen as they are.
namespace console::rwimage
{
    struct Image
    {
        int flags, width, height, depth, stride;
        uint8_t* pixels;
    };

    // Shrinks a row or a column around its middle. What is read lies further
    // out than what is written, so it is done from the middle outwards.
    inline void Shrink(uint8_t* pixels, int count, int step, int channels, float scale)
    {
        const float middle = (count - 1) * 0.5f;
        const auto sample = [&](int i)
        {
            const float from = middle + (i - middle) / scale;
            uint8_t* const to = pixels + i * step;
            const int first = int(from);
            const bool outside = from < 0.0f || first >= count - 1;
            const float part = from - first;
            for (int c = 0; c < channels; ++c)
                if (c == 3)
                    to[c] = 255;
                else
                    to[c] = outside ? 0 : uint8_t(pixels[first * step + c] * (1.0f - part) + pixels[(first + 1) * step + c] * part);
        };
        for (int i = count / 2; i < count; ++i)
            sample(i);
        for (int i = count / 2 - 1; i >= 0; --i)
            sample(i);
    }

    inline void Fit(Image& image, const Transform& layout)
    {
        const int channels = image.depth / 8;
        if (channels < 3)
            return;
        if (layout.scaleX < 1.0f)
            for (int y = 0; y < image.height; ++y)
                Shrink(image.pixels + y * image.stride, image.width, channels, channels, layout.scaleX);
        if (layout.scaleY < 1.0f)
            for (int x = 0; x < image.width; ++x)
                Shrink(image.pixels + x * channels, image.height, image.stride, channels, layout.scaleY);
    }
} // namespace console::rwimage
