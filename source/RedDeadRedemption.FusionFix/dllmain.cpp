#include "stdafx.h"
#include "FixSettings.hpp"
#include "Shared/FrameLimit.hpp"
#include "Shared/PadInput.hpp"
#include "Shared/WidescreenFixConflict.hpp"
#include "rawinput.hpp"
#ifdef ASI_OVERLAY
#include "Overlay.hpp"
#endif

import NativeMenu;
import SkipMenu;

ASI_SETTINGS_EXPORT(FixSettings())

namespace FramePacing
{
    struct SwapChain
    {
        uint8_t pad[0x70];
        int syncInterval;
        uint8_t pad2[0x9C - 0x74];
        float frameSeconds;
    };

    struct Game
    {
        uint8_t pad[0x34];
        bool loading;
        uint8_t pad2[0x6E8 - 0x35];
        void* movie;
    };

    Game** game;
    uint8_t* frameGeneration;
    uintptr_t present;
    SafetyHookMid waitHook{};

    void Wait(SafetyHookContext& ctx)
    {
        auto chain = reinterpret_cast<SwapChain*>(ctx.rbx);
        auto state = *game;
        if (chain->syncInterval || *frameGeneration || !state || state->loading || state->movie ||
            chain->frameSeconds < 1.0f / 144.5f || chain->frameSeconds > 1.0f / 29.5f)
            return;

        // A missed frame must not shorten the next one by the entire overrun.
        static FrameLimit::Pacer pacer;
        static int64_t last = 0;
        const int rate = static_cast<int>(std::round(1.0f / chain->frameSeconds));
        if (FrameLimit::Now() - last > FrameLimit::Frequency() / rate + FrameLimit::Frequency() / 1000)
            pacer.Reset();
        pacer.Wait(rate);
        last = FrameLimit::Now();
        ctx.rip = present;
    }

    void Init()
    {
        auto load = hook::pattern("48 8B 1D ? ? ? ? 80 7B 34 00 0F 84 ? ? ? ? 48 8B 0D ? ? ? ? 40 32 F6").get_first<uint8_t>();
        game = reinterpret_cast<Game**>(load + 7 + *reinterpret_cast<int32_t*>(load + 3));
        auto set = hook::pattern("48 8D 0D ? ? ? ? 88 15 ? ? ? ? E9 ? ? ? ? CC CC CC CC CC CC CC CC CC CC CC CC CC CC 0F B6 42 5A").get_first<uint8_t>();
        frameGeneration = set + 13 + *reinterpret_cast<int32_t*>(set + 9);

        // The game has already checked the cap. The preceding branch skips the wait and goes to Present.
        auto wait = hook::pattern("0F 86 ? ? ? ? 48 8D 8B 60 01 00 00 E8 ? ? ? ? F3 0F 10 8B 80 01 00 00 0F 5A C9").get_first<uint8_t>(6);
        present = reinterpret_cast<uintptr_t>(wait + *reinterpret_cast<int32_t*>(wait - 4));
        waitHook = safetyhook::create_mid(wait, Wait);
    }
}

namespace rdrFlashIntroHandler
{
    struct FlashIntroHandler
    {
        char unk[17];
        char bLegalsCompleted;
    };

    SafetyHookInline FlashIntroHandlerHook{};
    void __fastcall Update(FlashIntroHandler* smp_Instance)
    {
        // The startup logos count as finished; the title screen follows right away
        smp_Instance->bLegalsCompleted = 1;
    }
}

namespace MouseCursor
{
    struct GameWindow
    {
        uint8_t pad[0xA8];
        bool bCursorShown;
        uint8_t pad2[4];
        bool bActive;
    };

    struct MouseDevice
    {
        uint8_t pad[0x0B];
#ifdef ASI_OVERLAY
        bool bButtons[5];
        uint8_t pad2[0x44 - 0x10];
#else
        bool bButtons[3];
        uint8_t pad2[0x44 - 0x0E];
#endif
        float fDeltaX;
        float fDeltaY;
        float fWheel;
#ifdef ASI_OVERLAY
        int pad3;
        int wheelSteps;
#endif
    };

    // The title screen and other mouse-driven menus keep the pointer up from the moment they open until the mouse is
    // no longer wanted, and pad input doesn't change that. With the intro shown, a pad user has pressed buttons long
    // before the title appears and the menu opens in pad mode; without it, the title opens before the first pad read
    // and the pointer stayed in the middle of the screen. Hide it from the first pad input until the mouse is used.
    bool bPadInUse = false;

    void ReadPad()
    {
        static ULONGLONG nextSearch = 0;
        auto now = GetTickCount64();
        if (now < nextSearch)
            return;

        XINPUT_STATE state{};
        DWORD slot = 0;
        if (!PadInput::Read(state, slot))
        {
            // Polling empty slots is slow; look for a newly connected pad once a second
            nextSearch = now + 1000;
            return;
        }

        auto& pad = state.Gamepad;
        if (pad.wButtons || pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD || pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
            std::abs(pad.sThumbLX) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE || std::abs(pad.sThumbLY) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ||
            std::abs(pad.sThumbRX) > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE || std::abs(pad.sThumbRY) > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE)
        {
            bPadInUse = true;
        }
    }

    SafetyHookInline UpdateCursorHook{};
    void __fastcall UpdateCursor(GameWindow* window)
    {
        RdrMenu::Tick();
        ReadPad();
        if (bPadInUse && window->bActive)
        {
            if (window->bCursorShown)
            {
                while (ShowCursor(FALSE) >= 0)
                    ;
                window->bCursorShown = false;
            }
            // The window has no cursor of its own; the game sets the arrow again when it shows the pointer
            if (GetCursor())
                SetCursor(nullptr);
            return;
        }
        UpdateCursorHook.fastcall(window);
    }

    SafetyHookInline MouseUpdateHook{};
    bool __fastcall MouseUpdate(MouseDevice* mouse)
    {
        auto result = MouseUpdateHook.fastcall<bool>(mouse);
#ifdef ASI_OVERLAY
        if (result)
        {
            RdrDebug::Mouse(mouse->fDeltaX, mouse->fDeltaY, mouse->fWheel, mouse->bButtons);
            if (!mouse->fWheel) mouse->wheelSteps = 0;
        }
#endif
        if (result && (mouse->fDeltaX != 0.0f || mouse->fDeltaY != 0.0f || mouse->fWheel != 0.0f ||
            mouse->bButtons[0] || mouse->bButtons[1] || mouse->bButtons[2]))
        {
            bPadInUse = false;
        }
        return result;
    }

    void Init()
    {
        // Shows or hides the system pointer once per frame and when the window gets or loses focus
        auto pattern = hook::pattern("40 53 48 83 EC 20 80 B9 AD 00 00 00 00 48 8B D9 74 ? 80 B9 B1 00 00 00 00");
        UpdateCursorHook = safetyhook::create_inline(pattern.get_first(), UpdateCursor);

        // Reads the mouse movement and buttons each frame
        pattern = hook::pattern("48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 40 48 83 79 70 00 48 8B F9 75");
        MouseUpdateHook = safetyhook::create_inline(pattern.get_first(), MouseUpdate);
    }
}

void Init()
{
#ifdef ASI_OVERLAY
    RdrDebug::Init();
#endif
    MouseCursor::Init();
    FramePacing::Init();

    // The window's message loop ran until the queue was empty; with a high polling rate mouse the moves kept coming
    // and frames stalled for hundreds of milliseconds. The loop now ends after a mouse move (Windows merges the moves
    // in between), and the game reads the mouse itself, so no movement is lost.
    MessagePumpGuard::Install(GetModuleHandleW(nullptr));
    WFP::onInitEvent().executeAll();
    RdrMenu::Init();

    bool bSkipIntro = FixSettings().Bool("MAIN.SkipIntro");

    if (bSkipIntro)
    {
        // rdrFlashIntroHandler::Update
        auto pattern = hook::pattern("40 56 57 41 57 48 83 EC 30 48 89 6C 24 58 45 33 FF 40 32 ED 48 8B F9 81 79 08 E8 03 00 00");
        rdrFlashIntroHandler::FlashIntroHandlerHook = safetyhook::create_inline(pattern.get_first(), rdrFlashIntroHandler::Update);
    }
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        // The fix was first released as RedDeadRedemption.FusionMod; both hook the intro handler
        if (WidescreenFixConflict::Found({ L"RedDeadRedemption.FusionMod.asi" }))
            return;
        FixSettings();
        asi_settings::LiveLink::Start();
        // rdrFlashIntroHandler::Update
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("40 56 57 41 57 48 83 EC 30 48 89 6C 24 58 45 33 FF 40 32 ED 48 8B F9 81 79 08 E8 03 00 00"));
    });
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        if (!IsUALPresent()) { InitializeASI(); }
    }
#ifdef ASI_OVERLAY
    else if (reason == DLL_PROCESS_DETACH && !lpReserved)
    {
        RdrDebug::Shutdown();
    }
#endif
    return TRUE;
}
