#pragma once
#include "../Shared/RWGTA/FixMenu.hpp"

namespace MercMenu
{
    // The PC movie interface passes 16-byte AS2 values with the payload at +8.
    struct Value
    {
        int type = 0;
        int pad = 0;
        union
        {
            double number = 0;
            const char* text;
        };

        Value() = default;
        Value(double n) : type(3), number(n) {}
        Value(const char* s) : type(4), text(s) {}
    };
    static_assert(sizeof(Value) == 16);

    struct Movie
    {
        void* object;

        template<class R, class... A>
        R Call(int slot, A... args)
        {
            return reinterpret_cast<R(__thiscall*)(void*, A...)>((*static_cast<void***>(object))[slot])(object, args...);
        }

        Value Get(const char* path)
        {
            Value value;
            Call<bool>(12, &value, path);
            return value;
        }

        Value Get(const std::string& path)
        {
            return Get(path.c_str());
        }

        void Set(const std::string& path, const Value& value)
        {
            Call<bool>(11, path.c_str(), &value, 0);
        }

        bool Invoke(const std::string& path, std::initializer_list<Value> args = {})
        {
            return Call<bool>(18, path.c_str(), static_cast<Value*>(nullptr), args.begin(), int(args.size()));
        }
    };

    inline RWGTAMenu::Model model;
    inline std::atomic<int> wheel;
    inline const int* gameLanguage;

    inline uintptr_t footerWidget;
    inline bool pausedFooter;
    inline std::wstring footer;
    inline const int* acceptKey;
    inline std::wstring warning;

    std::wstring Wide(const std::string& value)
    {
        std::wstring text(value.size(), L'\0');
        text.resize(MultiByteToWideChar(CP_UTF8, 0, value.data(), int(value.size()), text.data(), int(text.size())));
        return text;
    }

    void OpenModel()
    {
        static constexpr const char* languages[] = { "en", "es", "it", "fr", "de" };
        const auto index = unsigned(*gameLanguage);
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&model), &module);
        model.OpenPlugins(module, index < std::size(languages) ? languages[index] : "en", 6, {}, true);
        footer = *acceptKey == 8 ? L"\uE001 " : L"\uE000 ";
        footer += Wide(model.Text("menu.select"));
        footer += *acceptKey == 8 ? L"    \uE000 " : L"    \uE001 ";
        footer += Wide(model.Text("menu.back"));
    }

    struct List
    {
        int plugin = -1;
        int selected = 0;
        int first = 0;
        std::vector<const RWGTAMenu::Row*> rows;

        int Count() const
        {
            return int(plugin < 0 ? model.Pages().size() : rows.size());
        }

        void Focus(int index, int slots)
        {
            selected = std::clamp(index, 0, std::max(0, Count() - 1));
            first = std::clamp(first, std::max(0, selected - slots + 1), selected);
            first = std::min(first, std::max(0, Count() - slots));
        }

        void Change(int direction, bool pause, int slots)
        {
            if (selected >= Count())
                return;
            if (plugin < 0)
            {
                plugin = selected;
                first = selected = 0;
                model.PageShown(plugin);
            }
            else
                model.Change(*rows[selected], direction, pause);
            rows = model.VisibleRows(plugin);
            Focus(selected, slots);
        }

        std::string Label(int index) const
        {
            if (plugin < 0)
                return model.Pages()[index].title;
            const auto& row = *rows[index];
            auto label = model.Label(row);
            const auto value = model.Value(row);
            if (!value.empty())
                label += "   < " + value + " >";
            return label;
        }

        std::string Help() const
        {
            if (plugin < 0 || selected >= Count())
                return model.Text("menu.pluginshelp");
            const auto& row = *rows[selected];
            return model.Help(row);
        }
    };

    inline std::atomic<bool> active;

    struct Options
    {
        Movie movie{};
        bool pause = false;
        bool focused = false;
        bool open = false;
        bool pressed = false;
        int previous = -1;
        bool overBack = false;
        double mouseX = 0;
        double mouseY = 0;
        List list;
        std::string base;
        std::string entry;
        std::vector<std::string> buttons;
        std::vector<std::string> items;

        int Slots() const { return int(items.size()) - 1; }

        void Highlight(const std::string& path, bool over)
        {
            movie.Invoke(path + ".gotoAndPlay", { over ? "_over" : "_out" });
        }

        void ScrollSound()
        {
            movie.Invoke(pause ? "_root.soundScroll" : "_root.soundClick");
        }

        void Reset()
        {
            if (movie.object)
            {
                active = false;
                footerWidget = 0;
                wheel = 0;
                model.Close();
                *this = {};
            }
        }

        void Help(const std::string& text)
        {
            if (pause)
            {
                PauseHelp(text);
                return;
            }
            const std::string bar = "_root.helpbar_mc.helpbarInside_mc.helpbarinside_1_mc.helpbar_text_inside_mc";
            movie.Set(bar + "._x", 0.0);
            const auto field = bar + ".helpbar_txt";
            movie.Set(field + "._xscale", 100.0);
            movie.Set(field + ".text", text.c_str());
            const double width = movie.Get(field + ".textWidth").number;
            if (width > 800)
                movie.Set(field + "._xscale", 80000.0 / width);
        }

        void Draw()
        {
            const int selected = overBack ? Slots() : list.selected - list.first;
            if (previous != selected && (selected == Slots() || previous == Slots()))
                Highlight(items.back(), overBack);
            for (int i = 0; i < Slots(); ++i)
            {
                const int index = list.first + i;
                const auto& item = items[i];
                const bool show = index < list.Count();
                movie.Set(item + "._visible", double(show));
                if ((i == selected) != (i == previous) || previous < 0)
                    Highlight(item, i == selected);
                if (!show)
                    continue;
                const bool enabled = list.plugin < 0 || model.Enabled(*list.rows[index], pause);
                movie.Set(item + "._alpha", enabled ? 100.0 : 50.0);
                Label(item, list.Label(index));
            }
            previous = selected;
            Label(items.back(), model.Text("menu.back"));
            std::string help;
            if (list.Count() > Slots())
                help = std::to_string(list.selected + 1) + "/" + std::to_string(list.Count()) + "   ";
            warning = model.RestartRequired() ? Wide(model.Text("menu.restartwarning")) : std::wstring{};
            Help(overBack ? model.Text("menu.back") : help + list.Help());
        }

        void Back()
        {
            movie.Invoke("_root.soundCancel");
            overBack = false;
            Highlight(items.back(), false);
            if (list.plugin >= 0)
            {
                int plugin = list.plugin;
                list = {};
                list.Focus(plugin, Slots());
                Draw();
            }
            else
                Show(false);
        }

        void Input(int key)
        {
            if (key == 7 || key == 8 || (overBack && key == 6))
            {
                Back();
                return;
            }
            if (overBack)
            {
                overBack = false;
                Draw();
            }
            if (key == 1 || key == 2 || key == 11 || key == 12)
            {
                int before = list.selected;
                list.Focus(before + (key == 1 || key == 11 ? -1 : 1), Slots());
                if (before == list.selected)
                    return;
                ScrollSound();
            }
            else
            {
                const int direction = key == 3 || key == 9 ? -1 : key == 4 || key == 10 ? 1 : 0;
                if (key != 6 && (!direction || list.plugin < 0))
                    return;
                list.Change(direction, pause, Slots());
                movie.Invoke("_root.soundSelect");
            }
            Draw();
        }

        void Label(const std::string& path, const std::string& text)
        {
            auto field = path + ".text_mc.text_txt";
            movie.Set(field + ".autoSize", pause ? "left" : "center");
            auto wide = Wide(text);
            CharUpperBuffW(wide.data(), DWORD(wide.size()));
            std::string label(wide.size() * 4, '\0');
            label.resize(WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()), label.data(), int(label.size()), nullptr, nullptr));
            movie.Set(field + ".text", label.c_str());
            const double width = movie.Get(field + ".textWidth").number + 6;
            const double scale = std::min(1.0, (pause ? 280 : 355) / width);
            movie.Set(field + "._xscale", scale * 100);
            if (pause)
                movie.Set(field + "._x", 10.5);
            else
                movie.Set(field + "._x", 4 - width * scale / 2);
        }

        void Show(bool show)
        {
            open = show;
            for (const auto& button : buttons)
                movie.Set(button + "._visible", double(!show));
            movie.Set(entry + "._visible", double(!show));
            for (const auto& item : items)
                movie.Set(item + "._visible", double(show));
            if (show)
            {
                list = {};
                previous = -1;
                movie.Invoke("_root.soundSelect");
                Draw();
            }
            else
                Help(model.Text("menu.pluginshelp"));
        }

        void PauseHelp(const std::string& text)
        {
            const std::string field = "_root.pluginInfo_mc.profileName_txt";
            movie.Set("_root.player_info_mc._visible", 0.0);
            movie.Set("_root.pluginInfo_mc._visible", 1.0);
            movie.Set(field + "._xscale", 100.0);
            movie.Set(field + ".autoSize", "left");
            movie.Set(field + ".text", text.c_str());
            movie.Set(field + "._xscale", std::min(100.0, 69000 / (movie.Get(field + ".textWidth").number + 6)));
        }

        bool Hit(const std::string& path)
        {
            const auto x = movie.Get(path + "._xmouse").number;
            const auto y = movie.Get(path + "._ymouse").number;
            if (pause)
                return x >= 0 && x < 320 && y >= 0 && y < 30;
            return std::abs(x) < 185 && std::abs(y) < 25;
        }

        void Init(Movie view, bool paused)
        {
            movie = view;
            pause = paused;
            OpenModel();
            base = pause ? "_root.buttonHolder_mc." : "_root.master_mc.options_mc.";
            if (pause)
            {
                for (int i = 1; i <= 5; ++i)
                    buttons.push_back(base + "button" + std::to_string(i) + "_mc");
                for (int i = 1; i <= 5; ++i)
                    buttons.push_back(base + "options" + std::to_string(i) + "_mc");
                buttons.push_back(base + "button6_mc");
                movie.Invoke("_root.player_info_mc.duplicateMovieClip", { "pluginInfo_mc", 17010.0 });
                movie.Set("_root.pluginInfo_mc._visible", 0.0);
                for (auto field : { "profileNameTitle_txt", "serverSetting_txt", "player2Title_txt", "player2Name_txt" })
                    movie.Set(std::string("_root.pluginInfo_mc.") + field + "._visible", 0.0);
            }
            else
            {
                for (auto name : { "server_btn", "game_btn", "video_btn", "audio_btn", "loadgame_btn", "LTI_controller_btn", "LTI_back_btn" })
                    buttons.push_back(base + name);
            }

            const auto& sample = buttons[pause ? 6 : 1];
            const auto step = pause ? 30.0 : 50.0;
            const auto y = movie.Get(buttons.back() + "._y").number - (pause ? 25 : 0);

            // Keep the pause menu's animated Resume through Quit rows on their timeline.
            if (pause)
            {
                for (int i = 0; i < 5; ++i)
                {
                    movie.Set(buttons[i + 5] + "._y", y - (5 - i) * 25);
                    movie.Set(buttons[i + 5] + "._yscale", 100.0 * 5 / 6);
                }
            }
            else
                movie.Set(buttons.back() + "._y", y + step);

            entry = base + "plugins_mc";
            movie.Invoke(sample + ".duplicateMovieClip", { "plugins_mc", 17001.0 });
            movie.Set(entry + "._y", y);
            if (pause)
                movie.Set(entry + "._yscale", 100.0 * 5 / 6);
            Label(entry, model.Text("menu.plugins"));
            for (int i = 0; i < 7; ++i)
            {
                const auto name = "plugin" + std::to_string(i) + "_mc";
                movie.Invoke(sample + ".duplicateMovieClip", { name.c_str(), 17002.0 + i });
                const auto& item = items.emplace_back(base + name);
                movie.Set(item + "._visible", 0.0);
                movie.Set(item + "._yscale", 100.0);
                movie.Set(item + "._y", y + (i - 6) * step + (pause ? 25 : 0));
            }
            active = true;
        }

        void Remove()
        {
            if (pause)
            {
                movie.Set("_root.player_info_mc._visible", 1.0);
                movie.Invoke("_root.pluginInfo_mc.removeMovieClip");
            }
            movie.Invoke(entry + ".removeMovieClip");
            for (const auto& item : items)
                movie.Invoke(item + ".removeMovieClip");
            Reset();
        }

        void Focus(bool on)
        {
            if (focused == on)
                return;
            focused = on;
            Highlight(entry, on);
            if (!on && pause)
            {
                movie.Set("_root.player_info_mc._visible", 1.0);
                movie.Set("_root.pluginInfo_mc._visible", 0.0);
            }
            if (on)
            {
                const int index = int(movie.Get("_root.options_btnSelect").number) - 1;
                if (index >= 0 && index < int(buttons.size()))
                    Highlight(buttons[index], false);
                ScrollSound();
                Help(model.Text("menu.pluginshelp"));
            }
        }

        bool Key(int key, int event)
        {
            if (*acceptKey == 8 && (key == 6 || key == 8))
                key = 14 - key;
            if (open)
            {
                if (event == 1 || event == 2)
                    Input(key);
                return true;
            }
            if (event != 1 && event != 2)
                return false;
            const int index = int(movie.Get("_root.options_btnSelect").number);
            const int last = int(buttons.size());
            const bool up = key == 1 || key == 11;
            const bool down = key == 2 || key == 12;
            if (focused)
            {
                if (key == 6)
                {
                    Show(true);
                    return true;
                }
                if (up || down)
                {
                    Focus(false);
                    movie.Set("_root.options_btnSelect", double(up ? last : last - 1));
                }
            }
            else if ((up && index == last) || (down && index == last - 1))
            {
                Focus(true);
                return true;
            }
            return false;
        }

        int ClickKey(const std::string& item)
        {
            if (list.plugin < 0)
                return 6;
            const auto& row = *list.rows[list.selected];
            const auto value = model.Value(row);
            if (value.empty())
                return 6;

            const auto field = item + ".text_mc.text_txt";
            const double x = movie.Get(field + "._xmouse").number;
            const double width = movie.Get(field + ".textWidth").number;
            const auto characters = Wide(value).size();
            const double unit = width / (Wide(model.Label(row)).size() + characters + 7);
            const double arrow = width - unit * (characters + 3);
            if (x >= arrow - 2 * unit && x < arrow + unit)
                return 3;
            if (x > width - 2 * unit)
                return 4;
            return 6;
        }

        void Process(SafetyHookContext& regs)
        {
            if (open && model.Changed().exchange(false))
            {
                if (list.plugin >= 0)
                {
                    list.rows = model.VisibleRows(list.plugin);
                    list.Focus(list.selected, Slots());
                }
                Draw();
            }
            auto& mask = *reinterpret_cast<int*>(regs.esp + 4);
            const bool click = (mask & 1) && !pressed;
            pressed = mask & 1;
            const double x = movie.Get("_root._xmouse").number;
            const double y = movie.Get("_root._ymouse").number;
            const bool moved = mouseX != x || mouseY != y;
            mouseX = x;
            mouseY = y;
            bool consume = open;
            if (moved || click)
            {
                if (open)
                {
                    for (int i = 0; i <= Slots(); ++i)
                    {
                        if (i != Slots() && i + list.first >= list.Count())
                            continue;
                        if (!Hit(items[i]))
                            continue;
                        if (i == Slots())
                        {
                            if (!overBack)
                            {
                                overBack = true;
                                ScrollSound();
                                Draw();
                            }
                            if (click)
                                Back();
                            break;
                        }
                        if (overBack || list.selected != i + list.first)
                        {
                            overBack = false;
                            list.selected = i + list.first;
                            ScrollSound();
                            Draw();
                        }
                        if (click)
                            Input(ClickKey(items[i]));
                        break;
                    }
                }
                else if (Hit(entry))
                {
                    Focus(true);
                    consume = true;
                    if (click)
                        Show(true);
                }
                else if (focused)
                {
                    for (const auto& button : buttons)
                    {
                        if (Hit(button))
                        {
                            Focus(false);
                            break;
                        }
                    }
                }
            }
            if (consume || open)
                mask = 0;
            const int delta = wheel.exchange(0);
            if (open && delta)
                Input(delta > 0 ? 1 : 2);
            const auto widget = regs.ebx;
            // The movie consumes these 32 queued key slots immediately after the mouse event.
            const int count = *reinterpret_cast<int*>(widget + 1184);
            auto* keys = reinterpret_cast<int*>(widget + 928);
            auto* events = reinterpret_cast<int*>(widget + 1056);
            for (int i = 0; i < count; ++i)
            {
                if (Key(keys[i], events[i]))
                    events[i] = 0;
            }
        }
    };

    void Update(SafetyHookContext& regs)
    {
        const auto widget = regs.ebx;
        const auto name = reinterpret_cast<const char*>(widget + 304);
        const bool pause = !strcmp(name, "pause_menu");
        if (!pause && strcmp(name, "shell"))
            return;

        static Options options;
        Movie movie{ *reinterpret_cast<void**>(widget + 480) };
        if (movie.object != options.movie.object)
            options.Reset();
        // Only the two settled Options timelines own these clips.
        if (movie.Get("_root._currentframe").number != (pause ? 35 : 285) ||
            movie.Get(pause ? "_root.buttonHolder_mc._currentframe" : "_root.master_mc.options_mc._currentframe").number != (pause ? 70 : 56))
        {
            if (options.movie.object)
                options.Remove();
            return;
        }
        if (!options.movie.object)
            options.Init(movie, pause);
        options.Process(regs);
        footerWidget = options.open ? widget : 0;
        pausedFooter = pause;
    }
}
