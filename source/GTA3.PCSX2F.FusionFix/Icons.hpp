#pragma once
#include "Shared/Console/PCButtonArtwork.hpp"
#include "Shared/Console/PadButtonArtwork.hpp"

namespace icons
{
    namespace art = console::pcbuttons;
    namespace buttons = console::padbuttons;
    struct Image
    {
        const uint8_t* pixels;
        unsigned stride, content;
    };
    Image queue[24];
    unsigned count, next;
    uint8_t bindingKey;

    bool Queue(Image image)
    {
        if (!image.pixels || count == 24)
            return false;
        queue[count++] = image;
        return true;
    }

    bool Key(uint8_t code)
    {
        auto image = art::Find(code);
        return image && Queue({ image->data, image->width, image->contentWidth });
    }

    bool Pad(unsigned type, unsigned button)
    {
        constexpr unsigned index[] = { 0, 2, 3, 1, 4, 5, 6, 7, 8, 9, 10, 11 };
        return type && button < sizeof(index) / sizeof(*index) && Queue({ buttons::artwork[type - 1][index[button]], 64, 64 });
    }

    pcsx2::GameFunction<uintptr_t(int, int, int, int)> create;
    pcsx2::GameFunction<uint32_t*(uintptr_t, int, int)> lock;
    pcsx2::GameFunction<void(uintptr_t)> unlock;
    pcsx2::GameFunction<void(const uintptr_t**, const console::Rect*, const uint32_t*)> draw;
    struct Entry
    {
        const uint8_t* image;
        uintptr_t raster;
        uint32_t last;
    };
    Entry cache[20];

    // III's RenderWare backend wants a raster pointer at texture offset zero.
    // Convert the shared linear indices and GS palette to small direct-colour
    // textures. Never overwrite an entry that can still be in the GS queue.
    uintptr_t Raster(Image image)
    {
        uint32_t frame = *reinterpret_cast<uint32_t*>(0x4169C4);
        Entry* candidate = nullptr;
        for (auto& entry : cache)
        {
            if (entry.image == image.pixels)
            {
                entry.last = frame;
                return entry.raster;
            }
            if (!entry.raster || (!candidate && frame - entry.last > 4))
                candidate = &entry;
        }
        if (!candidate)
            return 0;
        auto& entry = *candidate;
        if (!entry.raster)
            entry.raster = create(32, 32, 32, 0x504);
        if (!entry.raster)
            return 0;
        auto pixels = lock(entry.raster, 0, 1);
        if (!pixels)
            return 0;
        auto palette = reinterpret_cast<const uint32_t*>(image.pixels + image.stride * 64);
        const auto pitch = *reinterpret_cast<int*>(entry.raster + 0x18) / 4;
        if (pitch < 32 || pitch > 64)
        {
            unlock(entry.raster);
            return 0;
        }
        for (unsigned y = 0; y < 32; ++y)
        {
            for (unsigned x = 0; x < 32; ++x)
            {
                unsigned i = image.pixels[(2 * y + 1) * image.stride + (2 * x + 1) * image.content / 64];
                pixels[y * pitch + x] = palette[(i & ~24u) | ((i & 8) << 1) | ((i & 16) >> 1)];
            }
        }
        unlock(entry.raster);
        entry.image = image.pixels;
        entry.last = frame;
        return entry.raster;
    }

    void Install()
    {
        create.bind(0x12B790);
        lock.bind(0x12BD08);
        unlock.bind(0x12BD48);
        draw.bind(0x2D4370);
    }
}
