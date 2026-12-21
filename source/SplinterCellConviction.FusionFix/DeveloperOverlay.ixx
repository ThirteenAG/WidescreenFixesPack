module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

import Focus;
import Cinematics;
import ComVars;
import Splitscreen;

namespace
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    SafetyHookInline ResetHook, PresentHook, CreateDeviceHook;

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

    // Free camera (Ctrl+B). FCameraSceneNode(viewport, actor, location, rotation, FOV) builds the views; the views of the player's
    // camera are built from the viewport actor's location and rotation, those get the free camera's (player 2's split screen half
    // keeps its own).
    SafetyHookInline SceneNodeHook;
    constexpr float RotatorUnits = 65536.0f / 6.28318531f;

    // Teleport: AActor::SetLocation(const FVector&, int) on the player's pawn (controller +388h), done before the game tick
    int(__thiscall* SetLocation)(void* actor, const asi_debug::Vector* location, int test) = nullptr;
    std::atomic<uintptr_t> PlayerController{};
    std::mutex PendingMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    asi_debug::Vector PawnLocation{};
    bool HasPawn = false;

    uintptr_t PlayerPawn()
    {
        const auto controller = PlayerController.load();
        return controller ? *reinterpret_cast<uintptr_t*>(controller + 0x388) : 0;
    }

    void ApplyWorld()
    {
        const auto pawn = PlayerPawn();
        std::lock_guard lock(PendingMutex);
        HasPawn = pawn != 0;
        if (!pawn)
        {
            PendingTeleport.reset();
            return;
        }
        if (PendingTeleport)
        {
            SetLocation(reinterpret_cast<void*>(pawn), &*PendingTeleport, 0);
            PendingTeleport.reset();
        }
        PawnLocation = *reinterpret_cast<asi_debug::Vector*>(pawn + 0x94);
    }

    void* __fastcall SceneNode(void* node, void* edx, uintptr_t viewport, void* actor, float x, float y, float z, int pitch, int yaw, int roll, float fov)
    {
        const auto owner = viewport ? *reinterpret_cast<uint8_t**>(viewport + 0x30) : nullptr;
        if (owner && !IsSecondPlayerViewport(viewport) &&
            std::memcmp(owner + 0x94, &x, 4) == 0 && std::memcmp(owner + 0x98, &y, 4) == 0 && std::memcmp(owner + 0x9C, &z, 4) == 0 &&
            std::memcmp(owner + 0xA0, &pitch, 4) == 0 && std::memcmp(owner + 0xA4, &yaw, 4) == 0)
        {
            PlayerController = reinterpret_cast<uintptr_t>(owner);
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            const float p = float(pitch) / RotatorUnits, w = float(yaw) / RotatorUnits;
            asi_debug::Vector position{ x, y, z };
            asi_debug::Vector forward{ std::cos(p) * std::cos(w), std::cos(p) * std::sin(w), std::sin(p) };
            asi_debug::Vector up{ 0.0f, 0.0f, 1.0f };
            if (asi_debug::FreeCamera::Update(dt, position, forward, up, &fov))
            {
                x = position.x;
                y = position.y;
                z = position.z;
                pitch = int(std::asin(std::clamp(forward.z, -1.0f, 1.0f)) * RotatorUnits);
                yaw = int(std::atan2(forward.y, forward.x) * RotatorUnits);
                roll = 0;
            }
        }
        return SceneNodeHook.unsafe_thiscall<void*>(node, viewport, actor, x, y, z, pitch, yaw, roll, fov);
    }

    HRESULT WINAPI Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
        return ResetHook.unsafe_stdcall<HRESULT>(device, parameters);
    }
}

namespace
{
    HRESULT WINAPI OnPresent(IDirect3DDevice9* device, const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty);
    HRESULT WINAPI CreateDevice(IDirect3D9* factory, UINT adapter, D3DDEVTYPE type, HWND window, DWORD behavior,
        D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device);
}

export namespace DeveloperOverlay
{
    void Init()
    {
        if constexpr (WFP::DeveloperOverlay)
        {
            // FCameraSceneNode constructor
            SceneNodeHook = safetyhook::create_inline(hook::get_pattern("55 8B EC 53 56 57 FF 75 08 8B D9 E8 ? ? ? ? 8D BB 60 02 00 00 8D 75 10 A5 A5"), SceneNode);
            asi_debug::FreeCamera::rightHanded = false;
            asi_debug::FreeCamera::speed = 400.0f;
            asi_debug::FreeCamera::maxSpeed = 8000.0f;
            // AActor::SetLocation
            SetLocation = reinterpret_cast<decltype(SetLocation)>(hook::get_pattern("53 56 8B 74 24 0C 57 6A 01 FF 74 24 18 8B D9 8B 8B 34 01 00 00 8B 01 6A 00 83 EC 0C 8B FC A5 A5 53 A5 FF 90 88 00 00 00"));
            Focus::BeforeTick = ApplyWorld;
            asi_debug::Menu::SetTeleport({ [](asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                position = PawnLocation;
                return HasPawn;
            }, [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
            asi_debug::Menu::SetSpeed({ [] { return Focus::GameSpeed.load(); }, [](float speed) { Focus::GameSpeed = speed; } });
            asi_debug::AddMenuPage();
        }
        auto module = GetModuleHandleW(L"d3d9.dll");
        if (!module)
            module = LoadLibraryW(L"d3d9.dll");
        using CreateFactory = IDirect3D9*(WINAPI*)(UINT);
        const auto create = module ? reinterpret_cast<CreateFactory>(GetProcAddress(module, "Direct3DCreate9")) : nullptr;
        if (create && !CreateDeviceHook)
        {
            if (auto factory = create(D3D_SDK_VERSION))
            {
                CreateDeviceHook = safetyhook::create_inline((*reinterpret_cast<void***>(factory))[16], CreateDevice);
                factory->Release();
            }
        }
    }

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if constexpr (WFP::DeveloperOverlay)
        {
            asi_debug::FreeCamera::window = window;
            result = 0;
            return asi_debug::FreeCamera::Message(message, wParam, lParam);
        }
        return false;
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    // Raw mouse movement for the free camera while it flies
    bool FlyMouse(int dx, int dy)
    {
        if (!asi_debug::FreeCamera::BlocksGameInput() || Overlay.BlocksInput())
            return false;
        asi_debug::FreeCamera::AddMouse(dx, dy);
        return true;
    }

    void Attach(IDirect3DDevice9* device)
    {
        if (!PresentHook && device)
            PresentHook = safetyhook::create_inline((*reinterpret_cast<void***>(device))[17], OnPresent);
        if (device)
            CurrentDevice = device;
    }

    void Present(IDirect3DDevice9* device)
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
        if constexpr (WFP::DeveloperOverlay)
        {
            if (!ResetHook)
            {
                auto target = (*reinterpret_cast<void***>(device))[16];
                ResetHook = safetyhook::create_inline(target, Reset);
            }
        }
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
        Focus::Frame(Overlay.BlocksInput());
    }
}

namespace
{
    HRESULT WINAPI CreateDevice(IDirect3D9* factory, UINT adapter, D3DDEVTYPE type, HWND window, DWORD behavior,
        D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device)
    {
        const auto result = CreateDeviceHook.unsafe_stdcall<HRESULT>(factory, adapter, type, window, behavior, parameters, device);
        const auto error = GetLastError();
        const auto target = parameters && parameters->hDeviceWindow ? parameters->hDeviceWindow : window;
        DWORD owner = 0;
        wchar_t name[128]{};
        GetWindowThreadProcessId(target, &owner);
        GetClassNameW(target, name, int(std::size(name)));
        if (SUCCEEDED(result) && device && *device && owner == GetCurrentProcessId() &&
            _wcsicmp(name, L"convictionUnrealWWindowsViewportWindow") == 0)
        {
            hGameWindow = target;
            if (parameters)
            {
                BackBufferWidth = parameters->BackBufferWidth;
                BackBufferHeight = parameters->BackBufferHeight;
            }
            DeveloperOverlay::Attach(*device);
        }
        SetLastError(error);
        return result;
    }

    HRESULT WINAPI OnPresent(IDirect3DDevice9* device, const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty)
    {
        Cinematics::Present(device);
        DeveloperOverlay::Present(device);
        return PresentHook.unsafe_stdcall<HRESULT>(device, source, dest, window, dirty);
    }
}
