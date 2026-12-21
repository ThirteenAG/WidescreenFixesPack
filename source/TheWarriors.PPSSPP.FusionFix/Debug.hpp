#pragma once
namespace Debug
{
    namespace host = portable_view;
    using emu_debug::Vector;
    using emu_debug::Pose;
    inline uintptr_t cameraPtr, manager, resolve, teleport, frustum, god, health, rage, rate, timer;
    inline SafetyMipsInline render;
    inline float initial;
    struct alignas(16) Transform
    {
        Vector position;
        float w;
        Vector axis;
        float scalar;
    };
    static_assert(sizeof(Transform) == 32);

    // The local axes of a Warriors camera are right, forward and up.
    inline Pose unpack(const Transform& t)
    {
        const auto [x, y, z] = t.axis;
        const float w = t.scalar;
        return {t.position,
            {2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w)},
            {2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y)},
            {1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w)}, 0};
    }

    inline void pack(Transform& t, const Pose& pose)
    {
        const auto r = pose.right, f = pose.forward, u = pose.up;
        const float trace = r.x + f.y + u.z;
        // Choose the largest component to keep the conversion stable near half turns.
        float x, y, z, w;
        if (trace > 0)
        {
            w = 1 + trace; x = f.z-u.y; y = u.x-r.z; z = r.y-f.x;
        }
        else if (r.x >= f.y && r.x >= u.z)
        {
            x = 1+r.x-f.y-u.z; y = r.y+f.x; z = r.z+u.x; w = f.z-u.y;
        }
        else if (f.y >= u.z)
        {
            x = r.y+f.x; y = 1-r.x+f.y-u.z; z = f.z+u.y; w = u.x-r.z;
        }
        else
        {
            x = r.z+u.x; y = f.z+u.y; z = 1-r.x-f.y+u.z; w = r.y-f.x;
        }
        const float inv = 1.f / std::sqrt(x*x+y*y+z*z+w*w);
        t.position = pose.position;
        t.axis = {x*inv, y*inv, z*inv};
        t.scalar = w*inv;
    }
    template<class T> T& at(uintptr_t p) { return *reinterpret_cast<T*>(p); }
    inline bool valid(uintptr_t p) { return p >= 0x08800000 && p < 0x0DD00000 && !(p & 3); }
    inline uintptr_t actor()
    {
        auto game = at<uintptr_t>(manager);
        if (!valid(game) || at<int16_t>(game + 544) != 1) return 0;
        auto handle = game + 548;
        return injector::cstd<uintptr_t(uintptr_t)>::call(resolve, handle);
    }
    inline void apply(const emu_debug::Command& c)
    {
        if (actor() != host::subject) return;
        int handle = at<int>(at<uintptr_t>(manager) + 548);
        if (c.id == emu_debug::Move && emu_debug::pointValid(c.point))
        {
            alignas(16) float dst[]{c.point.x, c.point.y, c.point.z, 1};
            injector::cstd<void(int, float*, int)>::call(teleport, handle, dst, -1);
        }
        else if (c.id == emu_debug::SetSpeed && c.value >= .25f && c.value <= 4 && valid(at<uintptr_t>(timer)))
            injector::cstd<void(float)>::call(rate, c.value);
        else if (c.id == 0)
            injector::cstd<void(int, int)>::call(god, handle, c.value != 0);
        else if (c.id == 1 || c.id == 2)
            injector::cstd<void(int, float)>::call(c.id == 1 ? health : rage, handle, c.id == 1 ? 100.f : 1.f);
        else if (c.id == 3 && c.value >= .5f && c.value <= 2.f)
            Display::fovFactor = c.value;
        else if (c.id == 4)
            Display::fovFactor = initial;
    }

    inline bool sample(uintptr_t object, int index)
    {
        if (index || !object) return false;
        const auto camera = at<uintptr_t>(cameraPtr);
        if (host::subject && (!valid(camera) || at<uintptr_t>(camera) == Display::sceneCamera || actor() != host::subject))
            host::track(0);
        const bool block = host::sample();
        host::commands(apply);
        if (!block) return false;
        std::memset(reinterpret_cast<void*>(object), 0, 24);
        at<unsigned>(object + 24) = 0x80808080;
        std::memset(reinterpret_cast<void*>(object + 28), 0, 16);
        std::memset(reinterpret_cast<void*>(object + 52), 0, 12);
        return true;
    }

    inline int draw()
    {
        const auto camera = at<uintptr_t>(cameraPtr);
        const auto entity = actor();
        if (!valid(camera) || !valid(entity) || at<uintptr_t>(camera) == Display::sceneCamera)
        {
            host::track(0);
            return render.call<int>();
        }
        auto table = at<uintptr_t>(entity);
        if (!valid(table) || !valid(at<uintptr_t>(table + 84))) return render.call<int>();
        host::track(entity);
        Transform current{};
        injector::cstd<void(Transform*, uintptr_t)>::call(at<uintptr_t>(table + 84), &current, entity);
        auto& transform = at<Transform>(camera + 16);
        const auto* pose = host::publish(unpack(transform), current.position, [&](emu_debug::Guest& g)
        {
            auto clock = at<uintptr_t>(timer);
            g.speed = valid(clock) ? at<float>(clock + 72) : 1.f;
            g.rows[0].value = float((at<unsigned>(entity + 208) & 16) != 0);
            g.rows[3].value = Display::fovFactor;
        });
        if (!pose) return render.call<int>();

        // The visibility pass consumes the same planes as the renderer.
        alignas(16) static unsigned char snapshot[368];
        auto* bytes = reinterpret_cast<void*>(camera + 16);
        std::memcpy(snapshot, bytes, sizeof(snapshot));
        pack(transform, *pose);
        injector::cstd<void(uintptr_t, int, int)>::call(frustum, camera, 0, 0);
        int result = render.call<int>();
        std::memcpy(bytes, snapshot, sizeof(snapshot));
        return result;
    }

    inline bool install()
    {
        constexpr const char* sites[]{
            "F0 FF BD 27 00 00 B0 AF 0C 00 BF AF 08 00 B2 AF ? ? ? ? 04 00 B1 AF 07 00 40 14 21 80 40 00",
            "20 FF BD 27 D4 00 B5 AF 10 00 95 24 0B A8 A5 00 D0 00 B4 AF 21 A0 80 00",
            "F0 FF BD 27 00 00 BF AF ? ? 03 3C 80 20 04 00 ? ? 62 8C 21 10 44 00 24 02 42 24",
            "A0 FF BD 27 58 00 B2 AF ? ? ? ? 21 90 C0 00 54 00 B1 AF 21 88 A0 00 5C 00 BF AF 50 00 B0 AF ? ? 47 8C 08 00 E0 10",
            "? ? 02 3C ? ? 44 8C FF FF A3 24 07 00 63 30 40 18 03 00 21 18 71 00 1C 00 62 94",
            "0B 00 C0 10 01 00 02 24 0E 00 22 12 00 00 00 00 D0 00 C2 8C D4 00 C3 8C FF FF 05 24 EF FF 04 24",
            "17 00 80 10 14 00 BF 8F 00 00 80 44 3C 00 14 46 00 00 00 00 16 00 00 45 C4 00 83 8C",
            "18 00 00 12 21 20 00 02 ? ? ? ? 00 00 00 00 21 18 40 00 01 00 64 30 42 10 02 00 16 00 60 04",
            "? ? 02 3C ? ? 43 8C 08 00 E0 03 48 00 6C E4 ? ? 02 3C 08 00 E0 03 ? ? 44 A4 F0 FF BD 27 00 00 BF AF"
        };
        for (auto site : sites)
            if (!Required(site) || pattern.get(1, site, 0)) return false;
        manager = Absolute(Required(sites[2]), 8, 16);
        auto call = Required(sites[2], 28);
        if ((at<unsigned>(call) >> 26) != 3) return false;
        resolve = injector::GetBranchDestination(call).as_int();
        teleport = Required(sites[3]);
        cameraPtr = Absolute(Required(sites[4]), 0, 4);
        god = Required(sites[5], -76);
        health = Required(sites[6], -76);
        rage = Required(sites[7], -76);
        rate = Required(sites[8]);
        timer = Absolute(rate, 0, 4);
        frustum = Required(sites[1]);
        host::setup("The Warriors", emu_debug::Speed);
        host::row(0, emu_debug::Toggle, "Player", "God mode");
        host::row(1, emu_debug::Button, "Player", "Restore health");
        host::row(2, emu_debug::Button, "Player", "Fill rage");
        auto& scale = host::row(3, emu_debug::Slider, "Camera", "View scale");
        scale.minimum = .5f;
        scale.maximum = 2.f;
        scale.step = .05f;
        host::row(4, emu_debug::Button, "Camera", "Reset view scale");
        initial = Display::fovFactor;
        render = safetymips::create_inline(Required(sites[0]), draw);
        return true;
    }
}
