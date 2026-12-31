module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/PadInput.hpp"

export module NativeMenu;

import ComVars;

// The Plugins page: a fifth tab on the game's Options screen (main menu and in game), drawn like the other four. Its
// panel is the game's own save list (the same frame, rows, font and selection bar the Save and Load panels use): the
// first row holds the page's title, the next rows the plugins, a plugin's settings and categories (the value on the
// right like a save's date), the last rows the help of the selected row in the font of the game's dialogs.
namespace ParadiseMenu
{
    template <typename T = uintptr_t>
    T& At(const void* base, ptrdiff_t offset) { return *reinterpret_cast<T*>(uintptr_t(base) + offset); }

    template <typename F>
    F Virtual(void* object, size_t offset) { return reinterpret_cast<F>((*reinterpret_cast<uintptr_t**>(object))[offset / 4]); }

    constexpr int Slots = 8;            // rows of the save list
    constexpr int TitleRow = 0, FirstRow = 1, ListRows = 3, HelpRow = FirstRow + ListRows;   // the rest hold the help
    constexpr int HelpLineChars = 46;   // a line of the dialog font in a row (7 pixels a letter), two lines a row
    constexpr int TabTop = 27, TabWidth = 75, TabHeight = 20, TabStep = 73, FirstTab = 46;
    constexpr uint32_t Red = 0xFF0000, White = 0xFFFFFF;
    constexpr int LoadMode = 2;
    constexpr int TabFontHeight = 14, TabTextTop = 2;     // the game's tab lettering in pixels of the tab picture
    constexpr uint8_t DikEscape = 0x01, DikBack = 0x0E, DikEnter = 0x1C, DikPadEnter = 0x9C, DikUp = 0xC8, DikDown = 0xD0;
    constexpr uint8_t DikLeft = 0xCB, DikRight = 0xCD, DikPageUp = 0xC9, DikPageDown = 0xD1, DikHome = 0xC7, DikEnd = 0xCF;

    struct Api
    {
        void* (__cdecl* allocate)(size_t) = nullptr;
        void* (__thiscall* text)(void* memory, const char* name) = nullptr;
        void(__thiscall* addChild)(void* parent, void* child) = nullptr;
        void* (__thiscall* stream)(void* memory, const void* data, size_t size, const char* name) = nullptr;
        void* (__thiscall* saveList)(void* memory) = nullptr;
        void(__thiscall* addPanel)(void* parent, void* panel, int layer) = nullptr;
        void(__thiscall* placeSelection)(void* list) = nullptr;
        void(__thiscall* focus)(void* input, int layer, void* widget) = nullptr;
        void* (__cdecl* gui)() = nullptr;
        void* (__thiscall* find)(void* gui, void* parent, const char* name) = nullptr;
        float* cursor = nullptr;    // x, y in the 800x600 picture
    } api;

    SafetyHookInline resourceHook, optionsHook, commandHook, destroyHook, escapeHook;
    uint64_t escapeBack = 0;        // when Esc last went back a page

    // The Options screen's Plugins tab and panel
    struct Page
    {
        void* options = nullptr;
        void* tab = nullptr;
        void* panel = nullptr;
        void* compact[HelpRow]{};
        int rowWidth[HelpRow]{};
        void* help[Slots - HelpRow]{};
        int tabShown = -1;
        std::string labels[Slots], values[Slots], helpText[Slots - HelpRow];
        uint8_t keys[256]{};
    };
    std::map<void*, Page> pages;     // per Options screen (the title menu and the game each make one)
    Page none;
    Page* current = &none;          // the screen whose Plugins page was opened last

    uintptr_t panelTable[64]{};     // the save list's table with the page's input

    // A pad on the page (the game itself has none): d-pad or left stick, A, B, the shoulders
    struct Pad
    {
        MenuList::Repeat vertical, horizontal, shoulder;
        MenuList::StickAxis stickX, stickY;
        WORD held = 0;
    } pad;

    RWGTAMenu::Model model;
    size_t modelPage = RWGTAMenu::Model::RootPage;
    MenuList::WheelNotches notches;
    std::atomic<int> wheel{ 0 };

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    // The game's fonts hold the Windows-1251 letters
    std::string Game(const std::string& utf8)
    {
        std::string result;
        for (wchar_t c : asi_settings::text::Widen(utf8))
        {
            char mapped = '?';
            WideCharToMultiByte(1251, 0, &c, 1, &mapped, 1, "?", nullptr);
            result += mapped;
        }
        return result;
    }

    std::string Language()
    {
        auto tag = FixSettings().Get("MAIN.TextLanguage");
        return tag.empty() || tag == "auto" ? "en" : tag;
    }

    void SetText(void* widget, const std::string& text)
    {
        if (widget)
            Virtual<void(__thiscall*)(void*, const char*)>(widget, 164)(widget, text.c_str());
    }

    // A text of the game's (its name unique in its parent: a parent takes one widget of a name)
    void* AddText(void* parent, const char* name, const char* font, uint32_t colour, int align, int l, int t, int r, int b)
    {
        auto widget = api.text(api.allocate(0x88), name);
        api.addChild(parent, widget);
        Virtual<void(__thiscall*)(void*, const char*, uint32_t)>(widget, 160)(widget, font, colour);
        Virtual<void(__thiscall*)(void*, int, int, int, int, int)>(widget, 156)(widget, l, t, r, b, 0);
        Virtual<void(__thiscall*)(void*, int)>(widget, 188)(widget, align);
        // Seen, not pointed at: clicks go to what lies under it (as the game makes its pictures)
        Virtual<void(__thiscall*)(void*, int)>(widget, 100)(widget, 0);
        SetText(widget, " ");
        return widget;
    }

    void Show(void* widget, bool shown)
    {
        if (widget)
            Virtual<void(__thiscall*)(void*, int)>(widget, 68)(widget, shown ? 1 : 0);
    }

    // A widget's rectangle in its parent: left, top, right, bottom
    const int* Rect(void* widget) { return reinterpret_cast<const int*>(Virtual<uintptr_t(__thiscall*)(void*)>(widget, 84)(widget) + 16); }

    // The save list: its left texts (+84), right texts (+116), selection (+148), selected row (+156)
    void* LeftText(const Page& page, int slot) { return At<void*>(page.panel, 84 + 4 * slot); }
    void* RightText(const Page& page, int slot) { return At<void*>(page.panel, 116 + 4 * slot); }
    int& Selected() { return At<int>(current->panel, 156); }

    // The help in lines of the dialog font (one width a letter)
    std::vector<std::string> Wrap(const std::string& text)
    {
        std::vector<std::string> lines;
        std::string line, word;
        auto flush = [&]()
        {
            if (word.empty())
                return;
            if (!line.empty() && line.size() + 1 + word.size() > size_t(HelpLineChars))
            {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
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

    std::string TitleText()
    {
        const auto& pages = model.Pages();
        if (modelPage == RWGTAMenu::Model::RootPage || modelPage >= pages.size())
            return Game(model.Text("menu.plugins"));
        return Game(pages[modelPage].title);
    }

    void Fill()
    {
        auto& window = model.Window(modelPage);
        window.SetSlots(ListRows);
        const auto shown = model.Shown(modelPage, false);
        // Save names and dates use ten pixels per Windows-1251 character. Leave one cell between them.
        auto fits = [](int row, const std::string& label, const std::string& value)
        {
            return 10 * int(label.size() + value.size() + !value.empty()) <= current->rowWidth[row];
        };
        auto set = [&](int row, const std::string& label, const std::string& value)
        {
            if (label == current->labels[row] && value == current->values[row])
                return;
            current->labels[row] = label;
            current->values[row] = value;
            const bool compact = !fits(row, label, value);
            SetText(LeftText(*current, row), compact ? "" : label);
            SetText(RightText(*current, row), compact ? "" : value);
            // The dialog font fits two lines in a save slot, as in the help below.
            std::string text;
            if (compact)
            {
                const size_t cells = current->rowWidth[row] / 7;
                const auto line = [cells](const std::string& s)
                {
                    return s.size() <= cells ? s : s.substr(0, cells - 3) + "...";
                };
                text = line(label) + "\n" + line(value);
            }
            SetText(current->compact[row], text);
        };
        // The title; on its right the marks of rows above and below the shown ones
        set(TitleRow, TitleText(), std::string(window.Above() ? "^" : "") + (window.Above() && window.Below() ? " " : "")
            + (window.Below() ? "v" : ""));
        for (int s = 0; s < ListRows; ++s)
        {
            std::string label, value;
            if (s < int(shown.size()) && shown[s])
            {
                const auto& row = *shown[s];
                if (!RWGTAMenu::Model::Opens(row))
                    value = Game(model.Value(row));
                if (row.setting)
                    label = Game(OtherPlugins::Text(*row.plugin, row.setting->label));
                if (!row.setting || !fits(FirstRow + s, label, value))
                    label = Game(model.Label(row));
            }
            set(FirstRow + s, label, value);
        }
        Selected() = FirstRow + int(window.Slot());
        api.placeSelection(current->panel);

        std::string help;
        if (window.Slot() < shown.size() && shown[window.Slot()])
            help = Game(model.Help(*shown[window.Slot()]));
        if (model.RestartRequired())
            help += (help.empty() ? "" : " ") + Game(model.Text("menu.restartwarning"));
        const auto lines = Wrap(help);
        for (int r = 0; r < Slots - HelpRow; ++r)
        {
            std::string text;
            for (size_t l = 2 * r; l < lines.size() && l < size_t(2 * r + 2); ++l)
                text += (text.empty() ? "" : "\n") + lines[l];
            if (text != current->helpText[r])
                SetText(current->help[r], current->helpText[r] = text);
        }
    }

    void Open()
    {
        model.OpenMenu(ThisModule(), Language(), ListRows);
        modelPage = RWGTAMenu::Model::RootPage;
        notches.Clear();
        wheel = 0;
        for (auto& label : current->labels) label = "\x01";
        for (auto& value : current->values) value = "\x01";
        for (auto& text : current->helpText) text = "\x01";
        Fill();
    }

    bool Active() { return current->panel && model.IsOpen() && At<void*>(current->options, 164) == current->panel; }

    void Back()
    {
        const auto parent = model.Back(modelPage);
        if (parent == SIZE_MAX)
            return;
        modelPage = parent;
        Fill();
    }

    void Accept(int slot)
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
        Fill();
    }

    void Step(int direction)
    {
        const auto shown = model.Shown(modelPage, false);
        const auto slot = model.Window(modelPage).Slot();
        if (slot < shown.size() && shown[slot] && !RWGTAMenu::Model::Opens(*shown[slot]) && model.Enabled(*shown[slot], false))
            model.Change(*shown[slot], direction, false);
        Fill();
    }

    // The row under the pointer (its rectangle: +16 left, top, right, bottom in the panel, +36 the panel's place)
    int SlotAt(float x, float y)
    {
        for (int s = 0; s < ListRows; ++s)
        {
            const auto text = LeftText(*current, FirstRow + s);
            const auto rect = reinterpret_cast<const int*>(Virtual<uintptr_t(__thiscall*)(void*)>(text, 84)(text));
            const float left = float(rect[9] + rect[4]), top = float(rect[10] + rect[5]);
            const float right = float(rect[9] + rect[6]), bottom = float(rect[10] + rect[7]);
            if (x >= left && x < right && y >= top && y < bottom)
                return s;
        }
        return -1;
    }

    // The save list's input, for the page: a click selects a row, a click on the selected row opens or changes it
    char __fastcall Mouse(void* list, void*, uint8_t* input)
    {
        if (list != current->panel || !model.IsOpen())
            return 1;
        if (At<uint8_t>(input, 20))
        {
            const int slot = SlotAt(api.cursor[0], api.cursor[1]);
            if (slot >= 0 && slot < int(model.Shown(modelPage, false).size()))
            {
                if (slot == int(model.Window(modelPage).Slot()))
                    Accept(slot);
                else
                {
                    model.Window(modelPage).Point(size_t(slot));
                    Fill();
                }
            }
        }
        return 1;
    }

    // Keys: Up/Down by a row (wrapping), Page Up/Down, Home/End, Left/Right the value, Enter, Backspace/Esc back
    char __fastcall Keys(void* list, void*, uint8_t* input)
    {
        if (list != current->panel || !model.IsOpen())
            return 1;
        auto pressed = [&](uint8_t key)
        {
            const bool down = input[256 + key] != 0;
            const bool edge = down && !current->keys[key];
            current->keys[key] = down;
            return edge;
        };
        auto& window = model.Window(modelPage);
        bool handled = true;
        if (pressed(DikUp)) window.Move(-1);
        else if (pressed(DikDown)) window.Move(1);
        else if (pressed(DikPageUp)) window.Page(-1);
        else if (pressed(DikPageDown)) window.Page(1);
        else if (pressed(DikHome)) window.Edge(-1);
        else if (pressed(DikEnd)) window.Edge(1);
        else if (pressed(DikLeft)) { Step(-1); return 0; }
        else if (pressed(DikRight)) { Step(1); return 0; }
        else if (pressed(DikEnter) || pressed(DikPadEnter)) { Accept(int(window.Slot())); return 0; }
        else if ((pressed(DikBack) || pressed(DikEscape)) && modelPage != RWGTAMenu::Model::RootPage)
        {
            escapeBack = GetTickCount64();
            Back();
            return 0;
        }
        else handled = false;
        if (handled)
        {
            Fill();
            return 0;
        }
        return 1;
    }

    // In game Esc closes the Options screen; on a plugin page or category it goes back a page instead
    char __fastcall Escape(void* mode, void*)
    {
        if ((Active() && modelPage != RWGTAMenu::Model::RootPage) || GetTickCount64() - escapeBack < 100)
            return 0;
        return escapeHook.thiscall<char>(mode);
    }

    char __fastcall Nothing(void*, void*, int) { return 1; }

    void Gamepad()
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
            Fill();
        if (pad.horizontal.Step(x != 0, now))
            Step(x);
        if (pressed & XINPUT_GAMEPAD_A)
            Accept(int(window.Slot()));
        else if ((pressed & XINPUT_GAMEPAD_B) && modelPage != RWGTAMenu::Model::RootPage)
            Back();
    }

    // The Options screen: the Plugins tab after Camera, the tabs closer together to make room
    std::string Script(std::string text)
    {
        std::string out, line;
        std::istringstream lines(text);
        while (std::getline(lines, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            static constexpr const char* Tabs[] = { "video", "audio", "system", "camera" };
            for (int i = 0; i < 4; ++i)
            {
                const auto name = std::string(Tabs[i]) + "\tbutton\t";
                if (line.rfind(name, 0) == 0)
                {
                    const auto end = line.find('\t', name.size());
                    const int x = FirstTab + TabStep * i;
                    line = name + std::format("{},{},{},{}", x, TabTop, x + TabWidth - 1, TabTop + TabHeight) + line.substr(end);
                }
            }
            out += line + "\r\n";
        }
        const int x = FirstTab + TabStep * 4;
        out += std::format("fusionfix\tbutton\t{},{},{},{}\t\t\tpictures/interface/OptionsScreen/fusionfix_n.tga\t"
            "pictures/interface/OptionsScreen/fusionfix_n.tga\tpictures/interface/OptionsScreen/fusionfix_s.tga\toptions_top_button\r\n",
            x, TabTop, x + TabWidth - 1, TabTop + TabHeight);
        return out;
    }

    // The tab's name in the game's language: Russian when the game's own texts are
    std::wstring TabName()
    {
        bool russian = false;
        if (auto stream = resourceHook.ccall<void*>("scripts/Logic/str_res.txt"))
        {
            const std::string text(At<char*>(stream, 8), At<uint32_t>(stream, 12));
            const auto at = text.find("mm_tip_options\t");
            russian = at != text.npos && uint8_t(text[at + 15]) >= 0xC0;
            Virtual<void(__thiscall*)(void*, int)>(stream, 0)(stream, 1);
        }
        if (russian)
            return L"\x043F\x043B\x0430\x0433\x0438\x043D\x044B";
        auto name = asi_settings::text::Widen(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins"));
        CharLowerBuffW(name.data(), DWORD(name.size()));
        return name;
    }

    // The name lettered on the tab as the game's tabs are: red Arial, smoothed into the picture
    void Letter(uint16_t* pixels, int width, int height, bool topDown, const std::wstring& name)
    {
        BITMAPINFO info{};
        info.bmiHeader = { sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB };
        uint32_t* bits = nullptr;
        const auto dc = CreateCompatibleDC(nullptr);
        const auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
        if (!bitmap)
        {
            DeleteDC(dc);
            return;
        }
        const auto oldBitmap = SelectObject(dc, bitmap);
        const auto font = CreateFontW(-TabFontHeight, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS,
            CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Arial");
        const auto oldFont = SelectObject(dc, font);
        SetBkColor(dc, 0);
        SetTextColor(dc, 0xFFFFFF);
        SetBkMode(dc, OPAQUE);
        RECT box{ 0, TabTextTop, width, height };
        DrawTextW(dc, name.c_str(), int(name.size()), &box, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        GdiFlush();
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const int cover = bits[y * width + x] & 0xFF;
                if (!cover)
                    continue;
                auto& p = pixels[(topDown ? y : height - 1 - y) * width + x];
                auto mix = [&](int channel, int target) { return (channel * (255 - cover) + target * cover) / 255; };
                const int r = mix((p >> 10) & 31, 31), g = mix((p >> 5) & 31, 0), b = mix(p & 31, 0);
                p = uint16_t((p & 0x8000) | (r << 10) | (g << 5) | b);
            }
        }
        SelectObject(dc, oldFont);
        DeleteObject(font);
        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }

    // The tab's picture: the Camera tab's, its word replaced by the page's name
    std::vector<uint8_t> Blank(const uint8_t* tga, size_t size)
    {
        std::vector<uint8_t> out(tga, tga + size);
        if (size < 18 || out[2] != 2 || out[16] != 16)
            return out;
        const int width = out[12] | (out[13] << 8), height = out[14] | (out[15] << 8);
        auto pixels = reinterpret_cast<uint16_t*>(out.data() + 18 + out[0]);
        if (18 + out[0] + size_t(width) * height * 2 > size)
            return out;
        auto red = [](uint16_t p) { const int r = (p >> 10) & 31, g = (p >> 5) & 31, b = p & 31; return r > g + 6 && r > b + 6 && r > 10; };
        for (int y = 0; y < height; ++y)
        {
            // The pill's own black, from its middle left of the word
            const uint16_t fill = pixels[y * width + 8];
            for (int x = 10; x < width - 10; ++x)
            {
                auto& p = pixels[y * width + x];
                if (red(p))
                    p = fill;
            }
        }
        static const auto name = TabName();
        Letter(pixels, width, height, (out[17] & 0x20) != 0, name);
        return out;
    }

    void* Stream(const std::vector<uint8_t>& data, const char* name)
    {
        return api.stream(api.allocate(0x18), data.data(), data.size(), name);
    }

    void* __cdecl Resource(const char* name)
    {
        std::string key = name ? name : "";
        std::transform(key.begin(), key.end(), key.begin(), [](char c) { return c == '\\' ? '/' : char(std::tolower(uint8_t(c))); });
        if (key == "pictures/interface/optionsscreen/fusionfix_n.tga" || key == "pictures/interface/optionsscreen/fusionfix_s.tga")
        {
            const auto source = key.back() == 'a' && key[key.size() - 5] == 's' ? "pictures/interface/OptionsScreen/camera_s.tga"
                : "pictures/interface/OptionsScreen/camera_n.tga";
            auto stream = resourceHook.ccall<void*>(source);
            if (!stream)
                return nullptr;
            auto data = Blank(At<uint8_t*>(stream, 8), At<uint32_t>(stream, 12));
            Virtual<void(__thiscall*)(void*, int)>(stream, 0)(stream, 1);
            return Stream(data, key.c_str());
        }
        auto stream = resourceHook.ccall<void*>(name);
        if (stream && key == "scripts/interface/optionsscreen.txt")
        {
            const auto text = Script(std::string(At<char*>(stream, 8), At<uint32_t>(stream, 12)));
            Virtual<void(__thiscall*)(void*, int)>(stream, 0)(stream, 1);
            return Stream(std::vector<uint8_t>(text.begin(), text.end()), name);
        }
        return stream;
    }

    void* __fastcall Options(void* options, void*)
    {
        auto result = optionsHook.thiscall<void*>(options);
        auto& page = pages[options];
        page = Page{};
        page.options = options;
        page.tab = api.find(api.gui(), options, "fusionfix");

        // The panel: a save list of its own, its edit box hidden
        page.panel = api.saveList(api.allocate(0xAC));
        // Its own name in the Options screen, as long as the save list's ("SaveLoad", the native one is there too)
        auto name = At<char*>(page.panel, 4);
        if (name && At<char*>(page.panel, 8) - name == 8)
            std::memcpy(name, "FFPlugin", 8);
        std::memcpy(panelTable, *reinterpret_cast<uintptr_t**>(page.panel), sizeof(panelTable));
        panelTable[12] = reinterpret_cast<uintptr_t>(&Nothing);
        panelTable[33] = reinterpret_cast<uintptr_t>(&Mouse);
        panelTable[34] = reinterpret_cast<uintptr_t>(&Keys);
        *reinterpret_cast<uintptr_t**>(page.panel) = panelTable;
        api.addPanel(options, page.panel, 5);
        Show(At<void*>(page.panel, 152), false);
        Show(page.panel, false);
        // The title row in the red of the game's headings; the help, two lines of the dialog font in each of its rows
        Virtual<void(__thiscall*)(void*, const char*, uint32_t)>(LeftText(page, TitleRow), 160)(LeftText(page, TitleRow), "msg_b", Red);
        Virtual<void(__thiscall*)(void*, const char*, uint32_t)>(RightText(page, TitleRow), 160)(RightText(page, TitleRow), "msg_b", Red);
        for (int r = 0; r < Slots - HelpRow; ++r)
        {
            const auto row = Rect(LeftText(page, HelpRow + r));
            char helpName[24];
            sprintf_s(helpName, "fusionfix help%d", r);
            page.help[r] = AddText(page.panel, helpName, "mila_s", White, 8, row[0], row[1], row[2] - 6, row[3]);
        }
        for (int s = 0; s < Slots; ++s)
        {
            SetText(LeftText(page, s), " ");
            SetText(RightText(page, s), " ");
            // The value a little inside the row's frame, as the name
            const auto left = Rect(LeftText(page, s));
            if (s < HelpRow)
            {
                char name[24];
                sprintf_s(name, "fusionfix row%d", s);
                page.rowWidth[s] = left[2] - 6 - left[0];
                page.compact[s] = AddText(page.panel, name, "mila_s", s == TitleRow ? Red : White, 8,
                    left[0], left[1], left[2] - 6, left[3]);
            }
            Virtual<void(__thiscall*)(void*, int, int, int, int, int)>(RightText(page, s), 156)(RightText(page, s),
                left[0], left[1], left[2] - 6, left[3], 0);
        }
        return result;
    }

    // An Options screen going away takes its page with it
    void* __fastcall Destroy(void* options, void*, int flags)
    {
        if (const auto found = pages.find(options); found != pages.end())
        {
            if (current == &found->second)
            {
                current = &none;
                model.Close();
            }
            pages.erase(found);
        }
        return destroyHook.thiscall<void*>(options, flags);
    }

    // The Plugins tab shows the panel in place of the others
    int __fastcall Command(void* options, void*, void* widget)
    {
        const auto found = pages.find(options);
        if (found != pages.end() && widget && widget == found->second.tab)
        {
            current = &found->second;
            if (auto shown = At<void*>(options, 164); shown && shown != current->panel)
                Show(shown, false);
            Show(current->panel, true);
            At<void*>(options, 164) = current->panel;
            // The keys go to the panel, as to the save list when it shows
            api.focus(Virtual<void*(__thiscall*)(void*)>(options, 124)(options), 1, current->panel);
            Open();
            return 0;
        }
        return commandHook.thiscall<int>(options, widget);
    }
}

export namespace ParadiseMenu
{
    // Wheel notches from the window (while the page shows)
    void Wheel(int delta)
    {
        if (Active())
            wheel += delta;
    }

    void Init()
    {
        model.RememberRunningSettings(FixSettings());
        auto call = [](void* at) { return injector::GetBranchDestination(at).as_int(); };
        api.allocate = reinterpret_cast<decltype(api.allocate)>(hook::get_pattern("6A 01 FF 74 24 08 E8"));
        api.text = reinterpret_cast<decltype(api.text)>(hook::get_pattern(
            "B8 ? ? ? ? E8 ? ? ? ? 51 53 56 57 FF 75 08 8B F1 89 75 F0 E8 ? ? ? ? 33 DB"));
        api.addChild = reinterpret_cast<decltype(api.addChild)>(hook::get_pattern("55 8B EC 51 53 56 8B 75 08 85 F6"));
        api.stream = reinterpret_cast<decltype(api.stream)>(hook::get_pattern("55 8B EC 56 8B F1 C7 06 ? ? ? ? E8 ? ? ? ? FF 75 10"));
        api.saveList = reinterpret_cast<decltype(api.saveList)>(hook::get_pattern(
            "B8 ? ? ? ? E8 ? ? ? ? 83 EC 4C A1 ? ? ? ? 53 56 57 50 8B F9"));
        api.addPanel = reinterpret_cast<decltype(api.addPanel)>(hook::get_pattern("B8 ? ? ? ? E8 ? ? ? ? 83 EC 34 83 7D 08 00"));
        api.placeSelection = reinterpret_cast<decltype(api.placeSelection)>(hook::get_pattern(
            "56 8B F1 8B 86 9C 00 00 00 8B 4C 86 54 8B 01 FF 50 54"));
        api.cursor = *hook::get_pattern<float*>(
            "55 8B EC 83 EC 0C 56 8B F1 8B 06 57 FF 50 54 8B 40 24 89 45 FC 8B 06 8B CE FF 50 54 DB 45 FC D8 2D", 33);
        api.focus = reinterpret_cast<decltype(api.focus)>(hook::get_pattern("55 8B EC 8B 45 08 8B 4C 81 04 FF 75 0C 8B 01 FF 50 04"));
        auto find = hook::pattern("68 ? ? ? ? 56 8D 7E 74 E8 ? ? ? ? 8B C8 E8");
        api.gui = reinterpret_cast<decltype(api.gui)>(call(find.get_first(9)));
        api.find = reinterpret_cast<decltype(api.find)>(call(find.get_first(16)));

        resourceHook = safetyhook::create_inline(hook::get_pattern("B8 ? ? ? ? E8 ? ? ? ? 81 EC 20 01 00 00 8B 45 08"), Resource);
        optionsHook = safetyhook::create_inline(hook::get_pattern(
            "B8 ? ? ? ? E8 ? ? ? ? 83 EC 0C A1 ? ? ? ? 53 56 57 50 8B F1 50 89 75 EC"), Options);
        destroyHook = safetyhook::create_inline(hook::get_pattern(
            "55 8B EC 56 8B F1 E8 ? ? ? ? F6 45 08 01 74 ? 56 E8 ? ? ? ? 59 8B C6 5E 5D C2 04 00 53 56 8B F1 32 DB"), Destroy);
        commandHook = safetyhook::create_inline(hook::get_pattern("B8 ? ? ? ? E8 ? ? ? ? 83 EC 18 53 56 57 8B 7D 08"), Command);
        // The in-game Options mode's Esc check
        escapeHook = safetyhook::create_inline(hook::get_pattern("A0 ? ? ? ? 84 C0 74 09 8B 41 04 83 C1 04 FF 60 04 C3"), Escape);

        WFP::onGameProcessEvent() += []()
        {
            for (auto& [options, page] : pages)
            {
                // The tabs show except on the Load screen made from the same screen (its mode 2)
                const int tab = At<int>(options, 156) != LoadMode;
                if (page.tabShown != tab)
                {
                    page.tabShown = tab;
                    Show(page.tab, tab);
                }
            }
            if (!Active())
            {
                wheel = 0;
                return;
            }
            for (int n = notches.Take(wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            {
                model.Window(modelPage).Scroll(n > 0 ? -1 : 1);
                Fill();
            }
            Gamepad();
            if (RWGTAMenu::Model::Changed().exchange(false))
                Fill();
        };
    }
}
