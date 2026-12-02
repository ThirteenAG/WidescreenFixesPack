#pragma once
#include <windows.h>
#include <atomic>
#include <functional>
#include "iathook.hpp"

// Runs a callback once when the game quits: PostQuitMessage from the game, or ExitProcess or TerminateProcess on itself,
// called by the game or by the C runtime's exit (which imports them for itself, so the game's own imports alone miss it).
namespace ProcessExit
{
    inline std::function<void()>& Callback()
    {
        static std::function<void()> callback;
        return callback;
    }

    inline decltype(&ExitProcess) exitProcess = nullptr;
    inline decltype(&TerminateProcess) terminateProcess = nullptr;

    inline void Run()
    {
        static std::atomic<bool> done{ false };
        if (!done.exchange(true) && Callback())
            Callback()();
    }

    inline void WINAPI Exit(UINT code)
    {
        Run();
        exitProcess(code);
    }

    inline BOOL WINAPI Terminate(HANDLE process, UINT code)
    {
        if (process == GetCurrentProcess() || GetProcessId(process) == GetCurrentProcessId())
            Run();
        return terminateProcess(process, code);
    }

    // A game that ends its message loop to quit: its shutdown may not reach ExitProcess cleanly
    inline decltype(&PostQuitMessage) postQuitMessage = nullptr;
    inline void WINAPI PostQuit(int code)
    {
        Run();
        postQuitMessage(code);
    }

    inline void Install(std::function<void()> callback)
    {
        Callback() = std::move(callback);
        const auto kernel32 = GetModuleHandleW(L"kernel32.dll");
        exitProcess = reinterpret_cast<decltype(exitProcess)>(GetProcAddress(kernel32, "ExitProcess"));
        terminateProcess = reinterpret_cast<decltype(terminateProcess)>(GetProcAddress(kernel32, "TerminateProcess"));
        postQuitMessage = reinterpret_cast<decltype(postQuitMessage)>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "PostQuitMessage"));
        IATHook::Replace(GetModuleHandleW(nullptr), "USER32.dll", std::forward_as_tuple("PostQuitMessage", &PostQuit));
        for (auto module : { GetModuleHandleW(nullptr), GetModuleHandleW(L"ucrtbase.dll") })
        {
            if (!module)
                continue;
            for (auto dll : { "KERNEL32.dll", "api-ms-win-core-processthreads-l1-1-0.dll" })
            {
                IATHook::Replace(module, dll, std::forward_as_tuple("ExitProcess", &Exit),
                    std::forward_as_tuple("TerminateProcess", &Terminate));
            }
        }
    }
}
