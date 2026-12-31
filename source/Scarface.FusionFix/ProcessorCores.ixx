module;

#include "stdafx.h"

export module ProcessorCores;

// The game ties its whole process to one processor core, because its own threads are not safe to run at the same time.
// Direct3D and the graphics driver have to share that core then. Here only the game's threads stay on it.
class ProcessorCores
{
public:
    ProcessorCores()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("83 EC 08 56 8B 35 ? ? ? ? 8D 44 24 08"); // 0x6DEF50
            const auto tieProcessToOneCore = pattern.get_first();

            if (AffinityChanges::Init())
            {
                IATHook::Replace(GetModuleHandleW(nullptr), "KERNEL32.dll", std::forward_as_tuple("CreateThread", AffinityChanges::CreateThread_GameThread));
                injector::MakeRET(tieProcessToOneCore);
            }
        };
    }
} ProcessorCores;
