module;

#include <stdafx.h>
#include "FixSettings.hpp"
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
            // MainLoop: TrackStreamer::ServiceNonGameState, ServiceResourceLoading, eDisplayFrame
            auto pattern = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? 89 1D ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8");
            NFSLoading::Game.TrackStreamer = *pattern.get_first<void*>(1);
            NFSLoading::Game.ServiceStreaming = injector::GetBranchDestination(pattern.get_first(5)).get();
            NFSLoading::Game.IsLoading = []() { return nGameState != GameStateFrontEnd && nGameState != GameStateRacing; };
            NFSLoading::Game.FrameRate = []() { return NFSLoading::Rate(FixSettings().Int("MAIN.FPSLimit"), hWnd); };
            NFSLoading::Game.ServiceResources = injector::MakeCALL(pattern.get_first(16), NFSLoading::ServiceMainLoop, true).get();

            pattern = hook::pattern("A1 ? ? ? ? 85 C0 74 28 8B 35 ? ? ? ? B9");
            NFSLoading::Game.ResourcesLoading = *pattern.get_first<int*>(1);
            pattern = hook::pattern("39 1D ? ? ? ? 0F 84 ? ? ? ? 38 1D ? ? ? ? 8B 35 ? ? ? ? 8B 7E 70");
            NFSLoading::Game.ReadsInProgress = *pattern.get_first<int*>(2);
        };
    }
} Loading;
