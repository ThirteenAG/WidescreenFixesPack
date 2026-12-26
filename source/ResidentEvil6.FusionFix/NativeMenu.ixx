module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/MenuList.hpp"
#include "Shared/RainDroplets.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <unordered_map>

export module NativeMenu;

import ComVars;
import HUD;
import InputDrain;

export namespace RE6Menu
{
    template<class T> T Read(const void* object, size_t offset)
    {
        return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
    }

    template<class T> void Write(void* object, size_t offset, T value)
    {
        injector::WriteMemory<T>(static_cast<uint8_t*>(object) + offset, value, true);
    }

    inline uint8_t* initialize = nullptr;
    inline uint8_t* execute = nullptr;
    inline uint8_t* destroy = nullptr;
    inline int (__stdcall* change)(int*, int, int, int) = nullptr;
    inline uint8_t* labels = nullptr;
    inline uint8_t* lookupMessage = nullptr;
    inline uint8_t* renderLabel = nullptr;
    inline uint8_t* hover = nullptr;
    inline void (__thiscall* setCount)(void*, int) = nullptr;
    inline void (__thiscall* setLabel)(void*, int, int, int, int, int) = nullptr;
    inline void (__thiscall* setSelection)(void*, int, int) = nullptr;
    inline unsigned (__thiscall* drawText)(void*, void*, const char*, int, int, const void*, int, int16_t) = nullptr;
    inline bool (__stdcall* accept)(int, char) = nullptr;
    inline bool (__stdcall* back)(int) = nullptr;
    inline bool (__stdcall* help)(int) = nullptr;
    inline unsigned (__stdcall* navigate)(unsigned, int, int, int, int, char) = nullptr;
    inline void (__thiscall* playMenuSound)(void*, int, void*) = nullptr;

    // The menu sounds of the game's own rows
    enum Sound
    {
        SoundMove = 0,
        SoundAccept = 1,
        SoundBack = 2,
        SoundValue = 50,
    };

    inline void Play(Sound sound, void* menu)
    {
        playMenuSound(pGame.get(), sound, menu);
    }

    inline bool Bind()
    {
        auto optionInitPattern = hook::pattern("A1 ? ? ? ? 56 8B F1 8B 88 0C 01 00 00 89 4E 48 C7 46 4C 09 00 00 00");
        auto optionExecPattern = hook::pattern("53 56 8B F1 8B 86 88 01 00 00 33 DB 3B C3 74 ? 8B 40 10 83 E0 07 83 F8 02");
        auto optionLabelsPattern = hook::pattern("56 57 8B F9 33 F6 39 77 4C 7E ? 53 8D 9F 60 01 00 00 8B 0B BA 01 00 00 00");
        auto setCountPattern = hook::pattern("8B 89 50 45 00 00 85 C9 74 ? E9 ? ? ? ? C2 04 00 CC CC CC CC CC CC CC CC CC CC CC CC CC CC 8B 89 50 45 00 00 85 C9 74 ? E9 ? ? ? ?");
        auto setLabelPattern = hook::pattern("8B 89 50 45 00 00 85 C9 74 ? E9 ? ? ? ? C2 14 00 CC CC CC CC CC CC");
        auto setSelectionPattern = hook::pattern("8B 89 50 45 00 00 85 C9 74 ? E9 ? ? ? ? C2 08 00 CC CC CC CC CC CC CC CC CC CC CC CC CC CC 8B 89 50 45 00 00 85 C9 74 ? E9 ? ? ? ? C3");
        auto drawTextPattern = hook::pattern("A1 ? ? ? ? 80 B8 9C 04 01 00 00 56 8B F1 0F 85 ? ? ? ? 83 78 68 00 75 ? 80 78 6C 00 0F 85 ? ? ? ? 57 8B 7C 24 1C 8B 47 18 83 F8 04 0F 83 ? ? ? ?");
        auto hoverPattern = hook::pattern("8B 89 50 45 00 00 85 C9 74 ? E9 ? ? ? ? 83 C8 FF C3 CC CC CC CC CC CC CC CC CC CC CC CC CC");
        auto renderLabelPattern = hook::pattern("55 8B EC 83 E4 F0 83 EC 24 8B 45 08 53 56 8B F1 8D 04 40 8B 84 C6 64 02 00 00 F3 0F 10 04 C5 ? ? ? ?");
        auto messagePattern = hook::pattern("0F B6 44 24 04 81 EC 14 01 00 00 55 57 8D 7C 81 54 33 ED 39 2F 75 ? 5F");
        auto acceptPattern = hook::pattern("8B 0D ? ? ? ? 80 B9 50 02 01 00 00 8B 44 24 04 53 56 74 ? 33 F6 EB ?");
        auto helpPattern = hook::pattern("8B 0D ? ? ? ? 80 B9 50 02 01 00 00 8B 44 24 04 74 ? 33 C0 C1 E8 0F 24 01 C2 04 00 8B 0D ? ? ? ?");
        auto backPattern = hook::pattern("8B 0D ? ? ? ? 80 B9 50 02 01 00 00 8B 44 24 04 56 74 ? 8B 0D ? ? ? ?");
        auto navigatePattern = hook::pattern("53 56 57 8B F9 8B 0D ? ? ? ? E8 ? ? ? ? 8B 5C 24 14 8B F0 85 F6");
        auto changePattern = hook::pattern("8B 44 24 10 8B 54 24 0C 50 8B 44 24 0C 52 8B 54 24 0C 50 52 6A FF E8 ? ? ? ?");
        auto destroyPattern = hook::pattern("56 8B F1 8B 86 88 01 00 00 C7 06 ? ? ? ? 85 C0 74 ? 81 60 10 FF DF FF FF");
        auto managerRef = hook::pattern("8B 0D ? ? ? ? 6A 00 6A 0C E8 ? ? ? ? 8B 4E 4C 51");
        auto textRef = hook::pattern("8B 0D ? ? ? ? 52 50 56 57 53 E8 ? ? ? ? 8B 4D 00");
        auto moveSoundPattern = hook::pattern("51 8B 0D ? ? ? ? 6A 00 E8 ? ? ? ? C3");
        destroy = destroyPattern.get_first<uint8_t>();
        change = reinterpret_cast<decltype(change)>(changePattern.get_first());
        initialize = optionInitPattern.get_first<uint8_t>();
        execute = optionExecPattern.get_first<uint8_t>();
        labels = optionLabelsPattern.get_first<uint8_t>();
        lookupMessage = messagePattern.get_first<uint8_t>();
        renderLabel = renderLabelPattern.get_first<uint8_t>();
        hover = hoverPattern.get_first<uint8_t>();
        pMenuManager.SetAddress(*managerRef.get_first<void**>(2));
        pTextManager.SetAddress(*textRef.get_first<void**>(2));
        setCount = reinterpret_cast<decltype(setCount)>(setCountPattern.get_first());
        setLabel = reinterpret_cast<decltype(setLabel)>(setLabelPattern.get_first());
        setSelection = reinterpret_cast<decltype(setSelection)>(setSelectionPattern.get_first());
        drawText = reinterpret_cast<decltype(drawText)>(drawTextPattern.get_first());
        accept = reinterpret_cast<decltype(accept)>(acceptPattern.get_first());
        back = reinterpret_cast<decltype(back)>(backPattern.get_first());
        help = reinterpret_cast<decltype(help)>(helpPattern.get_first());
        navigate = reinterpret_cast<decltype(navigate)>(navigatePattern.get_first());
        pGame.SetAddress(*moveSoundPattern.get_first<void**>(3));
        playMenuSound = reinterpret_cast<decltype(playMenuSound)>(injector::GetBranchDestination(moveSoundPattern.get_first(9)).as_int());
        return true;
    }
}

namespace RE6MenuGeometry
{
    // From the picture to the menu's 1280x720 layout. The game takes the cursor's place in the window as a place in the
    // picture, also when Windows made the window smaller than the picture
    inline bool ToLayout(float& x, float& y, float width, float height)
    {
        if (width <= 0 || height <= 0 || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(width) || !std::isfinite(height)) return false;
        const float scale = (std::min)(width / 1280.0f, height / 720.0f);
        x = (x - (width - 1280.0f * scale) / 2) / scale;
        y = (y - (height - 720.0f * scale) / 2) / scale;
        return true;
    }

    inline int HitRow(float x, float y, float width, float height, int count)
    {
        if (count <= 0 || count > 13 || !ToLayout(x, y, width, height)) return -1;
        if (x < 207 || x >= 1176 || y < 163 || y >= 163 + count * 40) return -1;
        const int row = static_cast<int>((y - 163) / 40);
        return row < count && y < 195 + row * 40 ? row : -1;
    }
}

export namespace RE6Menu
{
    constexpr int MessageBase = 0x6F000000;
    inline HMODULE module = nullptr;
    inline std::set<std::string> joinedIds;
    inline std::function<int(void*)> joinedHover;
    inline SafetyHookInline initializeHook, executeHook, labelsHook, messageHook, destroyHook, renderLabelHook, hoverHook;
    inline std::array<std::string, 13> messages;
    inline std::map<std::pair<uintptr_t, std::string>, std::string> restartValues;
    inline std::atomic<uint32_t> languageGeneration{ 0 };
    inline std::string updateNotice, updateVersion;
    inline bool updateHub = false;

    inline void RememberRestartValues(const RWGTAMenu::Model& model)
    {
        for (const auto& page : model.Pages())
            if (page.plugin)
                for (const auto& setting : page.plugin->file.description.settings)
                    if (setting.HasValue() && setting.apply == "restart")
                        restartValues.try_emplace({ reinterpret_cast<uintptr_t>(page.plugin->module), setting.id },
                            OtherPlugins::Get(*page.plugin, setting));
    }

    inline bool RestartRequired(const RWGTAMenu::Model& model)
    {
        for (const auto& page : model.Pages())
            if (page.plugin)
                for (const auto& setting : page.plugin->file.description.settings)
                {
                    if (!setting.HasValue() || setting.apply != "restart") continue;
                    const auto initial = restartValues.find({ reinterpret_cast<uintptr_t>(page.plugin->module), setting.id });
                    if (initial != restartValues.end() && initial->second != OtherPlugins::Get(*page.plugin, setting)) return true;
                }
        return false;
    }

    inline std::vector<std::string> Wrap(const std::string& text, size_t width = 64)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t characters = 0;
        for (size_t i = 0; i < text.size();)
        {
            const auto first = static_cast<uint8_t>(text[i]);
            const size_t length = first < 0x80 ? 1 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
            if (text[i] == '\n' || characters == width)
            {
                const auto space = line.find_last_of(' ');
                if (text[i] != '\n' && space != std::string::npos)
                {
                    lines.push_back(line.substr(0, space));
                    line.erase(0, space + 1);
                    characters = 0;
                    for (const unsigned char character : line)
                        characters += (character & 0xC0) != 0x80;
                }
                else
                {
                    lines.push_back(std::move(line));
                    line.clear();
                    characters = 0;
                }
                if (text[i] == '\n') { ++i; continue; }
            }
            if (text[i] != '\r' && !(line.empty() && text[i] == ' '))
            {
                line.append(text, i, (std::min)(length, text.size() - i));
                ++characters;
            }
            i += (std::min)(length, text.size() - i);
        }
        if (!line.empty()) lines.push_back(std::move(line));
        return lines;
    }

    // A line of the page: a row of the model, Back (no row) or the update notice (notice)
    struct Item
    {
        std::string label;
        const RWGTAMenu::Row* row = nullptr;
        bool notice = false;
    };

    // Lines the Options list shows at once; every list (plugins, categories, settings) scrolls through them
    constexpr size_t Slots = 9;

    struct Host
    {
        RWGTAMenu::Model model;
        std::vector<Item> items;
        std::vector<std::string> help;
        std::string helpTitle;
        int count = 0;
        size_t page = 0, helpFirst = 0;
        uint32_t language = 0;
        bool open = false, details = false, helpKey = false;
    };
    inline std::unordered_map<void*, Host> hosts;

    inline std::string Language()
    {
        auto language = FixSettings().String("MAIN.TextLanguage");
        if (language.empty() || language == "auto")
        {
            switch (PRIMARYLANGID(GetUserDefaultUILanguage()))
            {
            case LANG_GERMAN: return "de";
            case LANG_FRENCH: return "fr";
            case LANG_ITALIAN: return "it";
            case LANG_SPANISH: return "es";
            default: return "en";
            }
        }
        return language;
    }

    inline std::wstring FormatUpdate(const std::string& version, bool hub)
    {
        auto texts = FixSettings().GetTexts();
        texts.Select(Language());
        auto line = texts.Resolve(hub ? "@update.availablehub" : "@update.availablesite");
        const auto replace = [&line](const char* key, const std::string& value)
        {
            const auto at = line.find(key);
            if (at != std::string::npos) line.replace(at, strlen(key), value);
        };
        replace("{name}", texts.Resolve(FixSettings().GetDescription().name));
        replace("{version}", version);
        replace("{page}", RWGTA::UpdateCheck::Page());
        return asi_settings::text::Widen(line);
    }

    inline const char* __fastcall Message(void* object, void*, uint8_t group, int id)
    {
        const int key = group == 19 && id >= MessageBase - 2816 &&
            id < MessageBase - 2816 + static_cast<int>(messages.size()) ? id + 2816 : id;
        if (key >= MessageBase && key < MessageBase + static_cast<int>(messages.size()))
            return messages[key - MessageBase].c_str();
        return messageHook.unsafe_thiscall<const char*>(object, group, id);
    }

    inline void Text(void* owner, const std::string& value, int x, int y, int size, uint32_t color = 0xFFFFFFFF,
        uint32_t spacing = 0, int width = 0)
    {
        if (value.empty() || !pTextManager.get()) return;
        std::array<uint32_t, 14> style{};
        style[0] = 16;
        style[1] = color;
        style[2] = width ? width : size;
        style[3] = size;
        // Extra space between letters
        style[8] = spacing;
        style[6] = 1;
        style[7] = 16 * (96 ^ 0xFFF) + 1;
        style[10] = 0xF;
        style[11] = 3;
        style[13] = 1;
        NativeMenuLayoutScope layout;
        drawText(pTextManager.get(), owner, value.c_str(), x, y, style.data(), Read<int>(owner, 104), 0);
    }

    // The game's menu captions are capitals with wide letter spacing: the same look for the texts the fix draws next
    // to them (accented Latin-1 letters included).
    inline std::string Caption(const std::string& text, bool spaced = true)
    {
        std::string result;
        for (size_t i = 0; i < text.size();)
        {
            const auto first = static_cast<uint8_t>(text[i]);
            const size_t length = (std::min)(first < 0x80 ? size_t{ 1 } : first < 0xE0 ? size_t{ 2 } : first < 0xF0 ? size_t{ 3 } : size_t{ 4 }, text.size() - i);
            std::string character = text.substr(i, length);
            if (length == 1 && first >= 'a' && first <= 'z')
                character[0] = static_cast<char>(first - 32);
            else if (length == 2 && first == 0xC3)
            {
                const auto second = static_cast<uint8_t>(text[i + 1]);
                if (second >= 0xA0 && second <= 0xBE && second != 0xB7)
                    character[1] = static_cast<char>(second - 0x20);
            }
            if (spaced && !result.empty())
                result += ' ';
            result += character;
            i += length;
        }
        return result;
    }


    // The game's entries are narrower letters with more space between them than its font gives at their height
    // (measured: DISPLAY matches the game's letter for letter at 17 wide, 4 apart)
    constexpr uint32_t RowSpacing = 4;
    constexpr int RowWidth = 17;
    constexpr uint32_t GlowColor = 0x40D04008;
    constexpr int GlowOffsets[8][2]{ { -3, 0 }, { 3, 0 }, { 0, -3 }, { 0, 3 }, { -2, -2 }, { 2, -2 }, { -2, 2 }, { 2, 2 } };

    // The game's entry: spaced capitals in its size, white when selected and its grey otherwise. The selected entry glows
    // blue around its white letters.
    inline void Entry(void* owner, const std::string& text, int x, int y, bool selected)
    {
        if (selected)
            for (const auto& offset : GlowOffsets)
                Text(owner, text, x + offset[0], y + offset[1], 21, GlowColor, RowSpacing, RowWidth);
        Text(owner, text, x, y, 21, selected ? 0xFFFFFFFF : 0xFF757575, RowSpacing, RowWidth);
    }

    // The Camera screen: its rows are higher than those of the Options list, with the names in the second column and
    // the values centered between the arrows
    constexpr int CameraScreen = 14;
    constexpr int CameraTextTop = 138;
    constexpr int CameraLabelX = 376;
    constexpr int CameraValueX = 962;
    constexpr int CameraCharacterWidth = 13;
    inline std::string cameraValue;

    inline int __fastcall RenderLabel(void* object, void*, int row, unsigned part, float* position, int transform, int color)
    {
        if (row >= 0 && row < 13)
        {
            const auto id = Read<int>(object, 612 + row * 24);
            if (id >= MessageBase && id < MessageBase + static_cast<int>(messages.size()))
            {
                const auto label = Caption(messages[id - MessageBase], false);
                const bool selected = Read<int>(object, 556) == row;
                if (Read<int>(object, 544) == CameraScreen)
                {
                    const auto value = Caption(cameraValue, false);
                    const int y = CameraTextTop + row * 40;
                    Entry(object, label, CameraLabelX, y, selected);
                    Entry(object, value, CameraValueX - static_cast<int>(value.size()) * CameraCharacterWidth / 2, y, selected);
                }
                else
                    Entry(object, label, 207, 187 + row * 40, selected);
                return 0;
            }
        }
        return renderLabelHook.unsafe_thiscall<int>(object, row, part, position, transform, color);
    }

    // The page title, after the screen's OPTIONS caption: OPTIONS / PLUGINS, in the caption's blue (ABGR; the text
    // shader brightens it: about 255 * (value / 255) ^ 0.45)
    constexpr uint32_t TitleColor = 0xFFED7623;
    inline void Title(void* owner, const std::string& title)
    {
        Text(owner, Caption("/ " + title), 322, 136, 16, TitleColor);
    }

    inline int __fastcall Hover(void* object, void*)
    {
        if (object == pMenuManager.get() && !RE6Input::Blocked())
        {
            const auto ui = Read<void*>(object, 0x4550);
            const auto window = RE6Input::window.load();
            POINT point{};
            if (ui && window && GetCursorPos(&point) && ScreenToClient(window, &point))
            {
                for (const auto& [owner, host] : hosts)
                {
                    if (Read<uint8_t>(owner, 56) != 2) continue;
                    const int row = RE6MenuGeometry::HitRow(static_cast<float>(point.x), static_cast<float>(point.y),
                        static_cast<float>(GetResX()), static_cast<float>(GetResY()), Read<int>(ui, 552));
                    if (host.open) return host.details ? -1 : row;
                    if (row == host.count) return row;
                }
            }
        }
        if (joinedHover && !RE6Input::Blocked())
        {
            const int row = joinedHover(object);
            if (row != -2) return row;
        }
        return hoverHook.unsafe_thiscall<int>(object);
    }

    inline void Count(int count)
    {
        const auto ui = pMenuManager.get() ? Read<void*>(pMenuManager.get(), 0x4550) : nullptr;
        if (ui && Read<int>(ui, 552) != count) setCount(pMenuManager.get(), count);
    }

    inline MenuList::Window& Window(Host& host)
    {
        return host.model.Window(host.page);
    }

    inline void Populate(Host& host)
    {
        host.items.clear();
        if (host.page >= host.model.Pages().size()) host.page = RWGTAMenu::Model::RootPage;
        for (auto row : host.model.Shown(host.page, true))
        {
            if (!row)
            {
                host.items.push_back({ host.model.Text("menu.back") });
                continue;
            }
            auto label = host.model.Label(*row);
            auto value = host.model.Value(*row);
            if (!value.empty()) label += "  " + value;
            host.items.push_back({ std::move(label), row });
        }
        // The update notice opens from a line above Back at the end of the plugins list
        if (host.page == RWGTAMenu::Model::RootPage && !updateNotice.empty() && FixSettings().Bool("MAIN.CheckForUpdates") &&
            !Window(host).Below() && !host.items.empty())
            host.items.insert(host.items.end() - 1, { host.model.Text("update.title"), nullptr, true });
        for (size_t i = 0; i < host.items.size(); ++i)
        {
            messages[i] = host.items[i].label;
            setLabel(pMenuManager.get(), static_cast<int>(i), MessageBase + static_cast<int>(i), -1, -1, 0);
        }
        Count(static_cast<int>(host.items.size()));
        setSelection(pMenuManager.get(), static_cast<int>(std::min(Window(host).Slot(), host.items.size() - 1)), 0);
    }

    inline const Item* Selected(Host& host)
    {
        const auto slot = Window(host).Slot();
        return slot < host.items.size() ? &host.items[slot] : nullptr;
    }

    // Back: a page returns to the list it was opened from (that row selected), the plugins list closes the menu
    inline void Back(Host& host, void* menu)
    {
        Play(SoundBack, menu);
        if (host.details) host.details = false;
        else
        {
            const auto parent = host.model.Back(host.page);
            if (parent == SIZE_MAX)
            {
                // The Options screen keeps the model open: its Plugins row still reads the texts and joined rows
                host.open = false;
                host.model.OpenMenu(module, Language(), Slots, joinedIds);
                return;
            }
            host.page = parent;
        }
        Populate(host);
    }

    inline void ShowHelp(Host& host, const std::string& title, const std::string& text)
    {
        host.help = Wrap(text);
        host.details = !host.help.empty();
        host.helpFirst = 0;
        host.helpTitle = title;
    }

    // The selected line: left (-1), right (+1) or accept (0), with the game's sounds of its rows
    inline void Change(Host& host, int direction, void* menu)
    {
        const auto* item = Selected(host);
        if (!item) return;
        if (item->notice)
        {
            if (!direction)
            {
                Play(SoundAccept, menu);
                ShowHelp(host, item->label, updateNotice);
            }
            return;
        }
        if (!item->row)
        {
            if (!direction) Back(host, menu);
            return;
        }
        if (RWGTAMenu::Model::Opens(*item->row))
        {
            const auto page = direction ? SIZE_MAX : host.model.Enter(*item->row);
            if (page != SIZE_MAX)
            {
                host.page = page;
                Play(SoundAccept, menu);
            }
        }
        else if (host.model.Change(*item->row, direction, false))
            Play(direction ? SoundValue : SoundAccept, menu);
        Populate(host);
    }

    inline void __fastcall Labels(void* object, void*)
    {
        const auto found = hosts.find(object);
        if (found == hosts.end()) { labelsHook.unsafe_thiscall(object); return; }
        auto& host = found->second;
        if (host.open) { Populate(host); return; }
        // The game's rows alone: it has no text for the Plugins row and would name it after its first text. The row
        // keeps its name while the screen closes
        const auto count = Read<int>(object, 76);
        Write(object, 76, host.count);
        labelsHook.unsafe_thiscall(object);
        Write(object, 76, count);
        messages[12] = host.model.Text("menu.plugins");
        if (Read<uint8_t>(object, 56) <= 2) Count(host.count + 1);
        setLabel(pMenuManager.get(), host.count, MessageBase + 12, -1, -1, 0);
    }

    inline void __fastcall Initialize(void* object, void*)
    {
        hosts.erase(object);
        initializeHook.unsafe_thiscall(object);
        const auto count = Read<int>(object, 76);
        if (count < 1 || count > 9) return;
        auto& host = hosts[object];
        host.count = count;
        host.model.OpenMenu(module, Language(), Slots, joinedIds);
        host.language = languageGeneration.load();
        RememberRestartValues(host.model);
        Labels(object, nullptr);
    }

    inline int __fastcall Execute(void* object, void*)
    {
        RWGTA::UpdateCheck::Tick();
        const auto found = hosts.find(object);
        if (found == hosts.end() || !pMenuManager.get()) return executeHook.unsafe_thiscall<int>(object);
        // The Options screen is on the screen: no rain drops over it
        RainDroplets::MenuOpen(true);
        auto& host = found->second;
        if (host.language != languageGeneration.load())
        {
            host.model.OpenMenu(module, Language(), Slots, joinedIds);
            RememberRestartValues(host.model);
            host.language = languageGeneration.load();
            host.details = false;
            if (!updateVersion.empty()) updateNotice = asi_settings::text::Narrow(FormatUpdate(updateVersion, updateHub));
            if (host.page >= host.model.Pages().size()) host.page = RWGTAMenu::Model::RootPage;
            if (host.open) Populate(host);
        }
        if (Read<uint8_t>(object, 56) != 2)
        {
            const bool reset = Read<uint8_t>(object, 56) == 11 && Read<int>(object, 388) == 0;
            // Leaving the screen with the Plugins row selected: the game still reads the selected row's ID while the
            // screen closes, so the borrowed slot keeps ID 9 for these frames too
            const bool plugins = Read<int>(object, 72) == host.count;
            const size_t offset = 352 + host.count * sizeof(int);
            const auto saved = Read<int>(object, offset);
            if (plugins) Write(object, offset, 9);
            const auto result = executeHook.unsafe_thiscall<int>(object);
            if (plugins) Write(object, offset, saved);
            if (reset && Read<uint8_t>(object, 56) == 2)
                for (const auto& row : host.model.JoinedRows())
                    if (row.plugin && row.setting && row.setting->HasValue())
                    {
                        asi_settings::Slot slot;
                        slot.setting = row.setting;
                        asi_settings::SetDefault(slot);
                        OtherPlugins::Set(*row.plugin, *row.setting, asi_settings::FormatValue(slot));
                    }
            return result;
        }
        if (!host.open && Read<int>(object, 72) == host.count && accept(-1, 1))
        {
            Play(SoundAccept, object);
            host.model.OpenMenu(module, Language(), Slots, joinedIds);
            RememberRestartValues(host.model);
            host.open = true;
            host.page = RWGTAMenu::Model::RootPage;
            Window(host).Reset();
            Populate(host);
            return 0;
        }
        if (host.open)
        {
            DWORD foregroundProcess = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
            const bool helpKey = foregroundProcess == GetCurrentProcessId() && !RE6Input::Blocked() &&
                (((GetAsyncKeyState(VK_F1) & 0x8000) != 0 && !RE6Input::keyboardBlocked.load()) || help(-1));
            const bool detailsPressed = helpKey && !host.helpKey && !RE6Input::Blocked() && !RE6Input::keyboardBlocked.load();
            host.helpKey = helpKey;
            if (host.details)
            {
                if (back(-1) || accept(-1, 1) || detailsPressed)
                {
                    Play(SoundBack, object);
                    host.details = false;
                    Populate(host);
                    return 0;
                }
                const auto pages = (host.help.size() + 8) / 9;
                host.helpFirst = navigate(static_cast<unsigned>(host.helpFirst / 9), static_cast<int>(pages), -1, 0, 0, 0) * 9;
                Count(0);
                Title(object, host.helpTitle);
                for (size_t i = host.helpFirst; i < host.help.size() && i < host.helpFirst + 9; ++i)
                    Text(object, host.help[i], 104, 180 + static_cast<int>(i - host.helpFirst) * 40, 16);
                Text(object, host.model.Text("menu.back"), 104, 650, 16);
                return 0;
            }
            const auto* selected = Selected(host);
            if (detailsPressed && selected && (selected->notice || (selected->row && !RWGTAMenu::Model::Opens(*selected->row))))
            {
                ShowHelp(host, selected->label, selected->notice ? updateNotice : host.model.Help(*selected->row));
                if (host.details)
                {
                    Play(SoundAccept, object);
                    Count(0);
                    return 0;
                }
            }
            if (back(-1)) Back(host, object);
            else
            {
                // An arrow click can also confirm the row. Handle the direction only once.
                int value = 1;
                change(&value, 3, -1, 0);
                if (value != 1)
                    Change(host, value > 1 ? 1 : -1, object);
                else if (accept(-1, 1))
                    Change(host, 0, object);
                else
                {
                    // The game's list navigation (keys, pad, mouse) moves its selection inside the shown lines: a step past
                    // the first or last line scrolls the list by one, wrapping at its ends; a jump (the mouse) selects that line
                    auto& window = Window(host);
                    const auto shown = host.items.size();
                    const auto slot = window.Slot();
                    const auto next = static_cast<size_t>(navigate(static_cast<unsigned>(slot), static_cast<int>(shown), -1, 0, 0, 0));
                    if (next != slot && next < shown)
                    {
                        bool moved = false;
                        if (slot + 1 == shown && next == 0)
                            moved = window.Move(1);
                        else if (slot == 0 && next + 1 == shown)
                            moved = window.Move(-1);
                        else if (next == slot + 1 || next + 1 == slot)
                            moved = window.Move(next > slot ? 1 : -1);
                        else
                            moved = window.Point(next);
                        if (moved) Play(SoundMove, object);
                    }
                }
            }
            if (host.open)
            {
                Populate(host);
                Title(object, host.model.Pages()[host.page].title);
                const auto* item = Selected(host);
                if (item && item->row && !RWGTAMenu::Model::Opens(*item->row))
                {
                    const auto help = Wrap(host.model.Help(*item->row), 100);
                    for (size_t i = 0; i < help.size() && i < 3; ++i)
                        Text(object, help[i], 104, 550 + static_cast<int>(i) * 22, 16);
                    if (help.size() > 3)
                        Text(object, host.model.Text("menu.helphint"), 104, 616, 16);
                }
                if (RestartRequired(host.model)) Text(object, host.model.Text("menu.restartwarning"), 104, 650, 16);
                return 0;
            }
            // Back on the Plugins row: the game's cursor goes there too, so its next move starts from that row
            Write(object, 72, host.count);
            Labels(object, nullptr);
            setSelection(pMenuManager.get(), host.count, 1);
            return 0;
        }
        // The last native ID slot shares storage with reset confirmation. Borrow it only during active navigation.
        // ID 9 is no native option and has no help line, so the game's footer shows none for the Plugins row.
        const size_t offset = 352 + host.count * sizeof(int);
        const auto saved = Read<int>(object, offset);
        Write(object, offset, 9);
        Write(object, 76, host.count + 1);
        const auto result = executeHook.unsafe_thiscall<int>(object);
        Write(object, 76, host.count);
        Write(object, offset, saved);
        if (Read<uint8_t>(object, 56) == 2 && Read<int>(object, 72) == host.count)
            Text(object, host.model.Text("menu.pluginshelp"), 104, 652, 16, 0xFFCCCCCC);
        if (!updateNotice.empty() && FixSettings().Bool("MAIN.CheckForUpdates"))
            Text(object, host.model.Text("update.short"), 104, 585, 16);
        return result;
    }

    inline void* __fastcall Destroy(void* object, void*, char flags)
    {
        if (hosts.erase(object)) RainDroplets::MenuOpen(false);
        return destroyHook.unsafe_thiscall<void*>(object, flags);
    }

    inline void Install(HMODULE ownModule)
    {
        module = ownModule;
        FixSettings().OnChange("MAIN.TextLanguage", []() { ++languageGeneration; });
        for (const auto& setting : FixSettings().GetDescription().settings)
            if (setting.HasValue() && setting.apply == "restart")
                restartValues.try_emplace({ reinterpret_cast<uintptr_t>(ownModule), setting.id }, FixSettings().Get(setting.id));
        Bind();
        initializeHook = safetyhook::create_inline(initialize, Initialize);
        executeHook = safetyhook::create_inline(execute, Execute);
        labelsHook = safetyhook::create_inline(labels, Labels);
        messageHook = safetyhook::create_inline(lookupMessage, Message);
        destroyHook = safetyhook::create_inline(destroy, Destroy);
        renderLabelHook = safetyhook::create_inline(renderLabel, RenderLabel);
        hoverHook = safetyhook::create_inline(hover, Hover);
        RWGTA::UpdateCheck::Config updates;
        updates.pluginId = "ResidentEvil6.FusionFix";
        updates.fileVersion = rsc_FileVersion;
        updates.settings = &FixSettings();
        updates.playable = []()
        {
            return std::any_of(hosts.begin(), hosts.end(), [](const auto& entry)
            {
                return Read<uint8_t>(entry.first, 56) == 2 && (Read<uint32_t>(entry.first, 16) & 7) == 2;
            });
        };
        updates.show = [](const std::wstring& notice) { updateNotice = asi_settings::text::Narrow(notice); };
        updates.format = [](const std::string& version, bool hub)
        {
            updateVersion = version;
            updateHub = hub;
            return FormatUpdate(version, hub);
        };
        RWGTA::UpdateCheck::Init(std::move(updates));
    }
}

export namespace RE6CameraMenu
{
    struct Host
    {
        RWGTAMenu::Model model;
        std::vector<std::string> help;
        size_t helpFirst = 0;
        uint32_t language = 0;
        bool details = false, helpKey = false;
        void* hiddenUI = nullptr;
        void* hiddenParts = nullptr;
        std::array<uint8_t, 18> visibility{};
    };
    inline std::unordered_map<void*, Host> hosts;
    inline SafetyHookInline initializeHook, executeHook, labelsHook, footerHook, destroyHook, navigateHook, visibilityHook, categoriesHook;
    inline thread_local void* navigating = nullptr;
    constexpr int NativeRows = 11;

    inline void Open(Host& host)
    {
        host.model.OpenMenu(RE6Menu::module, RE6Menu::Language(), RE6Menu::Slots, { "MAIN.FOVFactor" });
        host.language = RE6Menu::languageGeneration.load();
    }

    inline const RWGTAMenu::Row* Row(const Host& host)
    {
        for (const auto& row : host.model.JoinedRows())
            if (row.setting && row.setting->id == "MAIN.FOVFactor") return &row;
        return nullptr;
    }

    inline void* CameraUI()
    {
        const auto manager = pMenuManager.get();
        const auto ui = manager ? RE6Menu::Read<void*>(manager, 0x4550) : nullptr;
        return ui && RE6Menu::Read<int>(ui, 544) == RE6Menu::CameraScreen ? ui : nullptr;
    }

    inline void HelpVisibility(Host& host, bool hide)
    {
        const auto ui = CameraUI();
        const auto parts = ui ? RE6Menu::Read<void*>(ui, 532) : nullptr;
        const auto count = ui ? RE6Menu::Read<unsigned>(ui, 504) : 0;
        if (hide && !host.hiddenUI && parts && count >= host.visibility.size())
        {
            host.hiddenUI = ui;
            host.hiddenParts = parts;
            for (unsigned i = 0; i < host.visibility.size(); ++i)
            {
                host.visibility[i] = RE6Menu::Read<uint8_t>(parts, 160 * i + 4);
                visibilityHook.unsafe_thiscall(ui, char{ 0 }, i);
            }
        }
        else if (!hide && host.hiddenUI)
        {
            if (ui == host.hiddenUI && parts == host.hiddenParts && count >= host.visibility.size())
                for (unsigned i = 0; i < host.visibility.size(); ++i)
                    visibilityHook.unsafe_thiscall(ui, static_cast<char>(host.visibility[i]), i);
            host.hiddenUI = host.hiddenParts = nullptr;
        }
    }

    inline int __fastcall Visibility(void* ui, void*, char visible, unsigned part)
    {
        for (auto& [object, host] : hosts)
            if (host.hiddenUI == ui && RE6Menu::Read<void*>(ui, 532) == host.hiddenParts && part < host.visibility.size())
            {
                host.visibility[part] = static_cast<uint8_t>(visible);
                visible = 0;
                break;
            }
        return visibilityHook.unsafe_thiscall<int>(ui, visible, part);
    }

    inline void __fastcall Categories(void* ui, void*)
    {
        if (ui == CameraUI())
            for (const auto& [object, host] : hosts)
            {
                if (host.details) return;
                const auto selected = RE6Menu::Read<int>(ui, 556);
                if (selected == NativeRows)
                {
                    RE6Menu::Write(ui, 556, NativeRows - 1);
                    categoriesHook.unsafe_thiscall(ui);
                    RE6Menu::Write(ui, 556, selected);
                    return;
                }
            }
        categoriesHook.unsafe_thiscall(ui);
    }

    inline void Labels(void* object)
    {
        labelsHook.unsafe_thiscall(object);
        const auto found = hosts.find(object);
        if (found == hosts.end()) return;
        auto& host = found->second;
        if (RE6Menu::Read<uint8_t>(object, 56) > 2) { RE6Menu::Count(NativeRows); return; }
        HelpVisibility(host, host.details);
        if (host.details) { RE6Menu::Count(0); return; }
        if (const auto row = Row(host))
        {
            RE6Menu::messages[11] = host.model.Label(*row);
            RE6Menu::cameraValue = host.model.Value(*row);
            // The arrows the game draws: 1 = left, 2 = right
            const float value = FixSettings().Float("MAIN.FOVFactor");
            const int arrows = (value > row->setting->min ? 1 : 0) | (value < row->setting->max ? 2 : 0);
            RE6Menu::Count(NativeRows + 1);
            RE6Menu::setLabel(pMenuManager.get(), NativeRows, RE6Menu::MessageBase + 11, -1, arrows, 0);
        }
    }

    inline void __fastcall NativeLabels(void* object, void*) { Labels(object); }

    inline int __fastcall Initialize(void* object, void*)
    {
        hosts.erase(object);
        const auto result = initializeHook.unsafe_thiscall<int>(object);
        if (RE6Menu::Read<int>(object, 76) != NativeRows) return result;
        auto& host = hosts[object];
        Open(host);
        if (!Row(host)) { hosts.erase(object); return result; }
        Labels(object);
        return result;
    }

    inline int __fastcall Footer(void* object, void*)
    {
        const auto found = hosts.find(object);
        if (found != hosts.end() && RE6Menu::Read<uint8_t>(object, 56) == 2 &&
            (found->second.details || RE6Menu::Read<int>(object, 72) == NativeRows))
        {
            const auto selected = RE6Menu::Read<int>(object, 72);
            RE6Menu::Write(object, 72, 0);
            const auto result = footerHook.unsafe_thiscall<int>(object);
            RE6Menu::Write(object, 72, selected);
            RE6Menu::Write(object, 208, 0);
            RE6Menu::Write(object, 212, 0);
            return result;
        }
        return footerHook.unsafe_thiscall<int>(object);
    }

    inline unsigned __stdcall Navigate(unsigned selected, int count, int player, int mask, int first, char mode)
    {
        if (navigating && hosts.contains(navigating) && count == NativeRows && RE6Menu::Read<uint8_t>(navigating, 56) == 2)
            ++count;
        return navigateHook.unsafe_stdcall<unsigned>(selected, count, player, mask, first, mode);
    }

    // The game finds its own rows by their name and by the arrows. It has no name to find on the added row, and rows
    // under the help page must not react. -2: the game decides
    inline int Hover(void* manager)
    {
        if (manager != pMenuManager.get()) return -2;
        const auto ui = RE6Menu::Read<void*>(manager, 0x4550);
        if (!ui || RE6Menu::Read<int>(ui, 544) != RE6Menu::CameraScreen) return -2;
        const auto window = RE6Input::window.load();
        POINT point{};
        if (!window || !GetCursorPos(&point) || !ScreenToClient(window, &point)) return -2;
        for (const auto& [object, host] : hosts)
        {
            if (RE6Menu::Read<uint8_t>(object, 56) != 2) continue;
            if (host.details) return -1;
            float x = static_cast<float>(point.x);
            float y = static_cast<float>(point.y);
            constexpr float Middle = RE6Menu::CameraTextTop + NativeRows * 40.0f;
            if (Row(host) && RE6MenuGeometry::ToLayout(x, y, static_cast<float>(GetResX()), static_cast<float>(GetResY())) &&
                x >= RE6Menu::CameraLabelX - 16 && x < 700.0f && std::abs(y - Middle) < 14.0f)
                return NativeRows;
        }
        return -2;
    }

    inline void Draw(void* object, Host& host)
    {
        const auto row = Row(host);
        if (!row) return;
        if (host.details)
        {
            RE6Menu::Title(object, host.model.Label(*row));
            for (size_t i = host.helpFirst; i < host.help.size() && i < host.helpFirst + 9; ++i)
                RE6Menu::Text(object, host.help[i], 104, 180 + static_cast<int>(i - host.helpFirst) * 40, 16);
            RE6Menu::Text(object, host.model.Text("menu.back"), 104, 650, 16);
        }
        else if (RE6Menu::Read<int>(object, 72) == NativeRows)
        {
            const auto help = RE6Menu::Wrap(host.model.Help(*row), 100);
            for (size_t i = 0; i < help.size() && i < 2; ++i)
                RE6Menu::Text(object, help[i], 104, 632 + static_cast<int>(i) * 22, 16);
            if (help.size() > 2)
                RE6Menu::Text(object, host.model.Text("menu.helphint"), 1000, 100, 16);
        }
        if (RE6Menu::RestartRequired(host.model)) RE6Menu::Text(object, host.model.Text("menu.restartwarning"), 104, 680, 16);
    }

    inline int __fastcall Execute(void* object, void*)
    {
        const auto found = hosts.find(object);
        if (found == hosts.end()) return executeHook.unsafe_thiscall<int>(object);
        auto& host = found->second;
        if (host.language != RE6Menu::languageGeneration.load()) { Open(host); host.details = false; }
        if (RE6Menu::Read<uint8_t>(object, 56) != 2) return executeHook.unsafe_thiscall<int>(object);
        const auto row = Row(host);
        if (!row) return executeHook.unsafe_thiscall<int>(object);
        DWORD foregroundProcess = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
        const bool down = foregroundProcess == GetCurrentProcessId() && !RE6Input::Blocked() &&
            (((GetAsyncKeyState(VK_F1) & 0x8000) && !RE6Input::keyboardBlocked.load()) || RE6Menu::help(-1));
        const bool pressed = down && !host.helpKey;
        host.helpKey = down;
        if (host.details)
        {
            if (RE6Menu::back(-1) || RE6Menu::accept(-1, 0) || pressed)
            {
                RE6Menu::Play(RE6Menu::SoundBack, object);
                host.details = false;
            }
            else
            {
                const auto pages = static_cast<int>((host.help.size() + 8) / 9);
                host.helpFirst = RE6Menu::navigate(static_cast<unsigned>(host.helpFirst / 9), pages, -1, 0, 0, 0) * 9;
            }
            Labels(object); Draw(object, host);
            return 0;
        }
        if (RE6Menu::Read<int>(object, 72) == NativeRows)
        {
            if (pressed)
            {
                host.help = RE6Menu::Wrap(host.model.Help(*row)); host.helpFirst = 0; host.details = !host.help.empty();
                if (host.details) RE6Menu::Play(RE6Menu::SoundAccept, object);
            }
            else if (RE6Menu::back(-1))
            {
                RE6Menu::Write(object, 72, 0);
                return executeHook.unsafe_thiscall<int>(object);
            }
            else
            {
                // As on the game's own rows: a move to another row (keys, pad, mouse), else a change of the value, which
                // includes a click on one of the row's arrows
                const auto selected = RE6Menu::navigate(NativeRows, NativeRows + 1, -1, 0, 0, 0);
                if (selected != NativeRows)
                {
                    RE6Menu::Write(object, 72, static_cast<int>(selected));
                    RE6Menu::setSelection(pMenuManager.get(), static_cast<int>(selected), 1);
                    RE6Menu::Play(RE6Menu::SoundMove, object);
                }
                else
                {
                    int direction = 1;
                    RE6Menu::change(&direction, 3, -1, 0);
                    if (direction != 1 && host.model.Change(*row, direction > 1 ? 1 : -1, false))
                        RE6Menu::Play(RE6Menu::SoundValue, object);
                }
            }
            Labels(object);
            if (!host.details) Footer(object, nullptr);
            Draw(object, host);
            return 0;
        }
        const auto previous = navigating;
        navigating = object;
        const auto result = executeHook.unsafe_thiscall<int>(object);
        navigating = previous;
        Draw(object, host);
        return result;
    }

    inline void* __fastcall Destroy(void* object, void*, char flags)
    {
        if (const auto found = hosts.find(object); found != hosts.end()) HelpVisibility(found->second, false);
        hosts.erase(object);
        return destroyHook.unsafe_thiscall<void*>(object, flags);
    }

    inline void Install()
    {
        auto initialize = hook::pattern("56 8B F1 C7 46 48 00 00 00 00 B9 0B 00 00 00 89 4E 4C A1 ? ? ? ? 8B 50 20");
        auto execute = hook::pattern("51 56 8B F1 8B 46 38 25 FF 00 00 00 57 83 F8 5C 0F 87 ? ? ? ? 0F B6 80 ? ? ? ? FF 24 85 ? ? ? ? 6A 00 E8 ? ? ? ? FE 46 38 E9 ? ? ? ? 6A 00 E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? FE 46 38 E9 ? ? ? ? 6A FF E8 ? ? ? ? 84 C0 74 ? 8B CE E8 ? ? ? ? C6 46 41 01 C6 46 38 5A E9 ? ? ? ? 8B 4E 4C 8B 56 48 6A 00 6A 00 6A 00 6A FF 51 52 8B CE E8 ? ? ? ? 8B 4E 48 89 44 24 08 3B C8 74 ? 6A 01 89 46 48 8B 0D ? ? ? ? 50 E8 ? ? ? ? 8B CE E8 ? ? ? ? E9 ? ? ? ? 8B 84 8E 60 01 00 00 6A 00 89 44 24 0C 8B 94 8E 8C 01 00 00");
        auto labels = hook::pattern("83 EC 08 53 56 8B D9 33 F6 39 73 4C 0F 8E ? ? ? ? 55 57 EB ? 8D A4 24 00 00 00 00 8D 49 00 8B 84 B3 8C 01 00 00");
        auto footer = hook::pattern("53 55 56 8B D9 57 8D AB B8 01 00 00 BF ? ? ? ? BE BC 01 00 00 0F BF 07");
        auto navigate = hook::pattern("53 56 57 8B F9 8B 0D ? ? ? ? E8 ? ? ? ? 8B 5C 24 14 8B F0 85 F6");
        auto categories = hook::pattern("55 8B EC 83 E4 F0 83 EC 54 53 56 8B F1 83 BE 20 02 00 00 0E 57 0F 85");
        auto visibility = hook::pattern("8B 44 24 08 3B 81 F8 01 00 00 73 20 8A 54 24 04 8D 04 80 C1 E0 05 03 81 14 02 00 00");
        auto table = hook::pattern("C7 06 ? ? ? ? C7 86 B8 01 00 00 00 00 00 00");
        const auto vtable = *table.get_first<uintptr_t*>(2);
        const auto entries = reinterpret_cast<const uintptr_t*>(vtable);
        initializeHook = safetyhook::create_inline(initialize.get_first(), Initialize);
        executeHook = safetyhook::create_inline(execute.get_first(), Execute);
        labelsHook = safetyhook::create_inline(labels.get_first(), NativeLabels);
        footerHook = safetyhook::create_inline(footer.get_first(), Footer);
        navigateHook = safetyhook::create_inline(navigate.get_first(), Navigate);
        destroyHook = safetyhook::create_inline(entries[0], Destroy);
        visibilityHook = safetyhook::create_inline(visibility.get_first(), Visibility);
        categoriesHook = safetyhook::create_inline(categories.get_first(), Categories);
        RE6Menu::joinedIds.insert("MAIN.FOVFactor");
        RE6Menu::joinedHover = Hover;
    }
}
