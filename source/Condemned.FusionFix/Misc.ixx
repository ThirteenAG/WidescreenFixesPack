module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include "Shared/RWGTA/UpdateCheck.hpp"
#include "rawinput.hpp"

export module Misc;

import ComVars;
import Frontend;
import WindowMode;
import Camera;
import Cinematics;
import Movies;
import Hud;
import Renderer;
import Xidi;

void __fastcall sub_4059F0(float* _this, uint32_t edx, float* a2)
{
    _this[59] = 0.0f;
    _this[60] = 0.0f;
    _this[61] = (a2[2] < 0.0f) ? 0.0f : 1.0f;
    _this[62] = (a2[3] < 0.0f) ? 0.0f : 1.0f;

    _this[59] = (_this[59] < _this[61]) ? _this[59] : _this[61];
    _this[60] = (_this[60] < _this[62]) ? _this[60] : _this[62];
    _this[61] = (_this[61] < _this[59]) ? _this[59] : _this[61];
    _this[62] = (_this[62] < _this[60]) ? _this[60] : _this[62];
}

[[noreturn]] void WINAPI ExitCondemned(UINT code)
{
    // The game has already closed its engine when the CRT requests process exit.
    // Late game-DLL destructors still reference that engine. Keep the existing
    // forced-exit workaround at this boundary, before DLL detach begins.
    RWGTA::UpdateCheck::OnExit();
    TerminateProcess(GetCurrentProcess(), code);
    ExitProcess(code);
}

void InstallProcessExit()
{
    auto crt = GetModuleHandleW(L"msvcr71.dll");
    HMODULE own = nullptr;
    if (!crt || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&ExitCondemned), &own)) return;
    IATHook::Replace(crt, "KERNEL32.dll",
        std::pair{ "ExitProcess", reinterpret_cast<void*>(&ExitCondemned) });
}

void InstallInit()
{
    hook::pattern pattern;
    InstallProcessExit();
    // The game's loop drains the queue each frame: a fast mouse keeps adding moves and holds the frame
    MessagePumpGuard::Install(GetModuleHandleW(nullptr));
    // Room for a slow frame's events from a fast mouse: the game's 256 overflow at 8000 Hz and 30 fps
    pattern = hook::pattern("A1 ? ? ? ? 8D 54 24 04 52 89 44 24 18 8B 06 6A 01 C7 44 24 10 10 00 00 00");
    static auto InputBufferSize = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
    {
        regs.eax = std::max<uintptr_t>(regs.eax, 1024);
    });
    //DI8DEVCLASS_DEVICE (tanks framerate)
    static constexpr uint8_t DI8DEVCLASS_GAMECTRL = 4;
    pattern = hook::pattern("6A 01 57 FF 51 10 85 C0");
    injector::WriteMemory<uint8_t>(pattern.get_first<uint8_t>(1), DI8DEVCLASS_GAMECTRL, true);

    pattern = hook::pattern("E8 ? ? ? ? 8B C6 5E 83 C4 10 C3");
    injector::MakeCALL(pattern.get_first(0), sub_4059F0, true);
    pattern = hook::pattern("8B 44 24 08 50 E8 ? ? ? ? C3");
    injector::MakeCALL(pattern.get_first(5), sub_4059F0, true);

    // The screen-space transform of 2D drawing
    pattern = hook::pattern("8B C3 D9 5C 24 24 F3 A5 5F 5E 83 C4 38 C3");
    static auto ScreenTransformHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
    {
        CondemnedHud::MenuTransform(*reinterpret_cast<float*>(regs.esp + 0x10), *reinterpret_cast<float*>(regs.esp + 0x1C));
    }); //0x504C8F

    CondemnedWindow::Install(IniFile.WindowMode);
    CondemnedRenderer::Init(IniFile.WindowMode);

    // Controller Support
    pattern = hook::pattern("83 E8 00 56 74 ? 48 75 ? 8B 35 ? ? ? ? 6A 01 FF D6 85 C0 7C ? 33 C0 5E C3");
    static auto CursorHook1 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bShowingCursor = regs.eax != 0;
        UpdateXidi();
    });

    pattern = hook::pattern("E8 ? ? ? ? 89 7E 04 5F 33 C0");
    static auto CursorHook2 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bShowingCursor = regs.edi != 0;
        UpdateXidi();
    });
}

// Player camera FOV: vertical FOV in radians in, horizontal and vertical out.
float* (__thiscall* ComputeCameraFovOriginal)(void* camera, float* out, float fovY, float aspectScale) = nullptr;
float* __fastcall ComputeCameraFov(void* camera, void* edx, float* out, float fovY, float aspectScale)
{
    static const auto& factor = FixSettings().Float("MAIN.FOVFactor");
    const auto viewport = reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(camera) + 0x18);
    fovY = CondemnedCamera::GameplayFov(fovY, factor, viewport[0], viewport[1], aspectScale);
    return ComputeCameraFovOriginal(camera, out, fovY, aspectScale);
}

void InstallGameClient()
{
    hook::pattern pattern;
    auto gameClient = GetModuleHandle(L"GameClient");
    CondemnedMenuNative::Init(gameClient);
    CondemnedWindow::InstallClient(gameClient);
    CondemnedCinematics::Init(gameClient);
    CondemnedMovies::Init(gameClient);

    if (IniFile.SkipIntro)
    {
        // The splash movie player's "skip all" argument, as when the player skips them.
        auto pattern = hook::pattern(gameClient, "51 55 56 8B F1 8B 0D ? ? ? ? 8B 01 FF 90 84 01 00 00 8B E8 85 ED 0F 84 ? ? ? ? F6 86 ? ? ? ? 04");
        static auto SplashMoviesHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            *(uint8_t*)(regs.esp + 4) = 1;
        });
    }

    // Gameplay camera FOV: the call sites that pass the FovY console variable; scripted cameras and scopes keep theirs.
    {
        std::vector<void*> callSites;
        auto collect = [&](hook::pattern pattern, ptrdiff_t offset)
        {
            (void)hook::pattern(pattern).get_first();
            pattern.for_each_result([&](hook::pattern_match match) { callSites.push_back(match.get<void>(offset)); });
        };
        collect(hook::pattern(gameClient, "51 8B 0D ? ? ? ? D8 0D ? ? ? ? 8D 54 24 ? D9 1C 24 52 E8"), 21);
        collect(hook::pattern(gameClient, "D8 0D ? ? ? ? 8D 4C 24 10 D9 1C 24 51 8B 0D ? ? ? ? E8"), 20);
        ComputeCameraFovOriginal = reinterpret_cast<decltype(ComputeCameraFovOriginal)>(injector::GetBranchDestination(callSites.at(0)).as_int());
        for (auto site : callSites)
            injector::MakeCALL(site, ComputeCameraFov, true);
    }

    // Interface rectangle (HUD): the whole screen or a centred box instead of the 16:9 design box
    CondemnedHud::Init(gameClient);

    pattern = hook::pattern(GetModuleHandle(L"GameClient"), "57 50 E8 ? ? ? ? 8B F8 68");
    static auto KeyAssignHook1 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bKeyAssignmentInProgress = true;
    });

    pattern = hook::pattern(GetModuleHandle(L"GameClient"), "E8 ? ? ? ? 8B 78 0C 8B AC 24 E4 0A 00 00");
    static auto KeyAssignHook2 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bKeyAssignmentInProgress = false;
    });
}

export void InitConfig()
{
    hook::pattern pattern;
    //unlocking all resolutions
    pattern = hook::pattern("0F 85 ? ? ? ? 83 7C 24 2C 16 0F 85 ? ? ? ? 6A 7F");
    injector::MakeNOP(pattern.get_first(0), 17);
}


class Misc
{
public:
    Misc()
    {
        WFP::onInitEvent() += []() { InstallInit(); };
        WFP::onGameInitEvent() += []() { InstallGameClient(); };
    }
} Misc;
