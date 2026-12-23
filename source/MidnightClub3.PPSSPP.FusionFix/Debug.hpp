#pragma once
#include "Shared/Console/Debug/PortableMatrix.hpp"
#include "Shared/Console/PatchNotice.hpp"
extern "C"
{
#include <pspdisplay.h>
}

namespace mcdub::debug
{
    namespace host = portable_view;
    inline uintptr_t manager, reset, respawn, viewport;
    inline float fov;
    inline injector::hook_back<int(const host::Matrix*)> submit;

    // The main renderer takes another snapshot for visibility and world draw.
    // It retains this pointer through the rest of the pass.
    inline injector::hook_back<const host::Matrix*()> world;
    inline host::Matrix shownWorld;
    inline const host::Matrix* scene()
    {
        const auto* native = world.fun();
        const auto* pose = host::flight();
        if (!pose || !host::subject || Cutscene()) return native;
        shownWorld = *native;
        host::pack(shownWorld, *pose);
        return &shownWorld;
    }

    inline uintptr_t player()
    {
        return host::pointer(at<uintptr_t>(manager), 8);
    }

    inline int upload(const host::Matrix* source)
    {
        const auto driver = player();
        const auto view = host::pointer(host::pointer(driver, 108), 8);
        const auto body = host::pointer(host::pointer(driver, 20), 24);
        if (!host::valid(body) || !host::valid(view) || Cutscene())
        {
            host::track(0);
            return submit.fun(source);
        }
        if (host::pointer(view, 48) + 16 != uintptr_t(source)) return submit.fun(source);
        host::track(driver);
        viewport = host::pointer(view, 44);
        const auto* pose = host::publish(host::unpack(*source, fov),
            host::zUp(at<host::Vector>(body + 64)), [](emu_debug::Guest&) {});
        if (!pose) return submit.fun(source);
        auto shown = *source;
        host::pack(shown, *pose);
        return submit.fun(&shown);
    }

    inline bool sample()
    {
        if (host::subject && (Cutscene() || player() != host::subject)) host::track(0);
        const bool block = host::sample();
        host::commands([](const emu_debug::Command& c)
        {
            const auto driver = player();
            // While a level loads the driver is still there without its chassis.
            if (sceDisplayGetVcount() - sceneVcount > 4) return;
            if (driver != host::subject || !host::valid(host::pointer(driver, 20)) ||
                c.id != emu_debug::Move || !emu_debug::pointValid(c.point)) return;
            const auto p = host::yUp(c.point);
            alignas(16) float dst[]{p.x, p.y, p.z, at<float>(driver + 44)};
            injector::cstd<void(uintptr_t, float*, int)>::call(reset, driver, dst, 0);
            // Commit the new spawn transform to the live chassis and reset velocity.
            injector::cstd<void(uintptr_t)>::call(respawn, driver);
        });
        return block;
    }

    inline bool install()
    {
        constexpr const char* sites[]{
            "E0 FF BD 27 14 00 84 8C 10 00 BF AF 06 00 80 50",
            "90 FF BD 27 54 00 B0 AF 25 80 80 00",
            "30 00 04 8E 24 00 BF AF ? ? ? ? 10 00 84 24 30 00 06 8E",
            "E0 FF BD 27 14 00 85 8C 10 00 B0 AF 14 00 BF AF 15 00 A0 10",
            "25 98 40 00 ? ? 96 8F 25 20 00 00 ? ? ? ? 25 28 60 02 ? ? 86 8F"
        };
        for (auto site : sites)
            if (!pattern.get_first(site, 0) || pattern.get(1, site, 0)) return false;
        manager = gameGP + at<int16_t>(pattern.get_first(sites[0], 16));
        reset = pattern.get_first(sites[1], 0);
        const auto call = pattern.get_first(sites[2], 8);
        if (!host::valid(manager) || (at<unsigned>(call) >> 26) != 3) return false;
        respawn = pattern.get_first(sites[3], 0);
        const auto first = pattern.get_first(sites[4], 12);
        const auto second = first + 108;
        if ((at<unsigned>(first) >> 26) != 3 || at<unsigned>(second) != at<unsigned>(first)) return false;
        world.fun = injector::MakeCALL(first, scene).get();
        injector::MakeCALL(second, scene);
        host::setup("Midnight Club 3", emu_debug::Lens);
        submit.fun = injector::MakeCALL(call, upload).get();
        return true;
    }
}
