module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <Xinput.h>
#include <atomic>
#include <string>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/PadInput.hpp"
#include "Shared/RainDroplets.hpp"

export module NativeMenu;

import ComVars;

// The Plugins page: one more entry, Plugins, in the title menu's Options list (before Credits). It opens a page of the
// Options screen's own kind: its background, its font, colours, spacing and highlight, its sounds and its input
// (keys, pad and mouse buttons as the game maps them), with the plugins, their settings and categories as one list
// that scrolls by a row. The page is a state of the Options screen the game leaves unused.
export namespace MatrixMenu
{
    std::string Language()
    {
        auto language = FixSettings().Get("MAIN.TextLanguage");
        if (language.empty() || _stricmp(language.c_str(), "auto") == 0)
        {
            switch (PRIMARYLANGID(GetUserDefaultUILanguage()))
            {
                case LANG_FRENCH: language = "fr"; break;
                case LANG_GERMAN: language = "de"; break;
                case LANG_ITALIAN: language = "it"; break;
                case LANG_SPANISH: language = "es"; break;
                default: language = "en"; break;
            }
        }
        return language;
    }

    void Wheel(int delta);
}

namespace MatrixMenu
{
    constexpr int PageState = 20;   // the Options screen's state while the page shows
    constexpr int Slots = 6;
    constexpr int PluginsRow = 3;   // Plugins sits before Credits

    // The page's layout in the game's 640x448 frame, as its Video and Audio pages
    constexpr int LabelX = 100, FirstY = 95, Step = 40, HelpBottom = 388, HelpWidth = 380, TitleY = 50;
    constexpr int Grey = 160;

    // The list widget: +4 selection, +0x84 first item, +0x88 items; an item: +4 text, +12 next, +16 selectable
    constexpr ptrdiff_t ListOffset = 0x214, FontOffset = 0x2C, StateOffset = 0x24;
    constexpr ptrdiff_t AnimsOffset = 0x1CC, LastChoiceOffset = 0xC90;
    // Raw inputs: digital and stick directions, accept
    namespace Raw
    {
        constexpr int Up = 2, Right = 3, Down = 4, Left = 5, StickUp = 16, StickRight = 17, StickDown = 18, StickLeft = 19, Accept = 8;
    }
    constexpr int MoveSound = 861, AcceptSound = 860, BackSound = 857;

    struct Item
    {
        void* style;
        const wchar_t* text;
    };

    struct Node
    {
        void* style;
        wchar_t* text;
        int id;
        Node* next;
        int selectable;
        int order;
    };

    struct Api
    {
        void* (__cdecl* input)(int, int) = nullptr;
        bool(__thiscall* held)(void*, int) = nullptr;
        bool(__thiscall* pressed)(void*, int) = nullptr;
        bool(__thiscall* mapped)(void*, int) = nullptr;
        int(__thiscall* append)(void*, Item*, int) = nullptr;
        int(__thiscall* select)(void*, int) = nullptr;
        void(__thiscall* highlight)(void*, int, int, int, int, int, int) = nullptr;
        int(__cdecl** sound)(int, int, int, int, int, int, int) = nullptr;
        int(__cdecl** background)(int, int, int, int, int, int) = nullptr;
        void(__cdecl** begin)() = nullptr;
        ptrdiff_t animIndex = 0;
        int back = 0;
    } api;

    struct State
    {
        size_t page = RWGTAMenu::Model::RootPage;
        std::atomic<bool> open{ false };
        bool fromPage = false;
        std::wstring plugins;
        std::atomic<int> wheel{ 0 };
        MenuList::WheelNotches notches;
        MenuList::Repeat up, down, left, right, pageUp, pageDown;
        bool held[2]{};
        bool armed = false;
        int32_t highlight[48]{};    // the list fields the game's highlight reads: none set but the pulse
    } state;

    RWGTAMenu::Model model;
    SafetyHookInline optionsHook;
    std::atomic<uint64_t> optionsTick{ 0 };    // the Options screens show while it is recent

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    template <typename T>
    T& At(uint8_t* base, ptrdiff_t offset) { return *reinterpret_cast<T*>(base + offset); }

    uint8_t* font = nullptr;    // the frontend's font: +0x40 glyphs, +0x44 their table (12 bytes each, by character)

    bool HasGlyph(wchar_t c)
    {
        if (c < 0x80 || !font)
            return true;
        const int count = At<int>(font, 0x40);
        const auto* table = At<uint8_t*>(font, 0x44);
        int low = 0, high = count - 1;
        while (low <= high)
        {
            const int middle = (low + high) / 2;
            const auto glyph = *reinterpret_cast<const uint16_t*>(table + 12 * middle);
            if (glyph == c)
                return true;
            if (glyph < c)
                low = middle + 1;
            else
                high = middle - 1;
        }
        return false;
    }

    // Letters the font lacks lose their accents
    std::wstring Game(const std::string& utf8)
    {
        std::wstring result;
        for (const wchar_t c : asi_settings::text::Widen(utf8))
        {
            if (HasGlyph(c))
            {
                result += c;
                continue;
            }
            if (c == L'ß')
            {
                result += L"ss";
                continue;
            }
            wchar_t parts[8]{};
            const int length = FoldStringW(MAP_COMPOSITE, &c, 1, parts, 8);
            result += length > 0 && parts[0] < 0x80 ? parts[0] : L'?';
        }
        return result;
    }

    void Play(int sound)
    {
        (*api.sound)(1, sound, 0, 0, 0, 0, 0);
    }

    // A text style of the Options pages: font, position, glyph size, spacing, colour, wrap width
    struct Style
    {
        int32_t v[30]{};

        Style(uint8_t* frontend, int x, int y, bool compact, int grey, int alpha = 255, int wrap = 0)
        {
            v[0] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(frontend + FontOffset));
            v[12] = x;
            v[13] = y;
            v[15] = compact ? 17 : 22;
            v[16] = compact ? 15 : 20;
            v[17] = 2;
            v[18] = compact ? 1 : 4;
            v[19] = v[20] = v[21] = grey;
            v[22] = alpha;
            v[23] = wrap;
        }
    };

    void Text(Style& style, const std::wstring& text)
    {
        int32_t* parts[2]{ style.v, reinterpret_cast<int32_t*>(const_cast<wchar_t*>(text.c_str())) };
        (*pfnDrawText)(reinterpret_cast<int**>(parts), nullptr, 0, nullptr, nullptr);
    }

    std::pair<int, int> Measure(Style& style, const std::wstring& text)
    {
        int width = 0, height = 0;
        int32_t* parts[2]{ style.v, reinterpret_cast<int32_t*>(const_cast<wchar_t*>(text.c_str())) };
        (*pfnDrawText)(reinterpret_cast<int**>(parts), nullptr, 1, &width, reinterpret_cast<void*>(&height));
        return { width, height };
    }

    std::vector<const RWGTAMenu::Row*> Shown()
    {
        model.Window(state.page).SetSlots(Slots);
        return model.Shown(state.page, false);
    }

    std::wstring PageTitle()
    {
        if (state.page == RWGTAMenu::Model::RootPage || state.page >= model.Pages().size())
            return Game(model.Text("menu.plugins"));
        return Game(model.Pages()[state.page].title);
    }

    void Open(uint8_t* frontend)
    {
        model.OpenMenu(ThisModule(), Language(), Slots);
        state.page = RWGTAMenu::Model::RootPage;
        state.armed = false;
        state.notches.Clear();
        state.wheel = 0;
        state.open = true;
        At<int>(frontend, StateOffset) = PageState;
    }

    void Leave(uint8_t* frontend)
    {
        model.Close();
        state.open = false;
        state.fromPage = true;
        At<int>(frontend, StateOffset) = 0;
    }

    void Change(const RWGTAMenu::Row* row, int direction)
    {
        if (!row || RWGTAMenu::Model::Opens(*row) || !model.Enabled(*row, false))
            return;
        if (model.Change(*row, direction, false))
            Play(MoveSound);
    }

    void Accept(const RWGTAMenu::Row* row)
    {
        if (!row)
            return;
        if (RWGTAMenu::Model::Opens(*row))
        {
            if (auto target = model.Enter(*row); target != SIZE_MAX)
            {
                state.page = target;
                Play(AcceptSound);
                Play(MoveSound);
            }
        }
        else if (model.Enabled(*row, false))
        {
            model.Change(*row, 0, false);
            Play(MoveSound);
        }
    }

    bool Foreground()
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }

    void Update(uint8_t* frontend)
    {
        auto* input = api.input(0, 0);
        auto& list = model.Window(state.page);
        Shown();
        const size_t before = list.Selected(), firstBefore = list.First(), pageBefore = state.page;
        const auto now = GetTickCount64();

        const bool focused = Foreground();
        auto key = [&](int vk) { return focused && (GetAsyncKeyState(vk) & 0x8000) != 0; };
        XINPUT_STATE pad{};
        DWORD padSlot = 0;
        const WORD buttons = focused && PadInput::Read(pad, padSlot) ? pad.Gamepad.wButtons : 0;

        const bool up = api.held(input, Raw::Up) || api.held(input, Raw::StickUp);
        const bool down = api.held(input, Raw::Down) || api.held(input, Raw::StickDown);
        const bool left = api.held(input, Raw::Left) || api.held(input, Raw::StickLeft);
        const bool right = api.held(input, Raw::Right) || api.held(input, Raw::StickRight);
        const bool pageUp = key(VK_PRIOR) || (buttons & XINPUT_GAMEPAD_LEFT_SHOULDER);
        const bool pageDown = key(VK_NEXT) || (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER);
        const bool home = key(VK_HOME), end = key(VK_END);
        const bool accept = api.pressed(input, Raw::Accept);
        const bool back = api.mapped(input, api.back);

        // Input held when the page opened acts only after it is let go
        if (!state.armed)
        {
            state.armed = !up && !down && !left && !right && !pageUp && !pageDown && !home && !end;
            return;
        }

        auto selectedRow = [&]() -> const RWGTAMenu::Row*
        {
            const auto shown = Shown();
            const size_t slot = model.Window(state.page).Slot();
            return slot < shown.size() ? shown[slot] : nullptr;
        };

        if (state.up.Step(up, now)) list.Move(-1);
        if (state.down.Step(down, now)) list.Move(1);
        if (state.pageUp.Step(pageUp, now)) list.Page(-1);
        if (state.pageDown.Step(pageDown, now)) list.Page(1);
        auto edge = [&](int i, bool pressed) { const bool result = pressed && !state.held[i]; state.held[i] = pressed; return result; };
        if (edge(0, home)) list.Edge(-1);
        if (edge(1, end)) list.Edge(1);
        for (int n = state.notches.Take(state.wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            list.Scroll(n > 0 ? -1 : 1);
        if (state.left.Step(left, now)) Change(selectedRow(), -1);
        if (state.right.Step(right, now)) Change(selectedRow(), 1);

        if (back)
        {
            const auto parent = model.Back(state.page);
            Play(BackSound);
            if (parent == SIZE_MAX)
            {
                Leave(frontend);
                return;
            }
            state.page = parent;
        }
        else if (accept)
            Accept(selectedRow());

        Shown();
        const auto& after = model.Window(state.page);
        if (state.page == pageBefore && (after.Selected() != before || after.First() != firstBefore))
            Play(MoveSound);
    }

    void Draw(uint8_t* frontend)
    {
        (*api.background)(At<int>(frontend, AnimsOffset + At<int>(frontend, api.animIndex) * 4), 1, 0, 0, 0, 0);
        (*api.begin)();

        auto shown = Shown();
        auto& window = model.Window(state.page);
        const size_t selected = window.Slot();

        Style title(frontend, 0, TitleY, true, 220);
        const auto heading = PageTitle();
        title.v[12] = 320 - Measure(title, heading).first / 2;
        Text(title, heading);

        // The values line up right of the page's widest label
        std::vector<std::wstring> labels(shown.size()), values(shown.size());
        for (size_t s = 0; s < shown.size(); ++s)
        {
            if (!shown[s])
                continue;
            labels[s] = Game(model.Label(*shown[s]));
            if (!RWGTAMenu::Model::Opens(*shown[s]))
                values[s] = Game(model.Value(*shown[s]));
        }
        int widest = 0;
        for (const auto* row : model.ListRows(state.page, false))
        {
            Style measure(frontend, LabelX, 0, false, Grey);
            if (row && !RWGTAMenu::Model::Opens(*row))
                widest = std::max(widest, Measure(measure, Game(model.Label(*row))).first);
        }
        const int valueX = std::max(300, LabelX + widest + 40);

        for (size_t s = 0; s < shown.size(); ++s)
        {
            if (!shown[s])
                continue;
            const bool enabled = RWGTAMenu::Model::Opens(*shown[s]) || model.Enabled(*shown[s], false);
            const int y = FirstY + int(s) * Step;
            Style label(frontend, LabelX, y, false, enabled ? Grey : Grey / 2, enabled ? 255 : 127);
            if (shown[s]->setting && shown[s]->setting->id == "MAIN.HudAspectRatioConstraint")
            {
                auto full = Game(OtherPlugins::Text(*shown[s]->plugin, shown[s]->setting->label));
                if (LabelX + Measure(label, full).first + 40 <= valueX)
                    labels[s] = std::move(full);
            }
            if (s == selected)
            {
                auto [w, h] = Measure(label, labels[s]);
                api.highlight(state.highlight, LabelX, y, 0, w, h - label.v[18], 0);
            }
            Text(label, labels[s]);
            if (!values[s].empty())
            {
                Style value(frontend, valueX, y, false, enabled ? Grey : Grey / 2, enabled ? 255 : 127);
                Text(value, values[s]);
            }
        }

        // Rows above and below the window
        if (window.Above())
        {
            Style arrow(frontend, LabelX - 30, FirstY, false, Grey);
            Text(arrow, L"^");
        }
        if (window.Below())
        {
            Style arrow(frontend, LabelX - 30, FirstY + (Slots - 1) * Step, false, Grey);
            Text(arrow, L"v");
        }

        std::wstring help;
        if (selected < shown.size() && shown[selected])
            help = Game(model.Help(*shown[selected]));
        if (model.RestartRequired())
            help += (help.empty() ? L"" : L"\n") + Game(model.Text("menu.restartwarning"));
        if (!help.empty())
        {
            Style line(frontend, LabelX, HelpBottom, true, Grey, 255, HelpWidth);
            // Its last line ends at the bottom of the frame; a help too long for the room under the rows ends at an
            // earlier sentence
            const int top = FirstY + int(shown.size()) * Step - 15;
            for (size_t end = help.size(); Measure(line, help).second > HelpBottom - top; )
            {
                end = help.find_last_of(L".!?", end >= 2 ? end - 2 : 0);
                if (end == std::wstring::npos || end == 0)
                    break;
                help.resize(end + 1);
            }
            line.v[13] -= Measure(line, help).second;
            Text(line, help);
        }
    }

    Node* NodeAt(uint8_t* list, int index)
    {
        auto* node = At<Node*>(list, 0x84);
        for (int i = 0; node && i < index; ++i)
            node = node->next;
        return node;
    }

    // Plugins before Credits, then the row the list was left from
    void AddRow(uint8_t* frontend)
    {
        auto* list = frontend + ListOffset;
        if (At<int>(list, 0x88) != 5)
            return;
        state.plugins = Game(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins"));
        Item item{ nullptr, state.plugins.c_str() };
        api.append(list, &item, -1);
        auto* added = NodeAt(list, 5);
        NodeAt(list, 4)->next = nullptr;
        auto* before = NodeAt(list, PluginsRow - 1);
        added->next = before->next;
        before->next = added;
        const int choice = At<int>(frontend, LastChoiceOffset);
        api.select(list, std::exchange(state.fromPage, false) ? PluginsRow : choice >= PluginsRow ? choice + 1 : choice);
    }

    int __fastcall Options(uint8_t* frontend)
    {
        auto& screen = At<int>(frontend, StateOffset);
        font = frontend + FontOffset;
        optionsTick = GetTickCount64();
        if (screen == PageState)
        {
            Update(frontend);
            if (screen == PageState)
                Draw(frontend);
            return 1;
        }
        if (screen == 0)
        {
            const int result = optionsHook.thiscall<int>(frontend);
            AddRow(frontend);
            return result;
        }
        auto* list = frontend + ListOffset;
        if (screen == 1 && At<int>(list, 0x88) == 6 && At<int>(frontend, api.animIndex) == 10 && api.pressed(api.input(0, 0), Raw::Accept))
        {
            // The game's choices keep their numbers: rows after Plugins count one less
            auto& selection = At<int>(list, 4);
            if (selection == PluginsRow)
            {
                Play(AcceptSound);
                Play(MoveSound);
                Open(frontend);
                Draw(frontend);
                return 1;
            }
            if (selection > PluginsRow)
            {
                --selection;
                const int result = optionsHook.thiscall<int>(frontend);
                if (screen == 1)
                    ++selection;
                return result;
            }
        }
        return optionsHook.thiscall<int>(frontend);
    }

    void Wheel(int delta)
    {
        if (delta && state.open)
            state.wheel += delta;
    }

    void Install()
    {
        model.RememberRunningSettings(FixSettings());
        // The game's lists repeat a held direction after 10 frames, then every 6
        for (auto* repeat : { &state.up, &state.down, &state.left, &state.right, &state.pageUp, &state.pageDown })
        {
            repeat->delay = 167;
            repeat->interval = 100;
        }
        state.highlight[14] = 1;    // the pulsing highlight of the Options list

        auto call = [](void* at) { return injector::GetBranchDestination(at).as_int(); };
        // Calls land on jump thunks
        auto body = [](uintptr_t at)
        {
            while (*reinterpret_cast<uint8_t*>(at) == 0xE9)
                at = injector::GetBranchDestination(at).as_int();
            return at;
        };

        auto options = hook::pattern("55 8B EC 81 EC BC 00 00 00 89 8D ? ? ? ? 6A 78 6A 00 8D 45 ? 50 E8 ? ? ? ? 83 C4 0C 8D 8D ? ? ? ? E8 ? ? ? ? 6A 00 6A 00 E8 ? ? ? ? 83 C4 08 89 85 ? ? ? ? 8B 8D ? ? ? ? 8B 51 24 89 95 ? ? ? ? 83 BD ? ? ? ? 13");
        const auto start = reinterpret_cast<uintptr_t>(options.get_first());
        auto inside = [&](std::string_view pattern) { return hook::range_pattern(start, start + 0x600, pattern); };
        api.input = reinterpret_cast<decltype(api.input)>(call(options.get_first(46)));
        api.background = *inside("51 FF 15 ? ? ? ? 83 C4 18 6A 78").get_first<decltype(api.background)>(3);
        api.animIndex = *inside("8B 91 ? ? 00 00 8B 85 ? ? ? ? 8B 8C 90 CC 01 00 00").get_first<int32_t>(2);
        api.append = reinterpret_cast<decltype(api.append)>(call(inside("6A FF 8D 85 ? ? ? ? 50 8B 8D ? ? ? ? E8").get_first(15)));
        api.select = reinterpret_cast<decltype(api.select)>(call(inside("8B 91 90 0C 00 00 52 8B 8D ? ? ? ? E8").get_first(13)));
        api.sound = *inside("68 5D 03 00 00 6A 01 FF 15").get_first<decltype(api.sound)>(9);
        auto back = inside("6A ? 8B 8D ? ? ? ? E8 ? ? ? ? 25 FF 00 00 00 85 C0 0F 84 ? ? ? ? 6A 00 6A 00 6A 00 6A 00 6A 00 68 59 03 00 00");
        api.back = *back.get_first<uint8_t>(1);
        api.mapped = reinterpret_cast<decltype(api.mapped)>(call(back.get_first(8)));
        auto draw = inside("FF 15 ? ? ? ? 6A FF 8B 8D ? ? ? ? 81 C1 14 02 00 00 E8");
        api.begin = *draw.get_first<decltype(api.begin)>(2);
        const auto poll = body(call(inside("81 C1 14 02 00 00 E8 ? ? ? ? 89 45 FC 83 7D FC 02").get_first(6)));
        api.held = reinterpret_cast<decltype(api.held)>(call(hook::range_pattern(poll, poll + 0x400, "C6 85 ? ? ? ? 00 6A 05 8B 8D ? ? ? ? E8").get_first(15)));
        api.pressed = reinterpret_cast<decltype(api.pressed)>(call(hook::range_pattern(poll, poll + 0x600, "0F 84 ? ? ? ? 6A 05 8B 8D ? ? ? ? E8").get_first(14)));
        const auto listDraw = body(call(draw.get_first(20)));
        api.highlight = reinterpret_cast<decltype(api.highlight)>(call(hook::range_pattern(listDraw, listDraw + 0x1000,
            "8B 91 8C 00 00 00 52 8B 85 ? ? ? ? 50 8B 8D ? ? ? ? 51 6A 00 8B 95 ? ? ? ? 52 8B 85 ? ? ? ? 50 8B 8D ? ? ? ? E8").get_first(43)));

        optionsHook = safetyhook::create_inline(options.get_first(), Options);
        // Rain Droplets keeps its drops off the Options screens
        WFP::onGameProcessEvent() += []()
        {
            RainDroplets::MenuOpen(GetTickCount64() - optionsTick < 250);
        };
    }
}

class NativeMenu
{
public:
    NativeMenu()
    {
        WFP::onInitEvent() += []()
        {
            MatrixMenu::Install();
        };
    }
} NativeMenu;
