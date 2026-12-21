module;

#include "stdafx.h"

export module Simulation;

import Engine;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif

// Physics and cloth were tuned for 30 frames per second.
//
// Physics (Havok) steps 1/60 s at a time and catches up with the frame time: two steps a frame at 30 fps, one at 60,
// and above 60 one step every second or third frame. Whatever moves with the physics (Aiden, the L-Train carriages,
// cars) then moves unevenly from frame to frame. The world has its own mode for a variable
// step: each update takes a set number of equal steps of the frame time. The number is set every frame to the fewest
// steps that keep each of them within 1/60 s: two at 30 fps, one at 60 and above, as many steps as before but always
// one step a frame when the frame is shorter.
//
// Cloth (coats, the clothes of passers-by) takes one step of 1/30 s each frame, whatever the frame time: at 60 fps it
// moves twice as fast, and faster still above. It takes its 1/30 s steps when the time has come for them instead, and
// on the frames in between it shows the cloth between its last two steps.
//
// Cloth is kept in the space of its character. Each frame the game hands it how far the character moves in a step,
// from its speed and turn, and each call moves the cloth by that much: this is what makes cloth trail behind as Aiden
// walks, runs and turns. The call that only shows the cloth takes no move, or the cloth would be shown a step behind
// the character.
//
// A step that puts the cloth back on its character (after a camera cut in a cutscene) is shown as it is, without the
// shape from before it. The call that only shows the cloth leaves the speeds of the last step in the particles, so a
// step from what was shown moves on as the cloth did. A pause doesn't count as time the character went unseen.

namespace Physics
{
    // CPhysWorld
    constexpr ptrdiff_t pWorld = 0x120;
    // The Havok world
    constexpr ptrdiff_t nVariableSteps = 0x778; // 0: steps of 1/60 s that catch up with the time; else: this many equal steps of the frame time

    constexpr float Step = 1.0f / 60.0f;

    uint8_t** ppPhysWorld = nullptr;

    void (*Update)(void* system, float timeStep) = nullptr;

    uint32_t StepsFor(float timeStep)
    {
        // A frame a little longer than the step (at 60 fps the frame time wobbles around it) still takes one step
        return std::max(1u, uint32_t(std::ceil(timeStep / Step - 0.1f)));
    }
}

namespace Cloth
{
    // The job data of SecondaryMotionUpdate
    constexpr ptrdiff_t pInstance = 0x00;
    constexpr ptrdiff_t pDescriptors = 0x90;
    constexpr ptrdiff_t nDescriptors = 0xA0;
    constexpr ptrdiff_t pCollisions = 0xB0;
    constexpr ptrdiff_t nMoveCollisions = 0xB8;
    constexpr size_t DescriptorSize = 0x170;
    // A descriptor: one piece of cloth
    constexpr ptrdiff_t pParticles = 0x90;
    constexpr ptrdiff_t nParticles = 0x98;
    constexpr size_t ParticleSize = 64; // position, the position before the step, the velocity, then flags
    // The instance: the cloth of one character
    constexpr ptrdiff_t fStep = 0x130;     // the time of a step, 1/30 s
    constexpr ptrdiff_t fTimeStep = 0x134; // the time of the frame
    constexpr ptrdiff_t mMove = 0x80;      // how far the character moves in a step, in its own space: rows x, y, z and the shift

    // The step the call that only shows the cloth takes: the simulation stands still
    constexpr float StillStep = 1.0f / 10000.0f;
    // At 30 fps the frame time wobbles around the step; a step this little early comes on time
    constexpr float Early = 0.1f;
    // The most steps a frame takes; a longer frame drops the rest
    constexpr int MaxSteps = 4;
    // The state of a character not seen for this long, in milliseconds of running cloth, is dropped
    constexpr uint64_t DropAfter = 2000;
    // A gap this long between two cloth updates is a pause, not running time
    constexpr uint64_t PauseAfter = 500;
    // The particle after its position: the position before the step, the velocity, the flags
    constexpr size_t PositionSize = 16;
    // Asks the next step to put the cloth back on the character instead of simulating it (after a camera cut in a
    // cutscene, for one): 2 always, 1 with the character's move
    constexpr ptrdiff_t nPutBack = 0x153;
    constexpr ptrdiff_t bMove = 0x150;
    // Before the job starts the game can already have moved the particles and their velocities to a new pose.
    constexpr ptrdiff_t bReposed = 0x152;

    void** pUpdateFn = nullptr; // where the job looks up its function
    void (*Update)(uint8_t** job) = nullptr;

    struct Piece
    {
        uint8_t* particles;
        uint32_t count;
    };

    struct State
    {
        std::vector<Piece> pieces;
        std::vector<uint8_t> current; // the particles after the last step
        std::vector<float> previous;  // the positions after the step before
        float fSinceStep = 0.0f;      // the time of the frame less the time of the last step: the steps run up to a step ahead
        bool bShown = false;          // the particles hold what was shown, not the last step
        std::atomic<uint64_t> nSeenAt = 0;
    };

    std::mutex mutex;
    std::unordered_map<uint8_t*, std::shared_ptr<State>> states;

    // The time the cloth has run, without the time the game was paused
    std::atomic<uint64_t> nLastUpdateAt = 0;
    std::atomic<uint64_t> nRunTime = 0;

    uint64_t RunTime()
    {
        auto now = GetTickCount64();
        auto last = nLastUpdateAt.exchange(now);
        if (last && now - last < PauseAfter)
            nRunTime += now - last;
        return nRunTime;
    }

    std::vector<Piece> PiecesOf(uint8_t* data)
    {
        std::vector<Piece> pieces;
        auto descriptors = *reinterpret_cast<uint8_t**>(data + pDescriptors);
        auto count = *reinterpret_cast<uint32_t*>(data + nDescriptors);
        for (uint32_t i = 0; i < count; i++)
        {
            auto descriptor = descriptors + i * DescriptorSize;
            pieces.push_back({ *reinterpret_cast<uint8_t**>(descriptor + pParticles), *reinterpret_cast<uint32_t*>(descriptor + nParticles) });
        }
        return pieces;
    }

    template<class F>
    void ForEachParticle(const State& state, F&& f)
    {
        size_t index = 0;
        for (auto& piece : state.pieces)
        {
            for (uint32_t i = 0; i < piece.count; i++)
                f(piece.particles + i * ParticleSize, index++);
        }
    }

    void Save(State& state)
    {
        ForEachParticle(state, [&](uint8_t* particle, size_t index)
        {
            std::memcpy(&state.current[index * ParticleSize], particle, ParticleSize);
        });
    }

    void Restore(const State& state)
    {
        ForEachParticle(state, [&](uint8_t* particle, size_t index)
        {
            std::memcpy(particle, &state.current[index * ParticleSize], ParticleSize);
        });
    }

    void KeepPositions(State& state)
    {
        ForEachParticle(state, [&](uint8_t*, size_t index)
        {
            std::memcpy(&state.previous[index * 4], &state.current[index * ParticleSize], 4 * sizeof(float));
        });
    }

    // Puts what the last step left after the positions back into the particles: a step that starts from what was
    // shown (a character whose state was dropped) starts from the speeds of the last step, not of the step that stood
    // still
    void RestoreAfterPositions(const State& state)
    {
        ForEachParticle(state, [&](uint8_t* particle, size_t index)
        {
            std::memcpy(particle + PositionSize, &state.current[index * ParticleSize + PositionSize], ParticleSize - PositionSize);
        });
    }

    // Puts the positions between the step before and the last one into the particles
    void Blend(const State& state, float t)
    {
        ForEachParticle(state, [&](uint8_t* particle, size_t index)
        {
            auto position = reinterpret_cast<float*>(particle);
            auto before = &state.previous[index * 4];
            auto after = reinterpret_cast<const float*>(&state.current[index * ParticleSize]);
            for (int k = 0; k < 3; k++)
                position[k] = before[k] + (after[k] - before[k]) * t;
        });
    }

    struct Matrix
    {
        float m[4][4];
    };

    constexpr Matrix Unmoved{ { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };

    std::shared_ptr<State> StateOf(uint8_t* instance)
    {
        std::scoped_lock lock(mutex);
        auto& state = states[instance];
        if (!state)
            state = std::make_shared<State>();
        return state;
    }

    void DropUnseen()
    {
        auto now = nRunTime.load();
        std::scoped_lock lock(mutex);
        std::erase_if(states, [&](const auto& entry) { return now - entry.second->nSeenAt > DropAfter; });
    }

    // SecondaryMotionUpdate: simulates the cloth of one character, on the job threads
    void OnUpdate(uint8_t** job)
    {
        auto data = *job;
        auto instance = *reinterpret_cast<uint8_t**>(data + pInstance);
        auto& step = *reinterpret_cast<float*>(instance + fStep);
        float timeStep = *reinterpret_cast<float*>(instance + fTimeStep);
        if (step <= 0.0f)
            return Update(job);

        auto state = StateOf(instance);
        auto now = RunTime();
        auto pieces = PiecesOf(data);
        bool other = pieces.size() != state->pieces.size() ||
            !std::ranges::equal(pieces, state->pieces, [](const Piece& a, const Piece& b) { return a.particles == b.particles && a.count == b.count; });
        // Riding keeps the low bit set. The game only acts on it when it has collisions for the move.
        auto collisions = *reinterpret_cast<uint8_t**>(data + pCollisions);
        bool putBack = (instance[nPutBack] & 2) || ((instance[nPutBack] & 1) && instance[bMove] &&
            *reinterpret_cast<uint32_t*>(collisions + nMoveCollisions));
        bool reposed = instance[bReposed] != 0;
        bool fresh = other || now - state->nSeenAt > DropAfter || putBack || reposed;
        state->nSeenAt = now;
        if (fresh)
        {
            // A character seen for the first time, with other cloth, or whose cloth is put back on it: one step as the
            // game takes it, shown as it is
            if (state->bShown && !other && !reposed)
                Restore(*state);
            state->pieces = std::move(pieces);
            size_t count = 0;
            for (auto& piece : state->pieces)
                count += piece.count;
            state->current.resize(count * ParticleSize);
            state->previous.resize(count * 4);
            state->fSinceStep = 0.0f;
            state->bShown = false;
            Update(job);
            Save(*state);
            KeepPositions(*state);
            return;
        }

        if (state->bShown)
            Restore(*state);

        state->fSinceStep += std::clamp(timeStep, 0.0f, MaxSteps * step);
        int steps = 0;
        while (state->fSinceStep > Early * step && steps < MaxSteps)
        {
            KeepPositions(*state);
            Update(job);
            Save(*state);
            state->fSinceStep -= step;
            steps++;
        }
        state->fSinceStep = std::clamp(state->fSinceStep, -step, Early * step);

        // The time of the frame lies this far from the step before towards the last one. The cloth is shown by the
        // simulation, at the end of a step: a step that stands still shows the blend, on every frame alike.
        float t = std::min(1.0f + state->fSinceStep / step, 1.0f);
        Blend(*state, t);
        auto fullStep = step;
        auto& move = *reinterpret_cast<Matrix*>(instance + mMove);
        auto stepMove = move;
        step = StillStep;
        move = Unmoved;
        Update(job);
        step = fullStep;
        move = stepMove;
        RestoreAfterPositions(*state);
        state->bShown = true;
    }

    // The game sets the job's function the first time it needs it
    void Hook()
    {
        if (*pUpdateFn == reinterpret_cast<void*>(Update))
            *pUpdateFn = reinterpret_cast<void*>(OnUpdate);
    }
}

namespace Physics
{
    // Updates the physics with the time of the frame, on the main thread
    void OnUpdate(void* system, float timeStep)
    {
        if (auto physWorld = *ppPhysWorld)
            *reinterpret_cast<uint32_t*>(*reinterpret_cast<uint8_t**>(physWorld + pWorld) + nVariableSteps) = StepsFor(timeStep);

        Cloth::Hook();
        static uint64_t nDroppedAt = 0;
        if (GetTickCount64() - nDroppedAt > Cloth::DropAfter)
        {
            nDroppedAt = GetTickCount64();
            Cloth::DropUnseen();
        }

        Update(system, timeStep);
#ifdef ASI_OVERLAY
        DeveloperOverlay::Tick(timeStep);
#endif
    }
}

class Simulation
{
public:
    Simulation()
    {
        WFP::onInitEventAsync() += []()
        {
            // The physics update of the game's frame: the world it updates is the operand of the mov rcx
            auto update = Engine::Pattern("40 53 48 83 EC 30 48 83 79 28 00 0F 29 74 24 20 48 8B D9 0F 28 F1 75 3B BA 10 00 00 00 B9 80 02 00 00");
            auto world = Engine::Pattern("48 8B 53 28 48 8B 0D ? ? ? ? 0F 28 D6 E8");
            Physics::ppPhysWorld = reinterpret_cast<uint8_t**>(world.get_first<uint8_t>(11) + *world.get_first<int32_t>(7));

            // The static that names the job SecondaryMotionUpdate sets the function it runs: lea of the name, then of
            // the function, then the mov of it to where the job looks it up
            auto names = Engine::Pattern("48 8D 15 ? ? ? ? 48 8B CB 89 05 ? ? ? ? E8 ? ? ? ? 4C 8D 1D ? ? ? ? 48 8D 05 ? ? ? ? 48 8D 0D ? ? ? ? 4C 89 1D ? ? ? ? 48 89 05");
            auto target = [](uint8_t* instruction, size_t at, size_t size) { return instruction + size + *reinterpret_cast<int32_t*>(instruction + at); };
            for (size_t i = 0; i < names.size() && !Cloth::pUpdateFn; i++)
            {
                auto code = names.get(i).get<uint8_t>();
                if (std::string_view(reinterpret_cast<const char*>(target(code, 3, 7))) == "SecondaryMotionUpdate")
                {
                    Cloth::Update = reinterpret_cast<void (*)(uint8_t**)>(target(code + 28, 3, 7));
                    Cloth::pUpdateFn = reinterpret_cast<void**>(target(code + 49, 3, 7));
                }
            }
            if (!Cloth::pUpdateFn)
                throw std::runtime_error("SecondaryMotionUpdate not found");

            Engine::Virtual virtuals[] = { { update.get_first(), 1, reinterpret_cast<void*>(Physics::OnUpdate), reinterpret_cast<void**>(&Physics::Update) } };
            Engine::ReplaceVirtuals(virtuals);
        };
    }
} Simulation;
