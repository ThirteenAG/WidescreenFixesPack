module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/D3D8Compatibility.hpp"
#include <dinput.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")


export module DeveloperOverlay;

// Debug menu and free camera (Debug builds). Each viewport has a camera (116 bytes: position, then a 3 x 3 matrix whose
// columns are the view's right, down and forward axes; right-handed, y down, metres). The game sets it while it
// updates, decides the visible parts of the level from it and renders afterwards; while flying both see the free
// camera, and the game's own camera is put back after the render, so the game keeps steering it.

import Window;

export namespace SniperOverlay
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline LONG HotkeyDown = 0, HotkeyRequested = 0;
    inline SafetyHookInline CreateDeviceHook, DeviceStateHook, DeviceDataHook;
    inline HRESULT(WINAPI* NativeCreate)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN) = nullptr;
    inline void (*Tick)() = nullptr;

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

        struct Camera
        {
            Vector position;
            float rotation[9];      // columns: right, down, forward
            uint8_t rest[116 - 48];
        };
        static_assert(sizeof(Camera) == 116);

        inline SafetyHookInline RenderHook, VisibilityHook;
        inline SafetyHookMid StepHook;
        inline Camera* Cameras = nullptr;           // one per viewport, the first is the player's
        inline Camera** CurrentCamera = nullptr;
        inline float* ScaledStep = nullptr;         // the frame's step times the game's own time scale
        inline uintptr_t** Players = nullptr;       // the players' objects, one per viewport
        inline int32_t* PlayerCount = nullptr;
        inline void* PlayerEntity = nullptr;        // a player object's entity as it is drawn
        inline void* Entities = nullptr;            // the simulated entities by handle
        inline void* FindEntity = nullptr;
        inline Camera Flying{};                     // the player's camera with the free camera's view
        inline bool Active = false;
        inline std::atomic<float> Speed{ 1.0f };
        inline std::mutex Mutex;
        inline std::optional<Vector> PendingTeleport;

        // The first player's entity as it is drawn, as its shared entity part: position (+28) and orientation (+40)
        inline uintptr_t Player()
        {
            if (!*Players || *PlayerCount < 1 || !**Players)
                return 0;
            const auto entity = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(PlayerEntity)(**Players);
            if (!entity)
                return 0;
            return entity + *reinterpret_cast<int32_t*>(*reinterpret_cast<uintptr_t*>(entity + 4) + 4) + 4;
        }

        // The simulated player (the drawn one follows it) is moved by its virtual 2, as a respawn moves it
        inline void Teleport(const Vector& position)
        {
            if (!*Players || *PlayerCount < 1 || !**Players)
                return;
            const auto handle = *reinterpret_cast<int32_t*>(**Players + 4);
            const auto human = reinterpret_cast<uintptr_t(__thiscall*)(void*, int32_t, bool)>(FindEntity)(Entities, handle, true);
            if (!human)
                return;
            const auto set = (*reinterpret_cast<void(__thiscall***)(uintptr_t, const Vector*)>(human))[2];
            set(human, &position);
        }

        // While flying the level parts in view are taken from the free camera
        inline unsigned int __cdecl Visibility(Camera* camera, int* module)
        {
            if (!camera && Active && *CurrentCamera == Cameras)
            {
                const auto position = Flying.position;
                float rotation[9];
                std::copy(std::begin(Flying.rotation), std::end(Flying.rotation), rotation);
                Flying = *Cameras;
                Flying.position = position;
                std::copy(std::begin(rotation), std::end(rotation), Flying.rotation);
                camera = &Flying;
            }
            return VisibilityHook.ccall<unsigned int>(camera, module);
        }

        inline char __cdecl Render()
        {
            std::optional<Vector> teleport;
            {
                std::lock_guard lock(Mutex);
                teleport.swap(PendingTeleport);
            }
            if (teleport)
                Teleport(*teleport);

            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart && !Overlay.BlocksInput() ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            auto& camera = Cameras[0];
            Vector position = camera.position;
            Vector forward{ camera.rotation[2], camera.rotation[5], camera.rotation[8] };
            Vector up{ 0, -1, 0 };
            Active = asi_debug::FreeCamera::Update(dt, position, forward, up);
            if (!Active)
                return RenderHook.ccall<char>();

            const auto z = forward.Normalized();
            const auto x = z.Cross(Vector{ 0, -1, 0 }).Normalized();
            const auto y = z.Cross(x);      // down
            Flying.position = position;
            const float rotation[9]{ x.x, y.x, z.x, x.y, y.y, z.y, x.z, y.z, z.z };
            std::copy(std::begin(rotation), std::end(rotation), Flying.rotation);

            const auto game = camera;
            camera.position = Flying.position;
            std::copy(std::begin(rotation), std::end(rotation), camera.rotation);
            const auto result = RenderHook.ccall<char>();
            camera = game;
            return result;
        }

        // DirectInput mouse movement that the game does not get turns the free camera
        inline void Look(void* device, DWORD size, const void* data, DWORD count)
        {
            if (!asi_debug::FreeCamera::Active() || Overlay.BlocksInput() || !data || size != sizeof(DIDEVICEOBJECTDATA))
                return;
            static void* mouse = nullptr;
            static std::vector<void*> others;
            if (device != mouse)
            {
                if (std::find(others.begin(), others.end(), device) != others.end())
                    return;
                DIDEVCAPS caps{ sizeof(caps) };
                if (FAILED(static_cast<IDirectInputDevice8A*>(device)->GetCapabilities(&caps)) ||
                    GET_DIDEVICE_TYPE(caps.dwDevType) != DI8DEVTYPE_MOUSE)
                {
                    others.push_back(device);
                    return;
                }
                mouse = device;
            }
            int dx = 0, dy = 0;
            const auto events = static_cast<const DIDEVICEOBJECTDATA*>(data);
            for (DWORD i = 0; i < count; ++i)
            {
                const auto& event = events[i];
                if (event.dwOfs == DIMOFS_X)
                    dx += int(event.dwData);
                else if (event.dwOfs == DIMOFS_Y)
                    dy += int(event.dwData);
            }
            if (dx || dy)
                asi_debug::FreeCamera::AddMouse(dx, dy);
        }

        inline void Install()
        {
            auto render = hook::pattern("A0 ? ? ? ? 84 C0 75 0D A0 ? ? ? ? 84 C0 0F 85 ? ? ? ? 56 E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 33 F6 85 C0 7E ? 57 BF");
            Cameras = *render.get_first<Camera*>(0x42);
            CurrentCamera = *render.get_first<Camera**>(0x56);
            PlayerCount = *render.get_first<int32_t*>(0x36);
            Players = *render.get_first<uintptr_t**>(0x73);
            RenderHook = safetyhook::create_inline(render.get_first(), Render);
            VisibilityHook = safetyhook::create_inline(hook::get_pattern("A0 ? ? ? ? 8B 0D ? ? ? ? 83 EC 18 84 C0 53 8A 1D"), Visibility);

            // The game's time scale times the frame's step: the menu's speed goes on top
            auto step = hook::pattern("D9 05 ? ? ? ? D8 0D ? ? ? ? D9 1D ? ? ? ? D9 05 ? ? ? ? A1");
            ScaledStep = *step.get_first<float*>(14);
            StepHook = safetyhook::create_mid(step.get_first(18), [](SafetyHookContext&) { *ScaledStep *= Speed; });
            asi_debug::Menu::SetSpeed({ []() { return Speed.load(); }, [](float speed) { Speed = std::clamp(speed, 0.1f, 4.0f); } });

            PlayerEntity = hook::get_pattern("8B 41 04 56 6A 01 50 B9 ? ? ? ? E8 ? ? ? ? 8B F0 85 F6 75 02 5E C3");
            auto entities = hook::pattern("8B 41 04 6A 01 50 B9 ? ? ? ? E8 ? ? ? ? 85 C0 74 07 8A 80 3C 02 00 00 C3");
            Entities = *entities.get_first<void**>(7);
            FindEntity = injector::GetBranchDestination(entities.get_first(11)).get<void>();
            asi_debug::Menu::SetTeleport({ [](Vector& position)
            {
                const auto entity = Player();
                if (!entity)
                    return false;
                position = *reinterpret_cast<const Vector*>(entity + 28);
                return true;
            }, [](const Vector& position)
            {
                std::lock_guard lock(Mutex);
                PendingTeleport = position;
            } });

            asi_debug::FreeCamera::speed = 5.0f;
            asi_debug::FreeCamera::maxSpeed = 100.0f;
            asi_debug::AddMenuPage();
        }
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
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
        return false;
    }

    inline void Keyboard(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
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

    inline void Frame(IDirect3DDevice9* device)
    {
        if (!device)
            return;
        static const bool page = []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 8 (through Direct3D 9)");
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
        Keyboard(SniperWindow::Window.load(std::memory_order_acquire));
        if constexpr (WFP::DeveloperOverlay)
            asi_debug::FreeCamera::window = SniperWindow::Window.load(std::memory_order_acquire);
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
        if (Tick)
            Tick();
    }

    // The game reads keyboard and mouse through DirectInput; nothing reaches it while the overlay has input.
    inline HRESULT WINAPI DeviceState(void* device, DWORD size, void* data)
    {
        const auto result = DeviceStateHook.stdcall<HRESULT>(device, size, data);
        if (SUCCEEDED(result) && data && BlocksInput())
            std::memset(data, 0, size);
        return result;
    }

    inline HRESULT WINAPI DeviceData(void* device, DWORD size, void* data, DWORD* count, DWORD flags)
    {
        const auto result = DeviceDataHook.stdcall<HRESULT>(device, size, data, count, flags);
        if (SUCCEEDED(result) && count && BlocksInput())
        {
            Debug::Look(device, size, data, *count);
            *count = 0;
        }
        return result;
    }

    inline HRESULT WINAPI CreateDevice(void* input, const GUID* guid, void** device, void* outer)
    {
        const auto result = CreateDeviceHook.stdcall<HRESULT>(input, guid, device, outer);
        if (SUCCEEDED(result) && device && *device && !DeviceStateHook)
        {
            auto table = *reinterpret_cast<void***>(*device);
            DeviceStateHook = safetyhook::create_inline(table[9], DeviceState);
            DeviceDataHook = safetyhook::create_inline(table[10], DeviceData);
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

    inline void Init()
    {
        if constexpr (WFP::DeveloperOverlay)
        {
            auto original = IATHook::Replace(GetModuleHandleW(nullptr), "DINPUT8.dll", std::forward_as_tuple("DirectInput8Create", Create));
            NativeCreate = reinterpret_cast<decltype(NativeCreate)>(original.at("DirectInput8Create").get());
            SniperWindow::Message = Message;
            D3D8Compatibility::BeforeReset = []() { Overlay.BeforeReset(); };
            Debug::Install();
        }
        D3D8Compatibility::Frame = Frame;
    }
}
