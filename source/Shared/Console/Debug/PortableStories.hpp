#pragma once
#include "Stories.hpp"
#include "../NativeProfile.hpp"
#include <pspkernel.h>

namespace emu_debug
{
inline uintptr_t (*actor)();
inline injector::hook_back<void(void*, int)> decode;
inline injector::hook_back<Matrix*(Matrix*)> invalidate;
inline unsigned lastTime;

inline Matrix* upload(Matrix* matrix)
{
    if (playing) view(*matrix, actor());
    return invalidate.fun(matrix);
}

inline bool install(const console::AddressRule& padRule, const console::AddressRule& viewRule,
                    void (*update)(void*, int))
{
    const console::NativeImage image{pattern.text_addr, reinterpret_cast<const uint8_t*>(pattern.text_addr),
        pattern.text_size, console::portable::gameGP};
    auto padSite = console::findUnique(image, padRule);
    auto viewSite = console::findUnique(image, viewRule);
    if (!padSite || !viewSite) return false;
    decode.fun = injector::MakeCALL(padSite + padRule.offset, update).get();
    invalidate.fun = injector::MakeCALL(viewSite + viewRule.offset, upload).get();
    return true;
}
}
