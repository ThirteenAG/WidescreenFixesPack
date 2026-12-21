module;
#include <stdafx.h>
#include "Shared/RWGTA/UpdateCheck.hpp"
#include <commctrl.h>
#include <windowsx.h>
#include "FixSettings.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/Overlay.hpp"
#include "overlay/DebugPage.hpp"

export module DeveloperOverlay;
import ComVars;
import OverlayD3D7;
import Display;
import Camera;
import Hud;
import NativeMenu;
import FrameRate;

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "version.lib")

// Debug tools: the free camera and the debug menu. The mission camera keeps its position, view direction and the
// view, frustum and culling data built from them in one block of the renderer. The scene is drawn from that block,
// and its view is handed to Direct3D at the end of the scene. While the camera flies, the flown camera is built into
// the block with the game's own camera setter when the scene starts, and the game's block comes back when the scene
// ends, so the game's logic and its mouse picking never see the flown camera.
namespace ParadiseDebug
{
    using asi_debug::Vector;

    constexpr size_t CameraOffset = 60;         // the camera in the renderer
    constexpr size_t CameraSize = 472;
    constexpr size_t ListStart = 236, ListEnd = 264; // a container the camera owns: never copied

    SafetyHookMid ApplyHook, RestoreHook;
    uint8_t** Renderer = nullptr;
    uint8_t* Mission = nullptr;                 // nonzero while a mission scene is drawn
    void(__thiscall* LookFrom)(uint8_t*, const float*, const float*) = nullptr;
    uint8_t Saved[CameraSize]{};
    uint8_t* SavedCamera = nullptr;
    bool Drawn = false;                         // a mission scene was drawn since the last frame was shown

    uint8_t* Camera()
    {
        const auto renderer = *Renderer;
        return renderer ? renderer + CameraOffset : nullptr;
    }

    void Copy(uint8_t* to, const uint8_t* from)
    {
        std::memcpy(to, from, ListStart);
        std::memcpy(to + ListEnd, from + ListEnd, CameraSize - ListEnd);
    }

    // The scene starts: the flown camera into the block
    void Apply()
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        const auto camera = Camera();
        if (!camera || !*Mission)
            return;
        Drawn = true;
        const auto* position = reinterpret_cast<const float*>(camera);
        const auto* forward = reinterpret_cast<const float*>(camera + 12);
        Vector eye{ position[0], position[1], position[2] };
        Vector f{ forward[0], forward[1], forward[2] };
        Vector up{ 0, 0, 1 };
        if (!asi_debug::FreeCamera::Update(dt, eye, f, up))
            return;

        Copy(Saved, camera);
        SavedCamera = camera;
        const float at[3]{ eye.x, eye.y, eye.z };
        const auto n = f.Normalized();
        const float direction[3]{ n.x, n.y, n.z };
        LookFrom(camera, at, direction);
    }

    // The scene ends, after the view went to Direct3D: the game's block back, its view to be handed over again
    void Restore()
    {
        const auto camera = SavedCamera;
        SavedCamera = nullptr;
        if (!camera || camera != Camera())
            return;
        Copy(camera, Saved);
        camera[208] = 1;
    }

    // A frame is shown: without a mission scene (menus, loading) the camera stops flying and the game gets its input
    void Frame()
    {
        if (!Drawn && asi_debug::FreeCamera::Active())
            asi_debug::FreeCamera::Set(false);
        Drawn = false;
    }

    void Install()
    {
        auto apply = hook::pattern("8B 0D ? ? ? ? E8 ? ? ? ? 38 1D ? ? ? ? 0F 84");
        Renderer = *apply.get_first<uint8_t**>(2);
        Mission = *apply.get_first<uint8_t*>(13);
        ApplyHook = safetyhook::create_mid(apply.get_first(), [](SafetyHookContext&) { Apply(); });
        auto restore = hook::pattern("8B 0D ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 8B 08 50 FF 51 18");
        RestoreHook = safetyhook::create_mid(restore.get_first(11), [](SafetyHookContext&) { Restore(); });
        LookFrom = reinterpret_cast<decltype(LookFrom)>(hook::get_pattern("55 8B EC 83 EC 0C 8B 45 08 56 8B F1 C7 86 E4 00 00 00 01 00 00 00 8B 08 89 0E"));

        asi_debug::Menu::SetSpeed({ []() { return ParadiseFrameRate::Speed.load(); },
            [](float speed) { ParadiseFrameRate::Speed = std::clamp(speed, 0.1f, 4.0f); } });
        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 100.0f;
        asi_debug::AddMenuPage();
    }
}

export namespace ParadiseOverlay
{
    inline D3D7Overlay Overlay;
    inline bool HotkeyDown = false;
    inline bool InputSuspended = false;
    inline std::atomic<HWND> AttachedWindow{ nullptr };
    inline GameRef<uint8_t*> Application;

    inline UINT PauseSettingMessage()
    {
        static const auto message = RegisterWindowMessageW(L"WFP.ParadiseCracked.PauseSetting");
        return message;
    }

    inline HMODULE Module()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Module), &module);
        return module;
    }

    inline std::string BuildTime()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(Module(), path, DWORD(std::size(path)));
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

    // The game owns mouse and keyboard through exclusive DirectInput: while the overlay (or a notice) needs them,
    // the game's devices are released, so Windows delivers the input to the window instead.
    inline void Suspend(bool suspended)
    {
        if (suspended == InputSuspended)
            return;
        InputSuspended = suspended;
        using Call = void(__thiscall*)(uint8_t*);
        for (auto* device : { &MouseInput, &KeyboardInput })
        {
            if (device->is_initialized() && device->get())
                (*reinterpret_cast<Call**>(device->get()))[suspended ? 4 : 3](device->get());
        }
    }

    inline bool GameKey(uint8_t scan)
    {
        return KeyboardInput.is_initialized() && KeyboardInput.get() && KeyboardInput.get()[532 + scan];
    }

    inline LPARAM OverlayPoint(LPARAM lParam)
    {
        // The overlay is laid out over the window's client area and drawn into the game's picture
        RECT client{};
        GetClientRect(ParadiseDisplay::Window, &client);
        const int width = ParadiseDisplay::Logical.get_ptr()[0], height = ParadiseDisplay::Logical.get_ptr()[1];
        if (client.right <= 0 || client.bottom <= 0 || width <= 0 || height <= 0)
            return lParam;
        const POINT game = ParadiseDisplay::ToGame({ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) });
        const int x = int(std::lround(game.x * double(client.right) / width));
        const int y = int(std::lround(game.y * double(client.bottom) / height));
        return MAKELPARAM(x, y);
    }

    inline LRESULT CALLBACK Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP)
            && WFP::DeveloperOverlay && wParam == VK_F10)
            return 0;
        if (const auto pause = PauseSettingMessage(); pause && message == pause)
        {
            if (const auto app = Application.get(); app && !app[16])
                ParadiseDisplay::UpdateBackgroundPause(app, window);
            return 0;
        }
        if (message == WM_CLOSE)
        {
            // Leave the window alive until the game's normal shutdown releases its renderer.
            if (const auto app = Application.get())
            {
                app[16] = 1;
                return 0;
            }
        }
        if (message == WM_MOUSEWHEEL)
            ParadiseMenu::Wheel(GET_WHEEL_DELTA_WPARAM(wParam));
        if (message == WM_DESTROY)
            RWGTA::UpdateCheck::OnExit();
        if (message == WM_NCDESTROY)
        {
            Overlay.ShutdownRenderer();
            RemoveWindowSubclass(window, Message, 0x5043);
            AttachedWindow = nullptr;
        }
        if (Overlay.IsOpen() && message >= WM_MOUSEMOVE && message <= WM_MBUTTONDBLCLK)
            lParam = OverlayPoint(lParam);
        LRESULT result = 0;
        if (Overlay.Message(window, message, wParam, lParam, result))
            return result;
        if constexpr (WFP::DeveloperOverlay)
        {
            if (asi_debug::FreeCamera::Message(message, wParam, lParam))
                return 0;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    inline void Attach(HWND window)
    {
        if (window && window != AttachedWindow.load() && SetWindowSubclass(window, Message, 0x5043, 0))
        {
            AttachedWindow = window;
            WindowCursor::Attach(window);
        }
    }

    inline void ProcessFrame()
    {
        const auto window = ParadiseDisplay::Window;
        ParadiseCamera::Frame();
        ParadiseHud::Frame();
        RWGTA::UpdateCheck::Tick();
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(ParadiseDisplay::Device.get(), window, Module());
        if constexpr (WFP::DeveloperOverlay)
        {
            const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) || GameKey(0x1D) || GameKey(0x9D);
            const bool key = (GetAsyncKeyState(VK_F10) & 0x8000) || GameKey(0x44);
            const bool down = window && GetForegroundWindow() == window && ctrl && key;
            if (down && !HotkeyDown && Overlay.Available())
                Overlay.SetOpen(!Overlay.IsOpen());
            HotkeyDown = down;

            // Ctrl+B from the game's keyboard, when its exclusive keyboard keeps the key from Windows
            static bool cameraKey = false;
            const bool b = window && GetForegroundWindow() == window && ctrl && GameKey(0x30) && !(GetAsyncKeyState('B') & 0x8000);
            if (b && !cameraKey && !Overlay.IsOpen())
                asi_debug::FreeCamera::Toggle();
            cameraKey = b;
            asi_debug::FreeCamera::window = window;
            ParadiseDebug::Frame();
        }
        Suspend(Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput());
        CursorConfinement::Suspend(Overlay.BlocksInput());
    }

    inline void Frame()
    {
        static std::once_flag gameInit;
        std::call_once(gameInit, []()
        {
            WFP::onGameInitEvent().executeAll();
        });
        WFP::onGameProcessEvent().executeAll();
    }

    class FrameEvents
    {
    public:
        FrameEvents()
        {
            WFP::onGameProcessEvent() += []()
            {
                ProcessFrame();
            };
        }
    } frameEvents;

    inline void WINAPI Exit(UINT code)
    {
        RWGTA::UpdateCheck::OnExit();
        WindowCursor::Shutdown();
        ExitProcess(code);
    }

    inline void Init()
    {
        WindowCursor::Initialize(FixSettings());
        auto app = hook::pattern("88 5E 10 88 5E 11 C7 06 ? ? ? ? E8 ? ? ? ? 89 35 ? ? ? ? E8 ? ? ? ? 8B CE");
        Application.SetAddress(*app.get_first<uint8_t**>(19));
        const auto readPause = []()
        {
            const bool enabled = FixSettings().Bool("MAIN.PauseOnFocusLoss");
            ParadiseDisplay::PauseOnFocusLoss.store(enabled, std::memory_order_relaxed);
            if (const auto window = AttachedWindow.load())
            {
                if (const auto message = PauseSettingMessage())
                    PostMessageW(window, message, 0, 0);
            }
        };
        readPause();
        FixSettings().OnChange("MAIN.PauseOnFocusLoss", readPause);
        auto input = hook::pattern("8B 0D ? ? ? ? 8B 01 FF 50 10 8B 0D ? ? ? ? 8B 01 FF 50 10 8B 4E 08");
        MouseInput.SetAddress(*input.get_first<uint8_t**>(2));
        KeyboardInput.SetAddress(*input.get_first<uint8_t**>(13));

        asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
        {
            static const auto build = BuildTime();
            ui.Value("Version", rsc_ProductVersion);
            ui.Value("BuildTimeUtc", build.c_str());
            ui.Value("Graphics API", "Direct3D 7");
            ui.Value("Resolution", std::format("{} x {}", ParadiseDisplay::Logical.get_ptr()[0], ParadiseDisplay::Logical.get_ptr()[1]).c_str());
        });

        RWGTA::UpdateCheck::Config config;
        config.pluginId = "ParadiseCracked.FusionFix";
        config.fileVersion = rsc_FileVersion;
        config.settings = &FixSettings();
        config.playable = []()
        {
            return ParadiseDisplay::MenuReady && !ParadiseDisplay::GameRequest && !ParadiseDisplay::MovieFrame
                && !Overlay.IsOpen() && GetForegroundWindow() == ParadiseDisplay::Window;
        };
        config.format = [](const std::string& latest, bool hub)
        {
            // Automatic: the Windows display language when the texts have it, else English
            auto language = FixSettings().String("MAIN.TextLanguage");
            if (language.empty() || language == "auto")
            {
                switch (PRIMARYLANGID(GetUserDefaultUILanguage()))
                {
                    case LANG_FRENCH: language = "fr"; break;
                    case LANG_GERMAN: language = "de"; break;
                    case LANG_ITALIAN: language = "it"; break;
                    case LANG_SPANISH: language = "es"; break;
                    default: language = "en"; break;
                }
            }
            auto texts = FixSettings().GetTexts();
            texts.Select(language);
            auto line = texts.Resolve(hub ? "@update.availablehub" : "@update.availablesite");
            for (const auto& [key, value] : { std::pair<std::string, std::string>{ "{name}", texts.Resolve("@plugin.name") }, { "{version}", latest } })
                if (const auto at = line.find(key); at != std::string::npos)
                    line.replace(at, key.size(), value);
            return asi_settings::text::Widen(line);
        };
        config.show = [](const std::wstring& line)
        {
            // The game's own notices are Windows message boxes too
            Suspend(true);
            MessageBoxW(ParadiseDisplay::Window, line.c_str(), L"Paradise Cracked Fusion Fix", MB_OK | MB_ICONINFORMATION);
            Suspend(false);
        };
        RWGTA::UpdateCheck::Init(std::move(config));
        IATHook::Replace(GetModuleHandleW(nullptr), "KERNEL32.dll", std::forward_as_tuple("ExitProcess", Exit));

        ParadiseDisplay::OnFrame = Frame;
        ParadiseDisplay::OnWindow = Attach;
        if constexpr (WFP::DeveloperOverlay)
            ParadiseDebug::Install();
    }
}
