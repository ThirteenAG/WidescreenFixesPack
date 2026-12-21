#pragma once
#include "Link.hpp"

extern "C" { inline emu_debug::Link WFPDebugLink{emu_debug::signature, emu_debug::version, sizeof(emu_debug::Link)}; }

namespace emu_debug
{
struct Axis { Vector v; Word pad; };
struct Matrix { Axis right, up, forward, position; };
static_assert(sizeof(Matrix) == 64);

inline Receiver receiver;
inline bool playing;
inline float gameFov;
inline uintptr_t hours, minutes, scale, weather;
inline float lens(float value)
{
    gameFov = value;
    const auto& host = receiver.current;
    return (host.flags & Flying) && host.view.fov >= 1 && host.view.fov <= 120 ? host.view.fov : value;
}

template<size_t N> void label(char (&out)[N], const char* text)
{
    size_t i = 0;
    for (; i + 1 < N && text[i]; ++i) out[i] = text[i];
    out[i] = 0;
}
inline constexpr const char* aliases[] = {
    "THUGSTOOLS", "PROFESSIONALTOOLS", "NUTTERTOOLS", "", "PRECIOUSPROTECTION", "ASPIRINE",
    "YOUWONTTAKEMEALIVE", "LEAVEMEALONE", "SKINCANCERFORME", "TOODAMNHOT", "ILIKESCOTLAND",
    "ILOVESCOTLAND", "PEASOUP", "GIVEUSATANK", "", "", "", "", "", "ONSPEED", "BOOOOORING"
};

inline void setup(const char* game, bool clock)
{
    auto& g = WFPDebugLink.guest;
    begin(WFPDebugLink.guestSequence);
    g.capabilities = Camera | Teleport | Weather | Lens | (scale ? Word(Speed) : 0u) |
        (clock && hours && minutes ? Word(Time) : 0u);
    g.count = 0;
    label(g.game, game);
    const auto button = [&](Word id, const char* name)
    {
        auto& row = g.rows[g.count++];
        row.id = id;
        label(row.section, "Player and world");
        label(row.name, name);
    };
    button(5, "Restore health");
    button(4, "Restore armour");
    button(0, "Weapon set 1");
    button(1, "Weapon set 2");
    button(2, "Weapon set 3");
    button(7, "Clear wanted level");
    button(6, "Raise wanted level");
    button(13, "Spawn tank");
    if (!scale)
    {
        button(19, "Faster game");
        button(20, "Slower game");
    }
    g.weather = -1;
    g.speed = 1;
    ++g.generation;
    finish(WFPDebugLink.guestSequence);
}

inline bool input(bool ready, Word elapsed, bool reset = false)
{
    auto& link = WFPDebugLink;
    if (reset || playing != ready)
    {
        begin(link.guestSequence);
        ++link.guest.generation;
        link.guest.havePlayer = 0;
        link.guest.frame = 0;
        finish(link.guestSequence);
        playing = ready;
    }
    receiver.sample(link, elapsed);
    return ready && (receiver.current.flags & Block);
}
inline void view(Matrix& m, uintptr_t actor)
{
    if (!playing) return;
    auto& link = WFPDebugLink;
    auto& g = link.guest;
    begin(link.guestSequence);
    g.havePlayer = actor != 0;
    if (actor) std::memcpy(&g.player, reinterpret_cast<const void*>(actor + 0x30), sizeof(Vector));
    g.view = {m.position.v, m.forward.v, m.up.v, m.right.v, gameFov};
    if (g.capabilities & Time)
        g.hours = *reinterpret_cast<const uint8_t*>(hours) + *reinterpret_cast<const uint8_t*>(minutes) / 60.f;
    if (scale) g.speed = *reinterpret_cast<const float*>(scale);
    if (weather)
    {
        const auto type = *reinterpret_cast<const uint16_t*>(weather);
        constexpr int indices[]{0, 2, 3, 4, 1};
        if (type < 5) g.weather = float(indices[type]);
    }
    ++g.frame;
    finish(link.guestSequence);
    const auto& h = receiver.current;
    if (!(h.flags & Flying) || !pointValid(h.view.position)) return;
    m.position.v = h.view.position;
    m.forward.v = h.view.forward;
    m.up.v = h.view.up;
    m.right.v = h.view.right;
}

template<class MoveActor, class Clock, class Cheat>
bool apply(const Command& c, uintptr_t actor, MoveActor move, Clock clock, Cheat cheat)
{
    if (!playing || !actor) return false;
    if (c.id == Move && pointValid(c.point))
    {
        alignas(16) float target[]{c.point.x, c.point.y, c.point.z, 0};
        return move(actor, target);
    }
    if (c.id == SetSpeed && scale && c.value >= .25f && c.value <= 4.f)
    {
        *reinterpret_cast<float*>(scale) = c.value;
        return true;
    }
    if (c.id == SetTime && c.value >= 0 && c.value <= 24)
    {
        const int total = int(c.value * 60) % 1440;
        clock(total / 60, total % 60);
        return true;
    }
    if (c.id == SetWeather && c.value >= 0 && c.value <= 4)
    {
        if (!cheat(8 + unsigned(c.value))) return false;
        begin(WFPDebugLink.guestSequence);
        WFPDebugLink.guest.weather = c.value;
        finish(WFPDebugLink.guestSequence);
        return true;
    }
    return c.id <= 20 && cheat(c.id);
}
}

