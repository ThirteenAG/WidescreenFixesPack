module;

#include <stdafx.h>
#include <minidx8/d3d8.h>

export module DeviceRecovery;

import ComVars;

// A reset fails while another program takes over the display. Until a reset succeeds the runtime refuses every lock
// and every new resource, while the game keeps running and uses what it gets without checking it. So a reset that
// failed is repeated as soon as the device can be reset again, for the engine's own recovery and the fix's mode changes
// alike. Locks the runtime still refuses get stand-in memory, and once the device works again the real lock replaces it
// in the engine's own pointer.
namespace DeviceRecovery
{
    constexpr size_t ResetIndex = 14;
    constexpr size_t LockIndex = 11;
    constexpr size_t UnlockIndex = 12;
    constexpr UINT UnknownSize = 1024 * 1024;
    constexpr DWORD LockFlags = D3DLOCK_READONLY | D3DLOCK_DISCARD | D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK | D3DLOCK_NO_DIRTY_UPDATE;

    // Every implementation of a method gets its own hook, since the runtime can have several
    template<auto... Functions> struct Hooks
    {
        static constexpr std::array functions{ Functions... };
        std::array<SafetyHookInline, sizeof...(Functions)> hooks;
        std::array<void*, sizeof...(Functions)> targets{};

        void Attach(void* target)
        {
            size_t i = 0;
            while (i < targets.size() && targets[i] && targets[i] != target)
                ++i;
            if (i < targets.size() && !targets[i])
            {
                targets[i] = target;
                hooks[i] = safetyhook::create_inline(target, functions[i]);
            }
        }
    };

    using LockFunction = HRESULT(__stdcall*)(IUnknown*, UINT, UINT, BYTE**, DWORD);
    struct Pending
    {
        IUnknown* buffer;
        UINT offset, size;
        DWORD flags;
        BYTE** slot;
        BYTE* standIn;
        LockFunction lock;
    };
    std::vector<Pending> pending;
    std::unordered_map<IUnknown*, std::vector<BYTE>> standIns;
    bool started = false;

    template<size_t I> HRESULT __stdcall Reset(IDirect3DDevice8* device, void* parameters);
    Hooks<&Reset<0>, &Reset<1>, &Reset<2>, &Reset<3>> resetHooks;

    template<size_t I> HRESULT __stdcall Reset(IDirect3DDevice8* device, void* parameters)
    {
        auto result = resetHooks.hooks[I].unsafe_stdcall<HRESULT>(device, parameters);
        // Failing twice in a row although the device could be reset means these settings don't work
        for (int failures = 0; FAILED(result);)
        {
            HRESULT state;
            while ((state = device->TestCooperativeLevel()) == D3DERR_DEVICELOST)
            {
                failures = 0;
                Sleep(50);
            }
            if (state != D3DERR_DEVICENOTRESET || ++failures == 2)
                break;
            OutputDebugStringA("Mafia: device reset failed; trying again.\n");
            result = resetHooks.hooks[I].unsafe_stdcall<HRESULT>(device, parameters);
        }
        return result;
    }

    template<size_t I> HRESULT __stdcall Lock(IUnknown* buffer, UINT offset, UINT size, BYTE** data, DWORD flags);
    template<size_t I> HRESULT __stdcall Unlock(IUnknown* buffer);
    Hooks<&Lock<0>, &Lock<1>, &Lock<2>, &Lock<3>> lockHooks;
    Hooks<&Unlock<0>, &Unlock<1>, &Unlock<2>, &Unlock<3>> unlockHooks;

    UINT BufferSize(IUnknown* buffer)
    {
        if (static_cast<IDirect3DResource8*>(buffer)->GetType() == D3DRTYPE_INDEXBUFFER)
        {
            D3DINDEXBUFFER_DESC desc{};
            return SUCCEEDED(static_cast<IDirect3DIndexBuffer8*>(buffer)->GetDesc(&desc)) ? desc.Size : 0;
        }
        D3DVERTEXBUFFER_DESC desc{};
        return SUCCEEDED(static_cast<IDirect3DVertexBuffer8*>(buffer)->GetDesc(&desc)) ? desc.Size : 0;
    }

    template<size_t I> HRESULT __stdcall RealLock(IUnknown* buffer, UINT offset, UINT size, BYTE** data, DWORD flags)
    {
        return lockHooks.hooks[I].unsafe_stdcall<HRESULT>(buffer, offset, size, data, flags);
    }

    template<size_t I> HRESULT __stdcall Lock(IUnknown* buffer, UINT offset, UINT size, BYTE** data, DWORD flags)
    {
        // The engine's collision code builds its read-only flag on top of a pointer
        if (flags & ~LockFlags)
            flags &= D3DLOCK_READONLY;
        const auto result = RealLock<I>(buffer, offset, size, data, flags);
        if (SUCCEEDED(result) && *data)
            return result;
        char text[96];
        sprintf_s(text, "Mafia: buffer lock refused (%08X); using stand-in memory.\n", static_cast<unsigned>(result));
        OutputDebugStringA(text);
        // Zeroes of the buffer's size: read as indices they stay inside every mesh
        auto& memory = standIns[buffer];
        if (memory.empty())
        {
            const UINT known = BufferSize(buffer);
            memory.resize(known > offset ? known : offset + UnknownSize);
        }
        *data = memory.data() + offset;
        std::erase_if(pending, [&](const Pending& p) { return p.slot == data; });
        pending.push_back({ buffer, offset, size, flags, data, *data, &RealLock<I> });
        return D3D_OK;
    }

    void Forget(IUnknown* buffer)
    {
        if (std::ranges::none_of(pending, [&](const Pending& p) { return p.buffer == buffer; }))
            standIns.erase(buffer);
    }

    template<size_t I> HRESULT __stdcall Unlock(IUnknown* buffer)
    {
        if (!pending.empty() && std::erase_if(pending, [&](const Pending& p) { return p.buffer == buffer; }))
        {
            standIns.erase(buffer);
            return D3D_OK;
        }
        return unlockHooks.hooks[I].unsafe_stdcall<HRESULT>(buffer);
    }

    // Once the device works again, the real locks take the stand-in's place
    void Resolve(IDirect3DDevice8* device)
    {
        if (device->TestCooperativeLevel() != D3D_OK)
            return;
        std::vector<IUnknown*> done;
        std::erase_if(pending, [&](const Pending& p)
        {
            if (*p.slot == p.standIn)
            {
                BYTE* data = nullptr;
                if (FAILED(p.lock(p.buffer, p.offset, p.size, &data, p.flags)) || !data)
                    return false;
                *p.slot = data;
            }
            done.push_back(p.buffer);
            return true;
        });
        for (auto buffer : done)
            Forget(buffer);
    }

    void HookBuffer(IUnknown* buffer)
    {
        const auto table = *reinterpret_cast<void***>(buffer);
        lockHooks.Attach(table[LockIndex]);
        unlockHooks.Attach(table[UnlockIndex]);
        buffer->Release();
    }

    // Buffers of every kind the engine creates, since the runtime can implement them separately
    void Start(IDirect3DDevice8* device)
    {
        started = true;
        constexpr std::array<std::pair<DWORD, D3DPOOL>, 3> kinds{ { { D3DUSAGE_SOFTWAREPROCESSING, D3DPOOL_MANAGED }, { D3DUSAGE_WRITEONLY, D3DPOOL_DEFAULT }, { D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, D3DPOOL_DEFAULT } } };
        for (const auto& [usage, pool] : kinds)
        {
            IDirect3DVertexBuffer8* vertices = nullptr;
            if (SUCCEEDED(device->CreateVertexBuffer(64, usage, 0, pool, &vertices)))
                HookBuffer(vertices);
            IDirect3DIndexBuffer8* indices = nullptr;
            if (SUCCEEDED(device->CreateIndexBuffer(64, usage, D3DFMT_INDEX16, pool, &indices)))
                HookBuffer(indices);
        }
    }
}

export void InitDeviceRecovery()
{
    WFP::onGameProcessEvent() += []()
    {
        using namespace DeviceRecovery;
        auto device = static_cast<IDirect3DDevice8*>(pEngineDevice.get());
        if (!device)
            return;
        if (!started)
            Start(device);
        const auto table = *reinterpret_cast<void***>(device);
        resetHooks.Attach(table[ResetIndex]);
        if (!pending.empty())
            Resolve(device);
    };
}
