module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <Xinput.h>
#include <atomic>
#include <map>
#include <string>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/PadInput.hpp"
#include "Shared/RainDroplets.hpp"

export module NativeMenu;

import ComVars;
import Window;

// The Plugins page. The front end is made of tables: states (screens) list groups, groups list components, and a
// component names an element (a text, a button, a value selector or a function) with its own text and value. The
// Options list (main menu) and the pause list each get one more button, PLUGINS, in place of a function component that
// only sets a variable (the fix sets it instead). The button opens the Game Options screen of the same menu; while the
// plugins list shows there, that screen's labels, value selectors, help line and title show the list's rows: the
// game's own fonts, colours, highlight, value arrows, help line, button legend, sounds and transitions. Its rows are a
// window that scrolls by one row over the plugins list, a plugin's page or a category.
namespace LARushMenu
{
    struct State
    {
        uint32_t layouts, firstLayout, items, firstItem;
        uintptr_t load, run;
        uint32_t flags1, selection, flags, extra1, extra2;
    };
    static_assert(sizeof(State) == 44);

    struct Group
    {
        uint32_t count, first, mouseCount, mouseFirst;
        uintptr_t var;
        uint32_t style, flags, extra;
    };
    static_assert(sizeof(Group) == 32);

    struct Element
    {
        uintptr_t text, action;
        uint32_t link, max, flags;
    };
    static_assert(sizeof(Element) == 20);

    struct Condition
    {
        uintptr_t var;
        uint32_t value, flags;
    };

    namespace Text
    {
        // Text ids of the game's language files
        constexpr uint32_t VideoOptions = 0x8000083D, GameOptions = 0x80000845, PauseOnly = 0x800009BB;
        constexpr uint32_t CameraSpring = 0x80000929, GameOptionsTitle = 0x80000937;
    }

    // Front end actions (indices into the action masks)
    namespace Action
    {
        constexpr int Up = 0, Down = 1, Left = 2, Right = 3, Accept = 4, Back = 5, Accept2 = 6;
    }
    constexpr int MoveSound = 0x1A, AcceptSound = 0x18, BackSound = 0x19, LeftSound = 0x1B, RightSound = 0x1C;
    constexpr uint32_t ConditionBits = 0x1FF << 13;
    constexpr size_t MaxSlots = 7;
    // The help: its column's width in font units at the game's size, the height of a line, the room between the
    // title and the value and the bottom of that room (screen heights), and the smallest size it is drawn at
    constexpr float HelpWidth = 0.26f, HelpLine = 0.0431f, HelpRoom = 0.11f, HelpBottom = 0.3914f, HelpSmallest = 0.85f;
    constexpr uint64_t HelpPart = 4000;
    constexpr size_t PageRows = 5;     // the rows the screen's list shows around its selection

    State* states = nullptr;
    Group* groups = nullptr;
    Element* elements = nullptr;
    uint16_t* components = nullptr;     // component -> element
    uintptr_t* arguments = nullptr;     // component -> text (or 0)
    uint16_t* parameters = nullptr;     // component -> value
    uint16_t* itemGroups = nullptr;     // state item -> group
    uintptr_t* itemArguments = nullptr; // state item -> text
    Condition* conditions = nullptr;
    uintptr_t* fonts = nullptr;
    uint8_t* textStyles = nullptr;
    uint8_t* positionStyles = nullptr;
    int32_t* language = nullptr;
    int32_t* stateNow = nullptr;
    int32_t* statePending = nullptr;
    int32_t* stateTarget = nullptr;
    int32_t* transition = nullptr;
    float* slideDirection = nullptr;
    int32_t* slide[3]{};
    uintptr_t soundFunction = 0, backFunction = 0;
    int32_t* mouseAction = nullptr;     // the action of the legend button last clicked

    // A menu with a PLUGINS button: its state, the button's component, the function the button replaced
    struct Host
    {
        int list = -1;          // the Options or pause list
        int listGroup = -1;
        size_t button = 0;      // the PLUGINS button's index in the list group
        void (__cdecl* replaced)() = nullptr;
        int page = -1;          // the Game Options screen it opens
        int labels = -1, values = -1, help = -1;
        size_t titleItem = 0;
        std::vector<uint16_t> labelElements, valueElements;    // the screen's own components
        uint32_t choices = 0;   // a value list of three
        float helpSize = 0.0f, helpStep = 0.0f;     // the help's text size and line step
        std::array<uint32_t, MaxSlots> rowConditions{};     // each selector's condition: the row variable names it
    };
    Host hosts[2];

    // The front end keeps the text addresses it was given across frames (its layout of a screen is kept until the
    // screen changes), so every text the page gives it stays at the same place while the page is open
    struct TextBuffer
    {
        char text[1024]{};

        TextBuffer() = default;
        TextBuffer(const char* initial) { *this = std::string(initial); }

        TextBuffer& operator=(const std::string& value)
        {
            const size_t length = std::min(value.size(), sizeof(text) - 1);
            std::memcpy(text, value.data(), length);
            text[length] = '\0';
            return *this;
        }

        const char* c_str() const { return text; }
        bool empty() const { return !text[0]; }
    };

    struct Page
    {
        Host* host = nullptr;
        bool open = false;
        size_t page = RWGTAMenu::Model::RootPage;
        std::array<TextBuffer, MaxSlots> labels, values, helps;
        TextBuffer title, blank{ " " };
        std::vector<std::pair<uint32_t*, uint32_t>> saved32;
        std::vector<std::pair<uint16_t*, uint16_t>> saved16;
        MenuList::Repeat pageUp, pageDown;
        MenuList::WheelNotches notches;
        std::atomic<int> wheel{ 0 };
        std::atomic<uint64_t> wheelTick{ 0 };
        bool held[2]{};
        bool leaving = false;
        float helpScale = 1.0f;
        const RWGTAMenu::Row* helpRow = nullptr;
        uint64_t helpSince = 0;
        size_t helpLines = 1;   // Back left the page; the screen shows it until the game has changed screens
        int zero = 0, middle = 1;
    } page;

    RWGTAMenu::Model model;
    TextBuffer pluginsText;
    int pluginsLanguage = -1;
    SafetyHookInline frameHook, pressHook, pressedHook, repeatHook;
    bool blocking = false;
    uintptr_t pressTrampoline = 0, pressedTrampoline = 0, repeatTrampoline = 0;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    // The game's language: English (US), French, German, Italian, Spanish, Russian, English (UK)
    std::string Language()
    {
        switch (*language)
        {
            case 1: return "fr";
            case 2: return "de";
            case 3: return "it";
            case 4: return "es";
            default: return "en";
        }
    }

    // The game's texts are in Windows-1252; the frontend's labels and values are capitals
    std::string Game(const std::string& utf8, bool capitals)
    {
        auto wide = asi_settings::text::Widen(utf8);
        if (capitals)
            CharUpperBuffW(wide.data(), static_cast<DWORD>(wide.size()));
        std::string result(wide.size() * 2 + 1, '\0');
        BOOL lossy = FALSE;
        const int length = WideCharToMultiByte(1252, 0, wide.c_str(), static_cast<int>(wide.size()), result.data(),
            static_cast<int>(result.size()), "?", &lossy);
        result.resize(std::max(0, length));
        return result;
    }

    // The front end's input reads: the action's press with the game's repeat, the press alone, the repeat count.
    // While the plugins list shows they read nothing during the frame: the page acts on the same reads before it.
    int Press(int action)
    {
        int result;
        auto function = pressTrampoline;
        __asm
        {
            mov eax, action
            call function
            mov result, eax
        }
        return result;
    }

    int Pressed(int action)
    {
        int result;
        auto function = pressedTrampoline;
        __asm
        {
            mov eax, action
            call function
            mov result, eax
        }
        return result;
    }

    void Play(int sound)
    {
        auto function = soundFunction;
        __asm
        {
            push -1
            mov ecx, sound
            call function
            add esp, 4
        }
    }
}

static __declspec(naked) void BlockPress()
{
    __asm
    {
        cmp LARushMenu::blocking, 0
        jne blocked
        jmp LARushMenu::pressTrampoline
    blocked:
        xor eax, eax
        ret
    }
}

static __declspec(naked) void BlockPressed()
{
    __asm
    {
        cmp LARushMenu::blocking, 0
        jne blocked
        jmp LARushMenu::pressedTrampoline
    blocked:
        xor eax, eax
        ret
    }
}

static __declspec(naked) void BlockRepeat()
{
    __asm
    {
        cmp LARushMenu::blocking, 0
        jne blocked
        jmp LARushMenu::repeatTrampoline
    blocked:
        xor eax, eax
        ret
    }
}

export namespace LARushMenu
{
    void Wheel(int delta)
    {
        if (delta && page.open)
        {
            page.wheel += delta;
            page.wheelTick = GetTickCount64();
        }
    }
}

namespace LARushMenu
{
    uint32_t stateCount = 0, groupCount = 0, elementCount = 0, componentCount = 0, itemCount = 0;

    bool ValidState(uint32_t state)
    {
        const auto& entry = states[state];
        return entry.items < 64 && entry.firstItem + entry.items <= itemCount;
    }

    bool ValidGroup(uint32_t group)
    {
        const auto& entry = groups[group];
        if (entry.count == 0 || entry.count > 64 || entry.first + entry.count > componentCount)
            return false;
        for (uint32_t i = 0; i < entry.count; ++i)
        {
            if (components[entry.first + i] >= elementCount)
                return false;
        }
        return true;
    }

    std::vector<uint32_t> StateGroups(uint32_t state)
    {
        std::vector<uint32_t> result;
        if (!ValidState(state))
            return result;
        for (uint32_t i = 0; i < states[state].items; ++i)
            result.push_back(itemGroups[states[state].firstItem + i]);
        return result;
    }

    Element& ElementAt(uint32_t component) { return elements[components[component]]; }

    bool GroupHasText(uint32_t group, uint32_t text)
    {
        if (group >= groupCount || !ValidGroup(group))
            return false;
        for (uint32_t i = 0; i < groups[group].count; ++i)
        {
            const auto component = groups[group].first + i;
            if (ElementAt(component).text == text || arguments[component] == text)
                return true;
        }
        return false;
    }

    int StateOfGroup(uint32_t group)
    {
        for (uint32_t state = 0; state < stateCount; ++state)
        {
            for (auto candidate : StateGroups(state))
            {
                if (candidate == group)
                    return static_cast<int>(state);
            }
        }
        return -1;
    }

    // PLUGINS in the game's language, which it sets when it has read the profile
    void PluginsText()
    {
        if (pluginsLanguage == *language)
            return;
        pluginsLanguage = *language;
        pluginsText = Game(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins"), true);
        for (auto& host : hosts)
        {
            if (host.listGroup >= 0)
                arguments[groups[host.listGroup].first + host.button] = reinterpret_cast<uintptr_t>(pluginsText.c_str());
        }
    }

    [[noreturn]] void Missing(const char* what)
    {
        MessageBoxA(nullptr, what, "L.A. Rush Fusion Fix", MB_ICONERROR);
        std::abort();
    }

    // The PLUGINS button: a button whose target is its component's value, with its component's text
    uint16_t ButtonElement()
    {
        for (uint32_t e = 0; e < elementCount; ++e)
        {
            if (elements[e].text == 0 && elements[e].action == 0x4000 && (elements[e].flags & ~3u) == 0x400004)
                return static_cast<uint16_t>(e);
        }
        Missing("Front end button element not found");
    }

    // A component that only calls a function, without text or value
    bool FunctionOnly(uint32_t component)
    {
        const auto& element = ElementAt(component);
        return element.text == 0 && arguments[component] == 0 && element.action && (element.flags & 0x2000000) &&
            (element.flags & 0x3C) == 0 && (element.flags & 0x600) != 0;
    }

    void SetUp()
    {
        PluginsText();
        const auto button = ButtonElement();
        int found = 0;
        for (uint32_t group = 0; group < groupCount; ++group)
        {
            if (!GroupHasText(group, Text::VideoOptions) || !GroupHasText(group, Text::GameOptions))
                continue;
            auto& host = hosts[GroupHasText(group, Text::PauseOnly) ? 1 : 0];
            if (host.list >= 0)
                Missing("Options lists not unique");
            host.listGroup = static_cast<int>(group);
            host.list = StateOfGroup(group);
            if (host.list < 0)
                Missing("Options list screen not found");
            const auto first = groups[group].first;
            const auto count = groups[group].count;
            size_t gameOptions = SIZE_MAX, function = SIZE_MAX;
            for (uint32_t i = 0; i < count; ++i)
            {
                auto& element = ElementAt(first + i);
                if (element.text == Text::GameOptions)
                {
                    gameOptions = i;
                    host.page = static_cast<int>(element.action & 0xFFF);
                }
                else if (function == SIZE_MAX && FunctionOnly(first + i))
                {
                    function = i;
                }
            }
            if (gameOptions == SIZE_MAX || function == SIZE_MAX || host.page <= 0 || static_cast<uint32_t>(host.page) >= stateCount)
                Missing("Options list layout not found");
            host.replaced = reinterpret_cast<void (__cdecl*)()>(ElementAt(first + static_cast<uint32_t>(function)).action);
            // The rest keeps its order; PLUGINS follows GAME OPTIONS
            auto move = [&](size_t to, size_t from)
            {
                components[first + to] = components[first + from];
                arguments[first + to] = arguments[first + from];
                parameters[first + to] = parameters[first + from];
            };
            if (function < gameOptions)
            {
                for (size_t i = function; i < gameOptions; ++i)
                    move(i, i + 1);
                host.button = gameOptions;
            }
            else
            {
                for (size_t i = function; i > gameOptions + 1; --i)
                    move(i, i - 1);
                host.button = gameOptions + 1;
            }
            components[first + host.button] = button;
            arguments[first + host.button] = reinterpret_cast<uintptr_t>(pluginsText.c_str());
            parameters[first + host.button] = static_cast<uint16_t>(host.page);
            // The row the list opens on (bits 24-29) stays on the same entry
            auto& selection = states[host.list].selection;
            size_t opening = (selection >> 24) & 0x3F;
            if (function < gameOptions && opening > function && opening <= gameOptions)
                --opening;
            else if (function > gameOptions && opening > gameOptions && opening < function)
                ++opening;
            selection = (selection & ~(0x3Fu << 24)) | (static_cast<uint32_t>(opening) << 24);

            // The Game Options screen: its labels, value selectors, help line and title
            const auto& screen = states[host.page];
            for (uint32_t i = 0; i < screen.items; ++i)
            {
                const auto item = screen.firstItem + i;
                const uint32_t candidate = itemGroups[item];
                if (itemArguments[item] == Text::GameOptionsTitle)
                    host.titleItem = item;
                else if (!ValidGroup(candidate))
                    continue;
                else if (GroupHasText(candidate, Text::CameraSpring))
                    host.labels = static_cast<int>(candidate);
                else if (groups[candidate].var && groups[candidate].count > MaxSlots && (ElementAt(groups[candidate].first + 1).flags & 0x1800) == 0x1800)
                    host.help = static_cast<int>(candidate);
                else if (groups[candidate].count >= MaxSlots && (ElementAt(groups[candidate].first).flags & 0x1C0) == 0x100)
                    host.values = static_cast<int>(candidate);
            }
            if (host.labels < 0 || host.values < 0 || host.help < 0 || !host.titleItem || groups[host.labels].count < MaxSlots)
                Missing("Game Options layout not found");
            for (uint32_t i = 0; i < groups[host.labels].count; ++i)
                host.labelElements.push_back(components[groups[host.labels].first + i]);
            for (size_t i = 0; i < MaxSlots; ++i)
            {
                host.valueElements.push_back(components[groups[host.values].first + static_cast<uint32_t>(i)]);
                const auto& selector = elements[host.valueElements.back()];
                if ((selector.flags & 0x1C0) != 0x100 || !ValidGroup(selector.link) || !((selector.flags >> 13) & 0x1FF))
                    Missing("Game Options values not found");
                host.rowConditions[i] = (selector.flags >> 13) & 0x1FF;
                if (groups[selector.link].count >= 3 && host.choices == 0)
                    host.choices = selector.link;
            }
            if (host.choices == 0)
                Missing("Game Options choices not found");
            const auto* helpStyle = reinterpret_cast<const float*>(textStyles + 116 * (groups[host.help].style & 0xFF));
            host.helpSize = helpStyle[1];
            host.helpStep = helpStyle[2];
            ++found;
        }
        if (found != 2)
            Missing("Options lists not found");
    }

    template <typename T>
    void Set(T* at, T value)
    {
        if constexpr (sizeof(T) == 4)
        {
            auto* where = reinterpret_cast<uint32_t*>(at);
            if (std::none_of(page.saved32.begin(), page.saved32.end(), [&](auto& entry) { return entry.first == where; }))
                page.saved32.emplace_back(where, *where);
            *where = static_cast<uint32_t>(value);
        }
        else
        {
            auto* where = reinterpret_cast<uint16_t*>(at);
            if (std::none_of(page.saved16.begin(), page.saved16.end(), [&](auto& entry) { return entry.first == where; }))
                page.saved16.emplace_back(where, *where);
            *where = static_cast<uint16_t>(value);
        }
    }

    void Restore()
    {
        for (auto it = page.saved32.rbegin(); it != page.saved32.rend(); ++it)
            *it->first = it->second;
        for (auto it = page.saved16.rbegin(); it != page.saved16.rend(); ++it)
            *it->first = it->second;
        page.saved32.clear();
        page.saved16.clear();
    }

    uint8_t& Selection(int state) { return *reinterpret_cast<uint8_t*>(&states[state].selection); }

    // The screen's list keeps its selection in view with the rows around it: the rows it gets are the selection's
    // neighbours, at most its slots
    struct View
    {
        std::vector<const RWGTAMenu::Row*> rows;
        size_t slot = 0;
    };

    View Visible()
    {
        auto& window = model.Window(page.page);
        window.SetSlots(PageRows);
        const auto rows = model.ListRows(page.page, false);
        View view;
        if (rows.empty())
            return view;
        const size_t selected = std::min(window.Selected(), rows.size() - 1);
        size_t first = 0;
        if (rows.size() > MaxSlots)
            first = std::min(selected > MaxSlots / 2 ? selected - MaxSlots / 2 : 0, rows.size() - MaxSlots);
        const size_t count = std::min(rows.size() - first, MaxSlots);
        view.rows.assign(rows.begin() + first, rows.begin() + first + count);
        view.slot = selected - first;
        return view;
    }

    void Open(Host& host)
    {
        model.OpenMenu(ThisModule(), Language(), MaxSlots);
        page.host = &host;
        page.page = RWGTAMenu::Model::RootPage;
        page.open = true;
        page.leaving = false;
        page.notches.Clear();
        page.wheel = 0;
        page.held[0] = page.held[1] = true;
    }

    void Close()
    {
        Restore();
        if (page.open)
            model.Close();
        page.open = page.leaving = false;
        page.host = nullptr;
    }

    std::string PageTitle()
    {
        if (page.page == RWGTAMenu::Model::RootPage || page.page >= model.Pages().size())
            return Game(model.Text("menu.plugins"), false);
        return Game(model.Pages()[page.page].title, false);
    }

    // Text width in the font's units, as the game adds up its glyphs
    float Width(const std::string& text, int font)
    {
        const auto* entry = reinterpret_cast<uintptr_t*>(fonts[font]);
        const auto* map = reinterpret_cast<const uint16_t*>(entry[0]);
        const auto* glyphs = reinterpret_cast<const float*>(entry[1]);
        float width = 0.0f;
        for (const unsigned char c : text)
            width += glyphs[7 * map[c] + 6];
        return width;
    }

    std::vector<std::string> Wrap(const std::string& text, int font, float limit)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t at = 0;
        while (at < text.size())
        {
            const auto end = text.find(' ', at);
            const auto word = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
            const auto next = line.empty() ? word : line + " " + word;
            if (!line.empty() && Width(next, font) > limit)
            {
                lines.push_back(line);
                line = word;
            }
            else
            {
                line = next;
            }
            at = end == std::string::npos ? text.size() : end + 1;
        }
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }

    // The help sits in the screen's left column between the title and the value, its last line just above the
    // value as the game's one-line help does. Its words wrap at the column's width; a help with more lines than the
    // room holds is drawn a little smaller, and when it still doesn't fit it shows a part of whole lines at a time,
    // the next after a few seconds.
    std::string HelpText(const std::string& text, const RWGTAMenu::Row* row)
    {
        const auto& help = groups[page.host->help];
        const int font = textStyles[116 * (help.style & 0xFF) + 0x69];
        // Languages other than English draw text at 0.8 of its width
        const float narrow = *language != 0 && *language != 6 ? 0.8f : 1.0f;
        float scale = 1.0f;
        std::vector<std::string> lines;
        for (; ; scale -= 0.025f)
        {
            lines = Wrap(text, font, HelpWidth / (scale * narrow));
            if (lines.size() * HelpLine * scale <= HelpRoom || scale <= HelpSmallest)
                break;
        }
        const size_t room = std::max<size_t>(1, static_cast<size_t>(HelpRoom / (HelpLine * scale)));
        const auto now = GetTickCount64();
        if (row != page.helpRow)
        {
            page.helpRow = row;
            page.helpSince = now;
        }
        const size_t parts = std::max<size_t>(1, (lines.size() + room - 1) / room);
        const size_t part = static_cast<size_t>((now - page.helpSince) / HelpPart) % parts;
        const size_t first = part * room, last = std::min(lines.size(), first + room);
        page.helpScale = scale;
        page.helpLines = std::max<size_t>(1, last - first);
        std::string result;
        for (size_t i = first; i < last; ++i)
            result += (result.empty() ? "" : "\n") + lines[i];
        return result.empty() ? " " : result;
    }

    // The Game Options screen shows the page's rows in its slots
    void Fill()
    {
        auto& host = *page.host;
        const auto view = Visible();
        const auto& shown = view.rows;
        const uint32_t count = static_cast<uint32_t>(shown.size());
        const auto labelFirst = groups[host.labels].first;
        const auto valueFirst = groups[host.values].first;
        const auto& help = groups[host.help];

        // The label list: a label per row, then its own spacers and legend
        const uint32_t tail = static_cast<uint32_t>(host.labelElements.size() - MaxSlots);
        Set(&groups[host.labels].count, count + tail);
        for (uint32_t i = 0; i < tail; ++i)
            Set(&components[labelFirst + count + i], host.labelElements[MaxSlots + i]);
        Set(&groups[host.values].count, count);

        for (uint32_t s = 0; s < count; ++s)
        {
            const auto* row = shown[s];
            const bool opens = RWGTAMenu::Model::Opens(*row);
            const bool enabled = opens || model.Enabled(*row, false);
            page.labels[s] = Game(model.Label(*row), true);
            page.values[s] = opens ? std::string() : Game(model.Value(*row), true);
            if (s == view.slot)
            {
                auto text = model.Help(*row);
                if (model.RestartRequired())
                    text += (text.empty() ? "" : " ") + model.Text("menu.restartwarning");
                page.helps[s] = HelpText(Game(text, false), row);
            }
            else
            {
                page.helps[s] = " ";
            }

            Set(&components[labelFirst + s], host.labelElements[s]);
            auto& label = elements[host.labelElements[s]];
            Set(&label.text, reinterpret_cast<uintptr_t>(page.labels[s].c_str()));
            Set(&label.action, uintptr_t(0));
            // State 2 shows the row, 1 greys it as the game greys rows that are unavailable
            Set(&label.flags, (label.flags & ~(ConditionBits | 3u)) | (enabled ? 2u : 1u));

            Set(&components[valueFirst + s], host.valueElements[s]);
            // Only the current row's value shows: every selector shows the shared choices, the value between two
            // neighbours so that both arrows show, as they do for a value with choices on either side
            auto& selector = elements[host.valueElements[s]];
            Set(&selector.link, host.choices);
            if (s == view.slot)
            {
                auto& choices = groups[host.choices];
                const bool value = !page.values[s].empty();
                Set(&choices.count, value ? 3u : 1u);
                Set(&choices.var, reinterpret_cast<uintptr_t>(value ? &page.middle : &page.zero));
                for (uint32_t i = 0; i < 3; ++i)
                {
                    Set(&arguments[choices.first + i], reinterpret_cast<uintptr_t>(value ? page.values[s].c_str() : page.blank.c_str()));
                    Set(&parameters[choices.first + i], static_cast<uint16_t>(i));
                }
            }

            // The selector shows as the current row while the screen's row variable names it; the help line of that
            // row follows the same variable. A row that opens a page has no value: its selector waits for another row.
            const uint32_t own = host.rowConditions[s];
            const uint32_t shown = RWGTAMenu::Model::Opens(*row) ? host.rowConditions[(s + 1) % MaxSlots] : own;
            Set(&selector.flags, (selector.flags & ~ConditionBits) | (shown << 13));
            const auto& current = conditions[own];
            for (uint32_t i = 0; i < help.count; ++i)
            {
                if (parameters[help.first + i] == current.value)
                    Set(&arguments[help.first + i], reinterpret_cast<uintptr_t>(page.helps[s].c_str()));
            }
            if (s == view.slot)
                *reinterpret_cast<int32_t*>(current.var) = static_cast<int32_t>(current.value);
        }
        // The help's size and the place of its first line, so that its last line ends above the value
        auto* style = reinterpret_cast<float*>(textStyles + 116 * (help.style & 0xFF));
        Set(reinterpret_cast<uint32_t*>(style + 1), std::bit_cast<uint32_t>(page.host->helpSize * page.helpScale));
        Set(reinterpret_cast<uint32_t*>(style + 2), std::bit_cast<uint32_t>(page.host->helpStep * page.helpScale));
        const float line = HelpLine * page.helpScale;
        auto* position = reinterpret_cast<float*>(positionStyles + 20 * ((help.style >> 8) & 0xFF));
        Set(reinterpret_cast<uint32_t*>(position + 1), std::bit_cast<uint32_t>(HelpBottom - (static_cast<float>(page.helpLines) - 0.5f) * line));
        page.title = PageTitle();
        Set(&itemArguments[host.titleItem], reinterpret_cast<uintptr_t>(page.title.c_str()));
        Set(&states[host.page].selection, (states[host.page].selection & ~0xFFu) | static_cast<uint32_t>(view.slot));
    }

    bool Foreground()
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }

    void Change(const RWGTAMenu::Row* row, int direction)
    {
        if (!row || RWGTAMenu::Model::Opens(*row) || !model.Enabled(*row, false))
            return;
        if (model.Change(*row, direction, false))
        {
            Play(direction < 0 ? LeftSound : RightSound);
            // The selector's arrow animation
            *slide[0] = direction < 0 ? 2 : 3;
            *slide[1] = 0;
        }
    }

    void Update()
    {
        Visible();
        auto& list = model.Window(page.page);
        const size_t before = list.Selected(), firstBefore = list.First(), pageBefore = page.page;
        const auto now = GetTickCount64();

        const bool focused = Foreground();
        auto key = [&](int vk) { return focused && (GetAsyncKeyState(vk) & 0x8000) != 0; };
        XINPUT_STATE pad{};
        DWORD padSlot = 0;
        const WORD buttons = focused && PadInput::Read(pad, padSlot) ? pad.Gamepad.wButtons : 0;

        auto selectedRow = [&]() -> const RWGTAMenu::Row*
        {
            const auto view = Visible();
            return view.slot < view.rows.size() ? view.rows[view.slot] : nullptr;
        };

        // The game turns a wheel notch into an Up or Down for a frame and drops the notches of the same frame; the
        // page counts the wheel's notches itself, so a direction that comes with the wheel and no held key, d-pad or
        // stick is the wheel's
        const bool held = key(VK_UP) || key(VK_DOWN) || key(VK_NUMPAD8) || key(VK_NUMPAD2) ||
            (buttons & (XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN)) || std::abs(pad.Gamepad.sThumbLY) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
        const bool wheelOnly = !held && now - page.wheelTick.load() < 250;
        const bool up = Press(Action::Up), down = Press(Action::Down);
        if (up && !wheelOnly)
            list.Move(-1);
        if (down && !wheelOnly)
            list.Move(1);
        const bool pageUp = key(VK_PRIOR) || (buttons & XINPUT_GAMEPAD_LEFT_SHOULDER);
        const bool pageDown = key(VK_NEXT) || (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER);
        if (page.pageUp.Step(pageUp, now))
            list.Page(-1);
        if (page.pageDown.Step(pageDown, now))
            list.Page(1);
        auto edge = [&](int i, bool pressed) { const bool result = pressed && !page.held[i]; page.held[i] = pressed; return result; };
        if (edge(0, key(VK_HOME)))
            list.Edge(-1);
        if (edge(1, key(VK_END)))
            list.Edge(1);
        // The list follows its selection, so the wheel moves it a row per notch, stopping at the ends
        for (int n = page.notches.Take(page.wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            list.Move(n > 0 ? -1 : 1, false);
        if (Press(Action::Left))
            Change(selectedRow(), -1);
        if (Press(Action::Right))
            Change(selectedRow(), 1);

        // A click on the legend's CANCEL or ACCEPT keeps reading as pressed while the pointer stays on it (the
        // game's own screens change screens on the first): the page takes the click once
        const bool back = Pressed(Action::Back) != 0;
        const bool accept = !back && (Pressed(Action::Accept) || Pressed(Action::Accept2));
        if (back || accept)
            *mouseAction = -1;

        if (back)
        {
            const auto parent = model.Back(page.page);
            Play(BackSound);
            if (parent == SIZE_MAX)
            {
                page.leaving = true;
                reinterpret_cast<void (__cdecl*)()>(backFunction)();
                return;
            }
            page.page = parent;
        }
        else if (accept)
        {
            if (const auto* row = selectedRow())
            {
                if (RWGTAMenu::Model::Opens(*row))
                {
                    if (const auto target = model.Enter(*row); target != SIZE_MAX)
                    {
                        page.page = target;
                        Play(AcceptSound);
                    }
                }
                else if (model.Enabled(*row, false) && model.Change(*row, 0, false))
                {
                    Play(AcceptSound);
                }
            }
        }

        Visible();
        const auto& after = model.Window(page.page);
        if (page.page == pageBefore && (after.Selected() != before || after.First() != firstBefore))
        {
            Play(MoveSound);
            // The highlight's slide from the previous row
            *slideDirection = after.Selected() < before ? -1.0f : 1.0f;
            *slide[0] = 1;
            *slide[1] = 0;
            *slide[2] = after.Selected() < before ? 0 : 1;
        }
    }

    int __cdecl Frame()
    {
        // The screen now and the one it changes to: a change is asked for during a frame and runs over the next
        // frames (a fade) towards its target
        const int now = *stateNow;
        const int pending = *statePending != now ? *statePending : *stateTarget;
        for (auto& host : hosts)
        {
            if (now == host.list)
            {
                host.replaced();
                PluginsText();
            }
        }

        // PLUGINS opens the Game Options screen; the page shows there until the screen is left
        if (!page.open)
        {
            for (auto& host : hosts)
            {
                if (now == host.list && pending == host.page && Selection(host.list) == host.button)
                    Open(host);
            }
        }
        else if (now != page.host->page && pending != page.host->page)
        {
            Close();
        }

        RainDroplets::MenuOpen(page.open || now == hosts[0].list || now == hosts[1].list || now == hosts[0].page || now == hosts[1].page);

        if (!page.open)
            return frameHook.ccall<int>();

        if (now == page.host->page && pending == now && *transition == 0 && !page.leaving)
            Update();
        Fill();
        blocking = true;
        const int result = frameHook.ccall<int>();
        blocking = false;
        return result;
    }

    void Install()
    {
        model.RememberRunningSettings(FixSettings());
        page.pageUp.delay = page.pageDown.delay = 300;
        page.pageUp.interval = page.pageDown.interval = 100;

        // Drawing a group: the group table, the states, components, elements, their texts and values
        auto group = hook::pattern("83 EC 20 A1 ? ? ? ? 53 55 56 8B 74 24 30 57 8B FE C1 E7 05 33 ED 81 C7");
        groups = *group.get_first<Group*>(25);
        auto state = hook::pattern("8B 88 ? ? ? ? F6 C1 20 89 35 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00 74");
        states = reinterpret_cast<State*>(*state.get_first<uintptr_t>(2) - offsetof(State, flags));
        auto component = hook::pattern("0F B7 04 5D ? ? ? ? 8D 2C 80");
        components = *component.get_first<uint16_t*>(4);
        auto element = hook::pattern("8D 2C AD ? ? ? ? 74");
        elements = *element.get_first<Element*>(3);
        auto values = hook::pattern("8B 04 9D ? ? ? ? 85 C0 74 04 89 44 24 14 8B 45 00 85 C0 74 04 89 44 24 14 66 8B 1C 5D");
        arguments = *values.get_first<uintptr_t*>(3);
        parameters = *values.get_first<uint16_t*>(30);
        auto items = hook::pattern("8B 14 85 ? ? ? ? 0F B7 04 45");
        itemArguments = *items.get_first<uintptr_t*>(3);
        itemGroups = *items.get_first<uint16_t*>(11);
        auto font = hook::pattern("0F B7 05 ? ? ? ? 8B 04 85 ? ? ? ? 8B 0D ? ? ? ? 85 C9");
        fonts = *font.get_first<uintptr_t*>(10);
        language = *font.get_first<int32_t*>(16);
        textStyles = **hook::pattern("A1 ? ? ? ? 8B 0D ? ? ? ? C1 E0 05 8B 80").get_first<uint8_t**>(7);
        positionStyles = **hook::pattern("8B 0D ? ? ? ? C1 E0 05 0F B6 80").get_first<uint8_t**>(2);
        auto condition = hook::pattern("8B 15 ? ? ? ? 56 8D 04 40 8B 74 82 04 57 8D 3C 82 81 FE FF FF 00 00");
        conditions = **condition.get_first<Condition**>(2);

        // The state machine: the current screen and the one it changes to
        auto frame = hook::pattern("51 A1 ? ? ? ? 53 55 56 57 33 FF 3D 84 00 00 00");
        stateNow = *frame.get_first<int32_t*>(2);
        auto pending = hook::pattern("8B 2D ? ? ? ? 3B EF 89 3D ? ? ? ? 89 3D ? ? ? ? 74 0C A1 ? ? ? ? A3 ? ? ? ? EB 05 A1");
        stateTarget = *pending.get_first<int32_t*>(23);
        statePending = *pending.get_first<int32_t*>(28);
        transition = *group.get_first<int32_t*>(4);

        auto animation = hook::pattern("6A FF B9 1A 00 00 00 F3 0F 11 05 ? ? ? ? C7 05 ? ? ? ? 01 00 00 00 A3 ? ? ? ? A3 ? ? ? ? E8");
        slideDirection = *animation.get_first<float*>(11);
        slide[0] = *animation.get_first<int32_t*>(17);
        slide[1] = *animation.get_first<int32_t*>(26);
        slide[2] = *animation.get_first<int32_t*>(31);
        soundFunction = injector::GetBranchDestination(animation.get_first(35)).as_int();
        auto back = hook::pattern("6A 08 E8 ? ? ? ? 83 C4 04 85 C0 74 0C 6A 00 6A 08 E8 ? ? ? ? 83 C4 08 A1");
        backFunction = reinterpret_cast<uintptr_t>(back.get_first());
        auto click = hook::pattern("8B 0D ? ? ? ? 3B 4C 24 40 0F 85 ? ? ? ? A1 ? ? ? ? 85 C0 0F 84");
        mouseAction = *click.get_first<int32_t*>(2);

        // The tables follow each other: elements, components, their texts and values, groups ... items, states
        auto distance = [](const void* from, const void* to, size_t size)
        {
            return static_cast<uint32_t>((reinterpret_cast<uintptr_t>(to) - reinterpret_cast<uintptr_t>(from)) / size);
        };
        elementCount = distance(elements, components, sizeof(Element));
        componentCount = distance(components, arguments, sizeof(uint16_t));
        itemCount = distance(itemGroups, itemArguments, sizeof(uint16_t));
        groupCount = distance(groups, itemGroups, sizeof(Group));
        stateCount = 512;
        SetUp();

        auto press = hook::pattern("56 57 8B F8 57 8D 34 FD ? ? ? ? E8 ? ? ? ? 83 C4 04 85 C0 0F 85");
        pressHook = safetyhook::create_inline(press.get_first(), reinterpret_cast<void*>(&BlockPress));
        pressTrampoline = pressHook.trampoline().address();
        auto pressed = hook::pattern("8B 0D ? ? ? ? 8B 14 85 ? ? ? ? 56 8B 34 8D ? ? ? ? 50 23 F2 E8");
        pressedHook = safetyhook::create_inline(pressed.get_first(), reinterpret_cast<void*>(&BlockPressed));
        pressedTrampoline = pressedHook.trampoline().address();
        auto repeat = hook::pattern("56 8B 35 ? ? ? ? 8B 0C B5 ? ? ? ? 8D 14 C5");
        repeatHook = safetyhook::create_inline(repeat.get_first(), reinterpret_cast<void*>(&BlockRepeat));
        repeatTrampoline = repeatHook.trampoline().address();

        frameHook = safetyhook::create_inline(frame.get_first(), Frame);
        LARushWindow::Wheel = Wheel;
    }
}

export namespace LARushMenu
{
    void Init()
    {
        Install();
    }
}
