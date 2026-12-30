#include "stdafx.h"
#include "FixSettings.hpp"

#ifdef ASI_OVERLAY
import DevOverlay;
#endif

ASI_SETTINGS_EXPORT(FixSettings())

import Cutscenes;
import Minimap;

namespace IntroMovie
{
    int32_t* pCurrentMovieIndex = nullptr;
    void* pLoadingScreenMovie = nullptr;
    bool (*IsMovieActive)(void* movie) = nullptr;

    SafetyHookInline InitUpdateIntroMovieHook{};

    // The intro context also shows the shader compile progress. It stays, as it does while the logo movie plays,
    // until the game has set up the loading screen movie; then the loading screens follow
    void InitUpdateIntroMovie(bool bInit)
    {
        constexpr int32_t LOADINGSCREEN_MOVIE_INDEX_STARTUP = 1;
        if (!bInit && (*pCurrentMovieIndex != LOADINGSCREEN_MOVIE_INDEX_STARTUP || !IsMovieActive(pLoadingScreenMovie)))
            return;

        InitUpdateIntroMovieHook.call(bInit);
    }
}

namespace LandingPage
{
    // CLandingPageController::EnterStoryMode: what the Story Mode button does; the landing page closes into
    // Story Mode once the game is ready for it
    void (*EnterStoryMode)(void* controller) = nullptr;

    SafetyHookInline UpdateHook{};
    void Update(void* controller)
    {
        UpdateHook.call(controller);

        // Only the landing page shown at start; one opened later from the pause menu stays
        static bool bDone = false;
        if (!bDone)
        {
            bDone = true;
            EnterStoryMode(controller);
        }
    }
}

void Init()
{
#ifdef ASI_OVERLAY
    InitDeveloperOverlay();
#endif
    if (FixSettings().Bool("MAIN.SkipIntro"))
    {
        // CLoadingScreens::InitUpdateLegalMain: the game has a flag of its own that leaves out the Rockstar Games logo
        // movie and the legal screen; nothing sets it
        auto pattern = hook::pattern("48 83 EC 28 80 3D ? ? ? ? 00 74 ? C7 05 ? ? ? ? 01 00 00 00 E9");
        auto skipIntroAndLegal = pattern.get_first<uint8_t>(6);
        injector::WriteMemory<uint8_t>(skipIntroAndLegal + 5 + *reinterpret_cast<int32_t*>(skipIntroAndLegal), 1, true);

        // With the flag the intro context ends on its first update, before the shaders are compiled, and the screen
        // stays black meanwhile. CLoadingScreens::Update, intro context: the call to CLoadingScreens::InitUpdateIntroMovie
        pattern = hook::pattern("31 C9 E8 ? ? ? ? E9 ? ? ? ? 83 3D ? ? ? ? 01 0F 85");
        auto updateIntro = pattern.get_first<uint8_t>(0);
        IntroMovie::pCurrentMovieIndex = reinterpret_cast<int32_t*>(updateIntro + 14 + 4 + 1 + *reinterpret_cast<int32_t*>(updateIntro + 14));

        // CLoadingScreens::SetupLegalPage: the loading screen movie and its IsActive check
        pattern = hook::pattern("8B 34 BB 48 8D 0D ? ? ? ? E8 ? ? ? ? 84 C0 74");
        IntroMovie::pLoadingScreenMovie = injector::ReadRelativeOffset(pattern.get_first(6)).get<void>();
        IntroMovie::IsMovieActive = reinterpret_cast<decltype(IntroMovie::IsMovieActive)>(injector::GetBranchDestination(pattern.get_first(10)).get<void>());

        // CLoadingScreens::Render, intro context: once the shaders are compiled it draws the logo movie, which was never
        // loaded; the screen stays black until the loading screens
        pattern = hook::pattern("83 3D ? ? ? ? 64 0F 85 ? ? ? ? E8");
        injector::MakeNOP(pattern.get_first(13), 5, true);

        // Last, once everything it uses is found
        IntroMovie::InitUpdateIntroMovieHook = safetyhook::create_inline(injector::GetBranchDestination(updateIntro + 2).get<void>(), IntroMovie::InitUpdateIntroMovie);
    }

    if (FixSettings().Bool("MAIN.SkipMenu"))
    {
        auto pattern = hook::pattern("48 81 EC B8 00 00 00 C7 44 24 20 01 00 00 00 C7 44 24 28 02 00 00 00 C7 44 24 30 01 00 00 00 C6 44 24 38 00");
        LandingPage::EnterStoryMode = reinterpret_cast<decltype(LandingPage::EnterStoryMode)>(pattern.get_first());

        // CLandingPageController::Update, while the landing page is shown
        pattern = hook::pattern("41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 78 49 89 CD 4C 8D 79 08 4C 89 F9 E8 ? ? ? ? 84 C0 0F 84");
        LandingPage::UpdateHook = safetyhook::create_inline(pattern.get_first(), LandingPage::Update);
    }

    WFP::onInitEvent().executeAll();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        FixSettings();
        asi_settings::LiveLink::Start();
        // The code is unpacked after start: CLoadingScreens::InitUpdateLegalMain
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("48 83 EC 28 80 3D ? ? ? ? 00 74 ? C7 05 ? ? ? ? 01 00 00 00 E9"));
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
