module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include "Shared/NFS/SimulationStep.hpp"

export module Misc;

import ComVars;
import Input;

namespace MoviePlayback
{
    int (__thiscall* GetBufferedBytes)(void* reader) = nullptr;
    int (__thiscall* GetStreamState)(void* reader) = nullptr;

    int __fastcall WaitForAudio(void* reader, void*)
    {
        // Movie startup waits for video/subtitle data, but checks audio only once.
        // If audio arrives later, its decoder and renderer are never connected.
        // The unconsumed audio then fills the shared stream and starves video.
        const DWORD start = GetTickCount();
        int bufferedBytes = GetBufferedBytes(reader);
        while (bufferedBytes == 0)
        {
            // State 2 is the terminal stream state checked by the game's other
            // startup waits. Bound the wait for missing or malformed audio too.
            if (GetStreamState(reader) == 2 || GetTickCount() - start >= 5000)
                return GetBufferedBytes(reader);

            // File reads use completion routines; the wait must be alertable.
            SleepEx(1, TRUE);
            bufferedBytes = GetBufferedBytes(reader);
        }
        return bufferedBytes;
    }
}

// Frame rate. The game simulates in fixed steps of 1/60 s and has no frame rate limit, so above 60 FPS
// some frames got no simulation step and the game stuttered. The step is close to the frame rate limit,
// frames are paced to it, and the steps of every frame cover exactly the frame's time.
namespace FrameRate
{
    float fStepTime = 1.0f / 60.0f;
    float fStepRate = 60.0f;
    float fNominalStepTime = 1.0f / 60.0f;

    // The frame clock's unit, and how many of them are in a tick of the frame time
    float fSecondsPerTick = 1.0f / 3600.0f;
    float fClockTicksPerTick = 1.0f;

    void PreciseWaitUntil(LARGE_INTEGER target)
    {
        static LARGE_INTEGER frequency = []() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
        static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double seconds = double(target.QuadPart - now.QuadPart) / double(frequency.QuadPart);

        constexpr double SpinTime = 0.0015;
        if (seconds > SpinTime)
        {
            LARGE_INTEGER due;
            due.QuadPart = -static_cast<LONGLONG>((seconds - SpinTime) * 10000000.0);
            if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
                WaitForSingleObject(timer, INFINITE);
            else
                Sleep(static_cast<DWORD>((seconds - SpinTime) * 1000.0));
        }

        do
        {
            YieldProcessor();
            QueryPerformanceCounter(&now);
        } while (now.QuadPart < target.QuadPart);
    }

    // Called before every frame is shown
    void LimitFrameRate()
    {
        static LARGE_INTEGER frequency = []() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
        static LARGE_INTEGER next = {};

        LONGLONG period = static_cast<LONGLONG>(double(frequency.QuadPart) * fNominalStepTime);
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (next.QuadPart == 0 || now.QuadPart - next.QuadPart > period * 4)
        {
            // First frame, or far behind after a hitch or loading
            next.QuadPart = now.QuadPart + period;
            return;
        }

        PreciseWaitUntil(next);
        next.QuadPart += period;
    }

    // Sim::Service(dt) runs a step for every whole step time that has passed. In an online race dt is the difference
    // between the network's and the simulation's clock, and is used as it is.
    WFPSimulationStep::FrameClock Clock;

    void PrepareStep(float& dt)
    {
        if (!*SimActive || dt <= 0.0f)
            return;

        if (*OnlineState != OnlineStateRacing)
            dt = Clock.Advance(dt);
        fStepTime = WFPSimulationStep::Length(*TimeBank + dt, fNominalStepTime);
        fStepRate = 1.0f / fStepTime;
    }
}

// The camera director's game moment timers (the shot of the cop that spotted the player, following the cop, the end
// of the shot) count down by the frame time while they're above 0, and the shot ends once a timer is below 0. With a
// frame time that divides the timer exactly (1/32, 1/64 or 1/128 s) it stopped at exactly 0: the game moment camera
// never ended and the world stayed frozen. A timer counted down to 0 now ends just below it. The countdown's x87 code
// is replaced by this; it only runs when the game counts down.
namespace CameraTimers
{
    std::array<ptrdiff_t, 3> Offsets{};

    template<size_t Index>
    void CountDown(SafetyHookContext& regs)
    {
        auto& timer = *reinterpret_cast<float*>(regs.esi + Offsets[Index]);
        float frameTime = *reinterpret_cast<float*>(regs.esp + 8);
        timer -= frameTime;
        if (timer == 0.0f)
            timer = -std::numeric_limits<float>::min();
    }
}

class Misc
{
public:
    Misc()
    {
        WFP::onInitEvent() += []()
        {
            // The flare list builds its vertex and index buffers from this capacity.
            auto flares = hook::pattern("C7 44 24 08 80 00 00 00 E8 ? ? ? ? 6A 00 6A 01 68 ? ? ? ? E8");
            injector::WriteMemory<uint32_t>(flares.get_first(4), 2048, true);

            // Keep the depth-tested base flares visible when the motion blur target exists.
            // The streaks are drawn in a separate pass.
            auto baseFlares = hook::pattern("74 14 8B 03 83 F8 01 74 05 83 F8 02 75 08 C7 44 24 1C 00 00 00 00 6A 00 68");
            injector::WriteMemory<float>(baseFlares.get_first(18), 1.0f, true);

            bool bSkipIntro = FixSettings().Bool("MAIN.SkipIntro");
            int nFPSLimit = FixSettings().Int("MAIN.FPSLimit");

            // Movies could start silent and then freeze
            {
                auto audioPattern = hook::pattern("8B 8E 80 01 00 00 3B CB 74 ? E8 ? ? ? ? 85 C0 7E ? FF 76 44"); // 0x888908
                auto statePattern = hook::pattern("8B 8E 5C 01 00 00 E8 ? ? ? ? 83 F8 02 74 ? 8B 8E 5C 01 00 00"); // 0x88883E
                if (audioPattern.empty())
                {
                    (void)hook::pattern(audioPattern).get_first();
                    std::abort();
                }
                if (statePattern.empty())
                {
                    (void)hook::pattern(statePattern).get_first();
                    std::abort();
                }
                if (audioPattern.size() != 1 || statePattern.size() != 1)
                    std::abort();

                auto audioCall = audioPattern.get_first(10);
                MoviePlayback::GetBufferedBytes = (decltype(MoviePlayback::GetBufferedBytes))injector::GetBranchDestination(audioCall).as_int();
                MoviePlayback::GetStreamState = (decltype(MoviePlayback::GetStreamState))injector::GetBranchDestination(statePattern.get_first(6)).as_int();
                injector::MakeCALL(audioCall, MoviePlayback::WaitForAudio, true);
            }

            // Car shadow opacity of the Xbox 360 version
            {
                uint32_t* dword_7BEA3A = hook::pattern("D8 05 ? ? ? ? DC C0 E8 ? ? ? ? 85 C0 7F 04 33 C0").count(1).get(0).get<uint32_t>(2);
                static float f60 = 60.0f;
                injector::WriteMemory(dword_7BEA3A, &f60, true);
            }

            // EA Nation is gone: the game no longer logs in by itself, which showed "Connecting to EA Nation"
            {
                auto pattern = hook::pattern("A0 ? ? ? ? 84 C0 74 34 A0 ? ? ? ? 84 C0 75 2B E8");
                injector::WriteMemory<uint8_t>(pattern.get_first(7), 0xEB, true); // jz -> jmp
            }

            // Saved progress could be lost after loading a profile, often followed by a crash. Every saveable
            // block (GameplayData, RaceData, FEPlayerCarDB) is stored and found again under an id read from
            // +0x10 of its object, but the constructors put the name hash at +0xC: the id is whatever malloc
            // left there, so on newer Windows it rarely matched when loading. The blocks have different sizes,
            // so MemcardManager::LoadSaveData finds them by size alone.
            {
                auto pattern = hook::pattern("75 0B 8B 06 8B CE FF 50 14 3B D8"); //0x59606D
                injector::MakeNOP(pattern.get_first(0), 2, true);
            }

            if (bSkipIntro)
            {
                // The intro movies: the EA logo, the PSA and the attract movie are skipped as if the game's
                // own "skip movies" setting was on. The movie play message holds the movie's name at +0x24.
                auto pattern = hook::pattern("8B 0D ? ? ? ? 53 33 DB 3B CB ? ? 8B 47 04");
                static uint32_t* pSkipMovies = *pattern.get_first<uint32_t*>(2);
                struct SkipIntroHook
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        regs.ecx = *pSkipMovies;

                        auto name = *reinterpret_cast<const char**>(regs.eax + 0x24);
                        if (name)
                        {
                            for (auto movie : { "EAHD_Bumper", "PSA_", "Attract" })
                            {
                                if (_strnicmp(name, movie, strlen(movie)) == 0)
                                    regs.ecx = 1;
                            }
                        }
                    }
                }; injector::MakeInline<SkipIntroHook>(pattern.get_first(0), pattern.get_first(6));

                // The title screen continues by itself, straight to the main menu (see Frontend's SplashScreen hooks)
                Input::SetSkipTitleScreen(true);
            }

            // Frame rate limit and simulation rate: -1 = monitor refresh rate, -2 = twice the refresh rate.
            // The game needs a fixed rate, so it can't be unlimited.
            if (nFPSLimit == -2)
                nFPSLimit = GetDesktopRefreshRate() * 2;
            else if (nFPSLimit <= 0)
                nFPSLimit = GetDesktopRefreshRate();
            SimRate = std::clamp(nFPSLimit, 30, 1000);
            FrameRate::fStepRate = static_cast<float>(SimRate);
            FrameRate::fNominalStepTime = 1.0f / FrameRate::fStepRate;
            FrameRate::fStepTime = FrameRate::fNominalStepTime;

            // The frame time is rounded to 1/3600 s, but the remainder kept for the next frame was rounded to
            // 1/4000 s: the game ran 0.6% too slow at 60 FPS and 1.1% too fast at 120 FPS
            auto frameClock = hook::pattern("DB 44 24 08 D8 0D ? ? ? ? D8 05 ? ? ? ? E8 ? ? ? ? 89 44 24 0C DB 44 24 0C A1 ? ? ? ? 85 C0 D8 0D");
            injector::WriteMemory(frameClock.get_first(6), &FrameRate::fClockTicksPerTick, true);
            injector::WriteMemory(frameClock.get_first(0x26), &FrameRate::fSecondsPerTick, true);

            OnlineState.SetAddress(*hook::pattern("83 3D ? ? ? ? 06 75 0D E8 ? ? ? ? D8 6C 24 04").get_first<int32_t*>(2));

            // Sim::Service(dt): the steps that are due, by the step time and the step rate
            auto pattern = hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 A1 ? ? ? ? 64 89 25 00 00 00 00 83 EC 18 56 57 33");
            SimActive.SetAddress(*pattern.get_first<int32_t*>(15));
            TimeBank.SetAddress(*pattern.get_first<float*>(0x27));
            static auto SimServiceHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                FrameRate::PrepareStep(*reinterpret_cast<float*>(regs.esp + 4));
            });
            injector::WriteMemory(pattern.get_first(0x31), &FrameRate::fStepTime, true);
            injector::WriteMemory(pattern.get_first(0x57), &FrameRate::fStepRate, true);
            injector::WriteMemory(pattern.get_first(0x78), &FrameRate::fStepTime, true);

            // The simulation's step time: set up in its constructor, and every step it's the time scale (slow
            // motion and so on, eased by the time scale controller with the step time) times the step time
            injector::WriteMemory(hook::pattern("C7 46 14 89 88 88 3C").count(1).get(0).get<float>(3), FrameRate::fStepTime, true);
            static auto TimeScaleHook = safetyhook::create_mid(hook::pattern("51 68 89 88 88 3C 8B C8 FF 52 04").count(1).get(0).get<void>(6), [](SafetyHookContext& regs)
            {
                *reinterpret_cast<float*>(regs.esp) = FrameRate::fStepTime;
            });
            injector::WriteMemory(hook::pattern("D9 46 1C 8B 46 24 83 F8 03 D8 0D ? ? ? ?").count(1).get(0).get<void>(11), &FrameRate::fStepTime, true);

            // The step event adds up the unscaled simulation time of the frame
            injector::WriteMemory(hook::pattern("83 C4 04 D9 46 14 42 D8 05 ? ? ? ?").count(1).get(0).get<void>(9), &FrameRate::fStepTime, true);

            // Debug modes of the main loop: fixed step, and ten times the speed
            static ProtectedGameRef<float> FixedFrameTime;
            FixedFrameTime.SetAddress(hook::pattern("C7 44 24 1C 89 88 88 3C").count(1).get(0).get<float>(4));
            FixedFrameTime = FrameRate::fStepTime;

            static ProtectedGameRef<float> FullSpeedFrameTime;
            FullSpeedFrameTime.SetAddress(hook::pattern("C7 44 24 1C AB AA 2A 3E").count(1).get(0).get<float>(4));
            FullSpeedFrameTime = FrameRate::fStepTime * 10.0f;

            // The camera director's game moment timers: "if (timer > 0) timer -= frameTime", see CameraTimers
            {
                auto timers = hook::pattern("D9 86 ? ? 00 00 D8 1D ? ? ? ? DF E0 F6 C4 41 75 10 D9 86 ? ? 00 00 D8 64 24 08 D9 9E ? ? 00 00").count(3);
                static SafetyHookMid CameraTimerHooks[3];
                constexpr void (*CountDown[])(SafetyHookContext&) = { CameraTimers::CountDown<0>, CameraTimers::CountDown<1>, CameraTimers::CountDown<2> };
                for (size_t i = 0; i < 3; ++i)
                {
                    auto countDown = timers.get(i).get<uint8_t>(0x13);
                    CameraTimers::Offsets[i] = *reinterpret_cast<int32_t*>(countDown + 2);
                    injector::MakeNOP(countDown, 16, true);
                    CameraTimerHooks[i] = safetyhook::create_mid(countDown, CountDown[i]);
                }
            }

            // Not while loading: the loading loop services the file transfers once per pass, so waiting
            // there would only make loading slower
            WFP::onEndScene() += []()
            {
                if (!bInMiniMainLoop)
                    FrameRate::LimitFrameRate();
            };
        };
    }
} Misc;
