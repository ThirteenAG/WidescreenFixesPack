module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"

export module WindowMode;


export namespace CondemnedWindow
{
    inline int Mode = 0;
    inline decltype(&SetWindowPos) OriginalPosition = SetWindowPos;
    inline SafetyHookMid SelectionHook, ClientSelectionHook;

    inline RECT Frame(HWND window, DWORD style, DWORD extended)
    {
        using AdjustForDpi = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
        using GetDpi = UINT(WINAPI*)(HWND);
        static const auto user = GetModuleHandleW(L"user32.dll");
        static const auto adjust = reinterpret_cast<AdjustForDpi>(GetProcAddress(user, "AdjustWindowRectExForDpi"));
        static const auto getDpi = reinterpret_cast<GetDpi>(GetProcAddress(user, "GetDpiForWindow"));
        RECT frame{};
        const UINT dpi = getDpi ? getDpi(window) : 0;
        if (!adjust || !dpi || !adjust(&frame, style, FALSE, extended, dpi))
            AdjustWindowRectEx(&frame, style, FALSE, extended);
        return frame;
    }

    // The renderer sizes the window for its client size with the frame of an overlapped window (AdjustWindowRect
    // with WS_OVERLAPPEDWINDOW): that client size gets the frame of the window's real style, centred on its monitor.
    // A client as big as the monitor lies exactly on it with the frame outside. Borderless covers the monitor.
    inline BOOL WINAPI Position(HWND window, HWND after, int x, int y, int width, int height, UINT flags)
    {
        if (Mode && window && !(flags & SWP_NOSIZE))
        {
            MONITORINFO monitor{ sizeof(monitor) };
            if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
            {
                const auto& bounds = monitor.rcMonitor;
                const int monitorWidth = bounds.right - bounds.left, monitorHeight = bounds.bottom - bounds.top;
                if (Mode == 2)
                {
                    x = bounds.left;
                    y = bounds.top;
                    width = monitorWidth;
                    height = monitorHeight;
                }
                else
                {
                    RECT assumed{};
                    AdjustWindowRect(&assumed, WS_OVERLAPPEDWINDOW, FALSE);
                    const int clientWidth = width - (assumed.right - assumed.left);
                    const int clientHeight = height - (assumed.bottom - assumed.top);
                    const auto frame = Frame(window, DWORD(GetWindowLongW(window, GWL_STYLE)), DWORD(GetWindowLongW(window, GWL_EXSTYLE)));
                    width = clientWidth + frame.right - frame.left;
                    height = clientHeight + frame.bottom - frame.top;
                    x = bounds.left + (monitorWidth - clientWidth) / 2 + frame.left;
                    y = bounds.top + (monitorHeight - clientHeight) / 2 + frame.top;
                    if (clientWidth < monitorWidth || clientHeight < monitorHeight)
                    {
                        // A smaller window keeps its title bar on the monitor
                        x = (std::max)(x, int(bounds.left));
                        y = (std::max)(y, int(bounds.top));
                    }
                }
                flags &= ~(SWP_NOMOVE | SWP_NOSIZE);
            }
            using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
            static const auto setAttribute = []()
            {
                auto dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                return dwm ? reinterpret_cast<SetAttribute>(GetProcAddress(dwm, "DwmSetWindowAttribute")) : nullptr;
            }();
            if (setAttribute)
            {
                const DWORD square = 1;
                setAttribute(window, 33, &square, sizeof(square));
            }
        }
        return OriginalPosition(window, after, x, y, width, height, flags);
    }

    inline uint32_t* RectangleStyle = nullptr;
    inline uint32_t FramedStyle = 0, CreatedStyle = 0;
    inline void(__cdecl* RestartRender)() = nullptr;
    inline void(__cdecl* RunConsole)(const char*) = nullptr;
    inline uint32_t WindowedWidth = 0, WindowedHeight = 0;

    // The game client's own steps after a resolution change in its Display options: the interface takes the new screen
    // size and the player camera the new view rectangle
    struct Client
    {
        void** api;
        void** interfaceManager;
        void** playerManager;
        void(__thiscall* screenChanged)(void*);
        void*(__thiscall* viewRectangle)(void*, void*);
    };
    inline Client GameClient{};

    inline void UpdateClient()
    {
        if (!GameClient.api || !*GameClient.api || !*GameClient.interfaceManager)
            return;
        GameClient.screenChanged(*GameClient.interfaceManager);
        auto player = static_cast<uint8_t*>(*GameClient.playerManager);
        auto cameraOwner = player ? *reinterpret_cast<uint8_t**>(player + 0x28) : nullptr;
        if (!cameraOwner)
            return;
        uint8_t rectangle[16]{};
        auto view = GameClient.viewRectangle(*GameClient.interfaceManager, rectangle);
        using SetCameraRect = void(__cdecl*)(void*, void*);
        auto setCameraRect = *reinterpret_cast<SetCameraRect*>(static_cast<uint8_t*>(*GameClient.api) + 0x68);
        setCameraRect(*reinterpret_cast<void**>(cameraOwner + 0x0C), view);
    }

    // The engine's RestartRender: shuts the renderer down and starts it again, which reads the mode, sizes the window
    // and creates the device again, as when the game returns from the background
    inline void Apply(HWND window, int mode)
    {
        mode = std::clamp(mode, 0, 2);
        if (mode == Mode || !window)
            return;
        // Borderless set the engine's ScreenWidth and ScreenHeight to the monitor's size: the other modes get the
        // configured size back
        if (Mode == 2 && WindowedWidth && WindowedHeight)
        {
            char command[64];
            sprintf_s(command, "ScreenWidth %u", WindowedWidth);
            RunConsole(command);
            sprintf_s(command, "ScreenHeight %u", WindowedHeight);
            RunConsole(command);
        }
        Mode = mode;
        injector::WriteMemory<uint32_t>(RectangleStyle, Mode == 2 ? WS_POPUP : FramedStyle, true);
        SetWindowLongW(window, GWL_STYLE, LONG((Mode == 2 ? WS_POPUP : CreatedStyle) | WS_VISIBLE));
        SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        RestartRender();
        UpdateClient();
    }

    inline void Install(int mode)
    {
        auto selection = hook::pattern("8B 0D ? ? ? ? 85 C9 A3 ? ? ? ? A1 ? ? ? ? 0F 95 C3 85 C0 88 5C 24 10");
        auto sizing = hook::pattern("68 00 02 00 00 2B CA 51 2B F0 56 52 8B 15 ? ? ? ? 50 6A 00 52 FF 15");
        auto rectangleStyle = hook::pattern("68 ? ? ? ? 8D 4C 24 0C 03 C7 51");
        auto windowStyle = hook::pattern("68 ? ? ? ? 52 68 ? ? ? ? 53");
        auto restart = hook::pattern("E8 ? ? ? ? 8B 0D ? ? ? ? E8 ? ? ? ? 85 C0 74 11 8B 0D ? ? ? ? 0D 00 00 00 04 50");
        auto console = hook::pattern("68 C8 00 00 00 50 E8 ? ? ? ? 8D 4C 24 20 51 E8 ? ? ? ? 8B 15");
        RunConsole = reinterpret_cast<decltype(RunConsole)>(injector::GetBranchDestination(console.get_first(16)).as_int()); //0x416400
        auto positionSlot = *sizing.get_first<decltype(&SetWindowPos)*>(24);
        RectangleStyle = rectangleStyle.get_first<uint32_t>(1);
        FramedStyle = *RectangleStyle;
        CreatedStyle = *windowStyle.get_first<uint32_t>(1);
        RestartRender = reinterpret_cast<decltype(RestartRender)>(restart.get_first()); //0x415DC0
        Mode = std::clamp(mode, 0, 2);
        // Override the renderer's native Windowed decision after configuration is read. Borderless renders at the
        // monitor's resolution instead of the configured one, which the covering window would stretch.
        SelectionHook = safetyhook::create_mid(selection.get_first(6), [](SafetyHookContext& context)
        {
            context.ecx = Mode != 0;
            auto& width = *reinterpret_cast<uint32_t*>(context.edi + 0x84);
            auto& height = *reinterpret_cast<uint32_t*>(context.edi + 0x88);
            if (Mode != 2 || !WindowedWidth)
            {
                WindowedWidth = width;
                WindowedHeight = height;
            }
            if (Mode != 2)
                return;
            MONITORINFO monitor{ sizeof(monitor) };
            const auto window = *reinterpret_cast<HWND*>(context.edi + 0x94);
            if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor))
            {
                width = monitor.rcMonitor.right - monitor.rcMonitor.left;
                height = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
            }
        });
        OriginalPosition = *positionSlot;
        injector::WriteMemory<decltype(&SetWindowPos)>(positionSlot, Position, true);
        if (Mode == 2)
        {
            injector::WriteMemory<uint32_t>(RectangleStyle, WS_POPUP, true);
            injector::WriteMemory<uint32_t>(windowStyle.get_first<uint32_t>(1), WS_POPUP, true);
        }
    }

    // The game's display setup reads the Windowed console variable itself: without it, it makes the window a
    // desktop-sized popup and clips the cursor to it. It follows the window mode instead.
    inline void InstallClient(HMODULE gameClient)
    {
        auto pattern = hook::pattern(gameClient, "33 F6 8D 44 24 08 50 FF 15 ? ? ? ? 8B 3D ? ? ? ? 50 FF D7 85 F6");
        ClientSelectionHook = safetyhook::create_mid(pattern.get_first(2), [](SafetyHookContext& context)
        {
            if (Mode != 0)
                context.esi = 0;
        });

        auto resolution = hook::pattern(gameClient, "8B 15 ? ? ? ? 56 FF 52 44 8B 0D ? ? ? ? 83 C4 04 E8 ? ? ? ? A1 ? ? ? ? 85 C0 74 2C 8B 48 28 85 C9 74 25 8B 1D ? ? ? ? 8B C1 8B 70 0C 8D 4C 24 18 51 8B 0D ? ? ? ? 83 C3 68 E8");
        GameClient.api = *resolution.get_first<void**>(2);
        GameClient.interfaceManager = *resolution.get_first<void**>(12);
        GameClient.playerManager = *resolution.get_first<void**>(25);
        GameClient.screenChanged = reinterpret_cast<decltype(GameClient.screenChanged)>(injector::GetBranchDestination(resolution.get_first(19)).as_int());
        GameClient.viewRectangle = reinterpret_cast<decltype(GameClient.viewRectangle)>(injector::GetBranchDestination(resolution.get_first(65)).as_int()); //0x100AFA3C
    }
}
