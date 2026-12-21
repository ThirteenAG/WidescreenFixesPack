#pragma once
#include "PortableView.hpp"

namespace portable_view
{
struct Axis { Vector xyz; float w; };
struct alignas(16) Matrix { Axis right, up, depth, position; };
static_assert(sizeof(Matrix) == 64);

inline Vector zUp(Vector v) { return {v.x, -v.z, v.y}; }
inline Vector yUp(Vector v) { return {v.x, v.z, -v.y}; }
inline Vector negate(Vector v) { return {-v.x, -v.y, -v.z}; }
inline Pose unpack(const Matrix& m, float fov, bool positiveZ = false)
{
    return {zUp(m.position.xyz), zUp(positiveZ ? m.depth.xyz : negate(m.depth.xyz)),
            zUp(m.up.xyz), zUp(m.right.xyz), fov};
}
inline void pack(Matrix& m, const Pose& pose, bool positiveZ = false)
{
    m.right.xyz = yUp(pose.right);
    m.up.xyz = yUp(pose.up);
    m.depth.xyz = yUp(positiveZ ? pose.forward : negate(pose.forward));
    m.position.xyz = yUp(pose.position);
}
inline bool valid(uintptr_t p) { return p >= 0x08800000 && p < 0x0DCFF000 && !(p & 3); }
inline uintptr_t pointer(uintptr_t p, unsigned offset)
{
    return valid(p) ? *reinterpret_cast<const uintptr_t*>(p + offset) : 0;
}
}
