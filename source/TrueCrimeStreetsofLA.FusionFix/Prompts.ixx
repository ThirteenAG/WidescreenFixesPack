module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Prompts;

// Hints and help texts name the player's keys through tokens (%b fire, %i jump, ...) that the game replaces with the
// bound key's name. While the controller was used last, the tokens name the controller's buttons of the fix's layout
// instead; keyboard or mouse input brings the key names back.
export namespace TrueCrimePrompts
{
    enum Button { A, B, X, Y, LB, RB, LT, RT, Back, Start, LS, RS, DpadUp, DpadDown, DpadLeft, DpadRight,
        StickUp, StickDown, StickLeft, StickRight, RightStickUp, RightStickDown, RightStickLeft, RightStickRight, None };

    inline const char* const Names[3][None] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "BACK", "START", "LS", "RS",
          "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT", "LEFT STICK UP", "LEFT STICK DOWN",
          "LEFT STICK LEFT", "LEFT STICK RIGHT", "RIGHT STICK UP", "RIGHT STICK DOWN", "RIGHT STICK LEFT", "RIGHT STICK RIGHT" },
        { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "SELECT", "START", "L3", "R3",
          "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT", "LEFT STICK UP", "LEFT STICK DOWN",
          "LEFT STICK LEFT", "LEFT STICK RIGHT", "RIGHT STICK UP", "RIGHT STICK DOWN", "RIGHT STICK LEFT", "RIGHT STICK RIGHT" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "-", "+", "LS", "RS",
          "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT", "LEFT STICK UP", "LEFT STICK DOWN",
          "LEFT STICK LEFT", "LEFT STICK RIGHT", "RIGHT STICK UP", "RIGHT STICK DOWN", "RIGHT STICK LEFT", "RIGHT STICK RIGHT" },
    };

    // The token characters 'Y' to 'z' name the actions of the keyboard bindings in their order (move up, move down,
    // move left, move right, zoom in, zoom out, pan left, pan right, center camera, fire, ...); the buttons are the
    // fix's controller layout
    inline Button TokenButton(char letter)
    {
        switch (letter)
        {
            case 'Y': return StickUp;       // move up, also accelerates
            case 'Z': return StickDown;     // move down, also brakes
            case '[': return StickLeft;
            case '\\': return StickRight;
            case ']': return RightStickUp;  // zoom in
            case '^': return RightStickDown;
            case '_': return RightStickLeft;    // pan
            case '`': return RightStickRight;
            case 'a': return RS;            // center camera
            case 'b': return RT;            // fire
            case 'd': return Y;             // commandeer, leave the car
            case 'e': return Back;          // map
            case 'f': return DpadLeft;      // fight mode
            case 'h': return DpadRight;     // guns mode
            case 'i': return A;             // jump, jump kick
            case 'j': return B;             // kick
            case 'k': return X;             // punch
            case 'l': return LT;            // block
            case 'm': return RB;            // frisk, grab, pick up
            case 'n': return RB;            // frisk
            case 'o': return DpadDown;      // arrest
            case 'p': return DpadUp;        // flash badge
            case 'q': return LB;            // cover
            case 'r': return LS;            // reload
            case 's': return RT;            // car accelerate
            case 't': return LT;            // car brake
            case 'u': return A;             // handbrake
            case 'v': return B;             // horn
            case 'w': return X;             // siren
            case 'x': return LB;            // rear view
            case 'y': return RS;            // car camera
            case 'z': return DpadRight;     // skip music track
        }
        return None;    // warning shot and normal mode have no button
    }

    inline std::atomic_bool PadActive{ false };
    inline std::atomic_int Family{ 0 };
    inline SafetyHookMid TokenHook, NameHook;
    inline char Token = 0;

    // Keyboard and mouse input as the game reads it
    inline void KeyboardState(const uint8_t* keys, size_t size)
    {
        static std::array<uint8_t, 256> previous{};
        bool pressed = false;
        for (size_t i = 0; i < std::min(size, previous.size()); ++i)
        {
            const bool down = (keys[i] & 0x80) != 0;
            pressed |= down && !(previous[i] & 0x80);
            previous[i] = keys[i];
        }
        if (pressed)
            PadActive.store(false, std::memory_order_relaxed);
    }

    inline void MouseState(long x, long y, const uint8_t* buttons, size_t count)
    {
        bool used = x != 0 || y != 0;
        for (size_t i = 0; i < count; ++i)
            used |= (buttons[i] & 0x80) != 0;
        if (used)
            PadActive.store(false, std::memory_order_relaxed);
    }

    inline void Init()
    {
        const auto refresh = []()
        {
            const int set = std::clamp(ReadNumericSetting("MAIN.GamepadIcons", 0), 0, 3);
            Family.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);

        // The token's letter, then the name of the key bound to its action
        auto token = hook::pattern("3C 59 7C ? 3C 7A 7F ? 0F BE C0 83 E8 61 50 E8 ? ? ? ? 50 E8");
        TokenHook = safetyhook::create_mid(token.get_first(8), [](SafetyHookContext& regs)
        {
            Token = char(regs.eax & 0xFF);
        });
        NameHook = safetyhook::create_mid(token.get_first(26), [](SafetyHookContext& regs)
        {
            if (!PadActive.load(std::memory_order_relaxed))
                return;
            const auto button = TokenButton(Token);
            if (button != None)
                regs.eax = reinterpret_cast<uintptr_t>(Names[Family.load(std::memory_order_relaxed)][button]);
        });
    }
}
