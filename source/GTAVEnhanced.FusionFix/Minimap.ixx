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
            // CMiniMap::UpdateMapPositionAndScaleOnUT: both paths turn the camera angle into whole degrees
            auto camera = hook::pattern("41 C1 E7 10 E8 ? ? ? ? F3 0F 59 05 ? ? ? ? F3 0F 2C E8 41 81 FF 00 00 06 00 75 4D");
            auto cameraAlt = hook::pattern("EB 11 E8 ? ? ? ? F3 0F 59 05 ? ? ? ? F3 0F 2C E8 89 2F 89 2D ? ? ? ?");
            auto chosen = hook::pattern("F3 0F 59 05 ? ? ? ? F3 0F 2C E8 89 2F 89 2D ? ? ? ? 0F 28 03 0F 29 05 ? ? ? ?").get_first(14);
            // CMiniMap_RenderThread::UpdateMapPositionAndScale: the map and its background
            auto scale = hook::pattern("80 8C 24 00 01 00 00 18 F3 0F 5A C0 F2 0F 2C 8C 24 08 02 00 00 F2 0F 11 44 24 38 F2 0F 11 44 24 40");
            auto map = hook::pattern("7A 34 31 F6 EB 64 F2 0F 2C 8C 24 08 02 00 00 8B 05 ? ? ? ? 39 C8 75 04");
            auto rotation = hook::pattern("44 0F 28 CF 0F 57 C0 F2 0F 2A C0 80 8C 24 00 01 00 00 04 F2 0F 11 44 24 30 48 8B 0D ? ? ? ?");
            // CMiniMap_RenderThread::IsAreaBlipOutsideMapBounds
            auto area = hook::pattern("0F 29 4C 24 60 44 0F 58 C0 F3 44 0F 2A 0D ? ? ? ? F3 45 0F 59 CA 48 8D 15 ? ? ? ?");
            // CMiniMap_RenderThread::UpdateIndividualBlip: the opposite heading and its three uses
            auto blip = hook::pattern("48 8D 0D ? ? ? ? 48 8B 04 C1 44 2B 3D ? ? ? ? F3 44 0F 10 1D ? ? ? ? F3 44 0F 10 15 ? ? ? ?");
            auto turning = hook::pattern("F3 0F 58 15 ? ? ? ? 0F 57 C0 F3 41 0F 2A C7 F3 0F 58 C2 F3 0F 10 15 ? ? ? ?");
            auto fixed = hook::pattern("7A 6A 45 84 ED 74 08 0F 57 F6 F3 41 0F 2A F7 48 8B 7C 24 50 EB 6C 31 DB 45 84 F6");
            auto relative = hook::pattern("48 8B 7C 24 50 75 0C 0F 57 C0 F3 41 0F 2A C7 F3 0F 5C F0 0F 57 C0 0F 2E C6");
            // CMiniMap_RenderThread::UpdateHeadingIndicatorOnBlipOnStage
            auto pointer = hook::pattern("48 8B 04 C1 F3 0F 10 70 58 0F 57 35 ? ? ? ? F3 0F 2A C7 F3 0F 5C F0 0F 57 C0 0F 2E C6");

            static const auto& ToDegrees = *injector::ReadRelativeOffset(camera.get_first(13)).get<float>();
            auto ReadCamera = [](SafetyHookContext& regs)
            {
                MinimapHeading::fCameraHeading = regs.xmm0.f32[0] * ToDegrees;
                MinimapHeading::bFollowsCamera = true;
            };
            static auto CameraHook = safetyhook::create_mid(camera.get_first(9), ReadCamera);
            static auto CameraAltHook = safetyhook::create_mid(cameraAlt.get_first(7), ReadCamera);

            // Keep the game's integer for the next turn check. Only the copy sent to the render thread changes.
            static auto ChosenHook = safetyhook::create_mid(chosen, [](SafetyHookContext& regs)
            {
                const auto Degrees = int(regs.rbp);
                const auto FollowsCamera = std::exchange(MinimapHeading::bFollowsCamera, false);

                if (FollowsCamera && Degrees == int(MinimapHeading::fCameraHeading))
                    MinimapHeading::fHeading = MinimapHeading::fCameraHeading;
                else if (!FollowsCamera || Degrees != int(MinimapHeading::fHeading))
                    MinimapHeading::fHeading = float(Degrees);

                *reinterpret_cast<float*>(regs.rdi) = MinimapHeading::fHeading;
            });

            // Compare the previous rotation as a float, both with and without a change of scale
            MinimapHeading::MapRotationOffset = *map.get_first<int32_t>(11);
            auto ReadRotation = [](SafetyHookContext& regs)
            {
                const auto Rotation = *reinterpret_cast<double*>(regs.rsp + MinimapHeading::MapRotationOffset);
                regs.rcx = std::bit_cast<uint32_t>(float(Rotation));
            };
            static auto ScaleHook = safetyhook::create_mid(scale.get_first(21), ReadRotation);
            static auto MapHook = safetyhook::create_mid(map.get_first(15), ReadRotation);
            static auto RotationHook = safetyhook::create_mid(rotation.get_first(11), [](SafetyHookContext& regs)
            {
                regs.xmm0.f64[0] = std::bit_cast<float>(uint32_t(regs.rax));
            });

            static auto BlipHook = safetyhook::create_mid(blip.get_first(18), [](SafetyHookContext& regs)
            {
                // Undo the integer negation and change the sign of the float
                regs.r15 = (0u - uint32_t(regs.r15)) ^ 0x80000000u;
            });

            // cvtsi2ss -> movss from memory, movd from registers
            injector::WriteMemory<uint8_t>(area.get_first(12), 0x10, true);
            injector::WriteMemory<uint32_t>(turning.get_first(11), 0x6E0F4166, true);
            injector::WriteMemory<uint32_t>(fixed.get_first(10), 0x6E0F4166, true);
            injector::WriteMemory<uint32_t>(relative.get_first(10), 0x6E0F4166, true);
            injector::WriteMemory<uint8_t>(pointer.get_first(16), 0x66, true);
            injector::WriteMemory<uint8_t>(pointer.get_first(18), 0x6E, true);
        };
    }
} Minimap;
