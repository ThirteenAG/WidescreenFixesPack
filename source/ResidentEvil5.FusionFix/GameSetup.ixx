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
    }
}
