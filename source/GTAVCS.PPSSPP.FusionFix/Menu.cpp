#include "Game.hpp"
#include "ModernControlText.hpp"
#include "Shared/Console/PortableIni.hpp"
#include "Shared/Console/Text.hpp"
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <cstring>
#include <cmath>

// Native Display menu extension. The game's own slider/multistate widgets are
// copied into bounded module storage; the game's navigation, fonts, highlights,
// sliders and translated on/off strings draw them. Original lists are restored
// before the game destroys or reloads the frontend pages.
// One "Plugins" row opens the list of plugins with this fix's page, which has
// its own rows, presets and Restore Defaults.
namespace vcsws {
namespace {
struct CharList { char *begin, *end, *capacity; };
template<class T> struct List { T *begin, *end, *capacity; };
struct MenuItem {
    CharList name;
    int x, y, width, height;
    float scale;
    uint8_t visible, padding0[3];
    uintptr_t vtable;
    int hook, hookType;
    uint8_t render, padding1[3];
    CharList label;
    int labelX, labelY;
    uint8_t normal[4], focused[4];
    float scaleX, scaleY;
    int horizontal, vertical;
    uint16_t font, padding2;
    List<void*> actions[7];
};
struct Widget {
    MenuItem item;
    union {
        struct { float value; int minimum, maximum; uint8_t steps, padding[3]; } slider;
        struct { List<CharList> strings; uint8_t count, index, previous, padding; } toggle;
    };
};
struct MenuPage {
    CharList name; int width, height; uint8_t inputSent, padding[3]; CharList defaultItem;
    List<MenuItem*> items; MenuItem* selected; int trigger;
};
static_assert(sizeof(MenuItem) == 0xB8 && offsetof(MenuItem, hook) == 0x28 && offsetof(MenuItem, label) == 0x34 &&
    offsetof(MenuItem, horizontal) == 0x58 && offsetof(MenuItem, actions) == 0x64);
static_assert(sizeof(Widget) == 0xC8 && sizeof(MenuPage) == 0x38 && offsetof(MenuPage, items) == 0x24);

enum Option : int { FrameRate = 0x100, MoreOptions, HudSize, RadarSize, MultiplayerRadar,
    FieldOfView, CutsceneBorders, FastLoading, Preset, ApplyPreset,
    DisplayPage, GamePage, VehicleLights, IconSet,
    FixPage, FixDefaults, SkipIntro, HudBox, HoldCamera, ModernControls, PcCheats, AspectRatio, LockRadio,
    SubtitlesSize, Back, OptionEnd };
constexpr unsigned optionCount = OptionEnd - FrameRate;
constexpr char keys[optionCount][20] = {"WF_FRAME_RATE", "WF_MORE_OPTIONS", "WF_HUD_SIZE", "WF_RADAR_SIZE",
    "WF_MP_RADAR", "WF_FOV", "WF_CUT_BORDERS", "WF_FAST_LOADING", "WF_PRESET",
    "WF_APPLY_PRESET", "WF_DISPLAY", "WF_GAME", "WF_LIGHTS",
    "WF_ICONS", "WF_FIX_PAGE", "WF_FIX_DEFAULTS", "WF_SKIP_INTRO", "WF_HUD_BOX", "WF_HOLD_CAMERA",
    "WF_MODERN_CONTROLS", "WF_PC_CHEATS", "WF_ASPECT", "WF_LOCK_RADIO", "WF_SUBTITLES", "WF_BACK"};
constexpr char16_t captions[optionCount][28] = {u"FRAME RATE:", u"PLUGINS", u"HUD SIZE:",
    u"RADAR SIZE:", u"MULTIPLAYER RADAR SIZE:", u"FIELD OF VIEW:", u"CUTSCENE BORDERS:",
    u"FAST LOADING:", u"PRESET:", u"APPLY PRESET", u"DISPLAY AND CAMERA",
    u"GAME", u"VEHICLE LIGHTS (RESTART):",
    u"CONTROLLER ICONS:", u"FUSION FIX", u"RESTORE DEFAULTS", u"SKIP INTRO (RESTART):", u"HUD ASPECT RATIO:",
    u"HOLD VEHICLE CAMERA:", u"MODERN LAYOUT (RESTART):", u"PC CHEATS:", u"ASPECT RATIO:", u"KEEP RADIO STATION:", u"SUBTITLES SIZE:", u""};
constexpr char fpsKeys[2][12] = {"WF_FPS_30", "WF_FPS_60"};
constexpr char16_t fpsText[2][4] = {u"30", u"60"};
constexpr char onOff[2][16] = {"WF_BOOL_OFF", "WF_BOOL_ON"};
constexpr char bordersKeys[4][16] = {"WF_CB_OFF", "WF_CB_LETTERBOX", "WF_CB_PILLARBOX", "WF_CB_BOTH"};
constexpr char16_t bordersText[4][12] = {u"OFF", u"LETTERBOX", u"PILLARBOX", u"BOTH"};
constexpr char16_t onOffText[2][4] = {u"OFF", u"ON"};
constexpr char presetKeys[4][16] = {"WF_CUSTOM", "WF_VANILLA", "WF_RECOMMENDED", "WF_ENHANCED"};
constexpr char16_t presetText[4][16] = {u"CUSTOM", u"VANILLA", u"RECOMMENDED", u"ENHANCED"};
constexpr char loadingKeys[3][16] = {"WF_BOOL_OFF", "WF_LOAD", "WF_LOAD_FADES"};
constexpr char16_t loadingText[2][20] = {u"LOADING", u"LOADING AND FADES"};
constexpr char iconTokens[9][5] = {"PSP", "360", "XBO", "PS3", "PS4", "PS5", "SWI", "DEK", "Auto"};
constexpr char iconKeys[9][16] = {"WF_ICON_PSP", "WF_ICON_360", "WF_ICON_XBO", "WF_ICON_PS3", "WF_ICON_PS4", "WF_ICON_PS5", "WF_ICON_SWI", "WF_ICON_DEK", "WF_ICON_AUTO"};
constexpr char16_t iconText[9][16] = {u"ORIGINAL PSP", u"XBOX 360", u"XBOX ONE", u"PLAYSTATION 3", u"PLAYSTATION 4", u"PLAYSTATION 5", u"NINTENDO SWITCH", u"STEAM DECK", u"AUTO"};
constexpr int customRatio = 5;
constexpr char hudBoxKeys[6][16] = {"WF_HB_AUTO", "WF_HB_43", "WF_HB_169", "WF_HB_219", "WF_HB_329", "WF_HB_CUSTOM"};
constexpr char16_t hudBoxText[5][8] = {u"AUTO", u"4:3", u"16:9", u"21:9", u"32:9"};
constexpr char aspectKeys[6][16] = {"WF_AR_AUTO", "WF_AR_43", "WF_AR_169", "WF_AR_219", "WF_AR_329", "WF_AR_CUSTOM"};
constexpr char hudBoxNames[5][8] = {"Auto", "4:3", "16:9", "21:9", "32:9"};
constexpr float hudBoxAspects[5] = {0.0f, 4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f, 32.0f / 9.0f};
int HudBoxIndex(float aspect) {
    if (aspect == 0.0f) return 0;
    for (int i = 1; i < customRatio; ++i)
        if (std::fabs(aspect - hudBoxAspects[i]) < 0.001f) return i;
    return customRatio;
}
constexpr unsigned maxItems = 24;
bool Slider(int option) { return option == HudSize || option == RadarSize || option == MultiplayerRadar || option == FieldOfView || option == SubtitlesSize; }
// The lowest slider value in percent.
int SliderMinimum(int option) { return option == FieldOfView || option == SubtitlesSize ? 50 : 10; }
bool Action(int option) { return option == MoreOptions || option == DisplayPage || option == GamePage ||
    option == FixPage || option == ApplyPreset || option == FixDefaults || option == Back; }
// Pages: native rows, the plugin list, this fix and its display and game pages.
enum Mode : unsigned { Native, Plugins, DisplayMode, GameMode, FixMode };
unsigned Parent(unsigned mode) {
    return mode == DisplayMode || mode == GameMode ? FixMode : mode == Plugins ? Native : Plugins;
}

struct Extension {
    MenuPage* page = nullptr;
    List<MenuItem*> original{};
    MenuItem* originalSelection = nullptr;
    int originalY[maxItems]{};
    MenuItem* mainItems[maxItems]{};
    MenuItem* subItems[maxItems]{};
    List<MenuItem*> mainList{}, subList{};
    MenuItem* mainSelection = nullptr;
    Widget widgets[optionCount]{};
    CharList values[optionCount][9]{};
    unsigned mode = 0;
};
Extension extension;
uint32_t dirtySettings;
unsigned lastSaveAttempt;
enum Setting : unsigned
{
    SaveRate, SaveLoading, SaveMultiplayerRadar, SaveHud, SaveRadar, SaveFov,
    SaveBorders, SaveIntro, SaveHudBox, SaveLights, SaveHold, SaveModern,
    SaveCheats, SaveAspect, SaveIcons, SaveRadio, SaveSubtitles, SettingCount
};
struct CurrentSettings
{
    Settings game = settings;
    console::portable::StoryDrawingSettings drawing = Drawing::settings;
    bool automaticAspect = autoAspect;
    unsigned icons = GamepadIconSet();
};
template<class Visitor> void VisitSavedSettings(const CurrentSettings& previous, Visitor visit)
{
    auto& drawing = Drawing::settings;
    visit(SaveRate, settings.fps, previous.game.fps);
    visit(SaveLoading, settings.unthrottle, previous.game.unthrottle);
    visit(SaveLoading, settings.unthrottleMode, previous.game.unthrottleMode);
    visit(SaveMultiplayerRadar, drawing.multiplayerRadar, previous.drawing.multiplayerRadar);
    visit(SaveHud, drawing.hud, previous.drawing.hud);
    visit(SaveRadar, drawing.radar, previous.drawing.radar);
    visit(SaveFov, settings.fov, previous.game.fov);
    visit(SaveBorders, settings.cutsceneBorders, previous.game.cutsceneBorders);
    visit(SaveIntro, settings.skipIntro, previous.game.skipIntro);
    visit(SaveHudBox, drawing.hudAspect, previous.drawing.hudAspect);
    visit(SaveLights, settings.vehicleLights, previous.game.vehicleLights);
    visit(SaveHold, settings.holdVehicleCamera, previous.game.holdVehicleCamera);
    visit(SaveModern, settings.modernControls, previous.game.modernControls);
    visit(SaveCheats, settings.pcCheats, previous.game.pcCheats);
    visit(SaveRadio, settings.lockRadioStation, previous.game.lockRadioStation);
    visit(SaveSubtitles, settings.subtitles, previous.game.subtitles);
}

void TrackChanges(const CurrentSettings& previous)
{
    VisitSavedSettings(previous, [](Setting key, const auto& value, const auto& old)
    {
        if (value != old) dirtySettings |= 1u << key;
    });
    if (autoAspect != previous.automaticAspect || (!autoAspect && Drawing::settings.aspect != previous.drawing.aspect))
        dirtySettings |= 1u << SaveAspect;
    if (GamepadIconSet() != previous.icons)
        dirtySettings |= 1u << SaveIcons;
}
bool startupModernControls = false;
int selectedPreset = 0;
bool confirmPreset = false, confirmDefaults = false;
// The descriptor's presets: 1 vanilla, 2 recommended (the defaults), 3 enhanced (0 = custom).
struct PresetValues { int fps, unthrottleMode; float hud, radar, multiplayerRadar; int cutsceneBorders; bool skipIntro; bool vehicleLights; unsigned icons; bool holdCamera;
    bool modernControls, lockRadio; };
constexpr PresetValues presetValues[4] = {{},
    {0, 0, 1.0f, 1.0f, 1.0f, 1, false, false, 0, false, false, false},
    {0, 1, 0.75f, 0.83f, 0.63f, 3, true, true, 8, false, true, false},
    {1, 1, 0.75f, 0.83f, 0.63f, 3, true, true, 8, true, true, true}};
constexpr int recommendedPreset = 2;
bool PresetMatches(int preset) {
    if (preset < 1 || preset > 3) return false;
    const auto& p = presetValues[preset];
    return (settings.fps != 0) == (p.fps != 0) && (settings.unthrottle ? settings.unthrottleMode : 0) == p.unthrottleMode &&
        std::fabs(Drawing::settings.hud - p.hud) < 0.001f &&
        std::fabs(Drawing::settings.radar - p.radar) < 0.001f &&
        std::fabs(Drawing::settings.multiplayerRadar - p.multiplayerRadar) < 0.001f &&
        settings.cutsceneBorders == p.cutsceneBorders && settings.skipIntro == p.skipIntro &&
        settings.vehicleLights == p.vehicleLights && GamepadIconSet() == p.icons &&
        settings.holdVehicleCamera == p.holdCamera && settings.modernControls == p.modernControls &&
        settings.lockRadioStation == p.lockRadio;
}
int MatchingPreset() { return PresetMatches(2) ? 2 : PresetMatches(1) ? 1 : PresetMatches(3) ? 3 : 0; }

SafetyMipsInline drawHook, inputHook, getHookHook, setHookHook, textHook, closeHook, destroyHook, defaultItemHook;
injector::game_fn<void(void*, uint16_t, uint32_t)> playSound;
uintptr_t dmAudio;

CharList Literal(const char* value) {
    auto* begin = const_cast<char*>(value);
    const auto length = std::strlen(value);
    return {begin, begin + length, begin + length + 1};
}
template<class Return = void, class... Args> Return Virtual(MenuItem* item, unsigned slot, Args... args) {
    const auto entry = item->vtable + slot * 8;
    const auto adjust = *reinterpret_cast<const int16_t*>(entry);
    injector::game_fn<Return(void*, Args...)> function{*reinterpret_cast<const uintptr_t*>(entry + 4)};
    return function(reinterpret_cast<char*>(item) + adjust, args...);
}
bool Selectable(const MenuItem* item) { return item && item->visible && item->hook > 0; }
bool Owned(const MenuItem* item) {
    return item >= &extension.widgets[0].item && item < &extension.widgets[optionCount].item &&
        (reinterpret_cast<uintptr_t>(item) - reinterpret_cast<uintptr_t>(&extension.widgets[0])) % sizeof(Widget) == 0;
}
bool InPage(const MenuItem* item) {
    if (!extension.page) return false;
    for (auto p = extension.page->items.begin; p != extension.page->items.end; ++p) if (*p == item) return true;
    return false;
}
int Percent(float value) { return int(value * 100.0f + 0.5f); }
int Value(int option) {
    switch (option) {
    case FrameRate: return settings.fps != 0;
    case HudSize: return Percent(Drawing::settings.hud);
    case RadarSize: return Percent(Drawing::settings.radar);
    case MultiplayerRadar: return Percent(Drawing::settings.multiplayerRadar);
    case FieldOfView: return Percent(settings.fov);
    case SubtitlesSize: return Percent(settings.subtitles);
    case CutsceneBorders: return settings.cutsceneBorders;
    case FastLoading: return settings.unthrottle ? settings.unthrottleMode : 0;
    case SkipIntro: return settings.skipIntro;
    case HudBox: return HudBoxIndex(Drawing::settings.hudAspect);
    case Preset: return selectedPreset;
    case VehicleLights: return settings.vehicleLights;
    case HoldCamera: return settings.holdVehicleCamera;
    case ModernControls: return settings.modernControls;
    case PcCheats: return settings.pcCheats;
    case AspectRatio: return autoAspect ? 0 : HudBoxIndex(Drawing::settings.aspect);
    case IconSet: return int(GamepadIconSet());
    case LockRadio: return settings.lockRadioStation;
    default: return 0;
    }
}
void SetOption(int option, int value) {
    const CurrentSettings previous;
    const float scale = console::bounded(value * 0.01f, 0.1f, 2.0f, 1.0f);
    switch (option) {
    case FrameRate: settings.fps = value != 0; ApplyFrameRate(); break;
    case HudSize: Drawing::settings.hud = scale; break;
    case RadarSize: Drawing::settings.radar = scale; break;
    case MultiplayerRadar: Drawing::settings.multiplayerRadar = scale; break;
    case FieldOfView: settings.SetFovRequest(value * 0.01f); break;
    case SubtitlesSize: settings.subtitles = console::bounded(value * 0.01f, 0.5f, 2.0f, 1.0f); break;
    case CutsceneBorders: settings.cutsceneBorders = value >= 0 && value <= 3 ? value : 3; break;
    case SkipIntro: settings.skipIntro = value != 0; break;
    case HudBox:
        if (value == customRatio) return;
        Drawing::settings.hudAspect = hudBoxAspects[value >= 0 && value < customRatio ? value : 0];
        break;
    case FastLoading: settings.unthrottleMode = value; settings.unthrottle = value != 0; if (!settings.unthrottle) console::portable::Unthrottle(false); break;
    case Preset: selectedPreset = value; confirmPreset = false; return;
    case VehicleLights: settings.vehicleLights = value != 0; break;
    case HoldCamera: settings.holdVehicleCamera = value != 0; break;
    case ModernControls: settings.modernControls = value != 0; break;
    case PcCheats: settings.pcCheats = value != 0; break;
    case LockRadio: settings.lockRadioStation = value != 0; break;
    case AspectRatio:
        if (value == customRatio) return;
        autoAspect = value <= 0 || value >= customRatio;
        Drawing::settings.aspect = autoAspect ? console::portable::Aspect() : hudBoxAspects[value];
        break;
    case IconSet: if (value >= 0) SelectGamepadIcons(unsigned(value)); break;
    default: return;
    }
    selectedPreset = MatchingPreset();
    confirmPreset = false; confirmDefaults = false;
    TrackChanges(previous);
}
int GetHookData(MenuItem* item, void* text) {
    if (item->hook >= FrameRate && item->hook < OptionEnd) return Value(item->hook);
    return getHookHook.call<int>(item, text);
}
void SetHookData(MenuItem* item, int value) {
    if (item->hook >= FrameRate && item->hook < OptionEnd) { SetOption(item->hook, value); return; }
    setHookHook.call<void>(item, value);
}
const uint16_t* GetText(void* text, const char* key) {
    // Help texts name the buttons the modern control scheme moved actions to.
    switch (ControlText(key, startupModernControls))
    {
    case ModernControlText::Right: return textHook.call<const uint16_t*>(text, "C0VELR");
    case ModernControlText::Left: return textHook.call<const uint16_t*>(text, "C0VELL");
    case ModernControlText::Circle: return textHook.call<const uint16_t*>(text, "C0PDFW");
    default: break;
    }
    // Multistate widgets look up a copy of their value key; compare contents.
    if (settings.MenuLanguage() == TextLanguage::English && key && key[0] == 'W' && key[1] == 'F' && key[2] == '_') {
        for (unsigned i = 0; i < unsigned(Back - FrameRate); ++i)
            if (!std::strcmp(key, keys[i])) {
                if (i == ApplyPreset - FrameRate && confirmPreset) return reinterpret_cast<const uint16_t*>(u"CONFIRM PRESET");
                if (i == FixDefaults - FrameRate && confirmDefaults) return reinterpret_cast<const uint16_t*>(u"CONFIRM RESTORE DEFAULTS");
                return reinterpret_cast<const uint16_t*>(captions[i]);
            }
        for (unsigned i = 0; i < 2; ++i)
            if (!std::strcmp(key, onOff[i])) return reinterpret_cast<const uint16_t*>(onOffText[i]);
        for (unsigned i = 0; i < 4; ++i)
            if (!std::strcmp(key, bordersKeys[i])) return reinterpret_cast<const uint16_t*>(bordersText[i]);
        for (unsigned i = 0; i < 2; ++i)
            if (!std::strcmp(key, fpsKeys[i])) return reinterpret_cast<const uint16_t*>(fpsText[i]);
        for (unsigned i = 0; i < 4; ++i)
            if (!std::strcmp(key, presetKeys[i])) return reinterpret_cast<const uint16_t*>(presetText[i]);
        for (unsigned i = 0; i < 9; ++i)
            if (!std::strcmp(key, iconKeys[i])) return reinterpret_cast<const uint16_t*>(GamepadIconsAvailable() ? iconText[i] : u"UNAVAILABLE");
        for (int i = 0; i < customRatio; ++i)
            if (!std::strcmp(key, hudBoxKeys[i]) || !std::strcmp(key, aspectKeys[i]))
                return reinterpret_cast<const uint16_t*>(hudBoxText[i]);
        const bool customHud = !std::strcmp(key, hudBoxKeys[customRatio]);
        if (customHud || !std::strcmp(key, aspectKeys[customRatio])) {
            static uint16_t ratioText[2][16];
            auto& out = ratioText[customHud ? 0 : 1];
            char ratio[16];
            console::format(ratio, "", customHud ? Drawing::settings.hudAspect : Drawing::settings.aspect, 4);
            unsigned last = 0;
            for (; ratio[last]; ++last) out[last] = uint16_t(ratio[last]);
            out[last] = 0;
            return out;
        }
        for (unsigned i = 1; i < 3; ++i)
            if (!std::strcmp(key, loadingKeys[i])) return reinterpret_cast<const uint16_t*>(loadingText[i - 1]);
        if (!std::strcmp(key, "WF_BACK")) return reinterpret_cast<const uint16_t*>(u"BACK");
    }
    return textHook.call<const uint16_t*>(text, key);
}
void Refresh(Widget& widget) {
    const int option = widget.item.hook;
    if (Slider(option)) {
        const float range = float(widget.slider.maximum - widget.slider.minimum);
        widget.slider.value = console::bounded((Value(option) - widget.slider.minimum) / range, 0.0f, 1.0f, 0.5f);
    } else if (!Action(option)) {
        const int value = Value(option);
        if (option == HudBox || option == AspectRatio) {
            auto& toggle = widget.toggle;
            toggle.count = customRatio + (value == customRatio);
            toggle.strings.end = toggle.strings.begin + toggle.count;
        }
        widget.toggle.index = widget.toggle.previous = uint8_t(value);
    }
}
void Initialize(Extension& e, const Widget& slider, const Widget& toggle, const MenuItem& row) {
    for (unsigned i = 0; i < optionCount; ++i) {
        const int option = FrameRate + int(i);
        auto& widget = e.widgets[i];
        std::memcpy(&widget, Slider(option) ? &slider : &toggle, sizeof(Widget));
        widget.item.name = Literal(keys[i]);
        widget.item.label = widget.item.name;
        widget.item.hook = option;
        widget.item.hookType = 0;
        widget.item.x = row.x; widget.item.y = row.y;
        // Native actions reference the prototype's name. Input for these rows
        // is handled by the trigger hook, so no actions are shared.
        std::memset(widget.item.actions, 0, sizeof(widget.item.actions));
        if (Slider(option)) {
            widget.slider.minimum = SliderMinimum(option);
            widget.slider.maximum = 200; widget.slider.steps = 5;
        } else if (Action(option)) {
            e.values[i][0] = Literal(keys[i]);
            widget.toggle.strings = {e.values[i], e.values[i] + 1, e.values[i] + 1};
            widget.toggle.count = 1;
            // Match native centred actions: one caption without a label.
            widget.item.render = 0; widget.item.x = 0; widget.item.width = 480; widget.item.horizontal = 1;
        } else {
            const unsigned count = option == IconSet ? 9 : option == HudBox || option == AspectRatio ? customRatio + 1 :
                option == Preset || option == CutsceneBorders ? 4 : option == FastLoading ? 3 : 2;
            for (unsigned j = 0; j < count; ++j)
                e.values[i][j] = Literal(option == Preset ? presetKeys[j] : option == IconSet ? iconKeys[j] :
                    option == FastLoading ? loadingKeys[j] :
                    option == FrameRate ? fpsKeys[j] : option == CutsceneBorders ? bordersKeys[j] : option == HudBox ? hudBoxKeys[j] :
                    option == AspectRatio ? aspectKeys[j] : onOff[j]);
            widget.toggle.strings = {e.values[i], e.values[i] + count, e.values[i] + count};
            widget.toggle.count = uint8_t(count);
        }
        Refresh(widget);
    }
}
void Show(unsigned mode) {
    auto& e = extension;
    if (!e.page) return;
    auto& page = *e.page;
    if (mode && !e.mode) { ReloadTextLanguage(); e.mainSelection = page.selected; }
    if (mode == FixMode) selectedPreset = MatchingPreset();
    e.mode = mode; confirmPreset = false; confirmDefaults = false;
    if (!mode) { page.items = e.mainList; page.selected = e.mainSelection ? e.mainSelection : e.mainItems[0]; return; }
    unsigned count = 0;
    for (auto p = e.original.begin; p != e.original.end; ++p)
        if (*p && (*p)->hook == 0) e.subItems[count++] = *p;
    constexpr int plugins[] = {FixPage, Back};
    constexpr int fix[] = {Preset, ApplyPreset, DisplayPage, GamePage, FixDefaults, Back};
    constexpr int display[] = {AspectRatio, HudSize, HudBox, RadarSize, MultiplayerRadar, SubtitlesSize, FieldOfView, CutsceneBorders, Back};
    constexpr int game[] = {FrameRate, FastLoading, SkipIntro, ModernControls, PcCheats, VehicleLights, HoldCamera, IconSet, LockRadio, Back};
    const int* options = game;
    unsigned rows = std::size(game);
    switch (mode) {
    case Plugins: options = plugins; rows = std::size(plugins); break;
    case FixMode: options = fix; rows = std::size(fix); break;
    case DisplayMode: options = display; rows = std::size(display); break;
    default: break;
    }
    unsigned visibleRows = 0;
    for (unsigned i = 0; i < rows; ++i) {
        auto& widget = e.widgets[options[i] - FrameRate];
        // Long pages tighten the spacing to stay above the footer.
        Refresh(widget); widget.item.y = 54 + int(visibleRows++) * (rows > 9 ? 16 : rows > 8 ? 17 : 19);
        e.subItems[count++] = &widget.item;
    }
    e.subList = {e.subItems, e.subItems + count, e.subItems + maxItems};
    page.items = e.subList; page.selected = &e.widgets[options[0] - FrameRate].item;
}
// Press once to arm, again to apply; nothing happens when the values already match.
void ApplyPresetValues(int preset, bool& confirm) {
    if (preset < 1 || preset > 3 || PresetMatches(preset)) { confirm = false; return; }
    if (!confirm) { confirm = true; return; }
    const CurrentSettings previous;
    const auto& p = presetValues[preset];
    settings.fps = p.fps; ApplyFrameRate();
    settings.unthrottleMode = p.unthrottleMode; settings.unthrottle = p.unthrottleMode != 0;
    if (!settings.unthrottle) console::portable::Unthrottle(false);
    Drawing::settings.hud = p.hud; Drawing::settings.radar = p.radar; Drawing::settings.multiplayerRadar = p.multiplayerRadar;
    settings.cutsceneBorders = p.cutsceneBorders;
    settings.skipIntro = p.skipIntro; settings.vehicleLights = p.vehicleLights;
    settings.holdVehicleCamera = p.holdCamera;
    settings.modernControls = p.modernControls;
    settings.lockRadioStation = p.lockRadio;
    SelectGamepadIcons(p.icons);
    selectedPreset = preset;
    TrackChanges(previous);
    confirm = false;
    for (auto& widget : extension.widgets) Refresh(widget);
}
void Attach(MenuPage* page) {
    auto& e = extension;
    if (e.page || !page || !page->name.begin || std::strncmp(page->name.begin, "DISPLAY_PAGE", 12)) return;
    const auto count = page->items.end - page->items.begin;
    if (count <= 0 || count >= int(maxItems)) return;
    unsigned assets = 0;
    for (auto p = page->items.begin; p != page->items.end; ++p) if (*p && (*p)->hook == 0) ++assets;
    if (assets + 10 > maxItems) return;
    Widget *slider = nullptr, *toggle = nullptr;
    for (auto p = page->items.begin; p != page->items.end; ++p) if (*p) {
        if ((*p)->hook == 4) slider = reinterpret_cast<Widget*>(*p);   // Brightness
        if ((*p)->hook == 3) toggle = reinterpret_cast<Widget*>(*p);   // Subtitles (off/on)
    }
    if (!slider || !toggle || toggle->toggle.count != 2) return;
    e.page = page;
    e.original = page->items;
    e.originalSelection = page->selected;
    e.mode = 0; e.mainSelection = nullptr;
    Initialize(e, *slider, *toggle, toggle->item);
    unsigned main = 0, sub = 0;
    for (unsigned i = 0; i < unsigned(count); ++i) {
        auto* item = page->items.begin[i];
        e.originalY[i] = item ? item->y : 0;
        e.mainItems[main++] = item;
        // The page heading and other non-option assets stay in the submenu.
        if (item && item->hook == 0) e.subItems[sub++] = item;
    }
    e.mainItems[main++] = &e.widgets[MoreOptions - FrameRate].item;
    e.mainList = {e.mainItems, e.mainItems + main, e.mainItems + maxItems};
    e.subList = {e.subItems, e.subItems + sub, e.subItems + maxItems};
    // Fit the extended rows above the footer; native fonts and columns remain.
    int firstY = 272, rows = 0;
    for (unsigned i = 0; i < main; ++i) if (Selectable(e.mainItems[i])) {
        if (e.mainItems[i]->y < firstY) firstY = e.mainItems[i]->y;
        ++rows;
    }
    if (rows > 1) {
        const int step = (196 - firstY) / (rows - 1);
        int y = firstY;
        for (unsigned i = 0; i < main; ++i) if (Selectable(e.mainItems[i])) { e.mainItems[i]->y = y; y += step; }
    }
    page->items = e.mainList;
}
void Detach(MenuPage* page) {
    auto& e = extension;
    if (!page || e.page != page) return;
    page->items = e.original;
    page->selected = e.originalSelection && InPage(e.originalSelection) ? e.originalSelection : page->selected;
    for (unsigned i = 0; page->items.begin + i != page->items.end && i < maxItems; ++i)
        if (page->items.begin[i]) page->items.begin[i]->y = e.originalY[i];
    // Never leave a page pointing at module-owned widgets.
    if (Owned(page->selected)) page->selected = page->items.begin != page->items.end ? page->items.begin[0] : nullptr;
    e.page = nullptr; e.mode = 0;
}
void Navigate(MenuPage& page, MenuItem* item, int direction) {
    const int count = int(page.items.end - page.items.begin);
    int index = 0;
    while (index < count && page.items.begin[index] != item) ++index;
    if (index == count) return;
    for (int remaining = count; remaining; --remaining) {
        index = (index + direction + count) % count;
        if (Selectable(page.items.begin[index])) {
            page.selected = page.items.begin[index];
            playSound(reinterpret_cast<void*>(dmAudio), 0xC5, 0);
            return;
        }
    }
}
void InputTrigger(MenuItem* item, int trigger) {
    auto& e = extension;
    if (!e.page || e.page->selected != item || !InPage(item) || item->hook <= 0) {
        inputHook.call<void>(item, trigger); return;
    }
    auto& page = *e.page;
    if (trigger == 2 || trigger == 3) {
        confirmPreset = false; confirmDefaults = false;
        Navigate(page, item, trigger == 2 ? -1 : 1); return;
    }
    if (!Owned(item)) { inputHook.call<void>(item, trigger); return; }
    const int option = item->hook;
    if (option != ApplyPreset || trigger != 4) confirmPreset = false;
    if (option != FixDefaults || trigger != 4) confirmDefaults = false;
    if (trigger == 5) {
        if (e.mode) { Show(Parent(e.mode)); playSound(reinterpret_cast<void*>(dmAudio), 0xC5, 0); return; }
        // Leave the page through a native row's cancel action.
        for (auto p = e.original.begin; p != e.original.end; ++p)
            if (Selectable(*p)) { inputHook.call<void>(*p, trigger); return; }
        return;
    }
    if (Action(option)) {
        if (trigger == 4) {
            switch (option) {
            case ApplyPreset: ApplyPresetValues(selectedPreset, confirmPreset); break;
            case FixDefaults:
                if (!confirmDefaults)
                {
                    confirmDefaults = true;
                }
                else
                {
                    const CurrentSettings previous;
                    settings.SetFovRequest(1.0f);
                    settings.subtitles = 1.0f;
                    Drawing::settings.hudAspect = 0.0f;
                    ApplyPresetValues(recommendedPreset, confirmDefaults);
                    TrackChanges(previous);
                    confirmDefaults = false;
                    for (auto& widget : extension.widgets) Refresh(widget);
                }
                break;
            case Back: Show(Parent(e.mode)); break;
            case DisplayPage: Show(DisplayMode); break;
            case GamePage: Show(GameMode); break;
            case FixPage: Show(FixMode); break;
            default: Show(Plugins); break;
            }
            playSound(reinterpret_cast<void*>(dmAudio), 0xC5, 0);
        }
        return;
    }
    if (trigger == 0 || trigger == 1 || (trigger == 4 && !Slider(option))) {
        if (Slider(option))
        {
            const int percent = Value(option);
            const int next = trigger == 0 ? (percent - 1) / 5 * 5 : (percent / 5 + 1) * 5;
            SetOption(option, std::clamp(next, SliderMinimum(option), 200));
            Refresh(e.widgets[option - FrameRate]);
        }
        else
        {
            Virtual(item, trigger == 0 ? 12 : 11);
        }
        // The icon set stays as it was when it can't change.
        if (option == IconSet || option == HudBox || option == AspectRatio) Refresh(e.widgets[option - FrameRate]);
        playSound(reinterpret_cast<void*>(dmAudio), 0xC5, 0);
    }
}
void Save() {
    if (!dirtySettings) return;
    using console::portable::IniValue;
    IniValue values[SettingCount] = {
        {"MAIN", "FPSLimit", {}}, {"MAIN", "UnthrottleEmuDuringLoading", {}}, {"MPRADAR", "RadarScale", {}},
        {"MAIN", "HudScale", {}}, {"RADAR", "RadarScale", {}}, {"MAIN", "FOVFactor", {}},
        {"MAIN", "CutsceneBorders", {}}, {"MAIN", "SkipIntro", {}},
        {"MAIN", "HudAspectRatioConstraint", {}}, {"MAIN", "VehicleLights", {}},
        {"CONTROLS", "HoldVehicleCamera", {}}, {"CONTROLS", "ModernControlScheme", {}}, {"CONTROLS", "PCCheats", {}},
        {"MAIN", "ForceAspectRatio", {}}, {"MAIN", "GamepadIcons", {}}, {"MAIN", "LockRadioStation", {}},
        {"MAIN", "SubtitlesScale", {}}};
    std::strcpy(values[SaveRate].value, settings.fps ? "60" : "30");
    // A configured value of 2 (also fast-forward fades) is kept while enabled.
    std::strcpy(values[SaveLoading].value, !settings.unthrottle ? "0" : settings.unthrottleMode == 2 ? "2" : "1");
    console::decimal(values[SaveMultiplayerRadar].value, Drawing::settings.multiplayerRadar, 2);
    console::decimal(values[SaveHud].value, Drawing::settings.hud, 2);
    console::decimal(values[SaveRadar].value, Drawing::settings.radar, 2);
    console::decimal(values[SaveFov].value, settings.fov, 2);
    values[SaveBorders].value[0] = char('0' + (settings.cutsceneBorders & 3)); values[SaveBorders].value[1] = 0;
    std::strcpy(values[SaveIntro].value, settings.skipIntro ? "1" : "0");
    const float hudAspect = Drawing::settings.hudAspect;
    if (hudAspect == 0.0f) std::strcpy(values[SaveHudBox].value, "Auto");
    else if (const int index = HudBoxIndex(hudAspect); index < customRatio) std::strcpy(values[SaveHudBox].value, hudBoxNames[index]);
    else console::format(values[SaveHudBox].value, "", hudAspect, 4);
    std::strcpy(values[SaveLights].value, settings.vehicleLights ? "1" : "0");
    std::strcpy(values[SaveHold].value, settings.holdVehicleCamera ? "1" : "0");
    std::strcpy(values[SaveModern].value, settings.modernControls ? "1" : "0");
    std::strcpy(values[SaveCheats].value, settings.pcCheats ? "1" : "0");
    if (autoAspect) std::strcpy(values[SaveAspect].value, "auto");
    else if (const int index = HudBoxIndex(Drawing::settings.aspect); index < customRatio) std::strcpy(values[SaveAspect].value, hudBoxNames[index]);
    else console::format(values[SaveAspect].value, "", Drawing::settings.aspect, 4);
    std::strcpy(values[SaveIcons].value, iconTokens[GamepadIconSet()]);
    std::strcpy(values[SaveRadio].value, settings.lockRadioStation ? "1" : "0");
    console::decimal(values[SaveSubtitles].value, settings.subtitles, 2);
    unsigned count = 0;
    for (unsigned i = 0; i < SettingCount; ++i)
        if (dirtySettings & (1u << i)) values[count++] = values[i];
    static console::portable::IniWriter<> writer;
    const bool saved = writer.update(cfgPath, values, count);
#ifndef NDEBUG
    logger.WriteF("Menu settings %s", saved ? "saved" : "could not be saved");
#endif
    if (saved) dirtySettings = 0;
}
void Close(void* menu, bool immediate) {
    if (extension.page && extension.mode) Show(Native);
    closeHook.call<void>(menu, immediate);
    lastSaveAttempt = sceKernelGetSystemTimeLow();
    Save();
}
// cMenuItems::SetCurrentItemByNameTrigger looks the page's XML default item up
// by name and calls through the result without a null check (PerformON,
// SetActivePage). The submenu list lacks that item, so whatever path re-enters
// the page (including a menu shutdown that bypasses Close), return to the
// main list first.
void SelectDefaultItem(MenuPage* page) {
    if (page && page == extension.page && extension.mode) Show(Native);
    defaultItemHook.call<void>(page);
}
void DestroyPage(MenuPage* page, int flags) {
    Detach(page);
    destroyHook.call<void>(page, flags);
}
void Draw(void* menu) {
    if (*reinterpret_cast<const uint8_t*>(reinterpret_cast<uintptr_t>(menu) + 0x20)) ResetCheatInput();
    if (autoAspect) Drawing::settings.aspect = console::portable::Aspect();
    const auto manager = reinterpret_cast<uintptr_t>(menu);
    const auto begin = *reinterpret_cast<MenuPage***>(manager + 4);
    const auto end = *reinterpret_cast<MenuPage***>(manager + 8);
    if (!extension.page && begin && end > begin && end - begin <= 64)
        for (auto p = begin; p != end; ++p) Attach(*p);
    // A submenu is only valid while its page has input focus.
    if (extension.page && extension.mode) {
        const int8_t screen = *reinterpret_cast<int8_t*>(manager + 0x1C);
        const bool tabs = *reinterpret_cast<uint8_t*>(manager + 0x1E) != 0;
        if (tabs || screen < 0 || screen >= end - begin || begin[screen] != extension.page) Show(Native);
    }
    if (extension.page && extension.mode == DisplayMode) {
        PollSettings(true);
        Refresh(extension.widgets[HudBox - FrameRate]);
        Refresh(extension.widgets[AspectRatio - FrameRate]);
    }
    Drawing::Scope scope(Anchor::Center);
    drawHook.call<void>(menu);
}
}
void ReadSettingsPreservingMenuEdits(void (*read)())
{
    const CurrentSettings previous;
    read();
    VisitSavedSettings(previous, [](Setting key, auto& value, const auto& old)
    {
        if (dirtySettings & (1u << key))
            value = old;
    });
    if (dirtySettings & (1u << SaveAspect))
    {
        autoAspect = previous.automaticAspect;
        Drawing::settings.aspect = previous.drawing.aspect;
    }
}

void SelectConfiguredGamepadIcons(unsigned set)
{
    if (!(dirtySettings & (1u << SaveIcons)) && set != GamepadIconSet())
        SelectGamepadIcons(set);
}

void SaveMenuSettingsIfDue(unsigned now)
{
    if (!dirtySettings || now - lastSaveAttempt < 1000000u) return;
    lastSaveAttempt = now;
    Save();
}

void SetMenuGamepadIcons(unsigned set)
{
    const CurrentSettings previous;
    SelectGamepadIcons(set);
    TrackChanges(previous);
}

void InstallMenu() {
    startupModernControls = settings.modernControls;
    playSound = reinterpret_cast<void (*)(void*, uint16_t, uint32_t)>(Address<0x8A062F0>());
    dmAudio = Address<0x8BB3BB8>();
    drawHook = safetymips::create_inline(Address<0x882E518>(), Draw);
    inputHook = safetymips::create_inline(Address<0x8AC5D44>(), InputTrigger);
    getHookHook = safetymips::create_inline(Address<0x8AC6238>(), GetHookData);
    setHookHook = safetymips::create_inline(Address<0x8AC61E0>(), SetHookData);
    textHook = safetymips::create_inline(Address<0x89F6390>(), GetText);
    closeHook = safetymips::create_inline(Address<0x882DC20>(), Close);
    destroyHook = safetymips::create_inline(Address<0x8AE1CE0>(), DestroyPage);
    defaultItemHook = safetymips::create_inline(Address<0x8AE25E8>(), SelectDefaultItem);
}
}
