module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include <string>

export module SkipMenu;

import NativeMenu;

// The title screen and the list of game modes are layouts of the start screen. At start, the title screen goes on as if
// Play was pressed, and the list as if Normal was chosen: the game loads the latest story save, or asks what to do when
// there is none. Main Menu in the pause menu starts the game again: that start shows both, as the player asked for them.
class SkipMenu
{
    static inline bool bTitleShown = false;
    static inline bool bTitleSkipped = false;
    static inline bool bModeChosen = false;

    // The actions of a list entry: what accepting it does
    static std::string EntryActions(const std::string& text, std::string_view entry)
    {
        auto start = text.find(entry);
        if (start == std::string::npos)
            return {};
        start = text.find("<transition event=\"@UI.ACCEPT*RELEASED\">", start);
        if (start == std::string::npos)
            return {};
        start = text.find('>', start) + 1;
        auto end = text.find("</transition>", start);
        if (end == std::string::npos)
            return {};
        return text.substr(start, end - start);
    }

    static bool Insert(std::string& text, std::string_view at, const std::string& insert)
    {
        auto position = text.find(at);
        if (position == std::string::npos)
            return false;
        text.insert(position + at.size(), insert);
        return true;
    }

    static std::string Layout(std::string text)
    {
        auto normal = EntryActions(text, "<UILabel id=\"StartScreen_Normal\"");
        if (normal.empty())
            return {};

        // The title screen, a moment after it shows
        if (!Insert(text, "<onshow expr=\"UIGame.BootFlow()\"></onshow>", "<onshow expr=\"SendEvent('FusionFix:SkipTitle')\"></onshow>"
            "<transition event=\"FusionFix:TitleWait\"><action expr=\"SendDelayedEvent('FusionFix:TitleRetry',0.25)\"></action></transition>"
            "<transition event=\"FusionFix:TitleRetry\"><action expr=\"SendEvent('FusionFix:SkipTitle')\"></action></transition>"))
            return {};

        // The list of game modes, once it is in
        std::string modes = "<transition event=\"FusionFix:Continue\">" + normal + "</transition>";
        if (!Insert(text, "<ondeactivate expr=\"Exit(StartScreen2PromptStrip)\"></ondeactivate>", "<onactivate expr=\"SendEvent('FusionFix:SkipModes')\"></onactivate>" + modes))
            return {};
        return text;
    }

public:
    SkipMenu()
    {
        WFP::onInitEvent() += []()
        {
            if (!FixSettings().Bool("MAIN.SkipMenu"))
                return;

            // The game started again from its own Main Menu, which passes its environment on
            constexpr auto mainMenu = L"FusionFixMainMenu";
            if (GetEnvironmentVariableW(mainMenu, nullptr, 0))
            {
                SetEnvironmentVariableW(mainMenu, nullptr);
                return;
            }
            RdrMenu::OnGameEvent("AwaitRebootTransition", [mainMenu]()
            {
                SetEnvironmentVariableW(mainMenu, L"1");
            });

            RdrMenu::EditLayout("boot.sc", "<RDRUIStartScreen2 id=\"StartScreen2\"", Layout);

            RdrMenu::OnLayoutEvent("SkipTitle", []() -> const char*
            {
                if (bTitleSkipped)
                    return nullptr;
                // Not in the step that shows it: the game finishes showing it first
                if (!bTitleShown)
                {
                    bTitleShown = true;
                    return "FusionFix:TitleWait";
                }
                bTitleSkipped = true;
                // Play
                return "startScreenExit";
            });

            RdrMenu::OnLayoutEvent("SkipModes", []() -> const char*
            {
                if (!bTitleSkipped || bModeChosen)
                    return nullptr;
                bModeChosen = true;
                // Normal
                return "FusionFix:Continue";
            });
        };
    }
} SkipMenu;
