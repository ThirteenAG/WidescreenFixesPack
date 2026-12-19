module;

#include "stdafx.h"
#include <shellapi.h>

export module Launch;

// Started without -eac_launcher, the game runs under EasyAntiCheat, which stops it from starting with plugins in its
// folder. The game's own -eac_launcher starts it without; such a start is handed to a new start of the game with it,
// with the arguments it was given, and this one ends before the game is under way.
export namespace Launch
{
    // true when the start was handed on and this process ends
    bool RestartWithoutAntiCheat()
    {
        int argc = 0;
        auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!argv)
            return false;

        std::wstring arguments;
        bool withoutAntiCheat = false;
        for (int i = 1; i < argc; i++)
        {
            std::wstring_view argument = argv[i];
            if (_wcsicmp(argv[i], L"-eac_launcher") == 0)
                withoutAntiCheat = true;
            // the new start goes through the Ubisoft launcher again, as a start from Steam does
            if (_wcsicmp(argv[i], L"-launcher_restarted") == 0)
                continue;
            arguments += L' ';
            if (argument.find_first_of(L" \t") != std::wstring_view::npos)
                arguments += L'"' + std::wstring(argument) + L'"';
            else
                arguments += argument;
        }
        LocalFree(argv);
        if (withoutAntiCheat)
            return false;

        wchar_t exe[MAX_PATH];
        if (!GetModuleFileNameW(nullptr, exe, MAX_PATH))
            return false;
        std::wstring commandLine = L'"' + std::wstring(exe) + L'"' + arguments + L" -eac_launcher";
        std::wstring folder = exe;
        folder.resize(folder.find_last_of(L'\\'));

        STARTUPINFOW startup = { sizeof(startup) };
        PROCESS_INFORMATION process = {};
        if (!CreateProcessW(exe, commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &startup, &process))
            return false;
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        TerminateProcess(GetCurrentProcess(), 0);
        return true;
    }
}
