module;

#include <stdafx.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <dbt.h>
#include "FixSettings.hpp"
#include "RawMouse.hpp"
#include "Shared/NFS/StickDeadzone.hpp"

export module Input;

import ComVars;
import Keyboard;
import TexturePack;

import PostFX;

// Gamepads are handled by Xidi (Xidi.32.dll, loaded by the ASI loader). PlayStation and Switch pads use
// Steam Input or DS4Windows. Xidi presents each pad as a "Xidi virtual controller" using its
// XInputNative layout: X/Y = left stick, RotX/RotY = right stick, Z = LT, RotZ = RT, POV = d-pad,
// buttons 1-10 = A B X Y LB RB Back Start LS RS. Without Xidi, Windows shows an Xbox pad to DirectInput
// with the same layout except for the triggers, which share the Z axis: LT above the centre, RT below it.
// This module gives both modern default bindings, proper names in the controls menu, controller button
// prompts in the front end, front end actions for the PC-only hotkeys and the right stick for the camera.
// Other devices (wheels and so on) keep the game's own behaviour.

namespace
{
    // Game input action IDs. A channel's 64-bit action mask has a bit cleared for every pressed action.
    enum Action : uint32_t
    {
        ActionNone = 0x00,
        ActionHandbrake = 0x05,
        ActionNitrous = 0x06,
        ActionShiftUp = 0x07,
        ActionShiftDown = 0x08,
        ActionLookBack = 0x09,
        ActionCamera = 0x0A,
        ActionPause = 0x0C,
        ActionRespot = 0x0E,
        ActionEngage = 0x0F,
        ActionWorldMap = 0x10,
        ActionSMS = 0x11,
        ActionCareerStatistics = 0x12,
        ActionSteerLeft = 0x03,
        ActionSteerRight = 0x04,
        ActionThrottle = 0x01,
        ActionBrake = 0x02,
        ActionMenuSelect = 0x1F,
        ActionMenuHelp = 0x21,          // H
        ActionMenuBack = 0x22,
        ActionMenuCustomise = 0x23,     // C
        ActionMenuButton2 = 0x24,       // ,
        ActionMenuL1 = 0x26,            // [
        ActionMenuR1 = 0x27,            // ]
        ActionMenuPreset = 0x2E,        // P
    };

    // Per-channel input mapping
    namespace Channel
    {
        constexpr size_t ActionMaskLow = 0x08;
        constexpr size_t ActionMaskHigh = 0x0C;
        constexpr size_t ThrottleByte = 0x10;
        constexpr size_t BrakeByte = 0x11;
        constexpr size_t SteerByte = 0x12;
        constexpr size_t PedalsByte = 0x13;
        constexpr size_t ButtonGameAction = 0x18;           // [16]
        constexpr size_t PovGameAction = 0x58;              // [4][4]: down, up, left, right
        constexpr size_t ButtonMenuAction = 0x98;           // [16]
        constexpr size_t PovMenuAction = 0xD8;              // [4][4]
        constexpr size_t ButtonGameActionSecondary = 0x118; // [16]
        constexpr size_t PovGameActionSecondary = 0x158;    // [4][4]
        constexpr size_t ButtonMenuActionSecondary = 0x198; // [16]
        constexpr size_t Index = 0x230;
        constexpr size_t DeviceType = 0x234;
        constexpr size_t ConfigMode = 0x33C;                // the action being bound in the controls menu, 0 if none
        constexpr size_t ConfigSlot = 0x340;                // 1 while its secondary binding is being bound
        constexpr size_t AxisOffset = 0x344;                // [4]: steer, throttle, brake, combined pedals
        constexpr size_t AxisSign = 0x354;                  // [4]
        constexpr size_t AxisEnabled = 0x364;               // [4] bytes
        constexpr size_t CombinedPedals = 0x368;

        constexpr int32_t KeyboardType = 0x13;

        template<typename T> T& At(uintptr_t channel, size_t offset) { return *reinterpret_cast<T*>(channel + offset); }
    }

    constexpr size_t JoyStateSize = 0x110;
    constexpr int MaxJoysticks = 2;

    // DIJOYSTATE2 offsets of the XInputNative mapper
    constexpr DWORD OfsLeftX = 0x00, OfsLeftY = 0x04, OfsLT = 0x08;
    constexpr DWORD OfsRightX = 0x0C, OfsRightY = 0x10, OfsRT = 0x14;
    constexpr DWORD OfsButton0 = 0x30;

    enum PadButton { PadA, PadB, PadX, PadY, PadLB, PadRB, PadBack, PadStart, PadLS, PadRS, PadButtonCount };

    // The game binds actions other than steering and the pedals only to buttons and d-pad directions, and reads
    // 16 buttons. The pad has 10, the others report stick directions and the triggers as buttons, so these can
    // be bound to every action. Left stick left/right steers and the right stick turns the camera.
    enum VirtualButton { PadLeftStickUp = PadButtonCount, PadLeftStickDown, PadRightStickUp, PadRightStickDown, PadLTButton, PadRTButton, PadAllButtonCount };

    IDirectInputDevice8A** Joysticks = nullptr;
    uint8_t** JoyStateCopy = nullptr;

    enum class IconStyle { Xbox, PlayStation, Off };
    const int* pGamepadIcons = nullptr;   // 0 = auto, 1 = Xbox, 2 = PlayStation, 3 = off; also changed in the options menu
    std::atomic<IconStyle> CurrentIconStyle = IconStyle::Xbox;
    std::atomic<bool> bDevicesChanged = false;     // rescan for new game controllers
    std::atomic<bool> bIconStyleOutdated = false;  // detect the icon style again

    enum class PadKind
    {
        None,       // not a gamepad this module knows
        Xidi,       // a Xidi virtual controller, each trigger on its own axis
        XInput,     // an Xbox pad shown to DirectInput by Windows, both triggers on the Z axis
    };

    PadKind GetPadKind(IDirectInputDevice8A* device)
    {
        static std::map<IDirectInputDevice8A*, PadKind> cache;
        static std::mutex mutex;
        if (!device)
            return PadKind::None;

        std::lock_guard lock(mutex);
        if (auto it = cache.find(device); it != cache.end())
            return it->second;

        // Xidi virtual controller instance GUIDs end with "XIDIVC". Pads that Windows also offers through
        // XInput have "IG_" in their device path.
        PadKind kind = PadKind::None;
        DIDEVICEINSTANCEA info = { sizeof(DIDEVICEINSTANCEA) };
        DIPROPGUIDANDPATH path = {};
        path.diph.dwSize = sizeof(DIPROPGUIDANDPATH);
        path.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        path.diph.dwHow = DIPH_DEVICE;
        if (SUCCEEDED(device->GetDeviceInfo(&info)) && memcmp(info.guidInstance.Data4, "XIDIVC", 6) == 0)
            kind = PadKind::Xidi;
        else if (SUCCEEDED(device->GetProperty(DIPROP_GUIDANDPATH, &path.diph)) && (wcsstr(path.wszPath, L"IG_") || wcsstr(path.wszPath, L"ig_")))
            kind = PadKind::XInput;
        cache[device] = kind;
        return kind;
    }

    // The XInput slot of a pad, which Xidi puts into its instance GUID, or -1
    int GetPadSlot(IDirectInputDevice8A* device)
    {
        DIDEVICEINSTANCEA info = { sizeof(DIDEVICEINSTANCEA) };
        return GetPadKind(device) == PadKind::Xidi && SUCCEEDED(device->GetDeviceInfo(&info)) ? int(info.guidInstance.Data1 >> 16) - 1 : -1;
    }

    bool IsGamepad(IDirectInputDevice8A* device)
    {
        return GetPadKind(device) != PadKind::None;
    }

    IDirectInputDevice8A* GetJoystick(int index)
    {
        return (index >= 0 && index < MaxJoysticks) ? Joysticks[index] : nullptr;
    }

    // The stick dead zone from the options, applied by Xidi to an axis of the left or right stick
    void SetStickDeadzone(IDirectInputDevice8A* device, DWORD object, DWORD how, DWORD offset)
    {
        DIPROPDWORD deadzone = {};
        deadzone.diph.dwSize = sizeof(DIPROPDWORD);
        deadzone.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        deadzone.diph.dwObj = object;
        deadzone.diph.dwHow = how;
        deadzone.dwData = WFPStickDeadzone::Property(FixSettings().Float(offset == OfsLeftX || offset == OfsLeftY ? "GAMEPAD.LeftStickDeadzone" : "GAMEPAD.RightStickDeadzone"));
        device->SetProperty(DIPROP_DEADZONE, &deadzone.diph);
    }

    DIJOYSTATE2* GetJoyState(int index)
    {
        return (JoyStateCopy && *JoyStateCopy) ? reinterpret_cast<DIJOYSTATE2*>(*JoyStateCopy + JoyStateSize * index) : nullptr;
    }
}

// Icon style detection
namespace
{
    IconStyle DetectIconStyle()
    {
        switch (*pGamepadIcons)
        {
            case 2: return IconStyle::PlayStation;
            case 3: return IconStyle::Off;
            default: return IconStyle::Xbox;
        }
    }
}

// Input device tracking: prompts follow the last device used
namespace
{
    using SteadyClock = std::chrono::steady_clock;
    SteadyClock::time_point LastPadInput = {};
    IDirectInputDevice8A* LastPad = nullptr;
    SteadyClock::time_point LastKeyboardMouseInput = {};

    bool LastInputWasPad()
    {
        return LastPadInput > LastKeyboardMouseInput;
    }

    struct PadSnapshot
    {
        LONG axes[6] = {};
        DWORD pov = 0xFFFFFFFF;
        BYTE buttons[PadButtonCount] = {};
        bool valid = false;
    } PreviousPad[MaxJoysticks];

    void TrackPadActivity(int index, const DIJOYSTATE2& state)
    {
        constexpr LONG AxisActivity = 2500;
        PadSnapshot now;
        now.valid = true;
        memcpy(now.axes, &state.lX, sizeof(now.axes));
        now.pov = state.rgdwPOV[0];
        memcpy(now.buttons, state.rgbButtons, sizeof(now.buttons));

        auto& before = PreviousPad[index];
        if (!before.valid)
        {
            // The first state is the reference, not input
            before = now;
            return;
        }

        bool active = now.pov != before.pov || memcmp(now.buttons, before.buttons, sizeof(now.buttons)) != 0;
        for (int i = 0; i < 6 && !active; ++i)
            active = std::abs(now.axes[i] - before.axes[i]) > AxisActivity;

        if (active)
        {
            before = now;
            LastPadInput = SteadyClock::now();
            LastPad = GetJoystick(index);
        }
    }
}

// Right stick and mouse, used by the camera
export namespace Input
{
    bool (*AtMainMenu)() = nullptr;

    // The stick dead zones changed in the options menu
    void ApplyStickDeadzone()
    {
        if (!Joysticks)
            return;
        for (int i = 0; i < MaxJoysticks; ++i)
        {
            auto device = GetJoystick(i);
            if (!IsGamepad(device))
                continue;
            for (DWORD offset : { OfsLeftX, OfsLeftY, OfsRightX, OfsRightY })
                SetStickDeadzone(device, offset, DIPH_BYOFFSET, offset);
        }
    }

    // The icon style setting changed
    void RefreshIconStyle()
    {
        bIconStyleOutdated = true;
    }

    struct LookInput
    {
        float stickX = 0.0f;    // -1..1, right is positive
        float stickY = 0.0f;    // -1..1, down is positive
        int mouseX = 0;
        int mouseY = 0;
        bool rawMouse = false;  // the mouse movement is raw input
    };

    LookInput Look;

    // The right stick of each pad. The game reads both of its joysticks every time, also when only one pad is
    // connected: Xidi always offers a virtual controller for each, at rest without a pad.
    struct StickInput
    {
        float x = 0.0f;
        float y = 0.0f;
        float zoom{};
        SteadyClock::time_point updated = {};
    };

    StickInput RightStick[MaxJoysticks] = {};
    bool (*PreviewMouse)(int x, int y, bool left, bool middle, int wheel){};

    // The mouse wheel's movement since the menus last took it
    std::atomic<int> MenuWheel = 0;

    // Called once per camera update; mouse deltas accumulate between calls. The stick pushed furthest turns the
    // camera. A stick only counts while its pad is read: a pad that is unplugged doesn't leave the camera turning.
    LookInput ConsumeLook()
    {
        LookInput result = Look;
        result.rawMouse = RawMouse::Consume(result.mouseX, result.mouseY);
#ifdef ASI_OVERLAY
        DeveloperOverlay::MouseLook(result.mouseX, result.mouseY);
#endif
        if (result.rawMouse && (result.mouseX || result.mouseY))
            LastKeyboardMouseInput = SteadyClock::now();
        for (const auto& stick : RightStick)
        {
            if (SteadyClock::now() - stick.updated <= std::chrono::milliseconds(100) &&
                std::hypot(stick.x, stick.y) > std::hypot(result.stickX, result.stickY))
            {
                result.stickX = stick.x;
                result.stickY = stick.y;
            }
        }
        Look.mouseX = 0;
        Look.mouseY = 0;
        if (DeveloperOverlay::BlocksInput())
            return {};
        return result;
    }

    bool UsingGamepad()
    {
        return LastInputWasPad();
    }

    bool IsXidiPad(int joystick)
    {
        return GetPadKind(GetJoystick(joystick)) == PadKind::Xidi;
    }

    // The XInput slot of the pad used last, or -1
    int PadSlot()
    {
        static IDirectInputDevice8A* pad = nullptr;
        static int slot = -1;
        if (pad != LastPad)
        {
            pad = LastPad;
            slot = GetPadSlot(pad);
        }
        return slot;
    }
}

// Controller button names
namespace
{
    struct PadNames
    {
        const char* buttons[PadButtonCount];
        const char* leftTrigger;
        const char* rightTrigger;
    };

    constexpr PadNames XboxNames = { { "A", "B", "X", "Y", "LB", "RB", "View", "Menu", "LS", "RS" }, "LT", "RT" };
    constexpr PadNames PlayStationNames = { { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "Share", "Options", "L3", "R3" }, "L2", "R2" };

    const PadNames& CurrentNames()
    {
        return CurrentIconStyle == IconStyle::PlayStation ? PlayStationNames : XboxNames;
    }

    const char* ObjectName(DWORD offset)
    {
        const auto& names = CurrentNames();
        switch (offset)
        {
            case OfsLeftX: return "Left Stick";
            case OfsLeftY: return "Left Stick Y";
            case OfsRightX: return "Right Stick";
            case OfsRightY: return "Right Stick Y";
            case OfsLT: return names.leftTrigger;
            case OfsRT: return names.rightTrigger;
            case OfsButton0 + PadLeftStickUp: return "Left Stick Up";
            case OfsButton0 + PadLeftStickDown: return "Left Stick Down";
            case OfsButton0 + PadRightStickUp: return "Right Stick Up";
            case OfsButton0 + PadRightStickDown: return "Right Stick Down";
            case OfsButton0 + PadLTButton: return names.leftTrigger;
            case OfsButton0 + PadRTButton: return names.rightTrigger;
        }

        if (offset >= OfsButton0 && offset < OfsButton0 + PadButtonCount)
            return names.buttons[offset - OfsButton0];

        return nullptr;
    }
}

// Front end button prompts: when a pad was used last, prompts get the controller button in front,
// like on consoles. Matched by text-bible hash, or by the localized text for strings set by code, so
// this works in every language. The button is a "$TEXTURE$" token: the PC font renderer still parses
// these tokens from the console versions, which draw them as images, but skips them. ButtonIcons
// draws them again.
namespace
{
    constexpr uint32_t PromptQuit = 0x1C101778;

    struct Prompt
    {
        uint32_t hash;
        int button;
    };

    constexpr Prompt Prompts[] =
    {
        { PromptQuit, PadBack }, // Quit Game
        { 0x9F1B2C7A, PadA },       // Continue
        { 0xDE02CF84, PadA },
        { 0x1335F0, PadB },         // Back
        { 0x1C0787E6, PadB },
        { 0x933DD695, PadB },
        { 0xB7D0D273, PadY },       // Reset Keys To Default
        { 0x43512519, PadX },       // Activate GPS
        { 0x629B0D0F, PadX },
        { 0x11159F62, PadX },       // Deactivate GPS
        { 0x2A795CD8, PadX },
        { 0x9E067677, PadA },       // Install Package
        { 0x7EFF16C2, PadA },       // Install Part
        { 0x5E0AB884, PadA },       // Install Decal
        { 0xEFDDC126, PadX },       // Delete Tuned Car
        { 0x545C5292, PadB },       // Logoff
        { 0x18127BD, PadX },        // Cancel Changes
        { 0x8D5ABF58, PadX },       // Customize
        { 0xA53039A3, PadX },
        { 0x80AF4FC7, PadX },       // Host LAN Server
        { 0x3B550C71, PadA },       // Read Message
        { 0xE24B4BD5, PadA },
        { 0x4100ADA8, PadX },       // Delete
        { 0x56B00632, PadX },
        { 0x66516470, PadX },
        { 0xBA0E1020, PadX },       // Test N2O Purge
        { 0x4F876B6F, PadA },       // Accept
        { 0xAD89EA7B, PadX },       // Reset to default
        { 0x79AD657F, PadA },       // Select
        { 0x8202C364, PadA },
        { 0x3E9431DC, PadX },       // Open/Close Doors
        { 0xEAA1D5DF, PadX },       // Open/Close Hood
    };

    // Button textures, see ButtonIcons
    constexpr const char* XboxIcons[PadButtonCount] = { "BUTTON_A", "BUTTON_B", "BUTTON_X", "BUTTON_Y", "BUTTON_LB", "BUTTON_RB", "BUTTON_VIEW", "BUTTON_MENU", "BUTTON_LS", "BUTTON_RS" };
    constexpr const char* PlayStationIcons[PadButtonCount] = { "BUTTON_CROSS", "BUTTON_CIRCLE", "BUTTON_SQUARE", "BUTTON_TRIANGLE", "BUTTON_L1", "BUTTON_R1", "BUTTON_SHARE", "BUTTON_OPTIONS", "BUTTON_L3", "BUTTON_R3" };

    // GetLocalizedWideString(buffer, size in bytes, hash)
    bool (__cdecl* GetLocalizedWideString)(wchar_t* buffer, int size, uint32_t hash) = nullptr;

    const Prompt* FindPrompt(uint32_t hash)
    {
        auto it = std::find_if(std::begin(Prompts), std::end(Prompts), [hash](const Prompt& p) { return p.hash == hash; });
        return it != std::end(Prompts) ? &*it : nullptr;
    }

    // Dialog buttons and other strings set by code have no text hash, they're matched by their text
    const Prompt* FindPrompt(const wchar_t* text)
    {
        static std::vector<std::pair<std::wstring, const Prompt*>> texts;
        if (texts.empty())
        {
            for (const auto& prompt : Prompts)
            {
                wchar_t buffer[256] = {};
                if (GetLocalizedWideString(buffer, sizeof(buffer), prompt.hash) && buffer[0])
                    texts.emplace_back(buffer, &prompt);
            }
        }

        auto it = std::find_if(texts.begin(), texts.end(), [text](const auto& entry) { return entry.first == text; });
        return it != texts.end() ? it->second : nullptr;
    }

    // The text of a front end string with the button in front, or nullptr
    const wchar_t* PromptText(uintptr_t feString, const wchar_t* text)
    {
        if (CurrentIconStyle == IconStyle::Off || !text || text[0] == L'$' || !LastInputWasPad())
            return nullptr;

        constexpr size_t LanguageHash = 0x60, Flags = 0x1C;
        const Prompt* prompt = nullptr;
        if ((*reinterpret_cast<uint8_t*>(feString + Flags) & 2) == 0)
            prompt = FindPrompt(*reinterpret_cast<uint32_t*>(feString + LanguageHash));
        if (!prompt)
            prompt = FindPrompt(text);
        if (!prompt)
            return nullptr;

        // The quit dialog uses the same text as the menu hotkey.
        if (prompt->hash == PromptQuit && CurrentDialog != 0)
            return nullptr;

        const auto& icons = CurrentIconStyle == IconStyle::PlayStation ? PlayStationIcons : XboxIcons;
        const char* icon = icons[prompt->button];

        static std::wstring result;
        result = L"$";
        for (const char* c = icon; *c; ++c)
            result += wchar_t(*c);
        result += L"$ ";
        result += text;
        return result.c_str();
    }

    // Strings are only laid out again when they change. When the input switches between pad and
    // keyboard or a dialog opens or closes, all of them are laid out again for a moment.
    bool bLastPromptsForPad = false;
    SteadyClock::time_point RefreshStringsUntil = {};

    void UpdatePromptMode()
    {
        if (bIconStyleOutdated.exchange(false))
            CurrentIconStyle = DetectIconStyle();

        // With the icons off the strings are only laid out again once, to remove the icons
        static IconStyle lastStyle = CurrentIconStyle;
        if (CurrentIconStyle == IconStyle::Off && lastStyle == IconStyle::Off)
            return;

        bool pad = LastInputWasPad();
        bool dialog = CurrentDialog != 0;
        static bool bLastDialog = false;
        if (pad != bLastPromptsForPad || lastStyle != CurrentIconStyle || dialog != bLastDialog)
        {
            bLastPromptsForPad = pad;
            lastStyle = CurrentIconStyle;
            bLastDialog = dialog;
            RefreshStringsUntil = SteadyClock::now() + std::chrono::milliseconds(250);
        }
    }
}

// Button images in front end text, as on consoles: "$BUTTON_A$" draws the BUTTON_A texture in
// place of the token, as big as a line of text. The textures are the DDS files in the "TPKDDS"
// resources, packed into a texture pack in memory and loaded with the game's chunk loader.
namespace ButtonIcons
{
    void* (__cdecl* GetTextureInfo)(uint32_t hash, int returnDefault, int includeUnloaded) = nullptr;
    bool (__cdecl* LoadChunks)(void* data, int size) = nullptr;
    void* AddPoly = nullptr;    // FERenderObject, thiscall (x0, y0, x1, y1, z, u0, v0, u1, v1, color[4], renderInfo, flag) -> poly
    constexpr size_t PolyTexture = 36 * 4;  // texture of a poly, used instead of the render object's texture

    void LoadTextures()
    {
        static bool bLoaded = false;
        if (bLoaded)
            return;
        bLoaded = true;

        auto textures = TexturePack::LoadResourceTextures();
        if (textures.empty())
            return;

        // The texture pack keeps pointing into this memory, so it's never freed
        auto pack = TexturePack::Build(textures, "WFP_NFSU2_BUTTONS");
        auto buffer = static_cast<uint8_t*>(_aligned_malloc(pack.size(), 0x80));
        if (!buffer)
            return;
        memcpy(buffer, pack.data(), pack.size());
        LoadChunks(buffer, int(pack.size()));
    }

    // The texture of a "$NAME$" token, the text pointing at the first '$'
    void* TokenTexture(const wchar_t* text)
    {
        char name[64] = {};
        size_t length = 0;
        for (++text; *text && *text != L'$' && length < sizeof(name) - 1; ++text)
            name[length++] = char(towupper(*text));

        if (length < 7 || strncmp(name, "BUTTON_", 7) != 0)
            return nullptr;

        LoadTextures();
        return GetTextureInfo(bStringHash(name), 0, 0);
    }

    // Consoles draw the button texture centred on the line of text. The PC prompts sit in framed buttons that
    // are too short for a whole line, so icons span the label's letters instead: from the top of the capitals
    // to the bottom of the descenders, the same room the game's own text uses inside the frame.
    // FEngFont: +0x0C RealFont, +0x24 line height, +0x28 glyph offset down. RealFont: +0x0A glyph count,
    // +0x0C flags, +0x14 glyph table offset. Glyph: +0 character, +3 height, +0x0A offset down.
    struct IconBox
    {
        float top = 0.0f;   // below the top of the line
        float size = 0.0f;
    };

    uintptr_t FindGlyph(uintptr_t realFont, wchar_t character)
    {
        int count = *reinterpret_cast<uint16_t*>(realFont + 0x0A);
        size_t stride = (*reinterpret_cast<uint32_t*>(realFont + 0x0C) & 0x40000) ? 16 : 12;
        auto glyphs = realFont + *reinterpret_cast<uint32_t*>(realFont + 0x14);
        if (character - 32 < count && *reinterpret_cast<uint16_t*>(glyphs + stride * (character - 32)) == character)
            return glyphs + stride * (character - 32);
        for (int i = 0; i < count; ++i)
        {
            if (*reinterpret_cast<uint16_t*>(glyphs + stride * i) == character)
                return glyphs + stride * i;
        }
        return 0;
    }

    IconBox IconMetrics(uintptr_t font)
    {
        auto realFont = *reinterpret_cast<uintptr_t*>(font + 0x0C);
        auto capital = FindGlyph(realFont, L'H');
        auto descender = FindGlyph(realFont, L'g');

        // A font without these letters: the whole line
        if (!capital || !descender)
            return { 0.0f, *reinterpret_cast<float*>(font + 0x24) };

        float offset = *reinterpret_cast<float*>(font + 0x28);
        float top = offset + *reinterpret_cast<int8_t*>(capital + 0x0A);
        float bottom = offset + *reinterpret_cast<int8_t*>(descender + 0x0A) + *reinterpret_cast<uint8_t*>(descender + 3);
        return { top, bottom - top };
    }
}

// Controls menu labels for gamepads
namespace
{
    SafetyHookInline shGetJoystickBindingName = {};
    const char* __fastcall GetJoystickBindingName(uintptr_t channel, void* edx, int action, int secondary)
    {
        auto index = Channel::At<int32_t>(channel, Channel::Index);
        auto originalName = [&]() { return shGetJoystickBindingName.unsafe_fastcall<const char*>(channel, edx, action, secondary); };
        if (!IsGamepad(GetJoystick(index)))
            return originalName();

        // With the icons off the menu keeps the game's own names. It has none for the stick directions and
        // triggers bound as buttons.
        bool original = CurrentIconStyle == IconStyle::Off;

        // Same search as the game: axis bindings first, then buttons, then d-pad directions.
        // A secondary binding is the second match.
        bool skipFirst = secondary != 0;
        auto match = [&]() -> bool
        {
            if (skipFirst)
            {
                skipFirst = false;
                return false;
            }
            return true;
        };

        auto enabled = [&](int i) { return Channel::At<uint8_t>(channel, Channel::AxisEnabled + i) != 0; };
        bool combined = Channel::At<uint8_t>(channel, Channel::CombinedPedals) != 0;
        int axis = -1;
        if (enabled(0) && (action == ActionSteerLeft || action == ActionSteerRight)) axis = 0;
        if (enabled(1) && !combined && action == ActionThrottle) axis = 1;
        if (enabled(2) && !combined && action == ActionBrake) axis = 2;
        if (enabled(3) && combined && (action == ActionThrottle || action == ActionBrake)) axis = 3;

        if (axis >= 0 && match())
        {
            if (original)
                return originalName();

            // Without Xidi both triggers are on Z: the lower half is RT
            auto offset = Channel::At<DWORD>(channel, Channel::AxisOffset + axis * 4);
            if (offset == OfsLT && Channel::At<int32_t>(channel, Channel::AxisSign + axis * 4) < 0)
                return CurrentNames().rightTrigger;
            if (auto name = ObjectName(offset))
                return name;
        }

        for (int i = 0; i < 16; ++i)
        {
            if (Channel::At<int32_t>(channel, Channel::ButtonGameAction + i * 4) == action && match())
            {
                if (original && i < PadButtonCount)
                    return originalName();

                if (auto name = ObjectName(OfsButton0 + i))
                    return name;
            }
        }

        static constexpr const char* DpadNames[] = { "D-pad Down", "D-pad Up", "D-pad Left", "D-pad Right" };
        for (int pov = 0; pov < 4; ++pov)
        {
            for (int direction = 0; direction < 4; ++direction)
            {
                if (Channel::At<int32_t>(channel, Channel::PovGameAction + (pov * 4 + direction) * 4) == action && match())
                    return original ? originalName() : DpadNames[direction];
            }
        }

        return "";
    }
}

// Default bindings for gamepads, used when there's no saved configuration and by "Reset Keys To Default"
namespace
{
    void SetDefaultDpad(uintptr_t channel)
    {
        // D-pad as the arrows of the HUD show it: up enters events and shops, right opens the messages, left the
        // world map and down the career statistics. Menu navigation is set up by the game.
        for (int pov = 0; pov < 4; ++pov)
        {
            uint32_t* directions = &Channel::At<uint32_t>(channel, Channel::PovGameAction + pov * 16);
            directions[0] = ActionCareerStatistics;
            directions[1] = ActionEngage;
            directions[2] = ActionWorldMap;
            directions[3] = ActionSMS;

            uint32_t* secondary = &Channel::At<uint32_t>(channel, Channel::PovGameActionSecondary + pov * 16);
            std::fill(secondary, secondary + 4, ActionNone);
        }
    }

    // Profiles store all four POVs. Only upgrade the complete old preset, leaving rebindings alone.
    bool HasLegacyDpad(uintptr_t channel)
    {
        constexpr uint32_t previous[] = { 0x0B, ActionSMS, ActionSteerLeft, ActionSteerRight };
        for (int i = 0; i < 16; ++i)
        {
            if (Channel::At<uint32_t>(channel, Channel::PovGameAction + i * 4) != previous[i % 4] ||
                Channel::At<uint32_t>(channel, Channel::PovGameActionSecondary + i * 4) != ActionNone)
                return false;
        }
        return true;
    }

    SafetyHookInline shSetDefaultJoystickBindings = {};
    char __fastcall SetDefaultJoystickBindings(uintptr_t channel, void* edx)
    {
        char result = shSetDefaultJoystickBindings.unsafe_fastcall<char>(channel, edx);

        auto index = Channel::At<int32_t>(channel, Channel::Index);
        auto kind = GetPadKind(GetJoystick(index));
        if (kind == PadKind::None)
            return result;

        // Left stick steers, RT accelerates, LT brakes and reverses. Without Xidi RT is the lower half of Z.
        Channel::At<DWORD>(channel, Channel::AxisOffset + 0) = OfsLeftX;
        Channel::At<DWORD>(channel, Channel::AxisOffset + 4) = kind == PadKind::Xidi ? OfsRT : OfsLT;
        Channel::At<DWORD>(channel, Channel::AxisOffset + 8) = OfsLT;
        Channel::At<DWORD>(channel, Channel::AxisOffset + 12) = OfsLeftY;
        for (int i = 0; i < 4; ++i)
            Channel::At<int32_t>(channel, Channel::AxisSign + i * 4) = 1;
        if (kind == PadKind::XInput)
            Channel::At<int32_t>(channel, Channel::AxisSign + 4) = -1;
        Channel::At<uint8_t>(channel, Channel::AxisEnabled + 0) = 1;
        Channel::At<uint8_t>(channel, Channel::AxisEnabled + 1) = 1;
        Channel::At<uint8_t>(channel, Channel::AxisEnabled + 2) = 1;
        Channel::At<uint8_t>(channel, Channel::AxisEnabled + 3) = 0;
        Channel::At<uint8_t>(channel, Channel::CombinedPedals) = 0;

        constexpr uint32_t GameActions[PadButtonCount] =
        {
            ActionHandbrake,    // A
            ActionNitrous,      // B
            ActionEngage,       // X: enter events, shops and garages
            ActionCamera,       // Y
            ActionShiftDown,    // LB
            ActionShiftUp,      // RB
            ActionWorldMap,     // Back
            ActionPause,        // Start
            ActionLookBack,     // LS
            ActionRespot,       // RS
        };

        constexpr uint32_t MenuActions[PadButtonCount] =
        {
            ActionMenuSelect,       // A
            ActionMenuBack,         // B
            ActionMenuCustomise,    // X
            ActionMenuPreset,       // Y
            ActionMenuL1,           // LB
            ActionMenuR1,           // RB
            ActionMenuHelp,         // Back
            ActionMenuButton2,      // Start
            ActionNone,             // LS
            ActionNone,             // RS
        };

        for (int i = 0; i < 16; ++i)
        {
            Channel::At<uint32_t>(channel, Channel::ButtonGameAction + i * 4) = i < PadButtonCount ? GameActions[i] : ActionNone;
            Channel::At<uint32_t>(channel, Channel::ButtonMenuAction + i * 4) = i < PadButtonCount ? MenuActions[i] : ActionNone;
            Channel::At<uint32_t>(channel, Channel::ButtonGameActionSecondary + i * 4) = ActionNone;
            Channel::At<uint32_t>(channel, Channel::ButtonMenuActionSecondary + i * 4) = ActionNone;
        }

        SetDefaultDpad(channel);
        return result;
    }
}

// Stick dead zones for gamepads, set when the game enumerates the device's axes
namespace
{
    SafetyHookInline shEnumJoystickObject = {};
    BOOL __stdcall EnumJoystickObject(LPCDIDEVICEOBJECTINSTANCEA object, LPVOID ref)
    {
        BOOL result = shEnumJoystickObject.unsafe_stdcall<BOOL>(object, ref);

        auto device = GetJoystick(int(reinterpret_cast<intptr_t>(ref)));
        if (object && (object->dwType & DIDFT_AXIS) && IsGamepad(device))
        {
            auto ofs = object->dwOfs;
            if (ofs == OfsLeftX || ofs == OfsLeftY || ofs == OfsRightX || ofs == OfsRightY)
                SetStickDeadzone(device, object->dwType, DIPH_BYID, ofs);
        }

        return result;
    }
}

// Send Q to the character hotkey handler on the game thread.
namespace
{
    void* MenuHotkeys = nullptr;
    void* HandleMenuHotkey = nullptr;   // thiscall (character)
    std::atomic<bool> bQuitRequested = false;
    bool bQuitHeld[MaxJoysticks] = {};

    void ProcessQuitRequest()
    {
        if (bQuitRequested.exchange(false))
            reinterpret_cast<void(__thiscall*)(void*, int)>(HandleMenuHotkey)(MenuHotkeys, 'q');
    }
}

// Stick directions and triggers as buttons, added to the pad's state right after the game reads it
namespace
{
    uint8_t* JoyStates = nullptr;                   // the states the game reads, JoyStateSize each
    uintptr_t JoystickChannel[MaxJoysticks] = {};   // the channel of each joystick, to see what it's binding
    bool VirtualPressed[MaxJoysticks][PadAllButtonCount] = {};
    bool FullRangeTriggers[MaxJoysticks] = {};
    bool NewPress[MaxJoysticks] = {};               // a button went down in the last read

    void AddVirtualButtons(int index, DIJOYSTATE2& state)
    {
        auto kind = GetPadKind(GetJoystick(index));
        if (kind == PadKind::None)
            return;

        // Xidi's own XInputNative layout, without this fix's mapper, spreads each trigger over its whole axis: both
        // rest at the minimum. The game would take that for an axis held to one side, so they go from the centre
        // to the maximum, as with the fix's mapper.
        if (kind == PadKind::Xidi)
        {
            if (state.lZ < -5000 && state.lRz < -5000)
                FullRangeTriggers[index] = true;
            if (FullRangeTriggers[index])
            {
                state.lZ = (state.lZ + 10000) / 2;
                state.lRz = (state.lRz + 10000) / 2;
            }
        }

        // While steering or a pedal is being bound, the stick or trigger is bound as an axis
        auto channel = JoystickChannel[index];
        auto binding = channel ? Channel::At<int32_t>(channel, Channel::ConfigMode) : 0;
        bool axisBinding = binding >= ActionThrottle && binding <= ActionSteerRight;

        // Pressed past half way, released below a third
        auto update = [&](int button, LONG value)
        {
            auto& pressed = VirtualPressed[index][button];
            pressed = !axisBinding && value > (pressed ? 3300 : 5000);
            state.rgbButtons[button] = pressed ? 0x80 : 0;
        };
        update(PadLeftStickUp, -state.lY);
        update(PadLeftStickDown, state.lY);
        update(PadRightStickUp, -state.lRy);
        update(PadRightStickDown, state.lRy);
        // Without Xidi both triggers are on Z: LT above the centre, RT below it
        update(PadLTButton, state.lZ);
        update(PadRTButton, kind == PadKind::Xidi ? state.lRz : -state.lZ);
    }

    void UpdateNewPress(int index, const DIJOYSTATE2& state)
    {
        static uint32_t held[MaxJoysticks] = {};
        uint32_t buttons = 0;
        for (int i = 0; i < PadAllButtonCount; ++i)
        {
            if (state.rgbButtons[i] & 0x80)
                buttons |= 1u << i;
        }
        NewPress[index] = (buttons & ~held[index]) != 0;
        held[index] = buttons;
    }
}

// Binding in the controls menu. The game has steering and the pedals on an axis or on buttons and the other
// actions on buttons only. It never takes an axis away from a pedal that is bound to a button, and doesn't know
// that a trigger or stick direction is both an axis and a button. Here a pedal gives up its axis for a button
// like any other binding, and a trigger or stick direction keeps only the action it was bound to last.
namespace
{
    struct AxisInput
    {
        DWORD offset;
        int direction;
    };

    // The axis and direction of a stick direction or trigger that is reported as a button
    std::optional<AxisInput> VirtualButtonAxis(PadKind kind, int button)
    {
        switch (button)
        {
            case PadLeftStickUp: return AxisInput{ OfsLeftY, -1 };
            case PadLeftStickDown: return AxisInput{ OfsLeftY, 1 };
            case PadRightStickUp: return AxisInput{ OfsRightY, -1 };
            case PadRightStickDown: return AxisInput{ OfsRightY, 1 };
            case PadLTButton: return AxisInput{ OfsLT, 1 };
            case PadRTButton: return kind == PadKind::Xidi ? AxisInput{ OfsRT, 1 } : AxisInput{ OfsLT, -1 };
        }
        return std::nullopt;
    }

    uint8_t& AxisEnabled(uintptr_t channel, int axis) { return Channel::At<uint8_t>(channel, Channel::AxisEnabled + axis); }
    DWORD& AxisOffset(uintptr_t channel, int axis) { return Channel::At<DWORD>(channel, Channel::AxisOffset + axis * 4); }
    int32_t& AxisSign(uintptr_t channel, int axis) { return Channel::At<int32_t>(channel, Channel::AxisSign + axis * 4); }

    // Throttle and brake on the two halves of one axis: each gets its half as an axis of its own
    void SplitCombinedPedals(uintptr_t channel)
    {
        auto& combined = Channel::At<uint8_t>(channel, Channel::CombinedPedals);
        if (combined && AxisEnabled(channel, 3))
        {
            AxisOffset(channel, ActionThrottle) = AxisOffset(channel, ActionBrake) = AxisOffset(channel, 3);
            AxisSign(channel, ActionBrake) = AxisSign(channel, 3);
            AxisSign(channel, ActionThrottle) = -AxisSign(channel, 3);
            AxisEnabled(channel, ActionThrottle) = AxisEnabled(channel, ActionBrake) = 1;
            AxisEnabled(channel, 3) = 0;
        }
        combined = 0;
    }

    // The pedals' axes have the numbers of their actions
    void ReleasePedalAxis(uintptr_t channel, int pedal)
    {
        SplitCombinedPedals(channel);
        AxisEnabled(channel, pedal) = 0;
        // The game combines the pedals when one is bound to the other half of the other one's axis, without
        // looking whether that one still has it
        AxisOffset(channel, pedal) = DWORD(-1);
    }

    bool HasAxis(uintptr_t channel, int action)
    {
        if (action == ActionSteerLeft || action == ActionSteerRight)
            return AxisEnabled(channel, 0) != 0;
        if (Channel::At<uint8_t>(channel, Channel::CombinedPedals))
            return AxisEnabled(channel, 3) != 0;
        return AxisEnabled(channel, action) != 0;
    }

    // Before an action goes to a button or d-pad direction; button is -1 for the d-pad
    void ReleaseAxes(uintptr_t channel, int button)
    {
        auto kind = GetPadKind(GetJoystick(Channel::At<int32_t>(channel, Channel::Index)));
        if (kind == PadKind::None)
            return;

        auto action = Channel::At<int32_t>(channel, Channel::ConfigMode);
        if ((action == ActionThrottle || action == ActionBrake) && Channel::At<int32_t>(channel, Channel::ConfigSlot) != 1)
            ReleasePedalAxis(channel, action);

        if (auto input = VirtualButtonAxis(kind, button))
        {
            if (AxisEnabled(channel, 0) && AxisOffset(channel, 0) == input->offset)
                AxisEnabled(channel, 0) = 0;
            if (Channel::At<uint8_t>(channel, Channel::CombinedPedals) && AxisEnabled(channel, 3) && AxisOffset(channel, 3) == input->offset)
                SplitCombinedPedals(channel);
            for (int pedal : { ActionThrottle, ActionBrake })
            {
                if (!Channel::At<uint8_t>(channel, Channel::CombinedPedals) && AxisEnabled(channel, pedal) &&
                    AxisOffset(channel, pedal) == input->offset && AxisSign(channel, pedal) * input->direction > 0)
                    ReleasePedalAxis(channel, pedal);
            }
        }
    }

    SafetyHookInline shBindButton = {};
    int __fastcall BindButton(uintptr_t channel, void* edx, int button)
    {
        ReleaseAxes(channel, button);
        return shBindButton.unsafe_fastcall<int>(channel, edx, button);
    }

    SafetyHookInline shBindPov = {};
    int __fastcall BindPov(uintptr_t channel, void* edx, int pov)
    {
        ReleaseAxes(channel, -1);
        return shBindPov.unsafe_fastcall<int>(channel, edx, pov);
    }

    SafetyHookInline shBindAxis = {};
    int __fastcall BindAxis(uintptr_t channel, void* edx, DWORD offset, int direction)
    {
        auto kind = GetPadKind(GetJoystick(Channel::At<int32_t>(channel, Channel::Index)));
        auto action = Channel::At<int32_t>(channel, Channel::ConfigMode);
        if (kind != PadKind::None && action >= ActionThrottle && action <= ActionSteerRight)
        {
            auto actions = &Channel::At<int32_t>(channel, Channel::ButtonGameAction);
            constexpr int ActionCount = 32;     // the buttons, then the d-pad directions

            // An axis is always the first binding. Without one, the button in the slot being bound makes way for it.
            if (!HasAxis(channel, action))
            {
                int slot = Channel::At<int32_t>(channel, Channel::ConfigSlot) == 1 ? 1 : 0;
                for (int i = 0; i < ActionCount; ++i)
                {
                    if (actions[i] == action && slot-- == 0)
                    {
                        actions[i] = ActionNone;
                        break;
                    }
                }
            }

            bool steering = action == ActionSteerLeft || action == ActionSteerRight;
            for (int button = PadButtonCount; button < PadAllButtonCount; ++button)
            {
                auto input = VirtualButtonAxis(kind, button);
                if (input && input->offset == offset && (steering || input->direction * direction > 0))
                    actions[button] = ActionNone;
            }
        }
        return shBindAxis.unsafe_fastcall<int>(channel, edx, offset, direction);
    }

    // While an action is being bound only the pad of the open page is listened to. The game ends the wait when
    // that pad is unplugged, but Xidi's second controller always looks plugged in: without a pad behind it the
    // menu would wait forever. A press on the other pad ends the wait there.
    void CancelBindingOnIdlePad(uintptr_t channel, uint8_t& cancel)
    {
        int index = Channel::At<int32_t>(channel, Channel::Index);
        if (GetPadKind(GetJoystick(index)) != PadKind::Xidi || NewPress[index])
            return;
        for (int other = 0; other < MaxJoysticks; ++other)
        {
            if (other != index && NewPress[other])
                cancel = 1;
        }
    }
}

// Per-frame processing of a joystick channel, after the game built its action mask and analog bytes
namespace
{
    SteadyClock::time_point LastOverlayPadUpdate{};
    bool OverlayPadActive = false;
    bool bSeenAtRest[MaxJoysticks] = {};
    IDirectInputDevice8A* LastDevice[MaxJoysticks] = {};

    uint8_t AxisToByte(LONG value)
    {
        // -10000..10000 -> 0..254, matching the game's own conversion
        return uint8_t(std::clamp(127 + int(value * 0.0127), 0, 254));
    }

    // Xidi.ini puts each trigger on its own half axis, so a released trigger reads as centred like a stick:
    // the game's own default binding (combined pedals) and the menus never see a trigger as pressed. The game
    // reads a throttle or brake axis as a full axis (minimum = released), which would be half pressed at
    // rest; a trigger or stick direction bound there goes from 0 at rest to 254 when fully pressed.
    void ReadPedals(uintptr_t channel, const DIJOYSTATE2* state)
    {
        if (Channel::At<uint8_t>(channel, Channel::CombinedPedals) && Channel::At<uint8_t>(channel, Channel::AxisEnabled + 3))
            return;

        auto pedal = [&](int axis, size_t byte)
        {
            auto offset = Channel::At<DWORD>(channel, Channel::AxisOffset + axis * 4);
            if (!Channel::At<uint8_t>(channel, Channel::AxisEnabled + axis))
                return;
            auto value = *reinterpret_cast<const LONG*>(reinterpret_cast<const uint8_t*>(state) + offset);
            if (Channel::At<int32_t>(channel, Channel::AxisSign + axis * 4) < 0)
                value = -value;
            Channel::At<uint8_t>(channel, byte) = uint8_t(std::clamp(value * 254 / 10000, 0L, 254L));
        };
        pedal(1, Channel::ThrottleByte);
        pedal(2, Channel::BrakeByte);
    }

    // There are no messages and no world map in a drag race: d-pad directions assigned to them change lanes instead
    const uint8_t* IsDragRace = nullptr;

    void SteerDragRace(uintptr_t channel, DWORD pov)
    {
        constexpr int Racing = 4;   // not the countdown, the pause menu or the results
        auto coordinator = *GameFlowManager::pRaceCoordinator;
        if (!*IsDragRace || nGameState != GameStateRacing || !coordinator || *coordinator != Racing || CurrentDialog || (pov != 9000 && pov != 27000))
            return;

        bool right = pov == 9000;
        auto action = Channel::At<uint32_t>(channel, Channel::PovGameAction + (right ? 3 : 2) * 4);
        if (action != ActionSMS && action != ActionWorldMap)
            return;

        Channel::At<uint32_t>(channel, Channel::ActionMaskLow) |= 1u << action;
        Channel::At<uint8_t>(channel, Channel::SteerByte) = AxisToByte(right ? 10000 : -10000);
    }

    void ProcessJoystickChannel(uintptr_t channel)
    {
        if (Channel::At<int32_t>(channel, Channel::DeviceType) == Channel::KeyboardType)
            return;

        int index = Channel::At<int32_t>(channel, Channel::Index);
        if (index >= 0 && index < MaxJoysticks)
            JoystickChannel[index] = channel;

        if (Channel::At<int32_t>(channel, Channel::ConfigMode) != 0)
            return;
        auto device = GetJoystick(index);
        auto state = GetJoyState(index);
        if (!device || !state)
            return;

        if (LastDevice[index] != device)
        {
            LastDevice[index] = device;
            bSeenAtRest[index] = false;
            PreviousPad[index].valid = false;
        }

        if (!IsGamepad(device))
        {
            // Some devices report a stick or pedal that never returns to the centre. In the front end that
            // reads as the left stick being held up and the menus keep scrolling. Ignore the analog
            // navigation of such a device until it has been seen at rest.
            if (IsFrontEnd() && !bSeenAtRest[index])
            {
                auto& steer = Channel::At<uint8_t>(channel, Channel::SteerByte);
                auto& pedals = Channel::At<uint8_t>(channel, Channel::PedalsByte);
                if (std::abs(int(steer) - 0x80) < 16 && std::abs(int(pedals) - 0x80) < 16)
                    bSeenAtRest[index] = true;
                else
                {
                    steer = 0x80;
                    pedals = 0x80;
                }
            }
            return;
        }

        if (HasLegacyDpad(channel))
            SetDefaultDpad(channel);
        ReadPedals(channel, state);

        // The overlay's pad: A B X Y LB RB Back Start LS RS and the d-pad in its own bits
        uint16_t overlayButtons = 0;
        constexpr uint16_t overlayMapping[] = { 0x4000, 0x2000, 0x8000, 0x1000, 0x400, 0x800, 0x1, 0x8, 0x2, 0x4 };
        for (int button = 0; button < PadButtonCount; ++button)
        {
            if (state->rgbButtons[button] & 0x80)
                overlayButtons |= overlayMapping[button];
        }
        auto pov = state->rgdwPOV[0];
        if (pov != DWORD(-1))
        {
            if (pov >= 31500 || pov <= 4500) overlayButtons |= 0x10;
            if (pov >= 4500 && pov <= 13500) overlayButtons |= 0x20;
            if (pov >= 13500 && pov <= 22500) overlayButtons |= 0x40;
            if (pov >= 22500 && pov <= 31500) overlayButtons |= 0x80;
        }
        if constexpr (WFP::DeveloperOverlay)
        {
            LastOverlayPadUpdate = SteadyClock::now();
            OverlayPadActive = true;
        }
        DeveloperOverlay::Gamepad(overlayButtons, int8_t(std::clamp(state->lX / 79, -127L, 127L)),
            int8_t(std::clamp(state->lY / 79, -127L, 127L)));
        if (DeveloperOverlay::BlocksInput())
            return;
        TrackPadActivity(index, *state);
        unsigned keys = overlayButtons;
        if (state->rgbButtons[PadLTButton] & 0x80) keys |= 0x100;
        if (state->rgbButtons[PadRTButton] & 0x80) keys |= 0x200;
        if (std::abs(state->lX) > 5000 || std::abs(state->lY) > 5000) keys |= 0x10000;
        if (ProfileKeyboard::Pad(keys))
        {
            Channel::At<uint32_t>(channel, Channel::ActionMaskLow) = ~0u;
            Channel::At<uint32_t>(channel, Channel::ActionMaskHigh) = ~0u;
            Channel::At<uint8_t>(channel, Channel::SteerByte) = AxisToByte(overlayButtons & 0x80 ? -10000 : overlayButtons & 0x20 ? 10000 : state->lX);
            Channel::At<uint8_t>(channel, Channel::PedalsByte) = AxisToByte(overlayButtons & 0x10 ? -10000 : overlayButtons & 0x40 ? 10000 : state->lY);
            return;
        }

        SteerDragRace(channel, pov);

        // The right stick drives the camera
        Input::RightStick[index] =
        {
            std::clamp(state->lRx / 10000.0f, -1.0f, 1.0f),
            std::clamp(state->lRy / 10000.0f, -1.0f, 1.0f),
            (state->lZ - (GetPadKind(device) == PadKind::Xidi ? state->lRz : 0)) / 10000.0f,
            SteadyClock::now()
        };

        // Left stick up/down navigates menus the same way combined pedals do
        if (IsFrontEnd())
            Channel::At<uint8_t>(channel, Channel::PedalsByte) = AxisToByte(state->lY);

        bool back = (state->rgbButtons[PadBack] & 0x80) != 0;
        bool quitCombo = (state->rgbButtons[PadLS] & 0x80) && (state->rgbButtons[PadRS] & 0x80);
        if ((back || quitCombo) && Input::AtMainMenu())
        {
            if (back)
                Channel::At<uint32_t>(channel, Channel::ActionMaskHigh) |= 1u << (ActionMenuHelp - 32);
            if (!bQuitHeld[index])
                bQuitRequested = true;
        }
        bQuitHeld[index] = back || quitCombo;
    }
}

class InputModule
{
public:
    InputModule()
    {
        WFP::onInitEvent() += []()
        {
            ProfileKeyboard::Init();
            RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
            FixSettings().OnChange("MAIN.RawInputMouse", []()
            {
                RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
                RawMouse::Clear();
            });
            WFP::onGameProcessEvent() += []()
            {
                ProfileKeyboard::Tick(Input::UsingGamepad(), static_cast<ProfileKeyboard::Icons>(CurrentIconStyle.load()));
                ProcessQuitRequest();
                RawMouse::Update(hWnd.get());
                if (WFP::DeveloperOverlay && OverlayPadActive && SteadyClock::now() - LastOverlayPadUpdate > std::chrono::milliseconds(100))
                {
                    DeveloperOverlay::Gamepad(0, 0, 0);
                    OverlayPadActive = false;
                }
            };
            onWindowMessage() += RawMouse::Message;
            pGamepadIcons = &FixSettings().Int("MAIN.GamepadIcons");
            FixSettings().OnChange("MAIN.GamepadIcons", [] { Input::RefreshIconStyle(); });
            FixSettings().OnChange("GAMEPAD.LeftStickDeadzone", [] { Input::ApplyStickDeadzone(); });
            FixSettings().OnChange("GAMEPAD.RightStickDeadzone", [] { Input::ApplyStickDeadzone(); });
            CurrentIconStyle = DetectIconStyle();

            auto pattern = hook::pattern("83 EC 18 56 8B 74 24 24 8B 04 B5 ? ? ? ? 85 C0 57 74");
            auto joyState = hook::pattern("A3 ? ? ? ? B0 80 89 0D");

            Joysticks = *pattern.get_first<IDirectInputDevice8A**>(11);
            JoyStateCopy = *joyState.get_first<uint8_t**>(1);
            shEnumJoystickObject = safetyhook::create_inline(pattern.get_first(), EnumJoystickObject);

            pattern = hook::pattern("81 EC AC 03 00 00 55 8B E9 8B 85 30 02 00 00");
            shSetDefaultJoystickBindings = safetyhook::create_inline(pattern.get_first(), SetDefaultJoystickBindings);

            pattern = hook::pattern("83 EC 0C 53 55 8B 6C 24 18 8B D9 57 33 C0 B9 4F 00 00 00 BF");
            shGetJoystickBindingName = safetyhook::create_inline(pattern.get_first(), GetJoystickBindingName);

            pattern = hook::pattern("8A 81 64 03 00 00 84 C0 B2 01 74 12 8B 81 3C 03 00 00");
            shBindButton = safetyhook::create_inline(pattern.get_first(), BindButton);
            pattern = hook::pattern("55 56 8B F1 8A 86 64 03 00 00 84 C0 57 B2 01");
            shBindPov = safetyhook::create_inline(pattern.get_first(), BindPov);
            pattern = hook::pattern("8B 54 24 04 53 56 57 8D B9 44 03 00 00");
            shBindAxis = safetyhook::create_inline(pattern.get_first(), BindAxis);

            pattern = hook::pattern("A0 ? ? ? ? 84 C0 56 8B F1 74 ? C7 86 3C 03 00 00 00 00 00 00");
            static auto pCancelBinding = *pattern.get_first<uint8_t*>(1);
            static auto CaptureBindingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                CancelBindingOnIdlePad(regs.ecx, *pCancelBinding);
            });

            // The front end's character hotkeys, called for WM_CHAR when no text field is edited
            pattern = hook::pattern("8B 74 24 08 56 B9 ? ? ? ? E8 ? ? ? ? A0");
            MenuHotkeys = *pattern.get_first<void*>(6);
            HandleMenuHotkey = injector::GetBranchDestination(pattern.get_first(10)).get();

            pattern = hook::pattern("E8 ? ? ? ? 8B 46 08 8B 0D");
            static auto JoystickChannelHook = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
            {
                ProcessJoystickChannel(regs.esi);
                // The overlay takes every device's input while it's open
                if (DeveloperOverlay::BlocksInput())
                {
                    Channel::At<uint32_t>(regs.esi, Channel::ActionMaskLow) = ~0u;
                    Channel::At<uint32_t>(regs.esi, Channel::ActionMaskHigh) = ~0u;
                    Channel::At<uint8_t>(regs.esi, Channel::SteerByte) = 0x80;
                    Channel::At<uint8_t>(regs.esi, Channel::PedalsByte) = 0x80;
#ifdef ASI_OVERLAY
                    Channel::At<uint8_t>(regs.esi, Channel::ThrottleByte) = 0;
                    Channel::At<uint8_t>(regs.esi, Channel::BrakeByte) = 0;
                    if (Channel::At<int32_t>(regs.esi, Channel::DeviceType) == Channel::KeyboardType &&
                        DeveloperOverlay::ResetRequested.exchange(false) && !IsFrontEnd() && !GameFlowManager::IsPaused())
                        Channel::At<uint32_t>(regs.esi, Channel::ActionMaskLow) &= ~(1u << ActionRespot);
#endif
                }
            });

            // Set while the track of a drag race is loaded
            pattern = hook::pattern("8A 0D ? ? ? ? 84 C9 B8 ? ? ? ? 75 08 39 3D ? ? ? ? 74 07 B8");
            IsDragRace = *pattern.get_first<uint8_t*>(2);

            // The game reads the joysticks' states: add the stick directions and triggers as buttons
            pattern = hook::pattern("8D 95 ? ? ? ? 8D 3C 28 8B F2 52 B9 44 00 00 00 89 7C 24 ? F3 A5 8B 04 9D ? ? ? ? 8B 08 68 10 01 00 00 50 FF 51 24 8B F0 85 F6");
            JoyStates = *pattern.get_first<uint8_t*>(2);
            static auto ReadJoystickHook = safetyhook::create_mid(pattern.get_first(41), [](SafetyHookContext& regs)
            {
                int index = int(regs.ebx);
                if (int32_t(regs.eax) >= 0 && index >= 0 && index < MaxJoysticks)
                {
                    auto& state = *reinterpret_cast<DIJOYSTATE2*>(JoyStates + JoyStateSize * index);
                    AddVirtualButtons(index, state);
                    UpdateNewPress(index, state);
                }
            });

            // While the controls menu is open the game enumerates all game controllers every 32 frames to
            // find new ones. That's slow with many HID devices and makes the menu stutter. Only do it after
            // Windows reports a device change.
            pattern = hook::pattern("8B C8 83 E1 1F 40 84 C9");
            static auto RescanDevicesHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
            {
                regs.ecx = bDevicesChanged.exchange(false) ? 0 : 1;
            });

            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                if (msg == WM_DEVICECHANGE && (wParam == DBT_DEVNODES_CHANGED || wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE))
                {
                    bDevicesChanged = true;
                    bIconStyleOutdated = true;
                }
            };

            // FEString rendering, the call to FEngFont::RenderString: text at esp+4, the FEString in esi
            pattern = hook::pattern("8B 4D 10 51 8B 4C 24 ? 57 8D 54 24 ? 52 56 50 8D 44 24 ? 50 E8");
            auto localized = hook::pattern("68 00 08 00 00 52 E8 ? ? ? ? 83 C4 0C 84 C0");
            GetLocalizedWideString = reinterpret_cast<decltype(GetLocalizedWideString)>(injector::GetBranchDestination(localized.get_first(6)).as_int());
            static auto RenderStringHook = safetyhook::create_mid(pattern.get_first(21), [](SafetyHookContext& regs)
            {
                auto& text = *reinterpret_cast<const wchar_t**>(regs.esp + 4);
                if (auto prompt = PromptText(regs.esi, text))
                    text = prompt;
            });

            // FE object rendering: lay strings out again while RefreshStringsUntil hasn't passed
            pattern = hook::pattern("8B 44 24 04 56 57 8B F9 83 78 18 07 75 07 81 48 1C 00 00 00 02");
            static auto RenderObjectHook = safetyhook::create_mid(pattern.get_first(21), [](SafetyHookContext& regs)
            {
                constexpr int32_t TypeString = 2;
                constexpr uint32_t FlagDirty = 0x2000000;
                auto object = regs.eax;
                if (*reinterpret_cast<int32_t*>(object + 0x18) == TypeString && SteadyClock::now() < RefreshStringsUntil)
                    *reinterpret_cast<uint32_t*>(object + 0x1C) |= FlagDirty;
            });

            WFP::onEndScene() += []()
            {
                UpdatePromptMode();
            };

            // Button images in front end text
            {
                auto addPoly = hook::pattern("52 50 E8 ? ? ? ? 83 C4 1C C2 1C 00");
                auto textureInfo = hook::pattern("8B 4F 24 6A 00 6A 01 51 E8 ? ? ? ? 8B 5D 0C");
                auto loadChunks = hook::pattern("8B 4C 24 28 51 53 56 E8 ? ? ? ? 83 C4 0C 5F 5E 5D 32");
                auto render = hook::pattern("8B 4C 24 14 51 55 E8 ? ? ? ? 83 C4 08 8B E8 C6 44 24 54 01");
                auto width = hook::pattern("8B 4C 24 2C 51 57 E8 ? ? ? ? 83 C4 08 8B F8 B3 01");
                ButtonIcons::AddPoly = injector::GetBranchDestination(addPoly.get_first(2)).get();
                ButtonIcons::GetTextureInfo = reinterpret_cast<decltype(ButtonIcons::GetTextureInfo)>(injector::GetBranchDestination(textureInfo.get_first(8)).as_int());
                ButtonIcons::LoadChunks = reinterpret_cast<decltype(ButtonIcons::LoadChunks)>(injector::GetBranchDestination(loadChunks.get_first(7)).as_int());

                // FEngFont::RenderString at a "$...$" token: ebp = text, ebx = font
                static auto RenderTokenHook = safetyhook::create_mid(render.get_first(), [](SafetyHookContext& regs)
                {
                    if (CurrentIconStyle == IconStyle::Off)
                        return;
                    auto texture = ButtonIcons::TokenTexture(reinterpret_cast<const wchar_t*>(regs.ebp));
                    if (!texture)
                        return;

                    auto& x = *reinterpret_cast<float*>(regs.esp + 0x10);
                    float y = *reinterpret_cast<float*>(regs.esp + 0x18);
                    uint32_t flags = *reinterpret_cast<uint32_t*>(regs.esp + 0x14);
                    uint32_t textColor = *reinterpret_cast<uint32_t*>(regs.esp + 0x38);
                    uintptr_t renderObject = *reinterpret_cast<uintptr_t*>(regs.esp + 0x5C);
                    uintptr_t renderInfo = *reinterpret_cast<uintptr_t*>(regs.esp + 0x60);

                    // Same depth as the glyphs
                    bool flag = ((flags >> 8) & 1) != 0;
                    uintptr_t z = 0;
                    if (flag)
                        z = *reinterpret_cast<uintptr_t*>(*reinterpret_cast<uintptr_t*>(*reinterpret_cast<uintptr_t*>(renderObject + 8) + 0x2C) + 0x24);

                    // Colours are halved, 0x80 is full brightness; keep the text's alpha
                    uint32_t color[4];
                    std::fill(std::begin(color), std::end(color), (textColor & 0xFF000000) | 0x808080);

                    auto box = ButtonIcons::IconMetrics(regs.ebx);
                    float top = y + box.top;
                    using AddPolyFn = uintptr_t(__thiscall*)(uintptr_t, float, float, float, float, uintptr_t, float, float, float, float, uint32_t*, uintptr_t, bool);
                    auto poly = reinterpret_cast<AddPolyFn>(ButtonIcons::AddPoly)(renderObject, x, top, x + box.size, top + box.size, z, 0.0f, 0.0f, 1.0f, 1.0f, color, renderInfo, flag);
                    if (poly)
                        *reinterpret_cast<void**>(poly + ButtonIcons::PolyTexture) = texture;
                    x += box.size;
                });

                // FEngFont::GetLineWidth at a token: edi = text, width at esp+0x28, font at esp+0x10
                static auto TokenWidthHook = safetyhook::create_mid(width.get_first(), [](SafetyHookContext& regs)
                {
                    if (CurrentIconStyle != IconStyle::Off && ButtonIcons::TokenTexture(reinterpret_cast<const wchar_t*>(regs.edi)))
                        *reinterpret_cast<float*>(regs.esp + 0x28) += ButtonIcons::IconMetrics(*reinterpret_cast<uintptr_t*>(regs.esp + 0x10)).size;
                });
            }

            // Keyboard and mouse activity switches the prompts back
            pattern = hook::pattern("E8 ? ? ? ? 8B 54 24 ? 8A 4E");
            static auto MouseStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (hWnd != GetForegroundWindow())
                    return;

                struct MouseState { int dx, dy, wheel; uint8_t button; };
                auto state = reinterpret_cast<MouseState*>(regs.esp + 0x8);
                DeveloperOverlay::MouseButton((state->button & 0x80) != 0);
                if (DeveloperOverlay::BlocksInput())
                {
#ifdef ASI_OVERLAY
                    int x = state->dx;
                    int y = state->dy;
                    RawMouse::Consume(x, y);
                    DeveloperOverlay::MouseLook(x, y);
#else
                    RawMouse::Clear();
#endif
                    state->dx = state->dy = state->wheel = 0;
                    state->button = 0;
                    return;
                }
                Input::Look.mouseX += state->dx;
                Input::Look.mouseY += state->dy;
                Input::MenuWheel += state->wheel;
                if (state->dx || state->dy || state->wheel)
                    LastKeyboardMouseInput = SteadyClock::now();
            });

            // The game has converted the cursor to front-end coordinates.
            static auto CursorHook = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
            {
                auto cursor = reinterpret_cast<int*>(regs.esi);
                auto buttons = reinterpret_cast<uint8_t*>(regs.esp + 0x14);
                auto& wheel = *reinterpret_cast<int*>(regs.esp + 0x10);
                if (Input::PreviewMouse && Input::PreviewMouse(cursor[1], cursor[2], buttons[0] & 0x80, buttons[2] & 0x80, wheel))
                    wheel = 0;
            });

            pattern = hook::pattern("85 C0 7D ? 3D ? ? ? ? 74 ? 3D ? ? ? ? 0F 85 ? ? ? ? A1 ? ? ? ? ? ? 50 FF 52 ? 5F 5E 5D 5B 8B E5 5D C3 A0");
            static auto KeyboardStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                // Every device's channel comes through here: only the keyboard's actions are keyboard input
                if (Channel::At<int32_t>(regs.esi, Channel::DeviceType) != Channel::KeyboardType)
                    return;
                if (*reinterpret_cast<int32_t*>(regs.esi + Channel::ActionMaskLow) != -1 || *reinterpret_cast<int32_t*>(regs.esi + Channel::ActionMaskHigh) != -1)
                    LastKeyboardMouseInput = SteadyClock::now();
            });
        };
    }
} InputModule;
