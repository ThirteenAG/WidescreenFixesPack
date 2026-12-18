module;

#include "stdafx.h"

export module Engine;

// The engine lives in Disrupt_64.dll, its code is unpacked once the game has loaded it
export namespace Engine
{
    HMODULE Module()
    {
        static auto module = GetModuleHandleW(L"Disrupt_64.dll");
        return module;
    }

    hook::pattern Pattern(std::string_view bytes)
    {
        return hook::module_pattern(Module(), bytes);
    }

    // Points the one table entry that holds the function at the replacement and returns the function
    template<typename Fn>
    Fn ReplaceVirtual(void* function, Fn replacement)
    {
        auto address = reinterpret_cast<uintptr_t>(function);
        std::string bytes;
        for (int i = 0; i < 8; i++)
            bytes += std::format("{:02X} ", (address >> (i * 8)) & 0xFF);

        auto entry = Pattern(bytes).count(1).get_first<void*>();
        injector::WriteMemory(entry, reinterpret_cast<void*>(replacement), true);
        return reinterpret_cast<Fn>(function);
    }
}
