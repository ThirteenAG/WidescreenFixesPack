#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <numbers>

// The free camera of both Max Payne games. The view turns around Max; walking, he goes where he is steered relative to
// it and turns that way. When he shoots, dodges or zooms in he faces where the view does and keeps facing it for a
// moment, and the game's own strafing and aiming apply. Angles are in radians, a larger yaw turns to the right.
namespace MaxPayneCamera
{
    constexpr float Pi = std::numbers::pi_v<float>;

    // How long he keeps facing the view after the last shot
    constexpr float FacingTime = 1.0f;
    // Walking to the side with the stick alone turns the view along
    constexpr float FollowSpeed = 1.3f;

    inline float Wrap(float angle)
    {
        return std::remainder(angle, 2.0f * Pi);
    }

    // The share of the way covered in this time, the same at every frame rate
    inline float Approach(float speed, float time)
    {
        return 1.0f - std::exp(-speed * time);
    }

    // The right stick turns slower near its middle, for aiming, and at full speed at its edge
    inline float StickCurve(float x, float y)
    {
        return 0.35f + 0.65f * std::min(std::sqrt(x * x + y * y), 1.0f);
    }

    // With a wall right behind it the camera comes so close that it ends up inside him, or his face would fill the
    // picture. He isn't drawn then. Distances in meters from where the camera starts at his shoulders. Seen from behind
    // he is drawn for as long as the camera is outside of him, as with the original camera.
    struct CloseUp
    {
        static constexpr float Behind = 0.4f, InFront = 0.9f, Margin = 0.15f;
        bool hidden = false;

        // turned: how far the view is turned away from where he faces
        bool Update(const float* camera, const float* start, float turned)
        {
            const float x = camera[0] - start[0], y = camera[1] - start[1], z = camera[2] - start[2];
            // Hidden he stays hidden a little longer, so he doesn't flicker
            const float limit = Behind + (InFront - Behind) * (1.0f - std::cos(turned)) * 0.5f + (hidden ? Margin : 0.0f);
            return hidden = x * x + y * y + z * z < limit * limit;
        }
    };

    // What the camera asks of the game's input while the player's character updates
    struct Input
    {
        // The controls give this frame's turn in radians and the direction of the stick as it is
        bool sampling = false;
        float time = 0.0f;
        bool mouseMoved = false;
        bool stickSteers = false;
        // The controls steer the character instead: his own forward and left, and no turning on the spot
        bool steering = false;
        float forward = 0.0f, left = 0.0f;
    };
    inline Input input;

    struct Frame
    {
        float time;
        float yaw;              // the turn of the view
        float right, ahead;     // where he is steered, relative to the view
        bool face;              // he has to face the view now
        bool stick;             // steered with the stick, the view left alone
        bool airborne;
        bool helpless;          // dying: he doesn't turn
    };

    struct State
    {
        float view = 0.0f;
        float body = 0.0f;
        float facing = 0.0f;    // time left
        float follow = 0.0f;
        float turned = 0.0f;    // the turn given to him in this frame
        bool free = false;

        void Reset(float bodyYaw)
        {
            view = body = bodyYaw;
            facing = follow = turned = 0.0f;
            free = false;
        }

        // Before the character updates. Returns how far he turns in this frame.
        float Update(const Frame& frame, float bodyYaw)
        {
            // Turned by something else, such as a moving floor: the view turns with him
            view += Wrap(bodyYaw - body);
            body = bodyYaw;

            const float tilt = std::min(std::sqrt(frame.right * frame.right + frame.ahead * frame.ahead), 1.0f);
            const float wanted = frame.stick && tilt > 0.0f && !frame.face && facing <= 0.0f ? FollowSpeed * tilt * frame.right / std::max(std::abs(frame.right) + std::abs(frame.ahead), 1.0f) : 0.0f;
            follow += (wanted - follow) * Approach(6.0f, frame.time);
            if (!frame.stick)
                follow = 0.0f;
            view = Wrap(view + frame.yaw + follow * frame.time);

            facing = frame.face ? FacingTime : std::max(facing - frame.time, 0.0f);
            free = facing <= 0.0f || frame.helpless;
            turned = 0.0f;
            if (frame.helpless)
                return turned;
            if (!free)
                return turned = Wrap(view - body);

            float turn = 0.0f;
            input.forward = input.left = 0.0f;
            if (tilt > 0.0f)
            {
                float rest = Wrap(view + std::atan2(frame.right, frame.ahead) - body);
                if (frame.airborne)
                {
                    input.forward = tilt * std::cos(rest);
                    input.left = -tilt * std::sin(rest);
                }
                else
                {
                    const float limit = 11.0f * frame.time;
                    turn = std::clamp(rest * Approach(14.0f, frame.time), -limit, limit);
                    input.forward = tilt;
                }
            }
            return turned = turn;
        }

        // After the character updated. Returns how far the view is turned away from him.
        float Finish(float bodyYaw)
        {
            // A script turned him in between, such as at the start of a level: the view turns with him. A turn he
            // couldn't make, such as at a wall, leaves the view alone.
            const float rest = Wrap(bodyYaw - body - turned);
            if (std::abs(rest) > std::abs(turned) + 0.01f)
                view = Wrap(view + rest);
            turned = 0.0f;
            body = bodyYaw;
            if (!free)
                view = body;
            return free ? Wrap(view - body) : 0.0f;
        }
    };
}
