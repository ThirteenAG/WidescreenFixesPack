#include "Game.hpp"
#include "Shared/Console/Aim.hpp"

namespace vcs {
namespace {
using console::AimVector;
injector::hook_back<void(AimVector*, uintptr_t)> initialTarget;
pcsx2::GameCallback<void(AimVector*, uintptr_t)> initialTargetCallback;
void InitialTarget(AimVector* target, uintptr_t player) {
    initialTarget.fun(target, player);
    // This startup call also serves passengers and scripted attachments.
    if ((*reinterpret_cast<const uint32_t*>(player + 0x820) &&
         reinterpret_cast<int (*)(uintptr_t)>(0x219D50)(player)) ||
        *reinterpret_cast<const uint32_t*>(player + 0x858)) return;
    const auto slot = *reinterpret_cast<const int8_t*>(player + 0x789);
    if (slot < 0 || slot >= 10) return;
    const auto type = *reinterpret_cast<const int*>(player + 0x578 + 28*slot);
    const auto info = reinterpret_cast<uintptr_t (*)(int)>(0x407120)(type);
    const float range = *reinterpret_cast<const float*>(info + 8);
    const auto active = *reinterpret_cast<const uint8_t*>(address::camera + 0x50);
    if (active >= 3) return;
    AimVector origin{};
    reinterpret_cast<void (*)(AimVector*, uintptr_t, uintptr_t)>(0x2962D8)(
        &origin, address::camera + 0x70 + active*0x270, player);
    // TheCamera's matrix rows are right (+0x00), forward (+0x10), up (+0x20);
    // the viewing direction is the forward row (verified with PINE in game:
    // +0x20 is the up vector, which aimed the initial target straight up).
    console::cameraAim(*target, origin, *reinterpret_cast<const AimVector*>(address::camera + 0x10), range);
}
// In free aim the player points the gun at an invisible object that sits on
// whatever is under the crosshair, so scripts asking which person the player
// targets (recruiting gang members, robbing people) get nobody. For them the
// target is the person under the crosshair.
constexpr uintptr_t isTargettingCommand = 0x41C1B0, isTargettingEntry = 0x4C0C3C;
uintptr_t PersonUnderCrosshair(uintptr_t player, uintptr_t aimObject)
{
    const auto active = *reinterpret_cast<const uint8_t*>(address::camera + 0x50);
    AimVector origin{};
    reinterpret_cast<void (*)(AimVector*, uintptr_t, uintptr_t)>(0x2962D8)(
        &origin, address::camera + 0x70 + active * 0x270, player);

    const auto& aim = *reinterpret_cast<const AimVector*>(aimObject + 0x30);
    const float x = aim.x - origin.x, y = aim.y - origin.y, z = aim.z - origin.z;
    const float length = std::sqrt(x * x + y * y + z * z);
    if (length < 0.01f)
    {
        return 0;
    }
    // The object rests on the surface that was hit: look one metre further.
    const float scale = (length + 1.0f) / length;
    const AimVector end{ origin.x + x * scale, origin.y + y * scale, origin.z + z * scale, 1.0f };

    alignas(16) uint8_t point[0x80]{};
    uintptr_t entity = 0;
    const auto processLineOfSight = reinterpret_cast<int64_t (*)(const AimVector*, const AimVector*, void*, uintptr_t*,
        int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t)>(0x1908C0);
    return processLineOfSight(&origin, &end, point, &entity, 1, 1, 1, 1, 0, 0, 0, 0, 0) ? entity : 0;
}
int64_t IsTargetting(uintptr_t script)
{
    const auto command = reinterpret_cast<int64_t (*)(uintptr_t)>(isTargettingCommand);
    const auto player = *reinterpret_cast<const uintptr_t*>(address::player);
    if (!player)
    {
        return command(script);
    }
    auto& pointGunAt = *reinterpret_cast<uintptr_t*>(player + 0x820);
    const auto aimObject = *reinterpret_cast<const uintptr_t*>(player + 0xCF8);
    if (!aimObject || pointGunAt != aimObject)
    {
        return command(script);
    }
    pointGunAt = PersonUnderCrosshair(player, aimObject);
    const auto result = command(script);
    pointGunAt = aimObject;
    return result;
}
}
void InstallAim() {
    injector::WriteMemory<uint32_t>(isTargettingEntry, uint32_t(reinterpret_cast<uintptr_t>(&IsTargetting)));
    initialTargetCallback.bind(InitialTarget);
    initialTarget.fun = injector::MakeCALL(0x239520, initialTargetCallback.address()).get();
}
}
