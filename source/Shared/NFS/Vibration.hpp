#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

// Controller vibration of the Need for Speed games. The games still report road noise, tire skid and slip, collisions,
// nitrous, shifting and engine damage to their controllers, but the PC versions discard the reports. This turns them
// into the speeds of the two motors.
namespace NFSVibration
{
    struct Vector
    {
        float x;
        float y;
        float z;

        float Length() const { return std::sqrt(x * x + y * y + z * z); }
        float Dot(const Vector& other) const { return x * other.x + y * other.y + z * other.z; }
        Vector operator-(const Vector& other) const { return { x - other.x, y - other.y, z - other.z }; }
    };

    // An effect of a road surface in the game's data: the wave between two values of the speed or the tire's slide
    struct SurfaceEffect
    {
        struct Point
        {
            float frequency;
            float amplitude;
            float base;
            float value;
        };

        Point low;
        Point high;
    };

    enum class Surface { RoadNoise, TireSkid, TireSlip };
    constexpr int SurfaceEffects = 4;   // the first two are for the left motor, the others for the right one

    enum class CollisionWith { Object = 1, World = 2, Ground = 3 };

    // One side of a collision: the velocity of the body and of its contact point
    struct CollisionSide
    {
        Vector velocity;
        Vector contact;
    };

    class Effects
    {
    public:
        bool Enabled() const { return enabled; }
        float Left() const { return left; }
        float Right() const { return right; }

        void Resume() { enabled = true; }

        void Pause()
        {
            enabled = false;
            left = right = 0.0f;
        }

        void Reset()
        {
            Pause();
            collision = {};
        }

        // The surface effects are reported again in every update
        void BeginUpdate()
        {
            for (auto& group : waves)
            {
                for (auto& wave : group)
                    wave.amplitude = wave.frequency = wave.base = 0.0f;
            }
        }

        // getEffect returns the surface's effect with an index, or null
        template<typename GetEffect>
        void UpdateSurface(Surface surface, float value, GetEffect&& getEffect)
        {
            if (!enabled)
                return;

            for (int i = 0; i < SurfaceEffects; ++i)
            {
                const SurfaceEffect* effect = getEffect(i);
                if (!effect || value < effect->low.value || effect->high.value <= effect->low.value)
                    continue;

                float t = std::min(1.0f, (value - effect->low.value) / (effect->high.value - effect->low.value));
                auto& wave = waves[size_t(surface)][i];
                wave.frequency = std::max(wave.frequency, std::lerp(effect->low.frequency, effect->high.frequency, t));
                wave.amplitude = std::max(wave.amplitude, std::lerp(effect->low.amplitude, effect->high.amplitude, t));
                wave.base = std::max(wave.base, std::lerp(effect->low.base, effect->high.base, t));
            }
        }

        // How much a gear change would help now, as the shift light shows it. A rise gives a tap of one step of the
        // simulation on the consoles, which runs at 60 Hz there and can run faster here.
        void UpdateShiftPotential(int potential)
        {
            if (!enabled)
                return;

            if (shiftLight.duration - shiftLight.time >= 0.016f)
                shiftLight = {};
            float strength = potential == 3 ? 0.5f : potential == 4 ? 0.75f : potential == 5 ? 1.0f : 0.0f;
            if (strength > 0.0f && potential > shiftPotential)
                shiftLight = { 3.0f, 3.0f, strength, strength };
            shiftPotential = potential;
        }

        void UpdateNitrous(bool active)
        {
            if (!enabled || active == nitrousActive)
                return;

            nitrousActive = active;
            nitrous = active ? Fade{ 2.0f, 2.0f, 1.0f, 0.5f } : Fade{};
        }

        void UpdateEngineBlown(bool blown)
        {
            if (!enabled || blown == engineBlown)
                return;

            engineBlown = blown;
            engineLeft = blown ? Fade{ 1.0f, 1.0f, 1.0f, 0.6f } : Fade{};
            engineRight = blown ? Fade{ 1.0f, 1.0f, 0.0f, 0.6f } : Fade{};
        }

        void UpdateShifting(bool active)
        {
            if (!enabled || active == shiftingActive)
                return;

            shiftingActive = active;
            if (active)
                shifting = { 0.5f, 0.5f, 0.4f, 0.4f };
        }

        // The impact speed decides the strength, which is also the duration in seconds
        void ReportCollision(CollisionWith with, const CollisionSide& own, const CollisionSide& other, bool otherExists,
            bool otherIsVehicle, const Vector& firstContact)
        {
            if (!enabled)
                return;

            float strength = 0.0f;
            float impact = (own.velocity - own.contact).Length();
            switch (with)
            {
                case CollisionWith::Object:
                {
                    if (impact < 5.0f && otherIsVehicle &&
                        own.contact.Dot(other.contact) > 0.1f * own.contact.Length() * other.contact.Length())
                        impact = 0.5f * firstContact.Length();

                    if (impact >= 5.0f)
                        strength = (impact - 5.0f) * 0.05f;
                    else if (own.velocity.Length() > 2.0f && otherExists && (other.velocity - own.contact).Length() > 2.0f)
                        strength = (own.velocity.Length() - 20.0f) / 30.0f;
                    break;
                }
                case CollisionWith::World:
                    strength = impact / 30.0f;
                    break;
                case CollisionWith::Ground:
                    strength = (impact - 1.0f) / 3.0f;
                    break;
            }
            Collide(strength);
        }

        // The strength is also the duration in seconds; the stronger of two overlapping collisions counts
        void Collide(float strength)
        {
            strength = std::min(strength, 1.0f);
            if (!enabled || strength <= 0.0f)
                return;

            if (collision.time <= 0.0f)
                collision = {};
            collision.time = std::max(collision.time, strength);
            collision.duration = std::max(collision.duration, strength);
            collision.from = std::max(collision.from, strength);
            collision.to = 0.0f;
        }

        // A hard hit of a shock absorber, on the side of its wheel
        void UpdateShockAbsorber(bool rightSide, float strength)
        {
            if (enabled)
                (rightSide ? shockRight : shockLeft) = { 0.3f, 0.3f, std::clamp(strength, 0.0f, 1.0f), 0.1f };
        }

        // Advances the effects by a time in seconds
        void Run(float seconds)
        {
            if (!enabled || seconds <= 0.0f)
                return;

            left = right = 0.0f;
            for (auto& group : waves)
            {
                float low = group[0].Run(seconds);
                low += group[1].Run(seconds);
                float high = group[2].Run(seconds);
                high += group[3].Run(seconds);
                left = std::max(left, low);
                right = std::max(right, high);
            }

            for (auto fade : { &shiftLight, &shifting })
            {
                float strength = fade->Run(seconds);
                left = std::max(left, strength);
                right = std::max(right, strength);
            }
            for (auto fade : { &collision, &nitrous, &engineLeft, &shockLeft })
                left = std::max(left, fade->Run(seconds));
            for (auto fade : { &engineRight, &shockRight })
                right = std::max(right, fade->Run(seconds));

            left = std::min(left, 1.0f);
            right = std::min(right, 1.0f);
        }

    private:
        struct Wave
        {
            float phase = 0.0f;
            float amplitude = 0.0f;
            float frequency = 0.0f;
            float base = 0.0f;

            float Run(float seconds)
            {
                if (frequency * amplitude <= 0.0f)
                    return base;

                phase += frequency * seconds;
                phase -= std::floor(phase);
                return std::sin(phase * 2.0f * std::numbers::pi_v<float>) * amplitude + base;
            }
        };

        struct Fade
        {
            float time = 0.0f;
            float duration = 0.0f;
            float from = 0.0f;
            float to = 0.0f;

            float Run(float seconds)
            {
                if (time <= 0.0f || duration <= 0.0f)
                    return 0.0f;

                time -= seconds;
                return std::max(0.0f, to + (from - to) * time / duration);
            }
        };

        std::array<std::array<Wave, SurfaceEffects>, 3> waves{};
        Fade collision;
        Fade shiftLight;
        Fade nitrous;
        Fade engineLeft;
        Fade engineRight;
        Fade shifting;
        Fade shockLeft;
        Fade shockRight;
        int shiftPotential = 0;
        bool nitrousActive = false;
        bool engineBlown = false;
        bool shiftingActive = false;
        bool enabled = false;
        float left = 0.0f;
        float right = 0.0f;
    };

    // The motors of the pads, through Xidi
    class Motors
    {
    public:
        // The pad with this XInput slot; the pad used before stops
        void Set(int pad, float left, float right)
        {
            auto speed = [](float value) { return static_cast<unsigned short>(std::lround(std::clamp(value, 0.0f, 1.0f) * 65535.0f)); };
            if (pad != current)
                Stop();
            current = pad;
            Send(speed(left), speed(right));
        }

        void Stop()
        {
            Send(0, 0);
        }

    private:
        void Send(unsigned short left, unsigned short right)
        {
            if (current < 0 || (left == sentLeft && right == sentRight))
                return;

            static const auto send = reinterpret_cast<bool(*)(short, unsigned short, unsigned short)>(
                GetProcAddress(GetModuleHandleW(L"Xidi.32.dll"), "XidiSendVibration"));
            send(static_cast<short>(current), left, right);
            sentLeft = left;
            sentRight = right;
        }

        int current = -1;
        unsigned short sentLeft = 0;
        unsigned short sentRight = 0;
    };
}
