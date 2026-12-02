module;
#include <stdafx.h>
#include "FixSettings.hpp"
#include "rawinput.hpp"
#include "Shared/DirectInputRawMouse.hpp"
#include <mutex>
#include <vector>
#define DIRECTINPUT_VERSION 0x0700
#include <dinput.h>

export module Misc;
import ComVars;
import Display;
import Camera;
import Hud;
import DeveloperOverlay;
import NativeMenu;
import FrameRate;

// The story films are opened from the registry's Video Path. When the game folder was moved or copied, that path
// points to a folder that no longer exists: the game asked for disc B and New Game crashed. A film that doesn't open
// there is opened from the game's own Video folder.
using BinkOpenFn = void* (__stdcall*)(const char*, uint32_t);
BinkOpenFn BinkOpenOriginal = nullptr;

void* __stdcall OpenFilm(const char* path, uint32_t flags)
{
    if (auto film = BinkOpenOriginal(path, flags))
        return film;
    if (!path)
        return nullptr;
    const auto local = GetExeModulePath() / "Video" / std::filesystem::path(path).filename();
    std::error_code error;
    if (!std::filesystem::exists(local, error))
        return nullptr;
    return BinkOpenOriginal(local.string().c_str(), flags);
}

// DirectInput 7 gets the mouse's movement from Windows' pointer path, which loses reports from a high polling rate
// mouse. The movement comes from raw input instead, read in bulk on a reader thread; once per frame, right before
// the game takes the mouse's state, the game's own mouse reader gets it in place of DirectInput's movement events.
// DirectInput still gives the buttons and the wheel.
namespace ParadiseMouse
{
    SafetyHookInline dataHook;
    SafetyHookMid frameHook;
    void** gameMouse = nullptr;     // +12 its DirectInput device
    void(__fastcall* readMouse)(void* mouse, void*) = nullptr;
    std::mutex queueLock;
    std::vector<DIDEVICEOBJECTDATA> queue;
    bool registered = false;

    void* Device()
    {
        return *gameMouse ? *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(*gameMouse) + 12) : nullptr;
    }

    // The game's mouse device: DirectInput's own movement events out, the gathered movement in
    HRESULT __stdcall GetDeviceData(void* device, DWORD size, DIDEVICEOBJECTDATA* items, DWORD* count, DWORD flags)
    {
        const DWORD capacity = count ? *count : 0;
        const HRESULT result = dataHook.stdcall<HRESULT>(device, size, items, count, flags);
        if (FAILED(result) || device != Device() || !DirectInputRawMouse::Active() || !items || !count || (flags & DIGDD_PEEK) ||
            size < sizeof(DIDEVICEOBJECTDATA))
            return result;
        auto item = [&](DWORD i) { return reinterpret_cast<DIDEVICEOBJECTDATA*>(reinterpret_cast<BYTE*>(items) + size_t(i) * size); };
        DWORD kept = 0;
        for (DWORD i = 0; i < *count; ++i)
        {
            if (item(i)->dwOfs == DIMOFS_X || item(i)->dwOfs == DIMOFS_Y)
                continue;
            if (kept != i)
                std::memcpy(item(kept), item(i), size);
            ++kept;
        }
        std::lock_guard lock(queueLock);
        for (; kept < capacity && !queue.empty(); ++kept)
        {
            std::memset(item(kept), 0, size);
            std::memcpy(item(kept), &queue.front(), sizeof(DIDEVICEOBJECTDATA));
            queue.erase(queue.begin());
        }
        *count = kept;
        return result;
    }

    void Frame(SafetyHookContext&)
    {
        if (!registered && DirectInputRawMouse::detail::window.load())
        {
            registered = true;
            const RAWINPUTDEVICE mouse{ 0x01, 0x02, RIDEV_INPUTSINK, nullptr };
            DirectInputRawMouse::RegisterDevices(&mouse, 1, sizeof(mouse), [](PCRAWINPUTDEVICE devices, UINT count, UINT size)
            {
                return RegisterRawInputDevices(devices, count, size);
            });
        }
        if (!DirectInputRawMouse::Active() || !Device())
            return;
        if (!dataHook)
            dataHook = safetyhook::create_inline((*reinterpret_cast<void***>(Device()))[10], GetDeviceData);
        const auto totals = DirectInputRawMouse::Take();
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (pid != GetCurrentProcessId() || (!totals.x && !totals.y))
            return;
        {
            std::lock_guard lock(queueLock);
            // Nothing read for a while (the device lost): no old movement later
            if (queue.size() > 64)
                queue.clear();
            const DWORD time = GetTickCount();
            for (const auto& [offset, delta] : { std::pair{ DWORD(DIMOFS_X), totals.x }, std::pair{ DWORD(DIMOFS_Y), totals.y } })
            {
                if (!delta)
                    continue;
                DIDEVICEOBJECTDATA event{};
                event.dwOfs = offset;
                event.dwData = DWORD(delta);
                event.dwTimeStamp = time;
                queue.push_back(event);
            }
        }
        readMouse(*gameMouse, nullptr);
    }

    void Init()
    {
        readMouse = reinterpret_cast<decltype(readMouse)>(hook::get_pattern("55 8B EC 83 EC 14 53 56 57 33 FF 47 8B F1 89 7D FC 33 DB E9"));
        auto frame = hook::pattern("8B 0D ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? C3");
        gameMouse = *frame.get_first<void**>(2);
        frameHook = safetyhook::create_mid(frame.get_first(), Frame);
        DirectInputRawMouse::Start();
    }
}
void InitializeGame()
{
    auto& settings = FixSettings();
    int width = settings.Int("MAIN.ResX");
    int height = settings.Int("MAIN.ResY");
    const int mode = std::clamp(settings.Int("MAIN.WindowMode"), 0, 2);
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384)
        std::tie(width, height) = GetDesktopRes();
    // The menus are an 800x600 picture: missions use at least that
    if (width < 800 || height < 600)
        std::tie(width, height) = std::make_tuple(800, 600);

    ParadiseDisplay::Init(mode, width, height);
    ParadiseCamera::Init();
    ParadiseHud::Init();
    ParadiseOverlay::Init();
    ParadiseMenu::Init();
    ParadiseMouse::Init();
    ParadiseFrameRate::Init();
    MessagePumpGuard::Install(GetModuleHandleW(nullptr));

    // The exclusive DirectInput keyboard crashes inside dinput.dll when the game acquires it again on returning
    // from another window; the non-exclusive foreground keyboard (still without the Windows key) doesn't
    auto keyboard = hook::pattern("6A 15 FF 75 08 50 FF 51 34");
    injector::WriteMemory<uint8_t>(keyboard.get_first(1), DISCL_NONEXCLUSIVE | DISCL_FOREGROUND | DISCL_NOWINKEY, true);

    auto film = hook::pattern("6A 00 FF 75 08 8B F1 FF 15 ? ? ? ? 89 46 04 85 C0 0F 95 C0");
    BinkOpenOriginal = **film.get_first<BinkOpenFn*>(9);
    injector::MakeCALL(film.get_first(7), OpenFilm, true);
    injector::MakeNOP(film.get_first(12), 1, true);

    // Skip intro: the game's own -nointro switch (publisher and studio logos, title movie)
    if (settings.Bool("MAIN.SkipIntro"))
    {
        auto intro = hook::pattern("68 ? ? ? ? E8 ? ? ? ? 84 C0 59 0F 85 ? ? ? ? 57");
        injector::WriteMemory<uint16_t>(intro.get_first(13), 0xE990, true);
    }
}


class Misc
{
public:
    Misc()
    {
        WFP::onInitEvent() += []()
        {
            InitializeGame();
        };
    }
} Misc;
