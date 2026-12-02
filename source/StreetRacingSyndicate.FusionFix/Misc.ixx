module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/RainDroplets.hpp"
#include <d3d9.h>

export module Misc;

import ComVars;
import Window;
import Hud;
import Intro;
import OptionsMenu;
import Camera;
import States;
import Gamepad;

namespace
{
    using StreamStop = void(__cdecl*)();

    struct AudioStream
    {
        uint8_t** owner;
        size_t offset;
        StreamStop stop;
    };

    std::array<AudioStream, 2> AudioStreams{};

    HANDLE DuplicateAudioWorker(const AudioStream& audio)
    {
        const auto owner = *audio.owner;
        if (!owner)
            return nullptr;

        const auto stream = owner + audio.offset;
        const auto lock = reinterpret_cast<CRITICAL_SECTION*>(stream + 0x184);
        HANDLE copy = nullptr;
        EnterCriticalSection(lock);
        const auto worker = *reinterpret_cast<HANDLE*>(stream + 0x178);
        if (worker)
        {
            const auto process = GetCurrentProcess();
            DuplicateHandle(process, worker, process, &copy, SYNCHRONIZE, FALSE, 0);
        }
        LeaveCriticalSection(lock);
        return copy;
    }

    void __cdecl StopAudioStreams()
    {
        const std::array workers{ DuplicateAudioWorker(AudioStreams[0]), DuplicateAudioWorker(AudioStreams[1]) };
        for (const auto& stream : AudioStreams)
            stream.stop();

        // The native stop requests are asynchronous. The sound device must outlive both workers; a worker that never
        // ends must not keep the game from closing.
        for (const auto worker : workers)
        {
            if (worker)
            {
                WaitForSingleObject(worker, 3000);
                CloseHandle(worker);
            }
        }
    }

    void InitAudioShutdown()
    {
        auto calls = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? E8 ? ? ? ?");
        const auto firstStop = calls.get_first<uint8_t>(15);
        const auto secondStop = firstStop + 5;
        const auto voice = injector::GetBranchDestination(firstStop).as_int();
        const auto music = injector::GetBranchDestination(secondStop).as_int();
        AudioStreams = {{
            { *reinterpret_cast<uint8_t***>(voice + 27), 0x120, reinterpret_cast<StreamStop>(voice) },
            { *reinterpret_cast<uint8_t***>(music + 27), 0x88, reinterpret_cast<StreamStop>(music) }
        }};
        injector::MakeCALL(firstStop, StopAudioStreams, true);
        injector::MakeNOP(secondStop, 5, true);
    }

    // Values that follow the output size: the frame size the game sets when its graphics settings load, and the 3D
    // view width in 640x480 units
    float* LoadWidth = nullptr;
    float* LoadHeight = nullptr;
    std::vector<float*> ViewWidths;
    float f3DScale = 1.0f;

    void SetScreen(int32_t width, int32_t height)
    {
        SRSWindow::SetSize(width, height);
        Screen.Width = width;
        Screen.Height = height;
        Screen.fWidth = static_cast<float>(width);
        Screen.fHeight = static_cast<float>(height);
        Screen.fAspectRatio = Screen.fWidth / Screen.fHeight;
        injector::WriteMemory<float>(LoadWidth, Screen.fWidth, true);
        injector::WriteMemory<float>(LoadHeight, Screen.fHeight, true);
        f3DScale = 1.0f / (480.0f * Screen.fAspectRatio);
        for (const auto width3D : ViewWidths)
            injector::WriteMemory<float>(width3D, 480.0f * Screen.fAspectRatio, true);
        SRSHud::SetSize(width, height);
        SRSCamera::SetSize(width, height);
    }

    // The game's own Resolution option (Options > Display). The game keeps only a width and makes the height 4:3, and
    // lists only 4:3 modes. Its list and the selected value now carry width and height together; the saved graphics
    // settings keep the plain width where the game reads it and add the height after them, so the file stays valid
    // for the game on its own. The choice applies at the next start, as the game says after Apply.
    namespace GameResolution
    {
        constexpr int32_t SavedSize = 0x40;     // the game's graphics settings block
        constexpr int32_t SavedHeight = 16;     // the height, right after it
        constexpr uint32_t SelectedMode = 0x277320;
        bool CustomResolution = false;
        std::vector<uint32_t> Listed;

        uint32_t Pack(int32_t width, int32_t height)
        {
            return static_cast<uint32_t>(width) | (static_cast<uint32_t>(height) << 16);
        }

        std::pair<int32_t, int32_t> Unpack(uint32_t mode)
        {
            const int32_t width = mode & 0xFFFF;
            const int32_t height = mode >> 16;
            return { width, height ? height : width * 3 / 4 };  // the game's own value: a width with a 4:3 height
        }

        bool MonitorHasMode(int32_t width, int32_t height)
        {
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &mode); ++i)
            {
                if (mode.dmBitsPerPel == 32 && int32_t(mode.dmPelsWidth) == width && int32_t(mode.dmPelsHeight) == height)
                    return true;
            }
            return false;
        }

        // The modes of the game's adapter list that the drop-down shows: 32-bit modes from 640x480 up in the common
        // shapes (4:3, 16:10, 16:9, 21:9) and the desktop's own shape. The drop-down has no scrolling, so when they
        // don't all fit below the row, the smallest ones are left out; the desktop mode always stays.
        void Build(const uint8_t* first, const uint8_t* last, uint8_t* control)
        {
            struct Entry { int32_t width, height; uint32_t format; };
            constexpr size_t Stride = 28;
            const auto [desktopWidth, desktopHeight] = GetDesktopRes();
            const double desktop = double(desktopWidth) / desktopHeight;
            const auto similar = [](double a, double b) { return std::abs(a - b) <= b * 0.01; };
            std::vector<std::pair<int32_t, int32_t>> modes;
            for (auto entry = first; entry + Stride <= last; entry += Stride)
            {
                const auto& mode = *reinterpret_cast<const Entry*>(entry);
                if ((mode.format != D3DFMT_X8R8G8B8 && mode.format != D3DFMT_A8R8G8B8) || mode.width < 640 || mode.height < 480)
                    continue;
                const double aspect = double(mode.width) / mode.height;
                const bool common = similar(aspect, 4.0 / 3.0) || similar(aspect, 16.0 / 10.0) || similar(aspect, 16.0 / 9.0) ||
                    (aspect >= 2.3 && aspect <= 2.4) || similar(aspect, desktop);
                const bool isDesktop = mode.width == desktopWidth && mode.height == desktopHeight;
                if ((common || isDesktop) && std::find(modes.begin(), modes.end(), std::pair{ mode.width, mode.height }) == modes.end())
                    modes.emplace_back(mode.width, mode.height);
            }

            // Items stand one font height apart under the row, inside the 640x480 menu
            using FontHeight = int(__thiscall*)(void*);
            const auto font = *reinterpret_cast<void**>(control + 368);
            const int rowHeight = (*reinterpret_cast<FontHeight**>(font))[0](font);
            const float top = *reinterpret_cast<float*>(control + 12);
            const auto rows = std::min<size_t>(size_t(std::max(1, int((480.0f - top) / rowHeight) - 1)),
                size_t(*reinterpret_cast<int32_t*>(control + 356)));
            while (modes.size() > rows)
            {
                auto smallest = modes.end();
                for (auto it = modes.begin(); it != modes.end(); ++it)
                {
                    if (it->first == desktopWidth && it->second == desktopHeight)
                        continue;
                    if (smallest == modes.end() || it->first * it->second < smallest->first * smallest->second)
                        smallest = it;
                }
                modes.erase(smallest);
            }
            Listed.clear();
            for (const auto& [width, height] : modes)
                Listed.push_back(Pack(width, height));
        }

        void Init()
        {
            // The Resolution drop-down: the native filter (4:3 only) becomes the list above, and each item's value
            // holds width and height
            auto filter = hook::pattern("3B D0 0F 85 ? ? ? ? 83 FF 20");
            static SafetyHookMid FilterHook = safetyhook::create_mid(filter.get_first(), [](SafetyHookContext& regs)
            {
                const auto width = *reinterpret_cast<int32_t*>(regs.esp + 0x1C);
                const auto height = *reinterpret_cast<int32_t*>(regs.esp + 0x20);
                if (*reinterpret_cast<int32_t*>(regs.esp + 0x18) == 0)     // the first mode: build the list
                {
                    Build(*reinterpret_cast<uint8_t**>(regs.esp + 0x6D4), *reinterpret_cast<uint8_t**>(regs.esp + 0x6D8),
                        reinterpret_cast<uint8_t*>(regs.ebp + 0x8D0));
                }
                const bool listed = std::find(Listed.begin(), Listed.end(), Pack(width, height)) != Listed.end();
                regs.edx = listed ? regs.eax : regs.eax + 1;
            });
            auto item = hook::pattern("8B 4C 24 ? 51 8D 54 24 ? 52 8D 8D D0 08 00 00 E8");
            static SafetyHookMid ItemHook = safetyhook::create_mid(item.get_first(4), [](SafetyHookContext& regs)
            {
                regs.ecx = Pack(*reinterpret_cast<int32_t*>(regs.esp + 0x1C), *reinterpret_cast<int32_t*>(regs.esp + 0x20));
            });

            // Loading the graphics settings at start: the saved choice decides the output size unless the settings
            // file names one, and the option shows the size in use
            auto load = hook::pattern("8B 44 24 0C 85 C0 0F 8E ? ? ? ? 8B 0E 89 4C 24 14");
            static SafetyHookMid LoadHook = safetyhook::create_mid(load.get_first(), [](SafetyHookContext& regs)
            {
                const auto size = *reinterpret_cast<int32_t*>(regs.esp + 0xC);
                const auto saved = reinterpret_cast<uint32_t*>(regs.esi);
                const auto renderer = reinterpret_cast<uint8_t*>(regs.edi);
                if (!CustomResolution && size >= SavedSize + 4)
                {
                    const int32_t width = saved[0], height = saved[SavedHeight];
                    if (MonitorHasMode(width, height))
                        SetScreen(width, height);
                }
                *reinterpret_cast<float*>(renderer + 0x14) = Screen.fWidth;
                *reinterpret_cast<float*>(renderer + 0x18) = Screen.fHeight;
                const auto mode = Pack(Screen.Width, Screen.Height);
                *reinterpret_cast<uint32_t*>(renderer + SelectedMode) = mode;
                if (size > 0)
                    saved[0] = mode;
            });

            // Saving: the plain width where the game reads it, the height after the block
            auto save = hook::pattern("6A 40 56 E8 ? ? ? ? 84 1D");
            injector::WriteMemory<uint8_t>(save.get_first(1), SavedSize + 4, true);
            static SafetyHookMid SaveHook = safetyhook::create_mid(save.get_first(), [](SafetyHookContext& regs)
            {
                const auto saved = reinterpret_cast<uint32_t*>(regs.esi);
                const auto [width, height] = Unpack(saved[0]);
                saved[0] = width;
                saved[SavedHeight] = height;
            });
        }
    }
}

class Misc
{
public:
    Misc()
    {
        WFP::onInitEvent() += []()
        {
            hook::pattern pattern;
            auto& settings = FixSettings();

            // The settings file's size, otherwise the game's Resolution option once chosen, otherwise the desktop
            Screen.Width = settings.Int("MAIN.ResX");
            Screen.Height = settings.Int("MAIN.ResY");
            GameResolution::CustomResolution = Screen.Width > 0 && Screen.Height > 0 && Screen.Width <= 16384 && Screen.Height <= 16384;
            if (!GameResolution::CustomResolution)
                std::tie(Screen.Width, Screen.Height) = GetDesktopRes();
            if (Screen.Width <= 0 || Screen.Height <= 0)
                std::tie(Screen.Width, Screen.Height) = std::make_tuple(640, 480);

            SRSWindow::Init(Screen.Width, Screen.Height);
            InitAudioShutdown();
            WFP::onGameProcessEvent() += []()
            {
                const auto deepest = SRSStates::Deepest();
                SRSHud::Driving = deepest && std::string_view(SRSStates::Name(deepest)) == "MP2Game";
                // Off the road the frontend, the pause menu or a video is on the screen: no drops over it
                RainDroplets::MenuOpen(!SRSHud::Driving);
            };
            SRSWindow::FrameCallback = []() { SRSPad::UpdateDevice(); WFP::onGameProcessEvent().executeAll(); };
            SRSWindow::InputMessage = SRSPad::InputMessage;

            pattern = hook::pattern("C7 47 14 ? ? ? ? C7 47 18"); //0x4C81A3 0x4C81AA
            LoadWidth = pattern.get_first<float>(3);
            LoadHeight = pattern.get_first<float>(10);

            pattern = hook::pattern("89 4F 14 D8 0D ? ? ? ? D9 5F 18"); //0x4C8235
            struct SetResHook
            {
                void operator()(injector::reg_pack& regs)
                {
                    float temp = 0.0f;
                    _asm {fstp    dword ptr[temp]}

                    *(float*)(regs.edi + 0x14) = Screen.fWidth;
                    *(float*)(regs.edi + 0x18) = Screen.fHeight;
                }
            }; injector::MakeInline<SetResHook>(pattern.get_first<uint32_t>(3), pattern.get_first<uint32_t>(12));

            pattern = hook::pattern("84 DB 74 09 DB 87 ? ? ? ? D9 5F 14"); //0x4C8241
            injector::MakeNOP(pattern.get_first<uint32_t>(0), 13, true);

            //3D
            pattern = hook::pattern("D8 0D ? ? ? ? D9 5C 24 04 D9 46"); //0x4BC66B
            injector::WriteMemory<float*>(pattern.get_first<float*>(2), &f3DScale, true);

            pattern = hook::pattern("C7 05 ? ? ? ? 00 00 20 44"); //0x553DFC //mov
            if (pattern.empty())
            {
                (void)hook::pattern(pattern).get_first();
                std::abort();
            }
            for (size_t i = 0; i < pattern.size(); ++i)
                ViewWidths.push_back(pattern.get(i).get<float>(6));

            pattern = hook::pattern("68 00 00 F0 43 68 00 00 20 44"); //0x4CA7E6 //push
            if (pattern.empty())
            {
                (void)hook::pattern(pattern).get_first();
                std::abort();
            }
            for (size_t i = 0; i < pattern.size(); ++i)
                ViewWidths.push_back(pattern.get(i).get<float>(6));

            // Before the 2D hooks: the menu looks up the text function the HUD hooks
            SRSMenu::Init();
            SRSHud::Init(Screen.Width, Screen.Height);
            SRSIntro::Init();

            pattern = hook::pattern("DB 44 24 08 8D 86 A8 00 00 00 8D"); //0x5288D2
            struct RearviewMirrorHook
            {
                void operator()(injector::reg_pack& regs)
                {
                    int32_t fMirrorOffset = *(int32_t*)(regs.esp + 0x8) + (int32_t)(((480.0f * Screen.fAspectRatio) - 640.0f) / 2.0f);
                    _asm {fild    dword ptr[fMirrorOffset]}
                    regs.eax = regs.esi + 0xA8;
                }
            }; injector::MakeInline<RearviewMirrorHook>(pattern.get_first<uint32_t>(0), pattern.get_first<uint32_t>(10));

            SRSCamera::Init(Screen.Width, Screen.Height);
            SetScreen(Screen.Width, Screen.Height);
            GameResolution::Init();
            SRSPad::Init();
            asi_settings::LiveLink::Start();
        };
    }
} Misc;
