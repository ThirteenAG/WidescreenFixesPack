module;

#include <stdafx.h>
#include "minidx8/d3d8.h"

export module LitWindows;

import ComVars;

// Buildings at night: a lit window texture under the facade shows through where the facade texture is transparent.
// The first texture stage writes the facade to TEMP, the second one passes on the alpha that masks the windows. It
// asks for CURRENT, which holds the first texture's alpha on the console, but the vertex alpha on PC: always opaque,
// so the windows stay dark. TEMP has the facade's alpha.
class LitWindowsInit
{
public:
    LitWindowsInit()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("6A 01 6A 05 6A 01 50 FF 91 FC 00 00 00 A1 ? ? ? ? 8B 10 6A 02 6A 04 6A 01");
            injector::WriteMemory<uint8_t>(pattern.get_first(1), D3DTA_TEMP, true);
        };
    }
} LitWindowsInit;
