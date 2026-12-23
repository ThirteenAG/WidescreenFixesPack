module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Camera;

import Engine;

// The cameras keep their horizontal field of view whatever the screen's shape, so a wider screen loses the top and the
// bottom of the picture; only screens wider than about 2.4:1 get a small correction. The correction every camera goes
// through is replaced: from 16:9 on the height of the picture stays, and the width grows with the screen.
// MAIN.FOVFactor widens the two gameplay cameras, on foot and in vehicles; it fades out while the player aims.

namespace FieldOfView
{
    std::atomic<float> fFactor = 1.0f;

    // How far the gameplay camera that is being updated is into aiming, 0 to 1
    const float* pAim = nullptr;

    float Correct(float fov)
    {
        constexpr float Widest = 2.7f;
        float tangent = std::tan(fov * 0.5f);
        if (pAim)
            tangent *= std::lerp(fFactor.load(), 1.0f, std::clamp(*pAim, 0.0f, 1.0f));
        tangent *= std::max(1.0f, Engine::AspectRatio() / Engine::WideAspect);
        return std::min(2.0f * std::atan(tangent), Widest);
    }

    template<size_t AimOffset>
    struct GameplayCamera
    {
        static inline SafetyHookInline shUpdate{};
        static void Update(void* camera, float delta)
        {
            pAim = &Engine::Field<float>(camera, AimOffset);
            shUpdate.unsafe_call<void>(camera, delta);
            pAim = nullptr;
        }
    };

    using FollowCamera = GameplayCamera<0x2044>;
    using ChaseCamera = GameplayCamera<0xBA8>;
}

class Camera
{
public:
    Camera()
    {
        WFP::onInitEvent() += []()
        {
            auto readFactor = []() { FieldOfView::fFactor = FixSettings().Float("MAIN.FOVFactor"); };
            readFactor();
            FixSettings().OnChange("MAIN.FOVFactor", readFactor);

            auto correct = hook::pattern("48 83 EC 38 0F 29 74 24 20 0F 28 F0 F3 0F 10 05 ? ? ? ?");
            static auto shCorrect = safetyhook::create_inline(correct.get_first(), FieldOfView::Correct);

            auto follow = hook::pattern("40 55 57 48 8D AC 24 ? ? ? ? 48 81 EC 88 03 00 00");
            FieldOfView::FollowCamera::shUpdate = safetyhook::create_inline(follow.get_first(), FieldOfView::FollowCamera::Update);

            auto chase = hook::pattern("40 55 57 48 8D AC 24 ? ? ? ? 48 81 EC 58 03 00 00");
            FieldOfView::ChaseCamera::shUpdate = safetyhook::create_inline(chase.get_first(), FieldOfView::ChaseCamera::Update);
        };
    }
} Camera;
