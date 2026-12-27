module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>
#include <charconv>
#include <chrono>
#include <numbers>
#include <shared_mutex>
#include <unordered_map>

export module FrameRate;

import ComVars;
import Camera;
import Characters;

// Above 30 frames per second the game shows its frames between the 30 Hz physics ticks. A few things weren't made
// for that, and are fixed here, together with the frame rate unlock and limit.

namespace
{
    std::atomic<int> RequestedFrameRateLimit{ 0 };

    bool AboveThirtyFps()
    {
        float dt = fb::GameTimer::frameDeltaTime;
        return dt > 0.0f && dt < 1.0f / 32.0f;
    }

    // The terrain texture tree stores its fade age in four bits per tile. Keep the original 30 Hz age units
    // while carrying fractional steps between draws of the same tree.
    struct TerrainFadeClock
    {
        std::chrono::steady_clock::time_point previousDraw{};
        double remainder = 0.0;

        uint32_t Advance(std::chrono::steady_clock::time_point now)
        {
            const auto elapsed = std::chrono::duration<double>(now - previousDraw).count();
            if (previousDraw == std::chrono::steady_clock::time_point{} || elapsed > 0.1)
            {
                previousDraw = now;
                remainder = 0.0;
                return 1;
            }

            previousDraw = now;
            const auto age = remainder + elapsed * 30.0;
            const auto steps = static_cast<uint32_t>(age + 0.000001);
            remainder = std::max(age - steps, 0.0);
            return steps;
        }
    };

    thread_local uint32_t TerrainFadeSteps = 1;
    constexpr uint32_t TerrainFadeQueueScale = 4;

    void AdvanceTerrainFades(uintptr_t tree)
    {
        static std::mutex mutex;
        static std::unordered_map<uintptr_t, TerrainFadeClock> clocks;
        static std::chrono::steady_clock::time_point lastPrune{};
        const std::lock_guard lock(mutex);
        const auto now = std::chrono::steady_clock::now();
        if (now - lastPrune > std::chrono::seconds(2))
        {
            std::erase_if(clocks, [now](const auto& entry)
            {
                return now - entry.second.previousDraw > std::chrono::seconds(2);
            });
            lastPrune = now;
        }
        TerrainFadeSteps = clocks[tree].Advance(now);
    }

    // Snow spray, drift smoke and dirt dust inherit part of the speed of what emits them. The particle update takes
    // that speed from how far the emitter moved since its last position, divided by the frame time. The emitters move
    // on the physics ticks only, so above 30 frames per second a tick's movement is divided by a part of the tick: the
    // particles get several times the car's speed, fly ahead of it and fill the screen (issue #2063). The movement is
    // divided by the time since the emitter moved before instead, which is the frame time at 30 frames per second.
    struct EmitterMotion
    {
        float position[3] = {};
        float sinceMove = 0.0f;     // the time since the position changed
        float interval = 0.0f;      // the time between the last two changes
        uint32_t seenFrame = 0;
    };
    std::unordered_map<uintptr_t, EmitterMotion> EmitterMotions;   // by the emitter's address
    std::mutex EmitterMotionsMutex;                                 // the particles are updated on several threads
    uint32_t EmitterFrame = 0;

    // emitter +0x30: its position, +0xB0: its position before the last move
    float EmitterMoveTime(uintptr_t emitter, float dt)
    {
        auto position = (const float*)(emitter + 0x30);
        std::lock_guard lock(EmitterMotionsMutex);
        auto [it, added] = EmitterMotions.try_emplace(emitter);
        auto& motion = it->second;
        motion.seenFrame = EmitterFrame;
        if (added || memcmp(motion.position, position, sizeof(motion.position)) != 0)
        {
            memcpy(motion.position, position, sizeof(motion.position));
            motion.interval = added ? dt : std::min(motion.sinceMove + dt, 0.1f);
            motion.sinceMove = 0.0f;
        }
        else
            motion.sinceMove += dt;
        return std::max(motion.interval, dt);
    }

    void PruneEmitterMotions()
    {
        std::lock_guard lock(EmitterMotionsMutex);
        if (++EmitterFrame % 256 != 0)
            return;
        std::erase_if(EmitterMotions, [](const auto& entry) { return EmitterFrame - entry.second.seenFrame > 256; });
    }

    // Rotation matrix (rows right, up, forward) to a quaternion and back
    void ToQuaternion(const float* m, float* q)
    {
        float trace = m[0] + m[5] + m[10];
        if (trace > 0.0f)
        {
            float s = std::sqrt(trace + 1.0f) * 2.0f;
            q[3] = 0.25f * s; q[0] = (m[6] - m[9]) / s; q[1] = (m[8] - m[2]) / s; q[2] = (m[1] - m[4]) / s;
        }
        else if (m[0] > m[5] && m[0] > m[10])
        {
            float s = std::sqrt(1.0f + m[0] - m[5] - m[10]) * 2.0f;
            q[3] = (m[6] - m[9]) / s; q[0] = 0.25f * s; q[1] = (m[4] + m[1]) / s; q[2] = (m[8] + m[2]) / s;
        }
        else if (m[5] > m[10])
        {
            float s = std::sqrt(1.0f + m[5] - m[0] - m[10]) * 2.0f;
            q[3] = (m[8] - m[2]) / s; q[0] = (m[4] + m[1]) / s; q[1] = 0.25f * s; q[2] = (m[9] + m[6]) / s;
        }
        else
        {
            float s = std::sqrt(1.0f + m[10] - m[0] - m[5]) * 2.0f;
            q[3] = (m[1] - m[4]) / s; q[0] = (m[8] + m[2]) / s; q[1] = (m[9] + m[6]) / s; q[2] = 0.25f * s;
        }
    }

    void FromQuaternion(const float* q, float* m)
    {
        float x = q[0], y = q[1], z = q[2], w = q[3];
        m[0] = 1 - 2 * (y * y + z * z); m[1] = 2 * (x * y + z * w);     m[2] = 2 * (x * z - y * w);
        m[4] = 2 * (x * y - z * w);     m[5] = 1 - 2 * (x * x + z * z); m[6] = 2 * (y * z + x * w);
        m[8] = 2 * (x * z + y * w);     m[9] = 2 * (y * z - x * w);     m[10] = 1 - 2 * (x * x + y * y);
    }

    // A transform between two others: positions in a line, rotations along the shorter way
    void BlendTransform(const float* a, const float* b, float f, float* out)
    {
        float qa[4], qb[4], q[4];
        ToQuaternion(a, qa);
        ToQuaternion(b, qb);
        float sign = (qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3]) < 0.0f ? -1.0f : 1.0f;
        float length = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            q[i] = qa[i] * sign + (qb[i] - qa[i] * sign) * f;
            length += q[i] * q[i];
        }
        length = std::sqrt(length);
        for (int i = 0; i < 4; ++i)
            q[i] /= length;
        FromQuaternion(q, out);
        out[3] = out[7] = out[11] = 0.0f;
        for (int i = 12; i < 15; ++i)
            out[i] = a[i] + (b[i] - a[i]) * f;
        out[15] = 1.0f;
    }

    using Transform = std::array<float, 16>;

    float Distance(const float* a, const float* b)
    {
        return std::hypot(a[12] - b[12], a[13] - b[13], a[14] - b[14]);
    }

    // A transform in the space of another one, and back. The other one's axes have a length of 1.
    void ToSpace(const float* a, const float* space, float* out)
    {
        for (int row = 0; row < 16; row += 4)
        {
            float v[3] = { a[row], a[row + 1], a[row + 2] };
            for (int i = 0; row == 12 && i < 3; ++i)
                v[i] -= space[12 + i];
            for (int i = 0; i < 3; ++i)
                out[row + i] = v[0] * space[4 * i] + v[1] * space[4 * i + 1] + v[2] * space[4 * i + 2];
            out[row + 3] = row == 12 ? 1.0f : 0.0f;
        }
    }

    void FromSpace(const float* a, const float* space, float* out)
    {
        for (int row = 0; row < 16; row += 4)
        {
            for (int i = 0; i < 3; ++i)
                out[row + i] = a[row] * space[i] + a[row + 1] * space[4 + i] + a[row + 2] * space[8 + i] + (row == 12 ? space[12 + i] : 0.0f);
            out[row + 3] = row == 12 ? 1.0f : 0.0f;
        }
    }

    // The camera of a race, which 1.0 places on the ticks only, and the player's car
    struct RaceCamera
    {
        uintptr_t car = 0;                  // the player's
        Transform carPlace{};               // as drawn in the frame being made
        Transform carTickPlace{};           // at the end of the last tick
        Transform previous{}, current{};    // the camera in the car's space at the last two ticks
        std::array<float, 4> previousLens{};    // its field of view, the picture's centre and the focus distance at them
        std::array<float, 4> currentLens{};
        float alpha = 0.0f;                 // where the frame is between them
        uint32_t tick = 0;                  // the ticks so far
        uint32_t carTick = 0;               // the tick the player was last seen in the car
        uint32_t cameraTick = 0;            // the tick of the current place
        uint32_t lensTick = 0;              // and of the current lens
        bool placed = false;                // the car's place is known
        bool known = false;                 // the camera's places are known
        bool cut = false;                   // the camera's last two places don't belong together
    };
    RaceCamera Race;

    // Cutscene ticks simulated to their end, as at 30 frames per second, with the frames drawn between them
    struct WholeTicks
    {
        bool active = false;                // the current ticks are simulated to their end
        bool inTick = false;                // the simulation of such a tick is running
        bool first = false;                 // it's the first one after driving
        float alpha = 1.0f;                 // the place between the ticks of the frame with the ticks
        float frameAlpha = 1.0f;            // the place between the ticks of the frame being made
        uint32_t tick = 0;                  // the ticks simulated to their end
    };
    WholeTicks Cutscene;

    // What a scene's sequence takes its time from instead of the ticks
    struct SequenceClock
    {
        float time = 0.0f;          // in seconds, at the last tick
        float place = 0.0f;         // the frame's place between the ticks then
        float reference = 0.0f;     // the place the time is kept at
        uint32_t followed = 0;      // the ticks it has gone by the frames' places
        uint32_t seen = 0;
    };
    std::unordered_map<uintptr_t, SequenceClock> SequenceClocks;

    uint32_t SimulationTick = 0;            // the ticks simulated, in cutscenes and outside them
    float FramePlace = 1.0f;                // the place between the ticks of the frame being made
    bool DrivingTick = false;               // the player was driving at the last tick

    // A light's place as given at its last two ticks
    struct LightTicks
    {
        Transform previous{}, current{};
        uint32_t tick = 0;          // the tick of the current place
        uint32_t seen = 0;          // the tick it was last placed in
        uint32_t calls = 0;         // placed in the frames of that tick
        uint32_t moves = 0;         // moved in the frames of that tick
        bool tickOnly = false;      // moves on the ticks only
    };
    std::unordered_map<uintptr_t, LightTicks> LightPoses;

    // A vehicle's places at its last two ticks
    struct VehicleTicks
    {
        Transform previous{}, current{};
        uint32_t tick = 0;          // the tick of the current pose
        uint32_t seen = 0;
    };
    std::unordered_map<uintptr_t, VehicleTicks> VehiclePoses;
    uint32_t VehicleFrame = 0;

}

export void ApplyFrameRateLimit(bool loading)
{
    static std::optional<float> originalLimit;

    int limit = loading ? 0 : RequestedFrameRateLimit.load();
    if (limit == 0 && !originalLimit)
        return;

    auto nativeLimit = fb::Settings::Field<float>("GameTimeSettings", "MaxVariableFps");
    if (!nativeLimit)
        return;
    if (limit == 0)
    {
        *nativeLimit = *originalLimit;
        originalLimit.reset();
        return;
    }

    if (!originalLimit)
        originalLimit = *nativeLimit;

    static uint32_t refreshRate = 60;
    static HMONITOR refreshMonitor = nullptr;
    static ULONGLONG refreshCheckedAt = 0;
    if (limit < 0)
    {
        const auto window = hWnd.get();
        const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        const auto now = GetTickCount64();
        if (monitor != refreshMonitor || !refreshCheckedAt || now - refreshCheckedAt >= 2000)
        {
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (monitor && GetMonitorInfoW(monitor, &info) &&
                EnumDisplaySettingsExW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode, 0) &&
                mode.dmDisplayFrequency > 1)
                refreshRate = mode.dmDisplayFrequency;
            else
                refreshRate = GetDesktopRefreshRate();
            refreshMonitor = monitor;
            refreshCheckedAt = now;
        }
        limit = static_cast<int>(refreshRate);
    }
    limit = std::clamp(limit, 30, 1000);

    // The game's own limiter paces the frames. It keeps the game's background work going while it waits; frames
    // paced outside it give physics debris less simulated time, and the pieces of a broken barrier stop flying early.
    *nativeLimit = static_cast<float>(limit);
}

class FrameRate
{
public:
    FrameRate()
    {
        WFP::onInitEvent() += []()
        {
            const auto refreshFrameRateLimit = []()
            {
                static std::mutex mutex;
                const std::lock_guard lock(mutex);
                const auto value = FixSettings().Get("MAIN.FPSLimit");
                int limit = 0;
                std::from_chars(value.data(), value.data() + value.size(), limit);
                RequestedFrameRateLimit.store(limit);
            };
            FixSettings().OnChange("MAIN.FPSLimit", refreshFrameRateLimit);
            refreshFrameRateLimit();

            static bool bUnlockFrameRate = FixSettings().Int("FRAMERATE.UnlockFrameRate") != 0;
            static bool bUnlockCutscenes = FixSettings().Int("FRAMERATE.UnlockCutscenes") != 0;
            LoadScreen::bEnabled = bUnlockFrameRate;
            FramePacing::bEnabled = bUnlockFrameRate;
            if (bUnlockFrameRate)
            {
                // Right after the render thread's call to Present
                auto present = hook::pattern("57 ? ? 52 51 50 8B 47");
                static auto PresentedHook = safetyhook::create_mid(present.get_first(0xB), [](SafetyHookContext& regs)
                {
                    FramePacing::Presented();
                });

                auto fadeQueue = hook::pattern("8B 96 B4 00 00 00 8B 86 B8 00 00 00 8D 5C 42 02 3B D3");
                // The native ring is sized for one age step per terrain update. Let it hold four
                // updates per step, with room for the additional dirty tiles in the companion list.
                auto fadeQueueSize = hook::pattern("D1 EA 0B C2 8B C8 8D 6C 00 02 6A 02 89 8E B8 00 00 00");
                static auto TerrainFadeQueueSizeHook = safetyhook::create_mid(fadeQueueSize.get_first(4), [](SafetyHookContext& regs)
                {
                    regs.eax = (regs.eax + 1) * TerrainFadeQueueScale - 1;
                });
                auto dirtyListSize = hook::pattern("8D 0C 49 C1 E9 03 C1 E0 06 03 C1 6A 10 8D 14 00 89 86 D8 00 00 00");
                static auto TerrainDirtyListSizeHook = safetyhook::create_mid(dirtyListSize.get_first(11), [](SafetyHookContext& regs)
                {
                    regs.eax += *reinterpret_cast<const uint32_t*>(regs.esi + 0xB8) + 1;
                });

                auto fadeEnqueue = hook::pattern("8B 46 08 2B 87 A0 00 00 00 8B 8F BC 00 00 00 8B 97 B4 00 00 00 C1 F8 04 66 89 04 4A 8B 87 BC 00 00 00");
                static auto TerrainFadeEnqueueHook = safetyhook::create_mid(fadeEnqueue.get_first(21), [](SafetyHookContext& regs)
                {
                    const auto oldIndex = reinterpret_cast<const uint16_t*>(regs.edx)[regs.ecx];
                    if (oldIndex == 0xFFFF || oldIndex == (regs.eax >> 4))
                        return;

                    const auto tree = regs.edi;
                    const auto tile = *reinterpret_cast<const uintptr_t*>(tree + 0xA0) + 16 * oldIndex;
                    auto& flags = *reinterpret_cast<uint16_t*>(tile + 2);
                    const auto maximum = std::min(*reinterpret_cast<const uint32_t*>(tree + 0xC0), 15u);
                    if (uint32_t(flags >> 12) >= maximum || (flags & 0x100) || *reinterpret_cast<const uint8_t*>(tile + 0xA) == 0xFF)
                        return;

                    // A burst of uploads can still wrap the ring. Publish the final blend before
                    // replacing its slot so a resident tile cannot retain partial alpha indefinitely.
                    flags = static_cast<uint16_t>((flags & 0xFFF) | (maximum << 12));
                    auto& dirtyCount = *reinterpret_cast<uint32_t*>(tree + 0xD4);
                    auto* dirtyTiles = *reinterpret_cast<uint16_t**>(tree + 0xD0);
                    dirtyTiles[dirtyCount++] = oldIndex;
                });

                static auto TerrainFadeQueueHook = safetyhook::create_mid(fadeQueue.get_first(), [](SafetyHookContext& regs)
                {
                    AdvanceTerrainFades(regs.esi);
                });

                auto fadeStep = hook::pattern("81 E5 00 F0 00 00 81 C5 00 10 00 00 81 E1 FF 0F 00 00 33 E9 66 89 68 02");
                static auto TerrainFadeStepHook = safetyhook::create_mid(fadeStep.get_first(6), [](SafetyHookContext& regs)
                {
                    const auto maximum = std::min(*reinterpret_cast<const uint32_t*>(regs.esi + 0xC0), 15u);
                    const auto age = std::min((regs.ebp >> 12) + TerrainFadeSteps, maximum);
                    regs.ebp = (age << 12) - 0x1000u; // The next native instruction advances one unit.
                });
            }

            // The game forces VSync on in load screens and in some states of a race, which also turns off the frames
            // between the physics ticks, so the game stays at 30 frames per second even with VSync off in its options.
            // Load screens get no VSync, everything else the player's VSync setting. Only in 1.1, 1.0 has no such code.
            if (bUnlockFrameRate)
            {
                auto pattern = hook::pattern("C6 05 ? ? ? ? 01 C6 05 ? ? ? ? 01 E9 ? ? ? ? C6 44 24 ? 01");
                if (!pattern.empty()) // 1.1
                {
                    static auto vsync = *pattern.get_first<uint8_t*>(2);
                    static auto reloadSetting = *pattern.get_first<uint8_t*>(9);
                    static auto ApplyVSyncHook = safetyhook::create_mid(injector::GetBranchDestination(pattern.get_first(14)).as_int(), [](SafetyHookContext& regs)
                    {
                        if (LoadScreen::IsActive())
                        {
                            *vsync = 0;
                            *reloadSetting = 1;
                        }
                        // Cutscenes and quick-time events keep the game's own handling, 30 frames per second without
                        // frames between the ticks, unless they're unlocked as well
                        else if ((bUnlockCutscenes || !fb::Vehicle::InRaceWithoutControl()) && fb::g_profileOptionsManager.get())
                        {
                            // The player's own VSync setting instead of the forced one
                            *vsync = fb::ProfileOptions::getInt(fb::g_profileOptionsManager + 0x14, "VSyncEnabled", 1) != 0;
                        }
                    });
                }
                else // 1.0 uses the interpolation setting directly to select variable frame pacing.
                {
                    auto olderLayout = hook::pattern("80 B8 A8 00 00 00 00 75 ? A1 ? ? ? ? 80 78 40 00");
                    static auto ApplyInterpolationHook = safetyhook::create_mid(olderLayout.get_first(), [](SafetyHookContext& regs)
                    {
                        auto& interpolate = *reinterpret_cast<bool*>(regs.eax + 0xA8);
                        if (LoadScreen::IsActive())
                            interpolate = true;
                        else if (fb::g_profileOptionsManager.get())
                        {
                            const bool vsync = fb::ProfileOptions::getInt(fb::g_profileOptionsManager + 0x14, "VSyncEnabled", 1) != 0;
                            interpolate = !vsync && (bUnlockCutscenes || !fb::Vehicle::InRaceWithoutControl());
                        }
                    });
                }
            }

            // The frame's place between the ticks comes from the frame times added up since the last tick, divided by
            // the tick's length. In slow motion the tick's length is in game time, a fraction of the real 1/30 s
            // between the ticks, while the frame times are real: the place reaches the end of the tick on the first
            // frame after it, and everything stops until the next tick, so slow motion plays at 30 frames per second.
            // The frame times are scaled to game time as well.
            if (bUnlockFrameRate)
            {
                auto pattern = hook::pattern("0F 28 D0 0F 5A C0 0F 5A C9 F2 0F 58 C1 66 0F 5A C0 F3 0F 11 86 A0 01 00 00");
                static auto SlowMotionPlaceHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
                {
                    float timeScale = *(float*)(regs.ebx + 0x1C);   // the update's time scale
                    if (timeScale > 0.0f)
                        regs.xmm1.f32[0] *= timeScale;              // the frame time
                });
            }

            // Between the ticks the game makes each frame at least as long as its average frame with a tick, and waits
            // for that again when no tick came. The frames with a tick are measured with that wait included, so the
            // average keeps itself at 8-13 ms and holds the pause menu at 50-100 frames per second whatever the limit.
            // The frame limit paces the frames instead.
            if (bUnlockFrameRate)
            {
                auto pattern = hook::pattern("F2 0F 10 86 98 02 00 00 8B CE F2 0F 11 44 24 30 E8");
                static auto FrameEvenWaitHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
                {
                    regs.xmm0.f64[0] = 0.0;
                });
            }

            // The sections of the world are loaded around one place. When that place jumps by more than 400 m, the game
            // leaves out one update, in case it jumps back, as at the start of some scenes, where it's the race's start for
            // a moment. At 30 frames per second an update takes long enough for that. Above it the next update comes within
            // a few milliseconds, all sections around the scene are unloaded, and the scene plays in an empty world until
            // they're loaded again. A jump only counts once it has lasted as long as an update at 30 frames per second.
            if (bUnlockFrameRate)
            {
                auto pattern = hook::pattern("8B 08 89 8B 70 01 00 00 8B 50 04 89 93 74 01 00 00 32 C0 5F 5E 5B 8B E5 5D C2 0C 00");
                static const auto placeOffset = *pattern.get_first<uint32_t>(4);
                // Only the update that has found a jump comes here: it keeps the new place as the one to compare with and
                // leaves out the update. Updates without a jump take another way.
                static auto StreamingJumpHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    using namespace std::chrono;
                    // since: when the jump to x, z was first found. A place that has gone back in between leaves the last
                    // jump unfinished; a second later it counts as a new one.
                    static float x = 0.0f, z = 0.0f;
                    static steady_clock::time_point since{};
                    static bool jumped = false;
                    const auto* place = reinterpret_cast<const float*>(regs.eax);
                    const auto now = steady_clock::now();
                    if (!jumped || std::fabs(place[0] - x) > 400.0f || std::fabs(place[1] - z) > 400.0f || now - since > 1s)
                    {
                        since = now;
                        jumped = true;
                    }
                    x = place[0];
                    z = place[1];
                    if (now - since < duration<float>(1.0f / 30.0f))
                        regs.eax = regs.ebx + placeOffset;      // the place it's loaded around already
                    else
                        jumped = false;
                });
            }

            // The engine sound's pitch glides to each new value. Above 30 frames per second a new value comes before
            // the glide moves, the glide starts over and the pitch stays where it was, so the engine sounds stuck at one
            // tone. Then the glide carries on to the new value instead of starting over.
            auto pattern = hook::pattern("D9 83 C8 01 00 00 F3 0F 11 8B CC 01 00 00 D9 9B C0 01 00 00");
            static auto skip = (uintptr_t)pattern.get_first(14);
            static auto PitchGlideHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
            {
                if (AboveThirtyFps())
                    regs.eip = skip;
            });

            // A car is drawn between its last two physics poses. When the game moves it somewhere else at once, as at
            // the start of a race's ending scene, the drawn car is on the way between both places for a tick, and the
            // ending scene places its camera relative to the drawn car in that tick: the whole scene is filmed from the
            // side of the road or under it. A gap wider than any car covers in a tick takes the physics pose at once.
            if (bUnlockFrameRate)
            {
                auto vehicleTransform = hook::pattern("55 8B EC 83 E4 F0 83 EC 28 56 B8 01 00 00 00 57 8B F9 84 05 ? ? ? ? 75 06 09 05 ? ? ? ? 8B 8F ? ? 00 00 8B 01 8B 50 08 FF D2 8B F0 8D 47 70");
                static const auto getVehicleTransform = reinterpret_cast<uintptr_t>(vehicleTransform.get_first());
                static const auto bodyOffset = *vehicleTransform.get_first<uint32_t>(34);
                auto pull = hook::pattern("8B 86 ? ? 00 00 85 C0 74 ? 8B 88 E0 00 00 00 8B 01 8B 50 0C FF D2 50 8B CE E8");
                static const auto sourceOffset = *pull.get_first<uint32_t>(2);

                // With a cutscene's ticks simulated to their end a vehicle stays where the last tick put it until the next
                // one. It's drawn between its places at the last two instead. drawn: where the game draws it now, place:
                // where the last tick put it
                static constexpr auto PlaceVehicle = [](uintptr_t vehicle, const float* drawn, const float* place) -> const float*
                {
                    if (!SimulationTick)
                        return drawn;
                    static std::mutex mutex;
                    const std::lock_guard lock(mutex);
                    if (++VehicleFrame % 1024 == 0)
                        std::erase_if(VehiclePoses, [](const auto& entry) { return VehicleFrame - entry.second.seen > 1024; });
                    auto [it, added] = VehiclePoses.try_emplace(vehicle);
                    auto& poses = it->second;
                    poses.seen = VehicleFrame;
                    const auto tick = SimulationTick;
                    const bool follows = !added && tick - poses.tick == 1, newTick = added || poses.tick != tick;
                    // The first tick of a cutscene carries on from where the car was last drawn, like the camera. A scene
                    // can place a car more than once in a tick, or leave it where it is.
                    if (Cutscene.active && follows)
                        poses.previous = poses.current;
                    std::copy_n(Cutscene.active ? place : drawn, 16, poses.current.begin());
                    if (Cutscene.active && newTick && !follows)
                        poses.previous = poses.current;
                    poses.tick = tick;
                    const float alpha = Cutscene.frameAlpha;
                    if (!Cutscene.active || Cutscene.inTick || !(alpha >= 0.0f && alpha < 1.0f) ||
                        Distance(poses.previous.data(), poses.current.data()) > 15.0f)
                        return drawn;
                    static thread_local Transform between{};
                    BlendTransform(poses.previous.data(), poses.current.data(), alpha, between.data());
                    // The fourth column isn't part of the place. The game keeps other values of the car there, which the
                    // drawing reads back; without them a car can be drawn with its plainest model.
                    for (int i = 3; i < 16; i += 4)
                        between[i] = drawn[i];
                    return between.data();
                };

                static auto VehicleTransformHook = safetyhook::create_mid(pull.get_first(23), [](SafetyHookContext& regs)
                {
                    // The car's source entity, its component that gives the transform from the physics body
                    const auto source = *reinterpret_cast<const uintptr_t*>(regs.esi + sourceOffset);
                    const auto component = *reinterpret_cast<const uintptr_t*>(source + 0xE0);
                    const auto drawn = reinterpret_cast<const float*>(regs.eax);
                    if ((*reinterpret_cast<const uintptr_t* const*>(component))[3] != getVehicleTransform)
                    {
                        // A car that a scene drives
                        regs.eax = reinterpret_cast<uintptr_t>(PlaceVehicle(regs.esi, drawn, drawn));
                        return;
                    }
                    const auto holder = *reinterpret_cast<const uintptr_t*>(component + bodyOffset);
                    const auto body = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>((*reinterpret_cast<const uintptr_t* const*>(holder))[2])(holder);
                    if (!body)
                        return;
                    const auto physics = reinterpret_cast<const float*(__thiscall*)(uintptr_t)>((*reinterpret_cast<const uintptr_t* const*>(body))[14])(body);
                    const float x = drawn[12] - physics[12], y = drawn[13] - physics[13], z = drawn[14] - physics[14];
                    if (x * x + y * y + z * z > 15.0f * 15.0f)
                    {
                        static thread_local std::array<float, 16> moved{};
                        std::copy_n(physics, moved.size(), moved.begin());
                        regs.eax = reinterpret_cast<uintptr_t>(moved.data());
                    }
                    if (regs.esi == Race.car)
                    {
                        std::copy_n(reinterpret_cast<const float*>(regs.eax), 16, Race.carPlace.begin());
                        std::copy_n(physics, 16, Race.carTickPlace.begin());
                        Race.placed = true;
                    }

                    regs.eax = reinterpret_cast<uintptr_t>(PlaceVehicle(regs.esi, reinterpret_cast<const float*>(regs.eax), physics));
                });

                // A vehicle that a scene moves itself (the police helicopter over Chicago) takes its place elsewhere
                auto scripted = hook::pattern("8B 88 80 02 00 00 8B 01 8B 50 0C FF D2 50 8B CE E8");
                static auto ScriptedVehicleHook = safetyhook::create_mid(scripted.get_first(13), [](SafetyHookContext& regs)
                {
                    const auto drawn = reinterpret_cast<const float*>(regs.eax);
                    regs.eax = reinterpret_cast<uintptr_t>(PlaceVehicle(regs.esi, drawn, drawn));
                });
            }

            // A car's wheels are drawn between their last two ticks in height and steering, but their turn is the one of
            // the last tick, so the wheels of the player's car spin at 30 frames per second.
            if (bUnlockFrameRate)
            {
                auto pattern = hook::pattern("0F 28 86 A0 00 00 00 0F 29 44 24 ? F3 0F 10 47 40");
                static auto WheelTurnHook = safetyhook::create_mid(pattern.get_first(7), [](SafetyHookContext& regs)
                {
                    const auto previous = reinterpret_cast<const float*>(regs.edi), current = reinterpret_cast<const float*>(regs.ebx);
                    const int axis = *reinterpret_cast<const int*>(regs.esi + 0x200);
                    const float alpha = *reinterpret_cast<const float*>(regs.ebp + 0x14);

                    // +0x30: the turn as a quaternion, +0x48: the speed in radians per second
                    constexpr float circle = 2.0f * std::numbers::pi_v<float>;
                    const float from = 2.0f * std::atan2(previous[12 + axis], previous[15]);
                    const float to = 2.0f * std::atan2(current[12 + axis], current[15]);
                    if (from == to)
                        return;

                    // A fast wheel turns more than half a circle in a tick; its speed tells how far it went
                    float turn = to - from;
                    turn += circle * std::round((current[18] * fb::GameTimer::actualDeltaTime - turn) / circle);

                    const float half = (from + turn * alpha) * 0.5f;
                    regs.xmm0.f32[0] = regs.xmm0.f32[1] = regs.xmm0.f32[2] = 0.0f;
                    regs.xmm0.f32[axis] = std::sin(half);
                    regs.xmm0.f32[3] = std::cos(half);
                });
            }

            if (bUnlockFrameRate && bUnlockCutscenes)
            {
                struct CameraState
                {
                    std::vector<uintptr_t> cuts;
                    uintptr_t activeCamera = 0;
                    uint64_t tick = 0, fovTick = 0, lastCutTick = 0;
                    float previousFov = 0.0f, currentFov = 0.0f;
                    float displayFov = 0.0f;
                    float alpha = 1.0f;
                    bool cinebot = false, blend = false, snapCut = false;
                    uintptr_t manager = 0;              // +0xEF0: the camera's pose at the last tick, +0xF30: the one before
                    std::array<float, 3> move{};        // the camera's way in the last tick
                    float turn = 0.0f;                  // and its turn, in radians
                    Transform drawn{};                  // as last drawn in the race
                    bool moveKnown = false;
                    uint64_t moveTick = 0;
                    uint64_t cutTick = ~0ull;           // a tick drawn at its end, because it starts another shot

                    // Whether the last tick cut to another shot. A camera that plays an animation has cuts in the
                    // animation, without the native flag: it's in the next shot from one tick to the next.
                    bool CutInTick()
                    {
                        const auto current = reinterpret_cast<const float*>(manager + 0xEF0), previous = reinterpret_cast<const float*>(manager + 0xF30);
                        const std::array<float, 3> way{ current[12] - previous[12], current[13] - previous[13], current[14] - previous[14] };
                        const float angle = std::acos(std::clamp(current[8] * previous[8] + current[9] * previous[9] + current[10] * previous[10], -1.0f, 1.0f));
                        // Cinebot can publish the new shot a tick late. Once the camera has jumped and both
                        // endpoints belong to the new shot, resume blending the whole scene together.
                        const auto changedShot = [](const auto& delta, float angle)
                        {
                            return angle > 0.35f || std::hypot(delta[0], delta[1], delta[2]) > 1.5f;
                        };
                        const bool waiting = snapCut && tick - lastCutTick == 1 &&
                            (moveTick != lastCutTick || !changedShot(move, turn) || changedShot(way, angle));
                        const bool native = std::ranges::find(cuts, activeCamera) != cuts.end() || waiting;
                        const bool jump = !native && moveKnown && tick - moveTick == 1 &&
                            (angle > 0.35f + 3.0f * turn || std::hypot(way[0] - move[0], way[1] - move[1], way[2] - move[2]) > 1.5f);
                        move = way;
                        turn = angle;
                        moveKnown = !native && !jump && !Cutscene.first;    // that tick also makes up for the last one in the race
                        moveTick = tick;
                        return native || jump;
                    }
                };
                static CameraState state;

                // A tick of the simulation is given the frame's place between the ticks. The entities' updates in the
                // tick place them at that place between their last two physics poses, as the frame is drawn, and the
                // scene's camera and characters are placed against them there. The frames between the ticks then carry
                // on from those places as if they were the ticks' own: the camera and the characters of a scene in a car
                // stay behind the car by most of a tick of its travel, by a different amount every time the scene plays,
                // depending on the frame rate. At 30 frames per second each tick is simulated to its end. A cutscene
                // simulates its ticks to their end as well, and the frame with the ticks is drawn between them like the
                // frames without ticks.
                auto simulation = hook::pattern("55 8B EC 83 E4 F0 83 EC 54 53 56 8B F1 8B 4E 30 57 85 C9 74 05 E8 ? ? ? ? 8B 7D 08");
                static auto SimulationTickHook = safetyhook::create_mid(simulation.get_first(), [](SafetyHookContext& regs)
                {
                    // +0x08: the frame's place between the ticks, +0x0C: the place of the frame before
                    auto* info = *reinterpret_cast<float**>(regs.esp + 4);
                    ++SimulationTick;
                    FramePlace = info[2];
                    const bool drove = std::exchange(DrivingTick, fb::Vehicle::IsDriving());
                    Cutscene.active = !DrivingTick && state.cinebot && info[2] < 1.0f;
                    if (!Cutscene.active)
                        return;
                    Cutscene.inTick = true;
                    Cutscene.first = drove;
                    ++Cutscene.tick;
                    Cutscene.alpha = info[2];
                    info[2] = info[3] = 1.0f;
                });

                // After the frame's ticks: the update of a frame without ticks, at the frame's place between them
                auto frameOnly = hook::pattern("52 F3 0F 11 44 24 ? E8 ? ? ? ? 8B 43 08 8B 4E 20 8B 7E 30 50 E8");
                static const auto updateBetweenTicks = reinterpret_cast<void(__thiscall*)(uintptr_t, const float*)>(
                    injector::GetBranchDestination(frameOnly.get_first(7)).as_int());
                static auto FrameAlphaHook = safetyhook::create_mid(updateBetweenTicks, [](SafetyHookContext& regs)
                {
                    // The things in a scene move to their places for the next shot in the tick of the cut. Drawn between
                    // the ticks they would fly there, so that tick is drawn at its end.
                    auto* frame = *reinterpret_cast<float**>(regs.esp + 4);
                    if (Cutscene.active && state.cutTick == state.tick)
                        frame[1] = frame[2] = 1.0f;
                    Cutscene.frameAlpha = FramePlace = frame[1];
                });
                static auto FrameAfterTicksHook = safetyhook::create_mid(frameOnly.get_first(12), [](SafetyHookContext& regs)
                {
                    if (!std::exchange(Cutscene.inTick, false))
                        return;
                    if (state.manager && state.CutInTick())
                        state.cutTick = state.tick;
                    // the frame's time, its place between the ticks, the place it's moved on from; the game in +0x30
                    float frame[3] = { *reinterpret_cast<const float*>(regs.ebx + 4), Cutscene.alpha, Cutscene.alpha };
                    updateBetweenTicks(*reinterpret_cast<const uintptr_t*>(regs.esi + 0x30), frame);
                });

                // A scene with speech takes its time from the sound, and that goes up to the frame's place between the
                // ticks, while the characters' animations go by whole ticks. The place is the same at every tick as long
                // as the frames are even. After a slow frame it isn't: the scene and its camera go on by up to two ticks
                // in one and stand still in the next, and the characters in front of the camera jump. The sound's time is
                // kept at one place. Sequences are given other values than a time as well, such as the position of a
                // lever; only what has gone by the frames' places for a while is a time.
                auto sequenceTime = hook::pattern("F3 0F 10 00 8B 44 24 1C 0F 5A C0 F2 0F 59 05 ? ? ? ? 8B CD 2B C8");
                static auto SequenceTimeHook = safetyhook::create_mid(sequenceTime.get_first(4), [](SafetyHookContext& regs)
                {
                    const float time = regs.xmm0.f32[0];
                    const float step = reinterpret_cast<const float*>(*reinterpret_cast<const uintptr_t*>(regs.esp + 0x98))[1];
                    if (!Cutscene.active || !(step > 0.0f))
                        return;
                    static std::mutex mutex;
                    const std::lock_guard lock(mutex);
                    if (SequenceClocks.size() > 256)
                        std::erase_if(SequenceClocks, [](const auto& entry) { return SimulationTick - entry.second.seen > 1; });
                    auto& clock = SequenceClocks[regs.esi];
                    const float place = FramePlace;
                    const float expected = clock.time + (1.0f + place - clock.place) * step;
                    const bool follows = SimulationTick - clock.seen == 1 && std::fabs(time - expected) < 0.002f;
                    clock.followed = follows ? clock.followed + 1 : 0;
                    if (clock.followed < 8)
                        clock.reference = place;
                    clock.time = time;
                    clock.place = place;
                    clock.seen = SimulationTick;
                    regs.xmm0.f32[0] = time - (place - clock.reference) * step;
                });

                // A character's box for the culling is placed on the ticks only, at the end of the tick. The frames before
                // that draw the character further back: in a moving car it's up to a tick's travel behind the box, and
                // in a close shot it vanishes on those frames. The box is made to reach back to the place of the tick
                // before.
                struct CullingPlace
                {
                    std::array<float, 3> previous{}, current{};
                    uint32_t tick = 0;
                };
                auto cullingBox = hook::pattern("8A 57 6A 66 8B 44 24 34 80 E3 01 8A CB");
                static auto CullingBoxHook = safetyhook::create_mid(cullingBox.get_first(), [](SafetyHookContext& regs)
                {
                    if (!Cutscene.inTick)
                        return;
                    static std::mutex mutex;
                    static std::unordered_map<uintptr_t, CullingPlace> places;
                    const std::lock_guard lock(mutex);
                    const auto tick = Cutscene.tick;
                    if (places.size() > 1024)
                        std::erase_if(places, [tick](const auto& entry) { return tick - entry.second.tick > 1; });

                    // The object's transform, then its box in the object's space: the lowest and the highest corner
                    const auto transform = reinterpret_cast<const float*>(regs.edi);
                    const auto lowest = reinterpret_cast<float*>(regs.edi + 0x40), highest = reinterpret_cast<float*>(regs.edi + 0x50);
                    const std::array<float, 3> position{ transform[12], transform[13], transform[14] };
                    auto [it, added] = places.try_emplace(regs.esi);
                    auto& place = it->second;
                    if (place.tick != tick)
                        place.previous = !added && tick - place.tick == 1 ? place.current : position;
                    place.current = position;
                    place.tick = tick;

                    const float x = place.previous[0] - position[0], y = place.previous[1] - position[1], z = place.previous[2] - position[2];
                    if (x * x + y * y + z * z > 15.0f * 15.0f)
                        return;
                    for (int axis = 0; axis < 3; ++axis)
                    {
                        const float back = x * transform[4 * axis] + y * transform[4 * axis + 1] + z * transform[4 * axis + 2];
                        (back < 0.0f ? lowest : highest)[axis] += back;
                    }
                });

                // A scene's own lights (the key and fill lights around the characters in a car) are placed again on
                // every frame, but from where their parent was at the end of the last tick. The frames between the
                // ticks draw the car and the characters further back, so the lights and their shadows sit up to a
                // tick's travel ahead of them, and the faces' lighting changes from frame to frame. A light that
                // moves on the ticks only is put between its last two places instead, like the car.
                static SafetyHookInline shSetLightTransform = {};
                struct LightTransform
                {
                    static void __fastcall Set(uintptr_t light, void*, const float* transform)
                    {
                        if (!Cutscene.active || Cutscene.inTick)
                            return shSetLightTransform.unsafe_thiscall(light, transform);

                        static std::mutex mutex;
                        static Transform between{};
                        const std::lock_guard lock(mutex);
                        const auto tick = Cutscene.tick;
                        if (LightPoses.size() > 256)
                            std::erase_if(LightPoses, [tick](const auto& entry) { return tick - entry.second.seen > 30; });
                        auto [it, added] = LightPoses.try_emplace(light);
                        auto& poses = it->second;
                        if (poses.seen != tick)
                        {
                            // Placed on more than one frame of the last tick, and moved on its first one at most
                            poses.tickOnly = !added && poses.calls > 1 && poses.moves <= 1 && tick - poses.seen == 1;
                            poses.calls = poses.moves = 0;
                            poses.seen = tick;
                        }
                        ++poses.calls;
                        if (added || !std::equal(transform, transform + 16, poses.current.begin()))
                        {
                            ++poses.moves;
                            poses.previous = poses.current;
                            std::copy_n(transform, 16, poses.current.begin());
                            if (added || tick - poses.tick > 1)
                                poses.previous = poses.current;
                            poses.tick = tick;
                        }
                        const float alpha = Cutscene.frameAlpha;
                        if (!poses.tickOnly || poses.tick != tick || !(alpha >= 0.0f && alpha < 1.0f) ||
                            Distance(poses.previous.data(), poses.current.data()) > 15.0f)
                            return shSetLightTransform.unsafe_thiscall(light, transform);
                        for (size_t i = 0; i < between.size(); ++i)
                            between[i] = std::lerp(poses.previous[i], poses.current[i], alpha);
                        shSetLightTransform.unsafe_thiscall(light, between.data());
                    }
                };
                auto lightTransform = hook::pattern("83 EC 10 56 8B 74 24 18 8B C1 80 B8 80 00 00 00 00 57 8D 78 20 B9 10 00 00 00 F3 A5 5F 5E 75 35");
                shSetLightTransform = safetyhook::create_inline(lightTransform.get_first(), LightTransform::Set);

                // Static models that a scene moves (the planes over Chicago) and static models fastened to a car or a
                // character (the map device on the dashboard) are placed on the ticks only. They're drawn between their
                // places at the last two ticks, like everything else. 1.1 does this for the models that a scene moves,
                // but it takes the place before a second placement in the same tick for the one of the tick before, and
                // keeps models that no longer move between their last two places.
                struct PlacedModel
                {
                    Transform previous{}, current{};
                    uint32_t tick = 0;
                };
                static std::shared_mutex placedMutex;
                static std::unordered_map<uintptr_t, PlacedModel> placedModels;
                static std::array<std::atomic<uint32_t>, 4096> placedTicks{};       // by a part of the model's address
                static constexpr auto PlacedTick = [](uintptr_t model) -> std::atomic<uint32_t>&
                {
                    return placedTicks[(model >> 4) % placedTicks.size()];
                };
                static constexpr auto PlaceModel = [](uintptr_t model, const float* transform)
                {
                    const auto tick = SimulationTick;
                    const std::lock_guard lock(placedMutex);
                    static uint32_t prunedTick = 0;
                    if (placedModels.size() > 256 && std::exchange(prunedTick, tick) != tick)
                        std::erase_if(placedModels, [tick](const auto& entry) { return tick - entry.second.tick > 8; });
                    auto [it, added] = placedModels.try_emplace(model);
                    auto& placed = it->second;
                    const bool follows = !added && tick - placed.tick == 1, newTick = added || placed.tick != tick;
                    if (follows)
                        placed.previous = placed.current;
                    std::copy_n(transform, 16, placed.current.begin());
                    if (newTick && !follows)
                        placed.previous = placed.current;
                    placed.tick = tick;
                    PlacedTick(model) = tick;
                };

                auto fasten = hook::pattern("8B 11 8B 52 50 8D 84 24 ? ? 00 00 50 FF D2 5F 5E 5B 8B E5 5D C3");
                static auto FastenModelHook = safetyhook::create_mid(fasten.get_first(12), [](SafetyHookContext& regs)
                {
                    if (Cutscene.inTick)
                        PlaceModel(regs.ecx, reinterpret_cast<const float*>(regs.eax));
                });

                auto moveModel = hook::pattern("8D 83 90 00 00 00 8B F0 8D 7B 50 B9 10 00 00 00 F3 A5 8B F8 8B 03");
                if (!moveModel.empty())
                {
                    static auto MoveModelHook = safetyhook::create_mid(moveModel.get_first(), [](SafetyHookContext& regs)
                    {
                        PlaceModel(regs.ebx, reinterpret_cast<const float*>(regs.esp + 0x30));
                    });
                    auto blended = hook::pattern("C6 83 1E 01 00 00 01 FF D2");
                    injector::WriteMemory<uint8_t>(blended.get_first(6), 0, true);
                }
                else
                {
                    moveModel = hook::pattern("8B 06 8B 50 50 8D 4C 24 30 51 8B CE FF D2 8B 4E 14 8D 44 24 18 50 E8"); // 1.0
                    static auto MoveModelHook = safetyhook::create_mid(moveModel.get_first(), [](SafetyHookContext& regs)
                    {
                        PlaceModel(regs.esi, reinterpret_cast<const float*>(regs.esp + 0x30));
                    });
                }

                static constexpr auto PlaceBetweenTicks = [](uintptr_t model, float* between)
                {
                    const auto tick = SimulationTick;
                    const float alpha = FramePlace;
                    if (PlacedTick(model) != tick || !(alpha >= 0.0f && alpha < 1.0f))
                        return false;
                    const std::shared_lock lock(placedMutex);
                    const auto it = placedModels.find(model);
                    if (it == placedModels.end() || it->second.tick != tick)
                        return false;
                    const auto& [previous, current, placedTick] = it->second;
                    if (Distance(previous.data(), current.data()) > 15.0f)
                        return false;
                    for (size_t i = 0; i < 16; ++i)
                        between[i] = std::lerp(previous[i], current[i], alpha);
                    // The axes keep their lengths while the model turns
                    for (size_t axis = 0; axis < 12; axis += 4)
                    {
                        const auto length = [axis](const float* m) { return std::hypot(m[axis], m[axis + 1], m[axis + 2]); };
                        const float own = length(between);
                        if (own <= 0.0f)
                            return false;
                        const float scale = std::lerp(length(previous.data()), length(current.data()), alpha) / own;
                        for (size_t i = axis; i < axis + 3; ++i)
                            between[i] *= scale;
                    }
                    return true;
                };
                auto drawModel = hook::pattern("8B 17 8B 52 58 8D 84 24 D0 00 00 00 50 8B CF FF D2 8B 46 04 8B 4E 0C");
                if (!drawModel.empty())
                {
                    static auto DrawModelHook = safetyhook::create_mid(drawModel.get_first(), [](SafetyHookContext& regs)
                    {
                        alignas(16) Transform between;
                        if (PlaceBetweenTicks(regs.edi, between.data()))
                            std::copy_n(between.begin(), 16, reinterpret_cast<float*>(regs.esp + 0x60));
                    });
                }
                else
                {
                    // 1.0 draws from the model's own transform
                    drawModel = hook::pattern("8B 03 8B 50 58 8D 4C 24 50 51 8B CB FF D2 8B 46 04 8B 4E 0C");
                    static auto DrawModelHook = safetyhook::create_mid(drawModel.get_first(), [](SafetyHookContext& regs)
                    {
                        alignas(16) static thread_local Transform between{};
                        if (PlaceBetweenTicks(regs.ebx, between.data()))
                            regs.edi = reinterpret_cast<uintptr_t>(between.data());
                    });
                }

                // Mesh proxies take their place from what they show whenever that moves. The trees that an avalanche
                // knocks down move on the ticks only, so they're drawn between their places at the last two ticks too.
                // A proxy that's placed between the ticks as well is drawn where it's placed.
                struct ProxyPlacement
                {
                    uint32_t tick = 0;
                    float place = 0.0f;         // the frame's place between the ticks then
                    bool betweenTicks = false;
                };
                static std::mutex proxyMutex;
                static std::unordered_map<uintptr_t, ProxyPlacement> proxyPlacements;
                auto placeProxy = hook::pattern("0F B7 43 7C 56 57 8D 7B 20 B9 10 00 00 00 8B F2 F3 A5");
                static auto PlaceProxyHook = safetyhook::create_mid(placeProxy.get_first(6), [](SafetyHookContext& regs)
                {
                    const auto tick = SimulationTick;
                    const float place = FramePlace;
                    {
                        const std::lock_guard lock(proxyMutex);
                        static uint32_t prunedTick = 0;
                        if (proxyPlacements.size() > 256 && std::exchange(prunedTick, tick) != tick)
                            std::erase_if(proxyPlacements, [tick](const auto& entry) { return tick - entry.second.tick > 8; });
                        auto& placement = proxyPlacements[regs.ebx];
                        if (placement.tick == tick && placement.place != place)
                            placement.betweenTicks = true;
                        placement.tick = tick;
                        placement.place = place;
                        if (placement.betweenTicks)
                            return;
                    }
                    PlaceModel(regs.ebx, reinterpret_cast<const float*>(regs.edx));
                });
                auto drawProxy = hook::pattern("80 BB 84 00 00 00 00 0F 84 ? ? ? ? 8D 73 20 B9 10 00 00 00 8D 7C 24 40 F3 A5 8B 7B 70");
                static auto DrawProxyHook = safetyhook::create_mid(drawProxy.get_first(27), [](SafetyHookContext& regs)
                {
                    alignas(16) Transform between;
                    if (PlaceBetweenTicks(regs.ebx, between.data()))
                        std::copy_n(between.begin(), 16, reinterpret_cast<float*>(regs.esp + 0x40));
                });

                // The parts of a car that open (doors, hood, trunk) are placed on the ticks only as well, and only while
                // they move. They're placed between the ticks on every frame, and at their last place once they've stopped.
                // The code after both calls is a jump's target, so the hooks are before the calls. The last row of the
                // first matrix isn't written yet there.
                auto placePart = hook::pattern("0F 29 8C 24 A4 00 00 00 FF D2 80 7B 6A 00");
                static auto PlacePartHook = safetyhook::create_mid(placePart.get_first(), [](SafetyHookContext& regs)
                {
                    alignas(16) Transform transform;
                    std::copy_n(*reinterpret_cast<const float**>(regs.esp), 12, transform.begin());
                    std::copy_n(regs.xmm1.f32, 4, transform.begin() + 12);
                    PlaceModel(regs.ecx, transform.data());
                });
                auto placeLoosePart = hook::pattern("8D 8C 24 D0 00 00 00 51 8B CE FF D2 C6 43 18 01 5F 5E 5B 8B E5 5D C2 18 00");
                static auto PlaceLoosePartHook = safetyhook::create_mid(placeLoosePart.get_first(), [](SafetyHookContext& regs)
                {
                    PlaceModel(regs.esi, reinterpret_cast<const float*>(regs.esp + 0xD0));
                });

                static constexpr auto LastPlace = [](uintptr_t model, float* last)
                {
                    const auto tick = SimulationTick;
                    if (tick - PlacedTick(model) > 8)
                        return false;
                    const std::shared_lock lock(placedMutex);
                    const auto it = placedModels.find(model);
                    if (it == placedModels.end() || tick - it->second.tick > 8)
                        return false;
                    std::copy_n(it->second.current.begin(), 16, last);
                    return true;
                };

                // Where a car takes its place on every frame. Its parts are in a list (+0x1C to +0x20).
                auto placeCar = hook::pattern("8B 86 ? ? 00 00 85 C0 74 ? 8B 88 E0 00 00 00 8B 01 8B 50 0C FF D2");
                static auto PlacePartsHook = safetyhook::create_mid(placeCar.get_first(), [](SafetyHookContext& regs)
                {
                    const auto parts = *reinterpret_cast<const uintptr_t*>(regs.esi + 0xEC);
                    if (!parts || Cutscene.inTick)
                        return;
                    const auto end = *reinterpret_cast<const uintptr_t* const*>(parts + 0x20);
                    for (auto part = *reinterpret_cast<const uintptr_t* const*>(parts + 0x1C); part != end; ++part)
                    {
                        alignas(16) Transform place;
                        if (PlaceBetweenTicks(*part, place.data()) || LastPlace(*part, place.data()))
                            (*reinterpret_cast<void(__thiscall***)(uintptr_t, const float*)>(*part))[13](*part, place.data());
                    }
                });

                // The newer Cinebot blends the incoming shot with the outgoing one before committing it.
                // Commit the complete incoming shot and lens on every evaluation. The incoming shot
                // can be published a tick after the transition marks the cut. The views of a race are there at once,
                // the game blends them between the ticks from then on.
                auto commit = hook::pattern("55 8B EC 83 E4 F0 8B 45 08 83 EC 44 80 B8 80 00 00 00 00 53 56 57 8B D9");
                static auto CommitShotHook = safetyhook::create_mid(commit.get_first(6), [](SafetyHookContext& regs)
                {
                    auto& shot = *reinterpret_cast<uintptr_t*>(regs.ebp + 8);
                    const auto camera = regs.ecx;
                    if (shot != camera + 0x580)
                        return;

                    const auto list = camera + 0x3C0;
                    if (*reinterpret_cast<const uintptr_t*>(list) == list)
                        return;
                    const auto transition = *reinterpret_cast<const uintptr_t*>(*reinterpret_cast<const uintptr_t*>(list + 4) + 8);
                    const auto incoming = camera + 0x460;
                    const bool cutTick = camera == state.activeCamera && state.snapCut && state.tick - state.lastCutTick <= (fb::Vehicle::IsDriving() ? 0 : 1);
                    if ((cutTick || *reinterpret_cast<const bool*>(transition + 0x50)) && *reinterpret_cast<const bool*>(incoming + 0x80))
                        shot = incoming;
                });

                // Capture the cut before commitShot clears it so frame interpolation can avoid the old endpoint.
                auto cut = hook::pattern("8A 51 50 88 54 24 ? C6 41 50 00 E8");
                static auto CameraCutHook = safetyhook::create_mid(cut.get_first(), [](SafetyHookContext& regs)
                {
                    if (*reinterpret_cast<const bool*>(regs.ecx + 0x50))
                        state.cuts.push_back(regs.ebx);
                });

                // ClientCameraManager::postSimUpdate rotates the two poses on every tick.
                auto tick = hook::pattern("8D B5 F0 0E 00 00 8D BD 30 0F 00 00 B9 10 00 00 00 F3 A5");
                static auto CameraTickHook = safetyhook::create_mid(tick.get_first(), [](SafetyHookContext& regs)
                {
                    ++state.tick;
                    state.manager = regs.ebp;
                });

                // Match the cutscene lens and transform to the same position between ticks as the scene.
                auto frameUpdate = hook::pattern("E8 ? ? ? ? 8D 77 10 C6 44 24 2C 00 0F 28 46 30");
                static auto CameraFrameHook = safetyhook::create_mid(frameUpdate.get_first(5), [](SafetyHookContext& regs)
                {
                    state.blend = false;
                    const auto camera = regs.edi;
                    const bool switched = camera != state.activeCamera;
                    const bool nativeCut = std::ranges::find(state.cuts, camera) != state.cuts.end();
                    const bool cut = switched || nativeCut;
                    state.cuts.clear();
                    if (switched)
                    {
                        state.activeCamera = camera;
                        state.cinebot = IsCinebotCamera(camera);
                    }
                    if (cut)
                    {
                        state.lastCutTick = state.tick;
                        state.snapCut = nativeCut && !switched;
                        state.previousFov = state.currentFov = 0.0f;
                    }

                    const float alpha = *reinterpret_cast<const float*>(regs.ebp + 0x10);
                    if (!camera || !(alpha >= 0.0f && alpha <= 1.0f))
                        return;

                    const auto current = reinterpret_cast<const float*>(regs.ebx + 0xEF0);
                    const auto previous = reinterpret_cast<const float*>(regs.ebx + 0xF30);
                    const auto length = [](const float* v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
                    if (std::fabs(length(current + 8) - 1.0f) > 0.01f || std::fabs(length(previous + 8) - 1.0f) > 0.01f)
                        return;

                    auto* output = reinterpret_cast<float*>(camera + 0x10);
                    const bool recentCut = state.tick == state.lastCutTick ||
                        (state.tick - state.lastCutTick == 1 && (!Cutscene.active || !state.snapCut));
                    // The cars change over to a cutscene on the next tick, and the camera with them
                    if (DrivingTick && state.cinebot && IsCinebotDrivingView())
                    {
                        // The game places the camera between the ticks itself. Only the tick that cuts to another view is
                        // drawn at its end, so the camera is put on the car as it's drawn in this frame.
                        if (state.snapCut && state.lastCutTick == state.tick && Race.placed)
                        {
                            Transform view;
                            ToSpace(output, Race.carTickPlace.data(), view.data());
                            FromSpace(view.data(), Race.carPlace.data(), output);
                        }
                        return;
                    }

                    // Most scene cuts use the native cut flag. Keep the whole simulation pose
                    // until both endpoints can be blended in the new shot.
                    if ((recentCut && state.snapCut) || state.cutTick == state.tick)
                    {
                        memcpy(output, current, 0x40);
                        return;
                    }

                    if (recentCut)
                        return;

                    state.alpha = alpha;
                    state.blend = true;
                    BlendTransform(Cutscene.active && Cutscene.first ? state.drawn.data() : previous, current, alpha, output);
                });

                auto afterUpdate = hook::pattern("8B 0D ? ? ? ? D9 1C 24 E8 ? ? ? ? D9 43 04 51 D9 1C 24");
                static auto pManager = *afterUpdate.get_first<uintptr_t*>(2);
                static auto CameraFovHook = safetyhook::create_mid(afterUpdate.get_first(14), [](SafetyHookContext&)
                {
                    SnapshotCharacters();
                    const auto manager = *pManager;
                    if (!state.activeCamera || !manager)
                        return;
                    if (DrivingTick)
                        std::copy_n(reinterpret_cast<const float*>(manager + 0x60), 16, state.drawn.begin());
                    const auto view = manager + 0xA50;
                    auto* fov = reinterpret_cast<float*>(view + 0x48);
                    const float own = *fov;
                    if (state.fovTick != state.tick)
                    {
                        state.fovTick = state.tick;
                        state.previousFov = state.currentFov;
                        state.currentFov = own;
                    }
                    float displayFov = own;
                    if (state.blend && state.previousFov > 0.0f)
                    {
                        const float previousFocal = 1.0f / std::tan(state.previousFov * 0.5f);
                        const float currentFocal = 1.0f / std::tan(state.currentFov * 0.5f);
                        const float focal = std::lerp(previousFocal, currentFocal, state.alpha);
                        if (focal > 0.0f)
                            displayFov = 2.0f * std::atan(1.0f / focal);
                    }
                    state.displayFov = displayFov;
                    if (displayFov != own)
                    {
                        *fov = displayFov;
                        *reinterpret_cast<uint32_t*>(view + 0xA0) |= 0xD;
                    }
                });

                // The visual environment publishes the letterbox on simulation ticks: its width, two opacities and how
                // far the bars are in (+0xAB4 in the frame's view data, multiplied with the width for the bars' height),
                // so the bars slide in and out in 30 Hz steps. Those values are animated between the ticks in the
                // renderer, keeping each simulated value as the target.
                struct LetterboxBlend
                {
                    bool active = false;
                    float height = 0.0f;
                };
                static thread_local LetterboxBlend letterbox{};

                auto screenEffect = hook::pattern("F3 0F 10 8B B4 06 00 00 8B 9B A0 06 00 00 0F 5A C9 F2 0F 5E 0D");
                static auto LetterboxHook = safetyhook::create_mid(screenEffect.get_first(), [](SafetyHookContext& regs)
                {
                    using Clock = std::chrono::steady_clock;
                    using Values = std::array<float, 4>;
                    struct Transition
                    {
                        Clock::time_point frame, changed;
                        Values from, to;
                    };
                    static thread_local Transition transition{};
                    constexpr int Letterbox = 3;
                    letterbox.active = false;
                    if (*reinterpret_cast<const int*>(regs.ebx + 0x6A0) != Letterbox)
                    {
                        transition.frame = {};
                        return;
                    }

                    const auto now = Clock::now();
                    const Values values{ regs.xmm5.f32[0], regs.xmm3.f32[0], regs.xmm4.f32[0], *reinterpret_cast<const float*>(regs.ebx + 0xAB4) };
                    const float frameTime = std::chrono::duration<float>(now - transition.frame).count();
                    if (transition.frame == Clock::time_point{} || frameTime >= 1.0f / 32.0f)
                    {
                        transition = { now, now, values, values };
                        return;
                    }

                    const float elapsed = std::chrono::duration<float>(now - transition.changed).count();
                    const float fraction = std::min(elapsed * 30.0f, 1.0f);
                    Values output{};
                    for (size_t i = 0; i < output.size(); ++i)
                        output[i] = std::lerp(transition.from[i], transition.to[i], fraction);
                    if (values != transition.to)
                    {
                        transition.from = output;
                        transition.to = values;
                        transition.changed = now;
                    }
                    transition.frame = now;
                    regs.xmm5.f32[0] = output[0];
                    regs.xmm3.f32[0] = output[1];
                    regs.xmm4.f32[0] = output[2];
                    letterbox = { true, output[0] * output[3] };
                });

                // The bars' height: the width times how far they are in
                auto letterboxHeight = hook::pattern("F3 0F 10 81 B4 0A 00 00 8B 8C 24 ? ? ? ? 0F 5A C0 0F 5A CD F2 0F 59 C1 66 0F 5A F0");
                static auto LetterboxHeightHook = safetyhook::create_mid(letterboxHeight.get_first(29), [](SafetyHookContext& regs)
                {
                    if (letterbox.active)
                        regs.xmm6.f32[0] = letterbox.height;
                });
            }

            if (bUnlockFrameRate)
            {
                // The update of a car's resets on every tick: ebx = the car, eax = its driver, with a flag for the player
                auto resets = hook::pattern("F6 80 7B 03 00 00 08 74 ? 83 7E 20 00 75");
                static auto PlayerCarHook = safetyhook::create_mid(resets.get_first(), [](SafetyHookContext& regs)
                {
                    if (!(*reinterpret_cast<const uint8_t*>(regs.eax + 0x37B) & 8))
                        return;
                    if (std::exchange(Race.car, regs.ebx) != regs.ebx)
                        Race.placed = false;
                    Race.carTick = Race.tick;
                });
            }

            // 1.1 moves the race camera between the ticks. 1.0 has no code for that: the cars are drawn at a new place on
            // every frame, while the camera stays where the last tick placed it, so the whole picture moves at 30 frames
            // per second. The tick places the camera against the car as it's drawn in that frame. The camera's place in
            // the car's space is blended between the last two ticks and put back on the car of each frame.
            if (bUnlockFrameRate && hook::pattern("56 8B F1 57 8D 86 F0 04 00 00 8D BE 80 05 00 00 50 8B CF E8 ? ? ? ? D9 44 24 0C 6A 01").empty())
            {
                auto postSimUpdate = hook::pattern("8D BD 30 0F 00 00 B9 10 00 00 00 F3 A5");
                static auto RaceTickHook = safetyhook::create_mid(postSimUpdate.get_first(), [](SafetyHookContext&)
                {
                    ++Race.tick;
                    if (!SimulationTick)
                        DrivingTick = fb::Vehicle::IsDriving();
                });

                // After the cameras' updates of a frame: edi = the active camera, ebx = the manager
                auto frameUpdate = hook::pattern("0F 28 46 30 0F 59 C0 0F 28 D0 0F 28 C8");
                static auto RaceCameraHook = safetyhook::create_mid(frameUpdate.get_first(), [](SafetyHookContext& regs)
                {
                    const float alpha = *reinterpret_cast<const float*>(regs.ebp + 0x10);
                    if (!DrivingTick || !Race.placed || Race.tick - Race.carTick > 2 || !(alpha >= 0.0f && alpha <= 1.0f) ||
                        !IsCinebotDrivingView() || !IsCinebotCamera(regs.edi))
                    {
                        Race.known = false;
                        return;
                    }

                    if (!Race.known || Race.cameraTick != Race.tick)
                    {
                        const bool follows = Race.known && Race.tick - Race.cameraTick == 1;
                        Race.previous = Race.current;
                        ToSpace(reinterpret_cast<const float*>(regs.ebx + 0xEF0), Race.carPlace.data(), Race.current.data());
                        // Looking back and other views are there at once
                        const auto& a = Race.previous;
                        const auto& b = Race.current;
                        Race.cut = !follows || Distance(a.data(), b.data()) > 1.0f || a[8] * b[8] + a[9] * b[9] + a[10] * b[10] < 0.5f;
                        if (Race.cut)
                            Race.previous = Race.current;
                        Race.cameraTick = Race.tick;
                        Race.known = true;
                    }
                    alignas(16) Transform between;
                    BlendTransform(Race.previous.data(), Race.current.data(), alpha, between.data());
                    FromSpace(between.data(), Race.carPlace.data(), reinterpret_cast<float*>(regs.edi + 0x10));
                    Race.alpha = alpha;
                });

                // The lens of that camera, which changes on the ticks as well: its field of view in degrees, then what the
                // view in the manager (ebx) has taken from the camera before
                auto cameraFov = hook::pattern("D9 44 24 10 DC 0D ? ? ? ? DC 35 ? ? ? ? D9 5C 24 0C");
                static auto RaceLensHook = safetyhook::create_mid(cameraFov.get_first(), [](SafetyHookContext& regs)
                {
                    if (!Race.known)
                        return;
                    const auto view = regs.ebx + 0xA50;
                    auto& fov = *reinterpret_cast<float*>(regs.esp + 0x10);
                    auto& focus = *reinterpret_cast<float*>(view + 0x58);
                    auto* centre = reinterpret_cast<float*>(view + 0x7C);   // twice
                    if (Race.lensTick != Race.tick)
                    {
                        const std::array lens{ fov, centre[0], centre[1], focus };
                        Race.previousLens = Race.cut ? lens : Race.currentLens;
                        Race.currentLens = lens;
                        Race.lensTick = Race.tick;
                    }
                    const auto between = [](size_t i) { return std::lerp(Race.previousLens[i], Race.currentLens[i], Race.alpha); };
                    fov = between(0);
                    centre[0] = centre[2] = between(1);
                    centre[1] = centre[3] = between(2);
                    focus = between(3);
                    *reinterpret_cast<uint32_t*>(view + 0xA0) |= 9;     // the projection has changed
                });
            }

            // The emitter's speed: its last move divided by the time since the move before. The divisor is in xmm0,
            // the emitter in edx and eax.
            WFP::onGameProcessEvent() += []()
            {
                PruneEmitterMotions();
            };

            pattern = hook::pattern("0F 28 9A B0 00 00 00 0F 28 62 30 0F 5C E3 0F 5E E0");
            static auto EmitterSpeedHook1 = safetyhook::create_mid(pattern.get_first(14), [](SafetyHookContext& regs)
            {
                if (!AboveThirtyFps())
                    return;
                float time = EmitterMoveTime(regs.edx, regs.xmm0.f32[0]);
                for (auto& lane : regs.xmm0.f32)
                    lane = time;
            });

            pattern = hook::pattern("0F 28 90 B0 00 00 00 0F 28 58 30 0F 5C DA 0F C6 C9 00 0F 29 8C 24 ? ? ? ? F3 0F 10 0D ? ? ? ? 0F C6 C9 00 0F 5F C1 0F 5E D8");
            static auto EmitterSpeedHook2 = safetyhook::create_mid(pattern.get_first(41), [](SafetyHookContext& regs)
            {
                if (!AboveThirtyFps())
                    return;
                float time = EmitterMoveTime(regs.eax, regs.xmm0.f32[0]);
                for (auto& lane : regs.xmm0.f32)
                    lane = time;
            });
        };
    }
} FrameRate;
