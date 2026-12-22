module;

#include <stdafx.h>

export module MotionMath;

// Vectors and rotations of character joints: a joint's rotation in the character's space is its parent's times its own

export namespace MotionMath
{
    struct Vec
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        Vec operator+(const Vec& o) const { return { x + o.x, y + o.y, z + o.z }; }
        Vec operator-(const Vec& o) const { return { x - o.x, y - o.y, z - o.z }; }
        Vec operator*(float s) const { return { x * s, y * s, z * s }; }
        float Dot(const Vec& o) const { return x * o.x + y * o.y + z * o.z; }
        Vec Cross(const Vec& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
        float Length() const { return std::sqrt(Dot(*this)); }
        Vec Unit() const { float l = Length(); return l > 1e-6f ? *this * (1.0f / l) : Vec{}; }
    };

    struct Quat
    {
        float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
        bool operator==(const Quat&) const = default;
        Quat operator*(const Quat& o) const
        {
            return { w * o.x + x * o.w + y * o.z - z * o.y, w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w, w * o.w - x * o.x - y * o.y - z * o.z };
        }
        float Dot(const Quat& o) const { return x * o.x + y * o.y + z * o.z + w * o.w; }
        Quat Inverse() const { return { -x, -y, -z, w }; }
        Quat Unit() const
        {
            float l = std::sqrt(Dot(*this));
            return l > 1e-6f ? Quat{ x / l, y / l, z / l, w / l } : Quat{};
        }
        Quat Towards(const Quat& o, float t) const
        {
            float s = Dot(o) < 0.0f ? -t : t, r = 1.0f - t;
            return Quat{ x * r + o.x * s, y * r + o.y * s, z * r + o.z * s, w * r + o.w * s }.Unit();
        }
        Vec Rotate(const Vec& v) const
        {
            Vec u{ x, y, z }, t = u.Cross(v) * 2.0f;
            return v + t * w + u.Cross(t);
        }
    };

    // The shortest rotation from one direction to another
    Quat Arc(const Vec& from, const Vec& to)
    {
        const Vec c = from.Cross(to);
        const float d = from.Dot(to);
        if (d < -0.9999f)
        {
            const Vec axis = from.Cross(std::fabs(from.x) < 0.9f ? Vec{ 1.0f, 0.0f, 0.0f } : Vec{ 0.0f, 1.0f, 0.0f }).Unit();
            return { axis.x, axis.y, axis.z, 0.0f };
        }
        return Quat{ c.x, c.y, c.z, 1.0f + d }.Unit();
    }
}
