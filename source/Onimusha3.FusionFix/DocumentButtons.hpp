#pragma once

#include <d3d9.h>
#include <algorithm>
#include <vector>
#include "../Shared/Console/PadButtonArtwork.hpp"
#include "../Shared/Console/PCButtonArtwork.hpp"

namespace OnimushaDocuments
{
    struct Button
    {
        int16_t x, y;
        char action;
    };

    struct Page
    {
        uint32_t hash;
        std::initializer_list<Button> buttons;
        int stickText = 0;
        RECT erase{};
    };

    // The localised JPEGs have the controls printed on them. Positions are in the original 512 x 448 image.
    inline const Page Pages[] =
    {
        // tokuten
        { 0xC4F20050, { { 379, 88, 'X' }, { 185, 89, 'R' }, { 228, 89, 'A' }, { 335, 89, 'R' }, { 420, 132, 'B' } } },
        { 0x5577D1DA, { { 468, 91, 'X' }, { 181, 92, 'R' }, { 299, 92, 'A' }, { 351, 92, 'R' }, { 470, 138, 'B' } } },
        { 0xF0321256, { { 272, 81, 'A' }, { 427, 81, 'X' }, { 230, 82, 'R' }, { 386, 82, 'R' }, { 245, 124, 'B' } } },
        { 0xF243A035, { { 333, 92, 'A' }, { 241, 93, 'R' }, { 125, 115, 'X' }, { 33, 116, 'R' }, { 264, 140, 'B' } } },
        { 0x08ABB517, { { 466, 89, 'X' }, { 198, 90, 'R' }, { 312, 90, 'A' }, { 354, 90, 'R' }, { 438, 136, 'B' } } },
        { 0x78F8BA7A, { { 64, 90, 'R' }, { 108, 90, 'A' }, { 307, 90, 'X' }, { 266, 91, 'R' }, { 183, 144, 'B' } } },
        // monjo30
        { 0xFDDCB11B, { { 265, 201, 'R' } } },
        { 0x8526E96E, { { 243, 177, 'R' } } },
        { 0xB3CD8C8B, { { 170, 186, 'R' } } },
        { 0xFB5DF571, { { 223, 188, 'R' } } },
        { 0xDC84137C, { { 298, 191, 'R' } } },
        { 0xB8FAA03F, { { 351, 80, 'R' } } },
        { 0xBAD1D125, { { 56, 148, 'R' } } },
        { 0xB76FA91B, { { 83, 203, 'R' } } },
        { 0xB14B018B, { { 87, 204, 'R' } } },
        // monjo31
        { 0x902751F7, { { 147, 205, 'L' }, { 154, 246, 'L' } } },
        { 0x5B916791, { { 240, 190, 'L' }, { 239, 260, 'L' } } },
        { 0xDD12B507, { { 140, 180, 'L' }, { 157, 248, 'L' } } },
        { 0x73C4D622, { { 315, 198, 'L' }, { 199, 264, 'L' } } },
        { 0x2622130B, { { 279, 187, 'L' }, { 209, 252, 'L' } } },
        { 0xE551C5C5, { { 254, 80, 'L' }, { 327, 80, 'L' } } },
        { 0xC5373815, { { 48, 165, 'L' }, { 327, 203, 'L' } } },
        { 0x2C260E11, { { 82, 202, 'L' }, { 280, 226, 'L' } } },
        { 0xB421912F, { { 87, 203, 'L' }, { 285, 227, 'L' } } },
        // monjo32
        { 0xB932DCEA, { { 168, 178, 'L' }, { 162, 228, 'X' }, { 316, 345, 'L' } } },
        { 0x85FCCD36, { { 220, 189, 'L' }, { 216, 244, 'X' }, { 124, 341, 'L' } } },
        { 0xBB94E75A, { { 90, 197, 'L' }, { 363, 250, 'X' }, { 396, 342, 'L' } } },
        { 0x9F76E8B5, { { 197, 197, 'L' }, { 194, 250, 'X' }, { 187, 362, 'L' } } },
        { 0x795466DB, { { 188, 218, 'L' }, { 185, 258, 'X' }, { 299, 350, 'L' } } },
        { 0xBC1CC57E, { { 222, 78, 'X' }, { 305, 80, 'L' }, { 123, 210, 'L' } } },
        { 0xFB9A5C61, { { 90, 171, 'L' }, { 88, 252, 'X' }, { 188, 345, 'L' } } },
        { 0x51E55022, { { 280, 202, 'L' }, { 290, 274, 'X' }, { 262, 346, 'L' } } },
        { 0x3642D2FD, { { 284, 203, 'L' }, { 294, 275, 'X' }, { 266, 347, 'L' } } },
        // monjo33
        { 0xDBDB508C, { { 174, 219, 'X' } } },
        { 0x690BB37F, { { 245, 227, 'X' } } },
        { 0x8E953E04, { { 264, 184, 'X' } } },
        { 0xBA63FC06, { { 208, 222, 'X' } } },
        { 0xA991FFAF, { { 173, 212, 'X' } } },
        { 0xC115E553, { { 289, 286, 'X' } } },
        { 0xF70D5848, { { 276, 185, 'X' } } },
        { 0xC2D8E358, { { 272, 202, 'X' } } },
        { 0x32C970F9, { { 276, 203, 'X' } } },
        // monjo34
        { 0xBE99A272, { { 174, 198, 'X' }, { 175, 287, 'X' } } },
        { 0xE783D289, { { 201, 196, 'X' }, { 201, 292, 'X' } } },
        { 0xEEF5C362, { { 78, 206, 'X' }, { 80, 271, 'X' } } },
        { 0xB061B328, { { 191, 184, 'X' }, { 191, 272, 'X' } } },
        { 0xD611EDB6, { { 171, 198, 'X' }, { 170, 286, 'X' } } },
        { 0x2B22B39C, { { 208, 79, 'X' }, { 304, 247, 'X' } } },
        { 0xDF7BF57A, { { 178, 172, 'X' }, { 61, 264, 'X' } } },
        { 0x822D2653, { { 146, 226, 'X' }, { 74, 298, 'X' } } },
        { 0x8F4D3049, { { 150, 227, 'X' }, { 78, 299, 'X' } } },
        // monjo35
        { 0x2EEF96B2, { { 146, 168, 'X' }, { 377, 169, 'R' }, { 295, 219, 'R' }, { 147, 244, 'X' } } },
        { 0x58E5934F, { { 269, 163, 'X' }, { 108, 192, 'R' }, { 373, 218, 'R' }, { 125, 245, 'X' } } },
        { 0xB3146581, { { 138, 129, 'X' }, { 386, 130, 'R' }, { 252, 208, 'R' }, { 88, 233, 'X' } } },
        { 0x9533EBA6, { { 307, 155, 'X' }, { 122, 181, 'R' }, { 442, 207, 'R' }, { 209, 232, 'X' } } },
        { 0xEF0B90E9, { { 241, 174, 'X' }, { 181, 202, 'R' }, { 372, 239, 'R' }, { 111, 264, 'X' } } },
        { 0x911718B8, { { 282, 80, 'X' }, { 338, 80, 'X' }, { 365, 84, 'R' }, { 309, 173, 'R' } } },
        { 0x94F0F9EC, { { 42, 130, 'R' }, { 39, 156, 'X' }, { 343, 183, 'X' }, { 153, 185, 'R' } } },
        { 0x4E45DCFB, { { 290, 202, 'X' }, { 136, 203, 'R' }, { 362, 226, 'X' }, { 244, 227, 'R' } } },
        { 0xB0707387, { { 294, 203, 'X' }, { 140, 204, 'R' }, { 366, 227, 'X' }, { 248, 228, 'R' } } },
        // monjo36
        { 0x6E71E968, { { 136, 173, 'A' }, { 54, 199, 'R' }, { 126, 223, 'A' } } },
        { 0x634A48DB, { { 237, 148, 'A' }, { 146, 176, 'R' }, { 249, 229, 'A' } } },
        { 0xDD640EF7, { { 96, 125, 'A' }, { 372, 125, 'R' }, { 96, 205, 'A' } } },
        { 0x5DA5A4DD, { { 172, 191, 'A' }, { 444, 192, 'R' }, { 172, 244, 'A' } } },
        { 0x38545874, { { 164, 168, 'A' }, { 434, 169, 'R' }, { 235, 234, 'A' } } },
        { 0x449DEA9B, { { 269, 80, 'A' }, { 325, 81, 'R' }, { 324, 274, 'A' } } },
        { 0xB101F410, { { 92, 155, 'R' }, { 283, 155, 'A' }, { 88, 209, 'A' } } },
        { 0xF008A6EB, { { 362, 202, 'A' }, { 101, 203, 'R' }, { 74, 250, 'A' } } },
        { 0xEA179BEF, { { 365, 202, 'A' }, { 104, 203, 'R' }, { 77, 250, 'A' } } },
        // monjo37
        { 0xF0ABA1B4, { { 137, 139, 'X' }, { 367, 140, 'R' }, { 289, 190, 'R' }, { 141, 214, 'X' }, { 102, 297, 'X' }, { 237, 297, 'X' }, { 347, 321, 'X' } } },
        { 0xBCA68D08, { { 293, 116, 'X' }, { 153, 141, 'R' }, { 379, 190, 'X' }, { 131, 192, 'R' }, { 152, 276, 'X' }, { 354, 276, 'X' }, { 343, 326, 'X' } } },
        { 0x4405216D, { { 132, 114, 'X' }, { 370, 115, 'R' }, { 338, 163, 'R' }, { 177, 185, 'X' }, { 392, 245, 'X' }, { 92, 268, 'X' }, { 270, 293, 'X' } } },
        { 0x82FC13FA, { { 290, 125, 'X' }, { 103, 151, 'R' }, { 331, 177, 'X' }, { 125, 204, 'R' }, { 100, 286, 'X' }, { 264, 286, 'X' }, { 432, 312, 'X' } } },
        { 0xB16980F9, { { 233, 120, 'X' }, { 174, 148, 'R' }, { 352, 173, 'R' }, { 106, 199, 'X' }, { 206, 282, 'X' }, { 344, 282, 'X' }, { 179, 333, 'X' } } },
        { 0xBECCD25A, { { 308, 79, 'X' }, { 364, 79, 'X' }, { 392, 81, 'R' }, { 213, 120, 'X' }, { 336, 174, 'R' }, { 241, 269, 'X' }, { 185, 280, 'X' } } },
        { 0x50235B47, { { 54, 121, 'R' }, { 52, 146, 'X' }, { 347, 172, 'X' }, { 165, 173, 'R' }, { 90, 260, 'X' }, { 214, 260, 'X' }, { 198, 286, 'X' } } },
        { 0x56ABB301, { { 290, 202, 'X' }, { 136, 203, 'R' }, { 244, 226, 'R' }, { 362, 226, 'X' }, { 290, 297, 'X' }, { 380, 298, 'X' }, { 164, 322, 'X' } } },
        { 0x494B106A, { { 294, 202, 'X' }, { 140, 203, 'R' }, { 248, 226, 'R' }, { 366, 226, 'X' }, { 294, 297, 'X' }, { 384, 298, 'X' }, { 168, 322, 'X' } } },
        // monjo38
        { 0x4E8E8E9E, { { 147, 160, 'X' }, { 377, 161, 'R' }, { 299, 210, 'R' }, { 151, 235, 'X' }, { 367, 298, 'Y' } } },
        { 0xF9060CDE, { { 300, 172, 'X' }, { 160, 197, 'R' }, { 386, 246, 'X' }, { 138, 248, 'R' }, { 137, 332, 'Y' } } },
        { 0x121A5B25, { { 144, 168, 'X' }, { 382, 169, 'R' }, { 350, 217, 'R' }, { 189, 239, 'X' }, { 349, 301, 'Y' } } },
        { 0xAD20AE1A, { { 290, 183, 'X' }, { 103, 209, 'R' }, { 331, 235, 'X' }, { 125, 262, 'R' }, { 174, 349, 'Y' } } },
        { 0x994D44E0, { { 232, 171, 'X' }, { 173, 199, 'R' }, { 351, 224, 'R' }, { 105, 250, 'X' }, { 440, 311, 'Y' } } },
        { 0x6406F1AA, { { 255, 79, 'X' }, { 311, 79, 'X' }, { 339, 81, 'R' }, { 282, 173, 'R' }, { 186, 229, 'Y' } } },
        { 0x1515C751, { { 63, 154, 'R' }, { 61, 179, 'X' }, { 370, 206, 'X' }, { 168, 207, 'R' }, { 244, 271, 'Y' } } },
        { 0x597BEBD1, { { 290, 202, 'X' }, { 136, 203, 'R' }, { 244, 226, 'R' }, { 344, 226, 'X' }, { 237, 298, 'Y' } } },
        { 0x05D23B88, { { 294, 203, 'X' }, { 140, 204, 'R' }, { 248, 227, 'R' }, { 348, 227, 'X' }, { 241, 299, 'Y' } } },
        // monjo39
        { 0x6C3E2811, { { 345, 134, 'X' }, { 288, 181, 'X' }, { 110, 243, 'X' }, { 207, 367, 'X' } } },
        { 0xCA4E886D, { { 450, 125, 'X' }, { 373, 175, 'X' }, { 159, 259, 'X' }, { 265, 377, 'X' } } },
        { 0xAD474705, { { 399, 136, 'X' }, { 244, 187, 'X' }, { 87, 271, 'X' }, { 180, 381, 'X' } } },
        { 0x13739C3C, { { 451, 134, 'X' }, { 380, 186, 'X' }, { 193, 271, 'X' }, { 266, 375, 'X' } } },
        { 0x77895D44, { { 206, 186, 'X' }, { 300, 210, 'X' }, { 267, 273, 'X' }, { 379, 360, 'X' } } },
        { 0xC2F81B56, { { 55, 80, 'X' }, { 167, 80, 'X' }, { 259, 80, 'X' }, { 316, 80, 'X' }, { 372, 221, 'X' } } },
        { 0x4FE54E1D, { { 380, 122, 'X' }, { 271, 151, 'X' }, { 42, 229, 'X' }, { 42, 299, 'X' }, { 42, 403, 'X' } } },
        { 0xE23DDB55, { { 362, 201, 'X' }, { 362, 225, 'X' }, { 272, 297, 'X' }, { 74, 370, 'X' }, { 308, 418, 'X' } } },
        { 0xB11513FC, { { 366, 202, 'X' }, { 366, 226, 'X' }, { 276, 298, 'X' }, { 78, 371, 'X' }, { 312, 419, 'X' } } },
        // monjo70
        { 0x88470F4B, { { 281, 100, 'S' }, { 221, 247, 'R' }, { 152, 269, 'X' }, { 371, 292, 'X' }, { 74, 339, 'X' }, { 149, 392, 'A' }, { 51, 393, 'R' } }, 1 },
        { 0xE273B054, { { 425, 97, 'S' }, { 296, 247, 'R' }, { 252, 267, 'X' }, { 311, 291, 'X' }, { 115, 337, 'X' }, { 210, 392, 'A' }, { 107, 393, 'R' } }, 2 },
        { 0xCA528B94, { { 323, 108, 'S' }, { 313, 240, 'R' }, { 63, 261, 'X' }, { 182, 284, 'X' }, { 225, 307, 'X' }, { 133, 389, 'A' }, { 34, 390, 'R' } }, 3 },
        { 0x487F75AA, { { 411, 97, 'S' }, { 431, 265, 'X' }, { 91, 267, 'R' }, { 87, 311, 'X' }, { 136, 333, 'X' }, { 366, 389, 'A' }, { 246, 390, 'R' } }, 4 },
        { 0x0EA43FED, { { 150, 98, 'S' }, { 389, 244, 'R' }, { 241, 267, 'X' }, { 314, 290, 'X' }, { 365, 313, 'X' }, { 184, 388, 'A' }, { 91, 390, 'R' } }, 5 },
        { 0x55578C94, { { 69, 93, 'R' }, { 244, 93, 'R' }, { 445, 94, 'S' }, { 69, 188, 'A' }, { 188, 286, 'X' }, { 244, 359, 'X' } }, 6 },
        { 0x39132A3C, { { 25, 136, 'S' }, { 218, 280, 'X' }, { 110, 282, 'R' }, { 251, 307, 'X' }, { 93, 402, 'A' }, { 27, 403, 'R' } }, 8 },
        { 0xDDBE3DB6, { { 25, 136, 'S' }, { 218, 280, 'X' }, { 110, 282, 'R' }, { 251, 307, 'X' }, { 93, 402, 'A' }, { 27, 403, 'R' } }, 9 },
        // monjo71
        { 0xEF941F71, { { 149, 101, 'A' }, { 157, 173, 'A' }, { 80, 362, 'R' }, { 207, 387, 'R' } } },
        { 0x6E1677AE, { { 220, 99, 'A' }, { 219, 168, 'A' }, { 124, 364, 'R' }, { 179, 387, 'R' } } },
        { 0x677D20F5, { { 78, 99, 'A' }, { 152, 168, 'A' }, { 47, 367, 'R' }, { 193, 390, 'R' } } },
        { 0x315A844D, { { 189, 95, 'A' }, { 184, 164, 'A' }, { 118, 371, 'R' }, { 268, 393, 'R' } } },
        { 0x0A15B8B6, { { 157, 100, 'A' }, { 155, 169, 'A' }, { 100, 366, 'R' }, { 232, 389, 'R' } } },
        { 0xFA3BEA12, { { 107, 86, 'R' }, { 81, 102, 'R' }, { 359, 227, 'A' }, { 453, 311, 'A' } } },
        { 0x6FC15F86, { { 230, 132, 'A' }, { 334, 184, 'A' }, { 24, 365, 'R' }, { 48, 392, 'R' } } },
        { 0x25949840, { { 230, 132, 'A' }, { 334, 184, 'A' }, { 24, 365, 'R' }, { 48, 392, 'R' } } },
        // Firefly jump has a dedicated button on PC. Remove the second half of the console combination.
        { 0x031C35F1, { { 48, 311, 'J' } }, 0, { 120, 299, 214, 322 } },
        { 0x97E1FC87, { { 131, 331, 'J' } }, 0, { 149, 319, 259, 342 } },
        { 0xD571BE6A, { { 58, 305, 'J' } }, 0, { 136, 293, 238, 316 } },
        { 0xE2EF16E3, { { 111, 315, 'J' } }, 0, { 129, 303, 231, 326 } },
        { 0x59DF1C5E, { { 97, 307, 'J' } }, 0, { 115, 295, 207, 318 } },
        { 0x232D3D2F, { { 159, 96, 'J' } }, 0, { 146, 158, 171, 271 } },
        { 0xEF8B0E62, { { 25, 321, 'J' } }, 0, { 64, 309, 126, 332 } },
        { 0xAC1565FD, { { 25, 321, 'J' } }, 0, { 64, 309, 126, 332 } },
    };

    inline const Page* Find(const uint8_t* data, size_t size)
    {
        if (size < 16384 || data[0] != 0xFF || data[1] != 0xD8)
            return nullptr;

        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < 16384; ++i)
            hash = (hash ^ data[i]) * 16777619u;
        for (const auto& page : Pages)
        {
            if (page.hash == hash)
                return &page;
        }
        return nullptr;
    }

    // The shared key and pad sheets use 64-pixel indexed tiles with a CSM1 palette.
    inline const uint8_t* Artwork(char action, int family)
    {
        using namespace console;
        const auto i = std::string_view("ABXYLRSJ").find(action);
        if (family == 3)
            return pcbuttons::Find("KUJLI5N8"[i])->data;
        using Pad = padbuttons::Button;
        static constexpr Pad buttons[]{ Pad::Cross, Pad::Circle, Pad::Square, Pad::Triangle, Pad::L1, Pad::R1, Pad::L3, Pad::R3 };
        // Nintendo uses the opposite letters at each face position.
        if (family == 2 && i < 4)
            return padbuttons::artwork[0][unsigned(buttons[i ^ 1])];
        return padbuttons::artwork[family == 2][unsigned(buttons[i])];
    }

    struct Canvas
    {
        HDC dc;
        uint32_t* pixels;
        int height;

        int Y(int y) const { return MulDiv(y, height, 448); }

        // Reconstruct exposed paper from both sides of the short axis. Median filtering
        // keeps shadows and descenders on adjoining lines out of the cleared strip.
        void Clear(int left, int top, int right, int bottom) const
        {
            top = Y(top);
            bottom = Y(bottom);
            GdiFlush();
            const bool vertical = bottom - top > right - left && bottom - top > 40;
            const int stride = vertical ? 1 : 512;
            const int step = vertical ? 512 : 1;
            const int size = vertical ? right - left : bottom - top;
            const int length = vertical ? bottom - top : right - left;
            const auto paper = [step](const uint32_t* row)
            {
                uint32_t samples[17];
                for (int i = 0; i < 17; ++i)
                    samples[i] = row[(i - 8) * step] & 0xFFFFFF;
                std::nth_element(samples, samples + 8, samples + 17);
                return samples[8];
            };
            for (int i = 0; i < length; ++i)
            {
                auto p = pixels + top * 512 + left + i * step;
                const auto a = paper(p - stride);
                const auto b = paper(p + size * stride);
                for (int j = 0; j < size; ++j)
                {
                    uint32_t color = 0;
                    for (int shift : { 0, 8, 16 })
                        color |= ((((a >> shift) & 255) * (size - j) + ((b >> shift) & 255) * j) / size) << shift;
                    p[j * stride] = color;
                }
            }
        }

        void Icon(Button button, int family) const
        {
            const auto [x, y, action] = button;
            const bool shoulder = action == 'L' || action == 'R' || action == 'J';
            const bool stick = action == 'S';
            const int w = shoulder || stick ? 14 : 10;
            const int h = stick ? 15 : 10;
            Clear(x - w, y - h, x + w, y + h);
            const int width = family == 3 ? 20 : w * 2;
            const int size = family == 3 ? 20 : stick || shoulder ? 28 : 20;
            const int top = Y(y - size / 2), rows = Y(y + size / 2) - top;
            const auto tile = Artwork(action, family);
            for (int row = 0; row < rows; ++row)
            {
                for (int col = 0; col < width; ++col)
                {
                    auto& dst = pixels[(top + row) * 512 + x - width / 2 + col];
                    unsigned rgb[3]{}, alpha = 0, minimum = 128;
                    // Average the premultiplied samples so thin outlines survive the reduction.
                    for (int j = 0; j < 3; ++j)
                    {
                        for (int i = 0; i < 3; ++i)
                        {
                            const int u = (col * 6 + 2 * i + 1) * 64 / (width * 6);
                            const int v = (row * 6 + 2 * j + 1) * 64 / (rows * 6);
                            const int index = tile[v * 64 + u];
                            const int slot = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1);
                            const auto color = tile + 4096 + slot * 4;
                            alpha += color[3];
                            minimum = (std::min)(minimum, unsigned(color[3]));
                            for (int k = 0; k < 3; ++k)
                                rgb[k] += color[2 - k] * color[3];
                        }
                    }
                    // The key sheet punches the letter out of the white cap. Keep the
                    // thinnest strokes opaque black even on bright, additive pages.
                    if (family == 3 && row && col && row + 1 < rows && col + 1 < width)
                    {
                        const unsigned coverage = (alpha / 9 + 2 * minimum) / 3;
                        const unsigned shade = coverage < 64 ? 0 : (coverage - 64) * 3;
                        dst = shade * 0x010101;
                        continue;
                    }
                    const auto background = dst;
                    dst = 0;
                    for (int k = 0; k < 3; ++k)
                        dst |= ((rgb[k] + ((background >> (8 * k)) & 255) * (9 * 128 - alpha)) / (9 * 128)) << (8 * k);
                }
            }
        }

        void Word(int x, int y, const wchar_t* text, int width, int size = 18, const wchar_t* face = L"Arial") const
        {
            const auto font = CreateFontW(-Y(size), width, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
            const auto old = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextAlign(dc, TA_LEFT | TA_BASELINE);
            SetTextColor(dc, RGB(17, 15, 14));
            for (const int offset : { -1, 1 })
            {
                TextOutW(dc, x + offset, Y(y), text, int(wcslen(text)));
                TextOutW(dc, x, Y(y) + offset, text, int(wcslen(text)));
            }
            SetTextColor(dc, RGB(210, 208, 203));
            TextOutW(dc, x, Y(y), text, int(wcslen(text)));
            SelectObject(dc, old);
            DeleteObject(font);
        }

        void Caption(int language, bool keyboard) const
        {
            // Keep the original line, including its type and shadow. Shift the suffix by the change in word width.
            const auto move = [&](int from, int to, int end, int top)
            {
                BitBlt(dc, to, Y(top), end - from, Y(top + 22) - Y(top), dc, from, Y(top), SRCCOPY);
                if (to < from)
                    Clear(end + to - from, top, end, top + 22);
            };
            if (keyboard)
            {
                switch (language)
                {
                    case 1: move(181, 35, 380, 113); break;
                    case 2: move(232, 28, 471, 112); break;
                    case 3: move(210, 19, 483, 121); break;
                    case 4: move(269, 23, 464, 110); break;
                    case 5: Clear(166, 87, 487, 110); break;
                    case 6: Clear(433, 166, 457, 350); break;
                    case 8:
                    case 9: move(209, 86, 456, 123); break;
                }
                return;
            }

            // Copy glyphs from the same page, including their antialiased edges.
            const auto glyph = [&](int x, int y, int width, int dest, int top)
            {
                BitBlt(dc, dest, Y(top), width, Y(top + 19) - Y(top), dc, x, Y(y), SRCCOPY);
            };
            switch (language)
            {
                case 1:
                    move(78, 70, 380, 113);
                    Clear(42, 113, 70, 135);
                    glyph(177, 91, 4, 42, 114);
                    glyph(136, 91, 10, 46, 114);
                    glyph(74, 184, 6, 56, 114);
                    glyph(136, 114, 6, 61, 114);
                    break;
                case 2:
                    move(223, 244, 470, 112);
                    glyph(141, 113, 11, 188, 113);
                    glyph(98, 113, 10, 199, 113);
                    glyph(372, 90, 35, 209, 113);
                    break;
                case 3:
                    move(75, 60, 482, 121);
                    Clear(26, 121, 60, 142);
                    Word(27, 138, L"L", 0);
                    glyph(224, 122, 15, 37, 122);
                    glyph(172, 122, 9, 52, 122);
                    break;
                case 4:
                    move(258, 260, 461, 110);
                    Clear(187, 110, 260, 131);
                    Word(188, 127, L"izquierdo", 0);
                    break;
                case 5:
                    move(477, 480, 487, 87);
                    Clear(423, 87, 480, 110);
                    Word(424, 104, L"sinistra", 0);
                    break;
                case 6:
                    Clear(435, 175, 455, 195);
                    Word(435, 191, L"左", 0, 19, L"SimSun");
                    break;
                case 8:
                case 9:
                    Clear(126, 124, 146, 144);
                    Word(126, 142, L"左", 0, 19, L"SimSun");
                    break;
            }
        }
    };

    inline void Paint(const Canvas& canvas, const Page& page, int family)
    {
        if (page.erase.right)
        {
            const auto& r = page.erase;
            canvas.Clear(r.left, r.top, r.right, r.bottom);
        }
        for (const auto& button : page.buttons)
        {
            if (family != 1)
                canvas.Icon(button, family);
            else if (button.action == 'S')
            {
                // Preserve the stick outline and the original 3.
                const int x = button.x, y = button.y;
                canvas.Clear(x - 9, y - 9, x, y + 8);
                canvas.Word(x - 9, y + 6, L"L", 6);
            }
            else if (button.action == 'J')
            {
                canvas.Clear(button.x + 2, button.y - 7, button.x + 10, button.y + 7);
                canvas.Word(button.x + 1, button.y + 6, L"3", 6);
            }
        }
        if (page.stickText)
            canvas.Caption(page.stickText, family == 3);
    }

    inline void Update(IDirect3DTexture9* texture, const Page& page, int family, std::vector<uint32_t>& original)
    {
        D3DSURFACE_DESC desc{};
        if (FAILED(texture->GetLevelDesc(0, &desc)) || desc.Width != 512 || (desc.Height != 448 && desc.Height != 512) ||
            (desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8))
            return;

        BITMAPINFO info{};
        info.bmiHeader = { sizeof(BITMAPINFOHEADER), 512, -LONG(desc.Height), 1, 32, BI_RGB };
        void* pixels = nullptr;
        const auto bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!bitmap)
            return;
        const auto dc = CreateCompatibleDC(nullptr);
        const auto old = SelectObject(dc, bitmap);
        D3DLOCKED_RECT lock{};
        if (SUCCEEDED(texture->LockRect(0, &lock, nullptr, 0)))
        {
            // Restore the decoded page on each change, especially when returning to PlayStation.
            if (original.empty())
            {
                original.resize(desc.Height * 512);
                for (UINT y = 0; y < desc.Height; ++y)
                    std::memcpy(original.data() + y * 512, static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch, 512 * 4);
            }
            std::memcpy(pixels, original.data(), original.size() * sizeof(uint32_t));
            Paint({ dc, static_cast<uint32_t*>(pixels), int(desc.Height) }, page, family);
            GdiFlush();
            for (UINT y = 0; y < desc.Height; ++y)
            {
                const auto row = static_cast<uint32_t*>(pixels) + y * 512;
                for (int x = 0; x < 512; ++x)
                    row[x] |= 0xFF000000;
                std::memcpy(static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch, row, 512 * 4);
            }
            texture->UnlockRect(0);
        }
        SelectObject(dc, old);
        DeleteDC(dc);
        DeleteObject(bitmap);
    }
}
