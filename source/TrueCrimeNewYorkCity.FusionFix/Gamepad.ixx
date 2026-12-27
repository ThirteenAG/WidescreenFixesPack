module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/PadInput.hpp"
#include "minidx8/d3d8.h"
#include <dinput.h>
#include <deque>

export module Gamepad;

import ComVars;
import Prompts;
import Overlay;

// The game reads the controller through DirectInput action maps: one format on foot, one driving, one for the menus.
// The bundled Xidi presents the controller with twelve buttons (A B X Y LB RB Back Start LS RS LT RT), the sticks and
// the d-pad, which is the twelve-button layout the game's formats ask for: LT locks on and RT fires, like L1 and R1 on
// the PlayStation 2.
namespace TCGamepad
{
    constexpr DWORD BrowserGenre = 0x28000000;
    constexpr std::pair<DWORD, DWORD> MenuSemantics[] =
    {
        { 0x28000401, 0xFF004400 },     // select: button 1 (A)
        { 0x28004407, 0xFF004401 },     // back: button 2 (B)
        { 0x28004408, 0xFF004407 },     // exit: button 8 (Start)
        { 0x28004404, 0xFF004402 },     // set waypoint: button 3 (X)
        { 0x28000402, 0xFF004403 },     // clear waypoint: button 4 (Y)
        { 0x28010202, 0xFF014201 },     // cursor up and down: Y axis
        { 0x28008201, 0xFF00C201 },     // cursor left and right: X axis
    };

    // The game's actions (the application data of its action formats)
    enum Action : uintptr_t
    {
        GasBrakeAxis = 1, NotUsed = 3, TargetFireAxis = 6, PrecisionAim = 24, PauseMap = 29, BadgeSiren = 30,
        UseCarDoor = 31, ReloadBlock = 32, TargetLock = 33, Fire = 34, JumpLookBehind = 35, LightAttackAccelerate = 36,
        HeavyAttackBrake = 37, GrappleHandbrake = 38,
    };

    // The modern layout: the action of each controller button (A B X Y LB RB Back Start LS RS LT RT)
    constexpr uintptr_t ModernOnFoot[12] =
    {
        JumpLookBehind, HeavyAttackBrake, LightAttackAccelerate, UseCarDoor, GrappleHandbrake, ReloadBlock,
        BadgeSiren, PauseMap, NotUsed, PrecisionAim, TargetLock, Fire,
    };
    constexpr uintptr_t ModernDriving[12] =
    {
        Fire, PrecisionAim, ReloadBlock, UseCarDoor, TargetLock, GrappleHandbrake,
        BadgeSiren, PauseMap, NotUsed, JumpLookBehind, HeavyAttackBrake, LightAttackAccelerate,
    };

    // Leaves a controller action out of the controller's action map
    void Unmap(DIActionFormat& format, uintptr_t data)
    {
        for (DWORD a = 0; a < format.count; ++a)
        {
            auto& action = format.actions[a];
            if (action.data == data && (action.semantic >> 24) == 0xFF)
                injector::WriteMemory<DWORD>(&action.flags, action.flags | DIA_APPNOMAP, true);
        }
    }

    constexpr bool IsButtonSemantic(DWORD semantic)
    {
        return (semantic & 0xFFFFFF00) == 0xFF004400;
    }

    void ApplyLayout(DIActionFormat& format, const uintptr_t (&layout)[12])
    {
        for (DWORD a = 0; a < format.count; ++a)
        {
            auto& action = format.actions[a];
            if (!IsButtonSemantic(action.semantic))
                continue;
            const auto button = std::ranges::find(layout, action.data);
            if (button != std::end(layout))
                injector::WriteMemory<DWORD>(&action.semantic, 0xFF004400 + DWORD(button - std::begin(layout)), true);
        }
    }

    bool IsController(const DIDEVICEINSTANCEA& instance)
    {
        const auto type = GET_DIDEVICE_TYPE(instance.dwDevType);
        return type >= DI8DEVTYPE_JOYSTICK && type <= DI8DEVTYPE_1STPERSON;
    }

    void AcceptMappedController(SafetyHookContext& regs)
    {
        if (!IsController(*reinterpret_cast<const DIDEVICEINSTANCEA*>(regs.esi)))
            return;

        // The game has one player and three device slots. Leave room for the keyboard and mouse.
        const auto mapper = reinterpret_cast<const uint8_t*>(regs.ebp);
        const auto devices = *reinterpret_cast<const uint8_t* const*>(mapper + 24);
        const auto count = *reinterpret_cast<const uint32_t*>(mapper + 28);
        for (uint32_t i = 0; i < count; ++i)
        {
            if (IsController(*reinterpret_cast<const DIDEVICEINSTANCEA*>(devices + 604 * i + 24)))
            {
                regs.eax &= ~DIEDBS_MAPPEDPRI1;
                return;
            }
        }

        // Generic controller actions can arrive as secondary semantic mappings.
        if (regs.eax & DIEDBS_MAPPEDPRI2)
            regs.eax |= DIEDBS_MAPPEDPRI1;
    }

    // The game reads one device per frame in turn (keyboard, mouse, controller) and at most ten buffered events of it,
    // from buffers of sixteen. Moving a stick fills the controller's buffer within a frame, and the oldest events,
    // such as pressing or releasing a trigger, were lost: shots and lock-on went missing or kept going. The
    // controller is now read completely every frame. Stick events keep only their latest value, since the game uses
    // stick values as absolute positions; buttons and the d-pad keep every change, in order.
    struct DeviceSlot
    {
        IDirectInputDevice8A* device;
        uint32_t active;
        uint8_t _pad[16];
        DIDEVICEINSTANCEA instance;
    };

    GameRef<uint8_t*> pInputMapper;
    std::deque<DIDEVICEOBJECTDATA> Pending;
    IDirectInputDevice8A* PendingDevice = nullptr;
    constexpr DWORD ControllerBufferSize = 256;
    constexpr DWORD MaxPending = 256;

    constexpr bool IsStickAction(uintptr_t action)
    {
        return action == 1 || action == 2 || action == 4 || action == 5 || action == 6;
    }
    constexpr uintptr_t DpadAction = 7;

    IDirectInputDevice8A* FindController()
    {
        const auto mapper = pInputMapper.get();
        if (!mapper)
            return nullptr;
        const auto slots = *reinterpret_cast<DeviceSlot* const*>(mapper + 24);
        const auto count = *reinterpret_cast<const uint32_t*>(mapper + 28);
        for (uint32_t i = 0; slots && i < count; ++i)
        {
            static_assert(offsetof(DeviceSlot, instance) == 24);
            if (slots[i].device && slots[i].active && IsController(slots[i].instance))
                return slots[i].device;
        }
        return nullptr;
    }

    void Queue(const DIDEVICEOBJECTDATA& event)
    {
        if (IsStickAction(event.uAppData))
        {
            for (auto& pending : Pending)
            {
                if (pending.uAppData == event.uAppData)
                {
                    pending.dwData = event.dwData;
                    return;
                }
            }
        }
        else if (event.uAppData == DpadAction && LONG(event.dwData) != -1)
        {
            // The game adds a new d-pad direction to the ones held before; centre it first so a direction let go
            // while another is pressed is released
            auto centre = event;
            centre.dwData = DWORD(-1);
            Pending.push_back(centre);
        }
        if (Pending.size() >= MaxPending)
            Pending.pop_front();
        Pending.push_back(event);
    }

    void Drain(IDirectInputDevice8A* controller)
    {
        if (controller != PendingDevice)
        {
            Pending.clear();
            PendingDevice = controller;
        }
        DIPROPDWORD size{ { sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), 0, DIPH_DEVICE } };
        if (SUCCEEDED(controller->GetProperty(DIPROP_BUFFERSIZE, &size.diph)) && size.dwData < ControllerBufferSize)
        {
            size.dwData = ControllerBufferSize;
            controller->SetProperty(DIPROP_BUFFERSIZE, &size.diph);
        }
        DIDEVICEOBJECTDATA events[32];
        for (;;)
        {
            DWORD count = DWORD(std::size(events));
            if (FAILED(controller->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), events, &count, 0)) || !count)
                break;
            for (DWORD i = 0; i < count; ++i)
                Queue(events[i]);
            if (count < std::size(events))
                break;
        }
    }

    uintptr_t ReadResume = 0;    // the instruction after the game's IDirectInputDevice8::GetDeviceData call

    // Replaces the game's read of the device it chose this frame: that device's events, then the controller's
    void ReadDevice(SafetyHookContext& regs)
    {
        const auto chosen = reinterpret_cast<IDirectInputDevice8A*>(regs.esi);
        const auto out = reinterpret_cast<DIDEVICEOBJECTDATA*>(regs.esp + 0x1C);
        auto& count = *reinterpret_cast<DWORD*>(regs.esp + 0x10);
        const DWORD capacity = count;

        const auto controller = FindController();
        if (controller)
            Drain(controller);

        HRESULT result = DI_OK;
        DWORD read = 0;
        if (chosen != controller)
        {
            read = capacity;
            result = chosen->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), out, &read, 0);
            if (FAILED(result))
                read = 0;
        }
        DWORD added = 0;
        while (read + added < capacity && !Pending.empty())
        {
            out[read + added++] = Pending.front();
            Pending.pop_front();
        }
        count = read + added;
        regs.eax = FAILED(result) && added ? DI_OK : uintptr_t(result);
        regs.eip = ReadResume;
    }
}

// The PC version's quit question is a picture that asks for the Y or N key. The controller answers it too: A quits,
// B stays. A button held when the question appears counts only after it is let go.
namespace TCQuitQuestion
{
    void Answer(uint8_t* asked)
    {
        static bool armed = false;
        if (!*asked)
        {
            armed = false;
            return;
        }
        XINPUT_STATE state{};
        DWORD slot = 0;
        const WORD buttons = PadInput::Read(state, slot) ? state.Gamepad.wButtons : 0;
        if (!armed)
        {
            armed = !(buttons & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B));
            return;
        }
        if (buttons & XINPUT_GAMEPAD_A)
            asked[-1] = 1;    // the game quits
        else if (buttons & XINPUT_GAMEPAD_B)
            *asked = 0;
    }

    void Init()
    {
        // Both places that wait for the answer, in the menus and in the game
        auto question = hook::pattern("80 3D ? ? ? ? 00 74 ? 0F BE ? ? ? ? ? 8B 35 ? ? ? ? ? FF D6 84 E4");
        if (question.empty())
            question = hook::pattern("80 3D ? ? ? ? 00 74 ? 8B 35 ? ? ? ? 6A 59 FF D6 84 E4");    // the DVD's exe
        static std::vector<SafetyHookMid> hooks;
        static uint8_t* asked = *question.count(2).get(0).get<uint8_t*>(2);
        question.for_each_result([](hook::pattern_match match)
        {
            hooks.push_back(safetyhook::create_mid(match.get<void>(0), [](SafetyHookContext&) { Answer(asked); }));
        });
    }
}

// The Controller Info pages of the options are pictures of the keyboard and mouse controls. While the controller is
// used, the on-foot and driving pages list the controller's buttons of the layout in use instead, written with the
// game's own font where the picture was; keyboard or mouse input brings the pictures back.
namespace TCControllerPage
{
    using Lookup = uint8_t* (__fastcall*)(void* fonts, void*, uint32_t name);
    using Context = void (__fastcall*)(void* context, void*);
    using Mode = void (__fastcall*)(void* context, void*, int mode);
    using Print = void (__cdecl*)(void* font, void* context, float x, float y, float factor, const char* format, ...);
    using Measure = int (__fastcall*)(void* font, void*, const char* text, int limit, void* lines);

    void* Fonts = nullptr;
    Lookup FindFont = nullptr;
    Context Begin = nullptr, End = nullptr;
    Mode SetMode = nullptr;
    Print Write = nullptr;
    constexpr uint32_t MenuFont = 0xE35E00DF;
    Measure Width = nullptr;

    // A text of the fix in the game's code page
    std::string Text(asi_settings::Texts& texts, std::string_view key)
    {
        const auto wide = asi_settings::text::Widen(texts.Resolve(std::string("@") + std::string(key)));
        std::string narrow(wide.size() * 2 + 1, '\0');
        const int length = WideCharToMultiByte(1252, 0, wide.c_str(), int(wide.size()), narrow.data(), int(narrow.size()), "?", nullptr);
        narrow.resize(std::max(length, 0));
        return narrow;
    }

    struct Row
    {
        std::string action;
        std::string button;
    };

    std::vector<Row> Rows(int page)
    {
        auto texts = FixSettings().GetTexts();
        const auto language = FixSettings().Get("MAIN.TextLanguage");
        texts.Select(language.empty() || language == "auto" ? std::string_view(TCOverlay::GameLanguage()) : std::string_view(language));
        const auto& names = TCPrompts::Names[TCPrompts::Family.load(std::memory_order_relaxed)];
        const bool modern = FixSettings().Bool("MAIN.ModernControls");
        using namespace TCGamepad;
        static constexpr uintptr_t Classic[12] =
        {
            LightAttackAccelerate, GrappleHandbrake, HeavyAttackBrake, JumpLookBehind, UseCarDoor, ReloadBlock,
            BadgeSiren, PauseMap, NotUsed, PrecisionAim, TargetLock, Fire,
        };
        const auto& layout = !modern ? Classic : page == 0 ? ModernOnFoot : ModernDriving;
        const auto button = [&](uintptr_t action) -> std::string
        {
            const auto found = std::ranges::find(layout, action);
            return found != std::end(layout) ? names[found - std::begin(layout)] : std::string();
        };
        const std::string dpad = names[TCPrompts::Dpad];
        std::vector<Row> rows;
        const auto add = [&](std::string_view key, std::string name)
        {
            rows.push_back({ Text(texts, key), std::move(name) });
        };
        if (page == 0)
        {
            add("pad.fire", button(Fire));
            add("pad.lock", button(TargetLock));
            add("pad.reload", button(ReloadBlock));
            add("pad.jump", button(JumpLookBehind));
            add("pad.crouch", button(NotUsed));
            add("pad.light", button(LightAttackAccelerate));
            add("pad.heavy", button(HeavyAttackBrake));
            add("pad.grapple", button(GrappleHandbrake));
            add("pad.precision", button(PrecisionAim));
            add("pad.use", button(UseCarDoor));
            add("pad.badge", button(BadgeSiren));
            add("pad.move", names[TCPrompts::LeftStick]);
            add("pad.aim", names[TCPrompts::RightStick]);
            add("pad.combat", dpad + " up / down");
            add("pad.offhand", dpad + " left");
            add("pad.mainweapon", dpad + " right");
            add("pad.pause", button(PauseMap));
        }
        else
        {
            add("pad.fire", button(Fire));
            add("pad.lock", button(TargetLock));
            add("pad.accelerate", button(LightAttackAccelerate));
            add("pad.brake", button(HeavyAttackBrake));
            add("pad.handbrake", button(GrappleHandbrake));
            add(modern ? "pad.steer" : "pad.steergas", names[TCPrompts::LeftStick]);
            add("pad.look", names[TCPrompts::RightStick]);
            add("pad.lookbehind", button(JumpLookBehind));
            add("pad.reloaddrive", button(ReloadBlock));
            add("pad.precision", button(PrecisionAim));
            add("pad.cardoor", button(UseCarDoor));
            add("pad.siren", button(BadgeSiren));
            add("pad.camera", dpad + " up / down");
            add("pad.song", dpad + " left / right");
            add("pad.pause", button(PauseMap));
        }
        return rows;
    }

    // The page's panel in the game's 640 x 480 menu space
    constexpr float Left = 60.0f, Right = 580.0f, Top = 101.0f, Bottom = 396.0f;
    constexpr float TextScale = 0.75f;

    void Draw(int page)
    {
        const auto font = FindFont(Fonts, nullptr, MenuFont);
        if (!font)
            return;
        const auto rows = Rows(page);
        const float unitX = Screen.fWidth43 / 640.0f, unitY = Screen.fHeight / 480.0f;
        const float originX = (Screen.fWidth - Screen.fWidth43) * 0.5f;
        const float step = std::min(16.0f, (Bottom - Top - 16.0f) / float(rows.size()));

        // The game's text state, set up like the subtitles' own; it also holds the glyphs' vertices
        alignas(16) static uint8_t context[0x1C70];
        std::memset(context, 0, sizeof(context));
        *reinterpret_cast<int32_t*>(context + 0x20) = -1;
        context[0x3D] = 0xFF;
        Begin(context, nullptr);
        SetMode(context, nullptr, 2);

        // The font's own scale, as the subtitles set it: in 640 x 480 menu units
        auto& scale = *reinterpret_cast<std::array<float, 4>*>(font + 0x10);
        auto& color = *reinterpret_cast<uint32_t*>(context);
        const auto savedScale = scale;
        const auto savedMode = font[0x26];
        font[0x26] = 2;
        font[0x22] |= 1;
        scale = { unitX * TextScale, 0.0f, 0.0f, unitY * TextScale };

        const float split = (Left + Right) * 0.5f;
        float y = Top + 8.0f;
        for (const auto& row : rows)
        {
            // Actions right-aligned, buttons left-aligned, like the keyboard page. The game centres a printed text on its
            // point.
            const auto centre = [&](const std::string& text, float edge, float direction)
            {
                const float width = float(Width(font, nullptr, text.c_str(), 100000, nullptr)) * unitX * TextScale;
                return originX + edge * unitX + direction * width * 0.5f;
            };
            color = 0x80808080;
            Write(font, context, centre(row.action, split - 6.0f, -1.0f), y * unitY, 1.0f, "%s", row.action.c_str());
            color = 0x80686868;
            Write(font, context, centre(row.button, split + 6.0f, 1.0f), y * unitY, 1.0f, "%s", row.button.c_str());
            y += step;
        }

        font[0x22] &= ~1;
        font[0x26] = savedMode;
        scale = savedScale;
        End(context, nullptr);
    }

    // The menu asks for the page's picture while it draws the page: none while the controller is used. The button list
    // is drawn when the frame's drawing is complete, before the scene ends.
    int ListPage = -1;
    void Picture(SafetyHookContext& regs)
    {
        const auto page = *reinterpret_cast<const int*>(regs.ebp + 0x40);
        if (page > 1 || !regs.eax || !TCPrompts::PadActive.load(std::memory_order_relaxed))
            return;
        regs.eax = 0;
        ListPage = page;
    }

    void SceneEnd(SafetyHookContext&)
    {
        if (ListPage < 0)
            return;
        // The device's states as the game left them for the rest of the frame
        const auto device = reinterpret_cast<IDirect3DDevice8*>(pD3DDevice.get());
        DWORD states = 0;
        const bool saved = SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &states));
        Draw(ListPage);
        if (saved)
        {
            device->ApplyStateBlock(states);
            device->DeleteStateBlock(states);
        }
        ListPage = -1;
    }

    void Init()
    {
        auto picture = hook::pattern("8B 45 40 50 8B CD E8 ? ? ? ? 5E 89 07");
        static auto pictureHook = safetyhook::create_mid(picture.get_first(11), Picture);
        auto sceneEnd = hook::pattern("E8 ? ? ? ? A1 ? ? ? ? 8B 08 55 57 50 FF 91 8C 00 00 00");
        static auto sceneEndHook = safetyhook::create_mid(sceneEnd.get_first(5), SceneEnd);

        // The subtitles' font, text state and printing
        auto font = hook::pattern("68 DF 00 5E E3 B9 ? ? ? ? E8 ? ? ? ? 0F 57 C0 33 DB 8D 4C 24 ? 8B F0 C7 84 24 ? ? ? ? FF FF FF FF "
            "F3 0F 11 84 24 ? ? ? ? F3 0F 11 84 24 ? ? ? ? C6 84 24 ? ? ? ? 00 89 9C 24 ? ? ? ? 88 9C 24 ? ? ? ? C6 84 24 ? ? ? ? FF "
            "E8 ? ? ? ? 6A 02 8D 4C 24 ? 89 9C 24 ? ? ? ? E8");
        Fonts = *font.get_first<void*>(6);
        FindFont = reinterpret_cast<Lookup>(injector::GetBranchDestination(font.get_first(10)).as_int());
        Begin = reinterpret_cast<Context>(injector::GetBranchDestination(font.get_first(85)).as_int());
        SetMode = reinterpret_cast<Mode>(injector::GetBranchDestination(font.get_first(103)).as_int());
        auto end = hook::pattern("8D 4C 24 ? C6 46 26 00 C7 84 24 ? ? ? ? FF FF FF FF E8");
        End = reinterpret_cast<Context>(injector::GetBranchDestination(end.get_first(19)).as_int());
        auto print = hook::pattern("8B 07 50 68 ? ? ? ? 68 00 00 80 3F 51 52 8D 44 24 ? 50 56 E8");
        Write = reinterpret_cast<Print>(injector::GetBranchDestination(print.get_first(21)).as_int());
        auto measure = hook::pattern("68 A0 86 01 00 F3 0F 58 C8 52 8B CE F3 0F 11 4C 24 ? E8");
        Width = reinterpret_cast<Measure>(injector::GetBranchDestination(measure.get_first(18)).as_int());
    }
}

class Gamepad
{
public:
    Gamepad()
    {
        WFP::onInitEvent() += []()
        {
            auto mapped = hook::pattern("8B 84 24 44 01 00 00 83 E0 01 89 44 24 08 0F 84 ? ? ? ? 8B 45 1C 3B 45 20");
            static auto acceptMappedController = safetyhook::create_mid(mapped.get_first(7), TCGamepad::AcceptMappedController);

            auto mapper = hook::pattern("8D 44 24 ? 50 8D 4C 24 ? 51 8B 0D ? ? ? ? 33 ED"); // ends before the instruction the mouse input hooks
            TCGamepad::pInputMapper.SetAddress(*mapper.get_first<uint8_t**>(12));
            auto read = hook::pattern("8B 06 55 8D 4C 24 14 51 8D 54 24 24 52 6A 14 56 FF 50 28");
            TCGamepad::ReadResume = reinterpret_cast<uintptr_t>(read.get_first(19));
            static auto readDevice = safetyhook::create_mid(read.get_first(), TCGamepad::ReadDevice);

            // The game's three action formats (on foot, driving, menus), set up before the input devices are created
            aActionFormats.SetAddress(*hook::pattern("8B 86 ? ? ? ? 5F C7 82 ? ? ? ? 28 00 00 00").get_first<DIActionFormat*>(2));
            auto& formats = aActionFormats.get();
            for (int i = 0; i < 3; ++i)
            {
                if (formats[i].genre != TCGamepad::BrowserGenre)
                    continue;
                for (DWORD a = 0; a < formats[i].count; ++a)
                {
                    auto& action = formats[i].actions[a];
                    for (const auto& [browser, generic] : TCGamepad::MenuSemantics)
                    {
                        if (action.semantic == browser)
                            injector::WriteMemory<DWORD>(&action.semantic, generic, true);
                    }
                }
            }

            // Lock-on and fire on the shared trigger axis are the trigger buttons now; the controller has no such axis
            TCGamepad::Unmap(formats[0], TCGamepad::TargetFireAxis);
            TCGamepad::Unmap(formats[1], TCGamepad::TargetFireAxis);
            TCQuitQuestion::Init();
            TCControllerPage::Init();

            if (FixSettings().Bool("MAIN.ModernControls"))
            {
                TCGamepad::ApplyLayout(formats[0], TCGamepad::ModernOnFoot);
                TCGamepad::ApplyLayout(formats[1], TCGamepad::ModernDriving);
                // The triggers accelerate and brake, so the left stick only steers
                TCGamepad::Unmap(formats[1], TCGamepad::GasBrakeAxis);
            }
        };
    }
} Gamepad;
