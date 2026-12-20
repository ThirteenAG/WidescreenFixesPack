module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module GameSetup;

// The NETWORK screen before a story chapter (Continue, Chapter Select): MAIN.LocalByDefault (live) opens it with
// NETWORK SELECTION on LOCAL instead of ONLINE. The game picks ONLINE each time the screen opens while online play is
// available and keeps the row's choice only for that game; the row stays changeable.

namespace
{
    constexpr uint32_t NetworkLocal = 0; // NETWORK SELECTION: 0 LOCAL, 1 ONLINE

    GameRef<uintptr_t> Session;
    SafetyHookMid ContinueTimerHook;
    SafetyHookMid ContinueChoiceHook;

    bool LocalContinue()
    {
        auto session = Session.get();
        auto state = session ? *reinterpret_cast<uintptr_t*>(session + 0x1042C) : 0;
        if (!state || *reinterpret_cast<uint8_t*>(state + 0x56C))
            return false;

        // Only the player who owns the decision gets the Yes/No menu.
        return *reinterpret_cast<int*>(state + 0x574) == *reinterpret_cast<int*>(state + 0x578);
    }

    void ApplyAutoContinue()
    {
        const bool on = FixSettings().Int("MAIN.AutoContinue") != 0;
        (void)(on ? ContinueChoiceHook.enable() : ContinueChoiceHook.disable());
        (void)(on ? ContinueTimerHook.enable() : ContinueTimerHook.disable());
    }
}

export namespace GameSetup
{
    void Init()
    {
        // The screen's setup: the NETWORK SELECTION value (eax) is stored at +0x18C, with ONLINE when online play is
        // available
        auto pattern = hook::pattern("F6 D8 C7 86 9C 01 00 00 02 00 00 00 BF 03 00 00 00 89 BE AC 01 00 00 6A 01 1B C0 83 C0 01");
        static auto NetworkHook = safetyhook::create_mid(pattern.get_first(30), [](SafetyHookContext& regs)
        {
            static auto& localByDefault = FixSettings().Int("MAIN.LocalByDefault");
            if (localByDefault)
                regs.eax = NetworkLocal;
        });

        // uIdGameover00 counts 120 ticks before accepting input. Its layout has a separate
        // animation clock, so finishing the input delay immediately keeps the question hidden.
        auto timer = hook::pattern("8B 15 ? ? ? ? F3 0F 10 42 20 F3 0F 58 86 98 01 00 00 0F 2F 05 ? ? ? ? F3 0F 11 86 98 01 00 00 0F 82 ? ? ? ? 88 9E 94 01 00 00 A1 ? ? ? ?");
        Session.SetAddress(*timer.get_first<uintptr_t*>(47));
        ContinueTimerHook = safetyhook::create_mid(timer.get_first(), [](SafetyHookContext& regs)
        {
            if (LocalContinue())
                *reinterpret_cast<float*>(regs.esi + 0x198) = 120.0f;
        }, SafetyHookMid::StartDisabled);

        // After the game checks for errors, select Yes and include Confirm in this menu's
        // input only. The game records the choice and runs its usual checkpoint transition.
        auto choice = hook::pattern("6A 00 68 CB 00 00 00 E8 ? ? ? ? 8B 15 ? ? ? ? 85 BA B4 05 00 00 0F 85");
        ContinueChoiceHook = safetyhook::create_mid(choice.get_first(18), [](SafetyHookContext& regs)
        {
            if (LocalContinue())
            {
                *reinterpret_cast<int*>(regs.esi + 0x190) = 0;
                regs.edi |= *reinterpret_cast<uint32_t*>(regs.edx + 0x5B4);
            }
        }, SafetyHookMid::StartDisabled);
        ApplyAutoContinue();
        FixSettings().OnChange("MAIN.AutoContinue", ApplyAutoContinue);
    }
}
