module;

#include "stdafx.h"

export module Engine;

// The engine lives in DuniaDemo_clang_64_dx12.dll, or in DuniaDemo_clang_64_dx11.dll when the game is set to
// DirectX 11. Its classes are hooked where their objects look up their functions: in the tables of virtual functions.
export namespace Engine
{
    HMODULE Module()
    {
        static auto module = []()
        {
            auto dx12 = GetModuleHandleW(L"DuniaDemo_clang_64_dx12.dll");
            return dx12 ? dx12 : GetModuleHandleW(L"DuniaDemo_clang_64_dx11.dll");
        }();
        return module;
    }

    hook::pattern Pattern(std::string_view bytes)
    {
        return hook::module_pattern(Module(), bytes);
    }

    // The one table entry that holds the function
    void** VirtualEntry(void* function)
    {
        auto address = reinterpret_cast<uintptr_t>(function);
        std::string bytes;
        for (int i = 0; i < 8; i++)
            bytes += std::format("{:02X} ", (address >> (i * 8)) & 0xFF);

        return Pattern(bytes).count(1).get_first<void*>();
    }

    // Points a table entry at the replacement and returns the function it held
    template<typename Fn>
    Fn ReplaceVirtual(void** entry, Fn replacement)
    {
        auto function = *entry;
        injector::WriteMemory(entry, reinterpret_cast<void*>(replacement), true);
        return reinterpret_cast<Fn>(function);
    }
}
