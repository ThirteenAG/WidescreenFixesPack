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
            NFSLoading::Game.IsLoading = []() { return !IsFrontEnd() && !IsRacing(); };
            NFSLoading::Game.FrameRate = []() { return SimRate; };
            NFSLoading::Game.ServiceResources = injector::MakeCALL(pattern.get_first(0), NFSLoading::ServiceMainLoop, true).get();

            // The loop the game waits in while it loads (MiniMainLoop)
            pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 11 8B 82");
            injector::MakeCALL(pattern.get_first(0), NFSLoading::ServiceWaitLoop, true);

            pattern = hook::pattern("83 3D ? ? ? ? 00 74 27 8B 35 ? ? ? ? 81 FE");
            NFSLoading::Game.ResourcesLoading = *pattern.get_first<int*>(2);
            pattern = hook::pattern("39 2D ? ? ? ? 0F 84 ? ? ? ? 80 3D ? ? ? ? 00 53 56 8B 35 ? ? ? ? 57 8B 7E 40");
            NFSLoading::Game.ReadsInProgress = *pattern.get_first<int*>(2);
        };
    }
} Loading;
