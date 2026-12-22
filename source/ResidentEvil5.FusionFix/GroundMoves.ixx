module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module GroundMoves;

import AimWalk;
import MotionMath;
import RE6Motions;

// MAIN.RE6Movement (live, with MAIN.ModernControls): dives, the slide, lying, rolling and crawling on the ground with
// the animations of the player's own Resident Evil 6.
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
// Not in online sessions: the partner's game would not see the moves.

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
    constexpr uint32_t ChHp = 0x1364;
    constexpr uint32_t ChStateFlags = 0x2D8C;
    constexpr uint32_t ChSlot = 0x2D9C;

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

    constexpr uint32_t ActRun = 0x05;
    constexpr uint32_t ActTurn180 = 0x09;
    constexpr uint32_t ActAimEnd = 0x1D;
    constexpr uint32_t ActCommand = 0x81;
    constexpr uint32_t ActDamage = 0x85;

    constexpr float BlendFrames = 8.0f;
    constexpr float LieDrop = 82.0f;   // how far the aim camera comes down, in centimetres
    constexpr float LieBack = 65.0f;   // and back, behind the head
    constexpr float SlideDrop = 45.0f;
    constexpr float LowestAim = -0.1f;  // radians: the arms' lowest angle on the ground
    constexpr float AimLift = 12.0f;    // centimetres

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

    enum class State { None, Dive, Slide, SlideStand, Lie, Roll, GetUp };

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
        m.frame = start;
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
        AimWalk::PlaySlot(m.ch, AimWalk::LegSlot, m.savedMotion, blend, m.savedStart, 1.0f, 0);
    }

    void Forget(Mover& m)
    {
        m.state = State::None;
        m.ch = 0;
        m.bank = -1;
        m.drop = m.back = 0.0f;
        m.clip = 0xFFFF;
    }

    bool Begin(Mover& m, State state, uint32_t move, float direction)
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
        if (!Play(m, move, BlendFrames))
            return false;
        m.state = state;
        m.arms = 0.0f;
        m.blends = 0;
        return true;
    }

    // The game's actions a move goes on over: standing about, the gun's aim, shot, reload and switch, a call to
    // the partner and the light flinch
    bool Underlying(uint32_t action)
    {
        return action <= ActTurn180 || (action >= 0x1B && action <= 0x21) || action == ActCommand || action == ActDamage;
    }

    // The angle in the character's space a move's own animation goes to
    float ClipAngle(uint32_t move)
    {
        switch (move)
        {
        case Move::DiveBack:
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
    struct Input
    {
        float direction = 0.0f;  // the stick's way in the world (radians)
        float magnitude = 0.0f;
        bool moving = false;
        bool aim = false;        // held
        bool act = false;        // pressed: dive, or roll on the ground
        bool slide = false;      // pressed
    };

    bool Enabled()
    {
        static auto& enabled = FixSettings().Int("MAIN.RE6Movement");
        return enabled != 0;
    }

    // Every frame for each local character under the modern controls. True while a move plays: the stick belongs to it
    bool Update(uintptr_t ch, const Input& input)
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
        const bool ready = Enabled() && RE6Motions::Ready();
        const double now = Now();
        const float dt = m.lastTime > 0.0 ? float(std::clamp(now - m.lastTime, 0.0, 0.1)) : 0.0f;
        m.lastTime = now;
        m.blends = 0;
        const float yaw = GetYaw(ch);
        if (dt > 0.0f)
            m.yawSpeed += (std::clamp(Wrap(yaw - m.yaw) / dt, -6.0f, 6.0f) - m.yawSpeed) * std::min(dt * 10.0f, 1.0f);
        m.yaw = yaw;

        const auto action = Field<uint32_t>(ch, ChActionId);
        const bool allowed = ready && Underlying(action) && Field<int16_t>(ch, ChHp) > 0 && !(Field<uint32_t>(ch, ChStateFlags) & 0x4F00) && !AimWalk::Online();
        const float relative = Wrap(input.direction - yaw);
        if (!allowed)
            End(m, 4.0f);
        else if (m.state == State::None)
        {
            if (input.act && input.moving && action >= 0x1B && action <= 0x21 && input.aim)
                Begin(m, State::Dive, Nearest(relative, Move::DiveForward, Move::DiveBack, Move::DiveLeft, Move::DiveRight), input.direction);
            else if (input.slide && action == ActRun)
                Begin(m, State::Slide, Move::Slide, input.moving ? input.direction : yaw);
        }
        else
        {
            const auto slot = AimWalk::SlotAt(ch, AimWalk::LegSlot);
            if (Field<uint16_t>(slot, SlotMotion) != m.clip)
                Play(m, m.move, 0.0f, 1.0f, m.frame);
            else
                TurnStep(m);
            m.frame = Field<float>(slot, SlotFrame);
            Field<float>(slot, SlotWeight) = 1.0f;
            const float frames = Field<float>(slot, SlotFrames);
            const bool ended = m.frame >= frames - 1.5f;
            const auto lie = [&](float blend)
            {
                m.state = State::Lie;
                Play(m, Move::Lie, blend);
            };

            switch (m.state)
            {
            case State::Dive:
                if (ended)
                    lie(12.0f);
                break;
            case State::Slide:
                // Aiming stays on the ground; otherwise the character comes up from the slide and runs on
                if (ended && input.aim)
                    lie(12.0f);
                else if (ended || (!input.aim && m.frame > m.list->movingFrames[Move::Slide]))
                {
                    m.state = State::SlideStand;
                    Play(m, Move::SlideStand, BlendFrames);
                }
                break;
            case State::Lie:
                if (!input.aim)
                {
                    m.state = State::GetUp;
                    m.turned = false;
                    Play(m, Move::GetUp, BlendFrames);
                }
                else if (input.act && input.moving && std::fabs(std::sin(relative)) > 0.5f)
                {
                    m.state = State::Roll;
                    m.direction = input.direction;
                    Play(m, std::sin(relative) > 0.0f ? Move::RollLeft : Move::RollRight, BlendFrames);
                }
                else
                {
                    if (input.moving)
                        m.direction = input.direction;
                    Lying(m, input.moving, relative, input.magnitude);
                }
                break;
            case State::Roll:
                if (ended)
                    lie(12.0f);
                break;
            case State::SlideStand:
            case State::GetUp:
                // The last steps give way to the stick or the aim
                if (ended || (m.frame > frames * 0.7f && (input.moving || input.aim)))
                    End(m, 12.0f);
                break;
            default:
                break;
            }
        }

        // The arms follow the aim on the ground, the camera comes down with the body
        const bool aiming = m.state == State::Lie && action >= 0x1B && action <= 0x21 && action != ActAimEnd;
        m.arms = std::clamp(m.arms + (aiming ? dt : -dt) / 0.18f, 0.0f, 1.0f);
        const bool down = m.state == State::Dive || m.state == State::Lie || m.state == State::Roll;
        const float drop = down ? LieDrop : m.state == State::Slide ? SlideDrop : 0.0f;
        const float ease = 1.0f - std::exp(-dt * 7.0f);
        m.drop += (drop - m.drop) * ease;
        m.back += ((down ? LieBack : 0.0f) - m.back) * ease;
        if (drop == 0.0f && m.drop < 0.5f)
            m.drop = m.back = 0.0f;

        Moving = 0;
        for (auto& mover : Movers)
            Moving += mover.state != State::None || mover.drop > 0.0f;
        return m.state != State::None;
    }

    // The part of a dive or slide that covers ground: hits pass the character
    bool Protected(uintptr_t ch)
    {
        const auto m = Find(ch);
        return m && (m->state == State::Dive || m->state == State::Slide) && m->frame <= m->list->movingFrames[m->move];
    }

    // In the middle of a move that has the arms: no shots or other buttons then
    bool Busy(uintptr_t ch)
    {
        const auto m = Find(ch);
        return m && m->state != State::Lie;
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
