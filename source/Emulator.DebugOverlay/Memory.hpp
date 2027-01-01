#pragma once
#include "Shared/Console/Debug/Link.hpp"

namespace emulator
{
using namespace emu_debug;

inline HWND pspWindow()
{
    HWND window{};
    while ((window = FindWindowExW(nullptr, window, L"PPSSPPWnd", nullptr)))
    {
        DWORD pid{};
        GetWindowThreadProcessId(window, &pid);
        if (pid == GetCurrentProcessId()) return window;
    }
    return nullptr;
}

inline bool accessible(uintptr_t address, size_t size)
{
    if (!address || address % 4 || address + size < address) return false;
    for (auto end = address + size; address < end;)
    {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(address), &m, sizeof(m)) || m.State != MEM_COMMIT ||
            (m.Protect & PAGE_GUARD) || !(m.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY)))
            return false;
        address = uintptr_t(m.BaseAddress) + m.RegionSize;
    }
    return true;
}

// A reset can unmap the guest between VirtualQuery and the copy. Catch only
// the memory access itself. Never run callbacks or graphics code in the guard.
inline int memoryFault(unsigned code)
{
    return code == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
inline Link* scan(uintptr_t start, size_t size)
{
    __try
    {
        for (size_t i = 0; i <= size - sizeof(Link); i += 4)
        {
            auto* p = reinterpret_cast<Link*>(start + i);
            if (valid(*p)) return p;
        }
    }
    __except (memoryFault(GetExceptionCode())) {}
    return nullptr;
}

inline bool readGuest(Link* link, Guest& game, Word& read, Word& beat)
{
    __try
    {
        if (!valid(*link)) return false;
        read = link->read;
        beat = link->host.heartbeat;
        return snapshot(link->guestSequence, link->guest, game);
    }
    __except (memoryFault(GetExceptionCode())) { return false; }
}

inline bool writeHost(Link* link, const Host& host)
{
    __try
    {
        if (!valid(*link) || link->guest.generation != host.generation) return false;
        begin(link->hostSequence);
        link->host = host;
        finish(link->hostSequence);
        return true;
    }
    __except (memoryFault(GetExceptionCode())) { return false; }
}

inline Link* portable(HWND window)
{
    const auto query = [window](UINT message, WPARAM w, LPARAM l)
    {
        DWORD_PTR result{};
        return SendMessageTimeoutW(window, WM_APP + message, w, l, SMTO_ABORTIFHUNG, 10, &result) ? result : 0;
    };
    if (query(0x3119, 0, 0) != 1) return nullptr;
    auto base = (query(0x3118, 0, 1) << 32) | (query(0x3118, 0, 0) & 0xffffffffu);
    if (!base) return nullptr;
    for (auto name : {"GTALCS.PPSSPP.FusionFix", "GTAVCS.PPSSPP.FusionFix", "GTACTW.FusionFix",
        "MCLARemix.FusionFix", "FireteamBravo.FusionFix", "FireteamBravo2.FusionFix",
        "FireteamBravo3.FusionFix", "TheWarriors.FusionFix", "SplinterCellPSP.FusionFix"})
    {
        const auto info = query(0x311B, WPARAM(name), 3);
        const auto offset = Word(info);
        const auto size = Word(info >> 32) & 0x7fffffffu;
        if (!(info >> 63) || offset < 0x08000000 || offset >= 0x10000000 ||
            size < sizeof(Link) || size > 0x10000000 - offset || size > 0x1000000) continue;
        const auto start = base + offset;
        if (start < base || !accessible(start, size)) continue;
        if (auto* p = scan(start, size)) return p;
    }
    return nullptr;
}

inline Link* locate()
{
    if (auto window = pspWindow()) return portable(window);
    auto module = GetModuleHandleW(L"PCSX2PluginInjector.asi");
    if (!module) return nullptr;
    const auto running = reinterpret_cast<bool(*)()>(GetProcAddress(module, "VMStateIsRunning"));
    const auto memory = reinterpret_cast<uintptr_t(*)()>(GetProcAddress(module, "GetEEMainMemoryStart"));
    const auto size = reinterpret_cast<size_t(*)()>(GetProcAddress(module, "GetEEMainMemorySize"));
    const auto symbol = reinterpret_cast<uintptr_t(*)(const char*, const char*)>(GetProcAddress(module, "GetPluginSymbolAddr"));
    if (!running || !memory || !size || !symbol || !running()) return nullptr;
    const auto base = memory(), length = size();
    if (!base || length < sizeof(Link)) return nullptr;
    for (auto name : {"GTA3", "GTAVC", "GTASA", "GTALCS", "GTAVCS", "Burnout3", "KnightRider", "SplinterCellDoubleAgent", "TrueCrimeNewYorkCity"})
    {
        const auto file = std::string(name) + ".PCSX2F.FusionFix.elf";
        const auto offset = symbol(file.c_str(), "WFPDebugLink");
        if (offset && offset <= length - sizeof(Link) && base + offset >= base && accessible(base + offset, sizeof(Link)))
        {
            if (auto* p = scan(base + offset, sizeof(Link))) return p;
        }
    }
    return nullptr;
}
}

