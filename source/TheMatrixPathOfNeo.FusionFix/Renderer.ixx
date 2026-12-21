module;

#include <stdafx.h>
#include <dinput.h>
#include <cwchar>
#include <intrin.h>
#include <map>
#include "FixSettings.hpp"
#include "Shared/D3D9Options.hpp"
#include "Shared/DirectInputRawMouse.hpp"
#include "Shared/PadInput.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#include "rawinput.hpp"

#pragma comment(lib, "version.lib")

// Cursor confinement and the developer overlay on the game's device.
//
// Free camera (Ctrl+B, Debug builds): every frame the render camera (the global current camera) gets its view matrix
// (+568, world to view, row vectors, translation in row 3) and its position (+636) before the frustum is built from
// them. While flying both are replaced there, so the frustum, the projection and the draws all use the free camera.

export module Renderer;


export namespace NeoRenderer
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline std::atomic<HWND> Window{ nullptr };
    inline thread_local HWND ResetWindow = nullptr;
    inline bool HotkeyDown = false;
    inline SafetyHookInline KeyboardStateHook, ControllerStateHook;
    inline SafetyHookInline RegisterRawMouseHook;
    inline SafetyHookMid MouseStateHook;
    inline std::atomic<bool> RecoverMouse{ false };
    inline std::atomic<bool> PadPrompts{ false };
    inline DWORD OverlayPadSlot = XUSER_MAX_COUNT;
    inline bool ControllerSuppressed = false;
    using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD,
        D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
    inline std::mutex FactoryMutex;
    inline std::map<void**, CreateDeviceFn> NativeCreateDevice;
    inline IDirect3D9* GameFactory = nullptr;
    inline IDirect3D9*(WINAPI* NativeCreate9)(UINT) = nullptr;
    inline void (*DeviceCreated)(IDirect3DDevice9*) = nullptr;
    inline void (*Started)() = nullptr;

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
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    namespace Debug
    {
        using asi_debug::Vector;

        inline SafetyHookInline FrustumHook;
        inline uintptr_t* RenderCamera = nullptr;
        constexpr uint32_t CameraView = 568;
        constexpr uint32_t CameraPosition = 636;

        // The game's own pose, put back after the frame so its camera code never sees the free camera
        struct Saved
        {
            uintptr_t camera = 0;
            float view[16]{};
            Vector position;
        };
        inline Saved Game;

        inline int __cdecl BuildFrustum(uintptr_t camera)
        {
            if (camera && camera == *RenderCamera)
            {
                static LARGE_INTEGER frequency{}, last{};
                LARGE_INTEGER now{};
                if (!frequency.QuadPart)
                    QueryPerformanceFrequency(&frequency);
                QueryPerformanceCounter(&now);
                const float dt = last.QuadPart && !Overlay.BlocksInput() ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
                last = now;

                // The view's axes are the columns of the rotation; the camera looks down -z
                auto m = reinterpret_cast<float*>(camera + CameraView);
                auto& eye = *reinterpret_cast<Vector*>(camera + CameraPosition);
                if (Game.camera == camera)
                {
                    std::copy(std::begin(Game.view), std::end(Game.view), m);
                    eye = Game.position;
                }
                Vector position = eye;
                Vector forward{ -m[2], -m[6], -m[10] };
                Vector up{ 0, 1, 0 };
                if (asi_debug::FreeCamera::Update(dt, position, forward, up))
                {
                    if (Game.camera != camera)
                    {
                        std::copy(m, m + 16, Game.view);
                        Game.position = eye;
                        Game.camera = camera;
                    }
                    const auto right = forward.Cross(up).Normalized();
                    const float view[16]{ right.x, up.x, -forward.x, 0, right.y, up.y, -forward.y, 0, right.z, up.z, -forward.z, 0,
                        -right.Dot(position), -up.Dot(position), forward.Dot(position), 1 };
                    std::copy(std::begin(view), std::end(view), m);
                    eye = position;
                }
                else
                    Game.camera = 0;
            }
            return FrustumHook.ccall<int>(camera);
        }

        // Game speed scales the clock the frame pacing measures with: the game runs fixed steps and waits for each in
        // real time, so a slower game also draws fewer frames
        inline double* ClockFrequency = nullptr;
        inline float Speed = 1.0f;

        inline void SetSpeed(float speed)
        {
            LARGE_INTEGER frequency{};
            QueryPerformanceFrequency(&frequency);
            Speed = std::clamp(speed, 0.25f, 4.0f);
            *ClockFrequency = double(frequency.QuadPart) / Speed;
        }

        // After the frame's draws
        inline void Restore()
        {
            if (!Game.camera)
                return;
            if (Game.camera == *RenderCamera)
            {
                std::copy(std::begin(Game.view), std::end(Game.view), reinterpret_cast<float*>(Game.camera + CameraView));
                *reinterpret_cast<Vector*>(Game.camera + CameraPosition) = Game.position;
            }
            Game.camera = 0;
        }

        inline void Install()
        {
            ClockFrequency = *hook::get_pattern<double*>("FF 15 ? ? ? ? DF 6C 24 04 56 DD 1D ? ? ? ? FF 15", 13);
            asi_debug::Menu::SetSpeed({ []() { return Speed; }, SetSpeed });
            RenderCamera = *hook::get_pattern<uintptr_t*>("8B 0D ? ? ? ? 51 E8 ? ? ? ? A1 ? ? ? ? D9 80 8C 00 00 00", 2);
            FrustumHook = safetyhook::create_inline(hook::get_pattern("83 EC 40 53 55 56 8B 74 24 50 D9 86 84 00 00 00 33 C9 D8 0D ? ? ? ? 8D 86 A4 01 00 00"), BuildFrustum);
            asi_debug::FreeCamera::rightHanded = true;
            asi_debug::FreeCamera::speed = 200.0f;
            asi_debug::FreeCamera::maxSpeed = 3000.0f;
            asi_debug::AddMenuPage();
        }
    }

    // Window messages reach the overlay first; the hotkey itself is read at the frame boundary because the game's
    // DirectInput keyboard can take the key messages.
    inline void (*MenuMessage)(UINT, WPARAM) = nullptr;
    inline bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if (MenuMessage)
            MenuMessage(message, wParam);
        if (Window.load() == window && (message == WM_ACTIVATEAPP || message == WM_NCDESTROY))
            DirectInputRawMouse::Clear();
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            result = 0;
            return true;
        }
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
        return false;
    }

    inline void Keyboard(HWND window)
    {
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !HotkeyDown)
            Overlay.SetOpen(!Overlay.IsOpen());
        HotkeyDown = down;
    }

    inline bool OverlayChord(const XINPUT_GAMEPAD& pad)
    {
        constexpr WORD chord = XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START;
        return (pad.wButtons & chord) == chord;
    }

    inline bool PadHeld(const XINPUT_GAMEPAD& pad)
    {
        return pad.wButtons != 0 || std::abs(int(pad.sThumbLX)) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ||
            std::abs(int(pad.sThumbLY)) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ||
            std::abs(int(pad.sThumbRX)) > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE ||
            std::abs(int(pad.sThumbRY)) > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE ||
            pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD || pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
    }

    inline XINPUT_GAMEPAD ReadOverlayPad()
    {
        const auto getState = PadInput::XInput().getState;
        XINPUT_STATE state{};
        if (!getState)
            return {};
        if (OverlayPadSlot < XUSER_MAX_COUNT && getState(OverlayPadSlot, &state) == ERROR_SUCCESS)
            return state.Gamepad;
        OverlayPadSlot = XUSER_MAX_COUNT;
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot)
        {
            if (getState(slot, &state) == ERROR_SUCCESS &&
                (OverlayChord(state.Gamepad) || (Overlay.IsOpen() && PadHeld(state.Gamepad))))
            {
                OverlayPadSlot = slot;
                return state.Gamepad;
            }
        }
        return {};
    }

    inline void UpdatePadPrompts(HWND window)
    {
        if (GetForegroundWindow() != window)
            return;
        const auto getState = PadInput::XInput().getState;
        if (!getState)
            return;
        struct Pad
        {
            XINPUT_GAMEPAD previous{};
            ULONGLONG retryAt{};
        };
        static thread_local std::array<Pad, XUSER_MAX_COUNT> pads;
        const auto now = GetTickCount64();
        for (DWORD slot = 0; slot < pads.size(); ++slot)
        {
            auto& pad = pads[slot];
            if (now < pad.retryAt)
                continue;
            XINPUT_STATE state{};
            if (getState(slot, &state) != ERROR_SUCCESS)
            {
                pad = { {}, now + 500 };
                continue;
            }
            const auto& next = state.Gamepad;
            const auto& last = pad.previous;
            const auto moved = [](SHORT value, SHORT previous, int deadZone)
            {
                return std::abs(int(value)) > deadZone &&
                    (std::abs(int(previous)) <= deadZone || std::abs(int(value) - previous) > 4096);
            };
            if ((next.wButtons & ~last.wButtons) ||
                (next.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD && last.bLeftTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD) ||
                (next.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD && last.bRightTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD) ||
                moved(next.sThumbLX, last.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) ||
                moved(next.sThumbLY, last.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) ||
                moved(next.sThumbRX, last.sThumbRX, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE) ||
                moved(next.sThumbRY, last.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE))
                PadPrompts.store(true);
            pad.previous = next;
        }
    }

    inline bool NativeDigitalHeld(const DIJOYSTATE2& pad)
    {
        return LOWORD(pad.rgdwPOV[0]) != 0xFFFF ||
            std::any_of(pad.rgbButtons, pad.rgbButtons + 24, [](BYTE button) { return (button & 0x80) != 0; });
    }

    inline bool NativeAxesHeld(const DIJOYSTATE2& pad)
    {
        // The game consumes these four signed axes on the first DirectInput device.
        constexpr LONG deadZone = 32;
        const LONG axes[] = { pad.lX, pad.lY, pad.lZ, pad.lRz };
        return std::any_of(std::begin(axes), std::end(axes), [](LONG axis) { return axis < -deadZone || axis > deadZone; });
    }

    inline bool BlocksController(const DIJOYSTATE2& first, const DIJOYSTATE2& second)
    {
        const auto pad = ReadOverlayPad();
        ControllerSuppressed = BlocksInput() || OverlayChord(pad) ||
            (ControllerSuppressed && (PadHeld(pad) || NativeAxesHeld(first) || NativeDigitalHeld(first) || NativeDigitalHeld(second)));
        return ControllerSuppressed;
    }

    inline void UpdateOverlayPad()
    {
        const auto pad = ReadOverlayPad();
        PadInput::ToOverlay(Overlay, pad);
        if (!ControllerSuppressed && !BlocksInput() && !PadHeld(pad))
            OverlayPadSlot = XUSER_MAX_COUNT;
    }

    inline HWND DeviceWindow(IDirect3DDevice9* device)
    {
        D3DDEVICE_CREATION_PARAMETERS parameters{};
        return device && SUCCEEDED(device->GetCreationParameters(&parameters)) ? parameters.hFocusWindow : nullptr;
    }

    inline bool OwnsDeviceWindow(IDirect3DDevice9* device, HWND window)
    {
        return window && DeviceWindow(device) == window;
    }

    inline void Present(IDirect3DDevice9* device)
    {
        const HWND window = Window.load(std::memory_order_acquire);
        if (!OwnsDeviceWindow(device, window))
            return;
        if (Started)
            Started();
        WindowCursor::Follow(window);
        if (GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId())
        {
            CursorConfinement::Suspend(BlocksInput());
            CursorConfinement::Frame(window);
        }
        WFP::onGameProcessEvent().executeAll();
        UpdatePadPrompts(window);
        if constexpr (!WFP::DeveloperOverlay)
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
        Debug::Restore();
        Keyboard(window);
        asi_debug::FreeCamera::window = window;
        CurrentDevice = device;
        Overlay.Present(device, ThisModule());
        UpdateOverlayPad();
    }

    inline void BeforeReset(IDirect3DDevice9* device)
    {
        const auto window = Window.load(std::memory_order_acquire);
        ResetWindow = OwnsDeviceWindow(device, window) ? window : nullptr;
        if constexpr (WFP::DeveloperOverlay)
        {
            if (device == CurrentDevice)
                Overlay.BeforeReset();
        }
    }

    inline HRESULT __fastcall KeyboardState(uint8_t* input)
    {
        const auto result = KeyboardStateHook.thiscall<HRESULT>(input);
        const auto window = Window.load();
        if (SUCCEEDED(result) && window && GetForegroundWindow() == window)
        {
            static thread_local std::array<uint8_t, 256> previous;
            const auto state = input + 0x2AC;
            if (PadPrompts.load())
            {
                for (size_t key = 0; key < previous.size(); ++key)
                {
                    if ((state[key] & ~previous[key]) & 0x80)
                    {
                        PadPrompts.store(false);
                        break;
                    }
                }
            }
            std::memcpy(previous.data(), state, previous.size());
        }
        if (BlocksInput())
            std::memset(input + 0x2AC, 0, 256);
        return result;
    }

    inline void MouseState(SafetyHookContext& regs)
    {
        auto& mouse = *reinterpret_cast<DIMOUSESTATE2*>(regs.esi + 0x238);
        const auto window = Window.load();
        const bool focused = window && window == GetForegroundWindow();
        if (!DirectInputRawMouse::Active() && focused && SUCCEEDED(static_cast<HRESULT>(regs.eax)) &&
            GetFocus() == window && RecoverMouse.exchange(false))
        {
            // A menu transition can remove the raw registration while the native mouse still reports success.
            const auto device = *reinterpret_cast<IDirectInputDevice8A**>(regs.esi + 0x14);
            if (device)
            {
                device->Unacquire();
                device->Acquire();
            }
        }
        if (DirectInputRawMouse::Active())
        {
            const auto state = DirectInputRawMouse::Take();
            if (focused)
            {
                mouse.lX = state.x;
                mouse.lY = state.y;
                mouse.lZ = state.wheel;
                for (size_t button = 0; button < 5; ++button)
                    mouse.rgbButtons[button] = ((state.down | state.pressed) & (1u << button)) ? 0x80 : 0;
            }
            else
                mouse = {};
        }
        if (focused && (DirectInputRawMouse::Active() || SUCCEEDED(static_cast<HRESULT>(regs.eax))))
        {
            static thread_local uint8_t previousButtons = 0;
            uint8_t buttons = 0;
            for (size_t i = 0; i < std::size(mouse.rgbButtons); ++i)
                buttons |= ((mouse.rgbButtons[i] & 0x80) != 0) << i;
            if (PadPrompts.load(std::memory_order_relaxed) &&
                (mouse.lX || mouse.lY || mouse.lZ || (buttons & ~previousButtons)))
                PadPrompts.store(false);
            previousButtons = buttons;
        }
        if constexpr (WFP::DeveloperOverlay)
        {
            // The free camera turns with the game's own mouse sample
            if (focused && asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                asi_debug::FreeCamera::AddMouse(mouse.lX, mouse.lY);
            if (BlocksInput())
                mouse = {};
        }
    }

    inline BOOL WINAPI RegisterRawMouse(PCRAWINPUTDEVICE devices, UINT count, UINT size)
    {
        const auto original = [](PCRAWINPUTDEVICE list, UINT entries, UINT bytes)
        {
            return RegisterRawMouseHook.stdcall<BOOL>(list, entries, bytes);
        };
        HMODULE caller = nullptr;
        wchar_t path[MAX_PATH]{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller))
            return original(devices, count, size);
        const auto length = GetModuleFileNameW(caller, path, MAX_PATH);
        const auto name = length && length < MAX_PATH ? std::wcsrchr(path, L'\\') : nullptr;
        if (!name || (_wcsicmp(name + 1, L"dinput8.dll") != 0 && _wcsicmp(name + 1, L"dinput.dll") != 0))
            return original(devices, count, size);
        const bool hadMouse = DirectInputRawMouse::Active();
        const BOOL result = DirectInputRawMouse::RegisterDevices(devices, count, size, original);
        if (result && hadMouse && !DirectInputRawMouse::Active())
            RecoverMouse.store(true);
        return result;
    }

    inline HRESULT __fastcall ControllerState(uint8_t* input)
    {
        const auto result = ControllerStateHook.thiscall<HRESULT>(input);
        auto& first = *reinterpret_cast<DIJOYSTATE2*>(input + 0x18);
        auto& second = *reinterpret_cast<DIJOYSTATE2*>(input + 0x128);
        // Both APIs must report neutral before the native controller resumes.
        if (BlocksController(first, second))
        {
            // The game configures signed axes and uses the same neutral state when a pad is disconnected.
            DIJOYSTATE2 neutral{};
            std::fill(std::begin(neutral.rgdwPOV), std::end(neutral.rgdwPOV), DWORD(-1));
            first = neutral;
            second = neutral;
            std::memset(input + 0x24C, 0, 48);
        }
        return result;
    }

    inline HRESULT STDMETHODCALLTYPE CreateDevice(IDirect3D9* factory, UINT adapter, D3DDEVTYPE type, HWND window,
        DWORD flags, D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** output)
    {
        CreateDeviceFn original;
        bool gameFactory;
        {
            const std::lock_guard lock(FactoryMutex);
            original = NativeCreateDevice.at(*reinterpret_cast<void***>(factory));
            gameFactory = factory == GameFactory;
        }
        if (!gameFactory)
            return original(factory, adapter, type, window, flags, parameters, output);
        if (parameters)
            D3D9Options::presentParameters(parameters, window);
        const HRESULT result = original(factory, adapter, type, window, flags, parameters, output);
        if (SUCCEEDED(result) && output && *output)
        {
            D3D9Options::HookDevice(*output);
            DeviceCreated(*output);
        }
        return result;
    }

    inline IDirect3D9* WINAPI Create9(UINT sdkVersion)
    {
        auto* factory = NativeCreate9(sdkVersion);
        if (factory)
        {
            const std::lock_guard lock(FactoryMutex);
            GameFactory = factory;
            auto table = *reinterpret_cast<void***>(factory);
            auto* slot = table + IDirect3D9VTBL::CreateDevice;
            // Keep the runtime method available for other plugins to detour.
            if (NativeCreateDevice.try_emplace(table, reinterpret_cast<CreateDeviceFn>(*slot)).second)
                injector::WriteMemory(slot, reinterpret_cast<void*>(&CreateDevice), true);
        }
        return factory;
    }

    inline void Init()
    {
        WindowCursor::Initialize(FixSettings());
        MessagePumpGuard::Install(GetModuleHandleW(nullptr));
        D3D9Options::frame = Present;
        D3D9Options::beforeReset = BeforeReset;
        auto original = IATHook::Replace(GetModuleHandleW(nullptr), "D3D9.dll", std::forward_as_tuple("Direct3DCreate9", Create9));
        NativeCreate9 = reinterpret_cast<decltype(NativeCreate9)>(original.at("Direct3DCreate9").get());

        // Replace the successful DirectInput sample before the game translates wheel motion to actions.
        auto mouse = hook::pattern("3D 1E 00 07 80 74 ? 8B 86 40 02 00 00 85 C0 7E");
        MouseStateHook = safetyhook::create_mid(mouse.get_first(7), MouseState);
        if (MouseStateHook)
        {
            DirectInputRawMouse::Start();
            RegisterRawMouseHook = safetyhook::create_inline(
                GetProcAddress(GetModuleHandleW(L"user32.dll"), "RegisterRawInputDevices"), RegisterRawMouse);
        }

        auto keyboard = hook::pattern("56 57 8B F1 8B 46 10 8B 08 8D BE AC 02 00 00 57 68 00 01 00 00 50 FF 51 24");
        KeyboardStateHook = safetyhook::create_inline(keyboard.get_first(), KeyboardState);
        if constexpr (!WFP::DeveloperOverlay)
            return;
        auto controller = hook::pattern("53 55 8B D9 8B 43 08 56 33 ED 85 C0 57 0F 84 ? ? ? ? 8B 08 50 FF 51 64");
        ControllerStateHook = safetyhook::create_inline(controller.get_first(), ControllerState);
        Debug::Install();
    }
}
