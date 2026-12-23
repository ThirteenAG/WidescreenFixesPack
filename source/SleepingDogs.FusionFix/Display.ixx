module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "include/WindowStyle.hpp"
#include "Shared/CursorConfinement.hpp"
#include "Shared/FrameLimit.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"

export module Display;

import Engine;
import Mouse;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif

// The window. The game makes it as large as the chosen resolution plus a frame, wherever Windows puts it, and draws at
// the chosen resolution whatever size the window really got: a window as large as the screen is cut to fit above the
// taskbar and the picture is squeezed into it. Windows also scales the whole picture on screens with a higher DPI.
// Windowed now centres the window on its monitor (at the screen's own size the picture covers the screen and the frame
// lies outside it), Borderless covers the monitor, and the picture is always drawn at the size of the window.
//
// The render thread owns the window. It handles the window's messages once in each frame, which is where the frame
// rate limit waits, before the frame's input is read.

namespace Window
{
    enum Mode
    {
        Windowed = 1,
        Borderless = 2,
    };

    std::atomic<int> nMode = Borderless;
    std::atomic<bool> bModeChanged = false;

    SIZE Client()
    {
        RECT client{};
        GetClientRect(Engine::hWindow, &client);
        return { client.right, client.bottom };
    }

    void Place(int width, int height)
    {
        HWND window = Engine::hWindow;
        const bool borderless = nMode == Borderless;
        const LONG style = WS_VISIBLE | (borderless ? WS_POPUP : WS_OVERLAPPEDWINDOW);
        constexpr LONG StyleMask = WS_POPUP | WS_OVERLAPPEDWINDOW;
        const LONG current = GetWindowLongW(window, GWL_STYLE);
        const bool restyle = (current & StyleMask) != (style & StyleMask);

        if (borderless)
        {
            auto monitor = WindowStyle::MonitorRect(window);
            width = monitor.right - monitor.left;
            height = monitor.bottom - monitor.top;
        }

        auto client = Client();
        if (!borderless && !restyle && client.cx == width && client.cy == height)
            return;
        if (restyle)
        {
            SetWindowLongW(window, GWL_STYLE, style);
            SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
        WindowStyle::Place(window, width, height);
    }

    SafetyHookInline shInitWindow{};
    int InitWindow(void* parameters)
    {
        auto result = shInitWindow.unsafe_call<int>(parameters);
        if (result && !Engine::bFullscreen)
        {
            Place(Engine::nScreenWidth, Engine::nScreenHeight);
            auto client = Client();
            if (client.cx && client.cy)
            {
                Engine::nScreenWidth = int(client.cx);
                Engine::nScreenHeight = int(client.cy);
            }
        }
        return result;
    }

    SafetyHookInline shSetWindow{};
    void SetWindow(int width, int height)
    {
        if (Engine::bFullscreen)
        {
            WindowStyle::Unplace(Engine::hWindow);
            return shSetWindow.unsafe_call<void>(width, height);
        }
        Place(width, height);
    }

    // The mode was changed in the settings; the game follows the window's new size
    void ApplyMode()
    {
        static SIZE windowed{};
        if (!bModeChanged.exchange(false) || Engine::bFullscreen)
            return;
        if (nMode == Borderless)
            windowed = Client();
        else if (!windowed.cx)
        {
            auto monitor = WindowStyle::MonitorRect(Engine::hWindow);
            windowed = { (monitor.right - monitor.left) * 2 / 3, (monitor.bottom - monitor.top) * 2 / 3 };
        }
        Place(windowed.cx, windowed.cy);
    }
}

namespace Frame
{
    std::atomic<int> nLimit = 0;

    void Wait()
    {
        static FrameLimit::Pacer pacer;
        if (int limit = nLimit)
            pacer.Wait(FrameLimit::Rate(limit, Engine::hWindow));
        else
            pacer.Reset();
    }

    // The game handled messages for as long as there were any, and a fast mouse sends them faster than they are handled.
    // The cursor moves once per frame, and the raw reports are read in blocks: a few messages take all of them.
    bool PumpMessages()
    {
        constexpr int RawBlocks = 8;
        MSG message{};
        auto next = [&](UINT first, UINT last)
        {
            if (!PeekMessageA(&message, nullptr, first, last, PM_REMOVE))
                return false;
            if (message.message != WM_QUIT)
            {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
            return true;
        };

        RawMouse::Collect();
        // Windows takes a program that only asks for ranges of messages for a hung one
        PeekMessageA(&message, nullptr, 0, 0, PM_NOREMOVE);
        message = {};
        next(WM_MOUSEMOVE, WM_MOUSEMOVE);
        while (message.message != WM_QUIT && (next(WM_NULL, WM_INPUT - 1) || next(WM_INPUT + 1, WM_MOUSEMOVE - 1) || next(WM_MOUSEMOVE + 1, UINT_MAX)))
        {
        }
        for (int i = 0; i < RawBlocks && message.message != WM_QUIT && next(WM_INPUT, WM_INPUT); ++i)
        {
        }
        if (message.message != WM_QUIT)
            return false;
        PostQuitMessage(int(message.wParam));
        return true;
    }

    SafetyHookInline shHandleMessages{};
    void HandleMessages(bool* quit)
    {
        Wait();
        Window::ApplyMode();
        const bool exit = PumpMessages();
        if (quit)
            *quit = exit;
        if (exit)
            RWGTA::UpdateCheck::OnExit();
        WFP::onGameProcessEvent().executeAll();
#ifdef ASI_OVERLAY
        CursorConfinement::Suspend(DeveloperOverlay::Open());
#endif
        CursorConfinement::Frame(Engine::hWindow);
    }
}

class Display
{
public:
    Display()
    {
        WFP::onInitEvent() += []()
        {
            auto readMode = []()
            {
                Window::nMode = FixSettings().Int("MAIN.WindowMode");
                Window::bModeChanged = true;
            };
            readMode();
            Window::bModeChanged = false;
            FixSettings().OnChange("MAIN.WindowMode", readMode);

            auto readLimit = []() { Frame::nLimit = FixSettings().Int("MAIN.FPSLimit"); };
            readLimit();
            FixSettings().OnChange("MAIN.FPSLimit", readLimit);

            auto readConfine = []() { CursorConfinement::SetEnabled(FixSettings().Bool("MAIN.ConfineCursor")); };
            readConfine();
            FixSettings().OnChange("MAIN.ConfineCursor", readConfine);

            auto initWindow = hook::pattern("4C 8B DC 49 89 5B 08 49 89 73 10 57 48 81 EC D0 00 00 00");
            Window::shInitWindow = safetyhook::create_inline(initWindow.get_first(), Window::InitWindow);

            auto setWindow = hook::pattern("48 89 5C 24 08 57 48 83 EC 50 8B F9");
            Window::shSetWindow = safetyhook::create_inline(setWindow.get_first(), Window::SetWindow);

            // After the window got its new size: the picture takes the size the window really has
            auto newSize = hook::pattern("48 8B 0D ? ? ? ? 48 85 C9 74 ? 48 8B 01 FF 50 10 4C 89 35 ? ? ? ? 48 8B 0D");
            static auto shNewSize = safetyhook::create_mid(newSize.get_first(), [](SafetyHookContext& regs)
            {
                auto client = Window::Client();
                if (!Engine::bFullscreen && client.cx && client.cy)
                {
                    regs.rsi = client.cx;
                    regs.rdi = client.cy;
                }
            });

            auto handleMessages = hook::pattern("40 53 48 83 EC 60 48 8B D9 48 8D 4C 24 30");
            Frame::shHandleMessages = safetyhook::create_inline(handleMessages.get_first(), Frame::HandleMessages);
        };

        WFP::onShutdownEvent() += []() { CursorConfinement::Shutdown(); };
    }
} Display;
