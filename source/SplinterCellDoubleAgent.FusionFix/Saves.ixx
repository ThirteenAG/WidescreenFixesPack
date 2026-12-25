module;

#include "stdafx.h"

export module Saves;

namespace
{
    struct FString
    {
        wchar_t* data = nullptr;
        int count = 0;
        int max = 0;

        std::wstring_view View() const
        {
            return count ? std::wstring_view(data) : std::wstring_view();
        }
    };

    // SSAVEDGAME_INFO, the whole .nfo file
    struct SaveInfo
    {
        uint8_t data[0x198];
        uint8_t broken;
        uint8_t padding[3];
    };
    static_assert(sizeof(SaveInfo) == 412);

    // Iterators and layout of the runtime the game was built with
    struct QuickSaveList
    {
        void* allocator;
        void** map;
        size_t mapSize;
        size_t offset;
        size_t size;
    };

    void** FileManager = nullptr;
    QuickSaveList* QuickSaves = nullptr;
    void(__thiscall* EraseQuickSaves)(QuickSaveList*, void* out, QuickSaveList*, size_t first, QuickSaveList*, size_t last) = nullptr;
    void(__thiscall* DestroyString)(FString*) = nullptr;
    void(__thiscall* AssignString)(FString*, const wchar_t*) = nullptr;
    FString*(__thiscall* GetPlayerName)(void* engine, FString* out) = nullptr;
    int(__thiscall* LoadProfileSavedGame)(void* engine, const SaveInfo*, const FString* profile) = nullptr;
    uintptr_t TickReturn = 0;

    SafetyHookInline shLoadProfile;

    std::filesystem::path ProfileFolder(const FString& profile)
    {
        wchar_t folder[MAX_PATH] = {};
        const auto manager = *FileManager;
        const auto getPath = (*reinterpret_cast<int(__thiscall***)(void*, const wchar_t*, wchar_t*, int)>(manager))[25];
        return getPath(manager, profile.count ? profile.data : L"", folder, 1) ? std::filesystem::path(folder) : std::filesystem::path();
    }

    bool ReadInfo(const std::filesystem::path& file, SaveInfo& info)
    {
        std::ifstream stream(file, std::ios::binary);
        return stream.read(reinterpret_cast<char*>(&info), sizeof(info)) && stream.peek() == EOF && !info.broken;
    }

    // The newest save that can be loaded, by the time its game data was written
    std::wstring NewestSave(const std::filesystem::path& folder, std::wstring_view prefix, SaveInfo& newestInfo)
    {
        std::wstring newest;
        std::filesystem::file_time_type newestTime;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error))
        {
            const auto& file = entry.path();
            const auto name = file.stem().wstring();
            if (_wcsicmp(file.extension().c_str(), L".nfo") || !name.starts_with(prefix))
                continue;

            const auto gameData = std::filesystem::path(file).replace_extension(L".sav");
            const auto size = std::filesystem::file_size(gameData, error);
            if (error || !size)
                continue;
            const auto time = std::filesystem::last_write_time(gameData, error);
            SaveInfo info;
            if (error || (!newest.empty() && time <= newestTime) || !ReadInfo(file, info))
                continue;

            newest = name;
            newestTime = time;
            newestInfo = info;
        }
        return newest;
    }

    // The list was only ever added to, and everything after the sixth entry is deleted from the disk. The profile is
    // read on every level load, so after a few levels the same quick save filled the list and its own file was deleted.
    int __fastcall LoadProfile(void* engine, void* edx, const FString* name, void* player)
    {
        if (QuickSaves->size)
        {
            void* next[2];
            EraseQuickSaves(QuickSaves, next, QuickSaves, QuickSaves->offset, QuickSaves, QuickSaves->offset + QuickSaves->size);
        }
        return shLoadProfile.unsafe_fastcall<int>(engine, edx, name, player);
    }
}

export void InitSaves()
{
    const auto engine = GetModuleHandleW(L"Engine.dll");
    const auto core = GetModuleHandleW(L"Core.dll");
    FileManager = reinterpret_cast<void**>(GetProcAddress(core, "?GFileManagerRaw@@3PAVFFileManager@@A"));
    DestroyString = reinterpret_cast<decltype(DestroyString)>(GetProcAddress(core, "??1FString@@QAE@XZ"));
    AssignString = reinterpret_cast<decltype(AssignString)>(GetProcAddress(core, "??4FString@@QAEAAV0@PBG@Z"));
    GetPlayerName = reinterpret_cast<decltype(GetPlayerName)>(GetProcAddress(engine, "?GetPlayerName@UGameEngine@@UAE?AVFString@@XZ"));
    LoadProfileSavedGame = reinterpret_cast<decltype(LoadProfileSavedGame)>(GetProcAddress(engine, "?LoadProfileSavedGame@UGameEngine@@QAEHPBUSSAVEDGAME_INFO@@ABVFString@@@Z"));

    auto pattern = hook::module_pattern(engine, "BA ? ? ? ? 52 83 C0 06 50 8B F2 56 8D 85 ? ? ? ? 50 8B CA E8");
    QuickSaves = *pattern.get_first<QuickSaveList*>(1);
    EraseQuickSaves = reinterpret_cast<decltype(EraseQuickSaves)>(injector::GetBranchDestination(pattern.get_first(22)).as_int());
    shLoadProfile = safetyhook::create_inline(GetProcAddress(engine, "?LoadProfile@UGameEngine@@QAEHABVFString@@PAVUPlayerInfo@@@Z"), LoadProfile);

    // Quick load: the game data of the last quick save went into whatever level was running. The way the load menu
    // takes opens the level the save was made in first.
    pattern = hook::module_pattern(engine, "83 3D ? ? ? ? 00 75 19 68 ? ? ? ? 8D 8B 04 01 00 00 FF 15 ? ? ? ? 85 C0 0F 85");
    TickReturn = reinterpret_cast<uintptr_t>(pattern.get_first(34)) + *pattern.get_first<int32_t>(30);
    static auto QuickLoadHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        const auto engine = reinterpret_cast<void*>(regs.ebx);
        if (reinterpret_cast<FString*>(regs.ebx + 0x104)->View() != L"quicksave")
            return;

        FString profile;
        GetPlayerName(engine, &profile);
        SaveInfo info;
        if (!NewestSave(ProfileFolder(profile), L"quicksave_", info).empty())
        {
            LoadProfileSavedGame(engine, &info, &profile);
            regs.eip = TickReturn;
        }
        DestroyString(&profile);
    });

    // Continue only accepted the save named in the settings file and never an automatic one, although automatic saves
    // are written there too: after a checkpoint there was nothing left to continue. It takes the newest save now.
    pattern = hook::module_pattern(engine, "85 FF 0F 85 ? ? ? ? 80 7D 10 00 0F 84");
    static auto ContinueAutosaveHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (*reinterpret_cast<uint8_t*>(regs.ebp + 0x10))
            regs.edi = 0;
    });

    pattern = hook::module_pattern(engine, "68 ? ? ? ? 8D 4C 24 38 FF 15 ? ? ? ? 85 C0 0F 84 ? ? ? ? 68 ? ? ? ? 8D 4C 24 38");
    static auto ContinueNameHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        const auto folder = std::filesystem::path(reinterpret_cast<const wchar_t*>(regs.esp + 0x2E8)).parent_path();
        SaveInfo info;
        AssignString(reinterpret_cast<FString*>(regs.esp + 0x34), NewestSave(folder, L"", info).c_str());
    });
}
