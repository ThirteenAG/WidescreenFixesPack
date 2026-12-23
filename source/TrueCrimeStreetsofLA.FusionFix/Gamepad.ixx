module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include <cmath>

export module Gamepad;

import ComVars;
import DeveloperOverlay;
import Window;
import FreeCamera;
import Cinema;
import Prompts;

// The PC game builds a console controller state from keyboard and mouse once per update: action flags (held, newly
// pressed), menu buttons and four stick axes. It never reads a gamepad during play, so an XInput pad is added to the
// same state, with a console-style layout.
export namespace TrueCrimeGamepad
{
    struct State
    {
        uint32_t unknown;
        uint32_t held;          // action flags
        uint32_t menu;          // 0x100 confirm, 0x200 back, 0x20 map and pause menu, 0x10 start (skips scenes)
        uint32_t pressed;       // held flags new this update
        int32_t cameraX;        // read as a signed byte, negative turns right
        int32_t cameraY;        // read as a signed byte: aim in guns mode, zoom otherwise; stored inverted
        int32_t moveX;          // keyboard +-125
        int32_t moveY;          // stored inverted (up is negative)
    };

    namespace Flag
    {
        constexpr uint32_t Jump = 0x11, Kick = 0x402, Punch = 0x804, Grab = 0x48, Frisk = 0x40, Arrest = 0x80;
        constexpr uint32_t Block = 0x20, FlashBadge = 0x200, Cover = 0x4000, Reload = 0x2000, Fire = 0x1000;
        constexpr uint32_t WarningShot = 0x8000100, Commandeer = 0x8000, CenterCamera = 0x10000;
        constexpr uint32_t NormalMode = 0x20000, FightMode = 0x40000, GunMode = 0x80000;
        constexpr uint32_t Accelerate = 0x100000, Brake = 0x200000, Handbrake = 0x400000, Horn = 0x800000, Siren = 0x1000000;
        constexpr uint32_t CarCamera = 0x2000000, RearView = 0x4000000, SkipTrack = 0x10000000;
    }

    inline SafetyHookInline UpdateHook;
    inline PadInput::ActivePad Controller;
    inline std::atomic_bool PadSettingsPending{ false };
    inline float LeftDeadZone = 0.24f, RightDeadZone = 0.27f, CameraSpeed = 1.0f;
    inline bool InvertCameraY = false;

    inline void UpdatePadSettings()
    {
        const auto deadzone = [](std::string_view id, float fallback)
        {
            const auto value = ReadNumericSetting(id, fallback);
            return std::isfinite(value) ? std::clamp(value, 0.0f, 0.5f) : fallback;
        };
        LeftDeadZone = deadzone("GAMEPAD.LeftStickDeadzone", 0.24f);
        RightDeadZone = deadzone("GAMEPAD.RightStickDeadzone", 0.27f);
        const auto speed = ReadNumericSetting("MAIN.GamepadCameraSpeed", 1.0f);
        CameraSpeed = std::isfinite(speed) ? std::clamp(speed, 0.1f, 3.0f) : 1.0f;
        InvertCameraY = FixSettings().Get("MAIN.InvertGamepadY") == "1";
    }

    // Stick to the game's range with a radial dead zone
    inline std::pair<int, int> Stick(SHORT x, SHORT y, float deadZone, int range)
    {
        const float fx = float(x) / 32767.0f, fy = float(y) / 32767.0f;
        const float length = std::sqrt(fx * fx + fy * fy);
        if (length <= deadZone)
            return { 0, 0 };
        const float scale = std::min(1.0f, (length - deadZone) / (1.0f - deadZone)) / length;
        return { int(std::lround(fx * scale * range)), int(std::lround(fy * scale * range)) };
    }

    inline void Merge(State& state, uint32_t previous)
    {
        TrueCrimeFreeCamera::StickAimX.store(0, std::memory_order_relaxed);
        TrueCrimeFreeCamera::StickAimY.store(0, std::memory_order_relaxed);
        TrueCrimeFreeCamera::StickTurnX.store(0.0f, std::memory_order_relaxed);
        TrueCrimeFreeCamera::StickTurnY.store(0.0f, std::memory_order_relaxed);
        const auto window = TrueCrimeWindow::Window.load();
        if (TrueCrimeOverlay::BlocksInput() || (window && GetForegroundWindow() != window))
        {
            Controller.Reset();
            return;
        }
        XINPUT_STATE pad{};
        if (!Controller.Read(pad, int(LeftDeadZone * 32767.0f), int(RightDeadZone * 32767.0f)))
            return;
        const auto& g = pad.Gamepad;
        const auto down = [&](WORD button) { return (g.wButtons & button) != 0; };
        {
            // New controller input makes the hints name its buttons
            static XINPUT_GAMEPAD last{};
            const auto outside = [](SHORT x, SHORT y, float deadZone)
            {
                const float fx = float(x) / 32767.0f, fy = float(y) / 32767.0f;
                return fx * fx + fy * fy > deadZone * deadZone;
            };
            const auto pulled = [](BYTE trigger) { return trigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD; };
            if ((g.wButtons & ~last.wButtons) || (pulled(g.bLeftTrigger) && !pulled(last.bLeftTrigger)) ||
                (pulled(g.bRightTrigger) && !pulled(last.bRightTrigger)) ||
                (outside(g.sThumbLX, g.sThumbLY, LeftDeadZone) && !outside(last.sThumbLX, last.sThumbLY, LeftDeadZone)) ||
                (outside(g.sThumbRX, g.sThumbRY, RightDeadZone) && !outside(last.sThumbRX, last.sThumbRY, RightDeadZone)))
                TrueCrimePrompts::PadActive.store(true, std::memory_order_relaxed);
            last = g;
        }
        const bool lt = g.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
        const bool rt = g.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
        auto [moveX, moveY] = Stick(g.sThumbLX, g.sThumbLY, LeftDeadZone, 125);
        auto [cameraX, cameraY] = Stick(g.sThumbRX, g.sThumbRY, RightDeadZone, 127);
        cameraX = -std::clamp(int(std::lround(cameraX * CameraSpeed)), -127, 127);
        cameraY = std::clamp(int(std::lround(cameraY * CameraSpeed)), -127, 127);
        // Up aims up in guns mode and moves the camera closer in the others
        if (TrueCrimeFreeCamera::PlayerMode() != 2)
            cameraY = -cameraY;
        if (InvertCameraY)
            cameraY = -cameraY;
        const bool aiming = TrueCrimeFreeCamera::IsPrecisionAiming(PlayerObject.get());
        if (aiming)
        {
            // The right stick aims, one degree an update at full tilt. The car cubes its axes: 704 is one degree there, and
            // the cube has to fit an int.
            const bool car = TrueCrimeFreeCamera::PlayerMode() == 5;
            const auto [x, y] = Stick(g.sThumbRX, g.sThumbRY, RightDeadZone, car ? 704 : 1024);
            const int limit = car ? 1024 : 3072;
            const auto aim = [limit](int value) { return std::clamp(int(std::lround(value * CameraSpeed)), -limit, limit); };
            TrueCrimeFreeCamera::StickAimX.store(aim(x), std::memory_order_relaxed);
            TrueCrimeFreeCamera::StickAimY.store(aim(InvertCameraY ? y : -y), std::memory_order_relaxed);
            cameraX = cameraY = 0;
        }
        uint32_t held = 0, menu = 0;
        if (GameMode >= 2)
        {
            // Menus: d-pad or left stick to move, A confirm, B back
            if (down(XINPUT_GAMEPAD_DPAD_UP)) moveY = 125;
            if (down(XINPUT_GAMEPAD_DPAD_DOWN)) moveY = -125;
            if (down(XINPUT_GAMEPAD_DPAD_LEFT)) moveX = -125;
            if (down(XINPUT_GAMEPAD_DPAD_RIGHT)) moveX = 125;
            if (down(XINPUT_GAMEPAD_A)) menu |= 0x100;
            if (down(XINPUT_GAMEPAD_B)) menu |= 0x220;
            if (down(XINPUT_GAMEPAD_START)) menu |= 0x10;
        }
        else if (PlayerObject.get() && PlayerObject.get()[9] == 5)
        {
            // Driving: right trigger accelerates, left trigger brakes and reverses
            if (rt || lt)
                moveY = int(std::lround((float(g.bRightTrigger) - float(g.bLeftTrigger)) / 255.0f * 125.0f));
            // The car reads the pedals as flags, with the stick for their strength
            if (moveY > 30) held |= Flag::Accelerate;
            if (moveY < -30) held |= Flag::Brake;
            if (down(XINPUT_GAMEPAD_A)) held |= Flag::Handbrake;
            if (down(XINPUT_GAMEPAD_B)) held |= Flag::Horn;
            if (down(XINPUT_GAMEPAD_X)) held |= Flag::Siren;
            if (down(XINPUT_GAMEPAD_Y)) held |= Flag::Commandeer;
            if (down(XINPUT_GAMEPAD_RIGHT_SHOULDER)) held |= Flag::Fire;
            if (down(XINPUT_GAMEPAD_LEFT_SHOULDER)) held |= Flag::RearView;
            if (down(XINPUT_GAMEPAD_RIGHT_THUMB)) held |= Flag::CarCamera;
            if (down(XINPUT_GAMEPAD_DPAD_RIGHT)) held |= Flag::SkipTrack;
            if (down(XINPUT_GAMEPAD_DPAD_UP)) held |= Flag::FlashBadge;
            // The right stick turns the camera around the car. The game switches locked targets with its camera axis and
            // keeps a lock after the shots, so that has its own buttons.
            const auto [x, y] = Stick(g.sThumbRX, g.sThumbRY, RightDeadZone, 1024);
            TrueCrimeFreeCamera::StickTurnX.store(float(x) / 1024.0f * CameraSpeed, std::memory_order_relaxed);
            TrueCrimeFreeCamera::StickTurnY.store(float(InvertCameraY ? y : -y) / 1024.0f * CameraSpeed, std::memory_order_relaxed);
            cameraX = cameraY = 0;
            if (!aiming)
                cameraX = (down(XINPUT_GAMEPAD_DPAD_LEFT) ? 127 : 0) - (down(XINPUT_GAMEPAD_DPAD_DOWN) ? 127 : 0);
        }
        else
        {
            if (down(XINPUT_GAMEPAD_A)) held |= Flag::Jump;
            if (down(XINPUT_GAMEPAD_B)) held |= Flag::Kick;
            if (down(XINPUT_GAMEPAD_X)) held |= Flag::Punch;
            if (down(XINPUT_GAMEPAD_Y)) held |= Flag::Commandeer;
            if (rt) held |= Flag::Fire;
            if (lt) held |= Flag::Block;
            if (down(XINPUT_GAMEPAD_RIGHT_SHOULDER)) held |= Flag::Grab;
            if (down(XINPUT_GAMEPAD_LEFT_SHOULDER)) held |= Flag::Cover;
            if (down(XINPUT_GAMEPAD_LEFT_THUMB)) held |= Flag::Reload;
            if (down(XINPUT_GAMEPAD_RIGHT_THUMB)) held |= Flag::CenterCamera;
            if (down(XINPUT_GAMEPAD_DPAD_UP)) held |= Flag::FlashBadge;
            if (down(XINPUT_GAMEPAD_DPAD_DOWN)) held |= Flag::Arrest;
            if (down(XINPUT_GAMEPAD_DPAD_LEFT)) held |= Flag::FightMode;
            if (down(XINPUT_GAMEPAD_DPAD_RIGHT)) held |= Flag::GunMode;
        }
        if (GameMode < 2)
        {
            // Start: skip a story scene, otherwise the pause menu (as Escape)
            if (down(XINPUT_GAMEPAD_START)) menu |= TrueCrimeCinema::Active() ? 0x10 : 0x220;
            if (down(XINPUT_GAMEPAD_BACK)) menu |= 0x20;
        }
        state.held |= held;
        state.menu |= menu;
        state.pressed = state.held & ~previous;
        // The larger deflection of keyboard/mouse and pad wins
        const auto take = [](int32_t& axis, int value)
        {
            if (std::abs(value) > std::abs(axis))
                axis = value;
        };
        take(state.moveX, moveX);
        if (std::abs(moveY) > std::abs(~state.moveY))
            state.moveY = ~moveY;
        if ((cameraX || cameraY) && TrueCrimeFreeCamera::PlayerMode() != 5)
            TrueCrimeFreeCamera::StickMoved.store(true, std::memory_order_relaxed);
        take(state.cameraX, cameraX);
        if (std::abs(cameraY) > std::abs(~state.cameraY))
            state.cameraY = ~(-cameraY);
    }

    inline int __fastcall Update(State* state, void*)
    {
        const uint32_t previous = state->held;
        const int result = UpdateHook.thiscall<int>(state);
        Merge(*state, previous);
        return result;
    }

    inline void Init()
    {
        for (const auto id : { "GAMEPAD.LeftStickDeadzone", "GAMEPAD.RightStickDeadzone", "MAIN.GamepadCameraSpeed", "MAIN.InvertGamepadY" })
            FixSettings().OnChange(id, []() { PadSettingsPending.store(true); });
        UpdatePadSettings();
        WFP::onGameProcessEvent() += []()
        {
            if (PadSettingsPending.exchange(false))
                UpdatePadSettings();
        };
        auto input = hook::pattern("8B 0D ? ? ? ? 8B ? ? ? ? ? 32 DB");
        PlayerObject.SetAddress(*input.get_first<uint8_t**>(2));
        GameMode.SetAddress(*input.get_first<int*>(8));
        // The update through the game's controller state object
        auto update = hook::pattern("B9 ? ? ? ? E9 ? ? ? ? CC CC CC CC CC CC 8B 54 24 04");
        HeldFlags.SetAddress(reinterpret_cast<uint32_t*>(*update.get_first<uintptr_t>(1) + 4));
        UpdateHook = safetyhook::create_inline(injector::GetBranchDestination(update.get_first(5)).as_int(), Update);
    }
}
