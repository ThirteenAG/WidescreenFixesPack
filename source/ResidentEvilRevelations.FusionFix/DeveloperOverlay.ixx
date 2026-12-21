module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#include <xinput.h>

export module DeveloperOverlay;

import ComVars;

#pragma comment(lib, "version.lib")

namespace
{
    // The player list and the game state the player getter checks; the getter returns player n of the list
    GameRef<uintptr_t> Players;
    GameRef<uintptr_t> GameState;
    const uint8_t* (__thiscall* GetPlayer)(uintptr_t, int) = nullptr;
    constexpr uint32_t CharacterPosition = 0x40;

    uintptr_t FirstPlayer()
    {
        auto players = Players.get();
        if (!players || !GameState.get())
            return 0;
        return reinterpret_cast<uintptr_t>(GetPlayer(players, 0));
    }

    // The menu moves the player from the overlay's thread; the move is made in the camera's update
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;

    // uCameraManage publishes the view it hands to the renderer: vertical FOV +0x3C (degrees), eye +0x40,
    // up +0x50, target +0x60. sGameCamera holds the gameplay one at +0xCE0.
    constexpr uint32_t GameCameraManage = 0xCE0;
    constexpr uint32_t CamFOV = 0x3C;
    constexpr uint32_t CamEye = 0x40;
    constexpr uint32_t CamUp = 0x50;
    constexpr uint32_t CamTarget = 0x60;
    SafetyHookMid CameraOutputHook;

    void CameraOutput(SafetyHookContext& regs)
    {
        const auto manager = uintptr_t(regs.esi);
        auto root = pGameCamera.get();
        if (!root || *reinterpret_cast<uintptr_t*>(root + GameCameraManage) != manager)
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

        auto vector = [manager](uint32_t offset) -> asi_debug::Vector&
        {
            return *reinterpret_cast<asi_debug::Vector*>(manager + offset);
        };
        auto eye = vector(CamEye);
        auto target = vector(CamTarget);
        auto up = vector(CamUp);
        auto toTarget = target - eye;
        const float distance = (std::max)(toTarget.Length(), 1.0f);
        auto forward = toTarget.Normalized();
        auto& fov = *reinterpret_cast<float*>(manager + CamFOV);
        if (asi_debug::FreeCamera::Update(dt, eye, forward, up, &fov))
        {
            vector(CamEye) = eye;
            vector(CamTarget) = eye + forward * distance;
            vector(CamUp) = up;
        }
    }

    // The game's input reads: the DirectInput keyboard into the key bits, the cursor into sGameMouse, and the pads
    SafetyHookInline KeyboardHook;
    SafetyHookInline MouseHook;
    DWORD(WINAPI* PadStateNext)(DWORD, XINPUT_STATE*) = nullptr;
    bool GameInputBlocked();

    int __fastcall KeyboardRead(void* input, void*, uint32_t* keys)
    {
        if (GameInputBlocked())
            return 0;
        return KeyboardHook.unsafe_thiscall<int>(input, keys);
    }

    int __fastcall MouseRead(void* mouse, void*, POINT* cursor)
    {
        if (GameInputBlocked())
            return 0;
        return MouseHook.unsafe_thiscall<int>(mouse, cursor);
    }

    DWORD WINAPI PadState(DWORD user, XINPUT_STATE* state)
    {
        const auto result = PadStateNext(user, state);
        if (result == ERROR_SUCCESS && state && GameInputBlocked())
            state->Gamepad = {};
        return result;
    }

    // The game imports XInput by ordinal (2 is XInputGetState). The entry's current value is kept before it is
    // replaced, since the pad thread already reads it.
    void HookPadState()
    {
        const auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        const auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        auto import = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
        while (_stricmp(reinterpret_cast<const char*>(base + import->Name), "XINPUT1_3.dll"))
            ++import;
        auto names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + import->OriginalFirstThunk);
        auto entries = reinterpret_cast<void**>(base + import->FirstThunk);
        size_t i = 0;
        while (names[i].u1.Ordinal != (IMAGE_ORDINAL_FLAG | 2))
            ++i;
        PadStateNext = reinterpret_cast<decltype(PadStateNext)>(entries[i]);
        injector::WriteMemory(&entries[i], reinterpret_cast<void*>(PadState), true);
    }
}

export namespace RevOverlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    float actualFPS = 0.0f;
    std::atomic<HWND> cursorWindow{ nullptr };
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

    constexpr wchar_t WindowProperty[] = L"ResidentEvilRevelations.FusionFix.Overlay.Window";
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto original = reinterpret_cast<WNDPROC>(GetPropW(window, WindowProperty));
        if (!original) return DefWindowProcW(window, message, wParam, lParam);
        if (message == WM_NULL && cursorWindow.load() != window)
        {
            WindowCursor::Attach(window);
            if (WindowCursor::Window == window)
                cursorWindow.store(window);
        }
        if (message == WM_NCDESTROY && cursorWindow.load() == window)
            cursorWindow.store(nullptr);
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

    bool OverlayOpen()
    {
        return Overlay.BlocksInput();
    }

    void InstallDebug()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        // The end of uCameraManage::move: the eye, up and target were just published
        auto output = hook::pattern("D9 5E 68 8B 03 8B 50 30 FF D2 33 FF 39 BE 08 01 00 00");
        CameraOutputHook = safetyhook::create_mid(output.get_first(3), CameraOutput);
        auto player = hook::pattern("8B 0D ? ? ? ? 85 C9 75 14 68 ? ? ? ? 6A 3E 68 ? ? ? ? E8 ? ? ? ? 83 C4 0C 8B 0D ? ? ? ? 8D 54 24 0A 52 E8 ? ? ? ? 8B F8 A1");
        const auto getter = injector::GetBranchDestination(player.get_first(41)).get_raw<uint8_t>();
        Players.SetAddress(*player.get_first<uintptr_t*>(2));
        GameState.SetAddress(injector::ReadMemory<uintptr_t*>(getter + 17));
        GetPlayer = reinterpret_cast<decltype(GetPlayer)>(getter);

        // The input thread already runs: the hooks are enabled only once they are stored
        auto keyboard = hook::pattern("81 EC 00 01 00 00 53 55 56 8B F1 83 BE 08 0A 00 00 00 57 0F 84");
        KeyboardHook = safetyhook::create_inline(keyboard.get_first(), KeyboardRead, safetyhook::InlineHook::StartDisabled);
        auto mouse = hook::pattern("83 EC 30 89 0C 24 8B 0D ? ? ? ? 33 D2 3B CA 74 26 8B 81 A4 00 00 00");
        MouseHook = safetyhook::create_inline(mouse.get_first(), MouseRead, safetyhook::InlineHook::StartDisabled);
        (void)KeyboardHook.enable();
        (void)MouseHook.enable();
        HookPadState();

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

namespace
{
    bool GameInputBlocked()
    {
        return RevOverlay::BlocksInput();
    }
}
