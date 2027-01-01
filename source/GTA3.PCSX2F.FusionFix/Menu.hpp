#pragma once
#include "MenuText.hpp"
#include "Shared/Console/Text.hpp"

namespace frontend
{
    struct Item
    {
        uintptr_t methods;
        float x, y;
        uint8_t style[16];
        const char16_t* title;
        uint8_t data[112];
    };
    struct Page
    {
        uintptr_t methods;
        Item* items[10];
        unsigned count;
        Item* current;
        unsigned selected;
    };
    static_assert(sizeof(Page) == 56 && sizeof(Item) == 144 && offsetof(Item, title) == 0x1C);
    using DrawPage = void(Page*, const uint32_t*, float, float);
    pcsx2::GameFunction<DrawPage> draw;
    pcsx2::GameCallback<DrawPage> drawCallback;
    pcsx2::GameFunction<void(uintptr_t)> process;
    pcsx2::GameCallback<void(uintptr_t)> processCallback;
    console::ps2settings::Value* values;
    void (*apply)();
    Item plugins, items[9];
    Page page;
    unsigned level, index, category, preset = 1;
    const char16_t* replacement;
    uint8_t replacementKey;
    char16_t words[9][32];
    constexpr unsigned count = 22;
    constexpr const char* defaults[] = {
        "Auto", "Auto", "1.0", "1.0", "3", "1", "1", "1", "0", "1", "1.0", "0", "1.0", "0", "0", "30", "1.0", "0", "0", "0", "1", "0"
    };
    unsigned language;
    constexpr unsigned managed = (1 << 1) | (1 << 4) | (1 << 5) | (1 << 6) | (1 << 7) |
                                 (1 << 9) | (1 << 14) | (1 << 15) | (1 << 17) | (1 << 18) | (1 << 19) | (1 << 20) | (1 << 21);

    const char* Setting(unsigned id, unsigned profile)
    {
        if (profile == 0 && id != 1)
            return id == 20 ? "1" : id == 18 ? "2" : id == 4 ? "1" : id == 15 ? "30" : "0";
        if (profile == 2 && (id == 14 || id == 19 || id == 21))
            return "1";
        if (profile == 2 && id == 15)
            return "60";
        return defaults[id];
    }

    unsigned Profile()
    {
        for (unsigned n = 0; n < 3; ++n)
        {
            unsigned i = 0;
            for (; i < count; ++i)
                if ((managed & (1u << i)) && std::strcmp(values[i].value, Setting(i, n)))
                    break;
            if (i == count)
                return n;
        }
        return 3;
    }

    const char16_t* Value(unsigned id, unsigned row)
    {
        if (id == 0)
            return labels[language][24 + Profile()];
        if (id > count)
            return u"";
        const auto& option = values[id - 1];
        if (id == 5)
        {
            long number;
            return console::ps2settings::integer(option, number) && number >= 0 && number < 4 ? labels[language][28 + number] : labels[language][31];
        }
        if (id == 19)
        {
            constexpr const char16_t* style[] = { u"Auto", u"Xbox", u"PlayStation", u"Nintendo" };
            return style[controls::family];
        }
        if (id == 16)
            return !std::strcmp(option.value, "60") ? u"60 FPS" : u"30 FPS";
        if (id > 5 && id != 11 && id != 13 && id != 17)
            return console::ps2settings::boolean(option, false) ? labels[language][32] : labels[language][28];
        unsigned i = 0;
        while (i < 31 && option.value[i])
        {
            words[row][i] = option.value[i];
            ++i;
        }
        words[row][i] = 0;
        return words[row];
    }

    const char16_t* Binding(unsigned id, unsigned row)
    {
        if (controls::capture.active() && id == index)
            return u"...";
        auto code = controls::bindings.keys[controls::actions[id]][controls::slot];
        char key[24];
        replacementKey = code;
        controls::keys::KeyText(code, key);
        unsigned i = 0;
        for (; key[i]; ++i)
            words[row][i] = key[i];
        words[row][i] = 0;
        return i ? words[row] : u"-";
    }

    bool Save(unsigned mask)
    {
        static PCSX2FIniRequest request;
        request = {};
        request.size = sizeof(request);
        request.version = 1;
        request.operation = PCSX2F_SETTINGS_WRITE;
        for (unsigned i = 0; i < count; ++i)
        {
            if (!(mask & (1u << i)))
                continue;
            auto& out = request.entries[request.count++];
            std::strcpy(out.section, values[i].section);
            std::strcpy(out.key, values[i].key);
            std::strcpy(out.value, values[i].value);
            mask &= ~(1u << i);
            if (!mask || request.count == PCSX2F_SETTINGS_MAX_ENTRIES)
            {
                if (console::ps2settings::request(request) != PCSX2F_SETTINGS_OK)
                    return false;
                request.count = 0;
            }
        }
        return true;
    }

    void Change(int direction)
    {
        unsigned mask = 0;
        if (index == 0 || index == count + 1)
        {
            bool reset = index != 0;
            preset = Profile();
            preset = reset ? 1 : preset == 3 ? (direction > 0 ? 0 : 2) : (preset + (direction > 0 ? 1 : 2)) % 3;
            for (unsigned i = 0; i < count; ++i)
            {
                if (!reset && !(managed & (1u << i)))
                    continue;
                std::strcpy(values[i].value, Setting(i, preset));
                mask |= 1u << i;
            }
        }
        else
        {
            unsigned i = index - 1;
            auto& value = values[i].value;
            if (i <= 1)
            {
                constexpr const char* ratios[] = { "Auto", "4:3", "16:9", "21:9", "32:9" };
                unsigned current = 0;
                for (unsigned n = 0; n < 5; ++n)
                {
                    if (!std::strcmp(value, ratios[n]))
                        current = n;
                }
                std::strcpy(value, ratios[(current + (direction > 0 ? 1 : 4)) % 5]);
            }
            else if (i == 15)
                std::strcpy(value, !std::strcmp(value, "30") ? "60" : "30");
            else if (i == 4 || i == 18)
            {
                value[0] = char('0' + ((value[0] - '0' + direction + 4) % 4));
                value[1] = 0;
            }
            else if (i == 2 || i == 3 || i == 10 || i == 12 || i == 16)
            {
                float low = i == 10 ? 0.05f : i == 12 ? 0.25f : 0.5f;
                float high = i == 10 ? 10.0f : i == 12 ? 4.0f : (i == 3 || i == 16) ? 2.0f : 1.5f;
                console::decimal(value, console::bounded(std::strtof(value, nullptr) + direction * (i == 2 ? 0.1f : i == 10 || i == 12 ? 0.25f : 0.05f), low, high, 1.0f), 2);
            }
            else
                std::strcpy(value, console::ps2settings::boolean(values[i], false) ? "0" : "1");
            mask = 1u << i;
        }
        if (!Save(mask))
            std::snprintf(OSDText[0], OSDStringSize, "GTA III: could not save settings");
        apply();
    }

    void Input(uintptr_t manager)
    {
        auto display = reinterpret_cast<Page*>(0x4F7970);
        const auto active = *reinterpret_cast<Page**>(0x416784);
        const auto pad = reinterpret_cast<const controls::State*>(controls::pad);
        const auto& now = pad[0];
        const auto& old = pad[1];
        const bool confirm = now.cross && !old.cross;
        if (active != display || *reinterpret_cast<int*>(manager + 8) != 1 || now.start)
        {
            controls::capture = {};
            category = level = 0;
        }
        else if (level)
        {
            if (level == 3 && controls::capture.active())
            {
                if (now.triangle && !old.triangle)
                    controls::capture = {};
                else if (controls::capture.update(controls::input) && !controls::SaveBinding(index))
                    std::snprintf(OSDText[0], OSDStringSize, "GTA III: could not save binding");
            }
            else if (now.triangle && !old.triangle)
                level = level == 1 ? 0 : 1;
            else if (level == 1)
            {
                if ((now.up && !old.up) || (now.down && !old.down))
                    category ^= 1;
                if (confirm)
                {
                    index = 0;
                    level = 2 + category;
                }
            }
            else if (level == 3)
            {
                if (now.up && !old.up)
                    index = (index + controls::actionCount - 1) % controls::actionCount;
                if (now.down && !old.down)
                    index = (index + 1) % controls::actionCount;
                if ((now.left && !old.left) || (now.right && !old.right))
                    controls::slot ^= 1;
                if (confirm)
                    controls::capture.start();
            }
            else if (now.up && !old.up)
                index = (index + count + 1) % (count + 2);
            else if (now.down && !old.down)
                index = (index + 1) % (count + 2);
            else if (now.left && !old.left && index <= count)
                Change(-1);
            else if ((now.right && !old.right && index <= count) || confirm)
                Change(1);
            return;
        }
        else if (display->current == &plugins && confirm)
        {
            level = 1;
            return;
        }
        process(manager);
    }

    unsigned first;
    const uint16_t* Text(const uint16_t* original)
    {
        if (replacement)
        {
            const auto next = replacement;
            icons::bindingKey = replacementKey;
            replacementKey = 0;
            replacement = nullptr;
            return reinterpret_cast<const uint16_t*>(next);
        }
        if (original == reinterpret_cast<const uint16_t*>(plugins.title))
            replacement = u">";
        else if (level)
        {
            for (unsigned i = 0; i < page.count; ++i)
            {
                if (original == reinterpret_cast<const uint16_t*>(items[i].title))
                    replacement = level == 1 ? u">" : i == 8 ? u"" :
                        level == 3 ? Binding(first + i, i) : Value(first + i, i);
            }
        }
        return original;
    }

    void Draw(Page* native, const uint32_t* highlight, float x, float y)
    {
        if (uintptr_t(native) != 0x4F7970 || native->count < 4)
        {
            draw(native, highlight, x, y);
            return;
        }
        const auto& row = *native->items[3];
        if (native->count == 4)
        {
            plugins = row;
            plugins.y += 20;
            plugins.title = u"Plugins";
            native->items[native->count++] = &plugins;
        }
        if (level)
        {
            language = *reinterpret_cast<uint8_t*>(0x41674C);
            if (language >= 5)
                language = 0;
            page = *native;
            first = index > 7 ? index - 7 : 0;
            page.count = level == 1 ? 2 : 8;
            page.selected = level == 1 ? category : index - first;
            for (unsigned i = 0; i < page.count; ++i)
            {
                items[i] = row;
                if (level == 2)
                    items[i].x += 60.0f;
                items[i].y = 140.0f + i * 22;
                constexpr const char16_t* keys[] = { u"Key bindings", u"Touches", u"Tasten", u"Tasti", u"Teclas" };
                items[i].title = level == 1 ? (i ? keys[language] : u"GTA III Fusion Fix") :
                    level == 3 ? controls::keys::actions[controls::actions[first + i]].name : labels[language][first + i];
                page.items[i] = &items[i];
            }
            if (level >= 2)
            {
                items[8] = row;
                items[8].x = 554;
                items[8].y = 324;
                items[8].title = level == 2 ? help[language][index] : controls::capture.active() ?
                    u"Press a key or Esc" : controls::slot ? u"Secondary key" : u"Primary key";
                page.items[page.count++] = &items[8];
            }
            page.current = page.items[page.selected];
            native = &page;
        }
        draw(native, highlight, x, y);
        replacement = nullptr;
    }

    void Install(console::ps2settings::Value* settings, void (*refresh)())
    {
        values = settings;
        apply = refresh;
        process.bind(0x26D1D0);
        processCallback.bind(Input);
        injector::MakeCALL(0x26DA38, processCallback.address());
        draw.bind(0x37F4F0);
        drawCallback.bind(Draw);
        injector::MakeCALL(0x2702E4, drawCallback.address());
    }
}
