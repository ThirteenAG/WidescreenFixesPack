module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"
#include "Shared/ProcessExit.hpp"

export module NativeMenu;

// The Plugins category: a tab of the game's Options (title screen and pause menu) whose pages are lists of the game's
// own kind. The game builds its menus from layout files; the Options layout the game reads gets the tab and a list per
// page added (rows of the same elements the game's own lists use), so fonts, highlight, arrows, scroll bar, help line,
// sounds, mouse, keyboard and pad input are the game's own. The texts are keys the fix answers in the game's text
// lookup; the rows report to the fix through the layout's own SendEvent and option changes.
// MAIN.CheckForUpdates: a newer version is announced in the help line of the fix's row in the plugin list;
// FusionFixHub opens when the game exits.
namespace RdrMenu
{
    RWGTAMenu::Model model;
    bool opened = false;
    std::recursive_mutex lock;

    enum class Text { Tab, Title, Label, Value, Help };

    struct Key
    {
        Text text;
        size_t page;
        size_t row;
    };

    std::unordered_map<uint32_t, Key> keys;
    std::unordered_map<uint32_t, std::string> answers;
    std::unordered_map<void*, std::pair<size_t, size_t>> options;    // a row's option or value element: its row
    std::vector<void*> shown;                                          // the value elements of the page shown
    std::pair<size_t, size_t> focused{ RWGTAMenu::Model::RootPage, 0 }; // the row the help line is about
    void* description = nullptr;                                        // the help line
    void* list = nullptr;                                               // the list shown
    int helpFrames = 0;                                                 // frames the help line is written again
    std::string updateNotice;

    uint32_t Hash(std::string_view text)
    {
        uint32_t hash = 0;
        for (char c : text)
        {
            hash += uint8_t(c >= 'A' && c <= 'Z' ? c + 32 : c);
            hash += hash << 10;
            hash ^= hash >> 6;
        }
        hash += hash << 3;
        hash ^= hash >> 11;
        hash += hash << 15;
        return hash;
    }

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    std::string Language()
    {
        wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
        return GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH) ? asi_settings::text::Narrow(locale) : "en";
    }

    std::string Clean(std::string text)
    {
        for (auto& c : text)
        {
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';
        }
        return text;
    }

    std::string Upper(const std::string& utf8)
    {
        auto wide = asi_settings::text::Widen(utf8);
        if (!wide.empty())
            CharUpperBuffW(wide.data(), DWORD(wide.size()));
        return asi_settings::text::Narrow(wide);
    }

    const RWGTAMenu::Row* RowAt(size_t page, size_t row)
    {
        auto& pages = model.Pages();
        if (page >= pages.size() || row >= pages[page].rows.size())
            return nullptr;
        return &pages[page].rows[row];
    }

    std::string Answer(const Key& key)
    {
        auto& pages = model.Pages();
        // Titles in capitals, as the game's
        if (key.text == Text::Tab)
            return Upper(model.Text("menu.plugins"));
        if (key.page >= pages.size() && key.text != Text::Help)
            return {};
        if (key.text == Text::Title)
            return Upper(Clean(pages[key.page].title));
        auto row = key.text == Text::Help ? RowAt(focused.first, focused.second) : RowAt(key.page, key.row);
        if (!row)
            return {};
        switch (key.text)
        {
            case Text::Label:
                return Clean(model.Label(*row));
            case Text::Value:
                return Clean(model.Value(*row));
            case Text::Help:
            {
                if (row->kind == RWGTAMenu::RowKind::Plugin && row->plugin && row->plugin->module == ThisModule() &&
                    !updateNotice.empty() && FixSettings().Bool("MAIN.CheckForUpdates"))
                    return Clean(updateNotice);
                auto help = model.Help(*row);
                if (help.empty() && model.RestartRequired())
                    help = model.Text("menu.restartwarning");
                return Clean(help);
            }
            default:
                return {};
        }
    }

    std::string KeyName(Text text, size_t page = 0, size_t row = 0)
    {
        static constexpr const char* names[] = { "fusionfix_tab", "fusionfix_t", "fusionfix_l", "fusionfix_v", "fusionfix_h" };
        std::string name = names[size_t(text)];
        if (text != Text::Tab && text != Text::Help)
            name += "_" + std::to_string(page);
        if (text == Text::Label || text == Text::Value)
            name += "_" + std::to_string(row);
        keys[Hash(name)] = { text, page, row };
        return name;
    }

    std::string ListId(size_t page)
    {
        return "FusionFix_List" + std::to_string(page);
    }

    // The game's lists of the Options layer, each hides the others when it shows
    const char* GameLists[] = { "OptionsList_Controls", "OptionsList_Audio", "OptionsList_Display", "OptionsList_Graphics",
        "OptionsList_Legal", "OptionsList_Gamepad", "OptionsList_KBM", "ExtrasLayer" };

    std::string Action(const std::string& expression)
    {
        return "<action expr=\"" + expression + "\"></action>";
    }

    // A page's list: its rows as the game writes its own (a label and an option, or a label and a value that opens or
    // does something on accept), its Back and the help line
    std::string PageList(size_t index)
    {
        using RWGTAMenu::RowKind;
        auto& page = model.Pages()[index];
        const auto id = ListId(index);
        // The help line where a row has help, as the game's Graphics list; the plugin list has it for the update notice
        bool described = index == RWGTAMenu::Model::RootPage && FixSettings().Bool("MAIN.CheckForUpdates");
        for (auto& row : page.rows)
            described |= !model.Help(row).empty();
        std::string xml = "<UIScrollableList id=\"" + id + "\" MaxHeight=\"12\"" + (described ? " descriptions=\"true\"" : "") +
            " vertical=\"true\" scrollable=\"true\" movie=\"list\" consume=\"true\" allowScrollbar=\"true\" allowMouseAutoSelect=\"true\">";
        for (auto list : GameLists)
            xml += std::string("<onshow expr=\"Exit(") + list + ")\"></onshow>";
        for (size_t other = 0; other < model.Pages().size(); ++other)
        {
            if (other != index)
                xml += "<onshow expr=\"Exit(" + ListId(other) + ")\"></onshow>";
        }
        xml += "<onshow expr=\"Enter(FusionFix_Description)\"></onshow><onshow expr=\"SendEventTo(FusionFix_Description,'FusionFix:Help')\"></onshow>"
            "<onshow expr=\"SendEventTo(" + id + ",'FusionFix:List')\"></onshow>";
        for (size_t r = 0; r < page.rows.size(); ++r)
            xml += "<onshow expr=\"SendEventTo(FusionFix_V" + std::to_string(index) + "_" + std::to_string(r) + ",'FusionFix:Shown:" + std::to_string(index) + ":" + std::to_string(r) + "')\"></onshow>";

        xml += "<transition event=\"@UI.CANCEL*RELEASED\" consume=\"true\">" + Action("PlaySound('HUD_MENU_BACK_MASTER')") +
            Action("SendEvent('FusionFix:Back:" + std::to_string(index) + "')");
        if (page.parent == SIZE_MAX)
        {
            xml += Action("unfocus(" + id + ")") + Action("Focus(OptionsCatagoriesTabs)") + Action("Enter(Options_Main_Prompts)") +
                Action("Exit(Options_Prompts)");
        }
        else
        {
            const auto parent = ListId(page.parent);
            xml += Action("unfocus(" + id + ")") + Action("Exit(" + id + ")") + Action("activate(" + parent + ")") +
                Action("show(" + parent + ")") + Action("focus(" + parent + ")") +
                Action("SetTextCB(Options_Header,'" + KeyName(Text::Title, page.parent) + "')");
            // The parent shows the row this page was opened from
            auto& rows = model.Pages()[page.parent].rows;
            for (size_t r = 0; r < rows.size(); ++r)
            {
                if (RWGTAMenu::Model::Opens(rows[r]) && rows[r].target == index)
                    xml += Action("SendEvent('FusionFix:Focus:" + std::to_string(page.parent) + ":" + std::to_string(r) + "')") +
                        Action("Refresh(FusionFix_Description)");
            }
        }
        xml += "</transition>";

        for (size_t r = 0; r < page.rows.size(); ++r)
        {
            auto& row = page.rows[r];
            const auto at = std::to_string(index) + "_" + std::to_string(r);
            const auto value = "FusionFix_V" + at;
            const bool option = row.kind == RowKind::Setting || row.kind == RowKind::Preset;
            xml += "<UIList horizontal=\"true\" scrollable=\"false\" allowInput=\"false\">";
            xml += "<onfocused expr=\"SendEvent('FusionFix:Focus:" + std::to_string(index) + ":" + std::to_string(r) + "')\"></onfocused>"
                "<onfocused expr=\"Refresh(FusionFix_Description)\"></onfocused>";
            if (option)
            {
                xml += "<onfocused expr=\"Enter(Options_Prompts)\"></onfocused><onfocused expr=\"focus(" + value + ")\"></onfocused>";
                xml += "<UILabel text=\"" + KeyName(Text::Label, index, r) + "\"></UILabel>";
                // Three entries of the same text: the step between them is the direction, the text the fix's value
                xml += "<UIOption id=\"" + value + "\" allowWrap=\"true\">";
                for (int i = 0; i < 3; ++i)
                    xml += "<UILabel text=\"" + KeyName(Text::Value, index, r) + "\"></UILabel>";
                xml += "</UIOption>";
            }
            else
            {
                // As the game's own row that opens its key bindings
                xml += "<onfocused expr=\"focus(" + value + ")\"></onfocused>"
                    "<onfocused expr=\"Exit(Options_Prompts)\"></onfocused><onfocused expr=\"Enter(Options_Submenu_Prompts)\"></onfocused>"
                    "<onunfocused expr=\"Exit(Options_Submenu_Prompts)\"></onunfocused><onunfocused expr=\"Enter(Options_Prompts)\"></onunfocused>"
                    "<onfocused expr=\"deactivate(Options_arrows)\"></onfocused><onfocused expr=\"hide(Options_arrows)\"></onfocused>"
                    "<onunfocused expr=\"activate(Options_arrows)\"></onunfocused><onunfocused expr=\"show(Options_arrows)\"></onunfocused>";
                xml += "<UILabel text=\"" + KeyName(Text::Label, index, r) + "\"></UILabel>";
                xml += "<UILabel id=\"" + value + "\" text=\"" + KeyName(Text::Value, index, r) + "\"></UILabel>";
                xml += "<transition event=\"@UI.ACCEPT*RELEASED\" consume=\"true\">";
                if (RWGTAMenu::Model::Opens(row))
                {
                    const auto target = ListId(row.target);
                    xml += Action("SendEvent('AUDIO_StartMenuItemSelected')") + Action("SendEvent('FusionFix:Enter:" + std::to_string(index) + ":" + std::to_string(r) + "')") +
                        Action("unfocus(" + id + ")") + Action("Exit(" + id + ")") + Action("SetSelection(" + target + ",0)") +
                        Action("activate(" + target + ")") + Action("show(" + target + ")") + Action("focus(" + target + ")") +
                        Action("SetTextCB(Options_Header,'" + KeyName(Text::Title, row.target) + "')");
                    // A page opens on its first row
                    xml += Action("SendEvent('FusionFix:Focus:" + std::to_string(row.target) + ":0')") +
                        Action("Refresh(FusionFix_Description)");
                }
                else
                {
                    xml += Action("PlaySound('HUD_MENU_SELECT_MASTER')") +
                        Action("SendEvent('FusionFix:Accept:" + std::to_string(index) + ":" + std::to_string(r) + "')");
                }
                xml += "</transition>";
            }
            xml += "</UIList>";
        }
        xml += "</UIScrollableList>";
        return xml;
    }

    bool Replace(std::string& text, std::string_view at, const std::string& insert, bool before)
    {
        auto position = text.find(at);
        if (position == std::string::npos)
            return false;
        text.insert(before ? position : position + at.size(), insert);
        return true;
    }

    // The game's Options layout with the Plugins tab and its pages; empty when the layout isn't the one expected
    std::string Layout(std::string text)
    {
        model.RememberRunningSettings(FixSettings());
        model.OpenMenu(ThisModule(), Language(), 12);
        opened = true;
        if (model.Pages().empty())
            return {};

        const auto root = ListId(RWGTAMenu::Model::RootPage);
        std::string tab = "<UILabel id=\"FusionFix_Tab\" text=\"" + KeyName(Text::Tab) + "\">"
            "<onfocused expr=\"SetTextCB(Options_Header,'" + KeyName(Text::Tab) + "')\"></onfocused>"
            "<onfocused expr=\"Include(omp_action)\"></onfocused><onfocused expr=\"Exclude(omp_enter)\"></onfocused>"
            "<onfocused expr=\"activate(" + root + ")\"></onfocused>"
            "<onfocused expr=\"activate(Options_arrows)\"></onfocused><onfocused expr=\"show(Options_arrows)\"></onfocused>"
            "<onfocused expr=\"show(" + root + ")\"></onfocused>"
            "<onunfocused expr=\"Exit(Options_Main_Prompts)\"></onunfocused><onfocused expr=\"Enter(Options_Main_Prompts)\"></onfocused>"
            "<transition event=\"@UI.ACCEPT*RELEASED\" consume=\"true\">" + Action("SetSelection(" + root + ",0)") + Action("focus(" + root + ")") +
            Action("Unfocus(OptionsCatagoriesTabs)") + Action("Exit(Options_Main_Prompts)") +
            Action("SendEvent('FusionFix:Open')") + Action("SendEvent('AUDIO_StartMenuItemSelected')") + "</transition></UILabel>";
        // After the game's last settings tab, before Extras and Legal
        if (!Replace(text, "<UILabel id=\"PM_Extras\"", tab, true))
            return {};

        // The game's lists hide the fix's pages when they show
        std::string hide = "<onshow expr=\"Exit(FusionFix_Description)\"></onshow>";
        for (size_t page = 0; page < model.Pages().size(); ++page)
            hide += "<onshow expr=\"Exit(" + ListId(page) + ")\"></onshow>";
        size_t found = 0;
        for (auto list : GameLists)
        {
            for (auto spacing : { "id =\"", "id=\"" })
            {
                auto position = text.find(std::string(spacing) + list + "\"");
                if (position == std::string::npos)
                    continue;
                auto end = text.find('>', position);
                if (end == std::string::npos || text.compare(end - 1, 1, "/") == 0)
                    continue;
                text.insert(end + 1, hide);
                ++found;
                break;
            }
        }
        if (found < 4)
            return {};

        std::string unfocus;
        for (size_t page = 0; page < model.Pages().size(); ++page)
            unfocus += "<onunfocused expr=\"Unfocus(" + ListId(page) + ")\"></onunfocused>";
        if (!Replace(text, "<onunfocused expr=\"Unfocus(ExtrasLayer)\"></onunfocused>", unfocus, false))
            return {};

        std::string lists;
        for (size_t page = 0; page < model.Pages().size(); ++page)
            lists += PageList(page);
        lists += "<UIDescriptionBox id=\"FusionFix_Description\" movie=\"list\" flashObject=\"option_description\" text=\"" + KeyName(Text::Help) + "\"></UIDescriptionBox>";
        if (!Replace(text, "</rdrOptionsLayer>", lists, true))
            return {};
        return text;
    }

    void RefreshShown()
    {
        for (auto element : shown)
            reinterpret_cast<void(__fastcall*)(void*)>((*reinterpret_cast<void***>(element))[976 / 8])(element);
    }

    bool Command(std::string_view name, void* element)
    {
        if (!name.starts_with("FusionFix:"))
            return false;
        std::lock_guard guard(lock);
        if (!opened)
            return true;
        name.remove_prefix(10);
        auto field = [&](int index) -> size_t
        {
            size_t start = 0;
            for (int i = 0; i < index; ++i)
            {
                start = name.find(':', start);
                if (start == std::string_view::npos)
                    return SIZE_MAX;
                ++start;
            }
            return size_t(std::strtoull(std::string(name.substr(start)).c_str(), nullptr, 10));
        };
        if (name.starts_with("Shown:"))
        {
            // A page shows: its value elements, refreshed for values changed elsewhere
            const auto page = field(1), row = field(2);
            if (row == 0)
                shown.clear();
            if (element)
            {
                options[element] = { page, row };
                shown.push_back(element);
                reinterpret_cast<void(__fastcall*)(void*)>((*reinterpret_cast<void***>(element))[976 / 8])(element);
            }
        }
        else if (name.starts_with("Focus:"))
        {
            focused = { field(1), field(2) };
        }
        else if (name.starts_with("List"))
        {
            list = element;
        }
        else if (name.starts_with("Help"))
        {
            // A list that shows clears the help line while it comes in: it is written again until it is in
            description = element;
            helpFrames = 30;
        }
        else if (name.starts_with("Enter:"))
        {
            if (auto row = RowAt(field(1), field(2)))
                model.Enter(*row);
        }
        else if (name.starts_with("Back:"))
        {
            model.Back(field(1));
        }
        else if (name.starts_with("Accept:"))
        {
            if (auto row = RowAt(field(1), field(2)))
            {
                model.Change(*row, 0, false);
                RefreshShown();
            }
        }
        return true;
    }

    // A layout file the game reads, changed before the menus are built from it: the file's name, a text only its
    // layout has, and the change (empty when the layout isn't the one expected)
    struct LayoutEdit
    {
        std::string file;
        std::string marker;
        std::function<std::string(std::string)> edit;
        bool done = false;
    };

    std::vector<LayoutEdit> layoutEdits;

    // SendEvent('FusionFix:<name>') of an edited layout: the game's event the fix sends instead (none when null)
    std::unordered_map<std::string, std::function<const char*()>> layoutEvents;

    // SendEvent('<name>') of the game's layouts: what the fix does as well
    std::unordered_map<std::string, std::function<void()>> gameEvents;

    SafetyHookInline sendEventHook{};
    int64_t __fastcall SendEvent(uint8_t* call, void* a2, void* a3, void* a4)
    {
        auto args = *reinterpret_cast<uint8_t**>(call + 16);
        std::string_view name = *reinterpret_cast<const char**>(args + 8);
        if (name.starts_with("FusionFix:"))
        {
            auto it = layoutEvents.find(std::string(name.substr(10)));
            if (it != layoutEvents.end())
            {
                // The same call with the game's event in place of the fix's
                if (auto event = it->second())
                {
                    uint8_t eventArgs[16]{};
                    *reinterpret_cast<const char**>(eventArgs + 8) = event;
                    uint8_t eventCall[32]{};
                    *reinterpret_cast<uint8_t**>(eventCall + 16) = eventArgs;
                    *reinterpret_cast<void**>(eventCall + 24) = *reinterpret_cast<void**>(call + 24);
                    return sendEventHook.unsafe_fastcall<int64_t>(eventCall, a2, a3, a4);
                }
                return 0;
            }
        }
        else if (!gameEvents.empty())
        {
            if (auto it = gameEvents.find(std::string(name)); it != gameEvents.end())
                it->second();
        }
        if (Command(name, nullptr))
            return 0;
        return sendEventHook.unsafe_fastcall<int64_t>(call, a2, a3, a4);
    }

    SafetyHookInline sendEventToHook{};
    int64_t __fastcall SendEventTo(uint8_t* call, void* a2, void* a3, void* a4)
    {
        auto args = *reinterpret_cast<uint8_t**>(call + 16);
        if (Command(*reinterpret_cast<const char**>(args + 24), *reinterpret_cast<void**>(args + 8)))
            return 0;
        return sendEventToHook.unsafe_fastcall<int64_t>(call, a2, a3, a4);
    }

    // Left, right or accept on a row's option: the step between its entries is the direction
    SafetyHookInline optionChangedHook{};
    void __fastcall OptionChanged(uint8_t* option)
    {
        {
            std::lock_guard guard(lock);
            auto it = options.find(option);
            if (it != options.end())
            {
                const int previous = *reinterpret_cast<int32_t*>(option + 128);
                const int current = *reinterpret_cast<int32_t*>(option + 132);
                const int direction = previous < 0 || (current - previous + 3) % 3 == 1 ? 1 : -1;
                if (auto row = RowAt(it->second.first, it->second.second))
                {
                    model.Change(*row, direction, false);
                    // The game's presets apply as they change; so does the plugin's
                    if (row->kind == RWGTAMenu::RowKind::Preset)
                    {
                        model.Change(*row, 0, false);
                        model.Change(*row, 0, false);
                    }
                }
                optionChangedHook.unsafe_fastcall(option);
                RefreshShown();
                return;
            }
        }
        optionChangedHook.unsafe_fastcall(option);
    }

    SafetyHookInline getStringHook{};
    const char* __fastcall GetString(void* table, uint32_t hash)
    {
        {
            std::lock_guard guard(lock);
            auto it = keys.find(hash);
            if (it != keys.end())
            {
                auto text = Answer(it->second);
                auto& answer = answers[hash];
                if (answer != text)
                    answer = std::move(text);
                return answer.c_str();
            }
        }
        return getStringHook.unsafe_fastcall<const char*>(table, hash);
    }

    // The layout files are read once into a cache the menus are built from; an edited layout's entry gets the changed
    // text, in memory of the game's allocator (the cache frees its entries when the menus are built)
    struct CacheEntry
    {
        uint32_t hash;
        uint32_t pad;
        char* data;
        int32_t size;
        int32_t pad2;
    };

    struct Cache
    {
        CacheEntry* entries;
        uint16_t count;
    };

    Cache** cache = nullptr;
    void (__fastcall* closeStream)(void*) = nullptr;
    void** (__fastcall* allocator)() = nullptr;

    SafetyHookInline cachedXmlHook{};
    void* __fastcall CachedXml(const char* path, void* a2, void* a3, void* a4)
    {
        auto stream = cachedXmlHook.unsafe_fastcall<void*>(path, a2, a3, a4);
        if (!stream || !path || !*cache)
            return stream;
        std::string_view name(path);
        if (auto slash = name.find_last_of("/\\"); slash != std::string_view::npos)
            name.remove_prefix(slash + 1);

        for (auto& layout : layoutEdits)
        {
            if (layout.done || name.size() < layout.file.size() || _strnicmp(name.data(), layout.file.data(), layout.file.size()) != 0)
                continue;
            layout.done = true;

            auto entries = (*cache)->entries;
            for (uint16_t i = 0; i < (*cache)->count; ++i)
            {
                auto& entry = entries[i];
                if (!entry.data || std::string_view(entry.data, entry.size).find(layout.marker) == std::string_view::npos)
                    continue;
                std::string text;
                {
                    std::lock_guard guard(lock);
                    text = layout.edit(std::string(entry.data, entry.size));
                }
                if (text.empty())
                    return stream;
                closeStream(stream);
                auto heap = allocator();
                auto alloc = reinterpret_cast<char* (__fastcall*)(void*, size_t, size_t, int)>((*reinterpret_cast<void***>(heap))[2]);
                auto copy = alloc(heap, text.size(), 16, 0);
                std::memcpy(copy, text.data(), text.size());
                // The game's data stays allocated: the cache frees the copy instead
                entry.data = copy;
                entry.size = int32_t(text.size());
                return cachedXmlHook.unsafe_fastcall<void*>(path, a2, a3, a4);
            }
            return stream;
        }
        return stream;
    }
}

export namespace RdrMenu
{
    // Once per frame
    void Tick()
    {
        std::lock_guard guard(lock);
        RWGTA::UpdateCheck::Tick();
        if (helpFrames > 0 && helpFrames-- % 5 == 0 && description && list)
        {
            // The list shows its help line as it paints
            for (auto element : { list, description })
                reinterpret_cast<void(__fastcall*)(void*)>((*reinterpret_cast<void***>(element))[976 / 8])(element);
        }
    }

    void InitUpdates()
    {
        RWGTA::UpdateCheck::Config updates;
        updates.pluginId = "RedDeadRedemption.FusionFix";
        updates.fileVersion = rsc_FileVersion;
        updates.settings = &FixSettings();
        updates.show = [](const std::wstring& notice)
        {
            updateNotice = asi_settings::text::Narrow(notice);
            helpFrames = 30;
        };
        RWGTA::UpdateCheck::Init(std::move(updates));
        ProcessExit::Install([]() { RWGTA::UpdateCheck::OnExit(); });
    }

    // A layout file the game reads gets a change before the menus are built from it: file is the start of the file's
    // name, marker a text only that layout has; the change returns the new text, or nothing to keep the game's
    void EditLayout(std::string file, std::string marker, std::function<std::string(std::string)> edit)
    {
        layoutEdits.push_back({ std::move(file), std::move(marker), std::move(edit) });
    }

    // SendEvent('FusionFix:<name>') in an edited layout: the game's event the fix sends instead, or none
    void OnLayoutEvent(std::string name, std::function<const char*()> event)
    {
        layoutEvents.emplace(std::move(name), std::move(event));
    }

    // SendEvent('<name>') in the game's layouts: what the fix does as well
    void OnGameEvent(std::string name, std::function<void()> action)
    {
        gameEvents.emplace(std::move(name), std::move(action));
    }

    void Init()
    {
        InitUpdates();
        EditLayout("options.sc", "<rdrOptionsLayer id=\"OptionsLayer\"", Layout);
        auto pattern = hook::pattern("41 55 41 57 48 81 EC 58 02 00 00 4C 8B 3D ? ? ? ? 4C 8B E9 4D 85 FF 75 20");
        auto cachedXml = pattern.get_first<uint8_t>();
        cache = reinterpret_cast<Cache**>(cachedXml + 18 + *reinterpret_cast<int32_t*>(cachedXml + 14));
        pattern = hook::pattern("89 47 10 48 63 D8 E8 ? ? ? ? 45 33 C9 48 8B D3 48 8B 08 45 8D 41 10");
        allocator = reinterpret_cast<decltype(allocator)>(injector::GetBranchDestination(pattern.get_first(6)).as_int());
        pattern = hook::pattern("40 53 48 83 EC 20 83 79 24 00 48 8B D9 75 0B 83 79 20 00 74 05 E8");
        closeStream = reinterpret_cast<decltype(closeStream)>(pattern.get_first());
        cachedXmlHook = safetyhook::create_inline(cachedXml, CachedXml);

        // The text lookup by key hash
        pattern = hook::pattern("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 8B FA 48 8B E9 E8 ? ? ? ? 8B D7 48 8B CD 48 8B D8 E8");
        getStringHook = safetyhook::create_inline(pattern.get_first(), GetString);

        // The layout commands SendEvent('name') and SendEventTo(element, 'name')
        pattern = hook::pattern("48 83 EC 48 4C 8B 59 18 41 B1 0A 48 8B 41 10 45 33 C0 C6 44 24 30 00 49 8B CB C6 44 24 28 01 4D 8B 13 48 8B 50 08 C6 44 24 20 01 41 FF 92 90 03 00 00");
        sendEventHook = safetyhook::create_inline(pattern.get_first(), SendEvent);
        pattern = hook::pattern("48 8B 41 10 48 8B 49 18 4C 8B 40 18 48 8B 50 08 E9");
        sendEventToHook = safetyhook::create_inline(pattern.get_first(), SendEventTo);

        // UIOption::OnSelectionChanged
        pattern = hook::pattern("40 53 48 83 EC 40 48 8B 01 48 8B D9 FF 90 D0 03 00 00 48 8B 0D ? ? ? ? 48 8D 15 ? ? ? ? C6 44 24 30 00 41 B1 0A C6 44 24 28 01 4C 8B C3 C6 44 24 20 01 48 8B 01 FF 90 90 03 00 00 48 8B 03 48 8B CB 48 83 C4 40 5B 48 FF A0 80 03 00 00");
        optionChangedHook = safetyhook::create_inline(pattern.get_first(), OptionChanged);
    }
}
