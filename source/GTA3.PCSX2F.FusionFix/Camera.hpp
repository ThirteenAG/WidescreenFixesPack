#pragma once
#include "Controls.hpp"
#include "Shared/Console/GtaRw/FreeCamera.hpp"

namespace controls
{
    struct Vector
    {
        float x, y, z;
    };

    struct Camera
    {
        int16_t mode;
        uint8_t members[0x9E];
        Vector source, front, up;
        uint8_t motion[0x14];
        float beta;
        uint8_t rotation[0x10];
        float alpha;
    };
    static_assert(offsetof(Camera, source) == 0xA0 && offsetof(Camera, alpha) == 0xEC);

    using Process = void(Camera*, const Vector*, float, float, float);
    pcsx2::GameFunction<Process> original[7];
    pcsx2::GameCallback<Process> callback[7];
    pcsx2::GameFunction<int(const Vector*, const Vector*, int, int, int, int, int, int, int)> clear;

    using Follow = console::gta::FreeCamera;
    Follow follow;
    pcsx2::GameFunction<uintptr_t(uintptr_t, float)> setNearClip;
    pcsx2::GameFunction<float(uintptr_t)> boundRadius;

    pcsx2::GameFunction<void(uintptr_t)> renderEntity;
    pcsx2::GameFunction<int(uintptr_t)> clumpAlpha;
    pcsx2::GameFunction<void(uintptr_t, int)> setClumpAlpha;
    pcsx2::GameCallback<void(uintptr_t)> pedCallback;
    pcsx2::GameCallback<int(uintptr_t)> sortCallback;
    uintptr_t occludingPlayer;
    uint32_t occlusionFrame;

    int SortPed(uintptr_t clump)
    {
        // Queue the player with translucent peds so the street is drawn first.
        if (occludingPlayer && occlusionFrame == *reinterpret_cast<volatile uint32_t*>(0x4169C4) &&
            clump == *reinterpret_cast<const uintptr_t*>(occludingPlayer + 0x60))
            return 0;
        return clumpAlpha(clump);
    }

    void RenderPed(uintptr_t entity)
    {
        if (entity == occludingPlayer && occlusionFrame == *reinterpret_cast<volatile uint32_t*>(0x4169C4))
        {
            const auto clump = *reinterpret_cast<const uintptr_t*>(entity + 0x60);
            if (!clump || follow.radius <= 0.45f)
                return;
            // Preserve any native fade. Only the local player's draw uses this alpha.
            const int saved = clumpAlpha(clump);
            const float t = (follow.radius - 0.45f) / 0.75f;
            // The player uses PreInstanceRenderCB, which ignores clump alpha.
            // Borrow the high-detail ped callback for this RpClumpRender only.
            uintptr_t* changed[32];
            unsigned count = 0;
            const auto head = clump + 8;
            for (auto link = *reinterpret_cast<uintptr_t*>(head); link != head && count < 32;
                 link = *reinterpret_cast<uintptr_t*>(link))
            {
                auto* callback = reinterpret_cast<uintptr_t*>(link + 8);
                if (*callback == 0x2B4D20)
                {
                    changed[count++] = callback;
                    *callback = 0x2B2FC0;
                }
            }
            setClumpAlpha(clump, int(saved * t * t * (3.0f - 2.0f * t)));
            renderEntity(entity);
            setClumpAlpha(clump, saved);
            while (count)
                *changed[--count] = 0x2B4D20;
            return;
        }
        renderEntity(entity);
    }

    void FollowSubject(Camera& cam, bool driving)
    {
        const uintptr_t ped = *reinterpret_cast<uintptr_t*>(0x510380);
        if (!ped || driving != bool(*reinterpret_cast<uint8_t*>(ped + 0x358)))
            return;
        const uintptr_t entity = driving ? *reinterpret_cast<uintptr_t*>(ped + 0x354) : ped;
        if (!entity || entity != *reinterpret_cast<uintptr_t*>(uintptr_t(&cam) + 0x144))
            return;

        // The native follow routines maintain lens and transition state. Use
        // the subject matrix and smooth zoom fields for our independent pose.
        const auto& position = *reinterpret_cast<const Vector*>(entity + 0x30);
        const auto& heading = driving ? *reinterpret_cast<const Vector*>(entity + 0x10) : cam.front;
        const float radius = driving ? console::bounded(boundRadius(entity), 1.0f, 6.0f, 2.5f) : 0;
        const float zoom = driving ? 2.0f + 1.65f * radius + *reinterpret_cast<float*>(0x4E2E7C) :
            1.85f + *reinterpret_cast<float*>(0x4E2E70);
        const float height = driving ? 0.6f + radius * 0.32f : 0.51f;
        const auto now = *reinterpret_cast<volatile uint32_t*>(0x4169AC);
        const float seconds = *reinterpret_cast<float*>(0x4169BC) / 50.0f;
        const auto* motion = reinterpret_cast<const float*>(entity + 0x94);
        const bool moving = driving && (motion[0]*motion[0] + motion[1]*motion[1] > 0.0001f);
        const bool mouseMoved = pc && (input.mouse.x || input.mouse.y);
        follow.update({ { position.x, position.y, position.z + height }, { heading.x, heading.y, heading.z },
                        zoom, seconds, horizontal, vertical, now, driving, hold, aiming, mouseMoved, moving },
            [](Follow::Point a, Follow::Point b)
            {
                const Vector from{ a.x, a.y, a.z }, to{ b.x, b.y, b.z };
                return clear(&from, &to, 1, 0, 0, 1, 0, 1, 1) != 0;
            }, driving ? 0.0f : 0.15f);
        if (!driving && aiming)
        {
            // The ped stores its current and requested headings from +Y.
            const float heading = Follow::wrap(follow.yaw - 1.570796327f);
            *reinterpret_cast<float*>(ped + 0x31C) = heading;
            *reinterpret_cast<float*>(ped + 0x320) = heading;
        }
        // The native follow view picked its near plane before obstruction
        // tests shortened our boom. Keep it in front of the player's torso.
        if (!driving && follow.radius < 1.2f)
        {
            occlusionFrame = *reinterpret_cast<volatile uint32_t*>(0x4169C4);
            occludingPlayer = ped;
        }
        if (!driving && (follow.radius < 1.5f || follow.radius < follow.zoom - 0.01f))
        {
            const auto view = *reinterpret_cast<uintptr_t*>(0x415CFC);
            const float nearPlane = console::bounded(follow.radius - 0.45f, 0.05f, 0.10f, 0.05f);
            if (view && nearPlane < *reinterpret_cast<float*>(view + 0x80))
                setNearClip(view, nearPlane);
        }
        cam.source = { follow.source.x, follow.source.y, follow.source.z };
        cam.front = { follow.front.x, follow.front.y, follow.front.z };
        cam.up = { follow.up.x, follow.up.y, follow.up.z };
    }

    template<unsigned I>
    void ProcessView(Camera* camera, const Vector* target, float angle, float speed, float velocity)
    {
        const bool active = (pc || modern) && !*reinterpret_cast<uint8_t*>(0x4F1913) &&
            !*reinterpret_cast<uint8_t*>(0x417080) && !*reinterpret_cast<uint8_t*>(pad + 0x5D);
        if constexpr (I >= 4)
        {
            if (active && pc)
            {
                camera->beta -= input.mouse.x * sensitivity;
                camera->alpha -= input.mouse.y * sensitivity * (invertMouse ? -1.0f : 1.0f);
            }
        }
        original[I](camera, target, angle, speed, velocity);
        if constexpr (I < 4)
        {
            if (active && !*reinterpret_cast<uint16_t*>(pad + 0x52))
                FollowSubject(*camera, I != 0);
            else if (!pc && !modern)
                follow = {};
        }
    }

    template<unsigned I>
    void InstallView(uintptr_t site, uintptr_t target)
    {
        original[I].bind(target);
        callback[I].bind(ProcessView<I>);
        injector::MakeCALL(site, callback[I].address());
    }

    using Shot = void(uintptr_t, Vector*, Vector*);
    pcsx2::GameFunction<Shot> autoAim;
    pcsx2::GameCallback<Shot> shotCallback, pelletCallback;
    pcsx2::GameFunction<int(uintptr_t)> lock;
    pcsx2::GameCallback<int(uintptr_t)> lockCallback;

    int Acquire(uintptr_t ped)
    {
        if (aiming && ped == *reinterpret_cast<uintptr_t*>(0x510380))
            return 0;
        return lock(ped);
    }

    template<bool Pellet>
    void ShotDirection(uintptr_t shooter, Vector* from, Vector* to)
    {
        const auto active = *reinterpret_cast<uint8_t*>(0x4E3694);
        if (!aiming || shooter != *reinterpret_cast<uintptr_t*>(0x510380) || active >= 3)
            return autoAim(shooter, from, to);
        // Keep the muzzle as the start of the game's collision ray and preserve its range.
        const auto& camera = *reinterpret_cast<const Camera*>(0x4E2EC0 + active * 0x29C);
        const float dx = to->x - from->x, dy = to->y - from->y;
        const float range = std::sqrt(dx * dx + dy * dy);
        const auto& f = camera.front;
        const auto& eye = camera.source;
        float distance = range + (from->x - eye.x) * f.x + (from->y - eye.y) * f.y + (from->z - eye.z) * f.z;
        Vector end{ eye.x + distance * f.x, eye.y + distance * f.y, eye.z + distance * f.z };
        if constexpr (Pellet)
        {
            // FireShotgun has already spread each ray around the ped's
            // forward axis. Carry its lateral offset into the camera basis.
            const auto& forward = *reinterpret_cast<const Vector*>(shooter + 0x10);
            const float side = dx * forward.y - dy * forward.x;
            const float axial = dx * forward.x + dy * forward.y - range;
            const float planar = std::sqrt(f.x * f.x + f.y * f.y);
            if (planar > 0.001f)
            {
                end.x += axial * f.x + side * f.y / planar;
                end.y += axial * f.y - side * f.x / planar;
                end.z += axial * f.z;
            }
        }
        *to = end;
    }

    void InstallCamera()
    {
        autoAim.bind(0x19C420);
        shotCallback.bind(ShotDirection<false>);
        pelletCallback.bind(ShotDirection<true>);
        injector::MakeCALL(0x19E5F0, pelletCallback.address());
        injector::MakeCALL(0x1A0B7C, shotCallback.address());
        lock.bind(0x1E9850);
        lockCallback.bind(Acquire);
        injector::MakeCALL(0x1EA3C8, lockCallback.address());
        renderEntity.bind(0x26A4A0);
        clumpAlpha.bind(0x2B2AF0);
        setClumpAlpha.bind(0x2B2B00);
        sortCallback.bind(SortPed);
        injector::MakeCALL(0x29EE10, sortCallback.address());
        pedCallback.bind(RenderPed);
        injector::MakeCALL(0x1D7CF4, pedCallback.address());
        setNearClip.bind(0x124008);
        boundRadius.bind(0x26B0A0);
        clear.bind(0x2AB7A0);
        InstallView<0>(0x2679A0, 0x262040);
        InstallView<1>(0x267984, 0x25EDF0);
        InstallView<2>(0x26794C, 0x264A10);
        InstallView<3>(0x267A80, 0x2650E0);
        InstallView<4>(0x267A2C, 0x25C0B0);
        InstallView<5>(0x267A48, 0x25B820);
        InstallView<6>(0x267A64, 0x25AF90);
    }
}
