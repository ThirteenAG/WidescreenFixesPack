module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "NativeTextHooks.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RainDroplets.hpp"


export module NativeText;

import Hud;
import Renderer;

export namespace NeoText
{
    struct Template
    {
        std::array<uint8_t, 1204> Node{};
        uintptr_t Root = 0;
        uintptr_t Scene = 0;
        uintptr_t Edi = 0;
        uintptr_t Esi = 0;
        bool Ready = false;
    };

    struct TutorialText
    {
        const void* Node{};
        std::wstring Keyboard;
        std::wstring Pad;
    };

    inline SafetyHookMid TextHook, ActionHook, BindingColumnHook, BindingTextHook;
    inline thread_local bool BindingPrimary = false;
    // The Controls page's key names and the controller binding of the same cell; a key is bound once on the page
    inline std::mutex BindingMutex;
    inline std::map<std::wstring, int, std::less<>> BindingTexts;    // the binding row, -1 for the secondary column
    inline SafetyHookInline TutorialTextHook;
    inline thread_local std::array<TutorialText, 32> TutorialTexts;
    inline thread_local size_t NextTutorialText = 0;
    inline int (__thiscall* NativeBindingText)(void*, uint16_t) = nullptr;
    inline const int16_t* InputTagRows = nullptr;
    inline const int32_t* PadBindings = nullptr;
    inline uintptr_t NativeDraw = 0;
    inline thread_local bool Painting = false;
    inline thread_local Template Current;
    inline thread_local Template OptionText;
    inline thread_local Template PromptText;
    inline thread_local Template ValueText;
    inline thread_local std::wstring ValueWords;
    // A value text of the game's Options page drawn with other words (the Resolution option's mode)
    inline bool (*OptionValueText)(uint32_t text, std::wstring& out) = nullptr;
    inline thread_local std::wstring Prompt, Title;
    inline std::wstring (*UpdateNotice)() = nullptr;
    inline std::map<std::string, std::string> Startup;
    inline std::mutex RestartMutex;
    inline std::atomic<bool> RestartPending{ false };
    inline std::atomic<bool> CheckForUpdates{ false };
    inline std::mutex LanguageMutex;
    inline std::string Language = "en";
    inline bool LanguagePending = true;

    enum class Input : int16_t { Up = 1, Down, Left, Right, Select, Cancel };
    enum class Menu { Options, Plugins };
    enum class OptionsScreen { None, Title, Pause };
    constexpr size_t RowsPerPage = 6;     // the rows of a list (Back included); every list scrolls through them
    constexpr uint32_t LanguagesLabel = 0x1E9A;
    constexpr uint32_t OptionsTitle = 7820;     // the page's title and the big faded copy of it behind
    constexpr uint32_t OptionsHelp = 0x2058;
    constexpr uint32_t SubtitlesLabel = 7860;
    constexpr uint32_t PauseOptionsHelp = 9307;
    inline RWGTAMenu::Model Plugins;
    inline std::recursive_mutex MenuMutex;
    inline uintptr_t OptionsRoot = 0;
    inline Menu Page = Menu::Options;
    inline OptionsScreen Source = OptionsScreen::None;
    inline bool PluginsSelected = false;
    inline size_t Shown = RWGTAMenu::Model::RootPage;    // the list: the plugins list, a plugin's page or a category
    // The wheel's notches from the window (the remainder kept); the last frame a menu script drew
    inline std::atomic<int> Wheel{ 0 };
    inline MenuList::WheelNotches Notches;
    inline std::atomic<ULONGLONG> LastMenuRoot{ 0 };
    inline void ApplyLanguage();
    inline void DrawMenu(bool paused);
    inline std::wstring PageTitle();

    inline bool IsOptions(const char* name)
    {
        return NeoHud::Contains(name, "gm_options_PC.lou");
    }

    inline void ShowPage(Menu page)
    {
        Page = page;
        NeoHud::OptionsSubpageVisible.store(Source == OptionsScreen::Title && page != Menu::Options, std::memory_order_relaxed);
    }

    inline std::string CurrentLanguage()
    {
        const std::lock_guard lock(LanguageMutex);
        return Language;
    }

    inline std::string MenuText(const char* key, const char* fallback)
    {
        ApplyLanguage();
        const auto text = FixSettings().GetTexts().Resolve(key);
        return text == key || text.empty() ? fallback : text;
    }

    inline int32_t* ScriptInteger(uintptr_t root, const char* key)
    {
        // Louie's script variables are a linked list of name/value pairs.
        auto variable = *reinterpret_cast<uint8_t**>(root + 388);
        while (variable)
        {
            const auto name = *reinterpret_cast<const char* const*>(variable);
            if (name && std::strcmp(name, key) == 0)
                return reinterpret_cast<int32_t*>(variable + 4);
            variable = *reinterpret_cast<uint8_t**>(variable + 16);
        }
        return nullptr;
    }

    inline OptionsScreen ScreenFor(uintptr_t root, const char* name)
    {
        if (IsOptions(name))
            return OptionsScreen::Title;
        if (!NeoHud::Contains(name, "pause_screen_PC.lou") || *reinterpret_cast<const int32_t*>(root + 12) != 8)
            return OptionsScreen::None;
        const auto selection = ScriptInteger(root, "nSelectionState");
        // The pause script uses 2, 3, 4, 0 and 7 for its five PC options on frame 8.
        if (selection && (*selection == 0 || *selection == 7 || (*selection >= 2 && *selection <= 4)))
            return OptionsScreen::Pause;
        return OptionsScreen::None;
    }

    inline Input MenuInput(int16_t message, bool paused)
    {
        if (paused)
        {
            switch (message)
            {
                case 1: return Input::Up;
                case 2: return Input::Down;
                case 11: return Input::Left;
                case 12: return Input::Right;
                case 4: return Input::Select;
                case 5: return Input::Cancel;
                default: return {};
            }
        }
        return static_cast<Input>(message);
    }

    // Up/Down move by a row (the window follows, wrapping like the game's lists), Select opens a list, changes a value
    // or goes back on the Back row, Left/Right change values, Cancel goes back to the row it came from
    inline void Navigate(Input input)
    {
        auto& window = Plugins.Window(Shown);
        if (input == Input::Up || input == Input::Down)
        {
            window.Move(input == Input::Up ? -1 : 1);
            return;
        }
        if (input == Input::Cancel)
        {
            const auto parent = Plugins.Back(Shown);
            if (parent == SIZE_MAX)
                ShowPage(Menu::Options);
            else
                Shown = parent;
            return;
        }
        const auto rows = Plugins.Shown(Shown, true);
        const auto slot = window.Slot();
        if (slot >= rows.size())
            return;
        const auto row = rows[slot];
        if (!row)
        {
            if (input == Input::Select)
                Navigate(Input::Cancel);
        }
        else if (RWGTAMenu::Model::Opens(*row))
        {
            if (input == Input::Select)
                if (const auto target = Plugins.Enter(*row); target != SIZE_MAX)
                    Shown = target;
        }
        else
            Plugins.Change(*row, input == Input::Select ? 0 : input == Input::Left ? -1 : 1, Source == OptionsScreen::Pause);
    }

    // The wheel (one row per notch), Page Up/Down and Home/End, read while the list is drawn
    inline void Scroll()
    {
        auto& window = Plugins.Window(Shown);
        const int wheel = Wheel.exchange(0);
        for (int i = 0; i < std::abs(wheel); ++i)
            window.Scroll(wheel > 0 ? -1 : 1);
        static bool held[4]{};
        constexpr int keys[]{ VK_PRIOR, VK_NEXT, VK_HOME, VK_END };
        const auto game = NeoRenderer::Window.load();
        const bool focused = game && GetForegroundWindow() == game;
        for (int i = 0; i < 4; ++i)
        {
            const bool down = focused && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
            if (down && !held[i])
            {
                if (i < 2)
                    window.Page(i ? 1 : -1);
                else
                    window.Edge(i == 3 ? 1 : -1);
            }
            held[i] = down;
        }
    }

    inline void Message(UINT message, WPARAM wParam)
    {
        if (message == WM_MOUSEWHEEL && Page != Menu::Options && OptionsRoot)
            Wheel += Notches.Take(GET_WHEEL_DELTA_WPARAM(wParam));
    }

    inline bool HandleOptionAction(uintptr_t root, int16_t message)
    {
        if (message < 1 || message > 12 || !(*reinterpret_cast<const uint32_t*>(root + 612) & 1))
            return false;
        const auto name = *reinterpret_cast<const char**>(root + 632);
        const auto source = ScreenFor(root, name);
        if (source == OptionsScreen::None)
            return false;
        const bool paused = source == OptionsScreen::Pause;
        const auto input = MenuInput(message, paused);
        if (input < Input::Up || input > Input::Cancel)
            return false;

        const std::lock_guard lock(MenuMutex);
        struct RecentInput
        {
            Input message{};
            ULONGLONG at{};
        };
        static RecentInput previous;
        if (OptionsRoot != root || Source != source)
        {
            OptionsRoot = root;
            Source = source;
            PluginsSelected = false;
            ShowPage(Menu::Options);
            previous = {};
        }
        // Louie can send the same menu edge several times before the next input sample.
        const auto now = GetTickCount64();
        if (input == previous.message && now - previous.at < 80)
            return true;
        previous = { input, now };
        if (Page != Menu::Options)
        {
            Plugins.SelectLanguage(CurrentLanguage());
            Navigate(input);
            return true;
        }
        const auto selection = ScriptInteger(root, paused ? "nSelectionState" : "MenuSelection");
        if (!selection)
            return false;
        const int first = paused ? 2 : 1;
        const int last = paused ? 7 : 4;
        if (!PluginsSelected)
        {
            if ((input == Input::Down && *selection == last) || (input == Input::Up && *selection == first))
            {
                PluginsSelected = true;
                return true;
            }
            if (input == Input::Cancel)
                OptionsRoot = 0;
            return false;
        }
        if (input == Input::Select)
        {
            Plugins.OpenMenu(NeoRenderer::ThisModule(), CurrentLanguage(), RowsPerPage);
            Shown = RWGTAMenu::Model::RootPage;
            Plugins.Window(Shown).Reset();
            Notches.Clear();
            Wheel = 0;
            ShowPage(Menu::Plugins);
            return true;
        }
        if (input == Input::Cancel)
        {
            PluginsSelected = false;
            OptionsRoot = 0;
            return false;
        }
        if (input == Input::Up || input == Input::Down)
        {
            PluginsSelected = false;
            // Let Louie perform the original wrap and update its animation and sound.
            *selection = input == Input::Up ? first : last;
            return false;
        }
        return true;
    }

    inline void DispatchOptionAction(SafetyHookContext& regs)
    {
        // Louie has resolved the device action to a message for this root. -1 means there is no message to send.
        if (HandleOptionAction(regs.esi, static_cast<int16_t>(regs.eax)))
            regs.eax |= 0xFFFF;
    }

    inline void ReadLanguage()
    {
        const std::lock_guard lock(LanguageMutex);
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
        Language = language;
        LanguagePending = true;
    }

    inline void ApplyLanguage()
    {
        const std::lock_guard lock(LanguageMutex);
        if (LanguagePending)
        {
            FixSettings().GetTexts().Select(Language);
            LanguagePending = false;
        }
    }

    inline void RefreshRestartRequirement()
    {
        const std::lock_guard lock(RestartMutex);
        RestartPending.store(std::ranges::any_of(Startup, [](const auto& setting)
        {
            return FixSettings().Wanted(setting.first) != setting.second;
        }));
    }

    inline bool NeedsNotice()
    {
        return RestartPending.load() || CheckForUpdates.load();
    }

    inline bool IsNoticeRoot(uintptr_t root)
    {
        const auto name = *reinterpret_cast<const char**>(root + 632);
        return NeoHud::Contains(name, "start_screen") || NeoHud::Contains(name, "gm_") ||
            NeoHud::Contains(name, "pause_screen");
    }

    inline void SaveTemplate(Template& target, const SafetyHookContext& context, uintptr_t root, uintptr_t scene)
    {
        std::memcpy(target.Node.data(), reinterpret_cast<void*>(context.ecx), target.Node.size());
        target.Root = root;
        target.Scene = scene;
        target.Edi = context.edi;
        target.Esi = context.esi;
        target.Ready = true;
    }

    template <typename T>
    inline void SetNode(Template& target, size_t offset, T value)
    {
        std::memcpy(target.Node.data() + offset, &value, sizeof(value));
    }

    // The controller's buttons as Xidi's StandardGamepad mapper numbers them for DirectInput (1 A ... 12 RS), named in
    // the style MAIN.GamepadIcons picks (Auto is Xbox)
    inline constexpr std::array<std::array<std::wstring_view, 13>, 3> PadButtons{ {
        { L"", L"(A)", L"(B)", L"(X)", L"(Y)", L"(LB)", L"(RB)", L"(LT)", L"(RT)", L"(Back)", L"(Start)", L"(LS)", L"(RS)" },
        { L"", L"(Cross)", L"(Circle)", L"(Square)", L"(Triangle)", L"(L1)", L"(R1)", L"(L2)", L"(R2)", L"(Select)", L"(Start)", L"(L3)", L"(R3)" },
        { L"", L"(B)", L"(A)", L"(Y)", L"(X)", L"(L)", L"(R)", L"(ZL)", L"(ZR)", L"(-)", L"(+)", L"(LS)", L"(RS)" },
    } };
    inline std::atomic<int> PadFamily{ 0 };

    inline std::wstring_view PadButton(int button)
    {
        const auto& names = PadButtons[PadFamily.load(std::memory_order_relaxed)];
        return button > 0 && button < static_cast<int>(names.size()) ? names[button] : std::wstring_view{};
    }

    // A controller binding as the Controls page names it: a button, a stick direction (-1 to -4 the left stick
    // left, right, down, up; -5 to -8 the right stick) or a d-pad direction (21 up, 22 right, 23 down, 24 left)
    inline std::wstring BindingName(int binding)
    {
        static constexpr std::array<const wchar_t*, 4> directions{ L"Left", L"Right", L"Down", L"Up" };
        static constexpr std::array<const wchar_t*, 4> dpad{ L"Up", L"Right", L"Down", L"Left" };
        if (binding <= -1 && binding >= -8)
            return std::wstring(binding >= -4 ? L"Left Stick " : L"Right Stick ") + directions[(-binding - 1) % 4];
        if (binding >= 21 && binding <= 24)
            return std::wstring(L"D-Pad ") + dpad[binding - 21];
        const auto button = PadButton(binding);
        return button.size() > 2 ? std::wstring(button.substr(1, button.size() - 2)) : std::wstring{};
    }

    inline std::wstring TutorialButton(wchar_t tag)
    {
        // The game's four PC profiles use the same controller table for these tags
        if (tag < 1 || tag > 25)
            return {};
        const auto row = InputTagRows[tag];
        if (row < 0 || row >= 58)
            return {};
        const auto name = BindingName(PadBindings[row]);
        return name.empty() ? name : L"(" + name + L")";
    }

    inline int __fastcall RememberTutorialText(void* node, void*, const wchar_t** text, int* length)
    {
        const auto callNative = [&]() { return TutorialTextHook.thiscall<int>(node, text, length); };
        if (!*text || *length < 1 || *length >= 1024)
            return callNative();
        const std::wstring_view authored(*text, *length);
        if (std::ranges::none_of(authored, [](wchar_t tag) { return !TutorialButton(tag).empty(); }))
            return callNative();

        // During Set Text the original object still has the keyboard binding context used by the
        // lesson. Prepare its controller text here, then keep the game's keyboard text intact.
        alignas(void*) std::array<uint8_t, 1204> copy;
        std::memcpy(copy.data(), node, copy.size());
        constexpr size_t bufferOffset = 668;
        const auto buffer = reinterpret_cast<const wchar_t*>(copy.data() + bufferOffset);
        std::wstring pad;
        pad.reserve(authored.size());
        for (const auto letter : authored)
        {
            if (const auto button = TutorialButton(letter); !button.empty())
                pad.append(button);
            else if (letter > 0 && letter < L' ')
            {
                const auto size = NativeBindingText(copy.data(), letter);
                if (size > 0 && size_t(size) <= (copy.size() - bufferOffset) / sizeof(wchar_t))
                    pad.append(buffer, size);
                else
                    pad.push_back(letter);
            }
            else
                pad.push_back(letter);
        }
        const auto result = callNative();
        if (*length > 0 && *length <= 1024 && pad.size() <= 1024)
        {
            auto& entry = TutorialTexts[NextTutorialText++ % TutorialTexts.size()];
            std::wstring keyboard(*text, *length);
            if (keyboard.back() == L'\0')
                keyboard.pop_back();
            if (!pad.empty() && pad.back() == L'\0')
                pad.pop_back();
            entry = { node, std::move(keyboard), std::move(pad) };
        }
        return result;
    }

    inline std::wstring_view FindTutorialText(const void* node, std::wstring_view keyboard)
    {
        const TutorialText* matching = nullptr;
        for (const auto& entry : TutorialTexts)
        {
            if (entry.Keyboard != keyboard)
                continue;
            if (entry.Node == node)
                return entry.Pad;
            if (!matching)
                matching = &entry;
        }
        return matching ? std::wstring_view(matching->Pad) : std::wstring_view{};
    }

    inline void PadPrompt(SafetyHookContext& context, uintptr_t root, uintptr_t scene, bool controls)
    {
        const auto node = reinterpret_cast<const uint8_t*>(context.ecx);
        const auto count = *reinterpret_cast<const uint32_t*>(node + 68);
        const auto text = *reinterpret_cast<const wchar_t* const*>(node + 72);
        if (!text || !count || count > 1024)
            return;
        const auto original = std::wstring_view(text, count);
        Prompt.clear();
        if (controls)
        {
            const std::lock_guard lock(BindingMutex);
            if (const auto binding = BindingTexts.find(original); binding != BindingTexts.end())
            {
                SaveTemplate(PromptText, context, root, scene);
                Prompt = binding->second >= 0 ? BindingName(PadBindings[binding->second]) : std::wstring{};
                SetNode(PromptText, 68, static_cast<uint32_t>(Prompt.size()));
                SetNode(PromptText, 72, Prompt.c_str());
                context.ecx = reinterpret_cast<uintptr_t>(PromptText.Node.data());
                return;
            }
        }
        // The controls of a text with binding tags, prepared when its text was set
        Prompt = FindTutorialText(node, original);
        if (Prompt.empty())
            Prompt = original;
        // The menu keys, which have no controller binding: the game accepts with the second button and goes back
        // with the third
        const auto replace = [](std::wstring_view token, std::wstring_view button)
        {
            for (auto at = Prompt.find(token); at != std::wstring::npos; at = Prompt.find(token, at + button.size()))
                Prompt.replace(at, token.size(), button);
        };
        replace(L"(Enter)", PadButton(2));
        replace(L"(Esc)", PadButton(3));
        if (Prompt == original)
            return;
        SaveTemplate(PromptText, context, root, scene);
        SetNode(PromptText, 68, static_cast<uint32_t>(Prompt.size()));
        SetNode(PromptText, 72, Prompt.c_str());
        context.ecx = reinterpret_cast<uintptr_t>(PromptText.Node.data());
    }

    inline void Capture(SafetyHookContext& context)
    {
        const bool wantsNotice = NeedsNotice();
        const bool pad = NeoRenderer::PadPrompts.load();
        if (Painting)
            return;
        const auto root = *reinterpret_cast<uintptr_t*>(context.esp + 4);
        const auto scene = *reinterpret_cast<uintptr_t*>(context.esp + 8);
        if (!root || !scene)
            return;
        if (OptionValueText && OptionValueText(*reinterpret_cast<const uint32_t*>(context.ecx + 80), ValueWords))
        {
            SaveTemplate(ValueText, context, root, scene);
            SetNode(ValueText, 68, static_cast<uint32_t>(ValueWords.size()));
            SetNode(ValueText, 72, ValueWords.c_str());
            context.ecx = reinterpret_cast<uintptr_t>(ValueText.Node.data());
            return;
        }
        const auto name = *reinterpret_cast<const char**>(root + 632);
        const auto screen = ScreenFor(root, name);
        if (screen == OptionsScreen::None && !wantsNotice && !pad)
            return;
        const int width = *reinterpret_cast<int*>(root + 600), height = *reinterpret_cast<int*>(root + 604);
        if (width < 320 || width > 8192 || height < 240 || height > 8192)
            return;
        if (screen != OptionsScreen::None)
        {
            const bool paused = screen == OptionsScreen::Pause;
            const auto textId = *reinterpret_cast<const uint32_t*>(context.ecx + 80);
            const std::lock_guard lock(MenuMutex);
            if (textId == (paused ? SubtitlesLabel : LanguagesLabel))
            {
                SaveTemplate(OptionText, context, root, scene);
                DrawMenu(paused);
            }
            const float y = *reinterpret_cast<const float*>(context.ecx + 36);
            const bool help = paused ? textId == PauseOptionsHelp || y > 0.73f : textId == OptionsHelp;
            if (OptionsRoot == root && Page != Menu::Options && !help)
            {
                // The page's other texts give way to the list; its title (both copies) names the shown list, in
                // capitals like the game's own pages, the big copy narrowed for names longer than theirs
                SaveTemplate(PromptText, context, root, scene);
                if (textId == OptionsTitle && !paused)
                {
                    Title = PageTitle();
                    const auto scale = *reinterpret_cast<const float*>(context.ecx + 628);
                    if (scale > 1.0f)
                        SetNode(PromptText, 628, scale * std::min(1.0f, 17.0f / std::max<size_t>(1, Title.size())));
                    SetNode(PromptText, 44, 0.9f);
                    SetNode(PromptText, 68, static_cast<uint32_t>(Title.size()));
                    SetNode(PromptText, 72, Title.c_str());
                }
                else
                    SetNode(PromptText, 68, uint32_t(0));
                context.ecx = reinterpret_cast<uintptr_t>(PromptText.Node.data());
                return;
            }
        }
        const bool menu = (wantsNotice || pad) && IsNoticeRoot(root);
        if (wantsNotice && menu)
            SaveTemplate(Current, context, root, scene);
        if (pad)
            PadPrompt(context, root, scene, NeoHud::Contains(name, "controls"));
    }

    inline void DrawLine(const Template& source, const std::wstring& text, float x, float y, float width, float scale)
    {
        auto line = source;
        SetNode(line, 32, x);
        SetNode(line, 36, y);
        SetNode(line, 44, width);
        SetNode(line, 48, 0.06f);
        SetNode(line, 68, static_cast<uint32_t>(text.size()));
        SetNode(line, 72, text.c_str());
        SetNode(line, 620, 0.0f);
        SetNode(line, 624, 0.0f);
        SetNode(line, 628, scale);
        Painting = true;
        Invoke(NativeDraw, line.Node.data(), source.Root, source.Scene, source.Edi, source.Esi);
        Painting = false;
    }

    // The fix is named without the game's name in the game's own menu, where the long name doesn't fit
    inline std::string ShortName(std::string name)
    {
        constexpr std::string_view game = "The Matrix: Path of Neo ";
        if (name.starts_with(game))
            name.erase(0, game.size());
        return name;
    }

    // The shown list's name: Plugins, a plugin or a category
    inline std::wstring PageTitle()
    {
        const auto& pages = Plugins.Pages();
        auto title = asi_settings::text::Widen(Shown == RWGTAMenu::Model::RootPage || Shown >= pages.size()
            ? MenuText("@menu.plugins", "Plugins") : ShortName(pages[Shown].title));
        CharUpperBuffW(title.data(), static_cast<DWORD>(title.size()));
        return title;
    }

    inline void DrawMenuText(const std::string& text, float x, float y, float width, float scale = 0.45f)
    {
        DrawLine(OptionText, asi_settings::text::Widen(text), x, y, width, scale);
    }

    inline void DrawMenu(bool paused)
    {
        const auto page = OptionsRoot == OptionText.Root ? Page : Menu::Options;
        const bool selected = OptionsRoot == OptionText.Root && PluginsSelected;
        if (page == Menu::Options)
        {
            const auto plugins = MenuText("@menu.plugins", "Plugins");
            const auto data = OptionText.Node.data();
            const auto x = *reinterpret_cast<const float*>(data + 32);
            const auto y = *reinterpret_cast<const float*>(data + 36);
            const auto scale = *reinterpret_cast<const float*>(data + 628);
            // Its square and the focus on it are drawn with the page's own squares (NeoHud::DrawSquares)
            DrawMenuText(paused && selected ? "> " + plugins : plugins, x, y + (paused ? 0.071f : 0.099f), 0.43f, scale);
        }
        else
        {
            Plugins.SelectLanguage(CurrentLanguage());
            Scroll();
            const auto& pages = Plugins.Pages();
            if (Shown >= pages.size())
                Shown = RWGTAMenu::Model::RootPage;
            const auto back = MenuText("@menu.back", "Back");
            const auto rows = Plugins.Shown(Shown, true);
            const auto& window = Plugins.Window(Shown);
            if (paused)
            {
                const float firstRow = 0.25f, rowStep = 0.058f;
                DrawMenuText(Shown == RWGTAMenu::Model::RootPage ? MenuText("@menu.plugins", "Plugins") : pages[Shown].title,
                    0.19f, 0.15f, 0.67f, 0.63f);
                for (size_t i = 0; i < rows.size(); ++i)
                {
                    const auto row = rows[i];
                    const float y = firstRow + i * rowStep;
                    const bool values = row && !RWGTAMenu::Model::Opens(*row);
                    DrawMenuText((window.Slot() == i ? "> " : "  ") + (row ? Plugins.Label(*row) : back), 0.19f, y,
                        values ? 0.47f : 0.67f);
                    if (values)
                        DrawMenuText(Plugins.Value(*row), 0.66f, y, 0.29f);
                }
                if (window.Above())
                    DrawMenuText("  ...", 0.19f, firstRow - rowStep * 0.8f, 0.2f);
                if (window.Below())
                    DrawMenuText("  ...", 0.19f, firstRow + rows.size() * rowStep - rowStep * 0.35f, 0.2f);
            }
            else
            {
                // The game's sub-pages (Languages, Audio): labels where the Options rows are, each with its square
                // (NeoHud::DrawSquares, the selected one ticked), the values in a column at the right
                const auto data = OptionText.Node.data();
                const float x = *reinterpret_cast<const float*>(data + 32);
                const float scale = *reinterpret_cast<const float*>(data + 628);
                const float rowStep = 0.1035f;
                const float firstRow = *reinterpret_cast<const float*>(data + 36) - 3 * rowStep;
                for (size_t i = 0; i < rows.size(); ++i)
                {
                    const auto row = rows[i];
                    const float y = firstRow + i * rowStep;
                    const bool values = row && !RWGTAMenu::Model::Opens(*row);
                    const auto label = row ? ShortName(Plugins.Label(*row)) : back;
                    // A label longer than the column is narrowed to fit it
                    const float fit = values ? std::min(1.0f, 15.0f / std::max<size_t>(1, label.size())) : 1.0f;
                    DrawMenuText(label, x, y + (1.0f - fit) * 0.03f, values ? 0.29f : 0.5f, scale * fit);
                    if (values)
                        DrawMenuText(Plugins.Value(*row), 0.686f, y, 0.275f, scale);
                }
                // More rows above or below: an ellipsis in the list's text
                if (window.Above())
                    DrawMenuText("...", x, firstRow - rowStep * 0.55f, 0.2f, scale);
                if (window.Below())
                    DrawMenuText("...", x, firstRow + rows.size() * rowStep - rowStep * 0.45f, 0.2f, scale);
            }
        }
        OptionText.Ready = false;
    }

    inline void BeforeRoot(void* root)
    {
        // The game's front end (start logos ip_*, the start screen, options gm_* and the pause screens): no drops
        const auto name = *reinterpret_cast<const char* const*>(static_cast<const uint8_t*>(root) + 632);
        if (NeoHud::Contains(name, "\\gm_") || NeoHud::Contains(name, "\\ip_") || NeoHud::Contains(name, "_screen"))
            LastMenuRoot = GetTickCount64();
        if (NeoHud::Root.options)
        {
            OptionText.Ready = false;
            const std::lock_guard lock(MenuMutex);
            const bool ours = OptionsRoot == reinterpret_cast<uintptr_t>(root);
            if (!ours || Page == Menu::Options)
            {
                NeoHud::Root.rows = NeoHud::RowsNativeAndEntry;
                NeoHud::Root.selected = ours && PluginsSelected ? NeoHud::SelectedEntry : NeoHud::SelectedNative;
            }
            else
            {
                Plugins.SelectLanguage(CurrentLanguage());
                Scroll();
                if (Shown >= Plugins.Pages().size())
                    Shown = RWGTAMenu::Model::RootPage;
                NeoHud::Root.rows = static_cast<int>(Plugins.Shown(Shown, true).size());
                NeoHud::Root.selected = static_cast<int>(Plugins.Window(Shown).Slot());
            }
        }
        if (!Current.Ready || Current.Root != reinterpret_cast<uintptr_t>(root))
            return;
        if (!NeedsNotice() || !IsNoticeRoot(Current.Root))
        {
            Current.Ready = false;
            return;
        }

        ApplyLanguage();
        auto message = CheckForUpdates.load() && UpdateNotice ? UpdateNotice() : std::wstring{};
        if (message.empty() && RestartPending.load())
            message = asi_settings::text::Widen(FixSettings().GetTexts().Resolve("@menu.restartwarning"));
        if (message.empty())
        {
            Current.Ready = false;
            return;
        }
        size_t begin = 0;
        for (unsigned line = 0; begin < message.size() && line < 4; ++line)
        {
            size_t end = std::min(begin + 62, message.size());
            if (end < message.size())
            {
                const auto space = message.rfind(L' ', end);
                if (space != std::wstring::npos && space > begin)
                    end = space;
            }
            DrawLine(Current, message.substr(begin, end - begin), 0.06f, 0.04f + line * 0.045f, 0.88f, 0.35f);
            begin = end;
            while (begin < message.size() && message[begin] == L' ')
                ++begin;
        }
        Current.Ready = false;
    }

    inline void Install()
    {
        ReadLanguage();
        ApplyLanguage();
        FixSettings().OnChange("MAIN.TextLanguage", ReadLanguage);
        for (const auto& setting : FixSettings().GetDescription().settings)
        {
            if (setting.apply == "restart")
                Startup.emplace(setting.id, FixSettings().Wanted(setting.id));
        }
        for (const auto& setting : Startup)
            FixSettings().OnChange(setting.first, RefreshRestartRequirement);
        RefreshRestartRequirement();
        WatchNeoSetting("MAIN.GamepadIcons", [](const std::string& value)
        {
            const int set = std::clamp(std::atoi(value.c_str()), 0, 3);
            PadFamily.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
        });
        WatchNeoSetting("MAIN.CheckForUpdates", [](const std::string& value)
        {
            CheckForUpdates.store(value == "1");
        });
        auto text = hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 81 EC 8C 01 00 00 53 55 8B E9 8B 45 44");
        NativeDraw = reinterpret_cast<uintptr_t>(text.get_first());
        TextHook = safetyhook::create_mid(text.get_first(), Capture);
        auto action = hook::pattern("8B 44 24 04 56 8B F1 66 8B 84 46 94 02 00 00 66 83 F8 FF 74 ? 0F BF C8 FF 35");
        Plugins.RememberRunningSettings(FixSettings());
        ActionHook = safetyhook::create_mid(action.get_first(15), DispatchOptionAction);
        auto formatter = hook::pattern("51 53 56 57 8B ? 0F B7 4C 24 14 8D 44 24 0C 50 51 33 ? 8B ? 89 ? 24 14 E8");
        const auto lookup = injector::GetBranchDestination(formatter.get_first(25), true).as_int();
        auto tags = hook::range_pattern(lookup, lookup + 0x40, "0F BF ? ? ? ? ? ? 83 ? FF");
        InputTagRows = *tags.get_first<const int16_t*>(4);
        auto bindings = hook::pattern("8B 98 ? ? ? ? 89 98 ? ? ? ? 8B 98 ? ? ? ? 89 98 ? ? ? ? 05 E8 00 00 00 4A 75 B0 8B 91");
        PadBindings = *bindings.get_first<const int32_t*>(8);
        NativeBindingText = reinterpret_cast<decltype(NativeBindingText)>(formatter.get_first());
        // The Controls page's text of a binding: while the controller is in use the page draws the controller's
        // binding in the primary column and leaves the secondary column empty
        auto binding = hook::pattern("8B 38 6A 01 8B CE E8 ? ? ? ? 8B 10 85 D2 8D 04 BD 00 00 00 00 74 08");
        BindingColumnHook = safetyhook::create_mid(binding.get_first(13), [](SafetyHookContext& regs)
        {
            BindingPrimary = regs.edx != 0;
        });
        BindingTextHook = safetyhook::create_mid(binding.get_first(0x72), [](SafetyHookContext& regs)
        {
            const auto row = static_cast<int>(regs.edi);
            const auto text = std::wstring_view(reinterpret_cast<const wchar_t*>(regs.esp + 0x18));
            if (row < 0 || row >= 58 || text.empty() || text.size() > 64)
                return;
            const std::lock_guard lock(BindingMutex);
            BindingTexts.insert_or_assign(std::wstring(text), BindingPrimary ? row : -1);
        });
        auto tutorialText = hook::pattern("83 EC 08 53 55 8B 6C 24 14 56 57 8B 7C 24 20 8B 17 8B F1 33 DB 85 D2");
        TutorialTextHook = safetyhook::create_inline(tutorialText.get_first(), RememberTutorialText);
        NeoHud::BeforeRoot = BeforeRoot;
        NeoRenderer::MenuMessage = Message;
        // No drops over the game's menus
        WFP::onGameProcessEvent() += []()
        {
            RainDroplets::MenuOpen(GetTickCount64() - LastMenuRoot.load() < 250);
        };
    }
}
