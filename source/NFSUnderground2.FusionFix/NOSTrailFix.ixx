module;

#include <stdafx.h>

export module NOSTrailFix;

import ComVars;

// The NOS trail is drawn from the car's last three positions, which UpdateCarStreakingFlares records once per frame:
// three segments that cover the last two frames of movement. The game is made for 60 FPS, so the trail covered the
// last 1/30 s there: shorter at higher frame rates and longer at lower ones. Each segment now covers the part of the
// last 1/30 s that it covers at 60 FPS, at any frame rate: the positions are taken from the recorded ones by the
// time they were recorded at, and older ones are continued along the oldest movement.
namespace NOSTrail
{
    constexpr double FrameTime = 1.0 / 60.0;
    constexpr int Slots = 3;

    // CarRenderInfo: the ring of the last positions (vector4) and its newest slot
    constexpr uintptr_t PositionsOffset = 0x2150;
    constexpr uintptr_t NewestOffset = 0x2180;

    // The time each car's positions were recorded at, by slot
    std::unordered_map<uintptr_t, std::array<double, Slots>> RecordTimes;

    // The start of the segment the game draws now
    bVector3 Start;

    double Now()
    {
        static const double frequency = []() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return static_cast<double>(f.QuadPart); }();
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return static_cast<double>(now.QuadPart) / frequency;
    }

    int Newest(uintptr_t car)
    {
        return *reinterpret_cast<int32_t*>(car + NewestOffset);
    }

    const float* SlotPosition(uintptr_t car, int slot)
    {
        return reinterpret_cast<const float*>(car + PositionsOffset + slot * 0x10);
    }

    struct Sample
    {
        double age;
        const float* position;
    };

    // The car's position the given time ago, from the samples (newest first, ages rising)
    bVector3 PositionAt(const Sample* samples, int count, double age)
    {
        int i = 1;
        while (i < count - 1 && samples[i].age < age)
            ++i;
        const auto& a = samples[i - 1];
        const auto& b = samples[i];
        float t = static_cast<float>((age - a.age) / (b.age - a.age));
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
        int newest = Newest(car);
        auto frameAge = [newest](int slot) { return ((newest - slot + Slots) % Slots) * FrameTime; };

        // The samples by their age; a slot without a time from the last half second is left out
        Sample samples[Slots];
        int count = 0;
        if (auto times = RecordTimes.find(car); times != RecordTimes.end() && newest >= 0 && newest < Slots)
        {
            double now = times->second[newest];
            for (int i = 0; i < Slots; ++i)
            {
                int slot = (newest - i + Slots) % Slots;
                double age = now - times->second[slot];
                if (age < 0.0 || age > 0.5 || (count > 0 && age <= samples[count - 1].age))
                    break;
                samples[count++] = { age, SlotPosition(car, slot) };
            }
        }

        // Without time between the recordings (the car's first frames) the game's segment is kept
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
            // UpdateCarStreakingFlares records a car's position: esi = its render info
            static auto RecordHook = safetyhook::create_mid(hook::pattern("D9 59 04 89 11 D9 59 08 8B 3F").get_first(), [](SafetyHookContext& regs)
            {
                int newest = NOSTrail::Newest(regs.esi);
                if (newest >= 0 && newest < NOSTrail::Slots)
                    NOSTrail::RecordTimes[regs.esi][newest] = NOSTrail::Now();
            });

            // A segment's start, before its flares: esi = its start position, edx = its end position, edi = the
            // car's render info, esp + 0x30 = its movement
            static auto SegmentHook = safetyhook::create_mid(hook::pattern("D9 42 08 D8 66 08 D9 5C 24 38 0F 8E ? ? ? ? 40").get_first(10), [](SafetyHookContext& regs)
            {
                constexpr uintptr_t positions = NOSTrail::PositionsOffset;
                int startSlot = static_cast<int>((regs.esi - regs.edi - positions) / 0x10);
                int endSlot = static_cast<int>((regs.edx - regs.edi - positions) / 0x10);
                NOSTrail::Segment(regs.edi, startSlot, endSlot, *reinterpret_cast<bVector3*>(regs.esp + 0x30));
                regs.esi = reinterpret_cast<uintptr_t>(&NOSTrail::Start);
            });
        };
    }
} NOSTrailFix;
