module;

#include "stdafx.h"
#include <bit>

export module Minimap;

// The minimap turns with the camera, but its heading is kept as a whole number of degrees, so in a slow turn the map, its
// blips and their direction pointers stay put for several frames and then jump. The field keeps a float here, and all
// code that reads it on the render thread takes it as one.
namespace MinimapHeading
{
    float fCameraHeading = 0.0f;
    bool bFollowsCamera = false;
    float fHeading = 0.0f;
    ptrdiff_t MapRotationOffset = 0;
}

class Minimap
{
public:
    Minimap()
    {
        WFP::onInitEvent() += []()
        {
            // CMiniMap::UpdateMapPositionAndScaleOnUT: the camera heading in degrees, before it loses its fraction
            auto camera = hook::pattern("F3 0F 59 05 ? ? ? ? F3 0F 2C E8 8B C5 2B 05 ? ? ? ? 99 8B D8 33 DA 2B DA 81 FB B4 00 00 00");
            // ... the heading is chosen: the camera's, the previous one while the camera swings round, a fixed one or north
            auto chosen = hook::pattern("8B 01 89 05 ? ? ? ? F3 0F 10 07 F3 0F 10 57 08 F3 0F 10 4F 04 F3 0F 11 05");
            // CMiniMap_RenderThread::UpdateMapPositionAndScale: the rotation of the map and its background
            auto map = hook::pattern("F2 0F 2C 85 ? ? ? ? 8B 15 ? ? ? ? 3B C2 74 ? 66 0F 6E C2 66 83 C9 04 B3 01 66 89 8D ? ? ? ? F3 0F E6 C0");
            // CMiniMap_RenderThread::IsAreaBlipOutsideMapBounds
            auto area = hook::pattern("0F 5B F0 F3 0F 59 35 ? ? ? ? 0F C6 F6 00 0F 29 74 24 70");
            // CMiniMap_RenderThread::UpdateIndividualBlip: the opposite heading, and the three places that use it
            auto blip = hook::pattern("F7 D8 48 8D 4C 24 50 48 8B D7 89 44 24 5C E8");
            auto blipTurning = hook::pattern("66 0F 6E 4C 24 5C F3 0F 10 15 ? ? ? ? 0F 5B C9");
            auto blipFixed = hook::pattern("66 0F 6E 44 24 5C 0F 5B C0 EB 11 84 DB 75 0D 66 0F 6E 5C 24 5C 0F 5B DB");
            // CMiniMap_RenderThread::UpdateHeadingIndicatorOnBlipOnStage
            auto pointer = hook::pattern("66 41 0F 6E CE 0F 57 05 ? ? ? ? 0F 5B C9 F3 0F 5C C1");

            static auto CameraHook = safetyhook::create_mid(camera.get_first(8), [](SafetyHookContext& regs)
            {
                MinimapHeading::fCameraHeading = regs.xmm0.f32[0];
                MinimapHeading::bFollowsCamera = true;
            });

            static auto ChosenHook = safetyhook::create_mid(chosen.get_first(8), [](SafetyHookContext& regs)
            {
                const auto Degrees = *reinterpret_cast<int*>(regs.rcx);
                const auto FollowsCamera = std::exchange(MinimapHeading::bFollowsCamera, false);

                if (FollowsCamera && Degrees == int(MinimapHeading::fCameraHeading))
                    MinimapHeading::fHeading = MinimapHeading::fCameraHeading;
                else if (!FollowsCamera || Degrees != int(MinimapHeading::fHeading))
                    MinimapHeading::fHeading = float(Degrees);

                *reinterpret_cast<float*>(regs.rcx) = MinimapHeading::fHeading;
            });

            // The map is turned when its rotation differs from the heading
            MinimapHeading::MapRotationOffset = *map.get_first<int32_t>(4);
            static auto MapHook = safetyhook::create_mid(map.get_first(8), [](SafetyHookContext& regs)
            {
                const auto Rotation = *reinterpret_cast<double*>(regs.rbp + MinimapHeading::MapRotationOffset);
                regs.rax = std::bit_cast<uint32_t>(float(Rotation));
            });
            injector::WriteMemory(map.get_first(35), 0x90C05A0F, true); // cvtdq2pd xmm0, xmm0 -> cvtps2pd xmm0, xmm0

            static auto BlipHook = safetyhook::create_mid(blip.get_first(0), [](SafetyHookContext& regs)
            {
                // Integer negation follows
                regs.rax = 0u - (uint32_t(regs.rax) ^ 0x80000000u);
            });

            // cvtdq2ps -> movaps
            injector::WriteMemory<uint8_t>(area.get_first(1), 0x28, true);
            injector::WriteMemory<uint8_t>(blipTurning.get_first(15), 0x28, true);
            injector::WriteMemory<uint8_t>(blipFixed.get_first(7), 0x28, true);
            injector::WriteMemory<uint8_t>(blipFixed.get_first(22), 0x28, true);
            injector::WriteMemory<uint8_t>(pointer.get_first(13), 0x28, true);
        };
    }
} Minimap;
