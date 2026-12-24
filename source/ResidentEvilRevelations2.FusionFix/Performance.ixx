module;

#include <stdafx.h>
#include "rawinput.hpp"

export module Performance;

import ComVars;

// The window thread looked for messages without a pause and kept a whole processor core busy. On processors with few cores
// the game's other threads had to wait for it, which made frames late. It sleeps until a message arrives, at most 1 ms,
// because the game's thread also hands it work without a message.

class Performance
{
public:
    Performance()
    {
        WFP::onInitEvent() += []()
        {
            // The thread empties its message queue before its other work; a fast mouse (8 kHz) keeps the queue filled
            MessagePumpGuard::Install(GetModuleHandleW(nullptr));

            // bl = quit
            auto pattern = hook::pattern("0F 94 C3 84 DB 74 ? FF 15 ? ? ? ? 8B CE E8 ? ? ? ? 84 DB 74");
            static auto WindowThreadHook = safetyhook::create_mid(pattern.get_first(7), [](SafetyHookContext& regs)
            {
                if (!(regs.ebx & 0xFF))
                    MsgWaitForMultipleObjectsEx(0, nullptr, 1, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            });
        };
    }
} Performance;
