module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/PadInput.hpp"
#include <atomic>
#include <mutex>

export module Controller;

import ComVars;
import NativeMenu;
import Menu;

// Controller layouts on the game's own pad bindings, pad navigation of the native menus
export namespace MafiaPad
{
    struct Binding
    {
        uint32_t direction = 0;
        uint16_t type = 0, code = 0;
        uint32_t device = 0;
    };
    static_assert(sizeof(Binding) == 12);
    struct Vector
    {
        uintptr_t begin, end, capacity;
    };
    static_assert(sizeof(Vector) == 12);
    constexpr size_t ActionCount = 60;
    enum Action : size_t
    {
        Forwards = 0, Backwards = 2, Left = 4, Right = 6, WalkRun = 8,
        Use = 10, Fire = 12, Crouch = 14, Jump = 16, LookX = 18, LookY = 19,
        NextWeapon = 20, PreviousWeapon = 22, Inventory = 24, HideWeapon = 25,
        DropWeapon = 26, ToggleWalk = 27, Reload = 28, SniperAim = 29, Objectives = 30, CityMap = 31,
        Accelerate = 33, Brake = 35, SteerLeft = 37, SteerRight = 39, Handbrake = 41,
        SpeedLimiter = 43, GearUp = 45, GearDown = 47, Horn = 49, LookLeft = 51,
        LookRight = 53, Clutch = 55, ManualGears = 57, ChangeCamera = 58
    };
    constexpr Binding Button(uint16_t index) { return { 0, 3, static_cast<uint16_t>(0x100 + index), 0 }; }
    constexpr Binding Axis(uint16_t index, uint32_t direction) { return { direction, 3, index, 0 }; }
    constexpr Binding Hat(uint16_t direction) { return { 0, 3, static_cast<uint16_t>(0x200 + direction), 0 }; }
    // Pad bindings of all actions as the menus and hints show them, also in use on foot, and the ones in use in a car with
    // the automatic and with the manual transmission
    struct Layout
    {
        std::array<Binding, ActionCount> bindings{}, driving{}, shifting{};
    };
    // The sticks and the triggers are the same in every layout. RT is also the Z axis and LT the Z rotation (Xidi.ini)
    constexpr Layout CommonLayout()
    {
        Layout layout;
        auto& bindings = layout.bindings;
        bindings[Forwards] = Axis(1, 2); bindings[Backwards] = Axis(1, 1);
        bindings[Left] = Axis(0, 2); bindings[Right] = Axis(0, 1);
        bindings[LookX] = Axis(3, 0); bindings[LookY] = Axis(4, 0);
        bindings[Fire] = Button(7); bindings[SniperAim] = Button(6); bindings[CityMap] = Button(8);
        bindings[Accelerate] = Axis(2, 1); bindings[Brake] = Axis(5, 1);
        bindings[SteerLeft] = Axis(0, 2); bindings[SteerRight] = Axis(0, 1);
        return layout;
    }
    // The car uses the triggers, the left stick and most buttons itself. Drive-by fire and reload are
    // native weapon actions with their own buttons, so that accelerating doesn't fire.
    constexpr void SetDriving(Layout& layout, Binding fire, Binding reload)
    {
        layout.driving = layout.bindings;
        for (auto action : { Forwards, Backwards, Left, Right, WalkRun, Crouch, Jump, NextWeapon, PreviousWeapon,
            Inventory, HideWeapon, DropWeapon, ToggleWalk, Reload, SniperAim, Objectives }) layout.driving[action] = {};
        layout.driving[Fire] = fire;
        layout.driving[Reload] = reload;
        layout.driving[NextWeapon] = Hat(4);
    }
    constexpr Layout modern = []()
    {
        auto layout = CommonLayout();
        auto& bindings = layout.bindings;
        bindings[WalkRun] = Button(10); bindings[Use] = Button(3); bindings[Crouch] = Button(1); bindings[Jump] = Button(0);
        bindings[NextWeapon] = Button(5); bindings[PreviousWeapon] = Button(4);
        bindings[HideWeapon] = Button(11); bindings[Reload] = Button(2);
        bindings[Inventory] = Hat(1); bindings[DropWeapon] = Hat(4); bindings[ToggleWalk] = Hat(8); bindings[Objectives] = Hat(2);
        bindings[Handbrake] = Button(0); bindings[GearUp] = Button(2); bindings[GearDown] = Button(1);
        bindings[Horn] = Button(10); bindings[Clutch] = Button(4);
        bindings[SpeedLimiter] = Hat(1); bindings[ManualGears] = Hat(8); bindings[ChangeCamera] = Hat(2);
        SetDriving(layout, Button(5), Button(11));
        layout.shifting = layout.driving;
        // The clutch does nothing with the automatic transmission, so its button changes the weapon as on foot
        layout.driving[Clutch] = {};
        layout.driving[PreviousWeapon] = bindings[PreviousWeapon];
        return layout;
    }();
    // The default controller set of Mafia II. Its enter vehicle button does every action here. Its action button only
    // whistles, which the game binds together with the horn. Actions it doesn't have are on the buttons it leaves free.
    // The left stick walks and runs by itself, so its walk button crouches and its crouch button opens the inventory.
    constexpr Layout mafia2 = []()
    {
        auto layout = CommonLayout();
        auto& bindings = layout.bindings;
        bindings[Use] = Button(3);
        bindings[Crouch] = Button(0); bindings[Jump] = Button(4); bindings[Reload] = Button(5);
        bindings[NextWeapon] = Hat(2); bindings[PreviousWeapon] = Hat(8);
        bindings[HideWeapon] = Button(1); bindings[Objectives] = Button(11);
        bindings[Inventory] = Button(10); bindings[DropWeapon] = Hat(4);
        bindings[Handbrake] = Button(1); bindings[SpeedLimiter] = Button(0); bindings[Horn] = Button(2);
        bindings[LookLeft] = Button(4); bindings[LookRight] = Button(4); bindings[ChangeCamera] = Button(11);
        bindings[GearUp] = Hat(2); bindings[GearDown] = Hat(8); bindings[ManualGears] = Hat(1);
        SetDriving(layout, Button(5), Hat(4));
        layout.driving[Inventory] = bindings[Inventory];
        // Left and right change gears with the manual transmission, and the weapon as on foot with the automatic one.
        // The inventory also changes it
        layout.driving[NextWeapon] = {};
        layout.shifting = layout.driving;
        layout.driving[NextWeapon] = bindings[NextWeapon];
        layout.driving[PreviousWeapon] = bindings[PreviousWeapon];
        layout.driving[GearUp] = layout.driving[GearDown] = {};
        return layout;
    }();
    uintptr_t profileBindings = 0, labelUpdate = 0;
    struct MenuPad
    {
        XINPUT_STATE state{};
        ULONGLONG nextProbe = 0;
        bool connected = false;
        bool active = false;
    };
    std::array<MenuPad, XUSER_MAX_COUNT> menuPads{};
    DWORD menuSlot = XUSER_MAX_COUNT;
    bool waitForNeutral = true;
    uint32_t previousButtons = 0;
    // The buttons pressed in a menu, or to skip a video, and still held, and the actions they'd start in the game
    uint32_t menuButtons = 0;
    std::array<bool, ActionCount> menuActions{};
    // A menu in the last frame, and one since the player last moved on foot
    bool previousMenu = false, menuShown = false;
    int previousDirection = 0;
    DWORD repeatTick = 0, pauseTick = 0;
    bool ready = false, pauseRequested = false;
    // Videos play in a loop of their own that ends at any key: whether it is running and whether the pad ends it
    bool movieLoop = false, movieSkip = false;
    void (*movieStarted)() = nullptr;
    // The key of the X button on the current screen, set where the screen's key line is drawn (H: the car viewer's mode)
    constexpr int DefaultScreenKey = 35;
    int screenKey = DefaultScreenKey;
    // The device the player used last: pad, or keyboard/mouse (the mouse only after real movement)
    bool padLastUsed = false;
    SafetyHookMid pauseHook, racePauseHook, movieStartHook, movieKeyHook;
    SafetyHookInline legacyReadKey;
    uintptr_t* legacyStack;
    std::atomic<bool> resetRequested{ false };
    std::atomic<const Layout*> activeLayout{ nullptr }; // null with the player's own pad assignments
    std::atomic<bool> invertCameraY{ false };
    std::atomic<float> lookSpeed{ 1.0f };
    // Turning speed of a fully pushed right stick, radians per second
    constexpr float StickYawSpeed = 3.2f, StickPitchSpeed = 2.0f;
    // The game's default aiming sensitivity
    constexpr float DefaultSensitivity = 0.5f;
    void RefreshNames()
    {
        if (!ready || !labelUpdate) return;
        auto* page = MafiaMenu::Top();
        if (!page) return;
        for (auto** entry = page->begin; entry < page->end; ++entry)
        {
            auto* control = *entry;
            if (!control || control->table[13] != labelUpdate || control->textKey >= ActionCount) continue;
            reinterpret_cast<void(__thiscall*)(MafiaMenu::Control*)>(labelUpdate)(control);
        }
    }
    void ResetPending()
    {
        if (!resetRequested.exchange(false)) return;
        pauseRequested = false;
        MafiaMenu::padKey = 0;
        // A held direction stays held, so that one press on the Controller Layout row changes it once
        previousButtons = UINT32_MAX;
        ModernPadActions.fill(false);
        RefreshNames();
    }

    const Layout* ActiveLayout()
    {
        return profileBindings ? activeLayout.load(std::memory_order_relaxed) : nullptr;
    }
    // The pad binding shown for a profile binding in the menus: the same on foot and in a car
    const Binding* ForBinding(uintptr_t binding)
    {
        const auto* layout = ActiveLayout();
        if (!layout || binding < profileBindings || binding >= profileBindings + ActionCount * sizeof(Binding) ||
            (binding - profileBindings) % sizeof(Binding)) return nullptr;
        const auto& mapped = layout->bindings[(binding - profileBindings) / sizeof(Binding)];
        return mapped.type ? &mapped : nullptr;
    }
    // The pad binding of an action in the current layout, or nullptr
    const Binding* PadBinding(size_t action)
    {
        if (!profileBindings || action >= ActionCount) return nullptr;
        if (const auto* layout = ActiveLayout()) return layout->bindings[action].type ? &layout->bindings[action] : nullptr;
        const auto* binding = reinterpret_cast<const Binding*>(profileBindings) + action;
        return binding->type == 3 ? binding : nullptr;
    }
    bool InMenu()
    {
        return legacyStack ? *legacyStack != 0 : MafiaMenu::Top() != nullptr;
    }
    bool ConsumePause()
    {
        return std::exchange(pauseRequested, false) && ready && GetTickCount() - pauseTick <= 250 &&
            !(MafiaMenu::blocksInput && MafiaMenu::blocksInput());
    }
    int __stdcall LegacyKey(void* driver)
    {
        const int nativeKey = legacyReadKey.stdcall<int>(driver);
        const int padKey = std::exchange(MafiaMenu::padKey, 0);
        if (nativeKey && !MafiaMenu::IsSystemKey(nativeKey))
            padLastUsed = false;
        if (nativeKey || !legacyStack)
            return nativeKey;
        if (*legacyStack)
            return padKey;
        return ConsumePause() ? 1 : 0;
    }
    void InstallMovieSkip()
    {
        auto start = hook::module_pattern(GetLS3DF(), "8B 7E ? 8B 06 56 4F FF 50 2C");
        movieStartHook = safetyhook::create_mid(start.get_first(), [](SafetyHookContext&)
        {
            // A button held since before the video has to be released first
            waitForNeutral = true;
            movieSkip = pauseRequested = false;
            MafiaMenu::padKey = 0;
            if (movieStarted) movieStarted();
        });
        // The result of the key read, any key ends the video
        auto key = hook::module_pattern(GetLS3DF(), "FF 92 ? 00 00 00 A1 ? ? ? ? 8B 08 50 FF 91 ? 00 00 00 85 C0");
        movieKeyHook = safetyhook::create_mid(key.get_first(20), [](SafetyHookContext& context)
        {
            movieLoop = true;
            if (std::exchange(movieSkip, false)) context.eax = 1;
        });
    }
    void Install()
    {
        auto profile = hook::pattern("8D 0C 40 8D 14 8D ? ? ? ? B9 ? ? ? ? 52 E8 ? ? ? ? 83 C9 FF 85 C0 74 28 8B F8 33 C0 F2 AE F7 D1 2B F9 56 8B F7");
        const auto profileSite = reinterpret_cast<uintptr_t>(profile.get_first());
        MafiaMenu::keyboardUsed = []() { padLastUsed = false; };
        profileBindings = Field<uintptr_t>(profileSite, 6);
        auto pause = hook::pattern("80 7C 24 ? 01 0F 85 ? ? ? ? 8B 0D ? ? ? ? 8B 49 24 E8 ? ? ? ? 6A 30");
        if (!pause.empty()) // 1.1/1.2 controller layout
        {
            static uintptr_t resume = reinterpret_cast<uintptr_t>(pause.get_first()) + 11;
            racePauseHook = safetyhook::create_mid(pause.get_first(5), [](SafetyHookContext& context)
            {
                if (ConsumePause()) context.eip = resume;
            });
            auto gameplay = hook::pattern("80 FB 01 0F 85 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? 84 C0 74 ? A0 ? ? ? ? 84 C0 0F 85");
            pauseHook = safetyhook::create_mid(gameplay.get_first(), [](SafetyHookContext& context)
            {
                if (ConsumePause()) context.ebx = (context.ebx & ~0xFFu) | 1u;
            });
            auto labels = hook::pattern("53 55 8B E9 8B 45 0C 8D 5D 40 8D 4C 40 7E C6 03 00 66 83 3C 8D ? ? ? ? 03");
            labelUpdate = reinterpret_cast<uintptr_t>(labels.get_first());
        }
        else // 1.0 reads the native scan code directly in its menu and gameplay loops.
        {
            legacyStack = LegacyMenuStack();
            auto key = hook::module_pattern(GetLS3DF(), "F6 05 ? ? ? ? 02 56 74 ? 8B 0D ? ? ? ? A1 ? ? ? ? C7 05");
            legacyReadKey = safetyhook::create_inline(key.get_first(), LegacyKey);
        }
        InstallMovieSkip();
        ready = legacyStack || MafiaMenu::ready;
        const auto update = []()
        {
            static std::mutex mutex;
            const std::lock_guard lock(mutex);
            auto& settings = FixSettings();
            const auto choice = settings.Get("MAIN.ControllerLayout");
            const Layout* layout = choice == "1" ? &modern : choice == "2" ? &mafia2 : nullptr;
            if (activeLayout.exchange(layout) != layout)
                resetRequested.store(true);
            invertCameraY.store(settings.Get("MAIN.InvertGamepadY") == "1");
            float speed;
            lookSpeed.store(asi_settings::detail::ParseFloat(settings.Get("MAIN.GamepadCameraSpeed"), speed) && std::isfinite(speed)
                ? std::clamp(speed, 0.25f, 3.0f) : 1.0f);
        };
        for (const char* id : { "MAIN.ControllerLayout", "MAIN.InvertGamepadY", "MAIN.GamepadCameraSpeed" })
            FixSettings().OnChange(id, update);
        update();
    }
    // The triggers, as buttons above the ones of XInput
    constexpr uint32_t LeftTrigger = 0x10000, RightTrigger = 0x20000;
    uint32_t Buttons(const XINPUT_GAMEPAD& pad)
    {
        return pad.wButtons | (pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ? LeftTrigger : 0) |
            (pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ? RightTrigger : 0);
    }
    // The buttons of a binding, none for an axis: the sticks and the pedals keep working
    uint32_t Buttons(const Binding& binding)
    {
        constexpr std::array<uint32_t, 12> buttons{ XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
            XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, LeftTrigger, RightTrigger, XINPUT_GAMEPAD_BACK,
            XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB };
        constexpr std::array<uint32_t, 4> hat{ XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_DOWN,
            XINPUT_GAMEPAD_DPAD_LEFT };
        if (binding.type != 3) return 0;
        if (binding.code >= 0x100 && binding.code < 0x100 + buttons.size()) return buttons[binding.code - 0x100];
        uint32_t result = 0;
        for (size_t direction = 0; binding.code >= 0x200 && direction < hat.size(); ++direction)
            if (binding.code & (1u << direction)) result |= hat[direction];
        return result;
    }
    // A button that chose something in a menu or closed it does nothing in the game until it is pressed again.
    // One held since before the menu keeps its action.
    void HoldMenuButtons(const Binding* bindings, float* values, float* events)
    {
        if (InMenu()) return;
        for (size_t index = 0; index < ActionCount; ++index)
        {
            auto& held = menuActions[index];
            held = (menuButtons & Buttons(bindings[index])) || (held && (values[index] != 0.0f || events[index] != 0.0f));
            if (held) values[index] = events[index] = 0.0f;
        }
    }
    DWORD ReadMenuPads(decltype(&XInputGetState) getState, ULONGLONG now)
    {
        DWORD pressed = XUSER_MAX_COUNT, idle = XUSER_MAX_COUNT;
        for (DWORD i = 0; i < menuPads.size(); ++i)
        {
            auto& slot = menuPads[i];
            if (!slot.connected && now < slot.nextProbe) continue;
            if (!getState || getState(i, &slot.state) != ERROR_SUCCESS)
            {
                slot.connected = slot.active = false;
                slot.nextProbe = now + 250;
                continue;
            }
            const auto& pad = slot.state.Gamepad;
            const bool active = pad.wButtons || pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
                pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
                std::abs(pad.sThumbLX) >= 19660 || std::abs(pad.sThumbLY) >= 19660 ||
                std::abs(pad.sThumbRX) >= 19660 || std::abs(pad.sThumbRY) >= 19660;
            // A held control on a newly connected or non-owning pad must be released before handoff.
            if (active && slot.connected && !slot.active && pressed == XUSER_MAX_COUNT) pressed = i;
            if (!active && idle == XUSER_MAX_COUNT) idle = i;
            slot.active = active;
            slot.connected = true;
        }
        if (menuSlot < menuPads.size() && menuPads[menuSlot].connected)
            return menuPads[menuSlot].active || pressed == XUSER_MAX_COUNT ? menuSlot : pressed;
        return pressed != XUSER_MAX_COUNT ? pressed : idle;
    }
    void Frame(HWND window)
    {
        ResetPending();
        // Menu navigation and Start pause work with either layout
        if (!ready) return;
        const bool menu = InMenu(), menuBefore = std::exchange(previousMenu, menu);
        if (menu) menuShown = true;
        const DWORD active = ReadMenuPads(PadInput::XInput().getState, GetTickCount64());
        if (active != menuSlot)
        {
            menuSlot = active;
            previousButtons = 0;
            previousDirection = 0;
            pauseRequested = false;
            MafiaMenu::padKey = 0;
            menuButtons = 0;
        }
        if (active == XUSER_MAX_COUNT)
        {
            waitForNeutral = true;
            return;
        }
        const auto& pad = menuPads[active].state.Gamepad;
        const uint32_t buttons = Buttons(pad);
        constexpr int threshold = 19660;
        int direction = 0;
        if (buttons & XINPUT_GAMEPAD_DPAD_UP) direction = 200;
        else if (buttons & XINPUT_GAMEPAD_DPAD_DOWN) direction = 208;
        else if (buttons & XINPUT_GAMEPAD_DPAD_LEFT) direction = 203;
        else if (buttons & XINPUT_GAMEPAD_DPAD_RIGHT) direction = 205;
        else if (std::abs(pad.sThumbLY) >= threshold) direction = pad.sThumbLY > 0 ? 200 : 208;
        else if (std::abs(pad.sThumbLX) >= threshold) direction = pad.sThumbLX < 0 ? 203 : 205;
        const uint32_t before = std::exchange(previousButtons, buttons);
        const uint32_t pressed = buttons & ~before;
        // The press that closed the menu may come first in the frame after it
        menuButtons = (menuButtons | (menu || menuBefore || movieLoop ? pressed : 0)) & buttons;
        if (!window || GetForegroundWindow() != window || (MafiaMenu::blocksInput && MafiaMenu::blocksInput()))
        {
            previousDirection = 0;
            pauseRequested = false;
            MafiaMenu::padKey = 0;
            waitForNeutral = true;
            return;
        }
        if (waitForNeutral)
        {
            waitForNeutral = direction != 0 || (buttons & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START));
            return;
        }
        if (pressed) padLastUsed = true;
        if (std::exchange(movieLoop, false))
        {
            if (pressed & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) movieSkip = true;
            return;
        }
        if (!InMenu())
        {
            if (pressed & XINPUT_GAMEPAD_START) { pauseRequested = true; pauseTick = GetTickCount(); }
            return;
        }
        pauseRequested = false;
        const int screenKey = std::exchange(MafiaPad::screenKey, DefaultScreenKey);
        int key = 0;
        if (pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) key = 1;
        else if (pressed & XINPUT_GAMEPAD_A) key = 28;
        else if (pressed & XINPUT_GAMEPAD_Y) key = 59;
        else if (pressed & XINPUT_GAMEPAD_X) key = screenKey;
        // The race results' hide (F2)
        else if (pressed & XINPUT_GAMEPAD_BACK) key = 60;
        const auto now = GetTickCount();
        if (direction && (direction != previousDirection || static_cast<int32_t>(now - repeatTick) >= 0))
        {
            if (!key) key = direction;
            repeatTick = now + (direction == previousDirection ? 100 : 350);
        }
        previousDirection = direction;
        if (key)
        {
            MafiaMenu::padKey = key;
            padLastUsed = true;
        }
    }

    // The stick's direction with a response that rises slowly near the centre (deflection to the power of 1.5)
    void SetStickLook(float x, float y, float speedX, float speedY)
    {
        if (!std::isfinite(x)) x = 0.0f;
        if (!std::isfinite(y)) y = 0.0f;
        const float length = std::hypot(x, y);
        const float response = length > 1.0f ? 1.0f / length : std::sqrt(length);
        LookInput.stickX = x * response * StickYawSpeed * speedX;
        LookInput.stickY = y * response * StickPitchSpeed * speedY;
    }

    bool Active(size_t action, float value, bool pad)
    {
        if (!std::isfinite(value)) return false;
        const bool look = action == LookX || action == LookY;
        return std::abs(value) > (pad ? 0.3f : look ? 0.1f : 0.5f);
    }
    // Original layout: each action has one binding, so its type tells the device
    void UpdateOriginal(uintptr_t object)
    {
        const auto& bindings = Field<Vector>(object, InputBindingsOffset);
        const auto& values = Field<Vector>(object, InputBindingsOffset + 16);
        const auto& events = Field<Vector>(object, InputBindingsOffset + 32);
        if (!bindings.begin || !values.begin || !events.begin || bindings.end - bindings.begin != ActionCount * sizeof(Binding) ||
            values.end - values.begin != ActionCount * sizeof(float) || events.end - events.begin != ActionCount * sizeof(float)) return;
        const auto* binding = reinterpret_cast<const Binding*>(bindings.begin);
        auto* value = reinterpret_cast<float*>(values.begin);
        HoldMenuButtons(binding, value, reinterpret_cast<float*>(events.begin));
        for (size_t index = 0; index < ActionCount; ++index)
        {
            if (!binding[index].type) continue;
            const bool pad = binding[index].type == 3;
            if (Active(index, value[index], pad)) padLastUsed = pad;
        }
        const bool padX = binding[LookX].type == 3, padY = binding[LookY].type == 3;
        LookInput.mouseX = padX ? 0.0f : value[LookX];
        LookInput.mouseY = padY ? 0.0f : value[LookY];
        // This layout's stick follows the game's own aiming sensitivity
        SetStickLook(padX ? value[LookX] : 0.0f, padY ? value[LookY] : 0.0f,
            fMouseSensitivityX / DefaultSensitivity, fMouseSensitivityY / DefaultSensitivity);
    }

    // A slight tilt of the left stick walks, a full one runs. The range between the two limits keeps the current pace.
    void UpdateStickWalk(const float* pad)
    {
        constexpr float still = 0.25f, walkBelow = 0.7f, runAbove = 0.8f;
        static bool walk = true;
        const float tilt = std::hypot(std::max(pad[Left], pad[Right]), std::max(pad[Forwards], pad[Backwards]));
        walk = !(tilt > still) || tilt < (walk ? runAbove : walkBelow);
        StickWalk = walk && tilt > still;
    }

    template<class Read> uint16_t Update(uintptr_t object, Read&& read)
    {
        ResetPending();
        ModernPadActions.fill(false);
        StickWalk = false;
        LookInput = {};
        const auto* layout = ActiveLayout();
        if (!layout)
        {
            const auto result = read();
            UpdateOriginal(object);
            return result;
        }
        const size_t bindingsOffset = InputBindingsOffset;
        const size_t valuesOffset = bindingsOffset + 16;
        auto& bindings = Field<Vector>(object, bindingsOffset);
        auto& values = Field<Vector>(object, valuesOffset);
        auto& pressed = Field<Vector>(object, valuesOffset + 16);
        const auto valid = [](const Vector& vector, size_t bytes)
        {
            return vector.begin && vector.end >= vector.begin && vector.end - vector.begin == bytes && vector.capacity >= vector.end;
        };
        if (!valid(bindings, ActionCount * sizeof(Binding)) || !valid(values, ActionCount * sizeof(float)) ||
            !valid(pressed, ActionCount * sizeof(float))) return read();
        std::array<Binding, ActionCount * 2> extra{};
        std::array<float, ActionCount * 2> state{}, events{};
        std::copy_n(reinterpret_cast<const Binding*>(bindings.begin), ActionCount, extra.begin());
        // A layout replaces only the native pad side of the live lookup. The
        // player's original table is restored before any profile/UI consumer.
        for (size_t index = 0; index < ActionCount; ++index)
            if (extra[index].type == 3) extra[index] = {};
        const auto& mapped = GameplayShifting ? layout->shifting : GameplayDriving ? layout->driving : layout->bindings;
        std::copy(mapped.begin(), mapped.end(), extra.begin() + ActionCount);
        const auto savedBindings = bindings, savedValues = values, savedPressed = pressed;
        struct Restore
        {
            Vector& binding; Vector& value; Vector& event;
            Vector oldBinding, oldValue, oldEvent;
            ~Restore() { binding = oldBinding; value = oldValue; event = oldEvent; }
        } restore{ bindings, values, pressed, savedBindings, savedValues, savedPressed };
        const auto temporary = [](auto& array)
        {
            auto first = reinterpret_cast<uintptr_t>(array.data());
            return Vector{ first, first + sizeof(array), first + sizeof(array) };
        };
        bindings = temporary(extra); values = temporary(state); pressed = temporary(events);
        const auto result = read();
        HoldMenuButtons(mapped.data(), state.data() + ActionCount, events.data() + ActionCount);
        UpdateStickWalk(state.data() + ActionCount);
        const float cameraSpeed = lookSpeed.load(std::memory_order_relaxed);
        const bool invertY = invertCameraY.load(std::memory_order_relaxed);
        LookInput.mouseX = state[LookX];
        LookInput.mouseY = state[LookY];
        SetStickLook(state[LookX + ActionCount], state[LookY + ActionCount], cameraSpeed, invertY ? -cameraSpeed : cameraSpeed);
        for (size_t index = 0; index < ActionCount; ++index)
        {
            const auto strongest = [](float native, float pad)
            {
                return std::isfinite(pad) && std::abs(pad) > std::abs(native) ? pad : native;
            };
            const float scale = index == LookY && invertY ? -1.0f : 1.0f;
            const float padValue = state[index + ActionCount] * scale;
            const float padEvent = events[index + ActionCount] * scale;
            reinterpret_cast<float*>(savedValues.begin)[index] = strongest(state[index], padValue);
            reinterpret_cast<float*>(savedPressed.begin)[index] = strongest(events[index], padEvent);
            ModernPadActions[index] = std::isfinite(padValue) && std::abs(padValue) > 0.001f &&
                std::abs(padValue) >= std::abs(state[index]);
            if (Active(index, state[index + ActionCount], true)) padLastUsed = true;
            else if (Active(index, state[index], false)) padLastUsed = false;
        }
        return result;
    }
}

// Stick deadzones in IJoy.dll
export void InitIJoy()
{
    static float fLeftStickDeadzone = FixSettings().Float("MAIN.LeftStickDeadzone") / 100.0f;
    static float fRightStickDeadzone = FixSettings().Float("MAIN.RightStickDeadzone") / 100.0f;
    static constexpr auto pad_max = 10000.0f; //[ -10000 0 10000 ]
    fLeftStickDeadzone = std::isfinite(fLeftStickDeadzone) ? std::clamp(fLeftStickDeadzone, 0.0f, 1.0f) : 0.1f;
    fRightStickDeadzone = std::isfinite(fRightStickDeadzone) ? std::clamp(fRightStickDeadzone, 0.0f, 1.0f) : 0.1f;

    if (fLeftStickDeadzone)
    {
        auto pattern = hook::module_pattern(GetModuleHandle(L"IJoy"), "DB 06 F6 C1 04 D8 85");
        struct LSHook
        {
            void operator()(injector::reg_pack& regs)
            {
                float x = static_cast<float>(*(int32_t*)(regs.esi + 0x00)) / pad_max;
                float y = static_cast<float>(*(int32_t*)(regs.esi + 0x04)) / pad_max;
                float f = *(float*)(regs.ebp + 0xF38);

                auto len = sqrtf(x * x + y * y);
                if (fLeftStickDeadzone >= 1.0f || len <= fLeftStickDeadzone)
                {
                    x = 0.0f;
                    y = 0.0f;
                }
                else
                {
                    auto scale = std::min(1.0f, (len - fLeftStickDeadzone) / (1.0f - fLeftStickDeadzone)) / len;
                    x *= scale * pad_max;
                    y *= scale * pad_max;
                };

                *(int32_t*)(regs.esi + 0x00) = static_cast<int32_t>(x);
                *(int32_t*)(regs.esi + 0x04) = static_cast<int32_t>(y);

                _asm {fld  dword ptr[x]}
                _asm {fadd dword ptr[f]}
            }
        }; injector::MakeInline<LSHook>(pattern.get_first(0), pattern.get_first(11)); //0x10002F71
        injector::WriteMemory(pattern.get_first(5), 0x9004C1F6, true); //test cl, 4
    }

    if (fRightStickDeadzone)
    {
        auto pattern = hook::module_pattern(GetModuleHandle(L"IJoy"), "DB 45 2C F6 C1 04 D8 85");
        struct RSX
        {
            void operator()(injector::reg_pack& regs)
            {
                float x = static_cast<float>(*(int32_t*)(regs.ebp + 0x2C)) / pad_max;
                float y = static_cast<float>(*(int32_t*)(regs.ebp + 0x30)) / pad_max;
                float f = *(float*)(regs.ebp + 0xF38);

                auto len = sqrtf(x * x + y * y);
                if (fRightStickDeadzone >= 1.0f || len <= fRightStickDeadzone)
                {
                    x = 0.0f;
                    y = 0.0f;
                }
                else
                {
                    auto scale = std::min(1.0f, (len - fRightStickDeadzone) / (1.0f - fRightStickDeadzone)) / len;
                    x *= scale * pad_max;
                    y *= scale * pad_max;
                };

                *(int32_t*)(regs.ebp + 0x2C) = static_cast<int32_t>(x);
                *(int32_t*)(regs.ebp + 0x30) = static_cast<int32_t>(y);

                _asm {fld  dword ptr[x]}
                _asm {fadd dword ptr[f]}
            }
        }; injector::MakeInline<RSX>(pattern.get_first(0), pattern.get_first(12));
        injector::WriteMemory(pattern.get_first(5), 0x9004C1F6, true); //test cl, 4
    }
}
