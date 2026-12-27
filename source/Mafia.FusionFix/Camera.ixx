module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>
#include <cmath>
#include <mutex>
#include <numbers>

export module Camera;

import ComVars;
import Controller;
import DeveloperOverlay;
import FootCamera;

namespace Camera
{
    struct Vector { float x, y, z; };
    SafetyHookInline shUpdate, shPlace, shAim, shSeat, shOnFoot, shResetPlayer;
    uintptr_t owner, vehicle;
    uint32_t inputFrame, consumedFrame;
    DWORD inputTick, cameraTick;
    float dt, yaw, pitch, idleTimer, rearTurn;
    std::atomic<bool> CustomFov{ false };
    std::atomic<bool> FreeCamera{ false }, RawMouse{ false }, ToggleCrouch{ false };
    std::atomic<float> CameraReturnTimeout{ 3.0f }, CameraReturnSpeed{ 2.0f };
    bool engaged;
    constexpr float pi = std::numbers::pi_v<float>;

    void Reset()
    {
        owner = vehicle = 0;
        engaged = false;
        rearTurn = 0.0f;
        idleTimer = 0.0f;
        consumedFrame = inputFrame;
    }

    void CaptureInput()
    {
        inputTick = GetTickCount();
        ++inputFrame;
    }

    // The look of the last input read, once per read
    struct LookInput TakeLook()
    {
        if (consumedFrame == inputFrame) return {};
        consumedFrame = inputFrame;
        if (GetTickCount() - inputTick > 250) return {};
        return LookInput;
    }

    // The native cameras turn by value * sensitivity * turn (radians), once per frame. That suits mouse movement; the
    // stick is a speed, so its part comes in as the angle of this frame, independent of the mouse sensitivity.
    template<class Call> int TurnNative(const struct LookInput& look, float time, float turnX, float turnY, Call&& call)
    {
        const float sensitivityX = fMouseSensitivityX, sensitivityY = fMouseSensitivityY;
        fMouseSensitivityX = 1.0f;
        fMouseSensitivityY = 1.0f;
        const int result = call(look.mouseX * sensitivityX + look.stickX * time / turnX,
            look.mouseY * sensitivityY + look.stickY * time / turnY);
        fMouseSensitivityX = sensitivityX;
        fMouseSensitivityY = sensitivityY;
        return result;
    }

    int __fastcall AimCamera(uintptr_t _this, void*, float x, float y,
        const Vector* forward, const Vector* up, const Vector* right)
    {
        // Keep Mafia's independent aim angles, sensitivity, inversion, pitch
        // limits and camera matrix update. Orbit fixes the camera's position;
        // aiming rotates the view freely from there instead of at the car.
        const struct LookInput look = owner == _this ? TakeLook() : LookInput;
        if (owner == _this)
        {
            x = look.mouseX;
            y = look.mouseY;
        }
        if (look.stickX == 0.0f && look.stickY == 0.0f)
            return shAim.unsafe_thiscall<int>(_this, x, y, forward, up, right);
        return TurnNative(look, dt, 3.0f, 2.0f, [&](float turnX, float turnY)
        {
            return shAim.unsafe_thiscall<int>(_this, turnX, turnY, forward, up, right);
        });
    }

    // Free aim from a seat outside the car cameras. The game turns this one in whole steps of 1/800, so the part of a
    // step the stick hasn't reached yet is kept for the next frame.
    int __fastcall SeatCamera(uintptr_t _this, void*, float x, float y)
    {
        static float restX, restY;
        if (LookInput.stickX == 0.0f && LookInput.stickY == 0.0f)
        {
            restX = restY = 0.0f;
            return shSeat.unsafe_thiscall<int>(_this, x, y);
        }
        constexpr float steps = 800.0f, turn = steps * 2.0f * pi / 1000.0f;
        const auto whole = [](float value, float& rest)
        {
            rest += value * steps;
            const float count = std::trunc(rest);
            rest -= count;
            return count == 0.0f ? 0.0f : (count + std::copysign(0.5f, count)) / steps;
        };
        return TurnNative(LookInput, dt, turn, turn, [&](float turnX, float turnY)
        {
            return shSeat.unsafe_thiscall<int>(_this, whole(turnX, restX), whole(turnY, restY));
        });
    }

    int LookOnFoot(uintptr_t _this, uint32_t elapsed, float* actions, float* events)
    {
        if (FootSteers())
            return TurnNative({}, 0.0f, 1.0f, 1.0f, [&](float, float)
            {
                const float x = std::exchange(actions[18], FootTurn() / 5.0f), y = std::exchange(actions[19], 0.0f);
                const int result = shOnFoot.unsafe_thiscall<int>(_this, elapsed, actions, events);
                actions[18] = x;
                actions[19] = y;
                return result;
            });
        if (LookInput.stickX == 0.0f && LookInput.stickY == 0.0f)
            return shOnFoot.unsafe_thiscall<int>(_this, elapsed, actions, events);
        // The height is a share of half a turn
        return TurnNative(LookInput, std::min(elapsed, 83u) * 0.001f, 5.0f, pi, [&](float turnX, float turnY)
        {
            const float x = std::exchange(actions[18], turnX), y = std::exchange(actions[19], turnY);
            const int result = shOnFoot.unsafe_thiscall<int>(_this, elapsed, actions, events);
            actions[18] = x;
            actions[19] = y;
            return result;
        });
    }

    // The game runs or walks by default, whichever the player chose, and the walk action does the other one
    int MoveOnFoot(uintptr_t _this, uint32_t elapsed, float* actions, float* events)
    {
        if (!StickWalk)
            return LookOnFoot(_this, elapsed, actions, events);
        constexpr size_t action = 8, alternate = 9;
        const bool runs = Field<uint8_t>(_this, 0xAD9) != 0;
        const float first = std::exchange(actions[action], runs ? 1.0f : 0.0f), second = std::exchange(actions[alternate], 0.0f);
        const int result = LookOnFoot(_this, elapsed, actions, events);
        actions[action] = first;
        actions[alternate] = second;
        return result;
    }

    // Toggled crouching: the crouch the player asked for, and a press the game hasn't acted on yet
    bool crouchWanted, crouchPressed;

    void StandUp()
    {
        crouchWanted = crouchPressed = false;
    }

    // The game crouches while one of the two crouch actions is held. It decides itself when the stance can change: not
    // in the air or in a scripted move, and no standing up under a low ceiling.
    int __fastcall ControlOnFoot(uintptr_t _this, void*, uint32_t elapsed, float* actions, float* events)
    {
        const FootSteering steering(_this, elapsed, actions, events);
        if (!ToggleCrouch.load(std::memory_order_relaxed))
        {
            StandUp();
            return MoveOnFoot(_this, elapsed, actions, events);
        }
        constexpr size_t action = 14, alternate = 15;
        auto& crouched = Field<uint8_t>(_this, 0x1E4);
        // The game ended the crouch. Every menu does that too, but a held key would crouch again after it.
        const bool menuShown = std::exchange(MafiaPad::menuShown, false);
        if (!crouched && !menuShown) crouchWanted = false;
        if (events[action] != 0.0f || events[alternate] != 0.0f)
            crouchPressed = true;
        else if (actions[action] <= 0.25f && actions[alternate] <= 0.25f)
            crouchPressed = false;
        const bool crouch = crouchWanted != crouchPressed;
        const float first = std::exchange(actions[action], crouch ? 1.0f : 0.0f), second = std::exchange(actions[alternate], 0.0f);
        const int result = MoveOnFoot(_this, elapsed, actions, events);
        actions[action] = first;
        actions[alternate] = second;
        // A press that came too early, in a jump for example, counts for as long as the key stays down
        if (!crouch || crouched)
        {
            crouchWanted = crouch;
            crouchPressed = false;
        }
        return result;
    }

    // A level or a saved game starts
    int __fastcall ResetPlayer(uintptr_t _this)
    {
        StandUp();
        ResetFootCamera();
        return shResetPlayer.unsafe_thiscall<int>(_this);
    }

    // Whether the player drives with the manual transmission
    bool ShiftsGears(uintptr_t player)
    {
        constexpr size_t vehicle = 152, seat = 172, manual = 0xADB;
        return player && Field<uintptr_t>(player, vehicle) && !Field<int>(player, seat) && Field<uint8_t>(player, manual);
    }

    int __fastcall UpdateCamera(uintptr_t _this, void*, uint32_t elapsed)
    {
        dt = std::min(elapsed, 83u) * 0.001f;
        float request = 0.0f;
        auto& look = Field<float>(_this, 44);
        const bool freeCamera = FreeCamera.load(std::memory_order_relaxed);
        if (!freeCamera && !CustomFov.load(std::memory_order_relaxed))
        {
            if (owner) Reset();
        }
        else
        {
            DWORD now = GetTickCount();
            auto mode = Field<int>(_this, 16);
            auto car = Field<uintptr_t>(_this, 12);
            // Both look keys request a half turn, either key alone a quarter turn.
            auto& turn = Field<float>(_this, 48);
            const bool back = std::abs(look) == 1.0f && !Field<uint8_t>(_this, 148);
            if (mode < 7 || mode > 9 || !car || Field<uint8_t>(_this, 32) ||
                (nControlFlags & 1) || (!back && !rearTurn && (look != 0.0f || std::abs(turn) > 0.001f)) ||
                (!freeCamera && !back && !rearTurn) ||
                (cameraTick && now - cameraTick > 250))
                Reset();
            else
            {
                if (owner != _this || vehicle != car)
                {
                    Reset();
                    owner = _this;
                    vehicle = car;
                }
                // Keep the chase distance and rotate the orbit at the game's rate of eight half turns per second.
                if (back || rearTurn)
                {
                    // The two keys can be pressed or released a frame apart.
                    request = std::exchange(look, 0.0f);
                    if (!rearTurn) rearTurn = std::exchange(turn, 0.0f);
                    const float amount = std::clamp(std::abs(rearTurn) + (back ? dt : -dt) * 8.0f, 0.0f, 1.0f);
                    rearTurn = std::copysign(amount, rearTurn ? rearTurn : request);
                }
            }
            cameraTick = now;
        }
        ReleaseCrosshair();
        const int result = shUpdate.unsafe_thiscall<int>(_this, elapsed);
        if (request) look = request;
        const int mode = Field<int>(_this, 16);
        GameplayCamera = Field<uintptr_t>(_this, 4);
        // The car is set in every car view, the road, hood and wheel views included
        GameplayDriving = Field<uintptr_t>(_this, 12) && !Field<uint8_t>(_this, 32);
        GameplayShifting = GameplayDriving && ShiftsGears(Field<uintptr_t>(_this, 8));
        if (GameplayDriving) StandUp();
        GameplayFovEnabled = GameplayCamera && !(nControlFlags & 1) &&
            (mode == 1 || (mode >= 7 && mode <= 9)) && !Field<uint8_t>(_this, 32) &&
            !Field<uint8_t>(_this, 148) && std::abs(Field<float>(_this, 48)) <= 0.001f;
        MafiaOverlay::Debug::Camera(_this);
        return result;
    }

    bool GetOrbit(uintptr_t camera, const Vector& forward, Vector& orbit)
    {
        if (owner != camera || !vehicle || (dt <= 0.0f && !rearTurn)) return false;
        float horizontal = std::hypot(forward.x, forward.z);
        float radius = std::hypot(horizontal, forward.y);
        if (!std::isfinite(radius) || radius < 0.001f) return false;
        float nativeYaw = std::atan2(forward.x, forward.z);
        float nativePitch = std::atan2(-forward.y, horizontal);
        if (rearTurn)
        {
            if (!Field<uint8_t>(camera, 148)) TakeLook();
            const float angle = engaged ? yaw + std::remainder(nativeYaw - yaw + pi, 2.0f * pi) * std::abs(rearTurn)
                                        : nativeYaw + pi * rearTurn;
            const float tilt = engaged ? std::lerp(pitch, nativePitch, std::abs(rearTurn)) : nativePitch;
            const float distance = radius * std::cos(tilt);
            orbit = { distance * std::sin(angle), -radius * std::sin(tilt), distance * std::cos(angle) };
            return true;
        }
        float deltaX = 0.0f, deltaY = 0.0f;
        bool aiming = Field<uint8_t>(camera, 148) != 0;
        if (!aiming)
        {
            const auto look = TakeLook();
            deltaX = look.mouseX * fMouseSensitivityX * 3.0f + look.stickX * dt;
            deltaY = look.mouseY * fMouseSensitivityY * 2.0f + look.stickY * dt;
            if (bInvertMouse) deltaY = -deltaY;
        }
        bool hasInput = std::abs(deltaX) + std::abs(deltaY) > 0.00001f;
        if (!engaged)
        {
            yaw = nativeYaw;
            pitch = nativePitch;
        }
        if (hasInput)
        {
            engaged = true;
            idleTimer = 0.0f;
            yaw = std::remainder(yaw + deltaX, 2.0f * pi);
            pitch = std::clamp(pitch + deltaY, -0.15f, 1.3f);
        }
        else if (!aiming)
        {
            idleTimer += dt;
            // Keep the view while stationary or aiming/firing. Once driving
            // again, return along the shortest arc, independently of FPS.
            const float timeout = CameraReturnTimeout.load(std::memory_order_relaxed);
            const float speed = CameraReturnSpeed.load(std::memory_order_relaxed);
            if (engaged && idleTimer > timeout &&
                !Field<uint8_t>(camera, 148) && std::abs(Field<float>(vehicle, 1548)) > 0.5f)
            {
                float blend = 1.0f - std::exp(-speed * dt);
                yaw += std::remainder(nativeYaw - yaw, 2.0f * pi) * blend;
                pitch += (nativePitch - pitch) * blend;
                if (std::abs(std::remainder(nativeYaw - yaw, 2.0f * pi)) < 0.0001f &&
                    std::abs(nativePitch - pitch) < 0.0001f)
                    engaged = false;
            }
        }
        if (!engaged) return false;
        float distance = radius * std::cos(pitch);
        orbit = { distance * std::sin(yaw), -radius * std::sin(pitch), distance * std::cos(yaw) };
        return true;
    }

    int __fastcall PlaceCamera(uintptr_t _this, void*, const Vector* target, const Vector* forward)
    {
        Vector orbit;
        bool orbitView = GetOrbit(_this, *forward, orbit);
        if (owner != _this)
            return shPlace.unsafe_thiscall<int>(_this, target, forward);

        // Preserve both the native sphere sweep and its free-aim branch. While
        // aiming, keep the orbit position and route look input to AimCamera.
        // Native weapon targeting raycasts along this independent view direction.
        return shPlace.unsafe_thiscall<int>(_this, target, orbitView ? &orbit : forward);
    }
}

export bool RawMouseEnabled()
{
    return Camera::RawMouse.load(std::memory_order_relaxed);
}

export void CaptureCameraInput()
{
    if (Camera::FreeCamera.load(std::memory_order_relaxed))
        Camera::CaptureInput();
}

export void InitCamera()
{
    using namespace Camera;
    auto update = find_pattern(
        "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 81 EC ? ? ? ? 53 55 56 8B F1 33 ED 57 8B 46 04 8B 7E 1C 3B C5", // 1.0 SEH prologue
        "81 EC ? ? ? ? 53 55 56 8B F1 33 ED 57 8B 46 04 8B 7E 1C 3B C5"); // 1.1 and 1.2
    auto aim = find_pattern("A0 ? ? ? ? 83 EC 24 A8 01 56 57 8B F9 0F 85");
    nControlFlags.SetAddress(*aim.get_first<uint8_t*>(1));
    const auto updateSettings = []()
    {
        static std::mutex mutex;
        const std::lock_guard lock(mutex);
        auto& settings = FixSettings();
        const auto number = [&](const char* id, float fallback)
        {
            float value;
            return asi_settings::detail::ParseFloat(settings.Get(id), value) && std::isfinite(value)
                ? std::max(value, 0.0f) : fallback;
        };
        RawMouse.store(settings.Get("MAIN.RawInputMouse") == "1", std::memory_order_relaxed);
        CameraReturnTimeout.store(number("CAMERA.CameraReturnTimeout", 3.0f), std::memory_order_relaxed);
        CameraReturnSpeed.store(number("CAMERA.CameraReturnSpeed", 2.0f), std::memory_order_relaxed);
        FreeCamera.store(settings.Get("CAMERA.FreeCamera") == "1", std::memory_order_relaxed);
        CustomFov.store(number("MAIN.FOVFactor", 1.0f) != 1.0f, std::memory_order_relaxed);
        ToggleCrouch.store(settings.Get("MAIN.ToggleCrouch") == "1", std::memory_order_relaxed);
    };
    for (const auto id : { "CAMERA.FreeCamera", "CAMERA.CameraReturnTimeout", "CAMERA.CameraReturnSpeed", "MAIN.FOVFactor", "MAIN.RawInputMouse", "MAIN.ToggleCrouch" })
        FixSettings().OnChange(id, updateSettings);
    updateSettings();
    shUpdate = safetyhook::create_inline(update.get_first(), UpdateCamera);

    auto place = find_pattern("83 EC 3C 8B 44 24 44 56 8B F1 8B 08 89 4C 24 04 8B 50 04 89 54 24 08");
    auto aimStart = reinterpret_cast<uintptr_t>(aim.get_first());
    auto horizontal = hook::range_pattern(aimStart, aimStart + 0x100,
        "D9 05 ? ? ? ? D8 4C 24 ? DF E0 D8 0D ? ? ? ? F6 C4 05 D8 2D");
    auto vertical = hook::range_pattern(aimStart, aimStart + 0x100,
        "D9 05 ? ? ? ? D8 4C 24 ? A0 ? ? ? ? 84 C0 DF E0 DC C0");
    nControlFlags.SetAddress(*aim.get_first<uint8_t*>(1));
    fMouseSensitivityX.SetAddress(*horizontal.get_first<float*>(2));
    fMouseSensitivityY.SetAddress(*vertical.get_first<float*>(2));
    bInvertMouse.SetAddress(*vertical.get_first<uint8_t*>(11));
    shPlace = safetyhook::create_inline(place.get_first(), PlaceCamera);
    shAim = safetyhook::create_inline(aim.get_first(), AimCamera);
    auto seat = hook::pattern("83 EC 20 D9 05 ? ? ? ? D8 4C 24 24 53 55 8B E9 D8 0D");
    shSeat = safetyhook::create_inline(seat.get_first(), SeatCamera);
    auto onFoot = hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 81 EC ? ? ? ? 55 8B AC 24 ? ? ? ? 56 8B F1 57 8B BE AC 0A 00 00 8B 8E B0 0A 00 00 03 FD");
    shOnFoot = safetyhook::create_inline(onFoot.get_first(), ControlOnFoot);
    auto resetPlayer = hook::pattern("53 56 8B F1 33 DB 83 C8 FF 68 FF FF 00 00 66 C7 86 9C 0A 00 00 FF FF");
    shResetPlayer = safetyhook::create_inline(resetPlayer.get_first(), ResetPlayer);
    InitFootCamera();
}
