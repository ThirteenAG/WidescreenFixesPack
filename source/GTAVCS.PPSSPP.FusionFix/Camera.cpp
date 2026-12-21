#include "Game.hpp"
#include "Shared/Console/Debug/Config.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif
#include "Shared/Console/VehicleCameraHold.hpp"
#include "Shared/Console/Cutscene.hpp"
#include "Shared/Console/ScriptSlotZero.hpp"
namespace vcsws {
namespace {
injector::hook_back<void(void*,int,float,float)> cameraSize;
constexpr console::CutsceneFrame cinematic{16.0f / 9.0f};
console::CutsceneBorderAnimation borders;
bool CutsceneActive() {
    return *reinterpret_cast<const uint8_t*>(Address<0x8BC7E30>() + 0x804) != 0;
}
void CameraSize(void* camera, int flags, float viewWindow, float aspect) {
    if (autoAspect) Drawing::settings.aspect=console::portable::Aspect();
    cameraSize.fun(camera,flags,viewWindow,Drawing::settings.aspect);
}
void SetFov(float degrees) {
    const bool cutscene = CutsceneActive();
    const float aspect = cutscene ? cinematic.fovAspect(Drawing::settings.aspect) : Drawing::settings.aspect;
    const float wide = console::horizontal_fov(degrees, cinematic.aspect, aspect);
    const float factor = cutscene ? 1.0f : settings.fov;
    // The factor stops at a 150-degree horizontal FOV, past which the perspective collapses on wide screens
    const float high = wide > 150.0f ? (wide < 175.0f ? wide : 175.0f) : 150.0f;
    float used = console::bounded(wide * factor, 1.0f, high, 70.0f);
#ifdef WFP_CONSOLE_DEBUG
    if (!cutscene) used = emu_debug::lens(used);
#endif
    *reinterpret_cast<float*>(Address<0x8BADB10>()) = used;
    SetSpriteScale(degrees, used);
}
void DrawCutsceneBorders(void*) {
    const auto camera = Address<0x8BC7E30>();
    const auto now = injector::cstd<uint32_t()>::call(Address<0x8905378>());
    const bool dark = *reinterpret_cast<const float*>(camera + 2644) >= 255.0f;
    borders.tick(now, CutsceneActive(), settings.cutsceneBorders != 0, dark);
    Drawing::Scope scope(Anchor::None);
    Drawing::TextureScope texture(false);
    const console::portable::StoryColor black{0,0,0,255};
    borders.draw(cinematic.window(Drawing::settings.aspect, 480, 272), 480, 272,
        [&](const console::Rect& rect) { Drawing::solidHook.call<void>(&rect, &black, true); }, settings.cutsceneBorders);
}
SafetyMipsMid littleWillie;
SafetyMipsMid followCarSwing;
console::VehicleCameraHold cameraHold;
}
void InstallCamera() {
#ifdef WFP_CONSOLE_DEBUG
    debug::start();
#endif

    cameraSize.fun=injector::MakeCALL(Address<0x8934C58>(),CameraSize).get();
    injector::MakeCALL(Address<0x8A23E98>(),SetFov);
    // Run the transition after pickup text every frame, including its exit.
    // Other callers (such as credits) retain the native border routine.
    injector::MakeNOP(Address<0x89362D4>());
    injector::MakeCALL(Address<0x89362DC>(), DrawCutsceneBorders);
    littleWillie=safetymips::create_mid(Address<0x8A29130>(),[](SafetyMipsContext& regs) {
        uintptr_t camera=regs.s1;
        auto* distance=reinterpret_cast<float*>(camera+1944);
        uintptr_t vehicle=*reinterpret_cast<uintptr_t*>(camera+1984);
        if (vehicle && *distance==1.0f && *reinterpret_cast<int16_t*>(vehicle+86)==0xAD) *distance=2.0f;
    });
    // CCam::Process_FollowCar_SA: f12 is this frame's right stick turn, f13 the turn that swings
    // the camera back behind the vehicle. While held, the stick's direction stays.
    followCarSwing=safetymips::create_mid(Address<0x89A0E58>(),[](SafetyMipsContext& regs) {
        if (!settings.holdVehicleCamera)
        {
            cameraHold.Clear();
            return;
        }
        const uint32_t now = *reinterpret_cast<const uint32_t*>(Address<0x8BB3B4C>());
        if (cameraHold.Update(now, float(regs.f12) != 0.0f, 2000))
            regs.f13 = 0.0f;
    });
    injector::MakeNOP(Address<0x8ad4ef4>()); // Garage removal must not discard the saved vehicle.
    console::slot_zero::PatchPortable<4>(pattern.text_addr, pattern.text_size); // Script handles in slot 0 are valid.
}
}
