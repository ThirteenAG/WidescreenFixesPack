module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Controls;

import AimWalk;
import GroundMoves;

// MAIN.ModernControls (live): a free over-the-shoulder camera and movement relative to it, for the local players.
//
// - Camera: the gameplay camera already orbits the character by its look offsets (QFPS +0x1D0 vertical pose blend,
//   +0x1D4 yaw around the character) for the game's own short look-around. Here the look-around is replaced: the
//   right stick or the mouse turn a camera yaw kept in the character's parent space, and the look yaw is that minus
//   the character's facing every frame. The rig, its wall handling and the controller's smoothing stay the game's.
//   While running, steering with the left stick or movement keys turns the camera and the character together unless
//   the player is looking around, so a run is seen from behind. With a controller, walking to a side turns the view
//   along, as in Resident Evil 6. Aiming, looking at the partner and scripted cameras keep the game's own behaviour.
// - Movement: the character's command builder gets the stick straight ahead while the character is steered toward
//   the stick's direction seen from the camera, so walking, running, stopping and their animations stay the game's.
// - Aiming turns the character to the camera first. Pull back to turn, then tap A (keyboard: run) to bring the
//   camera behind. Holding run first or pressing both together walks backwards. The quick turn key keeps the
//   game's own turn animation.
// - Aiming with the stick held to a side or back and A (keyboard: quick turn key) dodges with the game's avoid
//   actions (the QTE dodges).
// - MAIN.RE6Movement (GroundMoves): the dodges are its dives, A without the stick crouches (X reloads in the aim
//   then), and the aim pressed with the run button held slides. The keyboard has the keys of Resident Evil 6 for the
//   dodges as well, as far as the player's own key settings leave them free, and its walk key to crawl.
// - Reload with one button outside the aim (pad: X when no X prompt is up; keyboard: the game's reload key already).
// - The legs walk while aiming, using the knife, reloading or switching weapons (AimWalk).
// In online co-op the game sends action changes and the position/facing heartbeats by itself, so the partner sees the
// result; the camera is local.
//
// MAIN.AimMouseSensitivity (live): the mouse speed of the aim (guns, knife and scopes) for keyboard/mouse players,
// with or without the modern controls.
//
// MAIN.KeyboardTurning (live): the game's mouse control Type A without sidesteps. Type A turns the character with the
// mouse and sidesteps with the left/right keys, Type B turns with those keys and leaves the mouse out. With the setting
// the keys of Type A turn at Type B's speeds and the mouse keeps turning.

namespace
{
    constexpr float Pi = 3.14159265f;
    constexpr float DegToRad = Pi / 180.0f;

    // Character (uPlayer) fields
    constexpr uint32_t ChQuat = 0x40;
    constexpr uint32_t ChActionId = 0x10E0;
    constexpr uint32_t ChStateFlags = 0x2D8C;
    constexpr uint32_t ChSlot = 0x2D9C;
    constexpr uint32_t ChNetControl = 0x2DA8; // 0 local, 1 AI, 2 network partner

    // Command builder (cPadEx, controller + 0x220) and its PlayerPad (+0x4E8)
    constexpr uint32_t PadExPlayerPad = 0x4E8;
    constexpr uint32_t CmdWalkLeft = 0x07;
    constexpr uint32_t CmdWalkRight = 0x08;
    constexpr uint32_t CmdTurnLeft = 0x0B;
    constexpr uint32_t CmdTurnRight = 0x0C;
    constexpr uint32_t CmdTurn180 = 0x0D;
    constexpr uint32_t CmdMoveTurn = 0x444;  // degrees to the side the character steers while moving, 45 = full speed
    constexpr uint32_t CmdSidestep = 0x4CE;  // the player's control type moves sideways
    constexpr uint32_t CmdReload = 0x23;
    constexpr uint32_t PadIndex = 0x10;
    constexpr uint32_t PadOn = 0x34;
    constexpr uint32_t PadTrg = 0x3C;
    constexpr uint32_t PadRAngle = 0x1D0;
    constexpr uint32_t PadRMag = 0x1D8;
    constexpr uint32_t PadMouseTurnX = 0x200;
    constexpr uint32_t PadMouseTurnY = 0x204;
    constexpr uint32_t PadMouseX = 0x20C;
    constexpr uint32_t PadMouseY = 0x210;

    // Canonical buttons in the PlayerPad (the game's layout after the control type remap)
    constexpr uint32_t BtnReady = 0x800;
    constexpr uint32_t BtnKnife = 0x400;
    constexpr uint32_t BtnRun = 0x4000;
    constexpr uint32_t BtnRightStickDirs = 0xF00000;

    // Raw MT pad bits (sPad)
    constexpr uint32_t RawA = 0x4000;
    constexpr uint32_t RawX = 0x8000;

    // The keyboard's own dodge keys, by the game's numbers of the keys
    struct DodgeKey
    {
        int key;
        GroundMoves::Dodge dodge;
    };
    constexpr DodgeKey DodgeKeys[] =
    {
        { 58, GroundMoves::Dodge::Left },    // Z
        { 35, GroundMoves::Dodge::Right },   // C
        { 56, GroundMoves::Dodge::Back },    // X
        { 26, GroundMoves::Dodge::Forward }, // 3
        { 25, GroundMoves::Dodge::Crouch }   // 2
    };
    constexpr int KeySpace = 12;             // the quick turn key's part in the aim
    constexpr int KeyWalk = 7;               // left Ctrl: crawls on the ground
    constexpr int BoundActions = 0x28;       // actions with a key in the game's settings

    // QFPS camera (uCameraQFPS)
    constexpr uint32_t CamAimRig = 0x1B1;
    constexpr uint32_t CamLookMode = 0x1B2;
    constexpr uint32_t CamLookAt = 0x1B3;
    constexpr uint32_t CamLookV = 0x1D0;
    constexpr uint32_t CamLookH = 0x1D4;

    constexpr float CameraYawSpeed = 3.0f;   // radians per second at full stick
    constexpr float CameraPitchSpeed = 1.6f; // pose blend per second (+1 looks up)
    // The mouse turns the free camera at the game's aiming speed (0.12 degrees across and 0.16 up and down per unit of
    // mouse motion on a screen 1280 wide): radians of yaw and vertical pose blend (28 degrees per unit at the middle)
    // per unit. The aim turns faster on wider screens, by the screen width / 1280, and the camera with it
    constexpr float MouseYawScale = 0.0021f;
    constexpr float MousePitchScale = 0.0057f;

    constexpr float StickAhead = 15.0f * DegToRad;
    constexpr float StickBack = 135.0f * DegToRad;
    constexpr float RunFollow = 90.0f * DegToRad; // per second: the camera comes behind a run that began to a side
    constexpr float WalkTurnSpeed = 1.3f;         // radians per second: the view turns along with a walk to the side
    constexpr float WalkTurnResponse = 6.0f;      // how quickly the view gets to that speed
    constexpr double RunStop = 0.25;              // seconds a run takes to stop before the walk backwards

    // Actions
    constexpr uint32_t ActWalk = 0x02;
    constexpr uint32_t ActWalkRight = 0x04;
    constexpr uint32_t ActRun = 0x05;
    constexpr uint32_t ActTurn180 = 0x09;
    constexpr uint32_t ActKnifeBegin = 0x22; // the knife's actions are the last ones of the aim

    GameRef<uintptr_t> SPad;
    GameRef<uintptr_t> Screen;        // +0x50 width
    GameRef<uintptr_t> Session;
    GameRef<uintptr_t> PlayerManager; // player manager: the four player characters at +0x24
    GameRef<uintptr_t> ActionButtons; // context prompts: a manager per player at +0x40 (0x2D0 each)
    using AvoidFn = void(__cdecl*)(int, int, int, int);
    AvoidFn AvoidFront = nullptr, AvoidBack = nullptr, AvoidLeft = nullptr, AvoidRight = nullptr;
    using KeyFn = bool(__stdcall*)(int action, int player);
    KeyFn KeyHeld = nullptr;
    KeyFn KeyPressed = nullptr;
    using KeyHitFn = bool(__fastcall*)(uintptr_t pad, void* edx, int key);
    KeyHitFn KeyHit = nullptr;        // a key itself, pressed this frame
    KeyHitFn KeyDown = nullptr;       // and held
    using BoundKeyFn = int(__fastcall*)(uintptr_t save, void* edx, int action);
    BoundKeyFn BoundKey = nullptr;    // the key of an action in the player's settings
    GameRef<uintptr_t> SaveData;      // a record of options per save slot, the slot at +0x20

    struct LocalPlayer
    {
        uintptr_t character = 0;
        uintptr_t camera = 0;     // the gameplay camera that follows the character
        float cameraYaw = 0.0f;   // world yaw the camera looks along, in the character's parent space
        float cameraPitch = 0.0f; // the rig's vertical pose blend, -1..1
        bool cameraValid = false;
        float inputYaw = 0.0f;    // camera input since the camera last ran
        float inputPitch = 0.0f;
        float runYaw = 0.0f;
        float walkTurn = 0.0f;    // the speed the left stick asks the view to turn at, and the one it has
        float walkTurnRate = 0.0f;
        bool runAhead = false;    // the run has turned to the stick: it steers together with the camera now
        bool turningBack = false; // the stick started a turn before the run button
        bool finishTurn = false;
        bool backwards = false;   // walks backwards with the run button held
        double lastRun = 0.0;
        double lastCamera = 0.0;
        double lastPad = 0.0;
        double lastSteer = 0.0;
        double swingStart = -1.0;
        float swingFrom = 0.0f, swingTo = 0.0f;
        uint32_t lastAction = 0xFFFFFFFF;
        bool aimHeld = false;
        uint32_t lastRaw = 0;
        bool slide = false;       // the aim was pressed with the run button held
        float viewShift[3] = {};
        bool directionLocked = false; // after a quick turn the held stick keeps its world direction
        float lockedYaw = 0.0f, lockedAngle = 0.0f;
        uint32_t steerAction = 0xFFFFFFFF;
        bool mouseView = false;
        double viewFrame = 0.0;
        float turnKeys = 0.0f;    // 1 left, -1 right
    };
    LocalPlayer Players[4];

    double Now()
    {
        static LARGE_INTEGER freq{};
        if (!freq.QuadPart)
            QueryPerformanceFrequency(&freq);
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return double(c.QuadPart) / double(freq.QuadPart);
    }

    float Wrap(float a)
    {
        return std::remainder(a, 2.0f * Pi);
    }

    template<typename T> T& Field(uintptr_t base, uint32_t offset) { return *reinterpret_cast<T*>(base + offset); }

    float GetYaw(uintptr_t ch)
    {
        auto q = reinterpret_cast<float*>(ch + ChQuat);
        return 2.0f * std::atan2(q[1], q[3]);
    }

    void SetYaw(uintptr_t ch, float yaw)
    {
        auto q = reinterpret_cast<float*>(ch + ChQuat);
        q[0] = 0.0f;
        q[1] = std::sin(yaw * 0.5f);
        q[2] = 0.0f;
        q[3] = std::cos(yaw * 0.5f);
    }

    bool Enabled()
    {
        static auto& modern = FixSettings().Int("MAIN.ModernControls");
        return modern != 0;
    }

    bool InLocomotion(uint32_t action)
    {
        return action <= 8; // wait, relax, walk, walk_l, walk_r, run, back, turn_l, turn_r
    }

    bool InAim(uint32_t action)
    {
        return (action >= 0x1B && action <= 0x27);
    }

    // Reloading and switching weapons outside the aim: the character moves, turns and runs, and the camera stays free
    bool MoveAction(uint32_t action)
    {
        return action == 0x1F || action == 0x20 || action == 0x21;
    }

    bool Walks(uint32_t action)
    {
        return (action >= ActWalk && action <= ActWalkRight) || MoveAction(action);
    }

    LocalPlayer* PlayerFor(uintptr_t ch)
    {
        auto players = PlayerManager.is_initialized() ? PlayerManager.get() : 0;
        if (!ch || !players)
            return nullptr;
        bool known = false;
        for (int i = 0; i < 4; i++)
            known |= Field<uintptr_t>(players, 0x24 + i * 4) == ch;
        if (!known || Field<uint32_t>(ch, ChNetControl) != 0)
            return nullptr;
        auto slot = Field<uint8_t>(ch, ChSlot);
        if (slot > 3)
            return nullptr;
        auto& p = Players[slot];
        if (p.character != ch)
        {
            p = LocalPlayer{};
            p.character = ch;
        }
        return &p;
    }

    bool KeyboardPlayer(uintptr_t ch)
    {
        uintptr_t spad = SPad;
        return spad && Field<uint8_t>(spad, 0x5F0) == 0 && Field<int32_t>(spad, 0x614) == Field<uint8_t>(ch, ChSlot);
    }

    uint32_t RawButtons(uintptr_t pad)
    {
        uintptr_t spad = SPad;
        auto index = Field<uint32_t>(pad, PadIndex);
        if (!spad || index > 3 || Field<uint8_t>(spad, 0x5DC))
            return 0;
        return Field<uint32_t>(spad, 0x190 + index * 0x2C0);
    }

    // The player's camera invert option
    int CameraInvert(uintptr_t ch)
    {
        auto session = Session.is_initialized() ? Session.get() : 0;
        auto options = session ? Field<uintptr_t>(session, 0x1042C) : 0;
        auto slot = Field<uint8_t>(ch, ChSlot);
        return options && slot < 4 ? Field<int32_t>(options, (61 * slot + 39) * 4) : 0;
    }

    // A context prompt (door, item, finisher...) that the given raw buttons answer is up for this player
    bool PromptUp(uintptr_t ch, uint32_t buttons)
    {
        uintptr_t prompts = ActionButtons;
        auto slot = Field<uint8_t>(ch, ChSlot);
        if (!prompts || slot > 3)
            return false;
        auto mgr = prompts + 0x40 + slot * 0x2D0;
        for (int i = 0; i < 2; i++)
        {
            auto s = mgr + 0x230 + i * 0x48;
            if (Field<uint8_t>(s, 4) && Field<uint8_t>(s, 5) && (Field<uint32_t>(s, 0x18) & buttons))
                return true;
        }
        return false;
    }

    bool RunHeld(uintptr_t pad, uintptr_t ch, bool keyboard)
    {
        return keyboard ? KeyHeld(4, Field<uint8_t>(ch, ChSlot)) : (Field<uint32_t>(pad, PadOn) & BtnRun) != 0;
    }

    // None of the game's actions has the key
    bool FreeKey(int key)
    {
        for (int action = 0; action < BoundActions; action++)
        {
            if (BoundKey(SaveData, nullptr, action) == key)
                return false;
        }
        return true;
    }

    bool FreeKeyHit(int key)
    {
        return KeyHit(SPad, nullptr, key) && FreeKey(key);
    }

    GroundMoves::Dodge PressedDodge()
    {
        for (auto& [key, dodge] : DodgeKeys)
        {
            if (FreeKeyHit(key))
                return dodge;
        }
        return GroundMoves::Dodge::None;
    }

    void SwingBehind(LocalPlayer& p, double now, float facing)
    {
        p.swingStart = now;
        p.swingFrom = p.cameraYaw;
        p.swingTo = facing;
    }

    // The game adds the look yaw to the character's facing when an aim begins: it has to fit a facing set just before
    void KeepLookYaw(LocalPlayer& p)
    {
        Field<float>(p.camera, CamLookH) = Wrap(p.cameraYaw - GetYaw(p.character));
    }

    // The character faces the camera's way when the aim begins
    void TurnToCamera(LocalPlayer& p)
    {
        if (!p.cameraValid)
            return;
        SetYaw(p.character, p.cameraYaw);
        KeepLookYaw(p);
    }

    // The aim's mouse speed grows with the screen width: the width / 1280
    float ScreenScale()
    {
        uintptr_t screen = Screen;
        const auto width = screen ? Field<int32_t>(screen, 0x50) : 0;
        return width > 0 ? float(width) / 1280.0f : 1.0f;
    }

    // After the pad update: aim mouse speed, camera input, aim start, quick turn and reload buttons
    void OnPadUpdated(uintptr_t padEx, uintptr_t ch)
    {
        static auto& aimSensitivity = FixSettings().Float("MAIN.AimMouseSensitivity");
        if (!Enabled() && aimSensitivity == 1.0f)
            return;
        auto p = PlayerFor(ch);
        if (!p)
            return;
        auto pad = padEx + PadExPlayerPad;
        auto action = Field<uint32_t>(ch, ChActionId);
        bool keyboard = KeyboardPlayer(ch);
        const bool ready = (Field<uint32_t>(pad, PadOn) & BtnReady) != 0 || (keyboard && KeyHeld(12, Field<uint8_t>(ch, ChSlot)));
        bool aimHeld = ready || (Field<uint32_t>(pad, PadOn) & BtnKnife) != 0;
        bool aiming = aimHeld || (InAim(action) && !MoveAction(action));

        // MAIN.AimMouseSensitivity (live): the mouse motion the aim reads this frame
        if (keyboard && aiming && aimSensitivity != 1.0f)
        {
            const float scale = std::clamp(aimSensitivity, 0.2f, 3.0f);
            Field<float>(pad, PadMouseX) *= scale;
            Field<float>(pad, PadMouseY) *= scale;
        }

        if (!Enabled())
            return;
        double now = Now();
        float dt = p->lastPad > 0.0 ? float(std::min(now - p->lastPad, 0.1)) : 0.0f;
        p->lastPad = now;

        // Camera input, with the game's camera invert option (1 vertical, 2 horizontal, 3 both)
        if (!aiming)
        {
            int invert = CameraInvert(ch);
            float signX = (invert & 2) ? -1.0f : 1.0f;
            float signY = (invert & 1) ? -1.0f : 1.0f;
            if (keyboard)
            {
                const float screen = ScreenScale();
                p->inputYaw -= Field<float>(pad, PadMouseX) * MouseYawScale * screen * signX;
                p->inputPitch -= Field<float>(pad, PadMouseY) * MousePitchScale * screen * signY;
            }
            else
            {
                float a = Field<float>(pad, PadRAngle) * DegToRad;
                float m = Field<float>(pad, PadRMag);
                p->inputYaw += std::sin(a) * m * CameraYawSpeed * dt * signX;
                p->inputPitch += std::cos(a) * m * CameraPitchSpeed * dt * signY;
            }
            Field<float>(pad, PadRAngle) = 0.0f;
            Field<float>(pad, PadRMag) = 0.0f;
            Field<uint32_t>(pad, PadOn) &= ~BtnRightStickDirs;
            Field<uint32_t>(pad, PadTrg) &= ~BtnRightStickDirs;
            Field<float>(pad, PadMouseTurnX) = 0.0f;
            Field<float>(pad, PadMouseTurnY) = 0.0f;
            Field<float>(pad, PadMouseX) = 0.0f;
            Field<float>(pad, PadMouseY) = 0.0f;
        }

        // MAIN.RE6Movement: the aim pressed with the run button held and a direction slides that way, and stays the held aim
        p->slide = ready && !p->aimHeld && InLocomotion(action) && RunHeld(pad, ch, keyboard) && GroundMoves::Available();
        if (aimHeld && !p->aimHeld && !p->slide && (InLocomotion(action) || action == 0x1D || action == 0x24 || action == ActTurn180))
            TurnToCamera(*p);
        p->aimHeld = aimHeld;

        // In the first part of a dive and on the way up only the aim and the run button stay held. The game takes the
        // others that are still down then for pressed: a trigger held through it shoots, and the run button would reload
        if (GroundMoves::Busy(ch))
        {
            Field<uint32_t>(pad, PadOn) &= BtnReady | BtnRun | (InAim(action) && action >= ActKnifeBegin ? BtnKnife : 0);
            Field<uint32_t>(pad, PadTrg) = 0;
        }
    }

    // Final stick values of the command builder: steer toward the stick's direction seen from the camera. The triggers
    // are the buttons pressed this frame that become commands
    void OnSticks(uintptr_t padEx, uintptr_t ch, float& angle, float& mag, uint32_t& triggers)
    {
        if (!Enabled())
        {
            if (AimWalk::Walking(ch))
                AimWalk::SetStick(ch, 0.0f, 0.0f); // switched off mid-walk: the legs stop
            return;
        }
        auto p = PlayerFor(ch);
        if (!p)
            return;
        if (!p->cameraValid)
        {
            AimWalk::SetStick(ch, 0.0f, 0.0f);
            return;
        }
        auto action = Field<uint32_t>(ch, ChActionId);
        auto pad = padEx + PadExPlayerPad;
        double now = Now();
        float dt = p->lastSteer > 0.0 ? float(std::min(now - p->lastSteer, 0.1)) : 0.0f;
        p->lastSteer = now;
        p->runYaw = 0.0f;
        p->walkTurn = 0.0f;

        bool keyboard = KeyboardPlayer(ch);
        uint32_t raw = keyboard ? 0 : RawButtons(pad);
        uint32_t rawTrg = raw & ~p->lastRaw;
        p->lastRaw = raw;
        float yaw = GetYaw(ch);
        float wanted = Wrap(p->cameraYaw + angle * DegToRad);
        bool moving = mag > 0.3f;
        if (p->directionLocked)
        {
            if (moving && std::fabs(Wrap((angle - p->lockedAngle) * DegToRad)) < 30.0f * DegToRad)
                wanted = p->lockedYaw;
            else
                p->directionLocked = false;
        }
        else if (action == ActTurn180 && p->steerAction != ActTurn180 && moving)
        {
            // The keyboard's quick turn key: the game turns round and the held keys go on the new way
            p->directionLocked = true;
            p->lockedYaw = Wrap(yaw + Pi);
            p->lockedAngle = angle;
            wanted = p->lockedYaw;
        }
        p->steerAction = action;

        const bool groundMoves = GroundMoves::Available();
        const bool pressed = keyboard ? KeyPressed(6, Field<uint8_t>(ch, ChSlot)) || (groundMoves && p->aimHeld && FreeKeyHit(KeySpace)) : (rawTrg & RawA) != 0;
        const bool act = moving && pressed;
        const bool run = RunHeld(pad, ch, keyboard);
        // The rear diagonals still run. Only the sector past them is a backward step.
        const bool back = mag >= 0.4f && std::fabs(Wrap(angle * DegToRad)) > StickBack && !p->directionLocked;
        const bool wasTurning = p->turningBack;
        p->turningBack = back && !run && !p->aimHeld && InLocomotion(action);
        const bool wasBacking = p->backwards;
        p->backwards = run && back && (!p->aimHeld || p->slide);
        if (action != ActRun)
            p->runAhead = false;
        else
            p->lastRun = now;
        const bool aimed = std::exchange(p->slide, false);
        const bool slide = aimed && !p->backwards;
        // A slide from the run goes on its way, from standing it goes the stick's
        const bool onward = slide && p->runAhead;
        if (onward)
            wanted = yaw;
        if (groundMoves && !keyboard && p->aimHeld && InAim(action) && !GroundMoves::Busy(ch))
        {
            // The button that reloads in the game's aim crouches and dives
            if (pressed)
                triggers &= ~BtnRun;
            if ((rawTrg & RawX) && !PromptUp(ch, RawX))
                triggers |= BtnRun;
        }
        const bool crawl = groundMoves && keyboard && KeyDown(SPad, nullptr, KeyWalk) && FreeKey(KeyWalk);
        GroundMoves::Input input{ wanted, mag, moving, p->aimHeld, pressed, slide, run, crawl, p->directionLocked };
        if (groundMoves && keyboard)
            input.dodge = PressedDodge();
        const bool groundMove = GroundMoves::Update(ch, input);
        if (slide && !onward && moving && groundMove && std::fabs(Wrap(angle * DegToRad)) > StickAhead)
        {
            // The aim's camera comes behind the character: the held stick keeps its way
            p->directionLocked = true;
            p->lockedAngle = angle;
        }
        if (p->directionLocked)
            p->lockedYaw = input.direction;
        if (groundMove)
        {
            p->finishTurn = false;
            AimWalk::SetStick(ch, 0.0f, 0.0f);
            mag = 0.0f;
            return;
        }
        if (aimed)
            TurnToCamera(*p); // no slide now: a usual aim

        if (!keyboard && moving && Walks(action) && !p->aimHeld && !p->backwards && !p->directionLocked)
            p->walkTurn = WalkTurnSpeed * std::sin(angle * DegToRad) * std::min(mag, 1.0f);

        if (MoveAction(action) && !p->aimHeld)
        {
            if (moving && !p->backwards)
            {
                float rel = Wrap(wanted - yaw);
                float rate = 540.0f * DegToRad * dt;
                SetYaw(ch, Wrap(yaw + std::clamp(rel, -rate, rate)));
            }
            AimWalk::SetStick(ch, p->backwards ? Pi : 0.0f, moving ? mag : 0.0f, run);
            mag = 0.0f;
            return;
        }

        if (InAim(action))
        {
            // Dodges: aim + A with the stick held (keyboard: aim + quick turn key with a direction).
            // A shot's recoil goes on after the aim: with the dives on, the button runs then
            const bool knifeBack = input.dodge == GroundMoves::Dodge::Back && action >= ActKnifeBegin;
            if (knifeBack || (act && (p->aimHeld || !groundMoves)))
            {
                float rel = knifeBack ? Pi : Wrap(wanted - yaw);
                int slot = Field<uint8_t>(ch, ChSlot);
                if (std::fabs(rel) < Pi * 0.25f) { if (AvoidFront) AvoidFront(0, slot, 0, 0); }
                else if (std::fabs(rel) > Pi * 0.75f) { if (AvoidBack) AvoidBack(0, slot, 0, 0); }
                else if (rel > 0.0f) { if (AvoidLeft) AvoidLeft(0, slot, 0, 0); }
                else { if (AvoidRight) AvoidRight(0, slot, 0, 0); }
            }
            AimWalk::SetStick(ch, Wrap(wanted - yaw), moving ? mag : 0.0f);
            mag = 0.0f;
            return;
        }

        // One-button reload outside the aim (the keyboard's reload key already works there)
        if ((rawTrg & RawX) && !PromptUp(ch, RawX) && (InLocomotion(action) || action == 0x20 || action == 0x21))
            Field<uint8_t>(padEx, CmdReload) = 1;

        if (!InLocomotion(action))
        {
            p->finishTurn = false;
            AimWalk::SetStick(ch, Wrap(wanted - yaw), moving ? mag : 0.0f);
            return;
        }
        AimWalk::SetStick(ch, 0.0f, 0.0f);

        // A walk starts turning before the run button brings the view behind. Finish that turn even on
        // a tap. Holding both from rest or reversing a sprint backs up without turning the character.
        if (p->backwards && !wasBacking && !p->aimHeld)
        {
            p->finishTurn = wasTurning && Walks(action);
            SwingBehind(*p, now, p->finishTurn ? wanted : yaw);
        }
        if (p->finishTurn)
        {
            if (p->aimHeld || p->swingStart < 0.0 || (moving && !back))
                p->finishTurn = false;
            else
            {
                const float remaining = Wrap(p->swingTo - yaw);
                const float step = 720.0f * DegToRad * dt;
                SetYaw(ch, Wrap(yaw + std::clamp(remaining, -step, step)));
                p->finishTurn = std::fabs(remaining) > step;
                if (p->finishTurn)
                {
                    triggers &= ~BtnRun;
                    mag = 0.0f;
                    return;
                }
                yaw = p->swingTo;
            }
        }
        if (!moving)
        {
            if (!p->aimHeld && (keyboard ? KeyPressed(4, Field<uint8_t>(ch, ChSlot)) : (rawTrg & RawA) && !PromptUp(ch, RawA)))
                SwingBehind(*p, now, yaw);
            return;
        }

        if (p->backwards)
        {
            triggers &= ~BtnRun;
            angle = 180.0f;
            if (now - p->lastRun < RunStop)
                mag = 0.0f;
            return;
        }

        float rel = Wrap(wanted - yaw);
        // Steer, faster from standing
        float rate = (action == ActRun ? 540.0f : 720.0f) * DegToRad * dt;
        float step = std::clamp(rel, -rate, rate);
        if (action == ActRun && !p->directionLocked && !p->aimHeld)
        {
            // Running turns the character and the view by the stick's direction, independent of how far it is pushed.
            // The first 15 degrees are straight ahead, and a sideways run turns 90 degrees a second.
            float direction = Wrap(angle * DegToRad);
            float side = std::fabs(direction);
            if (side > StickAhead && side < 179.99f * DegToRad)
            {
                const float turn = std::copysign((std::min(side, Pi * 0.5f) - StickAhead) * 1.2f * dt, direction);
                p->runYaw = turn;
                if (p->runAhead)
                {
                    // With the view's own turn, and never past the stick
                    step = Wrap(turn + p->inputYaw);
                    const float past = Wrap(yaw + step - p->cameraYaw - p->inputYaw);
                    if (past * direction > 0.0f && std::fabs(past) > side)
                        step = Wrap(wanted + p->inputYaw - yaw);
                    const float beside = Wrap(yaw - p->cameraYaw);
                    p->runYaw += std::clamp(beside * std::min(dt * 3.0f, 1.0f), -RunFollow * dt, RunFollow * dt);
                }
            }
            p->runAhead |= std::fabs(rel) <= rate;
        }
        SetYaw(ch, Wrap(yaw + step));
        if (p->aimHeld)
            KeepLookYaw(*p); // the knife's aim begins a few steps later
        angle = 0.0f;
    }

    SafetyHookMid TurnKeysHook, MoveTurnHook;
    GameRef<uintptr_t> FrameTimer;   // seconds of this frame at +0x28
    GameRef<uintptr_t> PlayerParams; // turn speeds at +0x28 (moving), +0x2C and +0x68 (walking with the mouse: both multiplied)

    // Final stick values of the command builder: the left/right keys leave the movement. Standing, they count as mouse
    // movement, which turns the camera and lets the character follow (ebx = builder, esi = character)
    void TakeTurnKeys(SafetyHookContext& regs)
    {
        auto ch = regs.esi;
        auto p = PlayerFor(ch);
        if (!p)
            return;
        p->turnKeys = 0.0f;
        if (!Field<uint8_t>(regs.ebx, CmdSidestep) || !KeyboardPlayer(ch) || Field<uint32_t>(ch, ChActionId) > ActTurn180)
            return;
        auto& angle = *reinterpret_cast<float*>(regs.esp + 0x30);
        auto& mag = *reinterpret_cast<float*>(regs.esp + 0x2C);
        float side = std::sin(angle * DegToRad) * mag;
        float forward = std::cos(angle * DegToRad) * mag;
        if (std::fabs(side) < 0.3f)
            return;
        p->turnKeys = side > 0.0f ? 1.0f : -1.0f;
        if (std::fabs(forward) >= 0.3f)
        {
            angle = forward > 0.0f ? 0.0f : 180.0f;
            mag = 1.0f;
            return;
        }
        mag = 0.0f;

        uintptr_t params = PlayerParams;
        uintptr_t save = SaveData;
        float speed = Field<float>(params, 0x28) * Field<float>(params, 0x68) * DegToRad;
        float turn = p->turnKeys * speed * Field<float>(FrameTimer.get(), 0x28) * Field<float>(ch, 0xFD4) / (Field<float>(params, 0x450) * 5.0f);
        auto invert = Field<uint32_t>(save, Field<uint32_t>(save, 0x20) * 0x8C74 + 0x9C);
        if (invert == 2 || invert == 3) // the mouse turns the other way round, the keys don't
            turn = -turn;
        auto& mouseAngle = Field<float>(regs.ebx, PadExPlayerPad + PadMouseTurnX);
        auto& mouseMag = Field<float>(regs.ebx, PadExPlayerPad + PadMouseTurnY);
        float x = std::sin(mouseAngle * DegToRad) * mouseMag + turn;
        float y = std::cos(mouseAngle * DegToRad) * mouseMag;
        mouseAngle = std::atan2(x, y) / DegToRad;
        mouseMag = std::sqrt(x * x + y * y);
    }

    // The finished commands: moving, the keys add Type B's steering to the mouse's (edi = direction: 1 forward, 2 back)
    void AddMoveTurn(SafetyHookContext& regs)
    {
        auto ch = regs.esi;
        auto p = PlayerFor(ch);
        if (!p || !Field<uint8_t>(regs.ebx, CmdSidestep) || !KeyboardPlayer(ch))
            return;

        // Leaving another action (the aim, a reload...) with a key held: a turn follows, not a sidestep
        Field<uint8_t>(regs.ebx, CmdTurnLeft) |= std::exchange(Field<uint8_t>(regs.ebx, CmdWalkLeft), uint8_t(0));
        Field<uint8_t>(regs.ebx, CmdTurnRight) |= std::exchange(Field<uint8_t>(regs.ebx, CmdWalkRight), uint8_t(0));

        if (p->turnKeys == 0.0f || (regs.edi != 1 && regs.edi != 2))
            return;
        float keys = 45.0f; // back
        if (regs.edi == 1)
        {
            keys = 28.125f; // what Type B makes of two keys held, after its 20 degrees dead zone
            uintptr_t params = PlayerParams;
            if (Field<uint32_t>(ch, ChActionId) != 5) // walking turns faster in Type A
                keys *= Field<float>(params, 0x28) / (Field<float>(params, 0x68) * Field<float>(params, 0x2C));
        }
        auto& turn = Field<float>(regs.ebx, CmdMoveTurn);
        float mouse = turn > 90.0f ? 180.0f - turn : turn < -90.0f ? -180.0f - turn : turn;
        turn = std::clamp(mouse + p->turnKeys * keys, -45.0f, 45.0f);
    }

    void ApplyKeyboardTurning()
    {
        const bool on = FixSettings().Int("MAIN.KeyboardTurning") != 0 && !Enabled();
        (void)(on ? TurnKeysHook.enable() : TurnKeysHook.disable());
        (void)(on ? MoveTurnHook.enable() : MoveTurnHook.disable());
    }

    // Replaces the game's look-around while the camera is the normal gameplay one
    SafetyHookInline LookAroundHook;
    void __fastcall LookAround(uintptr_t camera, void* edx, uintptr_t ch)
    {
        auto p = Enabled() ? PlayerFor(ch) : nullptr;
        if (p)
            p->camera = camera;
        bool normal = p && Field<uint8_t>(camera, CamLookMode) && !Field<uint8_t>(camera, CamAimRig) && !Field<uint8_t>(camera, CamLookAt);
        if (!normal)
        {
            LookAroundHook.unsafe_thiscall(camera, ch);
            if (p)
            {
                // Follow the game's view, so the free camera starts where the game's camera was
                p->cameraYaw = Wrap(GetYaw(ch) + Field<float>(camera, CamLookH));
                p->cameraPitch = 0.0f;
                p->cameraValid = true;
                p->inputYaw = p->inputPitch = 0.0f;
                p->runYaw = 0.0f;
                p->walkTurn = p->walkTurnRate = 0.0f;
                p->swingStart = -1.0;
            }
            return;
        }

        double now = Now();
        if (!p->cameraValid || now - p->lastCamera > 0.5)
        {
            p->cameraYaw = Wrap(GetYaw(ch) + Field<float>(camera, CamLookH));
            p->cameraPitch = std::clamp(Field<float>(camera, CamLookV), -1.0f, 1.0f);
            p->cameraValid = true;
        }
        const float dt = float(std::min(now - p->lastCamera, 0.1));
        p->lastCamera = now;
        const float walkTurn = std::exchange(p->walkTurn, 0.0f);
        const float walkTurnRate = std::exchange(p->walkTurnRate, 0.0f);

        // The camera swings behind the character during a quick turn
        auto action = Field<uint32_t>(ch, ChActionId);
        if (action == ActTurn180 && p->lastAction != ActTurn180)
            SwingBehind(*p, now, Wrap(GetYaw(ch) + Pi));
        p->lastAction = action;
        if (p->swingStart >= 0.0)
        {
            float t = float((now - p->swingStart) / 0.35);
            if (t >= 1.0f)
            {
                t = 1.0f;
                p->swingStart = -1.0;
            }
            t = t * t * (3.0f - 2.0f * t);
            p->cameraYaw = Wrap(p->swingFrom + Wrap(p->swingTo - p->swingFrom) * t);
        }
        else if (p->inputYaw == 0.0f && p->inputPitch == 0.0f)
        {
            if (action == ActRun)
                p->cameraYaw = Wrap(p->cameraYaw + p->runYaw);
            else if (walkTurn != 0.0f)
            {
                p->walkTurnRate = std::lerp(walkTurn, walkTurnRate, std::exp(-WalkTurnResponse * dt));
                p->cameraYaw = Wrap(p->cameraYaw + p->walkTurnRate * dt);
            }
        }
        p->runYaw = 0.0f;
        p->cameraYaw = Wrap(p->cameraYaw + p->inputYaw);
        p->cameraPitch = std::clamp(p->cameraPitch + p->inputPitch, -1.0f, 1.0f);
        p->inputYaw = p->inputPitch = 0.0f;

        Field<float>(camera, CamLookV) = p->cameraPitch;
        Field<float>(camera, CamLookH) = Wrap(p->cameraYaw - GetYaw(ch));
        p->mouseView = KeyboardPlayer(ch);
        p->viewFrame = now;
    }

    // The camera controller (the gameplay camera sits in it at +0xE00) trails the camera's view with a spring. With the
    // mouse turning the free camera the controller's view is the camera's own, so the view turns by the full mouse
    // movement in the same frame
    void FreeView(uintptr_t controller, uintptr_t camera)
    {
        if (!Enabled() || Field<uintptr_t>(controller, 0x1B0) != camera)
            return;
        auto ch = Field<uintptr_t>(camera, 0x140);
        auto p = PlayerFor(ch);
        if (!p || !p->mouseView || Now() - p->viewFrame > 0.1 || !Field<uint8_t>(camera, CamLookMode) || Field<uint8_t>(camera, CamAimRig) || Field<uint8_t>(camera, CamLookAt))
            return;
        std::memcpy(reinterpret_cast<void*>(controller + 0x30), reinterpret_cast<void*>(camera + 0x170), 12); // eye
        std::memcpy(reinterpret_cast<void*>(controller + 0x40), reinterpret_cast<void*>(camera + 0x180), 12); // up
        std::memcpy(reinterpret_cast<void*>(controller + 0x50), reinterpret_cast<void*>(camera + 0x190), 12); // target
    }

    using Sweep = int(__thiscall*)(uintptr_t, float*, float*, uintptr_t, uintptr_t);
    Sweep CameraSweep;
    GameRef<uintptr_t> Collision;

    // Keep the nearest obstruction briefly at an edge. Only the return to full distance takes time.
    void AimClearance(SafetyHookContext& regs)
    {
        static uintptr_t owner = 0, activeController = 0;
        static float compression = 0.0f, hold = 0.0f;
        const auto controller = regs.edi;
        const auto camera = controller + 0xE00;
        const auto ch = Field<uintptr_t>(camera, 0x140);
        if (Field<uintptr_t>(controller, 0x1B0) != camera || !Field<uint8_t>(camera, CamAimRig) ||
            !PlayerFor(ch) || Field<uint32_t>(ch, ChActionId) != 0x1C || !AimWalk::SoloStory() || GroundMoves::Active(ch))
        {
            if (controller == activeController)
                owner = 0;
            return;
        }

        const auto eye = &Field<float>(controller, 0x30);
        const auto target = &Field<float>(controller, 0x50);
        const auto freeEye = &Field<float>(controller, 0x640);
        auto distance = [target](const float* p)
        {
            return std::hypot(target[0] - p[0], target[1] - p[1], target[2] - p[2]);
        };
        const float length = distance(eye);
        const float required = std::max(0.0f, distance(freeEye) - length);
        if (owner != ch || controller != activeController || required >= compression)
        {
            owner = ch;
            activeController = controller;
            compression = required;
            hold = 0.08f;
            return;
        }
        const float dt = Field<float>(FrameTimer.get(), 0x28);
        hold -= dt;
        if (hold < 0.0f)
            compression = required + (compression - required) * std::exp(-std::min(dt, -hold) / 0.18f);

        // Advance only along the current sight line. Check the extra travel with the same camera sweep.
        const float extra = compression - required;
        if (extra < 0.01f || length <= extra)
            return;
        alignas(16) float next[4]{};
        for (int i = 0; i < 3; i++)
            next[i] = eye[i] + (target[i] - eye[i]) * (extra / length);
        if (!CameraSweep(Collision.get(), next, eye, regs.esp + 0x110, regs.esp + 0x128))
            std::copy_n(next, 3, eye);
    }

    SafetyHookInline ControllerHook;
    void __fastcall ControllerUpdate(uintptr_t controller, void* edx, float dt)
    {
        auto camera = controller + 0xE00;
        // A reload or weapon switch outside the aim raises the gun with the aim camera: the free camera stays
        if (Enabled() && Field<uintptr_t>(controller, 0x1B0) == camera)
        {
            auto player = PlayerFor(Field<uintptr_t>(camera, 0x140));
            if (player && player->cameraValid && !player->aimHeld && MoveAction(Field<uint32_t>(player->character, ChActionId)))
                Field<uint8_t>(camera, CamAimRig) = 0;
        }

        // The camera comes down with a character on the ground. The controller goes on from its last view, which has
        // to be the one without that
        const auto follows = PlayerFor(Field<uintptr_t>(camera, 0x140));
        const auto eye = &Field<float>(controller, 0x30), target = &Field<float>(controller, 0x50);
        for (int i = 0; i < 3 && follows; i++)
        {
            const float shift = std::exchange(follows->viewShift[i], 0.0f);
            eye[i] -= shift;
            target[i] -= shift;
        }
        ControllerHook.unsafe_thiscall(controller, dt);
        FreeView(controller, camera);
        if (!follows || Field<uintptr_t>(controller, 0x1B0) != camera)
            return;
        const auto view = GroundMoves::CameraView(follows->character);
        if (view.drop == 0.0f)
            return;
        const float x = target[0] - eye[0], z = target[2] - eye[2], length = std::max(std::sqrt(x * x + z * z), 1.0f);
        const float shift[3] = { -x / length * view.back, -view.drop, -z / length * view.back };
        for (int i = 0; i < 3; i++)
        {
            follows->viewShift[i] = shift[i];
            eye[i] += shift[i];
            target[i] += shift[i];
        }
    }
}

export namespace Controls
{
    void Init()
    {
        // Every hook below needs these: without them the modern controls and the forced laser stay off
        auto spad = hook::pattern("8B 0D ? ? ? ? 52 F3 0F 11 44 24 44 89 44 24 1C E8");
        auto session = hook::pattern("33 FF 8B F1 89 BE EC 2D 00 00 A1 ? ? ? ?");
        auto players = hook::pattern("8B 44 24 08 8B 0D ? ? ? ? 56 50 E8 ? ? ? ? 8B F0 85 F6 74 ? 8B 86 64 2D 00 00");
        auto actionButtons = hook::pattern("8B 15 ? ? ? ? 80 BA F8 0D 00 00 00");
        auto keyHeld = hook::pattern("6A 00 F3 0F 11 44 24 60 E8 ? ? ? ?");
        auto keyPressed = hook::pattern("8B 0D ? ? ? ? 50 6A 06 E8 ? ? ? ?");
        SPad.SetAddress(*spad.get_first<uintptr_t*>(2));
        Screen.SetAddress(*hook::get_pattern<uintptr_t*>("A1 ? ? ? ? 8B 70 50 8B 78 54 A1 ? ? ? ? 8B 88 2C 04 01 00 E8", 1));
        Session.SetAddress(*session.get_first<uintptr_t*>(11));
        PlayerManager.SetAddress(*players.get_first<uintptr_t*>(6));
        ActionButtons.SetAddress(*actionButtons.get_first<uintptr_t*>(2));
        KeyHeld = (KeyFn)injector::GetBranchDestination(keyHeld.get_first(8)).as_int();
        KeyPressed = (KeyFn)injector::GetBranchDestination(keyPressed.get_first(9)).as_int();
        KeyHit = (KeyHitFn)injector::GetBranchDestination(uintptr_t(KeyPressed) + 0x3B).as_int();
        KeyDown = (KeyHitFn)injector::GetBranchDestination(uintptr_t(KeyHeld) + 0x3B).as_int();
        BoundKey = (BoundKeyFn)injector::GetBranchDestination(uintptr_t(KeyPressed) + 0x2F).as_int();

        auto avoid = [](uint8_t id) -> AvoidFn
        {
            auto pattern = hook::pattern(std::format("6A 00 6A FF 6A 00 6A 00 6A {:02X} 8B CE FF D0 5F 5E 8B E5 5D C3", id));
            return (AvoidFn)pattern.get_first(-0x105);
        };
        AvoidFront = avoid(0x51);
        AvoidBack = avoid(0x52);
        AvoidLeft = avoid(0x53);
        AvoidRight = avoid(0x54);

        // Command builder: after the PlayerPad update (ebx = builder, esi = character)
        auto pattern = hook::pattern("8D BB E8 04 00 00 8B CF E8 ? ? ? ? F3 0F 10 83 B4 06 00 00");
        static auto PadUpdatedHook = safetyhook::create_mid(pattern.get_first(13), [](SafetyHookContext& regs)
        {
            OnPadUpdated(regs.ebx, regs.esi);
        });

        // Command builder: the final stick values (pad and keyboard joined), before the commands are made
        pattern = hook::pattern("83 BB 0C 07 00 00 00 74 ? C6 83 14 07 00 00 00 83 BE A8 2D 00 00 00");
        static auto SticksHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto& angle = *reinterpret_cast<float*>(regs.esp + 0x30);
            auto& mag = *reinterpret_cast<float*>(regs.esp + 0x2C);
            OnSticks(regs.ebx, regs.esi, angle, mag, *reinterpret_cast<uint32_t*>(regs.esp + 0x34));
        });

        // The same builder: the quick turn command is there (ebx = commands, esi = character)
        pattern = hook::pattern("C6 43 0D 01 83 BE A8 2D 00 00 01");
        static auto QuickTurnHook = safetyhook::create_mid(pattern.get_first(4), [](SafetyHookContext& regs)
        {
            auto p = Enabled() ? PlayerFor(regs.esi) : nullptr;
            if (p && p->backwards)
                Field<uint8_t>(regs.ebx, CmdTurn180) = 0;
        });

        pattern = hook::pattern("55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B F9 80 BF A0 02 00 00 00 0F 84");
        LookAroundHook = safetyhook::create_inline(pattern.get_first(), LookAround);

        pattern = hook::pattern("55 8B EC 83 E4 F0 83 EC 74 53 56 8B F1 80 BE B1 30 00 00 00 57 0F 85");
        ControllerHook = safetyhook::create_inline(pattern.get_first(), ControllerUpdate);

        // The controller picks the camera an action asked for when its priority (edi) is above the usual one's (ebx)
        pattern = hook::pattern("3B FB 8B 8E B0 01 00 00 89 8E B4 01 00 00 76");
        static auto ActionCameraHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto follows = regs.edi ? PlayerFor(Field<uintptr_t>(regs.esi + 0xE00, 0x140)) : nullptr;
            if (follows && GroundMoves::HitLying(follows->character))
                regs.edi = 0;
        });

        pattern = hook::pattern("8B 15 ? ? ? ? F3 0F 10 8B EC 06 00 00 F3 0F 10 83 E8 06 00 00");
        PlayerParams.SetAddress(*pattern.get_first<uintptr_t*>(2));
        pattern = hook::pattern("A1 ? ? ? ? 8B 48 20 F3 0F 10 05 ? ? ? ? 69 C9 74 8C 00 00");
        SaveData.SetAddress(*pattern.get_first<uintptr_t*>(1));
        pattern = hook::pattern("57 C7 83 30 04 00 00 0D 00 00 00");
        TurnKeysHook = safetyhook::create_mid(pattern.get_first(), TakeTurnKeys, SafetyHookMid::StartDisabled);
        pattern = hook::pattern("80 BE 9C 29 00 00 00 0F 84 ? ? ? ? 83 FF 01 74");
        MoveTurnHook = safetyhook::create_mid(pattern.get_first(), AddMoveTurn, SafetyHookMid::StartDisabled);
        ApplyKeyboardTurning();
        FixSettings().OnChange("MAIN.KeyboardTurning", [] { ApplyKeyboardTurning(); });
        FixSettings().OnChange("MAIN.ModernControls", [] { ApplyKeyboardTurning(); });

        pattern = hook::pattern("8B 0D ? ? ? ? 8D 54 24 6C 52 E8 ? ? ? ? 85 C0 74 21 F3 0F 10 44 24 60");
        Collision.SetAddress(*pattern.get_first<uintptr_t*>(2));
        CameraSweep = (Sweep)injector::GetBranchDestination(pattern.get_first(11)).as_int();
        static auto ClearanceHook = safetyhook::create_mid(pattern.get_first(0x35), AimClearance);

        // MAIN.MovingTurnSpeed (live): walking and running turn the character at a speed from the player's parameters
        // (walking with the mouse has its own), in xmm0 here; scaled for the local players (esi = character)
        pattern = hook::pattern("8B 15 ? ? ? ? F3 0F 10 4A 28 F3 0F 59 8E D4 0F 00 00 F3 0F 59 C8 F3 0F 59 4C 24 0C");
        FrameTimer.SetAddress(*pattern.get_first<uintptr_t*>(2));
        static auto TurnSpeedHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            static auto& turnSpeed = FixSettings().Float("MAIN.MovingTurnSpeed");
            if (turnSpeed == 1.0f || Field<uint32_t>(regs.esi, ChNetControl) != 0)
                return;
            regs.xmm0.f32[0] *= std::clamp(turnSpeed, 0.5f, 3.0f);
        });

        // MAIN.ForceLaserSight (live): keyboard/mouse aiming looks like the pad's. The aim update decides whether the
        // weapon's laser is drawn (laser +0x2FA; esi = character, edi = laser): drawn for keyboard/mouse too.
        pattern = hook::pattern("E8 ? ? ? ? 88 9F FA 02 00 00 33 DB 33 FF");
        static auto LaserHook = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
        {
            static auto& forceLaser = FixSettings().Int("MAIN.ForceLaserSight");
            auto ch = regs.esi;
            if (!forceLaser || !PlayerFor(ch) || !KeyboardPlayer(ch))
                return;
            regs.ebx = (regs.ebx & ~0xFFu) | 1;
        });

        // The laser's dot: the laser runs from the muzzle to the aim point (+0x2720). With a pad the aim update first
        // traces the gun's line (LaserTrace): the aim point ends on the first wall, object or enemy, the enemy is marked
        // as aimed at, and the result (1 enemy, 2 object) makes the laser draw its dot there. For keyboard/mouse it
        // skips the trace and passes the crosshair's result instead (esp + 0x14, copied right after), so the forced
        // laser ran on past the target and no dot was drawn. With the laser forced the pad's trace runs here as well.
        // Mouse shots fly from the shot origin (+0x26F0) through the point under the crosshair to the shot point
        // (+0x2700), while the gun's line follows the arm's pose and points a little beside it; the laser is aimed
        // along the shots' line first, so it ends where the shots land. The mouse shot point the trace also writes is
        // kept. The trace's result 3 (level geometry) gets the dot too, so the laser shows where it hits everywhere.
        pattern = hook::pattern("83 B8 98 00 00 00 00 75 ? 8B 54 24 ? 89 54 24 ? EB ? 8B CE E8");
        static auto LaserTrace = (int(__fastcall*)(uintptr_t, void*))injector::GetBranchDestination(pattern.get_first(21)).as_int();
        static auto LaserTraceHook = safetyhook::create_mid(pattern.get_first(9), [](SafetyHookContext& regs)
        {
            static auto& forceLaser = FixSettings().Int("MAIN.ForceLaserSight");
            auto ch = regs.esi;
            if (!forceLaser || !PlayerFor(ch) || !KeyboardPlayer(ch))
                return;
            auto origin = reinterpret_cast<float*>(ch + 0x26F0);
            auto shotPoint = reinterpret_cast<float*>(ch + 0x2700);
            auto aimPoint = reinterpret_cast<float*>(ch + 0x2720);
            float shot[3], toShot[3], toAim[3];
            std::memcpy(shot, shotPoint, sizeof(shot));
            for (int i = 0; i < 3; ++i)
            {
                toShot[i] = shot[i] - origin[i];
                toAim[i] = aimPoint[i] - origin[i];
            }
            const float shotLength = std::sqrt(toShot[0] * toShot[0] + toShot[1] * toShot[1] + toShot[2] * toShot[2]);
            const float aimLength = std::sqrt(toAim[0] * toAim[0] + toAim[1] * toAim[1] + toAim[2] * toAim[2]);
            if (shotLength > 1.0f && aimLength > 1.0f)
            {
                for (int i = 0; i < 3; ++i)
                    aimPoint[i] = origin[i] + toShot[i] * ((std::max)(aimLength, shotLength) / shotLength);
            }
            auto result = LaserTrace(ch, nullptr);
            auto& crosshairResult = *reinterpret_cast<int*>(regs.esp + 0x14);
            // The camera and gun can select different body parts. The mouse shot goes through the camera hit
            // (+0x2860), even when the gun's selected part misses. Keep that hit unless something is closer.
            if (crosshairResult == 1)
            {
                auto hit = reinterpret_cast<const float*>(ch + 0x2860);
                auto distanceSquared = [origin](const float* point)
                {
                    const float x = point[0] - origin[0];
                    const float y = point[1] - origin[1];
                    const float z = point[2] - origin[2];
                    return x * x + y * y + z * z;
                };
                const float hitDistance = distanceSquared(hit);
                if (hitDistance < distanceSquared(shot) && hitDistance < distanceSquared(aimPoint))
                {
                    std::memcpy(aimPoint, hit, sizeof(shot));
                    result = 1;
                }
            }
            crosshairResult = result == 3 ? 2 : result;
            std::memcpy(shotPoint, shot, sizeof(shot));
        });

        // The keyboard/mouse crosshair: the HUD cockpit (character +0x2640, its character at +0x1A0) shows its reticle
        // when it was asked for one this frame (+0x373), which it copies into its visible flag here (ecx = cockpit).
        // With the laser forced the request is dropped, as with a pad; the sniper scope keeps its reticle.
        pattern = hook::pattern("32 D2 38 91 C3 00 00 00 75 06 88 91 73 03 00 00");
        static auto ReticleHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            static auto& forceLaser = FixSettings().Int("MAIN.ForceLaserSight");
            if (!forceLaser)
                return;
            auto cockpit = regs.ecx;
            auto ch = Field<uintptr_t>(cockpit, 0x1A0);
            if (!PlayerFor(ch) || Field<uintptr_t>(ch, 0x2640) != cockpit || !KeyboardPlayer(ch) || (Field<uint32_t>(ch, ChStateFlags) & 0x80))
                return;
            Field<uint8_t>(cockpit, 0x373) = 0;
        });
    }
}
