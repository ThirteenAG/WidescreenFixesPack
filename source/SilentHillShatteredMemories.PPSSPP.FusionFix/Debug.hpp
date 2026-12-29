#pragma once
#include "Shared/Console/Debug/PortableMatrix.hpp"
#include <cmath>

namespace shsm::debug
{
    namespace host = portable_view;
    inline uintptr_t scene;
    inline float tangent = 0.5f;
    inline injector::hook_back<uintptr_t(uintptr_t, const host::Matrix*, int)> place;

    // The director places the main camera once per frame, before its view window is set.
    inline uintptr_t placeCamera(uintptr_t frame, const host::Matrix* source, int mode)
    {
        const auto player = host::pointer(scene, 0x14), body = host::pointer(player, 44);
        host::track(host::valid(body) ? player : 0);
        host::commands([](const emu_debug::Command&) {});
        if (!host::subject)
            return place.fun(frame, source, mode);
        // The engine's right vector points to the left of the picture.
        auto view = host::unpack(*source, 2.0f * std::atan(tangent) * 57.29578f, true);
        view.right = host::negate(view.right);
        const auto* pose = host::publish(view, host::zUp(at<host::Vector>(body + 64)), [](emu_debug::Guest&) {});
        if (!pose)
            return place.fun(frame, source, mode);
        auto shown = *source;
        auto flown = *pose;
        flown.right = host::negate(flown.right);
        host::pack(shown, flown, true);
        return place.fun(frame, &shown, mode);
    }

    inline bool install()
    {
        const auto call = pattern.get_first("0C 00 24 8E 0C 00 24 8E 25 28 40 02 04 00 84 8C ?? ?? ?? ?? 25 30 00 00", 16);
        const auto draw = pattern.get_first("40 FF BD 27 00 00 A6 8C ?? ?? 07 3C AC 00 B2 AF ?? ?? E7 8C ?? ?? 12 3C A8 00 B1 AF", 0);
        if (!call || !draw)
            return false;
        scene = Absolute(draw, 0x14, 0x20);
        host::setup("Silent Hill: Shattered Memories");
        host::guest.capabilities = emu_debug::Camera;
        place.fun = injector::MakeCALL(call, placeCamera).get();
        return true;
    }
}
