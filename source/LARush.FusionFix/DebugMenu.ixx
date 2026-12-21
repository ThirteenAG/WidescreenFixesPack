module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import ComVars;
import Window;
import DeveloperOverlay;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: each camera (slots of 0x340 bytes) keeps a D3D view matrix at +0 and the eye position at +0x180; the render
// code copies them to the renderer when a camera begins a pass. The world is drawn by several cameras that share the
// player's view (scene passes, and the sky with the same rotation and no translation). The free camera replaces the
// view of every camera that shows the player's view, and puts the game's back when the next game loop starts, so game
// code never sees it. Y is up.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    struct Matrix
    {
        float m[4][4];
    };

    constexpr int ViewMatrix = 0x000;
    constexpr int EyePosition = 0x180;
    constexpr int Viewport = 0x190;
    constexpr int ProjectionDirty = 0x32C;

    Matrix& View(uint8_t* camera) { return *reinterpret_cast<Matrix*>(camera + ViewMatrix); }
    float* Eye(uint8_t* camera) { return reinterpret_cast<float*>(camera + EyePosition); }

    bool SameRotation(const Matrix& a, const Matrix& b)
    {
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                if (std::fabs(a.m[r][c] - b.m[r][c]) > 1e-4f)
                    return false;
        return true;
    }

    bool SameTranslation(const Matrix& a, const Matrix& b)
    {
        for (int c = 0; c < 3; ++c)
            if (std::fabs(a.m[3][c] - b.m[3][c]) > 1e-2f)
                return false;
        return true;
    }

    bool NoTranslation(const Matrix& a)
    {
        return std::fabs(a.m[3][0]) < 1e-3f && std::fabs(a.m[3][1]) < 1e-3f && std::fabs(a.m[3][2]) < 1e-3f;
    }

    // The camera that shows the player's view: the first one each frame with the full height of the window, somewhere
    // in the world
    uint8_t* MainCamera = nullptr;
    bool IsMain(uint8_t* camera)
    {
        const auto viewport = reinterpret_cast<int32_t*>(camera + Viewport);
        return viewport[3] == Screen.nHeight && viewport[2] >= viewport[3] && !NoTranslation(View(camera));
    }

    // This frame: the game's view, the free camera's, and the cameras changed (with what they had)
    struct Changed
    {
        uint8_t* camera;
        Matrix view;
        float eye[4];
        Matrix written;
    };
    std::vector<Changed> ChangedCameras;
    Matrix GameView{}, FlyView{};
    Vector FlyEye{};
    bool Flying = false;
    uint32_t Frame = 0, UpdatedFrame = ~0u;

    void Restore()
    {
        for (auto& changed : ChangedCameras)
        {
            if (std::memcmp(&View(changed.camera), &changed.written, sizeof(Matrix)))
                continue;
            View(changed.camera) = changed.view;
            std::memcpy(Eye(changed.camera), changed.eye, sizeof(changed.eye));
            *reinterpret_cast<int32_t*>(changed.camera + ProjectionDirty) = 1;
        }
        ChangedCameras.clear();
    }

    void UpdateFreeCamera()
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        Flying = false;
        if (!MainCamera)
            return;
        GameView = View(MainCamera);
        // Columns of the view matrix are the camera's axes in the world; the camera looks along -back
        const auto& g = GameView.m;
        const Vector right{ g[0][0], g[1][0], g[2][0] };
        const Vector up{ g[0][1], g[1][1], g[2][1] };
        const Vector back{ g[0][2], g[1][2], g[2][2] };
        Vector position{ Eye(MainCamera)[0], Eye(MainCamera)[1], Eye(MainCamera)[2] };
        Vector forward = back * -1.0f;
        Vector worldUp{ 0.0f, 1.0f, 0.0f };
        if (!asi_debug::FreeCamera::Update(dt, position, forward, worldUp))
            return;

        // Keep the game's handedness: right = sign * (up x back)
        const float hand = right.Dot(up.Cross(back)) < 0.0f ? -1.0f : 1.0f;
        const auto newBack = (forward * -1.0f).Normalized();
        const auto newUp = worldUp.Normalized();
        const auto newRight = newUp.Cross(newBack).Normalized() * hand;
        auto& m = FlyView.m;
        m[0][0] = newRight.x; m[1][0] = newRight.y; m[2][0] = newRight.z;
        m[0][1] = newUp.x; m[1][1] = newUp.y; m[2][1] = newUp.z;
        m[0][2] = newBack.x; m[1][2] = newBack.y; m[2][2] = newBack.z;
        m[0][3] = m[1][3] = m[2][3] = 0.0f;
        m[3][0] = -position.Dot(newRight);
        m[3][1] = -position.Dot(newUp);
        m[3][2] = -position.Dot(newBack);
        m[3][3] = 1.0f;
        FlyEye = position;
        Flying = true;
    }

    SafetyHookInline BeginRenderHook;
    int __fastcall BeginRender(uint8_t* camera, void*)
    {
        // The scene comes first; later full-screen cameras draw 3D parts of the HUD
        static uint32_t mainFrame = ~0u;
        if (mainFrame != Frame && IsMain(camera))
        {
            mainFrame = Frame;
            MainCamera = camera;
        }
        if (UpdatedFrame != Frame)
        {
            UpdatedFrame = Frame;
            UpdateFreeCamera();
        }
        if (Flying)
        {
            auto& view = View(camera);
            const bool known = std::any_of(ChangedCameras.begin(), ChangedCameras.end(), [camera](const Changed& c) { return c.camera == camera; });
            if (!known && SameRotation(view, GameView) && (SameTranslation(view, GameView) || NoTranslation(view)))
            {
                Changed changed{ camera, view, {}, FlyView };
                std::memcpy(changed.eye, Eye(camera), sizeof(changed.eye));
                const bool sky = NoTranslation(view);
                if (sky)
                    changed.written.m[3][0] = changed.written.m[3][1] = changed.written.m[3][2] = 0.0f;
                view = changed.written;
                if (!sky)
                {
                    Eye(camera)[0] = FlyEye.x;
                    Eye(camera)[1] = FlyEye.y;
                    Eye(camera)[2] = FlyEye.z;
                }
                *reinterpret_cast<int32_t*>(camera + ProjectionDirty) = 1;
                ChangedCameras.push_back(changed);
            }
        }
        return BeginRenderHook.thiscall<int>(camera);
    }

    void Install()
    {
        auto begin = hook::pattern("83 EC 40 53 56 8B F1 8B 8E 20 03 00 00 85 C9 57 74 ? 8B 86 24 03 00 00");
        BeginRenderHook = safetyhook::create_inline(begin.get_first(), BeginRender);

        asi_debug::FreeCamera::rightHanded = true;
        asi_debug::FreeCamera::speed = 600.0f;
        asi_debug::FreeCamera::maxSpeed = 10000.0f;
        asi_debug::AddMenuPage();
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []() { Install(); };
        WFP::onGameProcessEvent() += []()
        {
            // A new game loop: the game's own cameras come back before its code runs
            Restore();
            ++Frame;
        };
    }
} DebugMenu;
#endif
