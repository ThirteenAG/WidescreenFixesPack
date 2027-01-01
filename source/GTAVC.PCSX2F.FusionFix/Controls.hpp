#pragma once
#include "Shared/Console/StoriesBindings.hpp"

extern "C"
{
    char KeyboardState[StateNum][StateSize] = { { 1 } };
    CMouseControllerState MouseState[StateNum] = { { 1 } };
    console::MouseMotion MouseStateV2{};
    console::MouseTransitions MouseStateV3{};
}

namespace vc
{
    struct Controller
    {
        int16_t leftX, leftY, rightX, rightY;
        int16_t l1, l2, r1, r2;
        int16_t up, down, left, right;
        int16_t start, select, square, triangle, cross, circle, l3, r3;
    };
    static_assert(sizeof(Controller) == 40 && offsetof(Controller, cross) == 0x20);
    static_assert(sizeof(CMouseControllerState) == sizeof(console::Mouse));

    console::Input input;
    console::stories::Bindings bindings;
    constexpr unsigned bindingCount = console::stories::ActionCount;
    pcsx2::GameFunction<uintptr_t()> vehicle;
    bool modern, keyboard, lastKeyboard, reverseRadio;
    int16_t turretX, turretY;

    template<bool Read>
    void Bindings(console::ps2settings::Value* values)
    {
        using namespace console::stories;
        if constexpr (!Read)
            bindings.Reset();
        for (unsigned i = 0; i < ActionCount; ++i)
        {
            auto& value = *values++;
            if constexpr (Read)
                bindings.parse(Action(i), value.value);
            else
            {
                value.section = "BINDINGS";
                value.key = actions[i].ini;
                bindings.format(Action(i), value.value);
            }
        }
        bindings.dirty = 0;
    }

    void Controls(bool ready, bool menu)
    {
        using namespace console::stories;
        auto& current = *reinterpret_cast<Controller*>(pad);
        reverseRadio = false;
        turretX = turretY = 0;
        const bool driving = ready && vehicle();
        if (modern && ready && !*reinterpret_cast<const uint16_t*>(pad + 0x6A))
        {
            auto exchange = [](int16_t& a, int16_t& b)
            {
                const auto old = a;
                a = b;
                b = old;
            };
            if (driving)
            {
                exchange(current.cross, current.r2);
                exchange(current.square, current.l2);
            }
            else
            {
                exchange(current.r1, current.l2);
                exchange(current.circle, current.r2);
            }
        }
        if (!keyboard)
        {
            lastKeyboard = false;
            return;
        }
        if (std::abs(current.leftX) > 24 || std::abs(current.leftY) > 24 ||
            std::abs(current.rightX) > 24 || std::abs(current.rightY) > 24 ||
            current.cross || current.square || current.triangle || current.circle || current.l1 ||
            current.l2 || current.r1 || current.r2 || current.up || current.down || current.left ||
            current.right || current.start || current.select || current.l3 || current.r3)
            lastKeyboard = false;

        input.sample(KeyboardState[0], reinterpret_cast<console::Mouse&>(MouseState[0]), MouseStateV2, MouseStateV3);
        if (input.touched())
            lastKeyboard = true;
        auto held = [](Action action) { return bindings.held(input, action); };
        auto press = [](int16_t& button, bool down)
        {
            if (down)
                button = 255;
        };
        auto axis = [&](int16_t& value, Action negative, Action positive, int speed = 127)
        {
            const int direction = int(held(positive)) - int(held(negative));
            if (direction)
                value = int16_t(direction * speed);
        };
        press(current.start, held(Pause));
        if (!ready)
        {
            press(current.cross, input.held(code::enter));
            if (menu)
            {
                press(current.triangle, input.held(code::back));
                press(current.up, input.held(code::up));
                press(current.down, input.held(code::down));
                press(current.left, input.held(code::left));
                press(current.right, input.held(code::right));
            }
            return;
        }
        press(current.triangle, held(EnterVehicle));
        press(current.select, held(Camera));
        if (driving)
        {
            axis(current.leftX, SteerLeft, SteerRight);
            axis(current.leftY, LeanForward, LeanBack);
            axis(turretX, TurretLeft, TurretRight);
            axis(turretY, TurretUp, TurretDown);
            press(current.cross, held(Accelerate));
            press(current.square, held(Brake));
            press(current.r1, held(Handbrake));
            press(current.circle, held(VehicleFire));
            press(current.l3, held(Horn));
            press(current.r3, held(Mission));
            reverseRadio = bindings.pressed(input, PrevRadio);
            press(current.l1, held(NextRadio) || reverseRadio);
            press(current.l2, held(LookLeft) || held(LookBehind));
            press(current.r2, held(LookRight) || held(LookBehind));
        }
        else
        {
            const int speed = held(Walk) ? 48 : 127;
            axis(current.leftX, Left, Right, speed);
            axis(current.leftY, Forward, Backward, speed);
            const auto cam = *reinterpret_cast<const uint8_t*>(0x5BAF7E);
            const auto mode = *reinterpret_cast<const uint16_t*>(0x5BB0AC + cam * 0x1CC);
            const bool zoom = mode == 7 || mode == 46;
            press(current.cross, held(zoom ? ZoomOut : Sprint));
            press(current.square, held(zoom ? ZoomIn : Jump));
            press(current.l3, held(Crouch));
            press(current.circle, held(Attack));
            press(current.r1, held(Aim));
            press(current.l1, held(Phone));
            if (!zoom)
            {
                press(current.l2, held(current.r1 ? PrevTarget : PrevWeapon) || held(LookBehind));
                press(current.r2, held(current.r1 ? NextTarget : NextWeapon) || held(LookBehind));
            }
        }
    }
}
