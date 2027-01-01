#pragma once
#include "Shared/Console/StoriesBindings.hpp"
#include "Shared/Console/VehicleCameraHold.hpp"
#include <algorithm>
#include <utility>

extern "C"
{
    char KeyboardState[StateNum][StateSize] = { { 1 } };
    CMouseControllerState MouseState[StateNum] = { { 1 } };
    console::MouseMotion MouseStateV2{};
    console::MouseTransitions MouseStateV3{};
}

namespace sa::controls
{
    using namespace console::stories;

    struct Controller
    {
        int16_t lx, ly, rx, ry;
        int16_t l1, l2, r1, r2;
        int16_t up, down, left, right;
        int16_t start, select, square, triangle, cross, circle, l3, r3;
    };
    static_assert(sizeof(Controller) == 40);

    inline console::Input input;
    inline Bindings bindings;
    inline console::ps2settings::Value keys[ActionCount]{};
    inline console::ps2settings::LiveValues liveKeys{ keys };
    inline Capture capture;
    inline pcsx2::GameFunction<void()> updatePads;
    inline pcsx2::GameCallback<void()> padHook;
    inline pcsx2::GameFunction<uintptr_t(int, int)> findVehicle;
    inline bool modern{}, keyboard{}, invert{};
    inline bool aircraftNow{}, drivingNow{}, passengerNow{}, usingKeys{};
    inline bool holdVehicle{}, mouseMoved{};
    inline console::VehicleCameraHold hold;
    inline console::VehicleCameraHold mouseHold;
    inline SafetyMipsMid swing;
    inline SafetyMipsMid layout;
    inline float sensitivity{ 1.0f };
    inline float stickSpeed{ 1.0f };
    inline bool stickInvert{};

    inline bool controllerDiagram{}, vehicleDiagram{};
    inline bool dancing{};

    using Print = void(const char*, float, float);
    inline pcsx2::GameFunction<Print> printBehind;
    inline pcsx2::GameCallback<Print> behindHook;

    inline void PrintBehind(const char* label, float x, float y)
    {
        // The line across the original shoulder pair is for L2 + R2.
        if (!modern)
            printBehind(label, x, y);
    }

    inline void ControllerLayout(SafetyMipsContext& registers)
    {
        // The native diagram cycles through four eight-byte GXT keys per
        // button. Swap entire rows on the first iteration of the draw loop.
        if (registers.s0)
            return;
        controllerDiagram = true;
        using Labels = char[4][8];
        auto* rows = reinterpret_cast<Labels*>(registers.sp + 0xF0);
        const bool foot = *reinterpret_cast<const uint8_t*>(registers.s1 + 0x35);
        vehicleDiagram = !foot;
        if (foot)
        {
            // The disc diagram has zoom in/out reversed. L2 narrows the
            // field of view, as described in the sniper tutorial.
            std::swap(rows[0][1], rows[9][1]);
            std::swap(rows[0][3], rows[9][3]);
            if (!modern)
                return;
            std::swap(rows[0], rows[10]);
            std::swap(rows[10], rows[1]);
            std::swap(rows[1], rows[9]);
            std::swap(rows[15], rows[9]);
        }
        else if (modern)
        {
            std::swap(rows[0], rows[13]); // L2 and Square
            std::swap(rows[9], rows[16]);
            std::swap(rows[15], rows[16]);

            // The second phase labels aircraft yaw. The third is a
            // separate aircraft action on the triggers.
            std::swap(rows[13][1], rows[1][1]);
            std::swap(rows[15][1], rows[10][1]);
            // D-pad right keeps Trip Skip alongside next station.
            // D-pad up takes the R3 actions and R3 looks behind.
            std::memcpy(rows[4][1], rows[5][0], 8);
            std::memcpy(rows[5], rows[12], sizeof(Labels));
            std::memcpy(rows[6][0], rows[1][0], 8);
            std::memset(rows[12], 0, sizeof(Labels));
            std::memcpy(rows[12][0], rows[18][0], 8);
        }
    }

    inline void VehicleSwing(SafetyMipsContext& registers)
    {
        // The vehicle camera adds the stick turn (f31) to its return speed (f22).
        if (!holdVehicle && !keyboard)
        {
            hold.Clear();
            mouseHold.Clear();
            return;
        }
        const auto now = *reinterpret_cast<const uint32_t*>(0x66C194);
        const bool turn = float(registers.f31) != 0.0f;
        if (turn && !holdVehicle)
            hold.Clear();
        if (hold.Update(now, mouseMoved || (holdVehicle && turn), 2000))
            registers.f22 = 0.0f;

        // The follow camera adds a separate pitch correction as the
        // vehicle accelerates. Keep the mouse angle until stick input
        // or the end of the hold, while retaining the collision limits.
        const auto& pad = *reinterpret_cast<const Controller*>(0x7016C0);
        if (!keyboard || pad.rx || pad.ry)
            mouseHold.Clear();
        else if (mouseHold.Update(now, mouseMoved, 2000))
        {
            const auto cam = uintptr_t(registers.s4);
            registers.f21 = *reinterpret_cast<const float*>(cam + 0xAC);
            registers.f25 = 0.0f;
            registers.f30 = 0.0f;
            *reinterpret_cast<float*>(cam + 0xB0) = 0.0f;
            *reinterpret_cast<float*>(cam + 0xC0) = 0.0f;
        }
    }

    inline void DefaultKeys()
    {
        bindings.Reset();
        for (unsigned i = 0; i < ActionCount; ++i)
        {
            keys[i].section = "BINDINGS";
            keys[i].key = actions[i].ini;
            bindings.format(Action(i), keys[i].value);
        }
    }

    inline void ApplyKeys()
    {
        for (unsigned i = 0; i < ActionCount; ++i)
            bindings.parse(Action(i), keys[i].value);
        bindings.dirty = 0;
    }

    template<size_t Count>
    inline void LoadSettings(console::ps2settings::Value (&settings)[Count])
    {
        // The 64-entry seed fits the menu and bindings. Read the editor-only
        // language separately. It defaults to auto when absent.
        DefaultKeys();
        constexpr size_t menuCount = Count - 1;
        static console::ps2settings::Value startup[menuCount + ActionCount];
        std::memcpy(startup, settings, menuCount * sizeof(*settings));
        std::memcpy(startup + menuCount, keys, sizeof(keys));
        console::ps2settings::load(startup);
        std::memcpy(settings, startup, menuCount * sizeof(*settings));
        std::memcpy(keys, startup + menuCount, sizeof(keys));
        console::ps2settings::Value language[] = { settings[menuCount] };
        if (console::ps2settings::read(language))
            settings[menuCount] = language[0];
        ApplyKeys();
    }

    inline bool SaveKeys()
    {
        static PCSX2FIniRequest request;
        request.size = sizeof(request);
        request.version = 1;
        request.operation = PCSX2F_SETTINGS_WRITE;
        request.count = 0;
        uint64_t pending = bindings.dirty;
        for (unsigned i = 0; i < ActionCount; ++i)
        {
            if (!(pending & (1ull << i)))
                continue;
            auto& entry = request.entries[request.count++];
            std::strcpy(entry.section, "BINDINGS");
            std::strcpy(entry.key, actions[i].ini);
            bindings.format(Action(i), entry.value);
            pending &= ~(1ull << i);
            if (!pending || request.count == PCSX2F_SETTINGS_MAX_ENTRIES)
            {
                if (console::ps2settings::request(request) != PCSX2F_SETTINGS_OK)
                {
                    DefaultKeys();
                    console::ps2settings::read(keys);
                    ApplyKeys();
                    return false;
                }
                request.count = 0;
            }
        }
        bindings.dirty = 0;
        return true;
    }

    inline bool Aircraft(uintptr_t vehicle)
    {
        if (!vehicle)
            return false;
        const auto type = *reinterpret_cast<const int*>(vehicle + 0x5D0);
        return type == 3 || type == 4;
    }

    inline bool Passenger(uintptr_t vehicle, uintptr_t player)
    {
        return vehicle && *reinterpret_cast<const uintptr_t*>(vehicle + 0x468) != player;
    }

    inline void Modern(Controller& pad, uintptr_t vehicle, bool passenger)
    {
        const auto inputPad = pad;
        if (vehicle)
        {
            const bool flying = Aircraft(vehicle);
            pad.cross = passenger ? 0 : inputPad.r2;
            pad.square = passenger ? 0 : inputPad.l2;
            pad.circle = passenger ? std::max(inputPad.cross, inputPad.r2) : inputPad.cross;
            pad.l2 = flying ? inputPad.l1 : std::max(inputPad.square, inputPad.r3);
            pad.r2 = flying ? inputPad.r1 : std::max(inputPad.circle, inputPad.r3);
            pad.l1 = flying ? inputPad.left : std::max(inputPad.left, inputPad.l1);
            pad.r1 = flying ? 0 : inputPad.r1;
            pad.r3 = inputPad.up;
            pad.up = inputPad.right;
        }
        else
        {
            // SA on PS2 uses both weapon selectors for optical zoom.
            // Keep the previous selector on Circle alongside RT fire.
            pad.r1 = inputPad.l2;
            pad.circle = inputPad.r2;
            pad.r2 = inputPad.l1;
            pad.l2 = inputPad.circle;
            pad.l1 = std::max(inputPad.r1, inputPad.left);
        }
    }

    inline char ModernPrompt(char token, bool driving)
    {
        // GXT encodes each controller glyph as a case-sensitive three-byte token.
        if (driving)
        {
            switch (token)
            {
            case 'x': case 'X': return 'V';
            case 'o': case 'O': return passengerNow ? 'V' : 'X';
            case 'V': return aircraftNow ? 'J' : 'O';
            case 'C': return 'u';
            case 'u': return '>';
            case 'q': case 'Q': return 'M';
            case 'M': return aircraftNow ? 'K' : 'Q';
            }
        }
        else
        {
            switch (token)
            {
            case 'o': case 'O': return 'V';
            case 'V': return 'K';
            case 'K': case 'k': return 'J';
            case 'M': return 'O';
            case 'J': return 'M';
            }
        }
        return token;
    }

    struct Point
    {
        float x, y, z;
    };

    inline void RotateHistory(uintptr_t cam, int count, float horizontal, float vertical)
    {
        // Follow cameras derive their next angles from the previous eye positions.
        // Rotate those positions about the same target to avoid a spring back.
        const auto& target = *reinterpret_cast<const Point*>(cam + 0x13C);
        auto* history = reinterpret_cast<Point*>(cam + 0x1CC);
        const float sy = std::sin(horizontal), cy = std::cos(horizontal);
        const float sp = std::sin(vertical), cp = std::cos(vertical);
        for (int i = 0; i < count; ++i)
        {
            auto& point = history[i];
            const float x = point.x - target.x;
            const float y = point.y - target.y;
            const float z = point.z - target.z;
            const float radius = std::sqrt(x * x + y * y);
            if (radius < 0.001f || radius > 100.0f)
                continue;
            const float scale = cp + z * sp / radius;
            point.x = target.x + (x * cy - y * sy) * scale;
            point.y = target.y + (x * sy + y * cy) * scale;
            point.z = target.z + z * cp - radius * sp;
        }
    }

    inline void MouseLook()
    {
        if (!input.mouse.x && !input.mouse.y)
            return;
        const auto active = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
        const auto cam = 0x6FF210 + 568 * active;
        const auto mode = *reinterpret_cast<const int16_t*>(cam);
        const bool vehicle = mode == 18 || mode == 22;
        const bool follow = mode == 4 || vehicle;
        if (!follow && mode != 7 && mode != 8 && mode != 46 && mode != 51 && mode != 53)
            return;
        auto& pitch = *reinterpret_cast<float*>(cam + 0xA0);
        auto& yaw = *reinterpret_cast<float*>(cam + 0xB0);
        const float horizontal = -float(input.mouse.x) * sensitivity * 0.002f;
        mouseMoved = vehicle;
        const float nextPitch = input.mouse.y ? console::bounded(pitch + input.mouse.y * sensitivity *
            (invert ? 0.002f : -0.002f), -1.3f, 1.1f, pitch) : pitch;
        if (follow)
            RotateHistory(cam, vehicle ? 3 : 2, horizontal, nextPitch - pitch);
        if (input.mouse.x)
        {
            yaw = std::remainder(yaw + horizontal, 6.283185307f);
            *reinterpret_cast<float*>(cam + 0xB4) = 0.0f;
        }
        if (input.mouse.y)
        {
            pitch = nextPitch;
            *reinterpret_cast<float*>(cam + 0xA4) = 0.0f;
        }
    }

    inline void Keys(Controller& pad, bool menu, bool driving)
    {
        const auto held = [](Action action) { return bindings.held(input, action) || bindings.pressed(input, action); };
        const auto press = [](int16_t& button, bool down) { if (down) button = 255; };
        const auto axis = [](int16_t& stick, Action negative, Action positive, int range = 127)
        {
            const int value = bindings.axis(input, negative, positive, range);
            if (value) stick = int16_t(value);
        };

        press(pad.start, held(Pause));
        press(pad.cross, input.held(code::enter));
        press(pad.up, input.held(code::up));
        press(pad.down, input.held(code::down));
        press(pad.left, input.held(code::left));
        press(pad.right, input.held(code::right));
        if (menu)
        {
            press(pad.triangle, input.held(code::back));
            return;
        }

        press(pad.triangle, held(EnterVehicle));
        press(pad.select, held(Camera));
        if (driving)
        {
            axis(pad.lx, SteerLeft, SteerRight);
            axis(pad.ly, LeanForward, LeanBack);
            axis(pad.rx, TurretLeft, TurretRight);
            axis(pad.ry, TurretUp, TurretDown);
            press(pad.cross, held(Accelerate));
            press(pad.square, held(Brake));
            press(pad.r1, held(Handbrake));
            press(pad.l3, held(Horn));
            press(pad.l1, held(VehicleFire));
            press(pad.l2, held(LookLeft) || held(LookBehind));
            press(pad.r2, held(LookRight) || held(LookBehind));
            press(pad.up, held(NextRadio));
            press(pad.down, held(PrevRadio));
            press(pad.r3, held(Mission));
        }
        else
        {
            const int speed = held(Walk) ? 64 : 127;
            axis(pad.lx, Left, Right, speed);
            axis(pad.ly, Forward, Backward, speed);
            press(pad.cross, held(Sprint));
            press(pad.square, held(Jump));
            press(pad.circle, held(Attack));
            const bool aiming = held(Aim);
            press(pad.r1, aiming);
            // The game checks this flag both before acquiring a target and
            // while tracking one. Keep pad lock-on in the shared camera.
            if (aiming && !*reinterpret_cast<const uintptr_t*>(0x70A31C))
                *reinterpret_cast<uint8_t*>(0x66BD88) = 1;
            press(pad.l1, held(Phone));
            press(pad.l3, held(Crouch));
            press(pad.r3, held(LookBehind));
            const auto active = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
            const auto mode = *reinterpret_cast<const int16_t*>(0x6FF210 + 568 * active);
            const bool scope = mode == 7 || mode == 46;
            press(pad.l2, held(scope ? ZoomIn : held(Aim) ? PrevTarget : PrevWeapon));
            press(pad.r2, held(scope ? ZoomOut : held(Aim) ? NextTarget : NextWeapon));
        }
        MouseLook();
    }

    inline bool PadActive(const Controller& pad)
    {
        const auto* buttons = reinterpret_cast<const int16_t*>(&pad);
        for (int i = 0; i < 20; ++i)
        {
            if (i < 4 ? std::abs(int(buttons[i])) > 30 : buttons[i] != 0)
                return true;
        }
        return false;
    }

    inline void HornHistory(bool keyboardHorn)
    {
        // The siren reads this ring directly, before GetHorn is queried.
        // A release tests samples -1 and -4. The horn needs three presses.
        auto* history = reinterpret_cast<uint8_t*>(0x701731);
        const unsigned current = history[5];
        if (current >= 5)
            return;
        if (keyboardHorn && !*reinterpret_cast<const uint16_t*>(0x70172E))
            history[current] = 1;
        static float held{};
        const bool down = history[current] != 0;
        const bool sixty = *reinterpret_cast<const uint8_t*>(0x66804C) == 1;
        const float step = console::bounded(*reinterpret_cast<const float*>(0x66C1B4) * 0.6f, 0.0f, 1.0f, 1.0f);
        const float previous = held;
        held = down ? previous + (sixty ? step : 1.0f) : 0.0f;
        if (sixty)
        {
            history[(current + 4) % 5] = previous > 0.0f;
            history[(current + 3) % 5] = held >= 2.5f;
            history[(current + 1) % 5] = previous >= 3.5f;
        }
    }

    inline void Update()
    {
        mouseMoved = false;
        // The console initialises mouse mode to zero. Release it even if
        // the menu opens or keyboard controls are disabled while aiming.
        *reinterpret_cast<uint8_t*>(0x66BD88) = 0;
        updatePads();
#ifdef WFP_CONSOLE_DEBUG
        sa::debug::Sample();
        if (emu_debug::receiver.current.flags & emu_debug::Block)
            return;
#endif
        const bool menu = *reinterpret_cast<const uint8_t*>(0x700508) != 0;
        const bool cinematic = *reinterpret_cast<const uint8_t*>(0x6FF0CD) != 0;
        sa::cheats::Update(!menu && !cinematic);
        auto& pad = *reinterpret_cast<Controller*>(0x7016C0);
        if (!menu && !cinematic && (stickSpeed != 1.0f || stickInvert))
        {
            const auto index = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
            const auto mode = *reinterpret_cast<const int16_t*>(0x6FF210 + 568 * index);
            if (mode == 4 || mode == 18 || mode == 22 || mode == 7 || mode == 8 || mode == 46 || mode == 51 || mode == 53)
            {
                pad.rx = int16_t(console::bounded(pad.rx * stickSpeed, -128.0f, 127.0f, 0.0f));
                pad.ry = int16_t(console::bounded(pad.ry * (stickInvert ? -stickSpeed : stickSpeed), -128.0f, 127.0f, 0.0f));
            }
        }
        if (!keyboard && !modern && !menu && !sa::radio::scripted)
        {
            HornHistory(false);
            return;
        }
        if (PadActive(pad))
            usingKeys = false;
        // FindPlayerPed indexes 444-byte player records. Co-op shares the
        // camera but has a second pad and independent on-foot/vehicle state.
        if (!menu && !cinematic && *reinterpret_cast<const uintptr_t*>(0x70A31C))
        {
            auto& second = *reinterpret_cast<Controller*>(0x701754);
            if (PadActive(second))
                usingKeys = false;
            if (modern)
            {
                const auto other = findVehicle(1, 0);
                Modern(second, other, Passenger(other, *reinterpret_cast<const uintptr_t*>(0x70A31C)));
            }
        }
        const auto vehicle = !menu && !cinematic ? findVehicle(0, 0) : 0;
        const bool driving = vehicle != 0;
        aircraftNow = Aircraft(vehicle);
        passengerNow = Passenger(vehicle, *reinterpret_cast<const uintptr_t*>(0x70A160));
        drivingNow = driving;
        // The dance script draws its own four face buttons and tests
        // those exact buttons with opcode 00E1, including Circle.
        if (modern && !menu && !cinematic && !dancing)
            Modern(pad, vehicle, passengerNow);
        if (keyboard || menu)
        {
            input.sample(KeyboardState[0], reinterpret_cast<console::Mouse&>(MouseState[0]), MouseStateV2, MouseStateV3);
            if (keyboard && input.touched())
                usingKeys = true;
            if (!capture.active() && liveKeys.update(*reinterpret_cast<const uint32_t*>(0x66C19C)))
            {
                for (unsigned i = 0; i < ActionCount; ++i)
                    bindings.parse(Action(i), keys[i].value);
            }
            if (keyboard && !capture.active())
                Keys(pad, menu || cinematic, driving);
        }
        HornHistory(keyboard && driving && !capture.active() &&
            (bindings.held(input, Horn) || bindings.pressed(input, Horn)));
        if (driving && (pad.up || pad.down))
            sa::radio::scripted = false;
    }
}
