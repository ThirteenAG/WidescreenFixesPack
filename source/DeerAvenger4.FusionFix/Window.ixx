module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "include/WindowStyle.hpp"
#include "Shared/WindowCursor.hpp"
#include "Shared/FrameLimit.hpp"
#include <dinput.h>

export module Window;

import Frontend;
import ComVars;
#ifdef ASI_OVERLAY
import Camera;
#endif

export namespace DeerWindow
{
    struct VideoMode
    {
        int width, height, depth, flags;
    };

    inline SafetyHookMid selectionHook, showHook, focusHook;
    inline SafetyHookInline procedureHook, clockHook;
    inline int64_t lastClock = 0;
    inline std::atomic<int> frameLimit{ -1 };
    inline float* game_frameTime = nullptr;
    inline float* game_totalTime = nullptr;
    inline int mode = 0;
    inline bool ready = false, windowed = false, sizing = false;
    inline int* game_active = nullptr;
    inline int (__cdecl* gameEvent)(int, void*) = nullptr;
    constexpr UINT_PTR sizingTimer = 0x44413446;
    inline thread_local bool placing = false;

    inline bool FixDeviceLimit()
    {
        const auto module = LoadLibraryExW(L"d3dim700.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module)
            return false;
        auto native = hook::pattern(module, "B8 00 08 00 00 39 ? ? 0F 87 ? ? ? ? 39 ? ? 0F 87");
        auto limit = native.get_first<uint32_t>(1);
        auto targetLimit = hook::pattern(module, "B8 00 08 00 00 39 85 ? ? ? ? 0F 87 ? ? ? ? 39 85 ? ? ? ? 0F 87").get_first<uint32_t>(1);
        injector::WriteMemory<uint32_t>(limit, 16384, true);
        injector::WriteMemory<uint32_t>(targetLimit, 16384, true);
        FlushInstructionCache(GetCurrentProcess(), limit, sizeof(*limit));
        FlushInstructionCache(GetCurrentProcess(), targetLimit, sizeof(*targetLimit));
        return true;
    }

    // The launcher places its controls in 96-DPI pixels over a fixed-size picture; at high
    // display scaling it keeps the system's scaling while the game window stays DPI aware.
    inline INT_PTR WINAPI Dialog(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC procedure, LPARAM param)
    {
        using SetThreadContext = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
        static const auto set = reinterpret_cast<SetThreadContext>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext"));
        DPI_AWARENESS_CONTEXT previous = nullptr;
        if (set && !(previous = set(DPI_AWARENESS_CONTEXT_UNAWARE_GDISCALED)))
            previous = set(DPI_AWARENESS_CONTEXT_UNAWARE);
        const auto result = DialogBoxParamA(instance, name, parent, procedure, param);
        if (previous)
            set(previous);
        return result;
    }

    // The launcher lists only 16-bit modes, which current Windows doesn't always offer
    // (none left means the game can't start); list the 32-bit modes instead.
    inline void ListModes(HMODULE game)
    {
        auto depth = hook::pattern(game, "83 7C 24 20 10 75 4D 8D 4C 24 28 51 6A 00 68 43 01 00 00");
        injector::WriteMemory<uint8_t>(depth.get_first<uint8_t>(4), 32, true);
    }

    inline HWND Window()
    {
        auto context = game_context.is_initialized() ? DeerMenu::Read<uintptr_t>(reinterpret_cast<uintptr_t>(game_context.get_ptr())) : 0;
        return context ? DeerMenu::Read<HWND>(context) : nullptr;
    }

    inline bool ValidSize(int w, int h)
    {
        return w > 0 && h > 0 && w <= 16384 && h <= 16384;
    }

    inline bool Prepare()
    {
        if (!ready || mode == 0 || !game_context.is_initialized() || !game_selected.is_initialized() || !game_modes.is_initialized() || !game_modeCount.is_initialized() || !game_windowWidth.is_initialized() || !game_windowHeight.is_initialized())
            return false;
        auto context = DeerMenu::Read<uintptr_t>(reinterpret_cast<uintptr_t>(game_context.get_ptr()));
        auto selected = DeerMenu::Read<VideoMode*>(reinterpret_cast<uintptr_t>(game_selected.get_ptr()));
        auto modes = DeerMenu::Read<VideoMode*>(reinterpret_cast<uintptr_t>(game_modes.get_ptr()));
        const auto count = DeerMenu::Read<int>(reinterpret_cast<uintptr_t>(game_modeCount.get_ptr()));
        if (!context || !modes || count <= 0 || count > 65536)
            return false;
        const auto first = reinterpret_cast<uintptr_t>(modes);
        const auto chosen = reinterpret_cast<uintptr_t>(selected);
        if (chosen < first || chosen >= first + size_t(count) * sizeof(VideoMode) ||
            (chosen - first) % sizeof(VideoMode) || !ValidSize(selected->width, selected->height))
            return false;
        // RenderWare only enumerates a windowed mode for a compatible adapter.
        bool supported = false;
        for (int i = 0; i < count; ++i)
            if (!(modes[i].flags & 1) && ValidSize(modes[i].width, modes[i].height))
                supported = true;
        if (!supported)
            return false;
        int w = selected->width, h = selected->height;
        if (mode == 2)
        {
            const auto monitor = WindowStyle::MonitorRect(Window());
            w = monitor.right - monitor.left;
            h = monitor.bottom - monitor.top;
        }
        if (!ValidSize(w, h))
            return false;
        // The device and camera consume the same windowed dimensions.
        injector::WriteMemory<int>(&selected->width, w, true);
        injector::WriteMemory<int>(&selected->height, h, true);
        // The device and camera both consume this native mode flag.
        injector::WriteMemory<int>(&selected->flags, selected->flags & ~1, true);
        injector::WriteMemory<int>(reinterpret_cast<int*>(context + 8), 0, true);
        injector::WriteMemory<int>(game_windowWidth.get_ptr(), w, true);
        injector::WriteMemory<int>(game_windowHeight.get_ptr(), h, true);
        windowed = true;
        return true;
    }

    // The game moves everything by the time since the previous frame, in whole milliseconds, and expects
    // something to pace its frames: fullscreen waits for the monitor refresh, windows get the same pace here
    // unless another limit is chosen. The frame time is then taken from the precise clock, so short frames
    // neither stall movement nor jitter.
    inline int __cdecl Clock(float step, int fixedStep)
    {
        static FrameLimit::Pacer pacer;
        const int limit = frameLimit.load(std::memory_order_relaxed);
        if (!fixedStep)
            pacer.Wait(windowed || limit != -1 ? FrameLimit::Rate(limit, Window()) : 0);
        const int result = clockHook.ccall<int>(step, fixedStep);
        if (result == 0)
        {
            const int64_t now = FrameLimit::Now();
            if (!fixedStep && lastClock != 0)
            {
                const float precise = float(double(now - lastClock) / double(FrameLimit::Frequency()));
                *game_totalTime += precise - *game_frameTime;
                *game_frameTime = precise;
            }
            lastClock = now;
        }
        return result;
    }

    inline void Place()
    {
        const auto window = Window();
        if (!window)
            return;
        WindowCursor::Attach(window);
        WindowStyle::SquareCorners(window);
        if (!ready || !windowed || mode == 0 || !game_windowWidth.is_initialized() || !game_windowHeight.is_initialized() || !ValidSize(game_windowWidth.get(), game_windowHeight.get()))
            return;
        const int desiredWidth = game_windowWidth.get(), desiredHeight = game_windowHeight.get();
        struct Placement
        {
            bool previous = placing;
            Placement() { placing = true; }
            ~Placement() { placing = previous; }
        } placement;
        const DWORD frame = WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU;
        DWORD style = DWORD(GetWindowLongW(window, GWL_STYLE)) & ~(frame | WS_POPUP);
        style |= mode == 2 ? WS_POPUP : WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU;
        SetWindowLongW(window, GWL_STYLE, LONG(style));
        SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        WindowStyle::Place(window, desiredWidth, desiredHeight);
    }

    // Moving or resizing the window runs a modal loop that holds the game's own loop until the mouse
    // button is released, leaving the last frame at the old size in the window. Keep drawing meanwhile.
    inline void SizingFrame()
    {
        if (*game_active != 0 || !FixSettings().Bool("MAIN.PauseOnFocusLoss"))
            gameEvent(17, nullptr);
    }

    inline LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_ENTERSIZEMOVE && window == Window())
        {
            sizing = true;
            SetTimer(window, sizingTimer, USER_TIMER_MINIMUM, nullptr);
        }
        else if (message == WM_EXITSIZEMOVE && sizing)
        {
            sizing = false;
            KillTimer(window, sizingTimer);
        }
        else if (message == WM_TIMER && wParam == sizingTimer)
        {
            if (sizing)
                SizingFrame();
            return 0;
        }
#ifdef ASI_OVERLAY
        if (DeerCamera::Message(window, message, wParam, lParam) && message != WM_KEYUP && message != WM_SYSKEYUP)
            return message == WM_INPUT ? DefWindowProcA(window, message, wParam, lParam) : 0;
#endif
        if (ready && windowed && mode != 0 && window == Window() && message == WM_GETMINMAXINFO && lParam)
        {
            const auto style = DWORD(GetWindowLongW(window, GWL_STYLE));
            const auto exStyle = DWORD(GetWindowLongW(window, GWL_EXSTYLE));
            const auto frame = WindowStyle::FrameOf(style, exStyle, WindowStyle::DpiOf(window));
            auto info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize = { 320 + frame.Width(), 240 + frame.Height() };
            info->ptMaxTrackSize = { 16384 + frame.Width(), 16384 + frame.Height() };
            return 0;
        }
        const auto result = procedureHook.stdcall<LRESULT>(window, message, wParam, lParam);
        if (ready && windowed && !placing && mode == 1 && window == Window() && IsWindowVisible(window) && message == WM_SIZE &&
            wParam != SIZE_MINIMIZED && game_windowWidth.is_initialized() && game_windowHeight.is_initialized())
        {
            const int w = LOWORD(lParam), h = HIWORD(lParam);
            if (ValidSize(w, h))
            {
                injector::WriteMemory<int>(game_windowWidth.get_ptr(), w, true);
                injector::WriteMemory<int>(game_windowHeight.get_ptr(), h, true);
            }
        }
        if (sizing && message == WM_SIZE && wParam != SIZE_MINIMIZED && window == Window())
            SizingFrame();
        return result;
    }

    inline bool Init(int requested, HMODULE game = GetModuleHandleW(nullptr))
    {
        WindowCursor::Initialize(FixSettings());
        mode = std::clamp(requested, 0, 2);
        IATHook::Replace(game, "USER32.dll", std::forward_as_tuple("DialogBoxParamA", Dialog));
        ListModes(game);
        if (!FixDeviceLimit())
            return false;
        auto selection = hook::pattern(game, "8A 45 E8 BB 01 00 00 00 83 C4 08 84 C3 74 1A 8B 45 DC 8B 4D E0 8B 15 ? ? ? ? A3 ? ? ? ? 89 0D ? ? ? ? 89 5A 08 8D 45 EC 8D 4D F8");
        auto selected = hook::pattern(game, "A1 ? ? ? ? 85 C0 74 03 33 C0 C3 85 C9 7C F9 3B 0D ? ? ? ? 7D F1 A1 ? ? ? ? 89 0D ? ? ? ? C1 E1 04 03 C8 B8 01 00 00 00 89 0D ? ? ? ? C3");
        auto show = hook::pattern(game, "A1 ? ? ? ? 8B 94 24 98 03 00 00 83 C4 04 8B 08 52 51 FF 15 ? ? ? ? 8B 15 ? ? ? ? 8B 02 50 FF 15");
        auto procedure = hook::pattern(game, "8B 44 24 08 83 EC 18 3D 04 01 00 00 56 57 0F 87 C4 02 00 00 0F 84 76 02 00 00 83 F8 24");
        auto clock = hook::pattern(game, "8B 44 24 08 83 EC 08 85 C0 0F 84 ? ? ? ? 6A 78 E8");
        auto focus = hook::pattern(game, "A1 ? ? ? ? 85 C0 74 0E 6A 00 6A 11 E8 ? ? ? ? 83 C4 08 EB 02 FF D3");
        game_context.SetAddress(*selection.get_first<uintptr_t*>(23));
        game_windowWidth.SetAddress(*selection.get_first<int*>(28));
        game_windowHeight.SetAddress(*selection.get_first<int*>(34));
        game_modeCount.SetAddress(*selected.get_first<int*>(18));
        game_modes.SetAddress(*selected.get_first<VideoMode**>(25));
        game_selected.SetAddress(*selected.get_first<VideoMode**>(47));
        selectionHook = safetyhook::create_mid(selection.get_first(41), [](SafetyHookContext&)
        {
            if (Prepare()) Place();
        });
        showHook = safetyhook::create_mid(show.get_first(), [](SafetyHookContext&) { Place(); });
        procedureHook = safetyhook::create_inline(procedure.get_first(), Procedure);
        game_active = *focus.get_first<int*>(1);
        gameEvent = reinterpret_cast<decltype(gameEvent)>(injector::GetBranchDestination(focus.get_first(13)).as_int());
        focusHook = safetyhook::create_mid(focus.get_first(5), [](SafetyHookContext& context)
        {
            if (!FixSettings().Bool("MAIN.PauseOnFocusLoss"))
                context.eax = 1;
        });
        if (mode != 0)
        {
            // An exclusive mouse can be refused to a window, and the game never retries.
            auto mouse = hook::pattern(game, "A1 ? ? ? ? 8B 74 24 0C 6A 05 56 8B 08 50 FF 51 34");
            injector::WriteMemory<uint8_t>(mouse.get_first<uint8_t>(10), DISCL_NONEXCLUSIVE | DISCL_FOREGROUND, true);
        }
        auto times = hook::pattern(game, "D9 05 ? ? ? ? D8 05 ? ? ? ? 33 C0 D9 1D");
        game_totalTime = *times.get_first<float*>(2);
        game_frameTime = *times.get_first<float*>(8);
        clockHook = safetyhook::create_inline(clock.get_first(), Clock);
        frameLimit = FixSettings().Int("MAIN.FPSLimit");
        FixSettings().OnChange("MAIN.FPSLimit", []
        {
            frameLimit = FixSettings().Int("MAIN.FPSLimit");
        });
        ready = true;
        FixSettings().OnChange("MAIN.PauseOnFocusLoss", []
        {
            if (const auto window = Window())
                PostMessageW(window, WM_NULL, 0, 0);
        });
        return true;
    }
}
