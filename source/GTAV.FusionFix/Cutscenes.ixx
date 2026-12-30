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
            // CutSceneManager compares the audio position with its time, then reads the position again to use it
            auto compare = hook::pattern("F3 48 0F 2A C0 F3 0F 59 C6 0F 2F 83 ? ? ? ? 77 ? 83 BB ? ? ? ? 09");
            auto use = hook::pattern("F3 48 0F 2A C8 F3 0F 59 CE 0F 2F 8B ? ? ? ? 77 ? 83 BB ? ? ? ? 09");
            // Without audio the time advances by the frame step
            auto step = hook::pattern("F3 0F 10 05 ? ? ? ? F3 0F 58 83 ? ? ? ? F3 0F 11 83 ? ? ? ? F3 0F 10 8B ? ? ? ? F3 0F 10 83");

            CutsceneClock::TimeOffset = *compare.get_first<int32_t>(12);
            CutsceneClock::StateOffset = *compare.get_first<int32_t>(20);
            CutsceneClock::nSkippingState = *compare.get_first<int8_t>(24);
            CutsceneClock::pTimeStep = injector::ReadRelativeOffset(step.get_first(4)).get<float>();

            static auto CompareHook = safetyhook::create_mid(compare.get_first(9), [](SafetyHookContext& regs)
            {
                regs.xmm0.f32[0] = CutsceneClock::Update(regs.rbx, regs.xmm0.f32[0]);
            });

            static auto UseHook = safetyhook::create_mid(use.get_first(9), [](SafetyHookContext& regs)
            {
                regs.xmm1.f32[0] = CutsceneClock::fLastTime;
            });
        };
    }
} Cutscenes;
