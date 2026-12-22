#pragma once
#include "Shared/Console/Debug/DolphinLink.hpp"
#include <psapi.h>
#include <atomic>
#include <vector>

namespace emulator::dolphin
{
    using namespace emu_debug;
    inline bool enabled{};
    inline std::vector<HMODULE> plugins;
    inline HMODULE selected{};
    inline Link local{};
    inline ULONGLONG refresh{};
    inline std::atomic<bool> camera{}, available{};

    inline bool exchange(HMODULE image, Link* snapshot, const Host* output)
    {
        HMODULE owner{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(image), &owner))
            return false;
        auto fn = reinterpret_cast<DolphinExchange>(GetProcAddress(owner, "WFPDolphinDebugLink"));
        const bool ok = fn && fn(version, sizeof(Link), snapshot, output);
        FreeLibrary(owner);
        return ok;
    }

    inline Link* poll(ULONGLONG now)
    {
        if (now >= refresh)
        {
            refresh = now + 1000;
            DWORD bytes{};
            std::vector<HMODULE> images(256);
            while (EnumProcessModules(GetCurrentProcess(), images.data(), DWORD(images.size() * sizeof(HMODULE)), &bytes))
            {
                const auto count = bytes / sizeof(HMODULE);
                if (count > images.size())
                {
                    images.resize(count);
                    continue;
                }
                plugins.clear();
                for (size_t i = 0; i < count; ++i)
                {
                    HMODULE owner{};
                    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                        reinterpret_cast<LPCWSTR>(images[i]), &owner)) continue;
                    if (GetProcAddress(owner, "WFPDolphinDebugLink")) plugins.push_back(owner);
                    FreeLibrary(owner);
                }
                available = !plugins.empty();
                break;
            }
        }
        selected = nullptr;
        for (auto image : plugins)
        {
            if (exchange(image, &local, nullptr) && valid(local))
            {
                selected = image;
                return &local;
            }
        }
        if (plugins.empty()) return nullptr;
        static Link idle{ signature, version, sizeof(Link), 0, { 1, 0, 0, 0, "Dolphin" } };
        ++idle.guest.frame;
        return &idle;
    }
}
