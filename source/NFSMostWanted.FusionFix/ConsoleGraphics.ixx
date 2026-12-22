module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include <d3dx9.h>
#include <random>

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

    struct Camera
    {
        uint8_t gap0[180];
        float FocusDistance;        // +180
        float FocusRange;           // +184
        float NearPlane;            // +188
    };
    static_assert(offsetof(Camera, NearPlane) == 188);

    // A view as the game's cameras see it
    struct SceneView
    {
        uint8_t gap0[64];
        Camera* Camera;             // +64
        uint8_t gap68[44];
    };
    static_assert(sizeof(SceneView) == 112);

    GameRef<IDirect3DSurface9*> BackBuffer;
    GameRef<VisualTreatment*> Treatment;
    GameRef<int> CurrentPicture;
    IDirect3DSurface9** PictureSurfaces = nullptr;      // two, the game's passes go from one to the other
    IDirect3DTexture9** Pictures = nullptr;
    View* Views = nullptr;
    constexpr int MirrorView = 3;
    bool MirrorDrawn = false;       // since its colours were last filtered
    SceneView* SceneViews = nullptr;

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
    Target MirrorCopy;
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
            &Averages[0], &Averages[1], &Averages[2], &Adapted[0], &Adapted[1], &MirrorCopy })
            target->Release();
        if (Scene)
        {
            Scene->Release();
            Scene = nullptr;
        }
        AdaptedValid = false;
    }

    void ReleaseEffect()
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
            Device->GetStreamSource(0, &Stream, &StreamOffset, &StreamStride);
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
            Device->SetStreamSource(0, Stream, StreamOffset, StreamStride);
            for (IUnknown* object : { static_cast<IUnknown*>(Colour), static_cast<IUnknown*>(Depth), static_cast<IUnknown*>(Declaration), static_cast<IUnknown*>(Stream) })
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
        IDirect3DVertexBuffer9* Stream = nullptr;
        UINT StreamOffset = 0;
        UINT StreamStride = 0;
        DWORD FVF = 0;
        D3DVIEWPORT9 Viewport{};
    };

    void Draw(IDirect3DDevice9* device, const char* technique, const D3DVIEWPORT9& viewport)
    {
        device->SetViewport(&viewport);

        struct Vertex { float x, y, z, u, v; };
        const float x = 1.0f / viewport.Width;
        const float y = 1.0f / viewport.Height;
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
        Draw(device, technique, D3DVIEWPORT9{ 0, 0, target.Width, target.Height, 0.0f, 1.0f });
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

    // Marks where the sky shows in the current view, before it is drawn
    void MarkSky(IDirect3DDevice9* device)
    {
        D3DVIEWPORT9 viewport{};
        device->GetViewport(&viewport);
        viewport.MinZ = 0.0f;
        viewport.MaxZ = 1.0f;
        DeviceState state(device);
        Draw(device, "Sky", viewport);
    }

    // The game draws without alpha; on the console it holds what glows. The sky leaves it as it is marked.
    enum class AlphaUse
    {
        None,
        Write,
        Sky,
    };

    DWORD GameWriteMask = 0;        // while the current pass writes with another one

    void RestoreWriteMask(IDirect3DDevice9* device)
    {
        if (GameWriteMask)
            device->SetRenderState(D3DRS_COLORWRITEENABLE, GameWriteMask);
        GameWriteMask = 0;
    }

    void SetAlphaUse(IDirect3DDevice9* device, AlphaUse use)
    {
        static AlphaUse current = AlphaUse::None;
        if (use == AlphaUse::Sky && current != use)
            MarkSky(device);
        current = use;
        if (use == AlphaUse::None)
            return;
        DWORD mask = 0;
        device->GetRenderState(D3DRS_COLORWRITEENABLE, &mask);
        // Passes that only write depth stay as they are
        const bool colour = (mask & D3DCOLORWRITEENABLE_BLUE) != 0;
        const DWORD changed = use == AlphaUse::Write && colour ? mask | D3DCOLORWRITEENABLE_ALPHA : use == AlphaUse::Sky ? mask & ~D3DCOLORWRITEENABLE_ALPHA : mask;
        if (changed != mask)
        {
            device->SetRenderState(D3DRS_COLORWRITEENABLE, changed);
            GameWriteMask = mask;
        }
    }

    // How far each pixel is out of focus, from the scene's depth. The depth can be anti-aliased and isn't readable then,
    // so the blur is drawn in steps with the depth test, to the scene that isn't needed anymore.
    IDirect3DTexture9* GetFocus(IDirect3DDevice9* device, const Target& target)
    {
        const Camera* camera = SceneViews[1].Camera;
        if (!camera || camera->FocusRange <= 0.0f)
            return nullptr;
        // The console's units: distance divided by a near plane of 0.5
        const float focus = camera->FocusDistance * 2.0f;
        const float range = camera->FocusRange * 3.0f;
        const float unit = 0.5f / camera->NearPlane;
        constexpr int Steps = 32;

        device->SetRenderTarget(0, Scene);
        device->SetDepthStencilSurface(Views[0].Depth);
        device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
        for (auto technique : { "FocusFar", "FocusNear" })
        {
            const float side = technique[5] == 'F' ? 1.0f : -1.0f;
            for (int i = 0; i < Steps; i++)
            {
                const float distance = (focus + side * range * (1.0f + (i + 0.5f) / Steps)) * unit;
                if (distance <= 1.0f)
                    break;
                const float depth = 1.0f - 1.0f / distance;
                Effect->SetFloat("FocusBlur", (i + 1.0f) / Steps);
                Draw(device, technique, D3DVIEWPORT9{ 0, 0, target.Width, target.Height, depth, depth });
            }
        }
        device->SetDepthStencilSurface(nullptr);
        device->StretchRect(Scene, nullptr, target.Surface, nullptr, D3DTEXF_NONE);
        return target.Texture;
    }

    void RestoreGamePointers()
    {
        RestoreWriteMask(Direct3DDevice);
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

    void FilterMirror(IDirect3DDevice9* device)
    {
        IDirect3DSurface9* mirror = Views[MirrorView].Colour;
        if (!MirrorDrawn || !mirror)
            return;
        MirrorDrawn = false;
        D3DSURFACE_DESC desc{};
        mirror->GetDesc(&desc);
        if (!MirrorCopy.Surface && !MirrorCopy.Create(device, desc.Width, desc.Height, D3DFMT_A8R8G8B8))
            return;
        device->StretchRect(mirror, nullptr, MirrorCopy.Surface, nullptr, D3DTEXF_NONE);
        Draw(device, "Mirror", Target{ nullptr, mirror, desc.Width, desc.Height }, MirrorCopy.Texture, 0.0f, 0.0f);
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
                Effect->SetTexture("FocusTex", GetFocus(device, ScenePictures[picture == ScenePictures[0].Texture]));
            }
            if (filter)
                FilterMirror(device);
            Effect->SetTexture("QuarterTex", Quarter.Texture);
            Effect->SetTexture("BloomTex", Glow[0].Texture);
            Draw(device, filter ? "Filter" : "Plain", Target{ nullptr, GameBackBuffer, ScenePictures[0].Width, ScenePictures[0].Height }, picture, 0.0f, 0.0f);
            for (auto name : { "SourceTex", "QuarterTex", "BloomTex", "VignetteTex", "AdaptedTex", "FocusTex" })
                Effect->SetTexture(name, nullptr);
        }
        device->SetRenderTarget(0, GameBackBuffer);
        device->SetDepthStencilSurface(Views[0].Depth);
    }

    // The console's materials. The game's effects still choose the pass, its textures and its constants; the plugin's
    // shaders, with the same registers, then take the place of the pass's own.
    namespace Materials
    {
        enum Kind : int
        {
            KindWorld = 0,
            KindReflect = 1,
            KindNormalMap = 3,
            KindCar = 4,
            KindWindow = 5,
            KindTree = 6,
            KindCount,
            KindWorldNoFog = 8,
            KindWorldPrelit = 17,
            KindParticles = 18,
            KindSky = 19,
            KindNormalMapNoFog = 30,
        };

        // The game's object around an effect
        struct GameEffect
        {
            void* VTable;
            int Kind;
            uint8_t gap8[64];
            ID3DXEffect* Effect;        // +72
        };
        static_assert(offsetof(GameEffect, Effect) == 72);

        struct Program
        {
            IDirect3DVertexShader9* Vertex = nullptr;
            IDirect3DPixelShader9* Pixel = nullptr;
        };

        constexpr UINT SunRegister = 40;
        constexpr UINT CarMaterialRegister = 41;
        constexpr UINT ShadowFilterRegister = 20;
        constexpr UINT ShadowColourRegister = 21;
        constexpr UINT CarSpecularRegister = 22;
        constexpr DWORD FlakesSampler = 5;

        // What the shadows on a car leave of the reflected light
        constexpr float CarShadowColour[4] = { 0.4f, 0.4f, 0.45f, 1.0f };

        GameEffect** Effects = nullptr;
        GameRef<GameEffect*> Current;
        GameRef<uint8_t*> Light;            // +32: the colour of the sun, +96: scale of the cars' highlights
        GameRef<float> ShadowFade;
        GameRef<float> ShadowStrength;

        Program Programs[KindCount][2];     // without and with shadows
        IDirect3DVolumeTexture9* Flakes = nullptr;
        bool Created = false;

        SafetyHookInline BeginPassHook;
        SafetyHookInline CarMaterialHook;

        void Release()
        {
            for (auto& kind : Programs)
            {
                for (auto& program : kind)
                {
                    if (program.Vertex)
                        program.Vertex->Release();
                    if (program.Pixel)
                        program.Pixel->Release();
                    program = {};
                }
            }
            if (Flakes)
            {
                Flakes->Release();
                Flakes = nullptr;
            }
            Created = false;
        }

        // Random directions, the grains of a metallic paint
        bool CreateFlakes(IDirect3DDevice9* device)
        {
            constexpr UINT size = 32;
            if (FAILED(device->CreateVolumeTexture(size, size, size, 0, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &Flakes, nullptr)))
                return false;
            D3DLOCKED_BOX box{};
            if (FAILED(Flakes->LockBox(0, &box, nullptr, 0)))
                return false;
            std::minstd_rand random;
            for (UINT z = 0; z < size; z++)
            {
                for (UINT y = 0; y < size; y++)
                {
                    auto row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(box.pBits) + z * box.SlicePitch + y * box.RowPitch);
                    for (UINT x = 0; x < size; x++)
                        row[x] = random() >> 4 & 0xFFFFFF;
                }
            }
            Flakes->UnlockBox(0);
            return SUCCEEDED(D3DXFilterVolumeTexture(Flakes, nullptr, 0, D3DX_FILTER_BOX));
        }

        bool Create(IDirect3DDevice9* device)
        {
            if (Created)
                return true;
            HMODULE module = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&Create), &module);
            ID3DXEffect* effect = nullptr;
            if (FAILED(D3DXCreateEffectFromResourceA(device, module, "CONSOLEWORLD", nullptr, nullptr, 0, nullptr, &effect, nullptr)))
                return false;

            struct Source { Kind kind; const char* Plain; const char* Shadowed; };
            bool created = CreateFlakes(device);
            for (const auto& source : { Source{ KindWorld, "World", "WorldShadowed" }, Source{ KindReflect, "Reflect", "ReflectShadowed" },
                Source{ KindNormalMap, "Bump", "BumpShadowed" }, Source{ KindCar, "Car", "CarShadowed" },
                Source{ KindWindow, "Window", "WindowShadowed" }, Source{ KindTree, "Tree", "Tree" } })
            {
                for (int shadowed = 0; shadowed < 2; shadowed++)
                {
                    D3DXPASS_DESC pass{};
                    auto& program = Programs[source.kind][shadowed];
                    created = created && SUCCEEDED(effect->GetPassDesc(effect->GetPass(effect->GetTechniqueByName(shadowed ? source.Shadowed : source.Plain), 0), &pass))
                        && SUCCEEDED(device->CreateVertexShader(pass.pVertexShaderFunction, &program.Vertex))
                        && SUCCEEDED(device->CreatePixelShader(pass.pPixelShaderFunction, &program.Pixel));
                }
            }
            effect->Release();
            if (!created)
                Release();
            Created = created;
            return created;
        }

        // The number of the technique in its effect; the last ones are for cards without pixel shaders 2.0
        int GetTechnique(ID3DXEffect* effect)
        {
            const D3DXHANDLE current = effect->GetCurrentTechnique();
            for (UINT i = 0; ; i++)
            {
                const D3DXHANDLE technique = effect->GetTechnique(i);
                if (!technique || technique == current)
                    return technique ? i : -1;
            }
        }

        // The scene and the reflections of the cars; the mirror's picture is drawn with its alpha
        bool GlowsIn(IDirect3DDevice9* device)
        {
            IDirect3DSurface9* target = nullptr;
            if (FAILED(device->GetRenderTarget(0, &target)))
                return false;
            IDirect3DCubeTexture9* cube = nullptr;
            MirrorDrawn |= target == Views[MirrorView].Colour;
            const bool glows = target == Scene || SUCCEEDED(target->GetContainer(IID_PPV_ARGS(&cube)));
            if (cube)
                cube->Release();
            target->Release();
            return glows;
        }

        AlphaUse GetAlphaUse(int kind)
        {
            if (!GlowsIn(Direct3DDevice))
                return AlphaUse::None;
            if (kind == KindSky)
                return AlphaUse::Sky;
            const bool scene = kind <= KindWorldNoFog || kind == KindWorldPrelit || kind == KindParticles || kind == KindNormalMapNoFog;
            return scene ? AlphaUse::Write : AlphaUse::None;
        }

        HRESULT __stdcall BeginPass(ID3DXEffect* effect, UINT pass)
        {
            const GameEffect* game = Current;
            const bool drawing = Drawing && game && game->Effect == effect;
            RestoreWriteMask(Direct3DDevice);
            const HRESULT result = BeginPassHook.unsafe_stdcall<HRESULT>(effect, pass);
            // After the pass has set its own states
            if (drawing)
                SetAlphaUse(Direct3DDevice, GetAlphaUse(game->Kind));
            if (!drawing || game->Kind < 0 || game->Kind >= KindCount || !Programs[game->Kind][0].Vertex)
                return result;
            const int technique = GetTechnique(effect);
            constexpr int LastTechniques[KindCount] = { 6, 5, -1, 5, 5, 5, 0 };
            if (technique < 0 || technique > LastTechniques[game->Kind])
                return result;

            IDirect3DDevice9* device = Direct3DDevice;
            const auto& program = Programs[game->Kind][technique > 0];
            device->SetVertexShader(program.Vertex);
            device->SetPixelShader(program.Pixel);
            device->SetVertexShaderConstantF(SunRegister, reinterpret_cast<const float*>(Light.get() + 32), 1);
            // The samples are as far apart as in a map of the console's size, unless that leaves gaps between them
            const float distance = (std::min)(ShadowMapSize[1] / 2048.0f, 2.0f);
            const float filter[4] = { distance / ShadowMapSize[0], distance / ShadowMapSize[1], technique <= 3 ? 1.0f : 0.0f, ShadowFade + 1.0f - ShadowStrength };
            device->SetPixelShaderConstantF(ShadowFilterRegister, filter, 1);
            if (game->Kind == KindCar)
            {
                device->SetPixelShaderConstantF(ShadowColourRegister, CarShadowColour, 1);
                device->SetTexture(FlakesSampler, Flakes);
                for (auto type : { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_ADDRESSW })
                    device->SetSamplerState(FlakesSampler, type, D3DTADDRESS_WRAP);
                for (auto type : { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER })
                    device->SetSamplerState(FlakesSampler, type, D3DTEXF_LINEAR);
            }
            return result;
        }

        // The values the console's car materials have where they differ from this version's: darker paint and rims,
        // windows that reflect more. This version also replaces the opacity of its glass when it loads the materials.
        enum MaterialValue : int
        {
            MaterialName = 3,           // hash
            MaterialDiffuse = 12,       // where the surface is seen edge-on
            MaterialDiffuseRed = 13,
            MaterialOpacityEdge = 20,
            MaterialOpacityFront = 21,
            MaterialSpecular = 23,
            MaterialReflectionEdge = 32,
            MaterialReflectionFront = 36,
            MaterialSize = 44,
        };

        constexpr uint32_t Hash(std::string_view text, uint32_t hash = 0xFFFFFFFF)
        {
            for (char c : text)
                hash = hash * 33 + static_cast<uint8_t>(c);
            return hash;
        }

        struct MaterialChange
        {
            MaterialValue Index;
            float Value;
        };

        std::unordered_map<uint32_t, std::vector<MaterialChange>> GetMaterialChanges()
        {
            std::unordered_map<uint32_t, std::vector<MaterialChange>> changes
            {
                { Hash("CLEARPLASTIC"), { { MaterialOpacityEdge, 0.4f }, { MaterialOpacityFront, 0.4f } } },
                { Hash("HEADLIGHTGLASS"), { { MaterialOpacityEdge, 1.0f }, { MaterialOpacityFront, 0.35f } } },
                { Hash("MAGSILVER"), { { MaterialDiffuse, 0.2f }, { MaterialSpecular, 0.2f } } },
                { Hash("MOLDINGS"), { { MaterialOpacityEdge, 1.0f }, { MaterialOpacityFront, 1.0f } } },
                { Hash("METPAINTBLUE"), { { MaterialDiffuse, 0.4f } } },
                { Hash("METPAINTGOLD"), { { MaterialDiffuse, 0.4f } } },
                { Hash("METPAINTGREEN"), { { MaterialDiffuse, 0.4f } } },
                { Hash("METPAINTRED"), { { MaterialDiffuse, 0.5f } } },
                { Hash("METPAINTSILVER"), { { MaterialDiffuse, 0.35f } } },
                { Hash("REGPAINTBLACK"), { { MaterialReflectionEdge, 4.0f } } },
                { Hash("REGPAINTBLUE"), { { MaterialDiffuse, 0.4f } } },
                { Hash("REGPAINTGREEN"), { { MaterialDiffuse, 0.4f } } },
                { Hash("REGPAINTORANGE"), { { MaterialDiffuse, 0.45f } } },
                { Hash("REGPAINTRED"), { { MaterialDiffuse, 0.5f } } },
                { Hash("REGPAINTWHITE"), { { MaterialDiffuse, 0.4f }, { MaterialReflectionEdge, 3.5f } } },
                { Hash("REGPAINTYELLOW"), { { MaterialDiffuse, 0.4f } } },
                { Hash("USER_RIMS"), { { MaterialDiffuse, 0.2f } } },
                { Hash("USER_RIMS_CHROME"), { { MaterialDiffuse, 0.3f }, { MaterialDiffuseRed, 0.5f } } },
                { Hash("USER_RIMS_GUNMETAL"), { { MaterialDiffuse, 0.5f } } },
                { Hash("WINDOWMASK"), { { MaterialOpacityEdge, 0.3f }, { MaterialOpacityFront, 0.4f }, { MaterialReflectionEdge, 4.0f }, { MaterialReflectionFront, 2.0f } } },
                { Hash("WINDSHIELD"), { { MaterialOpacityEdge, 0.4f }, { MaterialOpacityFront, 0.4f }, { MaterialReflectionEdge, 4.0f }, { MaterialReflectionFront, 2.0f } } },
            };
            for (auto colour : { "BLACK", "GREEN" })
                changes.emplace(Hash(colour, Hash("WINDSHIELD_TINT_L1_")), std::vector<MaterialChange>{ { MaterialOpacityEdge, 0.55f },
                    { MaterialOpacityFront, 0.55f }, { MaterialReflectionFront, 1.0f } });
            for (auto colour : { "MBLACK", "MBLUE", "MGREEN", "MRED" })
                changes.emplace(Hash(colour, Hash("WINDSHIELD_TINT_L1_")), std::vector<MaterialChange>{ { MaterialReflectionEdge, 3.0f },
                    { MaterialReflectionFront, 1.0f } });
            for (auto level : { "WINDSHIELD_TINT_L2_", "WINDSHIELD_TINT_L3_" })
            {
                for (auto colour : { "AQUA", "BLACK", "BLUE", "GOLD", "GRAPE", "GREEN", "LAVENDER", "LIME", "ORANGE", "PINK", "RED", "YELLOW" })
                    changes.emplace(Hash(colour, Hash(level)), std::vector<MaterialChange>{ { MaterialOpacityEdge, 0.75f },
                        { MaterialOpacityFront, 0.75f }, { MaterialReflectionEdge, 3.0f }, { MaterialReflectionFront, 1.0f } });
            }
            return changes;
        }

        // The reflections are drawn around the player's car, except for the menu's, a picture without what glows
        bool AreReflectionsDrawn(IDirect3DDevice9* device)
        {
            for (DWORD sampler : { 0, 1 })
            {
                IDirect3DBaseTexture9* texture = nullptr;
                device->GetTexture(sampler, &texture);
                if (!texture)
                    continue;
                D3DSURFACE_DESC desc{};
                const bool cube = texture->GetType() == D3DRTYPE_CUBETEXTURE;
                if (cube)
                    static_cast<IDirect3DCubeTexture9*>(texture)->GetLevelDesc(0, &desc);
                texture->Release();
                if (cube)
                    return (desc.Usage & D3DUSAGE_RENDERTARGET) != 0;
            }
            return false;
        }

        // The parts of a car's material that the game's own shaders leave out
        int __cdecl SetCarMaterial(const float* material, int flags)
        {
            const GameEffect* game = Current;
            if (Drawing && game && game->Kind == KindCar)
            {
                IDirect3DDevice9* device = Direct3DDevice;
                static const auto changes = GetMaterialChanges();
                float changed[MaterialSize];
                if (auto found = changes.find(std::bit_cast<uint32_t>(material[MaterialName])); found != changes.end())
                {
                    std::copy_n(material, MaterialSize, changed);
                    for (const auto& change : found->second)
                        changed[change.Index] = change.Value;
                    material = changed;
                }
                const float vertex[4] = { material[41] * *reinterpret_cast<const float*>(Light.get() + 96), material[21] - material[20] };
                const float pixel[4] = { material[22], material[40], AreReflectionsDrawn(device) ? 1.0f : 0.0f };
                device->SetVertexShaderConstantF(CarMaterialRegister, vertex, 1);
                device->SetPixelShaderConstantF(CarSpecularRegister, pixel, 1);
            }
            return CarMaterialHook.unsafe_ccall<int>(material, flags);
        }

        // The effects are the ones of a Direct3D library, which is there when the first of them is
        void Install()
        {
            const GameEffect* game = Effects[KindWorld];
            if (BeginPassHook || !game || !game->Effect)
                return;
            constexpr int BeginPassIndex = 64;
            BeginPassHook = safetyhook::create_inline((*reinterpret_cast<void***>(game->Effect))[BeginPassIndex], BeginPass);
        }

        void Init()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC 14 01 00 00 53 56 8B 75 08 D9 46 34 8B 46 50");
            Light.SetAddress(*pattern.get_first<uint8_t**>(28));
            CarMaterialHook = safetyhook::create_inline(pattern.get_first(), SetCarMaterial);
            Effects = *hook::pattern("56 BE ? ? ? ? 8B 06 8B 40 48 8B 08 50 FF 91").get_first<GameEffect**>(2);
            Current.SetAddress(*hook::pattern("D9 41 60 8B 0D ? ? ? ? D9 C0 C7 44 24 3C").get_first<GameEffect**>(5));
            pattern = hook::pattern("D8 25 ? ? ? ? 8B 41 48 D9 05 ? ? ? ? 8B 10 51 8B 49 44");
            ShadowStrength.SetAddress(*pattern.get_first<float*>(2));
            ShadowFade.SetAddress(*pattern.get_first<float*>(11));
        }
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
        if (!enabled || !Treatment.get() || !PictureSurfaces[0] || !PictureSurfaces[1] || !CreateTargets(device) || !Materials::Create(device))
        {
            if (!enabled && Scene)
            {
                ReleaseTargets();
                Materials::Release();
            }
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
        Materials::Install();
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

        SceneViews = *hook::pattern("8B 44 24 04 6B C0 70 05 ? ? ? ? C3").get_first<SceneView*>(8);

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

        // The console shows the mirror, when it's switched on, with any camera
        static auto MirrorHook = safetyhook::create_mid(hook::pattern("8D 4C 9B 1E 8B 04 88 83 F8 02").get_first(7), [](SafetyHookContext& regs)
        {
            if (*pEnabled)
                regs.eax = 0;
        });
        auto outsideCamera = [](SafetyHookContext& regs)
        {
            if (*pEnabled)
                regs.eax = 0;
        };
        static auto MirrorShowHook = safetyhook::create_mid(hook::pattern("FF 50 24 84 C0 75 ? 53 E8").get_first(3), outsideCamera);
        static auto MirrorHideHook = safetyhook::create_mid(hook::pattern("FF 52 24 84 C0 75 ? 53 E8").get_first(3), outsideCamera);

        RenderFrameHook = safetyhook::create_inline(hook::pattern("55 8B EC 83 E4 F0 81 EC A4 0A 00 00").get_first(), RenderFrame);
        WFP::onBeforeReset() += []()
        {
            ReleaseEffect();
            Materials::Release();
        };
        Materials::Init();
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
