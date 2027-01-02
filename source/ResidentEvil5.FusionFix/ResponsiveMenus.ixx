module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module ResponsiveMenus;

// MAIN.ResponsiveMenus (live): menu pages open and close almost at once.
//
// The menu screens are units that time their page fades, the blink of an accepted row and the wait before the next
// page with the game timer, one step per move. The title and main menu background (uIdTopMenu00) plays its vine model
// and its fade between pages the same way, and the title logo (uIdTitle01) its build-up and its exit; its loop between
// them keeps its pace. sUnit moves these units as jobs; a screen that takes no input in its move is moved again in the
// same job, up to Speed times a frame, so a transition takes a few frames. A screen that takes input sets the menu
// input mode on every move (sub_7B4370), and a move that sees a pressed or repeated button has handled it: such a move
// is its only one that frame, so a press acts once and the cursor, the highlight, held directions and the page's own
// animations keep their pace. Each move is the game's own, with the frame's time step: sounds are requested as before
// and a screen still waits for its sounds and music to be ready. A unit that ended in its move (its unit state left
// "moving") is not moved again. The Organize and Buy screen (uIdItemBox00) serves both players of split screen in one
// unit, so there one player's transition keeps its pace while the other player's page takes input.

namespace
{
    template<class T>
    T& Field(uintptr_t object, uint32_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    constexpr int Speed = 6;

    constexpr uint32_t UnitState = 0x04;            // low 3 bits: 2 while the unit moves
    constexpr uint32_t BackgroundModelState = 0x64; // 1 while the vine model plays toward its next pose
    constexpr uint32_t BackgroundFadeState = 0x80;  // 1 while the background fades between pages
    constexpr uint32_t MenuState = 0x14;
    constexpr uint8_t ReadGraphicsSettings = 10;
    constexpr uint32_t LogoState = 0x3C;            // 0 the logo builds up, 1 it loops, 2 it goes

    enum class Kind : uint8_t
    {
        Other,
        Menu,
        Graphics,
        Background,
        Logo,
    };

    SafetyHookInline JobHook;
    SafetyHookMid InputHook;
    SafetyHookInline PressedHook;
    SafetyHookInline RepeatedHook;

    SRWLOCK KindsLock = SRWLOCK_INIT;
    std::unordered_map<uintptr_t, Kind> Kinds;      // by vtable, filled by the job threads

    // The screen a job thread moves and whether its move took input
    struct Move
    {
        bool input = false;
    };
    DWORD MoveSlot = TLS_OUT_OF_INDEXES;

    Kind Classify(uintptr_t unit)
    {
        // DTI: +4 name, +0x10 base; vtable slot 4 is "mov eax, dti; ret"
        auto getDti = Field<uintptr_t>(Field<uintptr_t>(unit, 0), 0x10);
        auto dti = Field<uint8_t>(getDti, 0) == 0xB8 && Field<uint8_t>(getDti, 5) == 0xC3 ? Field<uintptr_t>(getDti, 1) : 0;
        auto nameOf = [](uintptr_t dti) { return std::string_view(dti && Field<const char*>(dti, 4) ? Field<const char*>(dti, 4) : ""); };
        const auto name = nameOf(dti);

        // Not menus: the credits roll, the game over sequence and the results screens after a chapter, Mercenaries
        // and the benchmark
        static constexpr std::string_view Presentations[] = { "uIdCredit00", "uIdGameover00", "uIdChapEd00", "uIdMerceEd00", "uIdBenchEd00" };
        static constexpr std::string_view Screens[] = { "uIdTitle00", "uIdPause00" };

        if (name == "uIdOption06")
            return Kind::Graphics;
        if (name == "uIdTopMenu00")
            return Kind::Background;
        if (name == "uIdTitle01")
            return Kind::Logo;
        if (std::ranges::find(Screens, name) != std::end(Screens))
            return Kind::Menu;
        if (std::ranges::find(Presentations, name) != std::end(Presentations))
            return Kind::Other;
        for (auto base = dti ? Field<uintptr_t>(dti, 0x10) : 0; base && base != Field<uintptr_t>(base, 0x10); base = Field<uintptr_t>(base, 0x10))
        {
            if (nameOf(base) == "uIdMenu")
                return Kind::Menu;
        }
        return Kind::Other;
    }

    Kind KindOf(uintptr_t unit)
    {
        const auto vtable = Field<uintptr_t>(unit, 0);
        AcquireSRWLockShared(&KindsLock);
        auto it = Kinds.find(vtable);
        const bool known = it != Kinds.end();
        const auto kind = known ? it->second : Kind::Other;
        ReleaseSRWLockShared(&KindsLock);
        if (known)
            return kind;

        const auto found = Classify(unit);
        AcquireSRWLockExclusive(&KindsLock);
        Kinds.emplace(vtable, found);
        ReleaseSRWLockExclusive(&KindsLock);
        return found;
    }

    bool Moving(uintptr_t unit)
    {
        return (Field<uint32_t>(unit, UnitState) & 7) == 2;
    }

    void TookInput()
    {
        if (auto current = static_cast<Move*>(TlsGetValue(MoveSlot)))
            current->input = true;
    }

    // The menu buttons pressed or repeated this frame for a pad and player
    int __fastcall Pressed(void* self, void* edx, int pad, int player)
    {
        const int buttons = PressedHook.unsafe_fastcall<int>(self, edx, pad, player);
        if (buttons)
            TookInput();
        return buttons;
    }

    int __fastcall Repeated(void* self, void* edx, int pad, int player)
    {
        const int buttons = RepeatedHook.unsafe_fastcall<int>(self, edx, pad, player);
        if (buttons)
            TookInput();
        return buttons;
    }

    // sUnit's job for a unit queued on a line that moves in parallel: the unit's move (vtable slot 6)
    void __fastcall JobMove(uintptr_t unit, void*)
    {
        auto move = reinterpret_cast<void(__fastcall*)(uintptr_t, void*)>(Field<uintptr_t>(Field<uintptr_t>(unit, 0), 0x18));
        const auto kind = KindOf(unit);
        if (kind == Kind::Other)
        {
            move(unit, nullptr);
            return;
        }

        Move current;
        TlsSetValue(MoveSlot, &current);
        for (int i = 0; i < Speed; ++i)
        {
            if (i > 0)
            {
                if (current.input || !Moving(unit))
                    break;
                // The system applies the requested graphics settings between frames.
                // Reading them back in the same job would restore the previous values.
                if (kind == Kind::Graphics && Field<uint8_t>(unit, MenuState) == ReadGraphicsSettings)
                    break;
                if (kind == Kind::Background && Field<int32_t>(unit, BackgroundModelState) != 1 && Field<int32_t>(unit, BackgroundFadeState) != 1)
                    break;
                if (kind == Kind::Logo && Field<int32_t>(unit, LogoState) == 1)
                    break;
            }
            move(unit, nullptr);
        }
        TlsSetValue(MoveSlot, nullptr);
    }

    void Apply()
    {
        const bool on = FixSettings().Int("MAIN.ResponsiveMenus") != 0;
        (void)(on ? JobHook.enable() : JobHook.disable());
        (void)(on ? InputHook.enable() : InputHook.disable());
        (void)(on ? PressedHook.enable() : PressedHook.disable());
        (void)(on ? RepeatedHook.enable() : RepeatedHook.disable());
    }
}

export namespace ResponsiveMenus
{
    void Init()
    {
        MoveSlot = TlsAlloc();

        // The job sUnit queues for a unit of a line that moves in parallel (its function moves the unit)
        auto pattern = hook::pattern("84 DB 74 54 A1 ? ? ? ? 8B 88 80 00 00 00 8D 94 C8 98 00 00 00 83 C1 01 89 88 80 00 00 00 89 32 C7 42 04");
        JobHook = safetyhook::create_inline(*pattern.get_first<void*>(36), JobMove, SafetyHookInline::StartDisabled);

        // The menu input mode, set by a screen on every move that reads the pad for its page
        pattern = hook::pattern("56 8B F1 8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 74 2D 8B 44 24 0C");
        InputHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext&) { TookInput(); }, SafetyHookMid::StartDisabled);

        // The menu buttons pressed this frame, then those repeated while held (the third of these reads held buttons)
        pattern = hook::pattern("A1 ? ? ? ? 80 B8 28 04 01 00 00 74 05 33 C0 C2 08 00 8B 44 24 04 85 C0 8B 0D ? ? ? ? 7D 06 8B 81 D8 05 00 00 56");
        PressedHook = safetyhook::create_inline(pattern.count(3).get(0).get<void>(), Pressed, SafetyHookInline::StartDisabled);
        RepeatedHook = safetyhook::create_inline(pattern.count(3).get(1).get<void>(), Repeated, SafetyHookInline::StartDisabled);

        Apply();
        FixSettings().OnChange("MAIN.ResponsiveMenus", [] { Apply(); });
    }
}
