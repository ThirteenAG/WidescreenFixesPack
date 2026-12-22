module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/NFS/ResourceLoading.hpp"

export module Loading;

import ComVars;

namespace
{
    int32_t* FlowState = nullptr;
}

class Loading
{
public:
    Loading()
    {
        WFP::onInitEvent() += []()
        {
            FlowState = *hook::pattern("0F B7 2D ? ? ? ? 83 3D ? ? ? ? 06 0F B7 15").get_first<int32_t*>(9);

            // The main loop's streaming event: ServiceResourceLoading, then TrackStreamer::ServiceNonGameState
            auto pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? 84 C0");
            NFSLoading::Game.TrackStreamer = *pattern.get_first<void*>(26);
            NFSLoading::Game.ServiceStreaming = injector::GetBranchDestination(pattern.get_first(30)).get();
            NFSLoading::Game.IsLoading = []() { return *FlowState != GAMEFLOW_STATE_IN_FRONTEND && *FlowState != GAMEFLOW_STATE_RACING; };
            NFSLoading::Game.FrameRate = []() { return NFSLoading::Rate(FixSettings().Int("MAIN.FPSLimit"), hWnd); };
            NFSLoading::Game.ServiceResources = injector::MakeCALL(pattern.get_first(0), NFSLoading::ServiceMainLoop, true).get();

            // The loop the game waits in while it loads (MiniMainLoop)
            pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B 0D ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 8B 11");
            injector::MakeCALL(pattern.get_first(0), NFSLoading::ServiceWaitLoop, true);

            pattern = hook::pattern("83 3D ? ? ? ? 00 74 27 8B 35 ? ? ? ? 81 FE");
            NFSLoading::Game.ResourcesLoading = *pattern.get_first<int*>(2);
            pattern = hook::pattern("39 3D ? ? ? ? BB 01 00 00 00 0F 84");
            NFSLoading::Game.ReadsInProgress = *pattern.get_first<int*>(2);
        };
    }
} Loading;
