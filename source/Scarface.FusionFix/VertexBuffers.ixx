module;

#include "stdafx.h"
#include <d3d9.h>

export module VertexBuffers;

// The game rewrites only a part of a dynamic vertex buffer (the vertices in use, or the positions without the texture
// coordinates) and expects to find the rest as it was. It locks these buffers with D3DLOCK_DISCARD though, which returns
// new memory with any contents: walls, characters and cars are torn across the screen.
// The game already keeps a copy of every dynamic buffer to fill it again after a device reset. Here it writes to this copy,
// which is always complete, and the whole copy goes to a discarded buffer afterwards. The graphics card is never waited
// for, and the slow video memory is no longer read back to update the copy.
class VertexBuffers
{
    struct Format
    {
        uint8_t unknown[0x10];
        uint32_t stride;
    };

    struct PrimBuffer
    {
        uint8_t unknown0[0x1C];
        uint32_t vertices;
        uint8_t unknown20[0x10];
        IDirect3DVertexBuffer9* buffer;
        bool streamLocked;
        bool indicesLocked;
        bool locked;
        uint8_t unknown37[5];
        Format* format;
        bool managed;
        uint8_t unknown41[3];
        void* copy;
        void* data;
    };
    static_assert(offsetof(PrimBuffer, vertices) == 0x1C && offsetof(PrimBuffer, buffer) == 0x30 && offsetof(PrimBuffer, locked) == 0x36);
    static_assert(offsetof(PrimBuffer, format) == 0x3C && offsetof(PrimBuffer, copy) == 0x44 && offsetof(PrimBuffer, data) == 0x48);

    // Stands in for the vertex buffer while the game asks for its memory. Lock is the only function called then.
    struct CopyBuffer
    {
        void** functions = vtable;
        void* copy;

        static HRESULT WINAPI Lock(CopyBuffer* self, UINT, UINT, void** data, DWORD)
        {
            *data = self->copy;
            return D3D_OK;
        }

        static inline void* vtable[12]{ nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Lock };
    };

    static inline SafetyHookInline StreamLockHook, StreamUnlockHook, StreamRelockHook, LockHook, UnlockHook;

    static bool HasCopy(const PrimBuffer* self)
    {
        return !self->managed && self->copy;
    }

    template <class Call>
    static auto WithCopy(PrimBuffer* self, Call call)
    {
        CopyBuffer copy{ .copy = self->copy };
        const auto buffer = std::exchange(self->buffer, reinterpret_cast<IDirect3DVertexBuffer9*>(&copy));
        const auto result = call();
        self->buffer = buffer;
        return result;
    }

    static HRESULT Upload(PrimBuffer* self)
    {
        self->data = nullptr;
        void* data = nullptr;
        // Without the device there is nothing to fill: the game does it from the copy after the reset.
        if (FAILED(self->buffer->Lock(0, 0, &data, D3DLOCK_DISCARD)) || !data)
            return D3D_OK;
        memcpy(data, self->copy, self->vertices * self->format->stride);
        return self->buffer->Unlock();
    }

    static void* __fastcall StreamLock(PrimBuffer* self, void*)
    {
        const auto lock = [self]() { return StreamLockHook.unsafe_thiscall<void*>(self); };
        return HasCopy(self) ? WithCopy(self, lock) : lock();
    }

    static HRESULT __fastcall StreamUnlock(PrimBuffer* self, void*, uint8_t* stream)
    {
        if (!HasCopy(self))
            return StreamUnlockHook.unsafe_thiscall<HRESULT>(self, stream);
        self->streamLocked = false;
        stream[4] = false;
        return Upload(self);
    }

    // After a device reset the game asks for the memory again before every vertex it writes.
    static HRESULT __fastcall StreamRelock(PrimBuffer* self, void*, void** data)
    {
        const auto lock = [self, data]() { return StreamRelockHook.unsafe_thiscall<HRESULT>(self, data); };
        return HasCopy(self) ? WithCopy(self, lock) : lock();
    }

    static void* __fastcall Lock(PrimBuffer* self, void*, int stream)
    {
        const auto lock = [self, stream]() { return LockHook.unsafe_thiscall<void*>(self, stream); };
        return HasCopy(self) ? WithCopy(self, lock) : lock();
    }

    static HRESULT __fastcall Unlock(PrimBuffer* self, void*)
    {
        if (!HasCopy(self))
            return UnlockHook.unsafe_thiscall<HRESULT>(self);
        self->locked = false;
        return Upload(self);
    }

public:
    VertexBuffers()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("51 56 8B F1 80 7E 40 00 8B 46 30 C7 44 24 04 00 00 00 00 8B 08 8D 54 24 04"); // 0x703A00
            StreamLockHook = safetyhook::create_inline(pattern.get_first(), StreamLock);

            pattern = hook::pattern("8B C1 8B 4C 24 04 33 D2 88 50 34 88 51 04 38 50 40"); // 0x703A90
            StreamUnlockHook = safetyhook::create_inline(pattern.get_first(), StreamUnlock);

            pattern = hook::pattern("56 8B F1 80 7E 40 00 8B 46 30 8B 08 57 8B 7C 24 0C"); // 0x703C20
            StreamRelockHook = safetyhook::create_inline(pattern.get_first(), StreamRelock);

            pattern = hook::pattern("51 56 8B F1 80 7E 40 00 8B 46 30 8B 08 8D 54 24 04"); // 0x703B40
            LockHook = safetyhook::create_inline(pattern.get_first(), Lock);

            pattern = hook::pattern("8B C1 33 D2 38 50 40 88 50 36"); // 0x703B80
            UnlockHook = safetyhook::create_inline(pattern.get_first(), Unlock);
        };
    }
} VertexBuffers;
