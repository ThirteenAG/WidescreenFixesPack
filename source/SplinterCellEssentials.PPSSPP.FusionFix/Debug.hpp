#pragma once
#include "Shared/Console/Debug/PortableView.hpp"
#include <pspctrl.h>
#include <cmath>

namespace essentials::debug {
namespace host = portable_view;
using host::Vector;
inline uintptr_t farMove;
inline injector::hook_back<int(SceCtrlData*, int)> readPad;
inline int poll(SceCtrlData* data, int count) {
    const int n = readPad.fun(data, count);
    if (host::sample() && n > 0) {
        data->Buttons = 0;
        data->Lx = data->Ly = data->Rsrv[0] = data->Rsrv[1] = 128;
    }
    return n;
}
inline bool install() {
    const auto call = sites::Unique("E0 FF BD 27 14 00 B1 AF ? ? 11 3C 10 00 B0 AF 25 80 80 00 ? ? 31 26 25 20 20 02 18 00 BF AF ? ? ? ? 01 00 05 34", 32);
    farMove = sites::Unique("30 FB BD 27 98 04 B4 E7 00 00 D4 C4 9C 04 B6 E7 04 00 D6 C4 A0 04 B8 E7 08 00 D8 C4 A4 04 BA E7");
    if (!call || !farMove || injector::ReadMemory<unsigned>(call) >> 26 != 3) return false;
    host::setup("Splinter Cell Essentials", emu_debug::Lens);
    readPad.fun = injector::MakeCALL(call, poll).get();
    return true;
}

inline bool valid(uintptr_t p) { return p >= 0x08800000 && p < 0x09FFF000 && !(p & 3); }
// The engine passes its temporary vectors on the extended PSP thread stack.
inline bool argument(uintptr_t p) { return p >= 0x08800000 && p <= 0x0DCFFFF0 && !(p & 3); }
inline uintptr_t ptr(uintptr_t p, unsigned offset) {
    return valid(p) ? injector::ReadMemory<uintptr_t>(p + offset) : 0;
}
struct alignas(16) Location { Vector xyz; float w; };
struct Rotation { int pitch, yaw, roll; };
inline Location eye;
inline Rotation angles;
// Unreal uses a left-handed basis and 65536 rotator units per turn.
constexpr float scale = 64, radians = 6.28318530718f / 65536;
inline Vector position(Vector p) { return {p.x / scale, -p.y / scale, p.z / scale}; }
inline Location native(Vector p, float w) { return {{p.x * scale, -p.y * scale, p.z * scale}, w}; }
inline void view(SafetyMipsContext& regs, bool device) {
    if (!farMove) return;
    const auto pawn = ptr(ptr(regs.a1, 0x34), 0x5F0);
    const auto level = ptr(pawn, 240);
    const auto table = ptr(level, 0);
    // ULevel::Tick freezes time while the first actor (LevelInfo) has a pauser.
    const auto info = ptr(ptr(level, 44), 0);
    if (!valid(info) || ptr(info, 1480) || device || !valid(pawn) || ptr(table, 284) != farMove || !argument(regs.a3) || !argument(regs.t0)) {
        host::track(0);
        return;
    }
    host::track(pawn);
    host::commands([=](const emu_debug::Command& cmd) {
        if (cmd.id != emu_debug::Move || !emu_debug::pointValid(cmd.point)) return;
        auto dst = native(cmd.point, 1);
        const auto self = level + injector::ReadMemory<int16_t>(table + 280);
        injector::cstd<int(uintptr_t, uintptr_t, Location*, int, int, int, int)>::call(
            farMove, self, pawn, &dst, 0, 0, 0, 0);
    });
    const auto& from = *reinterpret_cast<const Location*>(uintptr_t(regs.a3));
    const auto& rot = *reinterpret_cast<const Rotation*>(uintptr_t(regs.t0));
    const float pitch = rot.pitch * radians, yaw = rot.yaw * radians;
    const float cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
    const auto* pose = host::publish({position(from.xyz), {cp*cy,-cp*sy,sp}, {-sp*cy,sp*sy,cp},
        {-sy,-cy,0}, regs.f12}, position(*reinterpret_cast<Vector*>(pawn + 432)), [](emu_debug::Guest&) {});
    if (!pose) return;
    const auto f = pose->forward;
    eye = native(pose->position, from.w);
    angles = {int(std::asin(std::clamp(f.z, -1.f, 1.f))/radians), int(std::atan2(-f.y,f.x)/radians), 0};
    regs.a3 = uintptr_t(&eye);
    regs.t0 = uintptr_t(&angles);
    if (pose->fov >= 1 && pose->fov <= 120) regs.f12 = pose->fov;
}
}


