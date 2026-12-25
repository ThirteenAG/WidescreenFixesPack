module;

#include "stdafx.h"
#include <d3d9.h>
#include <d3dx9.h>
#include <intrin.h>
#include <map>
#include <mutex>
#include <unordered_set>

export module DeviceLoss;

import VisionTransition;
import ViewBlur;

// The hud keeps what it made for the map until the map changes
export bool HudMapLost = false;

namespace
{
    // The game never gives back a part of its default pool resources (some of them get a new reference every frame),
    // and the device can't be reset as long as one is left. Everything the renderer creates there is remembered here.
    class DefaultPool
    {
    public:
        static inline std::mutex lock;
        static inline std::unordered_set<IDirect3DResource9*> resources;

        static bool IsRenderer(void* caller)
        {
            HMODULE module = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(caller), &module);
            return module == GetModuleHandleW(L"D3DDrv.dll") || module == GetModuleHandleW(L"d3dx9_30.dll");
        }

        static void Add(IDirect3DResource9* resource)
        {
            const auto watch = new Watch(resource);
            if (SUCCEEDED(resource->SetPrivateData(WatchId, static_cast<IUnknown*>(watch), sizeof(IUnknown*), D3DSPD_IUNKNOWN)))
            {
                std::scoped_lock guard(lock);
                resources.insert(resource);
            }
            watch->Release();
        }

        static void ReleaseAll()
        {
            for (;;)
            {
                IDirect3DResource9* resource = nullptr;
                {
                    std::scoped_lock guard(lock);
                    if (resources.empty())
                        return;
                    resource = *resources.begin();
                    resources.erase(resources.begin());
                }
                resource->AddRef();
                while (resource->Release());
            }
        }

    private:
        // {6B2E5C0B-3C0D-4B52-9E0C-5D1E3B7C9A41}
        static constexpr GUID WatchId{ 0x6b2e5c0b, 0x3c0d, 0x4b52, { 0x9e, 0x0c, 0x5d, 0x1e, 0x3b, 0x7c, 0x9a, 0x41 } };

        // Released together with the resource it belongs to
        class Watch : public IUnknown
        {
        public:
            explicit Watch(IDirect3DResource9* resource) : resource(resource) {}

            HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override
            {
                return E_NOINTERFACE;
            }

            ULONG STDMETHODCALLTYPE AddRef() override
            {
                return InterlockedIncrement(&references);
            }

            ULONG STDMETHODCALLTYPE Release() override
            {
                const auto left = InterlockedDecrement(&references);
                if (!left)
                {
                    {
                        std::scoped_lock guard(lock);
                        resources.erase(resource);
                    }
                    delete this;
                }
                return left;
            }

        private:
            IDirect3DResource9* resource;
            ULONG references = 1;
        };
    };

    // One hook for each Create function of the device: the pool and the result are at different places in each
    template<int Index, int PoolArgument, int ResultArgument, typename... Arguments>
    struct CreateHook
    {
        static inline SafetyHookInline hook;

        static HRESULT STDMETHODCALLTYPE Create(IDirect3DDevice9* device, Arguments... arguments)
        {
            const auto caller = _ReturnAddress();
            const auto result = hook.unsafe_stdcall<HRESULT>(device, arguments...);
            if (SUCCEEDED(result))
            {
                const auto all = std::make_tuple(arguments...);
                bool defaultPool = true;
                if constexpr (PoolArgument >= 0)
                    defaultPool = std::get<PoolArgument>(all) == D3DPOOL_DEFAULT;
                if (defaultPool && DefaultPool::IsRenderer(caller))
                    DefaultPool::Add(*std::get<ResultArgument>(all));
            }
            return result;
        }

        static void Install(IDirect3DDevice9* device)
        {
            hook = safetyhook::create_inline((*reinterpret_cast<void***>(device))[Index], Create);
        }
    };

    using TextureHook = CreateHook<23, 5, 6, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*>;
    using VolumeTextureHook = CreateHook<24, 6, 7, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture9**, HANDLE*>;
    using CubeTextureHook = CreateHook<25, 4, 5, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture9**, HANDLE*>;
    using VertexBufferHook = CreateHook<26, 3, 4, UINT, DWORD, DWORD, D3DPOOL, IDirect3DVertexBuffer9**, HANDLE*>;
    using IndexBufferHook = CreateHook<27, 3, 4, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DIndexBuffer9**, HANDLE*>;
    using RenderTargetHook = CreateHook<28, -1, 6, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9**, HANDLE*>;
    using DepthStencilHook = CreateHook<29, -1, 6, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9**, HANDLE*>;

    // The game makes the same pixel shaders again after each level load, and the driver compiles each of them again. They
    // are kept as long as the device is.
    class PixelShaders
    {
    public:
        static inline SafetyHookInline hook;

        static HRESULT STDMETHODCALLTYPE Create(IDirect3DDevice9* device, const DWORD* function, IDirect3DPixelShader9** shader)
        {
            if (!function || !shader)
                return hook.unsafe_stdcall<HRESULT>(device, function, shader);

            std::vector<DWORD> code(function, function + D3DXGetShaderSize(function) / sizeof(DWORD));

            std::scoped_lock guard(lock);
            auto& kept = shaders[std::move(code)];
            if (!kept)
            {
                const auto result = hook.unsafe_stdcall<HRESULT>(device, function, &kept);
                if (FAILED(result))
                {
                    kept = nullptr;
                    return result;
                }
            }
            kept->AddRef();
            *shader = kept;
            return D3D_OK;
        }

        static void ReleaseAll()
        {
            std::scoped_lock guard(lock);
            for (auto& [code, shader] : shaders)
            {
                if (shader)
                    shader->Release();
            }
            shaders.clear();
        }

    private:
        static inline std::mutex lock;
        static inline std::map<std::vector<DWORD>, IDirect3DPixelShader9*> shaders;
    };

    struct FilmstripInfo
    {
        uint8_t unknown[0x3C];
        IDirect3DTexture9* picture;
        uint8_t unknown2[0x24];
        IDirect3DTexture9* mask;
    };
    static_assert(offsetof(FilmstripInfo, mask) == 0x64);

    struct VertexStream
    {
        void* vtable;
        uintptr_t renderDevice;
        uint8_t unknown[0x1C];
        IDirect3DVertexBuffer9* buffer;
        UINT size;
    };
    static_assert(offsetof(VertexStream, buffer) == 0x24);

    constexpr int BasicStreams = 3;
    ptrdiff_t BasicStreamsOffset = 0;
    ptrdiff_t FilmstripShaderOffset = 0;
    ptrdiff_t UnderWaterEffectOffset = 0;
    ptrdiff_t HDRBufferEffectOffset = 0;
    ptrdiff_t GeneralEffectOffset = 0;
    ptrdiff_t ShadowsOffset = 0;
    void(__thiscall* ReleaseShadows)(void*) = nullptr;
    void(__thiscall* ReleaseOcclusionQueries)(void*) = nullptr;
    int* IsSavegame = nullptr;
    void** EngineObject = nullptr;
    void(__thiscall* InitImpactGraphic)(void*, void* renderDevice) = nullptr;
    uintptr_t LockFailed = 0;
    uintptr_t ProgressDone = 0;
    uintptr_t IntroFrameDone = 0;
    uintptr_t MovieFrame = 0;
    uintptr_t FilmstripMaskDone = 0;
    bool ImpactGraphicPending = false;

    SafetyHookInline shDeleteResources;
    SafetyHookInline shSetRes;
    SafetyHookInline shPresent;
    SafetyHookInline shCreateStream;
    SafetyHookInline shLockStream;
    SafetyHookInline shUnlockStream;

    using CreateDeviceFn = void(__fastcall*)(void*, void*, D3DPRESENT_PARAMETERS*, HWND);
    CreateDeviceFn CreateDevice = nullptr;
    ptrdiff_t DeviceOffset = 0;
    thread_local HRESULT CreateResult = D3D_OK;
    int** IsEditorImport = nullptr;
    CRITICAL_SECTION** LoadingLockImport = nullptr;
    uintptr_t FailureReturn = 0;

    IDirect3DDevice9* Device(uintptr_t renderDevice)
    {
        return *reinterpret_cast<IDirect3DDevice9**>(renderDevice + DeviceOffset);
    }

    VertexStream* BasicStream(uintptr_t renderDevice, int index)
    {
        return reinterpret_cast<VertexStream**>(renderDevice + BasicStreamsOffset)[index];
    }

    template<typename T>
    void ReleaseMember(T*& object)
    {
        if (object)
            object->Release();
        object = nullptr;
    }

    void ReleaseFilmstrips(uintptr_t renderDevice)
    {
        auto& infos = *reinterpret_cast<FilmstripInfo***>(renderDevice + FilmstripShaderOffset - 0xC);
        auto& count = *reinterpret_cast<int*>(renderDevice + FilmstripShaderOffset - 0x8);
        for (int i = 0; i < count; ++i)
        {
            infos[i]->picture = nullptr;
            ReleaseMember(infos[i]->mask);
        }
        count = 0;
        ReleaseMember(*reinterpret_cast<IDirect3DVertexShader9**>(renderDevice + FilmstripShaderOffset));
        HudMapLost = true;
    }

    void Unbind(IDirect3DDevice9* device)
    {
        for (DWORD i = 0; i < 16; ++i)
            device->SetTexture(i, nullptr);
        for (DWORD i = D3DVERTEXTEXTURESAMPLER0; i <= D3DVERTEXTEXTURESAMPLER3; ++i)
            device->SetTexture(i, nullptr);
        IDirect3DSurface9* backBuffer = nullptr;
        if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
        {
            device->SetRenderTarget(0, backBuffer);
            backBuffer->Release();
        }
        for (DWORD i = 1; i < 4; ++i)
            device->SetRenderTarget(i, nullptr);
        device->SetDepthStencilSurface(nullptr);
    }

    void __fastcall DeleteResources(uintptr_t renderDevice, void* edx)
    {
        ReleaseFilmstrips(renderDevice);
        for (int i = 0; i < BasicStreams; ++i)
        {
            if (const auto stream = BasicStream(renderDevice, i))
                ReleaseMember(stream->buffer);
        }
        auto& underWater = *reinterpret_cast<ID3DXEffect***>(renderDevice + UnderWaterEffectOffset);
        if (underWater)
            ReleaseMember(*underWater);
        underWater = nullptr;
        ReleaseMember(*reinterpret_cast<ID3DXEffect**>(renderDevice + HDRBufferEffectOffset));
        // The game frees the shadow maps of the lights too, but only after the reset
        ReleaseShadows(reinterpret_cast<void*>(renderDevice + ShadowsOffset));
        // It frees the state manager of the effects before this one
        if (const auto general = *reinterpret_cast<ID3DXEffect***>(renderDevice + GeneralEffectOffset))
            ReleaseMember(*general);
        // The game leaves the queries alone during a save, and the device can't be reset with them
        const auto saving = std::exchange(*IsSavegame, 0);
        ReleaseOcclusionQueries(nullptr);
        *IsSavegame = saving;

        shDeleteResources.unsafe_fastcall(renderDevice, edx);

        Unbind(Device(renderDevice));
        ReleaseVisionTransition();
        ReleaseViewBlur();
        DefaultPool::ReleaseAll();
    }

    int __fastcall SetRes(uintptr_t renderDevice, void* edx, void* viewport, int width, int height, int fullscreen)
    {
        const auto result = shSetRes.unsafe_fastcall<int>(renderDevice, edx, viewport, width, height, fullscreen);
        if (Device(renderDevice))
        {
            for (int i = 0; i < BasicStreams; ++i)
            {
                const auto stream = BasicStream(renderDevice, i);
                if (stream && !stream->buffer && stream->size)
                    shCreateStream.unsafe_thiscall<int>(stream, nullptr, std::exchange(stream->size, 0));
            }
        }
        return result;
    }

    // The frame before the device was gone is still presented by the next one
    void __fastcall Present(uintptr_t renderDevice, void* edx, void* viewport, int force)
    {
        if (Device(renderDevice))
            shPresent.unsafe_fastcall(renderDevice, edx, viewport, force);
    }

    // Without a device the size is kept, and the buffer is made once there is one again
    int __fastcall CreateStream(VertexStream* stream, void* edx, void* source, UINT size)
    {
        if (!Device(stream->renderDevice))
        {
            stream->buffer = nullptr;
            stream->size = size;
            return 0;
        }
        return shCreateStream.unsafe_fastcall<int>(stream, edx, source, size);
    }

    void* __fastcall LockStream(VertexStream* stream, void* edx)
    {
        if (!stream->buffer)
        {
            static std::vector<uint8_t> unused;
            unused.resize(std::max<size_t>(unused.size(), stream->size));
            return unused.data();
        }
        return shLockStream.unsafe_fastcall<void*>(stream, edx);
    }

    int __fastcall UnlockStream(VertexStream* stream, void* edx)
    {
        return stream->buffer ? shUnlockStream.unsafe_fastcall<int>(stream, edx) : 0;
    }

    void HookDevice(IDirect3DDevice9* device)
    {
        static std::once_flag flag;
        std::call_once(flag, [device]()
        {
            TextureHook::Install(device);
            VolumeTextureHook::Install(device);
            CubeTextureHook::Install(device);
            VertexBufferHook::Install(device);
            IndexBufferHook::Install(device);
            RenderTargetHook::Install(device);
            DepthStencilHook::Install(device);
            PixelShaders::hook = safetyhook::create_inline((*reinterpret_cast<void***>(device))[106], PixelShaders::Create);
        });
    }

    bool InFront(HWND window)
    {
        return GetForegroundWindow() == window && !IsIconic(window);
    }

    // The movie of the loading screen is drawn by a thread of its own, which holds the engine's loading lock for every
    // picture. The game gave back what belonged to the last level at the same time without that lock, on a device made
    // for one thread, and the movie's thread then waited in Direct3D forever.
    class LoadingLock
    {
    public:
        LoadingLock()
        {
            EnterCriticalSection(*LoadingLockImport);
        }

        ~LoadingLock()
        {
            LeaveCriticalSection(*LoadingLockImport);
        }

        LoadingLock(const LoadingLock&) = delete;
        LoadingLock& operator=(const LoadingLock&) = delete;
    };

    SafetyHookInline shFlush{};
    void __fastcall Flush(void* renderer, void*, void* viewport)
    {
        LoadingLock lock;
        shFlush.unsafe_thiscall(renderer, viewport);
    }

    SafetyHookInline shReleaseOcean{};
    int __fastcall ReleaseOcean(void* oceans, void*, void* surface)
    {
        LoadingLock lock;
        return shReleaseOcean.unsafe_thiscall<int>(oceans, surface);
    }

    SafetyHookInline shReleaseQueries{};
    void __cdecl ReleaseQueries()
    {
        LoadingLock lock;
        shReleaseQueries.unsafe_ccall();
    }

    // Keeps the window responsive while it waits. False when the game is being closed.
    bool HandleMessages()
    {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                PostQuitMessage(static_cast<int>(message.wParam));
                return false;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return true;
    }

    // A fullscreen device is only created for the window in front: each attempt for a window behind another one switches
    // the display mode and back, so repeated attempts made the screen flicker between the desktop and the game nonstop.
    // The window is asked to come to the front, and a fullscreen attempt waits for it (within the same 5 seconds).
    // Later attempts are repeated by the next frame, but without the first device the game ends with an error message. In
    // a window it waits for as long as another program has the display.
    void __fastcall CreateForWindow(void* renderer, void*, D3DPRESENT_PARAMETERS* parameters, HWND window)
    {
        static bool created = false;
        PixelShaders::ReleaseAll(); // of the last device, which is only gone without them
        const auto requested = *parameters;
        const auto start = GetTickCount64();
        const bool fullscreen = !requested.Windowed;
        if (fullscreen && IsWindow(window) && !InFront(window))
        {
            if (IsIconic(window))
                ShowWindow(window, SW_RESTORE);
            SetForegroundWindow(window);
        }
        for (;;)
        {
            while (fullscreen && !InFront(window) && GetTickCount64() - start < 5000 && IsWindow(window))
                Sleep(50);
            CreateDevice(renderer, nullptr, parameters, window);
            const auto device = Device(reinterpret_cast<uintptr_t>(renderer));
            if (device)
            {
                created = true;
                HookDevice(device);
                return;
            }
            const bool waits = !created && !fullscreen && CreateResult == D3DERR_DEVICELOST;
            if ((CreateResult != D3DERR_DEVICELOST && CreateResult != D3DERR_NOTAVAILABLE) ||
                (!waits && GetTickCount64() - start >= 5000) || (waits && !HandleMessages()) || !IsWindow(window))
                return;

            Sleep(100);
            *parameters = requested;
        }
    }
}

export void InitDeviceLoss()
{
    const auto d3dDrv = GetModuleHandleW(L"D3DDrv.dll");
    CreateDevice = reinterpret_cast<CreateDeviceFn>(GetProcAddress(d3dDrv, "?createDevice@UD3DRenderDevice@@QAEXAAU_D3DPRESENT_PARAMETERS_@@PAUHWND__@@@Z"));
    if (!CreateDevice)
        throw std::runtime_error("Render device creation function unavailable");

    // createDevice doesn't check the result of IDirect3D9::CreateDevice
    auto pattern = hook::module_pattern(d3dDrv, "8B 44 24 18 0F 57 C0 33 FF 80 BD ? ? ? ? 00 89 85");
    DeviceOffset = *pattern.get_first<int32_t>(18);
    static SafetyHookMid createResultHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        CreateResult = HRESULT(regs.eax);
    });

    // SetRes holds the engine loading lock outside the editor.
    pattern = hook::module_pattern(d3dDrv, "8B 15 ? ? ? ? 83 3A 00 75 ? A1 ? ? ? ? 50 FF 15 ? ? ? ? 8B 4D ? 5F 5E");
    IsEditorImport = *pattern.get_first<int**>(2);
    LoadingLockImport = *pattern.get_first<CRITICAL_SECTION**>(12);
    pattern = hook::module_pattern(d3dDrv, "53 68 ? ? ? ? 8B CE E8 ? ? ? ? 8B 4D ? 64 89 0D 00 00 00 00 5F 5E 5B 8B E5 5D C2 10 00");
    FailureReturn = reinterpret_cast<uintptr_t>(pattern.get_first(13));

    // Check after the native floating-point control word has been restored.
    pattern = hook::module_pattern(d3dDrv, "50 68 ? ? ? ? 8B CE E8 ? ? ? ? 68 00 00 03 00 68 00 00 01 00 FF 15 ? ? ? ? 83 C4 08");
    injector::MakeCALL(pattern.get_first(8), CreateForWindow, true);
    static SafetyHookMid setResHook = safetyhook::create_mid(pattern.get_first(32), [](SafetyHookContext& regs)
    {
        const auto renderDevice = uintptr_t(regs.esi);
        if (!Device(renderDevice))
        {
            if (!**IsEditorImport)
                LeaveCriticalSection(*LoadingLockImport);
            regs.eax = 0;
            regs.eip = FailureReturn;
        }
    });

    // Direct3D leaves the FPU at single precision after a reset too, but the game only went back to double precision for a
    // new device. Its clock then moved on in steps of up to 1/8 of a second, and the frame rate fell to 8.
    const auto restorePrecision = reinterpret_cast<uintptr_t>(pattern.get_first(13));
    pattern = hook::module_pattern(d3dDrv, "39 9E ? ? 00 00 89 5D FC 75");
    const auto deviceKept = reinterpret_cast<uintptr_t>(pattern.get_first(9));
    injector::WriteMemory<uint8_t>(deviceKept + 1, static_cast<uint8_t>(restorePrecision - (deviceKept + 2)), true);

    // The effects are wrapped with a reference of their own, the one from the creation was never given back
    pattern = hook::module_pattern(d3dDrv, "C6 45 FC ? 74 0D 8B 45 ? 89 07 8B 08 50 FF 51 04 EB 02 33 FF");
    for (size_t i = 0; i < 3; ++i)
        injector::MakeNOP(pattern.get(i).get<void>(13), 4, true);
    pattern = hook::module_pattern(d3dDrv, "89 BE ? ? ? ? 8B 10 50 C6 45 FC 15 FF 92 58 01 00 00");
    UnderWaterEffectOffset = *pattern.get_first<int32_t>(2);
    pattern = hook::module_pattern(d3dDrv, "8D 96 ? ? ? ? 52 6A 00 6A 22");
    HDRBufferEffectOffset = *pattern.get_first<int32_t>(2);
    pattern = hook::module_pattern(d3dDrv, "C6 45 FC 15 89 BE ? ? ? ? 75");
    GeneralEffectOffset = *pattern.get_first<int32_t>(6);
    pattern = hook::module_pattern(d3dDrv, "8D BE ? ? ? ? 8B CF E8 ? ? ? ? 33 DB 89 1D");
    ShadowsOffset = *pattern.get_first<int32_t>(2);
    ReleaseShadows = reinterpret_cast<decltype(ReleaseShadows)>(injector::GetBranchDestination(pattern.get_first(8)).as_int());

    pattern = hook::module_pattern(d3dDrv, "55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 0C A1 ? ? ? ? 53 56 57 33 FF 39 38 89 65 F0 89 7D FC 75 4E 39 3D ? ? ? ? 75 46");
    ReleaseOcclusionQueries = reinterpret_cast<decltype(ReleaseOcclusionQueries)>(pattern.get_first());
    IsSavegame = **pattern.get_first<int**>(28);
    shReleaseQueries = safetyhook::create_inline(pattern.get_first(), ReleaseQueries);
    pattern = hook::module_pattern(d3dDrv, "83 BB ? ? ? ? 00 56 89 84 24");
    FilmstripShaderOffset = *pattern.get_first<int32_t>(2);
    pattern = hook::module_pattern(d3dDrv, "8B 8C 81 ? ? ? ? 53 56 57 89 65 F0 C7 45 FC 00 00 00 00 E8");
    BasicStreamsOffset = *pattern.get_first<int32_t>(3);

    shDeleteResources = safetyhook::create_inline(GetProcAddress(d3dDrv, "?deleteResources@UD3DRenderDevice@@QAEXXZ"), DeleteResources);
    shSetRes = safetyhook::create_inline(GetProcAddress(d3dDrv, "?SetRes@UD3DRenderDevice@@UAEHPAVUViewport@@HHH@Z"), SetRes);
    shFlush = safetyhook::create_inline(GetProcAddress(d3dDrv, "?Flush@UD3DRenderDevice@@UAEXPAVUViewport@@@Z"), Flush);
    pattern = hook::module_pattern(d3dDrv, "55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 0C 53 56 57 8B 7D 08 89 65 F0 8B D1 C7 45 FC 00 00 00 00 33 C0 90 3B 82 AC 06 00 00");
    shReleaseOcean = safetyhook::create_inline(pattern.get_first(), ReleaseOcean);
    shPresent = safetyhook::create_inline(GetProcAddress(d3dDrv, "?Present@UD3DRenderDevice@@UAEXPAVUViewport@@H@Z"), Present);
    pattern = hook::module_pattern(d3dDrv, "55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 0C 53 56 8B 75 08 85 F6 57 8B D9 89 65 F0 C7 45 FC 00 00 00 00 89 73 3C");
    shCreateStream = safetyhook::create_inline(pattern.get_first(), CreateStream);
    pattern = hook::module_pattern(d3dDrv, "55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 10 53 56 8B F1 8B 4E 04 57 89 65 F0 6A 0C");
    shLockStream = safetyhook::create_inline(pattern.get_first(), LockStream);
    pattern = hook::module_pattern(d3dDrv, "55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 0C 53 56 8B F1 8B 4E 04 57 89 65 F0 6A 0D");
    shUnlockStream = safetyhook::create_inline(pattern.get_first(), UnlockStream);

    // The start of a frame used the device without looking whether there is one. No frame is drawn then, like while the
    // device is lost, and the next one tries again.
    EngineObject = reinterpret_cast<void**>(GetProcAddress(GetModuleHandleW(L"Engine.dll"), "?GEngineObject@@3PAVUEngine@@A"));
    InitImpactGraphic = reinterpret_cast<decltype(InitImpactGraphic)>(GetProcAddress(GetModuleHandleW(L"Engine.dll"), "?InitGraphic@FImpactManager@@QAEXPAVURenderDevice@@@Z"));
    pattern = hook::module_pattern(d3dDrv, "33 C0 8B 4D F4 64 89 0D 00 00 00 00 5F 5E 5B 8B E5 5D C2 0C 00");
    LockFailed = reinterpret_cast<uintptr_t>(pattern.get_first());
    pattern = hook::module_pattern(d3dDrv, "3B C6 75 17 8B 15");
    static auto RecreatedHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (!regs.eax)
            return;
        *reinterpret_cast<int*>(regs.ebp - 0x14) = 1; // the basic streams are made again at the end
        if (std::exchange(ImpactGraphicPending, false))
            InitImpactGraphic(*reinterpret_cast<void**>(uintptr_t(*EngineObject) + 0x5C), reinterpret_cast<void*>(regs.edi));
    });
    pattern = hook::module_pattern(d3dDrv, "8B 87 ? ? ? ? 8B 08 89 75 FC 50 C6 45 FC 03 FF 51 0C");
    static auto StartFrameHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (!Device(regs.edi))
            regs.eip = LockFailed;
    });
    pattern = hook::module_pattern(d3dDrv, "A1 ? ? ? ? 8B 08 8B 49 5C 57 FF 15 ? ? ? ? E9");
    static auto ResetDoneHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (!Device(regs.edi))
        {
            ImpactGraphicPending = true;
            regs.eip = LockFailed;
        }
    });

    // The progress bar of saving and loading and the full screen movies drew on even when no frame could be started. The
    // bar leaves the picture out then, a movie waits for the device.
    const auto engine = GetModuleHandleW(L"Engine.dll");
    pattern = hook::module_pattern(engine, "FF 90 90 00 00 00 8B 4D F4 5F 5E B8 01 00 00 00 64 89 0D 00 00 00 00 5B 8B E5 5D C2 04 00");
    ProgressDone = reinterpret_cast<uintptr_t>(pattern.get_first(6));
    const auto skipProgress = [](SafetyHookContext& regs)
    {
        if (!regs.eax)
            regs.eip = ProgressDone;
    };
    pattern = hook::module_pattern(engine, "FF 92 88 00 00 00 DB 45 ? 8B 45 ? F3 0F 2A 4D");
    static auto ProgressHook = safetyhook::create_mid(pattern.get_first(6), skipProgress);
    pattern = hook::module_pattern(engine, "FF 90 88 00 00 00 8B 45 ? 8B 4E 50 8B 11 68 B0 AF 2F 3F");
    static auto ProgressEndHook = safetyhook::create_mid(pattern.get_first(6), skipProgress);
    pattern = hook::module_pattern(engine, "6A 00 FF 92 90 00 00 00 85 DB 74 0B 8B 06");
    IntroFrameDone = reinterpret_cast<uintptr_t>(pattern.get_first(8));
    pattern = hook::module_pattern(engine, "FF 92 88 00 00 00 8B 97 88 00 00 00 8B 4E 44 8B 01");
    static auto IntroFrameHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
    {
        if (!regs.eax)
            regs.eip = IntroFrameDone;
    });
    pattern = hook::module_pattern(engine, "83 BF 88 00 00 00 00 6A 00 74 ? 8B 43 48 8B 48 30 8B 09 8B 11 6A 00 FF 92 88 00 00 00");
    MovieFrame = reinterpret_cast<uintptr_t>(pattern.get_first());
    static auto MovieFrameHook = safetyhook::create_mid(pattern.get_first(29), [](SafetyHookContext& regs)
    {
        if (!regs.eax)
            regs.eip = MovieFrame;
    });

    pattern = hook::module_pattern(d3dDrv, "6A 00 56 FF 50 50 5F 5E 5D 5B 83 C4 08 C2 04 00");
    FilmstripMaskDone = reinterpret_cast<uintptr_t>(pattern.get_first(6));
    pattern = hook::module_pattern(d3dDrv, "8B 06 8B 10 6A 00 6A 00 8D 4C 24");
    static auto FilmstripMaskHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (!*reinterpret_cast<void**>(regs.esi))
            regs.eip = FilmstripMaskDone;
    });
}
