module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"
#include "Shared/ProcessExit.hpp"

export module NativeMenu;

// The Plugins page: one more entry, Plugins, in the Options list of the main menu and of the pause menu. It opens a
// screen of the game's own kind, built like its Video options: the same frame, title, scrolling list of label and
// switch rows with the scroll bar, highlight, arrows, sounds and the game's keyboard, pad and mouse input. The game
// builds its menus from binary XML files; the files it reads get the entry, and the screen and its layout are added
// next to the Video options ones. The rows report to the fix through commands of the game's own command set, and
// their texts are text ids the fix answers in the game's text lookup.
// MAIN.CheckForUpdates: a newer version is announced in the help line of the fix's row in the plugin list;
// FusionFixHub opens when the game exits.
namespace Bxml
{
    // A string of the file's pool: names and attributes are plain (4), element values carry the type prefix (1)
    struct Str
    {
        uint32_t type = 4;
        std::string text;
    };

    struct Node
    {
        Str name;
        Str value;
        std::vector<std::pair<Str, Str>> attrs;
        std::vector<Node> children;

        Node() = default;
        Node(std::string_view tag, std::string_view text = {}, std::initializer_list<std::pair<std::string_view, std::string_view>> list = {})
        {
            name.text = tag;
            value.text = text;
            value.type = text.empty() ? 4 : 1;
            for (auto& [key, val] : list)
                attrs.push_back({ Str{ 4, std::string(key) }, Str{ 4, std::string(val) } });
        }

        Node& Add(Node node)
        {
            children.push_back(std::move(node));
            return children.back();
        }

        const std::string* Attr(std::string_view key) const
        {
            for (auto& [k, v] : attrs)
            {
                if (k.text == key)
                    return &v.text;
            }
            return nullptr;
        }

        bool SetAttr(std::string_view key, std::string_view val)
        {
            for (auto& [k, v] : attrs)
            {
                if (k.text == key)
                {
                    v.text = val;
                    return true;
                }
            }
            return false;
        }

        Node* Child(std::string_view tag)
        {
            for (auto& child : children)
            {
                if (child.name.text == tag)
                    return &child;
            }
            return nullptr;
        }

        // The widget of this name anywhere below
        Node* Widget(std::string_view widgetName)
        {
            for (auto& child : children)
            {
                if (child.name.text == "widget")
                {
                    if (auto n = child.Attr("name"); n && *n == widgetName)
                        return &child;
                }
                if (auto found = child.Widget(widgetName))
                    return found;
            }
            return nullptr;
        }

        // The property element of a widget (<properties><tag .../></properties>)
        Node* Property(std::string_view tag)
        {
            auto properties = Child("properties");
            return properties ? properties->Child(tag) : nullptr;
        }
    };

    // The file read from the game's stream: version 4, node count, pool size, pool, then the nodes with their child
    // indices and attribute pairs (pool offsets)
    template <typename Read>
    bool Load(Read&& read, std::vector<uint8_t>& out)
    {
        auto take = [&](size_t size) -> uint8_t*
        {
            const size_t at = out.size();
            out.resize(at + size);
            if (size && !read(out.data() + at, size))
                return nullptr;
            return out.data() + at;
        };
        auto header = take(9);
        if (!header || header[0] != 4)
            return false;
        const uint32_t nodes = *reinterpret_cast<uint32_t*>(header + 1);
        const uint32_t pool = *reinterpret_cast<uint32_t*>(header + 5);
        if (!take(pool))
            return false;
        for (uint32_t i = 0; i < nodes; ++i)
        {
            auto node = take(16);
            if (!node)
                return false;
            const uint32_t children = *reinterpret_cast<uint32_t*>(node + 12);
            if (!take(size_t(children) * 4))
                return false;
            auto count = take(4);
            if (!count)
                return false;
            if (!take(size_t(*reinterpret_cast<uint32_t*>(count)) * 8))
                return false;
        }
        return true;
    }

    Node Parse(const std::vector<uint8_t>& data)
    {
        const uint32_t count = *reinterpret_cast<const uint32_t*>(data.data() + 1);
        const uint32_t poolSize = *reinterpret_cast<const uint32_t*>(data.data() + 5);
        const uint8_t* pool = data.data() + 9;
        auto str = [&](uint32_t offset)
        {
            return Str{ *reinterpret_cast<const uint32_t*>(pool + offset), std::string(reinterpret_cast<const char*>(pool + offset + 8)) };
        };
        struct Raw
        {
            uint32_t name, value;
            std::vector<uint32_t> children;
            std::vector<std::pair<uint32_t, uint32_t>> attrs;
        };
        std::vector<Raw> raw(count);
        const uint8_t* p = pool + poolSize;
        for (auto& node : raw)
        {
            node.name = *reinterpret_cast<const uint32_t*>(p);
            node.value = *reinterpret_cast<const uint32_t*>(p + 4);
            const uint32_t children = *reinterpret_cast<const uint32_t*>(p + 12);
            p += 16;
            node.children.assign(reinterpret_cast<const uint32_t*>(p), reinterpret_cast<const uint32_t*>(p) + children);
            p += children * 4;
            const uint32_t attrs = *reinterpret_cast<const uint32_t*>(p);
            p += 4;
            for (uint32_t i = 0; i < attrs; ++i)
                node.attrs.push_back({ *reinterpret_cast<const uint32_t*>(p + i * 8), *reinterpret_cast<const uint32_t*>(p + i * 8 + 4) });
            p += attrs * 8;
        }
        auto build = [&](auto& self, uint32_t index) -> Node
        {
            Node node;
            auto& r = raw[index];
            node.name = str(r.name);
            node.value = str(r.value);
            for (auto& [k, v] : r.attrs)
                node.attrs.push_back({ str(k), str(v) });
            for (auto child : r.children)
                node.children.push_back(self(self, child));
            return node;
        };
        return build(build, 0);
    }

    std::vector<uint8_t> Write(const Node& root)
    {
        std::vector<uint8_t> pool;
        auto add = [&](const Str& s) -> uint32_t
        {
            // Values are 4-byte aligned; the gap holds its length
            if (s.type != 4 && pool.size() % 4)
            {
                const size_t pad = 4 - pool.size() % 4;
                pool.push_back(uint8_t(pad));
                pool.insert(pool.end(), pad - 1, 0);
            }
            const uint32_t offset = uint32_t(pool.size());
            const uint32_t header[2]{ s.type, 0 };
            pool.insert(pool.end(), reinterpret_cast<const uint8_t*>(header), reinterpret_cast<const uint8_t*>(header) + 8);
            pool.insert(pool.end(), s.text.begin(), s.text.end());
            pool.push_back(0);
            return offset;
        };
        std::vector<const Node*> order;
        auto collect = [&](auto& self, const Node& node) -> void
        {
            order.push_back(&node);
            for (auto& child : node.children)
                self(self, child);
        };
        collect(collect, root);
        std::unordered_map<const Node*, uint32_t> index;
        for (size_t i = 0; i < order.size(); ++i)
            index[order[i]] = uint32_t(i);
        std::vector<uint32_t> records;
        for (auto node : order)
        {
            records.push_back(add(node->name));
            records.push_back(add(node->value));
            records.push_back(index[node]);
            records.push_back(uint32_t(node->children.size()));
            for (auto& child : node->children)
                records.push_back(index[&child]);
            records.push_back(uint32_t(node->attrs.size()));
            for (auto& [k, v] : node->attrs)
            {
                records.push_back(add(k));
                records.push_back(add(v));
            }
        }
        std::vector<uint8_t> out;
        out.push_back(4);
        const uint32_t sizes[2]{ uint32_t(order.size()), uint32_t(pool.size()) };
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(sizes), reinterpret_cast<const uint8_t*>(sizes) + 8);
        out.insert(out.end(), pool.begin(), pool.end());
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(records.data()), reinterpret_cast<const uint8_t*>(records.data() + records.size()));
        return out;
    }
}

namespace M2Menu
{
    constexpr int Slots = 24;    // rows of a page the list holds

    // Text ids the fix answers: the Options entry, the title, the help line, a label and a value per row; each changing
    // text has two ids, used in turn, so the widget reads it again
    constexpr uint32_t TextBase = 3900000000u;
    constexpr uint32_t PluginsText = TextBase;
    constexpr uint32_t TitleText = TextBase + 2;
    constexpr uint32_t HelpText = TextBase + 4;
    constexpr uint32_t RowText = TextBase + 100;
    constexpr uint32_t ItemBase = TextBase + 1000;
    constexpr size_t MaxItems = 256;
    constexpr uint32_t TextEnd = ItemBase + Slots * 2 * MaxItems;

    uint32_t LabelText(int slot) { return RowText + slot * 4; }
    uint32_t ItemText(int slot, int turn) { return ItemBase + uint32_t(slot * 2 + turn) * MaxItems; }

    constexpr uint64_t Hash(std::string_view text)
    {
        uint64_t hash = 0xCBF29CE484222325ull;
        for (char c : text)
            hash = uint8_t(c) ^ (hash * 0x100000001B3ull);
        return hash;
    }

    std::string Name(std::string_view prefix, int slot)
    {
        return std::string(prefix) + std::to_string(slot);
    }

    // The game's GUI: widget handles (by widget id), switches, lists and the command context
    struct Handle
    {
        alignas(16) uint8_t data[64]{};
    };

    struct Game
    {
        uint32_t (__fastcall* findWidget)(void* manager, const uint64_t* hash, uint32_t layout);
        void (__fastcall* handleCtor)(Handle* handle, uint32_t id);
        void (__fastcall* handleDtor)(Handle* handle);
        bool (__fastcall* valid)(Handle* handle);
        uint32_t (__fastcall* layoutOf)(void* base);
        uint32_t (__fastcall* addItem)(Handle* handle, uint32_t textId);
        uint32_t (__fastcall* itemId)(Handle* handle, int index);
        bool (__fastcall* alignItem)(Handle* handle, int horizontal, int vertical);
        void (__fastcall* selectItem)(Handle* handle, uint32_t index, uint8_t notify);
        int32_t (__fastcall* selectedItem)(Handle* handle);
        bool (__fastcall* clearItems)(Handle* handle, uint8_t all);
        uint64_t (__fastcall* setVisible)(Handle* handle, uint8_t visible);
        bool (__fastcall* enable)(Handle* handle, uint8_t enabled);
        bool (__fastcall* select)(Handle* handle, uint8_t selected, int flags);
        bool (__fastcall* setTextId)(Handle* handle, uint32_t textId);
        void (__fastcall* readInt)(void* variant, int32_t* value);
        void* (__fastcall* alloc)(size_t size);
    } game{};

    // The context a command runs in: the screen, the value of the action, its attributes and the widget it came from
    struct Context
    {
        uint64_t* raw;

        void* Screen() const { return reinterpret_cast<void*>(raw[0]); }
        void* Value() const { return raw + 1; }
        uint8_t* Sender() const { return reinterpret_cast<uint8_t*>(raw[12]); }

        template <typename T>
        T Call(size_t offset) const
        {
            auto screen = Screen();
            return reinterpret_cast<T (__fastcall*)(void*)>((*reinterpret_cast<void***>(screen))[offset / 8])(screen);
        }

        int Int() const
        {
            int32_t value = 0;
            game.readInt(Value(), &value);
            return value;
        }
    };

    // A widget of the screen the command came from, by name
    class Widget
    {
    public:
        Widget(const Context& ctx, std::string_view name)
        {
            const uint64_t hash = Hash(name);
            uint32_t id = 0;
            if (auto sender = ctx.Sender())
                id = game.findWidget(ctx.Call<void*>(296), &hash, game.layoutOf(sender + 64));
            game.handleCtor(&handle, id);
        }
        ~Widget() { game.handleDtor(&handle); }
        Widget(const Widget&) = delete;
        Widget& operator=(const Widget&) = delete;

        explicit operator bool() { return game.valid(&handle); }
        Handle* operator&() { return &handle; }

    private:
        Handle handle;
    };

    RWGTAMenu::Model model;
    std::recursive_mutex lock;
    std::unordered_map<uint32_t, std::wstring> texts;
    size_t page = RWGTAMenu::Model::RootPage;
    bool pause = false;
    std::unordered_map<uint32_t, int> turns;    // which of the two ids of each changing text is shown
    int focusSlot = -1;             // the row the help line is about

    std::vector<const RWGTAMenu::Row*> shown;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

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

    std::wstring Wide(std::string text)
    {
        for (auto& c : text)
        {
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';
        }
        return asi_settings::text::Widen(text);
    }

    // The id to show a changed text with: the other one of its two
    uint32_t Fresh(uint32_t base, std::wstring text)
    {
        auto& turn = turns[base];
        turn ^= 1;
        texts[base + turn] = std::move(text);
        return base + turn;
    }

    // The entries of a row's switch: its values in stepping order and the one in effect. A range too long to list
    // shows its neighbours only, and moves on as it changes.
    struct SwitchEntries
    {
        const RWGTAMenu::Row* row = nullptr;
        std::vector<std::string> texts;
        int current = 0;
    };

    SwitchEntries ListEntries(const RWGTAMenu::Row& row)
    {
        SwitchEntries entries;
        if (row.kind == RWGTAMenu::RowKind::Setting)
        {
            auto& plugin = *row.plugin;
            auto& setting = *row.setting;
            const auto on = model.Text("menu.on"), off = model.Text("menu.off");
            const auto current = OtherPlugins::Get(plugin, setting);
            const bool numeric = !setting.StringValued();
            std::vector<std::string> values = OtherPlugins::ListedValues(plugin, setting);
            const bool ranged = (setting.type == asi_settings::Type::Int || setting.type == asi_settings::Type::Float) &&
                setting.min && setting.max && setting.choices.empty() && setting.suggestions.empty() && values.size() == setting.special.size();
            if (ranged || values.empty())
            {
                std::vector<std::string> range;
                if (setting.min && setting.max)
                {
                    const double step = setting.step ? *setting.step : (setting.type == asi_settings::Type::Int ? 1.0 : 0.1);
                    const double count = std::floor((*setting.max - *setting.min) / step + 0.5) + 1;
                    for (double i = 0; i < count && count <= MaxItems; ++i)
                        range.push_back(asi_settings::text::FormatNumber(std::min(*setting.min + i * step, *setting.max)));
                }
                // Past the range's maximum come its special values
                range.insert(range.end(), values.begin(), values.end());
                values = std::move(range);
            }
            int index = -1;
            for (size_t i = 0; i < values.size() && values.size() <= MaxItems; ++i)
            {
                asi_settings::json::Value value;
                value.kind = numeric ? asi_settings::json::Value::Kind::Number : asi_settings::json::Value::Kind::String;
                value.number = numeric ? std::atof(values[i].c_str()) : 0.0;
                value.string = values[i];
                if (asi_settings::detail::JsonEquals(value, current, numeric))
                    index = int(i);
            }
            if (index >= 0)
            {
                for (auto& value : values)
                    entries.texts.push_back(OtherPlugins::ValueText(plugin, setting, value, on, off));
                entries.current = index;
                return entries;
            }
        }
        // The value between its neighbours
        auto current = model.Value(row);
        bool previous = true, next = true;
        if (row.kind == RWGTAMenu::RowKind::Setting)
        {
            const auto value = OtherPlugins::Get(*row.plugin, *row.setting);
            previous = OtherPlugins::NextValue(*row.plugin, *row.setting, -1) != value;
            next = OtherPlugins::NextValue(*row.plugin, *row.setting, 1) != value;
        }
        if (previous)
            entries.texts.push_back(current + " ");
        entries.texts.push_back(current);
        if (next)
            entries.texts.push_back(" " + current);
        entries.current = previous ? 1 : 0;
        return entries;
    }

    std::vector<SwitchEntries> switches(Slots);    // what each slot's switch shows
    bool filling = false;

    // A row with a value the switch shows and changes; the others open or act on accept
    bool HasSwitch(const RWGTAMenu::Row& row)
    {
        return row.kind == RWGTAMenu::RowKind::Setting || row.kind == RWGTAMenu::RowKind::Preset;
    }

    const RWGTAMenu::Row* RowAt(int slot)
    {
        return slot >= 0 && size_t(slot) < shown.size() ? shown[slot] : nullptr;
    }

    std::string PageTitle()
    {
        auto& pages = model.Pages();
        if (page == RWGTAMenu::Model::RootPage || page >= pages.size())
            return model.Text("menu.plugins");
        return pages[page].title;
    }

    std::string updateNotice;

    void SetHelp(const Context& ctx)
    {
        std::string help;
        if (auto row = RowAt(focusSlot))
        {
            if (row->kind == RWGTAMenu::RowKind::Plugin && row->plugin && row->plugin->module == ThisModule() &&
                !updateNotice.empty() && FixSettings().Bool("MAIN.CheckForUpdates"))
                help = updateNotice;
            else
                help = model.Help(*row);
        }
        if (help.empty() && model.RestartRequired())
            help = model.Text("menu.restartwarning");
        const uint32_t id = Fresh(HelpText, Wide(help));
        Widget line(ctx, "textHelp");
        if (line)
            game.setTextId(&line, id);
    }

    // Shows the page: each row in its slot of the list, the rest hidden; select: the row to put the focus on
    void Fill(const Context& ctx, int select)
    {
        // The switches report the entries the page puts into them as changes: those aren't the player's
        filling = true;
        shown = model.ListRows(page, false);

        const uint32_t titleId = Fresh(TitleText, Wide(PageTitle()));
        if (Widget title(ctx, "textTitle"); title)
            game.setTextId(&title, titleId);

        for (int slot = 0; slot < Slots; ++slot)
        {
            auto row = RowAt(slot);
            Widget box(ctx, Name("GB", slot));
            if (box)
                game.setVisible(&box, row != nullptr);
            const bool value = row && HasSwitch(*row);
            Widget label(ctx, Name("btnLabel", slot));
            Widget option(ctx, Name("switch", slot));
            Widget open(ctx, Name("btnOpen", slot));
            if (!label || !option || !open)
                continue;
            // Only the shown element of a row takes the focus
            game.setVisible(&label, value);
            game.setVisible(&option, value);
            game.setVisible(&open, row && !value);
            if (!row)
                continue;
            auto text = model.Label(*row);
            if (value)
            {
                game.setTextId(&label, Fresh(LabelText(slot), Wide(text)));
                // The switch's entries: every value the setting steps through, as the game's switches list theirs,
                // so it moves, stops at the ends and greys an arrow there on its own
                auto entries = ListEntries(*row);
                auto& shownEntries = switches[slot];
                if (shownEntries.row != row || shownEntries.texts != entries.texts || shownEntries.current != entries.current)
                {
                    auto& turn = turns[ItemText(slot, 0)];
                    turn ^= 1;
                    game.clearItems(&option, 1);
                    for (int i = 0; i < int(entries.texts.size()); ++i)
                    {
                        const uint32_t id = ItemText(slot, turn) + i;
                        texts[id] = Wide(entries.texts[i]);
                        game.addItem(&option, id);
                        Handle item;
                        game.handleCtor(&item, game.itemId(&option, i));
                        game.alignItem(&item, 2, 2);
                        game.handleDtor(&item);
                    }
                    game.selectItem(&option, entries.current, 0);
                    shownEntries = std::move(entries);
                    shownEntries.row = row;
                }
                game.enable(&option, model.Enabled(*row, pause));
            }
            else
            {
                auto state = model.Value(*row);
                if (!state.empty())
                    text += "   " + state;
                game.setTextId(&open, Fresh(LabelText(slot), Wide(text)));
            }
        }

        if (select >= 0 && !shown.empty())
        {
            select = std::min<int>(select, int(shown.size()) - 1);
            auto& window = model.Window(page);
            window.Select(size_t(select));
            const bool value = HasSwitch(*shown[select]);
            Widget target(ctx, Name(value ? "switch" : "btnOpen", select));
            if (target)
                game.select(&target, 1, 0);
            focusSlot = select;
        }
        filling = false;
        SetHelp(ctx);
    }

    int SelectedSlot()
    {
        auto& window = model.Window(page);
        return window.Count() ? int(window.Selected()) : 0;
    }

    void Open(const Context& ctx, bool paused)
    {
        model.OpenMenu(ThisModule(), Language(), Slots);
        page = RWGTAMenu::Model::RootPage;
        pause = paused;
        focusSlot = -1;
        switches.assign(Slots, {});
        Fill(ctx, 0);
    }

    void Use(const Context& ctx, int slot)
    {
        if (slot < 0)
            slot = focusSlot;
        auto row = RowAt(slot);
        if (!row)
            return;
        if (RWGTAMenu::Model::Opens(*row))
        {
            const auto target = model.Enter(*row);
            if (target == SIZE_MAX)
                return;
            model.Window(page).Select(size_t(slot));
            page = target;
            Fill(ctx, 0);
            return;
        }
        if (row->kind == RWGTAMenu::RowKind::Setting)
            return;     // a switch changes with left and right, as the game's
        model.Change(*row, 0, pause);
        Fill(ctx, slot);
    }

    void Change(const Context& ctx, int slot)
    {
        if (filling)
            return;
        auto row = RowAt(slot);
        if (!row)
            return;
        Widget option(ctx, Name("switch", slot));
        if (!option)
            return;
        const int index = game.selectedItem(&option);
        auto& entries = switches[slot];
        if (index == entries.current || index < 0)
            return;
        const RWGTAMenu::Row* changed = row;
        const int direction = index < entries.current ? -1 : 1;
        entries.current = index;
        model.Change(*changed, direction, pause);
        // Rows may hide or show: the selection stays on this row
        auto rows = model.ListRows(page, false);
        int keep = slot;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (rows[i] == changed)
                keep = int(i);
        }
        Fill(ctx, keep);
    }

    void Back(const Context& ctx)
    {
        const auto parent = model.Back(page);
        if (parent == SIZE_MAX)
            return;
        page = parent;
        Fill(ctx, SelectedSlot());
    }

    // The commands the screen's actions run
    enum class Kind { Open, Close, Fill, Focus, Use, Change, Back, Root };

    struct Command
    {
        void** vtable;
        int32_t refs;
        Kind kind;
    };

    void* __fastcall CommandDtor(Command* command, uint8_t)
    {
        return command;
    }

    bool __fastcall CommandExecute(Command* command, uint64_t* raw)
    {
        std::lock_guard guard(lock);
        Context ctx{ raw };
        // A value changed from outside (the editor, a preset): the page shows it
        if (model.IsOpen() && command->kind == Kind::Focus && RWGTAMenu::Model::Changed().exchange(false))
            Fill(ctx, -1);
        switch (command->kind)
        {
            case Kind::Open:
                Open(ctx, ctx.Int() != 0);
                return true;
            case Kind::Close:
                model.Close();
                shown.clear();
                return true;
            case Kind::Fill:
                if (model.IsOpen())
                    Fill(ctx, SelectedSlot());
                return true;
            case Kind::Focus:
            {
                focusSlot = ctx.Int();
                if (RowAt(focusSlot))
                    model.Window(page).Select(size_t(focusSlot));
                SetHelp(ctx);
                return true;
            }
            case Kind::Use:
                Use(ctx, ctx.Int());
                return true;
            case Kind::Change:
                Change(ctx, ctx.Int());
                return true;
            case Kind::Back:
                Back(ctx);
                return true;
            case Kind::Root:
                return page == RWGTAMenu::Model::RootPage || model.Parent(page) == SIZE_MAX;
        }
        return false;
    }

    void* CommandTable[] = { reinterpret_cast<void*>(&CommandDtor), reinterpret_cast<void*>(&CommandExecute) };

    struct Registered
    {
        uint64_t hash;
        Command command;
    };

    Registered commands[] =
    {
        { Hash("fusionfix.open"), { CommandTable, 1 << 24, Kind::Open } },
        { Hash("fusionfix.close"), { CommandTable, 1 << 24, Kind::Close } },
        { Hash("fusionfix.fill"), { CommandTable, 1 << 24, Kind::Fill } },
        { Hash("fusionfix.focus"), { CommandTable, 1 << 24, Kind::Focus } },
        { Hash("fusionfix.use"), { CommandTable, 1 << 24, Kind::Use } },
        { Hash("fusionfix.change"), { CommandTable, 1 << 24, Kind::Change } },
        { Hash("fusionfix.back"), { CommandTable, 1 << 24, Kind::Back } },
        { Hash("fusionfix.root"), { CommandTable, 1 << 24, Kind::Root } },
    };

    // An action's command by the hash of its name
    SafetyHookInline createCommandHook{};
    void** __fastcall CreateCommand(void** out, const uint64_t* hash)
    {
        for (auto& entry : commands)
        {
            if (entry.hash == *hash)
            {
                *out = &entry.command;
                ++entry.command.refs;
                return out;
            }
        }
        return createCommandHook.unsafe_fastcall<void**>(out, hash);
    }

    // The game's text by id: a counted UTF-16 string
    SafetyHookInline textHook{};
    void** __fastcall Text(void* database, void** out, uint32_t id)
    {
        if (id >= TextBase && id < TextEnd)
        {
            std::wstring text;
            {
                std::lock_guard guard(lock);
                if (id == PluginsText)
                    text = Wide(model.Text("menu.plugins"));
                else if (auto it = texts.find(id); it != texts.end())
                    text = it->second;
            }
            const uint32_t length = uint32_t(text.size());
            const uint32_t bytes = length * 2 + 2;
            auto string = static_cast<uint8_t*>(game.alloc(bytes + 16));
            *reinterpret_cast<uint32_t*>(string) = 1;
            *reinterpret_cast<uint32_t*>(string + 4) = length;
            *reinterpret_cast<uint32_t*>(string + 8) = bytes;
            string[12] = 1;
            std::memcpy(string + 16, text.c_str(), bytes);
            *out = string;
            return out;
        }
        return textHook.unsafe_fastcall<void**>(database, out, id);
    }
}

namespace M2Files
{
    using Bxml::Node;

    constexpr std::string_view ConfigGui = "/config/gui/";

    std::string Text(std::string_view prefix, int value)
    {
        return std::string(prefix) + std::to_string(value);
    }

    std::string Number(float value)
    {
        char text[32];
        sprintf_s(text, "%.4f", value);
        return text;
    }

    // Options: Plugins after Audio, in the game's style
    void EditOptionsLayout(Node& root)
    {
        auto list = root.Widget("listboxOptions");
        if (!list)
            return;
        auto items = list->Child("items");
        if (!items)
            return;
        auto& entries = items->children;
        auto audio = std::find_if(entries.begin(), entries.end(), [](Node& n) { auto name = n.Attr("name"); return name && *name == "btnAudio"; });
        if (audio == entries.end())
            return;
        Node entry = *audio;
        entry.SetAttr("name", "btnPlugins");
        auto at = audio - entries.begin();
        float y = 0.0f;
        if (auto position = entry.Property("position"))
            y = std::stof(*position->Attr("y")) + 0.0620f;
        if (auto text = entry.Property("text"))
            text->SetAttr("textid", std::to_string(M2Menu::PluginsText));
        if (auto common = entry.Property("commondata"))
            common->SetAttr("tabIndex", "7");
        if (auto position = entry.Property("position"))
            position->SetAttr("y", Number(y));
        // The entries below move down a row
        for (auto it = entries.begin() + at + 1; it != entries.end(); ++it)
        {
            if (auto position = it->Property("position"))
                position->SetAttr("y", Number(std::stof(*position->Attr("y")) + 0.0620f));
        }
        entries.insert(entries.begin() + at + 1, std::move(entry));
    }

    void EditOptionsScreen(Node& root)
    {
        auto config = root.Child("config");
        auto widgets = config ? config->Child("widgets") : nullptr;
        if (!widgets)
            return;
        Node widget("widget", {}, { { "name", "btnPlugins" } });
        auto& events = widget.Add(Node("events"));
        events.Add(Node("use", "Plugins", { { "action", "screen.activate" }, { "operation", "replace" } }));
        events.Add(Node("cursor-over", "btnPlugins", { { "action", "container.selectItem" }, { "widget", "listboxOptions" } }));
        auto& list = widgets->children;
        auto audio = std::find_if(list.begin(), list.end(), [](Node& n) { auto name = n.Attr("name"); return name && *name == "btnAudio"; });
        list.insert(audio == list.end() ? list.end() : audio + 1, std::move(widget));
    }

    void EditDaemon(Node& root, std::string_view folder)
    {
        auto config = root.Child("config");
        auto screens = config ? config->Child("screens") : nullptr;
        if (!screens)
            return;
        screens->Add(Node("screen", {}, { { "name", "Plugins" }, { "source", std::string(folder) + "/Plugins" } }));
    }

    // The page's layout: the Video options layout with a row per slot (label and switch, or a label that opens), the
    // title and a help line under the list
    Node PluginsLayout(const Node& video)
    {
        Node root = video;
        auto layout = root.children.empty() ? nullptr : &root.children[0];
        if (!layout)
            return root;
        layout->SetAttr("name", "layoutPlugins");
        auto children = layout->Child("children");
        auto list = root.Widget("listboxVideoOptions");
        if (!children || !list)
            return root;
        list->SetAttr("name", "listboxPlugins");
        auto items = list->Child("items");
        if (!items || items->children.empty())
            return root;
        const Node rowTemplate = items->children[0];
        items->children.clear();
        for (int slot = 0; slot < M2Menu::Slots; ++slot)
        {
            Node row = rowTemplate;
            row.SetAttr("name", Text("GB", slot));
            if (auto position = row.Property("position"))
                position->SetAttr("y", Number(0.05f * slot));
            auto rowChildren = row.Child("children");
            if (!rowChildren || rowChildren->children.size() < 2)
                return root;
            Node label = rowChildren->children[0];
            Node option = rowChildren->children[1];
            label.SetAttr("name", Text("btnLabel", slot));
            if (auto text = label.Property("text"))
                text->SetAttr("textid", "0");
            if (auto tooltip = label.Property("tooltip"))
                tooltip->SetAttr("textId", "0");
            option.SetAttr("name", Text("switch", slot));
            if (auto tooltip = option.Property("tooltip"))
                tooltip->SetAttr("textId", "0");
            if (auto common = option.Property("commondata"))
                common->SetAttr("tabIndex", std::to_string(2 + slot * 2));
            Node open = label;
            open.SetAttr("name", Text("btnOpen", slot));
            if (auto common = open.Property("commondata"))
            {
                common->SetAttr("tabIndex", std::to_string(3 + slot * 2));
                common->SetAttr("visible", "false");
            }
            rowChildren->children = { std::move(label), std::move(option), std::move(open) };
            items->children.push_back(std::move(row));
        }

        // Accept says Select, as on the Options list
        if (auto accept = root.Widget("btnAccept"))
        {
            if (auto text = accept->Property("text"))
                text->SetAttr("textid", "59010009");
        }

        // The preview picture of the video options goes; so does Reset to defaults (each plugin has its own row)
        auto& top = children->children;
        std::erase_if(top, [](Node& n)
        {
            auto name = n.Attr("name");
            return name && (*name == "image" || *name == "frame" || *name == "dockpanelX");
        });

        // The title: the page's name
        if (auto title = root.Widget("Video"))
        {
            title->SetAttr("name", "textTitle");
            if (auto text = title->Property("text"))
                text->SetAttr("textid", std::to_string(M2Menu::TitleText));
            // As wide as the Game Settings title, which fits a longer name
            if (auto size = title->Property("size"))
                size->SetAttr("x", "0.2120");

            // The help line: the game's description line (Futura, centred) between the frame and the buttons
            Node help = *title;
            help.SetAttr("name", "textHelp");
            if (auto text = help.Property("text"))
                text->SetAttr("textid", std::to_string(M2Menu::HelpText));
            if (auto skin = help.Property("skin"))
                skin->SetAttr("skin", "statictext.textItem");
            if (auto format = help.Property("textformat"))
            {
                format->SetAttr("font", "Futura");
                format->SetAttr("size", "0.0330");
                format->SetAttr("capital", "false");
                format->SetAttr("horizalign", "32");
                format->SetAttr("vertalign", "1024");
                format->SetAttr("adaptsize", "false");
            }
            if (auto position = help.Property("position"))
            {
                position->SetAttr("x", "0.5000");
                position->SetAttr("y", "0.7950");
                position->SetAttr("xOrigin", "0.5000");
            }
            if (auto size = help.Property("size"))
            {
                size->SetAttr("x", "0.8490");
                size->SetAttr("y", "0.0436");
            }
            top.push_back(std::move(help));
        }
        return root;
    }

    // The page's screen: its settings and the actions of its rows
    Node PluginsScreen(bool paused)
    {
        Node root;
        auto& config = root.Add(Node("config"));
        auto& settings = config.Add(Node("settings"));
        settings.Add(Node("definition", "\\sPlugins"));
        settings.Add(Node("fade-in", "\\f0", { { "type", "blend" } }));
        settings.Add(Node("fade-out", "\\f0", { { "type", "blend" } }));
        settings.Add(Node("input", "true"));
        settings.Add(Node("focus", "btnOpen0"));
        settings.Add(Node("remember-focus", "false"));

        auto back = [](Node& event)
        {
            event.attrs.push_back({ Bxml::Str{ 4, "condition" }, Bxml::Str{ 4, "fusionfix.root" } });
            event.Add(Node("true", {}, { { "action", "screen.back" } }));
            event.Add(Node("false", {}, { { "action", "fusionfix.back" } }));
        };
        auto& events = config.Add(Node("events"));
        back(events.Add(Node("cancel", {}, { { "action", "if" } })));
        events.Add(Node("activate", paused ? "\\i1" : "\\i0", { { "action", "fusionfix.open" } }));
        events.Add(Node("deactivate", {}, { { "action", "fusionfix.close" } }));
        events.Add(Node("refresh", {}, { { "action", "fusionfix.fill" } }));
        events.Add(Node("finish", {}, { { "action", "screen.back" } }));

        auto& widgets = config.Add(Node("widgets"));
        for (int slot = 0; slot < M2Menu::Slots; ++slot)
        {
            const auto index = Text("\\i", slot);
            const auto box = Text("GB", slot);
            const auto label = Text("btnLabel", slot);
            const auto option = Text("switch", slot);
            const auto open = Text("btnOpen", slot);

            auto& labelEvents = widgets.Add(Node("widget", {}, { { "name", label } })).Add(Node("events"));
            labelEvents.Add(Node("cursor-over", {}, { { "action", "widget.select" }, { "widget", option } }));
            labelEvents.Add(Node("select", box, { { "action", "container.scrollToItem" }, { "widget", "listboxPlugins" } }));

            auto& optionEvents = widgets.Add(Node("widget", {}, { { "name", option } })).Add(Node("events"));
            optionEvents.Add(Node("activate", {}, { { "action", "widget.animation" }, { "operation", "switch.arrows" }, { "fade-out", "true" }, { "time", "\\f0" }, { "activate", "true" } }));
            optionEvents.Add(Node("select", {}, { { "action", "widget.animation" }, { "operation", "switch.arrows" }, { "fade-in", "true" }, { "time", "\\f1.5" } }));
            optionEvents.Add(Node("deselect", {}, { { "action", "widget.animation" }, { "operation", "switch.arrows" }, { "fade-out", "true" }, { "time", "\\f0" } }));
            optionEvents.Add(Node("cursor-over", {}, { { "action", "widget.select" } }));
            optionEvents.Add(Node("select", "true", { { "action", "widget.setSelected" }, { "widget", label } }));
            optionEvents.Add(Node("deselect", "false", { { "action", "widget.setSelected" }, { "widget", label } }));
            optionEvents.Add(Node("select", index, { { "action", "fusionfix.focus" } }));
            optionEvents.Add(Node("itemChanged", index, { { "action", "fusionfix.change" } }));
            optionEvents.Add(Node("use", index, { { "action", "fusionfix.use" } }));

            auto& openEvents = widgets.Add(Node("widget", {}, { { "name", open } })).Add(Node("events"));
            openEvents.Add(Node("cursor-over", {}, { { "action", "widget.select" } }));
            openEvents.Add(Node("select", box, { { "action", "container.scrollToItem" }, { "widget", "listboxPlugins" } }));
            openEvents.Add(Node("select", index, { { "action", "fusionfix.focus" } }));
            openEvents.Add(Node("select", "\\u107", { { "action", "menu.visibility" }, { "widget", "imgA" } }));
            openEvents.Add(Node("select", "\\u107", { { "action", "menu.visibility" }, { "widget", "btnAccept" } }));
            openEvents.Add(Node("deselect", "\\u106", { { "action", "menu.visibility" }, { "widget", "imgA" } }));
            openEvents.Add(Node("deselect", "\\u106", { { "action", "menu.visibility" }, { "widget", "btnAccept" } }));
            openEvents.Add(Node("use", index, { { "action", "fusionfix.use" } }));
        }
        widgets.Add(Node("widget", {}, { { "name", "listboxPlugins" } }));
        back(widgets.Add(Node("widget", {}, { { "name", "btnBack" } })).Add(Node("events")).Add(Node("use", {}, { { "action", "if" } })));
        widgets.Add(Node("widget", {}, { { "name", "imgA" } })).Add(Node("events")).Add(Node("activate", "\\u106", { { "action", "menu.visibility" } }));
        auto& acceptEvents = widgets.Add(Node("widget", {}, { { "name", "btnAccept" } })).Add(Node("events"));
        acceptEvents.Add(Node("activate", "\\u106", { { "action", "menu.visibility" } }));
        acceptEvents.Add(Node("use", "\\i-1", { { "action", "fusionfix.use" } }));
        return root;
    }

    // The resources of the game's GUI archives the page changes, and the ones it adds after a resource it follows
    enum class Edit { None, OptionsLayout, OptionsScreen, MainDaemon, GameDaemon, VideoLayout, MainVideoScreen, GameVideoScreen };

    Edit EditOf(std::string_view name)
    {
        if (!name.starts_with(ConfigGui))
            return Edit::None;
        name.remove_prefix(ConfigGui.size());
        if (name == "ScreenLayouts/Options" || name == "ScreenLayouts/OptionsGameMenu")
            return Edit::OptionsLayout;
        if (name == "Screens/MainMenu/Options" || name == "Screens/GameMenu/Options")
            return Edit::OptionsScreen;
        if (name == "Daemons/MainMenu")
            return Edit::MainDaemon;
        if (name == "Daemons/GameMenu")
            return Edit::GameDaemon;
        if (name == "ScreenLayouts/VideoOptions")
            return Edit::VideoLayout;
        if (name == "Screens/MainMenu/VideoOptions")
            return Edit::MainVideoScreen;
        if (name == "Screens/GameMenu/VideoOptions")
            return Edit::GameVideoScreen;
        return Edit::None;
    }

    // A stream over memory, for the game's reader (it only reads)
    struct MemoryStream
    {
        void** vtable;
        const uint8_t* data;
        size_t size;
        size_t at;
    };

    uint32_t __fastcall StreamRead(MemoryStream* stream, void* buffer, uint64_t size, uint64_t)
    {
        if (stream->at + size > stream->size)
            return 1;
        std::memcpy(buffer, stream->data + stream->at, size);
        stream->at += size;
        return 0;
    }

    uint32_t __fastcall StreamFail(MemoryStream*)
    {
        return 1;
    }

    void* StreamTable[] =
    {
        reinterpret_cast<void*>(&StreamFail), reinterpret_cast<void*>(&StreamFail), reinterpret_cast<void*>(&StreamRead),
        reinterpret_cast<void*>(&StreamFail), reinterpret_cast<void*>(&StreamFail), reinterpret_cast<void*>(&StreamFail),
        reinterpret_cast<void*>(&StreamFail), reinterpret_cast<void*>(&StreamFail),
    };

    struct Added
    {
        std::string name;
        std::vector<uint8_t> file;
    };

    thread_local std::vector<uint8_t> edited;
    thread_local MemoryStream editedStream{ StreamTable };
    thread_local std::vector<Added> added;

    // The resource reader, before it reads an XML file of a resource: the files the page changes are read here and
    // given to it changed
    void ReadFile(SafetyHookContext& ctx)
    {
        // The resource's name, read into the reader's frame just before
        auto name = reinterpret_cast<const char*>(ctx.rbp - 0x40);
        const auto edit = EditOf(name);
        if (edit == Edit::None)
            return;
        auto source = reinterpret_cast<uint8_t*>(ctx.rdx);
        auto read = [source](uint8_t* buffer, size_t size)
        {
            return reinterpret_cast<uint32_t (__fastcall*)(void*, void*, uint64_t, uint64_t)>((*reinterpret_cast<void***>(source))[2])(source, buffer, size, 0) == 0;
        };
        std::vector<uint8_t> original;
        if (!Bxml::Load(read, original))
        {
            // A file the reader would reject: it gets the bytes as they are
            edited = std::move(original);
            editedStream = MemoryStream{ StreamTable, edited.data(), edited.size(), 0 };
            ctx.rdx = reinterpret_cast<uintptr_t>(&editedStream);
            return;
        }
        Node root = Bxml::Parse(original);
        switch (edit)
        {
            case Edit::OptionsLayout: EditOptionsLayout(root); break;
            case Edit::OptionsScreen: EditOptionsScreen(root); break;
            case Edit::MainDaemon: EditDaemon(root, "MainMenu"); break;
            case Edit::GameDaemon: EditDaemon(root, "GameMenu"); break;
            case Edit::VideoLayout: added.push_back({ "/config/gui/ScreenLayouts/Plugins", Bxml::Write(PluginsLayout(root)) }); break;
            case Edit::MainVideoScreen: added.push_back({ "/config/gui/Screens/MainMenu/Plugins", Bxml::Write(PluginsScreen(false)) }); break;
            case Edit::GameVideoScreen: added.push_back({ "/config/gui/Screens/GameMenu/Plugins", Bxml::Write(PluginsScreen(true)) }); break;
            default: break;
        }
        edited = Bxml::Write(root);
        editedStream = MemoryStream{ StreamTable, edited.data(), edited.size(), 0 };
        ctx.rdx = reinterpret_cast<uintptr_t>(&editedStream);
    }

    // An XML resource of a GUI archive: after the one the page follows, the page's own one is read the same way
    SafetyHookInline loadHook{};
    uint32_t* __fastcall Load(void* loader, uint32_t* result, void* stream, uint8_t* version)
    {
        auto out = loadHook.unsafe_fastcall<uint32_t*>(loader, result, stream, version);
        while (!added.empty())
        {
            auto entry = std::move(added.back());
            added.pop_back();
            const uint16_t format = *reinterpret_cast<uint16_t*>(version + 16);
            std::vector<uint8_t> record;
            auto string = [&](std::string_view text)
            {
                const uint32_t length = uint32_t(text.size());
                record.insert(record.end(), reinterpret_cast<const uint8_t*>(&length), reinterpret_cast<const uint8_t*>(&length) + 4);
                record.insert(record.end(), text.begin(), text.end());
            };
            string("UnknownTargetSystem");
            if (format >= 3)
                record.push_back(1);
            string(entry.name);
            if (format >= 2)
                record.push_back(0);
            record.insert(record.end(), entry.file.begin(), entry.file.end());
            MemoryStream extra{ StreamTable, record.data(), record.size(), 0 };
            uint32_t status = 0;
            loadHook.unsafe_fastcall<uint32_t*>(loader, &status, &extra, version);
        }
        return out;
    }
}

export namespace M2Menu
{
    // Every pass of the game's message loop
    void Frame()
    {
        RWGTA::UpdateCheck::Tick();
    }

    void InitUpdates()
    {
        RWGTA::UpdateCheck::Config updates;
        updates.pluginId = "Mafia2DefinitiveEdition.FusionFix";
        updates.fileVersion = rsc_FileVersion;
        updates.settings = &FixSettings();
        updates.show = [](const std::wstring& notice)
        {
            std::lock_guard guard(lock);
            updateNotice = asi_settings::text::Narrow(notice);
        };
        RWGTA::UpdateCheck::Init(std::move(updates));
        ProcessExit::Install([]() { RWGTA::UpdateCheck::OnExit(); });
    }

    void Init()
    {
        InitUpdates();
        using namespace M2Files;
        // The XML resource reader of the GUI archives and its call of the binary file reader
        auto pattern = hook::pattern("48 89 5C 24 08 48 89 74 24 10 55 57 41 55 41 56 41 57 48 8D AC 24 30 FC FF FF");
        auto load = pattern.get_first<uint8_t>();
        loadHook = safetyhook::create_inline(load, M2Files::Load);
        pattern = hook::pattern("48 8B D6 48 8B CB E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? B9 20 00 00 00");
        static auto readHook = safetyhook::create_mid(pattern.get_first(6), ReadFile);

        // An action's command by name
        pattern = hook::pattern("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9 E8 ? ? ? ? 4C 8B 08 49 8B C9 4D 8B C1 49 8B 41 08 80 78 19 00 75 23");
        createCommandHook = safetyhook::create_inline(pattern.get_first(), CreateCommand);

        // The text lookup by id; its allocator
        pattern = hook::pattern("48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B F2 41 8B F8");
        auto text = pattern.get_first<uint8_t>();
        game.alloc = reinterpret_cast<decltype(game.alloc)>(injector::GetBranchDestination(text + 221).as_int());
        textHook = safetyhook::create_inline(text, M2Menu::Text);

        auto from = [](std::string_view pattern, ptrdiff_t offset)
        {
            return reinterpret_cast<void*>(injector::GetBranchDestination(hook::pattern(pattern).get_first<uint8_t>(offset)).as_int());
        };
        auto set = [](auto& field, void* address) { field = reinterpret_cast<std::remove_reference_t<decltype(field)>>(address); };

        // Filling a switch of the Game settings
        constexpr std::string_view fill = "40 55 48 83 EC 60 49 8B C0 49 8B E9 44 8B C2";
        set(game.findWidget, from(fill, 21));
        set(game.handleCtor, from(fill, 33));
        set(game.valid, from(fill, 43));
        set(game.addItem, from(fill, 183));
        set(game.itemId, from(fill, 195));
        set(game.alignItem, from(fill, 225));
        set(game.handleDtor, from(fill, 235));
        set(game.selectItem, from(fill, 283));
        // The widget an action names
        set(game.layoutOf, from("48 89 5C 24 08 55 56 57 48 83 EC 20 48 8B F2", 124));
        // container.selectItem
        set(game.readInt, from("40 53 48 81 EC 80 00 00 00 48 8B DA 4C 8B C2", 158));
        // widget.setvisibility, widget.select, widget.enable, widget.textID, widget.ContainerClear
        set(game.setVisible, from("40 53 48 83 EC 40 48 8B DA 4C 8B C2 48 8D 54 24 20 E8 ? ? ? ? 48 8D 4C 24 20 E8 ? ? ? ? 84 C0 75 15 32 DB 48 8D 4C 24 20 E8 ? ? ? ? 0F B6 C3 48 83 C4 40 5B C3 48 8D 4B 08 48 8D 54 24 60", 81));
        set(game.select, from("40 53 48 83 EC 40 4C 8B C2 48 8D 54 24 20 E8 ? ? ? ? 48 8D 4C 24 20 E8 ? ? ? ? 84 C0 75 15 32 DB 48 8D 4C 24 20 E8 ? ? ? ? 0F B6 C3 48 83 C4 40 5B C3 45 33 C0", 64));
        set(game.enable, from("40 53 48 83 EC 60 48 8B DA 4C 8B C2 48 8D 54 24 38", 259));
        set(game.setTextId, from("40 53 48 83 EC 40 48 8B DA 4C 8B C2 48 8D 54 24 20 E8 ? ? ? ? 48 8D 4C 24 20 E8 ? ? ? ? 84 C0 74 3D", 71));
        set(game.clearItems, from("48 89 5C 24 08 57 48 83 EC 40 48 8B DA 48 8B F9 48 83 C2 60", 73));
        // widget.gameValueChanged
        set(game.selectedItem, from("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 70 48 8B F2 4C 8B C2", 69));
    }
}
