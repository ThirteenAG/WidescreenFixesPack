#pragma once
#include <stdafx.h>
#include <algorithm>
#include <atomic>
#include <vector>
#include "ppc.hpp"
#include <utility/Scan.hpp>

// Access to a GameCube game running in Dolphin from inside its process. No function of Dolphin.exe is called: the
// game itself makes patched code visible to the emulator, and the speed limit is a flag that is written directly.
class Dolphin
{
public:
    static inline uintptr_t GameMemoryStart = 0;
    static inline uintptr_t GameMemoryEnd = 0;
    static inline uintptr_t ImageBase = 0;

private:
    // A small routine in the game's memory, in exception vectors the console's processor doesn't have, runs as the
    // game's frame interrupt handler: it invalidates the instruction cache at the queued addresses, which makes the
    // emulator translate the patched code again, and continues in the game's own handler.
    static constexpr uint32_t GuestQueue = 0x80001000;             // the game's handler, the count, the addresses
    static constexpr uint32_t GuestQueueSize = 64;
    static constexpr uint32_t GuestCode = GuestQueue + 8 + GuestQueueSize * 4;
    static constexpr uint32_t FrameInterruptHandler = 0x80003040 + 24 * 4;  // OS interrupt table, video retrace
    static constexpr uint32_t DiscMagicAddress = 0x8000001C;
    static constexpr uint32_t DiscMagic = 0xC2339F3D;
    static constexpr uint32_t GuestRoutine[] =
    {
        0x3CA08000,     // lis    r5, 0x8000
        0x60A51000,     // ori    r5, r5, 0x1000
        0x80C50004,     // lwz    r6, 4(r5)
        0x2C060000,     // cmpwi  r6, 0
        0x4182002C,     // beq    done
        0x7CC903A6,     // mtctr  r6
        0x38E50004,     // addi   r7, r5, 4
        0x85070004,     // lwzu   r8, 4(r7)         next:
        0x7C0040AC,     // dcbf   0, r8
        0x7C0047AC,     // icbi   0, r8
        0x4200FFF4,     // bdnz   next
        0x7C0004AC,     // sync
        0x4C00012C,     // isync
        0x38000000,     // li     r0, 0
        0x90050004,     // stw    r0, 4(r5)
        0x81850000,     // lwz    r12, 0(r5)        done:
        0x7D8903A6,     // mtctr  r12
        0x4E800420,     // bctr
    };

    // The first QueuedCode addresses are in the game's queue; they are dropped when the routine has done them
    static inline std::vector<uint32_t> ChangedCode;
    static inline size_t QueuedCode = 0;

    static uint32_t ReadWord(uint32_t address)
    {
        return powerpc::swap32(*Pointer<volatile uint32_t>(address));
    }

    static void WriteWord(uint32_t address, uint32_t value)
    {
        std::atomic_ref<uint32_t>(*Pointer<uint32_t>(address)).store(powerpc::swap32(value), std::memory_order_release);
    }

    static bool IsGameAddress(uint32_t address)
    {
        return address >= ImageBase && address < ImageBase + (GameMemoryEnd - GameMemoryStart);
    }

    // The function that shows "Fog: {}" for its hotkey also applies the speed limit hotkey, through a function that
    // only stores its argument in a flag. The flag counts as found when exactly one such function is called there and
    // a second function that only returns the same flag exists.
    static volatile bool* FindSpeedLimitFlag()
    {
        const auto module = GetModuleHandleW(nullptr);
        const auto base = reinterpret_cast<uintptr_t>(module);
        const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        uintptr_t textStart = 0, textEnd = 0;
        auto section = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        {
            if (std::memcmp(section[i].Name, ".text", 6) == 0)
            {
                textStart = base + section[i].VirtualAddress;
                textEnd = textStart + section[i].Misc.VirtualSize;
            }
        }
        auto isWritableData = [&](uintptr_t address)
        {
            for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i)
            {
                const auto start = base + section[i].VirtualAddress;
                if (address >= start && address < start + section[i].Misc.VirtualSize)
                    return (section[i].Characteristics & IMAGE_SCN_MEM_WRITE) != 0;
            }
            return false;
        };
        auto relative = [](uintptr_t at)
        {
            int32_t offset;
            std::memcpy(&offset, reinterpret_cast<const void*>(at), sizeof(offset));
            return at + 4 + offset;
        };
        auto matches = [](uintptr_t at, std::initializer_list<uint8_t> bytes)
        {
            return std::equal(bytes.begin(), bytes.end(), reinterpret_cast<const uint8_t*>(at));
        };

        const auto text = utility::scan_string(module, "Fog: {}");
        if (!textStart || !text)
            return nullptr;

        uintptr_t flag = 0;
        for (const auto reference : utility::scan_displacement_references(module, *text))
        {
            DWORD64 imageBase = 0;
            const auto function = RtlLookupFunctionEntry(reference, &imageBase, nullptr);
            if (!function)
                continue;
            for (auto at = imageBase + function->BeginAddress; at + 5 <= imageBase + function->EndAddress; ++at)
            {
                if (!matches(at, { 0xE8 }))
                    continue;
                const auto target = relative(at + 1);
                // mov [flag], cl / ret
                if (target < textStart || target + 7 > textEnd || !matches(target, { 0x88, 0x0D }) || !matches(target + 6, { 0xC3 }))
                    continue;
                const auto stored = relative(target + 2);
                if (!isWritableData(stored) || (flag && flag != stored))
                    return nullptr;
                flag = stored;
            }
        }
        if (!flag)
            return nullptr;

        for (auto at = textStart; at + 8 <= textEnd; ++at)
        {
            // mov al, [flag] / ret, or movzx eax, [flag] / ret
            if ((matches(at, { 0x8A, 0x05 }) && matches(at + 6, { 0xC3 }) && relative(at + 2) == flag) ||
                (matches(at, { 0x0F, 0xB6, 0x05 }) && matches(at + 7, { 0xC3 }) && relative(at + 3) == flag))
                return reinterpret_cast<volatile bool*>(flag);
        }
        return nullptr;
    }

    // The emulated memory of a running GameCube game: a mapped view that starts with the header of its disc
    static bool IsGameMemory(const MEMORY_BASIC_INFORMATION& info)
    {
        return info.State == MEM_COMMIT && info.Type == MEM_MAPPED && info.Protect == PAGE_READWRITE && info.RegionSize >= 0x2000000 &&
            powerpc::swap32(*reinterpret_cast<const uint32_t*>(uintptr_t(info.BaseAddress) + (DiscMagicAddress - 0x80000000))) == DiscMagic;
    }

    static void FindEmulatorMemory()
    {
        uintptr_t address = 0;
        MEMORY_BASIC_INFORMATION info;
        while (VirtualQuery(reinterpret_cast<LPCVOID>(address), &info, sizeof(info)))
        {
            if (IsGameMemory(info))
            {
                GameMemoryEnd = uintptr_t(info.BaseAddress) + 0x01800000;
                ImageBase = 0x80000000;
                GameMemoryStart = uintptr_t(info.BaseAddress);
                return;
            }
            address = uintptr_t(info.BaseAddress) + info.RegionSize;
        }
    }

public:
    template <typename T>
    static T* Pointer(uint32_t address)
    {
        return reinterpret_cast<T*>(GameMemoryStart + (address - ImageBase));
    }

    // Lets the emulation run without its speed limit until it is called with false. Dolphin sets the flag from its
    // hotkey several times a second, so it has to be repeated meanwhile. Does nothing when the flag isn't found.
    static void SetSpeedLimitDisabled(bool disabled)
    {
        static const auto flag = FindSpeedLimitFlag();
        if (flag)
            *flag = disabled;
    }

    // Code in the game's memory was changed: the emulator uses it after the next frame interrupt
    static void CodeChanged(const void* code)
    {
        const auto line = uint32_t(uintptr_t(code) - GameMemoryStart + ImageBase) & ~31u;
        if (std::find(ChangedCode.begin() + QueuedCode, ChangedCode.end(), line) == ChangedCode.end())
            ChangedCode.push_back(line);
    }

    // Hands the changed addresses to the routine. The game brings its own handler back when it sets up its video output
    // again, after a reset and with a loaded state: the routine is installed again then and gets the addresses again.
    static void UpdateChangedCode()
    {
        if (ChangedCode.empty())
            return;

        const auto handler = ReadWord(FrameInterruptHandler);
        if (!IsGameAddress(handler))
            return;     // the game hasn't set up its video output yet
        if (handler != GuestCode)
        {
            for (uint32_t i = 0; i < std::size(GuestRoutine); ++i)
                WriteWord(GuestCode + i * 4, GuestRoutine[i]);
            WriteWord(GuestQueue + 4, 0);
            WriteWord(GuestQueue, handler);
            WriteWord(FrameInterruptHandler, GuestCode);
        }
        else if (ReadWord(GuestQueue + 4) != 0)
        {
            return;     // not done yet
        }
        else
        {
            ChangedCode.erase(ChangedCode.begin(), ChangedCode.begin() + QueuedCode);
        }

        QueuedCode = std::min<size_t>(ChangedCode.size(), GuestQueueSize);
        for (size_t i = 0; i < QueuedCode; ++i)
            WriteWord(GuestQueue + 8 + uint32_t(i) * 4, ChangedCode[i]);
        WriteWord(GuestQueue + 4, uint32_t(QueuedCode));
    }

    static bool MemoryValid()
    {
        MEMORY_BASIC_INFORMATION info;
        if (GameMemoryStart != 0 && VirtualQuery(reinterpret_cast<LPCVOID>(GameMemoryStart), &info, sizeof(info)) &&
            uintptr_t(info.BaseAddress) == GameMemoryStart && IsGameMemory(info))
            return true;

        GameMemoryStart = 0;
        ChangedCode.clear();
        QueuedCode = 0;
        FindEmulatorMemory();
        return false;
    }

    template <typename T>
    static bool MemoryAddrValid(T addr)
    {
        MEMORY_BASIC_INFORMATION info;
        return addr != 0 && VirtualQuery((LPCVOID)addr, &info, sizeof(info)) != 0 && info.AllocationProtect == PAGE_READWRITE;
    }

    static std::string_view GameID()
    {
        if (MemoryAddrValid(GameMemoryStart))
            return std::string_view(reinterpret_cast<char*>(GameMemoryStart));
        return {};
    }
};
