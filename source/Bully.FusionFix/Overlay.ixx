module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module Overlay;


export namespace BullyOverlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    SafetyHookInline ResetHook, PresentHook, SwapChainHook;
    thread_local bool Presenting = false;
    bool HotkeyDown = false;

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

    HRESULT WINAPI Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
        return ResetHook.unsafe_stdcall<HRESULT>(device, parameters);
    }

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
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
#ifdef ASI_OVERLAY
        asi_debug::FreeCamera::window = window;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
#endif
        return false;
    }

    void Keyboard(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !HotkeyDown)
            Overlay.SetOpen(!Overlay.IsOpen());
        HotkeyDown = down;
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput();
    }

    // Free camera and debug menu (Debug builds). The camera manager ends its frame by updating the main camera's
    // frame; flying replaces that frame's matrix first (rotation in columns right, up and forward, then the position,
    // Z up). Time, weather and teleport run the game's own script commands' code on the game's frame.
    namespace Debug
    {
#ifdef ASI_OVERLAY
        struct Vec3
        {
            float x, y, z;
        };

        std::atomic<float> Speed{ 1.0f };
        SafetyHookMid CameraHook, MouseHook;
        SafetyHookInline TimerHook;
        float* TimeScale = nullptr;
        uint8_t* Hour = nullptr;
        uint8_t* Minute = nullptr;
        bool* ClockPaused = nullptr;
        int16_t* ForcedWeather = nullptr;
        int16_t* CurrentWeather = nullptr;
        uintptr_t* Player = nullptr;
        void(__cdecl* SetClock)(uint8_t, uint8_t) = nullptr;
        void(__cdecl* SetWeather)(int16_t, bool) = nullptr;
        int(__cdecl* ReleaseWeather)() = nullptr;
        void(__thiscall* SetPosition)(uintptr_t, float, float, float) = nullptr;
        void(__thiscall* UpdateBounds)(uintptr_t) = nullptr;
        void(__thiscall* UpdateFrame)(uintptr_t) = nullptr;
        std::atomic<float> PendingHours{ -1.0f };
        std::atomic<int> PendingWeather{ -1 };
        std::mutex TeleportMutex;
        std::optional<Vec3> PendingTeleport;

        // Which matrix column holds the right and up axes, and their signs, taken from the game's camera on entry
        int RightColumn = 0, UpColumn = 1;
        float RightSign = 1.0f, UpSign = 1.0f;

        void Camera(uintptr_t manager)
        {
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            const auto camera = *reinterpret_cast<uintptr_t*>(manager + 0x8C);
            if (!camera)
                return;
            const auto frame = *reinterpret_cast<uintptr_t*>(camera + 0x140);
            if (!frame)
                return;
            auto matrix = reinterpret_cast<float*>(frame + 20);
            auto column = [matrix](int index) { return asi_debug::Vector{ matrix[index], matrix[index + 3], matrix[index + 6] }; };

            const bool wasActive = asi_debug::FreeCamera::Active();
            asi_debug::Vector eye{ matrix[9], matrix[10], matrix[11] };
            asi_debug::Vector forward = column(2);
            asi_debug::Vector up{ 0.0f, 0.0f, 1.0f };
            if (!wasActive)
            {
                // Of the other two columns, the one closer to vertical is up
                const auto first = column(0), second = column(1);
                UpColumn = std::fabs(second.z) >= std::fabs(first.z) ? 1 : 0;
                RightColumn = 1 - UpColumn;
                const auto right = forward.Cross(up);
                UpSign = column(UpColumn).z >= 0.0f ? 1.0f : -1.0f;
                RightSign = column(RightColumn).Dot(right) >= 0.0f ? 1.0f : -1.0f;
            }
            if (!asi_debug::FreeCamera::Update(dt, eye, forward, up))
                return;
            const auto right = forward.Cross(up).Normalized();
            auto write = [matrix](int index, const asi_debug::Vector& value)
            {
                matrix[index] = value.x;
                matrix[index + 3] = value.y;
                matrix[index + 6] = value.z;
            };
            write(RightColumn, right * RightSign);
            write(UpColumn, up * UpSign);
            write(2, forward);
            matrix[9] = eye.x;
            matrix[10] = eye.y;
            matrix[11] = eye.z;
        }

        void __cdecl TimerUpdate(char paused)
        {
            const float scale = *TimeScale;
            *TimeScale = scale * Speed.load();
            TimerHook.ccall<void>(paused);
            *TimeScale = scale;
        }

        // The player, or its vehicle when it drives one
        uintptr_t Placeable()
        {
            const auto player = *Player;
            if (!player)
                return 0;
            const auto vehicle = *reinterpret_cast<uintptr_t*>(player + 5460);
            return vehicle ? vehicle : player;
        }

        // Runs once per game frame on the game's thread
        void Frame()
        {
            const float hours = PendingHours.exchange(-1.0f);
            if (hours >= 0.0f)
            {
                const int minutes = std::clamp(int(hours * 60.0f), 0, 24 * 60 - 1);
                SetClock(uint8_t(minutes / 60), uint8_t(minutes % 60));
            }
            const int weather = PendingWeather.exchange(-1);
            if (weather == 0)
                ReleaseWeather();
            else if (weather > 0)
                SetWeather(int16_t(weather - 1), false);
            std::optional<Vec3> target;
            {
                std::lock_guard lock(TeleportMutex);
                target = std::exchange(PendingTeleport, std::nullopt);
            }
            const auto player = *Player;
            if (target && player)
            {
                // As the script command that places the player: out of the world, move, back in
                auto table = *reinterpret_cast<void***>(player);
                reinterpret_cast<void(__thiscall*)(uintptr_t)>(table[3])(player);
                SetPosition(player, target->x, target->y, target->z);
                UpdateBounds(player);
                UpdateFrame(player);
                reinterpret_cast<void(__thiscall*)(uintptr_t)>(table[2])(player);
            }
        }

        // Mouse counts of the game's DirectInput mouse
        void Mouse(int32_t* axes)
        {
            if (!asi_debug::FreeCamera::Active() || Overlay.BlocksInput())
                return;
            asi_debug::FreeCamera::AddMouse(axes[0], axes[1]);
            if (asi_debug::FreeCamera::BlocksGameInput())
                axes[0] = axes[1] = 0;
        }
#endif

        // The game ignores its keyboard, mouse and pad while the free camera flies
        bool BlocksInput()
        {
#ifdef ASI_OVERLAY
            return asi_debug::FreeCamera::BlocksGameInput();
#else
            return false;
#endif
        }

        void Init()
        {
#ifdef ASI_OVERLAY
            // The camera manager's last step: update the main camera's frame
            auto pattern = hook::pattern("8B CD E8 ? ? ? ? 8B 15 ? ? ? ? 52 E8 ? ? ? ? 8B F0 56 E8 ? ? ? ? 56 E8");
            CameraHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs) { Camera(regs.ebp); });
            // The keyboard and mouse poll after reading the DirectInput mouse (and the raw mouse); esi points to its counts
            pattern = hook::pattern("D9 5C 24 18 D9 44 24 18 D9 EE D8 D1 DF E0 DD D9 F6 C4 41 75 02 89 1E DB 85 F8 01 00 00");
            MouseHook = safetyhook::create_mid(pattern.get_first(-4), [](SafetyHookContext& regs) { Mouse(reinterpret_cast<int32_t*>(regs.esi)); });
            // CTimer::Update and its time scale
            pattern = hook::pattern("83 EC 0C 53 33 DB 38 1D ? ? ? ? 74 24 39 1D");
            TimerHook = safetyhook::create_inline(pattern.get_first(), TimerUpdate);
            pattern = hook::pattern("DF 2D ? ? ? ? B8 D3 4D 62 10 F7 25 ? ? ? ? D9 05");
            TimeScale = *pattern.get_first<float*>(19);
            // ClockSet's setter and the clock's hour and minute
            pattern = hook::pattern("A1 ? ? ? ? 0F B6 15 ? ? ? ? A3 ? ? ? ? 0F B6 05 ? ? ? ? 8B C8 C1 E1 04");
            SetClock = reinterpret_cast<decltype(SetClock)>(pattern.get_first());
            Minute = *pattern.get_first<uint8_t*>(8);
            Hour = *pattern.get_first<uint8_t*>(20);
            // PauseGameClock and its flag
            pattern = hook::pattern("6A 01 E8 ? ? ? ? 83 C4 04 33 C0 C3 CC CC CC 6A 00 E8 ? ? ? ? 83 C4 04 33 C0 C3");
            ClockPaused = *reinterpret_cast<bool**>(injector::GetBranchDestination(pattern.get_first(2)).as_int() + 5);
            // WeatherSet's setter, WeatherRelease and WeatherGet's current weather
            pattern = hook::pattern("66 8B 44 24 04 66 3D 02 00 75 1D 8A 4C 24 08 88 0D");
            SetWeather = reinterpret_cast<decltype(SetWeather)>(pattern.get_first());
            pattern = hook::pattern("66 C7 05 ? ? ? ? FF FF C6 05 ? ? ? ? 00 33 C0 C3");
            ReleaseWeather = reinterpret_cast<decltype(ReleaseWeather)>(pattern.get_first());
            ForcedWeather = *pattern.get_first<int16_t*>(3);
            pattern = hook::pattern("0F BF 05 ? ? ? ? 8B 4C 24 04 50 51 E8");
            CurrentWeather = *pattern.get_first<int16_t*>(3);
            // PlayerSetPosSimple: the player and the calls that move it
            pattern = hook::pattern("8B 0D ? ? ? ? 8B 01 8B 50 0C 83 C4 18 FF D2 D9 44 24 0C 8B 0D");
            Player = *pattern.get_first<uintptr_t*>(2);
            SetPosition = reinterpret_cast<decltype(SetPosition)>(injector::GetBranchDestination(pattern.get_first(48)).as_int());
            UpdateBounds = reinterpret_cast<decltype(UpdateBounds)>(injector::GetBranchDestination(pattern.get_first(59)).as_int());
            UpdateFrame = reinterpret_cast<decltype(UpdateFrame)>(injector::GetBranchDestination(pattern.get_first(70)).as_int());
            WFP::onGameProcessEvent() += []() { Frame(); };

            asi_debug::FreeCamera::speed = 10.0f;
            asi_debug::FreeCamera::maxSpeed = 200.0f;
            asi_debug::FreeCamera::rightHanded = true;
            asi_debug::Menu::SetSpeed({
                []() { return Speed.load(); },
                [](float speed) { Speed = std::clamp(speed, 0.05f, 4.0f); } });
            asi_debug::Menu::SetTime({
                []()
                {
                    const float pending = PendingHours.load();
                    return pending >= 0.0f ? pending : float(*Hour % 24) + float(*Minute) / 60.0f;
                },
                [](float hours) { PendingHours = std::clamp(hours, 0.0f, 23.99f); },
                []() { return *ClockPaused; },
                [](bool frozen) { *ClockPaused = frozen; } });
            asi_debug::Menu::SetWeather({
                { "Natural", "Sunny", "Cloudy", "Rainy", "Foggy", "Extra sunny", "Hurricane" },
                []()
                {
                    const int pending = PendingWeather.load();
                    if (pending >= 0)
                        return pending;
                    return *ForcedWeather < 0 ? 0 : *ForcedWeather + 1;
                },
                [](int index) { PendingWeather = std::clamp(index, 0, 6); } });
            asi_debug::Menu::SetTeleport({
                [](asi_debug::Vector& position)
                {
                    const auto entity = Placeable();
                    if (!entity)
                        return false;
                    const auto matrix = *reinterpret_cast<uintptr_t*>(entity + 20);
                    auto value = reinterpret_cast<const float*>(matrix ? matrix + 48 : entity + 4);
                    position = { value[0], value[1], value[2] };
                    return true;
                },
                [](const asi_debug::Vector& position)
                {
                    std::lock_guard lock(TeleportMutex);
                    PendingTeleport = Vec3{ position.x, position.y, position.z };
                } });
            asi_debug::AddMenuPage();
#endif
        }
    }

    // Overlay or free camera: the game ignores its keyboard, mouse and pad
    bool BlocksGameInput()
    {
        return BlocksInput() || Debug::BlocksInput();
    }

    void Draw(IDirect3DDevice9* device)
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
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }

    HRESULT WINAPI Present(IDirect3DDevice9* device, const RECT* source, const RECT* destination, HWND window, const RGNDATA* dirty)
    {
        if (device == CurrentDevice)
            Draw(device);
        const bool previous = std::exchange(Presenting, true);
        const auto result = PresentHook.unsafe_stdcall<HRESULT>(device, source, destination, window, dirty);
        Presenting = previous;
        return result;
    }

    HRESULT WINAPI SwapChainPresent(IDirect3DSwapChain9* chain, const RECT* source, const RECT* destination,
        HWND window, const RGNDATA* dirty, DWORD flags)
    {
        IDirect3DDevice9* device = nullptr;
        if (!Presenting && SUCCEEDED(chain->GetDevice(&device)))
        {
            if (device == CurrentDevice)
                Draw(device);
            device->Release();
        }
        return SwapChainHook.unsafe_stdcall<HRESULT>(chain, source, destination, window, dirty, flags);
    }

    void Attach(IDirect3DDevice9* device)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!device)
            return;
        if (PresentHook)
        {
            CurrentDevice = device;
            return;
        }
        auto table = *reinterpret_cast<void***>(device);
        IDirect3DSwapChain9* chain = nullptr;
        if (FAILED(device->GetSwapChain(0, &chain)))
            return;
        auto chainTable = *reinterpret_cast<void***>(chain);
        ResetHook = safetyhook::create_inline(table[16], Reset);
        PresentHook = safetyhook::create_inline(table[17], Present);
        SwapChainHook = safetyhook::create_inline(chainTable[3], SwapChainPresent);
        chain->Release();
        CurrentDevice = device;
    }

}
