#include "Game.hpp"
#include <cstring>

// Simulation and scripts that the game steps once per frame instead of by
// the time step. At 60 FPS they would run twice as fast.
namespace lcs {
namespace {
// CTimer::ms_fTimeStep: 1.0 = 1/50 s, so a 30 FPS frame is 5/3.
constexpr uintptr_t timeStep = 0x3D9B8C;
constexpr float thirtyFPSStep = 50.0f / 30.0f;
float FrameShare()
{
    return *reinterpret_cast<const float*>(timeStep) / thirtyFPSStep;
}

// CAutomobile::ProcessCarWheelPair turns a car doing a burnout (gas and brake
// held, driven rear wheels spinning) with a turn force it applies once per
// frame: f0 = -0.003 * min(3000 / turn mass, 1) is multiplied by the turn mass
// at 0x13BA00. At 60 FPS the turn builds twice as fast, so donuts surge and
// stall. Scaled by the frame's share of a 30 FPS frame, they spin as at 30.
SafetyMipsMid burnoutTurn;
void BurnoutTurn(SafetyMipsContext& regs)
{
    if (settings.sixtyFPS)
        regs.f0 = float(regs.f0) * FrameShare();
}

// ROTATE_OBJECT and SLIDE_OBJECT move an object by a fixed step each time a
// script runs them, once per frame (doors, gates, lifts). The steps are
// scaled after CollectParameters stores them in CTheScripts::ScriptParams.
constexpr uintptr_t scriptParams = 0x3DF320;
float& ScriptFloat(unsigned index)
{
    return reinterpret_cast<float*>(scriptParams)[index];
}
SafetyMipsMid rotateObject, slideObject;
void RotateObject(SafetyMipsContext&)
{
    if (settings.sixtyFPS)
        ScriptFloat(2) *= FrameShare();
}
void SlideObject(SafetyMipsContext&)
{
    if (!settings.sixtyFPS)
        return;
    const float share = FrameShare();
    for (unsigned i = 4; i < 7; ++i)
        ScriptFloat(i) *= share;
}

// Script values that count frames or add a fixed amount per frame. Offsets
// are into the main script (no name) or into the named mission as it is
// loaded behind the main script. Halved steps are exact and stay patched at
// 60 FPS. Steps that cannot be halved (whole numbers, one-byte floats) are
// added on every other execution of their instruction instead; `operand` is
// how far the step lies behind the start of the instruction's operands.
constexpr uintptr_t scriptSpace = 0x3CF0F4, mainScriptSize = 0x3D9C24;
struct ScriptFix
{
    const char* mission;
    uint32_t offset;
    uint8_t size, operand;
    uint8_t original[4], patched[4];
};
constexpr ScriptFix scriptFixes[] = {
    {"", 0x31E11, 1, 2, {0x01}, {0x00}},          // unique stunt jumps: frames before a failed jump ends
    {"", 0x357FE, 4, 0, {0x9A, 0x99, 0x19, 0x3E}, {0x9A, 0x99, 0x99, 0x3D}}, // bridge camera pull-back
    {"", 0x395DB, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}}, // Avenging Angels: cruise speed
    {"", 0x397C3, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}},
    {"", 0x398C0, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}},
    {"TAXIDR", 0x083E, 2, 0, {0x80, 0x3E}, {0x00, 0x3E}}, // taxi tip bar
    {"VIC5", 0x159A, 1, 3, {0x01}, {0x00}},       // Smash and Grab: Leone's health
    {"SAL4", 0x0C8F, 1, 3, {0x01}, {0x00}},       // Rollercoaster Ride: Hopper's waiting animations
    {"SAL4", 0x0CC1, 1, 3, {0x01}, {0x00}},
    {"SAL4", 0x1BDD, 1, 3, {0x01}, {0x00}},       // scare meter: slow, fast and airborne frames
    {"SAL4", 0x1BF6, 1, 3, {0x01}, {0x00}},
    {"SAL4", 0x1C85, 1, 3, {0x01}, {0x00}},
    {"SAL4", 0x1D79, 1, 3, {0x01}, {0x00}},       // frames stopped before Hopper runs
    {"SAL7", 0x00E4, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}}, // The Trouble with Triads: cutscene move
    {"SAL7", 0x0114, 1, 2, {0x01}, {0x00}},
    {"SAL7", 0x0120, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}},
    {"SAL8", 0x1201, 1, 2, {0x01}, {0x00}},       // Driving Mr Leone: slow-motion jump length
    {"JDT6", 0x3C12, 4, 0, {0xCD, 0xCC, 0x4C, 0x3D}, {0xCD, 0xCC, 0xCC, 0x3C}}, // The Guns of Leone: gate speed
    {"MAC1", 0x2A1A, 1, 3, {0x01}, {0x00}},       // Snappy Dresser: spotted meter
    {"MAC1", 0x2A3B, 1, 3, {0x01}, {0x00}},
    {"MAC4", 0x365E, 2, 0, {0x20, 0x42}, {0xA0, 0x41}}, // Dead Meat: spinning object
    {"MAC4", 0x3AEC, 4, 0, {0xCD, 0xCC, 0x4C, 0x3F}, {0xCD, 0xCC, 0x4C, 0x3E}},
    {"MAC4", 0x3AFB, 4, 0, {0xCD, 0xCC, 0x4C, 0x3F}, {0xCD, 0xCC, 0x4C, 0x3E}},
    {"SALS6", 0x1BF9, 2, 0, {0x80, 0x3E}, {0x00, 0x3E}}, // Shoot the Messenger: cruise speed
    {"SALS6", 0x1C1A, 2, 0, {0x80, 0x3E}, {0x00, 0x3E}},
    {"DONS4", 0x3935, 1, 4, {0x01}, {0x00}},      // Friggin' the Riggin': flamethrower burn and fire timers
    {"DONS4", 0x3A10, 1, 4, {0x01}, {0x00}},
    {"DONS4", 0x3C96, 1, 4, {0x01}, {0x00}},
    {"DONS4", 0x3DFE, 1, 4, {0x01}, {0x00}},
    {"DONS7", 0x15B6, 1, 3, {0x01}, {0x00}},      // Love on the Rocks: slow motion after landing
    {"SALH4", 0x2C73, 1, 2, {0x3F}, {0x00}},      // The Shoreside Redemption: cruise speed
    {"SALH4", 0x2C90, 1, 2, {0x3F}, {0x00}},
    {"SALH5", 0x47AF, 2, 0, {0x40, 0x40}, {0xC0, 0x3F}}, // The Sicilian Gambit: boat speed
    {"SALH5", 0x47D5, 2, 0, {0x80, 0x3F}, {0x00, 0x3F}},
    {"SALH5", 0x47F5, 2, 0, {0x80, 0x3F}, {0x00, 0x3F}},
    {"SALH5", 0x4829, 1, 5, {0x01}, {0x00}},      // frames before a boat explodes
    {"DONH5", 0x3C73, 4, 0, {0x0A, 0xD7, 0xA3, 0x3C}, {0x0A, 0xD7, 0x23, 0x3C}}, // Bringing the House Down: door swing
    {"DONH5", 0x3C9F, 4, 0, {0x9A, 0x99, 0x99, 0x3F}, {0x9A, 0x99, 0x19, 0x3F}},
    {"DONH6", 0x1B4E, 4, 0, {0x0A, 0xD7, 0xA3, 0x3C}, {0x0A, 0xD7, 0x23, 0x3C}}, // Love on the Run: plane take-off
    {"DONH6", 0x1B6E, 4, 0, {0x0A, 0xD7, 0xA3, 0x3B}, {0x0A, 0xD7, 0x23, 0x3B}},
    {"DONH6", 0x1B89, 4, 0, {0xCD, 0xCC, 0x4C, 0x3E}, {0xCD, 0xCC, 0xCC, 0x3D}},
    {"DONH6", 0x1B91, 4, 0, {0xCD, 0xCC, 0x4C, 0x3E}, {0xCD, 0xCC, 0xCC, 0x3D}},
    {"DONH6", 0x1BB3, 1, 2, {0x01}, {0x00}},
    {"TOSH1", 0x0B60, 1, 0, {0x06}, {0x03}},      // More Deadly than the Male: car damage
};
constexpr unsigned maxActive = 16;
struct ActiveFix
{
    uint8_t* at;
    uint32_t operands; // offset of the instruction's operands in script space
    const ScriptFix* fix;
    bool skip;
};
ActiveFix active[maxActive];
unsigned activeCount = 0, mainCount = 0, alternating = 0;
uint8_t* recordedSpace = nullptr;
bool patched = false;
SafetyMipsMid scriptCommand;
bool commandHook = true;

uint8_t* Space()
{
    return *reinterpret_cast<uint8_t* const*>(scriptSpace);
}
void Write(uint8_t* at, const ScriptFix& fix, const uint8_t* to)
{
    // Leave script memory alone once another mission has reused it.
    if (std::memcmp(at, fix.original, fix.size) && std::memcmp(at, fix.patched, fix.size))
        return;
    if (std::memcmp(at, to, fix.size))
        std::memcpy(at, to, fix.size);
}
void Add(uint32_t base, const ScriptFix& fix)
{
    auto* at = Space() + base + fix.offset;
    if (activeCount < maxActive && !std::memcmp(at, fix.original, fix.size))
        active[activeCount++] = {at, base + fix.offset - fix.operand, &fix, false};
}
void RecordMain()
{
    activeCount = 0;
    recordedSpace = Space();
    for (const auto& fix : scriptFixes)
        if (!*fix.mission)
            Add(0, fix);
    mainCount = activeCount;
}
void RecordMission()
{
    const auto base = *reinterpret_cast<const uint32_t*>(mainScriptSize);
    const auto* mission = Space() + base;
    activeCount = mainCount;
    // SCRIPT_NAME (0x03A9) and the eight-byte name come first or after one
    // or two short commands.
    unsigned at = 0;
    while (at < 24 && (mission[at] != 0xA9 || mission[at + 1] != 0x03))
        ++at;
    if (at == 24)
        return;
    const auto* name = reinterpret_cast<const char*>(mission + at + 2);
    for (const auto& fix : scriptFixes)
        if (*fix.mission && !std::strncmp(name, fix.mission, 8))
            Add(base, fix);
}
void ApplyScriptFixes()
{
    const bool sixty = settings.sixtyFPS;
    if (sixty || patched)
    {
        // The main script is read again for a new or loaded game.
        if (Space() != recordedSpace)
            RecordMain();
        alternating = 0;
        for (unsigned i = 0; i < activeCount; ++i)
        {
            auto& entry = active[i];
            const auto& fix = *entry.fix;
            if (fix.operand)
            {
                alternating += sixty;
                if (!sixty)
                {
                    entry.skip = false;
                    Write(entry.at, fix, fix.original);
                }
                continue;
            }
            Write(entry.at, fix, sixty ? fix.patched : fix.original);
        }
        patched = sixty;
    }
    // The command hook only runs while an alternating step is in play.
    const bool hook = sixty && alternating;
    if (hook != commandHook && (hook ? scriptCommand.enable() : scriptCommand.disable()) == PCSX2_HOOK_OK)
        commandHook = hook;
}
// CRunningScript::ProcessCommands0To99 before its switch: s2 is the script,
// and its instruction pointer (+0x18) is past the command, at the operands.
void ScriptCommand(SafetyMipsContext& regs)
{
    if (!alternating)
        return;
    const auto* space = Space();
    const auto ip = *reinterpret_cast<const uint32_t*>(uint32_t(regs.s2) + 0x18);
    const uint32_t operands = ip >= uint32_t(reinterpret_cast<uintptr_t>(space)) ? ip - uint32_t(reinterpret_cast<uintptr_t>(space)) : ip;
    for (unsigned i = 0; i < activeCount; ++i)
    {
        auto& entry = active[i];
        if (entry.operands != operands || !entry.fix->operand)
            continue;
        entry.skip = !entry.skip;
        Write(entry.at, *entry.fix, entry.skip ? entry.fix->patched : entry.fix->original);
        return;
    }
}

// CTheScripts::Process, once per frame.
pcsx2::GameCallback<void()> processScripts;
pcsx2::GameFunction<void()> originalProcessScripts;
void ProcessScripts()
{
    ApplyScriptFixes();
    originalProcessScripts();
}
// COMMAND_LOAD_AND_LAUNCH_MISSION_INTERNAL runs the new mission's first
// instructions right after reading it.
pcsx2::GameCallback<uint64_t(uintptr_t)> beginMission;
pcsx2::GameFunction<uint64_t(uintptr_t)> processScript;
uint64_t BeginMission(uintptr_t script)
{
    if (Space() != recordedSpace)
        RecordMain();
    RecordMission();
    ApplyScriptFixes();
    return processScript(script);
}
}
void InstallTiming()
{
    burnoutTurn = safetymips::create_mid<&BurnoutTurn>(0x13BA00);
    rotateObject = safetymips::create_mid<&RotateObject>(0x2265E4);
    slideObject = safetymips::create_mid<&SlideObject>(0x226A1C);
    scriptCommand = safetymips::create_mid<&ScriptCommand>(0x10A9DC);
    originalProcessScripts.bind(0x10A288);
    processScripts.bind(ProcessScripts);
    for (const uintptr_t call : {0x2FB2B0u, 0x2FBB24u, 0x2FBCB4u})
        injector::MakeCALL(call, processScripts.address());
    processScript.bind(0x10A678);
    beginMission.bind(BeginMission);
    injector::MakeCALL(0x268198, beginMission.address());
    // CPed::AnswerMobile only hands over the phone while it is being raised. A
    // ped that is falling or landing at that moment skips it and talks into an
    // empty hand, so a ped that is already talking gets the phone as well.
    injector::WriteMemory<uint32_t>(0x1E9E58, 0x5220FFF7); // beqzl $s1, 0x1E9E38
    injector::WriteMemory<uint32_t>(0x1E9E5C, 0);
}
}
