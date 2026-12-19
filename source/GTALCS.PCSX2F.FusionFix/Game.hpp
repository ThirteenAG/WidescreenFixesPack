#pragma once
#include "ps2/runtime.hpp"
#include "ps2/game_abi.hpp"
#include "Shared/Console/Viewport.hpp"
#include <cstdint>

namespace lcs {
using Rect = console::Rect;
struct Color { uint8_t red, green, blue, alpha; };
struct Vertex {
    int16_t u, v;
    Color color;
    int16_t x, y;
    float z;
};
static_assert(sizeof(Vertex) == 16 && offsetof(Vertex, x) == 8);
struct Sprite { void* texture; };

struct Settings {
    bool sixtyFPS = false, unthrottle = true, pcControls = false;
    float aspect = 4.0f / 3.0f, baseAspect = 4.0f / 3.0f, hudScale = 1.0f;
    float mouseSensitivity = 0.002f;
    bool invertMouse = false, disableBlur = false;
    // MAIN.CutsceneBorders: 0 off, 1 letterbox, 2 pillarbox, 3 both.
    int cutsceneBorders = 3;
    // MAIN.FOVFactor (gameplay only) and MAIN.HudAspectRatioConstraint (0 = whole screen).
    float fovFactor = 1.0f, hudAspect = 0.0f;
    // MAIN.ForceAspectRatio (0 = the emulator's display aspect).
    float forcedAspect = 0.0f;
    // MAIN.SkipIntro as requested in the CFG, and as the game started with.
    bool skipIntro = true, startedSkipIntro = true;
    // MAIN.GamepadIcons: 0 the game's own, 1 Xbox, 2 PlayStation (the game's own), 3 Nintendo.
    int gamepadIcons = 0;
    // MAIN.VehicleLights: lit head, tail, brake and reverse lights on vehicle bodies.
    bool vehicleLights = true;
    // CONTROLS.ModernControlScheme: triggers drive, aim and shoot.
    bool modernControls = true;
    // MAIN.GamepadCameraSpeed and MAIN.InvertGamepadY: the right stick camera.
    float padCameraSpeed = 1.0f;
    bool invertPad = false;
    // CONTROLS.HoldVehicleCamera: the vehicle camera stays where the right stick left it.
    bool holdVehicleCamera = false;
    // MAIN.LockRadioStation: vehicles play the station the player listened to last.
    bool lockRadioStation = false;
    // MAIN.SubtitlesScale: size of the subtitles against the original.
    float subtitlesScale = 1.0f;
};
inline Settings settings;
namespace address {
constexpr uintptr_t currentArea = 0x3D8430, vertices = 0x65FFE0;
constexpr uintptr_t wideScreenPreference = 0x3D8B8A;
}
void InstallDrawing();
void InstallHud();
void InstallFrontend();
void InstallCamera();
void InstallAim();
void InstallVehicleLights();
void InstallRadio();
void InstallTiming();
void UpdateViewport();
// Reads the CFG again after a save state was loaded and applies it.
bool RefreshSettings();
bool ReloadBindings();
void ReloadMenuLanguage();
// Applies settings.disableBlur (menu toggle).
void ApplyBlur();
void ApplyFrameRate();
// True for text in the plugin's own menu caption/value buffers.
bool MenuCaption(uintptr_t text);

// Center fits the native screen into the window both ways. Aim keeps its height: crosshairs and scopes stay on the aim point.
enum class DrawMode { None, Center, LeftBottom, RightTop, RightBottom, World, Frontend, Aim };
inline DrawMode drawMode = DrawMode::None;
inline bool textureDraw = false;
struct DrawScope {
    DrawMode saved;
    explicit DrawScope(DrawMode mode) : saved(drawMode) { drawMode = mode; }
    ~DrawScope() { drawMode = saved; }
};
struct TextureScope {
    bool saved;
    explicit TextureScope(bool value) : saved(textureDraw) { textureDraw = value; }
    ~TextureScope() { textureDraw = saved; }
};
console::Transform DrawingTransform(bool physical, float centerX = 0.0f, float centerY = 0.0f);
Rect CorrectRect(Rect value, bool physical);
void CorrectVertices(Vertex* vertices, unsigned count);
}
