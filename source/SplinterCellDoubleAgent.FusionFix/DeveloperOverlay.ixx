module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#include <intrin.h>

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

import GameplayCamera;

namespace
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    SafetyHookInline ResetHook;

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

    // Free camera (Ctrl+B) and the debug menu. FCameraSceneNode(viewport, actor, location, rotation, FOV) builds every
    // view; the main gameplay view (one of the four callers in the game's draw, a primary viewport) gets the camera's
    // location and rotation. The menu's teleport is applied there too, on the game thread; game speed scales the
    // engine tick time.
    SafetyHookInline SceneNodeHook;
    int(__fastcall* SetLocation)(void* actor, void* edx, const asi_debug::Vector* location, int test) = nullptr;
    std::mutex PendingMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    std::atomic<void*> Pawn{ nullptr };
    std::atomic<float> Speed{ 1.0f };
    asi_debug::Vector PawnLocation;
    constexpr float RotatorUnits = 65536.0f / 6.28318531f;
    int ActorLocation = -1;

    // Offset of a script property of any size (Actor.Location is a 12 byte struct)
    int FieldOffset(void* cls, std::wstring_view name)
    {
        for (unsigned depth = 0; cls && depth < 32; ++depth, cls = DAGameplayCamera::Read<void*>(cls, 44))
        {
            unsigned count = 0;
            for (auto field = DAGameplayCamera::Read<void*>(cls, 64); field && ++count <= 8192;)
            {
                if (DAGameplayCamera::Equal(DAGameplayCamera::Leaf(field), name))
                    return DAGameplayCamera::Read<uint16_t>(field, 72);
                auto next = DAGameplayCamera::Read<void*>(field, 48);
                if (next == field)
                    break;
                field = next;
            }
        }
        return -1;
    }

    void* PlayerPawn(void* viewport)
    {
        auto controller = DAGameplayCamera::Read<void*>(viewport, 52);
        if (!controller || !DAGameplayCamera::Controller(controller))
            return nullptr;
        return DAGameplayCamera::Value<void*>(controller, DAGameplayCamera::contract.pawn);
    }

    void ApplyWorld(void* viewport)
    {
        auto pawn = PlayerPawn(viewport);
        Pawn = pawn;
        if (!pawn)
            return;
        auto cls = DAGameplayCamera::Read<void*>(pawn, 36);
        if (ActorLocation < 0)
            ActorLocation = FieldOffset(cls, L"Location");
        if (ActorLocation < 0)
            return;
        {
            std::lock_guard lock(PendingMutex);
            PawnLocation = DAGameplayCamera::Read<asi_debug::Vector>(pawn, ActorLocation);
            if (PendingTeleport)
            {
                SetLocation(pawn, nullptr, &*PendingTeleport, 0);
                PendingTeleport.reset();
            }
        }
    }

    void* __fastcall SceneNode(void* node, void* edx, void* viewport, void* actor, float x, float y, float z, int pitch, int yaw, int roll, float fov)
    {
        const auto caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
        if (viewport && std::find(DAGameplayCamera::callers.begin(), DAGameplayCamera::callers.end(), caller) != DAGameplayCamera::callers.end() &&
            !DAGameplayCamera::Read<int>(viewport, 464))
        {
            ApplyWorld(viewport);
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

export namespace DeveloperOverlay
{
    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        asi_debug::FreeCamera::window = window;
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        result = 0;
        return asi_debug::FreeCamera::Message(message, wParam, lParam);
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    // Engine tick time factor; a small floor keeps the world's time step above zero
    float GameSpeed()
    {
        return std::max(Speed.load(), 0.001f);
    }

    // Raw mouse movement for the free camera while it flies
    bool FlyMouse(int dx, int dy)
    {
        if (!asi_debug::FreeCamera::BlocksGameInput() || Overlay.BlocksInput())
            return false;
        asi_debug::FreeCamera::AddMouse(dx, dy);
        return true;
    }

    void InitDebug()
    {
        auto engine = GetModuleHandleW(L"Engine");
        SetLocation = reinterpret_cast<decltype(SetLocation)>(FindProcAddress(engine, "?SetLocation@AActor@@QAEHABVFVector@@H@Z"));
        SceneNodeHook = safetyhook::create_inline(FindProcAddress(engine, "??0FCameraSceneNode@@QAE@PAVUViewport@@PAVAActor@@VFVector@@VFRotator@@M@Z"), SceneNode);
        asi_debug::FreeCamera::rightHanded = false;
        asi_debug::FreeCamera::speed = 400.0f;
        asi_debug::FreeCamera::maxSpeed = 8000.0f;
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                if (!Pawn.load())
                    return false;
                std::lock_guard lock(PendingMutex);
                position = PawnLocation;
                return true;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
        asi_debug::Menu::SetSpeed({ [] { return Speed.load(); }, [](float speed) { Speed = speed; } });
        asi_debug::AddMenuPage();
    }

    void Present(IDirect3DDevice9* device)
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
        if (!ResetHook)
        {
            auto target = (*reinterpret_cast<void***>(device))[16];
            ResetHook = safetyhook::create_inline(target, Reset);
            if (!ResetHook)
                throw std::runtime_error("Developer overlay reset hook unavailable");
        }
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }
}
