module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Intro;

namespace UILegalsScreen
{
    struct Layer
    {
        uint8_t pad[0xE8];
        int32_t m_State;
        bool m_SkipLegals;
    };

    SafetyHookInline InitHook{};
    void __fastcall Init(Layer* screen)
    {
        InitHook.thiscall(screen);

        // The game's own way past the startup screens, used by its debug start options: the layer hides on its first
        // update instead of showing the legal screen
        screen->m_SkipLegals = true;
    }
}

class Intro
{
public:
    Intro()
    {
        WFP::onInitEvent() += []()
        {
            if (!FixSettings().Bool("MAIN.SkipIntro"))
                return;

            // LANoire::StartUp: the logo movie is played to its end before the game goes on loading; the jump leaves
            // out the movie and its preparation, as the debug start options do
            auto pattern = hook::pattern("8B 0D ? ? ? ? 8B 11 8B 82 78 04 00 00 FF D0 68 ? ? ? ? E8 ? ? ? ? D9 E8");
            injector::WriteMemory<uint16_t>(pattern.get_first(0), 0x35EB, true);

            // UILegalsScreen::Init
            pattern = hook::pattern("56 8B F1 8B 86 E0 00 00 00 85 C0 74 04 66 FF 40 04 8B 8E B4 00 00 00 85 C9 74 19");
            UILegalsScreen::InitHook = safetyhook::create_inline(pattern.get_first(0), UILegalsScreen::Init);
        };
    }
} Intro;
