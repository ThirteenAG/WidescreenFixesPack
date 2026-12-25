module;

#include <stdafx.h>
#include <d3d9.h>
#include <atomic>
#include <mutex>
#include <unordered_set>
#include <vector>
#include <wrl/client.h>
#include "FixSettings.hpp"

export module ShaderPreload;

// MAIN.PreloadShaders (live): every shader combination of a level is drawn once, off screen, while the level loads.
//
// The game creates all shaders of a level at once, and the graphics driver compiles them later, in the background. A
// combination that is drawn before its turn stops the game until it is compiled. With the setting on, the loading thread
// waits at the end of a shader package until each of its combinations was drawn. The drawing is split over the frames of
// the loading screen, which keeps moving. The hook is only in place while the setting is on.

namespace Rev2ShaderPreload
{
    namespace
    {
        using Microsoft::WRL::ComPtr;

        // The game's shader package: 4096 lists of keys, each key with the index of its combination, and the combinations.
        // A key stays the same when the package is loaded again.
        struct Entry
        {
            uint64_t key;
            uint32_t next;
            uint32_t index; // without the top bit
        };
        static_assert(sizeof(Entry) == 16);

        struct Combination
        {
            uint32_t unknown[4];
            IDirect3DVertexShader9* vertexShader;
            IDirect3DPixelShader9* pixelShader;
            IDirect3DVertexDeclaration9* declaration;
            uint32_t unknown2[2];
        };
        static_assert(sizeof(Combination) == 36);

        struct Package
        {
            uint32_t unknown[6];
            Entry* entries;
            Entry* lists[4096];
            Combination combinations[1];
        };
        static_assert(offsetof(Package, combinations) == 0x401C);

        constexpr size_t BatchSize = 4;        // draws between two checks of the driver's progress
        constexpr ULONGLONG SliceTime = 25;    // milliseconds of drawing in one frame
        constexpr ULONGLONG StallTime = 10000; // without a frame for so long, the level loads without the rest

        SafetyHookMid packageHook;
        std::mutex mutex;
        std::vector<Combination> combinations; // what the loading thread waits for
        std::vector<uint64_t> keys;
        std::unordered_set<uint64_t> drawnKeys; // in this session: the driver keeps what it compiled while the game runs
        size_t drawn = 0;
        std::atomic<bool> pending{ false };
        std::atomic<ULONGLONG> lastFrame{ 0 };

        struct Resources
        {
            ComPtr<IDirect3DStateBlock9> state;
            ComPtr<IDirect3DVertexBuffer9> vertices;
            ComPtr<IDirect3DSurface9> target;
            ComPtr<IDirect3DSurface9> depth;
            ComPtr<IDirect3DQuery9> query;

            bool Create(IDirect3DDevice9* device)
            {
                constexpr UINT size = 4096;
                void* data = nullptr;
                if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &state)) ||
                    FAILED(device->CreateVertexBuffer(size, 0, 0, D3DPOOL_MANAGED, &vertices, nullptr)) ||
                    FAILED(device->CreateRenderTarget(64, 64, D3DFMT_A16B16G16R16F, D3DMULTISAMPLE_NONE, 0, FALSE, &target, nullptr)) ||
                    FAILED(device->CreateDepthStencilSurface(64, 64, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &depth, nullptr)) ||
                    FAILED(device->CreateQuery(D3DQUERYTYPE_EVENT, &query)) ||
                    FAILED(vertices->Lock(0, size, &data, 0)))
                    return false;
                std::memset(data, 0, size);
                vertices->Unlock();
                return true;
            }
        };

        std::optional<Resources> resources;
        bool waiting = false; // for the driver to finish the last batch

        void Finish()
        {
            drawnKeys.insert(keys.begin(), keys.end());
            keys.clear();
            combinations.clear();
            drawn = 0;
            waiting = false;
            resources.reset();
            pending.store(false);
        }

        // Takes what was not drawn in this session yet
        void Collect(const Package& package)
        {
            combinations.clear();
            keys.clear();
            drawn = 0;
            for (const auto* entry : package.lists)
            {
                while (entry)
                {
                    if (entry->key && !drawnKeys.contains(entry->key))
                    {
                        keys.push_back(entry->key);
                        combinations.push_back(package.combinations[entry->index & 0x7FFFFFFF]);
                    }
                    entry = entry->next ? package.entries + entry->next : nullptr;
                }
            }
        }

        void PackageLoaded(SafetyHookContext& regs)
        {
            {
                std::lock_guard lock(mutex);
                Collect(**(Package**)(regs.esi + 0x8C));
                lastFrame.store(GetTickCount64());
                pending.store(!combinations.empty());
            }
            while (pending.load())
            {
                Sleep(1);
                if (GetTickCount64() - lastFrame.load() > StallTime)
                {
                    std::lock_guard lock(mutex);
                    combinations.clear();
                    keys.clear();
                    pending.store(false);
                }
            }
        }

        void SetStates(IDirect3DDevice9* device)
        {
            for (DWORD i = 0; i < 16; i++)
                device->SetTexture(i, nullptr);
            for (UINT i = 0; i < 4; i++)
            {
                device->SetStreamSource(i, resources->vertices.Get(), 0, 256);
                device->SetStreamSourceFreq(i, 1);
            }
            device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            device->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
            device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
            device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        }

        void DrawBatch(IDirect3DDevice9* device)
        {
            const auto end = std::min(drawn + BatchSize, combinations.size());
            for (; drawn < end; drawn++)
            {
                const auto& combination = combinations[drawn];
                if (!combination.vertexShader || !combination.pixelShader || !combination.declaration)
                    continue;
                device->SetVertexDeclaration(combination.declaration);
                device->SetVertexShader(combination.vertexShader);
                device->SetPixelShader(combination.pixelShader);
                device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 1);
            }
            resources->query->Issue(D3DISSUE_END);
            waiting = true;
        }

        // Draws until the slice is over or the driver is busy with the last batch
        void DrawSlice(IDirect3DDevice9* device)
        {
            const auto start = GetTickCount64();
            while (GetTickCount64() - start < SliceTime)
            {
                if (waiting)
                {
                    if (resources->query->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE)
                    {
                        Sleep(1);
                        continue;
                    }
                    waiting = false;
                }
                if (drawn == combinations.size())
                    break;
                DrawBatch(device);
            }
        }
    }

    // On the render thread, before each Present
    export void Frame(IDirect3DDevice9* device)
    {
        if (!pending.load(std::memory_order_relaxed))
            return;
        std::lock_guard lock(mutex);
        if (!pending.load())
            return;
        lastFrame.store(GetTickCount64());
        if (!resources && !resources.emplace().Create(device))
        {
            keys.clear();
            return Finish();
        }

        ComPtr<IDirect3DSurface9> targets[4], depth;
        for (DWORD i = 0; i < 4; i++)
            device->GetRenderTarget(i, &targets[i]);
        device->GetDepthStencilSurface(&depth);
        resources->state->Capture();
        const bool scene = SUCCEEDED(device->BeginScene());
        device->SetRenderTarget(0, resources->target.Get());
        for (DWORD i = 1; i < 4; i++)
            device->SetRenderTarget(i, nullptr);
        device->SetDepthStencilSurface(resources->depth.Get());
        SetStates(device);

        DrawSlice(device);

        if (scene)
            device->EndScene();
        for (DWORD i = 0; i < 4; i++)
            device->SetRenderTarget(i, targets[i].Get());
        device->SetDepthStencilSurface(depth.Get());
        resources->state->Apply();

        if (!waiting && drawn == combinations.size())
            Finish();
    }

    export void BeforeReset()
    {
        std::lock_guard lock(mutex);
        resources.reset();
        waiting = false;
    }

    export void Init()
    {
        // The end of the shader package's loader (esi), after its shaders were created
        auto pattern = hook::pattern("0F B7 44 24 2E 3B E8 72 ? F3 0F 7E 44 24 24 8B 44 24 44");
        packageHook = safetyhook::create_mid(pattern.get_first(9), PackageLoaded, SafetyHookMid::StartDisabled);

        BindLiveInt("MAIN.PreloadShaders", [](int value)
        {
            (void)(value ? packageHook.enable() : packageHook.disable());
        });
    }
}
