module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module GroundMoves;

import AimWalk;
import MotionMath;
import PartnerMoves;
import RE6Motions;

// MAIN.RE6Movement (live, with MAIN.ModernControls): dives, the slide, the crouch, lying, rolling and crawling on the
// ground with the animations of Resident Evil 6, and when each can be left, steered or shot from as there.
//
// A move plays in the character's last motion slot, over whatever the game's own action shows, so the game stays in
// its aim, shot, reload or weapon switch (or its wait) the whole time and no action of its own is replaced. The clip's
// root motion moves the character under the game's collision; each step is turned to the direction that was asked for.
//
// While the character lies and aims, the arms come from the game's own aim of the weapon in hand: every weapon and
// every up and down angle is there already. The shoulders lean back with the body, so before each blend the arms are
// turned back to the direction they have in the standing aim, and the left hand is put back on the weapon.
//
// The moving part of dives and slides drops hits, like the game's own dodges. Any action of the game that isn't one of
// the aim's (a grab, a knock-down, an event, death) ends the move at once and plays as usual.
//
// Online the partner's game has to show the moves, so both sides need them (PartnerMoves). A move plays there on the
// partner's character in the same way, with its position and direction from this side. The game decides hits and grabs on
// a player on that player's machine, so the dropped hits hold for both.

namespace
{
    using namespace MotionMath;
    using RE6Motions::Move;

    constexpr float Pi = 3.14159265f;

    constexpr uint32_t ChPos = 0x30;
    constexpr uint32_t ChQuat = 0x40;
    constexpr uint32_t ChJointCount = 0x314;
    constexpr uint32_t ChJoints = 0x318;
    constexpr uint32_t ChMotionLists = 0xA88; // 16 banks; a motion's number has its bank in the high byte
    constexpr uint32_t ChActionId = 0x10E0;
    constexpr uint32_t ChGlide = 0x18DD;    // bits 0 and 1: the game moves and turns a partner's character to what it was sent
    constexpr uint32_t ChHp = 0x1364;
    constexpr uint32_t ChStateFlags = 0x2D8C;
    constexpr uint32_t ChMouseAim = 0x2A24;
    constexpr uint32_t ChSlot = 0x2D9C;
    constexpr uint32_t ChNetControl = 0x2DA8; // 0 local, 1 AI, 2 network partner

    constexpr uint32_t SlotMotion = 0x04;
    constexpr uint32_t SlotWeight = 0x14;
    constexpr uint32_t SlotFrame = 0x18;
    constexpr uint32_t SlotFrames = 0x1C;
    constexpr uint32_t SlotSpeed = 0x24;
    constexpr uint32_t SlotPose = 0xD8;

    constexpr uint32_t JointSize = 0x90;
    constexpr uint32_t PoseJointSize = 0x60;
    constexpr uint32_t PoseQuatWeight = 0x0C;
    constexpr uint32_t PosePosWeight = 0x1C;
    constexpr uint32_t PoseScaleWeight = 0x2C;
    constexpr uint32_t JointQuat = 0x20;

    constexpr uint32_t ResourceSize = 0x80;
    constexpr uint32_t ResourceRefs = 0x44;
    constexpr uint32_t ResourceList = 0x60;

    constexpr uint32_t ActTurn180 = 0x09;
    constexpr uint32_t ActAimEnd = 0x1D;
    constexpr uint32_t ActKnifeBegin = 0x22;
    constexpr uint32_t ActKnifeAttack = 0x27;
    constexpr uint32_t ActCommand = 0x81;
    constexpr uint32_t ActDamage = 0x85;

    constexpr float BlendFrames = 8.0f;
    constexpr float LieDrop = 82.0f;   // how far the aim camera comes down, in centimetres
    constexpr float LieBack = 65.0f;   // and back, behind the head
    constexpr float SlideDrop = 45.0f;
    constexpr float CrouchDrop = 60.0f;
    constexpr float LowestAim = -0.1f;  // radians: the arms' lowest angle on the ground
    constexpr float AimLift = 12.0f;    // centimetres
    constexpr float Elsewhere = 2000.0f; // no message moves the partner's character further than this
    constexpr float SlideLeave = 30.0f;  // frames (60 a second) until a slide can be left
    constexpr float SlideTurnEnd = 45.0f;    // and until its turn back can begin
    constexpr float SlideSteer = Pi / 3.0f;  // radians per second a slide is steered with
    constexpr float StickBack = Pi * 0.75f;  // the stick against the way of a slide
    constexpr float FaceTurn = Pi * 4.0f;    // and the character turned to its move
    constexpr float SideRollRate = 1.25f;
    constexpr float StickAhead = Pi / 12.0f; // the stick straight ahead of the character
    constexpr float FlickTime = 0.12f;   // seconds from the stick's middle to its edge
    constexpr float FlickEdge = 0.85f;

    // Joint ids of the arms and what carries them
    constexpr uint8_t Spine[3] = { 0, 1, 2 };
    constexpr uint8_t ArmR[4] = { 5, 6, 7, 8 }; // collar, upper arm, forearm, hand (the one with the weapon)
    constexpr uint8_t ArmL[4] = { 10, 11, 12, 13 };
    constexpr uint8_t MappedJoints = 14;

    template<typename T> T& Field(uintptr_t base, uint32_t offset) { return *reinterpret_cast<T*>(base + offset); }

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

    float GetYaw(uintptr_t ch)
    {
        auto q = reinterpret_cast<float*>(ch + ChQuat);
        return 2.0f * std::atan2(q[1], q[3]);
    }

    enum class State { None, Dive, Slide, SlideStand, Lie, Roll, GetUp, RunUp, Crouch };

    struct Mover
    {
        uintptr_t ch = 0;
        State state = State::None;
        const RE6Motions::List* list = nullptr;
        alignas(16) uint8_t resource[ResourceSize] = {};
        int bank = -1;
        uint16_t clip = 0xFFFF;
        uint32_t move = 0;
        float frame = 0.0f;
        float rate = 1.0f;
        float direction = 0.0f; // the way of the move in the world
        bool turned = false;    // its steps follow that way
        Vec last;
        bool haveLast = false;
        uint16_t savedMotion = 0xFFFF;
        float savedStart = 0.0f;
        int blends = 0;         // since the last update from the command builder
        double lastTime = 0.0;
        float yaw = 0.0f;       // of the last frame, and how fast it changes (radians per second)
        float yawSpeed = 0.0f;
        float arms = 0.0f;      // how much of the game's aim the arms show
        float drop = 0.0f;      // of the camera, and its way back
        float back = 0.0f;
        uint32_t jointCount = 0;
        int joint[MappedJoints] = {};
        uint8_t arm[256] = {};
        bool aiming = false;    // the arms go to the aim
        bool leaving = false;   // the end of a move that goes over into the walk or run
        float way = 0.0f;       // a slide is steered to
        float face = 0.0f;      // left to turn to the way of the move
        bool centred = false;   // the stick was in the middle on the ground
        bool pressing = false;  // on its way to a flick
        float pressed = 0.0f;   // seconds since the middle
        float pressWay = 0.0f;  // and where to, in the character's space

        bool partner = false;   // follows the partner's machine
        uint32_t step = 0;      // the last step taken from it
        bool away = false;      // the way to where the character is there
        Vec rest;
        float restYaw = 0.0f;
        PartnerMoves::Step told; // to the partner's machine
        double toldTime = 0.0;
    };
    // The game's sampler of a joint's rotation track: the track's state (the joint's pose entry), the frame and the
    // number of frames. It moves the state's key along, so it gets a copy
    using SampleFn = float*(__cdecl*)(Quat* out, void* state, float frame, float frames, const Quat* fallback);
    SampleFn SampleRotation = nullptr;

    Mover Movers[4];
    int Moving = 0; // characters with a move or a lowered camera

    Mover* Find(uintptr_t ch)
    {
        if (!Moving)
            return nullptr;
        for (auto& m : Movers)
        {
            if (m.ch == ch && m.state != State::None)
                return &m;
        }
        return nullptr;
    }

    bool MapJoints(Mover& m, std::vector<RE6Motions::RestJoint>& rest)
    {
        const auto count = std::min<uint32_t>(Field<uint32_t>(m.ch, ChJointCount), 256);
        const auto joints = Field<uintptr_t>(m.ch, ChJoints);
        std::fill(std::begin(m.joint), std::end(m.joint), -1);
        std::fill(std::begin(m.arm), std::end(m.arm), uint8_t(0));
        if (!joints)
            return false;
        for (uint32_t j = 0; j < count; j++)
        {
            const auto joint = joints + j * JointSize;
            const auto id = Field<uint8_t>(joint, 7), parent = Field<uint8_t>(joint, 5);
            rest.push_back({ id, parent, { Field<float>(joint, 0x10), Field<float>(joint, 0x14), Field<float>(joint, 0x18) } });
            if (id < MappedJoints && m.joint[id] < 0)
                m.joint[id] = int(j);
            m.arm[j] = id == ArmR[1] || id == ArmL[1] || (parent < j && m.arm[parent]);
        }
        m.jointCount = count;
        for (auto id : { Spine[0], Spine[1], Spine[2], ArmR[0], ArmR[1], ArmR[2], ArmR[3], ArmL[0], ArmL[1], ArmL[2], ArmL[3] })
        {
            if (m.joint[id] < 0)
                return false;
        }
        return true;
    }

    // Puts the moves into a free motion bank of the character. The entry is a copy of the resource in one of the
    // game's own banks with our list in it; it is never the last reference, so the game doesn't free it
    bool Install(Mover& m)
    {
        auto banks = &Field<uintptr_t>(m.ch, ChMotionLists);
        const auto own = reinterpret_cast<uintptr_t>(m.resource);
        if (m.bank >= 0 && banks[m.bank] == own && m.list)
            return true;
        m.bank = -1;
        std::vector<RE6Motions::RestJoint> rest;
        if (!MapJoints(m, rest))
            return false;
        m.list = RE6Motions::For(rest);
        if (!m.list)
            return false;
        uintptr_t model = 0;
        for (int i = 0; i < 16 && !model; i++)
            model = banks[i];
        for (int i = 15; i > 0 && model; i--)
        {
            if (banks[i])
                continue;
            std::memcpy(m.resource, reinterpret_cast<void*>(model), ResourceSize);
            Field<uint32_t>(own, ResourceRefs) = 0x10000000;
            Field<const uint8_t*>(own, ResourceList) = m.list->data.data();
            banks[i] = own;
            m.bank = i;
            return true;
        }
        return false;
    }

    bool Play(Mover& m, uint32_t move, float blend, float rate = 1.0f, float start = 0.0f)
    {
        m.move = move;
        m.clip = uint16_t(m.bank << 8 | move);
        m.frame = start = std::min(start, m.list->frames[move]);
        m.rate = rate;
        m.haveLast = false;
        return AimWalk::PlaySlot(m.ch, AimWalk::LegSlot, m.clip, blend, start, rate, 0);
    }

    void End(Mover& m, float blend)
    {
        if (m.state == State::None)
            return;
        m.state = State::None;
        m.clip = 0xFFFF;
        m.arms = 0.0f;
        m.aiming = m.leaving = false;
        AimWalk::PlaySlot(m.ch, AimWalk::LegSlot, m.savedMotion, blend, m.savedStart, 1.0f, 0);
    }

    void Forget(Mover& m)
    {
        m.state = State::None;
        m.ch = 0;
        m.bank = -1;
        m.drop = m.back = 0.0f;
        m.clip = 0xFFFF;
        m.aiming = m.away = m.leaving = false;
        m.told = {};
    }

    bool Begin(Mover& m, State state, uint32_t move, float direction, float start = 0.0f)
    {
        if (!Install(m))
            return false;
        AimWalk::End(m.ch);
        const auto slot = AimWalk::SlotAt(m.ch, AimWalk::LegSlot);
        if (m.state == State::None)
        {
            m.savedMotion = Field<uint16_t>(slot, SlotMotion);
            m.savedStart = 0.0f;
        }
        m.direction = direction;
        m.turned = true;
        if (!Play(m, move, BlendFrames, 1.0f, start))
            return false;
        m.state = state;
        m.arms = m.face = 0.0f;
        m.centred = m.pressing = m.leaving = false;
        m.blends = 0;
        return true;
    }

    // The game's actions a move goes on over: standing about, the gun's aim, shot, reload and switch, a call to
    // the partner and the light flinch
    bool Underlying(uint32_t action)
    {
        return action <= ActTurn180 || (action >= 0x1B && action <= 0x21) || action == ActCommand || action == ActDamage;
    }

    bool KnifeAction(uint32_t action)
    {
        return action >= ActKnifeBegin && action <= ActKnifeAttack;
    }

    // The angle in the character's space a move's own animation goes to
    float ClipAngle(uint32_t move)
    {
        switch (move)
        {
        case Move::DiveBack:
        case Move::RollBack:
        case Move::CrawlBack:
            return Pi;
        case Move::DiveLeft:
        case Move::RollLeft:
        case Move::CrawlLeft:
            return Pi * 0.5f;
        case Move::DiveRight:
        case Move::RollRight:
        case Move::CrawlRight:
            return -Pi * 0.5f;
        }
        return 0.0f;
    }

    // Turns the last step to the way that was asked for
    void TurnStep(Mover& m)
    {
        auto& position = Field<Vec>(m.ch, ChPos);
        if (m.haveLast && m.turned)
        {
            const float dx = position.x - m.last.x, dz = position.z - m.last.z, length = std::sqrt(dx * dx + dz * dz);
            if (length > 0.01f && length < 60.0f)
            {
                const float turn = Wrap(m.direction - GetYaw(m.ch) - ClipAngle(m.move)), c = std::cos(turn), s = std::sin(turn);
                position.x = m.last.x + dx * c + dz * s;
                position.z = m.last.z - dx * s + dz * c;
            }
        }
        m.last = position;
        m.haveLast = true;
    }

    uint32_t Nearest(float relative, uint32_t forward, uint32_t back, uint32_t left, uint32_t right)
    {
        if (std::fabs(relative) <= Pi * 0.25f)
            return forward;
        if (std::fabs(relative) >= Pi * 0.75f)
            return back;
        return relative > 0.0f ? left : right;
    }

    void Turn(Mover& m, float angle)
    {
        auto& q = Field<Quat>(m.ch, ChQuat);
        q = Quat{ 0.0f, std::sin(angle * 0.5f), 0.0f, std::cos(angle * 0.5f) } * q;
        // The mouse's aim has a direction of its own and turns the character to it
        auto& aim = Field<float>(m.ch, ChMouseAim);
        aim = Wrap(aim + angle);
    }

    // The next frame of a move; the slide's turn turns the character
    void Advance(Mover& m, float frame)
    {
        if (m.move == Move::SlideTurn)
        {
            const auto& turn = m.list->slideTurn;
            const auto at = [&](float f) { return turn[std::min(size_t(std::max(f, 0.0f)), turn.size() - 1)]; };
            Turn(m, Wrap(at(frame) - at(m.frame)));
        }
        m.frame = frame;
    }

    // The frame from which a move leaves the arms to the aim, the shot and the reload
    float ArmsFrame(uint32_t move)
    {
        switch (move)
        {
        case Move::DiveBack:
            return 21.0f;
        case Move::DiveLeft:
        case Move::DiveRight:
            return 48.0f;
        case Move::SlideTurn:
            return 60.0f;
        }
        return 30.0f;
    }

    bool HasArms(const Mover& m)
    {
        return m.state == State::Lie || ((m.state == State::Dive || m.state == State::Slide) && m.frame >= ArmsFrame(m.move));
    }

    // The steps of the other moves go where their animation goes, which can also turn the character
    bool Turned(State state)
    {
        return state != State::GetUp && state != State::RunUp && state != State::Crouch;
    }

    // Up from the ground: on the spot, or with the stick into a run its way
    void StandUp(Mover& m, bool moving, float relative)
    {
        uint32_t move = Move::GetUp;
        float turn = relative;
        if (moving)
        {
            move = Nearest(relative, Move::RunUp, relative > 0.0f ? Move::RunUpBackLeft : Move::RunUpBackRight, Move::RunUpLeft, Move::RunUpRight);
            if (move == Move::RunUpLeft || move == Move::RunUpRight)
                turn -= std::copysign(Pi * 0.5f, relative);
            else if (move != Move::RunUp)
                turn -= std::copysign(Pi, relative);
        }
        m.state = moving ? State::RunUp : State::GetUp;
        m.turned = false;
        m.face = moving ? turn : 0.0f;
        Play(m, move, BlendFrames);
    }

    // The stick went quickly from its middle to the edge, or a direction key was pressed
    bool Flicked(Mover& m, bool moving, float relative, float magnitude, float dt)
    {
        if (!moving)
        {
            m.pressing = false;
            m.centred = true;
            return false;
        }
        if (std::exchange(m.centred, false))
        {
            m.pressing = true;
            m.pressed = 0.0f;
        }
        else
            m.pressed += dt;
        m.pressing = m.pressing && m.pressed < FlickTime;
        if (m.pressing)
            m.pressWay = relative;
        return magnitude >= FlickEdge && std::exchange(m.pressing, false);
    }

    // On the ground: rests, crawls with the stick, and shuffles round with the aim
    void Lying(Mover& m, bool moving, float relative, float magnitude)
    {
        uint32_t move = Move::Lie;
        float rate = 1.0f;
        if (moving)
        {
            move = Nearest(relative, Move::CrawlForward, Move::CrawlBack, Move::CrawlLeft, Move::CrawlRight);
            // The clip goes on over the diagonals until another is clearly nearer
            if (m.move >= Move::CrawlForward && m.move <= Move::CrawlRight && std::fabs(Wrap(relative - ClipAngle(m.move))) < Pi * 0.3f)
                move = m.move;
            rate = 0.6f + 0.4f * std::min(magnitude, 1.0f);
        }
        else if (std::fabs(m.yawSpeed) > (m.move == Move::TurnLeft || m.move == Move::TurnRight ? 0.25f : 0.6f))
        {
            move = m.yawSpeed > 0.0f ? Move::TurnLeft : Move::TurnRight;
            rate = std::clamp(std::fabs(m.yawSpeed) / (Pi * 0.25f), 0.6f, 2.0f); // a clip turns 45 degrees in a second
        }
        if (m.move != move)
        {
            const bool step = m.move >= Move::CrawlForward && move >= Move::CrawlForward;
            Play(m, move, 12.0f, rate, step ? m.frame : 0.0f);
        }
        m.rate = rate;
        Field<float>(AimWalk::SlotAt(m.ch, AimWalk::LegSlot), SlotSpeed) = rate;
    }

    struct Chain
    {
        Quat local[MappedJoints], world[MappedJoints];
        Vec place[MappedJoints];

        void Place(const Mover& m, const uint8_t (&arm)[4])
        {
            uint8_t parent = Spine[2];
            for (auto id : arm)
            {
                world[id] = world[parent] * local[id];
                place[id] = place[parent] + world[parent].Rotate(Rest(m, id));
                parent = id;
            }
        }

        void Place(const Mover& m)
        {
            world[Spine[0]] = local[Spine[0]];
            place[Spine[0]] = {};
            for (auto [id, parent] : { std::pair{ Spine[1], Spine[0] }, std::pair{ Spine[2], Spine[1] } })
            {
                world[id] = world[parent] * local[id];
                place[id] = place[parent] + world[parent].Rotate(Rest(m, id));
            }
            Place(m, ArmR);
            Place(m, ArmL);
        }

        static Vec Rest(const Mover& m, uint8_t id)
        {
            return Field<Vec>(Field<uintptr_t>(m.ch, ChJoints) + m.joint[id] * JointSize, 0x10);
        }
    };

    // Bends an arm to a place of its hand, as the standing arm bends, turned by another rotation
    void Reach(const Mover& m, Chain& lie, const Chain& stand, const uint8_t (&arm)[4], const Quat& turn, const Vec& hand)
    {
        const auto collar = arm[0], upperArm = arm[1], forearm = arm[2], wrist = arm[3];
        const Vec shoulder = lie.place[upperArm];
        const Vec upperRest = Chain::Rest(m, forearm), lowerRest = Chain::Rest(m, wrist);
        const float upper = upperRest.Length(), lower = lowerRest.Length();
        const Vec along = (hand - shoulder).Unit();
        const float length = std::clamp((hand - shoulder).Length(), std::fabs(upper - lower) + 0.1f, upper + lower - 0.1f);
        Vec bend = turn.Rotate(stand.place[forearm] - stand.place[upperArm]);
        bend = (bend - along * bend.Dot(along)).Unit();
        const float a = (upper * upper + length * length - lower * lower) / (2.0f * length);
        const Vec elbow = shoulder + along * a + bend * std::sqrt(std::max(0.0f, upper * upper - a * a));

        Quat upperWorld = turn * stand.world[upperArm], lowerWorld = turn * stand.world[forearm];
        upperWorld = Arc(upperWorld.Rotate(upperRest).Unit(), (elbow - shoulder).Unit()) * upperWorld;
        lowerWorld = Arc(lowerWorld.Rotate(lowerRest).Unit(), (shoulder + along * length - elbow).Unit()) * lowerWorld;
        lie.local[upperArm] = lie.world[collar].Inverse() * upperWorld;
        lie.local[forearm] = upperWorld.Inverse() * lowerWorld;
        lie.local[wrist] = lowerWorld.Inverse() * (turn * stand.world[wrist]);
    }

    // A joint's rotation in a slot's motion now; false when the motion doesn't have the joint
    bool Sample(const Mover& m, uint32_t slot, uint8_t id, Quat& out, float& weight)
    {
        const auto s = AimWalk::SlotAt(m.ch, slot);
        const auto pose = Field<uintptr_t>(s, SlotPose);
        if (Field<uint16_t>(s, SlotMotion) == 0xFFFF || !pose)
            return false;
        uint32_t state[4];
        std::memcpy(state, reinterpret_cast<void*>(pose + m.joint[id] * PoseJointSize), sizeof(state));
        weight = Field<float>(s, SlotWeight) * Field<float>(pose, m.joint[id] * PoseJointSize + PoseQuatWeight);
        if (!state[0])
            return false;
        static constexpr Quat None{};
        SampleRotation(&out, state, Field<float>(s, SlotFrame), Field<float>(s, SlotFrames), &None);
        return true;
    }

    // Before each blend of a character that lies, with the joints of this frame's motions in place: how much of the
    // arms comes from the game's aim (the fingers and the weapon follow the weights from the next frame on), and the
    // aim's arms turned to where they point when standing
    void AimLying(const Mover& m)
    {
        const auto pose = Field<uintptr_t>(AimWalk::SlotAt(m.ch, AimWalk::LegSlot), SlotPose);
        if (!pose)
            return;
        for (uint32_t j = 0; j < m.jointCount; j++)
        {
            if (!m.arm[j])
                continue;
            for (auto weight : { PoseQuatWeight, PosePosWeight, PoseScaleWeight })
                Field<float>(pose, j * PoseJointSize + weight) = 1.0f - m.arms;
        }
        if (m.arms <= 0.0f)
            return;

        // Both bodies: the standing aim from the slots below, the lying one from the joints; its arms from its motion
        const auto local = [&](uint8_t id) -> Quat& { return Field<Quat>(Field<uintptr_t>(m.ch, ChJoints) + m.joint[id] * JointSize, JointQuat); };
        Chain stand, lie;
        for (auto id : { Spine[0], Spine[1], Spine[2], ArmR[0], ArmR[1], ArmR[2], ArmR[3], ArmL[0], ArmL[1], ArmL[2], ArmL[3] })
        {
            Quat sample;
            float weight = 0.0f;
            bool first = true;
            for (uint32_t slot = 0; slot < AimWalk::LegSlot; slot++)
            {
                if (!Sample(m, slot, id, sample, weight) || weight <= 0.0f)
                    continue;
                stand.local[id] = first ? sample : stand.local[id].Towards(sample, std::min(weight, 1.0f));
                first = false;
            }
            const bool arm = m.arm[m.joint[id]] != 0;
            lie.local[id] = arm && Sample(m, AimWalk::LegSlot, id, sample, weight) ? sample : local(id);
        }
        stand.Place(m);
        lie.Place(m);
        const Chain rest = lie;

        // Both hands keep their places to the shoulders, and with the weapon their direction, a little higher so that
        // the weapon clears the knees. An aim further down would go through the legs: it stops at them
        const Vec reach = stand.place[ArmR[3]] - (stand.place[ArmR[1]] + stand.place[ArmL[1]]) * 0.5f;
        const float down = std::max(0.0f, LowestAim - std::atan2(reach.y, std::max(reach.z, 1.0f)));
        const Quat raise{ -std::sin(down * 0.5f), 0.0f, 0.0f, std::cos(down * 0.5f) };
        const Vec right = lie.place[ArmR[1]] + raise.Rotate(stand.place[ArmR[3]] - stand.place[ArmR[1]]) + Vec{ 0.0f, AimLift, 0.0f };
        const Vec left = right + raise.Rotate(stand.place[ArmL[3]] - stand.place[ArmR[3]]);
        Reach(m, lie, stand, ArmR, raise, right);
        Reach(m, lie, stand, ArmL, raise, left);

        for (auto id : { ArmR[1], ArmR[2], ArmR[3], ArmL[1], ArmL[2], ArmL[3] })
            local(id) = rest.local[id].Towards(lie.local[id], m.arms);
    }

    void ShowArms(Mover& m, bool aiming, float dt)
    {
        m.aiming = aiming;
        m.arms = std::clamp(m.arms + (aiming ? dt : -dt) / 0.18f, 0.0f, 1.0f);
    }

    float Tick(Mover& m)
    {
        const double now = Now();
        const float dt = m.lastTime > 0.0 ? float(std::clamp(now - m.lastTime, 0.0, 0.1)) : 0.0f;
        m.lastTime = now;
        m.blends = 0;
        return dt;
    }

    void CountMoving()
    {
        Moving = 0;
        for (auto& mover : Movers)
            Moving += mover.state != State::None || mover.drop > 0.0f || mover.away;
    }

    // The character can do a move now. With the knife raised it dives, but doesn't stay down
    bool Free(uintptr_t ch, State state)
    {
        const auto action = Field<uint32_t>(ch, ChActionId);
        const bool standing = state == State::None || state == State::Dive || state == State::GetUp || state == State::RunUp;
        return (Underlying(action) || (standing && KnifeAction(action))) && Field<int16_t>(ch, ChHp) > 0 && !(Field<uint32_t>(ch, ChStateFlags) & 0x4F00);
    }

    // Tells the partner's machine of the local character's move: each change at once, and where it is ten times a second
    void Tell(Mover& m)
    {
        if (m.state == State::None && !m.told.state)
            return;
        const double now = Now();
        PartnerMoves::Step step;
        step.state = uint8_t(m.state);
        step.move = uint8_t(m.move);
        step.aim = m.aiming;
        if (step.state == m.told.state && step.move == m.told.move && step.aim == m.told.aim && now - m.toldTime < 0.1)
            return;
        step.frame = std::max(m.frame, 0.0f);
        step.rate = std::clamp(m.rate, 0.1f, 4.0f);
        step.direction = Wrap(m.direction);
        step.yaw = Wrap(GetYaw(m.ch));
        std::memcpy(step.position, &Field<Vec>(m.ch, ChPos), sizeof(step.position));
        PartnerMoves::SendStep(step);
        m.told = step;
        m.toldTime = now;
    }

    // The states with the moves they can play
    bool Fits(const PartnerMoves::Step& step)
    {
        switch (State(step.state))
        {
        case State::Dive:
            return step.move >= Move::DiveForward && step.move <= Move::DiveRight;
        case State::Slide:
            return step.move == Move::Slide || step.move == Move::SlideTurn;
        case State::SlideStand:
            return step.move == Move::SlideStand;
        case State::Lie:
            return step.move == Move::Lie || (step.move >= Move::CrawlForward && step.move < Move::MoveCount);
        case State::Roll:
            return step.move >= Move::RollLeft && step.move <= Move::RollBack;
        case State::GetUp:
            return step.move == Move::GetUp;
        case State::RunUp:
            return step.move >= Move::RunUp && step.move <= Move::RunUpBackRight;
        case State::Crouch:
            return step.move == Move::Crouch;
        default:
            return false;
        }
    }

    // Plays the partner's move on the partner's character
    void Follow(Mover& m)
    {
        uint32_t count = m.step;
        const auto received = PartnerMoves::Received(count);
        if (m.state == State::None && !(received && received->state) && !m.away)
            return;
        const float dt = Tick(m);
        const auto step = received && Fits(*received) && Free(m.ch, State(received->state)) ? received : nullptr;
        auto& position = Field<Vec>(m.ch, ChPos);
        auto& glide = Field<uint8_t>(m.ch, ChGlide);
        const Vec there = received ? Vec{ received->position[0], received->position[1], received->position[2] } : position;
        const bool news = received && count != m.step;
        if (news && m.state != State::None && !step)
        {
            // The end of the move, and where it was
            m.step = count;
            m.rest = there - position;
            m.away = m.rest.Length() < Elsewhere;
        }
        if (!step)
            End(m, 12.0f);
        else
        {
            const bool change = m.state != State(step->state) || m.move != step->move;
            const auto slot = AimWalk::SlotAt(m.ch, AimWalk::LegSlot);
            if (m.state == State::None)
            {
                if ((there - position).Length() > Elsewhere || !Begin(m, State(step->state), step->move, step->direction, step->frame))
                    return;
            }
            else if (change)
            {
                m.state = State(step->state);
                Play(m, step->move, step->state == uint8_t(State::Lie) ? 12.0f : BlendFrames, step->rate, step->frame);
            }
            else if (Field<uint16_t>(slot, SlotMotion) != m.clip)
                Play(m, m.move, 0.0f, step->rate, m.frame);
            else
                TurnStep(m);
            m.direction = step->direction;
            m.turned = Turned(m.state);
            Advance(m, Field<float>(slot, SlotFrame));
            Field<float>(slot, SlotWeight) = 1.0f;
            Field<float>(slot, SlotSpeed) = step->rate;

            // The game's own way of moving the character there waits, it doesn't know of the move
            glide &= ~3;
            if (news)
                m.restYaw = Wrap(step->yaw - GetYaw(m.ch));
            const float turn = m.restYaw * (1.0f - std::exp(-dt * 12.0f));
            Turn(m, turn);
            m.restYaw -= turn;
            if (news)
            {
                m.step = count;
                m.rest = there - position;
                m.away = m.rest.Length() < Elsewhere;
            }
            ShowArms(m, step->aim, dt);
        }

        if (m.away)
        {
            const float length = m.rest.Length();
            const Vec part = length > 300.0f ? m.rest : m.rest * (1.0f - std::exp(-dt * 8.0f));
            if (length < 0.5f || (m.state == State::None && (glide & 1)))
                m.away = false;
            else
            {
                position = position + part;
                m.rest = m.rest - part;
                m.last = m.last + part;
            }
        }
        CountMoving();
    }

    bool OnSetMotion(uintptr_t model, uint32_t motion, float start)
    {
        auto m = Find(model);
        if (!m)
            return false;
        m->savedMotion = uint16_t(motion);
        m->savedStart = start;
        return true;
    }

    void OnBlend(uintptr_t model)
    {
        auto m = Find(model);
        if (!m)
            return;
        // The command builder stopped updating the character: an event took over, or a level change
        if (++m->blends > 10 || m->bank < 0 || Field<uintptr_t>(model, ChMotionLists + m->bank * 4) != reinterpret_cast<uintptr_t>(m->resource))
        {
            End(*m, 4.0f);
            return;
        }
        if (m->state == State::Lie || m->state == State::Roll || m->arms > 0.0f)
            AimLying(*m);
    }
}

export namespace GroundMoves
{
    enum class Dodge { None, Forward, Back, Left, Right, Crouch };

    struct Input
    {
        float direction = 0.0f;  // the stick's way in the world (radians)
        float magnitude = 0.0f;
        bool moving = false;
        bool aim = false;        // held
        bool act = false;        // pressed: dive or crouch, or roll on the ground
        bool slide = false;      // the aim was pressed with the run button held
        bool run = false;        // held
        bool crawl = false;      // the keyboard's walk key is held: the direction keys crawl
        bool held = false;       // the stick is where it was when the slide began. The slide's way comes back in "direction"
        Dodge dodge = Dodge::None; // a key of its own was pressed
    };

    bool Enabled()
    {
        static auto& enabled = FixSettings().Int("MAIN.RE6Movement");
        return enabled != 0;
    }

    // The setting is on, the animations are there, and online the partner's side can show the moves
    bool Available()
    {
        return Enabled() && RE6Motions::Ready() && (!AimWalk::Online() || PartnerMoves::Connected());
    }

    // Every frame for each local character under the modern controls. True while a move plays: the stick belongs to it
    bool Update(uintptr_t ch, Input& input)
    {
        if (!Moving && !Enabled())
            return false;
        const auto index = Field<uint8_t>(ch, ChSlot);
        if (index > 3)
            return false;
        auto& m = Movers[index];
        if (m.ch != ch)
        {
            Forget(m);
            m.ch = ch;
        }
        const float dt = Tick(m);
        const float yaw = GetYaw(ch), turnedBy = Wrap(yaw - m.yaw);
        if (dt > 0.0f)
            m.yawSpeed += (std::clamp(turnedBy / dt, -6.0f, 6.0f) - m.yawSpeed) * std::min(dt * 10.0f, 1.0f);

        const auto action = Field<uint32_t>(ch, ChActionId);
        const bool allowed = Available() && Free(ch, m.state);
        const bool aimAction = action >= 0x1B && action <= 0x21;
        const bool knife = KnifeAction(action);
        const float relative = Wrap(input.direction - yaw);
        if (!allowed)
            End(m, 4.0f);
        else if (m.state != State::None)
        {
            const auto slot = AimWalk::SlotAt(ch, AimWalk::LegSlot);
            if (Field<uint16_t>(slot, SlotMotion) != m.clip)
                Play(m, m.move, 0.0f, m.rate, m.frame);
            else
                TurnStep(m);
            Advance(m, Field<float>(slot, SlotFrame));
            Field<float>(slot, SlotWeight) = 1.0f;
            const float frames = Field<float>(slot, SlotFrames);
            const bool ended = m.frame >= frames - 1.5f;
            const auto lie = [&](float blend)
            {
                m.state = State::Lie;
                Play(m, Move::Lie, blend);
            };
            const auto roll = [&](uint32_t move, float way)
            {
                m.state = State::Roll;
                m.direction = Wrap(yaw + way);
                Play(m, move, BlendFrames, move == Move::RollBack ? 1.0f : SideRollRate);
            };

            if (m.face != 0.0f)
            {
                const float step = std::clamp(m.face, -FaceTurn * dt, FaceTurn * dt);
                Turn(m, step);
                m.face -= step;
            }

            switch (m.state)
            {
            case State::Dive:
                if ((!input.aim || knife) && m.frame > m.list->movingFrames[m.move])
                    StandUp(m, input.moving && !input.aim, relative);
                else if (ended)
                    lie(12.0f);
                break;
            case State::Slide:
            {
                if (m.move == Move::SlideTurn)
                {
                    if (!input.aim && m.frame > m.list->movingFrames[m.move])
                        StandUp(m, input.moving, relative);
                    else if (ended)
                        lie(12.0f);
                    break;
                }
                // The stick back doesn't steer: early enough it turns the character round
                const bool back = input.moving && !input.held && std::fabs(Wrap(input.direction - m.direction)) >= StickBack && m.frame < SlideTurnEnd;
                if (back && input.aim && m.frame >= SlideLeave)
                {
                    m.face = Wrap(m.direction - yaw);
                    Play(m, Move::SlideTurn, BlendFrames);
                    break;
                }
                // Steered by the aim, which turns the character, and by the stick, which turns both
                m.way = back ? m.direction : input.moving && !input.held ? input.direction : m.way + turnedBy;
                const float step = std::clamp(Wrap(m.way - m.direction), -SlideSteer * dt, SlideSteer * dt);
                m.direction = Wrap(m.direction + step);
                if (input.moving && !input.held && !back && std::fabs(relative) > StickAhead)
                    Turn(m, step);
                if (input.held)
                    input.direction = m.direction;

                if (input.aim)
                {
                    if (ended)
                        lie(12.0f);
                }
                else if (m.frame >= SlideLeave && input.moving && input.run)
                {
                    m.state = State::SlideStand;
                    Play(m, Move::SlideStand, BlendFrames);
                }
                else if (m.frame >= SlideLeave && input.moving)
                    StandUp(m, true, Wrap(input.direction - yaw));
                else if (m.frame > m.list->movingFrames[Move::Slide])
                    StandUp(m, false, 0.0f);
                break;
            }
            case State::Lie:
            {
                const bool side = std::fabs(std::sin(relative)) > 0.5f;
                if (!input.aim)
                    StandUp(m, input.moving, relative);
                else if (input.dodge == Dodge::Left || input.dodge == Dodge::Right || input.dodge == Dodge::Back)
                {
                    const auto move = input.dodge == Dodge::Left ? Move::RollLeft : input.dodge == Dodge::Right ? Move::RollRight : Move::RollBack;
                    roll(move, ClipAngle(move));
                }
                else if (input.act && input.moving && side)
                    roll(relative > 0.0f ? Move::RollLeft : Move::RollRight, relative);
                else if (Flicked(m, input.moving && !input.crawl, relative, input.magnitude, dt) && std::fabs(m.pressWay) > Pi * 0.25f)
                    roll(Nearest(m.pressWay, Move::RollLeft, Move::RollBack, Move::RollLeft, Move::RollRight), m.pressWay);
                else
                {
                    const bool crawl = input.moving && !(m.pressing && std::fabs(relative) > Pi * 0.25f);
                    if (crawl)
                        m.direction = input.direction;
                    Lying(m, crawl, relative, input.magnitude);
                }
                break;
            }
            case State::Roll:
                if (ended)
                    lie(12.0f);
                break;
            case State::RunUp:
            case State::SlideStand:
                // The walk or run begins under the last steps
                m.leaving = m.frame > frames * 0.6f && input.moving && !input.aim;
                if (ended || m.frame > frames * (m.leaving ? 0.8f : 0.7f))
                    End(m, 12.0f);
                break;
            case State::GetUp:
                // The last steps give way to the stick or the aim
                if (ended || (m.frame > frames * 0.7f && (input.moving || input.aim)))
                    End(m, 12.0f);
                break;
            case State::Crouch:
                if (ended)
                    End(m, 12.0f);
                break;
            default:
                break;
            }
        }

        if (allowed && m.state == State::None && (aimAction || knife || action <= 8))
        {
            const auto dive = [&](uint32_t move, float direction)
            {
                // The game's own dodge jumps back with the knife
                if (!knife || move != Move::DiveBack)
                    Begin(m, State::Dive, move, direction);
            };
            switch (input.dodge)
            {
            case Dodge::Forward:
                dive(Move::DiveForward, yaw);
                break;
            case Dodge::Back:
                dive(Move::DiveBack, yaw + Pi);
                break;
            case Dodge::Left:
                dive(Move::DiveLeft, yaw + Pi * 0.5f);
                break;
            case Dodge::Right:
                dive(Move::DiveRight, yaw - Pi * 0.5f);
                break;
            default:
                if (input.slide && input.moving)
                {
                    if (Begin(m, State::Slide, Move::Slide, input.direction))
                    {
                        m.way = input.direction;
                        m.face = relative;
                    }
                }
                else if ((input.dodge == Dodge::Crouch && !knife) || (input.act && !input.moving && aimAction && input.aim))
                {
                    if (Begin(m, State::Crouch, Move::Crouch, yaw))
                        m.turned = false;
                }
                else if (input.act && input.moving && (aimAction || knife) && input.aim)
                    dive(Nearest(relative, Move::DiveForward, Move::DiveBack, Move::DiveLeft, Move::DiveRight), input.direction);
                break;
            }
        }
        m.yaw = GetYaw(ch);

        // The arms follow the aim on the ground, the camera comes down with the body
        const bool aiming = HasArms(m) && aimAction && action != ActAimEnd;
        ShowArms(m, aiming, dt);
        const bool down = m.state == State::Dive || m.state == State::Lie || m.state == State::Roll || (m.state == State::Slide && aiming);
        const float drop = down ? LieDrop : m.state == State::Slide ? SlideDrop : m.state == State::Crouch ? CrouchDrop : 0.0f;
        const float ease = 1.0f - std::exp(-dt * 7.0f);
        m.drop += (drop - m.drop) * ease;
        m.back += ((down ? LieBack : 0.0f) - m.back) * ease;
        if (drop == 0.0f && m.drop < 0.5f)
            m.drop = m.back = 0.0f;

        CountMoving();
        return m.state != State::None && !m.leaving;
    }

    // Every frame for each player character: the moves of both sides online
    void UpdatePartner(uintptr_t ch)
    {
        const bool enabled = Enabled();
        if (!enabled && !Moving && !PartnerMoves::Announced())
            return;
        const auto index = Field<uint8_t>(ch, ChSlot);
        if (index > 3)
            return;
        const auto control = Field<uint32_t>(ch, ChNetControl);
        if (control == 0)
        {
            PartnerMoves::Tick(enabled && RE6Motions::Ready());
            if (Movers[index].ch == ch && PartnerMoves::Connected())
                Tell(Movers[index]);
            return;
        }
        auto& m = Movers[index];
        if (control == 2)
        {
            if (m.ch != ch)
            {
                Forget(m);
                m.ch = ch;
            }
            m.partner = true;
            Follow(m);
        }
        else if (m.partner && m.ch == ch)
        {
            // The partner left, the AI has the character
            End(m, 12.0f);
            m.partner = m.away = false;
            CountMoving();
        }
    }

    // The part of a dive or slide that covers ground: hits pass the character
    bool Protected(uintptr_t ch)
    {
        const auto m = Find(ch);
        return m && (m->state == State::Dive || m->state == State::Slide) && m->frame <= m->list->movingFrames[m->move];
    }

    // In any of these moves
    bool Active(uintptr_t ch)
    {
        return Find(ch) != nullptr;
    }

    // In the middle of a move that has the arms: no shots or other buttons then
    bool Busy(uintptr_t ch)
    {
        const auto m = Find(ch);
        return m && m->state != State::Lie && !m->aiming && !m->leaving;
    }

    // A light hit on the ground: the character stays down, so the view for a standing character's reaction doesn't fit
    bool HitLying(uintptr_t ch)
    {
        const auto m = Find(ch);
        return m && m->state != State::None && Field<uint32_t>(ch, ChActionId) == ActDamage;
    }

    struct View
    {
        float drop = 0.0f, back = 0.0f; // centimetres
    };

    // How far the camera comes down and back for a character near the ground
    View CameraView(uintptr_t ch)
    {
        if (!Moving)
            return {};
        for (auto& m : Movers)
        {
            if (m.ch == ch)
                return { m.drop, m.back };
        }
        return {};
    }

    void Init()
    {
        auto pattern = hook::pattern("68 ? ? ? ? 83 EC 08 D9 5C 24 04 8D 94 24 ? ? ? ? D9 44 24 60 D9 1C 24 57 52 E8");
        SampleRotation = (SampleFn)injector::GetBranchDestination(pattern.get_first(28)).as_int();
        AimWalk::SetOverlay(OnSetMotion, OnBlend);
        PartnerMoves::Init();
        FixSettings().Availability("MAIN.RE6Movement", [](std::string_view) { return RE6Motions::Installed(); });
        // The motions load ahead of the first move
        const auto load = []
        {
            if (Enabled())
                RE6Motions::Ready();
        };
        load();
        FixSettings().OnChange("MAIN.RE6Movement", load);
    }
}
