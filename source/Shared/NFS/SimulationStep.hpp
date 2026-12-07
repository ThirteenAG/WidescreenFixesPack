#pragma once
#include <algorithm>
#include <cmath>

// Simulation steps of the Need for Speed games that simulate in fixed steps. The frame time is never a whole number
// of fixed steps: the frame rate is set by the display or a limiter with its own clock, so now and then a frame got
// no step or one too many, and the car and the camera stopped or jumped although the frames were shown evenly.
// Here every frame gets the steps that are closest to the nominal step time, and their length is set so that together
// they cover the frame's time exactly.
namespace WFPSimulationStep
{
    // The games run at most this many steps in a frame
    inline constexpr int MaxSteps = 8;

    // The frame time is measured when the game starts a frame, which varies more than the time the frame is shown.
    // The game advances by the average frame time instead, with the difference to real time worked in slowly, and at
    // once when it grows over two frames.
    class FrameClock
    {
        float average{ 0.0f };
        float lag{ 0.0f };

    public:
        float Advance(float elapsed)
        {
            if (average <= 0.0f || elapsed > average * 3.0f || elapsed < average / 3.0f)
            {
                // First frame, a hitch or a frame rate change: real time as it is
                average = elapsed;
                float advance = std::max(elapsed + lag, 0.0f);
                lag += elapsed - advance;
                return advance;
            }

            average += (elapsed - average) * 0.05f;
            float advance = average + lag * 0.05f;
            if (std::abs(lag + elapsed - advance) > average * 2.0f)
                advance = std::max(elapsed + lag, 0.0f);
            lag += elapsed - advance;
            return advance;
        }

        // How far the time given out is behind real time
        float Lag() const { return lag; }

        // The games pass the frame time to their main loop in 1/65536 ms
        int AdvanceTicker(int elapsed)
        {
            constexpr float TickerRate = 65536.0f * 1000.0f;
            return static_cast<int>(std::lround(Advance(static_cast<float>(elapsed) / TickerRate) * TickerRate));
        }
    };

    // The step length for the time that is due. The game runs a step for every whole step length in it; the steps are
    // a little shorter than the time divided by their number, so that rounding can't take one away. What is left over
    // stays in the game's time bank.
    inline float Length(float due, float nominal)
    {
        // Too short for a step: the game keeps the time for the next frame
        if (due < nominal * 0.5f)
            return nominal;

        // Steps longer than the games' own 1/60 s aren't taken, unless the frame rate limit asks for them
        float longest = std::max(nominal, 1.0f / 60.0f) * 1.1f;
        int steps = std::max(static_cast<int>(std::lround(due / nominal)), static_cast<int>(std::ceil(due / longest)));
        steps = std::clamp(steps, 1, MaxSteps);

        // After a long hitch the game drops the rest
        return std::min(due / (static_cast<float>(steps) + 0.001f), longest);
    }
}
