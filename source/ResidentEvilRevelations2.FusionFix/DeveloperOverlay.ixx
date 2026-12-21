module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/DebugPage.hpp"

export module DeveloperOverlay;

import ComVars;

#pragma comment(lib, "version.lib")

namespace
{
    // The player list (sPlayer); the getter returns the first player the user controls
    GameRef<uintptr_t> Players;
    const uint8_t* (__thiscall* GetPlayer)(uintptr_t) = nullptr;
    constexpr uint32_t CharacterPosition = 0x40;

    uintptr_t FirstPlayer()
    {
        auto players = Players.get();
        return players ? reinterpret_cast<uintptr_t>(GetPlayer(players)) : 0;
    }

    // The menu moves the player from the overlay's thread; the move is made in the camera's update
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    ULONGLONG PendingSince = 0;

    // The time the free camera last moved the player's view: menus and loading screens update other cameras, and
    // the game keeps its input there
    std::atomic<ULONGLONG> LastFlight{ 0 };

    // uCameraCtrl publishes the view it hands to the renderer: vertical FOV +0x3C (degrees), eye +0x40, up +0x50,
    // target +0x60. sBioCamera holds the first player's controller at +0x34.
    constexpr uint32_t ViewportCamera = 0x34;
    constexpr uint32_t CamFOV = 0x3C;
    constexpr uint32_t CamEye = 0x40;
    constexpr uint32_t CamUp = 0x50;
    constexpr uint32_t CamTarget = 0x60;

    // uCameraCtrl::move, slot 21 of the controller's table. The table entry is replaced and the previous one called,
    // so hooks on the function itself still run.
    int(__fastcall* CameraUpdateNext)(uintptr_t, void*, float, float) = nullptr;
    int __fastcall CameraUpdate(uintptr_t controller, void* edx, float a, float b)
    {
        const auto result = CameraUpdateNext(controller, edx, a, b);
        auto system = pCameraSystem.get();
        if (!system || *reinterpret_cast<uintptr_t*>(system + ViewportCamera) != controller)
            return result;
        {
            std::lock_guard lock(TeleportMutex);
            if (PendingTeleport)
            {
                auto player = FirstPlayer();
                if (player && GetTickCount64() - PendingSince < 1000)
                    *reinterpret_cast<asi_debug::Vector*>(player + CharacterPosition) = *PendingTeleport;
                PendingTeleport.reset();
            }
        }
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        auto vector = [controller](uint32_t offset) -> asi_debug::Vector&
        {
            return *reinterpret_cast<asi_debug::Vector*>(controller + offset);
        };
        auto eye = vector(CamEye);
        auto target = vector(CamTarget);
        auto up = vector(CamUp);
        auto toTarget = target - eye;
        const float distance = (std::max)(toTarget.Length(), 1.0f);
        auto forward = toTarget.Normalized();
        auto& fov = *reinterpret_cast<float*>(controller + CamFOV);
        if (asi_debug::FreeCamera::Update(dt, eye, forward, up, &fov))
        {
            vector(CamEye) = eye;
            vector(CamTarget) = eye + forward * distance;
            vector(CamUp) = up;
            LastFlight = GetTickCount64();
        }
        return result;
    }
}

export namespace Rev2Overlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    float actualFPS = 0.0f;
    std::atomic<HWND> cursorWindow{ nullptr };
    std::atomic<bool> PauseOnFocusLoss{ true };
    std::function<void(HWND)> FocusSettingChanged;

    UINT FocusSettingMessage()
    {
        static const UINT message = RegisterWindowMessageW(L"ResidentEvilRevelations2.FusionFix.FocusSetting");
        return message;
    }
    LONG HotkeyDown = 0, HotkeyRequested = 0;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    std::string BuildTime()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(ThisModule(), path, DWORD(std::size(path)));
        DWORD ignored = 0;
        const auto size = GetFileVersionInfoSizeW(path, &ignored);
        std::vector<uint8_t> data(size);
        if (!size || !GetFileVersionInfoW(path, 0, size, data.data()))
            return "Unknown";
        wchar_t* value = nullptr;
        UINT length = 0;
        if (!VerQueryValueW(data.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&value), &length) || !value)
            return "Unknown";
        return asi_settings::text::Narrow(value);
    }

    void BeforeReset(IDirect3DDevice9* device)
    {
        if (device == CurrentDevice) Overlay.BeforeReset();
    }

    bool Active(HWND window)
    {
        const auto foreground = GetForegroundWindow();
        DWORD process = 0;
        GetWindowThreadProcessId(foreground, &process);
        return process == GetCurrentProcessId() && (foreground == window || GetAncestor(foreground, GA_ROOTOWNER) == window);
    }

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            result = 0;
            return true;
        }
        return Overlay.Message(window, message, wParam, lParam, result);
    }

    void Keyboard(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        const bool down = window && Active(window) &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down)
        {
            if (!InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
        }
        else
            InterlockedExchange(&HotkeyDown, 0);
        if (InterlockedExchange(&HotkeyRequested, 0) && window && Active(window))
            Overlay.SetOpen(!Overlay.IsOpen());
    }

    constexpr wchar_t WindowProperty[] = L"ResidentEvilRevelations2.FusionFix.Overlay.Window";
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto original = reinterpret_cast<WNDPROC>(GetPropW(window, WindowProperty));
        if (!original) return DefWindowProcW(window, message, wParam, lParam);
        const auto focusMessage = FocusSettingMessage();
        if (focusMessage && message == focusMessage)
        {
            if (FocusSettingChanged)
                FocusSettingChanged(window);
            return 0;
        }
        if (message == WM_NULL && cursorWindow.load() != window)
        {
            WindowCursor::Attach(window);
            cursorWindow.store(window);
        }
        if (message == WM_NCDESTROY && cursorWindow.load() == window)
            cursorWindow.store(nullptr);
        LRESULT result = 0;
        if (Message(window, message, wParam, lParam, result)) return result;
        if (message == WM_NCDESTROY) RemovePropW(window, WindowProperty);
        return CallWindowProcW(original, window, message, wParam, lParam);
    }
    void AttachWindow(HWND window)
    {
        if (!window || GetPropW(window, WindowProperty)) return;
        auto original = GetWindowLongPtrW(window, GWLP_WNDPROC);
        if (!original || !SetPropW(window, WindowProperty, reinterpret_cast<HANDLE>(original))) return;
        SetLastError(0);
        if (!SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)) && GetLastError())
            RemovePropW(window, WindowProperty);
    }

    void InstallDebug()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        // uCameraCtrl's constructor: mov dword ptr [esi], table
        auto table = *hook::pattern("8D 8E D0 01 00 00 C7 06 ? ? ? ? E8 ? ? ? ? 8D 8E 50 28 00 00").get_first<void**>(8);
        CameraUpdateNext = reinterpret_cast<decltype(CameraUpdateNext)>(table[21]);
        injector::WriteMemory(&table[21], reinterpret_cast<void*>(CameraUpdate), true);
        auto manager = hook::pattern("8B 0D ? ? ? ? 56 E8 ? ? ? ? 85 C0 74 7B 8B C8");
        Players.SetAddress(*manager.get_first<uintptr_t*>(2));
        auto getter = hook::pattern("33 C0 8D 51 20 56 8B 32 85 F6 74 09 83 BE 20 79 00 00 00 74 0D 40 83 C2 04 83 F8 08");
        GetPlayer = reinterpret_cast<decltype(GetPlayer)>(getter.get_first());
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                auto player = FirstPlayer();
                if (player)
                    position = *reinterpret_cast<asi_debug::Vector*>(player + CharacterPosition);
                return player != 0;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(TeleportMutex);
                PendingTeleport = position;
                PendingSince = GetTickCount64();
            } });
        asi_debug::FreeCamera::speed = 300.0f;
        asi_debug::FreeCamera::maxSpeed = 3000.0f;
        asi_debug::AddMenuPage();
    }

    // The overlay is open or the game's window is in the background (without pausing): the cursor is released
    bool ReleasesCursor()
    {
        if (Overlay.BlocksInput())
            return true;
        if (PauseOnFocusLoss.load())
            return false;
        if (const auto window = cursorWindow.load())
            return !Active(window);
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        return process != GetCurrentProcessId();
    }

    bool BlocksInput()
    {
        return ReleasesCursor() || (asi_debug::FreeCamera::BlocksGameInput() && GetTickCount64() - LastFlight.load() < 250);
    }

    void Draw(IDirect3DDevice9* device)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!device)
            return;
        static LARGE_INTEGER frequency{}, start{};
        static uint32_t frames = 0;
        LARGE_INTEGER now{};
        if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        ++frames;
        if (!start.QuadPart) { start = now; frames = 0; }
        else if (frequency.QuadPart > 0 && now.QuadPart - start.QuadPart >= frequency.QuadPart)
        {
            actualFPS = static_cast<float>(frames * static_cast<double>(frequency.QuadPart) / (now.QuadPart - start.QuadPart));
            start = now;
            frames = 0;
        }
        static const bool page = []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 9");
                ui.Value("Frame rate", std::to_string(static_cast<int>(std::lround(actualFPS))));
                IDirect3DSurface9* surface = nullptr;
                if (CurrentDevice && SUCCEEDED(CurrentDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
                {
                    D3DSURFACE_DESC desc{};
                    surface->GetDesc(&desc);
                    surface->Release();
                    ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
                }
            });
            return true;
        }();
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }

}
