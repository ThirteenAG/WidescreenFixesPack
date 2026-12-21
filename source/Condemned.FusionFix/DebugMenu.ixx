module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import WindowMode;
import DeveloperOverlay;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: CPlayerCamera::Update (game client) ends with the engine camera object's transform set for the frame; the
// free camera replaces that transform afterwards (ILTClient GetObjectTransform/SetObjectTransform), before the frame
// renders, and gets the game's view back once the frame is drawn. Lithtech is left-handed with Y up; a transform is a
// position and a quaternion (x, y, z, w).
// Input: the engine reads keyboard, mouse and pads (Xidi) through DirectInput; the devices the game creates read
// nothing while the camera flies or the overlay has the input, and their mouse movement turns the camera.
// Menu items run on the game's thread, from the camera update: the game's own cheat messages (god mode, health, ammo,
// weapons, exit level). The server owns the player's position, so there is no teleport.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    // ILTClient: virtual GetObjectTransform +0x50 (position, rotation, scale), SetObjectTransform +0x5C
    struct Transform
    {
        Vector position;
        float rotation[4];      // x, y, z, w
        float scale = 1.0f;
    };

    void* Api()
    {
        auto api = CondemnedWindow::GameClient.api;
        return api ? *api : nullptr;
    }

    template<size_t Offset, class Function>
    Function Virtual(void* api)
    {
        return reinterpret_cast<Function>((*reinterpret_cast<void***>(api))[Offset / sizeof(void*)]);
    }

    bool GetTransform(uint32_t object, Transform& transform)
    {
        auto api = Api();
        return api && object && Virtual<0x50, int(__thiscall*)(void*, uint32_t, Transform*)>(api)(api, object, &transform) == 0;
    }

    void SetTransform(uint32_t object, const Transform& transform)
    {
        auto api = Api();
        Virtual<0x5C, int(__thiscall*)(void*, uint32_t, const Transform*)>(api)(api, object, &transform);
    }

    Vector Rotate(const float* q, const Vector& v)
    {
        // v + 2w(q x v) + 2 q x (q x v)
        Vector axis{ q[0], q[1], q[2] };
        auto t = axis.Cross(v) * 2.0f;
        return v + t * q[3] + axis.Cross(t);
    }

    void FromBasis(const Vector& right, const Vector& up, const Vector& forward, float* q)
    {
        // Columns of the rotation matrix: right, up, forward
        const float m00 = right.x, m10 = right.y, m20 = right.z;
        const float m01 = up.x, m11 = up.y, m21 = up.z;
        const float m02 = forward.x, m12 = forward.y, m22 = forward.z;
        const float trace = m00 + m11 + m22;
        if (trace > 0.0f)
        {
            float s = std::sqrt(trace + 1.0f) * 2.0f;
            q[3] = 0.25f * s;
            q[0] = (m21 - m12) / s;
            q[1] = (m02 - m20) / s;
            q[2] = (m10 - m01) / s;
        }
        else if (m00 > m11 && m00 > m22)
        {
            float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
            q[3] = (m21 - m12) / s;
            q[0] = 0.25f * s;
            q[1] = (m01 + m10) / s;
            q[2] = (m02 + m20) / s;
        }
        else if (m11 > m22)
        {
            float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
            q[3] = (m02 - m20) / s;
            q[0] = (m01 + m10) / s;
            q[1] = 0.25f * s;
            q[2] = (m12 + m21) / s;
        }
        else
        {
            float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
            q[3] = (m10 - m01) / s;
            q[0] = (m02 + m20) / s;
            q[1] = (m12 + m21) / s;
            q[2] = 0.25f * s;
        }
    }

    // Work for the game's thread
    std::mutex QueueMutex;
    std::vector<std::function<void()>> Queue;

    void Post(std::function<void()> work)
    {
        std::lock_guard lock(QueueMutex);
        Queue.push_back(std::move(work));
    }

    void RunQueue()
    {
        std::vector<std::function<void()>> work;
        {
            std::lock_guard lock(QueueMutex);
            work.swap(Queue);
        }
        for (auto& item : work)
            item();
    }

    // The game's cheats: SendCheatMessage(code, data) to the server; God(on) also keeps the client's flag
    void(__stdcall* SendCheat)(uint8_t, uint32_t) = nullptr;
    void(__stdcall* God)(bool) = nullptr;
    bool* GodOn = nullptr;
    enum Cheat : uint8_t { CheatAmmo = 1, CheatHealth = 3, CheatWeapons = 7, CheatExitLevel = 11 };

    // While flying, the game's own view of the frame: the camera object gets it back once the frame is drawn
    Transform GameView{};
    uint32_t GameViewObject = 0;

    SafetyHookInline CameraUpdateHook;
    char __fastcall CameraUpdate(uint8_t* camera, void*)
    {
        RunQueue();
        auto result = CameraUpdateHook.thiscall<char>(camera);

        auto players = CondemnedWindow::GameClient.playerManager;
        auto manager = players ? static_cast<uint8_t*>(*players) : nullptr;
        if (!manager || *reinterpret_cast<uint8_t**>(manager + 0x28) != camera)
            return result;
        const auto object = *reinterpret_cast<uint32_t*>(camera + 0x0C);
        // A new camera object comes with a new level: the free camera stops there
        static uint32_t lastObject = 0;
        if (object != lastObject)
        {
            lastObject = object;
            asi_debug::FreeCamera::Set(false);
        }
        Transform transform{};
        if (!GetTransform(object, transform))
            return result;
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        auto position = transform.position;
        auto forward = Rotate(transform.rotation, { 0.0f, 0.0f, 1.0f });
        Vector up{ 0.0f, 1.0f, 0.0f };
        if (asi_debug::FreeCamera::Update(dt, position, forward, up))
        {
            forward = forward.Normalized();
            auto right = up.Cross(forward).Normalized();
            up = forward.Cross(right);
            GameView = transform;
            GameViewObject = object;
            transform.position = position;
            FromBasis(right, up, forward, transform.rotation);
            SetTransform(object, transform);
        }
        return result;
    }

    SafetyHookInline RenderHook;
    char __fastcall Render(void* shell, void*, bool draw)
    {
        auto result = RenderHook.thiscall<char>(shell, draw);
        if (GameViewObject)
        {
            SetTransform(GameViewObject, GameView);
            GameViewObject = 0;
        }
        return result;
    }

    // DirectInput: the devices the game made, and which kind each is
    std::mutex DeviceMutex;
    std::vector<void*> GameDevices;
    std::vector<void*> MouseDevices;
    std::vector<void*> PadDevices;

    bool Blocked()
    {
        return CondemnedOverlay::BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    bool IsPad(void* device)
    {
        std::lock_guard lock(DeviceMutex);
        return std::find(PadDevices.begin(), PadDevices.end(), device) != PadDevices.end();
    }

    bool IsGameDevice(void* device, bool& mouse)
    {
        std::lock_guard lock(DeviceMutex);
        mouse = std::find(MouseDevices.begin(), MouseDevices.end(), device) != MouseDevices.end();
        return std::find(GameDevices.begin(), GameDevices.end(), device) != GameDevices.end();
    }

    // One hook per distinct implementation; devices of another kind call the previous code through it
    struct DeviceFunctions
    {
        void* state;
        void* data;
        SafetyHookInline stateHook;
        SafetyHookInline dataHook;
    };
    std::vector<std::unique_ptr<DeviceFunctions>> Functions;

    DeviceFunctions* FindFunctions(void* device, size_t slot)
    {
        auto function = (*reinterpret_cast<void***>(device))[slot];
        std::lock_guard lock(DeviceMutex);
        for (auto& entry : Functions)
        {
            if ((slot == 9 ? entry->state : entry->data) == function)
                return entry.get();
        }
        return nullptr;
    }

    // Nothing pressed: zero for keys, buttons and the mouse; the game's pad format (Xidi) gets its axes in the middle
    // of their range and its hats centred
    void Neutral(IDirectInputDevice8A* device, void* data, DWORD size)
    {
        memset(data, 0, size);
        if (!IsPad(device))
            return;
        for (DWORD offset = 0; offset + sizeof(LONG) <= size; offset += sizeof(LONG))
        {
            DIDEVICEOBJECTINSTANCEA object{};
            object.dwSize = sizeof(object);
            if (FAILED(device->GetObjectInfo(&object, offset, DIPH_BYOFFSET)))
                continue;
            auto& value = *reinterpret_cast<LONG*>(static_cast<uint8_t*>(data) + offset);
            if (object.dwType & DIDFT_POV)
                value = -1;
            else if (object.dwType & DIDFT_AXIS)
            {
                DIPROPRANGE range{};
                range.diph.dwSize = sizeof(range);
                range.diph.dwHeaderSize = sizeof(range.diph);
                range.diph.dwObj = offset;
                range.diph.dwHow = DIPH_BYOFFSET;
                if (SUCCEEDED(device->GetProperty(DIPROP_RANGE, &range.diph)))
                    value = range.lMin + (range.lMax - range.lMin) / 2;
            }
        }
    }

    HRESULT __stdcall GetDeviceState(IDirectInputDevice8A* device, DWORD size, void* data)
    {
        auto functions = FindFunctions(device, 9);
        auto result = functions->stateHook.stdcall<HRESULT>(device, size, data);
        bool mouse = false;
        if (SUCCEEDED(result) && data && IsGameDevice(device, mouse) && Blocked())
        {
            if (mouse && asi_debug::FreeCamera::Active() && size >= sizeof(DIMOUSESTATE))
            {
                auto state = static_cast<DIMOUSESTATE*>(data);
                asi_debug::FreeCamera::AddMouse(state->lX, state->lY);
            }
            Neutral(device, data, size);
        }
        return result;
    }

    HRESULT __stdcall GetDeviceData(IDirectInputDevice8A* device, DWORD objectSize, DIDEVICEOBJECTDATA* events, DWORD* count, DWORD flags)
    {
        auto functions = FindFunctions(device, 10);
        auto result = functions->dataHook.stdcall<HRESULT>(device, objectSize, events, count, flags);
        bool mouse = false;
        if (SUCCEEDED(result) && events && count && IsGameDevice(device, mouse) && Blocked())
        {
            if (mouse && asi_debug::FreeCamera::Active())
            {
                int dx = 0, dy = 0;
                for (DWORD i = 0; i < *count; ++i)
                {
                    auto event = reinterpret_cast<const DIDEVICEOBJECTDATA*>(reinterpret_cast<const uint8_t*>(events) + i * objectSize);
                    if (event->dwOfs == DIMOFS_X)
                        dx += int(event->dwData);
                    else if (event->dwOfs == DIMOFS_Y)
                        dy += int(event->dwData);
                }
                // Also with no movement: the camera then never moves the cursor itself
                asi_debug::FreeCamera::AddMouse(dx, dy);
            }
            *count = 0;
        }
        return result;
    }

    enum class Kind { Keyboard, Mouse, Pad };
    void WatchDevice(void* device, Kind kind)
    {
        auto table = *reinterpret_cast<void***>(device);
        {
            std::lock_guard lock(DeviceMutex);
            GameDevices.push_back(device);
            if (kind == Kind::Mouse)
                MouseDevices.push_back(device);
            else if (kind == Kind::Pad)
                PadDevices.push_back(device);
            for (auto& entry : Functions)
            {
                if (entry->state == table[9] || entry->data == table[10])
                    return;
            }
        }
        auto entry = std::make_unique<DeviceFunctions>();
        entry->state = table[9];
        entry->data = table[10];
        entry->stateHook = safetyhook::create_inline(table[9], GetDeviceState);
        entry->dataHook = safetyhook::create_inline(table[10], GetDeviceData);
        std::lock_guard lock(DeviceMutex);
        Functions.push_back(std::move(entry));
    }

    // GUID_SysKeyboard (6F1D2B61), GUID_SysMouse, GUID_SysMouseEm and GUID_SysMouseEm2 (6F1D2B60, 6F1D2B80, 6F1D2B81),
    // all -D5A0-11CF-BFC7-444553540000; anything else is a pad
    Kind DeviceKind(REFGUID guid)
    {
        constexpr uint8_t tail[8]{ 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 };
        if (guid.Data2 != 0xD5A0 || guid.Data3 != 0x11CF || memcmp(guid.Data4, tail, sizeof(tail)) != 0)
            return Kind::Pad;
        if (guid.Data1 == 0x6F1D2B60 || guid.Data1 == 0x6F1D2B80 || guid.Data1 == 0x6F1D2B81)
            return Kind::Mouse;
        if (guid.Data1 == 0x6F1D2B61 || guid.Data1 == 0x6F1D2B82 || guid.Data1 == 0x6F1D2B83)
            return Kind::Keyboard;
        return Kind::Pad;
    }

    SafetyHookInline CreateDeviceHook;
    HRESULT __stdcall CreateDevice(IDirectInput8A* input, REFGUID guid, IDirectInputDevice8A** device, IUnknown* outer)
    {
        auto result = CreateDeviceHook.stdcall<HRESULT>(input, &guid, device, outer);
        if (SUCCEEDED(result) && device && *device)
            WatchDevice(*device, DeviceKind(guid));
        return result;
    }

    HRESULT(WINAPI* DirectInput8CreateNext)(HINSTANCE, DWORD, REFIID, void**, IUnknown*) = nullptr;
    HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version, REFIID iid, void** out, IUnknown* outer)
    {
        auto result = DirectInput8CreateNext(instance, version, iid, out, outer);
        if (SUCCEEDED(result) && out && *out && !CreateDeviceHook)
            CreateDeviceHook = safetyhook::create_inline((*reinterpret_cast<void***>(*out))[3], CreateDevice);
        return result;
    }

    void DrawGame(asi_overlay::OverlayUI& ui)
    {
        if (ui.Section("Player"))
        {
            bool god = GodOn && *GodOn;
            if (ui.Toggle("God mode", god, "The game's own god mode cheat."))
                Post([god]() { God(god); });
            if (ui.Button("Full health", nullptr, "Heal"))
                Post([]() { SendCheat(CheatHealth, 1); });
            if (ui.Button("Full ammo", nullptr, "Give"))
                Post([]() { SendCheat(CheatAmmo, 1); });
            if (ui.Button("All weapons", nullptr, "Give"))
                Post([]() { SendCheat(CheatWeapons, 1); });
        }
        if (ui.Section("Level"))
        {
            if (ui.Button("Finish the level", "Ends the level as when its exit is reached.", "Finish"))
                Post([]() { SendCheat(CheatExitLevel, 0); });
        }
    }

    void InstallInit()
    {
        auto input = IATHook::Replace(GetModuleHandleW(nullptr), "DINPUT8.dll", std::forward_as_tuple("DirectInput8Create", DirectInput8Create));
        DirectInput8CreateNext = reinterpret_cast<decltype(DirectInput8CreateNext)>(input.at("DirectInput8Create").get());
    }

    void InstallGameClient()
    {
        auto gameClient = GetModuleHandleW(L"GameClient");
        auto update = hook::pattern(gameClient, "56 8B F1 8B 86 ? ? 00 00 85 C0 0F 84 ? ? ? ? E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 86 ? ? 00 00 83 F8 06 0F 87");
        CameraUpdateHook = safetyhook::create_inline(update.get_first(), CameraUpdate);
        auto render = hook::pattern(gameClient, "83 EC 54 56 8B F1 8B 06 FF 50 7C 8B C8 E8 ? ? ? ? 84 C0 0F 84");
        RenderHook = safetyhook::create_inline(render.get_first(), Render);

        auto god = hook::pattern(gameClient, "53 8A 5C 24 08 0F B6 C3 50 6A 00 88 1D ? ? ? ? E8");
        God = god.get_first<void __stdcall(bool)>();
        GodOn = *god.get_first<bool*>(13);
        SendCheat = reinterpret_cast<decltype(SendCheat)>(injector::GetBranchDestination(god.get_first(17)).as_int());

        asi_debug::FreeCamera::rightHanded = false;
        asi_debug::FreeCamera::speed = 300.0f;
        asi_debug::FreeCamera::maxSpeed = 3000.0f;
        asi_debug::AddMenuPage();
        asi_overlay::Overlay::AddPage("Debug", "Condemned", DrawGame, -90);
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []() { InstallInit(); };
        WFP::onGameInitEvent() += []() { InstallGameClient(); };
    }
} DebugMenu;
#endif
