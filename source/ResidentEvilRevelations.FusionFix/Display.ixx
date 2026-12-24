module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Display;

import ComVars;

// The resolution list, the render resolution and the window.

namespace
{
    HWND StyledWindow = nullptr;

    void ApplyWindowStyle(HWND window)
    {
        if (window == StyledWindow)
            return;
        DWORD process = 0;
        RECT client{};
        GetWindowThreadProcessId(window, &process);
        if (process != GetCurrentProcessId() || GetWindow(window, GW_OWNER) ||
            (GetWindowLong(window, GWL_STYLE) & WS_CHILD) || !GetClientRect(window, &client) ||
            client.right < 320 || client.bottom < 200)
            return;
        StyledWindow = window;
        WindowedModeWrapper::GameHWND = window;
        WindowedModeWrapper::SetWindowLongA_Hook(window, GWL_STYLE, GetWindowLong(window, GWL_STYLE));
    }

    BOOL WINAPI ShowWindowHook(HWND window, int command)
    {
        const auto result = ShowWindow(window, command);
        if (command != SW_HIDE && IsWindowVisible(window))
            ApplyWindowStyle(window);
        return result;
    }

    BOOL CALLBACK EnumWindowsProc(HWND window, LPARAM)
    {
        if (IsWindowVisible(window))
            ApplyWindowStyle(window);
        return TRUE;
    }

    // The refresh rates of the display options. The game keeps one list of all rates of the monitor and offered the first
    // entries of it, as many as the selected resolution has modes, whatever rates those are: a resolution with one mode
    // only got the list's first rate. The options use the whole list here and skip the rates the resolution doesn't have.
    namespace RefreshRates
    {
        constexpr int ListSize = 32;
        constexpr uintptr_t ModeCount = 0x443414, Modes = 0x43D814, ModeSize = 92, ModeRate = 64, ModeHz = 88;
        constexpr uintptr_t Rates = 0x443C20, Resolutions = 0x447DD4;

        SafetyHookInline shCount, shIndexOf, shUpdate;
        const uintptr_t* pDisplay = nullptr;
        int selectedResolution = 0;
        int shownRate = 0;
        int wantedRate = 0;  // the rate last chosen: kept while going through resolutions that don't have it

        const char* Rate(uintptr_t display, int index)
        {
            return *reinterpret_cast<const char* const*>(display + Rates + index * 8);
        }

        int Count(uintptr_t display)
        {
            int count = 0;
            while (count < ListSize && Rate(display, count))
                ++count;
            return count;
        }

        // The mode of the resolution at the rate, or null
        const float* Find(uintptr_t display, int resolution, int rate)
        {
            const auto name = *reinterpret_cast<const char* const*>(display + Resolutions + resolution * 8);
            const auto count = *reinterpret_cast<const uint32_t*>(display + ModeCount);
            for (uint32_t i = 0; i < count; ++i)
            {
                const auto mode = display + Modes + i * ModeSize;
                if (!strcmp(reinterpret_cast<const char*>(mode), name) &&
                    !strcmp(reinterpret_cast<const char*>(mode + ModeRate), Rate(display, rate)))
                    return reinterpret_cast<const float*>(mode + ModeHz);
            }
            return nullptr;
        }

        // The rate of the resolution closest to the wanted one, the higher of two equally close ones
        int Closest(uintptr_t display, int resolution, int wanted)
        {
            const int count = Count(display);
            const float hz = wanted >= 0 && wanted < count ? static_cast<float>(atof(Rate(display, wanted))) : 60.0f;
            int best = 0;
            float bestHz = 0.0f;
            for (int i = 0; i < count; ++i)
            {
                const auto rate = Find(display, resolution, i);
                if (!rate)
                    continue;
                const float distance = std::abs(*rate - hz), bestDistance = std::abs(bestHz - hz);
                if (bestHz == 0.0f || distance < bestDistance || (distance == bestDistance && *rate > bestHz))
                {
                    best = i;
                    bestHz = *rate;
                }
            }
            return best;
        }

        int __fastcall CountRates(uintptr_t display, void*, int resolution)
        {
            selectedResolution = resolution;
            return Count(display);
        }

        // Left and right: the game took the neighbour in the list (left = the next entry). The next lower or higher rate of
        // the resolution instead, starting over at the ends.
        int __fastcall IndexOfRate(uintptr_t display, void*, const char* name, int id)
        {
            const int index = shIndexOf.unsafe_thiscall<int>(display, name, id);
            const int count = Count(display);
            const float direction = count > 2 && index == (shownRate + 1) % count ? -1.0f : 1.0f;
            const auto shown = Find(display, selectedResolution, shownRate);
            if (!shown)
                return Closest(display, selectedResolution, shownRate);
            // next: the closest one in the direction; first: the one at the other end
            int next = -1, first = shownRate;
            float nextHz = 0.0f, firstHz = *shown;
            for (int i = 0; i < count; ++i)
            {
                const auto rate = Find(display, selectedResolution, i);
                if (!rate)
                    continue;
                if ((*rate - *shown) * direction > 0.0f && (next < 0 || (*rate - nextHz) * direction < 0.0f))
                {
                    next = i;
                    nextHz = *rate;
                }
                if ((*rate - firstHz) * direction < 0.0f)
                {
                    first = i;
                    firstHz = *rate;
                }
            }
            return next < 0 ? first : next;
        }

        // The options' text: runs when the page opens and after each change
        int __fastcall UpdateText(uintptr_t page, void*)
        {
            const auto options = *reinterpret_cast<const uintptr_t*>(page + 0x290);
            const int resolution = *reinterpret_cast<const int*>(options + 0x140);
            int& rate = *reinterpret_cast<int*>(options + 0x144);
            const auto display = *pDisplay;
            if (rate != shownRate)
                wantedRate = rate;
            if (wantedRate >= 0 && wantedRate < Count(display) && Find(display, resolution, wantedRate))
                rate = wantedRate;
            else
                rate = Closest(display, resolution, wantedRate);
            shownRate = rate;
            return shUpdate.unsafe_thiscall<int>(page);
        }

        void Install()
        {
            auto pattern = hook::pattern("8B 2D ? ? ? ? 8B BB 90 02 00 00 8B CD E8");
            pDisplay = *pattern.get_first<const uintptr_t*>(2);
            pattern = hook::pattern("83 EC 08 8B 44 24 0C 53 55 8B AC C1 D4 7D 44 00");
            shCount = safetyhook::create_inline(pattern.get_first(), CountRates);
            pattern = hook::pattern("53 55 56 57 8B 7C 24 14 33 ED 33 C0 8D B1 20 3C 44 00");
            shIndexOf = safetyhook::create_inline(pattern.get_first(), IndexOfRate);
            pattern = hook::pattern("55 8B EC 83 E4 F8 81 EC 90 04 00 00 53 55 56 8B D9 83 BB C4 02 00 00 00");
            shUpdate = safetyhook::create_inline(pattern.get_first(), UpdateText);
        }
    }
}

class Display
{
public:
    Display()
    {
        WFP::onInitEvent() += []()
        {
            // The resolution list: the game offers a fixed list; the fix gives it every mode of the monitor
            struct ResList
            {
                uint32_t stringPtr;
                uint32_t index;
            };
            static std::vector<std::string> strList;
            static std::vector<ResList> resList;
            GetResolutionsList(strList);
            for (size_t i = 0; i < strList.size(); i++)
            {
                uint32_t w = 0, h = 0;
                if (sscanf_s(strList[i].c_str(), "%ux%u", &w, &h) == 2 && w >= 640 && h >= 480)
                    resList.push_back({ (uint32_t)strList[i].data(), static_cast<uint32_t>(i) });
            }
            if (resList.empty())
            {
                strList.emplace_back("640x480");
                resList.push_back({ (uint32_t)strList.back().data(), static_cast<uint32_t>(strList.size() - 1) });
            }

            auto listRefs = hook::pattern("C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? EB 08 8D A4 24 00 00 00 00 90 83 BE");
            auto listRefs2 = hook::pattern("C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? 8B FF");
            injector::WriteMemory(listRefs.get_first(4), resList.data(), true);
            injector::WriteMemory(listRefs.get_first(8 + 4), resList.size(), true);
            injector::WriteMemory(listRefs2.get_first(4), resList.data(), true);
            injector::WriteMemory(listRefs2.get_first(8 + 4), resList.size(), true);

            // The list of display modes: the game leaves out widths that aren't a multiple of 8 (1366x768). Its table
            // has room for 256 modes and isn't checked, so of a longer list the lowest resolutions are left out:
            // ecx = the width, edi = the mode's number, ebx = the number of modes
            auto modes = hook::pattern("F6 C1 07 75 ? 81 F9 80 02 00 00 72 ? 81 7C 24 34 E0 01 00 00 72");
            injector::MakeNOP(modes.get_first(), 5, true);
            static auto ModeHook = safetyhook::create_mid(modes.get_first(5), [](SafetyHookContext& regs)
            {
                if (regs.edi + 256 < regs.ebx)
                    regs.ecx = 0;
            });

            RefreshRates::Install();

            // The render resolution. The game's Aspect option fits a fixed aspect into the screen; the fix always uses
            // the screen's own (the option's DEFAULT).
            struct CaptureSite { const char* pattern; bool ebpEdi; };
            for (auto site : { CaptureSite{ "0F 84 ? ? ? ? 48 ? ? 48 ? ? 89 8E", false }, CaptureSite{ "0F 84 ? ? ? ? 48 ? ? 48 ? ? 89 96", false }, CaptureSite{ "0F 84 ? ? ? ? 48 ? ? 48 ? ? 89 AE", true } })
            {
                hook::pattern(site.pattern).for_each_result([&](hook::pattern_match match)
                {
                    injector::MakeNOP(match.get<void>(0), 12, true);
                    static std::vector<SafetyHookMid> hooks;
                    if (site.ebpEdi)
                        hooks.emplace_back(safetyhook::create_mid(match.get<void>(0), [](SafetyHookContext& regs) { nResX = regs.ebp; nResY = regs.edi; }));
                    else
                        hooks.emplace_back(safetyhook::create_mid(match.get<void>(0), [](SafetyHookContext& regs) { nResX = regs.ecx; nResY = regs.edx; }));
                });
            }

            // MAIN.WindowMode: the window when the game's own Full Screen option is off; 1 = with a frame, 2 = borderless.
            // A framed window as big as the screen is placed with its frame outside the screen; no rounded corners.
            WindowedModeWrapper::bBorderlessWindowed = FixSettings().Int("MAIN.WindowMode") != 1;
            IATHook::Replace(GetModuleHandleA(NULL), "USER32.DLL",
                std::forward_as_tuple("CreateWindowExA", WindowedModeWrapper::CreateWindowExA_Hook),
                std::forward_as_tuple("CreateWindowExW", WindowedModeWrapper::CreateWindowExW_Hook),
                std::forward_as_tuple("SetWindowLongA", WindowedModeWrapper::SetWindowLongA_Hook),
                std::forward_as_tuple("SetWindowLongW", WindowedModeWrapper::SetWindowLongW_Hook),
                std::forward_as_tuple("AdjustWindowRect", WindowedModeWrapper::AdjustWindowRect_Hook),
                std::forward_as_tuple("AdjustWindowRectEx", WindowedModeWrapper::AdjustWindowRectEx_Hook),
                std::forward_as_tuple("SetWindowPos", WindowedModeWrapper::SetWindowPos_Hook),
                std::forward_as_tuple("ShowWindow", ShowWindowHook)
            );

            // Adopt an already visible window; later visibility changes use ShowWindow.
            EnumWindows(EnumWindowsProc, 0);

        };
    }
} Display;
