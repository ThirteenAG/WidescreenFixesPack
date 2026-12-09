module;

#include <stdafx.h>
#include "Shared/PadInput.hpp"
#include <cfgmgr32.h>
#pragma comment(lib, "cfgmgr32.lib")

export module Gamepad;

import ComVars;
import Options;

namespace
{
    enum class DeviceType { Pad = 0, Wheel = 1, Keyboard = 3 };

    constexpr int PadControls = 26;
    constexpr uint32_t PadInUseKey = 0x72C3239C;        // UI data: pad or keyboard icons
    constexpr uint32_t PromptIconKey = 0x4D829886;      // UI data: icon of the prompt on screen
    constexpr uint32_t PromptChangedKey = 0x6D8161BB;
    constexpr uint32_t InControllerConfigKey = 0x0414649E;

    struct InputDevice
    {
        virtual void* Destroy(int flags) = 0;
        virtual void Update(float time, int partial) = 0;
        virtual const char* ControlName(int control) = 0;
        virtual const char* Name() = 0;
        virtual int ControlCount() = 0;
        virtual bool IsConnected() = 0;
        virtual bool IsAnalog(int control) = 0;
        virtual double Value(int control) = 0;
        virtual bool HasRumble() = 0;
        virtual void SetRumble(float left, float right, int unused) = 0;
        virtual bool HasForceFeedback() = 0;
        virtual void SetForces(int, int, int, int, int, int, int, int, int) = 0;
        virtual void StopForces() = 0;

        // The place of this method depends on the game's version
        DeviceType Type()
        {
            return (*(DeviceType(__thiscall**)(void*))(At<uintptr_t>(0) + TypeMethod))(this);
        }

        bool IsXInput()
        {
            return At<uintptr_t>(0) == XInputPad;
        }

        template<typename T>
        T& At(size_t offset)
        {
            return *(T*)((uintptr_t)this + offset);
        }

        static inline size_t TypeMethod = 0;
        static inline uintptr_t XInputPad = 0;
    };

    // Fields of the game's XInput pad
    constexpr size_t XInputSlot = 0x254;
    constexpr size_t XInputConnected = 0x258;           // slot + 1, 0 while disconnected
    constexpr size_t XInputState = 0x25C;

    // Field of the game's keyboard: state by scan code, bit 0 = down
    constexpr size_t KeyboardKeys = 0x64;

    // Field of the game's pad mapping
    constexpr size_t SelectedPad = 0x7C;

    struct DeviceList
    {
        void* vtable;
        InputDevice** begin;
        InputDevice** end;
    };

    // The prompts the game has an icon of for both devices
    struct PromptIcon
    {
        int button;
        const char* pad;
        const char* keyboard;
    };

    constexpr PromptIcon PromptIcons[] =
    {
        { 1, "xboxA", "pcSpace" }, { 2, "xboxB", "pcSpace" },
        { 16, "xboxL2", "pcLeftArrow" }, { 17, "xboxR2", "pcRightArrow" },
        { 26, "xboxX", "pcEnter" }, { 27, "xboxY", "pcEnter" },
        { 28, "xboxL2_R2", "pcEnter_Space" }, { 29, "xboxAnalogA", "pcAnalogSpace" },
    };

    DeviceList* (__cdecl* GetDevices)() = nullptr;
    bool (__cdecl* IsPadConnected)() = nullptr;
    void (__thiscall* ShowFooter)(void* footer, void* buttons) = nullptr;
    void* FooterType = nullptr;
    GameRef<uint8_t> bWheelInUse;

    bool bPadUsedLast = true;
    bool bPadIcons = true;
    bool bButtonsChanged = false;
    int nPromptButton = 0;

    // Reads the hex number after a marker, as in "VID_045E" or "VID&0002045E"
    bool HexAfter(const std::wstring& id, const wchar_t* marker, unsigned& value)
    {
        const auto at = id.find(marker);
        return at != std::wstring::npos && swscanf_s(id.c_str() + at + wcslen(marker), L"%x", &value) == 1;
    }

    // Any device of the system with "IG_" in its ID and this product's IDs. A pad on a wireless receiver has the
    // receiver's IDs in DirectInput and other ones on its input device.
    bool HasXInputDeviceID(const GUID* product)
    {
        constexpr ULONG PresentOnly = 0x100;    // CM_GETIDLIST_FILTER_PRESENT, hidden by the targeted Windows version
        ULONG size = 0;
        if (CM_Get_Device_ID_List_SizeW(&size, nullptr, PresentOnly) != CR_SUCCESS)
            return false;
        std::vector<wchar_t> list(size + 1);
        if (CM_Get_Device_ID_ListW(nullptr, list.data(), size, PresentOnly) != CR_SUCCESS)
            return false;

        for (auto id = list.data(); *id; id += wcslen(id) + 1)
        {
            std::wstring upper(id);
            std::transform(upper.begin(), upper.end(), upper.begin(), towupper);
            if (upper.find(L"IG_") == std::wstring::npos)
                continue;
            unsigned vendor = 0, device = 0;
            if ((HexAfter(upper, L"VID_", vendor) || HexAfter(upper, L"VID&", vendor)) &&
                (HexAfter(upper, L"PID_", device) || HexAfter(upper, L"PID&", device)) &&
                MAKELONG(vendor & 0xFFFF, device & 0xFFFF) == (LONG)product->Data1)
                return true;
        }
        return false;
    }

    // Windows adds "IG_" to the path of every device that XInput reads. The game asked WMI for these paths, and a
    // failed or late answer, or an ID written differently (Bluetooth), made it read an Xbox pad through DirectInput,
    // in another button order and without triggers.
    bool __cdecl IsXInputDevice(const GUID* product)
    {
        if (HasXInputDeviceID(product))
            return true;

        UINT count = 0;
        GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST));
        std::vector<RAWINPUTDEVICELIST> devices(count + 16);
        count = (UINT)devices.size();
        count = GetRawInputDeviceList(devices.data(), &count, sizeof(RAWINPUTDEVICELIST));
        if (count == UINT(-1))
            return false;

        for (UINT i = 0; i < count; ++i)
        {
            if (devices[i].dwType != RIM_TYPEHID)
                continue;

            RID_DEVICE_INFO info{ sizeof(info) };
            UINT size = sizeof(info);
            if (GetRawInputDeviceInfoW(devices[i].hDevice, RIDI_DEVICEINFO, &info, &size) == UINT(-1) ||
                MAKELONG(info.hid.dwVendorId, info.hid.dwProductId) != (LONG)product->Data1)
                continue;

            wchar_t path[512]{};
            size = (UINT)std::size(path) - 1;
            if (GetRawInputDeviceInfoW(devices[i].hDevice, RIDI_DEVICENAME, path, &size) != UINT(-1) && wcsstr(path, L"IG_"))
                return true;
        }
        return false;
    }

    // Buttons, triggers and stick directions as bits
    uint32_t PressedControls(const XINPUT_GAMEPAD& pad)
    {
        auto bit = [](bool on, int index) { return uint32_t(on) << index; };
        constexpr int Stick = 16384;
        return pad.wButtons |
            bit(pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 16) | bit(pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 17) |
            bit(pad.sThumbLX > Stick, 18) | bit(pad.sThumbLX < -Stick, 19) | bit(pad.sThumbLY > Stick, 20) | bit(pad.sThumbLY < -Stick, 21) |
            bit(pad.sThumbRX > Stick, 22) | bit(pad.sThumbRX < -Stick, 23) | bit(pad.sThumbRY > Stick, 24) | bit(pad.sThumbRY < -Stick, 25);
    }

    // Finds the XInput pad used last; true if a control was pressed since the last call
    bool ReadXInput(DWORD& slot)
    {
        static std::array<bool, XUSER_MAX_COUNT> connected{};
        static std::array<uint32_t, XUSER_MAX_COUNT> pressed{};
        static DWORD nextEmpty = 0;
        static ULONGLONG nextSearch = 0;

        auto getState = PadInput::XInput().getState;
        if (!getState)
            return false;

        // Reading an empty slot is slow: one of them every quarter of a second
        const auto now = GetTickCount64();
        DWORD search = XUSER_MAX_COUNT;
        if (now >= nextSearch)
        {
            nextSearch = now + 250;
            search = nextEmpty;
            nextEmpty = (nextEmpty + 1) % XUSER_MAX_COUNT;
        }

        bool used = false;
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i)
        {
            if (!connected[i] && i != search)
                continue;
            XINPUT_STATE state{};
            connected[i] = getState(i, &state) == ERROR_SUCCESS;
            const uint32_t controls = connected[i] ? PressedControls(state.Gamepad) : 0;
            if (controls & ~pressed[i])
            {
                slot = i;
                used = true;
            }
            pressed[i] = controls;
        }

        // The pad in use is gone: another one takes over
        if (!connected[slot])
        {
            auto other = std::find(connected.begin(), connected.end(), true);
            if (other != connected.end())
                slot = DWORD(other - connected.begin());
        }
        bPadConnected = connected[slot];
        return used;
    }

    // True if a DirectInput pad was used since the last call. Its axes may rest anywhere.
    bool ReadDirectInput(InputDevice* pad, float time, int partial)
    {
        static std::map<InputDevice*, std::array<double, PadControls>> states;
        pad->Update(time, partial);
        auto [state, added] = states.try_emplace(pad);
        bool used = false;
        for (int i = 0; i < PadControls; ++i)
        {
            const double value = pad->Value(i);
            if (added || std::abs(value - state->second[i]) > 0.5)
            {
                state->second[i] = value;
                used = !added;
            }
        }
        return used;
    }

    void SelectSlot(InputDevice* pad, DWORD slot)
    {
        if (pad->At<DWORD>(XInputSlot) == slot)
            return;
        XINPUT_VIBRATION none{};
        if (pad->At<DWORD>(XInputConnected) && PadInput::XInput().setState)
            PadInput::XInput().setState(pad->At<DWORD>(XInputSlot), &none);
        pad->At<DWORD>(XInputSlot) = slot;
        pad->At<DWORD>(XInputConnected) = 0;
        pad->At<XINPUT_STATE>(XInputState) = {};
    }

    // The game chose one pad at startup, a DirectInput one if there was any, and read XInput's first slot only
    SafetyHookInline shUpdatePad = {};
    void __fastcall UpdatePad(uintptr_t mapping, void* edx, float time, int partial)
    {
        auto& selected = *(InputDevice**)(mapping + SelectedPad);
        static bool started = false;
        auto devices = GetDevices();
        for (auto device = devices->begin; device != devices->end; ++device)
        {
            auto pad = *device;
            if (pad->Type() != DeviceType::Pad)
                continue;
            if (!pad->IsXInput())
            {
                if (ReadDirectInput(pad, time, partial))
                {
                    selected = pad;
                    bPadUsedLast = true;
                }
                continue;
            }

            const bool used = ReadXInput(nPadSlot);
            SelectSlot(pad, nPadSlot);
            if (used || !started)
                selected = pad;
            if (used)
                bPadUsedLast = true;
        }
        started = true;
        shUpdatePad.unsafe_fastcall(mapping, edx, time, partial);
    }

    void ReadKeyboardAndMouse()
    {
        static std::array<uint8_t, 256> keys{};
        static bool buttons[3]{};
        bool used = false;
        auto devices = GetDevices();
        for (auto device = devices->begin; device != devices->end; ++device)
        {
            if ((*device)->Type() != DeviceType::Keyboard)
                continue;
            auto& current = (*device)->At<std::array<uint8_t, 256>>(KeyboardKeys);
            for (size_t i = 0; i < keys.size(); ++i)
                used |= (current[i] & ~keys[i] & 1) != 0;
            keys = current;
        }

        const bool active = hWnd == GetForegroundWindow();
        constexpr int MouseButtons[] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON };
        for (size_t i = 0; i < std::size(MouseButtons); ++i)
        {
            const bool down = active && (GetAsyncKeyState(MouseButtons[i]) & 0x8000);
            used |= down && !buttons[i];
            buttons[i] = down;
        }
        if (used)
            bPadUsedLast = false;
    }

    bool ShowPadIcons(bool connected)
    {
        return connected && (bPadUsedLast || bWheelInUse);
    }

    // The Flash movie of the menus and the HUD
    namespace Flash
    {
        struct Value
        {
            void* owner = nullptr;
            int type = 0;
            union
            {
                const char* string;
                const void* data;
                double number = 0.0;
            };

            static constexpr int Number = 3;
            static constexpr int String = 4;
            static constexpr int Managed = 0x40;

            Value() = default;
            explicit Value(const char* text) : type(String), string(text) {}
            explicit Value(double number) : type(Number), number(number) {}
            Value(const Value&) = delete;
            Value& operator=(const Value&) = delete;

            ~Value()
            {
                if (type & Managed)
                    Release(owner, this, data);
            }

            static inline void (__thiscall* Release)(void* owner, Value* value, const void* data) = nullptr;
        };

        struct Movie
        {
            template<typename T>
            T Method(size_t offset)
            {
                return *(T*)(*(uintptr_t*)this + offset);
            }

            void Set(const std::string& path, const Value& value)
            {
                Method<bool(__thiscall*)(void*, const char*, const Value*, int)>(0x40)(this, path.c_str(), &value, 0);
            }

            double GetNumber(const std::string& path)
            {
                Value value;
                Method<bool(__thiscall*)(void*, Value*, const char*)>(0x44)(this, &value, path.c_str());
                return value.type == Value::Number ? value.number : 0.0;
            }

            void Invoke(const std::string& path, const Value& argument)
            {
                Value result;
                Method<bool(__thiscall*)(void*, const char*, Value*, const Value*, int)>(0x5C)(this, path.c_str(), &result, &argument, 1);
            }

            struct Clip* Root()
            {
                return *(Clip**)((uintptr_t)this + 0x30);
            }
        };

        struct Clip
        {
            template<typename T>
            T& At(size_t offset)
            {
                return *(T*)((uintptr_t)this + offset);
            }

            bool IsMovieClip()
            {
                if (!(At<uint8_t>(0x76) & 0x80))
                    return false;
                auto object = (uintptr_t)this + 0x78;
                return (*(int(__thiscall**)(uintptr_t))(*(uintptr_t*)object + 8))(object) == 2;
            }

            std::span<Clip*> Children()
            {
                return { At<Clip**>(0xC4), At<uint32_t>(0xC8) };
            }

            Clip* Parent()
            {
                return At<Clip*>(0x20);
            }

            bool HasFrame(const char* label)
            {
                int frame = 0;
                return (*(bool(__thiscall**)(void*, const char*, int*, int))(*(uintptr_t*)this + 0x140))(this, label, &frame, 0);
            }

            std::string Path()
            {
                return **(const char***)(GetHandle(this) + 0xC);
            }

            static inline uintptr_t (__thiscall* GetHandle)(Clip* clip) = nullptr;
        };
    }

    void FindButtons(Flash::Clip* clip, std::vector<std::string>& buttons)
    {
        if (clip->HasFrame("Xenon") && clip->HasFrame("Win32"))
        {
            buttons.push_back(clip->Parent()->Path());
            return;
        }
        for (auto child : clip->Children())
        {
            if (child->IsMovieClip())
                FindButtons(child, buttons);
        }
    }

    // A button icon on a screen is a clip with a frame for each icon set, chosen when the screen is built. Both sets have
    // the pad's buttons on the same frames; the frames after them are the keys a screen asked for, or a wheel's controls.
    void RefreshButtons(Flash::Movie* movie)
    {
        constexpr double LastPadButton = 28.0;
        std::vector<std::string> buttons;
        FindButtons(movie->Root(), buttons);
        for (const auto& path : buttons)
        {
            const double button = movie->GetNumber(path + ".content.platform._currentframe");
            if (button < 1.0 || button > LastPadButton)
                continue;
            const Flash::Value icons(bPadIcons ? "Xenon" : "Win32");
            movie->Set(path + "._platform", icons);
            movie->Invoke(path + ".content.gotoAndStop", icons);
            movie->Invoke(path + ".content.platform.gotoAndStop", Flash::Value(button));
        }
    }

    // Shows the prompts on screen again, with the icons of the device in use
    void RefreshPrompts()
    {
        auto manager = GameUI::Manager();
        if (!manager)
            return;
        auto method = [&](size_t offset) { return *(uintptr_t*)(*(uintptr_t*)manager + offset); };
        auto setString = (void(__thiscall*)(void*, uint32_t, const char*, int))method(0x50);
        auto notify = (void(__thiscall*)(void*, uint32_t, int))method(0x60);
        auto find = (uintptr_t(__thiscall*)(void*, void*, int))method(0xF4);

        notify(manager, PadInUseKey, 1);

        // The button row of the menus: a stack of button lists, the last one is shown
        if (auto footer = find(manager, FooterType, 0))
        {
            const auto begin = *(uintptr_t*)(footer + 0xB4);
            const auto end = *(uintptr_t*)(footer + 0xB8);
            if (begin != end)
                ShowFooter((void*)footer, (void*)(end - 0x10));
        }

        // The prompt of a quick time event; its icon is empty when none is shown
        std::string shown;
        if (!GameUI::GetString(PromptIconKey, shown))
            return;
        for (const auto& icon : PromptIcons)
        {
            if (icon.button != nPromptButton || (shown != icon.pad && shown != icon.keyboard))
                continue;
            setString(manager, PromptIconKey, shown == icon.pad ? icon.keyboard : icon.pad, 0);
            notify(manager, PromptChangedKey, 1);
        }
    }
}

class Gamepad
{
public:
    Gamepad()
    {
        WFP::onInitEvent() += []()
        {
            auto isXInputDevice = hook::pattern("81 EC 88 00 00 00 53 56 33 DB 6A 4C 8D 44 24 48 53 50 89 5C 24 20 89 5C 24 18 89 5C 24 4C E8");
            auto devices = hook::pattern("53 B8 01 00 00 00 33 DB 84 05 ? ? ? ? 75 ? 09 05 ? ? ? ? 6A 08 B9");
            auto deviceType = hook::pattern("8B 03 8B 50 ? 8B CB FF D2 83 F8 01 74 10 8B 06 8B 50 04 8B CE 45 FF D2 3B E8 72");
            auto xinputPad = hook::pattern("C7 00 ? ? ? ? 89 90 54 02 00 00 88 88 92 02 00 00 89 88 58 02 00 00");
            auto updatePad = hook::pattern("55 8B EC 83 E4 F8 83 EC 0C 53 56 8B F1 83 7E 7C 00 57 0F 84 ? ? ? ? 8B 4E 7C");
            auto wheel = hook::pattern("8B 50 48 FF D2 8B 0D ? ? ? ? A2 ? ? ? ? 8B 01 8B 50 4C");
            auto prompt = hook::pattern("E8 ? ? ? ? 8B 4D 0C 83 F9 1E 77 2D 0F B6 89");
            auto padInUse = hook::pattern("E8 ? ? ? ? 8B 4C 24 04 0F B6 C0 50 E8 ? ? ? ? C2 04 00");
            auto showFooter = hook::pattern("56 8B F1 8D 4E 70 E8 ? ? ? ? 8B 44 24 08 C7 46 68 00 00 00 00 8B 08 3B 48 04 75 1B");
            auto footerType = hook::pattern("68 ? ? ? ? FF D0 85 C0 74 0C 8B 4C 24 04 51 8B C8 E8 ? ? ? ? C2 0C 00");
            auto footerIcons = hook::pattern("83 7C 24 20 02 75 0E 80 7C 24 08 00 74 07 B1 01 83 C7 20 EB 05 32 C9 83 C7 18");
            auto updateScreens = hook::pattern("56 8B F1 8B 4E 28 85 C9 74 0D D9 44 24 08 51 D9 1C 24 E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 46 1C");
            auto clipHandle = hook::pattern("51 53 55 56 57 8B F9 83 BF 94 00 00 00 00 0F 85 ? ? ? ? 8B 07 8B 50 54 FF D2");
            auto releaseValue = hook::pattern("8B 44 24 04 8B 40 04 25 8F 00 00 00 83 C0 FC 83 F8 04 77 ? FF 24 85 ? ? ? ? 8B 4C 24 08 83 41 08 FF");

            GetDevices = (decltype(GetDevices))devices.get_first();
            InputDevice::TypeMethod = *deviceType.get_first<uint8_t>(4);
            InputDevice::XInputPad = *xinputPad.get_first<uintptr_t>(2);
            ShowFooter = (decltype(ShowFooter))showFooter.get_first();
            FooterType = *footerType.get_first<void*>(1);
            bWheelInUse.SetAddress(*wheel.get_first<uint8_t*>(12));

            injector::MakeJMP(isXInputDevice.get_first(), IsXInputDevice, true);
            shUpdatePad = safetyhook::create_inline(updatePad.get_first(), UpdatePad);

            IsPadConnected = (decltype(IsPadConnected))injector::GetBranchDestination(prompt.get_first()).as_int();
            Flash::Clip::GetHandle = (decltype(Flash::Clip::GetHandle))clipHandle.get_first();
            Flash::Value::Release = (decltype(Flash::Value::Release))releaseValue.get_first();
            static auto UpdateScreensHook = safetyhook::create_mid(updateScreens.get_first(), [](SafetyHookContext& regs)
            {
                if (!bButtonsChanged || GameUI::GetBool(InControllerConfigKey))
                    return;
                bButtonsChanged = false;
                RefreshButtons(*(Flash::Movie**)(*(uintptr_t*)(regs.ecx + 0x38) + 0xC));
            });

            static auto PromptHook = safetyhook::create_mid(prompt.get_first(5), [](SafetyHookContext& regs)
            {
                regs.eax = ShowPadIcons((regs.eax & 0xFF) != 0);
                nPromptButton = *(int*)(regs.ebp + 0xC);
            });

            // Two functions look the same; this one calls the prompts' check
            const bool first = injector::GetBranchDestination(padInUse.get(0).get<void>()).as_int() == (uintptr_t)IsPadConnected;
            static auto PadInUseHook = safetyhook::create_mid(padInUse.get(first ? 0 : 1).get<void>(5), [](SafetyHookContext& regs)
            {
                // The controller settings show the icons of the device being set up
                if (!GameUI::GetBool(InControllerConfigKey))
                    regs.eax = ShowPadIcons((regs.eax & 0xFF) != 0);
            });

            // The button row of the menus, also in the controller settings
            static auto FooterHook = safetyhook::create_mid(footerIcons.get_first(), [](SafetyHookContext& regs)
            {
                *(bool*)(regs.esp + 8) = ShowPadIcons(IsPadConnected());
            });

            WFP::onGameProcessEvent() += []()
            {
                ReadKeyboardAndMouse();
                const bool padIcons = ShowPadIcons(IsPadConnected());
                if (std::exchange(bPadIcons, padIcons) != padIcons)
                {
                    bButtonsChanged = true;
                    RefreshPrompts();
                }
            };
        };
    }
} Gamepad;
