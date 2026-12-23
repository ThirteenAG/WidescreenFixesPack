#include "Game.hpp"
#include "Shared/Console/Debug/Config.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdlib>
extern "C"
{
#include <pspdisplay.h>
}

namespace mcdub
{
namespace
{
SafetyMipsMid projection;
SafetyMipsInline cameraHook;
injector::hook_back<void(uintptr_t)> cameraUpdate;
float stickX, stickY; // right stick, -1..1, y up
// Free look: the stick turns the camera around the car; after a short delay
// without input it eases back behind the car.
constexpr float pi = 3.14159265358979323846f;
constexpr float returnDelay = 1.0f;
float lookYaw, lookHold;
uint32_t lookTime;

float Axis(uint8_t value)
{
    const float axis = (float(value) - 127.5f) / 127.5f;
    return std::clamp(axis, -1.0f, 1.0f);
}

// The game's one pad read per frame; the stick is in the reserved bytes.
int ReadPad(SceCtrlData* pad, int count)
{
    const int result = sceCtrlReadBufferPositive(pad, count);
#ifdef WFP_CONSOLE_DEBUG
    if (debug::sample())
    {
        pad->Buttons = 0;
        pad->Lx = pad->Ly = 128;
        stickX = stickY = lookYaw = lookHold = 0.0f;
        return result;
    }
#endif
    const bool available = result > 0 && !(pad->Buttons & PSP_CTRL_HOLD);
    stickX = available ? Axis(pad->Rsrv[0]) : 0.0f;
    stickY = available ? -Axis(pad->Rsrv[1]) : 0.0f;
    if (available && !mappedRightStick)
    {
        // Without a right-stick binding in PPSSPP, the host pad's right stick (Z and RZ).
        float x{}, y{};
        stickX = stickY = 0.0f;
        if (sceIoDevctl("kemulator:", 0x33, reinterpret_cast<void*>(11), 0, &x, sizeof(x)) >= 0 &&
            sceIoDevctl("kemulator:", 0x33, reinterpret_cast<void*>(14), 0, &y, sizeof(y)) >= 0 &&
            std::isfinite(x) && std::isfinite(y))
        {
            stickX = std::clamp(x, -1.0f, 1.0f);
            stickY = std::clamp(y, -1.0f, 1.0f);
        }
    }
    return result;
}

void UpdateLook()
{
    const uint32_t now = sceKernelGetSystemTimeLow();
    const float dt = lookTime ? std::clamp(float(now - lookTime) * 0.000001f, 0.0f, 0.1f) : 0.0f;
    lookTime = now;
    constexpr float deadzone = 0.2f;
    const float x = std::fabs(stickX) <= deadzone
                        ? 0.0f
                        : std::copysign((std::fabs(stickX) - deadzone) / (1.0f - deadzone), stickX);
    if (stickY < -0.75f && std::fabs(stickX) < 0.5f)
    {
        lookYaw = lookYaw > 0.0f ? pi : -pi;
        lookHold = returnDelay;
    }
    else if (x != 0.0f)
    {
        lookYaw = std::clamp(lookYaw - x * cameraSpeed * 2.4f * dt, -pi, pi);
        lookHold = returnDelay;
    }
    else if (lookHold > 0.0f)
    {
        lookHold -= dt;
    }
    else
    {
        lookYaw *= std::exp(-6.0f * dt);
        if (std::fabs(lookYaw) < 0.001f)
            lookYaw = 0.0f;
    }
}

// Every chase camera has an orbit block (+556) whose yaw (+20) turns it
// around the car. The game leaves the yaw of these cameras alone.
void UpdateCamera(uintptr_t object)
{
    constexpr unsigned firstView = 36, views = 5, selectedView = 72;
    static bool turned;
    UpdateLook();
    if (lookYaw != 0.0f || turned)
    {
        const auto selected = at<unsigned>(object + selectedView);
        for (unsigned i = 1; i < views; ++i)
        {
            const auto camera = at<uintptr_t>(object + firstView + 4 * i);
            const auto orbit = camera ? at<uintptr_t>(camera + 556) : 0;
            if (orbit)
                at<float>(orbit + 20) = i == selected ? lookYaw : 0.0f;
        }
        turned = lookYaw != 0.0f;
    }
    cameraUpdate.fun(object);
}
} // namespace

void InstallAspect()
{
    RefreshAspect();

    // Perspective setter: f12 is the vertical FOV in degrees, f24 the selected
    // aspect (the viewport default at +0x134 when the caller passed 0). The
    // caller's values are already stored, so the camera keeps its own FOV.
    // Full-screen cameras get Hor+; render-target and mirror cameras keep
    // their own view, and HUD models are placed by the HUD transform. Gameplay
    // cameras take the FOV factor; the opening fly-by keeps its framing
    // (borders cover the rest, see Hud.cpp).
    const auto site = pattern.get_first("34 01 18 C6 0E 3C 04 3C 35 FA 84 34", 4);
    projection = safetymips::create_mid(site, [](SafetyMipsContext& regs) {
        const auto viewport = uintptr_t(regs.s0);
        if (hudCamera || at<int>(viewport + 0x1AC) != 480 || at<int>(viewport + 0x1B0) != 272)
            return;
        const float aspect = regs.f24;
        if (std::fabs(aspect - at<float>(viewport + 0x134)) > 0.001f)
            return;
        sceneVcount = sceDisplayGetVcount();
        RefreshAspect();
        const float widening = Widening();
        regs.f24 = aspect * widening;
        float scale = fovFactor;
        if (Cutscene())
            scale = widening < 1.0f && (cutsceneBorders & 1) ? 1.0f / widening : 1.0f;
        if (scale != 1.0f)
        {
            constexpr float radians = 0.01745329251994329577f;
            const float tangent = std::tan(float(regs.f12) * (radians * 0.5f)) * scale;
            regs.f12 = std::min(std::atan(tangent) * (2.0f / radians), 170.0f);
        }
#ifdef WFP_CONSOLE_DEBUG
        if (viewport == debug::viewport && !Cutscene())
        {
            debug::fov = regs.f12;
            auto pose = portable_view::flight();
            if (pose && pose->fov >= 1 && pose->fov <= 120)
                regs.f12 = pose->fov;
        }
#endif
    });
}

void InstallCamera()
{
#ifdef WFP_CONSOLE_DEBUG
    if (!debug::install())
    {
        PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
        return;
    }
#else
    if (!dualAnalog)
        return;
#endif
    injector::MakeCALL(pattern.get_first("?? ?? ?? ?? 01 00 05 34 AA 3F 04 3C", 0), ReadPad);
    if (!dualAnalog)
        return;
    cameraHook = safetymips::create_inline(pattern.get_first("C0 FF BD 27 00 00 85 8C 2C 00 B0 AF", 0), UpdateCamera);
    cameraUpdate.fun = cameraHook.original<decltype(cameraUpdate.fun)>();
}
} // namespace mcdub
