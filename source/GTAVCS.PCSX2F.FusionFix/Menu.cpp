#include "Shared/Console/GtaRw/BindingGroups.hpp"
#include "Controls.hpp"
#include "ButtonIcons.hpp"
#include "Shared/Console/Text.hpp"
#include <cstring>
#include "Settings.hpp"
#include "Shared/Console/PS2Settings.hpp"
extern "C" {
#include "ps2/plugin_settings.h"
}

namespace vcs {
namespace {
struct String { char *begin, *end; uint32_t unused; char* capacity; };
template<class T> struct List { T *begin, *end; uint32_t unused; T* capacity; };
struct MenuItem {
    String name;
    int x, y, width, height;
    float scale;
    int visible;
    uintptr_t* vtable;
    int hook, hookType, render;
    String label;
    int labelX, labelY;
    Color normal, focused;
    float scaleX, scaleY;
    int horizontal, vertical;
    uint16_t font, padding;
    List<void*> actions[7];
};
struct Widget {
    MenuItem item;
    union {
        struct { float value; int minimum, maximum; uint8_t steps, padding[3]; } slider;
        struct { List<String> strings; uint8_t count, index, previous, padding; } toggle;
    };
};
struct MenuPage {
    String name; int width, height, inputSent; String defaultItem;
    List<MenuItem*> items; MenuItem* selected; int trigger, unused[2];
};
static_assert(sizeof(MenuItem) == 220 && sizeof(Widget) == 240 && sizeof(MenuPage) == 76);
// Plugin widgets use hook ids the game never assigns. Binding rows are Binding+row.
enum Option { HudSize = 0x100, FastLoading, MouseSensitivity, InvertMouse, FrameRate,
    DisplayOptions, ControlOptions, Bindings, Back, CutsceneBorders,
    PcControls, ResetBindings, Preset, ApplyPreset, VehicleLights, FixPage, FixDefaults,
    FieldOfView, HudAspect, SkipIntro, ModernControls, GamepadIcons, HoldCamera,
    PadCameraSpeed, InvertPad, LockRadio, SubtitlesSize, GroupFirst, OptionEnd = GroupFirst + 8, Binding = 0x200 };
constexpr unsigned widgetCount = OptionEnd - HudSize;
constexpr unsigned maxItems = 32, maxPages = 4;
constexpr char keys[4][16] = {"WF_HUD_SIZE", "WF_FAST_LOADING", "WF_MOUSE_SPEED", "WF_INVERT_MOUSE"};
constexpr char16_t english[4][24] = {u"HUD size", u"Fast loading", u"Mouse sensitivity", u"Invert mouse Y"};
constexpr unsigned extraCount = OptionEnd - FrameRate;
constexpr char extraKeys[extraCount][20] = {"WF_FRAME_RATE", "WF_DISPLAY_OPTIONS", "WF_CONTROL_OPTIONS", "WF_BINDINGS",
    "WF_BACK", "WF_CUTSCENE_BORDERS", "WF_PC_CONTROLS", "WF_RESET_BINDINGS", "WF_PRESET", "WF_APPLY_PRESET", "WF_LIGHTS",
    "WF_FIX_PAGE", "WF_FIX_DEFAULTS", "WF_FOV", "WF_HUD_ASPECT", "WF_SKIP_INTRO", "WF_MODERN", "WF_ICONS", "WF_HOLD_CAMERA",
    "WF_PAD_CAMERA", "WF_INVERT_PAD", "WF_LOCK_RADIO", "WF_SUBTITLES",
    "WF_G0", "WF_G1", "WF_G2", "WF_G3", "WF_G4", "WF_G5", "WF_G6", "WF_G7"};
constexpr char16_t extraText[extraCount][24] = {u"Frame rate", u"Plugins", u"Controls", u"Key bindings",
    u"Back", u"Cutscene borders", u"Keyboard and mouse", u"Reset to defaults", u"Preset", u"Apply preset",
    u"Vehicle lights", u"Fusion Fix", u"Restore defaults", u"Field of view", u"HUD constraint",
    u"Skip intro", u"Modern controls", u"Button icons", u"Hold vehicle camera",
    u"Pad camera speed", u"Invert pad Y", u"Keep radio station", u"Subtitles size"};
// One line of help per row, shown under the menu (nullptr: none).
const char* Help(unsigned option) {
    switch (option) {
    case HudSize: return "Size of the HUD.";
    case FastLoading: return "Speeds up loading screens, or also the black screens between scenes.";
    case MouseSensitivity: return "Speed of the mouse camera.";
    case InvertMouse: return "Inverts the vertical mouse camera.";
    case FrameRate: return "Runs the game at 60 frames per second instead of 30.";
    case DisplayOptions: return "Settings of the Fusion Fix and the other plugins.";
    case ControlOptions: return "Pad, keyboard and mouse controls and key bindings.";
    case Bindings: return "Change the keys of every action. Delete clears a key.";
    case CutsceneBorders: return "Black bars in cutscenes: letterbox, pillarbox on wide screens, or both.";
    case PcControls: return "Plays with keyboard and mouse: mouse camera and aim, keys on screen.";
    case ResetBindings: return "Puts every key back to its default.";
    case Preset: return "Choose a preset, then apply it with the row below.";
    case ApplyPreset: return "Sets the chosen preset's values.";
    case VehicleLights: return "Lit headlights, tail, brake and reverse lights on vehicles.";
    case FixPage: return "Widescreen, HUD, camera, frame rate, lights and controls.";
    case FixDefaults: return "Puts the settings on this page back to their recommended values.";
    case FieldOfView: return "Widens or narrows the gameplay camera. Cutscenes keep their framing.";
    case HudAspect: return "Keeps the HUD in a centered box of this shape on wider screens.";
    case SkipIntro: return "Skips the logo movies when the game starts.";
    case ModernControls: return "Drive, aim and shoot with the triggers.";
    case GamepadIcons: return "Button pictures in prompts and menus.";
    case HoldCamera: return "The vehicle camera stays where the right stick turned it.";
    case PadCameraSpeed: return "Speed of the right stick camera.";
    case InvertPad: return "Inverts the vertical right stick camera.";
    case LockRadio: return "Vehicles play the station you listened to last.";
    case SubtitlesSize: return "Size of the subtitles, from half to twice the original size.";
    default: return nullptr;
    }
}
constexpr int customRatio = 5;
constexpr char hudAspectKeys[6][16] = {"WF_HUDA_AUTO", "WF_HUDA_4_3", "WF_HUDA_16_9", "WF_HUDA_21_9", "WF_HUDA_32_9", "WF_HUDA_CUSTOM"};
constexpr char16_t hudAspectText[5][8] = {u"Auto", u"4:3", u"16:9", u"21:9", u"32:9"};
constexpr float hudAspectValues[5] = {0.0f, 4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f, 32.0f / 9.0f};
constexpr char iconKeys[4][16] = {"WF_ICONS_AUTO", "WF_ICONS_XBOX", "WF_ICONS_PS2", "WF_ICONS_NIN"};
constexpr char16_t iconText[4][16] = {u"Auto", u"Xbox", u"PlayStation 2", u"Nintendo"};
constexpr char boolKeys[2][16] = {"WF_BOOL_OFF", "WF_BOOL_ON"};
constexpr char16_t boolText[2][4] = {u"Off", u"On"};
constexpr char bordersKeys[4][16] = {"WF_BORDERS_OFF", "WF_BORDERS_LB", "WF_BORDERS_PB", "WF_BORDERS_BOTH"};
constexpr char16_t bordersText[4][12] = {u"Off", u"Letterbox", u"Pillarbox", u"Both"};
constexpr char loadingKeys[3][16] = {"WF_LOADING_OFF", "WF_LOADING_SCR", "WF_LOADING_ALL"};
constexpr char16_t loadingText[3][24] = {u"Off", u"Loading screens", u"Loading and transitions"};
constexpr char fpsKeys[2][12] = {"WF_FPS_30", "WF_FPS_60"};
constexpr char16_t fpsText[2][4] = {u"30", u"60"};

// Display order is independent of the action IDs used for storage and conflicts.
using console::gta::bindingMenu::groups;
constexpr auto& groupNames = console::gta::bindingMenu::names;
constexpr unsigned groupCount = sizeof(groups) / sizeof(groups[0]);
static_assert(groupCount == 8);
static_assert([] {
    for (const auto& group : groups)
        if (!group.count || group.count > 6) return false;
    return true;
}());
uint16_t groupLabels[groupCount][32]{};
unsigned ParseLanguage(const char* value)
{
    if (!value) return 0;
    while (*value == ' ' || *value == '\t') ++value;
    constexpr const char* codes[] = { "en", "fr", "de", "it", "es" };
    static_assert(sizeof(codes) / sizeof(codes[0]) == sizeof(groupNames) / sizeof(groupNames[0]));
    for (unsigned i = 0; i < sizeof(codes) / sizeof(codes[0]); ++i)
    {
        if (std::strncmp(value, codes[i], 2)) continue;
        value += 2;
        const bool separated = *value == ' ' || *value == '\t';
        while (*value == ' ' || *value == '\t' || *value == '\r') ++value;
        return !*value || (separated && *value == ';') ? i : 0;
    }
    return 0;
}
void LoadMenuLanguage() {
    // One read-only own-CFG request in static module storage, never a full Load.
    static PCSX2FIniRequest request;
    request = {}; request.size = sizeof(request); request.version = 1;
    request.operation = PCSX2F_SETTINGS_READ; request.count = 1;
    std::strcpy(request.entries[0].section, "MAIN"); std::strcpy(request.entries[0].key, "TextLanguage");
    const auto status = console::ps2settings::request(request);
    request.entries[0].value[sizeof(request.entries[0].value) - 1] = 0;
    const unsigned language = ParseLanguage(status == PCSX2F_SETTINGS_OK ? request.entries[0].value : config::values[9].value);
    for (unsigned i = 0; i < groupCount; ++i) {
        const char* name = groupNames[language][i];
        unsigned j = 0;
        for (; name[j] && j + 1 < 32; ++j) groupLabels[i][j] = uint8_t(name[j]);
        groupLabels[i][j] = 0;
    }
}
bool IsAction(unsigned option) {
    return (option >= DisplayOptions && option <= Back) || option == ResetBindings || option == ApplyPreset ||
        option == FixPage || option == FixDefaults || (option >= GroupFirst && option < OptionEnd);
}
bool IsSlider(unsigned option)
{
    return option == HudSize || option == MouseSensitivity || option == FieldOfView || option == PadCameraSpeed ||
        option == SubtitlesSize;
}

constexpr unsigned bindingsPerPage = 6;
constexpr char bindingLabels[bindingsPerPage][16] = {"WF_BIND0", "WF_BIND1", "WF_BIND2", "WF_BIND3", "WF_BIND4", "WF_BIND5"};
constexpr char bindingValues[bindingsPerPage][16] = {"WF_KEY0", "WF_KEY1", "WF_KEY2", "WF_KEY3", "WF_KEY4", "WF_KEY5"};
static_assert(OptionEnd - GroupFirst == groupCount);
constexpr char presetKeys[4][16] = {"WF_CUSTOM", "WF_VANILLA", "WF_RECOMMENDED", "WF_ENHANCED"};
constexpr char16_t presetText[4][16] = {u"Custom", u"Vanilla", u"Recommended", u"Enhanced"};
struct PageExtension {
    MenuPage* page = nullptr;
    List<MenuItem*> original{};
    MenuItem* originalSelection = nullptr;
    int originalY[maxItems]{};
    MenuItem* items[maxItems]{};
    Widget widgets[widgetCount]{};
    Widget hints[bindingsPerPage]{};
    String hintValues[bindingsPerPage]{}, fpsValues[2]{}, presetValues[4]{}, boolValues[2]{}, bordersValues[4]{}, loadingValues[3]{};
    String actionValues[widgetCount]{}, aspectStrings[6]{}, iconStrings[4]{};
    MenuItem* submenuItems[maxItems]{};
    List<MenuItem*> mainItems{};
    MenuItem* mainSelection = nullptr;
    // 0 main list, 1 plugin list, 2 bindings, 3 PC controls, 4 groups, 5 the fix's page
    unsigned mode = 0, bindingGroup = 0;
    bool controls = false;
};
PageExtension pages[maxPages];
Widget *sliderPrototype = nullptr, *togglePrototype = nullptr;
PageExtension* textPage = nullptr;
uint32_t dirtyOptions = 0;
constexpr uint32_t OptionBit(unsigned option) { return 1u << (option - HudSize); }
static_assert(GroupFirst - HudSize <= 32); // Group links have no settings to save.
int selectedPreset = 0;
bool confirmPreset = false, confirmDefaults = false;
// The descriptor's presets: 1 vanilla, 2 recommended (the defaults), 3 enhanced (0 = custom).
// The HUD box is Auto in all three presets.
struct PresetValues { int unthrottle; bool skipIntro, vehicleLights, sixtyFPS, modernControls, holdVehicleCamera, lockRadioStation; int cutsceneBorders, gamepadIcons; };
constexpr PresetValues presetValues[4] = {{}, {0, false, false, false, false, false, false, 1, 2},
    {2, true, true, false, true, false, false, 3, 0}, {2, true, true, true, true, true, true, 3, 0}};
constexpr int recommendedPreset = 2;
bool PageMatches(const PresetValues& preset)
{
    return settings.unthrottle == preset.unthrottle && settings.skipIntro == preset.skipIntro &&
        settings.vehicleLights == preset.vehicleLights && settings.sixtyFPS == preset.sixtyFPS &&
        settings.cutsceneBorders == preset.cutsceneBorders && settings.gamepadIcons == preset.gamepadIcons &&
        settings.lockRadioStation == preset.lockRadioStation;
}
bool PresetMatches(int preset)
{
    return preset >= 1 && preset <= 3 && PageMatches(presetValues[preset]) &&
        settings.modernControls == presetValues[preset].modernControls &&
        settings.holdVehicleCamera == presetValues[preset].holdVehicleCamera;
}
int MatchingPreset() { return PresetMatches(2) ? 2 : PresetMatches(1) ? 1 : PresetMatches(3) ? 3 : 0; }
void TrackChanges(const Settings& previous)
{
    if (settings.sixtyFPS != previous.sixtyFPS) dirtyOptions |= OptionBit(FrameRate);
    if (settings.unthrottle != previous.unthrottle) dirtyOptions |= OptionBit(FastLoading);
    if (settings.hudScale != previous.hudScale) dirtyOptions |= OptionBit(HudSize);
    if (settings.cutsceneBorders != previous.cutsceneBorders) dirtyOptions |= OptionBit(CutsceneBorders);
    if (settings.pcControls != previous.pcControls) dirtyOptions |= OptionBit(PcControls);
    if (settings.mouseSensitivity != previous.mouseSensitivity) dirtyOptions |= OptionBit(MouseSensitivity);
    if (settings.invertMouse != previous.invertMouse) dirtyOptions |= OptionBit(InvertMouse);
    if (settings.fovFactor != previous.fovFactor) dirtyOptions |= OptionBit(FieldOfView);
    if (settings.hudAspect != previous.hudAspect) dirtyOptions |= OptionBit(HudAspect);
    if (settings.skipIntro != previous.skipIntro) dirtyOptions |= OptionBit(SkipIntro);
    if (settings.gamepadIcons != previous.gamepadIcons) dirtyOptions |= OptionBit(GamepadIcons);
    if (settings.vehicleLights != previous.vehicleLights) dirtyOptions |= OptionBit(VehicleLights);
    if (settings.holdVehicleCamera != previous.holdVehicleCamera) dirtyOptions |= OptionBit(HoldCamera);
    if (settings.padCameraSpeed != previous.padCameraSpeed) dirtyOptions |= OptionBit(PadCameraSpeed);
    if (settings.invertPad != previous.invertPad) dirtyOptions |= OptionBit(InvertPad);
    if (settings.modernControls != previous.modernControls) dirtyOptions |= OptionBit(ModernControls);
    if (settings.lockRadioStation != previous.lockRadioStation) dirtyOptions |= OptionBit(LockRadio);
    if (settings.subtitlesScale != previous.subtitlesScale) dirtyOptions |= OptionBit(SubtitlesSize);
}
void SetPageValues(const PresetValues& preset)
{
    settings.unthrottle = preset.unthrottle;
    settings.skipIntro = preset.skipIntro;
    settings.vehicleLights = preset.vehicleLights;
    settings.lockRadioStation = preset.lockRadioStation;
    settings.cutsceneBorders = preset.cutsceneBorders;
    settings.gamepadIcons = preset.gamepadIcons;
    if (settings.sixtyFPS != preset.sixtyFPS)
    {
        settings.sixtyFPS = preset.sixtyFPS;
        ApplyFrameRate();
    }
}
bool ApplyPresetValues(int preset)
{
    if (preset < 1 || preset > 3 || PresetMatches(preset)) { confirmPreset = false; return false; }
    if (!confirmPreset) { confirmPreset = true; return false; }
    const Settings previous = settings;
    const auto& values = presetValues[preset];
    SetPageValues(values);
    settings.holdVehicleCamera = values.holdVehicleCamera;
    settings.modernControls = values.modernControls;
    TrackChanges(previous);
    confirmPreset = false;
    return true;
}
bool RestoreDefaults()
{
    constexpr Settings defaults{};
    if (PageMatches(presetValues[recommendedPreset]) && settings.fovFactor == defaults.fovFactor &&
        settings.hudScale == defaults.hudScale && settings.hudAspect == defaults.hudAspect &&
        settings.subtitlesScale == defaults.subtitlesScale)
    {
        confirmDefaults = false;
        return false;
    }
    if (!confirmDefaults) { confirmDefaults = true; return false; }

    const Settings previous = settings;
    settings.fovFactor = defaults.fovFactor;
    settings.hudScale = defaults.hudScale;
    settings.hudAspect = defaults.hudAspect;
    settings.subtitlesScale = defaults.subtitlesScale;
    SetPageValues(presetValues[recommendedPreset]);
    TrackChanges(previous);
    confirmDefaults = false;
    return true;
}
unsigned ParentMode(unsigned mode) { return mode == 2 ? 4 : mode == 4 ? 3 : mode == 3 ? 5 : mode == 5 ? 1 : 0; }
unsigned renderedBindings = 0;
// Key capture of the bindings page.
unsigned bindingSlot = 0, captureFrames = 0;
Act captureAction = Act::Forward;
unsigned captureSlot = 0;
PageExtension* captureOwner = nullptr;
char16_t valueText[bindingsPerPage][48]{};
safetymips::GameInline<uint64_t(void*)> drawMenu;
safetymips::GameInline<uint64_t(MenuPage*, const char*)> parsePage;
safetymips::GameInline<void(MenuPage*, uint8_t)> destroyPage;
safetymips::GameInline<void(MenuItem*, int)> inputTrigger;
safetymips::GameInline<int(MenuItem*, void*)> getValue;
safetymips::GameInline<void(MenuItem*, int)> setValue;
safetymips::GameInline<const uint16_t*(void*, const char*)> getText;
safetymips::GameInline<void(void*, bool)> closeMenu;
safetymips::GameInline<void(MenuPage*)> setCurrentItem;

void PlaySound() {
    reinterpret_cast<void (*)(void*, uint16_t, uint32_t)>(0x2FA808)(reinterpret_cast<void*>(0x520D60), 0, 0);
}
String Literal(const char* value) {
    auto* begin = const_cast<char*>(value);
    return {begin, begin + std::strlen(value), 0, begin + std::strlen(value) + 1};
}
bool Selectable(MenuItem* item) {
    // m_bRender controls the separate label, not focus: Screen Position draws
    // its title through the multistate widget. Hook-less assets include the
    // page heading and the Screen Position editor, not ordinary option rows.
    return item && item->visible && item->hook && item->vtable &&
        reinterpret_cast<bool (*)(MenuItem*, uintptr_t)>(item->vtable[3])(item, 0x47FA50);
}
PageExtension* Owner(MenuItem* item) {
    for (auto& extension : pages) if (extension.page)
        for (auto p = extension.page->items.begin; p != extension.page->items.end; ++p)
            if (*p == item) return &extension;
    return nullptr;
}
int Value(unsigned option) {
    switch (option) {
    case HudSize: return int(settings.hudScale * 100.0f + 0.5f);
    case FastLoading: return settings.unthrottle;
    case MouseSensitivity: return int(settings.mouseSensitivity * 10000.0f + 0.5f);
    case InvertMouse: return settings.invertMouse;
    case FrameRate: return settings.sixtyFPS;
    case CutsceneBorders: return settings.cutsceneBorders;
    case PcControls: return settings.pcControls;
    case Preset: return selectedPreset;
    case VehicleLights: return settings.vehicleLights;
    case FieldOfView: return int(settings.fovFactor * 100.0f + 0.5f);
    case SubtitlesSize: return int(settings.subtitlesScale * 100.0f + 0.5f);
    case HudAspect: {
        for (int i = 0; i < customRatio; ++i)
            if (std::fabs(settings.hudAspect - hudAspectValues[i]) < 0.001f) return i;
        return customRatio;
    }
    case SkipIntro: return settings.skipIntro;
    case ModernControls: return settings.modernControls;
    case GamepadIcons: return settings.gamepadIcons;
    case HoldCamera: return settings.holdVehicleCamera;
    case PadCameraSpeed: return int(settings.padCameraSpeed * 100.0f + 0.5f);
    case InvertPad: return settings.invertPad;
    case LockRadio: return settings.lockRadioStation;
    default: return 0;
    }
}
void ReadDisplayedHudAspect() {
    if (dirtyOptions & OptionBit(HudAspect)) return;
    console::ps2settings::Value option[]{{"MAIN", "HudAspectRatioConstraint", "Auto"}};
    if (console::ps2settings::read(option))
        settings.hudAspect = console::parse_hud_aspect(option[0].value);
}
void RefreshHudAspect(Widget& widget) {
    const int value = Value(HudAspect);
    auto& toggle = widget.toggle;
    toggle.count = customRatio + (value == customRatio);
    toggle.strings.end = toggle.strings.begin + toggle.count;
    toggle.index = toggle.previous = uint8_t(value);
}
int GetValue(MenuItem* item, void* text) {
    return item->hook >= HudSize ? Value(item->hook) : getValue.call(item, text);
}
void SetValue(MenuItem* item, int value) {
    const Settings previous = settings;
    switch (item->hook) {
    case Preset: selectedPreset = value; confirmPreset = false; return;
    case HudSize: settings.hudScale = console::bounded(value * 0.01f, 0.5f, 1.5f, 1.0f); break;
    case FastLoading: settings.unthrottle = value >= 0 && value <= 2 ? value : 2; break;
    case MouseSensitivity: settings.mouseSensitivity = console::bounded(value * 0.0001f, 0.0001f, 0.02f, 0.002f); break;
    case InvertMouse: settings.invertMouse = value != 0; break;
    case FrameRate: settings.sixtyFPS = value != 0; ApplyFrameRate(); break;
    case CutsceneBorders: settings.cutsceneBorders = value >= 0 && value <= 3 ? value : 3; break;
    case FieldOfView: settings.fovFactor = console::bounded(value * 0.01f, 0.5f, 2.0f, 1.0f); break;
    // The native slider truncates its position, so the value snaps back to its 0.05 step.
    case SubtitlesSize: settings.subtitlesScale = console::bounded((value + 2) / 5 * 0.05f, 0.5f, 2.0f, 1.0f); break;
    case HudAspect:
        if (value == customRatio) return;
        settings.hudAspect = hudAspectValues[value >= 0 && value < customRatio ? value : 0];
        break;
    case SkipIntro: settings.skipIntro = value != 0; break;
    case VehicleLights: settings.vehicleLights = value != 0; break;
    case ModernControls:
        if (settings.modernControls == (value != 0)) return;
        settings.modernControls = value != 0;
        break;
    case GamepadIcons: settings.gamepadIcons = value; break;
    case HoldCamera: settings.holdVehicleCamera = value != 0; break;
    case PadCameraSpeed: settings.padCameraSpeed = console::bounded(float((value + 12) / 25 * 25) * 0.01f, 0.25f, 4.0f, 1.0f); break;
    case InvertPad: settings.invertPad = value != 0; break;
    case LockRadio: settings.lockRadioStation = value != 0; break;
    case PcControls:
        if (settings.pcControls == (value != 0)) return;
        settings.pcControls = value != 0;
        break;
    default: setValue.call(item, value); return;
    }
    selectedPreset = MatchingPreset(); confirmPreset = false; confirmDefaults = false;
    TrackChanges(previous);
}
// Index into the available actions for a binding row of a page, or -1.
int RowAction(const PageExtension& extension, unsigned row) {
    const auto& group = groups[extension.bindingGroup];
    return row < group.count ? int(group.actions[row]) : -1;
}
void CancelCapture() {
    capture = {};
    captureOwner = nullptr;
}
bool IconRow(Act action, bool focused) {
    if (captureOwner && capture.active() && captureAction == action) return false;
    const auto* slots = bindings.keys[action];
    if (!slots[0] && !slots[1]) return false;
    if (focused && !slots[bindingSlot]) return false;
    for (unsigned i = 0; i < 2; ++i) if (slots[i] && KeyIconWidth(slots[i], 14.0f) == 0.0f) return false;
    return true;
}
const char16_t* BindingText(unsigned row, bool focused) {
    auto& out = valueText[row];
    unsigned used = 0;
    const auto append = [&](const char* text) { while (*text && used + 1 < 48) out[used++] = char16_t(*text++); };
    const auto action = Act(RowAction(*textPage, row));
    if (captureOwner && capture.active() && captureAction == action) {
        append(capture.state == console::stories::Capture::Arming ? "..." : "Press a key (Esc cancels)");
    } else {
        for (unsigned slot = 0; slot < 2; ++slot) {
            if (slot) append("  /  ");
            const bool marked = focused && slot == bindingSlot;
            if (marked) append("[");
            char name[24];
            console::stories::KeyText(bindings.keys[action][slot], name);
            append(name[0] ? name : "-");
            if (marked) append("]");
        }
    }
    out[used] = 0;
    return out;
}
const uint16_t* GetText(void* text, const char* key) {
    // Multistate widgets copy their value key before looking up its text.
    // Match our key contents; pointer identity only works for the item label.
    if (key && key[0] == 'W' && key[1] == 'F' && key[2] == '_') {
        for (unsigned i=0; i<4; ++i) if (!std::strcmp(key, keys[i])) return reinterpret_cast<const uint16_t*>(english[i]);
        for (unsigned i=0; i<extraCount; ++i) if (!std::strcmp(key, extraKeys[i])) {
            if (i >= GroupFirst - FrameRate)
                return groupLabels[i - (GroupFirst - FrameRate)];
            if (i == ApplyPreset - FrameRate && confirmPreset) return reinterpret_cast<const uint16_t*>(u"Confirm preset");
            if (i == FixDefaults - FrameRate && confirmDefaults) return reinterpret_cast<const uint16_t*>(u"Confirm defaults");
            return reinterpret_cast<const uint16_t*>(extraText[i]);
        }
        for (unsigned i=0; i<4; ++i) if (!std::strcmp(key, presetKeys[i])) return reinterpret_cast<const uint16_t*>(presetText[i]);
        for (unsigned i=0; i<2; ++i) if (!std::strcmp(key, boolKeys[i])) return reinterpret_cast<const uint16_t*>(boolText[i]);
        for (unsigned i=0; i<2; ++i) if (!std::strcmp(key, fpsKeys[i])) return reinterpret_cast<const uint16_t*>(fpsText[i]);
        for (unsigned i=0; i<3; ++i) if (!std::strcmp(key, loadingKeys[i])) return reinterpret_cast<const uint16_t*>(loadingText[i]);
        for (unsigned i=0; i<4; ++i) if (!std::strcmp(key, bordersKeys[i])) return reinterpret_cast<const uint16_t*>(bordersText[i]);
        for (int i = 0; i < customRatio; ++i)
            if (!std::strcmp(key, hudAspectKeys[i])) return reinterpret_cast<const uint16_t*>(hudAspectText[i]);
        if (!std::strcmp(key, hudAspectKeys[customRatio])) {
            static uint16_t out[16];
            char ratio[16];
            console::format(ratio, "", settings.hudAspect, 4);
            unsigned last = 0;
            for (; ratio[last]; ++last) out[last] = uint16_t(ratio[last]);
            out[last] = 0;
            return out;
        }
        for (unsigned i=0; i<4; ++i) if (!std::strcmp(key, iconKeys[i])) return reinterpret_cast<const uint16_t*>(iconText[i]);
        if (textPage && textPage->mode == 2) for (unsigned i=0; i<bindingsPerPage; ++i) {
            const int action = RowAction(*textPage, i);
            if (action < 0) break;
            if (!std::strcmp(key, bindingLabels[i])) return reinterpret_cast<const uint16_t*>(console::stories::actions[action].name);
            if (!std::strcmp(key, bindingValues[i])) {
                const bool focused = textPage->page->selected == &textPage->hints[i].item;
                if (IconRow(Act(action), focused)) {
                    renderedBindings |= 1u<<i;
                    static constexpr char16_t empty[]=u"";
                    return reinterpret_cast<const uint16_t*>(empty);
                }
                return reinterpret_cast<const uint16_t*>(BindingText(i, focused));
            }
        }
        static constexpr char16_t blank[]=u"";
        return reinterpret_cast<const uint16_t*>(blank);
    }
    if (const auto* rewritten = ButtonText(key)) return rewritten;
    if (const char* modern = ModernTextKey(key)) return getText.call(text, modern);
    return getText.call(text, key);
}
void InitializeWidget(Widget& widget, const Widget& prototype, unsigned option, const MenuItem& position) {
    const bool slider = IsSlider(option);
    // The native slider is 236 bytes, the multistate item 240 bytes.
    std::memcpy(&widget, &prototype, slider ? 236 : 240);
    widget.item.name = Literal(option < FrameRate ? keys[option-HudSize] : extraKeys[option-FrameRate]);
    widget.item.label = widget.item.name;
    widget.item.hook = int(option);
    widget.item.x = position.x;
    widget.item.y = position.y;
    // Actions reference the original item's name. Plugin widgets use the native
    // input hook below instead of invoking those aliased actions.
    std::memset(widget.item.actions, 0, sizeof(widget.item.actions));
    if (slider) {
        widget.slider.minimum = option == HudSize || option == FieldOfView || option == SubtitlesSize ? 50 : option == PadCameraSpeed ? 25 : 1;
        widget.slider.maximum = option == HudSize ? 150 : option == PadCameraSpeed ? 400 : 200;
        // Pad camera speed moves in 0.25 steps and subtitles size in 0.05 steps, so 1.0 stays reachable.
        widget.slider.steps = option == PadCameraSpeed ? 15 : option == SubtitlesSize ? 30 : prototype.slider.steps;
        widget.slider.value = float(Value(option)-widget.slider.minimum) / float(widget.slider.maximum-widget.slider.minimum);
    } else {
        widget.toggle.index = widget.toggle.previous = uint8_t(Value(option));
    }
}
Widget& WidgetFor(PageExtension& extension, unsigned option) { return extension.widgets[option - HudSize]; }
void OpenSubmenu(PageExtension& extension, unsigned mode) {
    if (!extension.mode && mode == 1) LoadMenuLanguage();
    CancelCapture();
    auto& page = *extension.page;
    if (!extension.mode) extension.mainSelection = page.selected;
    if (mode == 5) {
        ReadDisplayedHudAspect();
        selectedPreset = MatchingPreset();
    }
    confirmPreset = false; confirmDefaults = false;
    const auto previousMode = extension.mode;
    extension.mode = mode;
    if (!mode) {
        page.items = extension.mainItems;
        page.selected = extension.mainSelection;
        return;
    }
    unsigned count = 0;
    // Reuse the native background, then render the module-owned native widgets.
    if (extension.original.begin[0] && !extension.original.begin[0]->hook)
        extension.submenuItems[count++] = extension.original.begin[0];
    unsigned row = 0;
    // The fix's 15 rows end above the help line (y 204), which stays above the native footer.
    const int step = mode == 5 ? 11 : mode == 3 || mode == 4 ? 15 : 17;
    const int top = mode == 5 ? 34 : 46;
    const auto add = [&](MenuItem* item) { item->y = top + int(row++) * step; extension.submenuItems[count++] = item; };
    const auto option = [&](unsigned id) {
        auto& widget = WidgetFor(extension, id);
        if (IsSlider(id)) widget.slider.value = console::bounded(float(Value(id) - widget.slider.minimum) /
            float(widget.slider.maximum - widget.slider.minimum), 0.0f, 1.0f, 0.5f);
        else if (id == HudAspect) RefreshHudAspect(widget);
        else if (!IsAction(id)) widget.toggle.index = widget.toggle.previous = uint8_t(Value(id));
        add(&widget.item);
    };
    if (mode == 2) {
        for (unsigned i=0; i<bindingsPerPage && RowAction(extension, i) >= 0; ++i) {
            // Refresh the multistate value so it never indexes past its strings.
            extension.hints[i].toggle.index = extension.hints[i].toggle.previous = 0;
            add(&extension.hints[i].item);
        }
    } else if (mode == 4) {
        for (unsigned i = 0; i < groupCount; ++i) option(GroupFirst + i);
        option(ResetBindings);
    } else if (mode == 3) {
        option(ModernControls); option(PadCameraSpeed); option(InvertPad); option(HoldCamera); option(GamepadIcons);
        option(PcControls); option(MouseSensitivity); option(InvertMouse); option(Bindings);
    } else if (mode == 5) {
        option(Preset); option(ApplyPreset); option(FrameRate); option(FieldOfView); option(HudSize); option(HudAspect);
        option(SubtitlesSize); option(CutsceneBorders); option(FastLoading); option(SkipIntro); option(VehicleLights);
        option(LockRadio); option(ControlOptions); option(FixDefaults);
    } else {
        // The plugin list.
        option(FixPage);
    }
    option(Back);
    page.items = {extension.submenuItems, extension.submenuItems+count, 0, extension.submenuItems+maxItems};
    page.selected = extension.submenuItems[extension.original.begin[0] && !extension.original.begin[0]->hook ? 1 : 0];
    if (previousMode && mode == ParentMode(previousMode))
    {
        const unsigned opener = previousMode == 2 ? GroupFirst + extension.bindingGroup :
            previousMode == 4 ? Bindings : previousMode == 3 ? ControlOptions : FixPage;
        page.selected = &WidgetFor(extension, opener).item;
    }
    bindingSlot = 0;
}
// Every path that leaves or re-enters a page goes back to its main list.
void RestoreAll() {
    for (auto& extension : pages) if (extension.page && extension.mode) OpenSubmenu(extension, 0);
    CancelCapture();
}
void Attach(MenuPage* page) {
    if (!page || !page->items.begin) return;
    const auto count = page->items.end - page->items.begin;
    if (count <= 0 || count > int(maxItems-3)) return;
    Widget *brightness = nullptr, *wide = nullptr;
    for (auto p=page->items.begin; p!=page->items.end; ++p) if (*p) {
        if ((*p)->hook == 4) brightness = reinterpret_cast<Widget*>(*p);
        if ((*p)->hook == 14) wide = reinterpret_cast<Widget*>(*p);
    }
    const bool controls = page->name.begin && std::strncmp(page->name.begin, "CONTROLS_PAGE", 13) == 0;
    if (brightness && wide && wide->toggle.count == 2) {
        sliderPrototype = brightness; togglePrototype = wide;
    } else return;
    if (controls) return;
    if (!brightness || !wide) return;
    PageExtension* extension = nullptr;
    for (auto& candidate : pages) {
        if (candidate.page == page) return;
        if (!candidate.page && !extension) extension = &candidate;
    }
    if (!extension) return;
    extension->page = page;
    extension->original = page->items;
    extension->originalSelection = page->selected;
    extension->controls = controls;
    extension->mode = extension->bindingGroup = 0;
    for (unsigned i=0; i<widgetCount; ++i)
        InitializeWidget(extension->widgets[i], IsSlider(HudSize+i) ? *brightness : *wide, HudSize+i, wide->item);
    for (unsigned i=0; i<2; ++i) extension->boolValues[i] = Literal(boolKeys[i]);
    // Own boolean controls must not inherit the game's translated value keys.
    for (unsigned option=HudSize; option<OptionEnd; ++option)
        if (option == InvertMouse || option == PcControls || option == SkipIntro || option == ModernControls ||
            option == VehicleLights || option == HoldCamera || option == InvertPad || option == LockRadio) {
            auto& widget = WidgetFor(*extension, option);
            widget.toggle.strings = {extension->boolValues,extension->boolValues+2,0,extension->boolValues+2};
            widget.toggle.count = 2;
        }
    for (unsigned i=0; i<4; ++i) extension->bordersValues[i] = Literal(bordersKeys[i]);
    auto& borders = WidgetFor(*extension, CutsceneBorders);
    borders.toggle.strings = {extension->bordersValues,extension->bordersValues+4,0,extension->bordersValues+4};
    borders.toggle.count = 4;
    for (unsigned i=0; i<3; ++i) extension->loadingValues[i] = Literal(loadingKeys[i]);
    auto& loading = WidgetFor(*extension, FastLoading);
    loading.toggle.strings = {extension->loadingValues,extension->loadingValues+3,0,extension->loadingValues+3};
    loading.toggle.count = 3;
    extension->fpsValues[0] = Literal(fpsKeys[0]); extension->fpsValues[1] = Literal(fpsKeys[1]);
    WidgetFor(*extension, FrameRate).toggle.strings = {extension->fpsValues,extension->fpsValues+2,0,extension->fpsValues+2};
    for (unsigned i=0; i<4; ++i) extension->presetValues[i] = Literal(presetKeys[i]);
    WidgetFor(*extension, Preset).toggle.strings = {extension->presetValues,extension->presetValues+4,0,extension->presetValues+4};
    WidgetFor(*extension, Preset).toggle.count = 4;
    for (int i = 0; i <= customRatio; ++i) extension->aspectStrings[i] = Literal(hudAspectKeys[i]);
    auto& aspect = WidgetFor(*extension, HudAspect);
    aspect.toggle.strings = {extension->aspectStrings, extension->aspectStrings + customRatio, 0,
        extension->aspectStrings + customRatio + 1};
    aspect.toggle.count = customRatio;
    for (unsigned i=0; i<4; ++i) extension->iconStrings[i] = Literal(iconKeys[i]);
    auto& icons = WidgetFor(*extension, GamepadIcons);
    icons.toggle.strings = {extension->iconStrings,extension->iconStrings+4,0,extension->iconStrings+4};
    icons.toggle.count = 4;
    unsigned action = 0;
    for (unsigned option=HudSize; option<OptionEnd; ++option) if (IsAction(option)) {
        auto& value = extension->actionValues[action++];
        auto& widget = WidgetFor(*extension, option);
        value = Literal(extraKeys[option-FrameRate]);
        widget.toggle.strings = {&value,&value+1,0,&value+1};
        widget.toggle.count = 1;
        widget.toggle.index = widget.toggle.previous = 0;
        // Match the native Screen Position action: one centred caption.
        auto& item = widget.item;
        item.render = 0; item.x = 0; item.width = 480; item.horizontal = 1;
    }
    for (unsigned i=0; i<bindingsPerPage; ++i) {
        auto& hint = extension->hints[i];
        std::memcpy(&hint,wide,sizeof(hint));
        hint.item.name = hint.item.label = Literal(bindingLabels[i]);
        hint.item.hook = Binding+i;
        std::memset(hint.item.actions,0,sizeof(hint.item.actions));
        extension->hintValues[i] = Literal(bindingValues[i]);
        hint.toggle.strings = {&extension->hintValues[i],&extension->hintValues[i]+1,0,&extension->hintValues[i]+1};
        hint.toggle.count = 1; hint.toggle.index = hint.toggle.previous = 0;
    }
    // XML/default-focus actions may still refer to the old Widescreen name.
    WidgetFor(*extension, DisplayOptions).item.name = wide->item.name;
    MenuItem* screenPosition = nullptr;
    unsigned mainCount = 0;
    for (unsigned i=0; i<unsigned(count); ++i) {
        auto* item = page->items.begin[i];
        extension->originalY[i] = item ? item->y : 0;
        if (!controls && item && item->hook == 16) screenPosition = item;
        else extension->items[mainCount++] = !controls && item == &wide->item ? &WidgetFor(*extension, DisplayOptions).item : item;
    }
    if (screenPosition) extension->items[mainCount++] = screenPosition;
    page->items = {extension->items, extension->items+mainCount, 0, extension->items+maxItems};
    extension->mainItems = page->items;
    if (!controls && page->selected == &wide->item) page->selected = &WidgetFor(*extension, DisplayOptions).item;
    // Fit display rows above the game's footer. Columns, fonts, slider bars,
    // highlights and page controls continue to use the native widgets.
    int firstY = 272, rows = 0;
    for (auto p=page->items.begin; p!=page->items.end; ++p) if (Selectable(*p)) {
        if ((*p)->y < firstY) firstY = (*p)->y;
        ++rows;
    }
    if (rows > 1) {
        const int step = (198-firstY)/(rows-1);
        int y = firstY;
        for (auto p=page->items.begin; p!=page->items.end; ++p) if (Selectable(*p)) { (*p)->y = y; y += step; }
    }
}
uint64_t ParsePage(MenuPage* page, const char* filename) {
    const auto result = parsePage.call(page, filename);
    if (result) Attach(page);
    return result;
}
void DestroyPage(MenuPage* page, uint8_t flags) {
    for (auto& extension : pages) if (extension.page == page) {
        if (captureOwner == &extension) CancelCapture();
        page->items = extension.original;
        page->selected = extension.originalSelection;
        for (unsigned i=0; page->items.begin+i != page->items.end; ++i)
            if (page->items.begin[i]) page->items.begin[i]->y = extension.originalY[i];
        extension.page = nullptr;
        extension.mode = 0;
        if (sliderPrototype && Owner(&sliderPrototype->item) == nullptr) sliderPrototype = togglePrototype = nullptr;
        if (textPage == &extension) textPage = nullptr;
        break;
    }
    // Restore the engine's list before it destroys items or frees the list.
    // Cloned widgets and the extended pointer array belong only to this module.
    destroyPage.call(page, flags);
}
// cMenuItems::SetCurrentItemByNameTrigger runs when a page is (re)activated
// (SetActivePage, PerformONE, SetDefaultPageControl). It looks up the XML
// default item by name and calls through the result, so the page must show
// its main list, which keeps every native item.
void SetCurrentItem(MenuPage* page) {
    for (auto& extension : pages) if (extension.page == page && extension.mode) OpenSubmenu(extension, 0);
    setCurrentItem.call(page);
}
void InputTrigger(MenuItem* item, int trigger) {
    auto* extension = Owner(item);
    if (extension && extension->page->selected == item && item->hook) {
        auto& page = *extension->page;
        if (captureOwner && capture.active()) return;
        if (item->hook != ApplyPreset || trigger != 4) confirmPreset = false;
        if (item->hook != FixDefaults || trigger != 4) confirmDefaults = false;
        if (trigger == 5 && extension->mode) { OpenSubmenu(*extension, ParentMode(extension->mode)); return; }
        if (trigger == 2 || trigger == 3) {
            const int count = int(page.items.end-page.items.begin), direction = trigger == 2 ? -1 : 1;
            int index = 0;
            while (index<count && page.items.begin[index] != item) ++index;
            for (int remaining=count; remaining; --remaining) {
                index = (index+direction+count)%count;
                if (Selectable(page.items.begin[index])) {
                    page.selected = page.items.begin[index];
                    PlaySound();
                    return;
                }
            }
            return;
        }
        if (item->hook >= Binding && extension->mode == 2) {
            const int action = RowAction(*extension, unsigned(item->hook - Binding));
            if (action < 0) return;
            if (trigger == 0 || trigger == 1) { bindingSlot ^= 1; PlaySound(); return; }
            if (trigger == 4) {
                captureAction = Act(action); captureSlot = bindingSlot; captureOwner = extension;
                captureFrames = 0; capture.start(); PlaySound();
            }
            return;
        }
        if (IsAction(item->hook)) {
            if (trigger == 4) {
                if (item->hook == DisplayOptions) OpenSubmenu(*extension,1);
                else if (item->hook == FixPage) OpenSubmenu(*extension,5);
                else if (item->hook == ControlOptions) OpenSubmenu(*extension,3);
                else if (item->hook == Bindings) OpenSubmenu(*extension, 4);
                else if (item->hook >= GroupFirst && item->hook < OptionEnd)
                {
                    extension->bindingGroup = unsigned(item->hook - GroupFirst);
                    OpenSubmenu(*extension, 2);
                }
                else if (item->hook == ResetBindings) bindings.Reset();
                else if (item->hook == ApplyPreset) {
                    // Reopen the page so every widget shows the applied values.
                    if (ApplyPresetValues(selectedPreset)) OpenSubmenu(*extension,5);
                }
                else if (item->hook == FixDefaults) {
                    if (RestoreDefaults()) OpenSubmenu(*extension,5);
                }
                else if (item->hook == Back) OpenSubmenu(*extension, ParentMode(extension->mode));
                PlaySound();
                return;
            }
            if (trigger != 5) return;
            for (auto p=extension->original.begin; p!=extension->original.end; ++p)
                if (Selectable(*p)) { inputTrigger.call(*p,trigger); return; }
            return;
        }
        if (item->hook >= HudSize && item->hook < OptionEnd) {
            if (trigger == 0 || trigger == 1 || trigger == 4) {
                reinterpret_cast<void (*)(MenuItem*)>(item->vtable[trigger == 0 ? 13 : 12])(item);
                return;
            }
            if (trigger == 5) {
                // Use the original page's Back action, including tab selection.
                for (auto p=extension->original.begin; p!=extension->original.end; ++p)
                    if (*p && (*p)->hook == 14) { inputTrigger.call(*p, trigger); return; }
            }
            return;
        }
    }
    inputTrigger.call(item, trigger);
}
// Runs once per drawn menu frame: the capture state machine and Delete to
// clear the selected slot.
void UpdateBindingsPage(PageExtension& extension) {
    if (captureOwner && captureOwner != &extension) return;
    if (capture.active()) {
        // A controller-only player can always get out: give up after ~10 s.
        if (++captureFrames > 600) { CancelCapture(); return; }
        if (!capture.update(input)) return;
        if (capture.cleared) bindings.clear(captureAction, captureSlot);
        else if (!capture.cancelled && capture.result) bindings.bind(captureAction, captureSlot, capture.result, game);
        CancelCapture();
        return;
    }
    auto* selected = extension.page->selected;
    if (selected && selected->hook >= Binding && selected->hook < Binding + int(bindingsPerPage) &&
        input.pressed(console::stories::code::del)) {
        const int action = RowAction(extension, unsigned(selected->hook - Binding));
        if (action >= 0) bindings.clear(Act(action), bindingSlot);
    }
}
void SaveSettings() {
    const bool bindingsSaved = SaveBindings();
    if (!dirtyOptions && bindingsSaved) return;
    static PCSX2FIniRequest request;
    char number[16];
    uint32_t batch = 0;
    unsigned status = PCSX2F_SETTINGS_OK;
    request = {};
    const auto flush = [&] {
        const auto result = console::ps2settings::request(request);
        if (result == PCSX2F_SETTINGS_OK) dirtyOptions &= ~batch;
        else status = result;
        request.count = 0;
        batch = 0;
    };
    const auto set = [&](int option, const char* section, const char* key, const char* value) {
        const auto bit = OptionBit(option);
        if (!(dirtyOptions & bit)) return;
        if (request.count == PCSX2F_SETTINGS_MAX_ENTRIES) flush();
        auto& e = request.entries[request.count++];
        std::strcpy(e.section, section); std::strcpy(e.key, key); std::strcpy(e.value, value);
        batch |= bit;
    };
    request.size = sizeof(request); request.version = 1; request.operation = PCSX2F_SETTINGS_WRITE;
    set(FrameRate, "MAIN", "FPSLimit", settings.sixtyFPS ? "60" : "30");
    number[0] = char('0' + settings.unthrottle); number[1] = 0;
    set(FastLoading, "MAIN", "UnthrottleEmuDuringLoading", number);
    console::decimal(number, settings.hudScale, 2);
    set(HudSize, "MAIN", "HudScale", number);
    number[0] = char('0' + (settings.cutsceneBorders & 3)); number[1] = 0;
    set(CutsceneBorders, "MAIN", "CutsceneBorders", number);
    set(PcControls, "CONTROLS", "PCControlScheme", settings.pcControls ? "1" : "0");
    console::decimal(number, settings.mouseSensitivity / 0.002f, 2);
    set(MouseSensitivity, "MAIN", "MouseSensitivity", number);
    set(InvertMouse, "MAIN", "InvertMouseY", settings.invertMouse ? "1" : "0");
    console::decimal(number, settings.fovFactor, 2);
    set(FieldOfView, "MAIN", "FOVFactor", number);
    console::decimal(number, settings.subtitlesScale, 2);
    set(SubtitlesSize, "MAIN", "SubtitlesScale", number);
    int aspect = -1;
    for (int i = 0; i < 5; ++i) if (std::fabs(settings.hudAspect - hudAspectValues[i]) < 0.001f) aspect = i;
    if (aspect >= 0) {
        unsigned used = 0;
        for (; hudAspectText[aspect][used]; ++used) number[used] = char(hudAspectText[aspect][used]);
        number[used] = 0;
    }
    if (aspect >= 0) set(HudAspect, "MAIN", "HudAspectRatioConstraint", number);
    set(SkipIntro, "MAIN", "SkipIntro", settings.skipIntro ? "1" : "0");
    set(ModernControls, "CONTROLS", "ModernControlScheme", settings.modernControls ? "1" : "0");
    set(HoldCamera, "CONTROLS", "HoldVehicleCamera", settings.holdVehicleCamera ? "1" : "0");
    console::decimal(number, settings.padCameraSpeed, 2);
    set(PadCameraSpeed, "MAIN", "GamepadCameraSpeed", number);
    set(InvertPad, "MAIN", "InvertGamepadY", settings.invertPad ? "1" : "0");
    number[0] = char('0' + (settings.gamepadIcons & 3)); number[1] = 0; set(GamepadIcons, "MAIN", "GamepadIcons", number);
    set(VehicleLights, "MAIN", "VehicleLights", settings.vehicleLights ? "1" : "0");
    set(LockRadio, "MAIN", "LockRadioStation", settings.lockRadioStation ? "1" : "0");
    if (request.count) flush();
    if (status == PCSX2F_SETTINGS_OK && bindingsSaved) { OSDText[1][0] = 0; }
    else std::strcpy(OSDText[1], status == PCSX2F_SETTINGS_UNSUPPORTED
        ? "Menu settings apply this session. Update the fork and injector to save them to the CFG."
        : "Could not save plugin settings to the CFG. Changes still apply this session.");
}
void CloseMenu(void* menu, bool immediate) {
    // Closing the pause menu from a submenu would leave the page's item list
    // without its XML default item. The next SetActivePage looks that name up
    // (cMenuItems::SetCurrentItemByNameTrigger) and calls through a null item.
    RestoreAll();
    closeMenu.call(menu, immediate);
    SaveSettings();
}
// Help and restart lines under the plugin rows, drawn with the game's font
// the way its own frontend messages are (e.g. the missing-controller notice).
namespace font {
pcsx2::GameFunction<void()> reset;
pcsx2::GameFunction<void(float)> scale;
pcsx2::GameFunction<void(int)> face, align;
pcsx2::GameFunction<void(const Color*)> color;
pcsx2::GameFunction<void(const Rect*)> box;
pcsx2::GameFunction<void(const uint16_t*, int, int)> print;
uint16_t line[2][128];
void Install() {
    reset.bind(0x3F3C30); scale.bind(0x3F40B0); face.bind(0x3F4000); align.bind(0x3F41E0);
    color.bind(0x3F4020); box.bind(0x3F4050); print.bind(0x3F3D10);
}
const uint16_t* Wide(unsigned slot, const char* text) {
    unsigned used = 0;
    for (; text && *text && used + 1 < 128; ++text) line[slot][used++] = uint16_t(uint8_t(*text));
    line[slot][used] = 0;
    return line[slot];
}
void Draw(const char* help, const char* restart) {
    if (!help && !restart) return;
    reset(); face(1); align(2); scale(0.6f);
    const Rect area{20.0f, 272.0f, 460.0f, 0.0f};
    box(&area);
    if (help) { const Color grey{200, 200, 200, 255}; color(&grey); print(Wide(0, help), 240, 204); }
    if (restart) { const Color red{224, 112, 64, 255}; color(&red); print(Wide(1, restart), 240, 216); }
    reset();
}
}
uint64_t Draw(void* menu) {
    DrawScope scope(DrawMode::Center);
    const auto begin = *reinterpret_cast<MenuPage***>(static_cast<char*>(menu)+4);
    const auto end = *reinterpret_cast<MenuPage***>(static_cast<char*>(menu)+8);
    if (begin && end >= begin && end-begin <= 64)
        for (auto p=begin; p!=end; ++p) Attach(*p);
    textPage = nullptr;
    for (auto& extension : pages) if (extension.page && extension.mode == 2) { textPage = &extension; break; }
    if (textPage) UpdateBindingsPage(*textPage);
    else if (capture.active()) CancelCapture();
    renderedBindings=0;
    static unsigned framesUntilAspectRead = 30;
    for (auto& extension : pages) {
        if (!extension.page || extension.mode != 5) continue;
        if (--framesUntilAspectRead == 0) {
            ReadDisplayedHudAspect();
            framesUntilAspectRead = 30;
        }
        RefreshHudAspect(WidgetFor(extension, HudAspect));
    }
    const auto result = drawMenu.call(menu);
    if(textPage) for(unsigned i=0;i<bindingsPerPage;++i) if(renderedBindings&(1u<<i)) {
        const int action=RowAction(*textPage,i);
        if(action<0)continue;
        auto& hint=textPage->hints[i].item;
        const bool focused=textPage->page->selected==&hint;
        float x=248.0f;
        for(unsigned slot=0;slot<2;++slot) {
            const uint8_t key=bindings.keys[action][slot];
            if(!key)continue;
            Color color{255,255,255,hint.normal.alpha};
            // The slot that Enter rebinds is bright; the other one is dimmed.
            if(focused && slot!=bindingSlot)color.alpha=uint8_t(color.alpha/3);
            x+=DrawKeyIcon(key,x,float(hint.y),14.0f,color)+6.0f;
        }
    }
    textPage = nullptr;
    for (auto& extension : pages) if (extension.page && extension.mode && extension.page->selected) {
        const bool restart = settings.skipIntro != settings.startedSkipIntro;
        const char* help = Help(unsigned(extension.page->selected->hook));
        font::Draw(help, restart ? "The game must be restarted in order to apply some settings." : nullptr);
        break;
    }
    return result;
}
}
void ReloadMenuLanguage() { LoadMenuLanguage(); }
void InstallMenu() {
    LoadMenuLanguage();
    font::Install();
    InstallButtonIcons();
    drawMenu = safetymips::create_inline_game(0x3B53F8, Draw);
    parsePage = safetymips::create_inline_game(0x3CE550, ParsePage);
    destroyPage = safetymips::create_inline_game(0x3CDC58, DestroyPage);
    inputTrigger = safetymips::create_inline_game(0x411E70, InputTrigger);
    getValue = safetymips::create_inline_game(0x410A40, GetValue);
    setValue = safetymips::create_inline_game(0x4109D8, SetValue);
    getText = safetymips::create_inline_game(0x3FB1A8, GetText);
    closeMenu = safetymips::create_inline_game(0x3B4FD8, CloseMenu);
    setCurrentItem = safetymips::create_inline_game(0x3CE330, SetCurrentItem);
}
}
