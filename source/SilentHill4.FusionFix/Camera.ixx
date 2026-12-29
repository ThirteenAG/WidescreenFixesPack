module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "Shared/SilentHill/Display.hpp"
#include "Shared/SilentHill/Gamepad.hpp"
#include "overlay/OverlayD3D8.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module Camera;

import ComVars;

#ifdef ASI_OVERLAY
namespace
{
    using Flight = asi_debug::FreeCamera;
    asi_overlay::D3D8Overlay overlay;
    SafetyHookInline stateHook, dataHook;

    bool BlockControls()
    {
        return overlay.BlocksInput() || Flight::BlocksGameInput();
    }

    HRESULT WINAPI ReadState(IDirectInputDevice8A* device, DWORD size, void* data)
    {
        auto result = stateHook.unsafe_stdcall<HRESULT>(device, size, data);
        if (SUCCEEDED(result) && data && BlockControls())
        {
            if (size == 256 || size == sizeof(DIMOUSESTATE) || size == sizeof(DIMOUSESTATE2))
                memset(data, 0, size);
            else if (size == sizeof(DIJOYSTATE) || size == sizeof(DIJOYSTATE2))
            {
                auto& joy = *static_cast<DIJOYSTATE*>(data);
                auto& layout = SHPad::Detail::PadLayout;
                for (int offset : { int(layout.leftX), int(layout.leftY), int(layout.rightX), int(layout.rightY), layout.ltAxis, layout.rtAxis })
                {
                    if (offset >= 0)
                    {
                        const float neutral = offset == layout.ltAxis || offset == layout.rtAxis ? -1.0f : 0.0f;
                        *reinterpret_cast<LONG*>(static_cast<uint8_t*>(data) + offset) = SHPad::Detail::Denormalise(device, offset, neutral);
                    }
                }
                memset(joy.rgbButtons, 0, sizeof(joy.rgbButtons));
                memset(joy.rgdwPOV, 0xFF, sizeof(joy.rgdwPOV));
            }
        }
        return result;
    }

    HRESULT WINAPI ReadEvents(IDirectInputDevice8A* device, DWORD size, DIDEVICEOBJECTDATA* data, DWORD* count, DWORD flags)
    {
        auto result = dataHook.unsafe_stdcall<HRESULT>(device, size, data, count, flags);
        if (SUCCEEDED(result) && count && BlockControls())
            *count = 0;
        return result;
    }

    void InitOverlay()
    {
        Flight::UseOwnMouse();
        Flight::speed = 1000.0f;
        Flight::maxSpeed = 10000.0f;
        asi_debug::AddMenuPage();
        SHDisplay::OnWindowMessage().insert(SHDisplay::OnWindowMessage().begin(), [](HWND window, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result)
        {
            Flight::window = window;
            if (overlay.Message(window, msg, wp, lp, result))
                return true;
            return msg != WM_INPUT && Flight::Message(msg, wp, lp);
        });
        SHDisplay::OnPresent().push_back([]()
        {
            HMODULE module = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&InitOverlay), &module);
            overlay.Present(SHDisplay::Get().device, module);
        });
        stateHook = safetyhook::create_inline(&SHPad::Detail::GetDeviceState, ReadState);
        dataHook = safetyhook::create_inline(&SHPad::Detail::GetDeviceData, ReadEvents);
    }
}

export void FlightMouse(int x, int y)
{
    if (Flight::Active() && !overlay.BlocksInput())
        Flight::AddMouse(x, y);
}

export bool BlockGameControls()
{
    return BlockControls();
}
#endif


// The modern camera: a free third-person camera over Henry's right shoulder outside the apartment, turned with the
// right stick or the mouse, in the style of the Silent Hill 2 remake. Movement follows the camera (the game's own
// third-person movement is already camera-relative), readying a weapon brings the camera closer, and with no enemy
// locked on Henry faces where the camera looks, so the game's lock-on picks the enemies in view. The apartment's
// first-person views, cutscenes, scripted cameras, menus, the item ring and the map stay native.
//
// The game's outdoor camera task keeps running underneath; the fix replaces its result. Conventions of the game:
// about 200 units per metre, Y points down, yaw 0 looks along +Z, matrices are camera-to-world rows right, up,
// forward, eye.

namespace
{
    constexpr float Pi = 3.14159265f;
    constexpr float Metre = 200.0f;

    int(__cdecl* OutdoorTask)() = nullptr;
    int(__cdecl* SegmentHit)(float* segment, float* plane) = nullptr;
    int(__cdecl* HitDistance)(float* t, float* segment, float* plane) = nullptr;
    int(__cdecl* SetEye)(float* eye, int smooth) = nullptr;
    int(__cdecl* SetTarget)(float* target, int smooth) = nullptr;

    SafetyHookInline IntentHook;

    bool Active = false;
    bool HaveOrbit = false;
    uint32_t LastFrame = 0, Frame = 0;
    constexpr float RestPitch = -0.12f;
    float Yaw = 0, Pitch = RestPitch;
    float CurrentDistance = 0, CurrentShoulder = 0, CurrentFov = 0, CollisionDistance = 0;
    float RecentreTime = 0;
    float LastEye[4] = {}, LastTarget[4] = {};

    float Wrap(float a)
    {
        while (a > Pi) a -= 2 * Pi;
        while (a < -Pi) a += 2 * Pi;
        return a;
    }

    float Approach(float current, float target, float rate, float dt)
    {
        return target + (current - target) * std::exp(-rate * dt);
    }

    template<class T> T& At(uint8_t* base, int offset) { return *reinterpret_cast<T*>(base + offset); }

    bool GameplayView()
    {
        if (!bGameOver.is_initialized() || !pCharacter)
            return false;
        if (nGameMode != 0 || ((nSceneFlags & 1) && !bBackgroundScene) || nSceneFlag2 || bControlLocked || bScriptedCamera ||
            bAutoWalk || bCameraOverride || bGameOver)
            return false;
        int status = At<int32_t>(aPlayerStatus->data(), 0xC4);
        return status >= 0 && status < 6;
    }

    bool CanRun()
    {
        return FixSettingNumber("CAMERA.Camera", 1) == 1 && bThirdPerson.is_initialized() && bThirdPerson && GameplayView();
    }

    // Free fraction of the segment from -> to
    float FreeFraction(const float* from, const float* to)
    {
        float segment[8] = { from[0], from[1], from[2], 1.0f, to[0], to[1], to[2], 1.0f };
        float plane[4] = {};
        if (!SegmentHit(segment, plane))
            return 1.0f;
        float t = 0;
        if (!HitDistance(&t, segment, plane))
            return 1.0f;
        float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
        float length = std::sqrt(dx * dx + dy * dy + dz * dz);
        return length > 1.0f ? std::clamp(t / length, 0.0f, 1.0f) : 1.0f;
    }

    void Update()
    {
        ++Frame;
        bool run = CanRun();
        if (!run)
        {
            if (Active)
            {
                // Hand back: the native follow camera starts from where the modern camera was
                SetEye(LastEye, 0);
                SetTarget(LastTarget, 0);
            }
            Active = false;
            CurrentDistance = 0;
            LookMouse = {};
            return;
        }

        // Real time since the previous update (the game's tick rate isn't fixed)
        static LARGE_INTEGER frequency = {}, previous = {};
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        float dt = previous.QuadPart ? std::clamp(float(double(now.QuadPart - previous.QuadPart) / double(frequency.QuadPart)), 1.0f / 240.0f, 1.0f / 20.0f) : 1.0f / 60.0f;
        previous = now;
        float playerYaw = At<float>(aPlayerStatus->data(), 0x84);
        int status = At<int32_t>(aPlayerStatus->data(), 0xC4);
        bool aiming = status == 3 || status == 4 || status == 5 || (*aMoveIntent)[0x50 / 4] != 0.0f;

        // After cutscenes, menus or loading: start behind Henry
        if (!HaveOrbit || Frame - LastFrame > 15)
        {
            Yaw = playerYaw;
            Pitch = RestPitch;
            HaveOrbit = true;
            CollisionDistance = 0;
        }
        LastFrame = Frame;

        const auto pad = GameplayPad;
        const auto sensitivity = FixSettingNumber("CAMERA.CameraSpeed", 7.0f);
        const bool invertY = FixSettings().Get("CAMERA.InvertCamera") == "1";
        float speed = 0.6f + 0.25f * sensitivity;             // rad/s at full deflection
        float sx = pad.rx * std::abs(pad.rx), sy = pad.ry * std::abs(pad.ry);
        auto [mouseX, mouseY] = std::exchange(LookMouse, std::array<int32_t, 2>{});
        float mouseScale = 0.0004f * sensitivity;            // rad per count
        Yaw = Wrap(Yaw + sx * speed * dt + float(mouseX) * mouseScale);
        float pitchInput = sy * speed * 0.75f * dt + float(mouseY) * mouseScale;
        Pitch = std::clamp(Pitch - (invertY ? -pitchInput : pitchInput), -0.9f, 1.0f);

        // The "camera behind" button recentres
        if (pad.recentre)
            RecentreTime = 0.25f;
        if (RecentreTime > 0)
        {
            float k = std::min(1.0f, dt / RecentreTime);
            Yaw = Wrap(Yaw + Wrap(playerYaw - Yaw) * k);
            Pitch += (RestPitch - Pitch) * k;
            RecentreTime -= dt;
        }

        static const float Distances[] = { 1.5f, 2.0f, 2.6f };
        const auto selectedDistance = std::clamp(FixSettingNumber("CAMERA.CameraDistance", 1), 0, 2);
        float targetDistance = (aiming ? 1.3f : Distances[selectedDistance]) * Metre;
        float targetShoulder = (aiming ? 0.55f : 0.45f) * Metre;
        // The setting is the vertical angle; the game's angle is the horizontal one of its 4:3 frame
        float vertical = (FixSettingNumber("CAMERA.FieldOfView", 60.0f) - (aiming ? 10.0f : 0.0f)) * Pi / 180.0f;
        float targetFov = 2.0f * std::atan(std::tan(vertical * 0.5f) / 0.78125f);
        if (CurrentDistance == 0)
        {
            CurrentDistance = targetDistance;
            CurrentShoulder = targetShoulder;
            CurrentFov = targetFov;
        }
        CurrentDistance = Approach(CurrentDistance, targetDistance, 8.0f, dt);
        CurrentShoulder = Approach(CurrentShoulder, targetShoulder, 8.0f, dt);
        CurrentFov = Approach(CurrentFov, targetFov, 8.0f, dt);

        float sinYaw = std::sin(Yaw), cosYaw = std::cos(Yaw), sinPitch = std::sin(Pitch), cosPitch = std::cos(Pitch);
        float forward[3] = { sinYaw * cosPitch, -sinPitch, cosYaw * cosPitch };
        float right[3] = { cosYaw, 0, -sinYaw };

        auto position = reinterpret_cast<float*>(aPlayerStatus->data());
        float centre[3] = { position[0], position[1] - 1.55f * Metre, position[2] };
        float shoulderAmount = CurrentShoulder * (0.6f + 0.4f * cosPitch);
        float shoulder[3] = { centre[0] + right[0] * shoulderAmount, centre[1], centre[2] + right[2] * shoulderAmount };
        float free = FreeFraction(centre, shoulder);
        if (free < 1.0f)
        {
            float keep = std::max(0.0f, free - 0.15f);
            for (int i = 0; i < 3; ++i)
                shoulder[i] = centre[i] + (shoulder[i] - centre[i]) * keep;
        }

        float desired[3];
        for (int i = 0; i < 3; ++i)
            desired[i] = shoulder[i] - forward[i] * CurrentDistance;
        constexpr float Radius = 0.12f * Metre;
        float fraction = 1.0f;
        const float offsets[][2] = { { 0, 0 }, { Radius, 0 }, { -Radius, 0 }, { 0, Radius }, { 0, -Radius } };
        for (auto& offset : offsets)
        {
            float a[3], b[3];
            for (int i = 0; i < 3; ++i)
            {
                float side = right[i] * offset[0] + (i == 1 ? offset[1] : 0.0f);
                a[i] = shoulder[i] + side * 0.25f;
                b[i] = desired[i] + side;
            }
            fraction = std::min(fraction, FreeFraction(a, b));
        }
        float allowed = std::max(0.15f * Metre, fraction * CurrentDistance - 0.1f * Metre);
        if (CollisionDistance == 0 || allowed < CollisionDistance)
            CollisionDistance = allowed;
        else
            CollisionDistance = Approach(CollisionDistance, allowed, 4.0f, dt);
        float distance = std::min(CollisionDistance, CurrentDistance);

        float eye[3];
        for (int i = 0; i < 3; ++i)
            eye[i] = shoulder[i] - forward[i] * distance;

        // right, up (world down), forward, eye
        float up[3] = { forward[1] * right[2] - forward[2] * right[1], forward[2] * right[0] - forward[0] * right[2], forward[0] * right[1] - forward[1] * right[0] };
        float matrix[16] =
        {
            right[0], right[1], right[2], 0,
            up[0], up[1], up[2], 0,
            forward[0], forward[1], forward[2], 0,
            eye[0], eye[1], eye[2], 1,
        };
        memcpy(aCameraMatrix->data(), matrix, sizeof(matrix));
        fCameraFov = CurrentFov;
        // The renderer took the camera before this task ran: give it this frame's view now, not a frame late
        if (ApplyCamera)
            ApplyCamera();
        for (int i = 0; i < 3; ++i)
        {
            LastEye[i] = eye[i];
            LastTarget[i] = eye[i] + forward[i] * Metre * 3.0f;
        }
        LastEye[3] = LastTarget[3] = 1.0f;

        // Movement relative to the camera from this frame on
        fMoveBasisLength = 1.0f;
        fMoveBasisYaw = Yaw;

        Active = true;
    }

#ifdef ASI_OVERLAY

    int (__cdecl* getPosition)(float*, int) = nullptr;
    void* (__cdecl* setPosition)(const float*, int) = nullptr;
    std::optional<asi_debug::Vector> playerPosition, pendingMove;
    int(__cdecl* ApartmentTask)() = nullptr;

    std::array<float, 16> gameView, flightView;
    float gameAngle = 0, flightAngle = 0;
    bool overridden = false;

    void RestoreView()
    {
        if (!std::exchange(overridden, false))
            return;
        if (*aCameraMatrix == flightView)
            *aCameraMatrix = gameView;
        if (fCameraFov.get() == flightAngle)
            fCameraFov = gameAngle;
    }

    void Fly()
    {
        playerPosition.reset();
        if (!GameplayView())
        {
            pendingMove.reset();
            if (Flight::Active() && nGameMode == 0)
                Flight::Set(false);
            return;
        }
        float position[4]{};
        getPosition(position, 0);
        if (auto target = std::exchange(pendingMove, std::nullopt))
        {
            position[0] = target->x;
            position[1] = target->y;
            position[2] = target->z;
            setPosition(position, 0);
        }
        playerPosition = asi_debug::Vector{ position[0], position[1], position[2] };

        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        const auto now = Clock::now();
        const float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        const auto m = *aCameraMatrix;
        const float angle = fCameraFov;
        float fov = angle * 180.0f / Pi;
        asi_debug::Vector eye{ m[12], m[13], m[14] }, forward{ m[8], m[9], m[10] }, up{ 0, -1, 0 };
        if (!Flight::Update(dt, eye, forward, up, &fov))
            return;

        const auto right = forward.Cross(up).Normalized();
        *aCameraMatrix =
        {
            right.x, right.y, right.z, 0,
            -up.x, -up.y, -up.z, 0,
            forward.x, forward.y, forward.z, 0,
            eye.x, eye.y, eye.z, 1
        };
        fCameraFov = fov * Pi / 180.0f;
        // Room 302 reads the task result again before drawing the main view.
        gameView = m;
        gameAngle = angle;
        flightView = *aCameraMatrix;
        flightAngle = fCameraFov;
        overridden = true;
        ApplyCamera();
    }

    int __cdecl DebugApartmentTask()
    {
        RestoreView();
        int result = ApartmentTask();
        Fly();
        return result;
    }
#endif

    int __cdecl ModernOutdoorTask()
    {
#ifdef ASI_OVERLAY
        RestoreView();
#endif
        int result = OutdoorTask();
        Update();
#ifdef ASI_OVERLAY
        Fly();
#endif
        return result;
    }

    // Ready weapon with no enemy locked on and no movement: Henry turns to where the camera looks
    float* __cdecl MoveIntent()
    {
        auto result = IntentHook.ccall<float*>();
#ifdef ASI_OVERLAY
        if (BlockControls())
            return result;
#endif
        if (Active && pCharacter)
        {
            bool ready = (*aMoveIntent)[0x50 / 4] != 0.0f;
            bool target = At<int32_t>(pCharacter, 0x23C) != 0;
            bool moving = GameplayPad.lx != 0.0f || GameplayPad.ly != 0.0f;
            if (ready && !target && !moving)
                (*aMoveIntent)[0x08 / 4] = Yaw;
        }
        return result;
    }

    template<class T>
    T Resolve(const char* signature, int offset, int index = 0)
    {
        return *hook::pattern(signature).get(index).get<T>(offset);
    }

    void* Find(const char* signature, int index = 0)
    {
        return hook::pattern(signature).get(index).get<void>(0);
    }
}

// Free gameplay: no cutscene, event, scripted camera or menu
export bool IsGameplayView()
{
    return GameplayView();
}

// The modern camera drives the view
export bool IsModernCameraActive()
{
    return Active;
}

class Camera
{
public:
    Camera()
    {
        WFP::onInitEvent() += []()
        {
#ifdef ASI_OVERLAY
            InitOverlay();
            getPosition = reinterpret_cast<decltype(getPosition)>(Find("55 8B EC 8B 45 0C 8B 4D 08 69 C0 20 04 00 00 05 ? ? ? ? 8B 10 89 11 8B 50 04 89 51 04"));
            setPosition = reinterpret_cast<decltype(setPosition)>(Find("55 8B EC 8B 45 0C 8B 4D 08 69 C0 20 04 00 00 8B 11 05 ? ? ? ? 89 50 40 8B 51 04 89 50 44"));
            asi_debug::Menu::SetTeleport({
                [](asi_debug::Vector& position)
                {
                    if (!playerPosition)
                        return false;
                    position = *playerPosition;
                    return true;
                },
                [](const asi_debug::Vector& target) { pendingMove = target; } });
#endif
            // The player status, move intent, camera matrix/field of view, ApplyCamera, game mode and scene flags are bound
            // in Init, before the widescreen code hooks the code they are read from
            pCharacter.SetAddress(Resolve<uint8_t**>("8B 45 08 83 F8 02 7C 02 33 C0 69 C0 20 04 00 00 05", 0x16));
            bControlLocked.SetAddress(Resolve<int32_t*>("B8 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 8B 15", 17));
            bThirdPerson.SetAddress(Resolve<int32_t*>("A1 ? ? ? ? 85 C0 75 ? 6A 00 E8 ? ? ? ? 83 C4 04 EB ? E8", 1));
            nSceneFlag2.SetAddress(Resolve<int32_t*>("A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 55 8B EC 66 8B 45 08 66", 1));
            bAutoWalk.SetAddress(Resolve<int32_t*>("89 0D ? ? ? ? C7 05 ? ? ? ? 01 00 00 00 C3", 8));
            bCameraOverride.SetAddress(Resolve<int32_t*>("C7 05 ? ? ? ? 01 00 00 00 D9 00", 2));
            bGameOver.SetAddress(Resolve<int32_t*>("E8 ? ? ? ? C7 05 ? ? ? ? 01 00 00 00 C3 C7 05 ? ? ? ? 01 00 00 00", 7));
            auto scripted = hook::pattern("A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 33 C0 A3 ? ? ? ? A3 ? ? ? ? A3 ? ? ? ? C3");
            bScriptedCamera.SetAddress(*scripted.get_first<int32_t*>(1));
            auto basis = Find("83 EC 08 8B 4C 24 0C D9 41 08 D9 01 D9 C0 D8 C9 D9 C2 D8 CB DE C1");
            fMoveBasisLength.SetAddress(*reinterpret_cast<float**>(reinterpret_cast<uint8_t*>(basis) + 0x48));
            fMoveBasisYaw.SetAddress(*reinterpret_cast<float**>(reinterpret_cast<uint8_t*>(basis) + 0x74));
            SegmentHit = reinterpret_cast<decltype(SegmentHit)>(Find("55 8B EC 83 E4 F0 83 EC 24 53 56 57 E8 ? ? ? ? A1 ? ? ? ? 85 C0 0F 84 F4 00 00 00", 0));
            HitDistance = reinterpret_cast<decltype(HitDistance)>(Find("55 8B EC 83 E4 F0 83 EC 1C 8B 45 0C D9 40 04 56 8B 75 10 D8 4E 04"));
            SetEye = reinterpret_cast<decltype(SetEye)>(Find("55 8B EC 8B 45 08 85 C0 74 23 8B 08 89 0D ? ? ? ? 8B 50 04 89 15 ? ? ? ? 8B 40 08 A3"));
            SetTarget = reinterpret_cast<decltype(SetTarget)>(Find("55 8B EC 8B 45 08 85 C0 74 24 8B 08 89 0D ? ? ? ? 8B 50 04 89 15 ? ? ? ? 8B 48 08 89 0D"));
            auto dispatch = hook::pattern("55 8B EC A1 ? ? ? ? 83 F8 01 74 0C 83 F8 0A 74 07 B8 01 00 00 00 EB 02 33 C0 5D FF 24 85");
            auto intent = Find("55 8B EC 83 E4 F0 83 EC 24 A1 ? ? ? ? 8B 0D ? ? ? ? 53 8B 1D ? ? ? ? 56 8B 35");

            // The outdoor camera task is called through a table: its entry is replaced
            auto table = *dispatch.get_first<void**>(0x1F);
#ifdef ASI_OVERLAY
            ApartmentTask = reinterpret_cast<decltype(ApartmentTask)>(table[0]);
            injector::WriteMemory(&table[0], &DebugApartmentTask, true);
#endif
            OutdoorTask = reinterpret_cast<decltype(OutdoorTask)>(table[1]);
            injector::WriteMemory(&table[1], &ModernOutdoorTask, true);

            IntentHook = safetyhook::create_inline(intent, &MoveIntent);
        };
    }
} Camera;
