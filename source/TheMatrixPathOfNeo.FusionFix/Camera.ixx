module;

#include <stdafx.h>
#include "FixSettings.hpp"

// The game's lens takes the vertical half angle and the camera's width and height. The camera width is widened with
// the screen (Hor+); cinematics get the camera height of their band; the gameplay camera gets the FOV factor.

export module Camera;

import ComVars;
import Layout;
import Cinematics;

export namespace NeoCamera
{
    inline SafetyHookInline LensHook;
    inline std::atomic<float> Factor{ 1.0f };

    inline bool Gameplay(uintptr_t camera)
    {
        const auto world = *reinterpret_cast<uintptr_t*>(camera + 1148);
        if (!world || !*reinterpret_cast<uintptr_t*>(world + 324) ||
            *reinterpret_cast<uintptr_t*>(camera + 656))
            return false;
        const auto controller = *reinterpret_cast<uintptr_t*>(camera + 648);
        if (!controller)
            return false;
        const auto current = *reinterpret_cast<int*>(controller + 724);
        const auto next = *reinterpret_cast<int*>(controller + 728);
        return current >= 0 && current <= 2 && next >= 0 && next <= 2;
    }

    inline int __cdecl Lens(float halfVertical, uintptr_t camera, float pixelAspect)
    {
        if (!camera || Screen.nAspectRatioDiff <= 0 || Screen.fAspectRatio <= 0.0f || !std::isfinite(halfVertical) ||
            halfVertical <= 0.0f || halfVertical >= 90.0f)
            return LensHook.ccall<int>(halfVertical, camera, pixelAspect);
        *reinterpret_cast<int*>(camera + 72) = Screen.nAspectRatioDiff;
        const auto band = NeoCinema::Current(camera);
        if (band.Active)
        {
            *reinterpret_cast<int*>(camera + 76) = NeoCinema::CameraHeight(band);
            return LensHook.ccall<int>(halfVertical, camera, pixelAspect);
        }
        const float angle = Gameplay(camera) ? NeoLayout::HalfVertical(halfVertical, Screen.fAspectRatio, Factor.load()) : halfVertical;
        return LensHook.ccall<int>(angle, camera, pixelAspect);
    }

    // Mouse movement turns the camera by an angle for each count. The game would treat it as a stick instead: averaged
    // over several frames, limited to the stick's full travel and slower for ten seconds after a controller was used.
    namespace Mouse
    {
        constexpr float DegreesAcross = 0.02f; // for one count at sensitivity 1; the game's option goes from 5 to 30
        constexpr float DegreesUpDown = 0.01f;
        constexpr float DegreesAtFullStick = 4.0f; // how far the camera goes in one step of the game at an input of 1

        enum Axis
        {
            Up = 20,
            Right,
            Down,
            Left
        };

        inline SafetyHookMid FrameHook;
        inline SafetyHookMid BindingHook;
        inline SafetyHookMid CommandHook;
        inline GameRef<int> BindingTargets;
        inline GameRef<int> ControllerFrames; // above 0 for 300 frames after the controller was used: the camera eases then
        inline uintptr_t NextBinding = 0;
        inline uintptr_t PlayerCommand = 0;
        inline float Yaw = 0.0f;
        inline float Pitch = 0.0f;

        inline void Frame(SafetyHookContext&)
        {
            Yaw = 0.0f;
            Pitch = 0.0f;
        }

        // Each direction of the mouse is a binding of its own; only those of the camera are taken over
        inline void Binding(SafetyHookContext& regs)
        {
            const auto direction = static_cast<int>(regs.eax);
            if (direction < -4)
                return;
            const auto layout = *reinterpret_cast<int*>(regs.esp + 0x14);
            const auto target = (&BindingTargets.get())[58 * layout + regs.ebp];
            if (target < Up || target > Left)
                return;

            const auto sensitivity = *reinterpret_cast<float*>(regs.esp + 0x1C);
            const auto across = *reinterpret_cast<float*>(regs.esp + 0x20);
            const auto down = *reinterpret_cast<float*>(regs.esp + 0x24);
            const float counts = direction == -1 ? -across : direction == -2 ? across : direction == -3 ? -down : down;
            if (counts > 0.0f)
            {
                ControllerFrames = 0; // as the game does for keys and mouse buttons
                const float amount = counts * sensitivity / DegreesAtFullStick;
                switch (target)
                {
                    case Right: Yaw += amount * DegreesAcross; break;
                    case Left: Yaw -= amount * DegreesAcross; break;
                    case Down: Pitch += amount * DegreesUpDown; break;
                    case Up: Pitch -= amount * DegreesUpDown; break;
                }
            }
            regs.eip = NextBinding;
        }

        inline void Command(SafetyHookContext& regs)
        {
            if (regs.ebp != PlayerCommand)
                return;
            *reinterpret_cast<float*>(regs.ebp + 0x18) += Yaw;
            *reinterpret_cast<float*>(regs.ebp + 0x1C) += Pitch;
        }
    }

    inline void Install()
    {
        WatchNeoNumber("MAIN.FOVFactor", Factor, 0.5f, 2.0f);
        auto lens = hook::pattern("D9 05 ? ? ? ? 8B 44 24 08 D8 64 24 04 8B 4C 24 04 89 88 88 00 00 00");
        LensHook = safetyhook::create_inline(lens.get_first(), Lens, SafetyHookInline::StartDisabled);
        (void)LensHook.enable();

        auto frame = hook::pattern("55 8B EC 83 E4 F8 81 EC E0 00 00 00 A1 ? ? ? ? 53 55 56");
        Mouse::FrameHook = safetyhook::create_mid(frame.get_first(), Mouse::Frame);

        auto targets = hook::pattern("6B C9 3A 03 CD 8B 04 8D ? ? ? ? 85 C0 7E 28");
        Mouse::BindingTargets.SetAddress(*targets.get_first<int*>(8));
        auto binding = hook::pattern("85 C0 0F 8D ? ? ? ? 83 C0 04 83 F8 03 0F 87");
        const auto code = reinterpret_cast<uintptr_t>(binding.get_first(8));
        Mouse::NextBinding = code + *reinterpret_cast<int32_t*>(code - 4);
        auto button = hook::pattern("C7 05 ? ? ? ? 00 00 00 00 C7 84 86 E0 00 00 00 FF 00 00 00");
        Mouse::ControllerFrames.SetAddress(*button.get_first<int*>(2));
        Mouse::BindingHook = safetyhook::create_mid(code, Mouse::Binding);

        auto player = hook::pattern("69 C0 34 01 00 00 51 8B 0C AD ? ? ? ? 52 6A 00 05");
        Mouse::PlayerCommand = *player.get_first<uintptr_t>(18);
        auto command = hook::pattern("3B D7 74 3F 8B 8A 44 01 00 00 3B CF 74 35");
        Mouse::CommandHook = safetyhook::create_mid(command.get_first(), Mouse::Command);
    }
}
