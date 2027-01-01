#pragma once
#include "Shared/Console/GtaRw/FreeCamera.hpp"

#ifdef WFP_CONSOLE_DEBUG
namespace vc::debug { bool ApplyView(uintptr_t matrix); }
#endif

namespace vc::camera
{
    using Vector = console::gta::FreeCamera::Point;
    console::gta::FreeCamera orbit;
    pcsx2::GameFunction<void(uintptr_t)> original;
    pcsx2::GameCallback<void(uintptr_t)> callback;
    pcsx2::GameFunction<void(uintptr_t)> derive;
    pcsx2::GameCallback<void(uintptr_t)> derivedCallback;
    using Trace = int(const Vector*, const Vector*, Vector*, uintptr_t*, int, int, int, int, int, int, int, int);
    pcsx2::GameFunction<Trace> trace;
    bool Follow(int mode)
    {
        return mode == 3 || mode == 4 || mode == 18 || mode == 22;
    }

    bool Clear(Vector a, Vector b)
    {
        alignas(16) Vector hit[6];
        uintptr_t obstacle = 0;
        return !trace(&a, &b, hit, &obstacle, 1, 0, 0, 1, 0, 1, 1, 0);
    }

    bool publish, aimAvailable, mouseAim, sideAim;
    float sideYaw, sidePitch;
    int lastSide;
    pcsx2::GameFunction<uintptr_t()> playerPed;
    pcsx2::GameFunction<int(uintptr_t)> thirdPerson;
    pcsx2::GameCallback<int(uintptr_t)> aimCheck;
    using AimVector = void(uintptr_t, const Vector*, Vector*, Vector*, float);
    pcsx2::GameFunction<AimVector> aimVector;
    pcsx2::GameCallback<AimVector> aimRay;
    using DriveBy = int(const Vector*, Vector*, Vector*, uintptr_t*);
    pcsx2::GameCallback<DriveBy> sideRay;

    int ThirdPerson(uintptr_t camera)
    {
        return mouseAim || thirdPerson(camera);
    }

    // The game uses this ray for both the centre pellet and the basis
    // of the spread. Start at the muzzle's depth along the visible ray.
    void Aim(uintptr_t camera, const Vector* muzzle, Vector* start, Vector* end, float range)
    {
        if (!mouseAim)
            return aimVector(camera, muzzle, start, end, range);
        const auto& eye = *reinterpret_cast<const Vector*>(camera + 0x30);
        const auto& dir = *reinterpret_cast<const Vector*>(camera + 0x10);
        const float depth = (muzzle->x-eye.x)*dir.x + (muzzle->y-eye.y)*dir.y + (muzzle->z-eye.z)*dir.z;
        *start = orbit.offset(eye, dir, depth);
        *end = orbit.offset(*start, dir, range);
    }

#ifdef WFP_CONSOLE_DEBUG
    // Sample the collision returned by the game, before applying damage.
    struct HitSample
    {
        Vector eye, direction, point;
        uint32_t frame;
    };
    volatile HitSample hits[2];

    void RecordHit(unsigned index, const Vector& point)
    {
        auto& sample = hits[index];
        const auto& eye = *reinterpret_cast<const Vector*>(0x5BAF40);
        const auto& dir = *reinterpret_cast<const Vector*>(0x5BAF20);
        sample.eye.x = eye.x; sample.eye.y = eye.y; sample.eye.z = eye.z;
        sample.direction.x = dir.x; sample.direction.y = dir.y; sample.direction.z = dir.z;
        sample.point.x = point.x; sample.point.y = point.y; sample.point.z = point.z;
        sample.frame = *reinterpret_cast<const unsigned*>(0x4BAB6C);
    }

    pcsx2::GameCallback<DriveBy> footRay;
    int FootTrace(const Vector* start, Vector* end, Vector* contact, uintptr_t* entity)
    {
        const int hit = trace(start, end, contact, entity, 1, 1, 1, 1, 1, 0, 0, 1);
        if (hit && mouseAim)
            RecordHit(0, *contact);
        return hit;
    }
#endif

    int DriveByTrace(const Vector* start, Vector* end, Vector* contact, uintptr_t* entity)
    {
        const auto shooter = *reinterpret_cast<const uintptr_t*>(0x4BABA4);
        if (sideAim && shooter && shooter == vehicle())
        {
            const auto& eye = *reinterpret_cast<const Vector*>(0x5BAF40);
            const auto& dir = *reinterpret_cast<const Vector*>(0x5BAF20);
            const float dx = end->x-start->x, dy = end->y-start->y, dz = end->z-start->z;
            const float range = std::sqrt(dx*dx + dy*dy + dz*dz);
            const float depth = (start->x-eye.x)*dir.x + (start->y-eye.y)*dir.y + (start->z-eye.z)*dir.z;
            // Project both ends. Keeping the original muzzle as the trace
            // origin makes nearby hits diverge from the centre of the view.
            // Leave the game's muzzle position intact for the tracer effect.
            const auto origin = orbit.offset(eye, dir, depth);
            *end = orbit.offset(origin, dir, range);
            const int hit = trace(&origin, end, contact, entity, 1, 1, 1, 1, 1, 0, 0, 1);
#ifdef WFP_CONSOLE_DEBUG
            if (hit)
                RecordHit(1, *contact);
#endif
            return hit;
        }
        return trace(start, end, contact, entity, 1, 1, 1, 1, 1, 0, 0, 1);
    }

    void InstallAim()
    {
        if (!trace || !Calls(0x150EF8, 0x28FA20) || !Calls(0x14EB04, 0x2ADA90))
            return;
        constexpr uintptr_t checks[] = { 0x150F08, 0x155620, 0x14FF98 };
        constexpr uintptr_t rays[] = { 0x150F30, 0x155644, 0x14FFBC };
        for (auto site : checks)
            if (!Calls(site, 0x251DB0)) return;
        for (auto site : rays)
            if (!Calls(site, 0x24A940)) return;
        if (playerPed.bind(0x28FA20) != PCSX2_HOOK_OK ||
            thirdPerson.bind(0x251DB0) != PCSX2_HOOK_OK || aimVector.bind(0x24A940) != PCSX2_HOOK_OK ||
            aimCheck.bind(ThirdPerson) != PCSX2_HOOK_OK || aimRay.bind(Aim) != PCSX2_HOOK_OK ||
            sideRay.bind(DriveByTrace) != PCSX2_HOOK_OK)
            return;
        for (auto site : checks) injector::MakeCALL(site, aimCheck.address());
        for (auto site : rays) injector::MakeCALL(site, aimRay.address());
        injector::MakeCALL(0x14EB04, sideRay.address());
#ifdef WFP_CONSOLE_DEBUG
        if (Calls(0x155680, 0x2ADA90) && footRay.bind(FootTrace) == PCSX2_HOOK_OK)
            injector::MakeCALL(0x155680, footRay.address());
#endif
        aimAvailable = true;
    }

    float mouseSpeed, stickSpeed, dx, dy;
    bool invertMouse, invertStick, hold, enabled, freeCamera;
    unsigned previousFrame;
    bool shake, canShake, speedFov;
    float speedDegrees;
    uintptr_t speedTarget;
    unsigned speedFrame;

    void CarFov(uintptr_t camera, bool reset)
    {
        const auto car = vehicle();
        if (!car || car != *reinterpret_cast<const uintptr_t*>(camera + 0x1B0))
            return;
        const auto frame = *reinterpret_cast<const unsigned*>(0x4BAB6C);
        if (reset || car != speedTarget || frame - speedFrame > 1)
            speedDegrees = 0;
        else if (frame != speedFrame)
        {
            const auto& forward = *reinterpret_cast<const Vector*>(car + 0x10);
            const auto& velocity = *reinterpret_cast<const Vector*>(car + 0x6C);
            const float speed = forward.x*velocity.x + forward.y*velocity.y + forward.z*velocity.z;
            const float step = *reinterpret_cast<const float*>(0x4BAB64);
            // Match the PC chase camera in native degrees, before widescreen projection.
            if (speed > 0.4f)
                speedDegrees += (speed - 0.4f) * step;
            if (speedDegrees > 0)
                speedDegrees = orbit.clamp(speedDegrees * std::pow(0.98f, step), 0, 30);
        }
        speedFrame = frame;
        speedTarget = car;
        auto& fov = *reinterpret_cast<float*>(camera + 0xB4);
        if (fov == 70.0f)
            fov += speedDegrees;
    }
    float threshold, intensity;

    void ShakeVehicleView(Vector& position)
    {
        const auto car = vehicle();
        if (!car)
            return;
        // FindPlayerSpeed (28FB90) and CPhysical::ApplyMoveSpeed (28E160).
        const auto& v = *reinterpret_cast<const Vector*>(car + 0x6C);
        const float speed = std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
        if (!(speed > threshold))
            return;
        const float scale = orbit.clamp((speed - threshold) / 0.35f, 0, 1) * intensity / 200.0f;
        // Repeated renders of one game frame use the same offset.
        unsigned noise = previousFrame * 1664525u + 1013904223u;
        noise ^= noise >> 13;
        noise *= 2246822519u;
        position.x += scale * (int((noise >> 16) & 15) - 7);
        position.y += scale * (int((noise >> 20) & 15) - 7);
        position.z += scale * (int((noise >> 24) & 15) - 7);
    }
    int previousMode;
    uintptr_t followedBoat;

    // A wall probe starts at the pivot, which is inside the vehicle.
    // Check the shortened boom from outside in, including vehicles, before
    // accepting it. A hull can otherwise hide the eye from its own pivot.
    bool OutsideBoat(const Vector& pivot)
    {
        const auto start = orbit.offset(pivot, orbit.front, -30.0f);
        const auto end = orbit.offset(orbit.source, orbit.front, 0.35f);
        alignas(16) Vector hit[6];
        uintptr_t obstacle = 0;
        return !trace(&start, &end, hit, &obstacle, 0, 1, 0, 0, 0, 0, 0, 0) ||
            obstacle != followedBoat;
    }

    void Sample(bool ready)
    {
        if (!sideAim || !ready)
            lastSide = 0;
        mouseAim = sideAim = publish = false;
        canShake = ready && shake;
        enabled = ready && (keyboard || modern || freeCamera);
        dx = dy = 0;
        const auto frame = *reinterpret_cast<const unsigned*>(0x4BAB6C);
        if ((!keyboard && !modern && !freeCamera) || frame < previousFrame)
            orbit = {};
        previousFrame = frame;
        if (!enabled)
            return;
        if (keyboard)
        {
            dx = input.mouse.x * mouseSpeed * 0.002f;
            dy = input.mouse.y * mouseSpeed * (invertMouse ? -0.002f : 0.002f);
        }
        auto& current = *reinterpret_cast<Controller*>(pad);
        if (keyboard && lastKeyboard && aimAvailable && Follow(previousMode))
        {
            const auto ped = playerPed();
            const auto slot = ped ? *reinterpret_cast<const uint8_t*>(ped + 0x518) : 255;
            const int type = slot < 10 ? *reinterpret_cast<const int*>(ped + 0x41C + slot * 24) : 0;
            if (previousMode == 4 && ((type >= 17 && type <= 25) || type == 32 || type == 33))
            {
                mouseAim = bindings.held(input, console::stories::Aim) || bindings.held(input, console::stories::Attack);
                if (mouseAim) current.r1 = 0;
            }
            else if (previousMode != 4 && type >= 22 && type <= 25)
                sideAim = bool(current.l2) != bool(current.r2);
        }
        if ((!modern && !freeCamera) || !Follow(previousMode))
            return;
        const float delta = *reinterpret_cast<float*>(0x4BAB64);
        auto axis = [&](int v) {
            if (v >= -18 && v <= 18)
                return 0.0f;
            const float amount = (v + (v > 0 ? -18 : 18)) / 110.0f;
            return amount * std::abs(amount) * delta * stickSpeed * 0.045f;
        };
        dx += axis(current.rightX);
        dy += axis(current.rightY) * (invertStick ? -1.0f : 1.0f);
        current.rightX = current.rightY = 0;
    }

    void Process(uintptr_t camera)
    {
        const int mode = *reinterpret_cast<const int16_t*>(camera + 0xC);
        if (mode != 22 || !enabled)
            followedBoat = 0;
        previousMode = mode;
        // First-person modes consume alpha and beta directly when they build
        // Front. Feed counts before that calculation, independently of dt.
        if (enabled && keyboard && (mode == 7 || mode == 8 || mode == 34 || mode == 45 || mode == 46))
        {
            *reinterpret_cast<float*>(camera + 0xBC) -= dx;
            *reinterpret_cast<float*>(camera + 0xAC) -= dy;
        }
        const bool chase = speedFov && mode == 18;
        const bool reset = chase && *reinterpret_cast<const uint8_t*>(camera + 0xA);
        original(camera);
        if (chase)
            CarFov(camera, reset);
        if (!enabled || !Follow(mode) || !trace || publish)
            return;
        const auto target = *reinterpret_cast<const uintptr_t*>(camera + 0x1B0);
        if (!target)
            return;
        auto& front = *reinterpret_cast<Vector*>(camera + 0x168);
        auto& source = *reinterpret_cast<Vector*>(camera + 0x174);
        auto& up = *reinterpret_cast<Vector*>(camera + 0x18C);
        const auto& pivot = *reinterpret_cast<const Vector*>(camera + 0x120);
        const auto now = *reinterpret_cast<const unsigned*>(0x4BAB54);
        const auto& current = *reinterpret_cast<const Controller*>(pad);
        if (current.l2 || current.r2 || current.select)
            return;

        const bool driving = mode != 4;
        const Vector forward = driving ? *reinterpret_cast<const Vector*>(target + 0x10) : front;
        const float x = pivot.x - source.x, y = pivot.y - source.y, z = pivot.z - source.z;
        const float distance = std::sqrt(x*x + y*y + z*z);
        if (!(distance > 0.01f && distance < 50.0f))
            return;

        // CCam supplies the current zoom and subject. Its own collision
        // response must not shorten the boom permanently after a turn.
        const float seconds = *reinterpret_cast<const float*>(0x4BAB64) * 0.02f;
        const float desired = driving ? (distance < 3.0f ? 3.0f : distance) :
            (distance < 2.0f ? 2.0f : distance);
        const auto* motion = reinterpret_cast<const float*>(target + 0x6C);
        const bool moving = driving && (motion[0]*motion[0] + motion[1]*motion[1] > 0.0001f);
        const bool mouseMoved = keyboard && (input.mouse.x || input.mouse.y);
        auto focus = pivot;
        float boom = desired;
        if (mode == 22)
        {
            // The boat pivot is at water level. Cut to an exterior chase
            // view on boarding instead of easing the short pedestrian boom
            // across the hull, even when the boat never starts moving.
            focus.z += 1.15f;
            if (boom < 10.0f)
                boom = 10.0f;
            if (followedBoat != target || !orbit.ready)
            {
                followedBoat = target;
                orbit = {};
                orbit.ready = orbit.driving = true;
                orbit.height = focus.z;
                orbit.zoom = orbit.radius = boom;
                orbit.yaw = std::atan2(forward.y, forward.x);
                orbit.pitch = -0.32f;
            }
        }
        orbit.update({ focus, forward, boom, seconds, dx, dy, now, driving, hold,
            !driving && (mouseAim || current.r1 != 0), mouseMoved, moving }, Clear);
        if (mode == 22 && (orbit.radius < 2.0f || !OutsideBoat(focus)))
        {
            // Let the native camera handle confined water under bridges.
            followedBoat = 0;
            return;
        }
        front = orbit.front;
        up = orbit.up;
        source = orbit.source;
        publish = true;
    }

    void Derive(uintptr_t matrix)
    {
#ifdef WFP_CONSOLE_DEBUG
        if (debug::ApplyView(matrix))
            return derive(matrix);
#endif
        if (sideAim && enabled && previousMode != 4 && Follow(previousMode))
        {
            // Preserve the game's left/right camera position and vehicle
            // motion. Apply only the player's angular offset to its basis.
            const auto& current = *reinterpret_cast<const Controller*>(pad);
            const int side = current.l2 ? -1 : 1;
            if (side != lastSide)
            {
                lastSide = side;
                sideYaw = sidePitch = 0;
            }
            sideYaw = orbit.clamp(sideYaw - dx, -1.15f, 1.15f);
            sidePitch = orbit.clamp(sidePitch - dy, -0.75f, 0.75f);
            auto& forward = *reinterpret_cast<Vector*>(matrix + 0x10);
            const float yaw = std::atan2(forward.y, forward.x) + sideYaw;
            const float pitch = orbit.clamp(std::asin(orbit.clamp(forward.z, -1, 1)) + sidePitch, -1.2f, 1.2f);
            const float c = std::cos(yaw), s = std::sin(yaw);
            const float cp = std::cos(pitch), sp = std::sin(pitch);
            *reinterpret_cast<Vector*>(matrix) = { -s, c, 0 };
            forward = { c*cp, s*cp, sp };
            *reinterpret_cast<Vector*>(matrix + 0x20) = { -c*sp, -s*sp, cp };
        }
        else if (publish && enabled)
        {
            *reinterpret_cast<Vector*>(matrix) = { -std::sin(orbit.yaw), std::cos(orbit.yaw), 0 };
            *reinterpret_cast<Vector*>(matrix + 0x10) = orbit.front;
            *reinterpret_cast<Vector*>(matrix + 0x20) = orbit.up;
            *reinterpret_cast<Vector*>(matrix + 0x30) = orbit.source;
        }
        if (canShake && previousMode == 18 && !sideAim)
            ShakeVehicleView(*reinterpret_cast<Vector*>(matrix + 0x30));
        derive(matrix);
    }
}
