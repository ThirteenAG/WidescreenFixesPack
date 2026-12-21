module;

#include "stdafx.h"
#ifdef ASI_OVERLAY
#include "Shared/RWGTA/DefinitiveOverlay.hpp"
#endif

export module DevOverlay;

#ifdef ASI_OVERLAY
export bool DebugMessage(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    return DefinitiveOverlay::Message(hwnd, msg, w, l);
}

namespace
{
    using namespace DefinitiveOverlay;

    uintptr_t UpdatePad(uint8_t* pad)
    {
        auto result = padHook.ccall<uintptr_t>(pad);
        FilterPad(pad, 84);
        return result;
    }

    void Install()
    {
        // The game copies the view to the Unreal transform in this block.
        viewHook = safetyhook::create_mid(Find("F3 0F 10 47 38 F3 0F 11 87 28 E9 00 00 F3 0F 10 77 3C F3 0F 11 87 54 06 00 00"), [](SafetyHookContext& c)
        {
            Camera(*reinterpret_cast<Matrix*>(c.rdi + 8));
        });
        padHook = safetyhook::create_inline(Find("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50 0F 10 41 38 0F B7 41 60 48 8D B9 B6 00 00 00"), UpdatePad);

        auto clock = Find("44 0F B6 05 ? ? ? ? 44 0F B6 0D ? ? ? ? 44 03 C1 41 83 F8 3C 7C");
        auto hours = Relative<uint8_t>(clock + 12);
        auto minutes = Relative<uint8_t>(clock + 4);
        auto scale = Relative<float>(Find("F3 0F 10 05 ? ? ? ? 0F 2F 05 ? ? ? ? 73 0C F3 0F 58 C0 F3 0F 11 05 ? ? ? ? C3", 4));
        auto force = Find("66 89 0D ? ? ? ? 66 89 0D ? ? ? ? 66 89 0D ? ? ? ? 66 83 F9 02 74 1C 66 83 F9 05");
        auto current = Relative<int16_t>(force + 17);
        auto weapons = Find("40 53 48 83 EC 20 0F B6 05 ? ? ? ? 48 8D 1D ? ? ? ? 48 69 C8 78 01 00 00 45 33 C0 48 8B 0C 19 41 8D 50 01 E8");
        auto index = Relative<uint8_t>(weapons + 9);
        auto players = Relative<uint8_t>(weapons + 16);
        actions = {
            { "Restore health", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 48 8D 15 ? ? ? ? 48 69 C8 78 01 00 00 48 8B 04 11 C7 80 30 04 00 00 00 00 C8 42", -111)) },
            { "Restore armour", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 48 8D 0D ? ? ? ? 48 69 C0 78 01 00 00 48 8B 04 08 C7 80 34 04 00 00 00 00 C8 42 48 83 C4 48 C3", -109)) },
            { "Give weapons", reinterpret_cast<void(*)()>(weapons) },
            { "Add two stars", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 48 69 C8 78 01 00 00 48 8D 05 ? ? ? ? 48 8B 0C 01 48 8B 81 A8 07 00 00 48 85 C0 74 37 8B 40 18 BA 06 00 00 00", -109)) },
            { "Clear wanted level", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 4C 8D 05 ? ? ? ? 48 69 C0 78 01 00 00 4A 8B 84 00 ? ? ? ? 48 8B 90 A8 07 00 00 48 85 D2 0F 84 07", -111)) },
            { "Spawn Rhino", reinterpret_cast<void(*)()>(Find("48 89 5C 24 18 55 57 41 56 48 8D 6C 24 B9 48 81 EC D0 00 00 00 48 8B 3D ? ? ? ? 4C 8D 35 ? ? ? ? 33 DB 48 85 FF 74 5D")) },
            { "Add $250,000", reinterpret_cast<void(*)()>(Find("48 83 EC 48 0F B6 05 ? ? ? ? 48 69 C8 78 01 00 00 48 8D 05 ? ? ? ? 81 04 01 90 D0 03 00")) }
        };
        WFP::onGameProcessEvent() += [=]()
        {
            auto player = *reinterpret_cast<uint8_t**>(players + 376 * *index);
            Travel<false>(player, player && player[1184], 1176);
            Process(hours, minutes, scale, current, reinterpret_cast<void(*)(int16_t)>(force), player != nullptr);
        };
        Init({ "Sunny", "Cloudy", "Rainy", "Foggy" });
    }

    struct Registration
    {
        Registration()
        {
            WFP::onInitEvent() += Install;
        }
    } registration;
}
#endif
