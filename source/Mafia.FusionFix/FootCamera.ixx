module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <array>
#include <atomic>
#include <cmath>
#include <numbers>

export module FootCamera;

import ComVars;
import Controller;

// Free camera on foot: the view turns around the player, who walks where he is steered relative to it. While he aims,
// shoots or fights he faces where the view does, with the game's own strafing, and with a weapon in hand the camera
// moves over his shoulder. The game's own controls, animations and speeds do the moving: only the actions it reads and
// the place it puts the camera at change.
namespace FootCamera
{
    struct Vector { float x, y, z; };

    constexpr float pi = std::numbers::pi_v<float>;
    constexpr size_t ActionCount = 60;
    enum Action : size_t
    {
        Forwards = 0, Backwards = 2, Left = 4, Right = 6, Fire = 12, Aim = 29, Objectives = 30, ChangeCamera = 58
    };
    // The game's camera
    constexpr size_t CameraFrame = 4, CameraPlayer = 8, CameraCar = 12, CameraMode = 16, CameraLayout = 28, CameraPitch = 40,
        CameraCut = 100, CameraSeatAim = 148;
    // Its frame in the scene
    constexpr size_t FramePosition = 128, FrameFlags = 172;
    constexpr int BehindPlayer = 1;
    // The player
    constexpr size_t PlayerPosition = 36, PlayerDirection = 48, PlayerVehicle = 152, PlayerPassengerOf = 156, PlayerWeaponRaised = 485,
        PlayerWeaponKind = 488, PlayerPitch = 568, PlayerState = 1036,
        PlayerRecoil = 2768, PlayerRaisedTime = 2772;
    constexpr int Standing = 1, Walking = 2, Turning = 9;
    // Weapon kinds: firearms below, melee weapons above
    constexpr int Thrown = 4;

    SafetyHookInline shPlace, shLookAt, shAimAt;
    SafetyHookMid crosshairHook;
    int(__thiscall* Sweep)(uintptr_t world, const Vector* start, const Vector* path, float radius, Vector* end, Vector* normal, int, int);
    char(__thiscall* RaiseWeapon)(uintptr_t player, char raise);
    uintptr_t world;
    // Of the game's camera: its place relative to the target
    Vector* lastPlace;

    std::atomic<bool> Enabled{ false };
    // The camera of the last tick, while it is the one behind the player
    uintptr_t camera, player;
    bool steering;
    float yaw, turn, actorYaw, headYaw;
    // How far the view is the free one and how far it is over the shoulder, 0 to 1
    float weight, shoulder;
    float distance;
    // How far the recoil lifts the view, as a share of half a turn
    float kick;
    // How fast the view turns after a player steered to the side, in radians per second
    float follow;
    bool locked, facing, shotWaiting, returning, crosshairHidden;
    // Of the control flags
    constexpr uint8_t NoControl = 1;

    float Wrap(float angle)
    {
        return std::remainder(angle, 2.0f * pi);
    }

    float Approach(float speed, float time)
    {
        return 1.0f - std::exp(-speed * time);
    }

    float Move(float value, float target, float step)
    {
        return value < target ? std::min(value + step, target) : std::max(value - step, target);
    }

    float Smooth(float value)
    {
        return value * value * (3.0f - 2.0f * value);
    }

    float Direction(uintptr_t actor)
    {
        const auto& direction = Field<Vector>(actor, PlayerDirection);
        return std::atan2(direction.x, direction.z);
    }

    // The pitch is a share of half a turn, from straight up to straight down
    Vector ViewDirection(float angle, float pitch)
    {
        const float level = std::sin(pitch * pi);
        return { level * std::sin(angle), std::cos(pitch * pi), level * std::cos(angle) };
    }

    bool IsFree(uintptr_t actor)
    {
        return Enabled.load(std::memory_order_relaxed) && camera && player == actor &&
            Field<int>(camera, CameraMode) == BehindPlayer && !Field<uintptr_t>(camera, CameraCar) &&
            !Field<uint8_t>(camera, CameraSeatAim) && !Field<uintptr_t>(actor, PlayerVehicle) &&
            !Field<uintptr_t>(actor, PlayerPassengerOf);
    }

    bool HasControl()
    {
        return !(nControlFlags & NoControl);
    }

    void Turn(uintptr_t actor, float time)
    {
        const float current = Direction(actor);
        // A script turned the player, or the view was the game's until now: start behind him
        if (weight == 0.0f || std::abs(Wrap(current - actorYaw)) > 0.35f)
        {
            yaw = current;
            returning = false;
        }
        actorYaw = current;
        const float x = LookInput.mouseX * fMouseSensitivityX * 5.0f + LookInput.stickX * time;
        const float y = LookInput.mouseY * fMouseSensitivityY + LookInput.stickY * time / pi;
        yaw = Wrap(yaw + x);
        auto& pitch = Field<float>(actor, PlayerPitch);
        pitch = std::clamp(pitch + (bInvertMouse ? -y : y), 0.1f, 0.85f);
        if (std::abs(x) > 0.001f)
            returning = false;
        if (returning)
        {
            const float rest = Wrap(current - yaw);
            yaw = Wrap(yaw + rest * Approach(10.0f, time));
            returning = std::abs(rest) > 0.01f;
        }
    }

    // Replaces what the game reads for one tick of the player's control
    void Steer(uintptr_t actor, uint32_t elapsed, float* actions, float* events)
    {
        const float time = std::min(elapsed, 83u) * 0.001f;
        if (events[ChangeCamera] != 0.0f)
            returning = true;
        Turn(actor, time);

        const auto held = [&](size_t action) { return std::max(actions[action], actions[action + 1]); };
        const int weapon = Field<int>(actor, PlayerWeaponKind);
        const bool firearm = weapon >= 1 && weapon < Thrown, ranged = firearm || weapon == Thrown;
        const bool fire = held(Fire) > 0.25f, aim = actions[Aim] > 0.25f;
        auto& raisedTime = Field<int>(actor, PlayerRaisedTime);
        if (firearm && aim)
        {
            if (!Field<uint8_t>(actor, PlayerWeaponRaised))
                RaiseWeapon(actor, 1);
            raisedTime = std::max(raisedTime, 200);
        }
        else if (!fire && !shotWaiting)
            raisedTime = std::min(raisedTime, 1000);

        locked = aim || fire || shotWaiting || (Field<uint8_t>(actor, PlayerWeaponRaised) && raisedTime > 0);
        shoulder = Move(shoulder, locked && ranged ? 1.0f : 0.0f, time * 5.0f);

        const float ahead = held(Forwards) - held(Backwards), side = held(Right) - held(Left);
        const float tilt = std::hypot(ahead, side);
        const bool moving = tilt > 0.25f;
        // With a controller the view turns after a player who walks to the side, so he goes around a corner with one
        // stick. Looking around, aiming and turning the view behind him come first
        constexpr float followSpeed = 1.3f;
        const bool following = moving && MafiaPad::padLastUsed && !locked && !returning && LookInput.stickX == 0.0f && LookInput.mouseX == 0.0f;
        const float wanted = following ? followSpeed * std::min(tilt, 1.0f) * side / tilt : 0.0f;
        follow = following ? std::lerp(follow, wanted, Approach(6.0f, time)) : 0.0f;
        yaw = Wrap(yaw + follow * time);
        float heading = actorYaw;
        if (locked)
            heading = yaw;
        else if (moving)
            heading = yaw + std::atan2(side, ahead);
        const float rest = Wrap(heading - actorYaw);
        facing = locked && (facing || std::abs(rest) < 0.03f);
        const float limit = (locked ? 16.0f : 9.0f) * time;
        turn = facing || std::abs(rest) < 0.005f ? rest : std::clamp(rest * Approach(locked ? 25.0f : 12.0f, time), -limit, limit);

        if (!locked)
        {
            for (size_t action = Forwards; action < Right + 2; ++action)
                actions[action] = events[action] = 0.0f;
            if (moving)
                actions[Forwards] = 1.0f;
        }

        // A shot or a blow waits until he faces the crosshair, unless he is hit, falls or jumps meanwhile. A throw is
        // wound up on the way there
        const bool ready = facing || std::abs(rest - turn) < 0.12f;
        const int state = Field<int>(actor, PlayerState);
        const bool free = state == Standing || state == Walking || state == Turning;
        if (ready)
        {
            if (shotWaiting)
                actions[Fire] = 1.0f;
            shotWaiting = false;
        }
        else
        {
            shotWaiting = free && (shotWaiting || fire);
            if (shotWaiting && weapon == Thrown)
                actions[Fire] = 1.0f;
            else
                actions[Fire] = actions[Fire + 1] = events[Fire] = events[Fire + 1] = 0.0f;
            events[Aim] = events[Aim + 1] = 0.0f;
        }
    }

    // Where the player's head and weapon point: to the crosshair, as far as his body allows
    void LimitTarget(uintptr_t actor, float limit, Vector& target)
    {
        if (actor != player || !steering || facing)
            return;
        const auto& position = Field<Vector>(actor, PlayerPosition);
        const auto direction = ViewDirection(actorYaw + turn + std::clamp(headYaw, -limit, limit), Field<float>(actor, PlayerPitch));
        target = { position.x + direction.x * 10.0f, position.y + 1.6f + direction.y * 10.0f, position.z + direction.z * 10.0f };
    }

    char __fastcall LookAt(uintptr_t actor, void*, Vector target)
    {
        LimitTarget(actor, 1.2f, target);
        return shLookAt.unsafe_thiscall<char>(actor, target);
    }

    char __fastcall AimAt(uintptr_t actor, void*, Vector target)
    {
        LimitTarget(actor, 0.8f, target);
        return shAimAt.unsafe_thiscall<char>(actor, target);
    }

    // The camera's sphere on its way from one point to another, against the walls the game's own camera stops at.
    // One that touches a wall from the start would stay there: it is lifted off the wall first. The gap is what it keeps from a wall in the end
    Vector Slide(const Vector& from, const Vector& path, float gap)
    {
        constexpr float radius = 0.29f;
        Vector end, normal;
        const auto stops = [&](const Vector& start)
        {
            return Sweep(world, &start, &path, radius, &end, &normal, 0x102, 0x100000) != 0;
        };
        const auto along = [](const Vector& start, const Vector& by) -> Vector
        {
            return { start.x + by.x, start.y + by.y, start.z + by.z };
        };
        // Off the wall, but not into the next one. The smaller sphere is clear of the wall it leaves
        const auto lift = [&](const Vector& start) -> Vector
        {
            const Vector off{ normal.x * gap, normal.y * gap, normal.z * gap };
            Vector stop, other;
            return Sweep(world, &start, &off, radius - 0.02f, &stop, &other, 0x102, 0x100000) ? stop : along(start, off);
        };
        if (!stops(from))
            return along(from, path);
        if (std::hypot(end.x - from.x, end.y - from.y, end.z - from.z) < 0.01f)
        {
            const auto lifted = lift(from);
            if (!stops(lifted))
                return along(lifted, path);
        }
        return lift(end);
    }

    // Moves the camera the game has just placed. The game keeps its place relative to the target
    void Correct(uintptr_t _this, const Vector& target, const Vector& place)
    {
        const Vector relative{ place.x - target.x, place.y - target.y, place.z - target.z };
        const auto frame = Field<uintptr_t>(_this, CameraFrame);
        auto& position = Field<Vector>(frame, FramePosition);
        position.x += relative.x - lastPlace->x;
        position.y += relative.y - lastPlace->y;
        position.z += relative.z - lastPlace->z;
        *lastPlace = relative;
        auto& flags = Field<uint32_t>(frame, FrameFlags);
        flags = (flags & 0xBFFFFEDF) | 0x40000000;
        const auto update = *reinterpret_cast<void(__stdcall**)(uintptr_t)>(*reinterpret_cast<uintptr_t*>(frame) + 24);
        update(frame);
    }

    int __fastcall Place(uintptr_t _this, void*, const Vector* target, const Vector* eye, const Vector* view, float time)
    {
        const bool enabled = Enabled.load(std::memory_order_relaxed);
        steering = false;
        camera = 0;
        if (Field<int>(_this, CameraMode) != BehindPlayer || (!enabled && weight == 0.0f))
        {
            weight = 0.0f;
            return shPlace.unsafe_thiscall<int>(_this, target, eye, view, time);
        }
        camera = _this;
        player = Field<uintptr_t>(_this, CameraPlayer);
        const bool active = IsFree(player);
        // The view also stays while the game is paused or a script has control, and turns with him if the script turns him
        if (active && weight > 0.0f && !HasControl())
        {
            const float current = Direction(player), change = Wrap(current - actorYaw);
            yaw = std::abs(change) > 0.35f ? current : Wrap(yaw + change);
            actorYaw = current;
        }
        auto& cut = Field<uint8_t>(_this, CameraCut);
        const float nativeYaw = std::atan2(view->x, view->z);
        const auto layout = Field<const float*>(_this, CameraLayout);
        // The game smooths its view, so the recoil lifts it and lets it sink softly. A cut leaves that out: here only
        // the recoil is smoothed, by the same amount, and looking around stays direct
        const float recoil = Field<float>(player, PlayerRecoil) * 0.1f;
        if (cut || weight == 0.0f)
            kick = recoil;
        else
            kick += (recoil - kick) * std::min(time * 40.0f, 1.0f) * layout[9];
        if (cut)
        {
            weight = active ? 1.0f : 0.0f;
            yaw = nativeYaw;
            distance = 100.0f;
        }
        else if (weight == 0.0f)
            distance = 2.0f;
        weight = Move(weight, active ? 1.0f : 0.0f, time * 2.0f);
        if (weight == 0.0f)
            return shPlace.unsafe_thiscall<int>(_this, target, eye, view, time);

        const float share = Smooth(weight), side = Smooth(shoulder);
        const float angle = nativeYaw + Wrap(yaw - nativeYaw) * share;
        const auto direction = ViewDirection(angle, Field<float>(_this, CameraPitch) + recoil - kick);
        const float nativeDistance = 5.0f - 10.0f * layout[4], nativeHeight = 5.0f * layout[2];
        const float length = std::lerp(nativeDistance, std::lerp(3.6f, 1.6f, side), share);
        const float height = std::lerp(nativeHeight, std::lerp(0.1f, 0.2f, side), share), aside = 0.45f * side * share;
        const auto anchor = Slide(*target, { aside * std::cos(angle), height, -aside * std::sin(angle) }, 0.1f);
        const auto end = Slide(anchor, { -direction.x * length, -direction.y * length, -direction.z * length }, 0.03f);
        const float room = std::max((anchor.x - end.x) * direction.x + (anchor.y - end.y) * direction.y +
            (anchor.z - end.z) * direction.z, 0.0f);
        // Towards the player quickly, away from him slowly
        if (distance > room)
            distance = std::min(std::lerp(distance, room, Approach(20.0f, time)), room + 0.15f);
        else
            distance = std::min(std::lerp(distance, length, Approach(6.0f, time)), room);

        Vector place{ anchor.x - direction.x * distance, anchor.y - direction.y * distance, anchor.z - direction.z * distance };
        // A hit can push his head into a wall, but never his body: the camera stays on its side
        const auto& body = Field<Vector>(player, PlayerPosition);
        const Vector inside{ body.x, target->y, body.z };
        const Vector reach{ place.x - inside.x, place.y - inside.y, place.z - inside.z };
        if (Vector stop, wall; Sweep(world, &inside, &reach, 0.25f, &stop, &wall, 0x102, 0x100000))
            place = stop;
        // The crosshair is for aiming; in the free view it would be on his back
        crosshairHidden = active && !locked;
        cut = 1;
        const int result = shPlace.unsafe_thiscall<int>(_this, target, &place, &direction, time);
        Correct(_this, *target, place);
        return result;
    }
}

// The player's control for one tick with the actions of the free camera, and the actions as they were afterwards
export class FootSteering
{
public:
    FootSteering(uintptr_t player, uint32_t elapsed, float* actions, float* events)
        : player{ player }, actions{ actions }, events{ events }
    {
        using namespace FootCamera;
        active = IsFree(player) && HasControl();
        if (!active)
        {
            shoulder = 0.0f;
            follow = 0.0f;
            steering = shotWaiting = locked = facing = false;
            return;
        }
        std::copy_n(actions, ActionCount, savedActions.begin());
        std::copy_n(events, ActionCount, savedEvents.begin());
        Steer(player, elapsed, actions, events);
        const float relative = Wrap(yaw - actorYaw - turn);
        headYaw += ((std::abs(relative) > 2.0f ? 0.0f : relative) - headYaw) * Approach(8.0f, std::min(elapsed, 83u) * 0.001f);
        steering = true;
    }

    ~FootSteering()
    {
        if (!active) return;
        std::copy(savedActions.begin(), savedActions.end(), actions);
        std::copy(savedEvents.begin(), savedEvents.end(), events);
        FootCamera::actorYaw = FootCamera::Direction(player);
    }

    FootSteering(const FootSteering&) = delete;
    FootSteering& operator=(const FootSteering&) = delete;

private:
    uintptr_t player;
    float* actions;
    float* events;
    bool active = false;
    std::array<float, FootCamera::ActionCount> savedActions{}, savedEvents{};
};

// The free camera turns the player itself this tick
export bool FootSteers()
{
    return FootCamera::steering;
}

export float FootTurn()
{
    return FootCamera::turn;
}

// Before the game places its camera: the crosshair is the game's again unless the free view hides it once more
export void ReleaseCrosshair()
{
    FootCamera::crosshairHidden = false;
}

// A level or a saved game starts
export void ResetFootCamera()
{
    using namespace FootCamera;
    camera = player = 0;
    steering = locked = facing = shotWaiting = returning = crosshairHidden = false;
    weight = shoulder = follow = 0.0f;
}

export void InitFootCamera()
{
    using namespace FootCamera;
    const auto update = []() { Enabled.store(FixSettings().Get("CAMERA.FreeCameraOnFoot") == "1", std::memory_order_relaxed); };
    FixSettings().OnChange("CAMERA.FreeCameraOnFoot", update);
    update();
    auto sweep = hook::pattern("68 00 00 10 00 68 02 01 00 00 8D ? 24 ? 6A 00 50 8D ? 24 ? 68 E1 7A 94 3E 8D ? 24 ? 51 52 B9 ? ? ? ? E8");
    world = *sweep.get_first<uintptr_t>(33);
    Sweep = reinterpret_cast<decltype(Sweep)>(injector::GetBranchDestination(sweep.get_first(37)).as_int());
    auto raise = hook::pattern("56 8B F1 8B 86 F8 06 00 00 85 C0 75 52 8B 86 00 07 00 00");
    RaiseWeapon = reinterpret_cast<decltype(RaiseWeapon)>(raise.get_first());
    auto last = hook::pattern("8B 4C 24 ? 8B 54 24 ? 8B 44 24 ? 89 0D ? ? ? ? 8B 4C 24 ? 89 15 ? ? ? ? 8B 54 24 ? A3 ? ? ? ? 8B 44 24 ? 89 0D ? ? ? ? 8B 8C 24");
    lastPlace = *last.get_first<Vector*>(14);
    auto place = hook::pattern("83 EC 6C 53 55 56 57 8B BC 24 88 00 00 00 83 EC 0C 8B F1");
    shPlace = safetyhook::create_inline(place.get_first(), Place);
    auto lookAt = hook::pattern("81 EC C0 00 00 00 55 8B E9 56 8B 85 9C 00 00 00 85 C0 74 0D");
    shLookAt = safetyhook::create_inline(lookAt.get_first(), LookAt);
    auto aimAt = hook::pattern("81 EC B4 00 00 00 55 8B E9 56 8B 85 9C 00 00 00 85 C0 74 0D");
    shAimAt = safetyhook::create_inline(aimAt.get_first(), AimAt);
    // The game decides itself when there is a crosshair, on foot and in a car: only its drawing is left out
    auto crosshair = hook::pattern("F6 85 ? ? 00 00 20 0F 84 ? ? 00 00 A1 ? ? ? ? 8B 48 24 8B 51 64 C1 EA 03");
    crosshairHook = safetyhook::create_mid(crosshair.get_first(7), [](SafetyHookContext& regs)
    {
        constexpr uintptr_t zero = 0x40;
        if (crosshairHidden)
            regs.eflags |= zero;
    });
}
