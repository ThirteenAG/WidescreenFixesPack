module;

#include <stdafx.h>

export module x_basicmodesmfc;

import ComVars;

export void InitX_BasicModesMFC()
{
    // Menu cursor bounds, see UpdateCursorBounds
    auto pattern = hook::module_pattern(GetModuleHandle(L"X_BasicModesMFC"), "51 68 00 00 20 44 E8 ? ? ? ? 51 D9 1C 24 6A 00 E8 ? ? ? ? D9 5C 24 ? 8B 54 24 ? 52 68 00 00 F0 43 E8 ? ? ? ? 51 D9 1C 24 6A 00 E8"); // X_MenuModeBase::update
    injector::MakeCALL(pattern.get_first(6), ClampCursorRight, true); //0x100060AA
    injector::MakeCALL(pattern.get_first(17), ClampCursorLeft, true);
    injector::MakeCALL(pattern.get_first(36), ClampCursorBottom, true);
    injector::MakeCALL(pattern.get_first(47), ClampCursorTop, true);

    // Slot zero uses the level's 4:3 loading artwork. The other slots contain
    // the whole game view resampled to the same 256x192 texture.
    pattern = hook::module_pattern(GetModuleHandle(L"X_BasicModesMFC"), "8B 89 49 01 00 00 89 8A 60 01 00 00 8B 56 2D");
    auto SetPreviewHeight = [](SafetyHookContext& regs)
    {
        if (*(uint32_t*)(regs.esi + 0x0C) != 0)
            regs.ecx = std::bit_cast<uint32_t>(std::bit_cast<float>(regs.ecx) * Screen.fAspectScaleY / Screen.fAspectScaleX);
    };
    static auto SavePreviewHook = safetyhook::create_mid(pattern.count(2).get(0).get<void>(6), SetPreviewHeight);
    static auto LoadPreviewHook = safetyhook::create_mid(pattern.get(1).get<void>(6), SetPreviewHeight);
}
