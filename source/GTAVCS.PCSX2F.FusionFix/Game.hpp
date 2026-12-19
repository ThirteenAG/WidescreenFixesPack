#pragma once
#include "ps2/runtime.hpp"
#include "ps2/game_abi.hpp"
#include "Shared/Console/Viewport.hpp"
#include <cstdint>

namespace vcs {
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
    bool skipIntro = true, sixtyFPS = false;
    bool modernControls = true, pcControls = false;
    // MAIN.UnthrottleEmuDuringLoading: 0 off, 1 loading screens, 2 also the black screens of transitions.
    int unthrottle = 2;
    float aspect = 4.0f / 3.0f, baseAspect = 4.0f / 3.0f, hudScale = 1.0f;
    float mouseSensitivity = 0.002f;
    bool invertMouse = false;
    // MAIN.CutsceneBorders: 0 off, 1 letterbox, 2 pillarbox, 3 both.
    int cutsceneBorders = 3;
    // MAIN.FOVFactor (gameplay only) and MAIN.HudAspectRatioConstraint (0 = whole screen).
    float fovFactor = 1.0f, hudAspect = 0.0f;
    // MAIN.ForceAspectRatio (0 = the emulator's display aspect).
    float forcedAspect = 0.0f;
    // MAIN.SkipIntro as the game started with (settings.skipIntro is the CFG's).
    bool startedSkipIntro = false;
    // MAIN.GamepadIcons: 0 Auto (Xbox), 1 Xbox, 2 PlayStation, 3 Nintendo.
    int gamepadIcons = 0;
    // MAIN.VehicleLights: lit head, tail, brake and reverse lights on vehicle bodies.
    bool vehicleLights = true;
    // CONTROLS.HoldVehicleCamera: the vehicle camera stays where the right stick left it.
    bool holdVehicleCamera = false;
    // MAIN.LockRadioStation: vehicles play the station the player listened to last.
    bool lockRadioStation = false;
    // MAIN.GamepadCameraSpeed and MAIN.InvertGamepadY: the right stick camera.
    float padCameraSpeed = 1.0f;
    bool invertPad = false;
    // MAIN.SubtitlesScale: size of the subtitles against the original.
    float subtitlesScale = 1.0f;
};
inline Settings settings;

class VehicleCameraHold
{
public:
    bool Active() const { return held; }
    void Clear() { held = false; }

    bool Update(uint32_t now, bool moved, uint32_t duration)
    {
        if (moved)
        {
            held = true;
            lastMovement = now;
        }
        else if (held && (int32_t(now - lastUpdate) < 0 || now - lastMovement >= duration))
        {
            Clear();
        }
        lastUpdate = now;
        return held;
    }

private:
    uint32_t lastMovement = 0, lastUpdate = 0;
    bool held = false;
};

namespace address {
constexpr uintptr_t currentArea = 0x489F7C;
constexpr uintptr_t fov = 0x487484, aspect = 0x487488;
constexpr uintptr_t vertices = 0x72A510;
constexpr uintptr_t sizeFracX = 0x48A0D8, sizeFracY = 0x48A0DC;
constexpr uintptr_t wideScreenPreference = 0x2AF658;
constexpr uintptr_t camera = 0x6F44D0;
constexpr uintptr_t player = 0x4E4910;
}

void InstallCamera();
void InstallAim();
void InstallVehicleLights();
void InstallRadio();
void InstallTiming();
void InstallDrawing();
void InstallHud();
void InstallMenu();
void ApplyFrameRate();
// Per game frame: the concert mission's frame rate.
void TickTiming();
bool ReloadBindings();
void ReloadMenuLanguage();

// Center fits the native screen into the window both ways. Aim keeps its height: crosshairs and scopes stay on the aim point.
enum class DrawMode { None, Center, LeftBottom, RightTop, RightBottom, World, Aim };
inline DrawMode drawMode = DrawMode::None;
inline bool textureDraw = false;
inline bool worldText = false;
inline console::Point worldTextAnchor{};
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
