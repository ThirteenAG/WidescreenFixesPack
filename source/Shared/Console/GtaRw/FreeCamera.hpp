#pragma once
#include <cmath>
#include <initializer_list>
#include <cstdint>

namespace console::gta
{
    // Game adapters provide the active subject, native zoom distance, and a
    // world-only line test. Angles and input deltas are in radians, dt in seconds.
    struct FreeCamera
    {
        struct Point { float x, y, z; };
        struct Frame
        {
            Point target, forward;
            float distance, dt, horizontal, vertical;
            uint32_t now;
            bool vehicle, hold, aim, mouseMoved, moving;
        };

        Point source{}, front{}, up{};
        float yaw{}, pitch{}, radius{}, zoom{}, height{}, shoulder{};
        uint32_t lastInput{}, delay{};
        float returnTime{};
        bool ready{}, driving{};

        static float clamp(float x, float lo, float hi)
        {
            return x < lo ? lo : x > hi ? hi : x;
        }

        static float wrap(float x) { return std::remainder(x, 6.283185307f); }

        static Point offset(Point p, Point v, float amount)
        {
            return { p.x + amount * v.x, p.y + amount * v.y, p.z + amount * v.z };
        }

        template<class Clear>
        void update(const Frame& f, Clear clear, float sideMargin = 0.0f)
        {
            const float dt = clamp(f.dt, 0.0f, 0.1f);
            const float desired = clamp(f.distance, 1.0f, 24.0f);
            if (!ready)
            {
                yaw = std::atan2(f.forward.y, f.forward.x);
                pitch = std::asin(clamp(f.forward.z, -0.92f, 0.76f));
                zoom = radius = desired;
                driving = f.vehicle;
            }
            if (!ready || driving != f.vehicle || std::fabs(height - f.target.z) > 3.0f)
            {
                height = f.target.z;
                // Changing the pivot must not cancel an active input hold.
                if (!ready || f.now - lastInput > delay)
                {
                    lastInput = f.now;
                    delay = 0;
                }
                returnTime = 0;
                driving = f.vehicle;
            }
            ready = true;
            if (f.horizontal != 0 || f.vertical != 0 || f.aim)
            {
                lastInput = f.now;
                delay = f.hold ? 2000u : f.mouseMoved ? 1000u : 0u;
                returnTime = 0;
                yaw = wrap(yaw - f.horizontal);
                pitch = clamp(pitch - f.vertical, -1.20f, 0.84f);
            }
            else if (!f.moving)
                returnTime = 0;
            else if (driving && f.now - lastInput > delay)
            {
                const float behind = std::atan2(f.forward.y, f.forward.x);
                // Ease in over a quarter second, including when pulling away
                // after the hold expired at a standstill.
                const float elapsed = float(f.now - lastInput - delay) * 0.001f;
                const float step = elapsed < dt ? elapsed : dt;
                const float t = clamp((returnTime + 0.5f * step) * 4.0f, 0, 1);
                returnTime = clamp(returnTime + step, 0, 0.25f);
                const float weight = 1.0f - std::exp(-3.2f * step * t * t * (3.0f - 2.0f * t));
                yaw = wrap(yaw + weight * wrap(behind - yaw));
                pitch += weight * (-0.20f - pitch);
            }

            // Only the pivot, shoulder offset and boom length are damped.
            // Mouse motion is applied to the basis on this very update.
            height += (f.target.z - height) * (1.0f - std::exp(-15.0f * dt));
            height = clamp(height, f.target.z - 0.32f, f.target.z + 0.32f);
            shoulder += ((f.aim ? 0.52f : 0.0f) - shoulder) * (1.0f - std::exp(-16.0f * dt));
            zoom += ((f.aim ? 1.65f : desired) - zoom) * (1.0f - std::exp(-9.0f * dt));
            const float c = std::cos(yaw), s = std::sin(yaw);
            const float cp = std::cos(pitch), sp = std::sin(pitch);
            front = { c * cp, s * cp, sp };
            up = { -c * sp, -s * sp, cp };
            const Point right{ s, -c, 0 };
            Point pivot{ f.target.x, f.target.y, height };
            if (shoulder > 0.01f)
            {
                const auto shifted = offset(pivot, right, shoulder);
                if (clear(pivot, shifted))
                    pivot = shifted;
            }

            auto allowed = [&](float distance)
            {
                const auto end = offset(pivot, front, -distance);
                if (!clear(pivot, end))
                    return false;
                // Widen long probes to anticipate walls while orbiting. Keep
                // the short probes narrow enough to turn in confined spaces.
                const float width = 0.24f + sideMargin * distance * distance;
                for (float sign : { -1.0f, 1.0f })
                {
                    if (!clear(pivot, offset(end, right, sign * width)) ||
                        !clear(pivot, offset(end, up, sign * 0.17f)))
                        return false;
                }
                return true;
            };
            float limit = zoom;
            if (!allowed(limit))
            {
                float low = 0, high = limit;
                for (int i = 0; i < 7; ++i)
                {
                    float mid = (low + high) * 0.5f;
                    if (allowed(mid))
                        low = mid;
                    else
                        high = mid;
                }
                limit = clamp(low - 0.15f, 0.0f, zoom);
            }
            if (radius > limit)
                radius = limit;
            else
                radius += (limit - radius) * (1.0f - std::exp(-5.0f * dt));
            source = offset(pivot, front, -radius);
        }
    };
}
