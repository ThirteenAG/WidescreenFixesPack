#pragma once
#include "Shared/Console/GtaRw/BindingGroups.hpp"
#include "Language.hpp"

namespace
{
    pcsx2::Patch blur;
    pcsx2::Patch nearLights;
    console::ps2settings::StateLoads loads;

    // Keep editor settings in a separate request. The main batch is
    // already full, including the 39 rebindable actions.
    console::ps2settings::Value editor[] = {
        { "GRAPHICS", "TransparentMenu", "0" },
        { "MAIN", "HudWidthScale", "1.0" },
        { "MAIN", "HudHeightScale", "1.0" },
        { "MAIN", "RadarWidth", "90" },
        { "MAIN", "RadarHeight", "84" },
        { "MAIN", "FreeCamera", "0" },
        { "MAIN", "FPSLimitMenus", "0" },
        { "MAIN", "AnimatedCutsceneBorders", "0" },
        { "MISC", "CarSpeedDependantFOV", "0" },
        { "MAIN", "MenuAspectRatioConstraint", "Auto" },
        { "GRAPHICS", "FullscreenMenuBackground", "0" },
        { "MISC", "HQRadarDisc", "0" }
    };
    namespace backdrop
    {
        struct Site { uintptr_t address; uint32_t original, replacement; };
        constexpr Site sites[] = {
            // Use the normal world render pass under pause, without Render2dStuff.
            { 0x277820, 0x146200A2, 0 }, { 0x277A8C, 0x0C09DCB0, 0 },
            // Alpha for the two tiled backgrounds, edge quads and footer.
            { 0x272320, 0x304800FF, 0x00024042 }, { 0x272688, 0x304800FF, 0x00024042 },
            { 0x2723F0, 0x240800FF, 0x24080096 }, { 0x272448, 0x240800FF, 0x24080096 },
            { 0x2724A0, 0x240800FF, 0x24080096 }, { 0x2724F8, 0x240800FF, 0x24080096 },
            { 0x272758, 0x240800FF, 0x24080096 }, { 0x2727B0, 0x240800FF, 0x24080096 },
            { 0x272808, 0x240800FF, 0x24080096 }, { 0x272860, 0x240800FF, 0x24080096 },
            { 0x27295C, 0x240800FF, 0x24080096 }
        };
        constexpr unsigned count = sizeof(sites) / sizeof(*sites);
        pcsx2::Patch changes[count];
        bool available;

        void Install()
        {
            for (unsigned i = 0; i < count; ++i)
            {
                const auto& site = sites[i];
                if (*reinterpret_cast<const uint32_t*>(site.address) != site.original ||
                    changes[i].create(injector::detail::backend, site.address, &site.replacement, 1) != PCSX2_HOOK_OK)
                    return;
            }
            available = true;
        }
    }

    void UpdateMenuBackground()
    {
        timing::UpdateLimit();
        using namespace backdrop;
        if (!available)
            return;
        const auto screen = *reinterpret_cast<const unsigned*>(0x5BBFA0 + 0x520);
        const bool show = inGame && Menu() && screen <= 8 && screen != 7 &&
            !Scripted() && console::ps2settings::boolean(editor[0], false);
        if (changes[0].enabled() == show)
            return;
        for (unsigned i = 0; i < count; ++i)
        {
            auto status = show ? changes[i].enable() : changes[i].disable();
            if (status == PCSX2_HOOK_OK)
                continue;
            while (i)
            {
                --i;
                if (show) changes[i].disable();
                else changes[i].enable();
            }
            return Rejected(status);
        }
    }

    void Apply()
    {
        using namespace console::ps2settings;
        forcedAspect = console::parse_forced_aspect(settings[1].value);
        hudScale = console::bounded(std::strtof(settings[2].value, nullptr), 0.5f, 1.5f, 1.0f);
        auto dimension = [](unsigned index, float base) {
            return console::bounded(std::strtof(editor[index].value, nullptr) / base, 0.5f, 1.5f, 1.0f);
        };
        hudWidth = dimension(1, 1);
        hudHeight = dimension(2, 1);
        radarWidth = dimension(3, 90);
        radarHeight = dimension(4, 84);
        vc::camera::freeCamera = boolean(editor[5], false);
        hudAspect = console::parse_hud_aspect(settings[3].value);
        factor = console::bounded(std::strtof(settings[4].value, nullptr), 0.5f, 2.0f, 1.0f);
        long value;
        borders = integer(settings[5], value) && value >= 0 && value <= 3 ? int(value) : 3;
        if (blur)
        {
            auto status = boolean(settings[6], true) ? blur.enable() : blur.disable();
            if (status != PCSX2_HOOK_OK)
                Rejected(status);
        }
        if (nearLights)
        {
            auto status = boolean(settings[24], false) ? nearLights.disable() : nearLights.enable();
            if (status != PCSX2_HOOK_OK)
                Rejected(status);
        }
        menuAspect = console::parse_hud_aspect(editor[9].value);
        rim::enabled = boolean(editor[11], false);
        wideBackground = boolean(editor[10], false);
        animateBorders = boolean(editor[7], false);
        vc::camera::speedFov = boolean(editor[8], false);
        timing::menuRate = integer(editor[6], value) && (value == 30 || value == 60) ? int(value) : 0;
        timing::Set(integer(settings[10], value) && value == 60);
        timing::UpdateLimit();
        vc::camera::stickSpeed = console::bounded(std::strtof(settings[11].value, nullptr), 0.25f, 4, 1);
        vc::camera::invertStick = boolean(settings[12], false);
        vc::camera::hold = boolean(settings[13], false);
        vc::camera::mouseSpeed = console::bounded(std::strtof(settings[14].value, nullptr), 0.05f, 10, 1);
        vc::camera::invertMouse = boolean(settings[15], false);
        subtitleScale = console::bounded(std::strtof(settings[16].value, nullptr), 0.5f, 2, 1);
        iconFamily = integer(settings[17], value) && value >= 0 && value <= 3 ? int(value) : 0;
        vc::radio::keep = boolean(settings[18], false);
        if (!vc::radio::keep)
        {
            vc::radio::last = -1;
            vc::radio::tuned = 0;
        }
        vc::camera::shake = boolean(settings[20], false);
        vc::camera::threshold = integer(settings[21], value) && value >= 30 && value <= 250 ? value / 180.0f : 0.65f;
        vc::camera::intensity = integer(settings[22], value) && value >= 10 && value <= 300 ? value / 100.0f : 1.0f;
        vc::modern = boolean(settings[8], true);
        vc::keyboard = boolean(settings[9], false);
    }

    void Refresh()
    {
        loads.poll([] {
            if (console::ps2settings::read(settings))
            {
                console::ps2settings::read(editor);
                Apply();
                vc::Bindings<true>(settings + optionCount);
            }
        });
    }

    void Save(uint64_t mask)
    {
        static PCSX2FIniRequest request;
        request = { sizeof(request), 1, PCSX2F_SETTINGS_WRITE, 0, {} };
        for (unsigned i = 0; i < optionCount + vc::bindingCount; ++i)
        {
            if (!(mask & (1ull << i)))
                continue;
            auto& e = request.entries[request.count++];
            std::strcpy(e.section, settings[i].section);
            std::strcpy(e.key, settings[i].key);
            std::strcpy(e.value, settings[i].value);
            mask &= ~(1ull << i);
            if (!mask || request.count == PCSX2F_SETTINGS_MAX_ENTRIES)
            {
                if (console::ps2settings::request(request) != PCSX2F_SETTINGS_OK)
                {
                    std::strcpy(OSDText[2], "Could not save Vice City settings");
                    break;
                }
                request.count = 0;
            }
        }
        Apply();
    }

    struct Row
    {
        uint16_t action;
        char key[8];
        uint8_t reserved, page;
        int16_t x, y, alignment;
    };
    static_assert(sizeof(Row) == 18);
    auto* const rows = reinterpret_cast<Row*>(0x4A2926);
    Row display[8];
    int page, preset = 1;
    namespace bindingMenu = console::gta::bindingMenu;
    enum MenuPage { Display, Root, Graphics, Controls, Advanced, Groups, Bindings };
    constexpr int entries[][8] = {
        { 10, 23, 24, 25, 22, 12 },
        { 13, 4, 2, 3, 1, 5, 19, 6 },
        { 8, 9, 14, 15, 16, 17, 18, 20 },
        { 0, 7, 21 }
    };
    constexpr const char* categories[][3] = {
        { "Graphics", "Controls", "Advanced" },
        { "Graphismes", "Commandes", "Avance" },
        { "Grafik", "Steuerung", "Erweitert" },
        { "Grafica", "Comandi", "Avanzate" },
        { "Graficos", "Controles", "Avanzado" }
    };
    console::stories::Capture capture;
    unsigned group, slot;
    int RowCount()
    {
        constexpr int lengths[] = { 0, 6, 8, 8, 3, 8 };
        return page == Bindings ? int(bindingMenu::groups[group].count) : lengths[page];
    }

    const char* Category(int index)
    {
        return categories[&Language() - languages][index - 23];
    }

    const KeyLabels& Keys() { return keyLabels[&Language() - languages]; }

    console::stories::Action KeyAction(unsigned index)
    {
        using namespace console::stories;
        return Action(index);
    }

    void ResetOptions()
    {
        vc::Bindings<false>(settings + optionCount);
        Save(((1ull << vc::bindingCount) - 1) << optionCount);
    }

    int DetectPreset()
    {
        using console::ps2settings::boolean;
        const bool intro = boolean(settings[0], true);
        if (vc::radio::keep || iconFamily != (intro ? 0 : 2) || hudAspect || intro != boolean(settings[7], true) ||
            intro != boolean(settings[6], true) || intro != vc::modern ||
            borders != (intro ? 3 : 1))
            return 3;
        if (gameplayRate.enabled() != vc::camera::hold) return 3;
        return gameplayRate.enabled() ? (intro ? 2 : 3) : int(intro);
    }

    using Monitor = void(uintptr_t, const uint32_t*, float, float, float, float);
    using Print = void(const char16_t*, float, float);
    pcsx2::GameFunction<Monitor> monitor;
    pcsx2::GameCallback<Monitor> displayMonitor;
    pcsx2::GameFunction<Print> print;
    pcsx2::GameFunction<void(float, float)> fontScale;
    bool described;

    void Description(uintptr_t object, const uint32_t* color, float x, float y, float width, float height)
    {
        if (!page)
            return monitor(object, color, x, y, width, height);
        if (described)
            return;
        const unsigned line = *reinterpret_cast<const unsigned*>(0x5BBFA0 + 0x524);
        if (line >= unsigned(RowCount()))
            return;
        described = true;
        static char16_t hint[64];
        auto out = hint;
        const int index = page >= Groups ? 22 : entries[page - 1][line];
        const char* message = index == 22 ? (vc::keyboard ? Keys().hint : Keys().disabled) :
            index >= 23 ? Category(index) : Language().hint[index];
        for (auto s = message; *s && out < hint + 63; ++s)
            *out++ = *s;
        *out = 0;
        const float sx = *reinterpret_cast<float*>(0x697AF4);
        const float sy = *reinterpret_cast<float*>(0x697AF8);
        fontScale(sx * 0.56f, sy * 0.78f);
        print(hint, 140, 286);
        fontScale(sx, sy);
    }

    constexpr const char* ratios[] = { "Auto", "5:4", "4:3", "16:10", "16:9", "21:9", "32:9" };
    using Lookup = const char16_t*(uintptr_t, const char*);
    pcsx2::GameFunction<Lookup> lookup;
    pcsx2::GameCallback<Lookup> menuText;
    pcsx2::GameFunction<void(uintptr_t)> process;
    pcsx2::GameCallback<void(uintptr_t)> menuInput;

    const char16_t* Label(uintptr_t text, const char* key)
    {
        if (page && !std::strcmp(key, "FEH_DIS"))
            return u"Plugins";
        if (std::strncmp(key, "VCP", 3) || key[3] < '0' || key[3] > '7')
            return lookup(text, key);
        if (!page)
            return u"Plugins";
        const int line = key[3] - '0';
        if (line >= RowCount())
            return u"";
        const int index = page >= Groups ? 12 : entries[page - 1][line];
        static char16_t labels[8][96];
        auto out = labels[line];
        auto append = [&](const char* s) { while (*s && out < labels[line] + 95) *out++ = *s++; };
        const auto& language = Language();
        if (index >= 22 || page == Bindings || page == Groups)
        {
            if (page == Groups)
                append(bindingMenu::names[&language - languages][line]);
            else if (index >= 23)
                append(Category(index));
            else if (index == 22)
                append(Keys().heading);
            else
            {
                const unsigned key = bindingMenu::groups[group].actions[line];
                append(Keys().action[key]);
                append(slot ? "  2  " : "  1  ");
                char text[24];
                console::stories::KeyText(vc::bindings.keys[KeyAction(key)][slot], text);
                append(capture.active() && line == *reinterpret_cast<const int*>(0x5BC4C4) ? "..." : *text ? text : "-");
            }
            *out = 0;
            return labels[line];
        }
        append(language.labels[index]);
        if (index <= 10)
        {
            append("  ");
            if (index == 10)
                append(language.presets[DetectPreset()]);
            else if (!index || index >= 6)
                append(language.toggle[console::ps2settings::boolean(settings[index], false)]);
            else if (index == 5)
            {
                append(language.modes[borders]);
            }
            else
                append(settings[index].value);
        }
        if (index == 13)
            append(gameplayRate.enabled() ? "  60 FPS" : "  30 FPS");
        if (index >= 14 && index <= 19)
        {
            append("  ");
            const auto& option = settings[index - 3];
            append(index == 14 || index == 17 || index == 19 ? option.value : language.toggle[console::ps2settings::boolean(option, false)]);
        }
        if (index == 21)
        {
            append("  ");
            append(language.toggle[vc::radio::keep]);
        }
        if (index == 20)
        {
            constexpr const char* families[] = { "  Auto", "  Xbox", "  PlayStation", "  Nintendo" };
            append(families[iconFamily]);
        }
        *out = 0;
        return labels[line];
    }

    pcsx2::GameCallback<Print> optionPrint;
    using Highlight = void(const uint32_t*, float, float, float, float, float, float, float, float);
    pcsx2::GameFunction<Highlight> highlight;
    pcsx2::GameCallback<Highlight> optionHighlight;

    void HighlightRow(const uint32_t* color, float a, float b, float c, float d, float e, float f, float g, float h)
    {
        const auto line = *reinterpret_cast<const unsigned*>(0x5BC4C4);
        if (!page || line >= unsigned(RowCount()) || !rectangle)
            return highlight(color, a, b, c, d, e, f, g, h);
        const float y = rows[line].y;
        const console::Rect box{ 128, y + 22, 526, y - 2 };
        rectangle(&box, color);
    }

    void PrintOption(const char16_t* text, float x, float y)
    {
        if (!page || !text)
            return print(text, x, y);
        char16_t label[96]{};
        unsigned n = 0;
        while (text[n] && n < 95 && !(text[n] == ' ' && text[n+1] == ' '))
        {
            label[n] = text[n];
            ++n;
        }
        const float sx = *reinterpret_cast<float*>(0x697AF4);
        const float sy = *reinterpret_cast<float*>(0x697AF8);
        // Keep the two columns clear of each other and the slanted panel edge.
        fontScale(sx * (n > 16 ? 12.0f / n : 0.75f), sy);
        print(label, x, y);
        if (n < 95 && text[n])
        {
            const auto* value = text + n + 2;
            unsigned length = 0;
            while (value[length]) ++length;
            fontScale(sx * (length > 12 ? 9.0f / length : 0.75f), sy);
            print(value, 361, y);
        }
        fontScale(sx, sy);
    }

    void Change(int index, int step)
    {
        if (index == 20)
        {
            settings[17].value[0] = char('0' + (iconFamily + step + 4) % 4);
            settings[17].value[1] = 0;
            Save(1u << 17);
            return;
        }
        if (index == 13)
        {
            std::strcpy(settings[10].value, gameplayRate.enabled() ? "30" : "60");
            Save(1u << 10);
            return;
        }
        if (index == 10 || index == 12)
        {
            preset = DetectPreset();
            if (preset == 3) preset = 1;
            preset = index == 12 ? 1 : (preset + step + 3) % 3;
            const char* defaults[] = { "1", "Auto", "1.0", "Auto", "1.0", "3", "1", "1", "1", "0", preset == 2 ? "60" : "30",
                "1.0", "0", preset == 2 ? "1" : "0", "1.0", "0", "1.0", "0", "0" };
            const unsigned mask = index == 12 ? 524287 : 0x625E9;
            for (unsigned i = 0; i < sizeof(defaults) / sizeof(*defaults); ++i)
                if (mask & (1u << i))
                    std::strcpy(settings[i].value, preset || i == 10 ? defaults[i] : i == 17 ? "2" : i == 5 ? "1" : i == 3 ? "Auto" : "0");
            Save(mask);
            if (index == 12)
                ResetOptions();
            return;
        }
        if (index >= 14) index -= 3;
        auto& value = settings[index].value;
        if (index == 1 || index == 3)
        {
            int n = 0;
            while (n < 7 && std::strcmp(value, ratios[n])) ++n;
            std::strcpy(value, ratios[(n + step + 7) % 7]);
        }
        else if (index == 11 || index == 14)
        {
            const float next = (index == 11 ? vc::camera::stickSpeed : vc::camera::mouseSpeed) + step * 0.25f;
            console::decimal(value, console::bounded(next, index == 11 ? 0.25f : 0.05f, index == 11 ? 4 : 10, 1), 2);
        }
        else if (index == 2 || index == 4 || index == 16)
        {
            const float next = index == 2 ? hudScale + step * 0.1f : (index == 4 ? factor : subtitleScale) + step * 0.05f;
            const float maximum = index == 2 ? 1.5f : 2.0f;
            console::decimal(value, next < 0.499f ? maximum : next > maximum + 0.001f ? 0.5f : next, 2);
        }
        else if (index == 5)
        {
            value[0] = char('0' + ((borders + step + 4) % 4));
            value[1] = 0;
        }
        else
            std::strcpy(value, console::ps2settings::boolean(settings[index], false) ? "0" : "1");
        Save(1u << index);
    }

    void SetPage(int next, int& selection)
    {
        page = next;
        capture = {};
        slot = 0;
        selection = next ? 0 : 3;
        for (int i = 0; i < 8; ++i)
        {
            rows[i] = next ? Row{} : display[i];
            if ((next && i < RowCount()) || (!next && i == 3))
            {
                rows[i] = display[3];
                rows[i].action = 29;
                rows[i].x = next ? 140 : 320;
                rows[i].alignment = next ? 1 : 3;
                // Reuse Display's first and last baselines for the longer lists.
                if (next)
                    rows[i].y = int16_t(display[0].y + i * 180 / (RowCount() == 8 ? 7 : 6));
                std::strcpy(rows[i].key, "VCP0");
                rows[i].key[3] += i;
            }
        }
    }

    void Process(uintptr_t manager)
    {
        described = false;
        auto& selection = *reinterpret_cast<int*>(manager + 0x524);
        auto* pad = reinterpret_cast<const vc::Controller*>(vc::pad);
        auto& now = pad[0];
        auto& old = pad[1];
        const bool active = Menu() && *reinterpret_cast<int*>(manager + 0x520) == 5 &&
            *reinterpret_cast<uint8_t*>(manager + 0x54C);
        const bool enter = now.cross && !old.cross;
        if (page == Bindings && active && capture.active() && selection >= 0 && selection < RowCount())
        {
            if (now.triangle && !old.triangle)
                capture = {};
            else if (capture.update(vc::input) && !capture.cancelled)
            {
                const unsigned key = bindingMenu::groups[group].actions[selection];
                auto action = KeyAction(key);
                auto& keys = vc::bindings.keys[action];
                const uint8_t value = capture.cleared ? 0 : capture.result;
                // Wheel bindings are shared by weapons and the scope.
                if (keys[slot ^ 1] == value && value)
                    keys[slot ^ 1] = keys[slot];
                keys[slot] = value;
                vc::bindings.format(action, settings[optionCount + key].value);
                Save(1ull << (optionCount + key));
            }
            return;
        }
        if (page && (!active || now.start))
            SetPage(0, selection);
        if (!page)
        {
            if (active && selection == 3 && enter)
                SetPage(1, selection);
            else
                process(manager);
            return;
        }
        if (now.triangle && !old.triangle)
        {
            const int parentRow = page == Bindings ? int(group) : page - 1;
            SetPage(page == Root ? Display : page == Bindings ? Groups : Root, selection);
            if (page)
                selection = parentRow;
        }
        else if (now.down && !old.down)
            selection = (selection + 1) % RowCount();
        else if (now.up && !old.up)
            selection = (selection + RowCount() - 1) % RowCount();
        else if (enter || (now.left && !old.left) || (now.right && !old.right))
        {
            if (page == Bindings)
            {
                if (!enter)
                    slot ^= 1;
                else if (vc::keyboard)
                    capture.start();
                return;
            }
            if (page == Groups)
            {
                if (enter)
                {
                    group = selection;
                    SetPage(Bindings, selection);
                }
                return;
            }
            const int index = entries[page - 1][selection];
            if (index >= 22)
            {
                if (enter)
                    SetPage(selection + 1, selection);
            }
            else if (index != 12 || enter)
                Change(index, now.left ? -1 : 1);
        }
    }

    namespace backdrop
    {
        using Tile = void(uintptr_t, const console::Rect*, const uint32_t*);
        pcsx2::GameFunction<Tile> drawTile;
        pcsx2::GameCallback<Tile> tile;
        pcsx2::GameCallback<Highlight> edge;

        void DrawTile(uintptr_t sprite, const console::Rect* rect, const uint32_t* color)
        {
            drawTile(sprite, rect, color);
            if (!wideBackground || rect->left != 0 || !Menu())
                return;
            // Each background layer has five 128-unit columns. Repeat only
            // the missing columns, keeping the native tile size and phase.
            const float margin = 320 * (MenuCanvas(DisplayAspect()) / nativeAspect - 1);
            tiledMenu = true;
            auto extra = *rect;
            for (float x = 0; x < margin; x += 128)
            {
                extra.left = -128 - x;
                extra.right = -x;
                drawTile(sprite, &extra, color);
                extra.left = 640 + x;
                extra.right = 768 + x;
                drawTile(sprite, &extra, color);
            }
        }

        void DrawEdge(const uint32_t* color, float a, float b, float c, float d, float e, float f, float g, float h)
        {
            const float scale = Menu() ? MenuCanvas(DisplayAspect()) / nativeAspect : 1;
            auto x = [scale](float v) { return 320 + (v - 320) * scale; };
            highlight(color, x(a), b, x(c), d, x(e), f, x(g), h);
        }

        void InstallTiles()
        {
            constexpr uintptr_t edges[] = { 0x27242C, 0x272484, 0x2724DC, 0x272534,
                                            0x272794, 0x2727EC, 0x272844, 0x27289C };
            for (auto site : edges)
                if (!Calls(site, 0x2DF400))
                    return;
            if (!Calls(0x272374, 0x2DF630) || !Calls(0x2726DC, 0x2DF630) ||
                drawTile.bind(0x2DF630) != PCSX2_HOOK_OK || tile.bind(DrawTile) != PCSX2_HOOK_OK ||
                edge.bind(DrawEdge) != PCSX2_HOOK_OK)
                return;
            injector::MakeCALL(0x272374, tile.address());
            injector::MakeCALL(0x2726DC, tile.address());
            for (auto site : edges)
                injector::MakeCALL(site, edge.address());
        }
    }

    void InstallMenu()
    {
        if (!Calls(0x2750AC, 0x2689A0) || !Calls(0x26E4CC, 0x1964F0) ||
            !Calls(0x26DCF8, 0x1964F0) || !Calls(0x26DD7C, 0x1964F0) || !Calls(0x26FF2C, 0x2DF6A0) ||
            std::strcmp(rows[3].key, "FED_WIS") || rows[6].action != 29 || rows[7].action)
        {
            std::strcpy(OSDText[1], "Vice City menu code differs");
            return;
        }
        if (monitor.bind(0x2DF6A0) != PCSX2_HOOK_OK || displayMonitor.bind(Description) != PCSX2_HOOK_OK ||
            print.bind(0x2D6250) != PCSX2_HOOK_OK || fontScale.bind(0x2D52F0) != PCSX2_HOOK_OK)
            return;
        backdrop::Install();
        if (!Calls(0x26FC48, 0x2D6250) || !Calls(0x26FA10, 0x2DF400) || !Calls(0x26FB90, 0x2DF400) ||
            highlight.bind(0x2DF400) != PCSX2_HOOK_OK || optionHighlight.bind(HighlightRow) != PCSX2_HOOK_OK ||
            optionPrint.bind(PrintOption) != PCSX2_HOOK_OK)
            return;
        backdrop::InstallTiles();
        injector::MakeCALL(0x26FC48, optionPrint.address());
        injector::MakeCALL(0x26FA10, optionHighlight.address());
        injector::MakeCALL(0x26FB90, optionHighlight.address());
        std::memcpy(display, rows, sizeof(display));
        int unused;
        SetPage(0, unused);
        process.bind(0x2689A0);
        lookup.bind(0x1964F0);
        menuInput.bind(Process);
        menuText.bind(Label);
        injector::MakeCALL(0x2750AC, menuInput.address());
        injector::MakeCALL(0x26FF2C, displayMonitor.address());
        injector::MakeCALL(0x26DCF8, menuText.address());
        injector::MakeCALL(0x26DD7C, menuText.address());
        injector::MakeCALL(0x26E4CC, menuText.address());
    }
}
