module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Mouse;

import Engine;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif

// The game takes each report of the mouse on its own: it reads it, allocates a message for it and passes that on to its
// input. A mouse that reports 8000 times a second fills the message queue faster than the game empties it, the frame
// rate drops and the camera keeps turning after the mouse has stopped. The reports are read in blocks and passed on as
// one movement per frame. Windows also makes a cursor message of each report. While the mouse turns the camera those are
// switched off, and the buttons, the wheel and one movement of the cursor per frame come from the reports.
//
// Movements of the cursor are passed on once per frame too. With the game's Raw Mouse option off the camera turns by the
// distance of the cursor from the middle of the window, and the cursor is put back after each movement: only the last one
// of a frame counted, the one after each reset was dropped, and Windows forgets the parts of a pixel it has collected, a
// large share of a slow movement. The cursor now moves freely and is put back only when it is far from the middle.
//
// When the cursor leaves the window the game puts it to the middle, and with raw reports the camera took that position for
// a movement: it jumped by half the window. The message is left out while the mouse turns the camera.
//
// The game shows and hides the cursor from its main thread. Windows counts that for each thread and goes by the thread of
// the window, so the cursor only changes with the next cursor message. Windows sends one even if the mouse doesn't move,
// but while the mouse turns the camera those are switched off or left out: the cursor stayed on the screen after a menu
// until the mouse was moved. The window's thread now changes the cursor too, right after the game asked for it.
//
// The game frees the cursor of an inactive window with the next cursor message as well, and with the Raw Mouse option off
// it got none any more: the cursor stayed locked in the window after a change to another one. It is now freed and confined
// together with the change.
//
// The game hides the cursor when it leaves the menu, but a dialog shows it again: the notice about loading when it opens,
// and the question before that when it closes, because it restores the cursor of the menu. It stayed on the loading screen
// until the world was there. It is now hidden when the loading starts and when the last dialog closes outside the menu.
//
// The camera on foot also limits the mouse: movement beyond a small amount is held back and let through over the next
// frames, and what doesn't fit is lost. The limit is raised beyond any movement of a hand.

namespace RawMouse
{
    struct Movement
    {
        int64_t x = 0;
        int64_t y = 0;
    };
    Movement movement;

    struct ButtonChange
    {
        USHORT flags;
        USHORT data;
    };
    std::vector<ButtonChange> buttonChanges;

    // Are cursor and button messages of Windows switched off
    bool bReportsOnly = false;
    WORD heldButtons = 0;

    GameRef<bool> bRelative;
    GameRef<bool> bRawAvailable;
    GameRef<bool> bRawWanted;
    GameRef<float> fSensitivity;
    // Set after the game put the cursor back to the middle: it leaves the next movement out
    GameRef<uint8_t> bIgnoreMove;
    // Windows was asked to tell when the cursor leaves the window
    GameRef<uint8_t> bAwaitingLeave;

    bool Active()
    {
        return bRelative && bRawAvailable && bRawWanted;
    }

    // The game's input messages, a list the input of the next frame is read from
    struct InputMessage
    {
        InputMessage* prev;
        InputMessage* next;
        uint16_t id;
        int16_t x, y;
        int16_t wheel;
        uint32_t data;
        uint32_t padding;
    };
    static_assert(sizeof(InputMessage) == 0x20);
    constexpr uint16_t RelativeMovement = 5;

    InputMessage* pMessages = nullptr;

    using AllocateFn = void* (*)(size_t size, const char* name, size_t flags);
    AllocateFn Allocate = nullptr;

    void Send(int16_t x, int16_t y)
    {
        auto message = static_cast<InputMessage*>(Allocate(sizeof(InputMessage), "InputMessage", 0));
        *message = { pMessages->prev, pMessages, RelativeMovement, x, y };
        pMessages->prev->next = message;
        pMessages->prev = message;
    }

    struct Move
    {
        HWND window;
        WPARAM wParam;
        LPARAM lParam;
    };
    std::optional<Move> pendingMove;

    void Add(const RAWINPUT& report)
    {
        if (report.header.dwType != RIM_TYPEMOUSE)
            return;
        auto& mouse = report.data.mouse;
        if (!(mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
        {
            movement.x += mouse.lLastX;
            movement.y += mouse.lLastY;
        }
        if (bReportsOnly && mouse.usButtonFlags)
            buttonChanges.push_back({ mouse.usButtonFlags, mouse.usButtonData });
    }

    void ReadReport(HRAWINPUT handle)
    {
        RAWINPUT report{};
        UINT size = sizeof(report);
        if (GetRawInputData(handle, RID_INPUT, &report, &size, sizeof(RAWINPUTHEADER)) != UINT(-1))
            Add(report);
    }

    void ReadQueue()
    {
        using QWORD = uint64_t; // for NEXTRAWINPUTBLOCK
        constexpr int Blocks = 16;
        alignas(RAWINPUT) static uint8_t buffer[16384];
        for (int i = 0; i < Blocks; ++i)
        {
            UINT size = sizeof(buffer);
            auto report = reinterpret_cast<RAWINPUT*>(buffer);
            const UINT count = GetRawInputBuffer(report, &size, sizeof(RAWINPUTHEADER));
            if (!count || count == UINT(-1))
                return;
            for (UINT n = 0; n < count; ++n, report = NEXTRAWINPUTBLOCK(report))
                Add(*report);
        }
    }

    SafetyHookInline shHandleMessage{};

    // The camera turns by the way of the cursor instead of the raw reports
    bool FollowsCursor()
    {
        return bRelative && !(bRawAvailable && bRawWanted);
    }

    // Where the way of the cursor was measured last, and what is not passed on yet
    std::optional<POINT> cursorFrom;
    POINT cursorWay{};
    bool bPassingCursor = false;

    void MeasureCursor()
    {
        POINT at{};
        GetCursorPos(&at);
        if (cursorFrom)
        {
            cursorWay.x += at.x - cursorFrom->x;
            cursorWay.y += at.y - cursorFrom->y;
        }
        cursorFrom = at;
    }

    // The game puts the cursor back to the middle after each movement it gets
    using SetCursorPosFn = BOOL (WINAPI*)(int, int);
    SetCursorPosFn PlaceCursor = nullptr;
    BOOL WINAPI PlaceGameCursor(int x, int y)
    {
        if (bPassingCursor)
            return TRUE;
        cursorFrom.reset();
        return PlaceCursor(x, y);
    }

    void PassCursor(HWND window)
    {
        if (GetForegroundWindow() != window)
        {
            cursorFrom.reset();
            cursorWay = {};
            return;
        }
        MeasureCursor();

        RECT client{};
        GetClientRect(window, &client);
        const POINT middle{ client.right / 2, client.bottom / 2 };
        POINT centre = middle;
        ClientToScreen(window, &centre);
        constexpr int Room = 8;
        if (std::abs(cursorFrom->x - centre.x) > client.right / Room || std::abs(cursorFrom->y - centre.y) > client.bottom / Room)
        {
            MeasureCursor();
            PlaceCursor(centre.x, centre.y);
            cursorFrom = centre;
        }
        if (!cursorWay.x && !cursorWay.y)
            return;

        // The game takes only positions inside the window; the rest of a very fast movement follows in the next frame
        const LONG x = std::clamp(cursorWay.x, -middle.x, middle.x);
        const LONG y = std::clamp(cursorWay.y, -middle.y, middle.y);
        cursorWay.x -= x;
        cursorWay.y -= y;
        bIgnoreMove = uint8_t(0);
        bPassingCursor = true;
        shHandleMessage.unsafe_call<int64_t>(window, UINT(WM_MOUSEMOVE), WPARAM(0), MAKELPARAM(middle.x + x, middle.y + y));
        bPassingCursor = false;
        bIgnoreMove = uint8_t(0);
    }

    void PassMove()
    {
        if (FollowsCursor())
        {
            pendingMove.reset();
            return;
        }
        cursorFrom.reset();
        cursorWay = {};
        if (!pendingMove)
            return;
        auto move = *std::exchange(pendingMove, std::nullopt);
        RECT client{};
        GetClientRect(move.window, &client);
        const bool centred = int16_t(LOWORD(move.lParam)) == client.right / 2 && int16_t(HIWORD(move.lParam)) == client.bottom / 2;
        if (!centred)
            bIgnoreMove = uint8_t(0);
        shHandleMessage.unsafe_call<int64_t>(move.window, UINT(WM_MOUSEMOVE), move.wParam, move.lParam);
    }

    GameRef<bool> bHideCursor;
    std::atomic<bool> bCursorChanged = false;

    // Exactly shown or hidden: the game counts once more with each message while the cursor is over another window
    void ApplyCursor()
    {
        const int wanted = bHideCursor ? -1 : 0;
        int count = ShowCursor(wanted == 0);
        while (count > wanted)
            count = ShowCursor(FALSE);
        while (count < wanted)
            count = ShowCursor(TRUE);
    }

    SafetyHookInline shUpdateCursor{};
    void UpdateCursor(HWND window)
    {
        shUpdateCursor.unsafe_call<void>(window);
        if (GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId())
            ApplyCursor();
        else
            bCursorChanged = true;
    }

    // For a pad and for the keyboard, in a window and in fullscreen
    using SetHideCursorFn = void (*)(bool pad, bool keyboard, bool padFullscreen, bool keyboardFullscreen);
    SetHideCursorFn SetHideCursor = nullptr;
    GameRef<int> nKeptCursors;

    void HideCursorInGame()
    {
        SetHideCursor(true, true, true, true);
        bHideCursor = true;
        UpdateCursor(Engine::hWindow);
    }

    SafetyHookInline shRestoreCursor{};
    void RestoreCursor()
    {
        shRestoreCursor.unsafe_call<void>();
        if (!nKeptCursors && bRelative)
            HideCursorInGame();
    }

    SafetyHookInline shStartLoading{};
    void StartLoading(void* state, float delta)
    {
        shStartLoading.unsafe_call<void>(state, delta);
        HideCursorInGame();
    }

    int64_t HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_INPUT)
        {
            ReadReport(reinterpret_cast<HRAWINPUT>(lParam));
            return DefWindowProcA(window, message, wParam, lParam);
        }
        if (message == WM_MOUSEMOVE)
        {
            pendingMove = { window, wParam, lParam };
            return 0;
        }
        if (message == WM_MOUSELEAVE && Active())
        {
            bAwaitingLeave = uint8_t(0);
            return 0;
        }
        // A click counts where the cursor is
        if (message > WM_MOUSEMOVE && message <= WM_MOUSELAST)
            PassMove();
        const auto result = shHandleMessage.unsafe_call<int64_t>(window, message, wParam, lParam);
        if (message == WM_ACTIVATE)
            UpdateCursor(window);
        return result;
    }

    void SetReportsOnly(bool enable)
    {
        UINT count = 0;
        GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE));
        std::vector<RAWINPUTDEVICE> devices(count);
        GetRegisteredRawInputDevices(devices.data(), &count, sizeof(RAWINPUTDEVICE));
        auto mouse = std::find_if(devices.begin(), devices.end(), [](auto& device) { return device.usUsagePage == 1 && device.usUsage == 2; });
        if (mouse == devices.end())
            return;
        mouse->dwFlags = enable ? mouse->dwFlags | RIDEV_NOLEGACY : mouse->dwFlags & ~DWORD(RIDEV_NOLEGACY);
        if (!RegisterRawInputDevices(&*mouse, 1, sizeof(RAWINPUTDEVICE)))
            return;
        bReportsOnly = enable;
        heldButtons = 0;
    }

    // Before the messages of the frame are read: with thousands of reports in the queue each look at it takes milliseconds
    export void Collect()
    {
        ReadQueue();
        bool turnsCamera = Active() && GetForegroundWindow() == Engine::hWindow;
#ifdef ASI_OVERLAY
        turnsCamera &= !DeveloperOverlay::Open();
#endif
        if (turnsCamera != bReportsOnly)
            SetReportsOnly(turnsCamera);
    }

    // As the window would get them from Windows
    void PassButtons()
    {
        struct Button
        {
            USHORT down, up;
            WORD held;
            UINT downMessage, upMessage;
            WORD xButton;
        };
        static constexpr Button buttons[] =
        {
            { RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP, MK_LBUTTON, WM_LBUTTONDOWN, WM_LBUTTONUP, 0 },
            { RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP, MK_RBUTTON, WM_RBUTTONDOWN, WM_RBUTTONUP, 0 },
            { RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, MK_MBUTTON, WM_MBUTTONDOWN, WM_MBUTTONUP, 0 },
            { RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP, MK_XBUTTON1, WM_XBUTTONDOWN, WM_XBUTTONUP, XBUTTON1 },
            { RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP, MK_XBUTTON2, WM_XBUTTONDOWN, WM_XBUTTONUP, XBUTTON2 },
        };
        const HWND window = Engine::hWindow;
        POINT cursor{};
        GetCursorPos(&cursor);
        const auto screen = MAKELPARAM(cursor.x, cursor.y);
        ScreenToClient(window, &cursor);
        const auto client = MAKELPARAM(cursor.x, cursor.y);
        const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
        for (auto& change : std::exchange(buttonChanges, {}))
        {
            for (size_t i = 0; i < std::size(buttons); ++i)
            {
                auto& report = buttons[i];
                auto& button = buttons[swapped && i < 2 ? 1 - i : i];
                if (change.flags & report.down)
                {
                    heldButtons |= button.held;
                    SendMessageA(window, button.downMessage, MAKEWPARAM(heldButtons, button.xButton), client);
                }
                if (change.flags & report.up)
                {
                    heldButtons &= ~button.held;
                    SendMessageA(window, button.upMessage, MAKEWPARAM(heldButtons, button.xButton), client);
                }
            }
            if (change.flags & RI_MOUSE_WHEEL)
                SendMessageA(window, WM_MOUSEWHEEL, MAKEWPARAM(heldButtons, change.data), screen);
        }
        if (movement.x || movement.y)
            pendingMove = { window, heldButtons, client };
    }

    void PassFrame()
    {
        if (bCursorChanged.exchange(false))
            ApplyCursor();
        if (bReportsOnly || !buttonChanges.empty())
            PassButtons();
        PassMove();
        auto rest = std::exchange(movement, {});
#ifdef ASI_OVERLAY
        if (DeveloperOverlay::BlockInput())
        {
            cursorFrom.reset();
            return;
        }
#endif
        if (FollowsCursor())
            PassCursor(Engine::hWindow);
        if (!Active())
            return;
        while (rest.x || rest.y)
        {
            const auto x = int16_t(std::clamp<int64_t>(rest.x, INT16_MIN, INT16_MAX));
            const auto y = int16_t(std::clamp<int64_t>(rest.y, INT16_MIN, INT16_MAX));
            Send(x, y);
            rest.x -= x;
            rest.y -= y;
        }
    }

    std::atomic<float> fFactor = 1.0f;

    SafetyHookInline shTurn{};
    void Turn(void* controller, void* action, float delta)
    {
        const float sensitivity = fSensitivity;
        fSensitivity = sensitivity * fFactor;
        shTurn.unsafe_call<void>(controller, action, delta);
        fSensitivity = sensitivity;
    }
}

class Mouse
{
public:
    Mouse()
    {
        WFP::onInitEvent() += []()
        {
            using namespace RawMouse;

            auto readFactor = []() { fFactor = FixSettings().Float("MAIN.MouseSensitivity"); };
            readFactor();
            FixSettings().OnChange("MAIN.MouseSensitivity", readFactor);

            // WM_INPUT: are raw reports available, wanted, and is the mouse turning the camera
            auto raw = hook::pattern("40 38 35 ? ? ? ? 0F 84 ? ? ? ? 40 38 35 ? ? ? ? 0F 84 ? ? ? ? 40 38 35");
            bRawAvailable.SetAddress(Engine::Operand<bool>(raw.get_first(3)));
            bRawWanted.SetAddress(Engine::Operand<bool>(raw.get_first(16)));
            bRelative.SetAddress(Engine::Operand<bool>(raw.get_first(29)));

            auto ignoreMove = hook::pattern("40 38 35 ? ? ? ? 74 ? 40 88 35");
            bIgnoreMove.SetAddress(Engine::Operand<uint8_t>(ignoreMove.get_first(3)));

            auto awaitLeave = hook::pattern("40 38 35 ? ? ? ? 75 ? C6 05 ? ? ? ? 01");
            bAwaitingLeave.SetAddress(Engine::Operand<uint8_t>(awaitLeave.get_first(3)));

            auto messages = hook::pattern("48 89 01 48 8D 1D ? ? ? ? 48 89 59 08 48 89 0D ? ? ? ? E9 ? ? ? ? 41 81 C7 00 FF FF FF");
            pMessages = Engine::Operand<InputMessage>(messages.get_first(6));

            auto allocate = hook::pattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B F1 48 8B 0D ? ? ? ? 49 8B D8");
            Allocate = reinterpret_cast<AllocateFn>(allocate.get_first());

            auto handleMessage = hook::pattern("4C 89 4C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 90 01 00 00 48 C7 45 ? ? ? ? FF 48 89 9C 24 D0 01 00 00 4D 8B E0");
            shHandleMessage = safetyhook::create_inline(handleMessage.get_first(), HandleMessage);

            auto placeCursor = hook::pattern("FF 15 ? ? ? ? C6 05 ? ? ? ? 01 E9");
            ProtectedGameRef<SetCursorPosFn> setCursorPos{ Engine::Operand<SetCursorPosFn>(placeCursor.get_first(2)) };
            PlaceCursor = setCursorPos;
            setCursorPos = PlaceGameCursor;

            auto updateCursor = hook::pattern("48 89 5C 24 08 57 48 83 EC 40 48 8B F9 48 8D 4C 24 20 C7 44 24 20");
            bHideCursor.SetAddress(Engine::Operand<bool>(updateCursor.get_first(0xE9), 1));
            shUpdateCursor = safetyhook::create_inline(updateCursor.get_first(), UpdateCursor);

            auto startGame = hook::pattern("44 0F B6 CF 0F B6 CA 44 0F B6 C7 E8 ? ? ? ? 48 8B 5C 24 30 40 88 3D");
            SetHideCursor = reinterpret_cast<SetHideCursorFn>(injector::GetBranchDestination(startGame.get_first(11)).as_int());
            auto restoreCursor = hook::pattern("8B 0D ? ? ? ? 48 8D 15 ? ? ? ? FF C9 48 63 C1 FF C9 0F B6 04 10 88 05");
            nKeptCursors.SetAddress(Engine::Operand<int>(restoreCursor.get_first(2)));
            shRestoreCursor = safetyhook::create_inline(restoreCursor.get_first(), RestoreCursor);
            auto startLoading = hook::pattern("48 8B C4 57 48 81 EC B0 00 00 00 48 C7 40 90 FE FF FF FF 48 89 58 10 48 89 70 20 0F 29 70 E8");
            shStartLoading = safetyhook::create_inline(startLoading.get_first(), StartLoading);

            WFP::onGameProcessEvent() += []() { PassFrame(); };

            auto turn = hook::pattern("48 8B C4 57 41 56 41 57 48 83 EC 50 48 C7 40 ? ? ? ? FF 48 89 58 08 48 89 68 10 48 89 70 18 0F 29 70 ? 0F 29 78 ?");
            auto sensitivity = hook::pattern("F3 0F 10 3D ? ? ? ? 8B 05");
            fSensitivity.SetAddress(Engine::Operand<float>(sensitivity.get_first(4)));
            shTurn = safetyhook::create_inline(turn.get_first(), Turn);

            auto capacity = hook::pattern("F3 0F 10 15 ? ? ? ? 0F 28 CA 41 0F 57 CA F3 0F 10 3E");
            auto rate = hook::pattern("F3 0F 10 15 ? ? ? ? F3 0F 59 15 ? ? ? ? 41 0F 28 DD 41 0F 28 C8 48 8B CE");
            constexpr float Unlimited = 1.0e6f;
            for (auto limit : { capacity.get_first(4), capacity.get_first(0x2B), rate.get_first(4), rate.get_first(0x2D) })
                injector::WriteMemory(Engine::Operand<float>(limit), Unlimited, true);
        };
    }
} Mouse;
