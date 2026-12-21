module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")


export module DeveloperOverlay;

// Debug tools: the free camera and the debug menu. The camera update ends by building the view, the projection and the
// visibility planes from the camera's position, forward and up vectors (y up). While the camera flies, the flown camera
// is put into the camera when the world is drawn and the view rebuilt the same way; after the frame was presented the
// game's values go back, so the game's logic never sees the flown camera.
namespace SecondSightDebug
{
    using asi_debug::Vector;

    struct Camera
    {
        uint8_t* object = nullptr;
        float position[3]{}, target[3]{}, forward[3]{}, aim[3]{}, up[3]{}, right[3]{};
        int32_t room = 0;
    };

    // What the camera update built from the camera: the view, view-projection and inverse view matrices, the
    // visibility planes and the position of the object that follows the camera
    struct Built
    {
        float* matrices[3]{};
        float values[3][16]{};
        float planes[24]{};
        uint8_t* follower = nullptr;
        float followerPosition[3]{};
    };

    SafetyHookMid RestoreHook, ViewHook, DrawHook, InputHook, SpeedHook;
    uint8_t** CameraObject = nullptr;
    uint8_t** PlayerObject = nullptr;
    uint8_t* Keyboard = nullptr;        // the DirectInput keyboard state (256 bytes)
    LONG* Mouse = nullptr;              // the DirectInput mouse state (16 bytes)
    int32_t* Ticks = nullptr;           // the frame's game ticks (60 per second) and the same as a float
    float* TicksFloat = nullptr;
    std::atomic<float> Speed{ 1.0f };
    Camera Game{}, Flown{};             // the game's values the flown camera replaced, and the flown ones written
    Built GameBuilt{};
    bool Ready = false;                 // a flown camera for this frame's drawing
    bool Replaced = false;              // the flown camera is in the game's camera now
    int32_t FlownRoom = 0;

    int(__cdecl* LookAt)(void* matrix, float x, float y, float z, float fx, float fy, float fz, float ux, float uy, float uz) = nullptr;
    int(__cdecl* Multiply)(void* out, void* a, void* b) = nullptr;
    double(__cdecl* Invert)(void* out, void* matrix) = nullptr;
    int(__cdecl* Attached)(uint8_t* camera) = nullptr;
    int(__cdecl* Planes)(uint8_t* camera, void* out) = nullptr;
    int32_t(__cdecl* FindRoom)(const float* position, float above, float around) = nullptr;
    int(__cdecl* SetPlayerPosition)(uint8_t* player, const float* position, int32_t findRoom) = nullptr;

    template<typename T>
    T& At(uint8_t* object, size_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    void Read(uint8_t* camera, Camera& out)
    {
        out.object = camera;
        std::memcpy(out.position, camera + 652, 12);
        std::memcpy(out.target, camera + 792, 12);
        std::memcpy(out.forward, camera + 804, 12);
        std::memcpy(out.aim, camera + 840, 12);
        std::memcpy(out.up, camera + 852, 12);
        std::memcpy(out.right, camera + 864, 12);
        out.room = At<int32_t>(camera, 688);
    }

    void Save(uint8_t* camera, Built& out)
    {
        for (int i = 0; i < 3; ++i)
        {
            out.matrices[i] = At<float*>(camera, 520 + 4 * i);
            std::memcpy(out.values[i], out.matrices[i], sizeof(out.values[i]));
        }
        std::memcpy(out.planes, camera + 4848, sizeof(out.planes));
        out.follower = At<uint8_t*>(camera, 4236);
        if (out.follower)
            std::memcpy(out.followerPosition, out.follower + 160, 12);
    }

    void Load(uint8_t* camera, const Built& in)
    {
        for (int i = 0; i < 3; ++i)
            std::memcpy(in.matrices[i], in.values[i], sizeof(in.values[i]));
        std::memcpy(camera + 4848, in.planes, sizeof(in.planes));
        if (in.follower && in.follower == At<uint8_t*>(camera, 4236))
            std::memcpy(in.follower + 160, in.followerPosition, 12);
    }

    void Write(uint8_t* camera, const Camera& in)
    {
        std::memcpy(camera + 652, in.position, 12);
        std::memcpy(camera + 792, in.target, 12);
        std::memcpy(camera + 804, in.forward, 12);
        std::memcpy(camera + 840, in.aim, 12);
        std::memcpy(camera + 852, in.up, 12);
        std::memcpy(camera + 864, in.right, 12);
        At<int32_t>(camera, 688) = in.room;
    }

    // After the frame was presented (and at the start of the next camera update): the game's values back where the
    // flown ones are still in place, so the game's logic never sees the flown camera
    void Restore()
    {
        if (!Replaced)
            return;
        Replaced = false;
        const auto camera = *CameraObject;
        if (camera != Game.object)
            return;
        Camera now{};
        Read(camera, now);
        Camera restored = Game;
        auto keep = [](float* game, const float* now, const float* flown)
        {
            if (std::memcmp(now, flown, 12) != 0)
                std::memcpy(game, now, 12);
        };
        keep(restored.position, now.position, Flown.position);
        keep(restored.target, now.target, Flown.target);
        keep(restored.forward, now.forward, Flown.forward);
        keep(restored.aim, now.aim, Flown.aim);
        keep(restored.up, now.up, Flown.up);
        keep(restored.right, now.right, Flown.right);
        if (now.room != Flown.room)
            restored.room = now.room;
        Write(camera, restored);
        // The next update may start from what the last one built (the camera's last view)
        Load(camera, GameBuilt);
    }

    // End of the camera update, after the view and the visibility planes were built: the flown camera for the drawing
    void View(SafetyHookContext&)
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        const auto camera = *CameraObject;
        if (!camera)
            return;
        Camera game{};
        Read(camera, game);
        Vector eye{ game.position[0], game.position[1], game.position[2] };
        Vector forward{ game.forward[0], game.forward[1], game.forward[2] };
        Vector up{ 0, 1, 0 };
        const bool wasFlying = asi_debug::FreeCamera::Active();
        Ready = false;
        if (!asi_debug::FreeCamera::Update(dt, eye, forward, up))
            return;

        // The room the camera is in, found as the game finds a camera's room; outside the rooms the last one stays
        if (!wasFlying)
            FlownRoom = game.room;
        const float at[3]{ eye.x, eye.y, eye.z };
        if (const auto room = FindRoom(at, 0.1f, 0.1f))
            FlownRoom = room;

        const auto f = forward.Normalized();
        const auto right = Vector{ 0, 1, 0 }.Cross(f).Normalized();
        const auto u = f.Cross(right);
        Camera flown = game;
        auto set = [](float* out, const Vector& v) { out[0] = v.x; out[1] = v.y; out[2] = v.z; };
        set(flown.position, eye);
        set(flown.target, eye + f);
        set(flown.forward, f);
        set(flown.aim, f);
        set(flown.up, u);
        set(flown.right, right);
        flown.room = FlownRoom ? FlownRoom : game.room;

        Flown = flown;
        Flown.object = camera;
        Ready = true;
    }

    // Start of the world's drawing: the flown camera and the view built from it go in, the game's values come back
    // when the frame was presented
    void Draw()
    {
        const auto camera = *CameraObject;
        if (!Ready || Replaced || camera != Flown.object)
            return;
        Read(camera, Game);
        Save(camera, GameBuilt);
        Write(camera, Flown);
        Replaced = true;

        const auto& p = Flown.position;
        const auto& f = Flown.aim;
        const auto& u = Flown.up;
        LookAt(At<void*>(camera, 520), p[0], p[1], p[2], f[0], f[1], f[2], u[0], u[1], u[2]);
        Multiply(At<void*>(camera, 524), At<void*>(camera, 520), At<void*>(camera, 516));
        Invert(At<void*>(camera, 528), At<void*>(camera, 520));
        Attached(camera);
        Planes(camera, camera + 4848);
    }

    void Install(std::function<bool()> blocksInput)
    {
        RestoreHook = safetyhook::create_mid(hook::pattern("81 EC 64 01 00 00 A1 ? ? ? ? 33 84 24 64 01 00 00 53 89 84 24 64 01 00 00 A1 ? ? ? ? 33 DB 3B C3 57 8B 3D").get_first(), [](SafetyHookContext&) { Restore(); });
        auto view = hook::pattern("52 50 51 E8 ? ? ? ? A1 ? ? ? ? 8B 90 04 02 00 00 8B 88 08 02 00 00 52 8B 90 0C 02 00 00 51 52 E8 ? ? ? ? A1 ? ? ? ? 8B 88 08 02 00 00 8B 90 10 02 00 00 51 52 E8");
        LookAt = reinterpret_cast<decltype(LookAt)>(injector::GetBranchDestination(view.get_first(3)).as_int());
        Multiply = reinterpret_cast<decltype(Multiply)>(injector::GetBranchDestination(view.get_first(34)).as_int());
        Invert = reinterpret_cast<decltype(Invert)>(injector::GetBranchDestination(view.get_first(58)).as_int());
        CameraObject = *view.get_first<uint8_t**>(9);
        auto planes = hook::pattern("56 E8 ? ? ? ? A1 ? ? ? ? 8D 88 F0 12 00 00 51 50 E8 ? ? ? ? A1");
        Attached = reinterpret_cast<decltype(Attached)>(injector::GetBranchDestination(planes.get_first(1)).as_int());
        Planes = reinterpret_cast<decltype(Planes)>(injector::GetBranchDestination(planes.get_first(19)).as_int());
        ViewHook = safetyhook::create_mid(planes.get_first(24), View);
        DrawHook = safetyhook::create_mid(hook::pattern("51 8B 0D ? ? ? ? 85 C9 0F 84 ? ? ? ? 8B 81 1C 02 00 00 A8 01 0F 84").get_first(), [](SafetyHookContext&) { Draw(); });
        FindRoom = reinterpret_cast<decltype(FindRoom)>(hook::get_pattern("81 EC BC 00 00 00 D9 84 24 C4 00 00 00 53 55 56 8B B4 24 CC 00 00 00 D8 46 04"));

        // The keyboard and mouse states right after the game read them from DirectInput (a pad reaches the game as keys
        // and mouse through Xidi): cleared while the free camera flies, the mouse movement turns the camera
        static auto blocks = std::move(blocksInput);
        auto input = hook::pattern("56 57 E8 ? ? ? ? A1 ? ? ? ? 85 C0 74 ? 33 F6 E8");
        InputHook = safetyhook::create_mid(input.get_first(7), [](SafetyHookContext&)
        {
            if (!asi_debug::FreeCamera::Active() && !blocks())
                return;
            if (asi_debug::FreeCamera::Active() && !blocks())
                asi_debug::FreeCamera::AddMouse(Mouse[0], Mouse[1]);
            if (!asi_debug::FreeCamera::BlocksGameInput() && !blocks())
                return;
            std::memset(Keyboard, 0, 256);
            std::memset(Mouse, 0, 16);
        });
        Keyboard = *hook::get_pattern<uint8_t*>("56 57 B9 40 00 00 00 BE ? ? ? ? BF ? ? ? ? F3 A5", 8);
        Mouse = *hook::get_pattern<LONG*>("68 ? ? ? ? 6A 10 50 FF 51 24", 1);

        // The frame's game ticks after the frame timer set them: scaled by the menu's game speed, the part of a tick
        // left over carried to the next frame
        auto timer = hook::pattern("8B 0D ? ? ? ? A1 ? ? ? ? 03 C8 89 0D ? ? ? ? 83 C4 04 E9");
        auto ticks = hook::pattern("C7 05 ? ? ? ? 01 00 00 00 C7 05 ? ? ? ? 01 00 00 00 C7 05 ? ? ? ? 00 00 80 3F C7 05 ? ? ? ? 00 00 80 3F A3");
        Ticks = *ticks.get_first<int32_t*>(12);
        TicksFloat = *ticks.get_first<float*>(32);
        SpeedHook = safetyhook::create_mid(timer.get_first(), [](SafetyHookContext&)
        {
            static float carry = 0.0f;
            const float speed = Speed.load();
            if (speed == 1.0f)
            {
                carry = 0.0f;
                return;
            }
            const float ticks = float(*Ticks) * speed + carry;
            const auto whole = int32_t(ticks);
            carry = ticks - float(whole);
            *Ticks = whole;
            *TicksFloat *= speed;
        });

        // The player is placed as the game puts the player back after a projection: position, room and floor
        auto player = hook::pattern("A1 ? ? ? ? 6A 01 8D 90 08 11 00 00 52 50 E8");
        PlayerObject = *player.get_first<uint8_t**>(1);
        SetPlayerPosition = reinterpret_cast<decltype(SetPlayerPosition)>(injector::GetBranchDestination(player.get_first(15)).as_int());
        asi_debug::Menu::SetTeleport({ [](Vector& position)
        {
            const auto player = *PlayerObject;
            if (!player || !At<uint8_t*>(player, 32))
                return false;
            position = { At<float>(player, 324), At<float>(player, 328), At<float>(player, 332) };
            return true;
        }, [](const Vector& position)
        {
            const auto player = *PlayerObject;
            if (!player || !At<uint8_t*>(player, 32))
                return;
            const float at[3]{ position.x, position.y, position.z };
            SetPlayerPosition(player, at, 1);
            At<float>(player, 336) = At<float>(player, 324);
            At<float>(player, 340) = At<float>(player, 328) + At<float>(player, 308) + At<float>(player, 300);
            At<float>(player, 344) = At<float>(player, 332);
        } });
        asi_debug::Menu::SetSpeed({ []() { return Speed.load(); }, [](float speed) { Speed = std::clamp(speed, 0.1f, 4.0f); } });

        asi_debug::FreeCamera::speed = 3.0f;
        asi_debug::FreeCamera::maxSpeed = 50.0f;
        asi_debug::AddMenuPage();
    }
}

export namespace SecondSightOverlay
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline bool HotkeyDown = false;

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

    inline bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        // The hotkey itself is read at the frame boundary: the game's DirectInput keyboard can take the key messages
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

    inline bool BlocksInput()
    {
        return Overlay.BlocksInput();
    }

    inline void Keyboard(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !HotkeyDown)
            Overlay.SetOpen(!Overlay.IsOpen());
        HotkeyDown = down;
    }

    // Debug builds: the free camera and the debug menu
    inline void InitDebug()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        SecondSightDebug::Install([]() { return BlocksInput(); });
    }

    inline void BeforeReset(IDirect3DDevice9* device)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
    }

    inline void Present(IDirect3DDevice9* device, HWND window)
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
        Keyboard(window);
        if constexpr (WFP::DeveloperOverlay)
            SecondSightDebug::Restore();
        CurrentDevice = device;
        asi_debug::FreeCamera::window = window;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }
}
