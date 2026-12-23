module;

#include "stdafx.h"
#include <condition_variable>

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

    // A section of the engine's module
    std::span<uint8_t> Section(std::string_view name)
    {
        auto base = reinterpret_cast<uint8_t*>(Module());
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        auto sections = std::span(IMAGE_FIRST_SECTION(nt), nt->FileHeader.NumberOfSections);
        auto section = std::ranges::find_if(sections, [&](const IMAGE_SECTION_HEADER& s)
        {
            return std::string_view(reinterpret_cast<const char*>(s.Name), strnlen(reinterpret_cast<const char*>(s.Name), 8)) == name;
        });
        if (section == sections.end())
            throw std::runtime_error(std::format("Disrupt_b64.dll has no {} section", name));
        return { base + section->VirtualAddress, section->Misc.VirtualSize };
    }

    // A virtual function to replace: the function, its index in the table of its class, the replacement, and where the
    // function goes for the replacement to call
    struct Virtual
    {
        void* function;
        size_t index;
        void* replacement;
        void** original = nullptr;
    };

    // Points entries of the table of a class at the replacements. The table is found where the code sets it, a lea of
    // the table, in one pass over the code: the one table that holds all the functions at their indices. Each change of
    // protection of the engine's memory takes the game about a second, and a start-up seconds longer fails the check
    // of the game's files: one change covers all the entries.
    void ReplaceVirtuals(std::span<Virtual> virtuals)
    {
        auto code = Section(".text");
        auto data = Section(".rdata");
        auto lastIndex = std::ranges::max(virtuals | std::views::transform(&Virtual::index));

        void** table = nullptr;
        for (size_t i = 0; i + 7 <= code.size(); i++)
        {
            // lea r64, [rip + table]
            if ((code[i] != 0x48 && code[i] != 0x4C) || code[i + 1] != 0x8D || (code[i + 2] & 0xC7) != 0x05)
                continue;
            auto address = code.data() + i + 7 + *reinterpret_cast<int32_t*>(&code[i + 3]);
            if (address < data.data() || address + (lastIndex + 1) * sizeof(void*) > data.data() + data.size() || reinterpret_cast<uintptr_t>(address) % sizeof(void*))
                continue;
            auto candidate = reinterpret_cast<void**>(address);
            if (candidate == table || !std::ranges::all_of(virtuals, [&](const Virtual& v) { return candidate[v.index] == v.function; }))
                continue;
            if (table)
                throw std::runtime_error(std::format("ReplaceVirtuals: {} is in more than one table", virtuals[0].function));
            table = candidate;
        }
        if (!table)
            throw std::runtime_error(std::format("ReplaceVirtuals: {} is in no table", virtuals[0].function));
        std::vector<void**> entries;
        for (auto& v : virtuals)
            entries.push_back(&table[v.index]);

        // Hooks are made at the same time on other threads. The changes of protection run side by side, so the start-up
        // doesn't get ahead of its hooks; only those that share a page wait for each other.
        static std::mutex mutex;
        static std::condition_variable pagesFreed;
        static std::set<uintptr_t> pagesInUse;

        auto first = reinterpret_cast<uint8_t*>(std::ranges::min(entries));
        auto last = reinterpret_cast<uint8_t*>(std::ranges::max(entries)) + sizeof(void*);
        constexpr uintptr_t pageSize = 4096;
        auto firstPage = reinterpret_cast<uintptr_t>(first) / pageSize;
        auto lastPage = reinterpret_cast<uintptr_t>(last - 1) / pageSize;
        std::unique_lock lock(mutex);
        pagesFreed.wait(lock, [&]() { return pagesInUse.lower_bound(firstPage) == pagesInUse.upper_bound(lastPage); });
        for (auto page = firstPage; page <= lastPage; page++)
            pagesInUse.insert(page);
        lock.unlock();

        DWORD protection;
        if (!VirtualProtect(first, last - first, PAGE_READWRITE, &protection))
            throw std::runtime_error("ReplaceVirtuals: the table can't be written");
        for (size_t v = 0; v < virtuals.size(); v++)
        {
            if (virtuals[v].original)
                *virtuals[v].original = *entries[v];
            *entries[v] = virtuals[v].replacement;
        }
        VirtualProtect(first, last - first, protection, &protection);

        lock.lock();
        pagesInUse.erase(pagesInUse.lower_bound(firstPage), pagesInUse.upper_bound(lastPage));
        lock.unlock();
        pagesFreed.notify_all();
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
