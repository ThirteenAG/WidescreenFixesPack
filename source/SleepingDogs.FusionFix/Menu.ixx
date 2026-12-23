module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "Shared/NFS/PluginsMenu.hpp"
#include "Shared/NFS/TextLanguage.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"

export module Menu;

import Engine;

// The settings of the fix and of the other plugins in the game's own menu, in the main menu and the pause menu.
//
// Options gets one more entry, Plugins, after the game's own. It opens the screen of the Game and Controls options with
// other rows: the fix first, then every other loaded plugin with settings; a plugin opens its page with the Preset row,
// its settings and Restore Defaults. Left and right change a value at once, Accept opens a plugin and confirms.
//
// The screen is a Flash movie with a list of rows. A row with arrows holds a list of captions and steps through them by
// itself; it tells the game the number of the caption it shows now. The rows get the same caption five times with the
// middle one chosen, so the number tells the direction, and the caption is written anew after each step.

namespace PluginsMenu
{
    using Row = WFPPlugins::Row;

    constexpr const char* ScreenName = "Options_Game";
    constexpr int VisibleRows = 7;
    constexpr int Captions = 5;
    constexpr int MiddleCaption = Captions / 2;

    using HashFn = uint32_t (*)(const char* text, uint32_t previous);
    using ArgumentFn = int (*)(void* message);
    using QueueMessageFn = void (*)(void* manager, uint32_t hash, uint32_t receiver);
    HashFn HashText = nullptr;
    ArgumentFn Argument = nullptr;
    QueueMessageFn QueueMessage = nullptr;
    GameRef<void*> pScreenManager;

    uint32_t Hash(const char* text)
    {
        return HashText(text, ~0u);
    }

    std::atomic<bool> bRequested = false;       // the next Options_Game screen is the Plugins page
    void* pScreen = nullptr;                    // the screen while it shows the Plugins pages

    std::shared_ptr<WFPPlugins::Snapshot> snapshot;
    std::vector<Row> rows;
    WFPPlugins::PresetRow preset;
    WFPPlugins::RestoreRow restore;
    std::optional<size_t> openPlugin;
    std::mutex noticeLock;
    std::string notice;
    std::string shownHelp;
    std::string entry; // the text of the added entry, in the language the menu was built with

    void* Translator()
    {
        constexpr size_t pTranslator = 0x180;
        return Engine::Field<void*>(pScreenManager, pTranslator);
    }

    std::string GameLanguage()
    {
        enum { FrenchFrance = 10, FrenchCanada = 11, German = 12, Italian = 13, Spain = 21, LatinAmerica = 22 };
        constexpr size_t nLanguage = 0x20;
        switch (Engine::Field<int>(Translator(), nLanguage))
        {
            case FrenchFrance:
            case FrenchCanada:
                return "french";
            case German:
                return "german";
            case Italian:
                return "italian";
            case Spain:
            case LatinAmerica:
                return "spanish";
            default:
                return "english";
        }
    }

    void UpdateLanguage()
    {
        WFPText::SetLanguage(WFPMenu::TextLanguage(FixSettings(), GameLanguage()));
    }

    const char* Translate(const char* key)
    {
        using TranslateFn = const char* (*)(void* translator, uint32_t hash);
        constexpr size_t TranslateIndex = 5;
        auto translator = Translator();
        return (*static_cast<TranslateFn**>(translator))[TranslateIndex](translator, Hash(key));
    }

    HMODULE Self()
    {
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&Self), &self);
        return self;
    }

    // The game's fonts and its own texts are in capitals where the menu shows values
    std::string Upper(std::string_view text)
    {
        auto wide = asi_settings::text::Widen(text);
        CharUpperBuffW(wide.data(), DWORD(wide.size()));
        return asi_settings::text::Narrow(wide);
    }

    // Rows

    int Count()
    {
        return openPlugin ? int(rows.size()) : int(snapshot->plugins.size());
    }

    // Left and right change something in this row
    bool HasSteps(int index)
    {
        if (!openPlugin)
            return false;
        auto& row = rows[index];
        return row.kind == Row::Kind::Preset || (row.kind == Row::Kind::Setting && WFPPlugins::Enabled(row));
    }

    std::string Label(int index)
    {
        return openPlugin ? WFPPlugins::Label(rows[index]) : WFPPlugins::Name(snapshot->plugins[index]);
    }

    std::string ValueText(int index)
    {
        if (!openPlugin)
        {
            auto& plugin = snapshot->plugins[index];
            if (!OtherPlugins::HasPresets(plugin))
                return {};
            WFPPlugins::PresetRow current;
            current.Reset(plugin);
            return Upper(current.ValueText());
        }
        auto& row = rows[index];
        switch (row.kind)
        {
            case Row::Kind::Preset:
                return Upper(preset.ValueText());
            case Row::Kind::RestoreDefaults:
                return Upper(restore.ValueText());
            default:
                return Upper(WFPPlugins::ValueText(row));
        }
    }

    std::string Help(int index)
    {
        {
            std::lock_guard lock(noticeLock);
            if (!openPlugin && !notice.empty() && FixSettings().Bool("MAIN.CheckForUpdates"))
                return notice;
        }
        if (!openPlugin)
            return WFPText::Get("WFP_PLUGINS_HELP");
        auto text = WFPPlugins::Help(rows[index]);
        if (rows[index].setting && rows[index].setting->apply == "restart" && WFPPlugins::RestartNeeded())
            text = WFPPlugins::RestartWarning();
        return text;
    }

    // Movie

    std::string Item(int index, std::string_view member)
    {
        return std::format("OptionList.ItemArr.{}.{}", index, member);
    }

    std::string ItemId(int index)
    {
        return std::format("PLUGIN_ROW_{}", index);
    }

    void WriteValue(Flash::Movie* movie, int index)
    {
        auto value = ValueText(index);
        for (int i = 0; i < Captions; ++i)
            Flash::Set(movie, Item(index, std::format("spinnerCaptions.{}", i)).c_str(), value.c_str());
        Flash::Set(movie, Item(index, "value").c_str(), MiddleCaption);
    }

    int Selected(Flash::Movie* movie)
    {
        const int start = int(Flash::Number(movie, "OptionList.StartingSlotIndex").value_or(0.0));
        const int slot = int(Flash::Number(movie, "OptionList.SelectedSlotIndex").value_or(0.0));
        return std::clamp(start + slot, 0, std::max(Count() - 1, 0));
    }

    void WriteHelp(Flash::Movie* movie)
    {
        auto help = Help(Selected(movie));
        if (help == shownHelp)
            return;
        shownHelp = help;
        std::string text;
        for (char c : help)
            text += c == '<' ? "&lt;" : c == '&' ? "&amp;" : std::string(1, c);
        Flash::Set(movie, "_root.pluginsHelp.htmlText", std::format("<p align='left'><font face='$BodyFont' size='26' color='#D8C8B8'>{}</font></p>", text).c_str());
    }

    // Only rows with something to step through show arrows
    void ShowArrows(Flash::Movie* movie)
    {
        const int start = int(Flash::Number(movie, "OptionList.StartingSlotIndex").value_or(0.0));
        for (int slot = 0; slot < VisibleRows && start + slot < Count(); ++slot)
        {
            for (auto arrow : { "mc_left", "mc_right" })
                Flash::Set(movie, std::format("mcOptionList.slot{}.slotSpinner.mc_spinner.{}._visible", slot, arrow).c_str(), HasSteps(start + slot));
        }
    }

    void Refresh(Flash::Movie* movie)
    {
        for (int i = 0; i < Count(); ++i)
            WriteValue(movie, i);
        Flash::Call(movie, "OptionList_Refresh");
        ShowArrows(movie);
        WriteHelp(movie);
    }

    void Build(Flash::Movie* movie, int selected)
    {
        if (openPlugin)
        {
            rows = WFPPlugins::Rows(snapshot->plugins[*openPlugin]);
            std::erase_if(rows, [](const Row& row) { return !WFPPlugins::Visible(row); });
        }

        auto title = Upper(openPlugin ? WFPPlugins::Name(snapshot->plugins[*openPlugin]) : WFPText::Get("WFP_PLUGINS"));
        Flash::Set(movie, "_root.mc_header.tf_header.text", title.c_str());
        Flash::Set(movie, "_root.mc_headerBack.tf_header.text", title.c_str());

        Flash::Call(movie, "OptionList_Clear");
        for (int i = 0; i < Count(); ++i)
        {
            auto id = ItemId(i);
            auto label = Label(i);
            Flash::Call(movie, "OptionList_AddSpinnerOption", { id.c_str(), label.c_str() });
            for (int k = 0; k < Captions; ++k)
                Flash::Call(movie, Item(i, "AddCaption").c_str(), { "" });
        }

        selected = std::clamp(selected, 0, std::max(Count() - 1, 0));
        const int start = std::clamp(selected - VisibleRows / 2, 0, std::max(Count() - VisibleRows, 0));
        Flash::Set(movie, "OptionList.StartingSlotIndex", start);
        Flash::Set(movie, "OptionList.SelectedSlotIndex", selected - start);
        Refresh(movie);
        // Puts the bar to the selected row, but it counts the rows above the first one shown
        Flash::Call(movie, "ScrollBar_Init");
        Flash::Call(movie, "gOptionListbar.SetCurrentScrollValue", { start });
    }

    void OpenPlugin(Flash::Movie* movie, size_t index)
    {
        openPlugin = index;
        preset.Reset(snapshot->plugins[index]);
        restore = {};
        Build(movie, 0);
    }

    void Open(void* screen)
    {
        auto movie = Flash::Of(screen);
        pScreen = screen;
        UpdateLanguage();
        std::string tag = "en";
        if (auto wide = WFPText::Detail::Tag(WFPText::Language()))
            tag.assign(wide, wide + wcslen(wide));
        snapshot = WFPPlugins::Find(Self(), tag);
        openPlugin.reset();
        shownHelp.clear();

        constexpr int HelpDepth = 5000;
        Flash::Call(movie, "_root.createTextField", { "pluginsHelp", HelpDepth, 190, 838, 1150, 110 });
        for (auto property : { "html", "multiline", "wordWrap", "embedFonts" })
            Flash::Set(movie, std::format("_root.pluginsHelp.{}", property).c_str(), true);
        Flash::Set(movie, "_root.pluginsHelp.selectable", false);
        Build(movie, 0);
    }

    // Input

    void Step(Flash::Movie* movie, int index, int steps)
    {
        if (!HasSteps(index) || !steps)
            return;
        auto& row = rows[index];
        restore.Cancel();
        if (row.kind == Row::Kind::Preset)
            preset.Cycle(steps > 0 ? 1 : -1);
        else
        {
            preset.Cancel();
            for (int i = 0; i < std::abs(steps); ++i)
                WFPPlugins::Step(row, steps > 0 ? 1 : -1);
            preset.Reset(*row.plugin);
        }
    }

    void Accept(Flash::Movie* movie, int index)
    {
        if (!openPlugin)
            return OpenPlugin(movie, size_t(index));
        auto& row = rows[index];
        switch (row.kind)
        {
            case Row::Kind::Preset:
                restore.Cancel();
                preset.Accept();
                break;
            case Row::Kind::RestoreDefaults:
                preset.Cancel();
                restore.Accept(*row.plugin);
                if (!restore.confirm)
                    preset.Reset(*row.plugin);
                break;
            case Row::Kind::Action:
                OtherPlugins::Invoke(*row.plugin, *row.setting);
                break;
            default:
                Step(movie, index, 1);
                break;
        }
        Refresh(movie);
    }

    // The row under the cursor, none while it is beside the list
    std::optional<int> RowUnderCursor(Flash::Movie* movie, void* message)
    {
        constexpr size_t CursorX = 0x38;
        constexpr size_t CursorY = 0x3C;
        Flash::Value slots, result;
        Flash::GetVariable(movie, &slots, "gMouseListSlots");
        Flash::Value arguments[3];
        arguments[0].type = slots.type & ~uint32_t(Flash::Value::Managed);
        arguments[0].object = slots.object;
        arguments[0].string = slots.string;
        arguments[1] = double(Engine::Field<int>(message, CursorX));
        arguments[2] = double(Engine::Field<int>(message, CursorY));
        Flash::Invoke(movie, "HitTest.SlotIndexAtMousePos", &result, arguments, 3);
        std::optional<int> row;
        if (result.type == Flash::Value::Number && result.number >= 0.0)
            row = int(result.number) + int(Flash::Number(movie, "OptionList.StartingSlotIndex").value_or(0.0));
        Flash::Release(result);
        Flash::Release(slots);
        return row && *row < Count() ? row : std::nullopt;
    }

    SafetyHookInline shHandleMessage{};
    bool HandleMessage(void* screen, uint32_t hash, void* message)
    {
        auto original = [&]() { return shHandleMessage.unsafe_call<bool>(screen, hash, message); };
        if (screen != pScreen)
            return original();

        static const uint32_t AcceptPressed = Hash("BUTTON_ACCEPT_PRESSED");
        static const uint32_t BackPressed = Hash("BUTTON_BACK_PRESSED");
        static const uint32_t MousePressed = Hash("MOUSE_BUTTON_LEFT_PRESSED");

        auto movie = Flash::Of(screen);
        if (WFPPlugins::Changed().exchange(false))
        {
            if (openPlugin)
                preset.Reset(snapshot->plugins[*openPlugin]);
            Build(movie, Selected(movie));
        }

        if (hash == AcceptPressed)
        {
            Accept(movie, Selected(movie));
            WriteHelp(movie);
            return true;
        }
        if (hash == BackPressed)
        {
            if (openPlugin)
            {
                const int index = int(*openPlugin);
                openPlugin.reset();
                Build(movie, index);
                return true;
            }
            pScreen = nullptr;
            return original();
        }
        if (hash == MousePressed)
        {
            auto row = RowUnderCursor(movie, message);
            if (row && (!HasSteps(*row) || rows[*row].kind == Row::Kind::Preset))
            {
                auto value = Item(*row, "value");
                const auto before = Flash::Number(movie, value.c_str());
                auto result = original();
                if (!HasSteps(*row) || Flash::Number(movie, value.c_str()) == before)
                    Accept(movie, *row);
                return result;
            }
            return original();
        }
        for (int i = 0; i < Count(); ++i)
        {
            if (hash != Hash(ItemId(i).c_str()))
                continue;
            Step(movie, i, Argument(message) - MiddleCaption);
            Refresh(movie);
            return true;
        }
        auto result = original();
        ShowArrows(movie);
        WriteHelp(movie);
        return result;
    }

    SafetyHookInline shInit{};
    void Init(void* screen, void* data)
    {
        pScreen = nullptr;
        shInit.unsafe_call<void>(screen, data);
        if (bRequested.exchange(false))
            Open(screen);
    }

    // The Plugins entry of Options

    thread_local bool bExtraItem = false;

    SafetyHookInline shInitSubMenu{};
    void InitSubMenu(void* menu, int count)
    {
        shInitSubMenu.unsafe_call<void>(menu, count + (bExtraItem ? 1 : 0));
    }

    SafetyHookInline shPopulateSubMenu{};
    void PopulateSubMenu(void* menu, void* items, const char* caption)
    {
        auto isOptions = [&](const char* key)
        {
            auto text = Translate(key);
            return text && !strcmp(text, caption);
        };
        bExtraItem = items && caption && (isOptions("PAUSE_OPTIONS_UPPERCASE") || isOptions("PAUSE_MENU_OPTIONS_UPPERCASE"));
        const bool add = bExtraItem;
        shPopulateSubMenu.unsafe_call<void>(menu, items, caption);
        bExtraItem = false;
        if (!add)
            return;
        UpdateLanguage();
        entry = WFPText::Get("WFP_PLUGINS");
        using AddItemFn = void (*)(void* menu, const char* text, bool enabled);
        constexpr size_t AddItemIndex = 10;
        (*static_cast<AddItemFn**>(menu))[AddItemIndex](menu, entry.c_str(), true);
    }

    SafetyHookInline shSelectOption{};
    bool SelectOption(void* menu, void* items, const char* item, const char* subItem)
    {
        bRequested = subItem && *subItem && entry == subItem;
        if (!bRequested)
            return shSelectOption.unsafe_call<bool>(menu, items, item, subItem);
        // As the game's own entries: the name of the screen to open, then the message that opens it
        using SetTargetFn = void (*)(void* menu, const char* screen);
        constexpr size_t SetTargetIndex = 14;
        constexpr size_t pMenuScreen = 0x18;
        constexpr size_t nScreenId = 0x70;
        (*static_cast<SetTargetFn**>(menu))[SetTargetIndex](menu, ScreenName);
        QueueMessage(pScreenManager, Hash("screenpush"), Engine::Field<uint32_t>(Engine::Field<void*>(menu, pMenuScreen), nScreenId));
        return true;
    }
}

class Menu
{
public:
    Menu()
    {
        WFP::onInitEvent() += []()
        {
            using namespace PluginsMenu;

            HashText = reinterpret_cast<HashFn>(hook::pattern("44 8B C2 4C 8B C9 48 85 C9 74").get_first());
            Argument = reinterpret_cast<ArgumentFn>(hook::pattern("40 53 48 83 EC 50 48 C7 44 24 20 FE FF FF FF 48 85 C9 75 ? 33 C0").get_first());
            QueueMessage = reinterpret_cast<QueueMessageFn>(hook::pattern("40 57 48 83 EC 40 48 C7 44 24 30 FE FF FF FF 48 89 5C 24 50 48 89 6C 24 58 48 89 74 24 60 41 8B F0").get_first());
            auto manager = hook::pattern("48 8B 0D ? ? ? ? E8 ? ? ? ? 41 B0 01 48 8D 54 24 60");
            pScreenManager.SetAddress(Engine::Operand<void*>(manager.get_first(3)));

            auto init = hook::pattern("48 8B C4 55 48 8D A8 ? ? ? ? 48 81 EC C0 03 00 00");
            shInit = safetyhook::create_inline(init.get_first(), Init);
            auto handleMessage = hook::pattern("40 56 57 41 56 48 83 EC 50 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 70 48 89 6C 24 78 49 8B E8");
            shHandleMessage = safetyhook::create_inline(handleMessage.get_first(), HandleMessage);

            auto initSubMenu = hook::pattern("4C 8B DC 57 48 81 EC C0 00 00 00 49 C7 43 98 FE FF FF FF");
            shInitSubMenu = safetyhook::create_inline(initSubMenu.get_first(), InitSubMenu);
            auto populateSubMenu = hook::pattern("48 85 D2 0F 84 ? ? ? ? 53 57 41 54");
            shPopulateSubMenu = safetyhook::create_inline(populateSubMenu.get_first(), PopulateSubMenu);
            auto selectOption = hook::pattern("40 55 56 57 41 56 48 83 EC 38");
            shSelectOption = safetyhook::create_inline(selectOption.get_first(), SelectOption);

            RWGTA::UpdateCheck::Config update;
            update.pluginId = "SleepingDogs.FusionFix";
            update.fileVersion = rsc_FileVersion;
            update.settings = &FixSettings();
            update.playable = []() { return true; };
            update.show = [](const std::wstring& line)
            {
                std::lock_guard lock(noticeLock);
                notice = asi_settings::text::Narrow(line);
            };
            RWGTA::UpdateCheck::Init(std::move(update));
            WFP::onGameProcessEvent() += []() { RWGTA::UpdateCheck::Tick(); };
        };
    }
} Menu;
