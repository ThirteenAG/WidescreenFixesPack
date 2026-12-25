module;

#include <stdafx.h>
#include <intrin.h>
#include "FixSettings.hpp"
#include "Shared/DirectInputRawMouse.hpp"
#include "rawinput.hpp"

export module Mouse;

import ComVars;

// Mouse look and aim. The game turns the mouse movement of a frame into a stick position and squares it: slow movements
// disappeared and fast ones turned the view many times as far. Here every count turns the view by the same angle, in the
// same frame, for the view behind the player and for mounted guns.

namespace
{
    struct Vector
    {
        float x{};
        float y{};

        float Length() const
        {
            return std::hypot(x, y);
        }
    };

    // The turn passes through the game's own stick calculation this small, for the invert options and the camera's side
    constexpr float StickScale = 0.001f;
    // 0.15 degrees for each count at the game's default mouse speed (0.0867) and the default camera speed (1.4)
    constexpr float TurnPerCount = 0.0216f;

    GameRef<uint8_t*> pInput;           // mouse movement at +1220 and +1224, mouse speed at +10392
    SafetyHookInline shRegisterRawInputDevices{};
    std::atomic<float> fSensitivity{ 1.0f };
    bool mouseTurns{};                  // the mouse moves the view in this frame
    Vector heldView{};                  // where the mouse left a view that springs back to its middle

    template<class T>
    T& Field(uintptr_t object, size_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // Only DirectInput's own registration goes to the reader
    BOOL WINAPI RegisterMouse(PCRAWINPUTDEVICE devices, UINT count, UINT size)
    {
        HMODULE caller = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller);
        // The system's DirectInput has the same name as the bundled Xidi
        wchar_t path[MAX_PATH]{};
        const auto length = caller ? GetModuleFileNameW(caller, path, MAX_PATH) : 0;
        const auto name = length ? wcsrchr(path, L'\\') : nullptr;
        if (!name || _wcsicmp(name + 1, L"dinput8.dll") != 0)
            return shRegisterRawInputDevices.unsafe_stdcall<BOOL>(devices, count, size);
        return DirectInputRawMouse::RegisterDevices(devices, count, size, [](PCRAWINPUTDEVICE list, UINT entries, UINT bytes)
        {
            return shRegisterRawInputDevices.unsafe_stdcall<BOOL>(list, entries, bytes);
        });
    }

    // The mouse movement of this frame, or nothing if the look controls follow a stick or other keys
    Vector MouseMovement(uintptr_t control)
    {
        const auto input = reinterpret_cast<uintptr_t>(pInput.get());
        const auto speed = Field<float>(input, 10392);
        const auto axis = [speed](float look, int counts)
        {
            const auto fromMouse = std::fabs(static_cast<float>(counts)) * speed * 32767.0f;
            return counts && std::fabs(std::fabs(look) - fromMouse) <= 1.0f + fromMouse * 0.0001f
                ? std::copysign(std::fabs(static_cast<float>(counts)), look) : 0.0f;
        };
        const auto scale = speed * TurnPerCount * fSensitivity.load(std::memory_order_relaxed);
        return { axis(Field<float>(control, 0x340), Field<int>(input, 1220)) * scale,
            axis(Field<float>(control, 0x344), Field<int>(input, 1224)) * scale };
    }

    // Put the mouse's turn in place of the shaped stick direction and length
    void ReplaceStick(uintptr_t control, float speed, float& angle, float& length)
    {
        const auto movement = MouseMovement(control);
        mouseTurns = movement.x != 0.0f || movement.y != 0.0f;
        if (!mouseTurns)
            return;
        angle = std::atan2(movement.x, -movement.y);
        length = movement.Length() * speed * StickScale;
    }

    // Turn the view by the mouse and leave the stick in its middle
    void TurnView(float& yaw, float& pitch, float& x, float& y, float& length)
    {
        if (!std::exchange(mouseTurns, false))
            return;
        yaw += x / StickScale;
        pitch += y / StickScale;
        x = y = length = 0.0f;
    }

    void InstallCamera()
    {
        auto pattern = hook::pattern("8B 0D ? ? ? ? 8B 44 24 14 8B B4 81 D4 29 01 00");
        pInput.SetAddress(*pattern.get_first<uint8_t**>(2));

        // esi = the camera with its pitch and yaw at +0x18 and +0x1C, ebx = the control
        pattern = hook::pattern("8B 8E D0 00 00 00 8B 91 74 01 00 00 C1 EA 04 F6 C2 01 0F 85");
        static auto CameraStickHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            ReplaceStick(regs.ebx, Field<float>(Field<uintptr_t>(regs.esi, 0xD0), 0xC0),
                Field<float>(regs.esp, 0x14), Field<float>(regs.esp, 0x18));
        });
        pattern = hook::pattern("8B 54 24 10 8B 44 24 14 52 50 57 8B CE E8");
        static auto CameraTurnHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            heldView = {};
            auto length = std::bit_cast<float>(static_cast<uint32_t>(regs.edi));
            TurnView(Field<float>(regs.esi, 0x1C), Field<float>(regs.esi, 0x18),
                Field<float>(regs.esp, 0x10), Field<float>(regs.esp, 0x14), length);
            regs.edi = std::bit_cast<uint32_t>(length);
        });

        // A view that looks around a fixed direction and springs back when the stick is released
        pattern = hook::pattern("D9 44 24 14 D8 4C 24 1C D8 44 24 10 D9 54 24 10");
        static auto FixedViewHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            const auto range = Field<float>(regs.esp, 0x14);
            auto& x = Field<float>(regs.esp, 0x1C);
            auto& y = Field<float>(regs.esp, 0x18);
            if (std::exchange(mouseTurns, false))
            {
                const auto before = heldView;
                heldView.x += x / StickScale / range;
                heldView.y += y / StickScale / range;
                if (const auto length = heldView.Length(); length > 1.0f)
                    heldView = { heldView.x / length, heldView.y / length };
                Field<float>(regs.esi, 0x1C) += (heldView.x - before.x) * range;
                Field<float>(regs.esi, 0x18) += (heldView.y - before.y) * range;
            }
            else if (x != 0.0f || y != 0.0f)
                heldView = {};
            if (heldView.x != 0.0f || heldView.y != 0.0f)
            {
                x = heldView.x;
                y = heldView.y;
            }
        });

        // Mounted guns: esi = the view with its yaw and pitch at +0x18 and +0x1C, edi = the control
        pattern = hook::pattern("8B 54 24 0C 8B 44 24 08 52 68 00 00 80 3F 50 E8");
        static auto GunStickHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            ReplaceStick(regs.edi, Field<float>(regs.esi, 0x34), Field<float>(regs.esp, 0x0C), Field<float>(regs.esp, 0x10));
            if (mouseTurns)
                Field<float>(regs.esp, 8) = 1.0f; // as far sideways as up and down
        });
        pattern = hook::pattern("8B 4C 24 08 8B 54 24 0C 8B 44 24 10 51 52 50");
        static auto GunTurnHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            TurnView(Field<float>(regs.esi, 0x18), Field<float>(regs.esi, 0x1C),
                Field<float>(regs.esp, 8), Field<float>(regs.esp, 0x0C), Field<float>(regs.esp, 0x10));
        });
    }
}

export namespace GunMouse
{
    // The movement since the last read, in place of DirectInput's
    inline void Read(DWORD size, void* data)
    {
        if (!DirectInputRawMouse::Active() || (size != 16 && size != 20))
            return;
        const auto totals = DirectInputRawMouse::Take();
        auto axes = static_cast<LONG*>(data);
        axes[0] = totals.x;
        axes[1] = totals.y;
        axes[2] = totals.wheel;
        auto buttons = static_cast<uint8_t*>(data) + 12;
        for (DWORD i = 0; i < size - 12; ++i)
            buttons[i] = ((totals.down | totals.pressed) & (1u << i)) ? 0x80 : 0;
    }
}

class Mouse
{
public:
    Mouse()
    {
        WFP::onInitEvent() += []()
        {
            // The game empties its message queue every frame; a fast mouse (8 kHz) keeps the queue filled
            MessagePumpGuard::Install(GetModuleHandleW(nullptr));
            if (FixSettings().Bool("MAIN.RawInputMouse"))
            {
                DirectInputRawMouse::Start();
                shRegisterRawInputDevices = safetyhook::create_inline(
                    GetProcAddress(GetModuleHandleW(L"user32.dll"), "RegisterRawInputDevices"), RegisterMouse);
            }
            InstallCamera();
            BindLiveSetting("MAIN.MouseSensitivity", fSensitivity);
        };
    }
} Mouse;
