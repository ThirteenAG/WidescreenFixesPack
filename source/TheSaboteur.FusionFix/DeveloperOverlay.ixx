module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "OverlayInput.hpp"
#include "Shared/CursorConfinement.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

import Bindings;

// Debug menu and free camera (Debug builds). Each frame the main loop copies the game camera's matrix (row 0 right,
// row 1 up, row 2 forward, row 3 position; y up; row 0 is up x forward, the screen's left) into the renderer's main camera through
// OdinCamera::SetViewMatrix. While flying that copy gets the free camera's matrix instead; the game camera itself is
// untouched. World changes from the menu are queued and made there, on the game's thread.
namespace SaboteurDebug
{
    using asi_debug::Vector;

    SafetyHookInline SetViewMatrixHook;
    GameRef<uintptr_t>* Renderer = nullptr;
    int* CameraCount = nullptr;
    uintptr_t* Cameras = nullptr;
    uintptr_t* PlayerPointer = nullptr;     // the main player (also owns the game's time scale)
    uintptr_t* DayManager = nullptr;
    uintptr_t* TeleportManager = nullptr;
    void* TeleportFunction = nullptr;       // queues the game's own teleport (with streaming and loading)

    constexpr uint32_t PlayerBody = 2384;       // its slot 10 gives the position
    constexpr uint32_t PlayerTimeScale = 3576;
    constexpr uint32_t DaySeconds = 24;
    constexpr uint32_t DayRate = 28;
    constexpr uint32_t DayBlending = 52;
    constexpr uint32_t DayBlendStart = 64;

    std::mutex Mutex;
    std::optional<float> PendingHours, PendingSpeed;
    std::optional<bool> PendingFreeze;
    std::optional<Vector> PendingTeleport;
    std::optional<Vector> PlayerPosition;
    float Hours = 12.0f, Speed = 1.0f, FrozenRate = 0.0f;
    bool Frozen = false, HaveDay = false;
    std::atomic<bool> MenuOpen{ false };    // the overlay has the input: the camera holds still

    uintptr_t Player()
    {
        return *PlayerPointer;
    }

    void Apply()
    {
        std::lock_guard lock(Mutex);
        const auto player = Player();
        const auto day = *DayManager;
        if (day)
        {
            auto& seconds = *reinterpret_cast<float*>(day + DaySeconds);
            auto& rate = *reinterpret_cast<float*>(day + DayRate);
            if (PendingHours)
            {
                const float hours = std::fmod(std::clamp(*PendingHours, 0.0f, 24.0f), 24.0f);
                seconds = std::floor(seconds / 86400.0f) * 86400.0f + hours * 3600.0f;
                *reinterpret_cast<float*>(day + DayBlendStart) = seconds;
                *reinterpret_cast<uint8_t*>(day + DayBlending) = 0;
                PendingHours.reset();
            }
            if (PendingFreeze)
            {
                if (*PendingFreeze && rate != 0.0f)
                    FrozenRate = rate, rate = 0.0f;
                else if (!*PendingFreeze && rate == 0.0f)
                    rate = FrozenRate;
                PendingFreeze.reset();
            }
            Hours = std::fmod(std::fmod(seconds, 86400.0f) + 86400.0f, 86400.0f) / 3600.0f;
            Frozen = rate == 0.0f;
            HaveDay = true;
        }
        else
            HaveDay = false;
        if (!player)
        {
            PlayerPosition.reset();
            PendingTeleport.reset();
            PendingSpeed.reset();
            return;
        }
        const auto scale = player + PlayerTimeScale;
        if (PendingSpeed)
        {
            if (std::abs(*PendingSpeed - 1.0f) < 0.001f)
            {
                *reinterpret_cast<uint8_t*>(scale + 24) = 0;
                *reinterpret_cast<float*>(scale + 20) = 0.0f;
                *reinterpret_cast<float*>(scale + 16) = 1.0f;
                *reinterpret_cast<float*>(scale + 28) = 1.0f;
            }
            else
            {
                *reinterpret_cast<uint8_t*>(scale + 24) = 1;
                *reinterpret_cast<float*>(scale + 16) = *PendingSpeed;
            }
            PendingSpeed.reset();
        }
        Speed = *reinterpret_cast<uint8_t*>(scale + 24) ? *reinterpret_cast<float*>(scale + 16) : 1.0f;
        const auto body = player + PlayerBody;
        const auto position = reinterpret_cast<const float*(__thiscall*)(uintptr_t)>((*reinterpret_cast<uintptr_t**>(body))[10])(body);
        PlayerPosition = Vector{ position[0], position[1], position[2] };
        if (PendingTeleport)
        {
            // Facing where the camera looks, level
            auto forward = asi_debug::FreeCamera::Forward();
            forward.y = 0.0f;
            forward = forward.Length() > 1e-3f ? forward.Normalized() : Vector{ 0, 0, 1 };
            const Vector up{ 0, 1, 0 };
            const auto right = up.Cross(forward);
            alignas(16) float matrix[16]{ right.x, right.y, right.z, 0, up.x, up.y, up.z, 0, forward.x, forward.y, forward.z, 0,
                PendingTeleport->x, PendingTeleport->y, PendingTeleport->z, 1 };
            // Where the request comes from, for the game's own log: file, function, line
            static const struct { const char* file; const char* function; int line; } source{ "DeveloperOverlay.ixx", "Debug menu teleport", 0 };
            reinterpret_cast<void(__thiscall*)(uintptr_t, const void*, const float*, void*, int, int, int, int, int)>(TeleportFunction)(
                *TeleportManager, &source, matrix, nullptr, 1, 0, 0, 0, 0);
            PendingTeleport.reset();
        }
    }

    float* __fastcall SetViewMatrix(uintptr_t camera, void* edx, const float* matrix)
    {
        const auto renderer = Renderer->get();
        const auto game = *CameraCount > 0 ? *Cameras : 0;
        if (!renderer || !game || camera != *reinterpret_cast<uintptr_t*>(renderer + 2980) || matrix != reinterpret_cast<const float*>(game + 0x30))
            return SetViewMatrixHook.unsafe_fastcall<float*>(camera, edx, matrix);

        Apply();
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart && !MenuOpen ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        Vector position{ matrix[12], matrix[13], matrix[14] };
        Vector forward{ matrix[8], matrix[9], matrix[10] };
        Vector up{ 0, 1, 0 };
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
            return SetViewMatrixHook.unsafe_fastcall<float*>(camera, edx, matrix);
        const auto right = up.Cross(forward).Normalized();
        alignas(16) static float view[16];
        const float rows[16]{ right.x, right.y, right.z, 0, up.x, up.y, up.z, 0, forward.x, forward.y, forward.z, 0,
            position.x, position.y, position.z, 1 };
        std::copy(std::begin(rows), std::end(rows), view);
        return SetViewMatrixHook.unsafe_fastcall<float*>(camera, edx, view);
    }

    void Install()
    {
        Renderer = SaboteurBindings::Renderer();
        auto cameras = hook::pattern("83 EC 50 56 57 8B 7C 24 5C 3B 3D ? ? ? ? 8B F1 7D 10 8B C7 69 C0 30 19 00 00 03 05 ? ? ? ? EB 02 33 C0 D9 40 50");
        CameraCount = *cameras.get_first<int*>(11);
        Cameras = *cameras.get_first<uintptr_t*>(29);
        PlayerPointer = *hook::get_pattern<uintptr_t*>("8B 0D ? ? ? ? 85 C9 5E 74 3E D9 04 24 DC 15", 2);
        DayManager = *hook::get_pattern<uintptr_t*>("D9 44 24 04 8B 0D ? ? ? ? 83 EC 08 D9 5C 24 04 D9 44 24 10 D9 1C 24 E8", 6);
        auto teleport = hook::pattern("8B 0D ? ? ? ? C7 44 24 48 ? ? ? ? C7 44 24 4C ? ? ? ? C7 44 24 50 50 02 00 00 E8");
        TeleportManager = *teleport.get_first<uintptr_t*>(2);
        TeleportFunction = injector::GetBranchDestination(teleport.get_first(30)).get<void>();
        SetViewMatrixHook = safetyhook::create_inline(hook::get_pattern("8B 44 24 04 56 8B F1 57 8D 7E 04 50 8B CF E8 ? ? ? ? 57 83 C6 44 56 E8"), SetViewMatrix);

        asi_debug::FreeCamera::rightHanded = true;
        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 200.0f;
        asi_debug::Menu::SetTime({
            []() { std::lock_guard lock(Mutex); return Hours; },
            [](float hours) { std::lock_guard lock(Mutex); PendingHours = hours; Hours = hours; },
            []() { std::lock_guard lock(Mutex); return Frozen; },
            [](bool frozen) { std::lock_guard lock(Mutex); PendingFreeze = frozen; Frozen = frozen; } });
        asi_debug::Menu::SetSpeed({
            []() { std::lock_guard lock(Mutex); return Speed; },
            [](float speed) { std::lock_guard lock(Mutex); PendingSpeed = std::clamp(speed, 0.05f, 4.0f); Speed = *PendingSpeed; } });
        asi_debug::Menu::SetTeleport({
            [](Vector& position)
            {
                std::lock_guard lock(Mutex);
                if (PlayerPosition)
                    position = *PlayerPosition;
                return PlayerPosition.has_value();
            },
            [](const Vector& position) { std::lock_guard lock(Mutex); PendingTeleport = position; } });
        asi_debug::AddMenuPage();
    }
}

export namespace SaboteurOverlay
{
    asi_overlay::D3D9Overlay Overlay;
    SafetyHookInline ProcedureHook;
    SafetyHookMid InputHook;
    GameRef<uintptr_t>* Players = nullptr;
    HMODULE Module = nullptr;
    IDirect3DDevice9* Device = nullptr;
    HWND Window = nullptr;
    std::atomic<bool> Hotkey{ false };
    std::atomic<bool> LegacyKeys{ false }, LegacyWheel{ false };
    std::array<bool, 238> PreviousKeys{};

    void NativeInput(uintptr_t player)
    {
#ifdef ASI_OVERLAY
        if (!Overlay.context || !Overlay.IsOpen() || !Window || GetForegroundWindow() != Window)
        {
            PreviousKeys.fill(false);
            return;
        }
        // DirectInput's exclusive mouse suppresses Win32 mouse messages. Feed its native
        // client-pixel cursor and physical buttons before the game input cache is cleared.
        asi_overlay::Overlay::Scope scope(Overlay);
        auto& io = ImGui::GetIO();
        const auto x = *reinterpret_cast<const float*>(player + 548);
        const auto y = *reinterpret_cast<const float*>(player + 552);
        if (std::isfinite(x) && std::isfinite(y))
            ImGui_ImplWin32_WndProcHandler(Window, WM_MOUSEMOVE, 0,
                MAKELPARAM(static_cast<SHORT>(x), static_cast<SHORT>(y)));
        const auto buttons = reinterpret_cast<const uint8_t*>(player + 268);
        for (int i = 0; i < 5; ++i)
            io.AddMouseButtonEvent(i, (buttons[i] & 0x80) != 0);
        const auto wheel = *reinterpret_cast<const LONG*>(player + 264);
        if (wheel && !LegacyWheel)
            io.AddMouseWheelEvent(0, float(wheel) / WHEEL_DELTA);
        if (!LegacyKeys)
        {
            const auto keys = reinterpret_cast<const uint8_t*>(player);
            for (unsigned scan = 1; scan < PreviousKeys.size(); ++scan)
            {
                const bool down = (keys[scan] & 0x80) != 0;
                if (down == PreviousKeys[scan])
                    continue;
                PreviousKeys[scan] = down;
                const bool extended = (scan & 0x80) != 0;
                const auto code = scan & 0x7F;
                const auto key = MapVirtualKeyW(code | (extended ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX);
                if (key)
                    ImGui_ImplWin32_WndProcHandler(Window, down ? WM_KEYDOWN : WM_KEYUP, key,
                        1 | (code << 16) | (extended ? 1u << 24 : 0) | (down ? 0 : 3u << 30));
            }
            io.AddKeyEvent(ImGuiMod_Ctrl, (keys[0x1D] | keys[0x9D]) & 0x80);
            io.AddKeyEvent(ImGuiMod_Shift, (keys[0x2A] | keys[0x36]) & 0x80);
            io.AddKeyEvent(ImGuiMod_Alt, (keys[0x38] | keys[0xB8]) & 0x80);
        }
#endif
    }

    std::string BuildTime()
    {
        wchar_t path[32768]{};
        GetModuleFileNameW(Module, path, static_cast<DWORD>(std::size(path)));
        DWORD ignored = 0;
        const auto size = GetFileVersionInfoSizeW(path, &ignored);
        std::vector<uint8_t> bytes(size);
        wchar_t* text = nullptr;
        UINT length = 0;
        if (size && GetFileVersionInfoW(path, 0, size, bytes.data()) &&
            VerQueryValueW(bytes.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&text), &length) && text)
            return asi_settings::text::Narrow(text);
        return "Unknown";
    }

    LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_MOUSEWHEEL)
            LegacyWheel = true;
        if (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP)
            LegacyKeys = true;
        LRESULT result = 0;
        if (Overlay.Message(window, message, wParam, lParam, result))
            return result;
        if constexpr (WFP::DeveloperOverlay)
        {
            if (asi_debug::FreeCamera::Message(message, wParam, lParam))
                return 0;
        }
        if (WFP::DeveloperOverlay && (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || Hotkey))
            return 0;
        return ProcedureHook.unsafe_stdcall<LRESULT>(window, message, wParam, lParam);
    }

    void Frame(IDirect3DDevice9* device)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!device)
            return;
        if (Device != device)
        {
            D3DDEVICE_CREATION_PARAMETERS parameters{};
            if (FAILED(device->GetCreationParameters(&parameters)))
                return;
            Window = parameters.hFocusWindow;
            Device = device;
            asi_debug::FreeCamera::window = Window;
        }
        const auto window = Window;
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !Hotkey)
            Overlay.SetOpen(!Overlay.IsOpen());
        Hotkey = down;
        CursorConfinement::Suspend(Overlay.BlocksInput());
        SaboteurDebug::MenuOpen = Overlay.BlocksInput();
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, Module);
    }

    void BeforeReset()
    {
        Overlay.BeforeReset();
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    void Install()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        auto pattern = hook::pattern("A1 ? ? ? ? D9 44 24 0C 51 8D 0C 06 D9 1C 24 E8 ? ? ? ? 83 C7 01 81 C6 60 30 00 00");
        Players = SaboteurBindings::Players();
        InputHook = safetyhook::create_mid(pattern.get_first(21), [](SafetyHookContext& context)
        {
            const auto players = Players->get();
            if (players)
            {
                if (context.esi == 0)
                {
                    NativeInput(players);
                    // The game's DirectInput mouse (exclusive: no window messages): its movement turns the free camera
                    if (asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                        asi_debug::FreeCamera::AddMouse(*reinterpret_cast<const LONG*>(players + 256), *reinterpret_cast<const LONG*>(players + 260));
                }
                SaboteurOverlayInput::Filter(players + context.esi, BlocksInput());
            }
        });
        pattern = hook::pattern("8B 44 24 08 53 56 33 DB 33 F6 3D 00 01 00 00");
        ProcedureHook = safetyhook::create_inline(pattern.get_first(), Procedure);
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Install), &Module);
        SaboteurDebug::Install();
        asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
        {
            static const auto time = BuildTime();
            ui.Value("Version", rsc_ProductVersion);
            ui.Value("BuildTimeUtc", time.c_str());
            ui.Value("Graphics API", "Direct3D 9");
            IDirect3DSurface9* surface = nullptr;
            if (Device && SUCCEEDED(Device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
            {
                D3DSURFACE_DESC description{};
                surface->GetDesc(&description);
                surface->Release();
                ui.Value("Resolution", std::to_string(description.Width) + " x " + std::to_string(description.Height));
            }
        });
        WFP::onBeforeReset() += BeforeReset;
        WFP::onShutdownEvent() += []()
        {
            Overlay.ShutdownRenderer();
            Device = nullptr;
        };
    }
}
