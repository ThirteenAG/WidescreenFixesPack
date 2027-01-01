#pragma once
#include "Shared/Console/StoriesBindings.hpp"
#include <cmath>

extern "C"
{
    char KeyboardState[StateNum][StateSize] = { { 1 } };
    CMouseControllerState MouseState[StateNum] = { { 1 } };
    console::MouseMotion MouseStateV2{};
    console::MouseTransitions MouseStateV3{};
}

namespace controls
{
    namespace keys = console::stories;
    struct State
    {
        int16_t lx, ly, rx, ry;
        int16_t l1, l2, r1, r2;
        int16_t up, down, left, right;
        int16_t start, select, square, triangle, cross, circle, l3, r3;
    };
    static_assert(sizeof(State) == 40);

    using Action = keys::Action;
    constexpr Action actions[] = {
        Action::Forward, Action::Backward, Action::Left, Action::Right, Action::Sprint,
        Action::Walk, Action::Jump, Action::Attack, Action::Aim, Action::EnterVehicle,
        Action::NextWeapon, Action::PrevWeapon, Action::LookBehind, Action::Camera,
        Action::Accelerate, Action::Brake, Action::SteerLeft, Action::SteerRight,
        Action::Handbrake, Action::Horn, Action::VehicleFire, Action::NextRadio, Action::PrevRadio,
        Action::LookLeft, Action::LookRight, Action::LeanForward, Action::LeanBack,
        Action::TurretLeft, Action::TurretRight, Action::TurretUp, Action::TurretDown, Action::Mission, Action::ZoomIn, Action::ZoomOut
    };
    console::Input input;
    keys::Bindings bindings;
    console::ps2settings::Value entries[sizeof(actions) / sizeof(*actions)];
    bool reverseRadio, aiming;
    bool keyboard, inVehicle, sniper;
    bool pc, modern, invertMouse, invertPad, hold;
    float sensitivity, padSpeed, horizontal, vertical;

    void PrepareBindings()
    {
        static keys::Bindings defaults;
        defaults.Reset();
        for (unsigned i = 0; i < sizeof(actions) / sizeof(*actions); ++i)
        {
            entries[i] = { "BINDINGS", keys::actions[actions[i]].ini, {} };
            defaults.format(actions[i], entries[i].value);
        }
    }

    void Bindings(bool first)
    {
        if (!first)
        {
            PrepareBindings();
            if (!console::ps2settings::read(entries))
                return;
        }
        bindings.Reset();
        for (unsigned i = 0; i < sizeof(actions) / sizeof(*actions); ++i)
            bindings.parse(actions[i], entries[i].value);
    }

    constexpr unsigned actionCount = sizeof(actions) / sizeof(*actions);
    keys::Capture capture;
    unsigned slot;

    bool SaveBinding(unsigned index)
    {
        if (capture.cancelled)
            return true;
        bindings.dirty = 0;
        if (capture.cleared)
            bindings.clear(actions[index], slot);
        else
            bindings.bind(actions[index], slot, capture.result, keys::both);
        static PCSX2FIniRequest request;
        request = {};
        request.size = sizeof(request);
        request.version = 1;
        request.operation = PCSX2F_SETTINGS_WRITE;
        for (unsigned i = 0; i < actionCount; ++i)
        {
            if (!(bindings.dirty & (1ull << actions[i])))
                continue;
            auto& out = request.entries[request.count++];
            std::strcpy(out.section, entries[i].section);
            std::strcpy(out.key, entries[i].key);
            bindings.format(actions[i], out.value);
            if (request.count == PCSX2F_SETTINGS_MAX_ENTRIES)
            {
                if (console::ps2settings::request(request) != PCSX2F_SETTINGS_OK)
                    return false;
                request.count = 0;
            }
        }
        return !request.count || console::ps2settings::request(request) == PCSX2F_SETTINGS_OK;
    }

    bool Held(Action action)
    {
        return bindings.held(input, action) || bindings.pressed(input, action);
    }

    float Stick(int value)
    {
        constexpr int dead = 18;
        if (value < -dead)
            return float(value + dead) / 110.0f;
        return value > dead ? float(value - dead) / 110.0f : 0.0f;
    }

    void Sample(bool ready)
    {
        input.sample(KeyboardState[0], reinterpret_cast<console::Mouse&>(MouseState[0]), MouseStateV2, MouseStateV3);
        horizontal = vertical = 0;
        reverseRadio = aiming = false;
        if (!ready || *reinterpret_cast<uint8_t*>(pad + 0x5D) || *reinterpret_cast<uint16_t*>(pad + 0x52))
            return;

        auto& current = *reinterpret_cast<State*>(pad);
        const auto raw = current;
        const auto player = *reinterpret_cast<uintptr_t*>(0x510380);
        const bool driving = *reinterpret_cast<uint8_t*>(player + 0x358) != 0;
        const auto cam = *reinterpret_cast<uint8_t*>(0x4E3694);
        const auto mode = *reinterpret_cast<int16_t*>(0x4E2EC0 + cam * 0x29C);
        sniper = mode == 7;
        inVehicle = driving;
        if (pc && input.touched())
            keyboard = true;
        else if (!pc || Stick(raw.lx) || Stick(raw.ly) || Stick(raw.rx) || Stick(raw.ry) ||
                 raw.l1 || raw.r1 || raw.l2 || raw.r2 || raw.triangle || raw.cross || raw.square || raw.circle)
            keyboard = false;
        if (modern)
        {
            if (driving)
            {
                current.cross = raw.r2;
                current.square = raw.l2;
                current.r2 = raw.r1;
                current.l2 = raw.l1;
                current.r1 = raw.cross;
                current.l1 = raw.square;
            }
            else
            {
                current.r1 = raw.l2;
                current.circle = raw.r2;
                current.l2 = raw.l1;
                current.r2 = raw.r1;
                current.l1 = raw.circle;
            }
            if (mode == 3 || mode == 4 || mode == 18 || mode == 22)
                current.rx = current.ry = 0;
            const float step = *reinterpret_cast<float*>(0x4169BC) * padSpeed * 0.032f;
            horizontal = Stick(raw.rx) * step;
            vertical = Stick(raw.ry) * step * (invertPad ? -1.0f : 1.0f);
        }
        // The native aim button also controls the scoped and first-person weapons.
        const unsigned slotIndex = *reinterpret_cast<uint8_t*>(player + 0x4B4);
        const int weapon = slotIndex < 13 ? *reinterpret_cast<int*>(player + 0x3AC + slotIndex * 20) : -1;
        aiming = !driving && weapon >= 2 && weapon <= 6 &&
            ((modern && raw.l2) || (pc && Held(Action::Aim)));
        // Keep rifles on the third-person FireInstantHit path. R1 would
        // enter the original first-person view before the follow camera runs.
        if (aiming && weapon >= 5)
            current.r1 = 0;
        if (!pc)
            return;

        horizontal += input.mouse.x * sensitivity;
        vertical += input.mouse.y * sensitivity * (invertMouse ? -1.0f : 1.0f);
        auto button = [](int16_t& field, Action action)
        {
            if (Held(action))
                field = 255;
        };
        auto axis = [](int16_t& field, Action negative, Action positive, int range = 127)
        {
            int value = bindings.axis(input, negative, positive, range);
            if (value)
                field = int16_t(value);
        };
        button(current.triangle, Action::EnterVehicle);
        button(current.select, Action::Camera);
        if (driving)
        {
            button(current.cross, Action::Accelerate);
            button(current.square, Action::Brake);
            button(current.r1, Action::Handbrake);
            button(current.circle, Action::VehicleFire);
            button(current.l3, Action::Horn);
            button(current.r3, Action::Mission);
            button(current.l1, Action::NextRadio);
            reverseRadio = bindings.pressed(input, Action::PrevRadio);
            button(current.l2, Action::LookLeft);
            button(current.r2, Action::LookRight);
            axis(current.lx, Action::SteerLeft, Action::SteerRight);
            axis(current.ly, Action::LeanForward, Action::LeanBack);
            axis(current.rx, Action::TurretLeft, Action::TurretRight);
            axis(current.ry, Action::TurretUp, Action::TurretDown);
        }
        else
        {
            const int speed = Held(Action::Walk) ? 48 : 127;
            axis(current.lx, Action::Left, Action::Right, speed);
            axis(current.ly, Action::Forward, Action::Backward, speed);
            button(current.cross, sniper ? Action::ZoomOut : Action::Sprint);
            button(current.square, sniper ? Action::ZoomIn : Action::Jump);
            button(current.circle, Action::Attack);
            if (!aiming || weapon < 5)
                button(current.r1, Action::Aim);
            if (!sniper)
            {
                button(current.r2, Action::NextWeapon);
                button(current.l2, Action::PrevWeapon);
            }
        }
        if (Held(Action::LookBehind))
        {
            if (driving)
                current.l2 = current.r2 = 255;
            else
                current.r3 = 255;
        }
    }
}
