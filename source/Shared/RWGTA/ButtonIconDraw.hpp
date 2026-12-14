#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Button pictures at the size of a line of text. The atlases' cells are 64 pixels high and the pictures are drawn at
// 10 to 60 pixels: filtered from the full size, the labels of the keys would lose whole strokes on small screens. Each
// atlas is therefore also kept at half and at quarter size. A picture is drawn on whole pixels, from the smallest atlas
// that is still half as large again as the picture: from one of nearly its own size it would blur.
namespace RWGTA::ButtonIcons
{
    constexpr int AtlasLevels = 3;
    constexpr int CellHeight = 64;

    inline int AtlasLevel(float height)
    {
        int level = 0;
        while (level + 1 < AtlasLevels && float(CellHeight >> (level + 1)) >= height * 1.5f)
            ++level;
        return level;
    }

    // The atlas (BGRA rows) at half its size. The colours are weighted by their alpha, so that the colour of
    // transparent pixels doesn't darken the edges.
    inline std::vector<uint8_t> HalfSize(const std::vector<uint8_t>& pixels, int width, int height)
    {
        std::vector<uint8_t> half(size_t(width / 2) * (height / 2) * 4);
        for (int y = 0; y < height / 2; ++y)
        {
            for (int x = 0; x < width / 2; ++x)
            {
                auto p = pixels.data() + (size_t(y) * 2 * width + size_t(x) * 2) * 4;
                const uint8_t* four[] = { p, p + 4, p + width * 4, p + width * 4 + 4 };
                int alpha = 0;
                int color[3] = {};
                for (auto q : four)
                {
                    alpha += q[3];
                    for (int c = 0; c < 3; ++c)
                        color[c] += q[c] * q[3];
                }
                auto out = half.data() + (size_t(y) * (width / 2) + x) * 4;
                for (int c = 0; c < 3; ++c)
                    out[c] = alpha ? uint8_t((color[c] + alpha / 2) / alpha) : 0;
                out[3] = uint8_t((alpha + 2) / 4);
            }
        }
        return half;
    }

    struct PictureRect
    {
        float left, top, right, bottom;
    };

    // A picture of this height around a line's centre, on whole pixels. Direct3D 8 and 9 have the pixels' centres at
    // whole coordinates, so the edges lie half a pixel before them.
    inline PictureRect PlacePicture(float centerX, float centerY, float height, float aspect)
    {
        height = std::max(1.0f, std::round(height));
        const float width = std::max(1.0f, std::round(height * aspect));
        const float left = std::round(centerX - width * 0.5f) - 0.5f;
        const float top = std::round(centerY - height * 0.5f) - 0.5f;
        return { left, top, left + width, top + height };
    }
}
