module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/D3D9Options.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module Overlay;

import FrameRate;
import ButtonIcons;

// The developer overlay (Ctrl+F10, handled by the overlay in the window procedure) on the game's Direct3D 9 device. While it has the keyboard and mouse, the game's
// input sees its window as unfocused, as it does when another window is active: it reads nothing.
//
// Free camera (Ctrl+B, developer builds): each player's camera controller (uCameraCtrl) ends its update with the view
// it hands to the renderer: eye +0x30, up +0x40, target +0x50, vertical FOV +0x24 (degrees). The controller
// of the first viewport flies; the game's input reads nothing meanwhile, as with the overlay.

namespace
{
    asi_overlay::D3D9Overlay Instance;
    IDirect3DDevice9* CurrentDevice = nullptr;
    float FrameRate = 0.0f;
    std::atomic<HWND> CursorWindow{ nullptr };
    std::atomic<int> WheelDelta{ 0 };      // wheel movement since the Plugins menu last read it

    BOOL WINAPI NativeClip(const RECT*)
    {
        return TRUE;
    }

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

    constexpr wchar_t WindowProperty[] = L"ResidentEvil5.FusionFix.Overlay.Window";
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto original = reinterpret_cast<WNDPROC>(GetPropW(window, WindowProperty));
        if (!original)
            return DefWindowProcW(window, message, wParam, lParam);
        if (message == WM_NULL && CursorWindow.load() != window)
        {
            WindowCursor::Attach(window);
            if (WindowCursor::Window == window)
                CursorWindow.store(window);
        }
        if (message == WM_MOUSEWHEEL)
            WheelDelta += GET_WHEEL_DELTA_WPARAM(wParam);
        if (message == WM_NCDESTROY && CursorWindow.load() == window)
            CursorWindow.store(nullptr);
        LRESULT result = 0;
        if (Instance.Message(window, message, wParam, lParam, result))
            return result;
        if constexpr (WFP::DeveloperOverlay)
        {
            if (asi_debug::FreeCamera::Message(message, wParam, lParam))
                return 0;
        }
        if (message == WM_NCDESTROY)
            RemovePropW(window, WindowProperty);
        return CallWindowProcW(original, window, message, wParam, lParam);
    }

    void AttachWindow(HWND window)
    {
        if (!window || GetPropW(window, WindowProperty))
            return;
        auto original = GetWindowLongPtrW(window, GWLP_WNDPROC);
        if (!original || !SetPropW(window, WindowProperty, reinterpret_cast<HANDLE>(original)))
            return;
        SetLastError(0);
        if (!SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)) && GetLastError())
            RemovePropW(window, WindowProperty);
    }

    void Frame(IDirect3DDevice9* device)
    {
        D3DDEVICE_CREATION_PARAMETERS parameters{};
        if (!device || FAILED(device->GetCreationParameters(&parameters)))
            return;
        const auto window = parameters.hFocusWindow;
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process != GetCurrentProcessId())
            return;
        FrameRate::Frame(window);
        ButtonIcons::Frame(device);
        AttachWindow(window);
        asi_debug::FreeCamera::window = window;
        if (CursorWindow.load() != window)
            PostMessageW(window, WM_NULL, 0, 0);
        CursorConfinement::Suspend(Instance.BlocksInput());

        if constexpr (!WFP::DeveloperOverlay)
            return;
        static LARGE_INTEGER frequency{}, start{};
        static uint32_t frames = 0;
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        ++frames;
        if (!start.QuadPart)
            start = now, frames = 0;
        else if (now.QuadPart - start.QuadPart >= frequency.QuadPart)
        {
            FrameRate = float(frames * double(frequency.QuadPart) / double(now.QuadPart - start.QuadPart));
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
                ui.Value("Frame rate", std::to_string(int(std::lround(FrameRate))));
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
            Instance.Present(device, ThisModule());
    }

    // sBioCamera: the camera of each viewport
    GameRef<uintptr_t> BioCamera;
    // The player manager: the four player characters at +0x24; a character's position at +0x30
    GameRef<uintptr_t> PlayerManager;
    constexpr uint32_t PlayerList = 0x24;
    constexpr uint32_t CharacterPosition = 0x30;

    uintptr_t FirstPlayer()
    {
        auto players = PlayerManager.get();
        return players ? *reinterpret_cast<uintptr_t*>(players + PlayerList) : 0;
    }

    // The menu moves the player from the overlay's thread; the move is made in the camera's update, on the game's
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    constexpr uint32_t ViewportCamera = 0x34;
    constexpr uint32_t CamFOV = 0x24;
    constexpr uint32_t CamEye = 0x30;
    constexpr uint32_t CamUp = 0x40;
    constexpr uint32_t CamTarget = 0x50;

    // uCameraCtrl::Update, slot 16 of the controller's table. The table entry is replaced and the previous one called,
    // so hooks on the function itself (the modern controls have one) still run.
    void(__fastcall* CameraUpdateNext)(uintptr_t, void*, int) = nullptr;
    void __fastcall CameraUpdate(uintptr_t controller, void* edx, int frames)
    {
        CameraUpdateNext(controller, edx, frames);

        // Only the first player's view: the camera of the first viewport of sBioCamera
        if (!BioCamera || *reinterpret_cast<uintptr_t*>(BioCamera + ViewportCamera) != controller)
            return;
        {
            std::lock_guard lock(TeleportMutex);
            if (PendingTeleport)
            {
                if (auto player = FirstPlayer())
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
        }
    }

    // The game's "window has focus" test (minimized, foreground, active); the input reads nothing without it
    bool(__fastcall* FocusTest)(uintptr_t, void*) = nullptr;
    SafetyHookInline HasFocusHook;
    bool __fastcall HasFocus(uintptr_t main, void*)
    {
        return !Instance.BlocksInput() && !asi_debug::FreeCamera::BlocksGameInput() && HasFocusHook.unsafe_thiscall<bool>(main);
    }
}

export namespace Overlay
{
    // The game's own focus test without the overlay's block (for the pause checks)
    bool HasFocus(uintptr_t main)
    {
        return HasFocusHook ? HasFocusHook.unsafe_thiscall<bool>(main) : FocusTest(main, nullptr);
    }

    bool BlocksInput()
    {
        return Instance.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    // The raw wheel movement of the game window since the last call
    int TakeWheel()
    {
        return WheelDelta.exchange(0);
    }

    void Init()
    {
        auto focus = hook::pattern("80 B9 48 05 01 00 00 74 03 32 C0 C3 80 B9 49 05 01 00 00");
        FocusTest = focus.get_first<bool __fastcall(uintptr_t, void*)>();
        D3D9Options::frame = Frame;
        D3D9Options::beforeReset = [](IDirect3DDevice9* device)
        {
            if (device == CurrentDevice)
                Instance.BeforeReset();
        };
        D3D9Options::HookCreation();
        WindowCursor::Initialize(FixSettings());
        IATHook::Replace(GetModuleHandleW(nullptr), "USER32.dll", std::forward_as_tuple("ClipCursor", NativeClip));
        if constexpr (WFP::DeveloperOverlay)
        {
            HasFocusHook = safetyhook::create_inline(focus.get_first(), ::HasFocus);
            // The constructor of uCameraCtrl sets its table: mov dword ptr [esi], table
            auto table = *hook::pattern("8D BE C0 01 00 00 8B CF C7 06 ? ? ? ? E8").get_first<void**>(10);
            BioCamera.SetAddress(*hook::get_pattern<uintptr_t*>("8B 0D ? ? ? ? F3 0F 59 F1 F3 0F 11 7C 24", 2));
            CameraUpdateNext = reinterpret_cast<decltype(CameraUpdateNext)>(table[16]);
            injector::WriteMemory(&table[16], reinterpret_cast<void*>(CameraUpdate), true);
            PlayerManager.SetAddress(*hook::get_pattern<uintptr_t*>("8B 44 24 08 8B 0D ? ? ? ? 56 50 E8 ? ? ? ? 8B F0 85 F6 74 ? 8B 86 64 2D 00 00", 6));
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
            asi_debug::FreeCamera::speed = 300.0f;
            asi_debug::FreeCamera::maxSpeed = 3000.0f;
            asi_debug::AddMenuPage();
        }
    }
}
