#pragma once
#include "Shared/Console/PatchNotice.hpp"
#include <cmath>

namespace ctw::debug
{
    struct Point { int x, y, z; };
    inline uintptr_t owner, relocate, cycle, setClock, checkCheat, cheatSite;
    inline SafetyMipsInline decode;
    inline injector::hook_back<int(uintptr_t, int)> process;
    inline float overrideScale;

    // cCheats::CheckForCheat interprets the last eight button presses as nibbles.
    // Use its normal dispatch, including notifications and cheat statistics.
    inline constexpr uint32_t codes[]{
        0xAA911229, 0xAA922119, 0x9BBCC9AA, 0xAA9CCBB9,
        0x97286925, 0x97186915, 0x97C869C5, 0x97B869B5, 0xA9BC1278
    };
    inline constexpr uint32_t skies[]{
        0x786512A9, 0x78652BA9, 0x7865BCA9, 0x7865C1A9, 0x78651B9A, 0x78652C9A, 0x7865C29A
    };
    inline void cheat(uintptr_t history, uint32_t code)
    {
        at<uint32_t>(history) = code;
        injector::cstd<void(uintptr_t, int)>::call(checkCheat, history, 0);
        at<uint32_t>(history) = 0;
    }
    inline void timeOfDay(float hours)
    {
        if (hours >= 0 && hours <= 24 && !at<uint8_t>(cycle + 11094))
        {
            int fixed = int(hours * 4096.f);
            injector::cstd<void(uintptr_t, int*, int)>::call(setClock, cycle, &fixed, 0);
        }
    }

    inline void move(Point point)
    {
        const auto vehicle = Vehicle();
        const auto entity = vehicle ? vehicle : owner;
        if (!Guest(entity, 60) || (entity & 3)) return;
        if (point.x < -3500*4096 || point.x >= 3500*4096 ||
            point.y < -2500*4096 || point.y >= 2500*4096) return;
        // Entity position virtual updates the spatial grid and derived class state.
        const auto table = at<uintptr_t>(entity + 4);
        if (!Guest(table, 88) || (table & 3)) return;
        const auto method = at<uintptr_t>(table + 84);
        const auto self = entity + at<int16_t>(table + 80);
        if (!Guest(self, 60) || (method & 3) || method < pattern.text_addr ||
            method - pattern.text_addr >= pattern.text_size || (!vehicle && method != relocate)) return;
        injector::cstd<void(uintptr_t, Point*)>::call(method, self, &point);
    }

    inline uintptr_t resolve()
    {
        const console::NativeImage image{pattern.text_addr, reinterpret_cast<const uint8_t*>(pattern.text_addr),
            pattern.text_size, gameGP};
        const auto match = [&](const uint32_t* words, const uint8_t* masks, uint8_t count, uint8_t anchor)
        {
            return console::findUnique(image, {0, 0, words, masks, count, anchor, 0, 0, 0, console::AddressKind::Code});
        };
        static constexpr uint32_t pad[]{0x27BDFFE0, 0x90850138, 0xAFB00010, 0xAFB10014,
            0xAFB20018, 0xAFBF001C, 0x10A00013, 0x00808025};
        static constexpr uint8_t exact[10]{};
        static constexpr uint32_t position[]{0x27BDFFF0, 0xAFB00000, 0xAFBF0004, 0x0C000000,
            0x00808025, 0x8E040ED8, 0x34050010, 0x00042303, 0x00A42023};
        static constexpr uint8_t call[10]{0, 0, 0, 2};
        static constexpr uint32_t clock[]{0x27BDFF90, 0xAFB0005C, 0xAFA0000C, 0x00808025,
            0x8CA40000, 0x0080202A, 0x308700FF, 0x30C600FF, 0x3C040002, 0xAFBF0060};
        static constexpr uint32_t weather[]{0x27BDFFF0, 0x00802825, 0x3C040000, 0x34060001,
            0xAFBF0000, 0x0C000000, 0x24840000, 0x8FBF0000, 0x03E00008, 0x27BD0010};
        static constexpr uint8_t weatherMask[]{0, 0, 1, 0, 0, 2, 1, 0, 0, 0};
        static constexpr uint32_t dispatch[]{0x27BDFFF0, 0x3C060000, 0x24C60000, 0x90C6006D,
            0xAFB00000, 0xAFBF0004, 0x14C0000B, 0x00A08025, 0x00102880, 0x00852821};
        static constexpr uint8_t dispatchMask[10]{0, 1, 1};
        static constexpr uint32_t tick[]{0x3C040000, 0xAFB600E4, 0x00002825, 0x0C000000,
            0x24840000, 0x9284006D, 0x10800031, 0, 0x8FB300E4};
        static constexpr uint8_t tickMask[9]{1, 0, 0, 2, 1};
        relocate = match(position, call, 9, 20);
        setClock = match(clock, exact, 10, 24);
        cycle = Absolute(match(weather, weatherMask, 10, 12), 8, 24);
        checkCheat = match(dispatch, dispatchMask, 10, 12);
        cheatSite = match(tick, tickMask, 9, 20);
        if (!relocate || !setClock || !Guest(cycle, 11100) || !checkCheat || !cheatSite) return 0;
        return match(pad, exact, 8, 4);
    }
}
#include "Shared/Console/Debug/PortableView.hpp"
namespace ctw::debug
{
    namespace host = portable_view;
    inline bool blocked() { return host::blocked(); }
    inline emu_debug::Vector world(Point p) { return {p.x/4096.f, p.y/4096.f, p.z/4096.f}; }
    inline Point fixed(emu_debug::Vector p) { return {int(p.x*4096), int(p.y*4096), int(p.z*4096)}; }

    inline int update(uintptr_t pad)
    {
        const int result = decode.call<int>(pad);
        if (pad != Address<0x08D57280>()) return result;
        owner = GameplayApp() ? Player() : 0;
        host::track(owner);
        if (!host::sample()) return result;
        std::memset(reinterpret_cast<void*>(pad), 0, 14);
        std::memset(reinterpret_cast<void*>(pad + 18), 0, 12);
        std::memset(reinterpret_cast<void*>(pad + 30), 255, 12);
        std::memset(reinterpret_cast<void*>(pad + 42), 0, 14);
        std::memset(reinterpret_cast<void*>(pad + 248), 0, 56);
        at<int>(pad + 60) = at<int>(pad + 64) = 0;
        return 0;
    }

    inline int tick(uintptr_t history, int index)
    {
        if (!index && blocked()) at<unsigned>(history) = 0;
        const int result = process.fun(history, index);
        if (index || !GameplayApp() || !owner || Player() != owner || at<unsigned>(Address<0x08B5B238>())) return result;
        host::commands([&](const emu_debug::Command& c)
        {
            if (c.id == emu_debug::Move && emu_debug::pointValid(c.point)) move(fixed(c.point));
            else if (c.id == emu_debug::SetTime) timeOfDay(c.value);
            else if (c.id == 20 && c.value >= 0 && c.value <= 6) cheat(history, skies[int(c.value)]);
            else if (c.id < 9) cheat(history, codes[c.id]);
            else if (c.id == 21 && c.value >= .5f && c.value <= 2.f) overrideScale = c.value;
            else if (c.id == 22) overrideScale = 0;
        });
        return result;
    }

    inline void install()
    {
        auto site = resolve();
        if (!site)
        {
            PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
            return;
        }
        host::setup("Chinatown Wars", emu_debug::Time | emu_debug::Lens);
        auto& weather = host::row(20, emu_debug::Choice, "World", "Weather", "Uses a native cheat, recorded by the game.");
        for (auto sky : {"Sunny", "Extra sunny", "Cloudy", "Rain", "Heavy rain", "Hurricane", "Fog"})
            host::label(weather.choices[weather.count++], sky);
        auto& scale = host::row(21, emu_debug::Slider, "World", "View scale");
        scale.minimum = .5f;
        scale.maximum = 2.f;
        scale.step = .05f;
        host::row(22, emu_debug::Button, "World", "Reset view scale");
        unsigned id = 0;
        for (auto name : {"Restore health", "Restore armour", "Lower wanted level", "Raise wanted level",
                          "Weapon set 1", "Weapon set 2", "Weapon set 3", "Weapon set 4", "Explosive Desert Eagle"})
        {
            host::row(id, id == 8 ? emu_debug::Toggle : emu_debug::Button, "Player cheats", name,
                      "The game records cheat use.");
            ++id;
        }
        process.fun = injector::MakeCALL(cheatSite + 12, tick).get();
        decode = safetymips::create_inline(site, update);
    }

    struct View
    {
        uintptr_t address{};
        Point original{};
        int16_t pitch{}, yaw{};

        explicit View(uintptr_t camera)
        {
            if (!GameplayApp() || !owner || owner != Player() || at<uintptr_t>(owner + 0xE28) != camera) return;
            const auto vehicle = Vehicle();
            auto entity = vehicle ? vehicle : owner;
            if (!Guest(entity, 60) || (entity & 3)) return;
            auto& pos = at<Point>(camera + 0x100);
            pitch = at<int16_t>(camera + 0x12C);
            yaw = at<int16_t>(camera + 0x130);
            constexpr float turn = 65536.f / 6.283185307f;
            float a = yaw / turn, b = pitch / turn;
            float s = std::sin(a), c = std::cos(a), u = std::sin(b), v = std::cos(b);
            auto& sine = at<int>(camera + 80);
            auto& cosine = at<int>(camera + 84);
            const float fov = std::atan2(float(sine), float(cosine)) * 114.59156f;
            const auto* pose = host::publish({world(pos), {s*v,c*v,u}, {-s*u,-c*u,v}, {c,-s,0}, fov},
                world(at<Point>(entity + 0x30)), [](emu_debug::Guest& g)
                {
                    g.hours = at<int>(cycle + 11012) / 4096.f;
                    g.rows[0].value = float(at<int>(cycle + 11024));
                    g.rows[1].value = overrideScale ? overrideScale : fovFactor;
                    g.rows[11].value = float(at<uint8_t>(owner + 301) != 0);
                });
            if (!pose) return;
            original = pos;
            address = camera;
            auto f = pose->forward;
            pos = fixed(pose->position);
            at<int16_t>(camera + 0x12C) = int16_t(std::lround(std::atan2(f.z, std::sqrt(f.x*f.x + f.y*f.y)) * turn));
            at<int16_t>(camera + 0x130) = int16_t(std::lround(std::atan2(f.x, f.y) * turn));
            if (pose->fov >= 1 && pose->fov <= 120 && pose->fov != fov)
            {
                sine = int(4096 * std::sin(pose->fov / 114.59156f));
                cosine = int(4096 * std::cos(pose->fov / 114.59156f));
            }
        }
        ~View()
        {
            if (!address) return;
            at<Point>(address + 0x100) = original;
            at<int16_t>(address + 0x12C) = pitch;
            at<int16_t>(address + 0x130) = yaw;
        }
    };
}
