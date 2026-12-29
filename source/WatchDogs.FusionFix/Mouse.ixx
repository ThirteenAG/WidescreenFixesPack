module;

#include "stdafx.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#pragma comment(lib, "dxguid.lib")

export module Mouse;

import Engine;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif

// The game turns the mouse into a stick: each frame the movement becomes a speed (counts per second), that speed is
// squared and then drives the camera as a stick would, at the stick's turn speed. Fast moves turn much further than slow
// ones over the same distance, a frame that takes longer than the last one turns further, and aim assistance pulls
// and slows the camera. The camera turns by the mouse movement itself instead: every count read from the mouse adds the
// same angle, in the game's own channel for rotation added to the camera. The stick path only learns that the mouse
// moves, so the camera waits as it does for a stick before it turns back behind the player or the car.

namespace DirectInputMouse
{
    // Movement of the mouse read by the game since the camera last took it
    std::atomic<int32_t> nCountsX = 0;
    std::atomic<int32_t> nCountsY = 0;

    // When the movement not taken yet was first read. Movement the camera doesn't take for a quarter of a second, read
    // while the cameras stand still (menus, loading), is dropped, so it doesn't turn the camera once it runs again.
    std::atomic<uint64_t> nFirstReadAt = 0;
    constexpr uint64_t StaleAfter = 250;

    using GetDeviceDataFn = HRESULT(__stdcall*)(void* device, DWORD objectDataSize, DIDEVICEOBJECTDATA* data, DWORD* inOut, DWORD flags);
    using GetCapabilitiesFn = HRESULT(__stdcall*)(void* device, DIDEVCAPS* caps);

    GetDeviceDataFn GetDeviceDataW = nullptr;
    GetDeviceDataFn GetDeviceDataA = nullptr;

#ifdef ASI_OVERLAY
    using StateFn = HRESULT(__stdcall*)(void*, DWORD, void*);
    StateFn state[2]{};

    template<int Index>
    HRESULT __stdcall ReadState(void* device, DWORD size, void* data)
    {
        auto result = state[Index](device, size, data);
        if (SUCCEEDED(result) && data && DeveloperOverlay::BlockInput())
            std::memset(data, 0, size);
        return result;
    }
#endif

    bool IsMouse(void* device)
    {
        DIDEVCAPS caps{ sizeof(DIDEVCAPS) };
        auto GetCapabilities = reinterpret_cast<GetCapabilitiesFn>((*reinterpret_cast<void***>(device))[3]);
        return SUCCEEDED(GetCapabilities(device, &caps)) && GET_DIDEVICE_TYPE(caps.dwDevType) == DI8DEVTYPE_MOUSE;
    }

    void Count(void* device, HRESULT result, DWORD objectDataSize, const DIDEVICEOBJECTDATA* data, const DWORD* inOut, DWORD flags)
    {
        if (FAILED(result) || !data || !inOut || (flags & DIGDD_PEEK) || objectDataSize != sizeof(DIDEVICEOBJECTDATA) || !IsMouse(device))
            return;

        int32_t x = 0;
        int32_t y = 0;
        for (DWORD i = 0; i < *inOut; i++)
        {
            if (data[i].dwOfs == DIMOFS_X)
                x += int32_t(data[i].dwData);
            else if (data[i].dwOfs == DIMOFS_Y)
                y += int32_t(data[i].dwData);
        }
#ifdef ASI_OVERLAY
        DeveloperOverlay::Mouse(x, y);
        if (DeveloperOverlay::BlockInput())
            return;
#endif
        if (x || y)
        {
            uint64_t none = 0;
            nFirstReadAt.compare_exchange_strong(none, GetTickCount64());
        }
        nCountsX += x;
        nCountsY += y;
    }

    HRESULT __stdcall OnGetDeviceDataW(void* device, DWORD objectDataSize, DIDEVICEOBJECTDATA* data, DWORD* inOut, DWORD flags)
    {
        auto result = GetDeviceDataW(device, objectDataSize, data, inOut, flags);
        Count(device, result, objectDataSize, data, inOut, flags);
#ifdef ASI_OVERLAY
        if (SUCCEEDED(result) && inOut && DeveloperOverlay::BlockInput())
            *inOut = 0;
#endif
        return result;
    }

    HRESULT __stdcall OnGetDeviceDataA(void* device, DWORD objectDataSize, DIDEVICEOBJECTDATA* data, DWORD* inOut, DWORD flags)
    {
        auto result = GetDeviceDataA(device, objectDataSize, data, inOut, flags);
        Count(device, result, objectDataSize, data, inOut, flags);
#ifdef ASI_OVERLAY
        if (SUCCEEDED(result) && inOut && DeveloperOverlay::BlockInput())
            *inOut = 0;
#endif
        return result;
    }

    // The game's devices are objects of the system's DirectInput: its table of functions for devices is shared by all of
    // them, so a mouse made here leads to it
    void Hook()
    {
        wchar_t path[MAX_PATH];
        GetSystemDirectoryW(path, MAX_PATH);
        wcscat_s(path, L"\\dinput8.dll");
        auto Create = reinterpret_cast<decltype(&DirectInput8Create)>(GetProcAddress(LoadLibraryW(path), "DirectInput8Create"));

        auto hook = [&](REFIID iid, GetDeviceDataFn replacement) -> GetDeviceDataFn
        {
            IDirectInput8W* input = nullptr;
            Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, iid, reinterpret_cast<void**>(&input), nullptr);
            IDirectInputDevice8W* device = nullptr;
            input->CreateDevice(GUID_SysMouse, &device, nullptr);
            auto entry = &(*reinterpret_cast<void***>(device))[10];
#ifdef ASI_OVERLAY
            auto index = iid == IID_IDirectInput8W ? 0 : 1;
            state[index] = reinterpret_cast<StateFn>(entry[-1]);
            injector::WriteMemory(entry - 1, reinterpret_cast<void*>(index ? ReadState<1> : ReadState<0>), true);
#endif
            auto original = reinterpret_cast<GetDeviceDataFn>(*entry);
            injector::WriteMemory(entry, reinterpret_cast<void*>(replacement), true);
            device->Release();
            input->Release();
            return original;
        };
        GetDeviceDataW = hook(IID_IDirectInput8W, OnGetDeviceDataW);
        GetDeviceDataA = hook(IID_IDirectInput8A, OnGetDeviceDataA);
    }
}

// What the player's profile sets for the mouse
namespace GameProfile
{
    constexpr ptrdiff_t bMouseInvertX = 0x128;
    constexpr ptrdiff_t bMouseInvertY = 0x12C;

    // The profile of the player: the profile manager, its user, the profile
    uint8_t*** pProfileManager = nullptr;

    uint8_t* Get()
    {
        auto user = (*pProfileManager)[1];
        return user ? *reinterpret_cast<uint8_t**>(user + 40) : nullptr;
    }

    // CGameProfile::GetMouseLookSensitivityX/Y: what the sensitivity setting makes of a mouse speed
    float (*GetMouseLookSensitivityX)(uint8_t* profile, float value) = nullptr;
    float (*GetMouseLookSensitivityY)(uint8_t* profile, float value) = nullptr;
}

// CCameraGameSensingComponent: the look input the camera takes, set by the input listener of the camera
namespace CameraSensing
{
    constexpr ptrdiff_t fLookPitch = 144;
    constexpr ptrdiff_t fLookYaw = 148;
    constexpr ptrdiff_t bLookByMouse = 156;

    // The camera counts its look input as held when the rotation it makes of it is above 0.0001, and the rotation of
    // mouse input is the input squared: while it is held the camera doesn't turn back behind the player or the car
    constexpr float LookHeld = 0.0105f;
}

// The input listener of the camera
namespace CameraInputListener
{
    constexpr uint32_t MouseLook = 0x7936D51D;
    constexpr ptrdiff_t pSensing = 8;
    constexpr ptrdiff_t bFreeLook = 24;     // the mouse moves the view around a fixed direction instead of turning it

    // The camera listens to the mouse
    std::atomic<bool> bMouseLook = false;

    void (*OnAction)(uint8_t* listener, uint8_t* action) = nullptr;
    void OnOnAction(uint8_t* listener, uint8_t* action)
    {
        OnAction(listener, action);

        if (*reinterpret_cast<uint32_t*>(action) != MouseLook || listener[bFreeLook])
            return;

        // The listener takes the mouse while it gets its movement, until it is switched off
        bMouseLook = true;

        auto sensing = *reinterpret_cast<uint8_t**>(listener + pSensing);
        *reinterpret_cast<float*>(sensing + CameraSensing::fLookPitch) = 0.0f;
        *reinterpret_cast<float*>(sensing + CameraSensing::fLookYaw) = 0.0f;
    }

    // When the camera's input is taken away
    void (*OnDeactivate)(uint8_t* listener, void* map) = nullptr;
    void OnOnDeactivate(uint8_t* listener, void* map)
    {
        bMouseLook = false;
        OnDeactivate(listener, map);
    }

    void (*OnReset)(uint8_t* listener) = nullptr;
    void OnOnReset(uint8_t* listener)
    {
        bMouseLook = false;
        OnReset(listener);
    }
}

// CCameraComponent
namespace CameraComponent
{
    constexpr ptrdiff_t fAddedPitch = 260;  // degrees added to the rotation this frame, then cleared; pitch is up, yaw left
    constexpr ptrdiff_t fAddedYaw = 268;
    constexpr ptrdiff_t pSensing = 80;
    constexpr ptrdiff_t pController = 8920;

    // The camera controller's update identifies the layout of its settings. On foot the same controller
    // uses a turn speed of 120 normally and 50 when aiming. The vehicle controller has its own layout.
    void* UpdateOnFoot = nullptr;
    void* UpdateInVehicle = nullptr;
    constexpr ptrdiff_t fTurnSpeed = 224;

    // The blend keeps the view on the old world-space target until the stick moves far enough.
    // The small look input used for the mouse never reaches that threshold, so the target would
    // undo the added rotation. A blend can start inside UpdateAll, even on the first frame of aim.
    constexpr ptrdiff_t pCamera = 8;
    constexpr ptrdiff_t pFrom = 48;
    constexpr ptrdiff_t pTo = 56;
    constexpr ptrdiff_t fBlend = 156;
    constexpr ptrdiff_t bKeepTarget = 173;
    bool bMouseMoved = false;

    void (*UpdateBlend)(uint8_t* controller, float timeStep) = nullptr;
    void OnUpdateBlend(uint8_t* controller, float timeStep)
    {
        UpdateBlend(controller, timeStep);

        if (bMouseMoved)
        {
            auto camera = *reinterpret_cast<uint8_t**>(controller + pCamera);
            auto sensing = *reinterpret_cast<uint8_t**>(camera + pSensing);
            if (sensing && sensing[CameraSensing::bLookByMouse])
                controller[bKeepTarget] = false;
        }
    }

    float TurnSpeed(uint8_t* controller)
    {
        auto update = (*reinterpret_cast<void***>(controller))[4];
        if (update == UpdateOnFoot)
            return *reinterpret_cast<float*>(controller + fTurnSpeed);
        if (update == OnUpdateBlend)
        {
            auto from = *reinterpret_cast<uint8_t**>(controller + pFrom);
            auto to = *reinterpret_cast<uint8_t**>(controller + pTo);
            return std::lerp(TurnSpeed(from), TurnSpeed(to), *reinterpret_cast<float*>(controller + fBlend));
        }
        return update == UpdateInVehicle ? 140.0f : 120.0f;
    }

    // At 1000 counts per second the game turns by the controller's speed times the square of the
    // sensitivity divided by 100. Keep that angle per count at every mouse speed.
    float Angle(int32_t counts, float sensitivity, bool invert)
    {
        const float scale = sensitivity * 0.01f;
        return (invert ? float(counts) : -float(counts)) * scale * scale * 0.001f;
    }

    // Which way the look input was held last
    bool bHeldLeft = false;

    // CCameraComponentManager::Update: updates every camera
    void (*UpdateAll)(uint8_t* manager, float timeStep) = nullptr;
    void OnUpdateAll(uint8_t* manager, float timeStep)
    {
        // Made once the game runs: a DirectInput made at startup fails the game's check of its files
        static std::once_flag hooked;
        std::call_once(hooked, DirectInputMouse::Hook);

        const auto readAt = DirectInputMouse::nFirstReadAt.exchange(0);
        int32_t x = DirectInputMouse::nCountsX.exchange(0);
        int32_t y = DirectInputMouse::nCountsY.exchange(0);
        if (readAt && GetTickCount64() - readAt > DirectInputMouse::StaleAfter)
        {
            x = 0;
            y = 0;
        }

        auto cameras = *reinterpret_cast<uint8_t***>(manager + 0x30);
        const auto count = *reinterpret_cast<uint32_t*>(manager + 0x38);

        auto profile = GameProfile::Get();
        if (CameraInputListener::bMouseLook && profile)
        {
            const float yaw = Angle(x, GameProfile::GetMouseLookSensitivityX(profile, 100.0f), profile[GameProfile::bMouseInvertX] != 0);
            const float pitch = Angle(y, GameProfile::GetMouseLookSensitivityY(profile, 100.0f), profile[GameProfile::bMouseInvertY] != 0);
            for (uint32_t i = 0; i < count; i++)
            {
                auto camera = cameras[i];
                auto sensing = *reinterpret_cast<uint8_t**>(camera + pSensing);
                auto controller = *reinterpret_cast<uint8_t**>(camera + pController);
                if (!controller || !sensing || !sensing[CameraSensing::bLookByMouse])
                    continue;
                const float speed = TurnSpeed(controller);
                bMouseMoved = x || y;
                *reinterpret_cast<float*>(camera + fAddedPitch) += pitch * speed;
                *reinterpret_cast<float*>(camera + fAddedYaw) += yaw * speed;

                // While the mouse moves, the look input holds the least the camera counts as input, one way and then the
                // other so the camera doesn't turn by it
                *reinterpret_cast<float*>(sensing + CameraSensing::fLookPitch) = 0.0f;
                *reinterpret_cast<float*>(sensing + CameraSensing::fLookYaw) = bMouseMoved ? (bHeldLeft ? -CameraSensing::LookHeld : CameraSensing::LookHeld) : 0.0f;
            }
            if (x || y)
                bHeldLeft = !bHeldLeft;
        }

        UpdateAll(manager, timeStep);
        bMouseMoved = false;
    }
}

class Mouse
{
public:
    Mouse()
    {
        WFP::onInitEventAsync() += []()
        {
            auto pattern = Engine::Pattern("48 8B 05 ? ? ? ? 48 8B 58 08 48 85 DB 74 ? 48 8B 5B 28 41 0F 28 C8");
            GameProfile::pProfileManager = reinterpret_cast<uint8_t***>(pattern.get_first<uint8_t>(7) + *pattern.get_first<int32_t>(3));

            pattern = Engine::Pattern("F3 0F 10 99 18 01 00 00 F3 0F 10 81 1C 01 00 00 F3 0F 5C C3 F3 0F 59 81 20 01 00 00");
            GameProfile::GetMouseLookSensitivityX = pattern.get_first<float(uint8_t*, float)>();
            pattern = Engine::Pattern("F3 0F 10 99 18 01 00 00 F3 0F 10 81 1C 01 00 00 F3 0F 5C C3 F3 0F 59 81 24 01 00 00");
            GameProfile::GetMouseLookSensitivityY = pattern.get_first<float(uint8_t*, float)>();

            CameraComponent::UpdateOnFoot = Engine::Pattern("48 8B C4 55 53 48 8D 68 E8 48 81 EC 08 01 00 00 44 0F 29 48 88 48 89 78 E0 4C 89 68 D0").get_first();
            CameraComponent::UpdateInVehicle = Engine::Pattern("48 89 5C 24 08 57 48 83 EC 30 4C 8B 41 08 48 63 51 60 48 8B D9 0F 29 74 24 20 0F 28 F1").get_first();

            auto blend = Engine::Pattern("40 56 48 83 EC 30 F3 0F 10 61 5C 0F 57 DB 0F 28 D1 0F 29 74 24 20 48 8B F1 0F 28 F1").get_first();
            Engine::Virtual transition[] = { { blend, 4, reinterpret_cast<void*>(CameraComponent::OnUpdateBlend), reinterpret_cast<void**>(&CameraComponent::UpdateBlend) } };
            Engine::ReplaceVirtuals(transition);

            // CCameraComponent::Update, called for each camera by the manager's update through a jump
            auto update = Engine::Pattern("F3 0F 11 4C 24 10 57 48 83 EC 30 48 8B F9 48 8B 0D ? ? ? ? 0F 29 74 24 20 E8").get_first();
            // CCameraComponentManager::Update: calls it for each camera through the jump
            auto code = Engine::Section(".text");
            auto target = [&](size_t i, size_t at) { return code.data() + i + at + 4 + *reinterpret_cast<int32_t*>(&code[i + at]); };
            uint8_t* jump = nullptr;
            for (size_t i = 0; i + 5 <= code.size() && !jump; i++)
            {
                if (code[i] == 0xE9 && target(i, 1) == update)
                    jump = &code[i];
            }
            uint8_t* updateAll = nullptr;
            constexpr uint8_t loop[] = { 0x48, 0x8B, 0x0B, 0x0F, 0x28, 0xCE };
            for (size_t i = std::size(loop); i + 5 <= code.size() && !updateAll; i++)
            {
                if (code[i] == 0xE8 && target(i, 1) == jump && std::equal(std::begin(loop), std::end(loop), &code[i - std::size(loop)]))
                    updateAll = &code[i - 54];
            }
            if (!updateAll)
                throw std::runtime_error("CCameraComponentManager::Update not found");

            // CCameraInputListener::OnAction, ::OnDeactivate, ::Reset
            Engine::Virtual virtuals[] =
            {
                // Found by the code after its first 17 bytes, which a hook of another plugin may have replaced
                { Engine::Pattern("0F 57 F6 44 0F 29 54 24 30 F3 44 0F 10 15 ? ? ? ? 44 0F 29 5C 24 20 48 8B F2 48 8B F9").get_first(-17), 1, reinterpret_cast<void*>(CameraInputListener::OnOnAction), reinterpret_cast<void**>(&CameraInputListener::OnAction) },
                { Engine::Pattern("48 89 5C 24 10 57 48 83 EC 20 48 8B D9 48 8B 0A E8 ? ? ? ? 48 8B 78 20 48 85 FF 75 09 48 8B 78 58").get_first(), 2, reinterpret_cast<void*>(CameraInputListener::OnOnDeactivate), reinterpret_cast<void**>(&CameraInputListener::OnDeactivate) },
                { Engine::Pattern("48 8B 41 08 33 C9 48 89 88 90 00 00 00 C3").get_first(), 4, reinterpret_cast<void*>(CameraInputListener::OnOnReset), reinterpret_cast<void**>(&CameraInputListener::OnReset) },
            };
            Engine::ReplaceVirtuals(virtuals);

            // CCameraComponentManager::Update
            Engine::Virtual manager[] = { { updateAll, 1, reinterpret_cast<void*>(CameraComponent::OnUpdateAll), reinterpret_cast<void**>(&CameraComponent::UpdateAll) } };
            Engine::ReplaceVirtuals(manager);
        };
    }
} Mouse;
