module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include <d3dx9.h>

export module ConsoleGraphics;

import ComVars;

// The Xbox 360 version's picture. The scene is drawn in high dynamic range and the game's colour filter is replaced
// by the console's: an exposure that adapts to the scene, the glow of the bright sky and the console's colours.
namespace ConsoleGraphics
{
    // The colours of a situation, as in the game's attribute database
    struct Look
    {
        float DetailCurve[4][4];
        float BlackCurve[4][4];
        float ColourCurve[4][4];
        float Tint[4];
        float ColourIntensity;
        float Desaturation;
        float DetailIntensity;
        float BlackIntensity;
    };
    static_assert(sizeof(Look) == 224);

    #define DETAIL_CURVE { { 0.0f, 0.9f }, { 0.326923f, 0.947368f }, { 0.682692f, 0.894737f }, { 1.0f, 0.078947f } }
    constexpr Look DrivingLook
    {
        DETAIL_CURVE,
        { { 0.0f, 0.15f }, { 0.302013f, 0.35f }, { 0.511737f, 0.982759f }, { 1.0f, 1.0f } },
        { { 0.0f, 0.342105f }, { 0.448598f, 0.394737f }, { 0.784037f, 0.931035f }, { 1.0f, 0.421053f } },
        { 0.85f, 0.75f, 0.25f, 1.0f }, 1.65f, 0.5f, 0.0f, 0.8f,
    };
    constexpr Look PursuitLook
    {
        DETAIL_CURVE,
        { { 0.0f, 0.24f }, { 0.214765f, 0.517241f }, { 0.503356f, 1.068966f }, { 1.0f, 1.0f } },
        { { 0.0f, 0.3f }, { 0.448598f, 0.394737f }, { 0.784037f, 0.931035f }, { 1.0f, 0.421053f } },
        { 0.56f, 0.78f, 0.93f, 1.0f }, 1.65f, 0.34f, 0.0f, 1.0f,
    };
    constexpr Look CutsceneLook
    {
        DETAIL_CURVE,
        { { 0.0f, 0.0f }, { 0.102564f, 0.657895f }, { 0.538462f, 1.052632f }, { 1.0f, 1.0f } },
        { { -0.017241f, 0.62069f }, { 0.344828f, 0.758621f }, { 0.586207f, 0.637931f }, { 1.0f, 0.431035f } },
        { 0.05f, 0.05f, 0.8f, 1.0f }, 1.5f, 0.5f, 1.0f, 0.25f,
    };
    #undef DETAIL_CURVE

    // The game's object behind its colour filter
    struct VisualTreatment
    {
        uint8_t gap0[16];
        float BlackCurve[4][4];
        float ColourCurve[4][4];
        float BlackIntensity;       // +144
        float ColourIntensity;
        float Desaturation;
        float gap156;
        float Tint[4];              // +160
        uint8_t gap176[196];
        float Flash;                // +372, added to the brightness
        float gap376;
        float VignetteStrength;     // +380
        uint8_t gap384[12];
        Look* Driving;              // +396
        uint8_t gap400[16];
        Look* Pursuit;              // +416
        uint8_t gap420[16];
        Look* Cutscene;             // +436
        uint8_t gap440[56];
        uint8_t** Vignette;         // +496
    };
    static_assert(offsetof(VisualTreatment, Tint) == 160 && offsetof(VisualTreatment, Flash) == 372);
    static_assert(offsetof(VisualTreatment, Driving) == 396 && offsetof(VisualTreatment, Vignette) == 496);

    // One of the game's views and the surfaces it is drawn to
    struct View
    {
        int Index;
        int gap4;
        IDirect3DSurface9* Colour;
        IDirect3DSurface9* Depth;
        int gap16;
        int Width;
        int Height;
    };
    static_assert(sizeof(View) == 28);

    GameRef<IDirect3DSurface9*> BackBuffer;
    GameRef<VisualTreatment*> Treatment;
    GameRef<int> CurrentPicture;
    IDirect3DSurface9** PictureSurfaces = nullptr;      // two, the game's passes go from one to the other
    IDirect3DTexture9** Pictures = nullptr;
    View* Views = nullptr;

    const int* pEnabled = nullptr;
    SafetyHookInline RenderFrameHook;

    struct Target
    {
        IDirect3DTexture9* Texture = nullptr;
        IDirect3DSurface9* Surface = nullptr;
        UINT Width = 0;
        UINT Height = 0;

        bool Create(IDirect3DDevice9* device, UINT width, UINT height, D3DFORMAT format)
        {
            Width = width;
            Height = height;
            return SUCCEEDED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &Texture, nullptr))
                && SUCCEEDED(Texture->GetSurfaceLevel(0, &Surface));
        }

        void Release()
        {
            if (Surface)
                Surface->Release();
            if (Texture)
                Texture->Release();
            *this = {};
        }
    };

    ID3DXEffect* Effect = nullptr;
    IDirect3DSurface9* Scene = nullptr;     // the back buffer's size and anti-aliasing, in high dynamic range
    Target ScenePictures[2];
    Target Quarter, Bright, BrightBlurred, Glow[2], Averages[3], Adapted[2];
    int AdaptedIndex = 0;
    bool AdaptedValid = false;
    bool CreationFailed = false;
    std::chrono::steady_clock::time_point LastFrame;

    // While a frame is drawn in high dynamic range: what the game's pointers held
    bool Drawing = false;
    bool Finished = false;
    IDirect3DSurface9* GameBackBuffer = nullptr;
    IDirect3DSurface9* GameSurfaces[2]{};
    IDirect3DTexture9* GamePictures[2]{};

    void ReleaseTargets()
    {
        for (auto target : { &ScenePictures[0], &ScenePictures[1], &Quarter, &Bright, &BrightBlurred, &Glow[0], &Glow[1],
            &Averages[0], &Averages[1], &Averages[2], &Adapted[0], &Adapted[1] })
            target->Release();
        if (Scene)
        {
            Scene->Release();
            Scene = nullptr;
        }
        AdaptedValid = false;
    }

    void Release()
    {
        ReleaseTargets();
        if (Effect)
        {
            Effect->Release();
            Effect = nullptr;
        }
        CreationFailed = false;
    }

    bool CreateTargets(IDirect3DDevice9* device)
    {
        if (Scene)
            return true;
        if (CreationFailed)
            return false;
        CreationFailed = true;

        static const bool d3dxPresent = LoadLibraryW(L"d3dx9_43.dll") != nullptr;
        if (!d3dxPresent)
            return false;
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&CreateTargets), &module);
        if (!Effect && FAILED(D3DXCreateEffectFromResourceA(device, module, "CONSOLEGRAPHICS", nullptr, nullptr, 0, nullptr, &Effect, nullptr)))
            return false;

        D3DSURFACE_DESC desc{};
        BackBuffer.get()->GetDesc(&desc);
        // The small pictures have the console's height, so that the glow is as wide at any resolution
        auto width = [&](UINT height) { return (std::max)(MulDiv(height, desc.Width, desc.Height), 1); };
        const bool created = ScenePictures[0].Create(device, desc.Width, desc.Height, D3DFMT_A16B16G16R16F)
            && ScenePictures[1].Create(device, desc.Width, desc.Height, D3DFMT_A16B16G16R16F)
            && Quarter.Create(device, width(180), 180, D3DFMT_A8R8G8B8)
            && Bright.Create(device, width(180), 180, D3DFMT_A8R8G8B8)
            && BrightBlurred.Create(device, width(180), 180, D3DFMT_A8R8G8B8)
            && Glow[0].Create(device, width(90), 90, D3DFMT_A8R8G8B8)
            && Glow[1].Create(device, width(90), 90, D3DFMT_A8R8G8B8)
            && Averages[0].Create(device, 64, 64, D3DFMT_R16F)
            && Averages[1].Create(device, 16, 16, D3DFMT_R16F)
            && Averages[2].Create(device, 4, 4, D3DFMT_R16F)
            && Adapted[0].Create(device, 1, 1, D3DFMT_R32F)
            && Adapted[1].Create(device, 1, 1, D3DFMT_R32F)
            && SUCCEEDED(device->CreateRenderTarget(desc.Width, desc.Height, D3DFMT_A16B16G16R16F, desc.MultiSampleType, desc.MultiSampleQuality, FALSE, &Scene, nullptr));
        if (!created)
        {
            ReleaseTargets();
            return false;
        }
        CreationFailed = false;
        return true;
    }

    // What the passes change beside the state blocks of the effect
    class DeviceState
    {
    public:
        explicit DeviceState(IDirect3DDevice9* device) : Device(device)
        {
            Device->GetRenderTarget(0, &Colour);
            Device->GetDepthStencilSurface(&Depth);
            Device->GetVertexDeclaration(&Declaration);
            Device->GetFVF(&FVF);
            Device->GetViewport(&Viewport);
            Device->SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
        }

        ~DeviceState()
        {
            Device->SetRenderTarget(0, Colour);
            Device->SetDepthStencilSurface(Depth);
            Device->SetViewport(&Viewport);
            if (Declaration)
                Device->SetVertexDeclaration(Declaration);
            else
                Device->SetFVF(FVF);
            for (IUnknown* object : { static_cast<IUnknown*>(Colour), static_cast<IUnknown*>(Depth), static_cast<IUnknown*>(Declaration) })
            {
                if (object)
                    object->Release();
            }
        }

        DeviceState(const DeviceState&) = delete;
        DeviceState& operator=(const DeviceState&) = delete;

    private:
        IDirect3DDevice9* Device;
        IDirect3DSurface9* Colour = nullptr;
        IDirect3DSurface9* Depth = nullptr;
        IDirect3DVertexDeclaration9* Declaration = nullptr;
        DWORD FVF = 0;
        D3DVIEWPORT9 Viewport{};
    };

    void Draw(IDirect3DDevice9* device, const char* technique, UINT width, UINT height)
    {
        const D3DVIEWPORT9 viewport{ 0, 0, width, height, 0.0f, 1.0f };
        device->SetViewport(&viewport);

        struct Vertex { float x, y, z, u, v; };
        const float x = 1.0f / width;
        const float y = 1.0f / height;
        const Vertex quad[4] =
        {
            { -1.0f - x, 1.0f + y, 1.0f, 0.0f, 0.0f },
            { 1.0f - x, 1.0f + y, 1.0f, 1.0f, 0.0f },
            { -1.0f - x, -1.0f + y, 1.0f, 0.0f, 1.0f },
            { 1.0f - x, -1.0f + y, 1.0f, 1.0f, 1.0f },
        };
        Effect->SetTechnique(technique);
        UINT passes = 0;
        if (FAILED(Effect->Begin(&passes, 0)))
            return;
        if (SUCCEEDED(Effect->BeginPass(0)))
        {
            device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
            Effect->EndPass();
        }
        Effect->End();
    }

    void Draw(IDirect3DDevice9* device, const char* technique, const Target& target, IDirect3DTexture9* source, float texelX, float texelY)
    {
        const float texel[2] = { texelX, texelY };
        Effect->SetTexture("SourceTex", source);
        Effect->SetFloatArray("TexelSize", texel, 2);
        device->SetRenderTarget(0, target.Surface);
        Draw(device, technique, target.Width, target.Height);
    }

    void Shrink(IDirect3DDevice9* device, const char* technique, const Target& target, IDirect3DTexture9* source)
    {
        Draw(device, technique, target, source, 1.0f / target.Width, 1.0f / target.Height);
    }

    // The curves of the colour filter as cubic polynomials: the black curve in x, the tinted colour curve in yzw
    void SetCurves(const VisualTreatment& treatment)
    {
        auto polynomial = [](const float (&curve)[4][4], float (&out)[4])
        {
            const float y0 = curve[0][1], y1 = curve[1][1], y2 = curve[2][1], y3 = curve[3][1];
            out[0] = y0;
            out[1] = 3.0f * (y1 - y0);
            out[2] = 3.0f * (y0 + y2) - 6.0f * y1;
            out[3] = 3.0f * (y1 - y2) + y3 - y0;
        };
        float black[4], colour[4], coefficients[4][4];
        polynomial(treatment.BlackCurve, black);
        polynomial(treatment.ColourCurve, colour);
        for (int i = 0; i < 4; i++)
        {
            coefficients[i][0] = black[i] * treatment.BlackIntensity + (i == 0 ? 1.0f - treatment.BlackIntensity : 0.0f);
            for (int j = 0; j < 3; j++)
                coefficients[i][j + 1] = colour[i] * treatment.ColourIntensity * treatment.Tint[j];
        }
        Effect->SetFloatArray("Coeffs", coefficients[0], 16);
    }

    // The console adapts by a share of the difference with every frame, at 30 frames per second
    void SetAdaptSpeed()
    {
        const auto now = std::chrono::steady_clock::now();
        const float frames = std::chrono::duration<float>(now - LastFrame).count() * 30.0f;
        LastFrame = now;
        float speed[2] = { 1.0f, 1.0f };
        if (AdaptedValid && frames < 30.0f)
        {
            speed[0] = 1.0f - std::pow(1.0f - 0.02f, frames);
            speed[1] = 1.0f - std::pow(1.0f - 0.015f, frames);
        }
        Effect->SetFloatArray("AdaptSpeed", speed, 2);
        AdaptedValid = true;
    }

    void RestoreGamePointers()
    {
        for (int i = 0; i < 2; i++)
        {
            PictureSurfaces[i] = GameSurfaces[i];
            Pictures[i] = GamePictures[i];
        }
        for (int i : { 0, 2 })
        {
            if (Views[i].Colour == Scene)
                Views[i].Colour = GameBackBuffer;
        }
        BackBuffer = GameBackBuffer;
        Drawing = false;
    }

    // Brings the scene to the back buffer; the game draws to it from here
    void Finish(IDirect3DTexture9* picture, bool filter)
    {
        IDirect3DDevice9* device = Direct3DDevice;
        RestoreGamePointers();
        Finished = true;
        {
            DeviceState state(device);
            device->SetDepthStencilSurface(nullptr);

            Shrink(device, "Quarter", Quarter, picture);
            Shrink(device, "Luminance", Averages[0], Quarter.Texture);
            Shrink(device, "Average", Averages[1], Averages[0].Texture);
            Shrink(device, "Average", Averages[2], Averages[1].Texture);
            SetAdaptSpeed();
            Effect->SetTexture("AdaptedTex", Adapted[AdaptedIndex].Texture);
            AdaptedIndex ^= 1;
            Draw(device, "Adapt", Adapted[AdaptedIndex], Averages[2].Texture, 1.0f, 1.0f);
            Effect->SetTexture("AdaptedTex", Adapted[AdaptedIndex].Texture);

            Shrink(device, "BrightSource", BrightBlurred, picture);
            Shrink(device, "BrightPass", Bright, BrightBlurred.Texture);
            Draw(device, "Blur", BrightBlurred, Bright.Texture, 1.0f / Bright.Width, 1.0f / Bright.Height);
            Shrink(device, "Average", Glow[0], BrightBlurred.Texture);
            Draw(device, "Bloom", Glow[1], Glow[0].Texture, 1.0f / Glow[0].Width, 0.0f);
            Draw(device, "Bloom", Glow[0], Glow[1].Texture, 0.0f, 1.0f / Glow[1].Height);

            const auto treatment = Treatment.get();
            if (filter)
            {
                SetCurves(*treatment);
                Effect->SetFloat("Desaturation", treatment->Desaturation);
                Effect->SetFloat("Brightness", 1.0f + treatment->Flash);
                Effect->SetFloat("VignetteStrength", treatment->VignetteStrength);
                Effect->SetTexture("VignetteTex", *reinterpret_cast<IDirect3DTexture9**>(*treatment->Vignette + 24));
            }
            Effect->SetTexture("QuarterTex", Quarter.Texture);
            Effect->SetTexture("BloomTex", Glow[0].Texture);
            Draw(device, filter ? "Filter" : "Plain", Target{ nullptr, GameBackBuffer, ScenePictures[0].Width, ScenePictures[0].Height }, picture, 0.0f, 0.0f);
            for (auto name : { "SourceTex", "QuarterTex", "BloomTex", "VignetteTex", "AdaptedTex" })
                Effect->SetTexture(name, nullptr);
        }
        device->SetRenderTarget(0, GameBackBuffer);
        device->SetDepthStencilSurface(Views[0].Depth);
    }

    // Marks where the sky shows, before it is drawn
    void MarkSky()
    {
        IDirect3DDevice9* device = Direct3DDevice;
        DeviceState state(device);
        device->SetRenderTarget(0, Scene);
        device->SetDepthStencilSurface(Views[0].Depth);
        Draw(device, "World", ScenePictures[0].Width, ScenePictures[0].Height);
        Draw(device, "Sky", ScenePictures[0].Width, ScenePictures[0].Height);
    }

    // The console's colours in the game's database while the setting is on
    void UpdateLooks(bool enabled)
    {
        static VisualTreatment* changed = nullptr;
        static Look original[3];
        const auto treatment = Treatment.get();
        if (!treatment || (changed == treatment) == enabled)
            return;
        Look* looks[3] = { treatment->Driving, treatment->Pursuit, treatment->Cutscene };
        const Look* console[3] = { &DrivingLook, &PursuitLook, &CutsceneLook };
        for (int i = 0; i < 3; i++)
        {
            if (enabled)
                original[i] = *looks[i];
            *looks[i] = enabled ? *console[i] : original[i];
        }
        changed = enabled ? treatment : nullptr;
    }

    int __cdecl RenderFrame()
    {
        const bool enabled = *pEnabled != 0;
        UpdateLooks(enabled);
        Finished = false;
        IDirect3DDevice9* device = Direct3DDevice;
        if (!enabled || !Treatment.get() || !PictureSurfaces[0] || !PictureSurfaces[1] || !CreateTargets(device))
        {
            if (!enabled && Scene)
                ReleaseTargets();
            return RenderFrameHook.unsafe_ccall<int>();
        }

        GameBackBuffer = BackBuffer;
        for (int i = 0; i < 2; i++)
        {
            GameSurfaces[i] = PictureSurfaces[i];
            GamePictures[i] = Pictures[i];
            PictureSurfaces[i] = ScenePictures[i].Surface;
            Pictures[i] = ScenePictures[i].Texture;
        }
        for (int i : { 0, 2 })
        {
            if (Views[i].Colour == GameBackBuffer)
                Views[i].Colour = Scene;
        }
        BackBuffer = Scene;
        Drawing = true;
        device->SetRenderTarget(0, Scene);

        const int result = RenderFrameHook.unsafe_ccall<int>();
        if (Drawing)
            RestoreGamePointers();
        return result;
    }

    void Init()
    {
        auto pattern = hook::pattern("8B 0D ? ? ? ? A1 ? ? ? ? 8B 10 6A 00 6A 00 51 8B 0D ? ? ? ? 6A 00 51 50 FF 92 88 00 00 00 A1 ? ? ? ? 85 C0 C7 05");
        PictureSurfaces = *pattern.get_first<IDirect3DSurface9**>(2);
        BackBuffer.SetAddress(*pattern.get_first<IDirect3DSurface9**>(20));

        pattern = hook::pattern("8B 15 ? ? ? ? 8B 14 95 ? ? ? ?");
        CurrentPicture.SetAddress(*pattern.get_first<int*>(2));
        Pictures = *pattern.get_first<IDirect3DTexture9**>(9);

        Views = *hook::pattern("C7 05 ? ? ? ? ? ? ? ? 5F 75 38 A1").get_first<View*>(6);

        pattern = hook::pattern("8B 0D ? ? ? ? 3B CB 74 12 38 1D ? ? ? ? 74 0A");
        Treatment.SetAddress(*pattern.get_first<VisualTreatment**>(2));

        // The colour filter, the game's last pass over the scene
        static const auto AfterFilter = pattern.get_first<uint8_t>(28);
        static auto FilterHook = safetyhook::create_mid(pattern.get_first(18), [](SafetyHookContext& regs)
        {
            if (!Drawing)
                return;
            Finish(Pictures[CurrentPicture], true);
            regs.eip = uintptr_t(AfterFilter);
        });

        // The game's own glow follows; the console's has replaced it. Without the filter the scene is still to be shown.
        static const auto AfterGlow = AfterFilter + 0x49;
        static auto GlowHook = safetyhook::create_mid(AfterFilter, [](SafetyHookContext& regs)
        {
            if (Drawing)
            {
                IDirect3DDevice9* device = Direct3DDevice;
                device->StretchRect(Scene, nullptr, ScenePictures[0].Surface, nullptr, D3DTEXF_NONE);
                Finish(ScenePictures[0].Texture, false);
            }
            if (Finished)
                regs.eip = uintptr_t(AfterGlow);
        });

        static auto SkyHook = safetyhook::create_mid(hook::pattern("53 50 68 ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 88 1D").get_first(), [](SafetyHookContext& regs)
        {
            if (Drawing)
                MarkSky();
        });

        RenderFrameHook = safetyhook::create_inline(hook::pattern("55 8B EC 83 E4 F0 81 EC A4 0A 00 00").get_first(), RenderFrame);
        WFP::onBeforeReset() += []() { Release(); };
    }
}

class ConsoleGraphicsModule
{
public:
    ConsoleGraphicsModule()
    {
        WFP::onInitEvent() += []()
        {
            ConsoleGraphics::pEnabled = &FixSettings().Int("GRAPHICS.ConsoleGraphics");
            ConsoleGraphics::Init();
        };
    }
} ConsoleGraphicsModule;
