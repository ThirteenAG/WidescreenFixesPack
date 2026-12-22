module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/NFS/FieldOfView.hpp"
#include <d3d9.h>
#include <d3dx9.h>

export module Rendering;

import ComVars;
import Resolution;

// The speed blur. The PC version blends the blurred picture over the whole screen. The Xbox 360 version masks it
// with the red channel of the UVESVIGNETTE texture (white at the screen's edges, black in the centre around the car);
// the PC version loads that texture too but its shaders read only its other channels. Xbox 360 blends the blur
// through that mask, in a pass of the fix's own.
namespace MotionBlur
{
    enum Mode
    {
        Off = 0,
        Original = 1,
        Console = 2,
    };

    // The game's texture lookup by name hash
    void* (__cdecl* FindTexture)(uint32_t hash, int defaultIfMissing, int unknown) = nullptr;

    ID3DXEffect* Effect = nullptr;
    D3DXHANDLE BlurTex = nullptr;
    D3DXHANDLE MaskTex = nullptr;
    D3DXHANDLE BlurStrength = nullptr;

    void Release()
    {
        if (Effect)
        {
            Effect->Release();
            Effect = nullptr;
        }
    }

    bool CreateEffect(IDirect3DDevice9* device)
    {
        if (Effect)
            return true;
        static const bool d3dxPresent = LoadLibraryW(L"d3dx9_43.dll") != nullptr;
        if (!d3dxPresent)
            return false;
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&CreateEffect), &module);
        if (FAILED(D3DXCreateEffectFromResourceA(device, module, "MOTIONBLUR", nullptr, nullptr, 0, nullptr, &Effect, nullptr)) || !Effect)
            return false;
        BlurTex = Effect->GetParameterByName(nullptr, "BlurTex");
        MaskTex = Effect->GetParameterByName(nullptr, "MaskTex");
        BlurStrength = Effect->GetParameterByName(nullptr, "BlurStrength");
        Effect->SetTechnique(Effect->GetTechniqueByName("MaskedBlur"));
        return true;
    }

    // The mask: TextureInfo -> its platform info -> the Direct3D texture
    IDirect3DTexture9* Mask()
    {
        static const uint32_t hash = bStringHash("UVESVIGNETTE");
        auto info = static_cast<uint8_t**>(FindTexture(hash, 0, 0));
        if (!info || !*info)
            return nullptr;
        return *reinterpret_cast<IDirect3DTexture9**>(*info + 24);
    }

    // Blends the blurred picture over the target through the mask; false leaves it to the game's pass
    bool DrawMasked(IDirect3DSurface9* target, IDirect3DTexture9* blurred, float strength)
    {
        IDirect3DDevice9* device = Direct3DDevice;
        IDirect3DTexture9* mask = Mask();
        if (!device || !target || !blurred || !mask || !CreateEffect(device))
            return false;

        D3DSURFACE_DESC desc{};
        target->GetDesc(&desc);

        IDirect3DSurface9* oldTarget = nullptr;
        IDirect3DSurface9* oldDepth = nullptr;
        IDirect3DVertexDeclaration9* oldDeclaration = nullptr;
        D3DVIEWPORT9 oldViewport{};
        DWORD oldFVF = 0;
        device->GetRenderTarget(0, &oldTarget);
        device->GetDepthStencilSurface(&oldDepth);
        device->GetVertexDeclaration(&oldDeclaration);
        device->GetFVF(&oldFVF);
        device->GetViewport(&oldViewport);

        device->SetRenderTarget(0, target);
        device->SetDepthStencilSurface(nullptr);
        D3DVIEWPORT9 viewport{ 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
        device->SetViewport(&viewport);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

        Effect->SetTexture(BlurTex, blurred);
        Effect->SetTexture(MaskTex, mask);
        Effect->SetFloat(BlurStrength, strength);

        struct Vertex { float x, y, z, rhw, u, v; };
        float right = static_cast<float>(desc.Width) - 0.5f;
        float bottom = static_cast<float>(desc.Height) - 0.5f;
        const Vertex quad[4] =
        {
            { -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
            { right, -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
            { -0.5f, bottom, 0.0f, 1.0f, 0.0f, 1.0f },
            { right, bottom, 0.0f, 1.0f, 1.0f, 1.0f },
        };
        UINT passes = 0;
        if (SUCCEEDED(Effect->Begin(&passes, 0)))
        {
            if (SUCCEEDED(Effect->BeginPass(0)))
            {
                device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
                Effect->EndPass();
            }
            Effect->End();
        }
        Effect->SetTexture(BlurTex, nullptr);
        Effect->SetTexture(MaskTex, nullptr);

        device->SetRenderTarget(0, oldTarget);
        device->SetDepthStencilSurface(oldDepth);
        device->SetViewport(&oldViewport);
        if (oldDeclaration)
            device->SetVertexDeclaration(oldDeclaration);
        else
            device->SetFVF(oldFVF);
        if (oldTarget)
            oldTarget->Release();
        if (oldDepth)
            oldDepth->Release();
        if (oldDeclaration)
            oldDeclaration->Release();
        return true;
    }
}

class Rendering
{
public:
    Rendering()
    {
        WFP::onInitEvent() += []()
        {
            // Changed in the options menu while the game runs
            static const int* pScaling = &FixSettings().Int("GRAPHICS.Scaling");
            static const float* pRainDropletsScale = &FixSettings().Float("GRAPHICS.RainDropletsScale");
            static const float* pFovFactor = &FixSettings().Float("MAIN.FOVFactor");

            // Driving-camera field-of-view multiplier. CubicCameraMover::Update, the
            // mover of the chase, hood and bumper cameras, stores the camera's field of view (a 16 bit angle, 65536
            // = 360 degrees); menus, cutscenes and replays have movers of their own.
            {
                auto pattern = hook::pattern("D1 E0 85 C9 75 ? 8B 4E 1C 66 89 81 C4 00 00 00");
                static std::vector<SafetyHookMid> DrivingFOVHooks;
                NFSFieldOfView::InstallDrivingHooks(pattern, 9, 1, DrivingFOVHooks, +[](SafetyHookContext& regs)
                {
                    // The player view's projection widens the angle's tangent by hor3DScale below
                    float tanScale = GetAspectRatio() * 0.75f * (std::clamp(*pScaling, 0, 2) ? 1.047485948f : 1.0f);
                    float maximum = NFSFieldOfView::HorizontalLimit(24576.0f, tanScale);
                    regs.eax = NFSFieldOfView::ScaleDrivingAngle(regs.eax, *pFovFactor, maximum);
                });

            }

            {
                static float hor3DScale = 1.0f;
                static float ver3DScale = 1.0f; // don't touch this
                static float flt1 = 0.0f;
                static float flt2 = 0.0f;
                static float flt3 = 0.0f;

                uint32_t* dword_6CF4F0 = hook::pattern("DB 40 18 DA 70 14").count(1).get(0).get<uint32_t>(0);
                struct FOVHook
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        regs.eax = *(uint32_t*)(regs.edi + 0x60);

                        hor3DScale = 1.0f / (GetAspectRatio() / (4.0f / 3.0f));

                        float mirrorScale = 0.4f;
                        float f1215 = 1.215f;
                        float f043434 = 0.43434f;
                        float f1 = 1.0f; // horizontal for vehicle reflection

                        int nScaling = std::clamp(*pScaling, 0, 2);
                        if (nScaling)
                        {
                            hor3DScale /= 1.047485948f;
                            f1215 = 1.21f;

                            if (nScaling == 2)
                            {
                                f1215 = 1.27f;
                            }
                        }

                        if (regs.ecx == 1 || regs.ecx == 4) //Headlights stretching, reflections etc
                        {
                            flt1 = hor3DScale;
                            flt2 = f043434;
                            flt3 = f1215;
                        }
                        else
                        {
                            if (regs.ecx > 10)
                            {
                                flt1 = f1;
                                flt2 = 0.5f;
                                flt3 = 1.0f;
                                _asm fld ds : f1
                                return;
                            }
                            else
                            {
                                flt1 = 1.0f;
                                flt2 = 0.5f;
                                flt3 = 1.0f;
                            }
                        }

                        if (regs.ecx == 3) //if rearview mirror
                            _asm {fld ds : mirrorScale}
                        else
                            _asm {fld ds : ver3DScale}
                    }
                };
                auto projection = reinterpret_cast<uintptr_t>(dword_6CF4F0);
                injector::MakeInline<FOVHook>(projection - 6, projection + 6);
                injector::WriteMemory(dword_6CF4F0, 0x9001F983, true); //cmp     ecx, 1

                uint32_t* dword_6CF566 = hook::pattern("D8 3D ? ? ? ? D9 5C 24 20 DB 44 24 30 D8 4C 24 2C").count(1).get(0).get<uint32_t>(2);
                injector::WriteMemory(dword_6CF566, &flt1, true);

                // FOV being different in menus and in-game fix
                uint32_t* dword_6CF578 = hook::pattern("D8 0D ? ? ? ? E8 ? ? ? ? 8B F8 57 E8").count(2).get(1).get<uint32_t>(2);
                injector::WriteMemory(dword_6CF578, &flt2, true);

                uint32_t* dword_6CF5DC = hook::pattern("D8 3D ? ? ? ? D9 44 24 20 D8 64 24 24").count(1).get(0).get<uint32_t>(2);
                injector::WriteMemory(dword_6CF5DC, &flt3, true);

                //Shadow pop-in fix
                uint32_t* dword_6C9653 = hook::pattern("D8 0D ? ? ? ? D9 5C 24 ? E8 ? ? ? ? 8A").count(1).get(0).get<uint32_t>(2);
                static float fShadowDistanceMultiplier = 10.0f;
                injector::WriteMemory((uint32_t)dword_6C9653, &fShadowDistanceMultiplier, true);

                // The shadow camera fits the shadow map to the view's frustum, built from the field of view and the
                // viewport's height / width. For a wider screen the view is wider (hor3DScale), not lower: the height
                // keeps its 4:3 share and the width scale follows the player view. Two frustums (both shadow maps).
                auto shadowHeight = hook::pattern("D8 0D ? ? ? ? D9 5C 24 18 DB 44 24 14 D8 0D ? ? ? ? D8 0D ? ? ? ? E8");
                auto shadowWidth = hook::pattern("D8 3D ? ? ? ? D9 5C 24 24 DB 44 24 1C D8 4C 24 20");
                if (shadowHeight.size() != 2 || shadowWidth.size() != 2)
                    std::abort();
                static std::vector<SafetyHookMid> ShadowFrustumHooks;
                for (size_t i = 0; i < 2; ++i)
                {
                    ShadowFrustumHooks.push_back(safetyhook::create_mid(shadowHeight.get(i).get<void>(10), [](SafetyHookContext& regs)
                    {
                        *reinterpret_cast<float*>(regs.esp + 0x18) = 0.75f;
                    }));
                    ShadowFrustumHooks.push_back(safetyhook::create_mid(shadowWidth.get(i).get<void>(10), [](SafetyHookContext& regs)
                    {
                        *reinterpret_cast<float*>(regs.esp + 0x24) *= hor3DScale;
                    }));
                }
            }

            // Motion blur off: the speed blur pass is skipped (jz -> jmp). The game has no menu option for it, only
            // g_MotionBlurEnable in the registry, which also gates the render targets other effects share.
            {
                static const int* pMotionBlur = &FixSettings().Int("GRAPHICS.MotionBlur");
                static ProtectedGameRef<uint8_t> MotionBlurBranch;
                MotionBlurBranch.SetAddress(hook::pattern("FF 91 ? ? ? ? 89 1D ? ? ? ? 39 1D ? ? ? ? 74 ? 39 1D").get_first<uint8_t>(18)); //0x6DF1D2
                auto update = []()
                {
                    uint8_t opcode = *pMotionBlur == MotionBlur::Off ? 0xEB : 0x74;    // jmp or jz
                    if (MotionBlurBranch != opcode)
                        MotionBlurBranch = opcode;
                };
                update();
                WFP::onGameProcessEvent() += update;

                // The blur's last pass, both blend paths: [esp] = the target surface, [esp + 8] = the blurred
                // textures, esi = the strength (the blend factor's four bytes)
                auto blendFactor = hook::pattern("6A 0F 6A 0E 6A 01 8D 54 24 ? 52 68 ? ? ? ? 6A 01 50 E8");
                auto destAlpha = hook::pattern("6A 07 6A 08 6A 01 8D 44 24 ? 50 68 ? ? ? ? 6A 01 51 E8");
                static const uintptr_t afterBlendFactor = reinterpret_cast<uintptr_t>(blendFactor.get_first(24));
                static const uintptr_t afterDestAlpha = reinterpret_cast<uintptr_t>(destAlpha.get_first(24));
                static auto composite = [](SafetyHookContext& regs, uintptr_t afterCall)
                {
                    if (*pMotionBlur != MotionBlur::Console)
                        return;
                    auto target = *reinterpret_cast<IDirect3DSurface9**>(regs.esp);
                    auto blurred = **reinterpret_cast<IDirect3DTexture9***>(regs.esp + 8);
                    if (MotionBlur::DrawMasked(target, blurred, static_cast<float>(regs.esi & 0xFF) / 255.0f))
                        regs.eip = afterCall;   // the game's own pass is skipped
                };
                static auto BlendFactorHook = safetyhook::create_mid(blendFactor.get_first(19), [](SafetyHookContext& regs)
                {
                    composite(regs, afterBlendFactor);
                });
                static auto DestAlphaHook = safetyhook::create_mid(destAlpha.get_first(19), [](SafetyHookContext& regs)
                {
                    composite(regs, afterDestAlpha);
                });
                MotionBlur::FindTexture = reinterpret_cast<decltype(MotionBlur::FindTexture)>(injector::GetBranchDestination(hook::pattern("68 ? ? ? ? C7 44 24 1C 00 00 00 00 E8 ? ? ? ? 83 C4 04 50 E8").get_first(22)).as_int());
                WFP::onBeforeReset() += []() { MotionBlur::Release(); };
            }

            // The clouds (the sky and their shadows on the world) move once per tick of the real time counter in 1/60
            // s, by the last frame's time. Above 60 FPS a tick spans several frames, so they moved slower and the
            // picture's brightness depended on the frame rate. They now move by the time of the ticks that passed.
            {
                auto pattern = hook::pattern("A1 ? ? ? ? 39 05 ? ? ? ? 74 ? 8B 15 ? ? ? ? D9 02 A3 ? ? ? ? D8 0D ? ? ? ? D8 0D");
                static float CloudStepTime = 0.0f;
                static int32_t* LastTick = *pattern.get_first<int32_t*>(7);
                static float* FrameTime = *pattern.get_first<float*>(0x22);
                static auto CloudTicksHook = safetyhook::create_mid(pattern.get_first(0x0D), [](SafetyHookContext& regs)
                {
                    // eax = the counter now; the last tick the clouds moved at is still stored. After a long gap
                    // (the first frame, loading) the frame's time as before.
                    int32_t ticks = static_cast<int32_t>(regs.eax) - *LastTick;
                    CloudStepTime = ticks > 0 && ticks <= 30 ? static_cast<float>(ticks) / 60.0f : *FrameTime;
                });
                injector::WriteMemory(pattern.get_first(0x22), &CloudStepTime, true);
            }

            static ProtectedGameRef<float> fAutosculptScaling;
            fAutosculptScaling.SetAddress(*hook::pattern("D8 0D ? ? ? ? DA 74 24 18 E8 ? ? ? ? 89 46 04 EB 03").count(1).get(0).get<float*>(2));

            static ProtectedGameRef<float> fArrestBlur;
            fArrestBlur.SetAddress(*hook::pattern("D8 0D ? ? ? ? 8B 4C 24 18 8B 54 24 1C").count(1).get(0).get<float*>(2));

            onResChange() += [](int Width, int Height)
            {
                float fAspectRatio = static_cast<float>(Width) / static_cast<float>(Height);
                fAutosculptScaling = 480.0f * fAspectRatio;
                fArrestBlur = (1.0f / 640.0f) * ((4.0f / 3.0f) / fAspectRatio);
            };

            //Rain droplets
            auto pattern = hook::pattern("D9 44 24 0C D8 44 24 10 8B 4C 24 08 8B 44 24 10 8B D1");
            struct RainDropletsHook
            {
                void operator()(injector::reg_pack& regs)
                {
                    float fRainScaleX = ((0.75f / GetAspectRatio()) * (4.0f / 3.0f));
                    float fRainDropletsScale = *pRainDropletsScale;
                    float esp0C = *(float*)(regs.esp + 0x0C);
                    float esp10 = *(float*)(regs.esp + 0x10);
                    _asm {fld dword ptr[esp0C]}
                    _asm {fmul dword ptr[fRainScaleX]}
                    _asm {fmul dword ptr[fRainDropletsScale]}
                    _asm {fadd dword ptr[esp10]}
                }
            }; injector::MakeInline<RainDropletsHook>(pattern.get_first(0), pattern.get_first(8)); //6D480D

            struct RainDropletsYScaleHook
            {
                void operator()(injector::reg_pack& regs)
                {
                    float esp08 = *(float*)(regs.esp + 0x08);
                    float fRainDropletsScale = *pRainDropletsScale;
                    _asm {fmul dword ptr[fRainDropletsScale]}
                    _asm {fadd dword ptr[esp08]}
                    *(uintptr_t*)(regs.esp + 0x38) = regs.ecx;
                }
            }; injector::MakeInline<RainDropletsYScaleHook>(pattern.get_first(30), pattern.get_first(30 + 8)); //6D482B
        };
    }
} Rendering;
