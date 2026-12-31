module;

#include "stdafx.h"
#include <d3d9.h>
#include <algorithm>
#include <mutex>
#include <vector>

export module LostBuffers;

// Another program can take the screen in the middle of a frame. From then on vertex and index buffers cannot be locked,
// but the game writes to them until the end of the frame without looking at the result. Such writes go to ordinary
// memory. A managed buffer is filled only once and has to be complete afterwards, so it gets them after the reset.
// The game fills the other buffers again itself.
export class LostBuffers
{
    // Marks what the game did not write.
    static constexpr uint32_t untouched = 0x7FC5A3E1;

    template <class Buffer>
    struct Kind
    {
        struct Kept
        {
            Buffer* buffer;
            size_t hook;
            std::vector<uint32_t> data;
        };

        // The runtime has its own Lock for managed buffers and for those in video memory.
        static inline SafetyHookInline LockHooks[2];
        static inline std::vector<Kept> kept;
        static inline std::vector<uint32_t> discarded;
    };

    static inline std::mutex mutex;

    static UINT Size(IDirect3DVertexBuffer9* buffer)
    {
        D3DVERTEXBUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        return desc.Size;
    }

    static UINT Size(IDirect3DIndexBuffer9* buffer)
    {
        D3DINDEXBUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        return desc.Size;
    }

    static bool IsManaged(IDirect3DVertexBuffer9* buffer)
    {
        D3DVERTEXBUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        return desc.Pool == D3DPOOL_MANAGED;
    }

    static bool IsManaged(IDirect3DIndexBuffer9* buffer)
    {
        D3DINDEXBUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        return desc.Pool == D3DPOOL_MANAGED;
    }

    template <class Buffer, size_t Index>
    static HRESULT WINAPI Lock(Buffer* buffer, UINT offset, UINT size, void** data, DWORD flags)
    {
        const auto result = Kind<Buffer>::LockHooks[Index].unsafe_stdcall<HRESULT>(buffer, offset, size, data, flags);
        if (SUCCEEDED(result) && *data)
            return result;

        std::lock_guard lock(mutex);
        const auto count = (Size(buffer) + 3) / 4;
        auto memory = &Kind<Buffer>::discarded;
        if (IsManaged(buffer))
        {
            // The game locks a buffer again for every vertex: it has to find the same memory.
            auto& kept = Kind<Buffer>::kept;
            auto entry = std::ranges::find(kept, buffer, &Kind<Buffer>::Kept::buffer);
            if (entry == kept.end())
            {
                buffer->AddRef();
                entry = kept.insert(kept.end(), { buffer, Index, std::vector<uint32_t>(count, untouched) });
            }
            memory = &entry->data;
        }
        else if (memory->size() < count)
        {
            memory->resize(count);
        }
        *data = reinterpret_cast<uint8_t*>(memory->data()) + offset;
        return D3D_OK;
    }

    template <class Buffer>
    static void Fill()
    {
        std::erase_if(Kind<Buffer>::kept, [](auto& entry)
        {
            void* data = nullptr;
            auto& hook = Kind<Buffer>::LockHooks[entry.hook];
            if (FAILED(hook.unsafe_stdcall<HRESULT>(entry.buffer, 0u, 0u, &data, 0ul)) || !data)
                return false;
            const auto size = Size(entry.buffer);
            for (UINT i = 0; i < entry.data.size(); ++i)
                if (entry.data[i] != untouched)
                    memcpy(static_cast<uint8_t*>(data) + i * 4, &entry.data[i], (std::min)(4u, size - i * 4));
            entry.buffer->Unlock();
            entry.buffer->Release();
            return true;
        });
    }

    template <class Buffer>
    static bool Hook(Buffer* managed, Buffer* video)
    {
        const auto complete = managed && video;
        if (complete && !Kind<Buffer>::LockHooks[0])
        {
            const auto lock = [](Buffer* buffer) { return (*reinterpret_cast<void***>(buffer))[11]; };
            Kind<Buffer>::LockHooks[0] = safetyhook::create_inline(lock(managed), Lock<Buffer, 0>);
            if (lock(video) != lock(managed))
                Kind<Buffer>::LockHooks[1] = safetyhook::create_inline(lock(video), Lock<Buffer, 1>);
        }
        if (managed)
            managed->Release();
        if (video)
            video->Release();
        return complete;
    }

public:
    static bool Attach(IDirect3DDevice9* device)
    {
        IDirect3DVertexBuffer9* vertices[2]{};
        IDirect3DIndexBuffer9* indices[2]{};
        const D3DPOOL pools[]{ D3DPOOL_MANAGED, D3DPOOL_DEFAULT };
        for (int i = 0; i < 2; ++i)
        {
            device->CreateVertexBuffer(16, D3DUSAGE_WRITEONLY, 0, pools[i], &vertices[i], nullptr);
            device->CreateIndexBuffer(16, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, pools[i], &indices[i], nullptr);
        }
        const auto hooked = Hook(vertices[0], vertices[1]);
        return Hook(indices[0], indices[1]) && hooked;
    }

    static void Restore(IDirect3DDevice9*)
    {
        std::lock_guard lock(mutex);
        Fill<IDirect3DVertexBuffer9>();
        Fill<IDirect3DIndexBuffer9>();
    }
};
