module;

#include "stdafx.h"

export module AudioSync;

// The game hands the position and volume of every sound to the audio engine through a ring of four sets. When it runs more
// than two frames ahead, it waits until the engine moves on to the next set. Each sound makes this check with the number of
// the engine's set from the start of the frame, so once the first sound has waited, all the others sleep as well, although
// their set is already free. The picture stops for 30 ms and more, mostly in the pause menu, where frames are short.
// With the current number only the first sound waits.
class AudioSync
{
public:
    AudioSync()
    {
        WFP::onInitEvent() += []()
        {
            // rage::audRequestedSettings::Commit
            auto pattern = hook::pattern("48 8B D9 8B EA B9 01 00 00 00 3B F7 75 ? 80 3D ? ? ? ? 00 75 ? E8 ? ? ? ? 44 8B F0 E8 ? ? ? ? 8B 15 ? ? ? ? 41 03 D6 3B C2 73 ? B9 01 00 00 00 E8 ? ? ? ? 8B 3D");
            static auto& EngineSet = *injector::ReadRelativeOffset(pattern.get_first(61)).get<volatile int32_t>();
            static auto CommitHook = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
            {
                regs.rdi = uint32_t(EngineSet);
            });
        };
    }
} AudioSync;
