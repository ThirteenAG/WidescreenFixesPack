module;

#include <stdafx.h>

export module NOSTrailFix;

import ComVars;

// The NOS trail is drawn from the car's last positions, one per rendered frame: segments between them that cover the
// last frames of movement. The game is made for 60 FPS, so the trail's length was the movement of a fixed number of
// 1/60 s frames there: shorter at higher frame rates and longer at lower ones. Scaling the segments by the frame
// rate kept the length, but moved the newer segments ahead of the car above 60 FPS and split the trail below it.
// Each segment now covers the part of the trail that it covers at 60 FPS, at any frame rate: the positions are taken
// from the recorded ones by the time they were recorded at, and older ones are continued along the oldest movement.
namespace NOSTrail
{
    constexpr double FrameTime = 1.0 / 60.0;
    constexpr int MaxSlots = 8;

    // CarRenderInfo: the ring of the last positions (vector4), its newest slot and its size
    constexpr uintptr_t PositionsOffset = 0x300;
    constexpr uintptr_t NewestOffset = 0x330;
    constexpr uintptr_t SlotsOffset = 0x332;

    // The time each car's positions were recorded at, by slot
    std::unordered_map<uintptr_t, std::array<double, MaxSlots>> RecordTimes;

    // The start of the segment the game draws now
    bVector3 Start;

    double Now()
    {
        static const double frequency = []() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return static_cast<double>(f.QuadPart); }();
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return static_cast<double>(now.QuadPart) / frequency;
    }

    int Slots(uintptr_t car)
    {
        return std::clamp<int>(*reinterpret_cast<int16_t*>(car + SlotsOffset), 1, MaxSlots);
    }

    int Newest(uintptr_t car)
    {
        return *reinterpret_cast<int16_t*>(car + NewestOffset);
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
        int slots = Slots(car);
        int newest = Newest(car);
        auto frameAge = [=](int slot) { return ((newest - slot + slots) % slots) * FrameTime; };

        // The samples by their age; a slot without a time from the last half second is left out
        Sample samples[MaxSlots];
        int count = 0;
        if (auto times = RecordTimes.find(car); times != RecordTimes.end())
        {
            double now = times->second[newest];
            for (int i = 0; i < slots; ++i)
            {
                int slot = (newest - i + slots) % slots;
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
            // A car's position is recorded: edi = its render info
            static auto RecordHook = safetyhook::create_mid(hook::pattern("89 10 D9 58 04 D9 58 08 8B 5B 34").get_first(2), [](SafetyHookContext& regs)
            {
                int newest = NOSTrail::Newest(regs.edi);
                if (newest >= 0 && newest < NOSTrail::MaxSlots)
                    NOSTrail::RecordTimes[regs.edi][newest] = NOSTrail::Now();
            });

            // A segment's start: esi = its start position, edx = its end position, edi = the car's render info,
            // esp + 0x40 = its movement
            auto pattern = hook::pattern("EB ? 8D 9B ? ? ? ? 40");
            injector::MakeNOP(pattern.get_first(0), 8, true);
            static auto SegmentHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                constexpr uintptr_t positions = NOSTrail::PositionsOffset;
                int startSlot = static_cast<int>((regs.esi - regs.edi - positions) / 0x10);
                int endSlot = static_cast<int>((regs.edx - regs.edi - positions) / 0x10);
                NOSTrail::Segment(regs.edi, startSlot, endSlot, *reinterpret_cast<bVector3*>(regs.esp + 0x40));
                regs.esi = reinterpret_cast<uintptr_t>(&NOSTrail::Start);
                regs.eax = 0;
            });
        };
    }
} NOSTrailFix;
