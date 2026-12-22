#pragma once
#include <cstdint>
#include <cstring>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace emu_debug
{
using Word = uint32_t;
constexpr Word signature = 0x47424457, version = 2, capacity = 24, depth = 8;
enum Capability : Word { Camera = 1, Teleport = 2, Time = 4, Weather = 8, Speed = 16, Lens = 32, YUp = 64 };
enum Flag : Word { Menu = 1, Flying = 2, Block = 4 };
enum Kind : Word { Button, Toggle, Slider, Choice, Value }; // a slider is a factor, shown in percent
enum Action : Word { Move = 1000, SetTime, SetWeather, SetSpeed };
struct Vector { float x, y, z; };
struct Pose { Vector position, forward, up, right; float fov; };
struct Row
{
    Word id, kind;
    char section[24], name[36], help[52];
    float minimum, maximum, step, value;
    Word count;
    char choices[8][20];
};
struct Command { Word id; float value; Vector point; };
struct Guest
{
    Word generation, frame, capabilities, count;
    char game[48];
    Row rows[capacity];
    Word havePlayer;
    Vector player;
    Pose view;
    float hours, weather, speed;
};
struct Host
{
    Word generation, flags;
    Pose view;
    Command commands[depth];
    Word write, heartbeat;
};
struct Link
{
    Word magic, abi, bytes, guestSequence;
    Guest guest;
    Word read, hostSequence;
    Host host;
};
static_assert(sizeof(Row) == 300 && sizeof(Command) == 20 && sizeof(Pose) == 52);
static_assert(sizeof(Guest) == 7344 && sizeof(Host) == 228);
static_assert(sizeof(Link) == 7596 && alignof(Link) == 4);

inline void barrier()
{
#ifdef _MSC_VER
    _ReadWriteBarrier();
#else
    __sync_synchronize();
#endif
}
inline void begin(volatile Word& sequence)
{
    sequence = (sequence + 1) | 1u;
    barrier();
}
inline void finish(volatile Word& sequence)
{
    barrier();
    sequence = sequence + 1;
}
template<class T> bool snapshot(const volatile Word& sequence, const T& source, T& dest)
{
    const Word before = sequence;
    if (before & 1) return false;
    barrier();
    std::memcpy(&dest, &source, sizeof(T));
    barrier();
    return before == sequence;
}
inline bool push(Host& host, Word read, Command command)
{
    if (host.write - read >= depth) return false;
    host.commands[host.write++ % depth] = command;
    return true;
}
inline bool valid(const Link& link)
{
    return link.magic == signature && link.abi == version && link.bytes == sizeof(Link);
}
inline bool pointValid(Vector p)
{
    return p.x*p.x + p.y*p.y + p.z*p.z < 1.e10f;
}
struct Receiver
{
    Host current{};
    Word beat{}, age{}, generation{};
    bool live{};
    void sample(Link& link, Word elapsedMs)
    {
        Host next;
        if (generation != link.guest.generation)
        {
            generation = link.guest.generation;
            live = false;
            beat = 0;
        }
        if (snapshot(link.hostSequence, link.host, next) && next.generation == generation && next.heartbeat != beat)
        {
            current = next;
            beat = next.heartbeat;
            age = 0;
            live = true;
        }
        else if (live && (age += elapsedMs) >= 500)
            live = false;
        if (!live) current.flags = 0;
    }
    template<class Apply> void drain(Link& link, Apply apply)
    {
        if (!live) return;
        if (current.write - link.read > depth) link.read = current.write;
        while (link.read != current.write)
        {
            const Command command = current.commands[link.read % depth];
            apply(command);
            barrier();
            ++link.read;
        }
    }
};
}

