module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RainDroplets.hpp"
#include "Shared/PadInput.hpp"

export module NativeMenu;

import ComVars;
import Pad;

// The Plugins page: one more button, Plugins, in the game's Setup (main menu and pause menu). Like the other Setup
// buttons it shows its panel on the left: a copy of the game's own key setup panel, whose list of name and value rows
// holds the plugins, a plugin's settings and its categories. The rows are the game's own key rows, so the font, boxes,
// highlight, sounds, scroll bar and mouse are the game's; the list scrolls by a row like the key list.
namespace HD2Menu
{
    struct StringData
    {
        int32_t references;
        int32_t length;
        char text[1];
    };

    struct Message
    {
        uint32_t target = 0;
        uint32_t event = 0;
        uint32_t value = 0;
        uint32_t b = 0;
        uint32_t c = 0;
        StringData* text = nullptr;
    };
    static_assert(sizeof(Message) == 24);

    struct Array
    {
        uint32_t allocator;
        uint8_t* begin;
        uint8_t* end;
        uint8_t* capacity;
    };

    // Events of the game's widgets
    constexpr uint32_t Show = 0x1000003, Hide = 0x1000004, Callback = 0x1000007, Link = 0x100000B;
    constexpr uint32_t SetString = 0x1000014, SetTextId = 0x1000015, ScrollRange = 0x1000020, VisibleRows = 0x1000028;
    constexpr uint32_t RowSpacing = 0x100002A, ScrollUp = 0x200001B, ScrollDown = 0x200001C, ScrollTo = 0x200002B;
    constexpr uint32_t Clicked = 0x4001000;
    constexpr uint32_t PanelType = 5, ListType = 11, HotkeyType = 13, ComboType = 16, TextType = 19, ButtonType = 20;
    constexpr uint32_t ScrollType = 8, LayoutText = 0x200002C;

    constexpr int Slots = 9;                // rows of the key list
    constexpr int HelpLines = 6;
    constexpr float PixelZ = 0.036f / 52.0f;    // a pixel of 1080 in the key panel's units (its rows are 52 apart)
    // The key list's row in pixels of 1080: the name column, the gap, the value box
    constexpr float RowWidth = 485.0f, NameColumn = 255.0f, ColumnGap = 20.0f, MinGap = 2.0f, BoxColumn = 210.0f;
    constexpr float RightSpare = 16.0f; // between the boxes' right edge and the list's frame
    constexpr float TextMargin = 2.0f, BoxMargin = 26.0f, MinBox = 120.0f;
    constexpr float TitleTop = 150.0f, HelpTop = 190.0f, HelpLine = 25.0f;     // pixels of 1080
    constexpr float RowSpacingZ = 0.036f;   // between the key list's rows
    constexpr float ButtonStep = 0.04285f;  // between the Setup buttons (61.7 of 1440 pixels)
    constexpr int BackTextId = 2410;
    const std::string Unset(1, char(1));     // a cached text that matches none, so the next one is written
    constexpr uint8_t DikEscape = 0x01, DikUp = 0xC8, DikDown = 0xD0, DikLeft = 0xCB, DikRight = 0xCD;
    constexpr uint8_t DikPageUp = 0xC9, DikPageDown = 0xD1, DikHome = 0xC7, DikEnd = 0xCF;

    struct Api
    {
        void(__cdecl* free)(void*) = nullptr;
        StringData** (__cdecl* makeString)(StringData**, const char*, ...) = nullptr;
        uint8_t* (__thiscall* addChild)(uint8_t* page, int type, const char* name) = nullptr;
        uint8_t* (__thiscall* addNested)(uint8_t* child, int type, const char* name) = nullptr;
        void(__thiscall* insertMessage)(Array* array, uint8_t* at, int count, const Message* message) = nullptr;
        void* (__thiscall* group)(void* manager, StringData** name, int type, void* parent, const float* position) = nullptr;
        void* (__thiscall* clone)(void* manager, StringData** name, void* parent, void* source) = nullptr;
        int(__thiscall* textHeight)(void* text) = nullptr;
        int(__thiscall* textWidth)(void* text, StringData** string, int height) = nullptr;
    } api;

    template <typename T = uintptr_t>
    T& At(const void* base, ptrdiff_t offset) { return *reinterpret_cast<T*>(uintptr_t(base) + offset); }

    template <typename F>
    F Virtual(void* object, size_t offset) { return reinterpret_cast<F>((*reinterpret_cast<uintptr_t**>(object))[offset / 4]); }

    // Frames of the scenes (stdcall interfaces): +176 local position, +264 parent
    void* Find(void* frame, const char* name, uint32_t flags = 32)
    {
        return Virtual<void*(__stdcall*)(void*, const char*, uint32_t)>(frame, 72)(frame, name, flags);
    }
    void ShowFrame(void* frame, bool shown) { Virtual<int(__stdcall*)(void*, uint32_t)>(frame, 48)(frame, shown ? 1 : 0); }
    void PlaceFrame(void* frame, const float* position) { Virtual<int(__stdcall*)(void*, const float*)>(frame, 8)(frame, position); }
    const float* FramePosition(void* frame) { return reinterpret_cast<const float*>(uintptr_t(frame) + 176); }

    // The local position as the game's key list places its rows: written, the matrices made again
    void SetLocalPosition(void* frame, const float* position)
    {
        std::memcpy(reinterpret_cast<float*>(uintptr_t(frame) + 176), position, 3 * sizeof(float));
        auto& flags = At<uint32_t>(frame, 224);
        if (int32_t(flags) >= 0)
            flags = (flags & 0xBFFFFEDF) | 0x40000000;
    }
    void* Parent(void* frame) { return At<void*>(frame, 264); }

    void Invalidate(void* frame) { At<uint32_t>(frame, 224) = (At<uint32_t>(frame, 224) & ~0x13Cu) | 0x40000000; }

    // A visual stretched along the row (its own x is across the screen, 1080 pixels to the key panel's units as
    // its rows are apart): scale 1 at its own width; the move keeps the given edge in place
    void Stretch(void* visual, float x, float scale)
    {
        At<float>(visual, 176) = x;
        At<float>(visual, 208) = scale;
        Invalidate(visual);
        At<uint32_t>(visual, 464) &= ~0x40000u;     // its bounds, which place its text, are made again
    }

    class String
    {
    public:
        explicit String(const std::string& text) { api.makeString(&data, "%s", text.c_str()); }
        ~String()
        {
            if (data && --data->references == 0)
                api.free(data);
        }
        String(const String&) = delete;
        String& operator=(const String&) = delete;
        StringData* Get() const { return data; }
        StringData** Address() { return &data; }
    private:
        StringData* data = nullptr;
    };

    void AddMessage(uint8_t* child, const Message& message)
    {
        auto array = reinterpret_cast<Array*>(child + 16);
        api.insertMessage(array, array->end, 1, &message);
    }

    Message Property(uint32_t event, uint32_t value = 0, uint32_t b = 0) { return { 0, event, value, b, 0, nullptr }; }

    uint32_t IdOf(const uint8_t* child) { return At<uint32_t>(child, 8); }

    const char* NameOf(const uint8_t* child)
    {
        auto name = At<StringData*>(child, 4);
        return name ? name->text : "";
    }

    // The Plugins panel of one Setup page (the main menu's and the pause menu's managers each build one)
    struct Host
    {
        void* manager = nullptr;
        uint32_t page = 0;
        uint32_t panel = 0, title = 0, list = 0, group = 0, button = 0;
        uint32_t rows[Slots]{};
        uint32_t help[HelpLines]{};
        std::vector<uint32_t> others;   // the Setup page's other panels
        std::string labels[Slots], values[Slots], helpText[HelpLines];
        void* names[Slots]{};
        float nameX = 0.0f, boxX = 0.0f;
        float nameWidth[Slots]{}, boxWidth[Slots]{};
        float column = 0.0f, gap = 0.0f, extra = 0.0f;
        std::string titleText;
        int focused = -1;
    };
    Host hosts[2];
    Host* current = nullptr;            // the host whose panel was opened last

    // The pad on the panel (the game's menus follow the mouse)
    struct Pad
    {
        MenuList::Repeat vertical, horizontal, shoulder;
        MenuList::StickAxis stickX, stickY;
        WORD held = 0;
    } pad;

    RWGTAMenu::Model model;
    size_t modelPage = RWGTAMenu::Model::RootPage;
    MenuList::WheelNotches notches;
    unsigned padGeneration = 0;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    std::string Language()
    {
        static constexpr std::pair<const char*, const char*> languages[] =
        {
            { "LangGerman.dta", "de" }, { "LangFrench.dta", "fr" }, { "LangItalian.dta", "it" },
            { "LangSpanish.dta", "es" }, { "LangEnglish.dta", "en" },
        };
        const auto folder = GetExeModulePath();
        for (const auto& [file, tag] : languages)
        {
            if (std::filesystem::exists(folder / file))
                return tag;
        }
        return "en";
    }

    // The game's fonts hold the Windows-1252 letters; upper: in capitals, like the game's buttons and key rows
    std::string Game(const std::string& utf8, bool upper = false)
    {
        auto wide = asi_settings::text::Widen(utf8);
        if (upper && !wide.empty())
            CharUpperBuffW(wide.data(), DWORD(wide.size()));
        std::string result;
        for (wchar_t c : wide)
        {
            char mapped = '?';
            WideCharToMultiByte(1252, 0, &c, 1, &mapped, 1, "?", nullptr);
            result += mapped;
        }
        return result;
    }

    // Widgets of the page's window, found by their ids
    void* Window(const Host& host)
    {
        auto windows = At<void**>(host.manager, 324);
        return windows ? windows[host.page] : nullptr;
    }

    void* Child(void* group, uint32_t id)
    {
        if (!group)
            return nullptr;
        const int index = Virtual<int(__thiscall*)(void*, uint32_t)>(group, 0)(group, id);
        const auto begin = At<void**>(group, 8), end = At<void**>(group, 12);
        return index >= 0 && begin + index < end ? begin[index] : nullptr;
    }

    void* Panel(const Host& host) { return Child(Window(host), host.panel); }
    void* List(const Host& host) { return Child(Panel(host), host.list); }

    // A group's selection on one of its widgets (as the pointer or the keys select it)
    void Select(void* group, uint32_t id)
    {
        if (group && Virtual<int(__thiscall*)(void*, uint32_t)>(group, 0)(group, id) != At<int>(group, 108))
        {
            Virtual<int(__thiscall*)(void*, uint32_t)>(group, 52)(group, 15);
            Virtual<int(__thiscall*)(void*, uint32_t)>(group, 48)(group, id);
        }
    }

    void Send(void* widget, uint32_t event, uint32_t value = 0, StringData* text = nullptr)
    {
        if (!widget)
            return;
        Message message{ 0, event, value, 0, 0, text };
        Virtual<char(__thiscall*)(void*, Message*)>(widget, 108)(widget, &message);
    }

    void SetText(void* widget, int style, const std::string& text)
    {
        String string(text.empty() ? std::string(" ") : text);
        Send(widget, SetString, uint32_t(style), string.Get());
    }

    bool Visible(void* widget) { return widget && At<uint8_t>(widget, 101) != 0; }

    std::string TitleText()
    {
        const auto& pages = model.Pages();
        if (modelPage == RWGTAMenu::Model::RootPage || modelPage >= pages.size())
            return Game(model.Text("menu.plugins")) + ":";
        return Game(pages[modelPage].title) + ":";
    }

    // The help in lines as wide as the panel's text lines, measured with the game's font
    std::vector<std::string> Wrap(void* widget, const std::string& text)
    {
        std::vector<std::string> lines;
        if (!widget || text.empty())
            return lines;
        const auto object = At<void*>(widget, 108);
        if (!object || !At<void*>(object, 44))
            return { text };
        const float width = At<float>(object, 24);
        auto measure = [&](const std::string& line)
        {
            String string(line);
            return float(api.textWidth(object, string.Address(), api.textHeight(object)));
        };
        std::string line, word;
        auto flush = [&]()
        {
            if (word.empty())
                return;
            const auto candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && measure(candidate) > width)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = candidate;
            word.clear();
        };
        for (const char c : text)
        {
            if (c == ' ')
                flush();
            else
                word += c;
        }
        flush();
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }

    // A text's width in pixels of 1080 with the font of a text widget (0 before it has one)
    float Measure(void* widget, const std::string& line)
    {
        const auto object = widget ? At<void*>(widget, 108) : nullptr;
        if (!object || !At<void*>(object, 44))
            return 0.0f;
        String string(line);
        return float(api.textWidth(object, string.Address(), api.textHeight(object)));
    }

    // A row's name column and value box: one value column for the whole page, as the key list has (255 and 210 of
    // 485 pixels, the names' column wider when a name of the page needs it); a row without a value is one box across
    // the row
    void Arrange(Host& host, int slot, const std::string& label, void* text, void* field, float column, float gap, float extra)
    {
        float nameWidth = column, boxWidth = RowWidth + extra - gap - column;
        if (label.empty())
        {
            nameWidth = 0.0f;
            boxWidth = RowWidth;
        }
        if (nameWidth == host.nameWidth[slot] && boxWidth == host.boxWidth[slot])
            return;
        host.nameWidth[slot] = nameWidth;
        host.boxWidth[slot] = boxWidth;
        // The name keeps its left edge, the box its right edge
        if (host.names[slot] && nameWidth > 0.0f)
            Stretch(host.names[slot], host.nameX + (nameWidth - NameColumn) * 0.5f * PixelZ, nameWidth / NameColumn);
        // The box and its highlighted look
        for (auto visual : { At<void*>(field, 148), At<void*>(field, 152) })
        {
            if (visual)
                Stretch(visual, host.boxX + (extra - (boxWidth - BoxColumn) * 0.5f) * PixelZ, boxWidth / BoxColumn);
        }
        Send(text, LayoutText);
        Send(field, LayoutText);
    }

    // The window's rows in the slots: names, values (a box only where a row has a value), the scroll bar, the title
    void Fill(Host& host)
    {
        auto& window = model.Window(modelPage);
        window.SetSlots(Slots);
        const auto shown = model.Shown(modelPage, false);
        const auto list = List(host);
        // The page's value column: after its longest name (of all its rows, so it stays while the list scrolls)
        float column = NameColumn, gap = ColumnGap, extra = 0.0f;
        if (const auto first = Child(list, host.rows[0]))
        {
            const auto text = At<void*>(first, 116), field = At<void*>(first, 120);
            // Measured with their fonts: a text gets its font with its first string (written again below)
            if (!At<void*>(At<void*>(text, 108), 44))
            {
                SetText(text, 12, " ");
                host.labels[0] = Unset;
            }
            if (!At<void*>(At<void*>(field, 108), 44))
            {
                SetText(field, 13, " ");
                host.values[0] = Unset;
            }
            // The longest value of a preset row is the longest preset name
            float box = MinBox;
            for (const auto key : { "menu.vanilla", "menu.recommended", "menu.enhanced", "menu.custom" })
                box = std::max(box, Measure(field, Game(model.Text(key))) + BoxMargin);
            for (const auto row : model.ListRows(modelPage, false))
            {
                if (row && !RWGTAMenu::Model::Opens(*row) && !model.Value(*row).empty())
                {
                    column = std::max(column, Measure(text, Game(model.Label(*row), true)) + TextMargin);
                    box = std::max(box, Measure(field, Game(model.Value(*row))) + BoxMargin);
                }
            }
            // Names and values both whole:
            // the gap between them narrows first, then the boxes reach into the room right of them, then the names' column
            gap = std::clamp(RowWidth - column - box, MinGap, ColumnGap);
            extra = std::clamp(column + gap + box - RowWidth, 0.0f, RightSpare);
            column = std::min(column, RowWidth + extra - gap - box);
        }
        if (column != host.column || gap != host.gap || extra != host.extra)
        {
            host.column = column;
            host.gap = gap;
            host.extra = extra;
            for (auto& width : host.nameWidth) width = -1.0f;
            for (auto& label : host.labels) label = "\x01";
        }
        for (int s = 0; s < Slots; ++s)
        {
            const auto row = s < int(shown.size()) ? shown[s] : nullptr;
            // A setting: its name and its value in the box; a plugin or category: its name in a box across the row
            std::string label, value;
            bool opens = row && RWGTAMenu::Model::Opens(*row);
            if (row)
            {
                label = Game(model.Label(*row), true);
                value = opens ? std::string() : Game(model.Value(*row));
            }
            const auto widget = Child(list, host.rows[s]);
            if (!widget)
                continue;
            const auto text = At<void*>(widget, 116), field = At<void*>(widget, 120);
            // A box across the row for a plugin or category and for an action without a value (Restore defaults)
            if (opens || (row && value.empty()))
            {
                value = label;
                label.clear();
            }
            if (Visible(widget) != (row != nullptr))
            {
                Send(widget, row ? Show : Hide);
                // Shown again, the row is arranged again
                host.nameWidth[s] = host.boxWidth[s] = -1.0f;
                host.labels[s] = host.values[s] = "\x01";
            }
            const bool changed = label != host.labels[s] || value != host.values[s];
            if (label != host.labels[s])
            {
                host.labels[s] = label;
                SetText(text, 12, label);
            }
            if (value != host.values[s])
            {
                host.values[s] = value;
                SetText(field, 13, value);
            }
            // Measured with the fonts the texts now have
            if (row && changed)
                Arrange(host, s, label, text, field, column, gap, extra);
        }
        // The list's selection on the window's row (the previous row loses its highlight first), while the panel
        // has the page's selection (the pointer or keys on it)
        const auto page = Window(host);
        const bool selected = page && At<int>(page, 108) == Virtual<int(__thiscall*)(void*, uint32_t)>(page, 0)(page, host.panel);
        if (list && selected && window.Slot() < size_t(Slots) && !shown.empty())
        {
            const int index = Virtual<int(__thiscall*)(void*, uint32_t)>(list, 0)(list, host.rows[window.Slot()]);
            if (At<int>(list, 108) != index)
            {
                Virtual<int(__thiscall*)(void*, uint32_t)>(list, 52)(list, 0);
                Virtual<int(__thiscall*)(void*, uint32_t)>(list, 48)(list, host.rows[window.Slot()]);
            }
        }
        host.focused = int(window.Slot());
        const auto panel = Panel(host);
        if (auto scroll = Child(panel, At<uint32_t>(list, 88)))
        {
            // As the game's lists tell it: the positions of the window, then the window's
            const int positions = int(window.Count()) - Slots + 1;
            Send(scroll, ScrollRange, uint32_t(positions));
            if (positions)
                Send(scroll, ScrollTo, uint32_t(window.First()));
        }
        std::string help;
        if (window.Slot() < shown.size() && shown[window.Slot()])
            help = Game(model.Help(*shown[window.Slot()]));
        if (model.RestartRequired())
            help += (help.empty() ? "" : " ") + Game(model.Text("menu.restartwarning"));
        const auto lines = Wrap(Child(panel, host.help[0]), help);
        for (int i = 0; i < HelpLines; ++i)
        {
            const auto line = i < int(lines.size()) ? lines[i] : std::string();
            if (line != host.helpText[i])
            {
                host.helpText[i] = line;
                SetText(Child(panel, host.help[i]), 11, line);
            }
        }
        const auto title = TitleText();
        if (title != host.titleText)
        {
            host.titleText = title;
            SetText(Child(panel, host.title), 11, title);
        }
    }

    void Open(Host& host)
    {
        current = &host;
        model.OpenMenu(ThisModule(), Language(), Slots);
        modelPage = RWGTAMenu::Model::RootPage;
        notches.Clear();
        for (auto& label : host.labels) label = "\x01";
        for (auto& value : host.values) value = "\x01";
        for (auto& line : host.helpText) line = "\x01";
        for (auto& width : host.nameWidth) width = 0.0f;
        host.titleText.clear();
        Fill(host);
    }

    void** world = nullptr;     // +20: the menus' manager now (main menu or pause menu)
    int* windowsShown = nullptr;    // the menu windows on screen

    bool Active(const Host& host)
    {
        return current == &host && model.IsOpen() && *world && At<void*>(*world, 20) == host.manager && Visible(Panel(host));
    }

    void Back(Host& host)
    {
        const auto parent = model.Back(modelPage);
        if (parent == SIZE_MAX)
        {
            // The keys go back to the Plugins button
            Send(Panel(host), Hide);
            model.Close();
            Select(Window(host), host.group);
            Select(Child(Window(host), host.group), host.button);
            return;
        }
        modelPage = parent;
        Fill(host);
    }

    void Accept(Host& host, int slot)
    {
        auto& window = model.Window(modelPage);
        const auto shown = model.Shown(modelPage, false);
        if (slot < 0 || slot >= int(shown.size()) || !shown[slot])
            return;
        window.Point(size_t(slot));
        const auto& row = *shown[slot];
        if (RWGTAMenu::Model::Opens(row))
        {
            if (const auto target = model.Enter(row); target != SIZE_MAX)
                modelPage = target;
        }
        else if (model.Enabled(row, false))
            model.Change(row, 0, false);
        Fill(host);
    }

    void Step(Host& host, int direction)
    {
        const auto shown = model.Shown(modelPage, false);
        const auto slot = model.Window(modelPage).Slot();
        if (slot < shown.size() && shown[slot] && !RWGTAMenu::Model::Opens(*shown[slot]) && model.Enabled(*shown[slot], false))
            model.Change(*shown[slot], direction, false);
        Fill(host);
    }

    Host* HostOfList(void* list)
    {
        for (auto& host : hosts)
        {
            if (Active(host) && At<uint32_t>(list, 96) == host.list)
                return &host;
        }
        return nullptr;
    }

    int SlotOfRow(const Host& host, void* row)
    {
        for (int s = 0; s < Slots; ++s)
        {
            if (At<uint32_t>(row, 96) == host.rows[s])
                return s;
        }
        return -1;
    }

    // Callbacks: thiscall(owner, value, widget, message, unused)
    // The button shows the panel in place of the other Setup panels, as theirs do
    char __fastcall PluginsClicked(Host* host, void*, int, void*, int, int)
    {
        for (const auto id : host->others)
        {
            if (auto other = Child(Window(*host), id); Visible(other))
                Send(other, Hide);
        }
        Send(Panel(*host), Show);
        Open(*host);
        // The keys go to the list, as when the pointer is on it
        Select(Window(*host), host->panel);
        Select(Panel(*host), host->list);
        Fill(*host);
        return 1;
    }

    char __fastcall BackClicked(Host* host, void*, int, void*, int, int)
    {
        if (Active(*host))
            Back(*host);
        return 1;
    }

    Message CallbackProperty(uint32_t filter, Host* host, void* function)
    {
        return { 0, Callback, filter, uint32_t(uintptr_t(host)), uint32_t(uintptr_t(function)), nullptr };
    }

    Host& HostFor(void* manager)
    {
        for (auto& host : hosts)
        {
            if (host.manager == manager)
                return host;
        }
        // The first manager is the main menu's; the pause menu's is made again for every game
        auto& host = hosts[hosts[0].manager ? 1 : 0];
        if (current == &host)
            current = nullptr;
        host = Host{};
        host.manager = manager;
        return host;
    }

    SafetyHookInline optionsHook, hotkeyHook, groupHook, listKeyHook, listWheelHook, windowKeyHook;

    // The Plugins button below Multiplayer Setup and its panel, made from the key setup panel's frames
    char __fastcall Options(uint8_t* options, void*, uint8_t* page, void* scene)
    {
        void* manager = At<void*>(options, 4);
        auto keys = Find(scene, "keysscreen01");
        String panelName("fusionfix plugins01");
        auto panelFrame = api.clone(manager, panelName.Address(), Parent(keys), keys);
        const auto result = optionsHook.thiscall<char>(options, page, scene);
        auto& host = HostFor(manager);
        host.page = At<uint32_t>(page, 64) >> 26;

        // The button
        uint8_t* group = nullptr;
        std::vector<uint8_t*> panels;
        for (auto child = At<uint8_t**>(page, 40); child < At<uint8_t**>(page, 44); ++child)
        {
            if (!strcmp(NameOf(*child), "GROptions"))
                group = *child;
            else if (At<uint32_t>(*child, 12) == PanelType)
                panels.push_back(*child);
        }
        auto groupFrame = Find(scene, "GROptions");
        auto above = Find(scene, "bmultiplayer setup");
        float position[3];
        std::memcpy(position, FramePosition(above), sizeof(position));
        position[1] -= ButtonStep;
        String buttonName("bfusionfix plugins");
        PlaceFrame(api.clone(manager, buttonName.Address(), groupFrame, above), position);

        // The panel, shown by the button (see PluginsClicked)
        auto panel = api.addChild(page, PanelType, "fusionfix plugins01");
        host.panel = IdOf(panel);
        AddMessage(panel, Property(Hide));
        host.others.clear();
        for (auto other : panels)
            host.others.push_back(IdOf(other));
        auto button = api.addNested(group, ButtonType, "bfusionfix plugins");
        host.group = IdOf(group);
        host.button = IdOf(button);
        String caption(Game(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins"), true));
        Message text = Property(SetString, 13);
        text.text = caption.Get();
        AddMessage(button, text);
        AddMessage(button, CallbackProperty(Clicked, &host, reinterpret_cast<void*>(&PluginsClicked)));

        // The panel's widgets: the title, the list with its scroll bar and Back
        auto title = api.addNested(panel, TextType, "text_last save01");
        host.title = IdOf(title);
        // The title goes up to the panel's top; the help lines take its place and the combo's
        auto titleFrame = Find(panelFrame, "text_last save01", 0x21);
        float titlePosition[3];
        std::memcpy(titlePosition, FramePosition(titleFrame), sizeof(titlePosition));
        for (int i = 0; i < HelpLines; ++i)
        {
            char name[24];
            sprintf_s(name, "fusionfix help%d", i);
            String helpName(name);
            float position[3];
            std::memcpy(position, titlePosition, sizeof(position));
            position[2] += (265.0f - HelpTop - HelpLine * float(i)) * PixelZ;
            SetLocalPosition(api.clone(manager, helpName.Address(), Parent(titleFrame), titleFrame), position);
            auto line = api.addNested(panel, TextType, name);
            host.help[i] = IdOf(line);
            // Its font from the start: the help is measured with it
            String empty(" ");
            Message text = Property(SetString, 11);
            text.text = empty.Get();
            AddMessage(line, text);
        }
        titlePosition[2] += (265.0f - TitleTop) * PixelZ;
        SetLocalPosition(titleFrame, titlePosition);
        auto combo = api.addNested(panel, ComboType, "controls");
        AddMessage(combo, Property(Hide));
        auto scroll = api.addNested(panel, ScrollType, "scroll00");
        if (auto template_ = Find(panelFrame, "hkinput"))
            ShowFrame(template_, false);
        const float origin[3]{};
        String listName("GRFusionFix");
        auto listFrame = api.group(manager, listName.Address(), 6, panelFrame, origin);
        auto list = api.addNested(panel, ListType, "GRFusionFix");
        host.list = IdOf(list);
        AddMessage(list, Property(VisibleRows, Slots));
        AddMessage(list, Property(Link, IdOf(scroll)));
        uint32_t spacing{};
        std::memcpy(&spacing, &RowSpacingZ, sizeof(spacing));
        AddMessage(list, Property(RowSpacing, 0, spacing));
        AddMessage(scroll, Property(Link, host.list));
        auto rowTemplate = Find(scene, "hkinput");
        for (int s = 0; s < Slots; ++s)
        {
            char name[16];
            sprintf_s(name, "Plugin%02d", s);
            String rowName(name);
            float rowPosition[3];
            std::memcpy(rowPosition, FramePosition(rowTemplate), sizeof(rowPosition));
            rowPosition[2] -= RowSpacingZ * float(s);
            auto frame = api.clone(manager, rowName.Address(), listFrame, rowTemplate);
            SetLocalPosition(frame, rowPosition);
            ShowFrame(frame, true);
            // The row's name and its value box (the first of its visuals right of its name)
            auto label = Find(frame, "hktext", 0xFFFF);
            host.names[s] = label;
            host.nameX = FramePosition(label)[0];
            for (auto child = At<void*>(frame, 268); child; child = At<void*>(child, 272))
            {
                if (child != label && FramePosition(child)[0] > FramePosition(label)[0])
                {
                    host.boxX = FramePosition(child)[0];
                    break;
                }
            }
            auto row = api.addNested(list, HotkeyType, name);
            host.rows[s] = IdOf(row);
        }
        auto defaults = api.addNested(panel, ButtonType, "bdefault*");
        AddMessage(defaults, Property(Hide));
        auto back = api.addNested(panel, ButtonType, "bback01");
        AddMessage(back, Property(SetTextId, 13, BackTextId));
        AddMessage(back, CallbackProperty(Clicked, &host, reinterpret_cast<void*>(&BackClicked)));
        return result;
    }

    // A click or Enter on one of the panel's rows opens or changes it (the key rows would wait for a key)
    int __fastcall HotkeyActivate(uint8_t* row, void*, int id)
    {
        for (auto& host : hosts)
        {
            if (!host.manager || !Active(host))
                continue;
            const int slot = SlotOfRow(host, row);
            if (slot >= 0)
            {
                Accept(host, slot);
                return 1;
            }
        }
        return hotkeyHook.thiscall<int>(row, id);
    }

    // The scroll bar's arrows and thumb move the window over the list
    char __fastcall GroupSend(uint8_t* group, void*, Message* message)
    {
        if (const auto host = HostOfList(group); host && message->target == 0)
        {
            const uint32_t event = message->event & 0x3000FFF;
            auto& window = model.Window(modelPage);
            if (event == ScrollUp || event == ScrollDown)
            {
                window.Scroll(event == ScrollUp ? -1 : 1);
                Fill(*host);
                return 1;
            }
            if (event == ScrollTo)
            {
                while (window.First() > message->value && window.Scroll(-1)) {}
                while (window.First() < message->value && window.Scroll(1)) {}
                Fill(*host);
                return 1;
            }
        }
        return groupHook.thiscall<char>(group, message);
    }

    // Keys of the list: Up/Down by a row (wrapping), Page Up/Down, Home/End, Left/Right change the value
    char __fastcall ListKey(uint8_t* list, void*, int key)
    {
        if (const auto host = HostOfList(list))
        {
            auto& window = model.Window(modelPage);
            switch (uint8_t(key))
            {
                case DikUp: window.Move(-1); break;
                case DikDown: window.Move(1); break;
                case DikPageUp: window.Page(-1); break;
                case DikPageDown: window.Page(1); break;
                case DikHome: window.Edge(-1); break;
                case DikEnd: window.Edge(1); break;
                case DikLeft: Step(*host, -1); return 1;
                case DikRight: Step(*host, 1); return 1;
                default: return listKeyHook.thiscall<char>(list, key);
            }
            Fill(*host);
            return 1;
        }
        return listKeyHook.thiscall<char>(list, key);
    }

    // The wheel in whole notches: high resolution wheels report parts of a notch, kept until they add up to one
    int __fastcall ListWheel(void* list, void*, int a2, int delta)
    {
        const int count = notches.Take(delta);
        if (!count)
            return 1;
        return listWheelHook.thiscall<int>(list, a2, count * WHEEL_DELTA);
    }

    // D-pad or left stick: Up/Down by a row with repeat, Left/Right the value; A accepts, B goes back a level,
    // the shoulders by a window
    void Gamepad(Host& host)
    {
        XINPUT_STATE state;
        DWORD slot = 0;
        if (!PadInput::Read(state, slot))
            return;
        const auto& gamepad = state.Gamepad;
        const WORD buttons = gamepad.wButtons;
        const WORD pressed = buttons & ~pad.held;
        pad.held = buttons;
        const auto now = GetTickCount64();
        const int y = (buttons & XINPUT_GAMEPAD_DPAD_UP) ? -1 : (buttons & XINPUT_GAMEPAD_DPAD_DOWN) ? 1 : -pad.stickY.Direction(gamepad.sThumbLY);
        const int x = (buttons & XINPUT_GAMEPAD_DPAD_LEFT) ? -1 : (buttons & XINPUT_GAMEPAD_DPAD_RIGHT) ? 1 : pad.stickX.Direction(gamepad.sThumbLX);
        const int page = (buttons & XINPUT_GAMEPAD_LEFT_SHOULDER) ? -1 : (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER) ? 1 : 0;
        auto& window = model.Window(modelPage);
        bool changed = false;
        if (pad.vertical.Step(y != 0, now))
            changed = window.Move(y);
        if (pad.shoulder.Step(page != 0, now))
            changed = window.Page(page) || changed;
        if (changed)
            Fill(host);
        if (pad.horizontal.Step(x != 0, now))
            Step(host, x);
        if (pressed & XINPUT_GAMEPAD_A)
            Accept(host, int(window.Slot()));
        else if (pressed & XINPUT_GAMEPAD_B)
            Back(host);
    }

    // Esc goes back a level: from the plugins list to the Plugins button
    char __fastcall WindowKey(uint8_t* window, void*, int key)
    {
        if (uint8_t(key) == DikEscape)
        {
            for (auto& host : hosts)
            {
                if (host.manager && Active(host) && Window(host) == window)
                {
                    Back(host);
                    return 1;
                }
            }
        }
        return windowKeyHook.thiscall<char>(window, key);
    }
}

export namespace HD2Menu
{
    void Init()
    {
        model.RememberRunningSettings(FixSettings());
        world = *hook::get_pattern<void**>("A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 83 EC 14 53 55 56 8D 44 24 18", 1);
        windowsShown = *hook::get_pattern<int*>("A1 ? ? ? ? 83 EC 10 85 C0 56", 1);
        api.addChild = reinterpret_cast<decltype(api.addChild)>(hook::get_pattern(
            "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 08 53 55 8B E9"));
        api.addNested = reinterpret_cast<decltype(api.addNested)>(hook::get_pattern(
            "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 10 53 55 8B E9 33 DB"));
        api.free = reinterpret_cast<decltype(api.free)>(hook::get_pattern("FF 74 24 04 E8 ? ? ? ? 59 C3 B8"));
        api.makeString = reinterpret_cast<decltype(api.makeString)>(hook::get_pattern("8B 44 24 08 81 EC 00 08 00 00"));
        api.insertMessage = reinterpret_cast<decltype(api.insertMessage)>(hook::get_pattern(
            "83 EC 0C 8B 51 0C 53 55 56 8B 71 08 B8 AB AA AA 2A 2B D6 57 F7 EA 8B 7C 24 24 89 4C 24 10 C1 FA 02"));
        api.group = reinterpret_cast<decltype(api.group)>(hook::get_pattern("51 56 57 8B F1 E8 ? ? ? ? 8B 54 24 14"));
        api.clone = reinterpret_cast<decltype(api.clone)>(hook::get_pattern(
            "51 8B 54 24 10 56 57 8B F1 6A 00 8D 4C 24 0C C7 44 24 0C 00 00 00 00 E8 ? ? ? ? 8B 44 24 10"));

        // The text height function starts 7 bytes earlier (its start is hooked for the 4:3 frame)
        api.textHeight = reinterpret_cast<decltype(api.textHeight)>(hook::get_pattern("0F BF 49 06 89 4C 24 FC DB 44 24 FC D8 48 08", -7));
        api.textWidth = reinterpret_cast<decltype(api.textWidth)>(hook::get_pattern("83 EC 08 A0 ? ? ? ? 53 8B 5C 24 14 55 56 33 F6 33 ED 57 8B 7C 24 1C 89 4C 24 14"));
        optionsHook = safetyhook::create_inline(hook::get_pattern(
            "55 8B EC 83 E4 F0 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 6C 56 57 8D 44 24 24"), Options);
        hotkeyHook = safetyhook::create_inline(hook::get_pattern(
            "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 18 56 8B F1 8B 4E 78"), HotkeyActivate);
        groupHook = safetyhook::create_inline(hook::get_pattern(
            "55 8B EC 83 E4 F0 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC EC 00 00 00 8B 45 08"), GroupSend);
        listKeyHook = safetyhook::create_inline(hook::get_pattern(
            "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 34 53 56 8B F1 57"), ListKey);
        listWheelHook = safetyhook::create_inline(hook::get_pattern(
            "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 8B 41 58"), ListWheel);
        windowKeyHook = safetyhook::create_inline(hook::get_pattern("53 56 8B F1 8B 4E 6C 8B 06"), WindowKey);

        WFP::onGameProcessEvent() += []()
        {
            // Rain Droplets keeps its drops off the menus (main menu and pause menu)
            RainDroplets::MenuOpen(*windowsShown > 0);
            bool panel = false;
            for (auto& host : hosts)
            {
                if (!host.manager || !Active(host))
                    continue;
                panel = true;
                // Another Setup panel shown by its button takes the panel's place
                const auto window = Window(host);
                if (std::any_of(host.others.begin(), host.others.end(), [&](uint32_t id) { return Visible(Child(window, id)); }))
                {
                    Send(Panel(host), Hide);
                    model.Close();
                    continue;
                }
                // The row under the pointer (the game moves the list's selection while the mouse moves)
                const auto list = List(host);
                const int index = list ? At<int>(list, 108) : -1;
                const auto begin = list ? At<void**>(list, 8) : nullptr;
                const int slot = index >= 0 ? SlotOfRow(host, begin[index]) : -1;
                if (slot >= 0 && slot != host.focused)
                {
                    model.Window(modelPage).Point(size_t(slot));
                    host.focused = slot;
                    Fill(host);
                }
                Gamepad(host);
                if (RWGTAMenu::Model::Changed().exchange(false))
                    Fill(host);
            }
            HD2Pad::Screen(panel, *windowsShown > 0);
            // Key setup's rows name their keys again for the device used last
            if (const auto generation = HD2Pad::Generation.load(); generation != padGeneration)
            {
                padGeneration = generation;
                // The game's Setup panels (not the Plugins panel, whose rows aren't bindings) of the menus' current
                // manager: the pause menu's is made again for every game
                for (auto& host : hosts)
                {
                    if (!host.manager || !*world || At<void*>(*world, 20) != host.manager)
                        continue;
                    for (const auto id : host.others)
                        Send(Child(Window(host), id), LayoutText);
                }
            }
        };
    }
}
