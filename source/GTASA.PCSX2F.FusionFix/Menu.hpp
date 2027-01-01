#pragma once
#include "Shared/Console/GtaRw/BindingGroups.hpp"
#include "Translations.hpp"

namespace sa::menu
{
    struct Row
    {
        uint8_t action;
        char key[8];
        uint8_t type;
        int16_t destination, x, y, alignment;
    };
    static_assert(sizeof(Row) == 18);
    inline auto* const rows = reinterpret_cast<Row*>(0x602048);
    inline Row original[7]{};
    using Lookup = const char*(uintptr_t, const char*);
    inline pcsx2::GameFunction<Lookup> text;
    inline pcsx2::GameCallback<Lookup> labelHook, valueHook;
    using Print = void(const char*, float, float);
    inline pcsx2::GameFunction<Print> print;
    inline pcsx2::GameCallback<Print> printHook;
    inline pcsx2::GameFunction<void(uintptr_t)> process;
    inline pcsx2::GameCallback<void(uintptr_t)> processHook;

    enum Item
    {
        HudScale, Constraint, Aspect, Fov, Skip, Fast, Modern, Keyboard, Sensitivity, Invert,
        Rate, Borders, Hold, Subtitles, Icons, StickSpeed, StickInvert, Radio, Blur,
        Shake, ShakeSpeed, ShakeStrength, Outline, Dot, Map, Preset, Graphics, Controls, Loading,
        KeyboardPage, Effects, Defaults, Bindings, End
    };
    static_assert(sizeof(settings) / sizeof(*settings) == Preset + 1);
    inline constexpr Item pages[][8] = {
        { Preset, Graphics, Controls, Loading, KeyboardPage, Effects, Defaults, End },
        { Rate, Fov, HudScale, Constraint, Aspect, Dot, Map, End },
        { Modern, StickSpeed, StickInvert, Hold, Radio, Icons, End },
        { Skip, Fast, End },
        { Keyboard, Sensitivity, Invert, Bindings, End },
        { Blur, Borders, Subtitles, Shake, ShakeSpeed, ShakeStrength, Outline, End }
    };
    inline constexpr const char* aspects[] = { "Auto", "5:4", "4:3", "16:10", "16:9", "21:9", "32:9" };
    inline int page{ -1 }, count{}, preset{ 1 };
    inline constexpr int keyPage = 6;
    namespace bindingMenu = console::gta::bindingMenu;
    inline constexpr int groupPage = 7;
    inline int firstGroup{};
    inline int keyGroup{}, keySlot{}, keyRow{};
    inline Item current{ End };
    inline char number[40]{};

    inline int ActivePreset()
    {
        if (shakeSpeed != 117 || shakeStrength != 100 || textOutline != (vehicleShake ? 2 : 0) ||
            console::ps2settings::boolean(settings[Dot], false) != vehicleShake ||
            hudScale != 1.0f || fovFactor != 1.0f || subtitlesScale != 1.0f ||
            controls::stickSpeed != 1.0f || controls::stickInvert || radio::enabled ||
            forcedAspect || hudAspect || controls::keyboard || controls::invert || controls::sensitivity != 1.0f)
            return -1;
        const bool blurOff = console::ps2settings::boolean(settings[Blur], true);
        const bool skip = console::ps2settings::boolean(settings[Skip], true);
        const bool fast = console::ps2settings::boolean(settings[Fast], true);
        const bool sixty = !std::strcmp(settings[Rate].value, "60");
        const bool fullMap = console::ps2settings::boolean(settings[Map], true);
        if (!fullMap && !vehicleShake && !blurOff && !skip && !fast && !controls::modern && !controls::holdVehicle && borderSides == 1 && !sixty && icons::family == 2)
            return 0;
        if (fullMap && vehicleShake == sixty && blurOff && skip && fast && controls::modern && borderSides == 3 && sixty == controls::holdVehicle && !icons::family)
            return sixty ? 2 : 1;
        return -1;
    }

    inline const char* Label(uintptr_t manager, const char* key)
    {
        current = End;
        if (page >= 0 && key == reinterpret_cast<const char*>(0x602040))
            return page >= keyPage ? Language().names[Bindings] : page ? Language().names[Graphics + page - 1] : "Plugins";
        if (key == rows[6].key && page < 0)
            return "Plugins";
        if (page >= 0)
        {
            for (int i = 0; i < count; ++i)
            {
                if (key == rows[i].key)
                {
                    if (page >= keyPage)
                    {
                        keyRow = i;
                        if (page == groupPage)
                            return bindingMenu::names[&Language() - translations][firstGroup + i];
                        return Language().actions[bindingMenu::groups[keyGroup].actions[i]];
                    }
                    current = pages[page][i];
                    return Language().names[current];
                }
            }
        }
        return text(manager, key);
    }

    inline void PrintLabel(const char* label, float x, float y)
    {
        const float width = *reinterpret_cast<const float*>(0x7C2EA4);
        const float height = *reinterpret_cast<const float*>(0x7C2EA8);
        const bool constraint = page >= 0 && current == Constraint;
        if (constraint)
            setScale(width * 0.75f, height);
        print(label, x, y);
        if (constraint)
            setScale(width, height);
        const int selected = *reinterpret_cast<const int*>(0x700500);
        if (page < 0 || selected < 0 || selected >= count)
            return;
        if (page >= keyPage ? selected != keyRow : current != pages[page][selected])
            return;

        setScale(width * 0.58f, height * 0.85f);
        const char* help = page >= keyPage ?
            (controls::capture.active() ? Language().capture : Language().select) :
            Language().descriptions[current];
        print(help, 57.0f, 351.0f);
        setScale(width, height);
    }

    inline const char* Value(uintptr_t manager, const char* key)
    {
        if (page == groupPage)
            return "";
        if (page == keyPage)
        {
            if (controls::capture.active() && keyRow == *reinterpret_cast<const int*>(0x700500))
                return "Press key";
            else
            {
                char value[24]{};
                const auto button = controls::bindings.keys[bindingMenu::groups[keyGroup].actions[keyRow]][keySlot];
                console::stories::KeyText(button, value);
                std::snprintf(number, sizeof(number), "%d  %.18s", keySlot + 1, button ? value : "-");
            }
            return number;
        }
        if (page < 0 || current == End)
            return text(manager, key);
        if (current == Preset)
        {
            const int active = ActivePreset();
            return active < 0 ? Language().custom : Language().presets[active];
        }
        if (current == Borders)
            return Language().borders[borderSides];
        if (current == Icons)
        {
            constexpr const char* labels[] = { "Auto", "Xbox", "PlayStation", "Nintendo" };
            return labels[icons::family];
        }
        if (current >= Graphics)
            return "";
        if (current == HudScale || current == Fov || current == Sensitivity || current == StickSpeed || current == Subtitles)
        {
            const float factor = ReadMultiplier(settings[current], 0.05f, 10.0f);
            std::snprintf(number, sizeof(number), "%d%%", int(factor * 100.0f + 0.5f));
            return number;
        }
        if (current == Outline)
            return textOutline == 2 ? Language().thick : textOutline == 1 ? Language().thin : Language().borders[0];
        if (current == ShakeSpeed || current == ShakeStrength)
        {
            if (current == ShakeSpeed)
                std::snprintf(number, sizeof(number), "%d km/h", shakeSpeed);
            else
                std::snprintf(number, sizeof(number), "%d%%", shakeStrength);
            return number;
        }
        if (current == Constraint || current == Aspect || current == Rate)
            return settings[current].value;
        return console::ps2settings::boolean(settings[current], false) ? Language().on : Language().borders[0];
    }

    inline void SetPage(int next, int selected)
    {
        page = next;
        current = End;
        *reinterpret_cast<int*>(0x700500) = selected;
        std::memcpy(rows, original, sizeof(original));
        if (page < 0)
            return;
        std::memset(rows, 0, sizeof(original));
        count = 0;
        while (page == groupPage ? count < 7 : page == keyPage ?
            count < int(bindingMenu::groups[keyGroup].count) : pages[page][count] != End)
        {
            auto& row = rows[count];
            row = original[6];
            row.action = (page == groupPage || (page < keyPage && pages[page][count] >= Graphics)) ? 6 : 13;
            row.x = 57;
            row.y = 130 + 30 * count;
            ++count;
        }
    }

    inline void Save(unsigned mask)
    {
        static PCSX2FIniRequest request;
        request.size = sizeof(request);
        request.version = 1;
        request.operation = PCSX2F_SETTINGS_WRITE;
        request.count = 0;
        for (int i = 0; i < Preset; ++i)
        {
            if (!(mask & (1u << i)))
                continue;
            auto& entry = request.entries[request.count++];
            std::strcpy(entry.section, settings[i].section);
            std::strcpy(entry.key, settings[i].key);
            std::strcpy(entry.value, settings[i].value);
            mask &= ~(1u << i);
            if (!mask || request.count == PCSX2F_SETTINGS_MAX_ENTRIES)
            {
                if (console::ps2settings::request(request) != PCSX2F_SETTINGS_OK)
                {
                    std::snprintf(OSDText[4], OSDStringSize, "SA settings could not be saved");
                    console::ps2settings::read(settings);
                    ReadSettings();
                    return;
                }
                request.count = 0;
            }
        }
        OSDText[4][0] = 0;
        ReadSettings();
    }

    inline void Change(Item item, int direction)
    {
        if (item == Preset || item == Defaults)
        {
            const int active = ActivePreset();
            preset = item == Defaults ? 1 : ((active < 0 ? 1 : active) + direction + 3) % 3;
            const char* defaults[] = {
                "1.0", "Auto", "Auto", "1.0", preset ? "1" : "0", preset ? "1" : "0",
                preset ? "1" : "0", "0", "1.0", "0", preset == 2 ? "60" : "30", preset ? "3" : "1",
                preset == 2 ? "1" : "0", "1.0", preset ? "0" : "2", "1.0", "0", "0", preset ? "1" : "0",
                preset == 2 ? "1" : "0", "117", "100", preset == 2 ? "2" : "0", preset == 2 ? "1" : "0", preset ? "1" : "0"
            };
            static_assert(sizeof(defaults) / sizeof(*defaults) == Preset);
            for (int i = 0; i < Preset; ++i)
                std::strcpy(settings[i].value, defaults[i]);
            Save((1u << Preset) - 1);
            return;
        }
        auto& option = settings[item];
        if (item == Aspect || item == Constraint)
        {
            int index = 0;
            for (int i = 1; i < 7; ++i)
                if (!std::strcmp(option.value, aspects[i]))
                    index = i;
            index = (index + direction + 7) % 7;
            if (item == Constraint && index == 1)
                index += direction;
            std::strcpy(option.value, aspects[index]);
        }
        else if (item == Outline)
            std::snprintf(option.value, sizeof(option.value), "%d", (textOutline + direction + 3) % 3);
        else if (item == ShakeSpeed || item == ShakeStrength)
        {
            const int value = item == ShakeSpeed ? shakeSpeed + direction : shakeStrength + 10 * direction;
            const int low = item == ShakeSpeed ? 30 : 10;
            const int high = item == ShakeSpeed ? 250 : 300;
            std::snprintf(option.value, sizeof(option.value), "%d", value < low ? low : value > high ? high : value);
        }
        else if (item == Rate)
            std::strcpy(option.value, !std::strcmp(option.value, "60") ? "30" : "60");
        else if (item == Borders)
            std::snprintf(option.value, sizeof(option.value), "%d", (borderSides + direction + 4) % 4);
        else if (item == Icons)
            std::snprintf(option.value, sizeof(option.value), "%d", (icons::family + direction + 4) % 4);
        else if (item == HudScale || item == Fov || item == Sensitivity || item == StickSpeed || item == Subtitles)
        {
            const float value = ReadMultiplier(option, 0.05f, 10.0f);
            const int step = item == HudScale ? 10 : (item == Sensitivity || item == StickSpeed) ? 25 : 5;
            const int low = item == Sensitivity ? 5 : item == StickSpeed ? 25 : 50;
            const int high = item == HudScale ? 150 : item == Sensitivity ? 1000 : item == StickSpeed ? 400 : 200;
            int percent = int(value * 100.0f + 0.5f) + step * direction;
            percent = percent < low ? low : percent > high ? high : percent;
            std::snprintf(option.value, sizeof(option.value), "%d.%02d", percent / 100, percent % 100);
        }
        else
            std::strcpy(option.value, console::ps2settings::boolean(option, false) ? "0" : "1");
        Save(1u << item);
    }

    inline void Process(uintptr_t manager)
    {
        auto& selected = *reinterpret_cast<int*>(manager + 0x60);
        const auto* pad = reinterpret_cast<const controls::Controller*>(0x7016C0);
        const bool display = *reinterpret_cast<const int8_t*>(manager + 0x171) == 4 &&
            *reinterpret_cast<const uint8_t*>(manager + 0x84);
        const bool accept = pad[0].cross && !pad[1].cross;
        if (page < 0)
        {
            if (display && selected == 6 && accept)
                SetPage(0, 0);
            else
                process(manager);
            return;
        }
        if (page == keyPage && controls::capture.active() && display)
        {
            auto& capture = controls::capture;
            if (capture.update(controls::input) && !capture.cancelled && selected >= 0 && selected < count)
            {
                const auto action = bindingMenu::groups[keyGroup].actions[selected];
                if (capture.cleared)
                    controls::bindings.clear(action, keySlot);
                else
                    controls::bindings.bind(action, keySlot, capture.result, console::stories::both);
                if (!controls::SaveKeys())
                    std::snprintf(OSDText[6], OSDStringSize, "SA key bindings could not be saved");
                else
                    OSDText[6][0] = 0;
            }
            return;
        }
        if (!display || pad[0].start)
        {
            controls::capture = {};
            SetPage(-1, 0);
            process(manager);
            return;
        }
        if (pad[0].triangle && !pad[1].triangle)
        {
            if (page == keyPage)
                SetPage(groupPage, keyGroup - firstGroup);
            else if (page == groupPage)
                SetPage(4, 3);
            else if (page)
                SetPage(0, page);
            else
                SetPage(-1, 6);
            return;
        }
        const int down = (pad[0].down && !pad[1].down) - (pad[0].up && !pad[1].up);
        if (page == groupPage)
        {
            const int group = (firstGroup + selected + down + 8) % 8;
            firstGroup = group == 7 ? 1 : group == 0 ? 0 : firstGroup;
            selected = group - firstGroup;
            if (accept)
            {
                keyGroup = group;
                SetPage(keyPage, 0);
            }
            return;
        }
        selected = (selected + count + down) % count;
        const int direction = (pad[0].right && !pad[1].right) - (pad[0].left && !pad[1].left);
        if (page == keyPage)
        {
            if (accept)
                controls::capture.start();
            else if (direction)
                keySlot ^= 1;
            return;
        }
        const Item item = pages[page][selected];
        if (item == Bindings)
        {
            if (accept)
            {
                firstGroup = 0;
                SetPage(groupPage, 0);
            }
            return;
        }
        if (item >= Graphics && item <= Effects)
        {
            if (accept)
                SetPage(item - Graphics + 1, 0);
        }
        else if (accept || (direction && item != Defaults))
            Change(item, accept ? 1 : direction);
    }

    inline void Install()
    {
        if (rows[6].action || std::strcmp(rows[5].key, "FED_POS") ||
            !IsCall(0x234EFC, 0x18ED90) || !IsCall(0x235180, 0x18ED90) || !IsCall(0x235194, 0x18ED90) ||
            !IsCall(0x234748, 0x18ED90) || !IsCall(0x23547C, 0x2A6F30) ||
            !IsCall(0x23A07C, 0x23EDA0) || text.bind(0x18ED90) || process.bind(0x23EDA0) ||
            print.bind(0x2A6F30) || printHook.bind(PrintLabel) ||
            labelHook.bind(Label) || valueHook.bind(Value) || processHook.bind(Process))
        {
            std::snprintf(OSDText[4], OSDStringSize, "SA Plugins menu patch failed");
            return;
        }
        rows[6] = { 6, "FF_MENU", 0, 4, 57, 310, 1 };
        std::memcpy(original, rows, sizeof(original));
        injector::MakeCALL(0x234748, labelHook.address());
        injector::MakeCALL(0x23547C, printHook.address());
        injector::MakeCALL(0x234EFC, labelHook.address());
        injector::MakeCALL(0x235180, valueHook.address());
        injector::MakeCALL(0x235194, valueHook.address());
        injector::MakeCALL(0x23A07C, processHook.address());
    }
}
