#pragma once

#include <windows.h>
#include <vector>
#include <atomic>
#include <thread>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <hidusage.h>

#define WM_RAWINPUTMOUSE (WM_APP + 1000)

// Raw mouse input is read on its own thread (a message-only window), a high polling rate mouse sends thousands of WM_INPUT messages
// a second, that would flood the game's message queue. Every report is added to RawMouseDeltaX/Y, none is dropped or merged.
// The game window gets one WM_RAWINPUTMOUSE until it handled it, and at most one a millisecond: a game that empties its queue in
// a loop each frame would otherwise get a new one on every pass while the mouse moves and not finish the frame.
template<typename T = int16_t>
class RawInputHandler
{
public:
    static inline std::atomic<T> RawMouseCursorX = 0;
    static inline std::atomic<T> RawMouseCursorY = 0;
    static inline std::atomic<T> RawMouseDeltaX = 0;
    static inline std::atomic<T> RawMouseDeltaY = 0;

    static void RegisterRawInput(HWND hWnd, float sensitivity = 1.0f, bool bUseRawData = false)
    {
        Sensitivity = sensitivity;
        UseRawData = bUseRawData;
        SystemParametersInfo(SPI_GETMOUSE, 0, MouseAcceleration, 0);
        SystemParametersInfo(SPI_GETMOUSESPEED, 0, &MouseSpeed, 0);
        GameWindow = hWnd;
        DefaultWndProc = (WNDPROC)SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)GameWndProc);
        std::thread(InputThread).detach();
    }

    static void OnResChange()
    {
        RECT windowRect;
        GetWindowRect(GameWindow, &windowRect);
        RawMouseCursorX = static_cast<T>((windowRect.right - windowRect.left) / 2 + windowRect.left);
        RawMouseCursorY = static_cast<T>((windowRect.bottom - windowRect.top) / 2 + windowRect.top);
    }

    static void SetSensitivity(float sensitivity)
    {
        Sensitivity = sensitivity;
    }

private:
    static constexpr ULONGLONG PostIntervalUs = 1000;       // shortest time between two WM_RAWINPUTMOUSE
    static constexpr ULONGLONG AccelerationWindowUs = 7500; // movement compared to the Windows thresholds, about one 125 Hz report

    static inline HWND GameWindow = nullptr;
    static inline WNDPROC DefaultWndProc;
    static inline std::atomic<bool> Pending = false; // WM_RAWINPUTMOUSE posted and not handled yet
    static inline bool Unposted = false;             // movement the game window wasn't told about yet (input thread only)
    static inline ULONGLONG LastPost = 0;
    static inline int MouseAcceleration[3] = { 0 };  // [0]=threshold1, [1]=threshold2, [2]=level (0=off, 1 or 2=on with varying strength)
    static inline int MouseSpeed = 10; // Default to 10 if query fails
    static inline std::atomic<float> Sensitivity = 1.0f;
    static inline bool UseRawData = false;

    static ULONGLONG NowUs()
    {
        static const LONGLONG frequency = []
        {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            return f.QuadPart;
        }();
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return static_cast<ULONGLONG>(t.QuadPart / frequency * 1000000 + t.QuadPart % frequency * 1000000 / frequency);
    }

    static LRESULT CALLBACK GameWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (uMsg == WM_RAWINPUTMOUSE)
            Pending = false;
        return CallWindowProc(DefaultWndProc, hWnd, uMsg, wParam, lParam);
    }

    // Input thread: tells the game window about new movement once the last message was handled and the interval passed
    static void Post()
    {
        if (!Unposted || Pending)
            return;
        const auto now = NowUs();
        if (now - LastPost < PostIntervalUs)
            return;
        Unposted = false;
        LastPost = now;
        Pending = true;
        if (!PostMessage(GameWindow, WM_RAWINPUTMOUSE, 0, 0))
        {
            Pending = false;
            Unposted = true;
        }
    }

    static void InputThread()
    {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = InputWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"WFPRawInputHandler";
        RegisterClassExW(&wc);

        auto hWnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        RAWINPUTDEVICE rid = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_MOUSE, RIDEV_INPUTSINK, hWnd };
        if (!hWnd || !RegisterRawInputDevices(&rid, 1, sizeof(rid)))
            return;

        for (;;)
        {
            // While movement waits for the game window or for the interval, look again every millisecond
            MsgWaitForMultipleObjectsEx(0, nullptr, Unposted ? 1 : INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                if (msg.message == WM_QUIT)
                    return;
                DispatchMessageW(&msg);
            }
            Post();
        }
    }

    // Windows doubles a movement above its acceleration thresholds. The movement of the last 7.5 ms is compared, so a mouse with
    // a high polling rate (a few counts per report) accelerates like one with 125 Hz.
    static float Accelerate(float d, float recent)
    {
        if (MouseAcceleration[2] > 0 && MouseAcceleration[0] < recent)
            d *= 2.0f;
        if (MouseAcceleration[2] == 2 && MouseAcceleration[1] < recent)
            d *= 2.0f;
        return d;
    }

    static LRESULT CALLBACK InputWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        static float SubpixelX = 0.0f;          // Carry-over fractions for X
        static float SubpixelY = 0.0f;          // Carry-over fractions for Y

        if (uMsg == WM_INPUT)
        {
            RAWINPUT raw = {};
            UINT dwSize = sizeof(raw);
            if (GetRawInputData((HRAWINPUT)lParam, RID_INPUT, &raw, &dwSize, sizeof(RAWINPUTHEADER)) != UINT(-1) &&
                raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) && GetForegroundWindow() == GetAncestor(GameWindow, GA_ROOT))
            {
                float dx = static_cast<float>(raw.data.mouse.lLastX);
                float dy = static_cast<float>(raw.data.mouse.lLastY);

                if (UseRawData)
                {
                    // Raw input mode: only apply sensitivity
                    dx *= Sensitivity;
                    dy *= Sensitivity;
                }
                else
                {
                    // Standard mode: apply acceleration, speed, and sensitivity
                    if (MouseAcceleration[2] > 0)
                    {
                        struct Report { ULONGLONG time; float x, y; };
                        static std::vector<Report> recent;
                        const auto now = NowUs();
                        std::erase_if(recent, [now](const Report& r) { return now - r.time >= AccelerationWindowUs; });
                        recent.push_back({ now, std::fabsf(dx), std::fabsf(dy) });
                        float sumX = 0.0f, sumY = 0.0f;
                        for (const auto& r : recent)
                        {
                            sumX += r.x;
                            sumY += r.y;
                        }
                        dx = Accelerate(dx, sumX);
                        dy = Accelerate(dy, sumY);
                    }

                    // Apply mouse speed scaling
                    dx *= (static_cast<float>(MouseSpeed) / 10.0f);
                    dy *= (static_cast<float>(MouseSpeed) / 10.0f);

                    // Apply custom sensitivity factor
                    dx *= Sensitivity;
                    dy *= Sensitivity;
                }

                // Add subpixel carry-over, round to int for accumulation, save new fractions
                dx += SubpixelX;
                dy += SubpixelY;
                T int_dx = static_cast<T>(std::roundf(dx));
                T int_dy = static_cast<T>(std::roundf(dy));
                SubpixelX = dx - static_cast<float>(int_dx);
                SubpixelY = dy - static_cast<float>(int_dy);

                RawMouseDeltaX += int_dx;
                RawMouseDeltaY += int_dy;

                RECT clientRect;
                GetClientRect(GameWindow, &clientRect);
                RawMouseCursorX = std::clamp(static_cast<T>(RawMouseCursorX + int_dx), T(0), static_cast<T>(clientRect.right));
                RawMouseCursorY = std::clamp(static_cast<T>(RawMouseCursorY + int_dy), T(0), static_cast<T>(clientRect.bottom));

                Unposted = true;
                Post();
            }
        }
        return DefWindowProcW(hWnd, uMsg, wParam, lParam);
    }
};

// A message-only window on its own thread to register raw mouse input for: a high polling rate mouse sends thousands of
// WM_INPUT a second, on the game's thread they would take a large part of every frame. The procedure runs on that thread.
inline HWND CreateRawInputWindow(const wchar_t* className, WNDPROC procedure)
{
    HWND created = nullptr;
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ready)
        return nullptr;
    std::thread([&created, ready, className, procedure]()
    {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = procedure;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = className;
        RegisterClassExW(&wc);
        HWND window = CreateWindowExW(0, className, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        created = window;
        SetEvent(ready);
        if (!window)
            return;
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0)
            DispatchMessageW(&msg);
    }).detach();
    WaitForSingleObject(ready, INFINITE);
    CloseHandle(ready);
    return created;
}

// A game that empties its message queue each frame in a loop gets a new WM_MOUSEMOVE on every pass while the mouse moves,
// and with a high polling rate mouse the loop can go on for many milliseconds: the frame stalls. Install() replaces a module's
// PeekMessage and GetMessage imports: after one mouse move the loop ends (the next peek says the queue is empty), the frame
// runs and the next pass takes the rest of the queue. Windows merges the moves in between, the latest position comes with the
// next one. Loops that peek without removing and then take the message with GetMessage end the same way.
// The import table of a packed executable lists only the packer's own imports; the addresses the game calls through were
// filled in by the packer. When the table has none of the functions, they are looked up at the start of the sections.
class MessagePumpGuard
{
public:
    static void Install(HMODULE module)
    {
        auto base = reinterpret_cast<uint8_t*>(module);
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        const struct
        {
            const char* name;
            void* hook;
            void** original;
        } hooks[] =
        {
            { "PeekMessageA", reinterpret_cast<void*>(&PeekA), reinterpret_cast<void**>(&OriginalPeekA) },
            { "PeekMessageW", reinterpret_cast<void*>(&PeekW), reinterpret_cast<void**>(&OriginalPeekW) },
            { "GetMessageA", reinterpret_cast<void*>(&GetA), reinterpret_cast<void**>(&OriginalGetA) },
            { "GetMessageW", reinterpret_cast<void*>(&GetW), reinterpret_cast<void**>(&OriginalGetW) },
        };
        const auto user32 = GetModuleHandleW(L"user32.dll");
        bool found = false;
        for (auto imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); dir.VirtualAddress && imp->Name; ++imp)
        {
            if (_stricmp(reinterpret_cast<const char*>(base + imp->Name), "user32.dll"))
                continue;
            // Some executables have no name table (only the bound addresses), those are matched by address
            auto names = imp->OriginalFirstThunk ? reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->OriginalFirstThunk) : nullptr;
            auto slots = reinterpret_cast<void**>(base + imp->FirstThunk);
            for (size_t i = 0; names ? names[i].u1.AddressOfData != 0 : slots[i] != nullptr; ++i)
            {
                if (names && IMAGE_SNAP_BY_ORDINAL(names[i].u1.Ordinal))
                    continue;
                // Packed executables can leave bound addresses in the name table too
                const bool named = names && names[i].u1.AddressOfData < nt->OptionalHeader.SizeOfImage;
                auto name = named ? reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names[i].u1.AddressOfData)->Name : nullptr;
                for (const auto& hook : hooks)
                {
                    if (slots[i] == hook.hook)
                    {
                        found = true;
                        continue;
                    }
                    if (name ? strcmp(name, hook.name) != 0 : slots[i] != reinterpret_cast<void*>(GetProcAddress(user32, hook.name)))
                        continue;
                    *hook.original = slots[i];
                    DWORD protect;
                    VirtualProtect(&slots[i], sizeof(void*), PAGE_READWRITE, &protect);
                    slots[i] = hook.hook;
                    VirtualProtect(&slots[i], sizeof(void*), protect, &protect);
                    found = true;
                    break;
                }
            }
        }
        if (found)
            return;

        constexpr DWORD ScanSize = 0x1000; // the first page of each section
        void* addresses[std::size(hooks)];
        for (size_t i = 0; i < std::size(hooks); ++i)
            addresses[i] = reinterpret_cast<void*>(GetProcAddress(user32, hooks[i].name));
        auto section = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
        {
            const auto size = std::min<DWORD>(section->Misc.VirtualSize, ScanSize);
            auto slots = reinterpret_cast<void**>(base + section->VirtualAddress);
            DWORD protect;
            if (!size || !VirtualProtect(slots, size, PAGE_EXECUTE_READWRITE, &protect))
                continue;
            for (size_t j = 0; j < size / sizeof(void*); ++j)
            {
                for (size_t k = 0; k < std::size(hooks); ++k)
                {
                    if (slots[j] == hooks[k].hook)
                        found = true;
                    else if (slots[j] && slots[j] == addresses[k])
                    {
                        *hooks[k].original = slots[j];
                        slots[j] = hooks[k].hook;
                        found = true;
                        break;
                    }
                }
            }
            VirtualProtect(slots, size, protect, &protect);
        }
#ifdef DEBUG
        if (!found)
            OutputDebugStringA("WFP: message pump guard found no PeekMessage or GetMessage to replace.\n");
#endif
    }

private:
    using Peek = BOOL(WINAPI*)(LPMSG, HWND, UINT, UINT, UINT);
    using Get = BOOL(WINAPI*)(LPMSG, HWND, UINT, UINT);
    static inline Peek OriginalPeekA = nullptr;
    static inline Peek OriginalPeekW = nullptr;
    static inline Get OriginalGetA = nullptr;
    static inline Get OriginalGetW = nullptr;
    static inline thread_local bool MovedThisPass = false;

    static bool IsMove(const MSG* msg)
    {
        return msg->message == WM_MOUSEMOVE || msg->message == WM_NCMOUSEMOVE;
    }

public:
    // For a window procedure that reads every queued raw report on one WM_INPUT (GetRawInputBuffer): a fast mouse queues
    // a new WM_INPUT while each one is handled, so the pass ends before the next WM_INPUT. Other messages still go through.
    static void EndPassAtRawInput()
    {
        RawInputThisPass = true;
    }

private:
    static inline thread_local bool RawInputThisPass = false;

    static BOOL OnPeek(Peek original, LPMSG msg, HWND hWnd, UINT min, UINT max, UINT remove)
    {
        if (RawInputThisPass && !min && !max && !(remove & ~(PM_REMOVE | PM_NOYIELD)))
        {
            if (!original(msg, hWnd, 0, 0, PM_NOREMOVE | (remove & PM_NOYIELD)) || msg->message == WM_INPUT)
            {
                RawInputThisPass = false;
                return FALSE;
            }
        }
        // Only the loop's plain peeks for any message are limited, and a window procedure's loop that gathers the queued
        // mouse moves (a peek for WM_MOUSEMOVE alone): it gets the one this pass already took. Other filtered peeks stay as
        // the game made them. The pass ends without asking Windows: a peek for a range that leaves WM_MOUSEMOVE out makes
        // Windows hit-test every queued mouse report again (a WM_NCHITTEST each), which costs more than the moves themselves.
        const bool plain = !min && !max && !(remove & ~(PM_REMOVE | PM_NOYIELD));
        if (MovedThisPass && (plain || (min == WM_MOUSEMOVE && max == WM_MOUSEMOVE && (remove & PM_REMOVE))))
        {
            if (plain)
                MovedThisPass = false; // the next pass takes the rest of the queue and a mouse move again
            return FALSE;
        }
        const BOOL result = original(msg, hWnd, min, max, remove);
        if (plain && !result)
            MovedThisPass = false;
        else if (plain && (remove & PM_REMOVE) && IsMove(msg))
            MovedThisPass = true;
        return result;
    }

    static BOOL OnGet(Get original, LPMSG msg, HWND hWnd, UINT min, UINT max)
    {
        const BOOL result = original(msg, hWnd, min, max);
        if (result > 0 && !min && !max && IsMove(msg))
            MovedThisPass = true;
        return result;
    }

    static BOOL WINAPI PeekA(LPMSG msg, HWND hWnd, UINT min, UINT max, UINT remove)
    {
        return OnPeek(OriginalPeekA, msg, hWnd, min, max, remove);
    }

    static BOOL WINAPI PeekW(LPMSG msg, HWND hWnd, UINT min, UINT max, UINT remove)
    {
        return OnPeek(OriginalPeekW, msg, hWnd, min, max, remove);
    }

    static BOOL WINAPI GetA(LPMSG msg, HWND hWnd, UINT min, UINT max)
    {
        return OnGet(OriginalGetA, msg, hWnd, min, max);
    }

    static BOOL WINAPI GetW(LPMSG msg, HWND hWnd, UINT min, UINT max)
    {
        return OnGet(OriginalGetW, msg, hWnd, min, max);
    }
};

template<typename T = int16_t>
class RawCursorHandler
{
public:
    static inline T MouseCursorX = 0;
    static inline T MouseCursorY = 0;
    static inline T MouseDeltaX = 0;
    static inline T MouseDeltaY = 0;

    static void Initialize(HWND hWnd, float sensitivity = 1.0f)
    {
        Sensitivity = sensitivity;
        TargetWindow = hWnd;
        OnResChange();
    }

    static void OnResChange()
    {
        RECT windowRect;
        GetWindowRect(TargetWindow, &windowRect);
        MouseCursorX = static_cast<T>((windowRect.right - windowRect.left) / 2 + windowRect.left);
        MouseCursorY = static_cast<T>((windowRect.bottom - windowRect.top) / 2 + windowRect.top);
        SetCursorPos(static_cast<int>(MouseCursorX), static_cast<int>(MouseCursorY));
    }

    static HWND UpdateMouseInput(bool bIsAbsoluteValue = false)
    {
        if (TargetWindow != GetForegroundWindow())
        {
            if (bIsAbsoluteValue)
                ClipCursor(NULL);

            return TargetWindow;
        }

        RECT windowRect;
        GetWindowRect(TargetWindow, &windowRect);

        if (bIsAbsoluteValue)
        {
            POINT cursorPos;
            ClipCursor(&windowRect);
            GetCursorPos(&cursorPos);
            MouseCursorX = static_cast<T>(cursorPos.x - windowRect.left);
            MouseCursorY = static_cast<T>(cursorPos.y - windowRect.top);
        }
        else
        {
            POINT cursorPos;
            GetCursorPos(&cursorPos);

            T centerX = static_cast<T>((windowRect.right - windowRect.left) / 2 + windowRect.left);
            T centerY = static_cast<T>((windowRect.bottom - windowRect.top) / 2 + windowRect.top);

            T deltaX = static_cast<T>(cursorPos.x - centerX);
            T deltaY = static_cast<T>(cursorPos.y - centerY);

            // The fraction a whole-number T can't hold is kept for the next update, slow movement isn't lost
            static float RemainderX = 0.0f;
            static float RemainderY = 0.0f;
            float scaledDeltaX = static_cast<float>(deltaX) * Sensitivity + RemainderX;
            float scaledDeltaY = static_cast<float>(deltaY) * Sensitivity + RemainderY;
            RemainderX = scaledDeltaX - static_cast<float>(static_cast<T>(scaledDeltaX));
            RemainderY = scaledDeltaY - static_cast<float>(static_cast<T>(scaledDeltaY));

            MouseDeltaX += static_cast<T>(scaledDeltaX);
            MouseDeltaY -= static_cast<T>(scaledDeltaY);

            SetCursorPos(static_cast<int>(centerX), static_cast<int>(centerY));
        }

        return TargetWindow;
    }

    static void SetSensitivity(float sensitivity)
    {
        Sensitivity = sensitivity;
    }

private:
    static inline HWND TargetWindow = nullptr;
    static inline float Sensitivity = 1.0f;
};
