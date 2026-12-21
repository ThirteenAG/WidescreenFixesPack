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
import Updates;

// The Plugins page: one more button, Plugins, in the game's Options lists (main menu and pause menu). It opens a menu
// of the game's own kind, built like its Game Settings page: the panel, rows of label and value gadgets with their
// arrows, the title and the Back button, so the font, colours, highlight, sounds and mouse handling are the game's.
// The page is menu 40, a number the game leaves unused.
export namespace SniperMenu
{
    constexpr int MenuId = 40;
    constexpr int Slots = 9;
    constexpr int LabelText = 100;  // menu text index of the first row label
    constexpr int HelpText = 120;
    constexpr uint32_t GoTo = 12, Leave = 2;    // menu actions: open a menu, back a layer

    template <typename T = uintptr_t>
    inline T& At(uintptr_t base, int offset) { return *reinterpret_cast<T*>(base + offset); }

    struct Api
    {
        void* (__cdecl* alloc)(size_t) = nullptr;
        int(__cdecl* container)(int) = nullptr;
        uintptr_t(__cdecl* textItem)(uintptr_t) = nullptr;
        uintptr_t(__cdecl* buttonItem)(uintptr_t) = nullptr;
        uint8_t(__cdecl* buttonStyle)(uintptr_t, int, int, int, char, char, uint8_t) = nullptr;
        uintptr_t(__fastcall* intGadget)(void*, void*, uintptr_t, int, int*, const int*) = nullptr;
        int(__cdecl* gadgetLabel)(uintptr_t, int, int, int, int, char, char) = nullptr;
        int(__cdecl* gadgetShift)(uintptr_t, float) = nullptr;
        uintptr_t(__cdecl* arrow)(uintptr_t, int, int, int, float, char) = nullptr;
        uintptr_t(__cdecl* standardButton)(int, int, char) = nullptr;
        int(__cdecl* title)(uintptr_t, int) = nullptr;
        void(__fastcall* panel)(void*, void*, uintptr_t) = nullptr;
        void(__fastcall* panelSize)(void*, void*, float, float) = nullptr;
        int(__fastcall* setFocus)(uintptr_t, void*, uintptr_t*) = nullptr;
        void(__cdecl* action)(uint32_t) = nullptr;
        int(__cdecl* sound)(int, float) = nullptr;
        int* moveSound = nullptr;
        int* acceptSound = nullptr;
        uintptr_t* menus = nullptr;
        int* screenWidth = nullptr;
        float* cursor = nullptr;    // x, y in the menus' pixels
        int* layer = nullptr;
        int* layerMenu = nullptr;     // the menu shown on each layer, 5772 bytes apart
    } inline api;

    // One of the game's menus is shown (gameplay shows none)
    inline bool GameMenuShown()
    {
        if (!api.layer)
            return false;
        const int layer = *api.layer;
        return layer >= 0 && layer < 8 && api.layerMenu[layer * 1443] != 0;
    }

    // Menu items: +4 x, +8 y, +12 focused, +13 hidden, +14 selectable, +15 enabled, +16..+28 up/down/left/right,
    // +56 text, +116 callback, +120 its argument; vtable +16 width in pixels, +68 text
    namespace Item
    {
        inline void Refresh(uintptr_t item, const wchar_t* text)
        {
            reinterpret_cast<void(__thiscall*)(uintptr_t, const wchar_t*)>((*reinterpret_cast<void***>(item))[17])(item, text);
        }

        inline float Width(uintptr_t item)
        {
            return reinterpret_cast<float(__thiscall*)(uintptr_t)>((*reinterpret_cast<void***>(item))[4])(item);
        }

        inline void Link(uintptr_t item, uintptr_t up, uintptr_t down)
        {
            At(item, 16) = up;
            At(item, 20) = down;
            At(item, 24) = 0;
            At(item, 28) = 0;
        }
    }

    // A gadget: +4 value item, +8 label item, +16..+28 arrows (up, down, left, right), +40 value, +44 choices
    struct Slot
    {
        uintptr_t gadget = 0, label = 0, value = 0;
        std::wstring labelText, valueText;
        int choice = 1;
    };

    struct State
    {
        uintptr_t menu = 0, container = 0, back = 0, titleItem = 0, help = 0, scrollUp = 0, scrollDown = 0;
        Slot slots[Slots], scroller;
        std::wstring title, help1, helpSource, measure, plugins;
        size_t page = RWGTAMenu::Model::RootPage;
        bool open = false;
        uintptr_t focus = 0;    // the label the page last focused
        float arrowWidth = 0.0f;
        std::atomic<int> wheel{ 0 };
        MenuList::WheelNotches notches;
        MenuList::Repeat pageUp, pageDown, stickUp, stickDown, stickLeft, stickRight, holdUp, holdDown;
        MenuList::StickAxis stickX, stickY;
        bool held[2]{};
        bool armed = false;
        std::vector<void*> menuTable, gadgetTable, labelTable;
        void* backTable[2]{};
        void* backFunctor = nullptr;
    } state;    // not inline: Debug builds fail to link an inline variable of a type the module declares

    inline RWGTAMenu::Model model;
    inline const int Choices[3]{ 0x178, 0x178, 0x178 };  // any text: the gadgets show the page's own

    inline HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    inline std::string Language() { return SniperUpdates::Language.empty() ? "en" : SniperUpdates::Language; }

    // The game's font holds Latin-1
    inline std::wstring Game(const std::string& utf8)
    {
        auto wide = asi_settings::text::Widen(utf8);
        for (auto& c : wide)
        {
            if (c >= 0x100)
            {
                char mapped = '?';
                WideCharToMultiByte(1252, 0, &c, 1, &mapped, 1, "?", nullptr);
                c = static_cast<unsigned char>(mapped);
            }
        }
        return wide;
    }

    inline void Play(int* sound, float volume)
    {
        if (sound && *sound >= 0)
            api.sound(*sound, volume);
    }

    inline std::vector<const RWGTAMenu::Row*> Shown()
    {
        auto& window = model.Window(state.page);
        window.SetSlots(Slots);
        return model.Shown(state.page, false);
    }

    inline std::wstring PageTitle()
    {
        if (state.page == RWGTAMenu::Model::RootPage || state.page >= model.Pages().size())
            return Game(model.Text("menu.plugins"));
        return Game(model.Pages()[state.page].title);
    }

    inline void Show(uintptr_t item, bool shown)
    {
        if (item)
            At<uint8_t>(item, 13) = shown ? 0 : 1;
    }

    // The help in lines across the panel, measured in the help line's font; two lines at most, ending at a sentence
    inline std::wstring Wrap(const std::wstring& text)
    {
        const float width = (Screen.Width43 > 0 ? Screen.fWidth43 : float(*api.screenWidth)) * 0.76f;
        auto measure = [&](const std::wstring& line)
        {
            state.measure = line;
            Item::Refresh(state.help, state.measure.c_str());
            return Item::Width(state.help);
        };
        auto lines = [&](const std::wstring& source)
        {
            std::vector<std::wstring> out;
            std::wstring line;
            size_t start = 0;
            while (start <= source.size())
            {
                const auto next = source.find(L' ', start);
                const auto word = source.substr(start, next == std::wstring::npos ? std::wstring::npos : next - start);
                const auto candidate = line.empty() ? word : line + L" " + word;
                if (!line.empty() && measure(candidate) > width)
                {
                    out.push_back(line);
                    line = word;
                }
                else
                    line = candidate;
                if (next == std::wstring::npos)
                    break;
                start = next + 1;
            }
            if (!line.empty())
                out.push_back(line);
            return out;
        };
        auto result = lines(text);
        for (size_t end = text.find_last_of(L".!?"); result.size() > 2 && end != std::wstring::npos && end > 0; end = text.find_last_of(L".!?", end - 1))
            result = lines(text.substr(0, end + 1));
        if (result.size() > 2)
            result.resize(2);
        std::wstring joined;
        for (auto& line : result)
            joined += (joined.empty() ? std::wstring() : std::wstring(1, L'\n')) + line;
        return joined;
    }

    // The rows of the window in the slots, the title, the help line and the focus
    inline void Fill()
    {
        if (!state.menu)
            return;
        auto shown = Shown();
        auto& window = model.Window(state.page);
        const size_t selected = window.Slot();
        for (int s = 0; s < Slots; ++s)
        {
            auto& slot = state.slots[s];
            const RWGTAMenu::Row* row = s < int(shown.size()) ? shown[s] : nullptr;
            std::wstring label, value;
            bool enabled = false, changes = false;
            if (row)
            {
                label = Game(model.Label(*row));
                if (row->kind == RWGTAMenu::RowKind::Setting && row->setting && row->setting->apply == "restart")
                    label += L" *";
                enabled = RWGTAMenu::Model::Opens(*row) || model.Enabled(*row, false);
                if (!RWGTAMenu::Model::Opens(*row))
                {
                    value = Game(model.Value(*row));
                    changes = enabled && !value.empty();
                }
            }
            if (label != slot.labelText)
            {
                slot.labelText = label;
                Item::Refresh(slot.label, slot.labelText.c_str());
            }
            if (value != slot.valueText)
            {
                slot.valueText = value;
                Item::Refresh(slot.value, slot.valueText.c_str());
            }
            Show(slot.label, row != nullptr);
            Show(slot.value, row != nullptr && !value.empty());
            At<uint8_t>(slot.label, 15) = enabled;
            At<uint8_t>(slot.value, 15) = enabled;
            for (int a : { 24, 28 })
            {
                if (const auto arrow = At(slot.gadget, a))
                {
                    Show(arrow, changes);
                    At<uint8_t>(arrow, 15) = changes;
                }
            }
            slot.choice = 1;
        }
        // The list's own arrows: rows above and below the window
        Show(state.scrollUp, window.Above());
        Show(state.scrollDown, window.Below());
        At<uint8_t>(state.scrollUp, 15) = window.Above();
        At<uint8_t>(state.scrollDown, 15) = window.Below();

        auto title = PageTitle();
        if (title != state.title)
        {
            state.title = title;
            Item::Refresh(state.titleItem, state.title.c_str());
        }
        std::wstring help;
        if (selected < shown.size() && shown[selected])
            help = Game(model.Help(*shown[selected]));
        if (help.empty() && model.RestartRequired())
            help = Game(model.Text("menu.restartwarning"));
        if (help != state.helpSource)
        {
            state.helpSource = help;
            state.help1 = Wrap(help);
            Item::Refresh(state.help, state.help1.c_str());
        }
        Show(state.help, !state.help1.empty());

        // The focus on the selected row, unless the pointer rests on the Back button
        const auto focus = At(state.container, 8);
        if (selected < size_t(Slots) && (focus != state.back || state.focus != state.back))
        {
            At(state.container, 8) = state.slots[selected].label;
        }
        state.focus = At(state.container, 8);
    }

    inline void Settle(size_t before, size_t firstBefore, size_t pageBefore)
    {
        auto& window = model.Window(state.page);
        model.ListRows(state.page, false);
        if (state.page == pageBefore && (window.Selected() != before || window.First() != firstBefore))
            Play(api.moveSound, 0.8f);
        Fill();
    }

    inline int SlotOf(uintptr_t item, uintptr_t Slot::* member)
    {
        for (int s = 0; s < Slots; ++s)
        {
            if (item && state.slots[s].*member == item)
                return s;
        }
        return -1;
    }

    inline void Change(int s, int direction)
    {
        auto shown = Shown();
        if (s < 0 || s >= int(shown.size()) || !shown[s] || RWGTAMenu::Model::Opens(*shown[s]) || !model.Enabled(*shown[s], false))
            return;
        model.Window(state.page).Point(size_t(s));
        if (model.Change(*shown[s], direction, false))
            Play(api.acceptSound, 1.0f);
        Fill();
    }

    inline void Accept(int s)
    {
        auto shown = Shown();
        if (s < 0 || s >= int(shown.size()) || !shown[s])
            return;
        model.Window(state.page).Point(size_t(s));
        const auto& row = *shown[s];
        if (RWGTAMenu::Model::Opens(row))
        {
            if (auto target = model.Enter(row); target != SIZE_MAX)
                state.page = target;
        }
        else if (model.Enabled(row, false))
            model.Change(row, 0, false);
        Fill();
    }

    inline void Close()
    {
        if (!state.open)
            return;
        state.open = false;
        model.Close();
    }

    inline void Back()
    {
        const auto parent = model.Back(state.page);
        if (parent == SIZE_MAX)
        {
            Close();
            api.action(Leave << 16);
            return;
        }
        state.page = parent;
        Play(api.acceptSound, 1.0f);
        Fill();
    }

    // Keys and pad input the game's menus don't use: page keys, Home/End, the left stick, the shoulders
    inline void PollExtra()
    {
        const auto window = GetForegroundWindow();
        DWORD pid = 0;
        GetWindowThreadProcessId(window, &pid);
        const bool focused = pid == GetCurrentProcessId();
        auto key = [&](int vk) { return focused && (GetAsyncKeyState(vk) & 0x8000) != 0; };
        XINPUT_STATE pad{};
        DWORD padSlot = 0;
        const bool padOn = focused && PadInput::Read(pad, padSlot);
        const auto buttons = padOn ? pad.Gamepad.wButtons : 0;
        const bool pageUp = key(VK_PRIOR) || (buttons & XINPUT_GAMEPAD_LEFT_SHOULDER);
        const bool pageDown = key(VK_NEXT) || (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER);
        const bool home = key(VK_HOME), end = key(VK_END);
        const int sx = padOn ? state.stickX.Direction(pad.Gamepad.sThumbLX) : 0;
        const int sy = padOn ? state.stickY.Direction(pad.Gamepad.sThumbLY) : 0;
        // Input held when the page opened acts only after it is let go
        if (!state.armed)
        {
            state.armed = !pageUp && !pageDown && !home && !end && !sx && !sy;
            return;
        }
        auto& list = model.Window(state.page);
        const auto now = GetTickCount64();
        if (state.stickUp.Step(sy > 0, now)) list.Move(-1);
        if (state.stickDown.Step(sy < 0, now)) list.Move(1);
        if (state.stickLeft.Step(sx < 0, now)) Change(int(list.Slot()), -1);
        if (state.stickRight.Step(sx > 0, now)) Change(int(list.Slot()), 1);
        if (state.pageUp.Step(pageUp, now)) list.Page(-1);
        if (state.pageDown.Step(pageDown, now)) list.Page(1);
        auto edge = [&](int i, bool down) { const bool pressed = down && !state.held[i]; state.held[i] = down; return pressed; };
        if (edge(0, home)) list.Edge(-1);
        if (edge(1, end)) list.Edge(1);
        // A list arrow held down with the mouse repeats (the click itself is the game's)
        const bool button = key(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON);
        auto over = [&](uintptr_t arrow)
        {
            const float width = Screen.Width43 > 0 ? Screen.fWidth43 : float(*api.screenWidth);
            const float height = float(Screen.Height > 0 ? Screen.Height : 480);
            const float x = api.cursor[0] / width, y = api.cursor[1] / height;
            return !At<uint8_t>(arrow, 13) && x >= At<float>(arrow, 4) && x <= At<float>(arrow, 4) + At<float>(arrow, 52) &&
                y >= At<float>(arrow, 8) && y <= At<float>(arrow, 8) + At<float>(arrow, 56);
        };
        if (state.holdUp.Step(button && over(state.scrollUp), now, false)) list.Scroll(-1);
        if (state.holdDown.Step(button && over(state.scrollDown), now, false)) list.Scroll(1);
    }

    // The left arrows sit left of the widest value of the page, like the game's own pages
    inline void PlaceArrows()
    {
        // The menus lay out in a 4:3 area of the screen's height
        const float width = Screen.Width43 > 0 ? Screen.fWidth43 : float(*api.screenWidth);
        float widest = 0.0f;
        for (auto& slot : state.slots)
        {
            if (!At<uint8_t>(slot.value, 13))
                widest = std::max(widest, Item::Width(slot.value) / width);
        }
        if (widest <= 0.0f || std::abs(widest - state.arrowWidth) < 0.0005f)
            return;
        for (auto& slot : state.slots)
        {
            if (const auto left = At(slot.gadget, 24))
                At<float>(left, 4) -= widest - state.arrowWidth;
        }
        state.arrowWidth = widest;
    }

    // The menu's methods
    using Method0 = void(__fastcall*)(uintptr_t, void*);
    using Method1 = void(__fastcall*)(uintptr_t, void*, int);
    inline void** baseMenu = nullptr;
    inline void** baseGadget = nullptr;
    inline void** baseText = nullptr;

    inline void __fastcall MenuEnter(uintptr_t menu, void*, int arg)
    {
        model.OpenMenu(ThisModule(), Language(), Slots);
        state.page = RWGTAMenu::Model::RootPage;
        state.open = true;
        state.armed = false;
        state.notches.Clear();
        state.wheel = 0;
        state.focus = 0;
        reinterpret_cast<Method1>(baseMenu[3])(menu, nullptr, arg);
        Fill();
    }

    inline void __fastcall MenuUpdate(uintptr_t menu, void*)
    {
        reinterpret_cast<Method0>(baseMenu[4])(menu, nullptr);
        if (!state.open)
            return;
        auto& list = model.Window(state.page);
        Shown();
        const size_t before = list.Selected(), firstBefore = list.First(), pageBefore = state.page;
        // The pointer moved onto another row
        const auto focus = At(state.container, 8);
        if (focus != state.focus)
        {
            if (const int s = SlotOf(focus, &Slot::label); s >= 0)
                list.Point(size_t(s));
            state.focus = focus;
        }
        PollExtra();
        for (int n = state.notches.Take(state.wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            model.Window(state.page).Scroll(n > 0 ? -1 : 1);
        Settle(before, firstBefore, pageBefore);
        PlaceArrows();
    }

    // Leaving the menu: its gadgets are told, as the game's menus do
    inline void __fastcall MenuLeave(uintptr_t menu, void*, int)
    {
        for (auto gadget = At(menu, 8); gadget; gadget = At(gadget, 12))
            reinterpret_cast<Method0>((*reinterpret_cast<void***>(gadget))[8])(gadget, nullptr);
    }
    inline char __fastcall MenuHasType(uintptr_t, void*) { return 1; }
    inline int __fastcall MenuType(uintptr_t, void*) { return 2; }  // Esc goes back

    // Up and down move in the list (the rows' links lead nowhere); the rest goes to the focused gadget
    inline void __fastcall MenuInput(uintptr_t menu, void*, int bits)
    {
        if (state.open && (bits == 1 || bits == 2))
        {
            auto& list = model.Window(state.page);
            Shown();
            const size_t before = list.Selected(), firstBefore = list.First(), pageBefore = state.page;
            if (At(state.container, 8) == state.back)
                state.focus = 0;
            else
                list.Move(bits == 1 ? -1 : 1);
            Settle(before, firstBefore, pageBefore);
            return;
        }
        reinterpret_cast<Method1>(baseMenu[25])(menu, nullptr, bits);
    }

    // The gadgets' methods: the value is the page's text, changes go to the settings
    inline void __fastcall GadgetRefresh(uintptr_t gadget, void*)
    {
        if (const int s = SlotOf(gadget, &Slot::gadget); s >= 0)
            Item::Refresh(state.slots[s].value, state.slots[s].valueText.c_str());
    }

    inline char __fastcall GadgetChange(uintptr_t gadget, void*, int data)
    {
        const int s = SlotOf(gadget, &Slot::gadget);
        auto& list = model.Window(state.page);
        Shown();
        const size_t before = list.Selected(), firstBefore = list.First(), pageBefore = state.page;
        switch (data & 0xFFFF)
        {
            case 0: Change(s, -1); return 0;
            case 1: Change(s, 1); return 0;
            case 100: list.Scroll(-1); break;
            case 101: list.Scroll(1); break;
            default: return 0;
        }
        Settle(before, firstBefore, pageBefore);
        return 0;
    }

    inline void __fastcall GadgetInput(uintptr_t gadget, void*, int bits)
    {
        if (bits == 4 || bits == 8)
            Change(SlotOf(gadget, &Slot::gadget), bits == 4 ? -1 : 1);
    }

    inline bool __fastcall GadgetCanMove(uintptr_t gadget, void*, int direction)
    {
        return direction == 2 || direction == 3;
    }

    // Accepting a row's label (Enter or a click)
    inline void __fastcall LabelActivate(uintptr_t item, void*)
    {
        Accept(SlotOf(item, &Slot::label));
    }

    inline void __fastcall BackFunctor(void*, void*) { Back(); }
    inline void __cdecl BackButton(uint32_t) { Back(); }

    inline std::vector<void*> CopyTable(void** source, size_t count)
    {
        return std::vector<void*>(source, source + count);
    }

    // The page as the game builds its Game Settings page
    inline void Build()
    {
        if (api.menus[MenuId])
            return;
        const auto menu = reinterpret_cast<uintptr_t>(api.alloc(0x54));
        std::memset(reinterpret_cast<void*>(menu), 0, 0x54);
        At<uint8_t>(menu, 72) = 1;
        At<uint32_t>(menu, 60) = 0x3E19999A;
        At<uint32_t>(menu, 64) = 0x3EA3D70A;
        At<uint32_t>(menu, 68) = 0x3D23D70A;
        if (state.menuTable.empty())
        {
            state.menuTable = CopyTable(baseMenu, 29);
            state.menuTable[3] = reinterpret_cast<void*>(&MenuEnter);
            state.menuTable[4] = reinterpret_cast<void*>(&MenuUpdate);
            state.menuTable[16] = reinterpret_cast<void*>(&MenuLeave);
            state.menuTable[18] = reinterpret_cast<void*>(&MenuHasType);
            state.menuTable[19] = reinterpret_cast<void*>(&MenuType);
            state.menuTable[25] = reinterpret_cast<void*>(&MenuInput);
            state.backTable[1] = reinterpret_cast<void*>(&BackFunctor);
            state.backFunctor = state.backTable;
        }
        *reinterpret_cast<void***>(menu) = state.menuTable.data();
        api.menus[MenuId] = menu;
        api.container(MenuId);
        state.menu = menu;
        state.container = At(menu, 4);
        state.arrowWidth = 0.12f;
        state.title.clear();
        state.help1.clear();
        state.helpSource.clear();

        auto addGadget = [&](Slot& slot, int s, bool values)
        {
            slot.value = api.textItem(state.container);
            slot.gadget = api.intGadget(api.alloc(0xD4), nullptr, slot.value, 3, &slot.choice, Choices);
            api.gadgetLabel(slot.gadget, MenuId, LabelText + s, s + 2, 1, 1, 1);
            api.gadgetShift(slot.gadget, 0.075f);
            At(slot.gadget, 12) = At(menu, 8);
            At(menu, 8) = slot.gadget;
            if (values)
            {
                api.arrow(slot.gadget, MenuId, 2, 0, state.arrowWidth, 0);
                api.arrow(slot.gadget, MenuId, 3, 1, state.arrowWidth, 0);
            }
            slot.label = At(slot.gadget, 8);
            if (state.gadgetTable.empty())
            {
                baseGadget = *reinterpret_cast<void***>(slot.gadget);
                state.gadgetTable = CopyTable(baseGadget, 24);
                state.gadgetTable[4] = reinterpret_cast<void*>(&GadgetRefresh);
                state.gadgetTable[10] = reinterpret_cast<void*>(&GadgetChange);
                state.gadgetTable[16] = reinterpret_cast<void*>(&GadgetInput);
                state.gadgetTable[17] = reinterpret_cast<void*>(&GadgetCanMove);
                baseText = *reinterpret_cast<void***>(slot.label);
                state.labelTable = CopyTable(baseText, 24);
                state.labelTable[3] = reinterpret_cast<void*>(&LabelActivate);
            }
            *reinterpret_cast<void***>(slot.gadget) = state.gadgetTable.data();
            *reinterpret_cast<void***>(slot.label) = state.labelTable.data();
            slot.labelText.clear();
            slot.valueText.clear();
        };
        // The list's arrows belong to a gadget of their own, so pointing at them selects no row
        addGadget(state.scroller, 1, false);
        Show(state.scroller.label, false);
        Show(state.scroller.value, false);
        At<uint8_t>(state.scroller.label, 14) = 0;
        At<uint8_t>(state.scroller.value, 14) = 0;
        for (int s = Slots - 1; s >= 0; --s)
            addGadget(state.slots[s], s, true);

        state.scrollUp = api.arrow(state.scroller.gadget, MenuId, 0, 100, state.arrowWidth, 0);
        state.scrollDown = api.arrow(state.scroller.gadget, MenuId, 1, 101, state.arrowWidth, 0);
        for (auto [arrow, slot] : { std::pair{ state.scrollUp, 0 }, std::pair{ state.scrollDown, Slots - 1 } })
        {
            // As large as the value arrows, turned, over the first and under the last of them
            const auto right = At(state.slots[slot].gadget, 28);
            const float width = At<float>(right, 56), height = At<float>(right, 52);
            const float centre = At<float>(right, 8) + At<float>(right, 56) * 0.5f + (slot ? 0.032f : -0.032f);
            At<float>(arrow, 52) = width;
            At<float>(arrow, 56) = height;
            At<float>(arrow, 4) = At<float>(right, 4) + (At<float>(right, 52) - width) * 0.5f;
            At<float>(arrow, 8) = centre - height * 0.5f;
        }

        state.back = api.standardButton(MenuId, 2, 1);
        At(state.back, 116) = reinterpret_cast<uintptr_t>(&BackButton);
        At(state.back, 120) = 0;
        At(menu, 28) = reinterpret_cast<uintptr_t>(&state.backFunctor);

        state.help = api.textItem(state.container);
        api.buttonStyle(state.help, MenuId, HelpText, 1, 1, 1, 0);
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>((*reinterpret_cast<void***>(state.help))[14])(state.help, 67);
        At<float>(state.help, 4) = At<float>(state.slots[0].label, 4);
        At<float>(state.help, 8) = 0.215f + 0.05f * float(Slots + 1);
        At<uint8_t>(state.help, 14) = 0;

        state.titleItem = api.textItem(state.container);
        api.title(state.titleItem, MenuId);

        const auto panel = reinterpret_cast<uintptr_t>(api.alloc(0x6C));
        api.panel(reinterpret_cast<void*>(panel), nullptr, state.container);
        At<float>(panel, 4) = 0.025f;
        At<float>(panel, 8) = 0.13f;

        // Up and down are the page's own; left and right change the value
        for (int s = 0; s < Slots; ++s)
            Item::Link(state.slots[s].label, state.slots[s].label, state.slots[s].label);
        Item::Link(state.back, state.back, state.back);
        api.panelSize(reinterpret_cast<void*>(panel), nullptr, 0.95f, 0.75f);
        uintptr_t first[2]{ state.slots[0].gadget, 0 };
        api.setFocus(menu, nullptr, first);
        At<int>(menu, 16) = 5;
        At<int>(menu, 20) = 5;
    }

    // Plugins after the last shown button of an Options list
    inline void AddButton(int optionsId)
    {
        const auto options = api.menus[optionsId];
        if (!options || !At(options, 28))
            return;
        Build();
        const auto back = At(options, 28) - 112;
        auto last = At(back, 16);
        while (last && last != back && At<uint8_t>(last, 13))
            last = At(last, 16);
        if (!last || last == back)
            return;
        const auto next = At(last, 20);
        const int row = int(std::lround((At<float>(last, 8) - 0.217f) / 0.072f)) + 2;
        const auto item = api.buttonItem(At(options, 4));
        api.buttonStyle(item, optionsId, 0, row, 0, 0, 1);
        state.plugins = Game(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins"));
        Item::Refresh(item, state.plugins.c_str());
        At(item, 116) = reinterpret_cast<uintptr_t>(api.action);
        At(item, 120) = uint32_t(MenuId) << 24 | GoTo << 16;
        Item::Link(item, last, next);
        At(last, 20) = item;
        if (next)
            At(next, 16) = item;
    }

    inline SafetyHookInline textHook, frontendHook, pauseHook;

    inline int __cdecl MenuText(int menu, int index)
    {
        if (menu == MenuId)
        {
            static const wchar_t empty[] = L"";
            if (index == 0)
                return reinterpret_cast<int>(state.title.c_str());
            if (index >= LabelText && index < LabelText + Slots)
                return reinterpret_cast<int>(state.slots[index - LabelText].labelText.c_str());
            return reinterpret_cast<int>(empty);
        }
        return textHook.ccall<int>(menu, index);
    }

    inline int __cdecl FrontendOptions()
    {
        const int result = frontendHook.ccall<int>();
        AddButton(5);
        return result;
    }

    inline int __cdecl PauseOptions()
    {
        const int result = pauseHook.ccall<int>();
        AddButton(79);
        return result;
    }

    // From the game window's procedure
    inline void Wheel(int delta)
    {
        if (state.open)
            state.wheel += delta;
    }

    // MAIN.SkipPressStart: the title menu (menu 1, only "Start Game") goes on to the main menu by itself, once, the way
    // its button does when it's pressed
    inline void SkipTitle()
    {
        static bool done = false;
        if (done || *api.layer != 0 || api.layerMenu[0] != 1)
            return;
        auto menu = api.menus[1];
        auto container = menu ? At(menu, 4) : 0;
        auto focused = container ? At(container, 8) : 0;
        if (!focused || At(focused, 116) != reinterpret_cast<uintptr_t>(api.action))
            return;
        done = true;
        if (FixSettings().Bool("MAIN.SkipPressStart"))
            api.action(At<uint32_t>(focused, 120));
    }

    inline void Install()
    {
        model.RememberRunningSettings(FixSettings());
        // The game's menus repeat a held key about five times a second
        for (auto repeat : { &state.stickUp, &state.stickDown, &state.stickLeft, &state.stickRight, &state.pageUp, &state.pageDown,
            &state.holdUp, &state.holdDown })
        {
            repeat->delay = 400;
            repeat->interval = 150;
        }

        auto newCall = hook::pattern("6A 01 FF 74 24 08 E8 ? ? ? ? 59");
        auto baseMenuCall = hook::pattern("83 C4 04 85 C0 0F 84 ? ? ? ? 8B C8 E8 ? ? ? ? 89 04 B5 ? ? ? ? E9 ? ? ? ? 68 E8");
        auto container = hook::pattern("56 8B 74 24 08 8B 04 B5 ? ? ? ? 85 C0 74 ? 6A");
        auto textItem = hook::pattern("6A FF 68 ? ? ? ? 64 A1 ? ? ? ? 50 64 89 25 ? ? ? ? 51 6A 70");
        auto buttonItem = hook::pattern("6A FF 68 ? ? ? ? 64 A1 ? ? ? ? 50 64 89 25 ? ? ? ? 51 56 6A 7C");
        auto buttonStyle = hook::pattern("A1 ? ? ? ? 83 EC 08 53 55 56 8B 74 24 18 57 50 8B CE E8 ? ? ? ? 8A 44 24 30");
        auto intGadget = hook::pattern("57 6A 03 55 8B C8 E8 ? ? ? ? 8B");
        auto gadgetLabel = hook::pattern("83 EC 08 53 55 56 57 8B 7C 24 1C 8B");
        auto gadgetShift = hook::pattern("83 EC 10 8B 4C 24 14 8B");
        auto arrow = hook::pattern("64 A1 ? ? ? ? 6A FF 68 ? ? ? ? 50 A0 ? ? ? ? 64 89 25 ? ? ? ? 83 EC 18");
        auto standardButton = hook::pattern("83 EC 18 55 56 57 8B 7C");
        auto title = hook::pattern("83 EC 08 A1 ? ? ? ? 56");
        auto panel = hook::pattern("8B 44 24 04 56 50 8B F1 E8 ? ? ? ? 33 C0 89 46 34");
        auto panelSize = hook::pattern("A0 ? ? ? ? 83 EC 10 84 C0 56 8B F1 75 ? D9");
        auto setFocus = hook::pattern("56 8B F1 8B 46 04 85 C0 74 ? 57");
        auto text = hook::pattern("8B 4C 24 04 33 C0 39 0C C5 ? ? ? ? 74 ? 39 0C C5 ? ? ? ? 74 ? 83");
        auto action = hook::pattern("83 EC 10 53 55 56 8B 74 24 20 8B C6");
        auto sound = hook::pattern("8B 44 24 04 56 50 E8 ? ? ? ? 8B F0 83 C4 04 83 FE FF 0F");
        auto moveSound = hook::pattern("57 8B F9 8B 47 08 85 C0 74 ? 56 8B 70 10");
        auto activate = hook::pattern("8B 41 08 85 C0 74 ? 8B C8 8B 01 FF 50 0C 8B 0D");
        auto scale = hook::pattern("DB 05 ? ? ? ? D8 0D ? ? ? ? DB");
        auto frontend = hook::pattern("83 EC 30 53 55 56 57 6A 05");
        auto pause = hook::pattern("83 EC 3C 53 56 57 6A 4F");
        auto pointer = hook::pattern("83 EC 10 84 C0 0F 84 ? ? ? ? DB 05 ? ? ? ? 8B 44 24 14 8B 4C 24 18");
        auto layers = hook::pattern("8B 0D ? ? ? ? 56 8B F1 69 C9 7C 16 00 00 69 F6 8C 16 00 00");

        api.alloc = reinterpret_cast<decltype(api.alloc)>(newCall.get_first());
        api.menus = *baseMenuCall.get_first<uintptr_t*>(21);
        // The plain menu class (no page of its own)
        baseMenu = *reinterpret_cast<void***>(injector::GetBranchDestination(baseMenuCall.get_first(13)).as_int() + 0x4F);
        api.container = reinterpret_cast<decltype(api.container)>(container.get_first());
        api.textItem = reinterpret_cast<decltype(api.textItem)>(textItem.get_first());
        api.buttonItem = reinterpret_cast<decltype(api.buttonItem)>(buttonItem.get_first());
        api.buttonStyle = reinterpret_cast<decltype(api.buttonStyle)>(buttonStyle.get_first());
        api.intGadget = reinterpret_cast<decltype(api.intGadget)>(injector::GetBranchDestination(intGadget.get_first(6)).as_int());
        api.gadgetLabel = reinterpret_cast<decltype(api.gadgetLabel)>(gadgetLabel.get_first());
        api.gadgetShift = reinterpret_cast<decltype(api.gadgetShift)>(gadgetShift.get_first());
        api.arrow = reinterpret_cast<decltype(api.arrow)>(arrow.get_first());
        api.standardButton = reinterpret_cast<decltype(api.standardButton)>(standardButton.get_first());
        api.title = reinterpret_cast<decltype(api.title)>(title.get_first());
        api.panel = reinterpret_cast<decltype(api.panel)>(panel.get_first());
        api.panelSize = reinterpret_cast<decltype(api.panelSize)>(panelSize.get_first());
        api.setFocus = reinterpret_cast<decltype(api.setFocus)>(setFocus.get_first());
        api.action = reinterpret_cast<decltype(api.action)>(action.get_first());
        api.sound = reinterpret_cast<decltype(api.sound)>(sound.get_first());
        api.moveSound = *moveSound.get_first<int*>(0x3A);
        api.acceptSound = *activate.get_first<int*>(16);
        api.screenWidth = *scale.get_first<int*>(2);

        api.cursor = *pointer.get_first<float*>(0x38);
        api.layer = *layers.get_first<int*>(2);
        api.layerMenu = *layers.get_first<int*>(36);

        textHook = safetyhook::create_inline(text.get_first(), MenuText);
        frontendHook = safetyhook::create_inline(frontend.get_first(), FrontendOptions);
        pauseHook = safetyhook::create_inline(pause.get_first(), PauseOptions);
        // Rain Droplets keeps its drops off the game's menus (gameplay shows no menu)
        WFP::onGameProcessEvent() += []()
        {
            RainDroplets::MenuOpen(GameMenuShown());
            SkipTitle();
        };
    }
}
