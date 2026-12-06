module;

#include <stdafx.h>

export module MenuKeys;

// The keyboard's menu keys: the inventory, the pause menu, the shop and the item management between chapters move with
// the arrow keys and confirm with Enter or Space. There the keys bound to move forward/back/left/right (the player's
// own key configuration) move the cursor as well, and the key bound to the contextual action confirms, so the hands stay on the
// movement keys. Arrows, Enter and Space keep working. Keys bound to mouse buttons are left alone (the mouse already
// points and clicks in these screens), and every other screen (options, key configuration, title) is unchanged.
//
// The screens read the keyboard through the game's menu pad functions (arrows to the d-pad and stick bits, Enter and
// Space to the confirm bits, Esc and Backspace to the cancel bits) for presses, auto-repeat and holds; while one of
// these screens updates, the bound keys add the same bits there.
//
// An item picked up in the inventory (Z) is the exception: the game only lets go of it with Z again or the gamepad's
// confirm button, and puts it back with the gamepad's cancel button. The menu keys do both there as well.

namespace
{
    // Key configuration actions
    constexpr int ActForward = 0;
    constexpr int ActBack = 1;
    constexpr int ActLeft = 2;
    constexpr int ActRight = 3;
    constexpr int ActAction = 15; // contextual action

    // Menu pad bits the arrow keys produce (d-pad | left stick)
    constexpr uint32_t BitUp = 0x10010;
    constexpr uint32_t BitRight = 0x20020;
    constexpr uint32_t BitDown = 0x40040;
    constexpr uint32_t BitLeft = 0x80080;

    constexpr int LastKeyboardCode = 97; // key codes above are mouse buttons and wheel

    constexpr uint32_t InConfirmBits = 0x5B4;    // input manager: confirm bits
    constexpr uint32_t InKeyboardPlayer = 0x614; // input manager: the player on the keyboard
    constexpr uint32_t ChPlayer = 0x2D9C;        // character: its player

    GameRef<uintptr_t> Input;
    GameRef<uintptr_t> KeyConfig;
    using KeyCodeFn = int(__fastcall*)(uintptr_t keyConfig, void* edx, int action);
    using CodeStateFn = bool(__fastcall*)(uintptr_t input, void* edx, int code);
    KeyCodeFn KeyCode = nullptr;
    CodeStateFn CodePressed = nullptr;
    CodeStateFn CodeRepeat = nullptr;
    CodeStateFn CodeHeld = nullptr;

    int Active = 0;      // a screen that takes the bound keys is updating
    double LastUse = 0.0;

    struct Binding
    {
        int action;
        uint32_t bits;   // 0: confirm
        bool armed;      // released since the screen opened: a key held from gameplay doesn't move the cursor
    };
    Binding Bindings[] =
    {
        { ActForward, BitUp, false },
        { ActBack, BitDown, false },
        { ActLeft, BitLeft, false },
        { ActRight, BitRight, false },
        { ActAction, 0, false },
    };

    double Now()
    {
        static LARGE_INTEGER freq{};
        if (!freq.QuadPart)
            QueryPerformanceFrequency(&freq);
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return double(c.QuadPart) / double(freq.QuadPart);
    }

    int BoundKey(int action)
    {
        int code = KeyCode(KeyConfig, nullptr, action);
        return code > 0 && code <= LastKeyboardCode ? code : 0;
    }

    void UpdateArmed()
    {
        uintptr_t input = Input;
        double now = Now();
        bool fresh = now - LastUse > 0.25;
        LastUse = now;
        for (auto& b : Bindings)
        {
            int code = BoundKey(b.action);
            bool held = code && CodeHeld(input, nullptr, code);
            if (fresh)
                b.armed = !held;
            else if (!held)
                b.armed = true;
        }
    }

    uint32_t BoundBits(CodeStateFn state)
    {
        uintptr_t input = Input;
        if (!Active || !input)
            return 0;
        UpdateArmed();
        uint32_t bits = 0;
        for (auto& b : Bindings)
        {
            int code = BoundKey(b.action);
            if (!b.armed || !code || !state(input, nullptr, code))
                continue;
            bits |= b.bits ? b.bits : *reinterpret_cast<uint32_t*>(input + InConfirmBits);
        }
        return bits;
    }

    SafetyHookInline MenuPressedHook, MenuRepeatHook, MenuHeldHook;
    uint32_t __fastcall MenuPressed(uintptr_t input, void* edx, char withCancel)
    {
        return MenuPressedHook.unsafe_thiscall<uint32_t>(input, withCancel) | BoundBits(CodePressed);
    }

    uint32_t __fastcall MenuRepeat(uintptr_t input, void* edx, char withCancel)
    {
        return MenuRepeatHook.unsafe_thiscall<uint32_t>(input, withCancel) | BoundBits(CodeRepeat);
    }

    uint32_t __fastcall MenuHeld(uintptr_t input, void* edx)
    {
        return MenuHeldHook.unsafe_thiscall<uint32_t>(input) | BoundBits(CodeHeld);
    }

    struct Scope
    {
        bool on;
        explicit Scope(bool on) : on(on) { Active += on; }
        ~Scope() { Active -= on; }
    };

    // The inventory (character + 0x2654): its state at +4 is above 2 while it is open
    SafetyHookInline InventoryHook;
    char __fastcall InventoryUpdate(uintptr_t inventory, void* edx, uintptr_t ch, uintptr_t pad)
    {
        Scope scope(*reinterpret_cast<uint8_t*>(inventory + 4) > 2);
        return InventoryHook.unsafe_thiscall<char>(inventory, ch, pad);
    }

    // The inventory while an item is being moved, after the pad's pressed bits are read (edi)
    SafetyHookMid MoveItemHook;
    void MoveItem(SafetyHookContext& regs)
    {
        uintptr_t input = Input;
        uintptr_t ch = *reinterpret_cast<uintptr_t*>(regs.esp + 0x10);
        if (*reinterpret_cast<uint8_t*>(ch + ChPlayer) == *reinterpret_cast<uint32_t*>(input + InKeyboardPlayer))
            regs.edi |= MenuPressed(input, nullptr, 0);
    }

    SafetyHookInline PauseHook, ShopHook, ItemBoxHook;
    int __fastcall PauseUpdate(uintptr_t unit, void* edx)
    {
        Scope scope(true);
        return PauseHook.unsafe_thiscall<int>(unit);
    }

    int __fastcall ShopUpdate(uintptr_t unit, void* edx)
    {
        Scope scope(true);
        return ShopHook.unsafe_thiscall<int>(unit);
    }

    int __fastcall ItemBoxUpdate(uintptr_t unit, void* edx)
    {
        Scope scope(true);
        return ItemBoxHook.unsafe_thiscall<int>(unit);
    }
}

export namespace MenuKeys
{
    void Init()
    {
        // A key state by action (action, player): key configuration, its getter and the input manager
        auto pattern = hook::pattern("8B 4C 24 04 51 8B 0D ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 50 E8");
        KeyConfig.SetAddress(*pattern.get_first<uintptr_t*>(7));
        KeyCode = (KeyCodeFn)injector::GetBranchDestination(pattern.get_first(11)).as_int();
        Input.SetAddress(*pattern.get_first<uintptr_t*>(18));

        // A key state by key code: pressed (+0x160), auto-repeat (+0x1C0) and held (+0x120) bits of the keyboard
        auto codeState = [](const char* offset) -> CodeStateFn
        {
            auto p = hook::pattern(std::format("8B 80 E8 05 00 00 69 C0 30 02 00 00 8B D1 C1 EA 05 03 C2 8B 15 ? ? ? ? 8B 84 82 {} 01 00 00 83 E1 1F D3 E8 24 01 C2 04 00", offset));
            return (CodeStateFn)p.get_first(-0x34);
        };
        CodePressed = codeState("60");
        CodeRepeat = codeState("C0");
        CodeHeld = codeState("20");

        // The menu pad's keyboard part: pressed and auto-repeat (the inventory reads both here), held
        pattern = hook::pattern("8B 0D ? ? ? ? 57 E8 ? ? ? ? 8B 0D ? ? ? ? 0B D8 57 89 5C 24 14 E8");
        MenuPressedHook = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(7)).as_int(), MenuPressed);
        MenuRepeatHook = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(25)).as_int(), MenuRepeat);
        pattern = hook::pattern("8A 91 DC 05 00 00 84 D2 53 56 8B 35");
        MenuHeldHook = safetyhook::create_inline(pattern.get_first(), MenuHeld);

        // The screens that take the bound keys
        pattern = hook::pattern("51 56 8B F1 C6 46 7E 00 A1 ? ? ? ? 8B 48 20 69 C9 40 59 00 00");
        InventoryHook = safetyhook::create_inline(pattern.get_first(), InventoryUpdate);
        pattern = hook::pattern("8B F1 8B 0D ? ? ? ? 6A 5A E8 ? ? ? ? 84 C0 8B 0D ? ? ? ? 74 06 0B B9 B4 05 00 00 0F B6 46 05");
        MoveItemHook = safetyhook::create_mid(pattern.get_first(31), MoveItem);
        pattern = hook::pattern("A1 ? ? ? ? F7 80 34 04 01 00 00 05 00 00 56 8B F1 75 67 E8 ? ? ? ? 0F B6 46 14");
        PauseHook = safetyhook::create_inline(pattern.get_first(), PauseUpdate);
        pattern = hook::pattern("A1 ? ? ? ? 53 55 56 57 8B B8 D8 05 00 00 6A FF 57 8B F1 E8 ? ? ? ? 6A FF 57 8B CE 8B E8 E8 ? ? ? ? 8B CE 8B F8 E8 ? ? ? ? 0F B6 46 15 33 DB 83 F8 28");
        ShopHook = safetyhook::create_inline(pattern.get_first(), ShopUpdate);
        pattern = hook::pattern("A1 ? ? ? ? F7 80 34 04 01 00 00 05 00 00 55 8B E9 0F 85 ? ? ? ? 8B 45 14 25 FF 00 00 00 83 F8 28");
        ItemBoxHook = safetyhook::create_inline(pattern.get_first(), ItemBoxUpdate);
    }
}
