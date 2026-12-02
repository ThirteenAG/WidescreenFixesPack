module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include "Shared/MenuList.hpp"
#include <vector>

export module Pad;

import Frontend;

// The Controls page names the controller bindings by device and object ("DEV0 : BUTTON 0", "DEV0 : AXIS 1 : MIN").
// The fix names them after the controller's buttons and sticks instead. The retail game reads the controller through
// Xidi's standard layout; the digital version through its own controller layer, which presents every controller with
// the same buttons (the triggers as buttons) and the right stick on the fourth and fifth axis.
export namespace ColdFearPad
{
    enum Button { A, B, X, Y, LB, RB, LT, RT, Back, Start, LS, RS };
    inline const char* const Buttons[3][12] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back", "Start", "LS", "RS" },
        { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "Select", "Start", "L3", "R3" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "-", "+", "LS", "RS" },
    };
    // Button order of both layouts
    constexpr Button Order[] = { A, B, X, Y, LB, RB, LT, RT, Back, Start, LS, RS };

    // The game numbers the axes X, Y, Z, X rotation, Y rotation, Z rotation. Xidi puts the right stick on Z and Z
    // rotation; the digital version on the X and Y rotation.
    enum Axis { LeftX, LeftY, RightX, RightY, NoAxis };
    constexpr Axis RetailAxes[] = { LeftX, LeftY, RightX, NoAxis, NoAxis, RightY };
    constexpr Axis DigitalAxes[] = { LeftX, LeftY, NoAxis, RightX, RightY, NoAxis };

    inline bool GOG{};
    inline std::atomic_int IconSet{};
    inline SafetyHookMid LabelHook;

    inline std::string Text(const char* key)
    {
        return ColdFearMenu::HostText(key);
    }

    // The menus (the front end's pages, the inventory, the message boxes) read only the keyboard and the mouse:
    // arrows, Enter and Escape act as the key is let go. While a menu runs its frame the controller is given to it as
    // those keys: the d-pad and the left stick move (repeating while held), A selects and B goes back as they're let
    // go, Y shows the details of the fix's settings. The keys' states are put back after the frame and around the
    // game's reading of its input devices (sub_4854B0), which works from them. While the Controls page waits for a
    // new binding the controller stays the game's, and after it the buttons first have to be let go.
    namespace MenuInput
    {
        // The player's input (sub_485580 on dword_87B8B4): +8 the binding capture's state (5: none), +292 a byte per
        // key code: 1 down, 2 pressed, 4 let go, 8 used
        constexpr ptrdiff_t CaptureState = 8, Keys = 292;
        constexpr int32_t NoCapture = 5;
        constexpr uint8_t IsDown = 1, Pressed = 2, LetGo = 4, Used = 8;
        enum Key { EscapeKey = 1, EnterKey = 28, ArrowUp = 200, ArrowLeft = 203, ArrowRight = 205, ArrowDown = 208 };
        constexpr int FirstButton = 298;    // the controller's buttons in the same table, A first

        inline void* Players = nullptr;
        inline uint8_t* (__fastcall* ActiveInput)(void* players, void* edx) = nullptr;
        inline PadInput::ActivePad Pad;
        inline MenuList::Repeat Repeats[4];
        inline MenuList::StickAxis StickX, StickY;
        inline WORD Previous = 0;
        inline WORD Armed = 0;              // A and B pressed while a menu took the controller: they act when let go
        inline bool WaitRelease = false;
        inline int PromptSet = -1;          // the button names of the title's prompt
        inline int Depth = 0;               // menus running their frame (a message box runs inside a page)
        inline std::vector<std::pair<int, uint8_t>> Pending;    // this frame's keys and the states they get
        inline std::vector<std::pair<int, uint8_t>> Saved;      // the keys' states before
        inline uint8_t* Input = nullptr;
        inline SafetyHookInline PollHook, InventoryHook, MessageHook;

        // The controller as this frame's keys
        inline void Read(HWND window)
        {
            Pending.clear();
            const auto input = ActiveInput(Players, nullptr);
            XINPUT_STATE state{};
            const bool connected = Pad.Read(state);
            const auto& pad = state.Gamepad;
            const WORD buttons = connected ? pad.wButtons : 0;
            const int x = connected ? StickX.Direction(pad.sThumbLX) : 0;
            const int y = connected ? StickY.Direction(pad.sThumbLY) : 0;
            const bool directions[4] =
            {
                (buttons & XINPUT_GAMEPAD_DPAD_UP) || y > 0,
                (buttons & XINPUT_GAMEPAD_DPAD_DOWN) || y < 0,
                (buttons & XINPUT_GAMEPAD_DPAD_LEFT) || x < 0,
                (buttons & XINPUT_GAMEPAD_DPAD_RIGHT) || x > 0,
            };
            const WORD pressed = buttons & ~Previous;
            Previous = buttons;

            // The last device: the controller's buttons and stick, or a key or mouse button the game saw pressed
            auto& menu = ColdFearMenu::Get();
            if (pressed || x || y || pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
                pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
                menu.padLast = true;
            else
            {
                for (int key = 1; key < FirstButton; ++key)
                {
                    if (input[Keys + key] & Pressed)
                    {
                        menu.padLast = false;
                        break;
                    }
                }
            }
            if (const int set = IconSet.load(std::memory_order_relaxed); set != PromptSet)
            {
                PromptSet = set;
                menu.padStart = Text("menu.padstart");
                if (const auto at = menu.padStart.find("{button}"); at != std::string::npos)
                    menu.padStart.replace(at, 8, Buttons[set][A]);
            }

            const bool idle = *reinterpret_cast<int32_t*>(input + CaptureState) == NoCapture &&
                window && GetForegroundWindow() == window;
            if (!idle)
            {
                WaitRelease = true;
                Armed = 0;
            }
            else if (WaitRelease && !buttons && !directions[0] && !directions[1] && !directions[2] && !directions[3])
                WaitRelease = false;
            menu.padHelpDown = !WaitRelease && (buttons & XINPUT_GAMEPAD_Y);
            const auto now = GetTickCount64();
            constexpr Key keys[4] = { ArrowUp, ArrowDown, ArrowLeft, ArrowRight };
            for (size_t i = 0; i < std::size(keys); ++i)
            {
                const bool held = !WaitRelease && directions[i];
                uint8_t flags = Repeats[i].Step(held, now) ? LetGo : 0;
                // Left and right held also move the sliders, like the keys
                if (held && (keys[i] == ArrowLeft || keys[i] == ArrowRight))
                    flags |= IsDown;
                if (flags)
                    Pending.emplace_back(keys[i], flags);
            }
            // A and B act as they're let go, like Enter and Escape, and once the game also saw them let go: a binding
            // capture they start doesn't take them
            if (!WaitRelease)
                Armed |= pressed & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B);
            WORD down = buttons;
            if (input[Keys + FirstButton + A] & IsDown)
                down |= XINPUT_GAMEPAD_A;
            if (input[Keys + FirstButton + B] & IsDown)
                down |= XINPUT_GAMEPAD_B;
            const WORD letGo = Armed & ~down;
            Armed &= down;
            if (letGo & XINPUT_GAMEPAD_A)
                Pending.emplace_back(EnterKey, LetGo);
            if (letGo & XINPUT_GAMEPAD_B)
                Pending.emplace_back(EscapeKey, LetGo);
        }

        inline void Apply()
        {
            Input = ActiveInput(Players, nullptr);
            Saved.clear();
            for (const auto [key, flags] : Pending)
            {
                auto& state = Input[Keys + key];
                Saved.emplace_back(key, state);
                state = uint8_t((state | flags) & ~Used);
            }
        }

        inline void Restore()
        {
            for (auto it = Saved.rbegin(); it != Saved.rend(); ++it)
                Input[Keys + it->first] = it->second;
            Saved.clear();
        }

        inline void Enter(HWND window)
        {
            if (Depth++ == 0)
            {
                Read(window);
                Apply();
            }
        }

        inline void Leave()
        {
            if (--Depth == 0)
                Restore();
        }

        inline void __fastcall Poll(void* players, void* edx, float time)
        {
            if (Depth)
                Restore();
            PollHook.unsafe_fastcall(players, edx, time);
            if (Depth)
                Apply();
        }

        // The inventory and the message boxes, also in play
        inline char __fastcall Inventory(void* menu, void* edx, float time)
        {
            Enter(ColdFearMenu::Get().window);
            const auto result = InventoryHook.unsafe_fastcall<char>(menu, edx, time);
            Leave();
            return result;
        }

        inline int __fastcall Message(void* box, void* edx, float time)
        {
            Enter(ColdFearMenu::Get().window);
            const auto result = MessageHook.unsafe_fastcall<int>(box, edx, time);
            Leave();
            return result;
        }
    }

    inline std::string ButtonName(int index)
    {
        if (index < 0 || size_t(index) >= std::size(Order))
            return {};
        return Buttons[IconSet.load(std::memory_order_relaxed)][Order[index]];
    }

    // direction: -1 the low end, 1 the high end, 0 the whole axis
    inline std::string AxisName(int index, int direction)
    {
        const auto count = GOG ? std::size(DigitalAxes) : std::size(RetailAxes);
        if (index < 0 || size_t(index) >= count)
            return {};
        const auto axis = GOG ? DigitalAxes[index] : RetailAxes[index];
        if (axis == NoAxis)
            return {};
        const bool left = axis == LeftX || axis == LeftY;
        const bool horizontal = axis == LeftX || axis == RightX;
        auto name = Text(left ? "pad.leftstick" : "pad.rightstick");
        if (direction == 0)
            return name + " " + Text(horizontal ? "pad.horizontal" : "pad.vertical");
        return name + " " + Text(horizontal ? (direction < 0 ? "pad.left" : "pad.right") : (direction < 0 ? "pad.up" : "pad.down"));
    }

    // The game's binding types: 1 button, 2 D-pad direction, 3 axis low end, 4 axis high end, 5 axis
    inline std::string Label(int type, int device, int index, const char* key)
    {
        std::string name;
        switch (type)
        {
            case 1:
                name = ButtonName(index);
                break;
            case 2:
            {
                const std::string_view pov(key);
                const char* direction = pov.ends_with("UP") ? "pad.up" : pov.ends_with("DOWN") ? "pad.down" :
                    pov.ends_with("LEFT") ? "pad.left" : "pad.right";
                name = Text("pad.dpad") + " " + Text(direction);
                break;
            }
            case 3:
            case 4:
                name = AxisName(index, type == 3 ? -1 : 1);
                break;
            case 5:
                name = AxisName(index, 0);
                break;
        }
        if (name.empty() || device == 0)
            return name;
        return std::to_string(device + 1) + ": " + name;
    }

    inline void Init(bool gog)
    {
        GOG = gog;
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            IconSet.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);

        auto players = hook::pattern("B9 ? ? ? ? C6 45 FF 00 E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B F0 8B 83 94 C5 00 00");
        MenuInput::Players = *players.get_first<void*>(1); //0x87B8B4
        MenuInput::ActiveInput = reinterpret_cast<decltype(MenuInput::ActiveInput)>(
            injector::GetBranchDestination(players.get_first(9), true).as_int()); //0x485580
        auto poll = hook::pattern("55 8B EC D9 45 08 D8 1D ? ? ? ? 56 8B F1 8B 0D ? ? ? ? DF E0 25 00 01 00 00 75 05 3B 4E 10");
        auto inventory = hook::pattern("55 8B EC 83 EC 08 56 8B F1 83 7E 04 03 75 09 83 BE F8 0D 00 00 01 74 07 8B CE E8");
        auto message = hook::pattern("55 8B EC 83 EC 14 53 56 57 8B F1 E8 ? ? ? ? 6A 02 E8 ? ? ? ? D9 45 08 D8 46 08 8A 46 11");
        MenuInput::PollHook = safetyhook::create_inline(poll.get_first(), MenuInput::Poll); //0x4854B0
        MenuInput::InventoryHook = safetyhook::create_inline(inventory.get_first(), MenuInput::Inventory); //0x4144E0
        MenuInput::MessageHook = safetyhook::create_inline(message.get_first(), MenuInput::Message); //0x412BA0

        // The Controls page, after it formatted a binding's text and before it shows it: ebx the binding type, the
        // text's key, device and index on the stack
        auto label = hook::pattern("8D 8D 6C FD FF FF 51 8D 14 BF C1 E2 04 2B D7 C1 E2 04 8D 4C 32 2C E8");
        LabelHook = safetyhook::create_mid(label.get_first(), [](SafetyHookContext& regs)
        {
            const int type = int(regs.ebx);
            if (type < 1 || type > 5)
                return;
            const auto frame = regs.ebp;
            const auto key = reinterpret_cast<const char*>(frame - 0x94);
            const int device = *reinterpret_cast<int*>(frame - 0x14);
            const int index = *reinterpret_cast<int*>(frame - 0x10);
            const auto name = Label(type, device, index, key);
            if (name.empty())
                return;
            ColdFearMenu::WriteText(reinterpret_cast<wchar_t*>(frame - 0x294), 256, ColdFearMenu::Wide(name));
        });
    }
}
