module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/SplinterCell/ViewportMouse.hpp"


export module Engine;

import ComVars;
import Echelon;
import WidescreenHUD;
import GUI;
import Focus;
import GameplayCamera;
import DeveloperOverlay;

// Cloth moves with the level frame time, which the engine clamps to at least 15 ms; above 66 FPS cloth sped up.
// Every cloth now steps at 60 Hz, as many steps per frame as the real frame time adds up to.
namespace UESoftBody
{
    constexpr float kStep = 1.0f / 60.0f;
    constexpr int kMaxSteps = 3;

    float fStep = kStep;
    float accumulator = 0.0f;
    int stepsThisFrame = 0;

    void Advance(float deltaTime)
    {
        stepsThisFrame = 0;
        if (!(deltaTime > 0.0f) || !std::isfinite(deltaTime))
            return;
        accumulator += deltaTime;
        while (accumulator >= kStep)
        {
            accumulator -= kStep;
            if (++stepsThisFrame >= kMaxSteps)
            {
                accumulator = 0.0f;
                break;
            }
        }
    }

    // A cloth that pulls an attached actor along moves by the real frame time and keeps one update per frame
    void* AttachedActorUpdate = nullptr;

    SafetyHookInline shTick = {};
    void __fastcall Tick(void* softBody, void* edx)
    {
        constexpr size_t kUpdateIndex = 0x98 / sizeof(void*);
        if ((*reinterpret_cast<void***>(softBody))[kUpdateIndex] == AttachedActorUpdate)
            return shTick.unsafe_fastcall(softBody, edx);

        for (int i = 0; i < stepsThisFrame; ++i)
            shTick.unsafe_fastcall(softBody, edx);
    }
}

// Animated textures without their own rate (fire, water, screens) changed once per frame; keep them at 30 Hz
namespace UTexture
{
    constexpr uintptr_t kMaxFrameRateOff = 0xB0;
    constexpr uintptr_t kAccumulatorOff = 0xB4;
    constexpr float kStep = 1.0f / 30.0f;

    SafetyHookInline shTick = {};
    void __fastcall Tick(void* texture, void* edx, float deltaSeconds)
    {
        const auto base = reinterpret_cast<uintptr_t>(texture);
        if (*reinterpret_cast<float*>(base + kMaxFrameRateOff) != 0.0f || !(deltaSeconds > 0.0f))
            return shTick.unsafe_fastcall(texture, edx, deltaSeconds);

        float& accumulator = *reinterpret_cast<float*>(base + kAccumulatorOff);
        accumulator += deltaSeconds;
        if (accumulator >= kStep)
        {
            accumulator = std::min(accumulator - kStep, kStep);
            shTick.unsafe_fastcall(texture, edx, deltaSeconds);
        }
    }
}

namespace UGameEngine
{
    SafetyHookInline shTick = {};
    void __fastcall Tick(void* UGameEngine, void* edx, float deltaTime)
    {
        if constexpr (WFP::DeveloperOverlay)
            deltaTime *= DeveloperOverlay::GameSpeed();
        RefreshHudConstraint();
        Focus::Update(UGameEngine);
        WFP::onGameProcessEvent().executeAll();

        while (!UWindowsViewport::deferredCauseInputEvent.empty())
        {
            UWindowsViewport::deferredCauseInputEvent.front()();
            UWindowsViewport::deferredCauseInputEvent.pop();
        }

        if (Screen.bRawInputMouse)
        {
            const HWND active = UWindowsViewport::RawMouseFeed && GetForegroundWindow() == hGameWindow ? hGameWindow : nullptr;
            ViewportMouse::Bind(active);
            const auto move = ViewportMouse::movement.Take();
            if (active && !ViewportMouse::nativeFrame && (move.x || move.y))
                UWindowsViewport::RawMouseFeed(static_cast<int>(std::clamp<int64_t>(move.x, INT_MIN, INT_MAX)),
                    static_cast<int>(std::clamp<int64_t>(move.y, INT_MIN, INT_MAX)));
            ViewportMouse::nativeFrame = false;
        }

        UESoftBody::Advance(deltaTime);
        return shTick.unsafe_fastcall(UGameEngine, edx, deltaTime);
    }
}

#if _DEBUG
SafetyHookInline shFindAxisName = {};
float* __fastcall FindAxisName(void* UInput, void* edx, void* AActor, const wchar_t* a3)
{
    auto ret = shFindAxisName.unsafe_fastcall<float*>(UInput, edx, AActor, a3);

    if (std::wstring_view(a3) == L"aMouseX")
    {
        return ret;
    }
    else if (std::wstring_view(a3) == L"aMouseY")
    {
        return ret;
    }

    return ret;
}
#endif

namespace ALight
{
    float __fastcall GetShadowTurnOffRatio()
    {
        return 4.0f;
    }
}

namespace AActor
{
    float __fastcall GetShadowTurnOffRatio()
    {
        return 4.0f;
    }
}

float fLoadingBarScaleX = 1.0f / 640.0f;
float fLoadingBarPosX = 56.0f;
SafetyHookInline shDrawLoadingBar = {};
void __fastcall DrawLoadingBar(void* _this, void* edx, float a2, char a3)
{
    fLoadingBarScaleX = 1.0f / (480.0f * Screen.fAspectRatio);
    fLoadingBarPosX = 56.0f + Screen.nHudOffsetReal;
    return shDrawLoadingBar.unsafe_fastcall(_this, edx, a2, a3);
}

export void InitEngine()
{
    static std::atomic<float> fovFactor{ 1.0f };
    ObserveFixSetting("MAIN.FOVFactor", asi_settings::detail::ParseFloat, [](float value) { fovFactor.store(value); });

    //HUD
    auto pattern = hook::pattern("FF 91 ? ? ? ? 8A 86 39 4D 00 00");
    static auto MenuCheckHook = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
    {
        bIsInMenu = reinterpret_cast<uint8_t*>(regs.esi + 0x4D39);
    });

    pattern = hook::pattern("E8 ? ? ? ? 8D 4C 24 ? E8 ? ? ? ? 5F B0 ? 5E 83 C4 ? C2 ? ? 68");
    static auto CMenusManagerDisplayLoadGameScreenHook1 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
    {
        bQuickLoadingShown = true;
    });

    pattern = hook::pattern("6A 02 6A 00 6A 00 50 8B CE E8 ? ? ? ? 5F B0 01 5E 83 C4 18 C2 08 00");
    static auto CMenusManagerDisplayLoadGameScreenHook2 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
    {
        bQuickLoadingShown = false;
    });

    pattern = hook::pattern("E8 ? ? ? ? 8B 0D ? ? ? ? ? ? 56 FF 50 ? 8B 8B");
    static auto UGameEngineDisplayProgressScreenXrefHook1 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
    {
        bLoadingBarShown = true;
    });

    pattern = hook::pattern("8B 8C 24 ? ? ? ? 8B C3 E8");
    static auto UGameEngineDisplayProgressScreenXrefHook2 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
    {
        bLoadingBarShown = false;
    });

    pattern = hook::pattern("D9 05 ? ? ? ? A1 ? ? ? ? D8 C9 83 C4 08 83 C0 4C");
    injector::WriteMemory(pattern.get_first(2), &Screen.fHUDScaleXDyn, true);
    pattern = hook::pattern("D9 05 ? ? ? ? D8 4C 24 10 D9 5C 24 2C 8B 54 24 2C");
    injector::WriteMemory(pattern.get_first(2), &Screen.fHUDScaleXDyn, true);
    pattern = hook::pattern("DB 44 24 10 D8 0D ? ? ? ? D8 25 ? ? ? ? D9 05 ? ? ? ? D8 88");
    injector::WriteMemory(pattern.get_first(18), &Screen.fHUDScaleXDyn, true);

    pattern = hook::pattern(pattern_str(0xA1, to_bytes(dword_1120B6BC.get_ptr()))); //mov eax
    injector::WriteMemory(pattern.get_first(1), &Screen.fHUDScaleXDyn, true);

    static float fHUDScaleXDynXref = 0.0f;
    static float fHudOffsetDynXref = 0.0f;
    pattern = hook::pattern("D8 0D ? ? ? ? D8 25 ? ? ? ? D9 05");
    injector::WriteMemory(pattern.get_first(2), &fHUDScaleXDynXref, true);
    injector::WriteMemory(pattern.get_first(8), &fHudOffsetDynXref, true);
    injector::WriteMemory(pattern.get_first(14), &fHUDScaleXDynXref, true);

    static auto HudScaleRestorerHook = safetyhook::create_mid(pattern.get_first(-10), [](SafetyHookContext& regs)
    {
        fHUDScaleXDynXref = Screen.fHUDScaleXDyn;
        fHudOffsetDynXref = Screen.fHudOffsetDyn;
        if ((UObject::GetState(L"EPlayerController") == L"s_KeyPadInteract" && UObject::GetState(L"EKeyPad") == L"s_Use") || bHackingGameplay)
        {
            fHUDScaleXDynXref = Screen.fHUDScaleXOriginal;
            fHudOffsetDynXref = Screen.fHudOffsetOriginal;
        }
    });

    pattern = hook::pattern("33 CA 89 48 68 D9 44 24 48 DA E9 DF E0");
    struct HudHook
    {
        void operator()(injector::reg_pack& regs)
        {
            regs.ecx ^= regs.edx;
            *reinterpret_cast<uint32_t*>(regs.eax + 0x68) = regs.ecx;

            Screen.fHUDScaleXDyn = Screen.fHUDScaleX;
            Screen.fHudOffsetDyn = Screen.fHudOffset;

            auto& fLeft = *reinterpret_cast<int16_t*>(regs.esp + 0x40);
            auto& fRight = *reinterpret_cast<int16_t*>(regs.esp + 0x42);
            auto& fTop = *reinterpret_cast<int16_t*>(regs.esp + 0x44);
            auto& fBottom = *reinterpret_cast<int16_t*>(regs.esp + 0x46);
            FColor Color{ *reinterpret_cast<uint32_t*>(regs.esp + 0x3C) };
            wchar_t buffer[256];
            std::wstring_view curTextureName(UObject::GetFullName(*(void**)(regs.esi + 0x14), 0, buffer));

            if (!CMenusManager::IsMainMenuDisplayed() && (bIsInMenu && *bIsInMenu == 0) && !curTextureName.contains(L"LOADING_"))
            {
                // Fullscreen images, including camera feed overlay at 0 512
                if ((fLeft == 0 && fRight == 640) ||
                    (fLeft == -2 && fRight == 639 && fTop == -2 && fBottom == 479) ||
                    (fLeft == -1 && fRight == 640 && fTop == -2 && fBottom == 479) ||
                    (CMenusManager::IsMenuDisplayed(Page::P_CamControl)))
                {
                    Screen.fHUDScaleXDyn = Screen.fHUDScaleXOriginal;
                    Screen.fHudOffsetDyn = Screen.fHudOffsetOriginal;
                    return;
                }

                WidescreenHudImage(fLeft, fRight, fTop, fBottom, Color, curTextureName);
            }
        }
    }; injector::MakeInline<HudHook>(pattern.get_first(0)); //0x10ADABFA

    pattern = hook::pattern("8B 8E A4 01 00 00 E8 ? ? ? ? 8B 86 A4 01 00 00 8B 88 30 61 00 00 89 88 E0 56 00 00 8B 90 1C 76 00 00 89 90 E8 56 00 00 8B 06 6A 03");
    struct ScopeHook
    {
        void operator()(injector::reg_pack& regs)
        {
            regs.ecx = *reinterpret_cast<uint32_t*>(regs.esi + 0x1A4);
            *reinterpret_cast<int32_t*>(regs.esp + 0x68) = Screen.nScopeScale;
        }
    }; injector::MakeInline<ScopeHook>(pattern.get_first(0), pattern.get_first(6)); //0x10C9A646

    //TEXT
    pattern = hook::pattern("D8 3D ? ? ? ? D9 5C 24 68 DB");
    injector::WriteMemory(pattern.get_first(2), &Screen.fTextScaleX, true); //0x10B149CE + 0x2
    pattern = hook::pattern("D8 25 ? ? ? ? D9 44 24 24 D8 4C 24");
    injector::WriteMemory(pattern.get_first(2), &Screen.fHudOffset, true); //0x10B14BAD + 0x2
    // The second quad of double-struck text (the version label on Game Mode Selection)
    pattern = hook::pattern("D8 25 ? ? ? ? D9 44 24 68 D8 4D 38");
    injector::WriteMemory(pattern.get_first(2), &Screen.fHudOffset, true); //0x10B14C8C + 0x2

    // Loading Bar
    pattern = hook::pattern("83 EC ? 53 56 57 8B F9 8B 47 ? 85 C0 0F 84 ? ? ? ? 8B 48");
    shDrawLoadingBar = safetyhook::create_inline(pattern.get_first(0), DrawLoadingBar);
    pattern = hook::pattern("D8 0D ? ? ? ? 6A 00 DB 86");
    injector::WriteMemory(pattern.get_first(2), &fLoadingBarScaleX, true);
    pattern = hook::pattern("D8 0D ? ? ? ? D9 5C 24 ? D9 C9 D8 0D ? ? ? ? D9 5C 24 ? D9 05 ? ? ? ? D8 C9 D9 5C 24 ? D8 0D ? ? ? ? D9 5C 24 ? FF 92 ? ? ? ? 8B D8");
    injector::WriteMemory(pattern.get_first(2), &fLoadingBarPosX, true);

    // FOV factors apply only to the player view and its matching projection helpers.
    CTGameplayCamera::fullNameSource = &UObject::GetFullName;
    const std::pair<const char*, int> cameraCallers[] =
    {
        { "8B 54 24 40 89 41 04 8B 44 24 28 50 89 51 08 57 8D 8C 24 44 01 00 00 E8 ? ? ? ?", 23 },
        { "8B 54 24 3C 89 41 04 8B 44 24 50 50 89 51 08 57 8D 8C 24 50 01 00 00 E8 ? ? ? ?", 23 },
        { "83 EC 0C 8B D4 89 32 50 89 5A 04 57 8D 8C 24 24 01 00 00 89 6A 08 E8 ? ? ? ?", 22 },
        { "8B 4C 24 38 51 56 8B C8 E8 ? ? ? ? 89 44 24 18 EB 04 89 6C 24 18", 8 },
    };
    pattern = hook::pattern("E8 ? ? ? ? 5F 5E 5D 8B C3 5B 83 C4 6C");
    auto cameraProjection = pattern.get_first<void>();
    for (size_t i = 0; i < std::size(cameraCallers); ++i)
    {
        auto call = hook::get_pattern(cameraCallers[i].first, cameraCallers[i].second);
        CTGameplayCamera::callers[i] = reinterpret_cast<uintptr_t>(call) + 5;
    }
    if constexpr (WFP::DeveloperOverlay)
        DeveloperOverlay::InitDebug();

    static auto FCameraSceneNodeCtorHook = safetyhook::create_mid(cameraProjection, [](SafetyHookContext& regs)
    {
        float factor = CTGameplayCamera::Factor(reinterpret_cast<void*>(regs.ebx), *reinterpret_cast<uintptr_t*>(regs.esp + 0x7C), fovFactor.load());
        const float base = std::clamp(AdjustFOV(*(float*)(regs.ebx + 0x248), Screen.fAspectRatio), 1.0f, 179.0f);
        *(float*)(regs.ebx + 0x248) = std::clamp(base * factor, 1.0f, std::max(base, 150.0f));
    });

    pattern = hook::pattern("E8 ? ? ? ? 8B 0D ? ? ? ? 33 DB");
    static auto UGameEngineLoadGameHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        ResetPlayerControllerState();
        UObject::objectStates.clear();
        CTGameplayCamera::Reset();
        UIntOverrides::ClearCache();
        UFloatOverrides::ClearCache();
        UByteOverrides::ClearCache();
        UNameOverrides::ClearCache();
        UObjectOverrides::ClearCache();
        UArrayOverrides::ClearCache();
        bHackingGameplay = false;
        IsMenuDisplayedCache.clear();
    });

    #if _DEBUG
    pattern = hook::pattern("8B 44 24 08 55 56 57 6A 00 50 8D 4C 24 1C E8 ? ? ? ? 8B 44 24 14 85 C0 74 ? 8B 6C 24 10");
    shFindAxisName = safetyhook::create_inline(pattern.get(1).get<void*>(0), FindAxisName);
    #endif

    pattern = hook::pattern("83 EC 1C 53 55 56 8B F1 8A 86 CC 01 00 00");
    UGameEngine::shTick = safetyhook::create_inline(pattern.get_first(), UGameEngine::Tick);

    // Cloth at a fixed rate: the update reads the step instead of the level frame time
    pattern = hook::pattern("8B 4B 58 8B 51 78 D9 82 5C 07 00 00 D8 15");
    injector::WriteMemory<uint16_t>(pattern.get_first(6), 0x05D9, true); // fld dword ptr [fStep]
    injector::WriteMemory(pattern.get_first(8), &UESoftBody::fStep, true);
    pattern = hook::pattern("8B 41 58 85 C0 74 24 D9 05 ? ? ? ? 8B 40 78 D8 81 70 01 00 00");
    UESoftBody::AttachedActorUpdate = hook::get_pattern("81 EC 38 01 00 00 53 8B D9 8B 43 58 8B 88 8C 03 00 00");
    UESoftBody::shTick = safetyhook::create_inline(pattern.get_first(), UESoftBody::Tick);

    pattern = hook::pattern("83 EC 08 56 8B F1 8B 06 FF 90 14 01 00 00 D9 05 ? ? ? ? D9 86 B0 00 00 00");
    UTexture::shTick = safetyhook::create_inline(pattern.get_first(), UTexture::Tick);

    // Shadows and lights draw distance
    static float TurnOffDistance = 0.0f;
    pattern = hook::pattern("D9 05 ? ? ? ? D9 83 ? ? ? ? DA E9 DF E0 F6 C4 44 7B ? D8 9B");
    static auto FDynamicLightHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        TurnOffDistance = *(float*)(regs.ebx + 0x2C0) * ALight::GetShadowTurnOffRatio();
    });

    pattern = hook::pattern("D8 9B ? ? ? ? DF E0 F6 C4 41 75 ? 8B 81");
    ReplaceFpuMemOperand(pattern, OPCODE_FCOMP, &TurnOffDistance);

    pattern = hook::pattern("D9 44 24 ? D8 99 ? ? ? ? DF E0 F6 C4 41 75 ? 8B 86");
    ReplaceFpuMemOperand(pattern, OPCODE_FCOMP, &TurnOffDistance, 4);

    static auto FDynamicLightHook2 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        TurnOffDistance = *(float*)(regs.ecx + 0x2C0) * ALight::GetShadowTurnOffRatio();
    });

    pattern = hook::pattern("D9 81 ? ? ? ? D8 89 ? ? ? ? D9 44 24");
    static auto FDynamicLightHook3 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        TurnOffDistance = *(float*)(regs.ecx + 0x2C0) * ALight::GetShadowTurnOffRatio();
    });

    pattern = hook::pattern("D8 89 ? ? ? ? D9 44 24 ? D8 D9");
    ReplaceFpuMemOperand(pattern, OPCODE_FMUL, &TurnOffDistance);

    pattern = hook::pattern("D9 81 ? ? ? ? 8D 4C 24 ? D8 E2");
    ReplaceFpuMemOperand(pattern, OPCODE_FLD, &TurnOffDistance);

    pattern = hook::pattern("D9 81 ? ? ? ? DA E9 DF E0 F6 C4 44 7B ? D9 44 24 ? D8 99 ? ? ? ? DF E0 F6 C4 41 0F 84");
    static auto FDynamicLightHook4 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        TurnOffDistance = *(float*)(regs.ecx + 0x2C0) * ALight::GetShadowTurnOffRatio();
    });

    pattern = hook::pattern("D8 99 ? ? ? ? DF E0 F6 C4 41 0F 84 ? ? ? ? 8A 86");
    ReplaceFpuMemOperand(pattern, OPCODE_FCOMP, &TurnOffDistance);

    static float ShadowsTurnOffDistance = 0.0f;
    pattern = hook::pattern("D9 81 ? ? ? ? D8 1D ? ? ? ? DF E0 F6 C4 41 75 ? 57");
    ReplaceFpuMemOperand(pattern, OPCODE_FLD, &ShadowsTurnOffDistance);

    pattern = hook::pattern("D9 81 ? ? ? ? D8 A1 ? ? ? ? D8 15");
    ReplaceFpuMemOperand(pattern, OPCODE_FLD, &ShadowsTurnOffDistance);

    pattern = hook::pattern("D9 81 ? ? ? ? DA E9 DF E0 F6 C4 44 7B ? D9 86");
    ReplaceFpuMemOperand(pattern, OPCODE_FLD, &ShadowsTurnOffDistance);

    pattern = hook::pattern("D9 80 ? ? ? ? DA E9 DF E0 F6 C4 44 7B ? D9 81 ? ? ? ? D8 1D ? ? ? ? DF E0 F6 C4 05 7A ? 8B 94 24");
    ReplaceFpuMemOperand(pattern, OPCODE_FLD, &ShadowsTurnOffDistance);

    pattern = hook::pattern("D9 80 ? ? ? ? 89 44 24 ? DA E9 DF E0 F6 C4 44 7B ? D9 85");
    ReplaceFpuMemOperand(pattern, OPCODE_FLD, &ShadowsTurnOffDistance);
}
