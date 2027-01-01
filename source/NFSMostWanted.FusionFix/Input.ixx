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
import MenuCamera;

import PostFX;

// Gamepads are handled by Xidi (Xidi.32.dll, loaded by the ASI loader). PlayStation and Switch pads use
// Steam Input or DS4Windows. Xidi presents each pad as a "Xidi virtual controller". The bundled
// Xidi.ini uses the XInputNative layout with each trigger on its own half axis: X/Y = left stick,
// RotX/RotY = right stick, Z+ = LT, RotZ+ = RT, POV = d-pad, buttons 1-10 = A B X Y LB RB Back Start
// LS RS. Without Xidi, Windows shows an Xbox pad to DirectInput with the same layout except for the
// triggers, which share the Z axis: LT above the centre, RT below it. This module gives both modern
// default bindings, proper names in the controls menu, controller icons in the front end, front end
// actions for the PC-only hotkeys and the right stick for the camera. Other devices (wheels and so on)
// keep the game's own behaviour.

namespace
{
    // The game's binding table: every action has two keyboard and two joystick bindings
    enum BindingType : int32_t
    {
        BindNone = 0,
        BindKey = 1,
        BindButton = 2,         // index = button
        BindPov = 3,            // index = 0 up, 1 right, 2 down, 3 left
        BindAxisLow = 4,        // X, Y, Z (index 0-2), the half below the centre
        BindAxisHigh = 5,       // the half above the centre
        BindRotationLow = 6,    // RotX, RotY, RotZ (index 0-2)
        BindRotationHigh = 7,
    };

    struct Binding
    {
        int32_t type;
        int32_t device;     // the key for keyboard bindings
        int32_t index;
    };

    struct ActionEntry
    {
        const char* name;
        Binding keyboard[2];
        Binding joystick[2];
    };
    static_assert(sizeof(ActionEntry) == 52);

    constexpr int ActionCount = 76;
    ActionEntry* Actions = nullptr;

    enum Action
    {
        ActionGas = 0,
        ActionBrake = 1,
        ActionSteerLeft = 2,
        ActionSteerRight = 3,
        ActionHandbrake = 4,
        ActionSpeedbreaker = 5,
        ActionNitrous = 6,
        ActionShiftDown = 7,
        ActionShiftUp = 8,
        ActionReset = 9,
        ActionEngageEvent = 10,
        ActionHudDown = 11,
        ActionHudLeft = 12,
        ActionHudRight = 13,
        ActionCameraChange = 15,
        ActionLookBack = 16,
        ActionPullback = 17,
        ActionPause = 18,
        ActionFELeft = 19,
        ActionFERight = 20,
        ActionFEUp = 21,
        ActionFEDown = 22,
        ActionSkipNIS = 23,
        ActionFERightTrigger = 29,
        ActionFELeftTrigger = 30,
        ActionFEAccept = 32,
        ActionFECancel = 33,
        ActionFEStart = 34,
        ActionFEPrevious = 35,      // LB
        ActionFENext = 36,          // RB
        ActionFEKey3 = 37,          // the "3" key
        ActionFEKey4 = 39,          // "4"
        ActionFEKey2 = 40,          // "2"
        ActionFEKey1 = 41,          // "1"
    };

    // Joystick state of the game's input library: lX, lY, lZ, then buttons as 0/128
    constexpr int MaxButtons = 128;

    enum PadButton { PadA, PadB, PadX, PadY, PadLB, PadRB, PadBack, PadStart, PadLS, PadRS, PadButtonCount };

    // Joystick devices of the game; the first one is used. The DirectInput device is at +0x218.
    uintptr_t* Joysticks = nullptr;

    enum class IconStyle { Xbox, PlayStation };
    const int* pGamepadIcons = nullptr;   // 0 = auto, 1 = Xbox, 2 = PlayStation; also changed in the options menu
    std::atomic<IconStyle> CurrentIconStyle = IconStyle::Xbox;
    std::atomic<bool> bIconStyleOutdated = false;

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

    IDirectInputDevice8A* GetJoystick()
    {
        auto joystick = Joysticks ? Joysticks[0] : 0;
        return joystick ? *reinterpret_cast<IDirectInputDevice8A**>(joystick + 0x218) : nullptr;
    }

    PadKind GetJoystickPadKind()
    {
        return GetPadKind(GetJoystick());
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

// Which device was used last, for the front end icons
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
}

export namespace Input
{
    bool (*AtMainMenu)() = nullptr;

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
    SteadyClock::time_point LastStickUpdate = {};

    // The right stick of a pad, when it's read. The game reads all of its joysticks every time, and Xidi offers
    // virtual controllers at rest without a pad behind them: the stick pushed furthest turns the camera.
    void UpdateStick(const void* pad, float x, float y)
    {
        static const void* current = nullptr;
        auto now = SteadyClock::now();
        if (pad == current || now - LastStickUpdate > std::chrono::milliseconds(100) ||
            std::hypot(x, y) > std::hypot(Look.stickX, Look.stickY))
        {
            current = pad;
            Look.stickX = x;
            Look.stickY = y;
            LastStickUpdate = now;
        }
    }

    // Called once per camera update; mouse deltas accumulate between calls. The stick only counts while its pad
    // is read: a pad that is unplugged doesn't leave the camera turning.
    LookInput ConsumeLook()
    {
        LookInput result = Look;
        result.rawMouse = RawMouse::Consume(result.mouseX, result.mouseY);
#ifdef ASI_OVERLAY
        DeveloperOverlay::MouseLook(result.mouseX, result.mouseY);
#endif
        if (result.rawMouse && (result.mouseX || result.mouseY))
            LastKeyboardMouseInput = SteadyClock::now();
        if (SteadyClock::now() - LastStickUpdate > std::chrono::milliseconds(100))
            result.stickX = result.stickY = 0.0f;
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

    bool IsXidiPad(IDirectInputDevice8A* device)
    {
        return GetPadKind(device) == PadKind::Xidi;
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

// Modern default bindings for gamepads
namespace
{
    void Bind(int action, Binding primary, Binding secondary = {})
    {
        Actions[action].joystick[0] = primary;
        Actions[action].joystick[1] = secondary;
    }

    constexpr Binding Button(int button) { return { BindButton, 0, button }; }
    constexpr Binding Pov(int direction) { return { BindPov, 0, direction }; }
    constexpr Binding AxisLow(int axis) { return { BindAxisLow, 0, axis }; }
    constexpr Binding AxisHigh(int axis) { return { BindAxisHigh, 0, axis }; }
    constexpr Binding RotationHigh(int axis) { return { BindRotationHigh, 0, axis }; }

    constexpr int PovUp = 0, PovRight = 1, PovDown = 2, PovLeft = 3;
    constexpr int AxisX = 0, AxisY = 1, AxisZ = 2;

    // A member function (this in ecx, no stack arguments): ecx has to reach the game's function
    SafetyHookInline shSetJoystickDefaults = {};
    void __fastcall SetJoystickDefaults(void* self, void*)
    {
        shSetJoystickDefaults.unsafe_thiscall(self);
        auto kind = GetJoystickPadKind();
        if (!Actions || kind == PadKind::None)
            return;

        Binding leftTrigger = AxisHigh(AxisZ);
        Binding rightTrigger = kind == PadKind::Xidi ? RotationHigh(AxisZ) : AxisLow(AxisZ);

        // Race and free roam
        Bind(ActionGas, rightTrigger);
        Bind(ActionBrake, leftTrigger);
        Bind(ActionSteerLeft, AxisLow(AxisX));
        Bind(ActionSteerRight, AxisHigh(AxisX));
        Bind(ActionHandbrake, Button(PadA));
        Bind(ActionNitrous, Button(PadB));
        Bind(ActionSpeedbreaker, Button(PadX));
        Bind(ActionCameraChange, Button(PadY));
        Bind(ActionShiftDown, Button(PadLB));
        Bind(ActionShiftUp, Button(PadRB));
        Bind(ActionReset, Button(PadBack));
        Bind(ActionPause, Button(PadStart));
        Bind(ActionLookBack, Button(PadLS));
        Bind(ActionPullback, Button(PadRS));
        Bind(ActionEngageEvent, Pov(PovUp));
        Bind(ActionHudDown, Pov(PovDown));     // race sheet
        Bind(ActionHudLeft, Pov(PovLeft));     // world map
        Bind(ActionHudRight, Pov(PovRight));   // messages
        Bind(ActionSkipNIS, Button(PadA), Button(PadStart));

        // Front end
        Bind(ActionFELeft, Pov(PovLeft), AxisLow(AxisX));
        Bind(ActionFERight, Pov(PovRight), AxisHigh(AxisX));
        Bind(ActionFEUp, Pov(PovUp), AxisLow(AxisY));
        Bind(ActionFEDown, Pov(PovDown), AxisHigh(AxisY));
        Bind(ActionFEAccept, Button(PadA));
        Bind(ActionFECancel, Button(PadB));
        Bind(ActionFEStart, Button(PadStart));
        Bind(ActionFEPrevious, Button(PadLB));
        Bind(ActionFENext, Button(PadRB));
        Bind(ActionFELeftTrigger, leftTrigger);
        Bind(ActionFERightTrigger, rightTrigger);
        Bind(ActionFEKey1, Button(PadY));
        Bind(ActionFEKey2, Button(PadX));
        Bind(ActionFEKey3, Button(PadBack));
        Bind(ActionFEKey4, Button(PadStart));
    }
}

// There are no messages and no world map in a race: in a drag race d-pad left and right change lanes like the left stick
namespace
{
    const uint8_t** RaceStatus = nullptr;
    int(__fastcall* GetRaceType)(const void* race) = nullptr;
    std::atomic<bool> DragRace = false;     // set by the game's thread, read with the joystick's state

    void UpdateDragRace()
    {
        constexpr int PlayModeRacing = 1, RaceTypeDrag = 2;
        auto status = *RaceStatus;
        auto race = status ? *reinterpret_cast<const void* const*>(status + 0x1968) : nullptr;
        DragRace = race && *reinterpret_cast<const int*>(status + 0x1960) == PlayModeRacing && GetRaceType(race) == RaceTypeDrag &&
            !GameFlowManager::IsPaused();
    }

    void SteerDragRace(DIJOYSTATE2& state)
    {
        auto& pov = state.rgdwPOV[0];
        if (!DragRace || (pov != 9000 && pov != 27000))
            return;

        // Not if the player has something else on it
        bool right = pov == 9000;
        const auto& binding = Actions[right ? ActionHudRight : ActionHudLeft].joystick[0];
        if (binding.type != BindPov || binding.index != (right ? PovRight : PovLeft))
            return;

        state.lX = right ? 65535 : 0;
        pov = DWORD(-1);
    }
}

// Controls menu labels for gamepads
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

    const char* BindingName(const Binding& binding, PadKind kind)
    {
        const auto& names = CurrentNames();
        static constexpr const char* PovNames[] = { "D-pad Up", "D-pad Right", "D-pad Down", "D-pad Left" };
        static constexpr const char* LeftStick[2][2] = { { "Left Stick Left", "Left Stick Right" }, { "Left Stick Up", "Left Stick Down" } };
        static constexpr const char* RightStick[2][2] = { { "Right Stick Left", "Right Stick Right" }, { "Right Stick Up", "Right Stick Down" } };

        bool high = binding.type == BindAxisHigh || binding.type == BindRotationHigh;
        switch (binding.type)
        {
            case BindButton:
                return (binding.index >= 0 && binding.index < PadButtonCount) ? names.buttons[binding.index] : nullptr;
            case BindPov:
                return (binding.index >= 0 && binding.index < 4) ? PovNames[binding.index] : nullptr;
            case BindAxisLow:
            case BindAxisHigh:
                if (binding.index == AxisZ)
                    return high ? names.leftTrigger : (kind == PadKind::XInput ? names.rightTrigger : nullptr);
                return (binding.index == AxisX || binding.index == AxisY) ? LeftStick[binding.index][high] : nullptr;
            case BindRotationLow:
            case BindRotationHigh:
                if (binding.index == AxisZ)
                    return high && kind == PadKind::Xidi ? names.rightTrigger : nullptr;
                return (binding.index == AxisX || binding.index == AxisY) ? RightStick[binding.index][high] : nullptr;
        }
        return nullptr;
    }

    SafetyHookInline shGetBindingName = {};
    void* __cdecl GetBindingName(char* text, size_t size, int deviceType, Binding* binding)
    {
        constexpr int DeviceJoystick = 3;
        auto kind = GetJoystickPadKind();
        if (deviceType == DeviceJoystick && binding && kind != PadKind::None)
        {
            if (auto name = BindingName(*binding, kind))
            {
                strncpy_s(text, size, name, _TRUNCATE);
                return text;
            }
        }

        return shGetBindingName.unsafe_ccall<void*>(text, size, deviceType, binding);
    }
}

// Front end icons: the PC key images are swapped for controller buttons while a pad is used
namespace
{
    struct HotkeyTextures
    {
        const char* pc;
        const char* xbox;
        const char* playStation;
    };

    // The 9 / 0 zoom keys of the showcase: the game's texture pack lists them as PC_GREATERTHAN_LESSTHAN, its name
    // cut to 23 characters, but their hash is that of the full name
    constexpr HotkeyTextures HotkeyImages[] =
    {
        { "L1",                           "XBOX_L1",                   "PS_L1"                   },
        { "R1",                           "XBOX_R1",                   "PS_R1"                   },
        { "PC_KEY_Q",                     "XBOX_KEY_Q",                "PS_KEY_Q"                },
        { "PC_GREATERTHAN_LESSTHAN_KEYS", "XBOX_GREATERTHAN_LESSTHAN", "PS_GREATERTHAN_LESSTHAN" },
        { "PC_KEY_ENTER",                 "XBOX_KEY_ENTER",            "PS_KEY_ENTER"            },
        { "PC_KEY_ESC_FRENCH",            "XBOX_KEY_ESC_FRENCH",       "PS_KEY_ESC_FRENCH"       },
        { "PC_KEY_ESC",                   "XBOX_KEY_ESC",              "PS_KEY_ESC"              },
        { "PC_KEY_1",                     "XBOX_KEY_1",                "PS_KEY_1"                },
        { "PC_KEY_2",                     "XBOX_KEY_2",                "PS_KEY_2"                },
        { "PC_KEY_3",                     "XBOX_KEY_3",                "PS_KEY_3"                },
        { "PC_KEY_4",                     "XBOX_KEY_4",                "PS_KEY_4"                },
        { "PC_ARROW_KEYS_UP_DOWN",        "XBOX_ARROW_KEYS_UP_DOWN",   "PS_ARROW_KEYS_UP_DOWN"   },
        { "PC_LOAD",                      "XBOX_LOAD",                 "PS_LOAD"                 },
        { "PC_ARROW_KEYS",                "XBOX_ARROW_KEYS",           "PS_ARROW_KEYS"           },
    };

    struct HotkeyHashes
    {
        uint32_t pc, xbox, playStation;
    };

    std::vector<HotkeyHashes> HotkeyImageHashes;

    bool (__cdecl* LoadChunks)(void* data, int size) = nullptr;

    std::vector<uint32_t> ButtonTextures;

    void LoadButtonTextures()
    {
        static bool bLoaded = false;
        static SteadyClock::time_point retryAfter{};
        if (bLoaded || !LoadChunks || SteadyClock::now() < retryAfter)
            return;
        bLoaded = true;

        auto textures = TexturePack::LoadResourceTextures();
        if (textures.empty())
            return;

        // The texture pack keeps pointing into this memory, so it's never freed
        auto pack = TexturePack::Build(textures, "WFP_NFSMW_BUTTONS");
        auto buffer = static_cast<uint8_t*>(_aligned_malloc(pack.size(), 0x80));
        if (!buffer)
        {
            bLoaded = false;
            retryAfter = SteadyClock::now() + std::chrono::seconds(5);
            return;
        }
        memcpy(buffer, pack.data(), pack.size());
        for (const auto& texture : textures)
            ButtonTextures.push_back(texture.hash);
        LoadChunks(buffer, int(pack.size()));
    }

    char __stdcall UpdateHotkeyImage(FEObject* object)
    {
        if (object->Type != FE_Image)
            return 1;

        if (MenuCamera::UpdatePrompt(object, LastInputWasPad(), CurrentIconStyle == IconStyle::PlayStation))
            return 1;

        for (const auto& hashes : HotkeyImageHashes)
        {
            if (object->Handle != hashes.pc && object->Handle != hashes.xbox && object->Handle != hashes.playStation)
                continue;

            uint32_t texture = !LastInputWasPad() ? hashes.pc : (CurrentIconStyle == IconStyle::PlayStation ? hashes.playStation : hashes.xbox);
            if (object->Handle != texture)
            {
                object->Handle = texture;
                object->Flags |= 0x2400000;
            }
            break;
        }

        return 1;
    }

    ProtectedGameRef<uint32_t> TitlePrompt;
    uint32_t TitlePromptOriginal = 0;

    SafetyHookInline shFEngService = {};
    void __fastcall FEngService(void* cFEng, void* edx, unsigned int deltaTicks, unsigned int lock)
    {
        LoadButtonTextures();

        if (bIconStyleOutdated.exchange(false))
            CurrentIconStyle = DetectIconStyle();

        if (TitlePromptOriginal)
        {
            constexpr uint32_t PressStartXbox = 0xD18D4C4C;
            constexpr uint32_t PressStartPlayStation = 0xDC64C04C;
            uint32_t prompt = !LastInputWasPad() ? TitlePromptOriginal : (CurrentIconStyle == IconStyle::PlayStation ? PressStartPlayStation : PressStartXbox);
            if (TitlePrompt != prompt)
                TitlePrompt = prompt;
        }

        struct FEObjectCallback
        {
            void* destructor = nullptr;
            void* function = nullptr;
        };

        FEObjectCallback callback = { nullptr, reinterpret_cast<void*>(&UpdateHotkeyImage) };
        void* callbackPointer = &callback;

        uintptr_t package = *reinterpret_cast<uintptr_t*>(reinterpret_cast<uintptr_t>(cFEng) + 0xE0);
        while (package)
        {
            FEPackage::ForAllObjects(reinterpret_cast<void*>(package), nullptr, &callbackPointer);
            uintptr_t next = *reinterpret_cast<uintptr_t*>(package + 4);
            if (next == package)
                break;
            package = next;
        }

        shFEngService.unsafe_fastcall(cFEng, edx, deltaTicks, lock);
    }
}

// Per-frame processing after the game read its actions
namespace
{
    // FE message the game sends when Q is pressed in the main menu
    void* QueueMessage = nullptr;
    void** FEngInstance = nullptr;
    uint32_t QuitMessage = 0;

    std::atomic<bool> QuitRequested = false;

    SafetyHookInline shPollActions = {};
    void __fastcall PollActions(uintptr_t poll, void* edx)
    {
        shPollActions.unsafe_fastcall(poll, edx);
        UpdateDragRace();
        if (!*reinterpret_cast<int*>(poll + 0x24))
            MenuCamera::PollZoom(*reinterpret_cast<float**>(poll + 0x20), ActionFEPrevious, ActionFENext);

        if (QuitRequested.exchange(false) && Input::AtMainMenu())
            reinterpret_cast<void(__thiscall*)(void*, uint32_t, const char*, uint32_t)>(QueueMessage)(*FEngInstance, QuitMessage, nullptr, 0xFF);
    }
}

class InputModule
{
public:
    InputModule()
    {
        WFP::onInitEvent() += []()
        {
            MenuCamera::Init();
            pGamepadIcons = &FixSettings().Int("MAIN.GamepadIcons");
            FixSettings().OnChange("MAIN.GamepadIcons", [] { Input::RefreshIconStyle(); });
            CurrentIconStyle = DetectIconStyle();

            for (const auto& images : HotkeyImages)
                HotkeyImageHashes.push_back({ bStringHash(images.pc), bStringHash(images.xbox), bStringHash(images.playStation) });

            // RenderImage has combined the image and parent colours. Keep its fade, but draw the
            // button in its own colours without changing the state shared with keyboard prompts.
            auto image = hook::pattern("8D 8C 24 90 00 00 00 51 8D 54 24 54 89 44 24 2C 52 8B C1 50 E8 ? ? ? ? 8B 4F 24");
            static auto ButtonColorHook = safetyhook::create_mid(image.get_first(), [](SafetyHookContext& regs)
            {
                auto handle = reinterpret_cast<FEObject*>(regs.edi)->Handle;
                if (std::find(ButtonTextures.begin(), ButtonTextures.end(), handle) != ButtonTextures.end())
                    std::fill_n(reinterpret_cast<int*>(regs.esp + 0x30), 3, 255);
            });

            // Binding table, read by the action polling function
            auto pattern = hook::pattern("51 8B 44 24 08 D9 05 ? ? ? ? 8B 4C 24 0C 6B C0 34 D9 14 24 05");
            Actions = *pattern.get_first<ActionEntry*>(22);

            // Joystick defaults, applied for a new device and by "Reset to defaults"
            pattern = hook::pattern("A1 ? ? ? ? 81 EC 40 02 00 00 53 55 56 33 F6 3B C6 57 8B F9");
            Joysticks = *pattern.get_first<uintptr_t*>(1);
            shSetJoystickDefaults = safetyhook::create_inline(pattern.get_first(), SetJoystickDefaults);

            pattern = hook::pattern("55 8B EC 83 E4 F8 81 EC 4C 03 00 00 8B 45 0C 8B 4D 08 53 56 57 50 68");
            shGetBindingName = safetyhook::create_inline(pattern.get_first(), GetBindingName);

            // The race being driven
            pattern = hook::pattern("8B 0D ? ? ? ? 8B 81 60 19 00 00");
            RaceStatus = *pattern.get_first<const uint8_t**>(2);
            pattern = hook::pattern("56 8B F1 8B 46 04 85 C0 74 06 0F BE 40 2B 5E C3");
            GetRaceType = reinterpret_cast<decltype(GetRaceType)>(pattern.get_first());

            // Q in the main menu
            pattern = hook::pattern("83 FE 71 74 05 83 FE 51 75 17 8B 0D ? ? ? ? 68 FF 00 00 00 6A 00 68 ? ? ? ? E8");
            FEngInstance = *pattern.get_first<void**>(12);
            QuitMessage = *pattern.get_first<uint32_t>(24);
            QueueMessage = injector::GetBranchDestination(pattern.get_first(28)).get();

            pattern = hook::pattern("83 EC 0C 55 56 8B F1 8B 46 24 33 ED 3B C5 89 74 24 0C 0F 85");
            shPollActions = safetyhook::create_inline(pattern.get_first(), PollActions);

            // Joystick state, read by the game's input library: esi = device, DIJOYSTATE2 at ebp-0x13C
            pattern = hook::pattern("8B 85 ? ? ? ? 3B 86");
            static auto JoyStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto device = *reinterpret_cast<IDirectInputDevice8A**>(regs.esi + 0x468);
                auto state = reinterpret_cast<DIJOYSTATE2*>(regs.ebp - 0x13C);
                auto kind = GetPadKind(device);
                if (kind == PadKind::None)
                    return;

                static const float& leftDeadzone = FixSettings().Float("GAMEPAD.LeftStickDeadzone");
                static const float& rightDeadzone = FixSettings().Float("GAMEPAD.RightStickDeadzone");
                WFPStickDeadzone::Apply(state->lX, state->lY, leftDeadzone);
                WFPStickDeadzone::Apply(state->lRx, state->lRy, rightDeadzone);

                auto axis = [](LONG value) -> float
                {
                    return std::clamp((float(value) - 32767.5f) / 32767.5f, -1.0f, 1.0f);
                };

                // The overlay's pad: A B X Y LB RB Back Start LS RS and the d-pad in its own bits; while it's open
                // the game sees a pad at rest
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
                DeveloperOverlay::Gamepad(overlayButtons, int8_t(std::clamp((state->lX - 32767) / 258, -127L, 127L)),
                    int8_t(std::clamp((state->lY - 32767) / 258, -127L, 127L)));
                if (DeveloperOverlay::BlocksInput())
                {
                    state->lX = state->lY = state->lZ = state->lRx = state->lRy = state->lRz = 32767;
                    std::fill(std::begin(state->rgbButtons), std::end(state->rgbButtons), uint8_t(0));
                    state->rgdwPOV[0] = DWORD(-1);
                    Input::Look.stickX = Input::Look.stickY = 0.0f;
                    return;
                }

                SteerDragRace(*state);

                float stickX = axis(state->lRx);
                float stickY = axis(state->lRy);
                Input::UpdateStick(device, stickX, stickY);

                MenuCamera::ReadPad(device, stickX, stickY, state, kind == PadKind::Xidi);
                bool triggers = kind == PadKind::Xidi ? (axis(state->lZ) > 0.5f || axis(state->lRz) > 0.5f) : std::fabs(axis(state->lZ)) > 0.5f;
                bool active = std::fabs(axis(state->lX)) > 0.5f || std::fabs(axis(state->lY)) > 0.5f ||
                    std::fabs(stickX) > 0.3f || std::fabs(stickY) > 0.3f ||
                    triggers || LOWORD(state->rgdwPOV[0]) != 0xFFFF;
                for (int i = 0; i < PadButtonCount && !active; ++i)
                    active = (state->rgbButtons[i] & 0x80) != 0;
                if (active)
                {
                    LastPadInput = SteadyClock::now();
                    LastPad = device;
                }

                unsigned keys = overlayButtons;
                if (axis(state->lZ) > 0.5f) keys |= 0x100;
                if (std::fabs(axis(state->lX)) > 0.5f || std::fabs(axis(state->lY)) > 0.5f) keys |= 0x10000;
                bool allowSelect;
                if (ProfileKeyboard::Pad(keys, allowSelect))
                {
                    // The native package owns spatial navigation and activation of the focused key.
                    std::fill(std::begin(state->rgbButtons) + int(allowSelect), std::end(state->rgbButtons), uint8_t(0));
                    state->lZ = state->lRz = 32767;
                    if (!allowSelect)
                    {
                        state->lX = state->lY = 32767;
                        state->rgdwPOV[0] = DWORD(-1);
                    }
                    return;
                }

                // Keep the meaning of Start until release, even if the menu changes.
                enum class StartPress { Released, Normal, Resume };
                static std::map<IDirectInputDevice8A*, StartPress> startPress;
                auto& start = startPress[device];
                if (!(state->rgbButtons[PadStart] & 0x80))
                    start = StartPress::Released;
                else
                {
                    bool pauseMenu = GameFlowManager::IsPaused() && MenuCamera::AtPauseMenu();
                    if (start == StartPress::Released)
                        start = pauseMenu ? StartPress::Resume : StartPress::Normal;
                    if (start == StartPress::Resume)
                    {
                        state->rgbButtons[PadStart] = 0;
                        if (pauseMenu)
                            state->rgbButtons[PadB] = 0x80;
                    }
                }

                static std::map<IDirectInputDevice8A*, bool> quitHeld;
                bool pressed = (state->rgbButtons[PadBack] & 0x80) ||
                    ((state->rgbButtons[PadLS] & 0x80) && (state->rgbButtons[PadRS] & 0x80));
                if (pressed && !quitHeld[device])
                    QuitRequested = true;
                quitHeld[device] = pressed;
            });

            // Mouse: deltas at ebp-0x14
            pattern = hook::pattern("8B 45 ? 3B C7 75 ? 3B D7");
            static auto MouseStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (hWnd != GetForegroundWindow())
                    return;

                struct MouseState { int dx, dy, wheel; uint8_t button; };
                auto state = reinterpret_cast<MouseState*>(regs.ebp - 0x14);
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
                if (state->dx || state->dy || state->wheel || (state->button & 0x80))
                    LastKeyboardMouseInput = SteadyClock::now();
            });

            // Keyboard: key states at ebp-0x130
            pattern = hook::pattern("89 45 ? 0F 84 ? ? ? ? 8D 4D ? E8");
            static auto KeyboardStateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto keys = reinterpret_cast<uint8_t*>(regs.ebp - 0x130);
                MenuCamera::ReadKeys(keys);
                if (DeveloperOverlay::BlocksInput())
                {
                    std::fill_n(keys, 256, uint8_t(0));
#ifdef ASI_OVERLAY
                    if (DeveloperOverlay::ResetRequested.exchange(false) && !IsFrontEnd() && !GameFlowManager::IsPaused())
                    {
                        for (const auto& binding : Actions[ActionReset].keyboard)
                        {
                            if (binding.type == BindKey && binding.device > 0 && binding.device < 256)
                            {
                                keys[binding.device] = 0x80;
                                break;
                            }
                        }
                    }
#endif
                    return;
                }
                if (std::any_of(keys, keys + 256, [](uint8_t key) { return (key & 0x80) != 0; }))
                    LastKeyboardMouseInput = SteadyClock::now();
            });

            // Raw mouse movement for the free look camera
            RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
            FixSettings().OnChange("MAIN.RawInputMouse", []()
            {
                RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
                RawMouse::Clear();
            });
            ProfileKeyboard::Init();
            onWindowMessage() += [](HWND window, UINT msg, WPARAM w, LPARAM l)
            {
                if (msg == WM_LBUTTONDOWN && !DeveloperOverlay::BlocksInput())
                    ProfileKeyboard::Mouse(window, msg, w, l);
            };
            WFP::onGameProcessEvent() += []()
            {
                ProfileKeyboard::Tick(Input::UsingGamepad(), CurrentIconStyle == IconStyle::PlayStation);
                RawMouse::Update(hWnd.get());
            };
            onWindowMessage() += RawMouse::Message;

            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                if (msg == WM_DEVICECHANGE && (wParam == DBT_DEVNODES_CHANGED || wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE))
                    bIconStyleOutdated = true;
            };

            // Button textures and the front end icons
            pattern = hook::pattern("8B 44 24 08 56 8B 74 24 08 57 8D 3C 06 3B F7 73 ? E8");
            LoadChunks = reinterpret_cast<decltype(LoadChunks)>(pattern.get_first());

            pattern = hook::pattern("E8 ? ? ? ? A1 ? ? ? ? ? ? 85 C0 74");
            shFEngService = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(0)).as_int(), FEngService);

            // "Press START to begin" on the title screen while a pad is used: the prompt's text hash is
            // pushed for the title screen setup
            pattern = hook::pattern("68 ? ? ? ? 68 ? ? ? ? 51 E8 ? ? ? ? 83 C4 ? 3B FB");
            TitlePrompt.SetAddress(pattern.get_first<uint32_t>(1));
            TitlePromptOriginal = TitlePrompt;
        };
    }
} InputModule;
