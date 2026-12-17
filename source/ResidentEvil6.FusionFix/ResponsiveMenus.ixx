module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <algorithm>
#include <atomic>
#include <string_view>
#include <unordered_map>

export module ResponsiveMenus;

// MAIN.ResponsiveMenus (live): menu pages open and close almost at once.
//
// The menu screens are units that time their page fades, the blink of an accepted row and the wait before the next
// page with the game's time step (sMain: +0x70 step in frames, +0x10234 step in seconds; the unit's own step at +0x20).
// The hexagons that sweep between pages are screen models, 2D effects and schedulers that run on the same step. A page that waits
// for input asks for the OK or Back button, or any pad button, on every move; during a transition no page does. So
// while menu screens are up and none of them asked for input in the previous frame, the screens, the screen models and
// the 2D effects get a step several times longer, and a transition takes a few frames. While a page waits, everything
// keeps the normal step, so the cursor, the highlight, held directions and the background keep their pace. Sounds are
// requested by the screens as before.
//
// sUnit moves the units of a line one by one, or, on lines that move in parallel, queues them as jobs that its job
// threads run when the line ends. A unit with the longer step is moved on the main thread instead of being queued,
// with the step set around its move alone: no job runs then.

namespace
{
    template<class T>
    T& Field(uintptr_t object, uint32_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    constexpr float Speed = 6.0f;

    constexpr uint32_t StepFrames = 0x70;
    constexpr uint32_t StepSeconds = 0x10234;
    constexpr uint32_t UnitStep = 0x20;
    constexpr uint32_t UnitMove = 0x20;    // vtable slot 8

    GameRef<uintptr_t> sMain;

    SafetyHookMid FrameHook;
    SafetyHookMid MoveHook;
    SafetyHookMid MovedHook;
    SafetyHookMid QueueHook;
    SafetyHookMid JobHook;
    SafetyHookMid AcceptHook;
    SafetyHookMid BackHook;
    SafetyHookMid PadHook;
    uintptr_t Queued = 0;

    enum class Kind : uint8_t
    {
        Other,
        Screen,
        Effect,
    };

    // Main thread only (sUnit's move of a line)
    std::unordered_map<uintptr_t, Kind> Kinds;    // by vtable
    bool Scaled = false;
    uintptr_t ScaledUnit = 0;
    float Saved[3];

    // Per frame: whether menu screens moved and whether one of them asked for input (set on any thread)
    bool ScreensMoved = false;
    std::atomic<bool> InputAsked = false;
    bool Transition = false;
    thread_local uintptr_t Moving = 0;

    // Class name of the unit's run-time type (DTI: +4 name; vtable slot 4 returns it as "mov eax, dti; ret")
    Kind KindOf(uintptr_t unit)
    {
        auto vtable = Field<uintptr_t>(unit, 0);
        auto getDti = Field<uintptr_t>(vtable, 0x10);
        auto dti = Field<uint8_t>(getDti, 0) == 0xB8 && Field<uint8_t>(getDti, 5) == 0xC3 ? Field<uintptr_t>(getDti, 1) : 0;
        const std::string_view name = dti && Field<const char*>(dti, 4) ? Field<const char*>(dti, 4) : "";

        // The title, the main menu and its pages, the options, skills, records and extras
        static constexpr std::string_view Names[] = { "uIdTitle00", "uIdMenu", "uIdSkillSet10", "uIdExtra", "uIdRecord00",
            "uIdCustomize10", "uIdDogTagMenu", "uIdDogTagRecord" };
        static constexpr std::string_view Prefixes[] = { "uIdStartUp", "uIdOption1", "uIdSpecial", "uIdLeaderboard" };
        if (std::ranges::find(Names, name) != std::end(Names) ||
            std::ranges::any_of(Prefixes, [&](std::string_view prefix) { return name.starts_with(prefix); }))
            return Kind::Screen;

        // The models and 2D effects the screens draw with, and the schedulers that animate them
        if (name == "uScrModel" || name == "uEffect2D" || name == "uScheduler" || name == "uScrScheduler")
            return Kind::Effect;
        return Kind::Other;
    }

    Kind CachedKindOf(uintptr_t unit)
    {
        auto vtable = Field<uintptr_t>(unit, 0);
        if (auto it = Kinds.find(vtable); it != Kinds.end())
            return it->second;
        const Kind kind = KindOf(unit);
        Kinds.emplace(vtable, kind);
        return kind;
    }

    // Called on the main thread before the unit moves or is queued
    bool Faster(uintptr_t unit)
    {
        const Kind kind = CachedKindOf(unit);
        if (kind == Kind::Screen)
            ScreensMoved = true;
        return Transition && kind != Kind::Other;
    }

    void Scale(uintptr_t unit)
    {
        auto main = sMain.get();
        Saved[0] = Field<float>(main, StepFrames);
        Saved[1] = Field<float>(main, StepSeconds);
        Saved[2] = Field<float>(unit, UnitStep);
        Field<float>(main, StepFrames) = Saved[0] * Speed;
        Field<float>(main, StepSeconds) = Saved[1] * Speed;
        Field<float>(unit, UnitStep) = Saved[2] * Speed;
        ScaledUnit = unit;
        Scaled = true;
    }

    void Restore()
    {
        if (!Scaled)
            return;
        auto main = sMain.get();
        Field<float>(main, StepFrames) = Saved[0];
        Field<float>(main, StepSeconds) = Saved[1];
        Field<float>(ScaledUnit, UnitStep) = Saved[2];
        Scaled = false;
    }

    // An input query: only menu screens count, the HUD asks for buttons too
    void NoteInput()
    {
        if (Moving && !InputAsked.load(std::memory_order_relaxed) && KindOf(Moving) == Kind::Screen)
            InputAsked.store(true, std::memory_order_relaxed);
    }

    // Start of a frame, before any unit moves
    void NextFrame()
    {
        Transition = ScreensMoved && !InputAsked.load(std::memory_order_relaxed);
        ScreensMoved = false;
        InputAsked.store(false, std::memory_order_relaxed);
    }

    void Apply()
    {
        SafetyHookMid* hooks[] = { &FrameHook, &MoveHook, &MovedHook, &QueueHook, &JobHook, &AcceptHook, &BackHook, &PadHook };
        const bool on = FixSettings().Bool("MAIN.ResponsiveMenus");
        for (auto hook : hooks)
            (void)(on ? hook->enable() : hook->disable());
        if (!on)
        {
            Restore();
            Moving = 0;
            Transition = false;
            ScreensMoved = false;
        }
    }
}

class ResponsiveMenus
{
public:
    ResponsiveMenus()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("56 8B 35 ? ? ? ? 83 7E 68 00 57 8B F9");
            sMain.SetAddress(*pattern.get_first<uintptr_t*>(3));

            // sMain's frame step update, once per frame before the units move
            pattern = hook::pattern("8B F1 80 7E 6C 00 8B 86 98 00 00 00 57 89 86 94 00 00 00");
            FrameHook = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext&) { NextFrame(); }, SafetyHookMid::StartDisabled);

            // sUnit's move of one line: the unit queued as a job on a line that moves in parallel, the unit's move
            // (vtable slot 8) called on the main thread, and the step after both
            pattern = hook::pattern("84 DB 74 ? 8B 0D ? ? ? ? 68 ? ? ? ? 56 E8 ? ? ? ? EB ? 83 F9 03 75 ? 83 E0 FC 83 C8 04 89 46 10 EB ? 83 F9 04 75 ? 83 E0 F8 56 8B CF 89 46 10 E8 ? ? ? ? 8B 16 8B 02 6A 01 8B CE FF D0 EB ? 8B 16 8B 42 20 8B CE FF D0 8B F5");
            Queued = reinterpret_cast<uintptr_t>(pattern.get_first(0x4F));
            QueueHook = safetyhook::create_mid(pattern.get_first(4), [](SafetyHookContext& regs)
            {
                const uintptr_t unit = regs.esi;
                if (!Faster(unit))
                    return;
                Scale(unit);
                Moving = unit;
                reinterpret_cast<void(__fastcall*)(uintptr_t, void*)>(Field<uintptr_t>(Field<uintptr_t>(unit, 0), UnitMove))(unit, nullptr);
                Moving = 0;
                Restore();
                regs.eip = Queued;
            }, SafetyHookMid::StartDisabled);
            MoveHook = safetyhook::create_mid(pattern.get_first(0x46), [](SafetyHookContext& regs)
            {
                Moving = regs.esi;
                if (Faster(regs.esi))
                    Scale(regs.esi);
            }, SafetyHookMid::StartDisabled);
            MovedHook = safetyhook::create_mid(pattern.get_first(0x4F), [](SafetyHookContext&)
            {
                Restore();
                Moving = 0;
            }, SafetyHookMid::StartDisabled);

            // The job that moves a queued unit
            JobHook = safetyhook::create_mid(*pattern.get_first<void*>(11), [](SafetyHookContext& regs) { Moving = regs.ecx; }, SafetyHookMid::StartDisabled);

            // The OK and Back buttons, asked for on every move of a page that waits for input
            pattern = hook::pattern("8B 0D ? ? ? ? 80 B9 50 02 01 00 00 8B 44 24 04 53 56 74");
            AcceptHook = safetyhook::create_mid(pattern.get_first(0x31), [](SafetyHookContext&) { NoteInput(); }, SafetyHookMid::StartDisabled);
            pattern = hook::pattern("8B 0D ? ? ? ? 80 B9 50 02 01 00 00 8B 44 24 04 56 74 ? 8B 0D");
            BackHook = safetyhook::create_mid(pattern.get_first(0x40), [](SafetyHookContext&) { NoteInput(); }, SafetyHookMid::StartDisabled);

            // A pad button, asked for by the title while it waits for a key and by every other button query
            pattern = hook::pattern("8B 44 24 04 83 F8 10 72 05 33 C0 C2 04 00 8D 04 40 8B 84 C1 BC 03 00 00 C2 04 00");
            PadHook = safetyhook::create_mid(pattern.get_first(14), [](SafetyHookContext&) { NoteInput(); }, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("MAIN.ResponsiveMenus", [] { Apply(); });
        };
    }
} ResponsiveMenus;
