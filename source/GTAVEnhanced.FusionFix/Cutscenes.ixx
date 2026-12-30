module;

#include "stdafx.h"

export module Cutscenes;

// Cameras, characters and events of a cutscene all play at CutSceneManager's time. The game takes the audio position as
// that time, but the position only moves in mixer blocks, when the audio thread gets to update it, so the time advances by
// a different amount every frame, even at a steady frame rate. The time follows the game's frame step here and is
// pulled towards the audio position.
namespace CutsceneClock
{
    constexpr float ResyncSeconds = 0.25f; // the audio jumped, or the game hitched: take its position as it is
    constexpr float PullSeconds = 0.5f;    // how long it takes to make up a difference, at most half the speed is added or taken

    ptrdiff_t TimeOffset = 0;
    ptrdiff_t StateOffset = 0;
    int nSkippingState = 0;
    float* pTimeStep = nullptr;
    float fLastTime = 0.0f;

    float Update(uintptr_t CutSceneManager, float AudioTime)
    {
        const auto Time = *reinterpret_cast<float*>(CutSceneManager + TimeOffset);
        const auto State = *reinterpret_cast<int*>(CutSceneManager + StateOffset);
        const auto NextTime = Time + *pTimeStep;
        const auto Error = AudioTime - NextTime;

        // Less than the last time: a new cutscene, or the time was held at the end of a section that isn't played
        if (State == nSkippingState || Time < fLastTime || std::abs(Error) > ResyncSeconds)
            fLastTime = AudioTime;
        else
            fLastTime = NextTime + Error * std::min(*pTimeStep / PullSeconds, 1.0f);

        return fLastTime;
    }
}

class Cutscenes
{
public:
    Cutscenes()
    {
        WFP::onInitEvent() += []()
        {
            // CutSceneManager keeps the audio position in xmm6 for both comparisons and the section lookup
            auto compare = hook::pattern("89 C0 0F 57 F6 F3 48 0F 2A F0 F3 0F 5E 35 ? ? ? ? F3 0F 10 86 F4 0B 00 00 0F 2E C6 0F 93 C0 83 BE 30 0C 00 00 09");
            // Without audio the time advances by the frame step
            auto step = hook::pattern("F3 0F 10 05 ? ? ? ? F3 0F 58 86 F4 0B 00 00 F3 0F 11 86 F4 0B 00 00 F3 0F 10 8E ? ? ? ? F3 0F 5F 8E");

            CutsceneClock::TimeOffset = *compare.get_first<int32_t>(22);
            CutsceneClock::StateOffset = *compare.get_first<int32_t>(34);
            CutsceneClock::nSkippingState = *compare.get_first<int8_t>(38);
            CutsceneClock::pTimeStep = injector::ReadRelativeOffset(step.get_first(4)).get<float>();

            static auto CompareHook = safetyhook::create_mid(compare.get_first(18), [](SafetyHookContext& regs)
            {
                regs.xmm6.f32[0] = CutsceneClock::Update(regs.rsi, regs.xmm6.f32[0]);
            });
        };
    }
} Cutscenes;
