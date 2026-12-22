module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/NFS/ResourceLoading.hpp"

export module Loading;

import ComVars;

namespace TrackStreamer
{
    void* ServiceNonGameState = nullptr;

    // The game's function takes this in eax
    void __fastcall Service(void* streamer)
    {
        _asm
        {
            mov eax, streamer
            call ServiceNonGameState
        }
    }
}

class Loading
{
public:
    Loading()
    {
        WFP::onInitEvent() += []()
        {
            // MainLoop: TrackStreamer::ServiceNonGameState, ServiceResourceLoading, eDisplayFrame
            auto pattern = hook::pattern("B8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 38 5C 24 14");
            NFSLoading::Game.TrackStreamer = *pattern.get_first<void*>(1);
            TrackStreamer::ServiceNonGameState = injector::GetBranchDestination(pattern.get_first(5)).get();

            NFSLoading::Game.ServiceStreaming = TrackStreamer::Service;
            NFSLoading::Game.IsLoading = []() { return nGameState != GameStateFrontEnd && nGameState != GameStateRacing; };
            NFSLoading::Game.FrameRate = []() { return NFSLoading::Rate(FixSettings().Int("MAIN.FPSLimit"), hWnd); };
            NFSLoading::Game.ServiceResources = injector::MakeCALL(pattern.get_first(10), NFSLoading::ServiceMainLoop, true).get();

            pattern = hook::pattern("A1 ? ? ? ? 85 C0 74 24 8B 35 ? ? ? ? B8");
            NFSLoading::Game.ResourcesLoading = *pattern.get_first<int*>(1);
            pattern = hook::pattern("39 35 ? ? ? ? 0F 84 ? ? ? ? 8B 3D ? ? ? ? 39 77 50 8B 6F 68");
            NFSLoading::Game.ReadsInProgress = *pattern.get_first<int*>(2);
        };
    }
} Loading;
