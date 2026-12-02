#pragma once
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

// Frame pacing for MAIN.FPSLimit: 0 = unlimited, -1 = the monitor's refresh rate, otherwise 30 to 1000 frames per
// second. Waits on a high-resolution timer until shortly before the frame's time, then spins to it, on a fixed
// schedule so the rate doesn't drift.
namespace FrameLimit
{
    inline int64_t Frequency()
    {
        static const int64_t frequency = []()
        {
            LARGE_INTEGER ticks{};
            QueryPerformanceFrequency(&ticks);
            return ticks.QuadPart;
        }();
        return frequency;
    }

    inline int64_t Now()
    {
        LARGE_INTEGER ticks{};
        QueryPerformanceCounter(&ticks);
        return ticks.QuadPart;
    }

    inline int MonitorRate(HWND window)
    {
        static HMONITOR previous = nullptr;
        static ULONGLONG refreshAfter = 0;
        static int rate = 60;
        const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
        const auto now = GetTickCount64();
        if (monitor != previous || now >= refreshAfter)
        {
            previous = monitor;
            refreshAfter = now + 1000;
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            rate = GetMonitorInfoW(monitor, &info) && EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) &&
                mode.dmDisplayFrequency > 1 && mode.dmDisplayFrequency <= 1000 ? static_cast<int>(mode.dmDisplayFrequency) : 60;
        }
        return rate;
    }

    // The frames per second a setting value stands for, 0 when unlimited
    inline int Rate(int limit, HWND window)
    {
        if (limit == 0)
            return 0;
        if (limit < 0)
            return MonitorRate(window);
        return std::clamp(limit, 30, 1000);
    }

    class Pacer
    {
        HANDLE timer = nullptr;
        bool coarse = false;
        int64_t next = 0;
        int64_t period = 0;

        void WaitUntil(int64_t deadline)
        {
            const int64_t frequency = Frequency();
            const int64_t margin = frequency / 1000;
            for (int64_t now = Now(); now < deadline; now = Now())
            {
                const int64_t left = deadline - now;
                if (left > margin * 2 && (timer || coarse))
                {
                    if (timer)
                    {
                        LARGE_INTEGER due{};
                        due.QuadPart = -std::max<int64_t>(1, (left - margin) * 10'000'000 / frequency);
                        if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) &&
                            WaitForSingleObject(timer, DWORD((left * 1000 / frequency) + 2)) == WAIT_OBJECT_0)
                            continue;
                        CloseHandle(timer);
                        timer = nullptr;
                        coarse = timeBeginPeriod(1) == TIMERR_NOERROR;
                    }
                    Sleep(1);
                }
                else if (left > margin)
                    Sleep(0);
                else
                    YieldProcessor();
            }
        }

    public:
        Pacer()
        {
            timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
            if (!timer)
                coarse = timeBeginPeriod(1) == TIMERR_NOERROR;
        }

        // Waits for the next frame's time at this rate; 0 doesn't wait
        void Wait(int rate)
        {
            if (rate <= 0)
            {
                next = 0;
                return;
            }
            const int64_t interval = Frequency() / rate;
            const int64_t now = Now();
            // A new rate, or a frame that took too long (loading, a dragged window), starts a new schedule instead
            // of rushing to catch up
            if (interval != period || next == 0 || now - next > interval * 2)
            {
                period = interval;
                next = now;
            }
            WaitUntil(next);
            next += interval;
        }

        // Forgets the schedule, for frames the game paces itself
        void Reset()
        {
            next = 0;
        }
    };
}
