module;

#include <stdafx.h>
#include "usercall.hpp"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <dbt.h>
#include "FixSettings.hpp"
#include "RawMouse.hpp"
#include "Shared/PadInput.hpp"
#include "Shared/NFS/StickDeadzone.hpp"

export module Input;

import ComVars;
import TexturePack;
import Keyboard;

import PostFX;

using namespace usercall;

// Gamepads are handled by Xidi (Xidi.32.dll, loaded by the ASI loader). PlayStation and Switch pads use
// Steam Input or DS4Windows. Xidi presents each pad as a "Xidi virtual controller" using its
// XInputNative layout: X/Y = left stick, RotX/RotY = right stick, Z = LT, RotZ = RT, POV = d-pad,
// buttons 1-10 = A B X Y LB RB Back Start LS RS. Without Xidi, Windows shows an Xbox pad to DirectInput
// with the same layout except for the triggers, which share the Z axis: LT above the centre, RT below it.
// This module gives both modern default bindings,
// proper names in the controls menu, button icons, front end actions for the PC-only hotkeys and
// the right stick for the camera. Other devices (wheels and so on) keep the game's own behaviour.

namespace
{
    // Game input action IDs. A channel's 64-bit action mask has a bit cleared for every pressed action.
    enum Action : uint32_t
    {
        ActionNone = 0x00,
        ActionThrottle = 0x01,
        ActionBrake = 0x02,
        ActionSteerLeft = 0x03,
        ActionSteerRight = 0x04,
        ActionHandbrake = 0x05,
        ActionNitrous = 0x06,
        ActionShiftUp = 0x07,
        ActionShiftDown = 0x08,
        ActionLookBack = 0x09,
        ActionCamera = 0x0A,
        ActionHUD = 0x0B,
        ActionPause = 0x0C,
        ActionRespot = 0x0E,
        ActionMenuUp = 0x10,
        ActionMenuDown = 0x11,
        ActionMenuLeft = 0x12,
        ActionMenuRight = 0x13,
        ActionMenuSelect = 0x14,
        ActionMenuSelectAlt = 0x15,
        ActionMenuBack = 0x17,
        ActionMenuCustomise = 0x18,     // C
        ActionMenuButton2 = 0x19,       // ,
        ActionMenuButton3 = 0x1A,       // .
        ActionMenuRotateRight = 0x20,   // D, also "delete" in the profile screens
        ActionMenuPreset = 0x23,        // P
        ActionMenuQuit = 0x24,          // Q
        ActionMenuHotkeyZ = 0x2C,       // Z, "default/stock" in the PC front end
        ActionMenuHotkeyT = 0x2F,       // T, tutorials
    };

    // Per-channel input mapping (624 bytes per channel)
    namespace Channel
    {
        constexpr size_t ActionMaskLow = 0x08;
        constexpr size_t ActionMaskHigh = 0x0C;
        constexpr size_t ThrottleByte = 0x10;
        constexpr size_t BrakeByte = 0x11;
        constexpr size_t SteerByte = 0x12;
        constexpr size_t PedalsByte = 0x13;
        constexpr size_t ButtonGameAction = 0x18;   // [16]
        constexpr size_t PovGameAction = 0x58;      // [4][4]: down, up, left, right
        constexpr size_t ButtonMenuAction = 0x98;   // [16]
        constexpr size_t Index = 0x130;
        constexpr size_t DeviceType = 0x134;
        constexpr size_t ConfigMode = 0x23C;        // the action being bound in the controls menu, 0 if none
        constexpr size_t ConfigSlot = 0x240;        // 1 while its secondary binding is being bound
        constexpr size_t AxisOffset = 0x244;        // [4]: steer, throttle, brake, combined pedals
        constexpr size_t AxisSign = 0x254;          // [4]
        constexpr size_t AxisEnabled = 0x264;       // [4] bytes
        constexpr size_t CombinedPedals = 0x268;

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

    enum class IconStyle { Xbox, PlayStation };
    const int* pGamepadIcons = nullptr;   // 0 = auto, 1 = Xbox, 2 = PlayStation; also changed in the options menu
    std::atomic<IconStyle> CurrentIconStyle = IconStyle::Xbox;
    std::atomic<bool> bDevicesChanged = false;     // rescan for new game controllers
    std::atomic<bool> bIconStyleOutdated = false;  // detect the icon style again

    enum class PadKind
    {
        None,       // not a gamepad this module knows
        Xidi,       // a Xidi virtual controller, each trigger on its own axis
        XInput,     // an Xbox pad shown to DirectInput by Windows, both triggers on the Z axis
    };

    // Known devices. The game releases and creates its devices again when controllers change, and a new device
    // can get the address of an old one, so this is forgotten then.
    std::map<IDirectInputDevice8A*, PadKind> XidiDeviceCache;

    PadKind GetPadKind(IDirectInputDevice8A* device)
    {
        auto& cache = XidiDeviceCache;
        if (!device)
            return PadKind::None;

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

    void SetActionPressed(uintptr_t channel, uint32_t action, bool pressed)
    {
        auto& mask = Channel::At<uint32_t>(channel, action < 32 ? Channel::ActionMaskLow : Channel::ActionMaskHigh);
        uint32_t bit = 1u << (action % 32);
        mask = pressed ? (mask & ~bit) : (mask | bit);
    }

    bool IsActionPressed(uintptr_t channel, uint32_t action)
    {
        auto mask = Channel::At<uint32_t>(channel, action < 32 ? Channel::ActionMaskLow : Channel::ActionMaskHigh);
        return (mask & (1u << (action % 32))) == 0;
    }
}

// Icon style detection
namespace
{
    IconStyle DetectIconStyle()
    {
        return std::clamp(*pGamepadIcons, 0, 2) == 2 ? IconStyle::PlayStation : IconStyle::Xbox;
    }

}

// Input device tracking: icons follow the last device used
namespace
{
    using SteadyClock = std::chrono::steady_clock;
    SteadyClock::time_point LastPadInput = {};
    DWORD LastPadSlot = XUSER_MAX_COUNT;    // the XInput slot of the pad in use
    SteadyClock::time_point LastKeyboardMouseInput = {};

    bool LastInputWasPad()
    {
        return LastPadInput > LastKeyboardMouseInput;
    }
}

// Right stick and mouse, used by the camera
export namespace Input
{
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
        bool rawMouse = false;
    };

    LookInput Look;
    float previewZoom{};
    const char* (*PreviewScreen)(){};
    int previewWheel{};
    bool previewDrag{};

    // The mouse wheel's movement since the menus last took it
    std::atomic<int> MenuWheel = 0;

    // Called once per camera update; mouse deltas accumulate between calls.
    LookInput ConsumeLook()
    {
        LookInput result = Look;
        result.rawMouse = RawMouse::Consume(result.mouseX, result.mouseY);
#ifdef ASI_OVERLAY
        DeveloperOverlay::MouseLook(result.mouseX, result.mouseY);
#endif
        if (result.rawMouse && (result.mouseX || result.mouseY))
            LastKeyboardMouseInput = SteadyClock::now();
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

    // The XInput slot of the pad in use, or -1 when it doesn't come through Xidi
    int PadSlot()
    {
        for (int i = 0; LastPadSlot < XUSER_MAX_COUNT && i < MaxJoysticks; ++i)
        {
            if (IsXidiPad(i))
                return int(LastPadSlot);
        }
        return -1;
    }

    // While enabled, presses "select" in the front end twice a second, like Enter. Screens such as the
    // title screen only accept it after their prompt has appeared. With a limit, it stops after that many
    // presses: a screen that starts loading the profile must not get a second press while it loads, or
    // the front end waits for the load forever and only takes the quit key.
    std::atomic<bool> AutoAccept = false;
    std::atomic<int> AutoAcceptPresses = -1;    // -1 = no limit
    std::chrono::steady_clock::time_point AutoAcceptStart = {};

    void SetAutoAccept(bool enable, int presses = -1)
    {
        if (enable && AutoAccept && AutoAcceptPresses == 0)
            return;     // its presses are used up
        if (enable && !AutoAccept)
            AutoAcceptStart = std::chrono::steady_clock::now();
        AutoAcceptPresses = enable ? presses : -1;
        AutoAccept = enable;
    }
}

// Controller button names and icons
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

    struct Bounds
    {
        float left, top, right, bottom;
    };
    bool (__cdecl* ObjectBounds)(FEObject*, Bounds*){};
    const int* cursorOffset{};

    bool OverControl(FEObject* object, float x, float y)
    {
        for (; object; object = static_cast<FEObject*>(object->next))
        {
            if ((object->Flags & 1) || !object->pData)
                continue;
            if (object->Type == FE_Group)
            {
                auto data = reinterpret_cast<float*>(object->pData);
                auto child = *reinterpret_cast<FEObject**>(reinterpret_cast<uintptr_t>(object) + 0x60);
                if (OverControl(child, x - data[7], y - data[8]))
                    return true;
                continue;
            }
            Bounds box{};
            if (!ObjectBounds(object, &box))
                continue;
            // Full-screen backdrops extend behind the preview.
            if (box.right - box.left > 480 && box.bottom - box.top > 240)
                continue;
            if (x >= box.left && x <= box.right && y >= box.top && y <= box.bottom)
                return true;
        }
        return false;
    }

    bool OverPreview(int x, int y)
    {
        // The browser arrows and menu bar live in separate packages.
        for (auto package = FirstPackage(); package; package = *reinterpret_cast<uint8_t**>(package + 4))
        {
            auto objects = *reinterpret_cast<FEObject**>(package + 0x40);
            if (OverControl(objects, float(x + *cursorOffset), float(y - 240)))
                return false;
        }
        return true;
    }

    void PreviewMouse(int x, int y, bool left, int& wheel)
    {
        static const char* previous{};
        static bool held{};
        bool pressed = left && !held;
        held = left;
        auto screen = IsFrontEnd() && Input::PreviewScreen && !Keyboard::Block() ? Input::PreviewScreen() : nullptr;
        if (std::exchange(previous, screen) != screen || !screen)
        {
            Input::previewWheel = 0;
            Input::previewDrag = false;
        }
        if (!left)
            Input::previewDrag = false;
        if (!screen || (!pressed && !wheel))
            return;

        // Only a new press can start a drag. A wheel tick follows the current cursor.
        bool overCar = OverPreview(x, y);
        if (pressed)
            Input::previewDrag = overCar;
        if (wheel && overCar)
            Input::previewWheel += std::exchange(wheel, 0);
    }

    // Front end hotkey images and the icons shown for them
    struct HotkeyIcon
    {
        const char* objectName;
        const char* keyboardTexture;
        const char* xboxTexture;
        const char* playStationTexture;
    };

    constexpr HotkeyIcon HotkeyIcons[] =
    {
        { "DELETEPROFILE_HOTKEY", "PC_DELETE",      "BUTTON_RS",   "BUTTON_R3"       },
        { "DELETEPERSONA_HOTKEY", "PC_DELETE",      "BUTTON_RS",   "BUTTON_R3"       },
        { "DEFAULT_HOTKEY",       "PC_CREATEROOM",  "BUTTON_Y",    "BUTTON_TRIANGLE" },
        { "STOCK_HOTKEY",         "PC_CREATEROOM",  "BUTTON_Y",    "BUTTON_TRIANGLE" },
        { "PERFORMANCE_HOTKEY",   "PC_PERFORMANCE", "BUTTON_X",    "BUTTON_SQUARE"   },
        { "CHANGECOLOR_HOTKEY",   "PC_X",           "BUTTON_A",    "BUTTON_CROSS"    },
        { "DECALCOLOR_HOTKEY",    "PC_CREATEROOM",  "BUTTON_Y",    "BUTTON_TRIANGLE" },
        { "CUSTOMIZE_HOTKEY",     "PC_CUSTOM",      "BUTTON_X",    "BUTTON_SQUARE"   },
        { "NEXT_HOTKEY",          "PC_X",           "BUTTON_A",    "BUTTON_CROSS"    },
        { "BACK_HOTKEY",          "PC_BACK",        "BUTTON_B",    "BUTTON_CIRCLE"   },
        { "PC_TUTORIAL_01",       "PC_TUTORIAL",    "BUTTON_LS",   "BUTTON_L3"       },
        { "PC_TUTORIAL_02",       "PC_TUTORIAL",    "BUTTON_LS",   "BUTTON_L3"       },
    };

    FEImage* FindImage(const char* package, uint32_t nameHash)
    {
        auto pkg = CallAndRet<uintptr_t, reg::eax>(FEPkgMgr_FindPackage, package);
        if (!pkg)
            return nullptr;

        auto object = reinterpret_cast<FEObject*>(CallAndRet<uintptr_t, reg::edx, reg::ecx>(FEngFindObject, pkg, nameHash));
        return (object && object->Type == FE_Image) ? static_cast<FEImage*>(object) : nullptr;
    }

    void SetImageTexture(FEImage* image, uint32_t textureHash)
    {
        if (image->Handle != textureHash)
        {
            image->Handle = textureHash;
            image->Flags |= 0x2400000;
        }
    }

    bool CanCustomize()
    {
        auto icon = FindImage("PC_menubar.fng", bStringHash("CUSTOMIZE_HOTKEY"));
        return icon && !(icon->Flags & 1);
    }

    void UpdateHotkeyIcons(const char* package)
    {
        bool pad = LastInputWasPad();
        bool playStation = CurrentIconStyle == IconStyle::PlayStation;
        if (auto image = FindImage(package, bStringHash("QUIT_HOTKEY")))
        {
            const char* texture = "PC_QUIT";
            if (pad)
                texture = playStation ? "BUTTON_SHARE" : "BUTTON_VIEW";
            SetImageTexture(image, bStringHash(texture));
        }
        for (const auto& icon : HotkeyIcons)
        {
            if (auto image = FindImage(package, bStringHash(icon.objectName)))
                SetImageTexture(image, bStringHash(!pad ? icon.keyboardTexture : (playStation ? icon.playStationTexture : icon.xboxTexture)));
        }
    }
}

// Button textures: the DDS files in the "TPKDDS" resources are packed into a texture pack in memory
// and handed to the game's chunk loader, the same way it loads a TPK file.
namespace ButtonTextures
{
    std::vector<uint32_t> Hashes;
    char* (__cdecl* bMalloc)(int size, int debugName, int debugLine, int flags) = nullptr;
    bool (__cdecl* LoadChunksFromMemory)(char** buffer, int* size, int allocFlags, const char* debugName) = nullptr;

    void Load()
    {
        auto textures = TexturePack::LoadResourceTextures();
        if (textures.empty())
            return;

        auto pack = TexturePack::Build(textures, "WFP_NFSU_BUTTONS");
        int size = int(pack.size());
        char* buffer = bMalloc(size, 0, 0, 0);
        if (!buffer)
            return;

        // The loader takes ownership of the buffer and frees it
        memcpy(buffer, pack.data(), pack.size());
        for (const auto& texture : textures)
            Hashes.push_back(texture.hash);
        LoadChunksFromMemory(&buffer, &size, 0, "WFP_NFSU_BUTTONS");
    }
}

// Controls menu labels for Xidi pads
namespace
{
    SafetyHookInline shGetJoystickBindingName = {};
    bool RussianBindingNames = false;

    const char* OriginalJoystickBindingName(uintptr_t channel, int action, int secondary)
    {
        if (!RussianBindingNames)
            return shGetJoystickBindingName.unsafe_stdcall<const char*>(channel, action, secondary);

        auto original = shGetJoystickBindingName.original<void*>();
        const char* result;
        __asm
        {
            push ebx
            mov ebx, channel
            push secondary
            push action
            call original
            pop ebx
            mov result, eax
        }
        return result;
    }
    const char* __stdcall GetJoystickBindingName(uintptr_t channel, int action, int secondary)
    {
        auto index = Channel::At<int32_t>(channel, Channel::Index);
        if (!IsGamepad(GetJoystick(index)))
            return OriginalJoystickBindingName(channel, action, secondary);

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
                    return DpadNames[direction];
            }
        }

        return "";
    }
}

// The Russian executable passes the channel in EBX and cleans only the two stack arguments.
namespace
{
    __declspec(naked) const char* GetJoystickBindingNameRussian()
    {
        __asm
        {
            push [esp + 8]
            push [esp + 8]
            push ebx
            call GetJoystickBindingName
            ret 8
        }
    }
}

// Default bindings for Xidi pads, used when there's no saved configuration and by "Default Settings"
namespace
{
    SafetyHookInline shSetDefaultJoystickBindings = {};
    void __stdcall SetDefaultJoystickBindings(uintptr_t channel)
    {
        shSetDefaultJoystickBindings.unsafe_stdcall(channel);

        auto index = Channel::At<int32_t>(channel, Channel::Index);
        auto kind = GetPadKind(GetJoystick(index));
        if (kind == PadKind::None)
            return;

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
            ActionLookBack,     // X
            ActionCamera,       // Y
            ActionShiftDown,    // LB
            ActionShiftUp,      // RB
            ActionRespot,       // Back
            ActionPause,        // Start
            ActionHUD,          // LS
            ActionNone,         // RS
        };

        constexpr uint32_t MenuActions[PadButtonCount] =
        {
            ActionMenuSelect,       // A
            ActionMenuBack,         // B
            ActionMenuPreset,       // X: performance
            ActionMenuHotkeyZ,      // Y: default/stock
            ActionMenuButton3,      // LB
            ActionMenuButton2,      // RB
            ActionNone,             // Back types Q
            ActionMenuSelectAlt,    // Start
            ActionMenuHotkeyT,      // LS: tutorial
            ActionMenuRotateRight,  // RS: delete
        };

        for (int i = 0; i < 16; ++i)
        {
            Channel::At<uint32_t>(channel, Channel::ButtonGameAction + i * 4) = i < PadButtonCount ? GameActions[i] : ActionNone;
            Channel::At<uint32_t>(channel, Channel::ButtonMenuAction + i * 4) = i < PadButtonCount ? MenuActions[i] : ActionNone;
        }

        // D-pad left/right steer; menu navigation on the d-pad is set up by the game
        for (int pov = 0; pov < 4; ++pov)
        {
            uint32_t* directions = &Channel::At<uint32_t>(channel, Channel::PovGameAction + pov * 16);
            directions[0] = ActionNone;
            directions[1] = ActionNone;
            directions[2] = ActionSteerLeft;
            directions[3] = ActionSteerRight;
        }
    }
}

// Stick dead zones for Xidi pads, set when the game enumerates the device's axes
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

// Stick directions and triggers as buttons, added to the pad's state right after the game reads it
namespace
{
    uint8_t* JoyStates = nullptr;                   // the states the game reads, JoyStateSize each
    uintptr_t JoystickChannel[MaxJoysticks] = {};   // the channel of each joystick, to see what it's binding
    bool VirtualPressed[MaxJoysticks][PadAllButtonCount] = {};
    bool NewPress[MaxJoysticks] = {};               // a button went down in the last read

    void AddVirtualButtons(int index, DIJOYSTATE2& state)
    {
        auto kind = GetPadKind(GetJoystick(index));
        if (kind == PadKind::None)
            return;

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

    // Before an action goes to an axis
    void ReleaseButtons(uintptr_t channel, DWORD offset, int direction)
    {
        auto kind = GetPadKind(GetJoystick(Channel::At<int32_t>(channel, Channel::Index)));
        auto action = Channel::At<int32_t>(channel, Channel::ConfigMode);
        if (kind == PadKind::None || action < ActionThrottle || action > ActionSteerRight)
            return;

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

    // While an action is being bound only the pad of the open page is listened to. Xidi's second controller
    // always looks plugged in: without a pad behind it the menu would wait forever. A press on the other pad ends
    // the wait there, as Escape does on the keyboard's page.
    void CancelBindingOnIdlePad(uintptr_t channel, uint8_t& waiting)
    {
        int index = Channel::At<int32_t>(channel, Channel::Index);
        if (GetPadKind(GetJoystick(index)) != PadKind::Xidi || NewPress[index])
            return;
        for (int other = 0; other < MaxJoysticks; ++other)
        {
            if (other != index && NewPress[other])
            {
                Channel::At<int32_t>(channel, Channel::ConfigMode) = 0;
                waiting = 0;
            }
        }
    }
}

// Per-frame processing of a joystick channel, after the game built its action mask and analog bytes
namespace
{
    bool bSeenAtRest[MaxJoysticks] = {};
    IDirectInputDevice8A* LastDevice[MaxJoysticks] = {};

    void UpdatePad()
    {
        static std::array<XINPUT_GAMEPAD, XUSER_MAX_COUNT> previous{};
        DWORD& owner = LastPadSlot;
        std::array<XINPUT_GAMEPAD, XUSER_MAX_COUNT> pads{};
        DWORD firstConnected = XUSER_MAX_COUNT;
        DWORD moved = XUSER_MAX_COUNT;
        bool ownerConnected = false;
        const auto getState = PadInput::XInput().getState;
        for (DWORD slot = 0; getState && slot < XUSER_MAX_COUNT; ++slot)
        {
            XINPUT_STATE state{};
            auto& before = previous[slot];
            if (getState(slot, &state) != ERROR_SUCCESS)
            {
                before = {};
                continue;
            }
            const auto& pad = pads[slot] = state.Gamepad;
            firstConnected = std::min(firstConnected, slot);
            ownerConnected |= slot == owner;

            const auto axisMoved = [](auto value, auto& last, int threshold)
            {
                if (std::abs(value) <= threshold)
                {
                    last = 0;
                    return false;
                }
                if (std::abs(value - last) <= threshold)
                    return false;
                last = value;
                return true;
            };
            bool changed = (pad.wButtons & ~before.wButtons) != 0;
            before.wButtons = pad.wButtons;
            changed |= axisMoved(pad.bLeftTrigger, before.bLeftTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD);
            changed |= axisMoved(pad.bRightTrigger, before.bRightTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD);
            changed |= axisMoved(pad.sThumbLX, before.sThumbLX, 2500);
            changed |= axisMoved(pad.sThumbLY, before.sThumbLY, 2500);
            changed |= axisMoved(pad.sThumbRX, before.sThumbRX, 2500);
            changed |= axisMoved(pad.sThumbRY, before.sThumbRY, 2500);
            if (changed && (moved == XUSER_MAX_COUNT || slot == owner))
                moved = slot;
        }
        if (moved < XUSER_MAX_COUNT)
            owner = moved;
        else if (!ownerConnected)
            owner = firstConnected;

        const XINPUT_GAMEPAD pad = owner < XUSER_MAX_COUNT ? pads[owner] : XINPUT_GAMEPAD{};
        DeveloperOverlay::Gamepad(PadInput::OverlayButtons(pad.wButtons),
            PadInput::OverlayAxis(pad.sThumbLX), PadInput::OverlayAxis(-int(pad.sThumbLY)));
        if (moved < XUSER_MAX_COUNT && !DeveloperOverlay::BlocksInput())
            LastPadInput = SteadyClock::now();

        Keyboard::Tick(pad, LastInputWasPad() && !DeveloperOverlay::BlocksInput(), CurrentIconStyle == IconStyle::PlayStation);

        const float x = pad.sThumbRX / 32768.0f;
        const float y = -pad.sThumbRY / 32768.0f;
        const float magnitude = std::hypot(x, y);
        static const float& rightDeadzone = FixSettings().Float("GAMEPAD.RightStickDeadzone");
        const float deadzone = WFPStickDeadzone::Property(rightDeadzone) / 10000.0f;
        const float scale = magnitude <= deadzone ? 0.0f : std::min((magnitude - deadzone) / (1.0f - deadzone), 1.0f) / magnitude;
        Input::Look.stickX = x * scale;
        Input::Look.stickY = y * scale;
        auto trigger = [](int value)
        {
            constexpr int threshold = XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
            return float(std::max(0, value - threshold)) / (255 - threshold);
        };
        Input::previewZoom = trigger(pad.bLeftTrigger) - trigger(pad.bRightTrigger);
    }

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

    SteadyClock::time_point SyntheticKeysUntil = {};   // the fix's own key presses aren't the player's keyboard input

    // The last letter typed into the game's window, read by the PC menu bar for its hotkeys
    char* TypedChar = nullptr;

    void TypeMenuKey(char key)
    {
        *TypedChar = key;
    }

    void ProcessKeyboardChannel(uintptr_t channel)
    {
        static SteadyClock::time_point lastPress = {};
        static bool bPressed = false;
        if (bPressed)
        {
            SetActionPressed(channel, ActionMenuSelect, false);
            bPressed = false;
        }

        auto now = SteadyClock::now();
        // The first press waits a second: a press while the title screen is still coming up stops the game
        // from reading the keyboard, and only the quit key, which comes from window messages, still works
        if (Input::AutoAccept && Input::AutoAcceptPresses != 0 && now - Input::AutoAcceptStart > std::chrono::seconds(1) && now - lastPress > std::chrono::milliseconds(500))
        {
            lastPress = now;
            if (Input::AutoAcceptPresses > 0)
                --Input::AutoAcceptPresses;
            SetActionPressed(channel, ActionMenuSelect, true);
            bPressed = true;
            SyntheticKeysUntil = now + std::chrono::milliseconds(200);
        }
    }

    bool ResumeRequested = false;

    void ProcessJoystickChannel(uintptr_t channel)
    {
        if (Channel::At<int32_t>(channel, Channel::DeviceType) == Channel::KeyboardType)
            return ProcessKeyboardChannel(channel);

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

        ReadPedals(channel, state);

        if (DeveloperOverlay::BlocksInput())
            return;

        // A press that opened the pause screen must be released before Start can resume.
        static bool held[MaxJoysticks] = {};
        static bool resume[MaxJoysticks] = {};
        bool pressed = (state->rgbButtons[PadStart] | state->rgbButtons[PadB]) & 0x80;
        if (pressed && !held[index] && GameFlowManager::IsPaused())
        {
            auto package = CallAndRet<uintptr_t, reg::eax>(FEPkgMgr_FindPackage, "MU_Pause_PC.fng");
            if (package && *reinterpret_cast<int*>(package + 0x1C))
                ResumeRequested = resume[index] = true;
        }
        held[index] = pressed;
        if (!pressed)
            resume[index] = false;
        if (resume[index])
        {
            SetActionPressed(channel, ActionPause, false);
            SetActionPressed(channel, ActionMenuSelectAlt, false);
            SetActionPressed(channel, ActionMenuBack, false);
        }

        // The pause menu uses the same Q hotkey as the front end.
        static bool viewHeld[MaxJoysticks]{};
        bool view = (state->rgbButtons[PadBack] & 0x80) != 0;
        if (!std::exchange(viewHeld[index], view) && view && !MovieIsPlaying())
        {
            auto quit = FindImage("PC_menubar.fng", bStringHash("QUIT_HOTKEY"));
            if (quit && !(quit->Flags & 1))
                TypeMenuKey('q');
        }

        if (IsFrontEnd())
        {
            // Left stick up/down navigates menus the same way combined pedals do
            Channel::At<uint8_t>(channel, Channel::PedalsByte) = AxisToByte(state->lY);

            // The PC menu bar reads the last typed letter as well as the channel actions.
            static bool heldButtons[MaxJoysticks][PadButtonCount]{};
            auto down = [&](PadButton button) { return (state->rgbButtons[button] & 0x80) != 0; };
            auto changed = [&](PadButton button)
            {
                bool current = down(button);
                return std::exchange(heldButtons[index][button], current) != current;
            };
            if (changed(PadLS) && !down(PadLS))
                TypeMenuKey('t');
            if (changed(PadRS) && !down(PadRS))
                TypeMenuKey('d');
            if (changed(PadY) && down(PadY))
                TypeMenuKey('z');
            bool newX = changed(PadX);
            if (down(PadX))
            {
                bool customize = CanCustomize();
                if (customize)
                {
                    SetActionPressed(channel, ActionMenuPreset, false);
                    SetActionPressed(channel, ActionMenuCustomise, true);
                }
                if (newX)
                    TypeMenuKey(customize ? 'c' : 'p');
            }
        }
    }
}

class InputModule
{
public:
    InputModule()
    {
        WFP::onInitEvent() += []()
        {
            RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
            FixSettings().OnChange("MAIN.RawInputMouse", []()
            {
                RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
                RawMouse::Clear();
            });
            WFP::onGameProcessEvent() += []()
            {
                if (!GameFlowManager::IsPaused())
                    ResumeRequested = false;
                RawMouse::Update(hWnd.get());
                UpdatePad();
            };
            onWindowMessage() += RawMouse::Message;
            Keyboard::Init();
            onWindowMessage() += Keyboard::Mouse;
            pGamepadIcons = &FixSettings().Int("MAIN.GamepadIcons");
            CurrentIconStyle = DetectIconStyle();
            // Changes from the options menu or an editor
            FixSettings().OnChange("MAIN.GamepadIcons", [] { Input::RefreshIconStyle(); });
            FixSettings().OnChange("GAMEPAD.LeftStickDeadzone", [] { Input::ApplyStickDeadzone(); });
            FixSettings().OnChange("GAMEPAD.RightStickDeadzone", [] { Input::ApplyStickDeadzone(); });

            auto pattern = hook::pattern("83 EC 18 56 8B 74 24 24 8B 04 B5 ? ? ? ? 85 C0 57 74");
            auto joyState = hook::pattern("A3 ? ? ? ? B0 80 89 0D");

            Joysticks = *pattern.get_first<IDirectInputDevice8A**>(11);
            JoyStateCopy = *joyState.get_first<uint8_t**>(1);
            shEnumJoystickObject = safetyhook::create_inline(pattern.get_first(), EnumJoystickObject);

            pattern = hook::pattern("81 EC AC 03 00 00 55 8B AC 24 B4 03 00 00 8B 85 30 01 00 00");
            shSetDefaultJoystickBindings = safetyhook::create_inline(pattern.get_first(), SetDefaultJoystickBindings);

            pattern = hook::pattern("51 53 8B 5C 24 0C 55 8B 6C 24 14 57 33 C0 B9 4F 00 00 00 BF");
            if (!pattern.empty()) // US 1.4
                shGetJoystickBindingName = safetyhook::create_inline(pattern.get_first(), GetJoystickBindingName);
            else // Russian 1.4
            {
                pattern = hook::pattern("83 EC 08 55 8B 6C 24 10 57 33 C0 B9 4F 00 00 00 BF ? ? ? ? F3 AB");
                RussianBindingNames = true;
                shGetJoystickBindingName = safetyhook::create_inline(pattern.get_first(), GetJoystickBindingNameRussian);
            }

            // The game's binding functions, with their arguments in registers and on the stack
            pattern = hook::pattern("8A 88 64 02 00 00 84 C9 B2 01 74 12 8B 88 3C 02 00 00");
            static auto BindButtonHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                ReleaseAxes(regs.eax, *reinterpret_cast<int*>(regs.esp + 4));
            });
            pattern = hook::pattern("8A 86 64 02 00 00 84 C0 B2 01 74 12 8B 86 3C 02 00 00 83 F8 03");
            static auto BindPovHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                ReleaseAxes(regs.esi, -1);
            });
            pattern = hook::pattern("53 55 8D A8 44 02 00 00 57 33 DB 33 D2 8B FD");
            static auto BindAxisHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                ReleaseButtons(regs.eax, regs.esi, int(regs.ecx));
            });

            // The game saves which axes are in use, but loading the controls puts both pedals back on their axes
            // (or the combined one): a pedal left without a trigger or moved to a button got its axis again
            pattern = hook::pattern("88 8D 67 02 00 00 88 85 66 02 00 00 88 85 65 02 00 00");
            injector::MakeNOP(pattern.get_first(), 18, true);
            static auto LoadBindingsHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (regs.ecx & 0xFF)
                    AxisEnabled(regs.ebp, ActionThrottle) = AxisEnabled(regs.ebp, ActionBrake) = 0;
                else
                    AxisEnabled(regs.ebp, 3) = 0;
            });

            // Set while the controls menu waits for a key or button
            pattern = hook::pattern("89 4C 90 18 C7 80 3C 02 00 00 00 00 00 00 C6 05 ? ? ? ? 00");
            static auto pWaitingForBinding = *pattern.get_first<uint8_t*>(16);
            pattern = hook::pattern("8B 8F 30 01 00 00 33 C0 69 C9 10 01 00 00 53 56 8B 35 ? ? ? ? 8D 14 31 B3 80");
            static auto CaptureBindingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                CancelBindingOnIdlePad(regs.edi, *pWaitingForBinding);
            });

            pattern = hook::pattern("E8 ? ? ? ? 8B 46 08 8B 3D");
            static auto JoystickChannelHook = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
            {
                ProcessJoystickChannel(regs.esi);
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
                        SetActionPressed(regs.esi, ActionRespot, true);
#endif
                }
            });

            // The game reads the joysticks' states: add the stick directions and triggers as buttons
            pattern = hook::pattern("8D 95 ? ? ? ? 8B F2 52 B9 44 00 00 00 8B FB F3 A5 8B 04 85 ? ? ? ? 8B 08 68 10 01 00 00 50 FF 51 24 8B F0 85 F6");
            JoyStates = *pattern.get_first<uint8_t*>(2);
            static auto ReadJoystickHook = safetyhook::create_mid(pattern.get_first(36), [](SafetyHookContext& regs)
            {
                int index = int(regs.ebp / JoyStateSize);
                if (int32_t(regs.eax) >= 0 && index >= 0 && index < MaxJoysticks)
                {
                    auto& state = *reinterpret_cast<DIJOYSTATE2*>(JoyStates + JoyStateSize * index);
                    if (Keyboard::Block() && IsGamepad(GetJoystick(index)))
                    {
                        state = {};
                        std::fill_n(state.rgdwPOV, 4, DWORD(-1));
                    }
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
                    XidiDeviceCache.clear();
                }
            };

            // Use the same bounds as the game's hit test and the patched canvas origin.
            auto hit = hook::pattern("8D 44 24 00 50 51 E8 ? ? ? ? D9 44 24 1C D8 5C 24 08 83 C4 08");
            ObjectBounds = reinterpret_cast<decltype(ObjectBounds)>(injector::GetBranchDestination(hit.get_first(6)).as_int());
            auto cursor = hook::pattern("8D 88 ? ? ? ? 8B 44 24 04 66 89 08 8B 15 ? ? ? ? 81 C2 10 FF FF FF");
            cursorOffset = cursor.get_first<int>(2);

            // Keyboard and mouse activity switches the icons back
            pattern = hook::pattern("8B 44 24 ? 8B 4C 24 ? 8B 53");
            static auto MouseStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (hWnd != GetForegroundWindow())
                    return;

                struct MouseState { int dx, dy, wheel; uint8_t button; };
                auto state = reinterpret_cast<MouseState*>(regs.esp + 0x4);
                DeveloperOverlay::MouseButton((state->button & 0x80) != 0);
                if (Keyboard::Block())
                    state->button = 0;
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
                auto mouse = reinterpret_cast<int*>(regs.ebx);
                int wheel = state->wheel;
                PreviewMouse(mouse[1] + state->dx, mouse[2] + state->dy, (state->button & 0x80) != 0, state->wheel);
                Input::MenuWheel += state->wheel;
                if (state->dx || state->dy || wheel)
                {
                    LastKeyboardMouseInput = SteadyClock::now();
                }
            });

            pattern = hook::pattern("85 C0 7D ? 3D ? ? ? ? 74 ? 3D ? ? ? ? 0F 85 ? ? ? ? A1 ? ? ? ? ? ? 50 FF 52 ? 5F 5B");
            static auto KeyboardStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (Channel::At<int32_t>(regs.esi, Channel::DeviceType) != Channel::KeyboardType)
                    return;

                // Only the keyboard's own actions are keyboard input, not the fix's presses
                if (SteadyClock::now() < SyntheticKeysUntil)
                    return;
                if (*reinterpret_cast<int32_t*>(regs.esi + Channel::ActionMaskLow) != -1 || *reinterpret_cast<int32_t*>(regs.esi + Channel::ActionMaskHigh) != -1)
                {
                    LastKeyboardMouseInput = SteadyClock::now();
                }
            });

            pattern = hook::pattern("8A 44 24 1C A2 ? ? ? ? E8");
            TypedChar = *pattern.get_first<char*>(5);

            pattern = hook::pattern("57 57 50 E8 ? ? ? ? 8B 4C 24 ? 68 00 20 00 00");
            ButtonTextures::bMalloc = reinterpret_cast<decltype(ButtonTextures::bMalloc)>(injector::GetBranchDestination(pattern.get_first(3)).as_int());

            pattern = hook::pattern("57 E8 ? ? ? ? 8A 46 0C 83 C4 10 A8 04");
            ButtonTextures::LoadChunksFromMemory = reinterpret_cast<decltype(ButtonTextures::LoadChunksFromMemory)>(injector::GetBranchDestination(pattern.get_first(1)).as_int());

            // RenderImage has already applied the menu tint. Keep its alpha and change only
            // the temporary RGB values for the button, leaving the keyboard prompt untouched.
            pattern = hook::pattern("89 44 24 38 8D 44 24 40 50 8D 8C 24 84 00 00 00 51 8D 94 24 88 00 00 00");
            static auto ButtonColorHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto image = *reinterpret_cast<FEObject**>(regs.ebp + 0xC);
                const auto& hashes = ButtonTextures::Hashes;
                if (std::find(hashes.begin(), hashes.end(), image->Handle) != hashes.end())
                    std::fill_n(reinterpret_cast<int*>(regs.esp + 0x20), 3, 255);
            });

            onMenuScreenBaseNotify() += [](MenuScreen* menu)
            {
                static bool bTexturesLoaded = false;
                if (!bTexturesLoaded)
                {
                    bTexturesLoaded = true;
                    ButtonTextures::Load();
                }

                if (bIconStyleOutdated.exchange(false))
                    CurrentIconStyle = DetectIconStyle();

                UpdateHotkeyIcons(menu->PackageFilename);
                if (ResumeRequested && !_stricmp(menu->PackageFilename, "MU_Pause_PC.fng"))
                {
                    // The pause screen fades out and sends the resume event to the race coordinator.
                    reinterpret_cast<uint8_t*>(menu)[0x6C] = 1;
                    ResumeRequested = false;
                }
            };
        };
    }
} InputModule;
