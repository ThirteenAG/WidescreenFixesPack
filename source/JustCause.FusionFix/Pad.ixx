module;
#include <stdafx.h>
#include "FixSettings.hpp"
#include <Xinput.h>
#include <array>
#include <cctype>
#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include "Shared/ActivePad.hpp"
#include "Shared/RWGTA/FixMenu.hpp"

export module Pad;

// The PC game reads only the keyboard and the mouse. In play the controller presses the keys the player bound to the
// game's actions (the game's own bindings, so changes in Controls apply to the controller too); the bundled Xidi
// (Xidi.32.dll and Xidi.ini next to JustCause.exe) moves the mouse with the right stick and gives the menus their keys.
// While the controller was used last, the key names in the game's texts ("{GUI_OK}" becomes "(RETURN)") name its
// buttons instead; after keyboard or mouse input they name the keys again.
export namespace JCPad
{
    enum Button { A, B, X, Y, LB, RB, LT, RT, LS, RS, Back, Start, Up, Down, Left, Right, DPad, LeftStick, RightStick, Count };

    inline const char* const Names[3][Count] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "BACK", "START", "", "", "", "", "", "", "" },
        { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "L3", "R3", "SHARE", "OPTIONS", "", "", "", "", "", "", "" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "LS", "RS", "-", "+", "", "", "", "", "", "", "" },
    };

    // The game's actions in its texts and the button that sends their default key (Xidi.ini)
    struct Action
    {
        std::string_view name;
        Button button;
    };
    constexpr Action Actions[] =
    {
        { "GUI_OK", A }, { "GUI_NEXT", A }, { "PDA_OK", A }, { "PDA_NEXT", A }, { "SKIP_TUTORIAL", A },
        { "GUI_CANCEL", B }, { "GUI_BACK", B }, { "PDA_CANCEL", B }, { "PDA_PREVIOUS", B },
        { "GUI_UP", Up }, { "GUI_DOWN", Down }, { "GUI_LEFT", Left }, { "GUI_RIGHT", Right },
        { "GUI_DEFAULT", Y }, { "GUI_DELETE", X }, { "GUI_PDA", Back }, { "GUI_PDA_MAP", Back }, { "PDA_POLITICAL_MAP", Back },
        { "MAP", Back }, { "PAUSE", Start }, { "GUI_PAUSE", Start },
        { "FIRE", RT }, { "FIRE_VEHICLE_WEAPON", RT }, { "SHOULDER_CAM", LT }, { "SWITCH_TARGET", LT },
        { "USE_ITEM", A }, { "EXECUTE", A }, { "ENTER_VEHICLE", A }, { "EXIT_VEHICLE", A }, { "SWITCH_WEAPON", A },
        { "PARACHUTE_OPEN_CLOSE", A }, { "PARACHUTE_LAND_ON_VEHICLE", A }, { "STUNTPOS_ENTER_VEHICLE", A }, { "DIVE", A },
        { "PDA_EXTRACTION", A },
        { "JUMP", B }, { "HANDBRAKE", B }, { "STUNTPOS_JUMP_OFF", B }, { "DETACH_GRAPPLE", B },
        { "RELOAD", X }, { "EXIT_TO_STUNTPOS_PARACHUTE", Y }, { "STUNTPOS_TO_PARACHUTE", Y },
        { "WALK", LB }, { "SWIM", LB }, { "ZOOM_IN", LB }, { "HELI_INC_ALTITUDE", LB }, { "PLANE_INC_TRUST", LB },
        { "BIKE_TILT_FORWARD", LB }, { "DEC_GRAPPLE_DISTANCE", LB },
        { "THROW_GRENADE", RB }, { "VEHICLE_CAM", RS },
        { "ZOOM_OUT", Down }, { "HELI_DEC_ALTITUDE", Down }, { "PLANE_DEC_TRUST", Down }, { "BIKE_TILT_BACKWARD", Down },
        { "INC_GRAPPLE_DISTANCE", Down }, { "SOUND_HORN_SIREN", Up },
        { "NEXT_WEAPON", Right }, { "PREV_WEAPON", Left }, { "PREVIOUS_WEAPON", Left },
        { "MOVE_FORWARD", LeftStick }, { "MOVE_BACKWARD", LeftStick }, { "MOVE_LEFT", LeftStick }, { "MOVE_RIGHT", LeftStick },
        { "FORWARD", LeftStick }, { "BACKWARD", LeftStick }, { "LEFT", LeftStick }, { "RIGHT", LeftStick },
        { "ACCELERATE", LeftStick }, { "REVERSE", LeftStick }, { "TURN_LEFT", LeftStick }, { "TURN_RIGHT", LeftStick },
        { "BOAT_FORWARD", LeftStick }, { "BOAT_BACKWARD", LeftStick }, { "BOAT_TURN_LEFT", LeftStick }, { "BOAT_TURN_RIGHT", LeftStick },
        { "HELI_FORWARD", LeftStick }, { "HELI_BACKWARD", LeftStick }, { "HELI_TURN_LEFT", LeftStick }, { "HELI_TURN_RIGHT", LeftStick },
        { "PLANE_PITCH_UP", LeftStick }, { "PLANE_PITCH_DOWN", LeftStick }, { "PLANE_TURN_LEFT", LeftStick }, { "PLANE_TURN_RIGHT", LeftStick },
        { "MAP_SCROLL_UP", LeftStick }, { "MAP_SCROLL_DOWN", LeftStick }, { "MAP_SCROLL_LEFT", LeftStick }, { "MAP_SCROLL_RIGHT", LeftStick },
        { "LOOK_UP", RightStick }, { "LOOK_DOWN", RightStick }, { "LOOK_LEFT", RightStick }, { "LOOK_RIGHT", RightStick },
    };

    // Texts the game already wrote with key names ("(E) START MISSION"): the names of the keys the controller sends in
    // play, in the game's languages (English, French, German, Spanish, Italian)
    struct KeyName
    {
        Button button;
        const char* names[5];
    };
    inline const KeyName KeyNames[] =
    {
        { A, { "(E)", "(E)", "(E)", "(E)", "(E)" } },
        { B, { "(SPACE)", "(ESPACE)", "(LEERTASTE)", "(Espacio)", "(SPAZIO)" } },
        { X, { "(R)", "(R)", "(R)", "(R)", "(R)" } },
        { Y, { "(F)", "(F)", "(F)", "(F)", "(F)" } },
        { LB, { "(LEFT SHIFT)", "(MAJ GAUCHE)", "(UMSCHALTTASTE LINKS)", "(May\xFAs. Izq.)", "(MAIUSC SX)" } },
        { RB, { "(G)", "(G)", "(G)", "(G)", "(G)" } },
        { RS, { "(B)", "(B)", "(B)", "(B)", "(B)" } },
        { Up, { "(Q)", "(A)", "(Q)", "(Q)", "(Q)" } },
        { Down, { "(LEFT CONTROL)", "(CTRL GAUCHE)", "(STRG LINKS)", "(Control izqda.)", "(CTRL SX)" } },
        { Right, { "(M. WHEEL UP)", "(MOLETTE SOURIS HAUT)", "(MAUSRAD HOCH)", "(Rueda rat\xF3n atr\xE1s)", "(ROTELL. MOUSE GI\xD9)" } },
        { Left, { "(M. WHEEL DOWN)", "(MOLETTE SOURIS BAS)", "(MAUSRAD RUNTER)", "(Rueda rat\xF3n adelante)", "(ROTELL. MOUSE SU)" } },
        { RT, { "(MOUSE BUTTON 1)", "(BOUTON SOURIS 1)", "(MAUSTASTE 1)", "(Bot\xF3n izqdo. rat\xF3n)", "(PULSANTE SX MOUSE)" } },
        { LT, { "(MOUSE BUTTON 2)", "(BOUTON SOURIS 2)", "(MAUSTASTE 2)", "(Bot\xF3n dcho. rat\xF3n)", "(PULSANTE DX MOUSE)" } },
        { Back, { "(M)", "(,)", "(M)", "(M)", "(M)" } },
        { Start, { "(ESCAPE)", "(ECHAP)", "(ESC)", "(ESC)", "(ESC)" } },
        { A, { "(RETURN)", "(ENTREE)", "(EINGABE)", "(INTRO)", "(INVIO)" } },
        { LeftStick, { "(W)", "(Z)", "(W)", "(W)", "(W)" } },
        { LeftStick, { "(A)", "(Q)", "(A)", "(A)", "(A)" } },
        { LeftStick, { "(S)", "(S)", "(S)", "(S)", "(S)" } },
        { LeftStick, { "(D)", "(D)", "(D)", "(D)", "(D)" } },
        { RightStick, { "(MOUSE)", "(SOURIS)", "(MAUS)", "(Rat\xF3n)", "(MOUSE)" } },
    };
    inline int GameLanguage = 0;

    inline std::atomic_bool PadLast{ false };
    inline constexpr const wchar_t* Main = L"Main";
    inline constexpr const wchar_t* Menu = L"Menu";
    inline std::atomic<const wchar_t*> Profile{ Menu };
    inline HWND Window = nullptr;
    inline std::atomic_int IconSet{};
    inline std::atomic<uint32_t> Generation{ 1 };
    inline ULONGLONG PadActive{};
    inline PadInput::ActivePad Reader;
    // Xidi's time of the last controller input, kept by its own polling thread
    inline uint64_t (*LastActivity)(unsigned){};
    inline uint64_t SeenActivity{};
    // The game's language for the names of the sticks and the D-pad, and its code page
    inline std::function<std::string(const std::string&)> Text;

    inline bool Pad() { return PadLast.load(std::memory_order_relaxed); }

    // The game's bindings: a map of action number to key code
    inline uintptr_t* InputSystem = nullptr;
    constexpr size_t BindingsOffset = 0x37C;

    inline int Bound(int action)
    {
        if (!InputSystem || !*InputSystem)
            return -1;
        const auto head = *reinterpret_cast<const uintptr_t*>(*InputSystem + BindingsOffset + 4);
        if (!head)
            return -1;
        // Tree nodes: left, parent, right, action, key, colour, end marker
        auto node = *reinterpret_cast<const uintptr_t*>(head + 4);
        uintptr_t found = head;
        while (node && !*reinterpret_cast<const uint8_t*>(node + 21))
        {
            if (*reinterpret_cast<const int*>(node + 12) < action)
                node = *reinterpret_cast<const uintptr_t*>(node + 8);
            else
            {
                found = node;
                node = *reinterpret_cast<const uintptr_t*>(node);
            }
        }
        if (found == head || *reinterpret_cast<const int*>(found + 12) != action)
            return -1;
        return *reinterpret_cast<const int*>(found + 16);
    }

    // The game's key codes: letters, digits, F1-F12, then the other keys; 103 on are the mouse's
    constexpr uint8_t KeyCodes[] =
    {
        0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
        0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
        0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
        0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58,
        0x39, 0x0E, 0x1C, 0x2A, 0x36, 0x1D, 0x9D, 0xC8, 0xD0, 0xCB, 0xCD, 0x4E, 0x0C, 0x4A, 0x01, 0x0D, 0x0E, 0x0F,
        0x1A, 0x1B, 0x27, 0x28, 0x29, 0x2B, 0x33, 0x34, 0x35, 0x37, 0xB5, 0x38, 0x3A, 0x45, 0x46, 0xC5, 0x53, 0x9C,
        0xB8, 0xC7, 0xCF, 0xC9, 0xD1, 0xD2, 0xD3, 0xDB, 0xDC,
        0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49, 0x52,
    };
    enum MouseCode { WheelUp = 107, WheelDown, Mouse1, Mouse2, Mouse3 };

    // Play: the controller's controls and the game's actions they do
    enum Control { CA, CB, CX, CY, CLB, CRB, CLT, CRT, CRS, CUp, CDown, CLeft, CRight, CBack, CStart, CStickUp, CStickDown,
        CStickLeft, CStickRight, ControlCount };
    struct Play
    {
        Control control;
        std::array<int8_t, 8> actions;
    };
    constexpr Play PlayActions[] =
    {
        { CA, { 35, 34, 42, 68, 69, 72, 73, 114 } }, { CB, { 32, 40, 70, 77, -1, -1, -1, -1 } },
        { CX, { 14, -1, -1, -1, -1, -1, -1, -1 } }, { CY, { 43, 71, -1, -1, -1, -1, -1, -1 } },
        { CLB, { 31, 74, 79, 52, 61, 44, 76, -1 } }, { CRB, { 13, -1, -1, -1, -1, -1, -1, -1 } },
        { CLT, { 9, 10, -1, -1, -1, -1, -1, -1 } }, { CRT, { 11, 12, -1, -1, -1, -1, -1, -1 } },
        { CRS, { 8, -1, -1, -1, -1, -1, -1, -1 } }, { CUp, { 41, -1, -1, -1, -1, -1, -1, -1 } },
        { CDown, { 80, 53, 62, 45, 75, -1, -1, -1 } }, { CLeft, { 16, -1, -1, -1, -1, -1, -1, -1 } },
        { CRight, { 15, -1, -1, -1, -1, -1, -1, -1 } }, { CBack, { 1, -1, -1, -1, -1, -1, -1, -1 } },
        { CStart, { 0, -1, -1, -1, -1, -1, -1, -1 } }, { CStickUp, { 27, 36, 46, 63, 56, 67, -1, -1 } },
        { CStickDown, { 28, 37, 47, 64, 55, -1, -1, -1 } }, { CStickLeft, { 29, 38, 48, 65, 57, -1, -1, -1 } },
        { CStickRight, { 30, 39, 49, 66, 58, -1, -1, -1 } },
    };

    // The controls held this frame (play only) and the keys and mouse buttons they press
    inline std::array<bool, ControlCount> Held{};
    inline std::array<bool, 256> Keys{};
    inline std::array<bool, 3> MouseButtons{};
    inline int Wheel = 0;

    inline void PressAction(int action, bool edge)
    {
        const int code = Bound(action);
        if (code < 0)
            return;
        if (code < int(std::size(KeyCodes)))
            Keys[KeyCodes[code]] = true;
        else if (code == Mouse1 || code == Mouse2 || code == Mouse3)
            MouseButtons[code - Mouse1] = true;
        else if (edge && (code == WheelUp || code == WheelDown))
            Wheel += code == WheelUp ? 120 : -120;
    }

    inline void UpdatePlay(const XINPUT_GAMEPAD& pad, bool playing)
    {
        std::array<bool, ControlCount> held{};
        if (playing)
        {
            const auto button = [&](WORD mask) { return (pad.wButtons & mask) != 0; };
            held[CA] = button(XINPUT_GAMEPAD_A);
            held[CB] = button(XINPUT_GAMEPAD_B);
            held[CX] = button(XINPUT_GAMEPAD_X);
            held[CY] = button(XINPUT_GAMEPAD_Y);
            held[CLB] = button(XINPUT_GAMEPAD_LEFT_SHOULDER);
            held[CRB] = button(XINPUT_GAMEPAD_RIGHT_SHOULDER);
            held[CLT] = pad.bLeftTrigger > 64;
            held[CRT] = pad.bRightTrigger > 64;
            held[CRS] = button(XINPUT_GAMEPAD_RIGHT_THUMB);
            held[CUp] = button(XINPUT_GAMEPAD_DPAD_UP);
            held[CDown] = button(XINPUT_GAMEPAD_DPAD_DOWN);
            held[CLeft] = button(XINPUT_GAMEPAD_DPAD_LEFT);
            held[CRight] = button(XINPUT_GAMEPAD_DPAD_RIGHT);
            held[CBack] = button(XINPUT_GAMEPAD_BACK);
            held[CStart] = button(XINPUT_GAMEPAD_START);
            constexpr int threshold = 16000;
            held[CStickUp] = pad.sThumbLY > threshold;
            held[CStickDown] = pad.sThumbLY < -threshold;
            held[CStickLeft] = pad.sThumbLX < -threshold;
            held[CStickRight] = pad.sThumbLX > threshold;
        }
        Keys.fill(false);
        MouseButtons.fill(false);
        for (const auto& play : PlayActions)
        {
            if (!held[play.control])
                continue;
            const bool edge = !Held[play.control];
            for (const int action : play.actions)
            {
                if (action >= 0)
                    PressAction(action, edge);
            }
        }
        Held = held;
    }

    // The game's DirectInput reads: the keyboard's keys and the mouse's buttons and wheel
    inline void Keyboard(uint8_t* state)
    {
        for (size_t i = 0; i < Keys.size(); ++i)
        {
            if (Keys[i])
                state[i] |= 0x80;
        }
    }

    inline void Mouse(uint8_t* state, size_t size)
    {
        if (size < 16)
            return;
        *reinterpret_cast<LONG*>(state + 8) += std::exchange(Wheel, 0);
        for (size_t i = 0; i < MouseButtons.size(); ++i)
        {
            if (MouseButtons[i])
                state[12 + i] |= 0x80;
        }
    }

    inline ULONGLONG PadTime()
    {
        ULONGLONG time = PadActive;
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            time = std::max<ULONGLONG>(time, LastActivity(i));
        return time;
    }

    inline void SetPad(bool pad)
    {
        if (PadLast.exchange(pad, std::memory_order_relaxed) != pad)
            Generation.fetch_add(1, std::memory_order_relaxed);
    }

    inline std::string Name(Button button)
    {
        switch (button)
        {
            case Up: return Text("pad.dpad") + " " + Text("pad.up");
            case Down: return Text("pad.dpad") + " " + Text("pad.down");
            case Left: return Text("pad.dpad") + " " + Text("pad.left");
            case Right: return Text("pad.dpad") + " " + Text("pad.right");
            case DPad: return Text("pad.dpad");
            case LeftStick: return Text("pad.leftstick");
            case RightStick: return Text("pad.rightstick");
            default: return Names[IconSet.load(std::memory_order_relaxed)][button];
        }
    }

    inline const Action* Find(std::string_view token)
    {
        for (const auto& action : Actions)
        {
            if (action.name == token)
                return &action;
        }
        return nullptr;
    }

    // A game text with the actions' tokens replaced by the controller's buttons while it was used last; a pair of
    // opposite D-pad directions ("{GUI_LEFT} {GUI_RIGHT}") becomes the D-pad
    // The title screen's "PRESS ENTER"; the console versions' "PRESS START BUTTON" while the controller was used last
    constexpr std::string_view TitleText = "fe_menuitem_87";
    constexpr std::string_view PadTitleText = "gui_fe_1_a";

    inline bool HasKeyName(std::string_view text)
    {
        if (text.find('(') == std::string_view::npos)
            return false;
        for (const auto& key : KeyNames)
        {
            if (text.find(key.names[GameLanguage]) != std::string_view::npos)
                return true;
        }
        return false;
    }

    inline bool NamesKeys(std::string_view text)
    {
        return text.find('{') != std::string_view::npos || text == TitleText || HasKeyName(text);
    }

    inline std::string Name(Button button);

    // The controller's button that does what a key is bound to in play
    inline Button ButtonForKey(int code)
    {
        constexpr Button buttons[] = { A, B, X, Y, LB, RB, LT, RT, RS, Up, Down, Left, Right, Back, Start, LeftStick,
            LeftStick, LeftStick, LeftStick };
        if (code < 0)
            return Count;
        for (const auto& play : PlayActions)
        {
            for (const int action : play.actions)
            {
                if (action >= 0 && Bound(action) == code)
                    return buttons[play.control];
            }
        }
        return Count;
    }

    // The Controls page: the controller's button of an action, empty when it has none (the number keys)
    inline std::string ActionButton(int action)
    {
        constexpr Button buttons[] = { A, B, X, Y, LB, RB, LT, RT, RS, Up, Down, Left, Right, Back, Start, LeftStick,
            LeftStick, LeftStick, LeftStick };
        if (action == 89)
            return "(" + Name(Back) + ")";
        if (action >= 3 && action <= 6)
            return "(" + Name(RightStick) + ")";
        for (const auto& play : PlayActions)
        {
            for (const int item : play.actions)
            {
                if (item == action)
                    return "(" + Name(buttons[play.control]) + ")";
            }
        }
        return {};
    }

    inline std::string ExpandKeys(const std::string& text)
    {
        std::string out;
        for (size_t at = 0; at < text.size();)
        {
            const KeyName* found = nullptr;
            // A letter or digit: the control whose action the key is bound to now
            if (text[at] == '(' && at + 2 < text.size() && text[at + 2] == ')' && std::isalnum(uint8_t(text[at + 1])))
            {
                const char c = text[at + 1];
                const int code = c >= 'A' && c <= 'Z' ? c - 'A' : c >= '1' && c <= '9' ? 26 + c - '1' : c == '0' ? 35 : -1;
                if (const auto button = ButtonForKey(code); button != Count)
                {
                    out += "(" + Name(button) + ")";
                    at += 3;
                    continue;
                }
            }
            if (text[at] == '(')
            {
                for (const auto& key : KeyNames)
                {
                    if (std::string_view(text).substr(at).starts_with(key.names[GameLanguage]))
                    {
                        found = &key;
                        break;
                    }
                }
            }
            if (!found)
            {
                out += text[at++];
                continue;
            }
            out += "(" + Name(found->button) + ")";
            at += std::strlen(found->names[GameLanguage]);
        }
        return out;
    }

    inline std::string Expand(const std::string& text)
    {
        if (!Pad() || !NamesKeys(text))
            return text;
        if (text == TitleText)
            return std::string(PadTitleText);
        if (text.find('{') == std::string::npos)
            return ExpandKeys(text);
        std::string out;
        size_t at = 0;
        while (at < text.size())
        {
            const auto open = text.find('{', at);
            const auto close = open == std::string::npos ? open : text.find('}', open);
            if (close == std::string::npos)
            {
                out.append(text, at, std::string::npos);
                break;
            }
            out.append(text, at, open - at);
            const auto action = Find(std::string_view(text).substr(open + 1, close - open - 1));
            if (!action)
            {
                out.append(text, open, close + 1 - open);
                at = close + 1;
                continue;
            }
            auto button = action->button;
            at = close + 1;
            if (button == Left || button == Up)
            {
                // "{GUI_LEFT} {GUI_RIGHT}" and "{GUI_UP} {GUI_DOWN}"
                const auto next = text.find('{', at);
                const auto nextClose = next == std::string::npos ? next : text.find('}', next);
                if (nextClose != std::string::npos && text.find_first_not_of(' ', at) == next)
                {
                    const auto other = Find(std::string_view(text).substr(next + 1, nextClose - next - 1));
                    if (other && other->button == (button == Left ? Right : Down))
                    {
                        button = DPad;
                        at = nextClose + 1;
                    }
                }
            }
            if (button == LeftStick || button == RightStick)
            {
                // Several directions of one stick name it once ("{MOVE_FORWARD} {MOVE_BACKWARD}")
                const auto name = "(" + Name(button) + ")";
                if (out.size() >= name.size() + 1 && out.ends_with(name + " "))
                {
                    out.pop_back();
                    continue;
                }
            }
            out += "(" + Name(button) + ")";
        }
        return out;
    }

    inline void Poll()
    {
        if (const auto time = PadTime(); time > SeenActivity)
        {
            SeenActivity = time;
            SetPad(true);
        }
        XINPUT_STATE state{};
        if (!Reader.Read(state))
        {
            UpdatePlay({}, false);
            return;
        }
        const auto& pad = state.Gamepad;
        UpdatePlay(pad, Profile.load(std::memory_order_relaxed) == Main && GetForegroundWindow() == Window);
        const auto moved = [](SHORT value) { return std::abs(int(value)) > 12000; };
        if (pad.wButtons || pad.bLeftTrigger > 40 || pad.bRightTrigger > 40 || moved(pad.sThumbLX) || moved(pad.sThumbLY) ||
            moved(pad.sThumbRX) || moved(pad.sThumbRY))
        {
            PadActive = GetTickCount64();
            SetPad(true);
        }
    }

    // Keys and mouse buttons of the game window; Xidi's own keys and mouse buttons come at the time of the controller
    // input they stand for, so only input that came without controller input counts
    inline void Input(UINT message)
    {
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_MOUSEWHEEL:
                if (Pad() && int32_t(GetMessageTime() - DWORD(PadTime())) > 300)
                    SetPad(false);
                break;
        }
    }

    // Once per frame, on the game's thread
    inline void Frame(HWND window, bool menu)
    {
        Window = window;
        Profile.store(menu ? Menu : Main, std::memory_order_relaxed);
        Poll();
    }

    inline void LoadXidi()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
        const auto library = std::filesystem::path(path).parent_path() / L"Xidi.32.dll";
        const auto xidi = LoadLibraryW(library.c_str());
        if (!xidi)
            return;
        using RegisterProfileCallback = bool (*)(const wchar_t* (*)());
        using SendVibration = bool (*)(short, unsigned short, unsigned short);
        if (const auto registerCallback = reinterpret_cast<RegisterProfileCallback>(GetProcAddress(xidi, "XidiRegisterProfileCallback")))
            registerCallback([]() { return Profile.load(std::memory_order_relaxed); });
        // The game opens no controller device itself: this starts Xidi's controller polling
        if (const auto vibration = reinterpret_cast<SendVibration>(GetProcAddress(xidi, "XidiSendVibration")))
            vibration(-1, 0, 0);
        LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
    }

    inline void Init(std::function<std::string(const std::string&)> text, std::string_view language)
    {
        Text = std::move(text);
        constexpr std::string_view languages[] = { "en", "fr", "de", "es", "it" };
        for (int i = 0; i < 5; ++i)
        {
            if (language.starts_with(languages[i]))
                GameLanguage = i;
        }
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            IconSet.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
            Generation.fetch_add(1, std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);
        LoadXidi();

        // The input system, which holds the bindings
        auto bindings = hook::pattern("A1 ? ? ? ? 89 45 B4 8B 4D B4 81 C1 7C 03 00 00 51 8D 4D E8 E8").count(2);
        InputSystem = *bindings.get(0).get<uintptr_t*>(1);
    }
}
