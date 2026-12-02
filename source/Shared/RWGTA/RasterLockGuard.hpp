#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>
#include <Unknwn.h>

// The RenderWare D3D raster lock (III and VC D3D8, SA D3D9) fails while another program takes the display: the
// surface's LockRect fails. Texture streaming, the image converters, the clothes builder and the plate and sign text
// then write through the null pixels. A failed lock locks the raster on scratch memory as the driver would (pixels,
// stride, the level's size) and its unlock only undoes that, so the upload of that texture level is dropped. The
// surface reference the failed lock took is released.
//
// The callers hook the driver's lock and unlock (cdecl: lock(pixels out, raster, flags), unlock(unused, raster,
// unused)) with these and give the raster plugin offset; the raster extension's locked surface is at +0x0C.
namespace RWGTA::RasterLockGuard
{
    // RwRaster
    struct Raster
    {
        static uint8_t*& Pixels(void* r) { return *reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(r) + 0x04); }
        static int32_t& Width(void* r) { return *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(r) + 0x0C); }
        static int32_t& Height(void* r) { return *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(r) + 0x10); }
        static int32_t& Stride(void* r) { return *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(r) + 0x18); }
        static uint8_t Type(void* r) { return *(static_cast<uint8_t*>(r) + 0x20) & 7; }
        static int32_t& OriginalWidth(void* r) { return *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(r) + 0x28); }
        static int32_t& OriginalHeight(void* r) { return *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(r) + 0x2C); }
    };

    using LockFn = int(__cdecl*)(uint8_t**, void*, int);
    using UnlockFn = int(__cdecl*)(void*, void*, int);

    struct State
    {
        LockFn lock = nullptr;
        UnlockFn unlock = nullptr;
        int32_t* extOffset = nullptr;
        std::vector<void*> locked;

        // The road sign and number plate managers keep the pixels of their charset rasters, so a block is never
        // freed or moved; blocks are powers of two and handed out in turn among those large enough
        struct Block
        {
            size_t size;
            std::unique_ptr<uint8_t[]> data;
        };
        std::vector<Block> blocks;
        size_t next = 0;
    };

    inline State& Get()
    {
        static State state;
        return state;
    }

    inline uint8_t* Scratch(size_t size)
    {
        auto& s = Get();
        for (size_t i = 0; i < s.blocks.size(); ++i)
        {
            auto& block = s.blocks[(s.next + i) % s.blocks.size()];
            if (block.size >= size)
            {
                s.next += i + 1;
                return block.data.get();
            }
        }
        size_t rounded = 4096;
        while (rounded < size)
            rounded *= 2;
        s.blocks.push_back({ rounded, std::make_unique<uint8_t[]>(rounded) });
        return s.blocks.back().data.get();
    }

    inline int __cdecl Lock(uint8_t** pixels, void* raster, int flags)
    {
        auto& s = Get();
        if (!raster || Raster::Pixels(raster))
            return s.lock(pixels, raster, flags);

        auto& lockedSurface = *reinterpret_cast<IUnknown**>(static_cast<uint8_t*>(raster) + *s.extOffset + 0x0C);
        auto* previousSurface = lockedSurface;
        lockedSurface = nullptr;
        if (s.lock(pixels, raster, flags))
        {
            // A raster made again at the address of one that was destroyed while on scratch memory
            std::erase(s.locked, raster);
            return 1;
        }

        // The texture path keeps the level's surface when LockRect fails
        const auto type = Raster::Type(raster);
        if ((type == 0 || type == 4) && lockedSurface)
            lockedSurface->Release();
        lockedSurface = previousSurface;
        if (!pixels)
            return 0;

        // As the driver: the level's size, its pixels and stride (4 bytes per pixel covers every raster format)
        const int level = (flags >> 8) & 0xFF;
        Raster::OriginalWidth(raster) = Raster::Width(raster);
        Raster::OriginalHeight(raster) = Raster::Height(raster);
        Raster::Width(raster) = std::max(Raster::Width(raster) >> level, 1);
        Raster::Height(raster) = std::max(Raster::Height(raster) >> level, 1);
        const int width = std::max(Raster::Width(raster), 4), height = std::max(Raster::Height(raster), 4);
        Raster::Stride(raster) = width * 4;
        Raster::Pixels(raster) = Scratch(size_t(width) * size_t(height) * 4);
        s.locked.push_back(raster);
        *pixels = Raster::Pixels(raster);
        return 1;
    }

    inline int __cdecl Unlock(void* unused, void* raster, int flags)
    {
        auto& s = Get();
        if (const auto it = std::find(s.locked.begin(), s.locked.end(), raster); it != s.locked.end())
        {
            s.locked.erase(it);
            Raster::Width(raster) = Raster::OriginalWidth(raster);
            Raster::Height(raster) = Raster::OriginalHeight(raster);
            Raster::Stride(raster) = 0;
            Raster::Pixels(raster) = nullptr;
            return 1;
        }
        return s.unlock(unused, raster, flags);
    }
}
