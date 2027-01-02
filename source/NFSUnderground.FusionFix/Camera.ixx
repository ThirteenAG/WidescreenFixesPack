module;

#include <stdafx.h>
#include <cmath>
#include "FixSettings.hpp"
#include "Shared/NFS/FieldOfView.hpp"
#include <usercall.hpp>

export module Camera;

import ComVars;
import Input;
import PostFX;
import Resolution;

using namespace usercall;

// The right stick or mouse orbits the chase cameras. The heading stays fixed in world space as the car
// turns. When the player stops looking, the camera eases back behind the moving car.

namespace
{
    bool bFreeHeading = false;  // the free look has its own direction instead of the game's camera
    float WorldYaw = 0.0f;      // degrees, direction from the car to the camera in the world
    float PitchOffset = 0.0f;   // degrees, relative to the game's camera
    float HoldTime = 0.0f;      // seconds the camera keeps its direction after the last look input

    // Settings, also changed in the game's options menu
    const int* pFreeLook = nullptr;
    const int* pInvertLook = nullptr;
    const int* pOnlyHorizontalStick = nullptr;  // the right stick may be bound to vertical actions, such as shifting
    const float* pStickSensitivity = nullptr;
    const float* pMouseSensitivity = nullptr;
    const float* pReturnDelay = nullptr;
    const float* pReturnSpeed = nullptr;
    const float* pFovFactor = nullptr;           // Multiplier for the driving cameras' field of view
    const int* pScaling = nullptr;

    constexpr float StickDegreesPerSecond = 150.0f;
    constexpr float MouseDegreesPerCount = 0.15f;
    constexpr float CarMoveThreshold = 0.5f;

    float CarVelocityX = 0.0f;
    float CarVelocityY = 0.0f;
    bVector3 PrevCarPos = {};
    bool bPrevCarPosValid = false;

    uint8_t bLookBehind = 0;
    uint32_t nCameraMode = 0;

    using SteadyClock = std::chrono::steady_clock;

    constexpr float DEG2RAD = 0.0174532925f;

    float WrapDegrees(float angle)
    {
        angle = std::fmod(angle + 180.0f, 360.0f);
        return (angle < 0.0f ? angle + 360.0f : angle) - 180.0f;
    }

    void ResetLook()
    {
        bFreeHeading = false;
        PitchOffset = 0.0f;
        HoldTime = 0.0f;
        CarVelocityX = CarVelocityY = 0.0f;
        bPrevCarPosValid = false;
    }

    bool IsChaseCamera()
    {
        // Far, close and hood views; the bumper and drift views stay fixed
        return !bLookBehind && (nCameraMode == 0 || nCameraMode == 1 || nCameraMode == 4);
    }

    injector::hook_back<void(__cdecl*)(bVector3*, bVector3*, bMatrix4*, bVector3*)> hb_eCreateLookAtMatrix;
    void CreateLookAtMatrix(bVector3* to, bVector3* from, bMatrix4* out, bVector3* up)
    {
        Call<reg::eax, reg::edi, reg::esi, reg::stack>(hb_eCreateLookAtMatrix.fun, to, from, out, up);
    }

    // The last update of the chase camera. The camera isn't updated while the game is paused; the pause counts
    // as updates, so the look direction is kept through it.
    SteadyClock::time_point LastLookUpdate = {};

    void __cdecl eCreateLookAtMatrix(bVector3* to, bVector3* from, bMatrix4* out, bVector3* up)
    {
#ifndef ASI_OVERLAY
        if (!*pFreeLook)
        {
            ResetLook();
            return CreateLookAtMatrix(to, from, out, up);
        }
#endif

        auto look = Input::ConsumeLook();
#ifdef ASI_OVERLAY
        static bool wasFlying = false;
        if (IsChaseCamera() && nCameraMode != 4)
        {
            auto eye = *from;
            auto target = *to;
            auto vertical = *up;
            if (DeveloperOverlay::Fly(eye, target, vertical))
            {
                wasFlying = true;
                return CreateLookAtMatrix(&target, &eye, out, &vertical);
            }
        }
        if (wasFlying)
        {
            wasFlying = false;
            ResetLook();
            look = {};
        }
#endif

        // A new race, or the chase camera back after another view: the look starts behind the car, and
        // mouse movement made in the menus or while loading doesn't turn it
        auto now = SteadyClock::now();
        bool bRestart = now - LastLookUpdate > std::chrono::milliseconds(250);
        LastLookUpdate = now;
        if (bRestart)
        {
            ResetLook();
            look = {};
        }

        // The car was put somewhere else, such as back on the road
        if (bPrevCarPosValid && std::hypot(to->x - PrevCarPos.x, to->y - PrevCarPos.y) > 20.0f)
            ResetLook();

        if (!*pFreeLook || !IsChaseCamera() || GameFlowManager::IsPaused())
        {
            if (!*pFreeLook || !IsChaseCamera())
                ResetLook();
            return CreateLookAtMatrix(to, from, out, up);
        }

        // The game's time step of this frame, including the frame rate limiter's wait
        float dt = std::clamp(RealTimeElapsed.get(), 0.0f, 0.1f);

        // The car's velocity, smoothed a little against frame time noise
        if (bPrevCarPosValid && dt > 0.0f)
        {
            float blend = 1.0f - std::exp(-10.0f * dt);
            CarVelocityX += ((to->x - PrevCarPos.x) / dt - CarVelocityX) * blend;
            CarVelocityY += ((to->y - PrevCarPos.y) / dt - CarVelocityY) * blend;
        }
        PrevCarPos = *to;
        bPrevCarPosValid = true;

        // The game's camera: where it sits around the car
        float dx = from->x - to->x;
        float dy = from->y - to->y;
        float dz = from->z - to->z;
        float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        float gameYaw = std::atan2(dy, dx) / DEG2RAD;
        float gamePitch = std::atan2(dz, std::hypot(dx, dy)) / DEG2RAD;

        float yawInput = -look.stickX * StickDegreesPerSecond * (*pStickSensitivity) * dt;
        float pitchInput = (*pOnlyHorizontalStick != 0) ? 0.0f : look.stickY * StickDegreesPerSecond * (*pStickSensitivity) * dt;

        yawInput -= look.mouseX * MouseDegreesPerCount * (*pMouseSensitivity);
        pitchInput += look.mouseY * MouseDegreesPerCount * (*pMouseSensitivity);

        if ((*pInvertLook != 0))
            pitchInput = -pitchInput;

        if (std::fabs(yawInput) > 0.001f || std::fabs(pitchInput) > 0.001f)
        {
            if (!bFreeHeading)
            {
                bFreeHeading = true;
                WorldYaw = gameYaw;
            }
            WorldYaw = WrapDegrees(WorldYaw + yawInput);
            PitchOffset = std::clamp(PitchOffset + pitchInput, -20.0f, 60.0f);
            HoldTime = std::max(0.0f, *pReturnDelay);
        }
        else if (bFreeHeading)
        {
            HoldTime -= dt;
            if (HoldTime <= 0.0f)
            {
                HoldTime = 0.0f;

                // Ease back to the game's own camera while the car moves. The game's camera is the target, so
                // there's no jump when it takes over again.
                if (std::hypot(CarVelocityX, CarVelocityY) > CarMoveThreshold)
                {
                    float blend = 1.0f - std::exp(-std::max(0.1f, *pReturnSpeed) * dt);
                    WorldYaw = WrapDegrees(WorldYaw + WrapDegrees(gameYaw - WorldYaw) * blend);
                    PitchOffset -= PitchOffset * blend;
                }

                // Back with the game's own camera once the difference can't be seen
                if (std::fabs(WrapDegrees(WorldYaw - gameYaw)) < 0.05f && std::fabs(PitchOffset) < 0.05f)
                {
                    bFreeHeading = false;
                    PitchOffset = 0.0f;
                }
            }
        }

        if (!bFreeHeading)
            return CreateLookAtMatrix(to, from, out, up);

        // Put the camera at the look direction around the car, at the game's distance
        float yaw = WorldYaw * DEG2RAD;
        float pitch = std::clamp((gamePitch + PitchOffset) * DEG2RAD, -1.39626f, 1.39626f);

        bVector3 orbit =
        {
            to->x + dist * std::cos(pitch) * std::cos(yaw),
            to->y + dist * std::cos(pitch) * std::sin(yaw),
            to->z + dist * std::sin(pitch)
        };
        *from = orbit;
        CreateLookAtMatrix(to, from, out, up);
    }

}

// The front end also plays movies. Suppress only the cursor draw so clicks still skip them.
namespace
{
    bool RaceMenuHasControl()
    {
        auto name = TopScreen();
        return name && _strnicmp(name, "HUD", 3) && _strnicmp(name, "2PHud", 5) &&
            _strnicmp(name, "FadeScreen", 10) && _strnicmp(name, "Loading", 7);
    }

    const char* PreviewScreen()
    {
        if (!IsFrontEnd() || MovieIsPlaying() || DeveloperOverlay::BlocksInput() || hWnd != GetForegroundWindow())
            return nullptr;
        auto screen = TopScreen();
        if (!screen)
            return nullptr;
        auto dialog = CallAndRet<uintptr_t, reg::eax>(FEPkgMgr_FindPackage, "GenericDialog.fng");
        if (dialog && *reinterpret_cast<int*>(dialog + 0x18))
            return nullptr;
        if (!_strnicmp(screen, "MU_Garage", 9) || !_stricmp(screen, "MU_QuickRaceCarSelect.fng") ||
            !_stricmp(screen, "MU_MainMenuCarCustomize.fng") || !_stricmp(screen, "MU_UG_ChooseCareerCar.fng") ||
            !_stricmp(screen, "MU_UG_TradeCareerCar.fng") || !_stricmp(screen, "MU_UG_SamanthaGiveth.fng") ||
            !_stricmp(screen, "PC_ColorPicker.fng"))
            return screen;
        return nullptr;
    }

    float previewScale{ 1.0f };

    void UpdateGarage(SafetyHookContext& regs)
    {
        static const char* previous{};
        static bool ready{};
        auto screen = PreviewScreen();
        auto look = Input::ConsumeLook();
        int wheel = std::exchange(Input::previewWheel, 0);
        auto camera = reinterpret_cast<uint8_t*>(regs.esi);
        auto& mode = *reinterpret_cast<int*>(camera + 44);
        // Replace the frame-scaled mouse velocity. The game still handles the idle timer and transitions.
        if (mode == 3)
            std::fill_n(reinterpret_cast<float*>(camera + 384), 3, 0.0f);
        if (previous != screen)
        {
            previous = screen;
            previewScale = 1.0f;
            ready = false;
        }
        if (!screen)
            return;

        float dt = RealTimeElapsed.get();
        if (!Input::previewZoom)
            ready = true;
        float speed = ready ? Input::previewZoom : 0.0f;
        if (speed || wheel)
            previewScale = std::clamp(previewScale * std::exp(speed * dt * 0.85f - float(wheel) / 1000.0f), 0.4f, 1.4f);

        if (mode != 1 && mode != 3)
            return;
        float step = StickDegreesPerSecond * *pStickSensitivity * dt;
        float dx = look.stickX * step;
        float dy = look.stickY * step;
        if (Input::previewDrag)
        {
            dx += look.mouseX * MouseDegreesPerCount * *pMouseSensitivity;
            dy += look.mouseY * MouseDegreesPerCount * *pMouseSensitivity;
        }
        if (dx || dy)
        {
            mode = 3;
            auto& pitch = *reinterpret_cast<float*>(camera + 64);
            auto& yaw = *reinterpret_cast<float*>(camera + 68);
            pitch = std::clamp(pitch + (*pInvertLook ? -dy : dy), 85.0f, 140.0f);
            yaw = std::fmod(yaw + dx, 360.0f);
        }
    }

    // The garage fixes the orbit radius at six. Vary only the lens of the rendered shot.
    void GarageLens(SafetyHookContext& regs)
    {
        if (previewScale != 1.0f && regs.edx && IsFrontEnd())
        {
            float angle = float(regs.edx);
            float adjusted = std::clamp(angle * previewScale, 14.0f * 65536.0f / 360.0f, 85.0f * 65536.0f / 360.0f);
            previewScale = adjusted / angle;
            regs.edx = static_cast<uint32_t>(adjusted);
        }
    }

    SafetyHookInline shDrawCursor = {};
    void __cdecl DrawCursor(int x, int y)
    {
        constexpr int PostRace = 8;
        auto coordinator = *GameFlowManager::pRaceCoordinator;
        bool results = coordinator && *coordinator == PostRace;
        bool menu = IsFrontEnd() || (nGameState == GameStateRacing && (GameFlowManager::IsPaused() || results || RaceMenuHasControl()));
        if (menu && !MovieIsPlaying() && !Input::UsingGamepad())
            shDrawCursor.unsafe_ccall(x, y);
    }
}

class Camera
{
public:
    Camera()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 ? 81 EC ? ? ? ? A1 ? ? ? ? 53 8B 5D");
            shDrawCursor = safetyhook::create_inline(pattern.get_first(), DrawCursor);
        };

        WFP::onInitEventAsync() += []()
        {
            pFreeLook = &FixSettings().Int("CAMERA.FreeLook");
            pInvertLook = &FixSettings().Int("CAMERA.InvertLook");
            pOnlyHorizontalStick = &FixSettings().Int("CAMERA.OnlyAllowHorizontalStickMovement");
            pStickSensitivity = &FixSettings().Float("MAIN.GamepadCameraSpeed");
            pMouseSensitivity = &FixSettings().Float("MAIN.MouseSensitivity");
            pReturnDelay = &FixSettings().Float("CAMERA.ReturnDelay");
            pReturnSpeed = &FixSettings().Float("CAMERA.ReturnSpeed");
            pFovFactor = &FixSettings().Float("MAIN.FOVFactor");
            pScaling = &FixSettings().Int("GRAPHICS.Scaling");

            Input::PreviewScreen = PreviewScreen;
            auto garage = hook::pattern("8B 46 2C 83 F8 03 0F 85 ? ? ? ? D9 05 ? ? ? ? D8 0D");
            static auto GarageHook = safetyhook::create_mid(garage.get_first(), UpdateGarage);
            auto lens = hook::pattern("C1 E8 1F 03 D0 66 89 91 C4 00 00 00 8B 56 1C D9 47 08");
            static auto LensHook = safetyhook::create_mid(lens.get_first(5), GarageLens);

            // While paused the camera keeps its look direction, and the mouse moves the cursor, not the camera
            WFP::onMenuDrawingEvent() += []()
            {
                if (!*pFreeLook)
                    return;
                LastLookUpdate = SteadyClock::now();
                Input::ConsumeLook();
            };

            // CubicCameraMover::Update
            auto pattern = hook::pattern("E8 ? ? ? ? 8B 43 ? 50 8D BC 24");
            hb_eCreateLookAtMatrix.fun = MakeUsercall(pattern.get_first(), [](SafetyHookContext& regs)
            {
                eCreateLookAtMatrix((bVector3*)regs.eax, (bVector3*)regs.edi, (bMatrix4*)regs.esi, *(bVector3**)(regs.esp + 0x0));
            });

            // CubicCameraMover::Update, the camera mover of the driving views (chase, hood, bumper, drift and look
            // back), sets the camera's field of view (bAngle: 65536 = 360 degrees) from its smoothed value every
            // frame: the field-of-view multiplier applies to it. The front end's cameras are other
            // movers and stay as they are. The player view's projection takes the tangent of 1.1 times the
            // half-angle, widened for the screen like in Rendering.
            pattern = hook::pattern("8B 4B 1C 66 89 81 C4 00 00 00 66 83 3F 03");
            static std::vector<SafetyHookMid> DrivingFOVHooks;
            NFSFieldOfView::InstallDrivingHooks(pattern, 3, 1, DrivingFOVHooks, +[](SafetyHookContext& regs)
            {
                float tanScale = GetAspectRatio() * 0.75f * (*pScaling ? 1.0252904893f : 1.0f);
                float maximum = NFSFieldOfView::HorizontalLimit(float(0x7000), tanScale, 1.1f);
                regs.eax = NFSFieldOfView::ScaleDrivingAngle(regs.eax, *pFovFactor, maximum);
            });

            pattern = hook::pattern("C6 43 ? ? 74 ? 8B 43 ? 85 C0 0F 84");
            static auto GetCameraData = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                bLookBehind = *(uint8_t*)(regs.ebx + 0x45);
                nCameraMode = *(uint32_t*)(regs.ebx + 0x40);
            });
        };
    }
} Camera;
