#pragma once
namespace BravoDebug {
namespace host = portable_view;
using host::Vector;
using host::Matrix;
inline injector::hook_back<int(uintptr_t, float)> update;
inline uintptr_t inverse, relocate;
inline float lens;

// The default view looks along positive Z in a Y-up world.

inline int view(uintptr_t mux, float dt) {
    const int result = update.fun(mux, dt);
    if (host::pointer(mux, 204) != Cinematics::multiplexor) return result;
    const auto camera = host::pointer(mux, 208);
    const auto actor = host::pointer(camera, 216);
    const auto movement = host::pointer(actor, 668);
    if (host::pointer(mux, 240) != 0 || host::pointer(mux, 244) != 0xFFFFFFFFu ||
        !host::valid(actor) || host::pointer(movement, 1168) != actor) {
        host::track(0);
        return result;
    }
    host::track(actor);
    host::commands([=](const emu_debug::Command& c) {
        // The movement owner sets both the live actor and physics transform,
        // zeroes velocity and refreshes the ground contact. Keep current yaw.
        if (c.id != emu_debug::Move || !emu_debug::pointValid(c.point)) return;
        auto point = host::yUp(c.point);
        injector::cstd<int(uintptr_t, Vector*, float)>::call(relocate, movement, &point,
            *reinterpret_cast<float*>(actor + 52));
    });
    auto& world = *reinterpret_cast<Matrix*>(mux + 128);
    const auto* pose = host::publish({host::zUp(world.position.xyz), host::zUp(world.depth.xyz),
        host::zUp(world.up.xyz), host::zUp(world.right.xyz), lens},
        host::zUp(*reinterpret_cast<Vector*>(actor + 40)), [](emu_debug::Guest&) {});
    if (pose) {
        world.right.xyz = host::yUp(pose->right);
        world.up.xyz = host::yUp(pose->up);
        world.depth.xyz = host::yUp(pose->forward);
        world.position.xyz = host::yUp(pose->position);
        injector::cstd<void(const Matrix*, uintptr_t)>::call(inverse, &world, mux);
    }
    return result;
}
inline bool install() {
    const char* scene = "B4 00 14 26 0C 00 40 16 00 00 00 00 ? ? ? ? 06 A3 00 46 80 00 04 8E 06 A3 00 46 5C 01 05 8E CC 00 86 8C 20 00 C6 24";
    const char* matrix = "20 00 82 F8 30 00 83 F8 10 00 B1 27 ? ? ? ? 25 28 20 02 00 00 20 DA 10 00 21 DA 20 00 22 DA 30 00 23 DA 00 00 00 FA";
    const char* setter = "B0 FF BD 27 3C 00 B0 AF 90 04 86 8C 25 80 80 00 25 20 A0 00 94 02 C5 8C 34 00 B4 E7 38 00 B6 E7 40 00 B1 AF 44 00 BF AF 03 00 A0 10 06 65 00 46";
    for (auto site : {scene, matrix, setter})
        if (!pattern.get_first(site, 0) || pattern.get(1, site, 0)) return false;
    const auto call = pattern.get_first(scene, 12);
    const auto op = injector::ReadMemory<unsigned>(pattern.get_first(matrix, 12));
    if (op >> 26 != 3 || injector::ReadMemory<unsigned>(call) >> 26 != 3) return false;
    inverse = (op & 0x03FFFFFF) << 2;
    relocate = pattern.get_first(setter, 0);
    if (!host::valid(inverse)) return false;
    host::setup("SOCOM Fireteam Bravo 3", emu_debug::Lens);
    update.fun = injector::MakeCALL(call, view).get();
    return true;
}
}
