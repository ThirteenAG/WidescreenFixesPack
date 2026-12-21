module;

#include <stdafx.h>
#include "DebugOverlay.hpp"
#include "FixSettings.hpp"
#include "Shared/CursorConfinement.hpp"
#include "Shared/GTAClassic/InputDevices.hpp"
#include <atomic>

export module Input;

import ComVars;
import Camera;
import Quicksave;
import Log;


export namespace GTA2Input
{
    SafetyHookInline PlayerInputHook, MenuInputHook;
    SafetyHookMid GatherHook;
    void* CachedPlayer = nullptr;
    uint32_t CachedNativeButtons = 0;
    void* (__fastcall* GetPed)(void*, int) = nullptr;
    void (__fastcall* ProcessKey)(void*, int, int) = nullptr;
    void (__fastcall* TeleportPed)(void*, int, int, int) = nullptr;
    bool MouseAim = true;
    bool PauseOnFocusLoss = false;
    int RecoveryKey = 'R';
    std::atomic<uint32_t> MenuKeys = 0;
    std::atomic<unsigned> TextKey = 0;
    std::atomic<bool> FocusLost = false;        // Pause on Focus Loss: pause at the next gameplay tick
    void QueueMenuKey(WPARAM key)
    {
        if (!InputDevices::ModernControls) return;
        TextKey = MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC) & 0xFFu;
        switch (key)
        {
        case VK_LEFT: case 'A': MenuKeys.fetch_or(1); break;
        case VK_RIGHT: case 'D': MenuKeys.fetch_or(2); break;
        case VK_UP: case 'W': MenuKeys.fetch_or(4); break;
        case VK_DOWN: case 'S': MenuKeys.fetch_or(8); break;
        case VK_RETURN: MenuKeys.fetch_or(16); break;
        case VK_ESCAPE: MenuKeys.fetch_or(32); break;
        case VK_DELETE: case VK_BACK: MenuKeys.fetch_or(64); break;
        }
    }

    // Vibration when the player is hurt or the player's vehicle is damaged (health: ped +0x216, falls to 0;
    // vehicle damage: +0x74, rises to 32000 when wrecked)
    void Damage(void* ped)
    {
        static void* lastPed = nullptr, * lastCar = nullptr;
        static int16_t health = 0, damage = 0;
        auto car = Field<void*>(ped, 0x16C);
        auto nowHealth = Field<int16_t>(ped, 0x216);
        if (ped == lastPed && nowHealth < health)
            InputDevices::Rumble(std::clamp(0.35f + (health - nowHealth) / 40.0f, 0.35f, 1.0f), 250 + 10 * ULONGLONG(health - nowHealth));
        lastPed = ped;
        health = nowHealth;
        auto nowDamage = car ? Field<int16_t>(car, 0x74) : int16_t(0);
        // Small steps are scraping along a wall: no vibration for them
        if (car && car == lastCar && nowDamage > damage + 40)
            InputDevices::Rumble(std::clamp(0.25f + (nowDamage - damage) / 4000.0f, 0.25f, 1.0f), std::min<ULONGLONG>(600, 150 + (nowDamage - damage) / 10));
        lastCar = car;
        damage = nowDamage;
    }

    struct PadShortcuts
    {
        struct Edges
        {
            WORD pressed, chordPressed;
            bool backReleased;
        };

        Edges Update(WORD buttons, bool active, bool focusLost, bool quitPrompt)
        {
            if (!active || focusLost || !ready)
            {
                ignored = buttons;
                previous = 0;
                backHeld = chordUsed = false;
                ready = active;
                return {};
            }

            ignored &= buttons;
            const WORD current = buttons & ~ignored;
            const bool back = (current & XINPUT_GAMEPAD_BACK) && !quitPrompt;
            constexpr WORD chordMask = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN |
                XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_RIGHT_THUMB | XINPUT_GAMEPAD_START;
            const WORD chord = back ? WORD(current & chordMask) : 0;
            const Edges result{ WORD(current & ~previous), WORD(chord & ~(backHeld ? previous : 0)),
                !quitPrompt && backHeld && !back && !chordUsed };
            chordUsed = back && (chord || (backHeld && chordUsed));
            backHeld = back;
            previous = current;
            return result;
        }

    private:
        WORD ignored = 0, previous = 0;
        bool ready = false, backHeld = false, chordUsed = false;
    };

    void OnFocusLost()
    {
        FocusLost = true;
        GTA2Quicksave::PadRequest = false;
        // The key releases (Alt of Alt+Tab included) go to the other window: drop the held keys, or they stay down
        // and a stuck Alt makes the game ignore Enter and Space
        if (Replay) Field<uint32_t>(Replay, 4) &= ~0xFFFu;
        CachedNativeButtons = 0;
        if (bAltKeyDown.is_initialized()) bAltKeyDown = 0;
    }

    int __fastcall PlayerInput(void* player, int)
    {
        using namespace InputDevices;
        Frontend = false;
        MenuKeys = 0;
        BeginInputFrame();
        Poll();
        CursorConfinement::Frame(Window);
        auto nativeButtons = Field<uint32_t>(player, 4);
        if (CachedPlayer != player) { CachedPlayer = player; CachedNativeButtons = 0; }
        if (Field<uint8_t>(player, 142)) CachedNativeButtons = nativeButtons & 0xFFFu;
        else Field<uint32_t>(player, 4) = CachedNativeButtons;
        // Only the local player; leave network input and replays to the engine.
        auto ped = GetPed(player, 0);
        bool replay = IsReplay(Replay, 0) || Field<int>(Replay, 0x38) == 2;
        bool quitPrompt = Field<uint8_t>(player, 1930) != 0;
#ifdef ASI_OVERLAY
        if (!replay) GTA2Debug::Player(player);
        if (GTA2Debug::Block())
        {
            Field<uint32_t>(player, 4) = CachedNativeButtons = 0;
            auto decoded = PlayerInputHook.thiscall<int>(player);
            Field<uint32_t>(player, 4) = nativeButtons;
            return decoded;
        }
#endif
        const bool focused = Focused();
        const bool focusLost = FocusLost.exchange(false);
        static PadShortcuts shortcuts;
        const auto edges = shortcuts.Update(Pad.Gamepad.wButtons, focused && !replay && PadConnected, focusLost, quitPrompt);
        if (quitPrompt && (edges.pressed & XINPUT_GAMEPAD_A))
            ProcessKey(player, 0, 28);

        // Back alone opens the quit prompt on release. With another button it is a shortcut modifier.
        const bool back = Button(XINPUT_GAMEPAD_BACK) && !quitPrompt;
        const WORD chordPressed = edges.chordPressed;
        if (chordPressed & XINPUT_GAMEPAD_DPAD_UP) fZoom = std::min(fZoom + 1.0f, 10.0f);
        if (chordPressed & XINPUT_GAMEPAD_DPAD_DOWN) fZoom = std::max(fZoom - 1.0f, 0.0f);
        if (chordPressed & XINPUT_GAMEPAD_RIGHT_THUMB) GTA2Camera::Enabled = !GTA2Camera::Enabled;
        if (chordPressed & XINPUT_GAMEPAD_START) GTA2Quicksave::PadRequest = true;
        const bool escape = edges.backReleased || (quitPrompt && (edges.pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_BACK)));
        if (escape) ProcessKey(player, 0, 1);
        static bool pauseKeyHeld = false;
        const bool pauseKeyDown = ModernControls && Key(PauseKey);
        if (focused && !focusLost && !replay && !quitPrompt &&
            (((edges.pressed & XINPUT_GAMEPAD_START) && !back) || (pauseKeyDown && !pauseKeyHeld)))
            ProcessKey(player, 0, 0x40);
        pauseKeyHeld = pauseKeyDown;
        bool paused = pGame && Field<int>(pGame, 0) == 2;
        if (focusLost && PauseOnFocusLoss && ped && !nMultiplayer && !replay &&
            !quitPrompt && !paused)
            ProcessKey(player, 0, 0x40);
        static unsigned inputSamples = 0;
        if (Log::Enabled && Key('W') && inputSamples++ < 8)
        {
            char message[192]{};
            sprintf_s(message, "GTA2 input: ped=%p multiplayer=%u replay=%d paused=%d mode=%d active=%u", ped,
                uint32_t(nMultiplayer), replay, paused, Field<int>(Replay, 0x38), unsigned(Field<uint8_t>(player, 142)));
            Log::Write(message);
        }
        // Byte 142 denotes a new packet, rather than an active player.
        bool playing = Focused() && ped && !nMultiplayer && !replay && !paused && !quitPrompt;
        if (playing)
            Damage(ped);
        UpdateRumble(!playing);
        if (playing)
        {
            auto car = Field<void*>(ped, 0x16C);
            auto object = Field<void*>(ped, 0x168);
            auto [x, y] = Movement(car != nullptr);
            uint32_t buttons = 0;
            if (car)
            {
                if (y < -0.15f || (!StickThrottle && PadConnected && Pad.Gamepad.bRightTrigger > 30)) buttons |= 1;
                if (y > 0.15f || (!StickThrottle && PadConnected && Pad.Gamepad.bLeftTrigger > 30)) buttons |= 2;
                if (x < -0.15f) buttons |= 4;
                if (x > 0.15f) buttons |= 8;
            }
            else if (object)
            {
                auto [aimX, aimY] = Stick(true);
                bool moving = std::hypot(x, y) > 0.15f;
                bool aiming = std::hypot(aimX, aimY) > 0.15f;
                if (!moving && !aiming && ModernControls && MouseAim && (Key(VK_RBUTTON) || Key(VK_LBUTTON)))
                {
                    POINT cursor{}; RECT rect{};
                    if (GetCursorPos(&cursor) && ScreenToClient(Window, &cursor) && GetClientRect(Window, &rect))
                    {
                        aimX = static_cast<float>(cursor.x - rect.right / 2);
                        aimY = static_cast<float>(cursor.y - rect.bottom / 2);
                        aiming = std::hypot(aimX, aimY) > 10.0f;
                    }
                }
                if (moving || aiming)
                {
                    static unsigned samples = 0;
                    if (Log::Enabled && Field<void*>(object, 0x80) && samples++ < 32)
                    {
                        char message[192]{};
                        sprintf_s(message, "GTA2 movement: %.2f,%.2f heading=%d position=%d,%d pad=%d", x, y,
                            Field<int16_t>(object, 0x40), Field<int>(Field<void*>(object, 0x80), 0x14),
                            Field<int>(Field<void*>(object, 0x80), 0x18), PadConnected);
                        Log::Write(message);
                    }
                    // GTA2 headings: 1440 units per turn, zero pointing down the screen,
                    // a heading h facing (sin h, cos h) in screen axes (x right, y down).
                    // Screen directions are relative to the rotated camera view.
                    float dirX = moving ? x : aimX, dirY = moving ? y : aimY;
                    GTA2Camera::ScreenToWorldDirection(dirX, dirY);
                    auto angle = std::atan2(dirX, dirY);
                    auto heading = static_cast<int>(std::lround(angle * (1440.0 / (2.0 * M_PI))));
                    Field<int16_t>(object, 0x40) = static_cast<int16_t>((heading + 1440) % 1440);
                    // Suppress native turn inputs while supplying a world direction.
                    Field<uint32_t>(player, 4) &= ~15u;
                    if (moving) buttons |= 1;
                }
            }
            if (ModernControls && Key(FireKey)) buttons |= 16;
            if (ModernControls && Key(EnterVehicleKey)) buttons |= 32;
            if (ModernControls && Key(JumpKey)) buttons |= 64;
            if (ModernControls && Key(PreviousWeaponKey)) buttons |= 128;
            if (ModernControls && Key(NextWeaponKey)) buttons |= 256;
            if (ModernControls && Key(SpecialKey)) buttons |= 512;
            if (Button(XINPUT_GAMEPAD_X) || (!car && PadConnected && Pad.Gamepad.bRightTrigger > 30)) buttons |= 16;
            if (Button(XINPUT_GAMEPAD_Y) && !back) buttons |= 32;
            if (Button(XINPUT_GAMEPAD_A)) buttons |= 64;
            if (Button(XINPUT_GAMEPAD_LEFT_SHOULDER)) buttons |= 128;
            if (Button(XINPUT_GAMEPAD_RIGHT_SHOULDER)) buttons |= 256;
            if (Button(XINPUT_GAMEPAD_B)) buttons |= 512;
            if (Button(XINPUT_GAMEPAD_LEFT_THUMB)) buttons |= 1024;    // Special 2: held, the stick looks around
            Field<uint32_t>(player, 4) |= buttons;

            if ((edges.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) && !back)
                ProcessKey(player, 0, 0x41);
            static bool recoveryKeyHeld = false;
            const bool recoveryKey = Key(RecoveryKey);
            if (((chordPressed & XINPUT_GAMEPAD_Y) || (recoveryKey && !recoveryKeyHeld && !focusLost)) && (car || object))
            {
                // Ask the engine for ground height and teleport through its native
                // object/vehicle path, without enabling unrelated debug cheats.
                auto physics = car ? car : Field<void*>(object, 0x80);
                if (physics) TeleportPed(ped, 0, Field<int>(physics, 0x14), Field<int>(physics, 0x18));
            }
            recoveryKeyHeld = recoveryKey;
        }
        // The engine retains its input packet between key transitions. Inject
        // only while decoding it, so a released modern key cannot remain latched.
        if (!Focused() || quitPrompt || escape) { Field<uint32_t>(player, 4) = 0; CachedNativeButtons = 0; }
        auto result = PlayerInputHook.thiscall<int>(player);
        Field<uint32_t>(player, 4) = nativeButtons;
        return result;
    }

    void __fastcall MenuInput(void* menu, int)
    {
        using namespace InputDevices;
        // The engine polls DirectInput here; merge controller transitions afterwards.
        MenuInputHook.thiscall<void>(menu);
        BeginInputFrame();
        Poll();
        UpdateRumble(true);
        CursorConfinement::Frame(Window);
        auto queued = MenuKeys.exchange(0);
        auto textKey = TextKey.exchange(0);
#ifdef ASI_OVERLAY
        if (GTA2Debug::Block())
        {
            memset(static_cast<char*>(menu) + 8, 0, 256);
            return;
        }
#endif
        auto page = Field<uint16_t>(menu, 286);
        // Modes 2/3 are native text editing; leave its raw scancodes alone.
        if (Field<int>(menu, 272) != 1)
        {
            queued = 0;
            if (Focused() && Field<int>(menu, 272) == 3 && textKey)
                Field<uint8_t>(menu, 8 + textKey) = 0x80;
            static bool textHeld[3]{};
            const WORD textButtons[] = { XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X };
            const uint8_t textScans[] = { 0x1C, 0x01, 0x0E };
            for (int i = 0; i < 3; ++i)
            {
                bool down = Focused() && Field<int>(menu, 272) == 3 && Button(textButtons[i]);
                if (down && !textHeld[i])
                    Field<uint8_t>(menu, 8 + textScans[i]) = 0x80;
                textHeld[i] = down;
            }
        }
        if (Focused() && (page == 8 || page == 15) &&
            (queued || Button(XINPUT_GAMEPAD_A) || Button(XINPUT_GAMEPAD_B) || Button(XINPUT_GAMEPAD_START)))
            // Movie playback checks the raw DirectInput array instead of the
            // menu action flags. Preserve quick WM_KEYDOWN taps there too.
            Field<uint8_t>(menu, 8) = 0x80; // Unassigned scan code; cannot also quit the next menu.
        if (Focused() && page != 8 && page != 15)
            for (int i = 0; i < 7; ++i)
                if ((queued >> i) & 1)
                {
                    Field<uint8_t>(menu, 51640 + i) = 1;
                    // A WM tap can arrive a frame before DirectInput notices
                    // the same press. Mark it held to prevent a second activation.
                    Field<uint8_t>(menu, 51647 + i) = 0x80;
                }
        static bool held[7]{};
        static DWORD repeat[4]{};
        if (Focused() && PadConnected && Field<int>(menu, 272) == 1)
        {
            auto [x, y] = Stick();
            const bool down[] = {
                x < -0.35f || Button(XINPUT_GAMEPAD_DPAD_LEFT),
                x > 0.35f || Button(XINPUT_GAMEPAD_DPAD_RIGHT),
                y < -0.35f || Button(XINPUT_GAMEPAD_DPAD_UP),
                y > 0.35f || Button(XINPUT_GAMEPAD_DPAD_DOWN),
                Button(XINPUT_GAMEPAD_A), Button(XINPUT_GAMEPAD_B) || Button(XINPUT_GAMEPAD_BACK), Button(XINPUT_GAMEPAD_X)
            };
            auto now = GetTickCount();
            for (int i = 0; i < 7; ++i)
            {
                bool pressed = down[i] && !held[i];
                if (i < 4)
                {
                    if (pressed) repeat[i] = now + 400;
                    else if (down[i] && static_cast<int32_t>(now - repeat[i]) >= 0)
                    {
                        pressed = true;
                        repeat[i] = now + 120;
                    }
                }
                Field<uint8_t>(menu, 51640 + i) |= static_cast<uint8_t>(pressed);
                Field<uint8_t>(menu, 51647 + i) |= static_cast<uint8_t>(down[i]);
                held[i] = down[i];
            }
        }
        else std::fill(std::begin(held), std::end(held), false);
        // Held arrow keys repeat like the pad's; the frontend acts on the first press itself
        static bool keyHeld[4]{};
        static DWORD keyRepeat[4]{};
        const bool keys = Focused() && Field<int>(menu, 272) == 1 && page != 8 && page != 15;
        const int arrows[] = { VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN };
        for (int i = 0; i < 4; ++i)
        {
            const bool down = keys && Key(arrows[i]);
            const auto now = GetTickCount();
            if (down && !keyHeld[i])
                keyRepeat[i] = now + 400;
            else if (down && static_cast<int32_t>(now - keyRepeat[i]) >= 0)
            {
                Field<uint8_t>(menu, 51640 + i) = 1;
                keyRepeat[i] = now + 120;
            }
            keyHeld[i] = down;
        }
        FrontendMenu = static_cast<char*>(menu);
        WFP::onMenuDrawingEvent().executeAll();
    }

    void Install(SettingsReader& ini)
    {
        static auto readOptions = [](SettingsReader& values)
        {
            MouseAim = values.ReadBoolean("INPUT", "MouseAim", true);
            RecoveryKey = values.ReadInteger("MISC", "RecoverPlayerKey", 'R');
            PauseOnFocusLoss = values.ReadBoolean("MAIN", "PauseOnFocusLoss", false);
        };
        readOptions(ini);
        for (auto id : { "MAIN.PauseOnFocusLoss", "INPUT.MouseAim", "MISC.RecoverPlayerKey" })
            FixSettings().OnChange(id, [] { RWGTA::GameThread::Post([] { SettingsReader values; readOptions(values); }); });
        auto requiredLookup0 = hook::pattern("8B 41 68 83 F8 02 74 0C 83 F8 03 74 07 8B 81 C4 02 00 00 C3");
        GetPed = reinterpret_cast<decltype(GetPed)>(requiredLookup0.get_first());
        auto requiredLookup1 = hook::pattern("53 8B 5C 24 08 56 57 8B FB 8B F1 8B 0D ? ? ? ? 81 E7 FF FF 00 00");
        ProcessKey = reinterpret_cast<decltype(ProcessKey)>(requiredLookup1.get_first());
        auto requiredLookup2 = hook::pattern("53 8B 5C 24 08 56 57 8B 7C 24 14 8D 44 24 14 57 8B F1 8B 0D");
        TeleportPed = reinterpret_cast<decltype(TeleportPed)>(requiredLookup2.get_first());
        auto requiredPattern0 = hook::pattern("A1 ? ? ? ? 85 C0 75 ? 8A 41 30");
        nMultiplayer.SetAddress(*requiredPattern0.get_first<uint32_t*>(1));
        auto requiredPattern1 = hook::pattern("8B 0D ? ? ? ? 6A 02 6A 01 E8 ? ? ? ? 5F 5E 5B C2 04 00");
        pGame.SetAddress(*requiredPattern1.get_first<void**>(2));
        auto requiredPattern2 = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? 84 C0 74 22 B9 ? ? ? ?");
        Replay = *requiredPattern2.get_first<void*>(1);
        auto requiredLookup3 = hook::pattern("8B 41 38 83 F8 01 74 08 83 F8 03 74");
        IsReplay = reinterpret_cast<decltype(IsReplay)>(requiredLookup3.get_first());
        auto requiredLookup4 = hook::pattern("56 8B 71 04 8A 51 78 8B C6 24 01 3C 01 0F 94 C0");
        PlayerInputHook = safetyhook::create_inline(requiredLookup4.get_first(), PlayerInput);
        auto requiredLookup5 = hook::pattern("84 C0 74 05 E8 ? ? ? ? 33 C0 47 8A 43 23");
        GatherHook = safetyhook::create_mid(requiredLookup5.get_first(), [](SafetyHookContext& context)
        {
            using namespace InputDevices;
            // Decode every simulation tick, including ticks without a legacy
            // keyboard packet, so modern input and releases are always polled.
            if ((ModernControls || Gamepad) && !nMultiplayer && !IsReplay(Replay, 0) && Field<int>(Replay, 0x38) != 2)
                context.eax = (context.eax & ~255u) | 1u;
        });
        auto requiredPattern3 = hook::pattern("8A 44 24 04 C0 E8 07 A2 ? ? ? ? C2 04 00");
        bAltKeyDown.SetAddress(*requiredPattern3.get_first<uint8_t*>(8));
        auto requiredLookup6 = hook::pattern("53 56 8B F1 32 DB 38 9E 0D 01 00 00 0F 84");
        MenuInputHook = safetyhook::create_inline(requiredLookup6.get_first(), MenuInput);
    }
}
