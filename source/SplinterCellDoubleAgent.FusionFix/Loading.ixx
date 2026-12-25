module;

#include "stdafx.h"
#include "Shared/PadInput.hpp"

export module Loading;

import ComVars;

constexpr std::array SkipKeys{ VK_RETURN, VK_SPACE, VK_ESCAPE };

bool SkipPressed = false;
uint32_t SkipButtons = 0;

// One bit for each button that is down or went down since the last look
uint32_t ReadSkipButtons()
{
    uint32_t buttons = 0;
    for (size_t i = 0; i < SkipKeys.size(); ++i)
    {
        if (GetAsyncKeyState(SkipKeys[i]) & 0x8001)
            buttons |= 1 << i;
    }
    XINPUT_STATE pad{};
    DWORD slot = 0;
    if (PadInput::Read(pad, slot) && (pad.Gamepad.wButtons & XINPUT_GAMEPAD_A))
        buttons |= 1 << SkipKeys.size();

    return IsGameForeground() ? buttons : 0;
}

// Each movie, the one of the loading screen too, was followed by a fixed pause of 0.2 seconds
export void InitLoadingMovies()
{
    auto pattern = hook::module_pattern(GetModuleHandleW(L"D3DDrv.dll"), "68 CD CC 4C 3E FF 15 ? ? ? ? 8B 4C 24 30 83 C4 04");
    injector::WriteMemory<float>(pattern.get_first(1), 0.0f, true);
}

export void InitLoading()
{
    const auto engine = GetModuleHandleW(L"Engine.dll");

    // After a level is loaded, the view is sent to every precache point of it, one frame for each direction, which only
    // takes time on a computer. The game goes on like in a level without such points: the pause, the loading screen and
    // the sound all end the usual way.
    auto pattern = hook::module_pattern(engine, "80 3D ? ? ? ? 00 0F 84 ? ? ? ? 8B ? 34 F3 0F 10 80 28 06 00 00");
    auto finished = hook::module_pattern(engine, "EB 0E C6 05 ? ? ? ? 00 C6 05 ? ? ? ? 01 8B");
    injector::MakeJMP(pattern.get_first(), finished.get_first(9), true);

    // The first frames of a level still show every character with spread arms, and most levels cover them with the page of
    // their first save right after. The last picture of the loading screen stays on during these frames.
    pattern = hook::module_pattern(engine, "80 3D ? ? ? ? 00 0F 84 ? ? ? ? 8B 0D ? ? ? ? 83 39 00");
    static const auto levelLoaded = *pattern.get_first<uint8_t*>(2);
    pattern = hook::module_pattern(engine, "F6 86 24 02 00 00 01 8B ? 34 8B 88 04 02 00 00");
    static auto PresentHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        static int hiddenFrames = 0;
        if (*levelLoaded)
            hiddenFrames = 5;
        if (hiddenFrames)
        {
            --hiddenFrames;
            *reinterpret_cast<uint8_t*>(regs.esi + 0x224) &= ~1; // nothing to present
        }
    });

    // Every new device or resolution started all of that again in the middle of a level: loading screen, pause and a
    // first picture with nothing but the sky.
    injector::MakeRET(GetProcAddress(engine, "?ResetPreCachePoint@FRenderInterface@@QAEXXZ"));

    // The window doesn't answer while a level loads. Windows covers it with a still copy after five seconds, which hides
    // the movie and takes the keys.
    DisableProcessWindowsGhosting();

    // The movie of the loading screen was always played to the end. It ends together with the loading now, unless it is a
    // briefing with voice lines: that one plays on until a button is pressed. A press during the loading counts too.
    // The button has to be let go first, the level would react to it otherwise.
    pattern = hook::module_pattern(engine, "3B 35 ? ? ? ? 0F 8D ? ? ? ? 8B 48 4C 8B 04 B5");
    static const auto voiceLines = *pattern.get_first<int*>(2);
    pattern = hook::module_pattern(engine, "53 FF 15 ? ? ? ? 83 C4 04 33 DB 83 C6 01 89 74 24 14");
    static const auto stopSound = **pattern.get_first<void(__cdecl**)(int)>(3);
    pattern = hook::module_pattern(engine, "A1 ? ? ? ? 8B 78 5C 33 ED 33 F6 33 DB 39 AF 88 00 00 00");
    static auto MovieStartHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        SkipPressed = false;
        SkipButtons = ReadSkipButtons(); // the press that started the level isn't one for the movie
    });
    pattern = hook::module_pattern(engine, "3D 02 01 00 00 74 0F 83 7C 24 10 00 74 08 85 ED 0F 85");
    static auto MovieHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        const auto buttons = ReadSkipButtons();
        SkipPressed |= (buttons & ~SkipButtons) != 0;
        SkipButtons = buttons;
        if (regs.eax == WAIT_TIMEOUT || (*voiceLines && (!SkipPressed || buttons)))
            return;
        if (regs.ebx)
            stopSound(regs.ebx);
        regs.ebx = 0;
        *reinterpret_cast<int*>(regs.esp + 0x10) = 1; // the voice lines are done
        regs.ebp = 1; // the movie is at its end
    });

    // Keys pressed during the movie waited for the level: the one that ended a briefing opened the pause menu there
    pattern = hook::module_pattern(engine, "6A FF 50 FF 15 ? ? ? ? A1 ? ? ? ? 50 FF 15 ? ? ? ? 89 35 ? ? ? ? 8B 0D ? ? ? ? 8B 11 68");
    static auto MovieKeysHook = safetyhook::create_mid(pattern.get_first(9), [](SafetyHookContext& regs)
    {
        MSG message;
        while (PeekMessageW(&message, nullptr, WM_KEYDOWN, WM_CHAR, PM_REMOVE))
            ;
    });
}
