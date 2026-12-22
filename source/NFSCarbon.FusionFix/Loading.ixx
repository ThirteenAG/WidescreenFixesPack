module;

#include <stdafx.h>
#include "Shared/NFS/ResourceLoading.hpp"

export module Loading;

import ComVars;

class Loading
{
public:
    Loading()
    {
        WFP::onInitEvent() += []()
        {
            // MainLoop: ServiceResourceLoading, then TrackStreamer::ServiceNonGameState
            auto pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9");
            NFSLoading::Game.TrackStreamer = *pattern.get_first<void*>(21);
            NFSLoading::Game.ServiceStreaming = injector::GetBranchDestination(pattern.get_first(25)).get();
            NFSLoading::Game.IsLoading = []() { return nGameState != GameStateFrontEnd && nGameState != GameStateRacing; };
            NFSLoading::Game.FrameRate = []() { return SimRate; };
            NFSLoading::Game.ServiceResources = injector::MakeCALL(pattern.get_first(0), NFSLoading::ServiceMainLoop, true).get();

            // The loop the game waits in while it loads (MiniMainLoop)
            pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B 0D ? ? ? ? E8 ? ? ? ? B9");
            injector::MakeCALL(pattern.get_first(0), NFSLoading::ServiceWaitLoop, true);

            pattern = hook::pattern("A1 ? ? ? ? 85 C0 74 23 8B 35 ? ? ? ? 81 FE");
            NFSLoading::Game.ResourcesLoading = *pattern.get_first<int*>(1);
            pattern = hook::pattern("A1 ? ? ? ? 85 C0 0F 84 ? ? ? ? A0 ? ? ? ? 84 C0 56 8B 35 ? ? ? ? 57 8B 7E 40");
            NFSLoading::Game.ReadsInProgress = *pattern.get_first<int*>(1);
        };
    }
} Loading;
