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

    uintptr_t UpdatePad(uint8_t* pad, int16_t index)
    {
        auto result = padHook.ccall<uintptr_t>(pad, index);
        std::lock_guard lock(cameraMutex);
        if (menuOpen || FreeCamera::BlocksGameInput())
            std::memset(pad + 56, 0, 96);
        return result;
    }

    void Install()
    {
        // CCamera::Process has finished the view. Derived matrices and the Unreal transform follow.
        viewHook = safetyhook::create_mid(Find("E8 ? ? ? ? 45 0F B6 C7 48 8B CB E8 ? ? ? ? 8B 83 60 08 00 00"), [](SafetyHookContext& c)
        {
            Camera(*reinterpret_cast<Matrix*>(c.rcx + 2096));
        });
        padHook = safetyhook::create_inline(Find("4C 8B DC 55 41 55 41 56 49 8D AB 08 F8 FF FF 48 81 EC E0 08 00 00 48 8B 05"), UpdatePad);

        auto clock = Find("0F B6 3D ? ? ? ? 0F B6 1D ? ? ? ? 03 F9 48 89 74 24 48 0F B6 35 ? ? ? ? 4C 89 74 24 50 44 8B F1 83 FF 3C");
        auto hours = Relative<uint8_t>(clock + 24);
        auto minutes = Relative<uint8_t>(clock + 3);
        auto scale = Relative<float>(Find("0F 2F 0D ? ? ? ? 73 0C F3 0F 58 C9 F3 0F 11 0D ? ? ? ? C3", 17));
        auto force = Find("66 89 0D ? ? ? ? B8 F7 FF 00 00 66 89 0D ? ? ? ? 66 89 0D ? ? ? ? 66 83 E9 08 66 85 C8");
        auto current = Relative<int16_t>(force + 22);
        auto health = Find("0F B6 15 ? ? ? ? 4C 8D 05 ? ? ? ? 48 69 CA C0 01 00 00 42 81 84 01 E8 00 00 00 90 D0 03 00");
        auto index = Relative<uint8_t>(health + 3);
        auto players = Relative<uint8_t>(health + 10);
        auto spawn = Relative<void(int)>(Find("B9 B0 01 00 00 E9 ? ? ? ? CC CC CC CC CC CC B9 F8 01 00 00 E9", 6));
        actions = {
            { "Health, armour and $250,000", reinterpret_cast<void(*)()>(health) },
            { "Weapon set 1", reinterpret_cast<void(*)()>(Find("40 53 48 83 EC 20 45 33 C0 B9 4B 01 00 00 41 8D 50 02 E8 ? ? ? ? 45 33 C0 B9 50 01 00")) },
            { "Clear wanted level", reinterpret_cast<void(*)()>(Find("40 53 48 83 EC 20 0F B6 05 ? ? ? ? 48 8D 0D ? ? ? ? 48 69 C0 C0 01 00 00 48 8B 04 08 48 8B 98 F0 05 00 00 33 C0 48 85 DB 74 05 48 8B 1B EB 03 48 8B D8 39 05 ? ? ? ? 7D 0C 89 05 ? ? ? ? 89 05 ? ? ? ? 33 D2 48 8B CB E8 ? ? ? ? 48 8B CB 48 83 C4 20 5B E9")) },
            { "Spawn Rhino", [spawn] { spawn(432); } },
            { "Spawn Bloodring Banger", [spawn] { spawn(504); } }
        };
        WFP::onGameProcessEvent() += [=]()
        {
            auto player = *reinterpret_cast<uint8_t**>(players + 448 * *index);
            Process(hours, minutes, scale, current, reinterpret_cast<void(*)(int16_t)>(force),
                player && *reinterpret_cast<void**>(player + 1520));
        };
        Init({ "Extra sunny LA", "Sunny LA", "Extra sunny smog LA", "Sunny smog LA", "Cloudy LA",
            "Sunny SF", "Extra sunny SF", "Cloudy SF", "Rainy SF", "Foggy SF", "Sunny Vegas", "Extra sunny Vegas",
            "Cloudy Vegas", "Extra sunny countryside", "Sunny countryside", "Cloudy countryside", "Rainy countryside",
            "Extra sunny desert", "Sunny desert", "Sandstorm" });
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

