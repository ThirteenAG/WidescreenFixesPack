module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

export module DeveloperOverlay;

import ComVars;

#pragma comment(lib, "version.lib")

// Free camera (Ctrl+B, developer builds): the camera controller (uCameraCtrl) of each viewport ends its update with the
// view it hands to the renderer: vertical FOV +0x4C (degrees), eye +0x50, up +0x60, target +0x70. The controller of
// the first viewport flies; the game's input reads nothing meanwhile, as with the overlay.

namespace
{
    // The viewport manager: the camera of the first viewport at +0x34, the player slot of the first viewport at +0xCF0
    constexpr uint32_t ViewportCamera = 0x34;
    constexpr uint32_t ViewportPlayerSlot = 0xCF0;
    // sPlayer: the eight player characters at +0x24; a character's position (uCoord mPos) at +0x50
    GameRef<uintptr_t> PlayerManager;
    constexpr uint32_t PlayerList = 0x24;
    constexpr uint32_t CharacterPosition = 0x50;
    constexpr uint32_t CamFOV = 0x4C;
    constexpr uint32_t CamEye = 0x50;
    constexpr uint32_t CamUp = 0x60;
    constexpr uint32_t CamTarget = 0x70;

    // The local player's character: the slot the first viewport shows; none outside a stage
    uintptr_t FirstPlayer()
    {
        auto players = PlayerManager.get();
        auto viewports = pViewports.get();
        if (!players || !viewports)
            return 0;
        auto slot = *reinterpret_cast<int32_t*>(viewports + ViewportPlayerSlot);
        if (slot < 0 || slot >= 8)
            return 0;
        auto player = *reinterpret_cast<uintptr_t*>(players + PlayerList + 4 * slot);
        // A unit's state (+0x10, low bits): 1 and 2 are alive
        if (!player || ((*reinterpret_cast<uint32_t*>(player + 0x10) & 7) != 1 && (*reinterpret_cast<uint32_t*>(player + 0x10) & 7) != 2))
            return 0;
        return player;
    }

    // The menu moves the player from the overlay's thread; the move is made in the player manager's update
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;

    // sPlayer's update, slot 6 of its table (replaced; the previous entry is called)
    float*(__fastcall* PlayerUpdateNext)(uintptr_t, void*) = nullptr;
    float* __fastcall PlayerUpdate(uintptr_t manager, void* edx)
    {
        {
            std::lock_guard lock(TeleportMutex);
            if (PendingTeleport)
            {
                if (auto player = FirstPlayer())
                    *reinterpret_cast<asi_debug::Vector*>(player + CharacterPosition) = *PendingTeleport;
                PendingTeleport.reset();
            }
        }
        return PlayerUpdateNext(manager, edx);
    }

    // uCameraCtrl's update, slot 21 of its table. The table entry is replaced and the previous one called, so hooks on
    // the function itself still run.
    void(__fastcall* CameraUpdateNext)(uintptr_t, void*, int, int) = nullptr;
    void __fastcall CameraUpdate(uintptr_t controller, void* edx, int a, int b)
    {
        CameraUpdateNext(controller, edx, a, b);

        auto viewports = pViewports.get();
        if (!viewports || *reinterpret_cast<uintptr_t*>(viewports + ViewportCamera) != controller)
            return;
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
        const float distance = (std::max)((target - eye).Length(), 1.0f);
        auto forward = (target - eye).Normalized();
        auto& fov = *reinterpret_cast<float*>(controller + CamFOV);
        if (asi_debug::FreeCamera::Update(dt, eye, forward, up, &fov))
        {
            vector(CamEye) = eye;
            vector(CamTarget) = eye + forward * distance;
            vector(CamUp) = up;
        }
    }
}

export namespace RE6Overlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    float actualFPS = 0.0f;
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
            if (message == WM_KEYUP || message == WM_SYSKEYUP)
                InterlockedExchange(&HotkeyDown, 0);
            else if (!(lParam & (1u << 30)) && Active(window) &&
                !InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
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

    constexpr wchar_t WindowProperty[] = L"ResidentEvil6.FusionFix.Overlay.Window";
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto original = reinterpret_cast<WNDPROC>(GetPropW(window, WindowProperty));
        if (!original) return DefWindowProcW(window, message, wParam, lParam);
        if (message != WM_NCDESTROY) WindowCursor::Attach(window);
        LRESULT result = 0;
        if (Message(window, message, wParam, lParam, result)) return result;
        if constexpr (WFP::DeveloperOverlay)
        {
            // Ctrl+B from the window's messages only: the camera's own keyboard polling could see the same press in
            // a camera update before this message arrives and switch it back
            static bool ctrl = false;
            if ((message == WM_KEYDOWN || message == WM_KEYUP) && wParam == VK_CONTROL)
                ctrl = message == WM_KEYDOWN;
            if (message == WM_KILLFOCUS)
                ctrl = false;
            if (message == WM_KEYDOWN && wParam == 'B' && (ctrl || GetKeyState(VK_CONTROL) < 0))
            {
                if (!(lParam & (1 << 30)))
                    asi_debug::FreeCamera::Toggle();
                return 0;
            }
            if (asi_debug::FreeCamera::Message(message, wParam, lParam))
                return 0;
        }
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

    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    // The overlay alone (the cursor is shown for it)
    bool OverlayOpen()
    {
        return Overlay.BlocksInput();
    }

    void InstallDebug()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        // The constructor of uCameraCtrl sets its table: mov dword ptr [esi], table
        auto table = *hook::pattern("C7 06 ? ? ? ? E8 ? ? ? ? 8D 8E C0 01 00 00 C7 86 C0 01 00 00").get_first<void**>(2);
        CameraUpdateNext = reinterpret_cast<decltype(CameraUpdateNext)>(table[21]);
        injector::WriteMemory(&table[21], reinterpret_cast<void*>(CameraUpdate), true);
        // sPlayer's destructor: mov dword ptr [esi], table ... mov sPlayer, 0
        auto players = hook::pattern("56 8B F1 C7 06 ? ? ? ? FF 15 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00");
        PlayerManager.SetAddress(*players.get_first<uintptr_t*>(17));
        auto playerTable = *players.get_first<void**>(5);
        PlayerUpdateNext = reinterpret_cast<decltype(PlayerUpdateNext)>(playerTable[6]);
        injector::WriteMemory(&playerTable[6], reinterpret_cast<void*>(PlayerUpdate), true);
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
            } });
        asi_debug::FreeCamera::hotkey = 0;      // Ctrl+B comes from the window procedure
        asi_debug::FreeCamera::speed = 300.0f;
        asi_debug::FreeCamera::maxSpeed = 3000.0f;
        asi_debug::AddMenuPage();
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
