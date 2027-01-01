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

    // Every action has a list of slots: two keyboard slots, then two for each joystick
    struct ActionSlots
    {
        Binding* slots;
        int32_t count;
    };

    ActionSlots* Actions = nullptr;
    constexpr int DefaultedActions = 47;    // the joystick defaults cover the actions up to FE_ACTION_B5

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
        ActionReset = 18,
        ActionCrew = 19,
        ActionEngageEvent = 20,
        ActionHudLeft = 21,
        ActionHudRight = 22,
        ActionCameraChange = 24,
        ActionLookBack = 25,
        ActionPullback = 26,
        ActionPause = 28,
        ActionFELeft = 29,
        ActionFERight = 30,
        ActionFEUp = 31,
        ActionFEDown = 32,
        ActionFERotateLeft = 33,
        ActionFERotateRight = 34,
        ActionFERotateUp = 35,
        ActionFERotateDown = 36,
        ActionFEAccept = 37,
        ActionFECancel = 38,
        ActionFEStart = 39,
        ActionFEPrevious = 40,      // LB, the "9" key
        ActionFENext = 41,          // RB, the "0" key
        ActionFEKey3 = 43,          // "3"
        ActionFEKey2 = 45,          // "2"
        ActionFEKey1 = 46,          // "1"
        ActionSkipNIS = 47,
        ActionFERightTrigger = 53,
        ActionFELeftTrigger = 54,
    };

    constexpr int ActionCount = 72;

    // Joystick state of the game's input library: lX, lY, lZ, then buttons as 0/128
    constexpr int MaxButtons = 128;

    enum PadButton { PadA, PadB, PadX, PadY, PadLB, PadRB, PadBack, PadStart, PadLS, PadRS, PadButtonCount };

    // Joystick devices of the game. The DirectInput device is at +0x218.
    constexpr int MaxJoysticks = 4;
    uintptr_t* Joysticks = nullptr;

    enum class IconStyle { Xbox, PlayStation };
    const int* pGamepadIcons = nullptr;   // 0 = auto, 1 = Xbox, 2 = PlayStation; also changed in the options menu
    std::atomic<IconStyle> CurrentIconStyle = IconStyle::Xbox;
    std::atomic<bool> bIconStyleOutdated = false;

    // The device states are read by the game's input library, which may run on a thread of its own, while the
    // bindings and the camera are handled on the game's thread: what's shared is guarded or atomic.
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

    IDirectInputDevice8A* GetJoystick(int index)
    {
        if (!Joysticks || index < 0 || index >= MaxJoysticks)
            return nullptr;
        auto joystick = Joysticks[index];
        return (joystick && joystick != uintptr_t(-4)) ? *reinterpret_cast<IDirectInputDevice8A**>(joystick + 0x218) : nullptr;
    }

    PadKind GetJoystickPadKind(int index)
    {
        return GetPadKind(GetJoystick(index));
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
    std::atomic<SteadyClock::rep> LastPadInput = 0;
    std::atomic<IDirectInputDevice8A*> LastPad = nullptr;
    std::atomic<SteadyClock::rep> LastKeyboardMouseInput = 0;

    void MarkInput(std::atomic<SteadyClock::rep>& time)
    {
        time = SteadyClock::now().time_since_epoch().count();
    }

    bool LastInputWasPad()
    {
        return LastPadInput > LastKeyboardMouseInput;
    }
}

export namespace Input
{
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

    struct SharedLookInput
    {
        std::atomic<float> stickX = 0.0f;
        std::atomic<float> stickY = 0.0f;
        std::atomic<int> mouseX = 0;
        std::atomic<int> mouseY = 0;
    } Look;

    // Called once per camera update; mouse deltas accumulate between calls
    LookInput ConsumeLook()
    {
        LookInput result;
        result.stickX = Look.stickX;
        result.stickY = Look.stickY;
        result.mouseX = Look.mouseX.exchange(0);
        result.mouseY = Look.mouseY.exchange(0);
        result.rawMouse = RawMouse::Consume(result.mouseX, result.mouseY);
#ifdef ASI_OVERLAY
        DeveloperOverlay::MouseLook(result.mouseX, result.mouseY);
#endif
        if (result.rawMouse && (result.mouseX || result.mouseY))
            MarkInput(LastKeyboardMouseInput);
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

    bool IsXidiPad(int joystick)
    {
        return IsXidiPad(GetJoystick(joystick));
    }

    // The XInput slot of the pad used last, or -1
    int PadSlot()
    {
        static IDirectInputDevice8A* pad = nullptr;
        static int slot = -1;
        IDirectInputDevice8A* lastPad = LastPad;
        if (pad != lastPad)
        {
            pad = lastPad;
            slot = GetPadSlot(pad);
        }
        return slot;
    }

    // While the title screen is shown, "accept" is pressed twice a second, so that it continues by itself.
    // It only accepts once its prompt has appeared.
    std::atomic<bool> bSkipTitleScreen = false;
    std::atomic<bool> AutoAccept = false;

    void SetSkipTitleScreen(bool enable)
    {
        bSkipTitleScreen = enable;
    }

    void OnSplashScreen(bool shown)
    {
        AutoAccept = shown && bSkipTitleScreen;
    }
}

// Modern default bindings for gamepads
namespace
{
    int DefaultsDevice = 0;

    void Bind(int action, Binding primary, Binding secondary = {})
    {
        auto& entry = Actions[action];
        int slot = 2 + 2 * DefaultsDevice;
        if (!entry.slots || slot + 1 >= entry.count)
            return;

        primary.device = primary.type ? DefaultsDevice : 0;
        secondary.device = secondary.type ? DefaultsDevice : 0;
        entry.slots[slot] = primary;
        entry.slots[slot + 1] = secondary;
    }

    constexpr Binding Button(int button) { return { BindButton, 0, button }; }
    constexpr Binding Pov(int direction) { return { BindPov, 0, direction }; }
    constexpr Binding AxisLow(int axis) { return { BindAxisLow, 0, axis }; }
    constexpr Binding AxisHigh(int axis) { return { BindAxisHigh, 0, axis }; }
    constexpr Binding RotationLow(int axis) { return { BindRotationLow, 0, axis }; }
    constexpr Binding RotationHigh(int axis) { return { BindRotationHigh, 0, axis }; }

    constexpr int PovUp = 0, PovRight = 1, PovDown = 2, PovLeft = 3;
    constexpr int AxisX = 0, AxisY = 1, AxisZ = 2;

    SafetyHookInline shSetJoystickDefaults = {};
    void __stdcall SetJoystickDefaults(int device)
    {
        shSetJoystickDefaults.unsafe_stdcall(device);
        auto kind = GetJoystickPadKind(device);
        if (!Actions || kind == PadKind::None)
            return;

        DefaultsDevice = device;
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
        Bind(ActionCrew, Button(PadRS));
        Bind(ActionPullback, {});
        Bind(ActionEngageEvent, Pov(PovUp));
        Bind(ActionHudLeft, Pov(PovLeft));     // world map
        Bind(ActionHudRight, Pov(PovRight));   // messages
        Bind(ActionSkipNIS, Button(PadA), Button(PadStart));

        // Front end
        Bind(ActionFELeft, Pov(PovLeft), AxisLow(AxisX));
        Bind(ActionFERight, Pov(PovRight), AxisHigh(AxisX));
        Bind(ActionFEUp, Pov(PovUp), AxisLow(AxisY));
        Bind(ActionFEDown, Pov(PovDown), AxisHigh(AxisY));
        Bind(ActionFERotateLeft, RotationLow(AxisX));
        Bind(ActionFERotateRight, RotationHigh(AxisX));
        Bind(ActionFERotateUp, RotationLow(AxisY));
        Bind(ActionFERotateDown, RotationHigh(AxisY));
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
    void __cdecl GetBindingName(char* text, size_t size, int deviceType, Binding* binding)
    {
        constexpr int DeviceKeyboard = 1;
        auto kind = binding ? GetJoystickPadKind(binding->device) : PadKind::None;
        if (deviceType != DeviceKeyboard && binding && binding->type != BindKey && kind != PadKind::None)
        {
            if (auto name = BindingName(*binding, kind))
            {
                strncpy_s(text, size, name, _TRUNCATE);
                return;
            }
        }

        shGetBindingName.unsafe_ccall(text, size, deviceType, binding);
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

    constexpr HotkeyTextures HotkeyImages[] =
    {
        { "PC_KEY_ENTER",       "XBOX_KEY_ENTER",       "PS_KEY_ENTER"       },
        { "PC_KEY_ESC",         "XBOX_KEY_ESC",         "PS_KEY_ESC"         },
        { "PC_KEY_ESC_FRENCH",  "XBOX_KEY_ESC_FRENCH",  "PS_KEY_ESC_FRENCH"  },
        { "PC_KEY_Q",           "XBOX_KEY_Q",           "PS_KEY_Q"           },
        { "L1",                 "XBOX_L1",              "PS_L1"              },
        { "R1",                 "XBOX_R1",              "PS_R1"              },
        { "PC_KEY_9",           "XBOX_KEY_9",           "PS_KEY_9"           },
        { "PC_KEY_0",           "XBOX_KEY_0",           "PS_KEY_0"           },
        { "PC_KEY_1",           "XBOX_KEY_1",           "PS_KEY_1"           },
        { "PC_KEY_2",           "XBOX_KEY_2",           "PS_KEY_2"           },
        { "PC_KEY_3",           "XBOX_KEY_3",           "PS_KEY_3"           },
        { "PC_KEY_4",           "XBOX_KEY_4",           "PS_KEY_4"           },
        { "PC_KEY_SPC",         "XBOX_KEY_SPC",         "PS_KEY_SPC"         },
        { "PC_KEY_SPC_CZECH",   "XBOX_KEY_SPC_CZECH",   "PS_KEY_SPC_CZECH"   },
        { "PC_KEY_SPC_DANISH",  "XBOX_KEY_SPC_DANISH",  "PS_KEY_SPC_DANISH"  },
        { "PC_KEY_SPC_DUTCH",   "XBOX_KEY_SPC_DUTCH",   "PS_KEY_SPC_DUTCH"   },
        { "PC_KEY_SPC_FRENCH",  "XBOX_KEY_SPC_FRENCH",  "PS_KEY_SPC_FRENCH"  },
        { "PC_KEY_SPC_GERMAN",  "XBOX_KEY_SPC_GERMAN",  "PS_KEY_SPC_GERMAN"  },
        { "PC_KEY_SPC_ITALIAN", "XBOX_KEY_SPC_ITALIAN", "PS_KEY_SPC_ITALIAN" },
        { "PC_KEY_SPC_SPANISH", "XBOX_KEY_SPC_SPANISH", "PS_KEY_SPC_SPANISH" },
        { "PC_X",               "XBOX_X",               "PS_X"               },
        { "PC_CLICKDRAG_ICON",  "XBOX_RIGHT_ANALOG",    "PS_RIGHT_ANALOG"    },
        { "PC_LOAD",            "XBOX_LOAD",            "PS_LOAD"            },
    };

    struct HotkeyHashes
    {
        uint32_t pc, xbox, playStation;
    };

    std::vector<HotkeyHashes> HotkeyImageHashes;

    int (__cdecl* LoadChunks)(void* data, int size, bool stopAtUnknown) = nullptr;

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
        auto pack = TexturePack::Build(textures, "WFP_NFSC_BUTTONS");
        auto buffer = static_cast<uint8_t*>(_aligned_malloc(pack.size(), 0x80));
        if (!buffer)
        {
            bLoaded = false;
            retryAfter = SteadyClock::now() + std::chrono::seconds(5);
            return;
        }
        memcpy(buffer, pack.data(), pack.size());
        LoadChunks(buffer, int(pack.size()), false);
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
            constexpr uint32_t PressStartXbox = 0x186AAECC;
            constexpr uint32_t PressStartPlayStation = 0x703A92CC;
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
    void (__cdecl* HandlePadQuit)() = nullptr;
    std::atomic<bool> QuitRequested = false;

    SafetyHookInline shPollActions = {};
    void __fastcall PollActions(uintptr_t poll, void* edx)
    {
        shPollActions.unsafe_fastcall(poll, edx);
        if (!*reinterpret_cast<int*>(poll + 0x24))
            MenuCamera::PollZoom(*reinterpret_cast<float**>(poll + 0x20), ActionFEPrevious, ActionFENext);

        // Pulses of a few polls, twice a second
        static SteadyClock::time_point lastAccept = {};
        static int acceptPolls = 0;
        auto now = SteadyClock::now();
        if (!Input::AutoAccept)
            acceptPolls = 0;
        else if (acceptPolls == 0 && now - lastAccept > std::chrono::milliseconds(500))
        {
            lastAccept = now;
            acceptPolls = 4;
        }
        if (acceptPolls > 0)
        {
            --acceptPolls;
            if (auto values = *reinterpret_cast<float**>(poll + 0x20))
                values[ActionFEAccept] = 1.0f;
        }


        if (QuitRequested.exchange(false) && IsFrontEnd())
            HandlePadQuit();
    }
}

namespace
{
    constexpr uint32_t OriginalRows = 20;
    constexpr uint32_t ExtraFields = 4 * (ActionFELeft - OriginalRows);
    constexpr uint32_t ControllerFields = 1 + 4 * ActionFELeft;
    SafetyHookInline shWriteControls = {};

    char* __fastcall WriteControls(void* controls, void* edx, char* buffer, int format)
    {
        auto end = shWriteControls.unsafe_fastcall<char*>(controls, edx, buffer, format);
        // Keep the original two settings, 20 keyboard rows and controller records in place.
        // Move the extra keys to the end and terminate them with their row count.
        auto field = buffer;
        auto extra = buffer;
        for (uint32_t i = 0; i <= 2 + 4 * ActionFELeft; ++i)
        {
            field = std::find(field, end, '\t');
            if (field == end)
                return end;
            if (i == 2 + 4 * OriginalRows)
                extra = field;
            if (i < 2 + 4 * ActionFELeft)
                ++field;
        }
        std::rotate(extra, field, end);
        *end++ = '\t';
        *end++ = '9';
        *end = 0;
        return end;
    }
}

class InputModule
{
public:
    InputModule()
    {
        WFP::onInitEvent() += []()
        {
            auto writeKeys = hook::pattern("51 8B 44 24 08 53 55 56 8B 74 24 18 57 8B F9 8B 4F 10 56 50 51 E8");
            shWriteControls = safetyhook::create_inline(writeKeys.get_first(), WriteControls);
            auto readKeys = hook::pattern("E8 ? ? ? ? 6A FF 6A 01 8B CF 89 45 04 C7 45 08 00 00 00 00 43 E8 ? ? ? ? 3B D8 0F 8C");
            static auto readInt = reinterpret_cast<int(__thiscall*)(uint32_t*)>(injector::GetBranchDestination(readKeys.get_first()).as_int());
            static auto keyboardRows = safetyhook::create_mid(readKeys.get_first(27), [](SafetyHookContext& regs)
            {
                if (regs.ebx != OriginalRows)
                    return;

                auto script = reinterpret_cast<uint32_t*>(regs.esi);
                auto arguments = reinterpret_cast<const uint8_t*>(script[87]);
                auto first = script[88];
                auto end = first;
                while (end < script[85] && !arguments[12 * end + 1])
                    ++end;

                // Older expanded profiles have nine more rows before the controller count.
                auto remaining = (end - first) % ControllerFields;
                if (remaining == 1 + ExtraFields)
                    return;
                regs.eax = OriginalRows;
                if (remaining != 2 + ExtraFields)
                    return;

                script[88] = end - 1;
                if (readInt(script) == ActionFELeft - OriginalRows)
                {
                    script[88] = end - 1 - ExtraFields;
                    for (auto row = OriginalRows; row < ActionFELeft; ++row)
                    {
                        for (int slot = 0; slot < 2; ++slot)
                            Actions[row].slots[slot] = { readInt(script), readInt(script), 0 };
                    }
                }
                script[88] = first;
            });

            // Show and save all driving actions, ending at the first menu action.
            auto actionCount = hook::pattern("B8 1D 00 00 00 74 05 B8 14 00 00 00 C2 08 00 B8");
            injector::WriteMemory<uint32_t>(actionCount.get_first(8), ActionFELeft, true);

            MenuCamera::Init();
            pGamepadIcons = &FixSettings().Int("MAIN.GamepadIcons");
            FixSettings().OnChange("MAIN.GamepadIcons", [] { Input::RefreshIconStyle(); });
            CurrentIconStyle = DetectIconStyle();

            for (const auto& images : HotkeyImages)
                HotkeyImageHashes.push_back({ bStringHash(images.pc), bStringHash(images.xbox), bStringHash(images.playStation) });

            // Binding table, read by the action value function
            auto pattern = hook::pattern("51 8B 4C 24 0C D9 05 ? ? ? ? 53 D9 54 24 04 56 57 8B 7C 24 14 8B C1 99 8D 34 49 8B 0C FD");
            Actions = *pattern.get_first<ActionSlots*>(31);

            // Joystick defaults for a device, applied for a new device and by "Reset to defaults"
            pattern = hook::pattern("81 EC 68 04 00 00 53 55 56 57 8B BC 24 7C 04 00 00 8B 04 BD");
            Joysticks = *pattern.get_first<uintptr_t*>(20);
            shSetJoystickDefaults = safetyhook::create_inline(pattern.get_first(), SetJoystickDefaults);

            // Retail builds use the same arguments but assign the text and size to opposite registers.
            pattern = hook::pattern("55 8B EC 83 E4 F8 81 EC 0C 02 00 00 53 8B 5D ? 56 8B 75 ? 57");
            shGetBindingName = safetyhook::create_inline(pattern.get_first(), GetBindingName);

            // FEMainStateManager checks whether Q is enabled and opens the dialog on its next screen tick.
            pattern = hook::pattern("84 C0 74 07 C6 05 ? ? ? ? 01 C3 CC CC CC CC");
            HandlePadQuit = reinterpret_cast<decltype(HandlePadQuit)>(pattern.get_first(-5));

            // Invalid controller indices use the game's empty-name path.
            auto controllerName = hook::pattern("83 F8 FF 75 ? B8 ? ? ? ? C2 08 00 8B 04 85 ? ? ? ? 85 C0 74 ? 8D 48 04 85 C9 74 ?");
            static auto emptyControllerName = reinterpret_cast<uintptr_t>(controllerName.get_first<uint8_t>(24) + *controllerName.get_first<int8_t>(23));
            static auto controllerNameHook = safetyhook::create_mid(controllerName.get_first(13), [](SafetyHookContext& regs)
            {
                if (regs.eax >= 8)
                    regs.eip = emptyControllerName;
            });

            // The controller-name scan must use the controller count, not the larger action-source count.
            // Its pointer array holds eight controllers and is followed by keyboard state bytes.
            pattern = hook::pattern("8B 0D ? ? ? ? 8B 5F 20 32 D2 8D 44 09 02 33 F6 85 C0 88 54 24 12");
            injector::WriteMemory<uint32_t>(pattern.get_first(11), 0x9090C18B, true); // mov eax, ecx
            pattern = hook::pattern("8B 0D ? ? ? ? 46 8D 54 09 02 3B F2 7C ? 8A 54 24 12 C6 44 24 13 01");
            injector::WriteMemory<uint32_t>(pattern.get_first(7), 0x9090D18B, true); // mov edx, ecx

            pattern = hook::pattern("83 EC 0C 55 57 8B F9 8B 47 24 33 ED 3B C5 89 7C 24 0C 0F 85");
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
                if (LOWORD(pov) != 0xFFFF)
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
                    Input::Look.stickX = 0.0f;
                    Input::Look.stickY = 0.0f;
                    return;
                }

                float lookX = axis(state->lRx);
                float lookY = axis(state->lRy);
                MenuCamera::ReadPad(device, lookX, lookY, state, kind == PadKind::Xidi);
                bool triggers = kind == PadKind::Xidi ? (axis(state->lZ) > 0.5f || axis(state->lRz) > 0.5f) : std::fabs(axis(state->lZ)) > 0.5f;
                bool active = std::fabs(axis(state->lX)) > 0.5f || std::fabs(axis(state->lY)) > 0.5f ||
                    std::fabs(lookX) > 0.3f || std::fabs(lookY) > 0.3f || triggers || LOWORD(state->rgdwPOV[0]) != 0xFFFF;
                for (int i = 0; i < PadButtonCount && !active; ++i)
                    active = (state->rgbButtons[i] & 0x80) != 0;
                if (active)
                {
                    LastPad = device;
                    MarkInput(LastPadInput);
                }

                unsigned keys = overlayButtons;
                if (axis(state->lZ) > 0.5f) keys |= 0x100;
                if (std::fabs(axis(state->lX)) > 0.5f || std::fabs(axis(state->lY)) > 0.5f) keys |= 0x10000;
                bool allowNavigation;
                if (ProfileKeyboard::Pad(keys, allowNavigation))
                {
                    // Leave navigation to the package. FEAccept would also confirm the dialog underneath.
                    std::fill(std::begin(state->rgbButtons), std::end(state->rgbButtons), uint8_t(0));
                    state->lZ = state->lRz = 32767;
                    if (!allowNavigation)
                    {
                        state->lX = state->lY = 32767;
                        state->rgdwPOV[0] = DWORD(-1);
                    }
                    return;
                }

                // The right stick of the pad in use turns the camera; other pads at rest don't reset it
                static IDirectInputDevice8A* lookDevice = nullptr;
                if (active)
                    lookDevice = device;
                if (!lookDevice || device == lookDevice)
                {
                    Input::Look.stickX = lookX;
                    Input::Look.stickY = lookY;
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
            pattern = hook::pattern("8B 45 ? 3B C7 75");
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
                    MarkInput(LastKeyboardMouseInput);
            });

            // Keyboard: key states at ebp-0x130
            pattern = hook::pattern("8B 83 ? ? ? ? 8B 80");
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
                        const auto& reset = Actions[ActionReset];
                        for (int i = 0; reset.slots && i < reset.count && i < 2; ++i)
                        {
                            const auto& binding = reset.slots[i];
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
                    MarkInput(LastKeyboardMouseInput);
            });

            // Raw mouse movement for the free look camera
            RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
            FixSettings().OnChange("MAIN.RawInputMouse", []()
            {
                RawMouse::Enabled.store(FixSettings().Bool("MAIN.RawInputMouse"));
                RawMouse::Clear();
            });
            ProfileKeyboard::Init();
            onWindowMessage() += ProfileKeyboard::Mouse;
            WFP::onGameProcessEvent() += []()
            {
                RawMouse::Update(hWnd.get());
                ProfileKeyboard::Tick(Input::UsingGamepad(), CurrentIconStyle == IconStyle::PlayStation);
            };
            onWindowMessage() += RawMouse::Message;

            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                if (msg == WM_DEVICECHANGE && (wParam == DBT_DEVNODES_CHANGED || wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE))
                    bIconStyleOutdated = true;
            };

            // Button textures and the front end icons
            pattern = hook::pattern("8B 44 24 08 53 55 56 8B 74 24 10 57 8D 3C 06 3B F7 73 ? 8A 5C 24 1C");
            LoadChunks = reinterpret_cast<decltype(LoadChunks)>(pattern.get_first());

            pattern = hook::pattern("E8 ? ? ? ? 57 8B CE E8 ? ? ? ? 8B F0");
            shFEngService = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(0)).as_int(), FEngService);

            // "Press START to begin" on the title screen while a pad is used: the prompt's text hash is
            // pushed for the title screen setup
            pattern = hook::pattern("68 ? ? ? ? 68 ? ? ? ? 51 E8 ? ? ? ? 83 C4 14 E8");
            TitlePrompt.SetAddress(pattern.get_first<uint32_t>(1));
            TitlePromptOriginal = TitlePrompt;
        };
    }
} InputModule;
