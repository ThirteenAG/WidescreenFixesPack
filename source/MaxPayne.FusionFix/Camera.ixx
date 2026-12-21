module;

#include <stdafx.h>
#include "overlay/Debug.hpp"

export module Camera;

import ComVars;
import Cinematic;

export namespace P_Camera
{
    enum
    {
        VIEWPORT = 0x1C4, // left, right, top and bottom
    };

    void(__fastcall* setFOV)(void* _this, void* edx, float fFOV) = nullptr;

    // What P_Camera::validate turns the horizontal FOV tangent into the vertical one with
    float GetViewportRatio(uint8_t* _this)
    {
        auto pViewport = (float*)(_this + VIEWPORT);
        float fRatio = (pViewport[3] - pViewport[2]) / (pViewport[1] - pViewport[0]);
        return std::isfinite(fRatio) && fRatio > 0.0f ? fRatio : 0.75f;
    }
}

namespace X_LevelRuntimeCamera
{
    // The FOV set on the level camera is the 4:3 one, P_Camera::validate widens it for the screen.
    // FOVFactor and the cutscene framing are applied here, so the skybox camera and the portal code,
    // which both read this camera's FOV, stay in sync.
    float CalculateFOV(float fFOV)
    {
        float fTan = tanf(fFOV * 0.5f);
        if (fTan <= 0.0f)
            return fFOV;

        float fZoom = Screen.fAspectScaleX;
        if (Screen.fFOVFactor != 1.0f)
        {
            float fBaseFOV = 2.0f * atanf(fTan * Screen.fAspectScaleX);
            // A rectilinear projection becomes unstable near 180 degrees; keep the unmodified view
            // and cap only the multiplier's expansion at 150 degrees.
            constexpr float fMaximumFOV = 2.61799388f;
            float fWideFOV = std::clamp(fBaseFOV * Screen.fFOVFactor, 0.01f, std::max(fBaseFOV, fMaximumFOV));
            fZoom = tanf(fWideFOV * 0.5f) / fTan;
        }

        // Cutscenes move to the vanilla framing along with the game's widescreen transition. Camera
        // overlays are 4:3 images with the gameplay view behind them.
        if (!Screen.bDrawBordersForCameraOverlay)
        {
            auto state = Cinematic::GetState(MaxPayne_GameMode::pInstance);
            if (state.fProgress > 0.0f)
                fZoom += (Cinematic::GetCutsceneZoom(state.fWideScreenMultiplier) - fZoom) * state.fProgress;
        }

        return 2.0f * atanf(fTan * fZoom / Screen.fAspectScaleX);
    }

    void __fastcall setFOV(void* pCamera, void* edx, float fFOV)
    {
        P_Camera::setFOV(pCamera, edx, CalculateFOV(fFOV));
    }

    // Portal culling in getFirstSceneToRender and getSceneToRender derives the frustum from the
    // camera FOV, so it needs the same scaling as P_Camera::validate (the mobile release does this
    // too). Without it rooms seen through portals get clipped to the 4:3 part of the screen.
    void getFirstSceneToRenderHook(SafetyHookContext& regs)
    {
        // [ebp-10h] is tan(fov / 2), st(0) is it multiplied by the viewport height
        *(float*)(regs.ebp - 0x10) *= Screen.fAspectScaleX;
        float fScaleY = Screen.fAspectScaleY;
        _asm fmul dword ptr[fScaleY]
    }

    void getSceneToRenderHook(SafetyHookContext& regs)
    {
        // st(1) is tan(fov / 2), st(0) is it multiplied by the viewport height
        float fScaleX = Screen.fAspectScaleX;
        float fScaleY = Screen.fAspectScaleY;
        _asm
        {
            fmul    dword ptr[fScaleY]
            fxch    st(1)
            fmul    dword ptr[fScaleX]
            fxch    st(1)
        }
    }
}

// Free camera (Ctrl+B, developer builds). MaxPayne_PlayerCamera::update places the level camera object: rotation
// rows (right, up, forward) at +0x30, position at +0x54, Y up. While flying the player camera's update is skipped and
// the object is turned and moved through the rooms the way the game's own fly camera does, so portal culling follows.
namespace FreeFlight
{
    constexpr uint32_t Rotation = 0x30;
    constexpr uint32_t Position = 0x54;

    SafetyHookInline UpdateHook;
    void(__fastcall* SetRotation)(uint8_t* object, void* edx, const float* matrix) = nullptr;
    void*(__fastcall* InitMoveResult)(void* result, void* edx) = nullptr;
    bool(__fastcall* MoveTo)(uint8_t* object, void* edx, const float* position, void* result, int responses) = nullptr;

    void __fastcall Update(uint8_t* camera, void* edx, void* target, void* time)
    {
        if (!asi_debug::FreeCamera::Active())
            UpdateHook.unsafe_fastcall(camera, edx, target, time);

        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        auto matrix = reinterpret_cast<float*>(camera + Rotation);
        auto position = *reinterpret_cast<asi_debug::Vector*>(camera + Position);
        asi_debug::Vector forward{ matrix[6], matrix[7], matrix[8] };
        asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
            return;

        auto right = up.Cross(forward).Normalized();
        const float rotation[9] = { right.x, right.y, right.z, up.x, up.y, up.z, forward.x, forward.y, forward.z };
        SetRotation(camera, nullptr, rotation);
        alignas(16) uint8_t result[256]{};
        InitMoveResult(result, nullptr);
        MoveTo(camera, nullptr, &position.x, result, 0);
    }

    // Game speed: MaxPayne_GameMode::update(frame time) runs the level, bullet time scales inside it
    std::atomic<float> Speed{ 1.0f };
    SafetyHookInline GameModeUpdateHook;
    void __fastcall GameModeUpdate(void* mode, void* edx, float frameTime)
    {
        GameModeUpdateHook.unsafe_fastcall(mode, edx, frameTime * Speed.load());
    }

    void Init()
    {
        GameModeUpdateHook = safetyhook::create_inline(hook::get_pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 5C 01 00 00 53 8B D9 8A 83"), GameModeUpdate);
        asi_debug::Menu::SetSpeed({ [] { return Speed.load(); }, [](float speed) { Speed = speed; } });

        // MaxPayne_PlayerCamera::update
        UpdateHook = safetyhook::create_inline(hook::get_pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 40 01 00 00 8B 45 08"), Update);
        // X_LevelRuntimeObject: set rotation, move-result constructor, move through rooms
        SetRotation = hook::get_pattern<std::remove_pointer_t<decltype(SetRotation)>>("55 8B EC 83 EC 08 53 89 4D F8 56 83 C1 30 57 89 4D FC 8B 75 08");
        InitMoveResult = hook::get_pattern<std::remove_pointer_t<decltype(InitMoveResult)>>("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 14 33 C0");
        MoveTo = hook::get_pattern<std::remove_pointer_t<decltype(MoveTo)>>("8B 44 24 0C 56 57 8B 7C 24 10 50 8B F1 8B 4C 24 10 57 51 8B CE E8");
        asi_debug::FreeCamera::rightHanded = false;
    }
}

class Camera
{
public:
    Camera()
    {
        WFP::onInitEvent() += []()
        {
            // FOV
            auto pattern = hook::pattern("8B 97 D0 05 00 00 52 8B CE FF 15"); // X_LevelRuntimeCamera camera setup
            P_Camera::setFOV = **pattern.get_first<decltype(P_Camera::setFOV)*>(11);
            injector::MakeCALL(pattern.get_first(9), X_LevelRuntimeCamera::setFOV, true);
            injector::MakeNOP(pattern.get_first(14), 1, true);

            pattern = hook::pattern("D9 87 FA 02 00 00 D8 A7 F6 02 00 00 C7 05");
            static auto getFirstSceneToRenderHook = safetyhook::create_mid(pattern.get_first(), X_LevelRuntimeCamera::getFirstSceneToRenderHook);

            pattern = hook::pattern("D9 86 FA 02 00 00 D8 A6 F6 02 00 00 DE F9 74");
            static auto getSceneToRenderHook = safetyhook::create_mid(pattern.get_first(), X_LevelRuntimeCamera::getSceneToRenderHook);

            if constexpr (WFP::DeveloperOverlay)
                FreeFlight::Init();
        };
    }
} Camera;
