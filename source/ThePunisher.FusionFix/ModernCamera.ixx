module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/PadInput.hpp"
#ifdef ASI_OVERLAY
#include "overlay/DebugPage.hpp"
#endif
#include <numbers>

export module ModernCamera;

import ComVars;
import Cutscene;

// Modern Camera: the view turns freely around the player, who faces the direction he walks in and keeps his heading
// while he stands. The game already keeps the player's body and the view apart (it turns him while he runs), so only
// the angle between the two changes here: position, walls, zoom and scripted views stay the game's own. As soon as he
// aims, shoots, throws, dives, grabs or is moved by a script, the game's angle counts and he faces the crosshair.
//
// The game measures the mouse in counts per frame but turns the view by a speed: the counts are converted, so the same
// movement turns the view by the same angle at every frame rate. This applies with the option off too.
export namespace ModernCamera
{
    constexpr float pi = std::numbers::pi_v<float>;
    constexpr float MouseFrame = 1.0f / 60.0f;      // the frame time the mouse sensitivity was made for
    constexpr float LongestFrame = 1.0f / 30.0f;    // the longest step the game turns the view by
    constexpr float RestAfterShot = 0.5f;           // seconds he keeps facing the crosshair after the game's own half second
    constexpr float SideTurn = 1.3f;                // radians per second when walking to the side
    constexpr float LookYaw = 3.4f, LookPitch = 2.0f;   // radians per second with the right stick held, at the
    constexpr float DefaultYaw = 0.15f, DefaultPitch = 0.1f;    // game's own sensitivity

    // Player: state of the controls
    constexpr size_t PlayerCrouched = 496, PlayerRunning = 498, PlayerSlaughter = 499, PlayerCamera = 512,
        PlayerFlags = 40, PlayerTurnAround = 5536, PlayerArmed = 5608, PlayerInterrogation = 5632, PlayerState = 5764;
    // Entity: the player's body in the world
    constexpr size_t EntityBody = 40, EntityPlayer = 612, EntityInfo = 608, EntityMovement = 644, EntityLook = 656,
        EntityMove = 668, EntityYawStep = 688, EntityPitch = 712, EntityYaw = 716, EntityWantedOffset = 860, EntityOffset = 864, EntityFlags = 492,
        EntityHeading = 1920, EntityTime = 2120, EntityHeld = 2168, EntityAction = 2808;
    constexpr size_t InfoTurnSpeed = 664;
    constexpr size_t CameraMode = 572, CameraFlags = 752, CameraFullDistance = 720, CameraDistance = 760;
    constexpr int ThirdPerson = 1;
    constexpr int HoldingShield = 3;    // someone held, not interrogated
    constexpr uint32_t FineAim = 0x400, NoMove = 0x4000000, Diving = 0x180000;
    constexpr uint32_t Kicking = 0x200;
    // Picking up, throwing, putting a weapon away, and kicking a door
    constexpr uint32_t Busy = 0x2000000 | 0x4000000 | 0x8000000 | Kicking;

    template <class T>
    T& Field(uintptr_t base, size_t offset)
    {
        return *reinterpret_cast<T*>(base + offset);
    }

    GameRef<uintptr_t> PlayerObject;
    GameRef<float> Elapsed;     // this frame in real time, which the player moves by in slow motion too
    bool(__cdecl* OnMountedGun)(uintptr_t entity) = nullptr;
    SafetyHookInline OrientationHook, TwistHook;
    SafetyHookMid LookHook, MoveHook, DiveHook, DoorHook;
    injector::hook_back<char(__cdecl*)(uintptr_t, float*, char, float*)> TurnTo;

    std::atomic_bool Enabled{ false };
    // The sticks are read here instead of being turned into keys and mouse movement
    std::atomic_bool Sticks{ false };
    // The controller was used last
    std::atomic_bool PadUsed{ false };
    XINPUT_GAMEPAD Pad{};

    float RawX = 0.0f, RawZ = 0.0f;     // this frame's movement input
    bool Looking = false;               // the player turns the view this frame
    float Rest = 0.0f;                  // seconds since the game last held him to the crosshair
    float Follow = 0.0f;                // speed the view turns after him at, radians per second
    bool FreeNow = false;

    float Wrap(float angle)
    {
        return std::remainder(angle, 2.0f * pi);
    }

    float Approach(float speed, float time)
    {
        return 1.0f - std::exp(-speed * time);
    }

    float FrameTime(uintptr_t entity)
    {
        return std::clamp(Field<float>(entity, EntityTime), 0.0f, LongestFrame);
    }

    // The game leaves the player's facing to us
    bool Free(uintptr_t entity)
    {
        const auto player = Field<uintptr_t>(entity, EntityPlayer);
        if (!Enabled.load(std::memory_order_relaxed) || !player)
            return false;
        const auto camera = Field<uintptr_t>(player, PlayerCamera);
        const int ground = Field<int>(Field<uintptr_t>(entity, EntityMovement), 4);
        return Field<int>(camera, CameraMode) == ThirdPerson && !(Field<uint32_t>(camera, CameraFlags) & FineAim) &&
            Field<int>(player, PlayerState) == 0 && !Field<uint8_t>(player, PlayerSlaughter) && Field<uint8_t>(player, PlayerArmed) &&
            Field<int>(player, PlayerInterrogation) == -1 && Field<float>(player, PlayerTurnAround) <= 0.0f &&
            !(Field<uint32_t>(player, PlayerFlags) & Busy) && Field<int>(entity, EntityHeld) == -1 &&
            !(Field<uint32_t>(entity, EntityAction) & Diving) && (ground == 1 || ground == 3) && !OnMountedGun(entity) &&
            !(Cutscene::Active && Cutscene::Active());
    }

    // Direction of the stick beyond the dead zone, 0 to 1 with a softer start
    std::pair<float, float> Stick(SHORT x, SHORT y, float deadzone, float exponent)
    {
        const float length = std::hypot(float(x), float(y)) / 32767.0f;
        if (length <= deadzone)
            return { 0.0f, 0.0f };
        const float amount = std::pow(std::min((length - deadzone) / (0.95f - deadzone), 1.0f), exponent);
        return { x / 32767.0f / length * amount, y / 32767.0f / length * amount };
    }

    // Before the game uses the movement and look input of the frame
    void Input(uintptr_t player, float& mouseX, float& mouseY, float& moveX, float& moveBack)
    {
        const auto entity = PlayerObject.get();
        Looking = mouseX != 0.0f || mouseY != 0.0f;
        // The entity still holds the time of the frame before
        const float time = std::clamp(Elapsed.get(), 0.0f, LongestFrame);
        if (Looking && time > 0.0f)
        {
            mouseX *= MouseFrame / time;
            mouseY *= MouseFrame / time;
        }
        if (!Sticks.load(std::memory_order_relaxed))
            return;
        const auto [walkX, walkY] = Stick(Pad.sThumbLX, Pad.sThumbLY, 0.24f, 1.0f);
        if (walkX != 0.0f || walkY != 0.0f)
        {
            moveX = walkX;
            moveBack = -walkY;
        }
        const auto [lookX, lookY] = Stick(Pad.sThumbRX, Pad.sThumbRY, 0.22f, 1.6f);
        if (lookX != 0.0f || lookY != 0.0f)
        {
            Looking = true;
            const float speed = Field<float>(Field<uintptr_t>(entity, EntityInfo), InfoTurnSpeed);
            mouseX += lookX * LookYaw / (speed * DefaultYaw);
            mouseY -= lookY * LookPitch / (speed * DefaultPitch);
        }
    }

    char __cdecl Orientation(uintptr_t entity)
    {
        const auto player = Field<uintptr_t>(entity, EntityPlayer);
        if (!Enabled.load(std::memory_order_relaxed) || !player || entity != PlayerObject)
            return OrientationHook.ccall<char>(entity);

        const float time = FrameTime(entity);
        const bool allowed = Free(entity);
        // After a kick he keeps facing the door
        if (allowed)
            Rest += time;
        else if (!(Field<uint32_t>(player, PlayerFlags) & Kicking))
            Rest = 0.0f;
        FreeNow = allowed && Rest >= RestAfterShot;
        if (!FreeNow)
        {
            Follow = 0.0f;
            return OrientationHook.ccall<char>(entity);
        }

        const auto body = &Field<float>(entity, EntityBody);
        const auto move = &Field<float>(entity, EntityMove);
        auto& step = Field<float>(entity, EntityYawStep);
        const float ownStep = step;
        const float tilt = std::hypot(move[0], move[2]);
        const bool moving = tilt > 0.1f;

        // Walking to the side turns the view after him, so a circle can be walked with one stick
        const bool follows = moving && !Looking && PadUsed.load(std::memory_order_relaxed);
        const float wanted = follows ? SideTurn * std::min(tilt, 1.0f) * move[0] / tilt : 0.0f;
        Follow = follows ? std::lerp(Follow, wanted, Approach(6.0f, time)) : 0.0f;
        step += Follow * time;

        const float turn = time * Field<float>(entity, EntityLook + 4) * Field<float>(Field<uintptr_t>(entity, EntityInfo), InfoTurnSpeed) + step;
        // His heading in the world stays while the view turns
        auto& offset = Field<float>(entity, EntityOffset);
        offset = Wrap(std::atan2(body[6], body[8]) - Field<float>(entity, EntityYaw) - turn);
        Field<float>(entity, EntityWantedOffset) = moving ? std::atan2(move[0], move[2]) : offset;
        const auto result = OrientationHook.ccall<char>(entity);
        step = ownStep;
        Field<float>(entity, EntityHeading) = std::atan2(body[6], body[8]);
        return result;
    }

    // The upper body leans to the view and the feet follow it, except where the game shows the body as it is
    void __cdecl Twist(uintptr_t entity, uint8_t* looks, uint8_t* follows, uint8_t* third)
    {
        TwistHook.ccall<void>(entity, looks, follows, third);
        if (FreeNow && entity == PlayerObject)
            *follows = 0;
    }

    // A door to kick turns the player to it; the view stays where it is
    char __cdecl TurnToDoor(uintptr_t entity, float* direction, char view, float* rest)
    {
        if (Enabled.load(std::memory_order_relaxed) && Field<int>(entity, EntityHeld) == -1)
            view = 0;
        return TurnTo.fun(entity, direction, view, rest);
    }

    // The controller's sticks belong to the camera, except in interrogations, which read the mouse and the keys themselves
    bool WantsSticks()
    {
        const auto entity = PlayerObject.get();
        if (!Enabled.load(std::memory_order_relaxed) || !entity)
            return false;
        const auto player = Field<uintptr_t>(entity, EntityPlayer);
        return player && Field<int>(player, PlayerInterrogation) == -1 &&
            (Field<int>(entity, EntityHeld) == -1 || Field<int>(player, PlayerState) == HoldingShield);
    }

#ifdef ASI_OVERLAY
    void AddDebugPage()
    {
        asi_overlay::Overlay::AddPage("Debug", "Modern Camera", [](asi_overlay::OverlayUI& ui)
        {
            const auto entity = PlayerObject.get();
            const auto player = entity ? Field<uintptr_t>(entity, EntityPlayer) : 0;
            if (!player)
                return ui.Value("Player", "None");
            const auto camera = Field<uintptr_t>(player, PlayerCamera);
            const auto degrees = [](float angle) { return std::format("{:.1f}°", angle * 180.0f / pi); };
            const auto body = &Field<float>(entity, EntityBody);
            ui.Value("Controlled by", Cutscene::Active() ? "Cutscene" : Field<int>(camera, CameraMode) != ThirdPerson ? "Game or script" : FreeNow ? "Modern Camera" : "Game");
            ui.Value("View direction", degrees(Wrap(Field<float>(entity, EntityYaw))));
            ui.Value("View height", degrees(-Field<float>(entity, EntityPitch)));
            ui.Value("Player direction", degrees(std::atan2(body[6], body[8])));
            ui.Value("Turning after the player", degrees(Follow) + " per second");
            ui.Value("Distance", std::format("{:.2f} m", Field<float>(camera, CameraFullDistance)));
            ui.Value("Distance after walls", std::format("{:.2f} m", Field<float>(camera, CameraDistance)));
            ui.Value("Sticks", Sticks.load(std::memory_order_relaxed) ? "Camera" : "Keys and mouse");
        });
    }
#endif

    void Init()
    {
        auto object = hook::pattern("8B 44 24 04 3D 19 FC FF FF 75 06 A1");
        PlayerObject.SetAddress(*object.get_first<uintptr_t*>(12));

        auto mounted = hook::pattern("8B 44 24 04 85 C0 74 16 8B 40 4C 50 E8 ? ? ? ? 83 C4 04 85 C0 74 06 B8 01 00 00 00 C3 33 C0 C3");
        OnMountedGun = mounted.get_first<bool __cdecl(uintptr_t)>();
        auto elapsed = hook::pattern("D9 15 ? ? ? ? A1 ? ? ? ? D8 35 ? ? ? ? 8B 0D ? ? ? ? 51 40 A3");
        Elapsed.SetAddress(*elapsed.get_first<float*>(2));

        // Movement and mouse counts of the frame are on the stack, the player's bindings in esi
        auto look = hook::pattern("8B 46 0C 48 74 5B 48 74 3B 48 75 77");
        LookHook = safetyhook::create_mid(look.get_first(), [](SafetyHookContext& regs)
        {
            auto stack = reinterpret_cast<float*>(regs.esp);
            Input(regs.esi - 548, stack[6], stack[7], stack[4], stack[5]);
        });
        // The game keeps one direction of a slow walk; a turned player walks in all of them
        auto move = hook::pattern("8B 44 24 48 83 C0 0C 50 57 E8 ? ? ? ? 83 C4 08 8B 46 08");
        MoveHook = safetyhook::create_mid(move.get_first(), [](SafetyHookContext& regs)
        {
            if (!FreeNow)
                return;
            const auto stack = reinterpret_cast<float*>(regs.esp);
            const auto controls = *reinterpret_cast<float**>(regs.esp + 0x48);
            const float x = stack[4], z = -stack[5];
            if (controls[3] != 0.0f && x != 0.0f)
                controls[5] = z * controls[3] / x;
            else if (controls[5] != 0.0f && z != 0.0f)
                controls[3] = x * controls[5] / z;
        });
        auto orientation = hook::pattern("83 EC 08 53 55 56 57 8B 7C 24 1C D9 87 48 08 00 00 D8 15");
        OrientationHook = safetyhook::create_inline(orientation.get_first(), Orientation);
        auto twist = hook::pattern("53 56 8B 74 24 0C 8A 86 00 0B 00 00 84 C0 57 79 13");
        TwistHook = safetyhook::create_inline(twist.get_first(), Twist);
        // A dive goes in a direction of the view: he faces it first, as the game does it for a running player
        auto dive = hook::pattern("6A 10 6A 03 56 E8 ? ? ? ? 83 C4 0C 84 C0 0F 85 EB 00 00 00 8B 86 64 02 00 00");
        DiveHook = safetyhook::create_mid(dive.get_first(), [](SafetyHookContext& regs)
        {
            if (FreeNow && regs.esi == PlayerObject)
            {
                Field<float>(regs.esi, EntityOffset) = 0.0f;
                Field<float>(regs.esi, EntityWantedOffset) = 0.0f;
            }
        });
        // The game offers a door to kick only while the view is on it, everything else to use from any view.
        // The player still has to face the door
        auto usable = hook::pattern("25 01 FF FF FF 50 51 8D 45 1C 8D 7C 24 28 55 E8");
        DoorHook = safetyhook::create_mid(usable.get_first(), [](SafetyHookContext& regs)
        {
            if (Enabled.load(std::memory_order_relaxed))
                regs.eax |= 1;
        });
        auto door = hook::pattern("6A 00 6A 01 8D 54 24 44 52 55 E8 ? ? ? ?");
        TurnTo.fun = injector::MakeCALL(door.get_first(10), TurnToDoor, true).get();

        ObservePunisherSetting("MAIN.ModernCamera", []()
        {
            Enabled.store(FixSettings().Get("MAIN.ModernCamera") != "0", std::memory_order_relaxed);
        });
#ifdef ASI_OVERLAY
        AddDebugPage();
#endif
    }
}
