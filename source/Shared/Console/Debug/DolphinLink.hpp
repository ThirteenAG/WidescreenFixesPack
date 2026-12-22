#pragma once
#ifdef ASI_OVERLAY
#include "Link.hpp"
#include <bit>
#include <mutex>

namespace emu_debug
{
    // Both endpoints are native DLLs. Convert only at the GameCube RAM boundary.
    template<class T> T bigEndian(T value)
    {
        if constexpr (sizeof(T) == 1) return value;
        else if constexpr (sizeof(T) == 2)
            return std::bit_cast<T>(_byteswap_ushort(std::bit_cast<uint16_t>(value)));
        else
            return std::bit_cast<T>(_byteswap_ulong(std::bit_cast<uint32_t>(value)));
    }

    // A Value with count == 1 displays choices[0] as copyable text.
    struct DolphinMailbox
    {
        std::mutex mutex;
        Link link{ signature, version, sizeof(Link) };

        // Hold mutex when publishing a frame or draining commands.
        // Set frame to zero on stop and change generation on each boot.
        bool exchange(Link* snapshot, const Host* commands)
        {
            std::lock_guard lock(mutex);
            if (!link.guest.frame) return false;
            if (snapshot) *snapshot = link;
            if (commands)
            {
                if (commands->generation != link.guest.generation) return false;
                link.host = *commands;
            }
            return true;
        }
    };
    using DolphinExchange = bool (*)(Word, Word, Link*, const Host*);
}

#define WFP_DOLPHIN_OVERLAY(mailbox) \
    extern "C" __declspec(dllexport) bool WFPDolphinDebugLink(uint32_t abi, uint32_t bytes, \
        emu_debug::Link* snapshot, const emu_debug::Host* commands) \
    { \
        return abi == emu_debug::version && bytes == sizeof(emu_debug::Link) && \
            (mailbox).exchange(snapshot, commands); \
    }
#endif
