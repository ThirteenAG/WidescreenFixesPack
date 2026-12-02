module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Misc;

import ComVars;
import Hud;
import Window;
import Focus;
import Cinematics;
import Camera;
import Intro;
import NativeText;
import Updates;
import Startup;
import Renderer;

// The game's own Resolution option: the game steps its value through a fixed list of 13 modes (4:3 and three wide
// ones), names it with fixed texts and applies it at the next start. The option now steps through the monitor's
// modes, numbered after the game's own (13 on, below 1000: the game writes the value with at most three digits), shows
// the mode in the game's own text, and an accepted choice becomes the fix's resolution, which applies at the next
// start like the game's own. The game on its own starts such a value at 800x600.
namespace GameResolution
{
    constexpr int32_t First = 13;
    constexpr size_t MaxModes = 1000 - First;
    int32_t* Pending = nullptr;         // the option's value until it is applied, -1 when unchanged
    int32_t Current = -1;
    int16_t LabelText = 0;              // the text the option shows; its words become the mode
    std::vector<std::pair<int32_t, int32_t>> Modes;

    void ListModes()
    {
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &mode); ++i)
        {
            const std::pair<int32_t, int32_t> size{ int32_t(mode.dmPelsWidth), int32_t(mode.dmPelsHeight) };
            if (mode.dmBitsPerPel == 32 && size.first >= 640 && size.second >= 480 &&
                std::find(Modes.begin(), Modes.end(), size) == Modes.end())
                Modes.push_back(size);
        }
        std::sort(Modes.begin(), Modes.end());
        if (Modes.size() > MaxModes)
            Modes.erase(Modes.begin(), Modes.end() - MaxModes);
    }

    bool Listed(int32_t value)
    {
        return value >= First && size_t(value - First) < Modes.size();
    }

    int32_t ValueOf(int32_t width, int32_t height)
    {
        const auto it = std::find(Modes.begin(), Modes.end(), std::pair{ width, height });
        return it == Modes.end() ? -1 : First + int32_t(it - Modes.begin());
    }

    std::wstring Text()
    {
        const auto value = Pending && Listed(*Pending) ? *Pending : Current;
        if (!Listed(value))
            return std::to_wstring(Screen.nWidth) + L" x " + std::to_wstring(Screen.nHeight);
        const auto& [width, height] = Modes[value - First];
        return std::to_wstring(width) + L" x " + std::to_wstring(height);
    }

    int __cdecl Step(int32_t* value, int up)
    {
        if (Modes.empty())
            return LabelText;
        int32_t index = Listed(*value) ? *value - First : Listed(Current) ? Current - First : -1;
        const int32_t count = int32_t(Modes.size());
        if (index < 0)
            index = 0;
        else
            index = (index + (up ? 1 : count - 1)) % count;
        *value = First + index;
        return LabelText;
    }

    int __cdecl Label()
    {
        return LabelText;
    }

    void Init()
    {
        ListModes();
        // The option's steps (right and left) and its text
        auto right = hook::pattern("6A 01 68 ? ? ? ? E8 ? ? ? ? 83 C4 08 5F 89 06");
        auto left = hook::pattern("6A 00 68 ? ? ? ? E8 ? ? ? ? 83 C4 08 5F 89 06");
        Pending = *right.get_first<int32_t*>(3);
        injector::MakeCALL(right.get_first(7), Step, true);
        injector::MakeCALL(left.get_first(7), Step, true);
        auto label = hook::pattern("E8 ? ? ? ? 5F 89 06 5E 5B C3 E8 ? ? ? ? 50 57");
        const auto native = injector::GetBranchDestination(label.get_first()).as_int();
        auto table = hook::range_pattern(native, native + 0x60, "0F BF 04 45 ? ? ? ? C3");
        LabelText = (*table.get_first<int16_t*>(4))[0];
        injector::MakeCALL(label.get_first(), Label, true);

        // Accepting the page: the chosen mode becomes the fix's resolution
        const auto accept = [](SafetyHookContext&)
        {
            if (!Listed(*Pending))
                return;
            const auto& [width, height] = Modes[*Pending - First];
            FixSettings().Set("MAIN.ResX", std::to_string(width));
            FixSettings().Set("MAIN.ResY", std::to_string(height));
            Current = *Pending;     // the page shows the choice until the restart
        };
        static SafetyHookMid AcceptHook;
        auto accepted = hook::pattern("8B 0D ? ? ? ? 5F 89 0D ? ? ? ? C7 05 ? ? ? ? FF FF FF FF");
        if (!accepted.empty())
            AcceptHook = safetyhook::create_mid(accepted.get_first(), accept);
        else
            AcceptHook = safetyhook::create_mid(hook::pattern("5F 5E E9 ? ? ? ? E8 ? ? ? ? 85 C0 74 3B DB 05").get_first(), accept);
        NeoText::OptionValueText = [](uint32_t text, std::wstring& out)
        {
            if (text != uint32_t(uint16_t(LabelText)))
                return false;
            out = Text();
            return true;
        };
    }
}

class Misc
{
public:
    Misc()
    {
        WFP::onInitEvent() += []()
        {
            hook::pattern pattern;
            auto& settings = FixSettings();
            Screen.nWidth = settings.Int("MAIN.ResX");
            Screen.nHeight = settings.Int("MAIN.ResY");

            if (settings.Int("MAIN.WindowMode") == 2)
                std::tie(Screen.nWidth, Screen.nHeight) = GetDesktopRes();

            if (Screen.nWidth <= 0 || Screen.nHeight <= 0 || Screen.nWidth > 16384 || Screen.nHeight > 16384)
                std::tie(Screen.nWidth, Screen.nHeight) = GetDesktopRes();
            if (Screen.nWidth <= 0 || Screen.nHeight <= 0 || Screen.nWidth > 32767 || Screen.nHeight > 32767)
            {
                Screen.nWidth = 640;
                Screen.nHeight = 480;
            }

            // The switch over the RESOLUTION value; both exe versions share it, only the code before it differs
            auto pattern1 = hook::pattern("48 83 F8 0B C6 05 ? ? ? ? 00 0F 87");
            auto pattern2 = hook::pattern("1A 04 00 00 C6 05 ? ? ? ? 01 C7 05 ? ? ? ? 01 00 00 00");
            dword_6CACDC.SetAddress(*hook::get_pattern<int32_t*>("C7 05 ? ? ? ? 00 04 00 00 C7 05 ? ? ? ? 00 03 00 00", 2));
            dword_6CACE0.SetAddress(*hook::get_pattern<int32_t*>("C7 05 ? ? ? ? 00 04 00 00 C7 05 ? ? ? ? 00 03 00 00", 12));
            struct ResHook
            {
                void operator()(injector::reg_pack& regs)
                {
                    GameResolution::Current = GameResolution::ValueOf(Screen.nWidth, Screen.nHeight);
                    dword_6CACDC = Screen.nWidth;
                    dword_6CACE0 = Screen.nHeight;

                    Screen.fWidth = static_cast<float>(Screen.nWidth);
                    Screen.fHeight = static_cast<float>(Screen.nHeight);
                    Screen.fAspectRatio = Screen.fWidth / Screen.fHeight;
                    Screen.nWidth43 = static_cast<uint32_t>(Screen.fHeight * (4.0f / 3.0f));
                    Screen.fWidth43 = static_cast<float>(Screen.nWidth43);
                    Screen.fHudOffset = ((480.0f * Screen.fAspectRatio) - 640.0f) / 2.0f;
                    Screen.fHudOffsetReal = (Screen.fWidth - Screen.fHeight * (4.0f / 3.0f)) / 2.0f;
                    Screen.fHudScale = 1.0f / (((4.0f / 3.0f)) / (Screen.fAspectRatio));
                    Screen.nAspectRatioDiff = static_cast<int32_t>(Screen.fWidth / (((4.0f / 3.0f)) / (Screen.fAspectRatio)));
                }
            }; injector::MakeInline<ResHook>(pattern1.get_first(), pattern2.get_first(4));

            //forcing 4:3 aspect, maybe better to hook sub_4BC320
            pattern = hook::pattern("A3 ? ? ? ? A1 ? ? ? ? 85 C0 0F 84 ? ? ? ? 6A 01");
            injector::MakeNOP(pattern.get_first(0), 5, true);
            injector::WriteMemory<uint32_t>(pattern2.get_first<uint32_t>(17), 0, true);
            injector::WriteMemory<uint32_t>(reinterpret_cast<uint32_t*>(*pattern2.get_first<uint32_t>(13)), 0, true);

            pattern = hook::pattern("05 94 00 00 00 D9 5C 24 08");
            struct AspectHook
            {
                void operator()(injector::reg_pack& regs)
                {
                    regs.eax += 0x94;
                    *reinterpret_cast<int32_t*>(regs.eax - 0x4C) = Screen.nAspectRatioDiff;
                }
            }; injector::MakeInline<AspectHook>(pattern.get_first(0)); //0x41F45A

            // Mirrors are drawn into the shadow buffers, which are 256 or 512 pixels square at any resolution, so
            // at high resolutions a mirror shows big blocks. The buffers grow with the screen height, by powers of
            // two, so a mirror keeps the detail it has at 800x600.
            pattern = hook::pattern("83 FA 06 0F 9F C0 8B CF 48 25 00 FF FF FF 05 00 02 00 00 A3");
            static auto ShadowBufferSizeHook = safetyhook::create_mid(pattern.get_first(19), [](SafetyHookContext& regs)
            {
                const uint32_t base = regs.eax;
                const uint32_t height = static_cast<uint32_t>(std::max(Screen.nHeight, 0));
                uint32_t size = base;
                while (size < 2048 && size * 600 < base * height)
                    size *= 2;
                regs.eax = size;
            });

            GameResolution::Init();
            NeoStartup::Install();
            NeoHud::Install();
            NeoWindow::Install();
            NeoRenderer::Init();
            NeoFocus::Install();
            NeoCinema::Install();
            NeoCamera::Install();
            NeoIntro::Skip = FixSettings().Bool("MAIN.SkipIntro");
            NeoHud::PrepareRoot = NeoIntro::Finish;
            NeoText::Install();
            NeoUpdates::Install();

        };
    }
} Misc;
