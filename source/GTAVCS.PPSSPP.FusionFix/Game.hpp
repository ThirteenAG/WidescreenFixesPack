#pragma once
#include "Addresses.hpp"
#include "Shared/Console/PortableDrawing.hpp"
namespace vcsws {
struct Game {};
using Drawing = console::portable::StoryDrawing<Game>;
using Anchor = console::portable::DrawAnchor;
enum class TextLanguage { Auto, English };
struct Settings {
    TextLanguage textLanguage = TextLanguage::Auto;
    TextLanguage MenuLanguage() const {
        // English is the only shipped native console menu catalog.
        return textLanguage == TextLanguage::Auto ? TextLanguage::English : textLanguage;
    }
    bool modernControls = true, skipIntro = true, unthrottle = true, pcCheats = false;
    int fps = 0, unthrottleMode = 1;
    float fov = 1.0f;
    void SetFovRequest(float value) {
        // MAIN.FOVFactor; zero (the old "auto") renders at the neutral factor.
        fov = value > 0.0f ? console::bounded(value, 0.5f, 2.0f, 1.0f) : 1.0f;
    }
    // MAIN.SubtitlesScale: size of the subtitles against the original.
    float subtitles = 1.0f;
    // MAIN.CutsceneBorders: 0 off, 1 letterbox, 2 pillarbox, 3 both.
    int cutsceneBorders = 3;
    // MAIN.VehicleLights (read at startup): lit head, tail, brake and reverse lights on vehicle bodies.
    bool vehicleLights = true;
    // CONTROLS.HoldVehicleCamera: the vehicle camera stays where the right stick turned it until the stick rests for a moment.
    bool holdVehicleCamera = false;
    // MAIN.LockRadioStation: vehicles play the station the player listened to last.
    bool lockRadioStation = false;
};
inline Settings settings;
inline bool autoAspect=true;
inline constexpr char cfgPath[]="ms0:/PSP/PLUGINS/GTAVCS.PPSSPP.FusionFix/GTAVCS.PPSSPP.FusionFix.cfg";
void ReloadTextLanguage();
void PollSettings(bool displayMenu = false);
void ApplyFrameRate();
void InstallControls();
void InstallCamera();
void InstallDrawing();
void SetSpriteScale(float gameFov, float usedFov);
void InstallTiming();
void InstallMenu();
void ReadSettingsPreservingMenuEdits(void (*read)());
void SelectConfiguredGamepadIcons(unsigned set);
void SaveMenuSettingsIfDue(unsigned now);
void InstallAim();
void InstallVehicleLights();
void InstallRadio();
void InstallGamepadIcons(const char* set);
bool GamepadIconsAvailable();
unsigned GamepadIconSet();
void SelectGamepadIcons(unsigned set);
void SetMenuGamepadIcons(unsigned set);
void TickCheats();
void ResetCheatInput();
void InstallCheats();
void InstallMovies();
}
