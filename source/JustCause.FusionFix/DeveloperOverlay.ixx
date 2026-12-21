module;
#include <stdafx.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/Debug.hpp"
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>

export module DeveloperOverlay;
import Imports;


#pragma comment(lib, "version.lib")

export namespace JCOverlay
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline LONG HotkeyDown = 0, HotkeyRequested = 0;
    inline SafetyHookInline CreateDeviceHook;

    // Devices of different classes (a pad wrapper, the system mouse) have tables of their own: one hook per function
    struct DeviceHooks
    {
        void* state = nullptr;
        void* data = nullptr;
        SafetyHookInline stateHook, dataHook;
    };
    inline std::array<DeviceHooks, 8> Devices;
    inline std::atomic<size_t> DeviceCount{ 0 };

    inline DeviceHooks& HooksOf(void* device)
    {
        const auto table = *reinterpret_cast<void***>(device);
        const size_t count = DeviceCount.load();
        for (size_t i = 0; i < count; ++i)
        {
            if (Devices[i].state == table[9])
                return Devices[i];
        }
        return Devices[0];
    }
    inline std::atomic<void*> Mouse{ nullptr };
    constexpr GUID SysMouse{ 0x6F1D2B60, 0xD5A0, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };
    inline HRESULT(WINAPI* NativeCreate)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN) = nullptr;

    inline HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    inline std::string BuildTime()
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

    inline bool BlocksInput()
    {
        return Overlay.BlocksInput();
    }

    // The game sees no input while the overlay has it or the free camera flies
    inline bool BlocksGameInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    inline bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            if (message == WM_KEYUP || message == WM_SYSKEYUP)
                InterlockedExchange(&HotkeyDown, 0);
            else if (!(lParam & (1u << 30)) && GetForegroundWindow() == window &&
                !InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
            result = 0;
            return true;
        }
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        asi_debug::FreeCamera::window = window;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
        return false;
    }

    // The game reads the keyboard through DirectInput, so the hotkey is also polled once per frame
    inline void Keyboard(HWND window)
    {
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down)
        {
            if (!InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
        }
        else
            InterlockedExchange(&HotkeyDown, 0);
        if (InterlockedExchange(&HotkeyRequested, 0) && window && GetForegroundWindow() == window)
            Overlay.SetOpen(!Overlay.IsOpen());
    }

    inline void BeforeReset(IDirect3DDevice9* device)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
    }

    inline void Present(IDirect3DDevice9* device, HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!device)
            return;
        static const bool page = []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 9");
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
        Keyboard(window);
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }

    // Nothing reaches the game's DirectInput devices while the overlay has input or the free camera flies
    // A wrapper's device calls the device it wraps: only the outermost call reads and blocks
    inline thread_local int DeviceDepth = 0;

    inline HRESULT WINAPI DeviceState(void* device, DWORD size, void* data)
    {
        ++DeviceDepth;
        const auto result = HooksOf(device).stateHook.stdcall<HRESULT>(device, size, data);
        if (--DeviceDepth)
            return result;
        // A mouse state (DIMOUSESTATE or DIMOUSESTATE2) turns the free camera
        if (SUCCEEDED(result) && data && (size == 16 || size == 20) && asi_debug::FreeCamera::Active() && !BlocksInput())
            asi_debug::FreeCamera::AddMouse(static_cast<LONG*>(data)[0], static_cast<LONG*>(data)[1]);
        if (SUCCEEDED(result) && data && BlocksGameInput())
            std::memset(data, 0, size);
        return result;
    }

    inline HRESULT WINAPI DeviceData(void* device, DWORD size, void* data, DWORD* count, DWORD flags)
    {
        ++DeviceDepth;
        const auto result = HooksOf(device).dataHook.stdcall<HRESULT>(device, size, data, count, flags);
        if (--DeviceDepth)
            return result;
        // Buffered mouse movement turns the free camera
        if (SUCCEEDED(result) && data && count && device == Mouse.load() && size >= sizeof(DIDEVICEOBJECTDATA) &&
            asi_debug::FreeCamera::Active() && !BlocksInput())
        {
            for (DWORD i = 0; i < *count; ++i)
            {
                const auto& item = *reinterpret_cast<const DIDEVICEOBJECTDATA*>(static_cast<const uint8_t*>(data) + i * size);
                if (item.dwOfs == DIMOFS_X)
                    asi_debug::FreeCamera::AddMouse(LONG(item.dwData), 0);
                else if (item.dwOfs == DIMOFS_Y)
                    asi_debug::FreeCamera::AddMouse(0, LONG(item.dwData));
            }
        }
        if (SUCCEEDED(result) && count && BlocksGameInput())
            *count = 0;
        return result;
    }

    inline HRESULT WINAPI CreateDevice(void* input, const GUID* guid, void** device, void* outer)
    {
        const auto result = CreateDeviceHook.stdcall<HRESULT>(input, guid, device, outer);
        if (SUCCEEDED(result) && device && *device && guid && *guid == SysMouse)
            Mouse = *device;
        if (SUCCEEDED(result) && device && *device)
        {
            auto table = *reinterpret_cast<void***>(*device);
            const size_t count = DeviceCount.load();
            bool known = false;
            for (size_t i = 0; i < count; ++i)
                known = known || Devices[i].state == table[9];
            if (!known && count < Devices.size())
            {
                auto& hooks = Devices[count];
                hooks.state = table[9];
                hooks.data = table[10];
                hooks.stateHook = safetyhook::create_inline(table[9], DeviceState);
                hooks.dataHook = safetyhook::create_inline(table[10], DeviceData);
                DeviceCount = count + 1;
            }
        }
        return result;
    }

    inline HRESULT WINAPI Create(HINSTANCE instance, DWORD version, REFIID iid, LPVOID* output, LPUNKNOWN outer)
    {
        const auto result = NativeCreate(instance, version, iid, output, outer);
        if (SUCCEEDED(result) && output && *output && !CreateDeviceHook)
        {
            auto table = *reinterpret_cast<void***>(*output);
            CreateDeviceHook = safetyhook::create_inline(table[3], CreateDevice);
        }
        return result;
    }

    inline void Install()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        NativeCreate = JCImports::Replace("DINPUT8.dll", "DirectInput8Create", &Create);
    }
}
