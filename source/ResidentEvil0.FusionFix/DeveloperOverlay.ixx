module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/WindowCursor.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

export module DeveloperOverlay;

#pragma comment(lib, "version.lib")

// Debug tools: the free camera and the debug menu. The camera system asks each viewport's camera for its view matrix
// once per frame; while the camera flies, the main viewport's answer is turned into the flown one. The game's camera
// keeps its own position, so the game, its triggers and its sound go on as before. The room's scrolling follows the
// view it was drawn with, so it pans with the flight and settles back after it.
namespace RE0Debug
{
    using asi_debug::Vector;

    SafetyHookMid ViewHook;
    uint8_t** Main = nullptr;       // the main system: +0x74 the game speed every frame's time step is scaled by

    // A camera's frame: rows right, up, forward and position
    void Frame(float* m, const Vector& position, const Vector& forward, const Vector& up)
    {
        const auto f = forward.Normalized();
        const auto r = up.Cross(f).Normalized();
        const auto u = f.Cross(r);
        const Vector rows[4]{ r, u, f, position };
        for (int i = 0; i < 4; ++i)
        {
            m[i * 4 + 0] = rows[i].x;
            m[i * 4 + 1] = rows[i].y;
            m[i * 4 + 2] = rows[i].z;
            m[i * 4 + 3] = i == 3 ? 1.0f : 0.0f;
        }
    }

    // The inverse of a frame
    void Invert(float* out, const float* m)
    {
        for (int i = 0; i < 3; ++i)
        {
            for (int j = 0; j < 3; ++j)
                out[i * 4 + j] = m[j * 4 + i];
            out[i * 4 + 3] = 0.0f;
        }
        for (int j = 0; j < 3; ++j)
            out[12 + j] = -(m[12] * m[j * 4] + m[13] * m[j * 4 + 1] + m[14] * m[j * 4 + 2]);
        out[15] = 1.0f;
    }

    void Multiply(float* out, const float* a, const float* b)
    {
        float r[16]{};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                r[i * 4 + j] = a[i * 4] * b[j] + a[i * 4 + 1] * b[4 + j] + a[i * 4 + 2] * b[8 + j] + a[i * 4 + 3] * b[12 + j];
        std::memcpy(out, r, sizeof(r));
    }

    // A viewport's camera gave its view matrix (eax); ebx the camera, esi the viewport's matrices. Viewport 0 is the
    // game's view of the room.
    void View(SafetyHookContext& regs)
    {
        const auto camera = reinterpret_cast<uint8_t*>(regs.ebx);
        const auto viewport = reinterpret_cast<uint8_t*>(regs.esi) - 296;
        if (*reinterpret_cast<uint8_t**>(viewport + 4) != camera || viewport[17] != 0 || !viewport[16])
            return;

        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        // The camera's own frame (+64 position, +80 up, +96 target) and the view the game made from it
        const auto fields = reinterpret_cast<const float*>(camera + 64);
        const Vector position{ fields[0], fields[1], fields[2] }, up{ fields[4], fields[5], fields[6] }, target{ fields[8], fields[9], fields[10] };
        Vector eye = position, forward = target - position, flownUp = up;
        if (!asi_debug::FreeCamera::Update(dt, eye, forward, flownUp))
            return;

        // flown view = inverse(flown frame) * game frame * game view
        const auto view = reinterpret_cast<float*>(regs.eax);
        float game[16], flown[16], inverse[16];
        Frame(game, position, target - position, up);
        Frame(flown, eye, forward, up);
        Invert(inverse, flown);
        Multiply(game, game, view);
        Multiply(view, inverse, game);
    }

    void Install()
    {
        Main = *hook::pattern("A1 ? ? ? ? 53 83 78 60 00 56 57 8B F9").get_first<uint8_t**>(1);
        ViewHook = safetyhook::create_mid(hook::pattern("8B 03 8D 8C 24 ? ? ? ? 51 8B CB FF 50 48 8B D0 8B 0A 89 8E").get_first(15), View);
        asi_debug::Menu::SetSpeed({ []()
        {
            const auto main = *Main;
            return main ? *reinterpret_cast<float*>(main + 0x74) : 1.0f;
        }, [](float speed)
        {
            if (const auto main = *Main)
                *reinterpret_cast<float*>(main + 0x74) = std::clamp(speed, 0.1f, 4.0f);
        } });
        asi_debug::FreeCamera::speed = 200.0f;
        asi_debug::FreeCamera::maxSpeed = 2000.0f;
        asi_debug::AddMenuPage();
    }
}

export namespace RE0Overlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    float actualFPS = 0.0f;
    LONG HotkeyDown = 0, HotkeyRequested = 0;
    std::function<bool()> InputReady;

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
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
        return false;
    }

    void Keyboard(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        asi_debug::FreeCamera::window = window;
        const bool down = window && Active(window) &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down)
        {
            if (!InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
        }
        else
            InterlockedExchange(&HotkeyDown, 0);
        if (InterlockedExchange(&HotkeyRequested, 0) && window && Active(window) && (!InputReady || InputReady()))
            Overlay.SetOpen(!Overlay.IsOpen());
    }

    constexpr wchar_t WindowProperty[] = L"ResidentEvil0.FusionFix.Overlay.Window";
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto original = reinterpret_cast<WNDPROC>(GetPropW(window, WindowProperty));
        if (!original) return DefWindowProcW(window, message, wParam, lParam);
        if (message != WM_NCDESTROY) WindowCursor::Attach(window);
        LRESULT result = 0;
        if (Message(window, message, wParam, lParam, result)) return result;
        if (message == WM_NCDESTROY) RemovePropW(window, WindowProperty);
        return CallWindowProcW(original, window, message, wParam, lParam);
    }
    void AttachWindow(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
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

    void Draw(IDirect3DDevice9* device)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!device)
            return;
        if (InputReady && !InputReady()) return;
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
            RE0Debug::Install();
            return true;
        }();
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }

}
