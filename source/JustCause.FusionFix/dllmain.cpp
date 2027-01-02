#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/WidescreenFixConflict.hpp"

import Misc;

// The fix is made for the build sold on Steam and GOG and for the boxed version 1.0 (the Polish release). Both are
// recognised by the function that shows the loading screen, whose stack size differs between them. In any other build
// the code may differ in places the fix changes, so the player is told which version is needed and the game closes.
bool IsSupportedVersion()
{
    return !find_pattern(
        "6A FF 64 A1 00 00 00 00 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 44 53 55 56 8B F1 8B 46 20 33 DB 3B C3 57 7E 07",
        "6A FF 64 A1 00 00 00 00 68 ? ? ? ? 50 64 89 25 00 00 00 00 81 EC 24 01 00 00 53 55 56 8B F1 8B 46 20 33 DB 3B C3 57 7E 07").empty();
}

void Init()
{
    if (!IsSupportedVersion())
    {
        MessageBoxW(nullptr,
            L"This version of Just Cause is not supported by Fusion Fix.\n\n"
            L"Fusion Fix requires the Steam or GOG release of Just Cause, or the boxed version 1.0.\n\n"
            L"The game will now close.",
            L"Just Cause Fusion Fix", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
        ExitProcess(0);
    }

    WFP::onInitEvent().executeAll();
}

ASI_SETTINGS_EXPORT(FixSettings())

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        if (WidescreenFixConflict::Found())
            return;
        WindowedModeWrapper::EnableDpiAwareness();
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("C7 46 08 ? ? ? ? C7 46 0C ? ? ? ? 88 5E 18"));
    });
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        if (!IsUALPresent())
            InitializeASI();
    }
    return TRUE;
}
