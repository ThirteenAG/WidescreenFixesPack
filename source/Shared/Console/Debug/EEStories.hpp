#pragma once
#include "Stories.hpp"
#include "../Input.hpp"

namespace emu_debug
{
struct EEStories
{
    uintptr_t (*actor)(){};
    unsigned generation{};
    injector::hook_back<uintptr_t (*)(uintptr_t)> updateNode;
    pcsx2::GameCallback<uintptr_t(uintptr_t)> callback;

    uintptr_t upload(uintptr_t node)
    {
        if (playing && node)
            view(*reinterpret_cast<Matrix*>(node + 0x10), actor());
        return updateNode.fun(node);
    }

    void install(uintptr_t site, uintptr_t (*publish)(uintptr_t), uintptr_t (*getActor)(), const char* game)
    {
        actor = getActor;
        setup(game, true);
        callback.bind(publish);
        updateNode.fun = injector::MakeCALL(site, callback.address()).get();
    }

    template<class Pad, class Ready, class Apply>
    bool sample(Pad* player, console::Input& source, unsigned currentGeneration,
                bool sixty, Ready ready, Apply apply)
    {
        const bool changed = generation != currentGeneration;
        generation = currentGeneration;
        const bool blocked = input(!player->disabled && ready(), sixty ? 17 : 34, changed);
        if (playing) receiver.drain(WFPDebugLink, apply);
        if (!blocked) return false;
        player->current = {};
        player->previous = {};
        std::memset(player->hornHistory, 0, sizeof(player->hornHistory));
        std::memset(source.keys, 0, sizeof(source.keys));
        std::memset(source.previousKeys, 0, sizeof(source.previousKeys));
        source.mousePresses = 0;
        source.mouse = source.previousMouse = {};
        return true;
    }
};
}
