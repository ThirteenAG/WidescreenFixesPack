module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include <string>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"
#include "Shared/ProcessExit.hpp"

export module NativeMenu;

// The Plugins category: a fifth row of the game's Options (main menu and pause menu) whose page is the game's own
// settings list. The Options movie comes from the fix (the game's movie with the category added, built by
// NativeMenu/build.py); its list asks the fix for the rows through ExternalInterface.call("FusionFixMenu", ...), so
// rows, values, arrows, help line, reset question, sounds and mouse, keyboard and pad input are the game's own.
// MAIN.CheckForUpdates: a newer version is announced in the help line of the fix's row in the plugin list;
// FusionFixHub opens when the game exits.
export namespace MafiaMenu
{
    // A value of the engine's movie interface: type 2 bool, 3 int, 4 uint, 5 number, 6 string (data: a string object)
    struct Value
    {
        void* vtable;
        uint64_t data;
        int32_t type;
    };

    struct Api
    {
        void(__fastcall* setType)(Value*, int) = nullptr;
        void** handlerVtable = nullptr;      // the game's AttachIface handler: [0] release, [1] [2] type, [3] call
        void* handlerRefVtable = nullptr;
    } inline api;

    inline std::vector<uint8_t> movie;      // the Options movie with the Plugins category

    inline std::string Arg(const Value* args, int count, int i)
    {
        if (i >= count || args[i].type != 6 || !args[i].data)
            return {};
        auto object = reinterpret_cast<void***>(args[i].data);
        auto text = reinterpret_cast<const char* (__fastcall*)(void*)>((*object)[28])(object);
        return text ? text : "";
    }

    inline int Number(const Value* args, int count, int i)
    {
        if (i >= count)
            return 0;
        switch (args[i].type)
        {
            case 3: case 4: return *reinterpret_cast<const int32_t*>(&args[i].data);
            case 5: return int(*reinterpret_cast<const double*>(&args[i].data));
            default: return 0;
        }
    }

    // The engine's string keeps the text's pointer until the movie has read the answer: the text lives on until the
    // next answer
    inline void Return(Value* result, std::string text)
    {
        static std::string answer;
        answer = std::move(text);
        api.setType(result, 6);
        auto object = reinterpret_cast<void***>(result->data);
        reinterpret_cast<void(__fastcall*)(void*, const char*)>((*object)[33])(object, answer.c_str());
    }

    inline HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    inline std::string Language()
    {
        std::string language = FixSettings().Get("MAIN.TextLanguage");
        if (language.empty() || language == "auto")
        {
            wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
            language = GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH) ? asi_settings::text::Narrow(locale) : "en";
        }
        return language;
    }

    // The list shows values in capitals (labels are put in capitals by the list itself); no tabs or line breaks
    inline std::string Clean(std::string text)
    {
        for (auto& c : text)
        {
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';
        }
        return text;
    }

    inline std::string Upper(const std::string& utf8)
    {
        auto wide = asi_settings::text::Widen(utf8);
        if (!wide.empty())
            CharUpperBuffW(wide.data(), DWORD(wide.size()));
        return asi_settings::text::Narrow(wide);
    }

    inline RWGTAMenu::Model model;
    inline size_t page = RWGTAMenu::Model::RootPage;
    inline bool opened = false;

    inline std::vector<const RWGTAMenu::Row*> Rows()
    {
        if (!opened)
            return {};
        return model.ListRows(page, false);
    }

    inline std::string Label(const RWGTAMenu::Row& row)
    {
        auto label = model.Label(row);
        if (row.kind == RWGTAMenu::RowKind::Setting && row.setting && row.setting->apply == "restart")
            label += " *";
        return Clean(label);
    }

    inline std::string updateNotice;

    inline std::string Help(const RWGTAMenu::Row& row)
    {
        if (row.kind == RWGTAMenu::RowKind::Plugin && row.plugin && row.plugin->module == ThisModule() && !updateNotice.empty() &&
            FixSettings().Bool("MAIN.CheckForUpdates"))
            return Clean(updateNotice);
        auto help = model.Help(row);
        if (help.empty() && model.RestartRequired())
            help = model.Text("menu.restartwarning");
        return Clean(help);
    }

    inline std::string PresetName(int preset)
    {
        static constexpr const char* names[] = { "menu.vanilla", "menu.recommended", "menu.enhanced" };
        return model.Text(names[((preset % 3) + 3) % 3]);
    }

    // kind (o: opens a page, v: value, p: value that accept applies, a: action), enabled, label, help, value, the value
    // left of it and the one right of it
    inline std::string RowLine(const RWGTAMenu::Row& row)
    {
        using RWGTAMenu::RowKind;
        std::string kind = "a", value, previous, next;
        switch (row.kind)
        {
            case RowKind::Plugin: case RowKind::Category:
                kind = "o";
                break;
            case RowKind::Setting:
            {
                kind = "v";
                value = model.Value(row);
                const auto on = model.Text("menu.on"), off = model.Text("menu.off");
                previous = OtherPlugins::ValueText(*row.plugin, *row.setting, OtherPlugins::NextValue(*row.plugin, *row.setting, -1), on, off);
                next = OtherPlugins::ValueText(*row.plugin, *row.setting, OtherPlugins::NextValue(*row.plugin, *row.setting, 1), on, off);
                break;
            }
            case RowKind::Preset:
            {
                kind = "p";
                value = model.Value(row);
                int shown = -1;
                for (int preset = 0; preset < 3; ++preset)
                {
                    if (value == PresetName(preset))
                        shown = preset;
                }
                previous = PresetName(shown < 0 ? 0 : shown - 1);
                next = PresetName(shown < 0 ? 2 : shown + 1);
                break;
            }
            default:
                break;
        }
        const bool enabled = model.Enabled(row, false);
        return kind + "\t" + (enabled ? "1" : "0") + "\t" + Label(row) + "\t" + Help(row) + "\t" + Clean(Upper(value)) + "\t" +
            Clean(Upper(previous)) + "\t" + Clean(Upper(next));
    }

    inline std::string Title(size_t index)
    {
        auto& pages = model.Pages();
        return index < pages.size() ? Upper(Clean(pages[index].title)) : std::string{};
    }

    // The plugin of the page shown, its Restore defaults row
    inline bool RestoreDefaults(RWGTAMenu::Row& out)
    {
        auto& pages = model.Pages();
        if (page >= pages.size() || !pages[page].plugin)
            return false;
        const auto plugin = pages[page].plugin;
        for (auto& candidate : pages)
        {
            for (auto& row : candidate.rows)
            {
                if (row.kind == RWGTAMenu::RowKind::RestoreDefaults && row.plugin == plugin)
                {
                    out = row;
                    return true;
                }
            }
        }
        return false;
    }

    inline std::string Command(const std::string& command, int a, int b)
    {
        RWGTA::UpdateCheck::Tick();
        if (command == "name")
            return RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins");
        if (command == "open")
        {
            model.OpenMenu(ThisModule(), Language(), 4096);
            page = RWGTAMenu::Model::RootPage;
            opened = true;
            RWGTAMenu::Model::Changed() = false;
            return {};
        }
        if (!opened)
            return {};
        if (command == "key")
        {
            // Page Up/Down (held: repeated), Home and End: the game's menus have no use for them
            DWORD owner = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &owner);
            const bool focused = owner == GetCurrentProcessId();
            auto down = [&](int key) { return focused && (GetAsyncKeyState(key) & 0x8000) != 0; };
            static MenuList::Repeat pageUp, pageDown;
            static bool home = false, end = false;
            const auto now = GetTickCount64();
            const bool homeNow = down(VK_HOME), endNow = down(VK_END);
            std::string out;
            if (pageUp.Step(down(VK_PRIOR), now))
                out = "-1";
            else if (pageDown.Step(down(VK_NEXT), now))
                out = "1";
            else if (homeNow && !home)
                out = "-2";
            else if (endNow && !end)
                out = "2";
            home = homeNow;
            end = endNow;
            return out;
        }
        if (command == "changed")
        {
            if (model.SelectLanguage(Language()))
                return "1";
            return RWGTAMenu::Model::Changed().exchange(false) ? "1" : "";
        }
        auto rows = Rows();
        const RWGTAMenu::Row* row = a >= 0 && a < int(rows.size()) ? rows[a] : nullptr;
        if (command == "rows")
        {
            std::string out;
            for (auto entry : rows)
                out += (out.empty() ? "" : "\n") + RowLine(*entry);
            return out;
        }
        if (command == "resettable")
        {
            RWGTAMenu::Row restore;
            return RestoreDefaults(restore) ? "1" : "";
        }
        if (command == "change" && row)
        {
            model.Change(*row, b < 0 ? -1 : 1, false);
            return {};
        }
        if (command == "accept" && row)
        {
            if (RWGTAMenu::Model::Opens(*row))
            {
                model.Window(page).Select(size_t(a));
                if (auto target = model.Enter(*row); target != SIZE_MAX)
                {
                    page = target;
                    return "enter\t" + Title(page);
                }
                return {};
            }
            if (row->kind == RWGTAMenu::RowKind::RestoreDefaults)
                return "reset";
            model.Change(*row, 0, false);
            return {};
        }
        if (command == "reset")
        {
            // The game's own reset question was answered: the plugin's settings to their defaults
            RWGTAMenu::Row restore;
            if (RestoreDefaults(restore))
            {
                model.Change(restore, 0, false);
                model.Change(restore, 0, false);
            }
            return {};
        }
        if (command == "back")
        {
            const auto parent = model.Back(page);
            if (parent == SIZE_MAX)
                return {};
            const auto title = Title(page);
            page = parent;
            model.ListRows(page, false);
            return "up\t" + title + "\t" + std::to_string(model.Window(page).Selected());
        }
        return {};
    }

    // ExternalInterface.call("FusionFixMenu", command, a, b) from the Options movie
    inline bool __fastcall Call(void*, const Value* args, int count, Value* result, int, void*)
    {
        Return(result, Command(Arg(args, count, 0), Number(args, count, 1), Number(args, count, 2)));
        return true;
    }

    // The handler object the engine keeps for a movie's callback (its layout is the game's own handlers')
    struct Handler
    {
        void** vtable;
        void* refVtable;
        int32_t references;
        int32_t pad;
        void* context;
    };
    inline void* handlerVtable[4]{};
    inline Handler handler{};

    // A movie's interfaces are attached, then its start runs (the Options movie asks for the category's name there):
    // the fix's callback is attached first
    inline SafetyHookInline attachHook{};
    inline void** (__fastcall* movieOf)(void**, void**) = nullptr;     // the movie of the owner, referenced (or null)
    inline bool __fastcall Attach(void* component, void** owner)
    {
        void* wrapper = nullptr;
        movieOf(&wrapper, owner);
        if (auto movie = static_cast<uint8_t*>(wrapper))
        {
            auto registerCallback = reinterpret_cast<bool(__fastcall*)(void*, Handler**, const char*)>((*reinterpret_cast<void***>(movie))[75]);
            auto pointer = &handler;
            registerCallback(movie, &pointer, "FusionFixMenu");
            // The reference taken above; the owner keeps its own
            if (_InterlockedExchangeAdd(reinterpret_cast<volatile long*>(movie + 16), -1) == 1)
                reinterpret_cast<void(__fastcall*)(void*)>((*reinterpret_cast<void***>(movie + 8))[1])(movie + 8);
        }
        return attachHook.unsafe_fastcall<bool>(component, owner);
    }

    // The engine's movie files read from the archive's stream while the archive loads ([3] read, [4] skip, [5] error
    // state). The Options movie's file reads the fix's copy instead; the archive's stream passes over the game's movie
    // first, so the archive goes on after it as before.
    struct MemoryStream
    {
        void** vtable;
        size_t position;
        void** archive;
        bool passed;
    };

    inline void PassArchiveMovie(MemoryStream* stream)
    {
        if (std::exchange(stream->passed, true))
            return;
        auto table = *reinterpret_cast<void***>(stream->archive);
        auto read = reinterpret_cast<uint32_t(__fastcall*)(void*, uint8_t*, uint32_t, uint64_t*)>(table[3]);
        auto skip = reinterpret_cast<uint32_t(__fastcall*)(void*, uint32_t, uint64_t*)>(table[4]);
        uint8_t header[8]{};
        uint64_t count = 0;
        if (read(stream->archive, header, sizeof(header), &count) > 1 || count != sizeof(header))
            return;
        const uint32_t length = *reinterpret_cast<uint32_t*>(header + 4);
        if (length > sizeof(header))
            skip(stream->archive, length - uint32_t(sizeof(header)), &count);
    }

    inline uint32_t __fastcall StreamRead(MemoryStream* stream, uint8_t* buffer, uint32_t size, uint64_t* read)
    {
        PassArchiveMovie(stream);
        const size_t count = std::min<size_t>(size, movie.size() - std::min(stream->position, movie.size()));
        std::memcpy(buffer, movie.data() + stream->position, count);
        stream->position += count;
        *read = count;
        return count < size ? 1 : 0;
    }

    inline uint32_t __fastcall StreamSkip(MemoryStream* stream, uint32_t size, uint64_t* skipped)
    {
        PassArchiveMovie(stream);
        const size_t count = std::min<size_t>(size, movie.size() - std::min(stream->position, movie.size()));
        stream->position += count;
        *skipped = count;
        return count < size ? 1 : 0;
    }

    inline uint64_t __fastcall StreamNothing(MemoryStream*) { return 0; }

    inline void* streamVtable[16]{};
    inline void** fileVtable = nullptr;

    inline SafetyHookInline openHook{};
    inline void* __fastcall OpenFile(void* loader, const char* path, int flags)
    {
        auto file = openHook.unsafe_fastcall<uint8_t*>(loader, path, flags);
        if (file && path && !movie.empty() && *reinterpret_cast<void***>(file) == fileVtable)
        {
            std::string_view name(path);
            if (name.ends_with("/menu_options.gfx") || name.ends_with("/menu_options.swf"))
            {
                auto& archive = *reinterpret_cast<void***>(file + 16);
                archive = reinterpret_cast<void**>(new MemoryStream{ streamVtable, 0, archive, false });
            }
        }
        return file;
    }

    inline void InitUpdates()
    {
        RWGTA::UpdateCheck::Config updates;
        updates.pluginId = "MafiaDefinitiveEdition.FusionFix";
        updates.fileVersion = rsc_FileVersion;
        updates.settings = &FixSettings();
        updates.playable = []() { return opened; };
        updates.show = [](const std::wstring& notice)
        {
            updateNotice = asi_settings::text::Narrow(notice);
            RWGTAMenu::Model::Changed() = true;
        };
        RWGTA::UpdateCheck::Init(std::move(updates));
        ProcessExit::Install([]() { RWGTA::UpdateCheck::OnExit(); });
    }

    inline void Init()
    {
        InitUpdates();
        const auto module = ThisModule();
        if (auto resource = FindResourceW(module, L"MENU_OPTIONS", RT_RCDATA))
        {
            if (auto loaded = LoadResource(module, resource))
            {
                auto bytes = static_cast<const uint8_t*>(LockResource(loaded));
                movie.assign(bytes, bytes + SizeofResource(module, resource));
            }
        }
        model.RememberRunningSettings(FixSettings());

        auto setType = hook::pattern("48 89 5C 24 18 56 48 83 EC 20 48 8B D9 8B F2 8B 49 10");
        api.setType = reinterpret_cast<decltype(api.setType)>(setType.get_first());

        // The AttachIface handler made when a movie's interfaces are attached: lea rcx, [vtable]; ... lea rcx, [vtable 2]
        auto attach = hook::pattern("48 8B C4 55 53 56 57 48 8D 68 A1 48 81 EC 88 00 00 00");
        auto vtables = hook::pattern("48 8D 0D ? ? ? ? 4C 89 60 08 89 78 10 48 89 08 48 8D 0D ? ? ? ? 48 89 48 08 4C 89 78 18 EB ? 48 8B C7 48 89 45 ? 48 85 C0 74 ? F0 FF 40 10 48 8B 5D ? 48 8B 03 4C 8D 05");
        movieOf = reinterpret_cast<decltype(movieOf)>(injector::GetBranchDestination(attach.get_first(0x25)).as_int());
        auto lea = vtables.get_first<uint8_t>();
        api.handlerVtable = reinterpret_cast<void**>(lea + 7 + *reinterpret_cast<int32_t*>(lea + 3));
        api.handlerRefVtable = lea + 24 + *reinterpret_cast<int32_t*>(lea + 20);
        std::copy_n(api.handlerVtable, 3, handlerVtable);
        handlerVtable[3] = reinterpret_cast<void*>(&Call);
        handler.vtable = handlerVtable;
        handler.refVtable = api.handlerRefVtable;
        handler.references = 1 << 28;      // never released

        std::fill(std::begin(streamVtable), std::end(streamVtable), reinterpret_cast<void*>(&StreamNothing));
        streamVtable[3] = reinterpret_cast<void*>(&StreamRead);
        streamVtable[4] = reinterpret_cast<void*>(&StreamSkip);
        // The engine's file opener: a file over the archive stream of the path (lea rax, [file vtable])
        auto files = hook::pattern("48 8D 05 ? ? ? ? 48 89 03 E8 ? ? ? ? 33 C0 48 89 43 20 48 89 43 28");
        fileVtable = reinterpret_cast<void**>(files.get_first<uint8_t>(7) + *files.get_first<int32_t>(3));
        auto open = hook::pattern("48 89 5C 24 08 57 48 83 EC 30 48 8B 41 10 48 8B FA 48 8B D9 48 83 78 10 00");
        openHook = safetyhook::create_inline(open.get_first(), OpenFile);
        attachHook = safetyhook::create_inline(attach.get_first(), Attach);
    }
}
