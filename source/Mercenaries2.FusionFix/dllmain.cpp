#include "stdafx.h"
#include "FixSettings.hpp"
#include "windowed.hpp"
#include <d3d9.h>
#include "rawinput.hpp"
#include "../Shared/BufferedRawMouse.hpp"
#include <Xinput.h>
#include <dinput.h>
#include <cctype>

ASI_SETTINGS_EXPORT(FixSettings())

import PostFXCore;

#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif

#include "NativeMenu.hpp"
#include "Effects.hpp"

namespace MercenariesInput
{
    struct VehicleTable
    {
        uint32_t count;
        uint32_t reserved;
        uint32_t capacity;
        uint32_t multiplier;
        const uint32_t* ids;
        const int* indices;

        uint32_t Find(uint32_t character, const uint32_t* vehicles) const
        {
            if (!count || !capacity || !character || !vehicles)
                return 0;
            auto bucket = character * multiplier % capacity;
            for (uint32_t i = 0; i < capacity; ++i)
            {
                const auto index = indices[bucket];
                if (index < 0)
                    return 0;
                if (ids[index] == character)
                    return vehicles[index];
                if (++bucket == capacity)
                    bucket = 0;
            }
            return 0;
        }
    };

    using LocalIndex = int(__cdecl*)(int);
    using FindPlayer = uintptr_t(__cdecl*)(int);
    LocalIndex getLocalIndex;
    FindPlayer findPlayer;
    const VehicleTable* vehicleMap;
    const uint32_t** vehicleIds;
    const uint32_t* actionIndex;
    const uint32_t* bindingsBase;
    HWND* window;
    std::atomic<int> drivingKeys[4];
    std::atomic<bool> modern;
    std::atomic<bool> confine;
    std::atomic<float> cameraSpeed;
    std::atomic<float> leftZone;
    std::atomic<float> rightZone;
    std::atomic<bool> vibration;
    BufferedRawMouse rawMovement;

    std::atomic<bool> inVehicle;
    const int* inputDevice;

    int ScanCode(std::string_view value)
    {
        if (value.empty() || value == "Default")
            return 0;
        if (value == "Up") return 200;
        if (value == "Left") return 203;
        if (value == "Right") return 205;
        if (value == "Down") return 208;
        if (value.size() == 1 && std::isalnum(static_cast<unsigned char>(value.front())))
            return int(MapVirtualKeyW(std::toupper(static_cast<unsigned char>(value.front())), MAPVK_VK_TO_VSC));
        return 0;
    }

    void UpdateVehicle(SafetyHookContext&)
    {
        inVehicle = false;
        const auto index = getLocalIndex(0);
        const auto player = index >= 0 ? findPlayer(index) : 0;
        const auto character = player ? *reinterpret_cast<const uint32_t*>(player + 0x20) : 0;
        const auto vehicle = vehicleMap->Find(character, *vehicleIds);
        inVehicle = vehicle != 0;
#ifdef ASI_OVERLAY
        MercenariesOverlay::Player(character, vehicle);
#endif
    }

    void DrivingKey(SafetyHookContext& regs)
    {
#ifdef ASI_OVERLAY
        // Check the modifiers in the same keyboard sample as the game binding.
        bool shortcut = false;
        if (regs.ecx == DIK_B)
        {
            const auto keyboard = *reinterpret_cast<const uint8_t**>(regs.ebx + 0x810);
            if (keyboard)
                shortcut = keyboard[0x288 + DIK_LCONTROL] || keyboard[0x288 + DIK_RCONTROL];
        }
        if (shortcut || MercenariesOverlay::BlockInput())
        {
            regs.ecx = 0;
            return;
        }
#endif
        if (inVehicle && regs.edi < 4 && regs.ebp == uintptr_t(bindingsBase + 2 * regs.edi))
        {
            const auto code = drivingKeys[regs.edi].load();
            if (code)
                regs.ecx = code;
        }
    }

    void FilterStick(SHORT& x, SHORT& y, float zone, float speed)
    {
        const auto distance = std::hypot(float(x), float(y));
        const auto inner = std::clamp(zone, 0.0f, 0.95f) * 32767.0f;
        if (distance <= inner)
        {
            x = y = 0;
            return;
        }
        const auto radius = std::min((distance - inner) / (32767.0f - inner) * speed, 1.0f);
        const auto factor = radius * 32767.0f / distance;
        x = SHORT(std::lround(float(x) * factor));
        y = SHORT(std::lround(float(y) * factor));
    }

    void Pad(SafetyHookContext& regs)
    {
        if (*reinterpret_cast<const int*>(regs.ebp) < 0)
            return;
        auto& pad = reinterpret_cast<XINPUT_STATE*>(regs.ebp + 4)->Gamepad;
        // The game applies an axial threshold after the poll.
        *reinterpret_cast<uint8_t*>(regs.ebp - 20) = 0;
        FilterStick(pad.sThumbLX, pad.sThumbLY, leftZone.load(), 1.0f);
        FilterStick(pad.sThumbRX, pad.sThumbRY, rightZone.load(), cameraSpeed.load());
    }

    void Rumble(SafetyHookContext& regs)
    {
        if (!vibration.load())
            **reinterpret_cast<XINPUT_VIBRATION**>(regs.esp + 4) = {};
    }

    LRESULT CALLBACK MouseProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        if (msg == WM_INPUT && GET_RAWINPUT_CODE_WPARAM(wp) == RIM_INPUT)
            rawMovement.Read(reinterpret_cast<HRAWINPUT>(lp), [] { return GetForegroundWindow() == *window; });
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void Mouse(SafetyHookContext& regs)
    {
        static const auto receiver = CreateRawInputWindow(L"Mercenaries2Mouse", MouseProc);
        static const auto registered = []()
        {
            RAWINPUTDEVICE device{ HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_MOUSE, 0, receiver };
            if (receiver && RegisterRawInputDevices(&device, 1, sizeof(device)))
                return true;
            OutputDebugStringA("Mercenaries 2: raw mouse registration failed.\n");
            return false;
        }();
        if (!registered)
            return;
        auto& state = *reinterpret_cast<DIMOUSESTATE2*>(regs.esi + 0x3C);
        const auto movement = rawMovement.Take();
        const auto x = LONG(movement.x);
        const auto y = LONG(movement.y);
        // DirectInput can reclaim the process mouse registration when it reacquires the device.
        // Its immediate relative state then contains the raw counts. Never add both sources.
        static bool ownMouse = true;
        if ((ownMouse && !x && !y && (state.lX || state.lY)) || (!ownMouse && (x || y)))
        {
            RAWINPUTDEVICE devices[16]{};
            UINT count = UINT(std::size(devices));
            const auto used = GetRegisteredRawInputDevices(devices, &count, sizeof(RAWINPUTDEVICE));
            if (used != UINT(-1))
            {
                const auto previous = ownMouse;
                ownMouse = std::any_of(devices, devices + used, [](const RAWINPUTDEVICE& device)
                {
                    return device.usUsagePage == HID_USAGE_PAGE_GENERIC && device.usUsage == HID_USAGE_GENERIC_MOUSE &&
                        device.hwndTarget == receiver;
                });
                if (previous && !ownMouse)
                    OutputDebugStringA("Mercenaries 2: using DirectInput relative mouse counts after reacquisition.\n");
            }
        }
        if (ownMouse)
        {
            state.lX = x;
            state.lY = y;
        }
        if (GetForegroundWindow() != *window)
            state.lX = state.lY = 0;
#ifdef ASI_OVERLAY
        MercenariesOverlay::RawMouse(state.lX, state.lY);
#endif
    }

    uintptr_t mousePoll;
    uintptr_t mouseState;
    uintptr_t afterPoll;
    thread_local bool sampledMouse;

    void SampleMouse(SafetyHookContext&)
    {
        // The game normally samples the mouse after building this frame's actions.
        __asm
        {
            mov esi, mouseState
            call dword ptr [mousePoll]
        }
        sampledMouse = true;
    }

    void FinishMouse(SafetyHookContext& regs)
    {
        if (sampledMouse)
        {
            sampledMouse = false;
            regs.eip = afterPoll;
        }
    }

    uintptr_t afterClip;
    void Confine(SafetyHookContext& regs)
    {
        if (GetForegroundWindow() == *window)
        {
            if (confine.load() && !*reinterpret_cast<const int*>(regs.esi + 0x68))
                return;
            ClipCursor(nullptr);
        }
        regs.eip = afterClip;
    }

    struct TextRun
    {
        float bounds[4];
        const wchar_t* text;
        int length;
        uint8_t style[24];
    };
    static_assert(sizeof(TextRun) == 48);

    wchar_t DrivingKeyLabel(unsigned action)
    {
        const auto overrideCode = drivingKeys[action].load();
        const auto code = overrideCode ? overrideCode : bindingsBase[action * 2];
        if (code > 0 && code < 128)
        {
            const auto key = MapVirtualKeyW(code, MAPVK_VSC_TO_VK);
            if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
                return wchar_t(key);
        }
        return 0;
    }

    using LoadFont = void(__stdcall*)(uintptr_t, uint32_t);
    LoadFont loadFont;

    uint32_t ControllerFont(uint32_t font)
    {
        // Reverse the PC text renderer's three keyboard font substitutions.
        switch (font)
        {
        case 0x093F42E5: return 0x9487F0E7;
        case 0x13C26ABC: return 0x1C7E3B7C;
        case 0x339761F4: return 0x6048BB64;
        default: return 0;
        }
    }

    uintptr_t FindFont(uintptr_t manager, uint32_t controller)
    {
        const auto table = *reinterpret_cast<uintptr_t*>(manager + 20);
        if (!table)
            return 0;
        const auto keys = reinterpret_cast<const uint32_t*>(table + 1032);
        for (unsigned probe = 0; probe < 256; ++probe)
        {
            const auto slot = (controller + probe) & 255;
            if (!keys[slot])
                break;
            if (keys[slot] == controller)
            {
                const auto entry = reinterpret_cast<const uintptr_t*>(table + 8)[slot];
                if (entry && *reinterpret_cast<const uintptr_t*>(entry + 24))
                    return *reinterpret_cast<const uintptr_t*>(entry + 24);
                break;
            }
        }
        return 0;
    }

    void PromptFont(SafetyHookContext& regs)
    {
        if (*inputDevice != 2)
            return;

        auto& font = *reinterpret_cast<uint32_t*>(regs.ebp + 0x10);
        const auto controller = ControllerFont(font);
        if (!controller)
            return;

        // Only use a loaded font. Leave the PC face in place during streaming.
        const auto manager = *reinterpret_cast<uintptr_t*>(regs.ebp + 8);
        if (FindFont(manager, controller))
            font = controller;
    }

    void Prompts(SafetyHookContext& regs)
    {
        const auto device = *inputDevice;
        const auto driving = inVehicle.load();
        if (device != 2 && !(device == 0 && driving))
            return;

        auto& runs = *reinterpret_cast<TextRun**>(regs.esp + 4);
        const auto count = *reinterpret_cast<const int*>(regs.esp + 8);
        if (!runs || count <= 0)
            return;

        // The game caches text before the last input device is known. Keep its copy intact.
        static thread_local std::vector<TextRun> copy;
        static thread_local std::vector<std::wstring> labels;
        bool changed = false;
        for (int i = 0; i < count; ++i)
        {
            const auto& run = runs[i];
            if (!run.text || run.length <= 0)
                continue;
            const auto modernDriving = driving && modern.load();
            int start = 0;
            for (int j = 0; j < run.length; ++j)
            {
                const auto glyph = run.text[j];
                if (glyph < 0xE000 || glyph > 0xE013)
                    continue;
                wchar_t key = 0;
                if (device == 2)
                {
                    // The PC fonts already map U+E000 onward to the Xbox button atlas.
                    // Keep the original icon unless DrivingPad changed its action.
                    if (!modernDriving)
                        continue;
                    switch (glyph)
                    {
                    case 0xE004: key = 0xE013; break; // LT -> stick down
                    case 0xE005: key = 0xE007; break; // RT -> RB
                    case 0xE007: key = 0xE012; break; // RB -> stick up
                    case 0xE012: key = 0xE005; break; // stick up -> RT
                    case 0xE013: key = 0xE004; break; // stick down -> LT
                    }
                }
                else if (glyph >= 0xE010)
                {
                    key = DrivingKeyLabel((glyph - 0xE010 + 2) % 4);
                }
                if (!key)
                    continue;

                if (!changed)
                {
                    copy.assign(runs, runs + count);
                    if (labels.size() < size_t(count))
                        labels.resize(count);
                    changed = true;
                }
                auto& text = labels[i];
                if (!start)
                    text.clear();
                text.append(run.text + start, j - start);
                text.push_back(key);
                start = j + 1;
            }
            if (start)
            {
                auto& text = labels[i];
                text.append(run.text + start, run.length - start);
                copy[i].text = text.c_str();
                copy[i].length = int(text.size());
            }
        }
        if (changed)
            runs = copy.data();
    }

    void DrivingPad(SafetyHookContext& regs)
    {
        if (!modern.load() || !inVehicle || regs.ebp != 0)
            return;
        auto actions = reinterpret_cast<uint8_t*>(regs.ebx);
        // Use the triggers for throttle and brake, and the bumpers for weapons.
        std::swap(actions[actionIndex[0]], actions[actionIndex[4]]);
        std::swap(actions[actionIndex[1]], actions[actionIndex[12]]);
        std::swap(actions[actionIndex[4]], actions[actionIndex[5]]);
    }

    void Init(HWND* hwnd)
    {
        window = hwnd;
        auto refresh = []()
        {
            auto& settings = FixSettings();
            confine = settings.Bool("MAIN.ConfineCursor");
            vibration = settings.Bool("MAIN.Vibration");
            modern = settings.Bool("MAIN.ModernControlScheme");
            leftZone = settings.Float("MAIN.LeftStickDeadzone");
            rightZone = settings.Float("MAIN.RightStickDeadzone");
            cameraSpeed = settings.Float("MAIN.GamepadCameraSpeed");
            drivingKeys[0] = ScanCode(settings.Get("MAIN.Accelerate"));
            drivingKeys[1] = ScanCode(settings.Get("MAIN.Brake"));
            drivingKeys[2] = ScanCode(settings.Get("MAIN.SteerLeft"));
            drivingKeys[3] = ScanCode(settings.Get("MAIN.SteerRight"));
        };
        for (auto key : { "MAIN.ConfineCursor", "MAIN.Vibration", "MAIN.ModernControlScheme",
            "MAIN.LeftStickDeadzone", "MAIN.RightStickDeadzone", "MAIN.GamepadCameraSpeed",
            "MAIN.Accelerate", "MAIN.Brake", "MAIN.SteerLeft", "MAIN.SteerRight" })
            FixSettings().OnChange(key, refresh);
        refresh();

        auto local = hook::pattern("50 E8 ? ? ? ? 83 C4 04 EB 03 83 C8 FF 50 E8 ? ? ? ? 83 C4 04 85 C0 74 17 8B 40 20");
        getLocalIndex = reinterpret_cast<LocalIndex>(injector::GetBranchDestination(local.get_first(1)).as_int());
        findPlayer = reinterpret_cast<FindPlayer>(injector::GetBranchDestination(local.get_first(15)).as_int());
        vehicleMap = *hook::pattern("8B 4C 24 0C 51 83 C8 FF BE ? ? ? ? E8 ? ? ? ? 85 C0 7D 26 33 FF 33 F6").get_first<const VehicleTable*>(9);
        vehicleIds = *hook::pattern("8B 15 ? ? ? ? 8B 04 82 8B 0D ? ? ? ? 8B 3C 81 85 FF 74 C6 57 83 C8 FF BE").get_first<const uint32_t**>(11);
        bindingsBase = *hook::pattern("8D 2C AD ? ? ? ? 90 8B 4D 00 85 C9 0F 84").get_first<const uint32_t*>(3);
        actionIndex = *hook::pattern("8B 04 BD ? ? ? ? 8A 8C 37 ? ? ? ? 08 8C 30 ? ? ? ? 8D 84 30").get_first<const uint32_t*>(3);
        static const auto simulationStep = *hook::pattern("F3 0F 11 05 ? ? ? ? F3 0F 59 C2 F3 0F 2C C8 F3 0F 2A C1").get_first<const float*>(4);
        auto poll = hook::pattern("BE ? ? ? ? 88 1D ? ? ? ? E8 ? ? ? ? 39 1D ? ? ? ? 0F 84 ? ? ? ? 83 2D");
        mouseState = *poll.get_first<uintptr_t>(1);
        mousePoll = injector::GetBranchDestination(poll.get_first(11)).as_int();
        afterPoll = uintptr_t(poll.get_first(16));
        static auto latePoll = safetyhook::create_mid(poll.get_first(11), FinishMouse);
        static auto earlyPoll = safetyhook::create_mid(hook::pattern("E8 ? ? ? ? E8 ? ? ? ? D9 44 24 1C 51 D9 1C 24 E8 ? ? ? ? 33 DB 39 1D").get_first(), SampleMouse);
        auto sensitivity = hook::pattern("D9 9E ? ? ? ? 0F B6 47 30 88 86 ? ? ? ? 0F B6 57 31");
        static const auto mouseSensitivity = *sensitivity.get_first<float*>(2);
        static auto mouseScale = safetyhook::create_mid(sensitivity.get_first(6), [](SafetyHookContext& regs)
        {
            // The camera integrates mouse counts as a velocity. Preserve the response at 60 Hz.
            if (*simulationStep > 0.0f)
                *reinterpret_cast<float*>(uintptr_t(mouseSensitivity) + regs.esi) /= 60.0f * std::clamp(*simulationStep, 0.001f, 0.1f);
        });
        static auto vehicle = safetyhook::create_mid(hook::pattern("68 ? ? ? ? 89 2D ? ? ? ? C6 05 ? ? ? ? 00 E8 ? ? ? ? 89 6C 24 14").get_first(), UpdateVehicle);
        static auto bindings = safetyhook::create_mid(hook::pattern("85 C9 0F 84 ? ? ? ? 8D 41 FF 3D FD 00 00 00 77 33 8B 83 10 08 00 00").get_first(), DrivingKey);
        static auto triggers = safetyhook::create_mid(hook::pattern("80 3D ? ? ? ? 00 74 2E 80 3D ? ? ? ? 00 75 1C B8 01 00 00 00").get_first(), DrivingPad);
        inputDevice = *hook::pattern("C7 05 ? ? ? ? 01 00 00 00 83 B9 B4 03 00 00 FF 74 0A C7 05 ? ? ? ? 02 00 00 00").get_first<const int*>(2);
        auto defaultFace = hook::pattern("68 F4 61 97 33 51 E8 ? ? ? ? 8B C6 C3");
        const auto loader = injector::GetBranchDestination(defaultFace.get_first(6)).as_int();
        loadFont = reinterpret_cast<LoadFont>(loader);
        static auto defaultFont = safetyhook::create_mid(defaultFace.get_first(), [](SafetyHookContext& regs)
        {
            // The HUD requests the two larger faces outside Script_LoadFont.
            loadFont(regs.ecx, 0x6048BB64);
            loadFont(regs.ecx, 0x9487F0E7);
            loadFont(regs.ecx, 0x1C7E3B7C);
        });
        static auto promptFont = safetyhook::create_mid(hook::pattern("83 EC 34 53 8B 5D 10 56 57 8B F8 8B 45 08 8B F1 50 8B CB E8 ? ? ? ? 84 C0").get_first(4), PromptFont);
        static auto prompts = safetyhook::create_mid(hook::pattern("55 8B EC 83 E4 F0 83 EC 64 53 56 57 8B F9 8B 47 60 33 C9 3B C1").get_first(), Prompts);
        static auto pad = safetyhook::create_mid(hook::pattern("8B 44 24 10 83 C0 01 81 C5 90 03 00 00 3B 47 48 89 44 24 10").get_first(), Pad);
        static auto rumble = safetyhook::create_mid(hook::pattern("E8 ? ? ? ? A1 ? ? ? ? 0F 57 FF 09 2D ? ? ? ? E9 ? ? ? ? 85 2D").get_first(), Rumble);

        static auto secondMotor = safetyhook::create_mid(hook::pattern("E8 ? ? ? ? A1 ? ? ? ? 0F 57 FF F7 D5 21 2D ? ? ? ?").get_first(), Rumble);
        auto clip = hook::pattern("8D 4C 24 18 51 FF 15 ? ? ? ? 5F 5B 83 C4 24 C3");
        afterClip = uintptr_t(clip.get_first(11));
        static auto cursor = safetyhook::create_mid(clip.get_first(), Confine);
        {
            // Let Windows coalesce cursor moves between frames. The raw input window keeps every delta.
            auto pump = hook::pattern("83 7C 24 10 12 74 ? 6A 01 6A 00 6A 00 6A 00 8D 44 24 1C 50 FF D6 85 C0 75 ? 5F 5B 5E");
            static const auto endPump = uintptr_t(pump.get_first(26));
            static auto cursorMove = safetyhook::create_mid(pump.get_first(7), [](SafetyHookContext& regs)
            {
                if (*reinterpret_cast<const UINT*>(regs.esp + 0x10) == WM_MOUSEMOVE)
                    regs.eip = endPump;
            });
        }
        if (FixSettings().Bool("MAIN.RawInputMouse"))
        {
            static auto rawMouse = safetyhook::create_mid(hook::pattern("F3 0F 7E 06 8B 46 18 8B 54 24 14 66 0F D6 46 1C F3 0F 7E 46 08").get_first(), Mouse);
        }
    }
}

namespace
{
    struct DisplaySettings
    {
        int width;
        int height;
        int format;
        int refresh;
        bool windowed;
    };

    DisplaySettings* display;
    struct DisplayKey
    {
        uint8_t index;
        uint8_t refresh;
        uint16_t height;
        uint16_t width;
        uint8_t bits;
        uint8_t widescreen;
    };
    static_assert(sizeof(DisplayKey) == 8);

    bool firstRun;
    HWND* gameWindow;
    std::atomic<int> mode;
    int width;
    int height;
    std::atomic<bool> positioned;
    std::atomic<uint32_t> pendingSize;
    std::atomic<ULONGLONG> lastResize;
    const char* iniPath;
    uintptr_t* activeRenderer;

    std::atomic<int> LimitValue{ 0 };
    std::atomic<bool> fillMovies{ true };
    std::atomic<float> fovFactor{ 1.0f };
    std::atomic<float> hudAspect{ 0.0f };
    uint8_t** cinematicController;

    struct WidgetRect
    {
        float left, top, right, bottom;
    };

    struct Widget
    {
        void** methods;
        uint8_t padding[0x18];
        int viewport;
        uint8_t reserved[0x10];
        WidgetRect design;
        WidgetRect location;
        uint8_t flags[0x18];
        int fullscreen;
        int anchorX;
        int anchorY;
    };
    static_assert(offsetof(Widget, fullscreen) == 0x68);

    struct WidgetManager
    {
        uint8_t padding[0x44];
        Widget** widgets;
        int capacity;
        int count;
    };

    struct Interface
    {
        uint8_t reserved[0x24];
        Widget* loading;
        uint8_t padding[0x38];
        uintptr_t drawing;
        uint8_t reserved2[4];
        WidgetManager* manager;
    };

    Interface** ui;
    void** flashMethods;
    std::atomic<bool> layoutChanged{ false };

    void RefreshWidgets(SafetyHookContext&)
    {
        if (!layoutChanged.exchange(false) || !*ui || !(*ui)->manager)
            return;

        auto manager = (*ui)->manager;
        for (int i = 0; i < manager->count; ++i)
        {
            auto widget = manager->widgets[i];
            if (widget && !widget->fullscreen && widget->viewport == 1)
                reinterpret_cast<void(__thiscall*)(Widget*)>(widget->methods[23])(widget);
        }
    }

    void LayoutHud(SafetyHookContext& regs)
    {
        const auto widget = reinterpret_cast<const Widget*>(regs.esi);
        if (widget->viewport != 1 || widget->fullscreen)
            return;

        // Native anchors scale the safe margin with the reference width. Give each
        // root a 16:9 reference aligned to its own edge of the selected HUD box.
        const auto width = regs.xmm0.f32[0];
        const auto height = regs.xmm0.f32[1];
        const auto aspect = hudAspect.load();
        const auto box = aspect > 0.0f ? std::min(width, height * aspect) : width;
        const auto reference = std::min(box, height * (16.0f / 9.0f));
        if (reference >= width)
            return;

        const auto anchor = widget->anchorX == 0 ? 0.0f : widget->anchorX == 1 ? 1.0f : 0.5f;
        const auto left = (width - box) * 0.5f + (box - reference) * anchor;
        *reinterpret_cast<float*>(regs.esp + 0x30) = left;
        regs.xmm0.f32[0] = left + reference;
    }

    void LayoutWidget(SafetyHookContext& regs)
    {
        const auto widget = reinterpret_cast<const Widget*>(regs.esi);
        if (widget->viewport > 1 || widget->methods != flashMethods || !widget->fullscreen)
            return;

        const float w = float(display->width);
        const float h = float(display->height);
        auto& rect = *reinterpret_cast<WidgetRect*>(regs.esp + 0x40);
        const auto halfWidth = std::min(w, h * (16.0f / 9.0f)) * 0.5f;
        const auto halfHeight = halfWidth * (9.0f / 16.0f);
        rect.left = w * 0.5f - halfWidth;
        rect.right = w * 0.5f + halfWidth;
        rect.top = h * 0.5f - halfHeight;
        regs.xmm0.f32[0] = h * 0.5f + halfHeight;
    }

    void DrawFooter(SafetyHookContext& regs)
    {
        if (MercMenu::footerWidget != regs.esi || !*ui || !(*ui)->drawing)
            return;
        auto font = MercenariesInput::FindFont((*ui)->drawing, 0x6048BB64);
        if (!font)
            font = MercenariesInput::FindFont((*ui)->drawing, 0x339761F4);
        if (!font)
            return;

        const auto& rect = reinterpret_cast<const Widget*>(regs.esi)->location;
        const float scale = (rect.right - rect.left) / 1280.0f;
        const float left = rect.left + (MercMenu::pausedFooter ? 84.0f : 645.0f) * scale;
        const float top = rect.top + (MercMenu::pausedFooter ? 665.0f : 625.0f) * scale;
        struct alignas(16) Run
        {
            float x, y, scaleX, scaleY;
            const wchar_t* text;
            int length;
            uint32_t reserved[2];
            float color[4];
        };
        Run run{ left, top, scale, scale, MercMenu::footer.c_str(), int(MercMenu::footer.size()), {}, { 1, 1, 1, 1 } };
        using Draw = void(__thiscall*)(uintptr_t, Run*, int);
        const auto draw = reinterpret_cast<Draw>((*reinterpret_cast<uintptr_t**>(font))[1]);
        draw(font, &run, 1);
        if (!MercMenu::warning.empty())
        {
            run.x = MercMenu::pausedFooter ? rect.left + 410 * scale : left - 140 * scale;
            run.y = MercMenu::pausedFooter ? top : top - 32 * scale;
            run.scaleX = scale * std::min(0.9f, 42.0f / float(MercMenu::warning.size()));
            run.text = MercMenu::warning.c_str();
            run.length = int(MercMenu::warning.size());
            draw(font, &run, 1);
        }
    }

    void FlashMouse(SafetyHookContext& regs)
    {
        const auto widget = reinterpret_cast<const Widget*>(regs.ebx);
        if (widget->viewport > 1 || !widget->fullscreen)
            return;

        MercMenu::Update(regs);
        // Flash expects coordinates relative to the movie viewport.
        regs.eax -= std::lround(widget->location.left);
        *reinterpret_cast<int*>(regs.esp) -= std::lround(widget->location.top);
    }

    void LoadingMargins(SafetyHookContext& regs)
    {
        if (!*ui || (*ui)->loading != reinterpret_cast<Widget*>(regs.esi) || !*activeRenderer)
            return;
        auto device = *reinterpret_cast<IDirect3DDevice9**>(*activeRenderer + 0x5BC);
        if (!device)
            return;

        // Hide the unfinished world outside the loading picture.
        const auto w = display->width;
        const auto h = display->height;
        const auto x = (w - MulDiv(h, 16, 9)) / 2;
        const auto y = (h - MulDiv(w, 9, 16)) / 2;
        if (x > 0)
        {
            D3DRECT sides[] = { { 0, 0, x, h }, { w - x, 0, w, h } };
            device->Clear(2, sides, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
        }
        else if (y > 0)
        {
            D3DRECT bars[] = { { 0, 0, w, y }, { 0, h - y, w, h } };
            device->Clear(2, bars, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
        }
    }

    class Pacer
    {
        LONGLONG frequency = 0, next = 0, remainder = 0;
        int previousFPS = 0;
        HANDLE timer = nullptr;
        bool timerAttempted = false;

        static LONGLONG Now()
        {
            LARGE_INTEGER value{};
            QueryPerformanceCounter(&value);
            return value.QuadPart;
        }

        void WaitUntil(LONGLONG target)
        {
            const auto remaining = target - Now();
            const auto spin = std::max<LONGLONG>(1, frequency / 5000);
            if (remaining > spin)
            {
                if (!timerAttempted)
                {
                    timerAttempted = true;
                    timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
                }
                LARGE_INTEGER due{};
                due.QuadPart = -((remaining - spin) * 10000000 / frequency);
                if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
                    WaitForSingleObject(timer, INFINITE);
                else
                    Sleep(DWORD((remaining - spin) * 1000 / frequency));
            }
            while (Now() < target)
                YieldProcessor();
        }

    public:
        Pacer()
        {
            LARGE_INTEGER value{};
            if (QueryPerformanceFrequency(&value))
                frequency = value.QuadPart;
            if (frequency <= 0)
                OutputDebugStringA("Mercenaries 2: frame pacing clock unavailable.\n");
        }

        Pacer(const Pacer&) = delete;
        Pacer& operator=(const Pacer&) = delete;

        ~Pacer()
        {
            if (timer)
                CloseHandle(timer);
        }

        void Limit(int fps)
        {
            if (!fps || frequency <= 0)
            {
                next = remainder = 0;
                previousFPS = 0;
                return;
            }
            fps = std::clamp(fps, 30, 1000);
            const auto period = std::max<LONGLONG>(1, frequency / fps);
            const auto now = Now();
            if (fps != previousFPS || !next || now < next - period * 4)
            {
                next = now + period;
                remainder = frequency % fps;
                previousFPS = fps;
                return;
            }
            if (now < next)
                WaitUntil(next);
            // Keep small timer corrections but never repay a stall with a burst of short frames.
            const auto tolerance = std::min(period / 16, frequency / 1000);
            next = std::max(next, Now() - tolerance) + period;
            remainder += frequency % fps;
            if (remainder >= fps)
            {
                ++next;
                remainder -= fps;
            }
        }
    };

    void FrameMovie(SafetyHookContext& regs)
    {
        const auto video = *reinterpret_cast<const uint32_t**>(regs.edx + 0x34);
        if (!video[0] || !video[1])
            return;

        const int screenWidth = display->width;
        const int screenHeight = display->height;
        auto rect = reinterpret_cast<int*>(regs.edx + 0x0C);
        if (video[0] == 600 && video[1] == 720)
        {
            // The shell videos are embedded at the right edge of the menu.
            const auto scale = std::min(screenWidth / 1280.0, screenHeight / 720.0);
            rect[2] = int(std::round(video[0] * scale));
            rect[3] = int(std::round(video[1] * scale));
            rect[0] = (screenWidth + int(std::round(1280 * scale))) / 2 - rect[2];
            rect[1] = (screenHeight - rect[3]) / 2;
            return;
        }
        const int available = fillMovies.load() ? screenWidth : std::min(screenWidth, screenHeight * 4 / 3);
        const double scale = std::min(double(available) / video[0], double(screenHeight) / video[1]);
        rect[2] = int(std::round(video[0] * scale));
        rect[3] = int(std::round(video[1] * scale));
        rect[0] = (screenWidth - rect[2]) / 2;
        rect[1] = (screenHeight - rect[3]) / 2;
    }

    void SkipLogo(SafetyHookContext& regs)
    {
        const auto path = reinterpret_cast<const char*>(regs.edi + 0x44);
        const auto slash = strrchr(path, '\\');
        const auto name = slash ? slash + 1 : path;
        if (!_stricmp(name, "EA.bik") || !_stricmp(name, "Pandemic.bik"))
            *reinterpret_cast<bool*>(regs.edi + 0x14A) = true;
    }

    std::atomic<bool> smaa;
    bool processed;
    DWORD filtering;
    DWORD configuredSamplers;
    DWORD supportedFiltering;

    void Filter(SafetyHookContext& regs)
    {
        if (regs.edx >= 16 || !*activeRenderer)
            return;
        const auto mask = 1u << regs.edx;
        if (!(configuredSamplers & mask))
        {
            auto device = *reinterpret_cast<IDirect3DDevice9**>(*activeRenderer + 0x5BC);
            if (!device)
                return;
            if (!supportedFiltering)
            {
                D3DCAPS9 caps{};
                if (FAILED(device->GetDeviceCaps(&caps)))
                    return;
                supportedFiltering = caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC ?
                    std::min(filtering, caps.MaxAnisotropy) : 1;
            }
            if (supportedFiltering <= 1 || FAILED(device->SetSamplerState(regs.edx, D3DSAMP_MAXANISOTROPY, supportedFiltering)))
                return;
            configuredSamplers |= mask;
        }
        regs.edi = D3DTEXF_ANISOTROPIC;
    }

    void BeforeHud(SafetyHookContext& regs)
    {
        if (processed || regs.ebx != 1 || !smaa.load() || !*activeRenderer)
            return;
        auto device = *reinterpret_cast<IDirect3DDevice9**>(*activeRenderer + 0x5BC);
        IDirect3DSurface9* target = nullptr;
        if (!device || FAILED(device->GetRenderTarget(0, &target)))
            return;
        IDirect3DSurface9* back = nullptr;
        device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
        D3DVIEWPORT9 viewport{};
        IDirect3DStateBlock9* state = nullptr;
        if (back == target && SUCCEEDED(device->GetViewport(&viewport)) && SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &state)))
        {
            IDirect3DSurface9* depth = nullptr;
            device->GetDepthStencilSurface(&depth);
            device->SetDepthStencilSurface(nullptr);
            CPostFX::bSmaaEnabled = true;
            CPostFX::RenderSMAA(device);
            processed = true;
            device->SetRenderTarget(0, target);
            device->SetDepthStencilSurface(depth);
            device->SetViewport(&viewport);
            state->Apply();
            state->Release();
            if (depth)
                depth->Release();
        }
        if (back)
            back->Release();
        target->Release();
    }


    void Pace(SafetyHookContext& regs)
    {
        processed = false;
#ifdef ASI_OVERLAY
        MercenariesOverlay::Present(*reinterpret_cast<IDirect3DDevice9**>(regs.eax + 0x5BC), *gameWindow);
#endif
        static Pacer pacer;
        int fps = LimitValue.load();
        if (fps == -1)
        {
            static HMONITOR previous = nullptr;
            static int rate = 60;
            const auto monitor = MonitorFromWindow(*gameWindow, MONITOR_DEFAULTTONEAREST);
            if (monitor != previous)
            {
                MONITORINFOEXW info{};
                info.cbSize = sizeof(info);
                DEVMODEW settings{};
                settings.dmSize = sizeof(settings);
                if (GetMonitorInfoW(monitor, &info) && EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &settings))
                    rate = settings.dmDisplayFrequency >= 30 ? settings.dmDisplayFrequency : 60;
                previous = monitor;
            }
            fps = rate;
        }
        pacer.Limit(fps);
    }

    void PrepareMode(SafetyHookContext& regs)
    {
        if (mode)
            display->windowed = true;
        if (firstRun || display->width < 640 || display->height < 480 || display->width > 7680 || display->height > 4320)
        {
            MONITORINFO info{ sizeof(info) };
            const auto monitor = MonitorFromWindow(*gameWindow, MONITOR_DEFAULTTOPRIMARY);
            if (GetMonitorInfoW(monitor, &info))
            {
                display->width = info.rcMonitor.right - info.rcMonitor.left;
                display->height = info.rcMonitor.bottom - info.rcMonitor.top;
            }
            else
            {
                display->width = 640;
                display->height = 480;
            }
            display->refresh = 0;
            firstRun = false;
        }
        display->format = 1;
        width = display->width;
        height = display->height;
        const auto modes = *reinterpret_cast<const DisplayKey**>(regs.ecx + 0x5D4);
        const auto count = *reinterpret_cast<const int*>(regs.ecx + 0x5D8);
        // A window can have an arbitrary size. The renderer still needs a valid adapter mode.
        const DisplayKey* closest = nullptr;
        auto distance = INT_MAX;
        int best = 0;
        for (int i = 0; i < count; ++i)
        {
            const auto& key = modes[i];
            if (key.bits != 32 || key.width < 640 || key.height < 480)
                continue;
            const auto delta = std::abs(width - int(key.width)) + std::abs(height - int(key.height));
            if (delta < distance || (delta == distance && closest && key.refresh > closest->refresh))
            {
                distance = delta;
                closest = &key;
            }
            if (!delta)
            {
                if (key.refresh == display->refresh)
                    return;
                best = std::max(best, int(key.refresh));
            }
        }
        if (best)
            display->refresh = best;
        else if (closest)
        {
            display->width = closest->width;
            display->height = closest->height;
            display->refresh = closest->refresh;
        }
    }

    void PositionWindow(HWND window)
    {
        positioned = false;
        const auto monitor = WindowStyle::MonitorRect(window);
        const bool borderless = mode == 2;
        const auto style = borderless ? WS_POPUP : WS_OVERLAPPEDWINDOW;
        SetWindowLongPtrW(window, GWL_STYLE, style | WS_VISIBLE);
        SetWindowLongPtrW(window, GWL_EXSTYLE, WS_EX_APPWINDOW);
        SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
        WindowStyle::Place(window, borderless ? monitor.right - monitor.left : width,
            borderless ? monitor.bottom - monitor.top : height, FALSE);
        positioned = true;
    }

    void SetBackBuffer(D3DPRESENT_PARAMETERS& params, int w, int h)
    {
        display->width = w;
        display->height = h;
        display->windowed = true;
        params.Windowed = TRUE;
        params.FullScreen_RefreshRateInHz = 0;
        params.BackBufferWidth = w;
        params.BackBufferHeight = h;
    }

    void ApplyWindow(SafetyHookContext& regs)
    {
        const auto window = *gameWindow;
        PositionWindow(window);
        pendingSize = 0;
        RECT client{};
        GetClientRect(window, &client);
        auto& params = *reinterpret_cast<D3DPRESENT_PARAMETERS*>(regs.esi + 0x584);
        SetBackBuffer(params, client.right > 0 ? client.right : width, client.bottom > 0 ? client.bottom : height);
    }

    void WindowMessage(SafetyHookContext& regs)
    {
        const auto window = reinterpret_cast<HWND>(regs.ebx);
        const auto key = *reinterpret_cast<WPARAM*>(regs.esp + 0x18);
        if (regs.esi == WM_MOUSEWHEEL && window == *gameWindow && MercMenu::active.load())
            MercMenu::wheel.fetch_add(GET_WHEEL_DELTA_WPARAM(key));
        if (!mode || !positioned || window != *gameWindow)
            return;

        if (regs.esi == WM_GETMINMAXINFO)
        {
            const auto frame = WindowStyle::FrameOf(window);
            reinterpret_cast<MINMAXINFO*>(regs.ebp)->ptMinTrackSize = { 640 + frame.Width(), 480 + frame.Height() };
        }
        if (regs.esi == WM_SYSKEYDOWN && key == VK_RETURN && (regs.ebp & (1u << 29)))
        {
            regs.esi = WM_NULL;
            if (regs.ebp & (1u << 30))
                return;
            mode = mode == 1 ? 2 : 1;
            PositionWindow(window);
        }
        else if (regs.esi != WM_SIZE || key == SIZE_MINIMIZED)
            return;

        RECT client{};
        if (GetClientRect(window, &client) && client.right >= 640 && client.bottom >= 480 &&
            client.right <= 7680 && client.bottom <= 4320)
        {
            lastResize = GetTickCount64();
            pendingSize = MAKELONG(client.right, client.bottom);
        }
    }

    void ResizeDevice(SafetyHookContext& regs)
    {
        if (regs.eax != D3D_OK || !pendingSize || GetTickCount64() - lastResize.load() < 150)
            return;
        auto size = pendingSize.exchange(0);
        if (!size || (LOWORD(size) == display->width && HIWORD(size) == display->height))
            return;

        auto& params = *reinterpret_cast<D3DPRESENT_PARAMETERS*>(*activeRenderer + 0x584);
        SetBackBuffer(params, LOWORD(size), HIWORD(size));
        if (mode == 1 && !IsZoomed(*gameWindow))
        {
            width = display->width;
            height = display->height;
            WritePrivateProfileStringA("Render", "ScrW", std::to_string(width).c_str(), iniPath);
            WritePrivateProfileStringA("Render", "ScrH", std::to_string(height).c_str(), iniPath);
        }
        // Let the game release its resources and run its usual reset and UI notification.
        regs.eax = D3DERR_DEVICENOTRESET;
    }

    void CorrectProjection(float viewWidth, float viewHeight, float cameraAspect, float& horizontal, float& tangent)
    {
        // The camera has already calculated its tangent from the authored aspect.
        // The engine multiplies this factor by height / width before building the matrix.
        if (viewWidth > 0.0f && viewHeight > 0.0f && cameraAspect > 0.0f)
        {
            const auto ratio = viewWidth / viewHeight;
            horizontal = ratio * ratio / cameraAspect;
            const auto factor = fovFactor.load();
            if (factor == 1.0f || !*cinematicController || (*cinematicController)[0x528])
                return;

            // Zoomed views use a camera angle below the normal 55 degrees.
            const auto halfAngle = std::atan(tangent);
            if (halfAngle < 0.359f * cameraAspect)
                return;
            const auto vertical = std::atan(tangent / cameraAspect);
            tangent = cameraAspect * std::tan(std::min(vertical * factor, 1.309f));
        }
    }

    struct TickClock
    {
        const float* step;
        const float* scale;
        double fraction = 0.0;

        int Advance()
        {
            // Keep the part of a 3000 Hz tick that the two native integer conversions discard.
            double whole = 0.0;
            fraction = std::modf(fraction + double(*step) * 3000.0 * double(*scale), &whole);
            return int(whole);
        }
    };

    void FixClocks()
    {
        auto simulation = hook::pattern("F3 0F 11 05 ? ? ? ? F3 0F 59 C2 F3 0F 2C C8 F3 0F 2A C1 F3 0F 59 05 ? ? ? ? F3 0F 11 0D ? ? ? ?");
        auto secondary = hook::pattern("F3 0F 59 05 ? ? ? ? F3 0F 2C C8 01 0D ? ? ? ? 59 C3");
        static TickClock main{ *simulation.get_first<const float*>(4), *simulation.get_first<const float*>(24) };
        static TickClock other{ *simulation.get_first<const float*>(32), *secondary.get_first<const float*>(4) };
        static auto first = safetyhook::create_mid(hook::pattern("01 15 ? ? ? ? F3 0F 59 CA F3 0F 2C C1 F3 0F 2A C0").get_first(), [](SafetyHookContext& regs)
        {
            regs.edx = main.Advance();
        });
        static auto second = safetyhook::create_mid(secondary.get_first(12), [](SafetyHookContext& regs)
        {
            regs.ecx = other.Advance();
        });
    }

    void ExpandModeList()
    {
        static const auto addMode = uintptr_t(hook::pattern("56 6A 20 51 52 8D 44 24 48 8B CB E8 ? ? ? ? 8B 08 23 48 04").get_first());
        static const auto nextMode = uintptr_t(hook::pattern("8B 44 24 14 83 C0 01 3B 44 24 24 89 44 24 14 0F 82").get_first());
        // The menu stores refresh in one byte. Keep adapter validation and duplicate filtering.
        static auto modes = safetyhook::create_mid(hook::pattern("8B 74 24 30 83 FE 55 0F 87 ? ? ? ? 8B C2 85 C0 89 44 24 10 DB 44").get_first(), [](SafetyHookContext& regs)
        {
            regs.esi = *reinterpret_cast<uint32_t*>(regs.esp + 0x30);
            const auto index = *reinterpret_cast<uint32_t*>(regs.esp + 0x14);
            regs.eip = regs.esi <= 255 && index < 255 ? addMode : nextMode;
        });
    }

    void Init()
    {
        WindowedModeWrapper::EnableDpiAwareness();
        mode = FixSettings().Int("MAIN.WindowMode");
        gameWindow = *hook::pattern("8D 96 84 05 00 00 52 8B 15 ? ? ? ? 57 52 8B 15").get_first<HWND*>(9);
        MercenariesInput::Init(gameWindow);
        MercenariesEffects::Init();
#ifdef ASI_OVERLAY
        MercenariesOverlay::Init();
#endif
        activeRenderer = *hook::pattern("8B 15 ? ? ? ? 8B 82 BC 05 00 00 8B 08 8B 51 0C 50 FF D2").get_first<uintptr_t*>(2);
        filtering = FixSettings().Int("GRAPHICS.AnisotropicFiltering");
        if (filtering > 1)
        {
            auto linear = hook::pattern("E8 ? ? ? ? F6 43 28 40 74 05 BF 01 00 00 00 B9 07 00 00 00");
            static auto minFilter = safetyhook::create_mid(linear.get_first(), Filter);
            // The next state reuses the register for the mip filter, which cannot be anisotropic.
            static auto mipFilter = safetyhook::create_mid(linear.get_first(5), [](SafetyHookContext& regs)
            {
                regs.edi = D3DTEXF_LINEAR;
            });
        }
        auto refreshAA = []() { smaa = FixSettings().Bool("GRAPHICS.SMAA"); };
        FixSettings().OnChange("GRAPHICS.SMAA", refreshAA);
        refreshAA();
        static auto hud = safetyhook::create_mid(hook::pattern("8B 46 60 8B 4E 68 50 53 51 E8 ? ? ? ? 85 DB 75 0B").get_first(), BeforeHud);
        static auto reset = safetyhook::create_mid(hook::pattern("8B 08 8B 51 40 81 C6 84 05 00 00 56 50 FF D2").get_first(), [](SafetyHookContext& regs)
        {
            configuredSamplers = supportedFiltering = 0;
            CPostFX::Shutdown();
            CPostFX::OnDeviceReset();
#ifdef ASI_OVERLAY
            MercenariesOverlay::BeforeReset(reinterpret_cast<IDirect3DDevice9*>(regs.eax));
#endif
        });
        auto refresh = []()
        {
            LimitValue.store(FixSettings().Int("MAIN.FPSLimit"));
        };
        FixSettings().OnChange("MAIN.FPSLimit", refresh);
        refresh();
        static auto present = safetyhook::create_mid(hook::pattern("8B 80 BC 05 00 00 8B 08 8B 51 44 6A 00 6A 00 6A 00 6A 00 50 FF D2 C3").get_first(), Pace);
        if (FixSettings().Bool("MAIN.SkipIntro"))
        {
            static auto logo = safetyhook::create_mid(hook::pattern("C6 05 ? ? ? ? 01 5E 5D 5B 83 C4 10 C3").get_first(), SkipLogo);
        }

        auto lookup = hook::pattern("A1 ? ? ? ? 8B 15 ? ? ? ? 52 8B 15 ? ? ? ? 83 C0 01 C1 E0 04 50 A1 ? ? ? ? 52 50");
        display = *lookup.get_first<DisplaySettings*>(26);
        ExpandModeList();
        FixClocks();
        // The menu has six labels. The adapter can expose fewer sample counts.
        auto readSamples = hook::pattern("6A 32 68 ? ? ? ? 68 ? ? ? ? 89 35 ? ? ? ? FF D5 68 ? ? ? ? 68 ? ? ? ? 8B F0 E8 ? ? ? ? 83 C4 08");
        static auto sampleIndex = *readSamples.get_first<uint32_t*>(14);
        static auto checkSamples = safetyhook::create_mid(readSamples.get_first(12), [](SafetyHookContext& regs)
        {
            if (regs.esi > 5)
                regs.esi = 0;
        });
        static const auto reconfigure = uintptr_t(hook::pattern("C6 44 24 12 01 3B FE 74 35 6A 01").get_first());
        static auto missingSample = safetyhook::create_mid(hook::pattern("8B 50 10 3B 93 94 05 00 00 75 5C 8B 8B 8C 05 00 00").get_first(), [](SafetyHookContext& regs)
        {
            if (!regs.eax)
            {
                *sampleIndex = 0;
                regs.eip = reconfigure;
            }
        });
        cinematicController = *hook::pattern("8B 35 ? ? ? ? 8A 44 24 14 38 86 28 05 00 00 74 22 84 C0").get_first<uint8_t**>(2);
        auto refreshView = []()
        {
            fovFactor.store(FixSettings().Float("MAIN.FOVFactor"));
            const auto constraint = ParseWidescreenHudOffset(FixSettings().Get("MAIN.HudAspectRatioConstraint"));
            const auto aspect = constraint && std::isfinite(*constraint) ? std::clamp(*constraint, 4.0f / 3.0f, 32.0f / 9.0f) : 0.0f;
            if (hudAspect.exchange(aspect) != aspect)
                layoutChanged.store(true);
        };
        FixSettings().OnChange("MAIN.FOVFactor", refreshView);
        FixSettings().OnChange("MAIN.HudAspectRatioConstraint", refreshView);
        refreshView();
        ui = *hook::pattern("8B 2D ? ? ? ? 38 5D 04 74 1D 8B 75 64 E8 ? ? ? ? 84 C0 75 1E 8B 75 5C").get_first<Interface**>(2);
        flashMethods = *hook::pattern("C7 06 ? ? ? ? 8D 86 F0 01 00 00 F3 0F 11 8E B0 01 00 00").get_first<void**>(2);
        MercMenu::acceptKey = *hook::pattern("A1 ? ? ? ? 83 E8 06 F7 D8 1B C0 83 E0 03 83 C0 0D EB").get_first<const int*>(1);
        static auto footer = safetyhook::create_mid(hook::pattern("8B 50 74 FF D2 80 BE EC 01 00 00 00 74 ? 8B 07 8B 50 20").get_first(5), DrawFooter);
        MercMenu::gameLanguage = *hook::pattern("83 3D ? ? ? ? FF 0F 85 ? ? ? ? 56 FF 15 ? ? ? ? 0F B7 F0 68").get_first<const int*>(2);
        MercMenu::model.RememberRunningSettings(FixSettings());
        static auto message = safetyhook::create_mid(hook::pattern("81 FE 00 02 00 00 57 8B 7C 24 1C 0F 87 ? ? ? ? 0F 84 ? ? ? ? 83 FE 10").get_first(), WindowMessage);
        static auto flashMouse = safetyhook::create_mid(hook::pattern("8B 92 88 00 00 00 50 A1 ? ? ? ? 50 A1 ? ? ? ? 50 FF D2 80 BB D4 01 00 00 00").get_first(18), FlashMouse);
        static auto margins = safetyhook::create_mid(hook::pattern("80 BE EC 01 00 00 00 74 10 8B 17 8B 52 20 8D 86 B0 01 00 00").get_first(), LoadingMargins);
        static auto layout = safetyhook::create_mid(hook::pattern("8B 06 8B 50 24 8D 4C 24 40 51 8B CE F3 0F 11 44 24 50 FF D2").get_first(), LayoutWidget);
        static auto anchors = safetyhook::create_mid(hook::pattern("66 0F D6 4C 24 28 F3 0F 10 4C 24 2C F3 0F 5C 4C 24 24 8B 46 68").get_first(), LayoutHud);
        static auto update = safetyhook::create_mid(hook::pattern("80 BE E0 00 00 00 00 57 0F 85 ? ? ? ? 80 BE 80 00 00 00 00 74 74").get_first(), RefreshWidgets);
        auto refreshMovies = []()
        {
            fillMovies.store(FixSettings().Int("MAIN.FMVWidescreenMode") == 1);
        };
        FixSettings().OnChange("MAIN.FMVWidescreenMode", refreshMovies);
        refreshMovies();
        static auto movie = safetyhook::create_mid(hook::pattern("DB 42 10 83 C0 01 A3 ? ? ? ? 8B 42 34 83 EC 0C 81 38 00 04 00 00").get_first(), FrameMovie);
        auto first = hook::pattern("68 ? ? ? ? 6A 00 85 F6 68 ? ? ? ? 0F 94 C0 68 ? ? ? ? A2 ? ? ? ? FF D5");
        iniPath = *first.get_first<const char*>(1);
        static auto startup = safetyhook::create_mid(first.get_first(), [](SafetyHookContext& regs)
        {
            firstRun = regs.esi != 0;
        });
        static auto prepare = safetyhook::create_mid(lookup.get_first(), PrepareMode);
        if (mode)
        {
            // WM_MOUSEMOVE already supplies client coordinates. The native window path subtracts the frame twice.
            static const auto clientMouse = uintptr_t(hook::pattern("0F BF 4C 24 22 0F BF D5 55 F3 0F 2A C2 F3 0F 59 05").get_first());
            static auto mousePosition = safetyhook::create_mid(hook::pattern("80 3D ? ? ? ? 00 74 51 0F BF 44 24 22 2B 05 ? ? ? ? 0F BF CD").get_first(), [](SafetyHookContext& regs)
            {
                regs.eip = clientMouse;
            });
            static auto resize = safetyhook::create_mid(hook::pattern("3D 68 08 76 88 75 23 38 1D ? ? ? ? 74 13 68").get_first(), ResizeDevice);
            static auto apply = safetyhook::create_mid(hook::pattern("8B 86 E0 05 00 00 83 C4 18 E8 ? ? ? ? 84 C0 75 0D").get_first(), ApplyWindow);
        }

        static auto projection = safetyhook::create_mid(hook::pattern("F3 0F 10 5C 24 2C F3 0F 10 54 24 68 F3 0F 59 D3 F3 0F 5E 54 24 6C").get_first(), [](SafetyHookContext& regs)
        {
            CorrectProjection(*reinterpret_cast<float*>(regs.esp + 0x6C), *reinterpret_cast<float*>(regs.esp + 0x68),
                *reinterpret_cast<float*>(regs.esp + 0x2C), *reinterpret_cast<float*>(regs.esp + 0x0C),
                *reinterpret_cast<float*>(regs.esp + 0x30));
        });
        static auto camera = safetyhook::create_mid(hook::pattern("F3 0F 5E C3 F3 0F 10 5C 24 54 0F 28 D1 F3 0F 5E D4 F3 0F 59 FA F3 0F 59 F8").get_first(), [](SafetyHookContext& regs)
        {
            const auto aspect = regs.xmm4.f32[0];
            if (aspect > 0.0f)
                CorrectProjection(regs.xmm3.f32[0], regs.xmm0.f32[0] / aspect, aspect, regs.xmm7.f32[0], regs.xmm6.f32[0]);
        });
    }
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        FixSettings();
        asi_settings::LiveLink::Start();
        CallbackHandler::RegisterCallback(Init, hook::pattern("F3 0F 11 86 C8 2B 00 00 F3 0F 11 86 CC 2B 00 00"));
    });
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH && !IsUALPresent())
        InitializeASI();
    else if (reason == DLL_PROCESS_DETACH && !reserved)
        WFP::onShutdownEvent().executeAll();
    return TRUE;
}
