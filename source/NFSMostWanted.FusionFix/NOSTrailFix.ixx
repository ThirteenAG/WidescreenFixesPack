module;

#include <stdafx.h>

export module NOSTrailFix;

import ComVars;

// The NOS trail is drawn from the car's last three positions, one per rendered frame: three segments that cover the
// last two frames of movement. The game is made for 60 FPS, so the trail covered the last 1/30 s there: shorter at
// higher frame rates and longer at lower ones. Scaling the segments by the frame rate kept the length, but moved the
// newer segments ahead of the car above 60 FPS and split the trail below it. Each segment now covers the part of
// the last 1/30 s that it covers at 60 FPS, at any frame rate: the positions are taken from the recorded ones by
// their simulation time, and older ones are continued along the oldest movement.
namespace NOSTrail
{
    constexpr float FrameTime = 1.0f / 60.0f;
    constexpr int Slots = 3;

    // CarRenderInfo: the ring of the last positions (vector4) and its newest slot
    constexpr uintptr_t PositionsOffset = 0x1250;
    constexpr uintptr_t NewestOffset = 0x1280;

    GameRef<float> SimTime;

    // The simulation time each car's positions were recorded at, by slot
    std::unordered_map<uintptr_t, std::array<float, Slots>> RecordTimes;

    // The start of the segment the game draws now
    bVector3 Start;

    struct Sample
    {
        float age;
        const float* position;
    };

    const float* SlotPosition(uintptr_t car, int slot)
    {
        return reinterpret_cast<const float*>(car + PositionsOffset + slot * 0x10);
    }

    // The car's position the given time ago, from the samples (newest first, ages rising)
    bVector3 PositionAt(const Sample* samples, int count, float age)
    {
        int i = 1;
        while (i < count - 1 && samples[i].age < age)
            ++i;
        const auto& a = samples[i - 1];
        const auto& b = samples[i];
        float t = (age - a.age) / (b.age - a.age);
        return
        {
            a.position[0] + (b.position[0] - a.position[0]) * t,
            a.position[1] + (b.position[1] - a.position[1]) * t,
            a.position[2] + (b.position[2] - a.position[2]) * t,
        };
    }

    // A segment between two recorded slots: its start and its movement, for their ages at 60 FPS
    void Segment(uintptr_t car, int startSlot, int endSlot, bVector3& delta)
    {
        int newest = *reinterpret_cast<int32_t*>(car + NewestOffset);
        auto frameAge = [newest](int slot) { return static_cast<float>((newest - slot + Slots) % Slots) * FrameTime; };

        // The samples by their age in simulation time; a slot without a time from the last half second is left out
        Sample samples[Slots];
        int count = 0;
        if (auto times = RecordTimes.find(car); times != RecordTimes.end())
        {
            float now = times->second[newest];
            for (int i = 0; i < Slots; ++i)
            {
                int slot = (newest - i + Slots) % Slots;
                float age = now - times->second[slot];
                if (age < 0.0f || age > 0.5f || (count > 0 && age <= samples[count - 1].age))
                    break;
                samples[count++] = { age, SlotPosition(car, slot) };
            }
        }

        // Without time between the recordings (paused, or the car's first frames) the game's segment is kept
        if (count < 2)
        {
            Start = *reinterpret_cast<const bVector3*>(SlotPosition(car, startSlot));
            auto end = SlotPosition(car, endSlot);
            delta = { end[0] - Start.x, end[1] - Start.y, end[2] - Start.z };
            return;
        }

        Start = PositionAt(samples, count, frameAge(startSlot));
        auto end = PositionAt(samples, count, frameAge(endSlot));
        delta = { end.x - Start.x, end.y - Start.y, end.z - Start.z };
    }
}

class NOSTrailFix
{
public:
    NOSTrailFix()
    {
        WFP::onInitEventAsync() += []()
        {
            // The simulation time (Misc hooks the bytes after this part)
            NOSTrail::SimTime.SetAddress(*hook::pattern("D9 05 ? ? ? ? 8B 0D ? ? ? ? D8 46 1C 8B D8 A1 ? ? ? ? 41 D9 1D").get_first<float*>(2));

            // A car's position is recorded: edi = its render info
            static auto RecordHook = safetyhook::create_mid(hook::pattern("03 C7 D9 58 08 89 08 8B 76 38").get_first(), [](SafetyHookContext& regs)
            {
                int newest = *reinterpret_cast<int32_t*>(regs.edi + NOSTrail::NewestOffset);
                NOSTrail::RecordTimes[regs.edi][newest] = NOSTrail::SimTime;
            });

            // A segment's start: esi = its start position, edx = its end position, edi = the car's render info,
            // esp + 0x30 = its movement
            auto pattern = hook::pattern("EB ? 8D 9B ? ? ? ? 40");
            injector::MakeNOP(pattern.get_first(0), 8, true);
            static auto SegmentHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                constexpr uintptr_t positions = NOSTrail::PositionsOffset;
                int startSlot = static_cast<int>((regs.esi - regs.edi - positions) / 0x10);
                int endSlot = static_cast<int>((regs.edx - regs.edi - positions) / 0x10);
                NOSTrail::Segment(regs.edi, startSlot, endSlot, *reinterpret_cast<bVector3*>(regs.esp + 0x30));
                regs.esi = reinterpret_cast<uintptr_t>(&NOSTrail::Start);
                regs.eax = 0;
            });
        };
    }
} NOSTrailFix;
