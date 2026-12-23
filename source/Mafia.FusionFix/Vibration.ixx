module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/PadInput.hpp"
#include <atomic>
#include <cmath>
#include <dinput.h>

export module Vibration;

import ComVars;
import Controller;

// The vibration of the Xbox version: the same events, strengths and lengths
export namespace MafiaVibration
{
    // The strengths change from the start to the end over the length of the effect. Low is the strong motor.
    struct Effect
    {
        int priority, duration, elapsed;
        int low, lowEnd, high, highEnd;
    };
    constexpr Effect Shot{ 30, 300, 0, 0x7FFF, 0x7FFF, 0, 0 };
    constexpr Effect Hit{ 50, 300, 0, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF };
    constexpr Effect Landing{ 40, 500, 0, 0xCFFF, 0, 0, 0 };
    constexpr Effect Impact{ 10, 300, 0, 30000, 30000, 30000, 30000 };
    constexpr Effect Slip{ 0, 300, 0, 18000, 18000, 0, 0 };
    constexpr int SlipInterval = 200;

    std::atomic<bool> enabled{ false };
    std::vector<Effect> effects;
    XINPUT_VIBRATION motors{};
    DWORD motorSlot = XUSER_MAX_COUNT;
    bool impact = false;
    int slipWait = 0, carStep = 0;
    SafetyHookInline contactHook, tickHook, nativeStartHook;
    uintptr_t(__thiscall* findNativeEffect)(uintptr_t, int);
    SafetyHookMid shotHook, hitHook, landingHook, carHook, missionEndHook;
    uintptr_t* game;
    // Offsets in the car, which differ in 1.0
    struct Car
    {
        size_t seats, playerInside, mass, wheelCount, wheels, speed;
    } car;

    void SetMotors(WORD low, WORD high)
    {
        const auto setState = PadInput::XInput().setState;
        if (!setState) return;
        const DWORD slot = MafiaPad::menuSlot;
        if (motorSlot != slot && (motors.wLeftMotorSpeed || motors.wRightMotorSpeed))
        {
            XINPUT_VIBRATION off{};
            setState(motorSlot, &off);
            motors = {};
        }
        if (slot >= XUSER_MAX_COUNT || (motors.wLeftMotorSpeed == low && motors.wRightMotorSpeed == high)) return;
        XINPUT_VIBRATION next{ low, high };
        if (setState(slot, &next) != ERROR_SUCCESS) return;
        motors = next;
        motorSlot = slot;
    }

    void StopAll()
    {
        effects.clear();
        SetMotors(0, 0);
    }

    void Add(const Effect& effect)
    {
        if (MafiaPad::padLastUsed) effects.push_back(effect);
    }

    // Only the effect with the highest priority plays, the first one of equals
    void Update(int elapsed)
    {
        const Effect* strongest = nullptr;
        for (size_t index = 0; index < effects.size();)
        {
            auto& effect = effects[index];
            effect.elapsed += elapsed;
            if (effect.elapsed >= effect.duration)
            {
                effect = effects.back();
                effects.pop_back();
                continue;
            }
            if (!strongest || effect.priority > strongest->priority) strongest = &effect;
            ++index;
        }
        const auto strength = [&](int start, int end)
        {
            const int value = std::min(start + (end - start) * strongest->elapsed / strongest->duration, 0xAAA9);
            return static_cast<WORD>(value + value / 2);
        };
        if (strongest) SetMotors(strength(strongest->low, strongest->lowEnd), strength(strongest->high, strongest->highEnd));
        else SetMotors(0, 0);
    }

    bool IsPlayer(uintptr_t human)
    {
        return Field<uintptr_t>(Field<uintptr_t>(*game, 0x24), 0xE4) == human;
    }

    bool PlayerDrives(uintptr_t vehicle)
    {
        const auto seats = Field<uintptr_t>(vehicle, car.seats);
        return seats && seats != Field<uintptr_t>(vehicle, car.seats + 4) && Field<uintptr_t>(seats, 0x10) &&
            Field<uint8_t>(vehicle, car.playerInside);
    }

    bool Slips(uintptr_t vehicle)
    {
        if (Field<float>(vehicle, car.speed) <= 1.0f || Field<int>(vehicle, car.wheelCount) <= 3) return false;
        const auto wheels = Field<uintptr_t>(vehicle, car.wheels);
        for (size_t index : { 2, 3 })
        {
            const auto wheel = Field<uintptr_t>(wheels, index * sizeof(uintptr_t));
            if (std::abs(Field<float>(wheel, 0x108)) > 0.15f && (Field<uint32_t>(wheel, 0x120) & 8)) return true;
        }
        return false;
    }

    void UpdateCar(uintptr_t vehicle)
    {
        if (!enabled.load(std::memory_order_relaxed) || !PlayerDrives(vehicle)) return;
        if (std::exchange(impact, false)) Add(Impact);
        if (slipWait <= 0 && Slips(vehicle))
        {
            slipWait = SlipInterval;
            Add(Slip);
        }
        slipWait -= carStep;
    }

    char __fastcall Contact(uintptr_t vehicle, const float* impulse, int a3, int a4, int a5, int a6, int a7, int a8, int a9)
    {
        if (enabled.load(std::memory_order_relaxed) && Field<uint8_t>(vehicle, car.playerInside) &&
            std::hypot(impulse[0], impulse[1], impulse[2]) / Field<float>(vehicle, car.mass) > 4.0f) impact = true;
        return contactHook.unsafe_fastcall<char>(vehicle, impulse, a3, a4, a5, a6, a7, a8, a9);
    }

    // The game's tick, which doesn't run in menus
    int __fastcall Tick(uintptr_t _this, void*, int elapsed)
    {
        if (enabled.load(std::memory_order_relaxed))
        {
            carStep = std::min(elapsed, 83);
            Update(elapsed);
        }
        return tickHook.unsafe_thiscall<int>(_this, elapsed);
    }

    // The game has force feedback of its own, for joysticks and steering wheels. Xidi would play it on the pad as well.
    bool OnPad(uintptr_t effect)
    {
        const auto device = Field<uintptr_t>(effect, 0x2C);
        if (!device) return false;
        DIDEVICEINSTANCEA info{ sizeof(info) };
        constexpr WORD xidiVendor = 0xFFFF;
        return SUCCEEDED(Field<IDirectInputDevice8A*>(device, 0x18)->GetDeviceInfo(&info)) &&
            LOWORD(info.guidProduct.Data1) == xidiVendor;
    }

    char __fastcall StartNative(uintptr_t _this, void*, int id)
    {
        const auto effect = findNativeEffect(_this, id);
        if (effect && OnPad(effect)) return 0;
        return nativeStartHook.unsafe_thiscall<char>(_this, id);
    }

    void Frame(HWND window)
    {
        if (effects.empty() && !motors.wLeftMotorSpeed && !motors.wRightMotorSpeed) return;
        if (!enabled.load(std::memory_order_relaxed) || !MafiaPad::padLastUsed || MafiaPad::InMenu() ||
            GetForegroundWindow() != window) StopAll();
    }

    void Install()
    {
        auto contact = hook::pattern("83 EC 4C D9 42 08 D9 42 04 D9 02");
        auto wheel = hook::pattern("8B 54 24 08 8D 81 ? ? ? ? 56 3B 10 7D 04 8D 44 24 0C 8B 00 85 C0 74 30");
        auto update = hook::pattern("C6 85 ? ? 00 00 00 A1 ? ? ? ? 83 F8 FF 0F 84");
        auto hit = hook::pattern("C6 86 EC 01 00 00 00 A0 ? ? ? ? 84 C0");
        const auto at = [](auto& pattern, size_t offset) { return *pattern.template get_first<uint32_t>(offset); };
        car.seats = at(update, 0x17);
        car.playerInside = at(update, 0x59);
        car.mass = at(contact, 0x72);
        car.wheelCount = at(wheel, 0x06);
        car.wheels = at(wheel, 0x27);
        car.speed = car.wheelCount + 0xD8;
        game = *hit.get_first<uintptr_t*>(0x16);

        contactHook = safetyhook::create_inline(contact.get_first(), Contact);
        carHook = safetyhook::create_mid(update.get_first(), [](SafetyHookContext& context) { UpdateCar(context.ebp); });
        // The recoil of the player's camera, for each shot on foot and out of a car
        auto recoil = hook::pattern("8B 44 24 04 56 8B F1 C7 86 D4 0A 00 00 B8 0B 00 00");
        shotHook = safetyhook::create_mid(recoil.get_first(), [](SafetyHookContext&)
        {
            if (enabled.load(std::memory_order_relaxed)) Add(Shot);
        });
        hitHook = safetyhook::create_mid(hit.get_first(), [](SafetyHookContext& context)
        {
            if (enabled.load(std::memory_order_relaxed) && IsPlayer(context.esi)) Add(Hit);
        });
        // A landing after a fall that is fast enough to raise dust
        auto landing = hook::pattern("FF 52 68 A0 ? ? ? ? 84 C0 0F 84 ? ? ? ? A1 ? ? ? ? 8B 48 24 39 B1 E4 00 00 00");
        landingHook = safetyhook::create_mid(landing.get_first(3), [](SafetyHookContext& context)
        {
            if (enabled.load(std::memory_order_relaxed) && IsPlayer(context.esi)) Add(Landing);
        });
        auto tick = hook::pattern("53 B9 ? ? ? ? E8 ? ? ? ? 53 8D 8D");
        tickHook = safetyhook::create_inline(injector::GetBranchDestination(tick.get_first(6)).as_int(), Tick);
        auto start = hook::pattern("83 EC 08 8B 44 24 0C 53 56 57 50 8B F1 C6 44 24 13 00 E8 ? ? ? ? 85 C0 89 44 24 18 0F 84");
        findNativeEffect = reinterpret_cast<decltype(findNativeEffect)>(injector::GetBranchDestination(start.get_first(18)).as_int());
        nativeStartHook = safetyhook::create_inline(start.get_first(), StartNative);
        auto missionEnd = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? A0 ? ? ? ? 84 C0 74 05 E8 ? ? ? ? A0");
        missionEndHook = safetyhook::create_mid(missionEnd.get_first(), [](SafetyHookContext&) { StopAll(); });
        MafiaPad::movieStarted = StopAll;
        WFP::onShutdownEvent() += []() { StopAll(); };

        const auto apply = []() { enabled.store(FixSettings().Bool("MAIN.Vibration")); };
        FixSettings().OnChange("MAIN.Vibration", apply);
        apply();
    }
}
