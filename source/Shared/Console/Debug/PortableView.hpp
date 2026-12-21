#pragma once
#include "Link.hpp"
#include <pspkernel.h>

extern "C" { inline emu_debug::Link WFPDebugLink{emu_debug::signature, emu_debug::version, sizeof(emu_debug::Link)}; }

namespace portable_view
{
using namespace emu_debug;
inline Receiver receiver;
inline uintptr_t subject;
inline Word lastSample, lastView;
inline auto& guest = WFPDebugLink.guest;

template<size_t N> void label(char (&dest)[N], const char* text)
{
    size_t i = 0;
    for (; i+1 < N && text[i]; ++i) dest[i] = text[i];
    dest[i] = 0;
}

inline void setup(const char* game, Word extra = 0)
{
    label(guest.game, game);
    guest.capabilities = Camera | Teleport | extra;
    guest.generation = 1;
    guest.speed = 1;
    logger.WriteF("Debug link %08X: %s\n", unsigned(uintptr_t(&WFPDebugLink)), game);
}

inline Row& row(Word id, Kind kind, const char* section, const char* name, const char* help = "")
{
    auto& r = guest.rows[guest.count++];
    r.id = id;
    r.kind = kind;
    label(r.section, section);
    label(r.name, name);
    label(r.help, help);
    return r;
}

inline void track(uintptr_t next)
{
    if (subject == next) return;
    subject = next;
    receiver = {};
    begin(WFPDebugLink.guestSequence);
    ++guest.generation;
    guest.frame = guest.havePlayer = 0;
    finish(WFPDebugLink.guestSequence);
}

inline bool blocked() { return (receiver.current.flags & Block) != 0; }

inline bool sample()
{
    const Word now = sceKernelGetSystemTimeLow();
    if (subject && guest.frame && now - lastView >= 500000) track(0);
    receiver.sample(WFPDebugLink, (now - lastSample) / 1000);
    lastSample = now;
    return blocked();
}

template<class Apply> void commands(Apply apply)
{
    if (subject && guest.frame) receiver.drain(WFPDebugLink, apply);
}

inline const Pose* flight()
{
    const auto& h = receiver.current;
    return (h.flags & Flying) && pointValid(h.view.position) && pointValid(h.view.forward) &&
        pointValid(h.view.right) && pointValid(h.view.up) ? &h.view : nullptr;
}

template<class Extra> const Pose* publish(Pose view, Vector player, Extra extra)
{
    if (!subject || !pointValid(player) || !pointValid(view.position)) return nullptr;
    lastView = sceKernelGetSystemTimeLow();
    begin(WFPDebugLink.guestSequence);
    guest.view = view;
    guest.player = player;
    guest.havePlayer = 1;
    extra(guest);
    ++guest.frame;
    finish(WFPDebugLink.guestSequence);
    return flight();
}
}
