module;

#include "stdafx.h"

export module Engine;

// The engine's code can't be changed while the game runs, only its data. Its classes are hooked where their objects
// look up their functions: in the tables of virtual functions.
export namespace Engine
{
    HMODULE Module()
    {
        static auto module = GetModuleHandleW(L"Disrupt_b64.dll");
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

    // CDriverOperation: what an operation of the start-up sequence calls when it is done
    void FinishOperation(void* operation)
    {
        // The legal screen ends with these two calls
        static auto pattern = Pattern("F3 0F 5C C1 0F 2F 05 ? ? ? ? 76 ? E8 ? ? ? ? 48 8B CB 48 8B D0 E8");
        static auto GetNextOperation = reinterpret_cast<void* (*)()>(injector::GetBranchDestination(pattern.get_first(13)).as_int());
        static auto SetNextOperation = reinterpret_cast<void (*)(void*, void*)>(injector::GetBranchDestination(pattern.get_first(24)).as_int());
        SetNextOperation(operation, GetNextOperation());
    }
}
