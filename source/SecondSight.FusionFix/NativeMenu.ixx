module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RainDroplets.hpp"

export module NativeMenu;

import Renderer;

// The Plugins page: one more entry, Plugins, in the game's Options lists (main menu and pause menu), before Save
// Changes. It opens menus of the game's own kind, made with the game's menu builder like its Options page: the
// plugins list, a plugin's page and its categories are one game menu each, so the font, highlight, value arrows,
// sounds, pointer and transitions are the game's, and each ends with a Back row as the game's menus end with theirs.
// The game's menus follow the pointer (the mouse, or a pad's stick through Xidi); long lists scroll by a row with the
// wheel or the marks above and below them, and by a window with Page Up/Down, Home/End.
namespace SecondSightMenu
{
    constexpr int PluginsId = 120;      // the Plugins entry, an id the game's Options lists leave unused
    constexpr int FirstId = 100;        // the rows of the page menus
    constexpr int UpId = 97, DownId = 98, BackId = 99;
    constexpr int MaxSlots = 7;
    constexpr int PdaSlots = 3;         // the PDA's screen is shorter: room for the help under the rows
    constexpr int Depths = 3;           // plugins list, plugin page, category
    constexpr uint32_t ItemFlags = 0x121400, CentredFlags = 0x181400, ColumnFlags = 0x100400, MenuFlags = 0x20000;
    constexpr uint32_t Hidden = 0x24, Dim = 0x1;

    template <typename T = uintptr_t>
    T& At(uintptr_t base, ptrdiff_t offset) { return *reinterpret_cast<T*>(base + offset); }

    // Menus: +4 descriptor, +28 style (+80 its small font), +44 parent, +92 left edge, +240 fade, +372 first item, +392 accepted item id, +404 focused item.
    // Items: +4 next, +20 id, +28 text, +32 flags, +184 choices, +188 chosen
    struct Descriptor
    {
        void(__cdecl* build)(uintptr_t);
        void(__cdecl* update)(uintptr_t);
        void* unused;
        void(__cdecl* leave)(uintptr_t);
    };

    struct Api
    {
        int(__cdecl* style)(int) = nullptr;
        int(__cdecl* font)(int) = nullptr;
        uintptr_t* currentStyle = nullptr;  // +72 its id
        int* currentFont = nullptr;
        int(__cdecl* begin)(uint32_t, const char*, float, void(__cdecl*)(uintptr_t), void(__cdecl*)(uintptr_t)) = nullptr;
        uintptr_t(__cdecl* item)(const char*, int, uint32_t, float, int, int) = nullptr;
        int(__cdecl* column)(uint32_t, float) = nullptr;
        uintptr_t(__cdecl* choice)(const char*) = nullptr;
        int(__cdecl* close)(uintptr_t) = nullptr;
        void(__cdecl* place)(uintptr_t) = nullptr;
        int(__cdecl* finish)() = nullptr;
        int(__cdecl* push)(uintptr_t, Descriptor*) = nullptr;
        int(__cdecl* pop)(uintptr_t) = nullptr;
        BOOL(__cdecl* active)(uintptr_t) = nullptr;
        void(__cdecl* clip)(int, int, int, int) = nullptr;   // in screen pixels; a menu's own is +0xE0..+0xEC
        void(__cdecl* soundInit)(void*) = nullptr;
        void(__cdecl* soundPlay)(void*) = nullptr;
        int** backSound = nullptr;
        uintptr_t* building = nullptr;
        void(__cdecl* nothing)(uintptr_t) = nullptr;
    } api;

    struct Level
    {
        size_t page = SIZE_MAX;
        uintptr_t menu = 0;
        int slots = 0;
        int focused = -1;
        char title[96]{};
        char labels[MaxSlots][128]{};
        char values[MaxSlots][96]{};
    };

    struct State
    {
        Level levels[Depths];
        Descriptor descriptors[Depths]{};
        bool open = false;
        bool held[4]{};
        std::string plugins, back;
        int style = 0, font = 0;
        float rowWidth = 0.0f;  // of the open page's rows, in screen pixels
        std::atomic<int> wheel{ 0 };
        MenuList::WheelNotches notches;
        std::string help;
        std::mutex helpLock;
    } state;

    RWGTAMenu::Model model;
    SafetyHookInline mainAccept, pauseAccept;
    SafetyHookMid mainEntry, pauseEntry, drawMenusHook;
    std::atomic<uint64_t> menuTick{ 0 };    // the game's menus show while it is recent

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    // The game's font holds Latin-1
    std::string Game(const std::string& utf8)
    {
        std::string result;
        for (wchar_t c : asi_settings::text::Widen(utf8))
        {
            char mapped = '?';
            if (c < 0x100)
                mapped = static_cast<char>(c);
            else
                WideCharToMultiByte(1252, 0, &c, 1, &mapped, 1, "?", nullptr);
            result += mapped;
        }
        return result;
    }

    void Copy(char* target, size_t size, const std::string& text)
    {
        strncpy_s(target, size, text.c_str(), _TRUNCATE);
    }

    int DepthOf(uintptr_t menu)
    {
        const auto descriptor = At<Descriptor*>(menu, 4);
        for (int d = 0; d < Depths; ++d)
        {
            if (descriptor == &state.descriptors[d])
                return d;
        }
        return -1;
    }

    std::vector<const RWGTAMenu::Row*> Shown(Level& level)
    {
        model.Window(level.page).SetSlots(size_t(std::max(1, level.slots)));
        return model.Shown(level.page, false);
    }

    std::string Title(size_t page)
    {
        if (page == RWGTAMenu::Model::RootPage || page >= model.Pages().size())
            return Game(model.Text("menu.plugins"));
        return Game(model.Pages()[page].title);
    }

    uintptr_t ItemById(uintptr_t menu, int id)
    {
        for (auto item = At(menu, 372); item; item = At(item, 4))
        {
            if (At<int>(item, 20) == id)
                return item;
        }
        return 0;
    }

    int SlotOf(uintptr_t item)
    {
        const int slot = item ? At<int>(item, 20) - FirstId : -1;
        return slot >= 0 && slot < MaxSlots ? slot : -1;
    }

    void Show(uintptr_t item, bool shown, bool enabled = true)
    {
        if (item)
        {
            auto& flags = At<uint32_t>(item, 32);
            flags = (flags & ~(Hidden | Dim)) | (shown ? 0 : Hidden) | (shown && !enabled ? Dim : 0);
        }
    }

    // On the PDA's narrow screen a label too long to sit beside its value is shortened, ending in "..."
    std::string Fit(uintptr_t menu, std::string label, const std::string& value)
    {
        if (state.rowWidth <= 0.0f || value.empty())
            return label;
        const auto font = SecondSightRenderer::SetFont(At<int>(At(menu, 28), 84));
        auto width = [](const std::string& text)
        {
            float w = 0.0f, h = 0.0f;
            SecondSightRenderer::MeasureText(&w, &h, text.c_str(), 0);
            return w;
        };
        // The value's arrows and the gaps around them
        const float room = state.rowWidth - width(value) - width("MM");
        if (width(label) > room)
        {
            while (label.size() > 1 && width(label + "...") > room)
                label.pop_back();
            while (!label.empty() && label.back() == ' ')
                label.pop_back();
            label += "...";
        }
        SecondSightRenderer::SetFont(font);
        return label;
    }

    // The rows of the window in the slots: texts, dimmed rows, value arrows only where a row has a value
    void Fill(Level& level)
    {
        const auto shown = Shown(level);
        auto& window = model.Window(level.page);
        for (int s = 0; s < level.slots; ++s)
        {
            const RWGTAMenu::Row* row = s < int(shown.size()) ? shown[s] : nullptr;
            std::string label, value;
            bool enabled = false;
            if (row)
            {
                label = Game(model.Label(*row));
                enabled = RWGTAMenu::Model::Opens(*row) || model.Enabled(*row, false);
                if (!RWGTAMenu::Model::Opens(*row))
                    value = Game(model.Value(*row));
            }
            if (state.style && level.menu)
                label = Fit(level.menu, label, value);
            Copy(level.labels[s], sizeof(level.labels[s]), label);
            Copy(level.values[s], sizeof(level.values[s]), value);
            if (!level.menu)
                continue;
            if (const auto item = ItemById(level.menu, FirstId + s))
            {
                Show(item, row != nullptr, enabled);
                At<int>(item, 184) = value.empty() ? 0 : 3;
            }
        }
        Copy(level.title, sizeof(level.title), Title(level.page));
        if (level.menu)
        {
            Show(ItemById(level.menu, UpId), window.Above());
            Show(ItemById(level.menu, DownId), window.Below());
        }
    }

    // A menu left by its Back row or the game's own back: the model follows once
    void Leave(uintptr_t menu)
    {
        const int depth = DepthOf(menu);
        if (depth < 0 || !state.levels[depth].menu)
            return;
        auto& level = state.levels[depth];
        level.menu = 0;
        if (depth == 0)
        {
            model.Close();
            state.open = false;
        }
        else
            model.Back(level.page);
    }

    void __cdecl Accept(uintptr_t menu);
    void __cdecl DrawHelp(uintptr_t menu, uintptr_t, const float* row);

    // Back (its row or the game's back input), as Control Options goes back: its sound, then the menu closes
    void __cdecl Back(uintptr_t menu)
    {
        if (DepthOf(menu) < 0 || !state.levels[DepthOf(menu)].menu)
            return;
        int sound[12]{};
        api.soundInit(sound);
        sound[0] = **api.backSound;
        api.soundPlay(sound);
        Leave(menu);
        api.pop(At(menu, 44));
    }

    void __cdecl Build(uintptr_t menu)
    {
        const int depth = DepthOf(menu);
        if (depth < 0)
            return;
        auto& level = state.levels[depth];
        level.menu = 0;
        // The frontend's menus use the first style; the PDA's in game another
        level.slots = int(std::min<size_t>(state.style ? PdaSlots : MaxSlots, model.ListRows(level.page, false).size()));
        Fill(level);
        state.back = Game(model.Text("menu.back"));
        // The style and font of the Options list it was opened from (the frontend's and the pause menu's differ)
        const int style = api.style(state.style);
        const int font = api.font(state.font);
        // The PDA's screen is narrow: its pages take nearly its whole width (left edge and width in percent of it),
        // so a label and its value fit side by side
        api.begin(MenuFlags, level.title, state.style ? 96.0f : 78.0f, Accept, Back);
        const bool scrolls = model.ListRows(level.page, false).size() > size_t(level.slots);
        if (scrolls)
        {
            api.item("^", UpId, CentredFlags, 2.0f, 0, 0);
            api.column(ColumnFlags, 2.0f);
        }
        for (int s = 0; s < level.slots; ++s)
        {
            api.item(level.labels[s], FirstId + s, ItemFlags, 2.0f, 0, 0);
            api.column(ColumnFlags, 2.0f);
            for (int c = 0; c < 3; ++c)
                api.choice(level.values[s]);
        }
        if (scrolls)
        {
            api.item("v", DownId, CentredFlags, 2.0f, 0, 0);
            api.column(ColumnFlags, 2.0f);
        }
        api.item(state.back.c_str(), BackId, CentredFlags, 2.0f, 0, reinterpret_cast<int>(&DrawHelp));
        api.column(ColumnFlags, 2.0f);
        const auto built = *api.building;
        for (int s = 0; s < level.slots; ++s)
        {
            if (const auto item = ItemById(built, FirstId + s))
                At<int>(item, 188) = 1;
        }
        api.close(menu);
        At<float>(menu, 92) = state.style ? 2.0f : 11.0f;
        api.place(built);
        api.finish();
        api.style(style);
        api.font(font);
        level.menu = menu;
        level.focused = -1;
        Fill(level);
    }

    bool Pressed(int index, int vk)
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        const bool down = pid == GetCurrentProcessId() && (GetAsyncKeyState(vk) & 0x8000) != 0;
        const bool pressed = down && !state.held[index];
        state.held[index] = down;
        return pressed;
    }

    void __cdecl Update(uintptr_t menu)
    {
        const int depth = DepthOf(menu);
        if (depth < 0 || !api.active(menu))
            return;
        auto& level = state.levels[depth];
        level.menu = menu;
        auto& window = model.Window(level.page);
        Fill(level);
        const auto shown = Shown(level);

        // Left and right step the value: the middle of its three choices is the value shown
        for (int s = 0; s < level.slots && s < int(shown.size()); ++s)
        {
            const auto item = ItemById(menu, FirstId + s);
            if (!item || !shown[s])
                continue;
            const int chosen = At<int>(item, 188);
            if (chosen != 1)
            {
                At<int>(item, 188) = 1;
                if (!RWGTAMenu::Model::Opens(*shown[s]) && model.Enabled(*shown[s], false))
                    model.Change(*shown[s], chosen == 2 ? 1 : -1, false);
            }
        }

        // The game's menus follow the pointer: the row under it is the selected one
        const int focused = SlotOf(At(menu, 404));
        if (focused >= 0 && focused != level.focused)
            window.Point(size_t(focused));
        level.focused = focused;
        // The page keys and the wheel move the window over the list
        if (Pressed(0, VK_PRIOR)) window.Page(-1);
        if (Pressed(1, VK_NEXT)) window.Page(1);
        if (Pressed(2, VK_HOME)) window.Edge(-1);
        if (Pressed(3, VK_END)) window.Edge(1);
        for (int n = state.notches.Take(state.wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            window.Scroll(n > 0 ? -1 : 1);
        Fill(level);

        // The help of the row under the pointer, or the restart notice
        std::string help;
        const auto rows = Shown(level);
        if (focused >= 0 && focused < int(rows.size()) && rows[focused])
            help = Game(model.Help(*rows[focused]));
        if (model.RestartRequired())
            help += (help.empty() ? "" : "\n") + Game(model.Text("menu.restartwarning"));
        const std::lock_guard lock(state.helpLock);
        state.help = help;
    }

    void __cdecl Accept(uintptr_t menu)
    {
        const int depth = DepthOf(menu);
        if (depth < 0)
            return;
        auto& level = state.levels[depth];
        auto& window = model.Window(level.page);
        const int id = At<int>(menu, 392);
        if (id == UpId || id == DownId)
        {
            window.Scroll(id == UpId ? -1 : 1);
            Fill(level);
            return;
        }
        if (id == BackId)
        {
            Back(menu);
            return;
        }
        const int slot = id - FirstId;
        const auto shown = Shown(level);
        if (slot < 0 || slot >= int(shown.size()) || !shown[slot])
            return;
        window.Point(size_t(slot));
        const auto& row = *shown[slot];
        if (RWGTAMenu::Model::Opens(row))
        {
            if (depth + 1 >= Depths)
                return;
            if (const auto target = model.Enter(row); target != SIZE_MAX)
            {
                state.levels[depth + 1].page = target;
                api.push(At(menu, 44), &state.descriptors[depth + 1]);
            }
        }
        else if (model.Enabled(row, false))
        {
            // A click on a value arrow steps the value through its choices (see Update); elsewhere on the row it
            // goes to the next value
            const auto item = ItemById(menu, id);
            if (item && At<int>(item, 188) != 1)
                return;
            model.Change(row, 0, false);
        }
        Fill(level);
    }

    // The help under the page's rows, drawn with its Back row (the game's item drawing, in the menu's own space and
    // fade): the small font of the menu's style, the colour of its texts, centred on the row and wrapped to its width
    void __cdecl DrawHelp(uintptr_t menu, uintptr_t, const float* row)
    {
        if (DepthOf(menu) < 0)
            return;
        std::string help;
        {
            const std::lock_guard lock(state.helpLock);
            help = state.help;
        }
        if (help.empty())
            return;
        const float left = row[0], right = row[2], wrap = (right - left) * 0.94f;
        state.rowWidth = right - left;
        const auto font = SecondSightRenderer::SetFont(At<int>(At(menu, 28), 80));
        auto width = [](const std::string& text)
        {
            float w = 0.0f, h = 0.0f;
            SecondSightRenderer::MeasureText(&w, &h, text.c_str(), 0);
            return w;
        };
        std::vector<std::string> lines;
        std::string line, word;
        auto flush = [&]()
        {
            if (word.empty())
                return;
            const auto candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && width(candidate) > wrap)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = candidate;
            word.clear();
        };
        for (const char c : help)
        {
            if (c == ' ' || c == '\n')
            {
                flush();
                if (c == '\n' && !line.empty())
                {
                    lines.push_back(line);
                    line.clear();
                }
            }
            else
                word += c;
        }
        flush();
        if (!line.empty())
            lines.push_back(line);
        float w = 0.0f, h = 0.0f;
        SecondSightRenderer::MeasureText(&w, &h, "Ag", 0);
        float y = row[3] + (row[3] - row[1]) * 0.25f;
        // Under the panel: the menu's clip rectangle opens for the help and closes again as the game sets it
        api.clip(0, 0, 0x7FFF, 0x7FFF);
        const uint32_t alpha = uint32_t(std::clamp(At<float>(menu, 240), 0.0f, 1.0f) * 127.0f);
        for (const auto& text : lines)
        {
            SecondSightRenderer::DrawText((left + right - width(text)) * 0.5f, y, text.c_str(), 0x7F7F7F00 | alpha, alpha);
            y += h;
        }
        api.clip(int(At<float>(menu, 0xE0)), int(At<float>(menu, 0xE4)), int(At<float>(menu, 0xE8) - 1.0f), int(At<float>(menu, 0xEC) - 1.0f));
        SecondSightRenderer::SetFont(font);
    }
    // Plugins in an Options list, before its Save Changes
    void Entry(SafetyHookContext&)
    {
        state.style = *api.currentStyle ? At<int>(*api.currentStyle, 72) : 0;
        state.font = *api.currentFont;
        state.plugins = Game(RWGTAMenu::PluginText(FixSettings(), SecondSightRenderer::Language(), "menu.plugins"));
        api.item(state.plugins.c_str(), PluginsId, ItemFlags, 2.0f, 0, 0);
        api.column(ColumnFlags, 2.0f);
    }

    bool Open(uintptr_t menu)
    {
        if (At<int>(menu, 392) != PluginsId)
            return false;
        model.OpenMenu(ThisModule(), SecondSightRenderer::Language(), MaxSlots);
        state.open = true;
        state.notches.Clear();
        state.wheel = 0;
        state.levels[0].page = RWGTAMenu::Model::RootPage;
        api.push(At(menu, 44), &state.descriptors[0]);
        return true;
    }

    void __cdecl MainAccept(uintptr_t menu, void* data)
    {
        if (!Open(menu))
            mainAccept.ccall(menu, data);
    }

    void __cdecl PauseAccept(uintptr_t menu)
    {
        if (!Open(menu))
            pauseAccept.ccall(menu);
    }
}

export namespace SecondSightMenu
{
    void Init()
    {
        model.RememberRunningSettings(FixSettings());
        auto call = [](void* at) { return injector::GetBranchDestination(at).as_int(); };

        // The Options page: the builder's calls, the text table, the menu being built
        auto start = hook::pattern("53 56 57 6A 00 E8 ? ? ? ? 6A 00 8B F8 E8 ? ? ? ? 8B D8 A1 ? ? ? ? 83 C4 08 85 C0 74 08 8B 80 14 0E 00 00");
        api.style = reinterpret_cast<decltype(api.style)>(call(start.get_first(5)));
        api.font = reinterpret_cast<decltype(api.font)>(call(start.get_first(14)));
        api.currentStyle = *reinterpret_cast<uintptr_t**>(uintptr_t(api.style) + 1);
        api.currentFont = *reinterpret_cast<int**>(uintptr_t(api.style) + 0x1C);
        auto begin = hook::pattern("68 00 00 9C 42 50 68 00 00 02 00 E8");
        api.begin = reinterpret_cast<decltype(api.begin)>(call(begin.get_first(11)));
        auto entry = hook::pattern("6A 00 6A 00 68 00 00 00 40 68 00 14 18 00 6A 1B 50 E8");
        api.item = reinterpret_cast<decltype(api.item)>(call(entry.get_first(17)));
        api.column = reinterpret_cast<decltype(api.column)>(call(entry.get_first(32)));
        auto choice = hook::pattern("8B 40 10 EB 05 A1 ? ? ? ? 50 E8");
        api.choice = reinterpret_cast<decltype(api.choice)>(call(choice.get_first(11)));
        auto tail = hook::pattern("56 E8 ? ? ? ? 56 E8 ? ? ? ? C7 46 5C 00 00 30 41 A1 ? ? ? ? 50 E8 ? ? ? ? E8");
        api.close = reinterpret_cast<decltype(api.close)>(call(tail.get_first(7)));
        api.building = *tail.get_first<uintptr_t*>(20);
        api.place = reinterpret_cast<decltype(api.place)>(call(tail.get_first(25)));
        api.finish = reinterpret_cast<decltype(api.finish)>(call(tail.get_first(30)));
        auto push = hook::pattern("A1 ? ? ? ? 68 ? ? ? ? 50 E8 ? ? ? ? 83 C4 08 C3 89 44 24 04 E9");
        api.push = reinterpret_cast<decltype(api.push)>(call(push.get_first(11)));
        // Control Options' descriptor: its leave step does nothing
        const auto controls = *push.get_first<uintptr_t*>(6);
        api.nothing = reinterpret_cast<decltype(api.nothing)>(controls[3]);
        // Control Options' back: its sound, then the menu closes
        auto back = hook::pattern("8B 0D ? ? ? ? 8B 31 8D 54 24 08 52 E8 ? ? ? ? 8D 44 24 0C 50 89 74 24 10 E8 ? ? ? ? 8B 0D ? ? ? ? 51 E8");
        api.backSound = *back.get_first<int**>(2);
        api.soundInit = reinterpret_cast<decltype(api.soundInit)>(call(back.get_first(13)));
        api.soundPlay = reinterpret_cast<decltype(api.soundPlay)>(call(back.get_first(27)));
        api.pop = reinterpret_cast<decltype(api.pop)>(call(back.get_first(39)));
        auto active = hook::pattern("56 8B 74 24 08 56 E8 ? ? ? ? 83 C4 04 85 C0 74 12 A1");
        api.active = reinterpret_cast<decltype(api.active)>(call(active.get_first(6)));
        api.clip = reinterpret_cast<decltype(api.clip)>(call(hook::pattern("50 E8 ? ? ? ? 8B 46 1C 8B 80 94 00 00 00").get_first(1)));

        for (auto& descriptor : state.descriptors)
            descriptor = { Build, Update, nullptr, api.nothing };

        mainEntry = safetyhook::create_mid(entry.get_first(), Entry);
        pauseEntry = safetyhook::create_mid(hook::pattern("6A 00 6A 00 68 00 00 00 40 68 00 14 18 00 6A 5C 50 E8").get_first(), Entry);
        mainAccept = safetyhook::create_inline(hook::pattern("8B 44 24 04 8B 88 88 01 00 00 83 C1 EF 83 F9 0A 77").get_first(), MainAccept);
        pauseAccept = safetyhook::create_inline(hook::pattern("8B 4C 24 04 8B 81 88 01 00 00 83 C0 EF 83 F8 4B 77").get_first(), PauseAccept);
        // The game's menu drawing, also the pause menu's and the PDA screen's in game
        auto overlay = hook::pattern("50 E8 ? ? ? ? A1 ? ? ? ? 83 C4 04 83 F8 08 0F 87");
        drawMenusHook = safetyhook::create_mid(reinterpret_cast<void*>(call(overlay.get_first(1))), [](SafetyHookContext&) { menuTick = GetTickCount64(); });
        // The PDA is open in game
        static auto pdaOpen = hook::pattern("A1 ? ? ? ? 85 C0 74 12 F7 05 ? ? ? ? 00 00 00 20 75 06 B8 01 00 00 00 C3").get_first<BOOL __cdecl()>();
        // Rain Droplets keeps its drops off the menus and the PDA
        WFP::onGameProcessEvent() += []()
        {
            RainDroplets::MenuOpen(GetTickCount64() - menuTick < 250 || pdaOpen());
        };
        SecondSightRenderer::MenuWheel = [](int delta)
        {
            if (state.open)
                state.wheel += delta;
        };
    }
}
