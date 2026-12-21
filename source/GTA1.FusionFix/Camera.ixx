module;

#include <stdafx.h>
#include "DebugOverlay.hpp"
#include <atomic>
#include <charconv>
#include "FixSettings.hpp"

export module Camera;

import ComVars;
import Timing;
import Log;

// GTA3-style overhead camera for GTA1. The game computes, per player, a camera
// position (with a dead zone and speed look-ahead), a height and a focal length.
// This keeps the view locked to the followed object, smooths the game's offset
// and height in real time, and can raise the camera for a wider view.
export namespace GTA1Camera
{
    std::array<SafetyHookMid, 2> UpdateHooks;
    int* (__cdecl* Control)(int) = nullptr;   // per-player camera control record
    bool Enabled = true;
    double FollowSeconds = 0.25, HeightSeconds = 0.35;
    double Zoom = 1.0;                       // multiplier for the visible area
    struct State { double offset[2]{}, velocity[2]{}, height = 0, heightVelocity = 0, time = 0; };
    std::array<State, 4> Players{};
    // Where a hook site has its values: the player in a register, x and y in
    // stack slots, the height in a register or (London) a stack slot.
    enum Register { Ebx, Esi, Edi };
    struct Site { Register player = Ebx; int x = 0x20, y = 0x1C; Register heightRegister = Esi; int heightSlot = -1; };
    std::array<Site, 2> Sites{};
    uint32_t& Value(SafetyHookContext& context, Register r)
    {
        return r == Ebx ? context.ebx : r == Esi ? context.esi : context.edi;
    }

    void Spring(double& value, double& velocity, double goal, double time, double elapsed)
    {
        if (time <= 0.0) { value = goal; velocity = 0; return; }
        double omega = 2.0 / time, offset = value - goal;
        double change = (velocity + omega * offset) * elapsed, decay = std::exp(-omega * elapsed);
        velocity = (velocity - omega * change) * decay;
        value = goal + (offset + change) * decay;
    }

    std::atomic_bool settingsPending{ true };

    void RefreshSettings()
    {
        if (!settingsPending.exchange(false))
            return;
        const auto number = [](const char* id, double fallback)
        {
            const auto text = FixSettings().Get(id);
            double value{};
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
            return parsed.ec == std::errc{} && std::isfinite(value) ? value : fallback;
        };
        Enabled = number("CAMERA.SmoothFollow", 1.0) != 0.0;
        FollowSeconds = std::clamp(number("CAMERA.FollowTime", 0.25), 0.0, 2.0);
        HeightSeconds = std::clamp(number("CAMERA.HeightTime", 0.35), 0.0, 3.0);
        Zoom = std::clamp(number("MAIN.FOVFactor", 1.0), 0.5, 2.0);
    }

    void Update(SafetyHookContext& context, const Site& site)
    {
        RefreshSettings();
        const int player = int(Value(context, site.player));
#ifndef ASI_OVERLAY
        if (!Enabled && Zoom == 1.0) { if (player >= 0 && player < int(Players.size())) Players[player].time = 0; return; }
#endif
        if (player < 0 || player >= int(Players.size()) || !Control) return;
        auto control = Control(player);
        if (!control) return;
        auto& state = Players[player];
        auto y = reinterpret_cast<int*>(context.esp + site.y);
        auto x = reinterpret_cast<int*>(context.esp + site.x);
        // Height and focal length: the visible half-width is
        // 160 * (height + 384) / focal world units.
        auto heightSlot = site.heightSlot >= 0 ? reinterpret_cast<int*>(context.esp + site.heightSlot) : nullptr;
        int height = heightSlot ? *heightSlot : int(Value(context, site.heightRegister));
        // Full zoom at walking height, none at the game's top speed height:
        // the game already raises the camera with vehicle speed.
        double distance = height + 384.0, taper = std::clamp((1100.0 - distance) / (1100.0 - 462.0), 0.0, 1.0);
        double goalHeight = distance * (1.0 + (Zoom - 1.0) * taper) - 384.0;
        double goal[2] = { double(*x - control[4]), double(*y - control[5]) };
        const double now = GTA1Timing::Clock();
        double elapsed = Enabled && state.time ? now - state.time : 0.0;
        state.time = Enabled ? now : 0;
        // Snap without Smooth Follow, on level changes, teleports and long pauses.
        if (elapsed <= 0.0 || elapsed > 0.5 || std::hypot(goal[0] - state.offset[0], goal[1] - state.offset[1]) > 1024.0)
        {
            state.offset[0] = goal[0]; state.offset[1] = goal[1]; state.height = goalHeight;
            state.velocity[0] = state.velocity[1] = state.heightVelocity = 0;
        }
        else
        {
            for (int i = 0; i < 2; ++i) Spring(state.offset[i], state.velocity[i], goal[i], FollowSeconds, elapsed);
            Spring(state.height, state.heightVelocity, goalHeight, goalHeight > state.height ? HeightSeconds * 0.5 : HeightSeconds, elapsed);
        }
        *x = control[4] + int(std::lround(state.offset[0]));
        *y = control[5] + int(std::lround(state.offset[1]));
        int result = std::max(16, int(std::lround(state.height)));
#ifdef ASI_OVERLAY
        if (player == nLocalPlayer && Available()) GTA1Debug::View(*x, *y, result, now);
#endif
        if (heightSlot) *heightSlot = result;
        else Value(context, site.heightRegister) = uint32_t(result);
    }
    void UpdateFirst(SafetyHookContext& context) { Update(context, Sites[0]); }
    void UpdateSecond(SafetyHookContext& context) { Update(context, Sites[1]); }

    // The game keeps per player a world rectangle of what the screen shows:
    // traffic and pedestrians are generated just outside it and dropped once
    // they leave it. It is built from the 320-pixel-wide 4:3 view (half-width
    // 160 * (height + 384) / focal, half-height 0.75 of that), so on a wider
    // screen people and cars appeared and vanished inside the picture's sides.
    // Fit it to the picture (its diagonal while the view is turned), and walk
    // the longer ring with more pedestrian tries per tick, keeping the original
    // density.
    std::array<SafetyHookMid, 2> BoundsHooks;
    SafetyHookMid SpawnStartHook, SpawnNextHook;
    double SpawnScale = 1.0, SpawnCarry = 0.0;
    int SpawnTries = 2, SpawnDone = 0;
    constexpr int SpawnMargin = 96; // generated 64 + 16..48 units outside the rectangle

    // Rectangle: left, right, top, bottom; camera: x at +0x1C, y at +0x20. Returns the new half-height.
    int FitBounds(int* rect, const char* camera, int halfWidth)
    {
        int halfHeight = 3 * halfWidth / 4;
        int width = nDisplayWidth, height = nDisplayHeight;
        if (halfWidth <= 0 || width <= 0 || height <= 0) return halfHeight;
        double wide = double(halfWidth) * (double(width) / height) / (4.0 / 3.0), tall = halfHeight;
        if (GTA1Rotation::Active) wide = tall = std::hypot(wide, tall);
        int x = *reinterpret_cast<const int*>(camera + 0x1C), y = *reinterpret_cast<const int*>(camera + 0x20);
        int newWidth = int(std::lround(wide)), newHeight = int(std::lround(tall));
        rect[0] = std::max(0, x - newWidth); rect[1] = std::max(0, x + newWidth);
        rect[2] = std::max(0, y - newHeight); rect[3] = std::max(0, y + newHeight);
        SpawnScale = (wide + tall + 2.0 * SpawnMargin) / (double(halfWidth) + halfHeight + 2.0 * SpawnMargin);
        return newHeight;
    }

    void Install()
    {
        for (auto id : { "CAMERA.SmoothFollow", "CAMERA.FollowTime", "CAMERA.HeightTime", "MAIN.FOVFactor" })
            FixSettings().OnChange(id, [] { settingsPending.store(true); });
        RefreshSettings();
        // After the native camera constraints, before projection and visibility bounds.
        // Classics and Retail inline this in two camera functions, London calls it.
        using GTA1Build::Kind;
        auto update = GTA1Build::Find("8B 54 24 1C 8B C8 8B 44 24 20 53 89 51 20 8B 51 08 0F AF D7 89 41 1C B8 67 66 66 66",
            "E8 ? ? ? ? 8B 54 24 ? 83 C4 04 89 50 1C 8B C8 8B 44 24 ? 56 89 41 20 89 79 18 BF 40 01 00 00 89 59 28",
            "56 52 8B 54 24 18 50 51 52 E8 ? ? ? ? 8B 44 24 2C 8B 4C 24 1C 8B 54 24 20 83 C4 14");
        auto control = GTA1Build::Find("53 E8 ? ? ? ? 0F BE C0 53 8D 04 C0 8D 2C 85 ? ? ? ? E8",
            "56 E8 ? ? ? ? 0F BE E8 C1 E5 02 83 C4 04 56 E8", "56 57 8B 7C 24 1C 57 E8 ? ? ? ? 83 C4 04 8B F0 57 E8");
        const size_t sites = GTA1Build::Current == Kind::London ? 1 : 2;

        Control = reinterpret_cast<decltype(Control)>(injector::GetBranchDestination(control.get_first(GTA1Build::Off(20, 16, 7))).get<void>());
        update.get(sites - 1).get<void>();
        const int at = GTA1Build::Off(0, 5, 14);
        for (size_t i = 0; i < update.size(); ++i)
        {
            auto match = update.get(i).get<uint8_t>();
            auto& site = Sites[i];
            if (GTA1Build::Current == Kind::Retail)
                site = { Esi, match[8], match[20] + 4, Edi, -1 };       // the stack slots differ between the two sites
            else if (GTA1Build::Current == Kind::London)
                site = { Esi, 0x24, 0x20, Esi, 0x1C };
            UpdateHooks[i] = safetyhook::create_mid(match + at, i == 0 ? UpdateFirst : UpdateSecond);
        }
        // The view bounds and the pedestrian generator, in the builds this was measured in.
        if (GTA1Build::Current == Kind::Classics)
        {
            auto looped = hook::pattern("8B 46 18 05 80 01 00 00 83 C4 14 8D 04 80 C1 E0 05 99 F7 7E 28 8B C8");
            auto single = hook::pattern("8B 46 18 05 80 01 00 00 83 C4 08 8D 04 80 C1 E0 05 99 F7 7E 28 8B F8");
            auto spawn = hook::pattern("66 81 3D ? ? ? ? C8 00 7D ? 32 DB 6A FF E8 ? ? ? ? A0 ? ? ? ? 83 C4 04 3C 01 74 ? FE C3 80 FB 02 7C");
            // All four sides stored: rectangle in edi, camera in esi, half-width in ecx.
            BoundsHooks[0] = safetyhook::create_mid(looped.get_first(0x5F), [](SafetyHookContext& context)
            {
                FitBounds(reinterpret_cast<int*>(context.edi), reinterpret_cast<const char*>(context.esi), int(context.ecx));
            });
            // Before the bottom: rectangle in ecx, camera in esi, half-width in edi, half-height in eax.
            BoundsHooks[1] = safetyhook::create_mid(single.get_first(0x56), [](SafetyHookContext& context)
            {
                context.eax = uint32_t(FitBounds(reinterpret_cast<int*>(context.ecx), reinterpret_cast<const char*>(context.esi), int(context.edi)));
            });
            // Two tries per tick natively.
            SpawnStartHook = safetyhook::create_mid(spawn.get_first(), [](SafetyHookContext&)
            {
                SpawnCarry += 2.0 * SpawnScale;
                SpawnTries = std::max(1, int(SpawnCarry));
                SpawnCarry = std::clamp(SpawnCarry - SpawnTries, 0.0, 1.0);
                SpawnDone = 0;
            });
            SpawnNextHook = safetyhook::create_mid(spawn.get_first(32), [](SafetyHookContext& context)
            {
                // The loop goes on while bl + 1 < 2.
                context.ebx = (context.ebx & ~0xFFu) | (++SpawnDone < SpawnTries ? 0u : 1u);
            });
        }
        Log::Write("GTA1 smooth overhead camera installed.");
    }
}
