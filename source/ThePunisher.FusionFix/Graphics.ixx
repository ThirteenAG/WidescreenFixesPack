module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/FrameLimit.hpp"
#include <minidx8/d3d8.h>
#ifdef ASI_OVERLAY
#include "overlay/shaders/Page.hpp"
#endif

export module Graphics;

import MenuLayout;

// Anisotropic filtering, multisampling and the per-frame work of the fix on the game's Direct3D 8 device. The hooks
// are on the device's own methods, so they work with every Direct3D 8 runtime: the loader's conversion to Direct3D 9,
// the system's Direct3D 8 and wrappers.
//
// The game draws the 3D scene, the HUD and the menus into a screen-sized texture and copies that to the back buffer
// at the end of the frame, so a multisampled back buffer would not smooth anything. Multisampling goes on that
// texture instead: while the game draws into it, a multisampled surface and depth buffer of the same size stand in,
// and the samples are resolved into the texture whenever the game reads it.
export namespace PunisherGraphics
{
    // Per-frame work of the fix (input, menu state) and the frame rate cap, for a runtime whose Present the Direct3D 9
    // side doesn't see
    inline void (*Frame)() = nullptr;
    inline int (*FrameLimit)() = nullptr;
    // Set when the Direct3D 9 side handled the frame (per-frame work and cap)
    inline std::atomic_bool RuntimeFrame{};

    inline std::atomic_int RequestedAnisotropy{};
    inline std::atomic_int RequestedSamples{};

    inline IDirect3D8*(WINAPI* NativeCreate8)(UINT){};
    inline SafetyHookInline CreateDeviceHook, PresentHook, ResetHook, SetRenderTargetHook, SetTextureHook, StageStateHook;

    inline GameRef<IDirect3DTexture8*> SceneTexture;
    inline GameRef<IDirect3DSurface8*> SceneSurface;
    inline GameRef<IDirect3DSurface8*> SceneDepth;

    // The game adds a grey of offset + scale * brightness over every finished frame. The console game adds 8 + 24 *
    // brightness, so its blacks stay darker and its whites don't clip as early.
    namespace Levels
    {
        inline int Scale = 32;
        inline float Offset = 15.0f;
        inline int NativeScale = 32;
        inline float NativeOffset = 15.0f;
        inline bool Console = true;
        inline int(__cdecl* Fill)(int, int, int, int, int, int){};

        // The console picture has nothing beside it, so the black sides of the menus and loading screens stay black
        inline int __cdecl FillFrame(int x, int y, int width, int height, int mode, int flags)
        {
            const bool sides = PunMenuLayout::SidesFilled.exchange(false, std::memory_order_relaxed);
            if (Console && sides)
                return Fill(PunMenuLayout::Left, PunMenuLayout::Top, PunMenuLayout::FrameWidth, PunMenuLayout::FrameHeight, mode, flags);
            return Fill(x, y, width, height, mode, flags);
        }
    }

    namespace Filtering
    {
        inline int Level = 0;
        inline DWORD MaxLevel = 0;
        inline bool Supported = false;

        inline HRESULT STDMETHODCALLTYPE SetStageState(IDirect3DDevice8* device, DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
        {
            // Point filtering (text, pixel-exact pictures) stays as it is
            if (Level > 1)
            {
                if (type == D3DTSS_MAXANISOTROPY)
                    value = DWORD(Level);
                else if (type == D3DTSS_MINFILTER && (value == D3DTEXF_LINEAR || value == D3DTEXF_ANISOTROPIC))
                {
                    StageStateHook.unsafe_stdcall<HRESULT>(device, stage, D3DTSS_MAXANISOTROPY, DWORD(Level));
                    value = D3DTEXF_ANISOTROPIC;
                }
            }
            return StageStateHook.unsafe_stdcall<HRESULT>(device, stage, type, value);
        }

        // Called before a Present: the next frame uses the selected level
        inline void Update(IDirect3DDevice8* device)
        {
            const int requested = RequestedAnisotropy.load(std::memory_order_relaxed);
            if (requested == Level)
                return;
            if (!StageStateHook)
            {
                if (requested <= 1)
                    return;
                D3DCAPS8 caps{};
                Supported = SUCCEEDED(device->GetDeviceCaps(&caps)) && (caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC);
                MaxLevel = std::max<DWORD>(1, caps.MaxAnisotropy);
                if (!Supported)
                    return;
                auto methods = *reinterpret_cast<void***>(device);
                StageStateHook = safetyhook::create_inline(methods[63], SetStageState);
            }
            Level = requested > 1 ? int(std::min<DWORD>(DWORD(requested), MaxLevel)) : 0;
            // The game sets its filters when it binds a material; set the current ones again in the new mode
            for (DWORD stage = 0; stage < 8; ++stage)
            {
                DWORD filter = 0;
                if (SUCCEEDED(device->GetTextureStageState(stage, D3DTSS_MINFILTER, &filter)) &&
                    (filter == D3DTEXF_LINEAR || filter == D3DTEXF_ANISOTROPIC))
                    SetStageState(device, stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
            }
        }
    }

    namespace Multisampling
    {
        // The loading screens draw from another thread
        inline std::recursive_mutex Mutex;
        inline int Samples = 0;
        inline bool Unsupported = false;
        inline IDirect3DSurface8* Target{};
        inline IDirect3DSurface8* Depth{};
        inline IDirect3DSurface8* Source{};
        inline bool Bound = false;
        inline bool Dirty = false;

        inline void Release()
        {
            if (Target)
                Target->Release();
            if (Depth)
                Depth->Release();
            Target = Depth = Source = nullptr;
            Bound = Dirty = false;
        }

        inline bool Create(IDirect3DDevice8* device, IDirect3DSurface8* scene, IDirect3DSurface8* depth)
        {
            if (Target && Source == scene)
                return true;
            Release();
            if (Unsupported || !depth)
                return false;
            D3DSURFACE_DESC color{}, stencil{};
            if (FAILED(scene->GetDesc(&color)) || FAILED(depth->GetDesc(&stencil)))
                return false;
            for (int samples = Samples; samples > 1; samples /= 2)
            {
                IDirect3DSurface8* target{};
                IDirect3DSurface8* buffer{};
                if (FAILED(device->CreateRenderTarget(color.Width, color.Height, color.Format, D3DMULTISAMPLE_TYPE(samples), FALSE, &target)))
                    continue;
                if (FAILED(device->CreateDepthStencilSurface(color.Width, color.Height, stencil.Format, D3DMULTISAMPLE_TYPE(samples), &buffer)))
                {
                    target->Release();
                    continue;
                }
                // Resolving needs a runtime that copies from multisampled surfaces (Direct3D 8 itself can't)
                if (FAILED(device->CopyRects(target, nullptr, 0, scene, nullptr)))
                {
                    target->Release();
                    buffer->Release();
                    Unsupported = true;
                    return false;
                }
                Target = target;
                Depth = buffer;
                Source = scene;
                return true;
            }
            Unsupported = true;
            return false;
        }

        inline void Resolve(IDirect3DDevice8* device)
        {
            if (Dirty && Target && Source)
                device->CopyRects(Target, nullptr, 0, Source, nullptr);
            Dirty = Bound;
        }

        inline HRESULT STDMETHODCALLTYPE SetRenderTarget(IDirect3DDevice8* device, IDirect3DSurface8* target, IDirect3DSurface8* depth)
        {
            const std::lock_guard lock(Mutex);
            if (target && Samples > 1 && target == SceneSurface.get() && depth == SceneDepth.get() && Create(device, target, depth))
            {
                const auto result = SetRenderTargetHook.unsafe_stdcall<HRESULT>(device, Target, Depth);
                if (SUCCEEDED(result))
                {
                    Bound = Dirty = true;
                    return result;
                }
            }
            const auto result = SetRenderTargetHook.unsafe_stdcall<HRESULT>(device, target, depth);
            // The shadow pass sets the stand-in back after drawing its maps
            if (SUCCEEDED(result))
            {
                Bound = target && target == Target;
                Dirty = Dirty || Bound;
            }
            return result;
        }

        inline HRESULT STDMETHODCALLTYPE SetTexture(IDirect3DDevice8* device, DWORD stage, IDirect3DBaseTexture8* texture)
        {
            if (texture && texture == SceneTexture.get())
            {
                const std::lock_guard lock(Mutex);
                Resolve(device);
            }
            return SetTextureHook.unsafe_stdcall<HRESULT>(device, stage, texture);
        }

        inline HRESULT STDMETHODCALLTYPE Reset(IDirect3DDevice8* device, D3DPRESENT_PARAMETERS* parameters)
        {
            {
                const std::lock_guard lock(Mutex);
                Release();
                Unsupported = false;
            }
            return ResetHook.unsafe_stdcall<HRESULT>(device, parameters);
        }

        // Called before a Present, when the game draws into the back buffer's copies: the next frame uses the selected
        // sample count
        inline void Update(IDirect3DDevice8* device)
        {
            const int requested = RequestedSamples.load(std::memory_order_relaxed);
            const std::lock_guard lock(Mutex);
            if (requested == Samples || Bound)
                return;
            if (requested > 1 && !SetRenderTargetHook)
            {
                auto methods = *reinterpret_cast<void***>(device);
                ResetHook = safetyhook::create_inline(methods[14], Reset);
                SetTextureHook = safetyhook::create_inline(methods[61], SetTexture);
                SetRenderTargetHook = safetyhook::create_inline(methods[31], SetRenderTarget);
            }
            Release();
            Unsupported = false;
            Samples = requested > 1 ? requested : 0;
        }
    }

    // Lighting of characters and other lit objects
    namespace CharacterLighting
    {
        inline GameRef<IDirect3DDevice8*> Device;
        inline GameRef<int> DetailLevel;
        inline SafetyHookInline MaterialHook;

        // One light of an object: its index in the level's light table, how strongly it reaches the object, its share
        // as ambient and as directional light, and whether it's the brightest one, which makes the highlights
        struct LightEntry
        {
            int Index;
            float Reach;
            float Ambient;
            float Diffuse;
            uint8_t Brightest;
            uint8_t Pad[3];
            float Direction[4];
        };
        static_assert(sizeof(LightEntry) == 36);

        // The highlight: the console game adds white reach / 2 * strength * (R.V)^sharpness after texturing, from the
        // brightest light only. The port prepared it for its high detail levels, but then switched specular lighting
        // off at exactly those levels, so it never showed; the other lights kept a highlight colour from earlier draws.
        inline void SetLight(SafetyHookContext& ctx)
        {
            const auto entry = reinterpret_cast<const LightEntry*>(ctx.esi);
            auto& light = *reinterpret_cast<D3DLIGHT8*>(ctx.esp + 0x10);
            const float highlight = entry->Brightest && entry->Diffuse != 0.0f && DetailLevel > 2 ? std::clamp(entry->Reach * 0.5f, 0.0f, 1.0f) : 0.0f;
            light.Specular = { highlight, highlight, highlight, 1.0f };
        }

        // Direct3D measures the highlight with the half vector instead of the reflection, which needs about four times
        // the exponent for a highlight of the same size
        inline void __cdecl SetMaterial(uint8_t strength, uint8_t sharpness)
        {
            D3DMATERIAL8 material{};
            Device->GetMaterial(&material);
            const float value = strength * 0.01f;
            material.Specular = { value, value, value, 1.0f };
            material.Power = (2.0f + sharpness * 0.28f) * 4.0f;
            Device->SetMaterial(&material);
        }

        inline void Init()
        {
            auto specular = hook::pattern("83 3D ? ? ? ? 03 A1 ? ? ? ? 7D 12 8B 08 6A 01 6A 1D").get_first<uint8_t>();
            DetailLevel.SetAddress(*reinterpret_cast<int**>(specular + 2));
            Device.SetAddress(*reinterpret_cast<IDirect3DDevice8***>(specular + 8));
            // Specular lighting on from the detail level where the game prepares the highlight
            injector::WriteMemory<uint8_t>(specular + 12, 0x7C, true);

            auto light = hook::pattern("A1 ? ? ? ? 8B 10 8D 7C 24 10 57 51 50 FF 92 B0 00 00 00").get_first();
            static auto lightHook = safetyhook::create_mid(light, SetLight);
            MaterialHook = safetyhook::create_inline(hook::pattern("83 EC 44 0F B6 44 24 48 0F B6 4C 24 4C 89 44 24 48 A1").get_first(), SetMaterial);
        }
    }

    inline HRESULT STDMETHODCALLTYPE Present(IDirect3DDevice8* device, const RECT* source, const RECT* destination, HWND window, const RGNDATA* dirty)
    {
        Filtering::Update(device);
        Multisampling::Update(device);
        const auto result = PresentHook.unsafe_stdcall<HRESULT>(device, source, destination, window, dirty);
        if (!RuntimeFrame.exchange(false, std::memory_order_relaxed))
        {
            // No Direct3D 9 Present ran for this frame
            static FrameLimit::Pacer pacer;
            if (Frame)
                Frame();
            pacer.Wait(FrameLimit ? FrameLimit() : 0);
        }
        return result;
    }

    inline HRESULT STDMETHODCALLTYPE CreateDevice(IDirect3D8* d3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD behavior,
        D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice8** device)
    {
        const auto result = CreateDeviceHook.unsafe_stdcall<HRESULT>(d3d, adapter, type, window, behavior, parameters, device);
        if (SUCCEEDED(result) && device && *device && !PresentHook)
        {
            auto methods = *reinterpret_cast<void***>(*device);
            PresentHook = safetyhook::create_inline(methods[15], Present);
        }
#ifdef ASI_OVERLAY
        if (SUCCEEDED(result) && device)
            asi_overlay::shaders::Attach8(*device);
#endif
        return result;
    }

    inline IDirect3D8* WINAPI Create8(UINT version)
    {
        auto d3d = NativeCreate8(version);
        if (d3d && !CreateDeviceHook)
        {
            auto methods = *reinterpret_cast<void***>(d3d);
            CreateDeviceHook = safetyhook::create_inline(methods[15], CreateDevice);
        }
        return d3d;
    }

    inline void Init(void (*frame)(), int (*frameLimit)())
    {
        Frame = frame;
        FrameLimit = frameLimit;
        CharacterLighting::Init();
        // The game's render-target texture, its surface and the depth buffer it draws the scene with
        auto targets = hook::pattern("68 ? ? ? ? 53 52 6A 01 6A 01 8B F8 A1 ? ? ? ? 8B 08 57 56 50 FF 51 50 A1 ? ? ? ? 8B 08 68 ? ? ? ? 53 50 FF 51 3C 8B 0D ? ? ? ? A1");
        SceneTexture.SetAddress(*targets.get_first<IDirect3DTexture8**>(1));
        SceneSurface.SetAddress(*targets.get_first<IDirect3DSurface8**>(34));
        SceneDepth.SetAddress(*targets.get_first<IDirect3DSurface8**>(45));

        // The brightness pass reads its scale and offset from our values
        auto levels = hook::pattern("DB 05 ? ? ? ? 83 C4 04 A3 ? ? ? ? D8 0D ? ? ? ? D8 05 ? ? ? ? E8");
        Levels::NativeScale = **levels.get_first<int*>(2);
        Levels::NativeOffset = **levels.get_first<float*>(22);
        injector::WriteMemory<const int*>(levels.get_first(2), &Levels::Scale, true);
        injector::WriteMemory<const float*>(levels.get_first(22), &Levels::Offset, true);
        auto levelsFill = hook::pattern("52 50 E8 ? ? ? ? 50 E8 ? ? ? ? 50 6A 00 6A 00 E8 ? ? ? ? 83 C4 18 68 40 42 0F 00");
        Levels::Fill = injector::MakeCALL(levelsFill.get_first(18), Levels::FillFrame, true).get();
        ObservePunisherSetting("GRAPHICS.PS2Levels", []()
        {
            const bool console = PunisherNumericSetting("GRAPHICS.PS2Levels", 1) != 0;
            Levels::Console = console;
            Levels::Scale = console ? 24 : Levels::NativeScale;
            Levels::Offset = console ? 8.0f : Levels::NativeOffset;
        });

        ObservePunisherSetting("GRAPHICS.AnisotropicFiltering", []()
        {
            RequestedAnisotropy.store(std::clamp(PunisherNumericSetting("GRAPHICS.AnisotropicFiltering", 16), 0, 16), std::memory_order_relaxed);
        });
        ObservePunisherSetting("GRAPHICS.MSAA", []()
        {
            RequestedSamples.store(std::clamp(PunisherNumericSetting("GRAPHICS.MSAA", 4), 0, 8), std::memory_order_relaxed);
        });

        // The import leads to whichever Direct3D 8 runtime the game uses
        auto imports = IATHook::Replace(GetModuleHandleW(nullptr), "d3d8.dll", std::forward_as_tuple("Direct3DCreate8", Create8));
        NativeCreate8 = reinterpret_cast<decltype(NativeCreate8)>(imports.at("Direct3DCreate8").get());
    }
}
