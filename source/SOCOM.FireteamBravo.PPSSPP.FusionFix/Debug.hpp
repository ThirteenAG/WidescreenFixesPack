#pragma once
namespace BravoDebug {
namespace host = portable_view;
inline uintptr_t moveActor;
inline injector::hook_back<int(uintptr_t, const host::Matrix*)> submit;

inline uintptr_t actor() {
    if (!Geometry::Gameplay()) return 0;
    const auto unit = host::pointer(*Geometry::manager, 216);
    if (!host::valid(unit) || host::pointer(host::pointer(unit, 372), 124) != moveActor) return 0;
    return unit;
}

inline int view(uintptr_t camera, const host::Matrix* source) {
    const auto unit = actor();
    if (!unit || camera != *Geometry::sceneCamera) {
        host::track(0);
        return submit.fun(camera, source);
    }
    host::track(unit);
    const auto angle = *reinterpret_cast<float*>(camera + 416);
    const auto* pose = host::publish(host::unpack(*source, angle * 114.59156f * Geometry::fovFactor),
        host::zUp(*reinterpret_cast<const host::Vector*>(unit + 24)), [](emu_debug::Guest&) {});
    if (!pose) return submit.fun(camera, source);
    auto shown = *source;
    host::pack(shown, *pose);
    return submit.fun(camera, &shown);
}

inline bool sample(Input* input) {
    if (host::subject && actor() != host::subject) host::track(0);
    const bool block = host::sample();
    host::commands([](const emu_debug::Command& c) {
        const auto unit = actor();
        if (!unit || unit != host::subject || c.id != emu_debug::Move || !emu_debug::pointValid(c.point)) return;
        const auto table = host::pointer(unit, 372);
        const auto self = unit + *reinterpret_cast<int16_t*>(table + 120);
        alignas(16) host::Axis dst{host::yUp(c.point), 1};
        injector::cstd<int(uintptr_t, host::Vector*, void*)>::call(moveActor, self, &dst.xyz, nullptr);
    });
    if (block && input) {
        input->pad.Buttons = input->changed = 0;
        input->pad.Lx = input->pad.Ly = input->pad.Rsrv[0] = input->pad.Rsrv[1] = 128;
        std::memset(input->flags, 0, sizeof(input->flags));
        input->cameraX = input->cameraY = input->leftX = input->leftY = 0;
    }
    return block;
}

inline bool install(const char* name) {
    const char* upload = "30 00 83 D8 00 00 20 FA 10 00 21 FA 20 00 22 FA 30 00 23 FA CC 00 04 8E ? ? ? ? 25 28 20 02 D8 00 04 8E 0A 00 80 50 DC 01 04 82 7C 01 04 8E";
    const char* setter = "D0 FF BD 27 24 00 B1 AF 28 00 B2 AF 25 90 80 00 25 88 A0 00 20 00 B0 AF 2C 00 BF AF 0B 00 A0 10 25 80 C0 00 04 00 2C C6";
    const auto call = pattern.get_first(upload, 24);
    moveActor = pattern.get_first(setter, 0);
    if (!call || !moveActor || pattern.get(1, upload, 0) || pattern.get(1, setter, 0) ||
        (*reinterpret_cast<unsigned*>(call) >> 26) != 3) return false;
    host::setup(name, emu_debug::Lens);
    submit.fun = injector::MakeCALL(call, view).get();
    return true;
}
}
