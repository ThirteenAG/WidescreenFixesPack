module;

#include <stdafx.h>
#include <cmath>
#include "FixSettings.hpp"

export module Camera;

import ComVars;
import Input;
import PostFX;

// Free look for the chase cameras: the right stick or the mouse orbits the camera around the car. Like the
// car camera of GTA San Andreas, the look direction stays put in the world when the car turns. Once the
// camera is let go, it eases back to the game's own camera while the car moves.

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
    const int* pDriftCamera = nullptr;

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
        // Far, close and hood views; the bumper views stay fixed
        return !bLookBehind && (nCameraMode == 0 || nCameraMode == 1 || nCameraMode == 5);
    }

    injector::hook_back<void(__cdecl*)(bMatrix4*, bVector3*, bVector3*, bVector3*)> hb_eCreateLookAtMatrix;
    void CreateLookAtMatrix(bVector3* to, bVector3* from, bMatrix4* out, bVector3* up)
    {
        hb_eCreateLookAtMatrix.fun(out, from, to, up);
    }

    void __cdecl eCreateLookAtMatrix(bMatrix4* out, bVector3* from, bVector3* to, bVector3* up)
    {
        auto look = Input::ConsumeLook();
#ifdef ASI_OVERLAY
        static bool wasFlying = false;
        if (IsChaseCamera() && nCameraMode != 5)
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
        static auto lastUpdate = SteadyClock::time_point{};
        auto now = SteadyClock::now();
        bool bRestart = now - lastUpdate > std::chrono::milliseconds(250);
        lastUpdate = now;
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

        float dt = std::clamp(actualDeltaTime, 0.0f, 0.1f);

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

        // Like San Andreas: the look direction is a direction in the world, so turning the car doesn't
        // turn it. After the return delay without looking, the camera eases back behind the car.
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
    // Follow the active package list in input order. The simulation can keep running under a menu.
    uint8_t* TopPackage()
    {
        auto instance = static_cast<uint8_t*>(*cFEng::pInstance);
        if (!instance)
            return nullptr;
        auto engine = *reinterpret_cast<uint8_t**>(instance + 8);
        if (!engine)
            return nullptr;
        auto package = *reinterpret_cast<uint8_t**>(engine + 0xE4);
        while (package && !*reinterpret_cast<uint32_t*>(package + 0x1C))
            package = *reinterpret_cast<uint8_t**>(package + 4);
        return package;
    }

    const char* TopScreen()
    {
        auto package = TopPackage();
        return package ? *reinterpret_cast<const char**>(package + 0x0C) : nullptr;
    }

    bool IsPreview(const char* name)
    {
        constexpr const char* screens[] =
        {
            "UI_Main.fng", "UI_QRModeSelect.fng", "UI_QRTrackSelect.fng",
            "UI_PC_Customize_Options.fng", "UI_NeonPartsOverlay.fng", "UI_IcePartsOverlay.fng",
            "UI_QRCarSelect.fng", "UI_CareerCarSelect.fng", "UI_CareerCarLot.fng",
            "UI_CareerCrib.fng", "UI_ShowCase_Preview.fng", "UI_CustomNeonMain.fng",
            "UI_ICEMain.fng", "UI_PerformanceBrandSelect.fng", "UI_DecalsOverlay.fng",
            "UI_Paint.fng", "UI_ChoosePaintCategory.fng", "UI_ChooseVinylLayer.fng",
            "UI_Rims_Browser.fng", "UI_ChooseRimBrand.fng", "UI_GenericParts_Browser.fng",
            "UI_ChooseSpinner.fng", "UI_ChooseUniquePart.fng", "UI_DecalMain.fng",
            "UI_BuyPerformanceParts.fng", "UI_ChoosePerformancePackage.fng",
            "UI_ChoosePerformanceCategory.fng", "UI_ChooseCustomizeCategory.fng",
        };
        for (auto screen : screens)
        {
            if (!_stricmp(name, screen))
                return true;
        }
        return false;
    }

    const char* PreviewScreen()
    {
        if (!IsFrontEnd() || CurrentDialog || MovieIsPlaying() || DeveloperOverlay::BlocksInput() || hWnd != GetForegroundWindow())
            return nullptr;
        auto name = TopScreen();
        return name && IsPreview(name) ? name : nullptr;
    }

    const float* canvasCenter{};
    int previewWheel{};
    bool dragging{}, middleHeld{};

    struct Bounds
    {
        float left, top, right, bottom;
    };
    bool (__cdecl* ObjectBounds)(void*, Bounds*){};

    // Use the same bounds as the game's button checks. Group children use local coordinates.
    bool OverControl(uint8_t* object, float x, float y)
    {
        for (; object; object = *reinterpret_cast<uint8_t**>(object + 4))
        {
            if (object[0x1C] & 1)
                continue;
            auto data = *reinterpret_cast<float**>(object + 0x2C);
            if (!data)
                continue;
            auto type = *reinterpret_cast<int*>(object + 0x18);
            if (type == 5)
            {
                if (OverControl(*reinterpret_cast<uint8_t**>(object + 0x64), x - data[7], y - data[8]))
                    return true;
                continue;
            }
            Bounds box{};
            if (!ObjectBounds(object, &box))
                continue;
            // Background images span the car as well as the controls.
            if (box.right - box.left > 480 && box.bottom - box.top > 240)
                continue;
            if (x >= box.left && x <= box.right && y >= box.top && y <= box.bottom)
                return true;
        }
        return false;
    }

    // Decide who owns the press before the cursor can leave the button or cross the list.
    bool PreviewMouse(int x, int y, bool left, bool middle, int wheel)
    {
        static bool held{};
        static const char* previous{};
        auto screen = PreviewScreen();
        if (previous != screen || !left)
            dragging = false;
        previous = screen;
        middleHeld = middle;
        bool pressed = left && !held;
        held = left;
        if (!screen || (!pressed && !wheel))
            return false;

        bool list = !_stricmp(screen, "UI_GenericParts_Browser.fng") || !_stricmp(screen, "UI_Rims_Browser.fng") ||
            !_stricmp(screen, "UI_Paint.fng") || !_stricmp(screen, "UI_BuyPerformanceParts.fng");
        float localX = float(x) - *canvasCenter;
        float localY = float(y) - 240.0f;
        bool overCar = !list || localX >= -100.0f || localX < -320.0f;
        for (auto package = TopPackage(); package && overCar; package = *reinterpret_cast<uint8_t**>(package + 4))
        {
            if (!*reinterpret_cast<uint32_t*>(package + 0x1C))
                continue;
            auto objects = *reinterpret_cast<uint8_t**>(package + 0x4C);
            overCar = !OverControl(objects, localX, localY);
        }
        if (pressed)
            dragging = overCar;
        if (wheel && overCar)
        {
            previewWheel += wheel;
            return true;
        }
        return false;
    }

    // Feed the native turntable and height controls before the garage updates. Both multiply
    // by the frame step at 60 Hz. Mouse counts already describe the whole frame's movement.
    void UpdateGarage(SafetyHookContext& regs)
    {
        auto garage = reinterpret_cast<uint8_t*>(regs.esi);
        auto& turn = *reinterpret_cast<float*>(garage + 584);
        auto& lift = *reinterpret_cast<float*>(garage + 588);
        turn = lift = 0.0f;
        auto look = Input::ConsumeLook();
        if (!PreviewScreen() || actualDeltaTime <= 0.0f)
            return;

        float stick = StickDegreesPerSecond * *pStickSensitivity / 60.0f;
        turn = look.stickX * stick;
        lift = look.stickY * stick;
        if (dragging || middleHeld)
        {
            float mouse = MouseDegreesPerCount * *pMouseSensitivity / (60.0f * actualDeltaTime);
            turn += look.mouseX * mouse;
            lift += look.mouseY * mouse;
        }
        if (*pInvertLook)
            lift = -lift;
    }

    // A screen left while zoomed gives the lens back within a moment instead of in one frame.
    void ReturnLens(float& scale, bool& returning, float seconds)
    {
        if (!returning)
            return;
        scale = std::pow(scale, std::exp(-10.0f * seconds));
        if (std::abs(scale - 1.0f) < 0.005f)
        {
            scale = 1.0f;
            returning = false;
        }
    }

    // The part camera has its own target and distance. Zoom the lens without leaving that shot.
    void UpdatePreview(SafetyHookContext& regs)
    {
        static const char* previous{};
        static float scale{ 1.0f };
        static bool ready{}, returning{};
        int wheel = std::exchange(previewWheel, 0);
        float speed{};
        for (const auto& stick : Input::RightStick)
        {
            if (std::chrono::steady_clock::now() - stick.updated < std::chrono::milliseconds(100) && std::abs(stick.zoom) > std::abs(speed))
                speed = stick.zoom;
        }
        auto screen = PreviewScreen();

        if (previous != screen)
        {
            previous = screen;
            ready = false;
            returning = scale != 1.0f;
        }
        if (!IsFrontEnd())
            scale = 1.0f;
        if (screen)
        {
            if (std::abs(speed) < 0.12f)
                ready = true;
            if (!ready)
                speed = 0.0f;
            if (speed || wheel)
            {
                scale *= std::exp(speed * actualDeltaTime * 0.85f - float(wheel) / 1000.0f);
                returning = false;
            }
        }
        ReturnLens(scale, returning, actualDeltaTime);
        if (scale != 1.0f && regs.edx)
        {
            float angle = float(regs.edx);
            float adjusted = std::clamp(angle * scale, 14.0f * 65536.0f / 360.0f, 85.0f * 65536.0f / 360.0f);
            scale = adjusted / angle;
            regs.edx = static_cast<uint32_t>(adjusted);
        }
    }

    bool RaceMenuHasControl()
    {
        auto name = TopScreen();
        return name && _strnicmp(name, "HUD", 3) && _strnicmp(name, "2PHud", 5) &&
            _strnicmp(name, "FadeScreen", 10) && _strnicmp(name, "Loading", 7);
    }

    SafetyHookInline shDrawCursor = {};
    void __cdecl DrawCursor(int x, int y)
    {
        constexpr int PostRace = 7;
        auto coordinator = *GameFlowManager::pRaceCoordinator;
        bool results = coordinator && *coordinator == PostRace;
        bool menu = IsFrontEnd() || (nGameState == GameStateRacing && (GameFlowManager::IsPaused() || results || CurrentDialog || RaceMenuHasControl()));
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
            auto pattern = hook::pattern("55 8B EC 83 E4 ? 81 EC ? ? ? ? A1 ? ? ? ? 53 8B 5D ? 56 57");
            auto lens = hook::pattern("C1 E9 1F 03 D1 66 89 90 C4 00 00 00 A1 ? ? ? ? 85 C0 75 21");
            static auto LensHook = safetyhook::create_mid(lens.get_first(5), UpdatePreview);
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
            pDriftCamera = &FixSettings().Int("CAMERA.DriftCamera");

            auto garage = hook::pattern("68 BA 56 83 C9 8B CE E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 46 54 8B 4C 86 4C");
            static auto GarageHook = safetyhook::create_mid(garage.get_first(7), UpdateGarage);
            injector::MakeNOP(garage.get_first(14), 5, true);
            auto center = hook::pattern("D8 25 ? ? ? ? 8B 4C 24 28 6A 00 8D 54 24 48 D9 5C 24 48 89 4C 24 50 D9 44 24 28 8B 0B");
            canvasCenter = *center.get_first<float*>(2);
            auto hit = hook::pattern("8B 44 24 0C 83 EC 10 85 C0 74 54 8D 4C 24 00 51 50 E8 ? ? ? ? 83 C4 08 84 C0 74 42");
            ObjectBounds = reinterpret_cast<decltype(ObjectBounds)>(injector::GetBranchDestination(hit.get_first(17)).as_int());
            Input::PreviewMouse = PreviewMouse;

            // CubicCameraMover::Update
            auto pattern = hook::pattern("E8 ? ? ? ? 8B 4E ? 8D 84 24 ? ? ? ? 50 51");
            hb_eCreateLookAtMatrix.fun = injector::MakeCALL(pattern.get_first(), eCreateLookAtMatrix, true).get();

            // CubicCameraMover::Update: in drift races the game clears the part of the view data that pulls the
            // camera away from the car when accelerating and towards it when braking. Do that in every race too.
            pattern = hook::pattern("C7 84 24 00 01 00 00 00 00 00 00 C7 84 24 04 01 00 00 00 00 00 00 C7 84 24 08 01 00 00 00 00 00 00 8B 4E 2C");
            static auto DriftCamera = safetyhook::create_mid(pattern.get_first(33), [](SafetyHookContext& regs)
            {
                if (*pDriftCamera)
                    std::fill_n((float*)(regs.esp + 0x100), 3, 0.0f);
            });

            pattern = hook::pattern("8B 5E ? 83 FB ? 74");
            static auto GetCameraData = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                bLookBehind = *(uint8_t*)(regs.esi + 0x51);
                nCameraMode = *(uint32_t*)(regs.esi + 0x48);
            });
        };
    }
} Camera;
