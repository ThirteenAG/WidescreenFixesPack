module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module System;

import ComVars;

// Things that make the PC port behave: no registry needed, no "safe mode" reset to 640x480 after a crash, no
// hardware check that fails on modern PCs (without its side effects: it also turned off DirectSound effects and
// realtime shadows and limited the resolution list), stereo sound that actually pans (the setting was never
// applied at startup, so "Stereo" played in mono), cutscenes at 30 FPS instead of 15, the four European languages
// the PC release hides, and an optional start straight at the title menu.

namespace
{
    constexpr char InstallPath[] = "SOFTWARE\\Konami\\SILENT HILL 4\\1.00.000";
    char InstallLanguage[64] = "English";

    HKEY PortableKey()
    {
        static uint8_t key;
        return reinterpret_cast<HKEY>(&key);
    }

    LSTATUS WINAPI RegOpen(HKEY root, LPCSTR path, PHKEY out)
    {
        if (root != HKEY_LOCAL_MACHINE || !path || _stricmp(path, InstallPath) != 0)
            return ::RegOpenKeyA(root, path, out);
        if (!out)
            return ERROR_INVALID_PARAMETER;
        *out = PortableKey();
        return ERROR_SUCCESS;
    }

    LSTATUS WINAPI RegQuery(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
    {
        if (key != PortableKey())
            return ::RegQueryValueExA(key, name, reserved, type, data, size);
        if (reserved || !name || !size)
            return ERROR_INVALID_PARAMETER;

        std::string value;
        if (_stricmp(name, "Movie Install") == 0 || _stricmp(name, "Install Path") == 0)
            value = GetExeModulePath<std::string>();
        else if (_stricmp(name, "Install Language") == 0)
            value = InstallLanguage;
        else
            return ERROR_FILE_NOT_FOUND;

        const auto bytes = static_cast<DWORD>(value.size() + 1);
        const auto capacity = data ? *size : 0;
        *size = bytes;
        if (type)
            *type = REG_SZ;
        if (data && capacity < bytes)
            return ERROR_MORE_DATA;
        if (data)
            std::memcpy(data, value.c_str(), bytes);
        return ERROR_SUCCESS;
    }

    LSTATUS WINAPI RegSet(HKEY key, LPCSTR name, DWORD, DWORD, const BYTE*, DWORD)
    {
        return key == PortableKey() && name && _stricmp(name, "SafeMode") == 0 ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
    }

    LSTATUS WINAPI RegClose(HKEY key)
    {
        return key == PortableKey() ? ERROR_SUCCESS : ::RegCloseKey(key);
    }

    LSTATUS WINAPI RegDelete(HKEY key, LPCSTR name)
    {
        return key == PortableKey() && name && _stricmp(name, "SafeMode") == 0 ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
    }

    // Languages: 1 English, 2 French, 3 German, 4 Italian, 5 Spanish (0 Japanese and 6 Korean need other fonts)

    uint8_t(__cdecl* PadTrigger)(int) = nullptr;
    int(__cdecl* PadAction)(int, int) = nullptr;
    int(__cdecl* MouseClick)() = nullptr;
    int(__cdecl* PlaySound)(int) = nullptr;


    // The Language row of the options: the native one only toggles Japanese and English
    int __cdecl LanguageRow(uint8_t* config, int)
    {
        uint8_t trigger = PadTrigger(0);
        bool left = (trigger & 4) || (bLanguageLeftArrowHovered && MouseClick());
        bool right = !left && ((trigger & 8) || PadAction(0, 17) || (bLanguageRightArrowHovered && MouseClick()));
        if (!left && !right)
            return 0;
        int language = config[17];
        if (language < 1 || language > 5)
            language = 1;
        language += left ? -1 : 1;
        if (language > 5) language = 1;
        if (language < 1) language = 5;
        config[17] = uint8_t(language);
        PlaySound(40003);
        return 0;
    }
}

class System
{
public:
    System()
    {
        WFP::onInitEvent() += []()
        {
            // Registry: the game only keeps its install paths, the setup language and a safe mode flag there
            {
                HKEY installed = nullptr;
                if (::RegOpenKeyExA(HKEY_LOCAL_MACHINE, InstallPath, 0, KEY_QUERY_VALUE | KEY_WOW64_32KEY, &installed) == ERROR_SUCCESS)
                {
                    char value[64] = {};
                    DWORD size = sizeof(value), type = 0;
                    if (::RegQueryValueExA(installed, "Install Language", nullptr, &type, reinterpret_cast<BYTE*>(value), &size) == ERROR_SUCCESS &&
                        type == REG_SZ && value[0] && size < sizeof(value))
                        strcpy_s(InstallLanguage, value);
                    ::RegCloseKey(installed);
                }
                IATHook::Replace(GetModuleHandleW(nullptr), "advapi32.dll",
                    std::forward_as_tuple("RegOpenKeyA", &RegOpen),
                    std::forward_as_tuple("RegQueryValueExA", &RegQuery),
                    std::forward_as_tuple("RegSetValueExA", &RegSet),
                    std::forward_as_tuple("RegDeleteValueA", &RegDelete),
                    std::forward_as_tuple("RegCloseKey", &RegClose));
                // The movie path may have been read before the plugin started: read it again
                auto moviePath = hook::pattern("83 EC 0C 8D 44 24 00 50 68 ? ? ? ? 68 02 00 00 80 C7 44 24 14 01 00 00 00 C7 44 24 10 04 01 00 00 FF 15");
                reinterpret_cast<char(__cdecl*)()>(moviePath.get_first())();
            }

            // Safe mode: after a crash or Alt+F4 the game showed a warning and reset the resolution to 640x480
            auto safeMode = hook::pattern("83 C8 FF 83 C4 10 C3");
            injector::MakeNOP(safeMode.get_first(-2), 2, true);

            // Hardware check: CheckSpec.dll fails on modern systems; the check is skipped and the results it would
            // give a modern PC filled in (top CPU class: DirectSound effects and realtime shadows; plenty of video memory)
            auto checkSpec = hook::pattern("8B 15 ? ? ? ? A1 ? ? ? ? 8B 0D ? ? ? ? 89 17 66");
            auto cpuClass = hook::pattern("3D DE 03 00 00 73 08 89 1D ? ? ? ? EB");
            auto videoMemory = hook::pattern("A1 ? ? ? ? 56 33 DB 33 F6 33 ED 3D 00 00 B0 03");
            injector::MakeNOP(checkSpec.get_first(), 6, true);
            nCpuClass.SetAddress(*cpuClass.get_first<int32_t*>(9));
            nVideoMemory.SetAddress(*videoMemory.get_first<int32_t*>(1));
            nCpuClass = 4;
            nVideoMemory = 0x10000000;

            // Stereo panning: the sound library starts with "Stereo" cached as already applied and ignores a request for
            // the cached mode, so the saved Stereo setting never reached the engine and sounds played in mono. The mode
            // is passed on every time; the library's startup code differs in the GOG version.
            auto soundMode = hook::pattern("A1 ? ? ? ? 56 8B 74 24 08 3B C6 74 21 56 E8");
            injector::MakeNOP(soundMode.get_first(12), 2, true);

            // Cutscenes at 30 FPS instead of 15 (the GOG version plays them at 30 already)
            if (!bGOG)
            {
                auto cutsceneRate = hook::pattern("0F 94 C0 A3 ? ? ? ? EB ? C3");
                injector::WriteMemory<uint8_t>(cutsceneRate.get_first(1), 0x95, true);
            }

            // Start at the title menu: the boot scene skips the logos and the opening
            auto boot = hook::pattern("A1 ? ? ? ? 85 C0 75 15 6A 01 E8 ? ? ? ?");
            auto gamma = hook::pattern("55 8B EC 81 EC 54 06 00 00 A1 ? ? ? ?");
            auto config = hook::pattern("B8 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 8B 54 24 04");
            aOptionsConfig.SetAddress(*config.get_first<uint8_t*>(1));
            if (FixSettings().Get("MAIN.SkipIntro") == "1")
            {
                // The boot scene goes to the title as if the logos had played (the flag itself is cleared at startup)
                injector::WriteMemory<uint8_t>(boot.get_first(7), 0xEB, true);
                // The logo sequence applied the saved gamma; do it when the title appears
                auto title = hook::pattern("83 EC 08 53 56 33 DB 53 33 F6 E8 ? ? ? ?");
                static auto ApplyGamma = reinterpret_cast<void(__cdecl*)(int)>(gamma.get_first());
                static SafetyHookInline TitleHook;
                TitleHook = safetyhook::create_inline(title.get_first(), static_cast<int(__cdecl*)()>([]() -> int
                {
                    static bool once = false;
                    if (!once)
                    {
                        once = true;
                        ApplyGamma(*reinterpret_cast<int32_t*>(aOptionsConfig->data() + 28));
                    }
                    return TitleHook.ccall<int>();
                }));
            }

            // The French, German, Italian and Spanish text is in the game but can't be chosen: the language is
            // limited to Japanese or English when loading and in the options
            auto clampLoad = hook::pattern("38 1D ? ? ? ? 7E 06 88 1D ? ? ? ?");
            auto clampCopy = hook::pattern("8A 0D ? ? ? ? B0 01 3A C8 5F 5E 7E 05");
            auto languageRow = hook::pattern("53 6A 00 E8 ? ? ? ? ? ? ? ? ? ? E8 ? ? ? ? ? ? ? ? ? ? ? A1 ? ? ? ? ? ? ? ? E8 ? ? ? ? ? ? ? ? A1 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 8A 41 11 84 C0 75 15 68 43 9C 00 00 C6 41 11 01 E8");
            auto optionsExit = hook::pattern("56 57 8B F3 BF 03 00 00 00 8D A4 24 00 00 00 00 56 E8");
            // The alternate options layout already cycles the five supported languages.
            if (!languageRow.empty())
            {
                auto row = languageRow.get_first<uint8_t>();
                {
                    PadTrigger = reinterpret_cast<decltype(PadTrigger)>(injector::GetBranchDestination(row + 3).as_int());
                    PadAction = reinterpret_cast<decltype(PadAction)>(injector::GetBranchDestination(row + 0x0E).as_int());
                    bLanguageLeftArrowHovered.SetAddress(*reinterpret_cast<int32_t**>(row + 0x1B));
                    MouseClick = reinterpret_cast<decltype(MouseClick)>(injector::GetBranchDestination(row + 0x23).as_int());
                    bLanguageRightArrowHovered.SetAddress(*reinterpret_cast<int32_t**>(row + 0x2D));
                    PlaySound = reinterpret_cast<decltype(PlaySound)>(injector::GetBranchDestination(row + 0x57).as_int());

                    // The row table holds the activate function; point it at the new one.
                    auto module = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
                    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(module + reinterpret_cast<IMAGE_DOS_HEADER*>(module)->e_lfanew);
                    auto section = IMAGE_FIRST_SECTION(nt);
                    const auto rowAddress = reinterpret_cast<uintptr_t>(row);
                    const auto tableSignature = std::format(
                        "{:02X} {:02X} {:02X} {:02X} ? ? ? ? ? ? ? ? ? ? ? ? 07 00 00 00 2A 00 00 00",
                        unsigned(rowAddress & 0xFF), unsigned((rowAddress >> 8) & 0xFF),
                        unsigned((rowAddress >> 16) & 0xFF), unsigned((rowAddress >> 24) & 0xFF));
                    hook::pattern table;
                    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
                    {
                        if (!(section->Characteristics & IMAGE_SCN_MEM_WRITE) && !(section->Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA))
                            continue;
                        if (section->Characteristics & IMAGE_SCN_MEM_EXECUTE)
                            continue;
                        auto begin = reinterpret_cast<uintptr_t>(module + section->VirtualAddress);
                        auto candidate = hook::range_pattern(begin, begin + section->Misc.VirtualSize, tableSignature);
                        if (!candidate.empty())
                        {
                            table = std::move(candidate);
                            break;
                        }
                    }
                    injector::WriteMemory(table.get_first(), &LanguageRow, true);

                    injector::WriteMemory<uint8_t>(clampLoad.get_first(6), 0xEB, true);     // jle -> jmp
                    injector::WriteMemory<uint8_t>(clampCopy.get_first(12), 0xEB, true);

                    // Leaving the options with another language loads that language's text
                    static SafetyHookMid ExitHook = safetyhook::create_mid(optionsExit.get_first(), [](SafetyHookContext& ctx)
                    {
                        auto options = reinterpret_cast<uint8_t*>(ctx.ebx);
                        if (options[176 + 17] != options[212 + 17])
                            *reinterpret_cast<int32_t*>(options + 268) = 1;
                    });
                }
            }
        };
    }
} System;
