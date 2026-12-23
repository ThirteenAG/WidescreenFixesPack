#include "Game.hpp"
#include "MenuText.hpp"
#include "Shared/Console/PortableSettings.hpp"
#include "Shared/Console/PspRightStick.hpp"
#include "Shared/Console/Text.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
extern "C"
{
#include <psputility_sysparam.h>
}

// Plugins page in the pause menu. The pause list is the game's own menu list:
// rows are added through its row builder and every row calls MenuAction with
// its id. The list keeps three row groups (+700 written, +704 shown); a page
// is built into the written group and the game shows it after the callback.
namespace mcdub
{
    namespace
    {
        using menu::Word;
        struct Delegate
        {
            uintptr_t object;
            int adjustment;
            uintptr_t function;
            int argument;
            int kind;
        };
        struct SavedRow
        {
            Delegate action;
            int id, high, flags;
            char text[4][96];
        };
        using AddRow = injector::game_fn<uintptr_t(uintptr_t, int, int, int, int, const Delegate*)>;
        using SetText = injector::game_fn<void(uintptr_t, uintptr_t, int, const char*)>;
        using Clear = injector::game_fn<void(uintptr_t, int)>;
        SafetyMipsInline pauseHook;
        uintptr_t managerSlot, callback, pageObject;
        AddRow addRow;
        SetText setText;
        Clear clear;
        SavedRow saved[16];
        unsigned savedCount;

        enum Page
        {
            Native,
            Root,
            Settings,
            Presets,
            HelpTopics,
            HelpText
        };
        enum Id
        {
            None,
            Open = 100,
            Help,
            More,
            SettingRow = 200,
            PresetRow = 300,
            TopicRow = 400,
            Return = 900
        };
        // Settings page rows after the preset row.
        enum Row
        {
            Fov,
            HudBox,
            HudSize,
            Borders,
            Rate,
            Skip,
            Analog,
            Speed,
            RowCount
        };
        constexpr Word rowLabels[RowCount]{
            Word::FOVFactor, Word::HudAspectRatioConstraint, Word::HUDScale,        Word::CutsceneBorders,
            Word::FPSLimit,  Word::SkipIntro,                Word::DualAnalogPatch, Word::GamepadCameraSpeed};
        constexpr Word rowHelp[RowCount]{Word::FOVFactorHelp,         Word::HudAspectRatioConstraintHelp,
                                         Word::HUDScaleHelp,          Word::CutsceneBordersHelp,
                                         Word::FPSLimitHelp,          Word::SkipIntroHelp,
                                         Word::DualAnalogPatchHelp,   Word::GamepadCameraSpeedHelp};
        constexpr const char* boxes[]{"Auto", "4:3", "16:9", "21:9", "32:9"};
        constexpr float boxAspects[]{0.0f, 4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f, 32.0f / 9.0f};
        constexpr const char* languageIds[]{"auto", "en", "fr", "de", "it", "es"};

        Page page;
        int topic, helpPage, preset, textLanguage, systemLanguage;
        bool startSkip, startAnalog, saveError;
        int pendingSelect = -1;
        unsigned pendingCount, pendingFrames, pendingGroup;
        int rowIds[16];
        unsigned rowCount;
        IniSnapshot configSnapshot;

        int CurrentLanguage()
        {
            return textLanguage ? textLanguage - 1 : systemLanguage;
        }
        const char* Label(Word word)
        {
            return menu::labels[CurrentLanguage()][unsigned(word)];
        }

        uintptr_t Pages()
        {
            const auto manager = managerSlot ? at<uintptr_t>(managerSlot) : 0;
            return manager ? at<uintptr_t>(manager + 12) : 0;
        }

        uintptr_t List()
        {
            const auto pages = Pages();
            return pages ? at<uintptr_t>(pages + 53 * 4) : 0;
        }

        bool PauseActive()
        {
            // The native pause frontend sets this on entry and clears it on resume.
            const auto pages = Pages();
            const auto state = pages ? at<uintptr_t>(pages + 12) : 0;
            return state && at<uint8_t>(state + 539);
        }
        // The pause panel fits eleven rows on screen.
        unsigned MaxRows(uintptr_t list)
        {
            return std::min(at<unsigned>(list + 660), 11u);
        }
        int PresetOf()
        {
            if (skipIntro != dualAnalog || cutsceneBorders != (skipIntro ? 3 : 1) || (fullRate && !skipIntro))
                return 3;
            return skipIntro ? (fullRate ? 2 : 1) : 0;
        }
        int BoxIndex()
        {
            for (int i = 1; i < 5; ++i)
                if (std::fabs(hudAspect - boxAspects[i]) < 0.01f)
                    return i;
            return 0;
        }

        bool Save(const IniValue* entries, unsigned count)
        {
            IniWriter<> writer;
            saveError = !writer.update(cfgPath, entries, count, IniUpdate::Replace, configSnapshot.Bytes());
            return !saveError;
        }

        bool Save(const char* key, const char* value)
        {
            IniValue entry{"MAIN", key, {}};
            console::Text<sizeof(entry.value)> text(entry.value);
            text.append(value);
            return Save(&entry, 1);
        }

        bool SaveFloat(const char* key, float value)
        {
            char buffer[16];
            console::Text<sizeof(buffer)> text(buffer);
            text.decimal(value, 2);
            return Save(key, buffer);
        }

        float NextStep(float value, float max, float step)
        {
            constexpr float min = 0.5f;
            if (value >= max - 0.001f)
                return min;
            return std::min(max, min + (std::floor((value - min) / step + 0.001f) + 1.0f) * step);
        }

        void Select(uintptr_t list, unsigned group, unsigned index)
        {
            const auto rows = at<uintptr_t>(list + 684);
            const auto row = rows + 16 * (group * at<unsigned>(list + 660) + index);
            at<unsigned>(list + 720 + group * 16) = index;
            at<uint8_t>(list + 724 + group * 16) = 1;
            at<uint32_t>(list + 728 + group * 16) = at<uint32_t>(row);
            at<uint32_t>(list + 732 + group * 16) = at<uint32_t>(row + 4);
        }

        void MenuAction(uintptr_t, int action);
        enum class OptionsRead { Unavailable, Unchanged, Changed };
        PspRightStick hostRightStick;

        OptionsRead LoadOptions(bool startup);
        void Add(uintptr_t list, int id, const char* text)
        {
            if (rowCount >= MaxRows(list))
                return;
            Delegate action{pageObject, 0, callback, id, 2};
            const auto row = addRow(list, 0, id, 0, 0, &action);
            setText(list, row, 2, text);
            rowIds[rowCount++] = id;
        }
        void AddValue(uintptr_t list, int id, const char* label, const char* value)
        {
            char line[96];
            console::Text<sizeof(line)> text(line);
            text.append(label);
            text.append(": ");
            text.append(value);
            Add(list, id, line);
        }
        // Help text split into lines that fit the pause panel; long texts continue
        // on further pages.
        constexpr unsigned helpLines = 7;
        bool Paragraph(uintptr_t list, const char* text, unsigned skip = 0, unsigned lines = 16)
        {
            constexpr unsigned width = 34;
            unsigned line = 0;
            while (*text)
            {
                unsigned length = 0, cut = 0;
                while (text[length] && length < width)
                {
                    if (text[length] == ' ')
                        cut = length;
                    ++length;
                }
                if (text[length] && cut)
                    length = cut;
                if (line >= skip + lines || rowCount + 1 >= MaxRows(list))
                    return true;
                if (line++ >= skip)
                {
                    char row[width + 1]{};
                    std::memcpy(row, text, length);
                    Add(list, None, row);
                }
                text += length;
                while (*text == ' ')
                    ++text;
            }
            return false;
        }

        void Snapshot(uintptr_t list, unsigned group)
        {
            const auto count = at<unsigned>(list + 668 + group * 4);
            const auto maxRows = at<unsigned>(list + 660);
            const auto columns = std::min(at<unsigned>(list + 664), 4u);
            const auto rows = at<uintptr_t>(list + 684);
            savedCount = std::min(count, 16u);
            for (unsigned i = 0; i < savedCount; ++i)
            {
                auto& out = saved[i];
                out.action = at<Delegate>(list + 256 + 20 * i);
                const auto row = rows + 16 * (group * maxRows + i);
                out.id = at<int>(row);
                out.high = at<int>(row + 4);
                out.flags = at<int>(row + 12);
                const auto cells = at<uintptr_t>(row + 8);
                for (unsigned c = 0; c < 4; ++c)
                {
                    const char* text =
                        c < columns ? reinterpret_cast<const char*>(at<uintptr_t>(cells + c * 8)) : nullptr;
                    console::Text<sizeof(out.text[c])> copy(out.text[c]);
                    copy.append(text ? text : "");
                }
            }
        }

        // Shows the selection once the game has put the new page on screen.
        void Finish(uintptr_t list, unsigned group, int selectId)
        {
            unsigned index = 0;
            for (unsigned i = 0; i < rowCount; ++i)
                if (rowIds[i] == selectId)
                    index = i;
            Select(list, group, index);
            pendingSelect = int(index);
            pendingCount = rowCount;
            pendingGroup = group;
            pendingFrames = 0;
        }

        void Restore(uintptr_t list, unsigned group)
        {
            at<unsigned>(list + 700) = group;
            clear(list, 1);
            rowCount = 0;
            for (unsigned i = 0; i < savedCount; ++i)
            {
                auto& old = saved[i];
                const auto row = addRow(list, 0, old.id, old.high, old.flags, &old.action);
                for (unsigned c = 0; c < 4; ++c)
                    if (old.text[c][0])
                        setText(list, row, c, old.text[c]);
                rowIds[rowCount++] = old.id;
            }
            page = Native;
            Finish(list, group, rowIds[savedCount ? savedCount - 1 : 0]);
        }

        const char* Value(int row, char (&buffer)[32])
        {
            console::Text<sizeof(buffer)> text(buffer);
            switch (row)
            {
                case Fov:
                    text.fixed(fovFactor, 2);
                    break;
                case HudBox: {
                    const int box = BoxIndex();
                    if (box)
                        text.append(boxes[box]);
                    else if (hudAspect == 0.0f)
                        text.append(Label(Word::Auto));
                    else
                    {
                        text.fixed(hudAspect, 2);
                        text.append(":1");
                    }
                    break;
                }
                case HudSize:
                    text.integer(uint32_t(hudScale * 100.0f + 0.5f));
                    text.character('%');
                    break;
                case Borders:
                    text.append(Label(Word(unsigned(Word::BordersOff) + unsigned(cutsceneBorders))));
                    break;
                case Rate:
                    text.append(fullRate ? "60 FPS" : "30 FPS");
                    break;
                case Skip:
                    text.append(Label(skipIntro ? Word::On : Word::Off));
                    break;
                case Speed:
                    text.fixed(cameraSpeed, 1);
                    break;
                default:
                    text.append(Label(dualAnalog ? Word::On : Word::Off));
                    break;
            }
            return buffer;
        }

        void Build(uintptr_t list, unsigned group, int selectId)
        {
            at<unsigned>(list + 700) = group;
            clear(list, 1);
            rowCount = 0;
            char value[32];
            switch (page)
            {
                case Root:
                    Add(list, Open, "Midnight Club 3 Fusion Fix");
                    Add(list, Help, Label(Word::Help));
                    break;
                case Settings:
                    AddValue(list, SettingRow + RowCount, Label(Word::Preset),
                             Label(preset == 3 ? Word::Custom : Word(unsigned(Word::Vanilla) + unsigned(preset))));
                    for (int row = 0; row < RowCount; ++row)
                        AddValue(list, SettingRow + row, Label(rowLabels[row]), Value(row, value));
                    if (saveError)
                        Add(list, None, Label(Word::SaveError));
                    else if (skipIntro != startSkip || dualAnalog != startAnalog)
                        Add(list, None, Label(Word::Restart));
                    break;
                case Presets:
                    for (int i = 0; i < 3; ++i)
                        Add(list, PresetRow + i, Label(Word(unsigned(Word::Vanilla) + unsigned(i))));
                    break;
                case HelpTopics:
                    Add(list, TopicRow + RowCount, Label(Word::Preset));
                    for (int row = 0; row < RowCount; ++row)
                        Add(list, TopicRow + row, Label(rowLabels[row]));
                    break;
                default:
                    Add(list, None, Label(topic == RowCount ? Word::Preset : rowLabels[topic]));
                    if (Paragraph(list, Label(topic == RowCount ? Word::PresetHelp : rowHelp[topic]),
                                  helpPage * helpLines, helpLines))
                        Add(list, More, "...");
                    break;
            }
            Add(list, Return, Label(Word::Back));
            Finish(list, group, selectId);
        }

        void Change(int row)
        {
            if (LoadOptions(false) == OptionsRead::Unavailable)
            {
                saveError = true;
                return;
            }
            switch (row)
            {
                case Fov: {
                    const float next = NextStep(fovFactor, 2.0f, 0.05f);
                    if (SaveFloat("FOVFactor", next))
                        fovFactor = next;
                    break;
                }
                case HudBox: {
                    const int box = (BoxIndex() + 1) % 5;
                    if (Save("HudAspectRatioConstraint", boxes[box]))
                        hudAspect = boxAspects[box];
                    break;
                }
                case HudSize: {
                    const float next = NextStep(hudScale, 1.5f, 0.05f);
                    if (SaveFloat("HudScale", next))
                        hudScale = next;
                    break;
                }
                case Borders: {
                    const int next = (cutsceneBorders + 1) % 4;
                    char digit[]{char('0' + next), '\0'};
                    if (Save("CutsceneBorders", digit))
                    {
                        cutsceneBorders = next;
                        preset = PresetOf();
                    }
                    break;
                }
                case Rate:
                    if (Save("FPSLimit", fullRate ? "30" : "60"))
                    {
                        fullRate = !fullRate;
                        ApplyFrameRate();
                        preset = PresetOf();
                    }
                    break;
                case Speed: {
                    const float next = NextStep(cameraSpeed, 2.0f, 0.1f);
                    if (SaveFloat("GamepadCameraSpeed", next))
                        cameraSpeed = next;
                    break;
                }
                case Skip:
                    if (Save("SkipIntro", skipIntro ? "0" : "1"))
                    {
                        skipIntro = !skipIntro;
                        preset = PresetOf();
                    }
                    break;
                default:
                    if (Save("DualAnalogPatch", dualAnalog ? "0" : "1"))
                    {
                        dualAnalog = !dualAnalog;
                        preset = PresetOf();
                    }
                    break;
            }
        }

        void ApplyPreset(int value)
        {
            if (LoadOptions(false) == OptionsRead::Unavailable)
            {
                saveError = true;
                return;
            }
            const bool enabled = value != 0;
            const int borders = enabled ? 3 : 1;
            const IniValue entries[]{
                {"MAIN", "SkipIntro", {enabled ? '1' : '0'}},
                {"MAIN", "DualAnalogPatch", {enabled ? '1' : '0'}},
                {"MAIN", "CutsceneBorders", {char('0' + borders)}},
                {"MAIN", "FPSLimit", {value == 2 ? '6' : '3', '0'}},
            };
            if (Save(entries, sizeof(entries) / sizeof(entries[0])))
            {
                preset = value;
                skipIntro = dualAnalog = enabled;
                cutsceneBorders = borders;
                fullRate = value == 2;
                ApplyFrameRate();
            }
        }

        void MenuAction(uintptr_t, int action)
        {
            const auto list = List();
            const unsigned group = at<unsigned>(list + 700);
            int select = Return;
            switch (page)
            {
                case Native:
                    Snapshot(list, at<unsigned>(list + 704));
                    page = Root;
                    select = Open;
                    break;
                case Root:
                    if (action == Return)
                    {
                        Restore(list, group);
                        return;
                    }
                    if (action == Help)
                    {
                        page = HelpTopics;
                        select = TopicRow + RowCount;
                    }
                    else
                    {
                        page = Settings;
                        select = SettingRow + RowCount;
                    }
                    break;
                case Settings:
                    if (action == Return)
                    {
                        page = Root;
                        select = Open;
                    }
                    else if (action == SettingRow + RowCount)
                    {
                        page = Presets;
                        select = PresetRow + (preset == 3 ? 1 : preset);
                    }
                    else if (action >= SettingRow && action < SettingRow + RowCount)
                    {
                        Change(action - SettingRow);
                        select = action;
                    }
                    else
                        select = action;
                    break;
                case Presets:
                    if (action >= PresetRow && action < PresetRow + 3)
                        ApplyPreset(action - PresetRow);
                    page = Settings;
                    select = SettingRow + RowCount;
                    break;
                case HelpTopics:
                    if (action == Return)
                    {
                        page = Root;
                        select = Help;
                        break;
                    }
                    topic = action - TopicRow;
                    helpPage = 0;
                    page = HelpText;
                    break;
                default:
                    if (action == More)
                    {
                        ++helpPage;
                        select = Return;
                    }
                    else if (action != Return)
                        select = action;
                    else
                    {
                        page = HelpTopics;
                        select = TopicRow + topic;
                    }
                    break;
            }
            Build(list, group, select);
        }

        int Pause(uintptr_t object, uint8_t argument)
        {
            const int result = pauseHook.call<int>(object, argument);
            page = Native;
            pageObject = object;
            pendingSelect = -1;
            const auto list = List();
            if (!list)
                return result;
            const unsigned group = at<unsigned>(list + 700);
            const unsigned count = at<unsigned>(list + 668 + group * 4);
            if (count && count < MaxRows(list))
            {
                Delegate action{pageObject, 0, callback, Open, 2};
                const auto row = addRow(list, 0, int(count), 0, 0, &action);
                setText(list, row, 2, Label(Word::Plugins));
            }
            return result;
        }

        OptionsRead LoadOptions(bool startup)
        {
            auto& settings = configSnapshot;
            if (!settings.Read(cfgPath))
                return OptionsRead::Unavailable;

            const float previousFov = fovFactor;
            const float previousHudAspect = hudAspect;
            const float previousHudScale = hudScale;
            const float previousCameraSpeed = cameraSpeed;
            const int previousBorders = cutsceneBorders;
            const bool previousRate = fullRate;
            const bool previousSkip = skipIntro;
            const bool previousAnalog = dualAnalog;

            char ratio[64];
            if (settings.Text("MAIN", "ForceAspectRatio", ratio, sizeof(ratio)))
            {
                const float forced = console::parse_forced_aspect(ratio);
                automaticAspect = forced <= 0.0f;
                if (!automaticAspect)
                    targetAspect = forced;
                RefreshAspect();
            }
            if (settings.Text("MAIN", "HudAspectRatioConstraint", ratio, sizeof(ratio)))
                hudAspect = console::parse_hud_aspect(ratio);
            fovFactor = std::clamp(settings.Real("MAIN", "FOVFactor", fovFactor), 0.5f, 2.0f);
            hudScale = std::clamp(settings.Real("MAIN", "HudScale", hudScale), 0.5f, 1.5f);
            cameraSpeed = std::clamp(settings.Real("MAIN", "GamepadCameraSpeed", cameraSpeed), 0.5f, 2.0f);
            const float borders =
                std::clamp(settings.Real("MAIN", "CutsceneBorders", float(cutsceneBorders)), 0.0f, 3.0f);
            if (float(int(borders)) == borders)
                cutsceneBorders = int(borders);
            skipIntro = settings.Toggle("MAIN", "SkipIntro", skipIntro);
            dualAnalog = settings.Toggle("MAIN", "DualAnalogPatch", dualAnalog);
            const float rate = settings.Real("MAIN", "FPSLimit", fullRate ? 60.0f : 30.0f);
            if (rate == 30.0f || rate == 60.0f)
                fullRate = rate == 60.0f;
            preset = PresetOf();

            char language[16];
            if (startup && settings.Text("MAIN", "TextLanguage", language, sizeof(language)))
                for (int i = 0; i < 6; ++i)
                    if (!std::strcmp(language, languageIds[i]))
                        textLanguage = i;
            const bool changed = previousFov != fovFactor || previousHudAspect != hudAspect || previousHudScale != hudScale ||
                previousCameraSpeed != cameraSpeed || previousBorders != cutsceneBorders ||
                previousRate != fullRate || previousSkip != skipIntro || previousAnalog != dualAnalog;
            if (previousRate != fullRate && !startup)
                ApplyFrameRate();
            return changed ? OptionsRead::Changed : OptionsRead::Unchanged;
        }
    } // namespace

    void RefreshDisplayOptions()
    {
        if (startAnalog)
        {
            hostRightStick.Poll(sceKernelGetSystemTimeLow());
            mappedRightStick = hostRightStick.Mapped();
        }
        if (page != Native && !PauseActive())
        {
            page = Native;
            pendingSelect = -1;
        }
        static uint32_t lastRead;
        const uint32_t now = sceKernelGetSystemTimeLow();
        if (lastRead && now - lastRead < 1000000u)
            return;
        lastRead = now;
        if (LoadOptions(false) != OptionsRead::Changed || page != Settings)
            return;

        const auto list = List();
        if (!list)
            return;
        const auto group = pendingSelect >= 0 ? pendingGroup : at<unsigned>(list + 704);
        const auto index = pendingSelect >= 0 ? unsigned(pendingSelect) : at<unsigned>(list + 720 + group * 16);
        const int selected = index < rowCount ? rowIds[index] : SettingRow + RowCount;
        // Adding rows marks the native list dirty. The next frame publishes its
        // write group, so rebuild that group with the current selection.
        Build(list, at<unsigned>(list + 700), selected);
    }

    // Called while a menu page draws: the game picks the selection of a new page
    // from the previous one, so the intended row is selected once it shows.
    void MenuFrame()
    {
        if (pendingSelect < 0)
            return;
        const auto list = List();
        if (!list || (page != Native && !PauseActive()))
        {
            pendingSelect = -1;
            return;
        }
        const unsigned group = at<unsigned>(list + 704);
        if (group == pendingGroup && at<unsigned>(list + 668 + group * 4) == pendingCount)
        {
            Select(list, group, unsigned(pendingSelect));
            pendingSelect = -1;
        }
        else if (++pendingFrames > 30)
        {
            pendingSelect = -1;
        }
    }

    void ReadMenuOptions()
    {
        LoadOptions(true);
        if (dualAnalog)
        {
            hostRightStick.Initialize(sceKernelGetSystemTimeLow());
            mappedRightStick = hostRightStick.Mapped();
        }
        int system = 0;
        sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &system);
        switch (system)
        {
            case PSP_SYSTEMPARAM_LANGUAGE_FRENCH:
                systemLanguage = 1;
                break;
            case PSP_SYSTEMPARAM_LANGUAGE_GERMAN:
                systemLanguage = 2;
                break;
            case PSP_SYSTEMPARAM_LANGUAGE_ITALIAN:
                systemLanguage = 3;
                break;
            case PSP_SYSTEMPARAM_LANGUAGE_SPANISH:
                systemLanguage = 4;
                break;
            default:
                systemLanguage = 0;
                break;
        }
        startSkip = skipIntro;
        startAnalog = dualAnalog;
        preset = PresetOf();
    }

    void InstallNativeMenu()
    {
        const auto pause =
            pattern.get_first("C0 FE BD 27 ?? ?? 86 8F 1C 01 B1 AF", 0);
        managerSlot = gameGP + int16_t(injector::ReadMemory<uint16_t>(pause + 4));
        addRow = AddRow(pattern.get_first(
            "90 FF BD 27 48 00 B3 AF 00 00 25 8D", 0));
        setText = SetText(pattern.get_first(
            "D0 FF BD 27 10 00 B0 AF 14 00 B1 AF 25 80 80 00 25 88 A0 00 08 00 24 8E", 0));
        clear = Clear(pattern.get_first("90 02 86 90 21 00 C0 10 FF 00 A5 30", 0));
        callback = injector::detail::callback_address(&MenuAction);
        pauseHook = safetymips::create_inline(pause, Pause);
    }
} // namespace mcdub
