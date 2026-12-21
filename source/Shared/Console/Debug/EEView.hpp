#pragma once
#include "Link.hpp"

extern "C"
{
    inline emu_debug::Link WFPDebugLink{ emu_debug::signature, emu_debug::version, sizeof(emu_debug::Link) };
}

namespace ee_view
{
using namespace emu_debug;
inline Receiver receiver;
inline Word state, missed;
inline float factor;

inline bool blocked()
{
    return (receiver.current.flags & Block) != 0;
}

inline void sample(Word generation, Word elapsed)
{
    auto& link = WFPDebugLink;
    auto& g = link.guest;
    if (generation != state || (g.frame && (missed += elapsed) >= 500))
    {
        if (generation != state) factor = 0;
        state = generation;
        receiver = {};
        begin(link.guestSequence);
        ++g.generation;
        g.frame = 0;
        finish(link.guestSequence);
    }
    if (!g.frame) return;
    receiver.sample(link, elapsed);
    receiver.drain(link, [](const Command& c)
    {
        if (c.id == 1 && c.value >= 0.5f && c.value <= 2.0f) factor = c.value;
    });
}

inline void neutral(uint8_t* packet, unsigned size)
{
    if (!blocked() || size < 4 || size > 32 || packet[0] != 0) return;
    packet[2] = packet[3] = 0xff;
    for (unsigned i = 4; i < size && i < 20; ++i)
        packet[i] = i < 8 ? 128 : 0;
}

template<size_t N>
inline bool publish(const char (&title)[N], Pose& pose, float scale)
{
    static_assert(N <= sizeof(Guest::game));
    if (!pointValid(pose.position) || !pointValid(pose.forward) ||
        !pointValid(pose.up) || !pointValid(pose.right)) return false;
    auto& link = WFPDebugLink;
    auto& g = link.guest;
    missed = 0;
    begin(link.guestSequence);
    if (!g.count)
    {
        if (!g.generation) g.generation = 1;
        std::memcpy(g.game, title, N);
        g.capabilities = Camera;
        g.count = 1;
        g.rows[0] = { 1, Slider, "Camera", "Field of view", "Scale the gameplay field of view.", 0.5f, 2.0f, 0.05f };
    }
    g.rows[0].value = factor ? factor : scale;
    g.view = pose;
    ++g.frame;
    finish(link.guestSequence);
    const auto& h = receiver.current;
    if (!(h.flags & Flying) || !pointValid(h.view.position) || !pointValid(h.view.forward) ||
        !pointValid(h.view.up) || !pointValid(h.view.right)) return false;
    pose = h.view;
    return true;
}

inline Vector yUp(const float* v)
{
    return { v[0], -v[2], v[1] };
}

inline void yUp(float* v, Vector p)
{
    v[0] = p.x;
    v[1] = p.z;
    v[2] = -p.y;
}
}
