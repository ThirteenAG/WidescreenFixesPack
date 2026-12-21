module;

#include <stdafx.h>
#include <minidx8/d3d8.h>
#include "FixSettings.hpp"
#include <mutex>
#include <numbers>
#include <optional>
#include "overlay/OverlayD3D8.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

import ComVars;
import FrameRate;

// Ctrl+F10 overlay on the game's Direct3D 8 device
export namespace MafiaOverlay
{
    asi_overlay::D3D8Overlay Overlay;
    IDirect3DDevice8* CurrentDevice = nullptr;
#ifdef ASI_OVERLAY
    SafetyHookInline PresentHook;
#endif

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

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
#ifdef ASI_OVERLAY
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (!asi_debug::FreeCamera::Message(message, wParam, lParam))
            return false;
        result = 0;
        return true;
#else
        return Overlay.Message(window, message, wParam, lParam, result);
#endif
    }

    // The overlay or the free camera has the keyboard, mouse and pad
    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

#ifdef ASI_OVERLAY
    void Draw(IDirect3DDevice8* device, const RECT* source)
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
                ui.Value("Graphics API", "Direct3D 8");
                ui.Value("Frame rate", std::to_string(static_cast<int>(std::lround(GetFrameRate()))) + " fps");
                IDirect3DSurface8* surface = nullptr;
                if (CurrentDevice && SUCCEEDED(CurrentDevice->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &surface)))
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
            Overlay.Present(device, ThisModule(), source);
    }

    HRESULT WINAPI Present(IDirect3DDevice8* device, const RECT* source, const RECT* destination, HWND window, const RGNDATA* dirty)
    {
        if (device == CurrentDevice)
            Draw(device, source);
        return PresentHook.unsafe_stdcall<HRESULT>(device, source, destination, window, dirty);
    }
#endif

    void Attach(void* graphics, HWND window)
    {
#ifdef ASI_OVERLAY
        asi_debug::FreeCamera::window = window;
        CurrentDevice = static_cast<IDirect3DDevice8*>(graphics);
        if (CurrentDevice && !PresentHook)
        {
            auto table = *reinterpret_cast<void***>(CurrentDevice);
            PresentHook = safetyhook::create_inline(table[15], Present);
        }
#endif
    }

    // Free camera and debug menu (Debug builds). The game's camera (C_game +0x4C) places its I3D camera frame (+4) once
    // per game tick; flying replaces the frame's position and direction after that, as the camera code itself sets
    // them. Y is up, the axes are left-handed. Player moves copy the game's ACTOR_SETPOS script command.
    namespace Debug
    {
#ifdef ASI_OVERLAY
        struct Vector3 { float x, y, z; };
        constexpr size_t GameCamera = 0x4C, GamePlayer = 0xE4;      // C_game
        constexpr size_t CameraFrame = 4, CameraCar = 12, CameraOnFoot = 32;
        constexpr size_t ActorPosition = 0x24, ActorFrame = 0x68;
        constexpr size_t FrameWorld = 0x10, FramePosition = 0x80, FrameFlags = 0xAC;
        constexpr size_t WorldScene = 0x10;

        void(__thiscall* UpdateWorldMatrix)(uintptr_t) = nullptr;
        uintptr_t* World = nullptr;
        SafetyHookInline WorldTickHook;

        std::mutex Mutex;
        std::optional<asi_debug::Vector> PendingMove;
        asi_debug::Vector PlayerPosition;
        bool HavePlayer = false;
        std::atomic<float> Speed{ 1.0f };
        float SpeedRest = 0.0f;
        std::atomic<float> GameDegrees{ 0.0f };
        std::atomic<float> FovRadians{ 0.0f };

        const float* WorldMatrix(uintptr_t frame)
        {
            if (!(Field<uint32_t>(frame, FrameFlags) & 0x20))
                UpdateWorldMatrix(frame);
            return &Field<float>(frame, FrameWorld);
        }

        // I3D_frame: position of the local matrix, marked changed, as the engine's own setter does
        void SetFramePosition(uintptr_t frame, const asi_debug::Vector& position)
        {
            auto& flags = Field<uint32_t>(frame, FrameFlags);
            if (flags & 0x80000000)
                return;
            Field<asi_debug::Vector>(frame, FramePosition) = position;
            flags = (flags & 0xBFFFFEDF) | 0x40000000;
        }

        void SetFrameDirection(uintptr_t frame, const asi_debug::Vector& direction)
        {
            auto table = *reinterpret_cast<uintptr_t**>(frame);
            reinterpret_cast<void(__stdcall*)(uintptr_t, const asi_debug::Vector*, float)>(table[3])(frame, &direction, 0.0f);
        }

        void UpdateFrame(uintptr_t frame)
        {
            auto table = *reinterpret_cast<uintptr_t**>(frame);
            reinterpret_cast<void(__stdcall*)(uintptr_t)>(table[6])(frame);
        }

        // The scene files the frame into the sector it is in now
        void UpdateSector(uintptr_t frame, const asi_debug::Vector& position)
        {
            auto scene = Field<uintptr_t>(*World, WorldScene);
            auto table = *reinterpret_cast<uintptr_t**>(scene);
            reinterpret_cast<void(__stdcall*)(uintptr_t, uintptr_t, const asi_debug::Vector*)>(table[0xBC / 4])(scene, frame, &position);
        }

        void MoveActor(uintptr_t actor, const asi_debug::Vector& position)
        {
            Field<asi_debug::Vector>(actor, ActorPosition) = position;
            auto frame = Field<uintptr_t>(actor, ActorFrame);
            if (frame)
            {
                SetFramePosition(frame, position);
                UpdateFrame(frame);
                auto world = WorldMatrix(frame);
                UpdateSector(frame, { world[12], world[13], world[14] });
            }
            if (frame)
            {
                auto world = WorldMatrix(frame);
                UpdateSector(frame, { world[12], world[13] + 0.5f, world[14] });
            }
        }

        // Elapsed milliseconds of the world's tick (scene, sound, game), scaled by the menu's game speed
        void __fastcall WorldTick(uintptr_t world, void*, uint32_t elapsed)
        {
            const float speed = Speed.load();
            if (speed != 1.0f)
            {
                const float scaled = float(elapsed) * speed + SpeedRest;
                elapsed = uint32_t(scaled);
                SpeedRest = scaled - float(elapsed);
            }
            else
                SpeedRest = 0.0f;
            WorldTickHook.unsafe_thiscall<void>(world, elapsed);
        }
#endif

        // After the game's camera update, on the game's thread
        void Camera(uintptr_t camera)
        {
#ifdef ASI_OVERLAY
            const auto game = camera - GameCamera;
            const auto player = Field<uintptr_t>(game, GamePlayer);
            // On foot only: a moved car keeps its motion and its physics state breaks
            const bool driving = Field<uintptr_t>(camera, CameraCar) && !Field<uint8_t>(camera, CameraOnFoot);
            const auto actor = driving ? 0 : player;
            static uintptr_t lastPlayer = 0;
            const bool changed = player != lastPlayer;
            lastPlayer = player;
            {
                std::lock_guard lock(Mutex);
                if (PendingMove && actor && !changed && HavePlayer)
                    MoveActor(actor, *PendingMove);
                PendingMove.reset();
                HavePlayer = actor && Field<uintptr_t>(actor, ActorFrame);
                if (HavePlayer)
                {
                    auto world = WorldMatrix(Field<uintptr_t>(actor, ActorFrame));
                    PlayerPosition = { world[12], world[13], world[14] };
                }
            }

            const auto frame = Field<uintptr_t>(camera, CameraFrame);
            if (!frame)
                return;
            // A loaded mission has a new player: start over from the game's view
            if (changed)
                asi_debug::FreeCamera::Set(false);
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            auto world = WorldMatrix(frame);
            asi_debug::Vector eye{ world[12], world[13], world[14] };
            asi_debug::Vector forward{ world[8], world[9], world[10] };
            asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
            float degrees = GameDegrees.load();
            if (!asi_debug::FreeCamera::Update(Overlay.BlocksInput() ? 0.0f : dt, eye, forward, up, degrees > 0.0f ? &degrees : nullptr))
            {
                FovRadians = 0.0f;
                return;
            }
            FovRadians = asi_debug::FreeCamera::fov * (std::numbers::pi_v<float> / 180.0f);
            SetFramePosition(frame, eye);
            SetFrameDirection(frame, forward);
            UpdateFrame(frame);
#endif
        }

        // Raw mouse counts of the game's DirectInput mouse, read once per frame
        void Mouse(int x, int y)
        {
#ifdef ASI_OVERLAY
            if (asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                asi_debug::FreeCamera::AddMouse(x, y);
#endif
        }

        // The free camera's field of view for the gameplay camera, radians; 0 keeps the game's
        float Fov()
        {
#ifdef ASI_OVERLAY
            return asi_debug::FreeCamera::Active() ? FovRadians.load() : 0.0f;
#else
            return 0.0f;
#endif
        }

        void Init()
        {
#ifdef ASI_OVERLAY
            UpdateWorldMatrix = reinterpret_cast<decltype(UpdateWorldMatrix)>(
                GetProcAddress(GetLS3DF(), "?UpdateWMatrixProc@I3D_frame@@AAEXXZ"));
            // The menu's loop: world tick, else only the game's camera
            auto tick = hook::pattern("8B 0D ? ? ? ? E8 ? ? ? ? EB ? A1 ? ? ? ? 8B 48 24 83 C1 4C E8");
            World = *tick.get_first<uintptr_t*>(2);
            WorldTickHook = safetyhook::create_inline(injector::GetBranchDestination(tick.get_first(6)).as_int(), WorldTick);

            asi_debug::FreeCamera::UseOwnMouse();
            asi_debug::FreeCamera::speed = 10.0f;
            asi_debug::FreeCamera::maxSpeed = 200.0f;
            asi_debug::FreeCamera::rightHanded = false;
            asi_debug::Menu::SetTeleport({
                [](asi_debug::Vector& position)
                {
                    std::lock_guard lock(Mutex);
                    position = PlayerPosition;
                    return HavePlayer;
                },
                [](const asi_debug::Vector& position)
                {
                    std::lock_guard lock(Mutex);
                    PendingMove = position;
                } });
            asi_debug::Menu::SetSpeed({
                []() { return Speed.load(); },
                [](float speed) { Speed = std::clamp(speed, 0.0f, 4.0f); } });
            asi_debug::AddMenuPage();
#endif
        }
    }
}
