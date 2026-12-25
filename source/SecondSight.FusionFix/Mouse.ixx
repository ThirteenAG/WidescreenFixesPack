module;

#include <stdafx.h>
#include <intrin.h>
#include "FixSettings.hpp"
#include "Shared/DirectInputRawMouse.hpp"
#include "rawinput.hpp"

export module Mouse;

import ComVars;

// Mouse look and aim. The game treats the mouse as a stick: small movements fall into a dead zone or into the steps of a
// sine table, the rest is averaged and multiplied by the length of the frame. Here every count turns the view by the same
// angle in the same frame, as far as a normal movement turns it in the game at 60 frames per second.

namespace
{
    constexpr float DegreesToRadians = 3.14159265f / 180.0f;

    // How much of a turn the camera's spring lets through at 60 frames per second, for a stick turn of a quarter of a tick
    constexpr float CameraTurn = 0.1477f;
    // The camera's lift for the same movement while aiming, opposite to the normal view's scale
    constexpr float AimLift = -0.3f;
    // The camera isn't lifted or lowered further than this by the mouse
    constexpr float SteepestView = 75.0f * DegreesToRadians;
    // Aiming with a weapon and with the mind turns the aim by these angles at the edge of its range
    constexpr float WeaponAimRange = 30.0f;
    constexpr float MindAimRange = 25.0f;
    constexpr float CoverAimRange = 80.0f;
    // The player's turn while nothing can be aimed at, as far as the aim of a weapon moves
    constexpr float PlayerTurn = 0.6f * WeaponAimRange;

    struct Vector
    {
        float x{};
        float y{};
        float z{};
    };

    GameRef<uint8_t*> pPlayer;
    GameRef<uint8_t*> pCamera;
    GameRef<float> fTicks;
    float(__cdecl* DeadZone)() = nullptr;
    float(__cdecl* AxisValue)(int pad, int axis) = nullptr;
    int(__cdecl* IsTargetLocked)() = nullptr;
    LONG* mouseState = nullptr;
    SafetyHookInline shRegisterRawInputDevices{};
    std::atomic<float> fSensitivity{ 1.0f };
    float cameraYaw{};      // radians the mouse turns the camera in this frame
    float cameraPitch{};
    std::optional<float> aimOverflow; // degrees the aim went past the edge of its range, if it moves in one

    template<class T>
    T& Field(uintptr_t object, size_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    template<class T>
    T& Field(uint8_t* object, size_t offset)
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

    // The game reads the mouse through Xidi, which adds the controller's movement and buttons; the mouse itself comes from
    // the reader
    void InstallRawInput()
    {
        DirectInputRawMouse::Start();
        shRegisterRawInputDevices = safetyhook::create_inline(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "RegisterRawInputDevices"), RegisterMouse);

        auto pattern = hook::pattern("68 ? ? ? ? 6A 10 50 FF 51 24");
        mouseState = *pattern.get_first<LONG*>(1);
        static auto ReadHook = safetyhook::create_mid(pattern.get_first(11), [](SafetyHookContext& regs)
        {
            if (static_cast<int32_t>(regs.eax) < 0 || !DirectInputRawMouse::Active())
                return;
            const auto totals = DirectInputRawMouse::Take();
            mouseState[0] += totals.x;
            mouseState[1] += totals.y;
            mouseState[2] += totals.wheel;
            const auto buttons = reinterpret_cast<uint8_t*>(mouseState + 3);
            for (int i = 0; i < 4; ++i)
            {
                if ((totals.down | totals.pressed) & (1u << i))
                    buttons[i] |= 0x80;
            }
        });
    }

    void Rotate(float& x, float& z, float angle)
    {
        const float before = x;
        x = before * std::cos(angle) + z * std::sin(angle);
        z = z * std::cos(angle) - before * std::sin(angle);
    }

    // Move the camera around its target by the mouse, before the game moves it on from there
    void TurnCamera(uint8_t* camera, const Vector& target, float& height, float& yaw)
    {
        const float turn = std::exchange(cameraYaw, 0.0f);
        const float lift = std::exchange(cameraPitch, 0.0f);
        auto& position = Field<Vector>(camera, 652);
        auto& speed = Field<Vector>(camera, 676);
        float x = position.x - target.x;
        float z = position.z - target.z;
        if (turn != 0.0f)
        {
            Rotate(x, z, turn);
            Rotate(speed.x, speed.z, turn);
            position.x = target.x + x;
            position.z = target.z + z;
            yaw += turn / DegreesToRadians;
        }
        const float distance = std::hypot(x, z);
        const float before = std::atan2(height, distance);
        if (lift == 0.0f || std::fabs(before) >= SteepestView)
            return;
        const float after = distance * std::tan(std::clamp(before + lift, -SteepestView, SteepestView));
        position.y += after - height;
        height = after;
    }

    // The view behind the player
    void InstallCamera()
    {
        // ecx and eax = the turn and the lift of this frame in radians, [esp+10h] = a quarter of the frame's ticks
        auto pattern = hook::pattern("D9 5C 24 18 8B 44 24 18 D9 44 24 10 D8 0D ? ? ? ? 50 8B 42 08 51 6A 00 6A 00 51 D9 1C 24");
        static auto LookHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
        {
            const float ticks = Field<float>(regs.esp, 0x10);
            if (ticks > 0.0f)
            {
                const float scale = CameraTurn / ticks * fSensitivity.load(std::memory_order_relaxed);
                cameraYaw = std::bit_cast<float>(static_cast<uint32_t>(regs.ecx)) * scale;
                cameraPitch = std::bit_cast<float>(static_cast<uint32_t>(regs.eax)) * scale;
            }
            regs.ecx = 0;
            regs.eax = 0;
        });

        // The same while aiming. The game also swung the camera ahead of a turn and back
        pattern = hook::pattern("D9 44 24 14 8B 0D ? ? ? ? D9 44 24 14 D8 0D ? ? ? ?");
        static auto AimLiftHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            const float ticks = Field<float>(regs.esp, 0x10);
            auto& lift = Field<float>(regs.esp, 0x14);
            if (ticks > 0.0f)
                cameraPitch = lift * AimLift * CameraTurn / ticks * fSensitivity.load(std::memory_order_relaxed);
            lift = 0.0f;
        });
        pattern = hook::pattern("D9 44 24 18 D8 0D ? ? ? ? D9 5C 24 18 D8 15 ? ? ? ?");
        static auto AimSwingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Field<float>(regs.esp, 0x18) = 0.0f;
        });

        // The place the camera moves to, relative to its target. The game takes the angle from a table of 2048 steps and
        // the camera came to rest only on these: slow turns were pulled back
        pattern = hook::pattern("8B 81 E4 02 00 00 8B D0 81 E2 FF FF FF 7F 89 44 24 48 89 54 24 48");
        static auto OrbitHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto& yaw = Field<float>(regs.esp, 0x6C);
            TurnCamera(pCamera, Field<Vector>(regs.esp, 0x2C), Field<float>(regs.esp, 0x60), yaw);
            const float distance = Field<float>(regs.esp, 0x1C);
            auto& place = Field<Vector>(regs.esp, 0x38);
            place.x = -std::sin(yaw * DegreesToRadians) * distance;
            place.z = -std::cos(yaw * DegreesToRadians) * distance;
        });
    }

    // Walls and people behind the free camera also pushed it a little sideways, and slow turns got stuck there. That part of
    // the push is left out while the camera has nearly its full distance. Closer to the player, and for things beside the
    // camera, the game's push stays as it is: it keeps the camera out of the walls and of the player
    void InstallObstacles()
    {
        static float hold{};        // 0: the game's push, 1: without its sideways part
        static Vector direction{};  // from the target to the camera, level
        static Vector speed{};

        static constexpr auto LessSideways = [](float& x, float& z)
        {
            const float away = x * direction.x + z * direction.z;
            const float aside = x * direction.z - z * direction.x;
            if (aside == 0.0f)
                return;
            const float kept = aside * (1.0f - hold * (std::min)(std::fabs(away / aside), 1.0f));
            x = direction.x * away + direction.z * kept;
            z = direction.z * away - direction.x * kept;
        };

        // The camera has moved and was pushed away from people. [esp+10h] = its move without the push
        auto pattern = hook::pattern("D9 44 24 38 89 5C 24 64 D8 64 24 2C C6 44 24 68 01");
        static auto PeopleHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            constexpr float Near = 0.75f;   // parts of the full distance
            constexpr float Far = 0.9f;
            const auto& target = Field<Vector>(regs.esp, 0x2C);
            const auto& position = Field<Vector>(pCamera, 652);
            const auto& move = Field<Vector>(regs.esp, 0x10);
            auto& place = Field<Vector>(regs.esp, 0x38);
            const float x = position.x + move.x - target.x;
            const float z = position.z + move.z - target.z;
            const float distance = std::hypot(x, z);
            const float full = Field<float>(pCamera, 4840);
            const bool isFree = Field<int>(Field<uint8_t*>(pPlayer, 0xDBC), 0x108) == 1;
            hold = isFree ? std::clamp((distance / full - Near) / (Far - Near), 0.0f, 1.0f) : 0.0f;
            if (hold == 0.0f)
                return;
            direction = { x / distance, 0.0f, z / distance };
            speed = Field<Vector>(pCamera, 676);
            float pushX = place.x - target.x - x;
            float pushZ = place.z - target.z - z;
            LessSideways(pushX, pushZ);
            place.x = target.x + x + pushX;
            place.z = target.z + z + pushZ;
        });

        // The camera's speed has got the push away from walls
        pattern = hook::pattern("89 5C 24 64 C6 44 24 68 01 88 5C 24 69 E8 ? ? ? ? 68 32 7F 00 00");
        static auto WallsHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (hold == 0.0f)
                return;
            auto& pushed = Field<Vector>(pCamera, 676);
            float pushX = pushed.x - speed.x;
            float pushZ = pushed.z - speed.z;
            LessSideways(pushX, pushZ);
            pushed.x = speed.x + pushX;
            pushed.z = speed.z + pushZ;
        });

        // [esp+10h] = the camera's place relative to its target. In front of a wall the game sets it a millimetre off its
        // direction, frame after frame
        pattern = hook::pattern("09 78 0C D9 44 24 18 D8 4C 24 18 D9 44 24 14");
        static auto PlaceHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
        {
            constexpr float Slip = 0.005f;
            const auto& target = Field<Vector>(regs.esp, 0x2C);
            auto& place = Field<Vector>(regs.esp, 0x38);
            auto& offset = Field<Vector>(regs.esp, 0x10);
            const float away = offset.x * direction.x + offset.z * direction.z;
            if (hold == 0.0f || std::fabs(offset.x * direction.z - offset.z * direction.x) > Slip)
                return;
            offset.x = direction.x * away;
            offset.z = direction.z * away;
            place.x = target.x + offset.x;
            place.z = target.z + offset.z;
        });
    }

    // First person: the view turns by this value times the frame's ticks
    void InstallFirstPerson()
    {
        auto pattern = hook::pattern("A1 ? ? ? ? 89 90 F8 10 00 00 8B 4B 04 8B 15 ? ? ? ?");
        static auto ViewHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            const auto look = Field<const float*>(regs.esp, 0x54);
            const auto turn = reinterpret_cast<float*>(regs.ebx);
            const float scale = Field<float>(regs.esp, 0x14) / (1.0f - DeadZone()) / fTicks * fSensitivity.load(std::memory_order_relaxed);
            turn[0] = look[0] * Field<float>(regs.esp, 0x10) * scale;
            turn[1] = look[1] * Field<float>(regs.esp, 0x24) * scale;
            regs.edx = std::bit_cast<uint32_t>(turn[0]);
        });
    }

    // Aiming in third person: the aim moves inside a range in front of the player, and past its edge the player turns
    // together with the camera. The game turned the player only by fast movements
    void InstallAim()
    {
        auto pattern = hook::pattern("83 C4 08 50 E8 ? ? ? ? 83 C4 04 85 C0 BE 00 00 80 3F 0F 84 ? ? ? ?");
        static auto AimSpeedHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Field<float>(regs.esp, 0x10) *= fSensitivity.load(std::memory_order_relaxed);
            Field<float>(regs.esp, 0x14) *= fSensitivity.load(std::memory_order_relaxed);
        });

        // The mouse was ignored for the first moment of aiming. After a change of the target that is still so
        pattern = hook::pattern("8B 0D ? ? ? ? D9 81 20 10 00 00 83 C4 18 D8 5C 24 30 DF E0 F6 C4 01");
        static auto AimDelayHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto& time = Field<float>(pPlayer, 0x1020);
            if (!IsTargetLocked())
                time = (std::max)(time, Field<float>(regs.esp, 0x48));
        });

        // esp+8 = the aim before the game kept it inside its range; ebx = the player's character, with a weapon at +1C0h
        pattern = hook::pattern("D9 99 18 10 00 00 8B 0D ? ? ? ? D9 44 24 28 8B 81 1C 10 00 00");
        static auto AimRangeHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
        {
            const float range = Field<int>(regs.ebx, 0x1C0) ? WeaponAimRange
                : Field<uint32_t>(pPlayer, 0x10) & 0x20 ? CoverAimRange : MindAimRange;
            aimOverflow = (Field<float>(regs.esp, 8) - Field<float>(pPlayer, 0x1018)) * range;
        });

        pattern = hook::pattern("A1 ? ? ? ? 8B 90 08 01 00 00 8B 00 52 50 E8 ? ? ? ? D8 15 ? ? ? ?");
        static uintptr_t playerTurned = injector::ReadRelativeOffset(pattern.get_first(-4)).as_int();
        static auto PlayerTurnHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            float turn = 0.0f;
            if (aimOverflow)
                turn = *aimOverflow;
            else
                turn = -AxisValue(Field<int>(pPlayer, 0), Field<int>(pPlayer, 0x108)) * PlayerTurn * fSensitivity.load(std::memory_order_relaxed);
            aimOverflow.reset();
            // The character's body follows the player's direction slowly, and without a target the player takes the
            // direction back from it
            Field<float>(pPlayer, 0x19C) += turn;
            Field<float>(pPlayer, 0x9CC) += turn;
            cameraYaw = turn * DegreesToRadians;
            regs.eip = playerTurned;
        });
    }
}

class Mouse
{
public:
    Mouse()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("A1 ? ? ? ? 8B 90 08 01 00 00 8B 00 52 50 E8 ? ? ? ? D8 15 ? ? ? ?");
            pPlayer.SetAddress(*pattern.get_first<uint8_t**>(1));
            IsTargetLocked = reinterpret_cast<decltype(IsTargetLocked)>(injector::GetBranchDestination(pattern.get_first(-13)).as_int());
            AxisValue = reinterpret_cast<decltype(AxisValue)>(injector::GetBranchDestination(pattern.get_first(15)).as_int());
            pattern = hook::pattern("52 50 51 E8 ? ? ? ? A1 ? ? ? ? 8B 90 04 02 00 00 8B 88 08 02 00 00 52 8B 90 0C 02 00 00 51 52 E8 ? ? ? ? A1");
            pCamera.SetAddress(*pattern.get_first<uint8_t**>(9));
            pattern = hook::pattern("C7 05 ? ? ? ? 01 00 00 00 C7 05 ? ? ? ? 01 00 00 00 C7 05 ? ? ? ? 00 00 80 3F C7 05 ? ? ? ? 00 00 80 3F A3");
            fTicks.SetAddress(*pattern.get_first<float*>(32));
            pattern = hook::pattern("E8 ? ? ? ? D8 5C 24 30 DF E0 F6 C4 05");
            DeadZone = reinterpret_cast<decltype(DeadZone)>(injector::GetBranchDestination(pattern.get_first()).as_int());

            // The game empties its message queue every frame; a fast mouse (8 kHz) keeps the queue filled
            MessagePumpGuard::Install(GetModuleHandleW(nullptr));
            if (FixSettings().Bool("MAIN.RawInputMouse"))
                InstallRawInput();
            InstallCamera();
            InstallObstacles();
            InstallFirstPerson();
            InstallAim();
            BindLiveSetting("MAIN.MouseSensitivity", fSensitivity);
        };
    }
} Mouse;
