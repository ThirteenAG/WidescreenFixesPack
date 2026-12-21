module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <Xinput.h>
#include <array>
#include <atomic>
#include <string>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/PadInput.hpp"

export module NativeMenu;

import ComVars;
import Window;
import Frontend;
import Updates;

// The Plugins page. The front end's screens are made from setups: a list of entries (text, callback, code) that a
// screen's list turns into its rows. The Options screen (main menu and pause menu) gets one more entry, PLUGINS,
// before EXTRAS; while it is the current row, the screen's big caption on the right reads "plugins" as the other
// rows show theirs. PLUGINS opens a screen of the game's own kind, made like the game's simple screens from a setup:
// its rows are a window over the plugins list, a plugin's page or a category, the current row's value shows on the
// right in the caption's font as the Display screen shows its values, and its help in the small font under it.
namespace TrueCrimeMenu
{
    constexpr size_t MaxSlots = 8;      // the rows end above the help under the caption
    constexpr size_t PageRows = 6;
    constexpr int MoveSound = 108, ChangeSound = 109, DeniedSound = 107, OpenSound = 6;
    constexpr uint32_t Unavailable = 0x100;
    constexpr size_t TextSize = 140;
    constexpr ptrdiff_t HeaderOffset = 728;     // the Options screen's heading
    constexpr int HelpGap = 26;
    constexpr const char* Marker = "...";
    // The help: the characters of a line, the lines above the banner, the smallest size; a title's characters
    constexpr float HelpColumns = 46.0f, HelpLines = 4.0f, HelpSmallest = 0.5f;
    constexpr size_t TitleColumns = 15;

    // Input flags of a list: Up, Down, Left, Right, Accept, Back
    namespace Input
    {
        constexpr int16_t Up = 0x1, Down = 0x2, Left = 0x4, Right = 0x8, Accept = 0x110, Back = 0x220;
    }

    template <typename T = uintptr_t>
    T& At(uintptr_t base, ptrdiff_t offset = 0) { return *reinterpret_cast<T*>(base + offset); }

    // Setups: a header, then the entries; an entry: kind (1 a text row), text id, callback, code, value
    struct Entry
    {
        uint32_t kind, text;
        uintptr_t callback;
        uint32_t code, value;
    };

    struct Setup
    {
        uint32_t title, font, x, y, depth;     // depth: the low half, then the list's flags
        Entry* entries;
        uint32_t count, arrange, prompt;       // arrange: 1 rows wrap, 2 rows one under another
    };

    // Screens: +132 widgets, +136 list, +140 the screen it returns to, +144 and +284 the title (two, for its fade),
    // +436 and +576 two more texts (the button prompts, which the PC version leaves hidden)
    // Lists: +116 rows (a chain of nodes: next, previous, row), +132 current row
    // Rows: +8 flags, +120 callback, +124 code, +128 value, +152 their text
    // Texts: +8 flags, +124 text id, +128 own text
    struct Api
    {
        uintptr_t* manager = nullptr;
        char(__thiscall* show)(uintptr_t, uintptr_t, int) = nullptr;
        void(__thiscall* setText)(uintptr_t, const char*) = nullptr;
        void(__thiscall* setId)(uintptr_t, int) = nullptr;
        void(__thiscall* focus)(uintptr_t, uintptr_t) = nullptr;
        void(__cdecl* sound)(int, float, float) = nullptr;
        void(__thiscall* construct)(uintptr_t) = nullptr;
        uintptr_t forward = 0;
        uintptr_t* freeLast = nullptr;
        int32_t* freeCount = nullptr;
        Setup* options = nullptr;
    } api;

    std::string Language()
    {
        auto language = FixSettings().Get("MAIN.TextLanguage");
        if (language.empty() || _stricmp(language.c_str(), "auto") == 0)
        {
            static constexpr const char* languages[] = { "en", "en", "fr", "de", "it", "es", "en" };
            const int index = *TrueCrimeUpdates::NativeLanguage;
            language = index >= 0 && index < int(std::size(languages)) ? languages[index] : "en";
        }
        return language;
    }

    // The front end's fonts hold Windows-1252, the Russian edition's Windows-1251
    std::string Game(const std::string& utf8, bool capitals)
    {
        auto wide = asi_settings::text::Widen(utf8);
        if (capitals)
            CharUpperBuffW(wide.data(), static_cast<DWORD>(wide.size()));
        std::string result(wide.size() * 2 + 1, '\0');
        const UINT codepage = *TrueCrimeUpdates::NativeLanguage == 6 ? 1251 : 1252;
        const int length = WideCharToMultiByte(codepage, 0, wide.c_str(), static_cast<int>(wide.size()), result.data(),
            static_cast<int>(result.size()), "?", nullptr);
        result.resize(std::max(0, length));
        return result;
    }

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    [[noreturn]] void Missing(const char* what)
    {
        MessageBoxA(nullptr, what, "True Crime: Streets of LA Fusion Fix", MB_ICONERROR);
        std::abort();
    }

    void Play(int sound)
    {
        api.sound(sound, 1.0f, 1.0f);
    }

    std::vector<uintptr_t> Rows(uintptr_t list)
    {
        std::vector<uintptr_t> rows;
        for (auto node = At(At(list, 116)); node; node = At(node))
        {
            if (const auto row = At(node, 8))
                rows.push_back(row);
        }
        // Rows are put at the front of the chain
        std::reverse(rows.begin(), rows.end());
        return rows;
    }

    // The Options screen's entry
    struct Options
    {
        std::vector<Entry> entries;
        Setup setup{};
        uintptr_t screen = 0, row = 0;
        uintptr_t caption = 0;      // the caption its row shares with the next entry
        uint32_t captionText = 0;
        bool captioned = false;
        int language = -1;
        std::string text;
    } options;

    // The page: a screen made from a setup of text rows
    struct Page
    {
        alignas(16) uint8_t memory[0x2D4]{};
        uintptr_t screen = 0, list = 0;
        std::array<uintptr_t, 64> vtable{};
        std::vector<Entry> entries;
        Setup setup{};
        std::vector<uintptr_t> rows;
        size_t page = RWGTAMenu::Model::RootPage;
        bool open = false;
        size_t shownOffset = 0, shownCount = 0;
        std::string title, value, helpText;
        alignas(16) uint8_t widgets[3][TextSize]{};
        uintptr_t header = 0, caption = 0, help = 0;
        size_t focusedPage = SIZE_MAX;
        float helpScale = 1.0f, titleScale = 1.0f;
        MenuList::Repeat pageUp, pageDown;
        MenuList::WheelNotches notches;
        std::atomic<int> wheel{ 0 };
        bool held[2]{};
    } page;

    RWGTAMenu::Model model;
    SafetyHookInline inputHook;

    struct View
    {
        std::vector<const RWGTAMenu::Row*> rows;
        size_t first = 0, slot = 0, offset = 0;
        bool marks = false, above = false, below = false;
    };

    // The list shows up to its slots; the window keeps the current row inside
    // A list longer than the slots keeps the first and last slot for marks that it goes on above or below
    View Visible()
    {
        auto& window = model.Window(page.page);
        const auto rows = model.ListRows(page.page, false);
        View view;
        view.marks = rows.size() > MaxSlots;
        view.offset = view.marks ? 1 : 0;
        window.SetSlots(view.marks ? MaxSlots - 2 : MaxSlots);
        model.ListRows(page.page, false);
        view.first = window.First();
        view.rows.assign(rows.begin() + std::min(view.first, rows.size()), rows.begin() + std::min(rows.size(), view.first + window.Slots()));
        view.slot = window.Slot();
        view.above = view.marks && window.Above();
        view.below = view.marks && window.Below();
        return view;
    }

    std::vector<std::string> Wrap(const std::string& text, size_t columns)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t at = 0;
        while (at < text.size())
        {
            const auto end = text.find(' ', at);
            const auto word = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (!line.empty() && line.size() + 1 + word.size() > columns)
            {
                lines.push_back(line);
                line = word;
            }
            else
            {
                line += (line.empty() ? "" : " ") + word;
            }
            at = end == std::string::npos ? text.size() : end + 1;
        }
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }

    std::string Join(const std::vector<std::string>& lines)
    {
        std::string result;
        for (const auto& line : lines)
            result += (result.empty() ? "" : "\n") + line;
        return result;
    }

    // The help under the caption, below the rows: its words wrap at the room between the rows' left edge and the
    // caption's right edge; a help with more lines than the room above the banner holds is drawn smaller until all
    // of it fits
    std::string HelpText(const std::string& text)
    {
        float scale = 1.0f;
        std::vector<std::string> lines;
        for (; ; scale -= 0.05f)
        {
            lines = Wrap(text, static_cast<size_t>(HelpColumns / scale));
            if (lines.size() * scale <= HelpLines || scale <= HelpSmallest)
                break;
        }
        page.helpScale = scale;
        return Join(lines);
    }

    // A page title longer than the game's titles takes a second line, as the game's long names do
    std::string TitleText(const std::string& text)
    {
        // Up to two lines left of the picture, drawn smaller when it needs more
        float scale = 1.0f;
        auto lines = Wrap(text, TitleColumns);
        while (lines.size() > 2 && scale > 0.5f)
        {
            scale -= 0.05f;
            lines = Wrap(text, static_cast<size_t>(TitleColumns / scale));
        }
        page.titleScale = scale;
        return Join(lines);
    }

    std::string PageTitle()
    {
        if (page.page == RWGTAMenu::Model::RootPage || page.page >= model.Pages().size())
            return Game(model.Text("menu.plugins"), false);
        return Game(model.Pages()[page.page].title, false);
    }

    // The rows, the caption with the current row's value and the help under it
    void Fill()
    {
        const auto view = Visible();
        page.shownOffset = view.offset;
        const size_t focus = view.slot + view.offset;
        page.shownCount = view.rows.size();
        for (size_t s = 0; s < page.rows.size(); ++s)
        {
            // Rows past the list's end are empty; rows that can't change now show unavailable, as the game's do
            const auto row = page.rows[s];
            auto& flags = At<uint32_t>(row, 8);
            const auto* entry = s >= view.offset && s - view.offset < view.rows.size() ? view.rows[s - view.offset] : nullptr;
            const bool enabled = entry && (RWGTAMenu::Model::Opens(*entry) || model.Enabled(*entry, false));
            const char* mark = (s == 0 && view.above) || (s + 1 == page.rows.size() && view.below) ? Marker : "";
            api.setText(row + 152, entry ? Game(model.Label(*entry), true).c_str() : mark);
            // The game moves its focus off an unavailable row, so the current row stays available
            flags = enabled || s == focus ? flags & ~Unavailable : flags | Unavailable;
        }
        // A page shown anew lights its current row again
        if (page.page != page.focusedPage && focus < page.rows.size())
        {
            api.focus(page.list, page.rows[focus == 1 ? 2 : 1]);
            page.focusedPage = page.page;
        }
        if (focus < page.rows.size() && At(page.list, 132) != page.rows[focus])
            api.focus(page.list, page.rows[focus]);

        page.title = TitleText(PageTitle());
        At<float>(page.screen + 144, 136) = page.titleScale;
        At<float>(page.screen + 284, 136) = page.titleScale;
        api.setText(page.screen + 144, page.title.c_str());
        api.setText(page.screen + 284, page.title.c_str());

        const auto* current = view.slot < view.rows.size() ? view.rows[view.slot] : nullptr;
        page.value = current && !RWGTAMenu::Model::Opens(*current) ? Game(model.Value(*current), false) : std::string();
        auto help = current ? model.Help(*current) : std::string();
        if (model.RestartRequired())
            help += (help.empty() ? "" : " ") + model.Text("menu.restartwarning");
        page.helpText = HelpText(Game(help, false));
        At<float>(page.help, 136) = page.helpScale;
        api.setText(page.caption, page.value.empty() ? " " : page.value.c_str());
        api.setText(page.help, page.helpText.empty() ? " " : page.helpText.c_str());

    }

    void Open()
    {
        model.OpenMenu(ThisModule(), Language(), MaxSlots);
        page.page = RWGTAMenu::Model::RootPage;
        page.open = true;
        page.focusedPage = SIZE_MAX;
        page.notches.Clear();
        page.wheel = 0;
        page.held[0] = page.held[1] = true;
        Fill();
        api.show(*api.manager, page.screen, 0);
    }

    void Leave()
    {
        page.open = false;
        model.Close();
        api.show(*api.manager, At(page.screen, 140), 0);
    }

    void Change(const RWGTAMenu::Row* row, int direction)
    {
        if (!row || RWGTAMenu::Model::Opens(*row) || !model.Enabled(*row, false))
            return;
        if (model.Change(*row, direction, false))
            Play(ChangeSound);
    }

    void Accept(const RWGTAMenu::Row* row)
    {
        if (!row)
            return;
        if (RWGTAMenu::Model::Opens(*row))
        {
            if (const auto target = model.Enter(*row); target != SIZE_MAX)
            {
                page.page = target;
                Play(OpenSound);
            }
        }
        else if (model.Enabled(*row, false))
        {
            if (model.Change(*row, 0, false))
                Play(ChangeSound);
        }
        else
        {
            Play(DeniedSound);
        }
    }

    bool Foreground()
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }

    const RWGTAMenu::Row* Current()
    {
        const auto view = Visible();
        return view.slot < view.rows.size() ? view.rows[view.slot] : nullptr;
    }

    // The page's list reads its input here; the mouse still points at rows the game's way
    char __fastcall ListInput(uintptr_t list, void*, int16_t flags)
    {
        if (list != page.list || !page.open)
            return inputHook.thiscall<char>(list, flags);

        auto& window = model.Window(page.page);
        Visible();
        const size_t before = window.Selected(), pageBefore = page.page;
        if (flags & Input::Back)
        {
            const auto parent = model.Back(page.page);
            if (parent == SIZE_MAX)
            {
                Leave();
                return 1;
            }
            page.page = parent;
            Play(OpenSound);
        }
        else if (flags & Input::Accept)
        {
            Accept(Current());
        }
        else if (flags & Input::Up)
        {
            window.Move(-1);
        }
        else if (flags & Input::Down)
        {
            window.Move(1);
        }
        else if (flags & (Input::Left | Input::Right))
        {
            Change(Current(), (flags & Input::Left) ? -1 : 1);
        }
        else
        {
            // The pointer: the game moves the current row to the row under it
            const auto focused = At(list, 132);
            const char result = inputHook.thiscall<char>(list, flags);
            const auto pointed = At(list, 132);
            if (pointed != focused)
            {
                for (size_t s = 0; s < page.shownCount && s + page.shownOffset < page.rows.size(); ++s)
                {
                    if (page.rows[s + page.shownOffset] == pointed)
                        window.Point(s);
                }
            }
            Fill();
            return result;
        }
        Visible();
        if (page.page == pageBefore && window.Selected() != before)
            Play(MoveSound);
        if (page.open)
            Fill();
        return 1;
    }

    // Row callbacks of the page: a click on a row
    char __fastcall PageEvent(uintptr_t screen, void*, int code, int)
    {
        if (screen != page.screen || !page.open)
            return 0;
        auto& window = model.Window(page.page);
        Visible();
        const size_t slot = static_cast<size_t>(code) - page.shownOffset;
        if (code >= static_cast<int>(page.shownOffset) && slot < page.shownCount)
        {
            if (slot != window.Slot())
                window.Point(slot);
            Accept(Current());
            if (page.open)
                Fill();
        }
        return 1;
    }

    // PLUGINS
    char __fastcall OpenPlugins(uintptr_t, void*, int, int)
    {
        Open();
        return 1;
    }

    void Wheel(int delta)
    {
        if (delta && page.open)
            page.wheel += delta;
    }

    // The page's screen, made once the front end is: a screen of text rows like the game's simple screens
    // A text like another, in the screen's texts
    uintptr_t Copy(uintptr_t source, uint8_t* memory)
    {
        std::memcpy(memory, reinterpret_cast<void*>(source), TextSize);
        const auto widget = reinterpret_cast<uintptr_t>(memory);
        At(widget, 128) = 0;
        At(widget, 132) = 0;
        At<uint8_t>(widget, 4) = 0;
        return widget;
    }

    // Puts a text in a screen's chain of texts, as the screens' builders do: a node from the game's free nodes (the
    // last before their anchor) at the front of the screen's chain
    void Insert(uintptr_t screen, uintptr_t widget)
    {
        --*api.freeCount;
        const auto node = *api.freeLast;
        const auto next = At(node), previous = At(node, 4);
        At(next, 4) = previous;
        At(previous) = next;
        At(node, 8) = widget;
        const auto chain = At(screen, 132);
        const auto first = At(chain);
        At(first, 4) = node;
        At(chain) = node;
        At(node, 4) = chain;
        At(node) = first;
        At<uint8_t>(widget, 4) = 1;
    }

    void MakePage()
    {
        page.screen = reinterpret_cast<uintptr_t>(page.memory);
        api.construct(page.screen);
        std::memcpy(page.vtable.data(), At<uintptr_t*>(page.screen), 20 * sizeof(uintptr_t));
        page.vtable[12] = reinterpret_cast<uintptr_t>(&PageEvent);
        At(page.screen) = reinterpret_cast<uintptr_t>(page.vtable.data());
        page.entries.resize(MaxSlots);
        for (size_t i = 0; i < MaxSlots; ++i)
            page.entries[i] = { 1, options.entries[0].text, api.forward, static_cast<uint32_t>(i), 0 };
        page.setup = *api.options;
        page.setup.entries = page.entries.data();
        page.setup.count = static_cast<uint32_t>(MaxSlots);
        reinterpret_cast<void(__thiscall*)(uintptr_t, Setup*)>(page.vtable[14])(page.screen, &page.setup);
        page.list = At(page.screen, 136);
        page.rows = Rows(page.list);
        // Top to bottom, as the list placed them
        std::sort(page.rows.begin(), page.rows.end(), [](uintptr_t a, uintptr_t b) { return At<int32_t>(a, 40) < At<int32_t>(b, 40); });
        if (page.rows.size() != MaxSlots)
            Missing("Plugins rows not made");

        // The Options screen's look: its banners' place, its heading, its caption; the help in the prompts' font
        At<int32_t>(page.screen, 428) = At<int32_t>(options.screen, 428);
        page.header = Copy(options.screen + HeaderOffset, page.widgets[0]);
        page.caption = Copy(options.caption, page.widgets[1]);
        page.help = Copy(options.caption, page.widgets[2]);
        At(page.help, 120) = At(options.screen + 436, 120);
        int place[3]{ At<int32_t>(options.caption, 36), At<int32_t>(options.caption, 40) + HelpGap, At<int32_t>(options.caption, 44) };
        reinterpret_cast<void(__thiscall*)(uintptr_t, int*)>(At(At(page.help), 4))(page.help, place);
        for (auto widget : { page.header, page.caption, page.help })
            Insert(page.screen, widget);
    }

    // Each front end update: PLUGINS in the game's language, the caption of the row, keys the lists don't read
    void Tick()
    {
        if (!*api.manager)
            return;
        if (!options.row)
        {
            for (int offset = 16; offset < 232 && !options.row; offset += 4)
            {
                const auto screen = At(*api.manager, offset);
                if (!screen || !At(screen, 136))
                    continue;
                for (auto row : Rows(At(screen, 136)))
                {
                    if (At(row, 120) == reinterpret_cast<uintptr_t>(&OpenPlugins))
                    {
                        options.screen = screen;
                        options.row = row;
                    }
                }
            }
            if (!options.row)
                return;
            // The caption the row shares: the text of the other entry with that caption
            for (size_t i = 0; i < options.entries.size(); ++i)
            {
                if (options.entries[i].callback != reinterpret_cast<uintptr_t>(&OpenPlugins) && options.entries[i].value == At<uint32_t>(options.row, 128))
                    options.captionText = options.entries[i].text;
            }
            for (ptrdiff_t at = 0x2D4; at + 140 <= 0xC20; at += 4)
            {
                if (At(options.screen, at) == At(options.screen, 144) && At<uint32_t>(options.screen, at + 124) == options.captionText &&
                    At<int32_t>(options.screen, at + 36) < 0)
                {
                    options.caption = options.screen + at;
                    break;
                }
            }
            if (!options.caption)
                Missing("Options caption not found");
            MakePage();
        }
        if (options.language != *TrueCrimeUpdates::NativeLanguage)
        {
            options.language = *TrueCrimeUpdates::NativeLanguage;
            options.text = Game(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins"), true);
            api.setText(options.row + 152, options.text.c_str());
        }
        const bool current = At(At(options.screen, 136), 132) == options.row;
        if (current && !options.captioned)
        {
            api.setText(options.caption, options.text.c_str());
            options.captioned = true;
        }
        else if (!current && options.captioned)
        {
            api.setId(options.caption, static_cast<int>(options.captionText));
            options.captioned = false;
        }

        if (!page.open || *api.manager == 0 || At(*api.manager) != page.screen)
            return;
        auto& window = model.Window(page.page);
        const size_t before = window.Selected();
        const auto now = GetTickCount64();
        const bool focused = Foreground();
        auto key = [&](int vk) { return focused && (GetAsyncKeyState(vk) & 0x8000) != 0; };
        XINPUT_STATE pad{};
        DWORD padSlot = 0;
        const WORD buttons = focused && PadInput::Read(pad, padSlot) ? pad.Gamepad.wButtons : 0;
        Visible();
        if (page.pageUp.Step(key(VK_PRIOR) || (buttons & XINPUT_GAMEPAD_LEFT_SHOULDER), now))
            window.Page(-1);
        if (page.pageDown.Step(key(VK_NEXT) || (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER), now))
            window.Page(1);
        auto edge = [&](int i, bool pressed) { const bool result = pressed && !page.held[i]; page.held[i] = pressed; return result; };
        if (edge(0, key(VK_HOME)))
            window.Edge(-1);
        if (edge(1, key(VK_END)))
            window.Edge(1);
        for (int n = page.notches.Take(page.wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            window.Scroll(n > 0 ? -1 : 1);
        Visible();
        if (window.Selected() != before)
            Play(MoveSound);
        Fill();
    }

    void Install()
    {
        model.RememberRunningSettings(FixSettings());
        page.pageUp.delay = page.pageDown.delay = 300;
        page.pageUp.interval = page.pageDown.interval = 100;

        auto manager = hook::pattern("A1 ? ? ? ? 85 C0 75 ? 68 C0 00 00 00 68 ? ? ? ? 6A 10 68 E0 01 00 00 E8");
        if (manager.empty()) // TrueCrimeMB.exe
            manager = hook::pattern("6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 51 A1 ? ? ? ? 85 C0 75 ? 68 C0 00 00 00");
        api.manager = *manager.get_first<uintptr_t*>(manager.get_first<uint8_t>(0)[0] == 0xA1 ? 1 : 23);
        api.show = reinterpret_cast<decltype(api.show)>(hook::pattern("55 8B 6C 24 08 56 8B F1 8B 06 85 C0 57 74").get_first());
        api.setText = reinterpret_cast<decltype(api.setText)>(hook::pattern("56 57 8B 7C 24 0C 8B C7 8B F1 8D 50 01").get_first());
        api.setId = reinterpret_cast<decltype(api.setId)>(hook::pattern("8B 51 08 8B 44 24 04 83 E2 EF 83 CA 20 89 41 7C 89 51 08 C2 04 00").get_first());
        api.focus = reinterpret_cast<decltype(api.focus)>(hook::pattern("83 EC 08 53 55 56 8B E9 8B B5 84 00 00 00 85 F6 57").get_first());
        api.sound = reinterpret_cast<decltype(api.sound)>(hook::pattern("56 6A 00 6A 20 E8 ? ? ? ? 8B F0 83 C4 08 85 F6").get_first());
        // The pool's free list, taken from one of its many inlined uses
        auto chain = hook::pattern("89 86 4C 03 00 00 FF 0D ? ? ? ? A1 ? ? ? ? 8B 10 8D 48 04");
        ptrdiff_t chainAt = 6;
        if (chain.empty()) // TrueCrimeMB.exe
        {
            chain = hook::pattern("C7 86 14 06 00 00 2C 01 00 00 FF 0D ? ? ? ? A1 ? ? ? ? 8B 10 8D 48 04");
            chainAt = 10;
        }
        api.freeCount = *chain.get_first<int32_t*>(chainAt + 2);
        api.freeLast = *chain.get_first<uintptr_t*>(chainAt + 7);
        api.forward = reinterpret_cast<uintptr_t>(hook::pattern("8B 09 85 C9 74 05 8B 01 FF 60 30 32 C0").get_first());
        api.options = *hook::pattern("8B 4E 20 8B 01 68 ? ? ? ? FF 50 38").get_first<Setup*>(6);
        // The first of three screens built the same way
        auto screen = hook::pattern("89 46 10 E8 ? ? ? ? 8B F8 8B D7 33 C0 83 C4 10 3B D3 B9 B5 00 00 00 F3 AB 74 09 8B CA E8");
        ptrdiff_t constructAt = 30;
        if (screen.empty()) // TrueCrimeMB.exe
        {
            screen = hook::pattern("89 46 10 E8 ? ? ? ? 8B F8 8B D7 33 C0 B9 B5 00 00 00 83 C4 10 89 54 24 ? F3 AB 3B D3 C7 44 24 ? ? 00 00 00 74 09 8B CA E8");
            constructAt = 47;
        }
        api.construct = reinterpret_cast<decltype(api.construct)>(injector::GetBranchDestination(screen.get_first(constructAt)).as_int());

        // PLUGINS before EXTRAS, the next to last entry: the Options entries with one more
        auto& setup = *api.options;
        if (setup.count < 4)
            Missing("Options entries not found");
        options.entries.assign(setup.entries, setup.entries + setup.count);
        const size_t at = setup.count - 2;
        Entry plugins = options.entries[at];
        plugins.callback = reinterpret_cast<uintptr_t>(&OpenPlugins);
        plugins.code = 0;
        options.entries.insert(options.entries.begin() + at, plugins);
        setup.entries = options.entries.data();
        setup.count = static_cast<uint32_t>(options.entries.size());


        inputHook = safetyhook::create_inline(hook::pattern("55 8B EC 83 E4 F8 83 EC 14 53 56 8B F1 8A 86 B8 00 00 00").get_first(), ListInput);
        TrueCrimeFrontend::MenuTick = Tick;
        TrueCrimeWindow::Wheel = Wheel;
    }
}

export namespace TrueCrimeMenu
{
    void Init()
    {
        Install();
    }
}
