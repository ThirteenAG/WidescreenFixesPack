#include "Game.hpp"

namespace tcny
{
    namespace
    {
        safetymips::GameInline<uint64_t(void*)> processHook;
        SafetyMipsMid frameHook;
        // The vsync wait is a JAL; mid hooks cannot relocate it, so replace the call.
        injector::hook_back<void(int32_t)> waitVsync;
        pcsx2::GameCallback<void(int32_t)> waitVsyncCallback;
        // Screen setup (screen, native widescreen flag, mode): projection and HUD scale.
        pcsx2::GameFunction<void(uintptr_t, int32_t, int32_t)> setupScreen;
        uintptr_t screen;
        uint32_t layout;
        // 2D pages of a manager: load one into its slot, unload one.
        pcsx2::GameFunction<uint64_t(uintptr_t, uint64_t)> loadPage, unloadPage;
        // Frames until the HUD is built again for a new screen aspect.
        uint32_t rebuild;

        // Widgets keep their sizes in pixels of the screen aspect they were made for. The game
        // builds the HUD page again after the pause menu; a new aspect needs the same.
        void RebuildHud()
        {
            constexpr uintptr_t hudSlot = 1, pages = 12, requests = 76;
            // Not shown, or the game is about to unload or load it itself.
            if (!Read<uint32_t>(hudManager + pages + hudSlot * 4) || Read<uint32_t>(hudManager + requests + hudSlot * 4))
            {
                return;
            }
            unloadPage(hudManager, hudSlot);
            loadPage(hudManager, hudSlot);
        }
        // Copy the case/mission ids while the game object is known to be live;
        // no pointer to it outlives this call.
        int caseId = -1, missionId = -1;

        uint64_t Process(void* object)
        {
            const auto result = processHook.call(object);
            if (object)
            {
                auto fields = static_cast<const uint8_t*>(object);
                caseId = *reinterpret_cast<const int*>(fields + 0x1078);
                missionId = *reinterpret_cast<const int*>(fields + 0x107C);
            }
            return result;
        }
        // Case BC03, mission M6 requires the original frame rate.
        bool Needs30FPS()
        {
            return caseId == 4 && missionId == 10;
        }
        void Frame(SafetyMipsContext& regs)
        {
            ++frame;
            PollSettings();
            display.refresh();
            // A new screen aspect: let the game set its projection and HUD scale again.
            const uint32_t current = Bits(display.scale);
            if (current != layout)
            {
                if (layout && screen)
                {
                    setupScreen(screen, 0, 0);
                    // While the window is being resized the aspect changes every few frames.
                    rebuild = 10;
                }
                layout = current;
            }
            else if (rebuild && --rebuild == 0)
            {
                RebuildHud();
            }
            FrameLimitUnthrottle = unthrottle && loading && *loading != 0;
            if (enable60)
            {
                const auto interval = Needs30FPS() ? 2 : 1;
                regs.s1 = regs.s0 = interval * 2;
                regs.s4 = interval;
            }
        }
        void WaitVsync(int32_t)
        {
            waitVsync.fun(Needs30FPS() ? 2 : 1);
        }
    } // namespace

    void InstallTiming(uintptr_t process, uintptr_t frameSite, uintptr_t vsyncCall, uintptr_t wide, uintptr_t load,
                       uintptr_t unload)
    {
        // The native widescreen setter (flag stored, then the screen set up).
        screen = (uintptr_t(Read<uint16_t>(wide + 0xC)) << 16) + int16_t(Read<uint16_t>(wide + 0x14));
        setupScreen.bind(injector::GetBranchDestination(wide + 0x2C).as_int());
        loadPage.bind(load);
        unloadPage.bind(unload);
        layout = Bits(display.scale);
        processHook = safetymips::create_inline_game(process, Process);
        frameHook = safetymips::create_mid<&Frame>(frameSite);
        if (enable60 && waitVsyncCallback.bind(WaitVsync) == PCSX2_HOOK_OK)
        {
            waitVsync.fun = injector::MakeCALL(vsyncCall, waitVsyncCallback.address()).get();
        }
    }
} // namespace tcny
