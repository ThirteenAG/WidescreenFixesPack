#include "Game.hpp"
#include <cstring>
namespace lcsws {
namespace {
injector::hook_back<void(int,float,float,float)> audioService;
bool audioFrame;
uintptr_t limiter;
uint32_t originalLimiter;
bool limited = true;
bool desiredLimited = true;
unsigned rateRetry;
// CTimer::ms_fTimeStep: 1.0 = 1/50 s, so a 30 FPS frame is 5/3.
float FrameShare()
{
    return *reinterpret_cast<const float*>(Address<0x8B5E148>()) * (30.0f / 50.0f);
}
// CAutomobile::ProcessCarWheelPair turns a car doing a burnout (gas and brake
// held, driven rear wheels spinning) with a turn force it applies once per
// frame: f14 = -0.003 is multiplied by the turn mass at 0x8822BF8. At 60 FPS
// the turn builds twice as fast, so donuts surge and stall. Scaled by the
// frame's share of a 30 FPS frame, they spin as at 30.
SafetyMipsMid burnoutTurn;
// CPlayerPed::PlayerControlFreeAim moves the aim target by the stick once per
// frame: it turns by x * 0.0003 rad and rises by y / 3000 of its distance. At
// 60 FPS the stick is scaled by the frame's share of a 30 FPS frame.
SafetyMipsMid freeAim;
// ROTATE_OBJECT and SLIDE_OBJECT move an object by a fixed step each time a
// script runs them, once per frame (doors, gates, lifts). The steps are
// scaled after CollectParameters stores them in CTheScripts::ScriptParams.
SafetyMipsMid rotateObject, slideObject;
float& ScriptFloat(unsigned index)
{
    return reinterpret_cast<float*>(Address<0x8DCF550>())[index];
}

// Script values that count frames or add a fixed amount per frame. Offsets
// are into the main script (no name) or into the named mission as it is
// loaded behind the main script. Halved steps are exact and stay patched at
// 60 FPS. Steps that cannot be halved (whole numbers, one-byte floats) are
// added on every other execution of their instruction instead; `operand` is
// how far the step lies behind the start of the instruction's operands.
struct ScriptFix
{
    const char* mission;
    uint32_t offset;
    uint8_t size, operand;
    uint8_t original[4], patched[4];
};
constexpr ScriptFix scriptFixes[] = {
    {"", 0x31C6C, 1, 2, {0x01}, {0x00}},          // unique stunt jumps: frames before a failed jump ends
    {"", 0x35780, 4, 0, {0x9A, 0x99, 0x19, 0x3E}, {0x9A, 0x99, 0x99, 0x3D}}, // bridge camera pull-back
    {"", 0x38B7B, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}}, // Avenging Angels: cruise speed
    {"", 0x38D63, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}},
    {"", 0x38E60, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}},
    {"TAXIDR", 0x080D, 4, 0, {0xCD, 0xCC, 0xCC, 0x3E}, {0xCD, 0xCC, 0x4C, 0x3E}}, // taxi tip bar
    {"VIC5", 0x1593, 1, 3, {0x01}, {0x00}},       // Smash and Grab: Leone's health
    {"SAL4", 0x0C78, 1, 3, {0x01}, {0x00}},       // Rollercoaster Ride: Hopper's waiting animations
    {"SAL4", 0x0CAA, 1, 3, {0x01}, {0x00}},
    {"SAL4", 0x1BC6, 1, 3, {0x01}, {0x00}},       // scare meter: slow, fast and airborne frames
    {"SAL4", 0x1BDF, 1, 3, {0x01}, {0x00}},
    {"SAL4", 0x1C6E, 1, 3, {0x01}, {0x00}},
    {"SAL4", 0x1D62, 1, 3, {0x01}, {0x00}},       // frames stopped before Hopper runs
    {"SAL7", 0x00E4, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}}, // The Trouble with Triads: cutscene move
    {"SAL7", 0x0114, 1, 2, {0x01}, {0x00}},
    {"SAL7", 0x0120, 4, 0, {0xCD, 0xCC, 0xCC, 0x3D}, {0xCD, 0xCC, 0x4C, 0x3D}},
    {"SAL8", 0x1201, 1, 2, {0x01}, {0x00}},       // Driving Mr Leone: slow-motion jump length
    {"JDT6", 0x3C02, 4, 0, {0xCD, 0xCC, 0x4C, 0x3D}, {0xCD, 0xCC, 0xCC, 0x3C}}, // The Guns of Leone: gate speed
    {"MAC1", 0x2A05, 1, 3, {0x01}, {0x00}},       // Snappy Dresser: spotted meter
    {"MAC1", 0x2A26, 1, 3, {0x01}, {0x00}},
    {"MAC4", 0x366E, 2, 0, {0x20, 0x42}, {0xA0, 0x41}}, // Dead Meat: spinning object
    {"MAC4", 0x3ACA, 4, 0, {0xCD, 0xCC, 0x4C, 0x3F}, {0xCD, 0xCC, 0x4C, 0x3E}},
    {"MAC4", 0x3AD9, 4, 0, {0xCD, 0xCC, 0x4C, 0x3F}, {0xCD, 0xCC, 0x4C, 0x3E}},
    {"SALS6", 0x1CCF, 2, 0, {0x80, 0x3E}, {0x00, 0x3E}}, // Shoot the Messenger: cruise speed
    {"SALS6", 0x1CF0, 2, 0, {0x80, 0x3E}, {0x00, 0x3E}},
    {"DONS4", 0x392E, 1, 4, {0x01}, {0x00}},      // Friggin' the Riggin': flamethrower burn and fire timers
    {"DONS4", 0x3A09, 1, 4, {0x01}, {0x00}},
    {"DONS4", 0x3C8F, 1, 4, {0x01}, {0x00}},
    {"DONS4", 0x3DF7, 1, 4, {0x01}, {0x00}},
    {"DONS7", 0x15A0, 1, 3, {0x01}, {0x00}},      // Love on the Rocks: slow motion after landing
    {"SALH4", 0x2C73, 1, 2, {0x3F}, {0x00}},      // The Shoreside Redemption: cruise speed
    {"SALH4", 0x2C90, 1, 2, {0x3F}, {0x00}},
    {"SALH5", 0x47AF, 2, 0, {0x40, 0x40}, {0xC0, 0x3F}}, // The Sicilian Gambit: boat speed
    {"SALH5", 0x47D5, 2, 0, {0x80, 0x3F}, {0x00, 0x3F}},
    {"SALH5", 0x47F5, 2, 0, {0x80, 0x3F}, {0x00, 0x3F}},
    {"SALH5", 0x4829, 1, 5, {0x01}, {0x00}},      // frames before a boat explodes
    {"DONH5", 0x3BFB, 4, 0, {0x0A, 0xD7, 0xA3, 0x3C}, {0x0A, 0xD7, 0x23, 0x3C}}, // Bringing the House Down: door swing
    {"DONH5", 0x3C27, 4, 0, {0x9A, 0x99, 0x99, 0x3F}, {0x9A, 0x99, 0x19, 0x3F}},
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
unsigned activeCount, mainCount, alternating;
uint8_t* recordedSpace;
bool patched;
SafetyMipsMid scriptCommand;
bool commandHook = true;
injector::hook_back<int(void*)> processMission;

uint8_t* Space()
{
    return *reinterpret_cast<uint8_t* const*>(Address<0x8B38D7C>());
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
    const auto base = *reinterpret_cast<const uint32_t*>(Address<0x8B5E4BC>());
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
    const bool sixty = !limited;
    if (Space() && (sixty || patched))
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
    if (hook != commandHook && (hook ? scriptCommand.enable() : scriptCommand.disable()) == PSP_HOOK_OK)
        commandHook = hook;
}
int BeginMission(void* script)
{
    if (Space() != recordedSpace)
        RecordMain();
    RecordMission();
    ApplyScriptFixes();
    return processMission.fun(script);
}
void AudioService(int entity, float a, float b, float c)
{
    if (!limited)
    {
        audioFrame = !audioFrame;
        if (!audioFrame)
            return;
    }
    audioService.fun(entity, a, b, c);
}

bool SetLimiter(bool enable)
{
    // JIT invalidation restores the native instruction in compiled blocks.
    sceKernelIcacheInvalidateRange(reinterpret_cast<const void*>(limiter), 4);
    if (injector::ReadMemory<uint32_t>(limiter) != (limited ? originalLimiter : 0))
        return false;
    if (injector::WriteMemory<uint32_t>(limiter, enable ? originalLimiter : 0) != PSP_HOOK_OK)
        return false;
    limited = enable;
    audioFrame = false;
    return true;
}
void Tick() {
    if (rateRetry) --rateRetry;
    ApplyScriptFixes();
    TickMenu();
    PollSettings();
    ApplyFrameRate();
    TickCheats();
    if (!settings.unthrottle) console::portable::Unthrottle(false);
    else {
        bool menu=*reinterpret_cast<uint8_t*>(Address<0x8B8EE20>()+0x131)!=0;
        float black=*reinterpret_cast<float*>(Address<0x8B490E4>());
        console::portable::Unthrottle(!menu && black!=0);
    }
}
}
void ApplyFrameRate()
{
    const bool next = !settings.fps;
    if (next != desiredLimited)
    {
        desiredLimited = next;
        rateRetry = 0;
    }
    if (limited != desiredLimited && !rateRetry && !SetLimiter(desiredLimited))
    {
        rateRetry = 60;
        logger.Write("Frame limiter patch rejected. Retrying during gameplay.\n");
    }
}
void InstallTiming() {
    injector::MakeCALL(Address<0x89C4E70>(),Tick);
    if (settings.unthrottle) console::portable::Unthrottle(true);
    // The frame rate can change in the Display menu. Simulation uses its
    // native time step; streamed audio keeps its original 30 Hz cadence at 60 FPS.
    limiter=Address<0x8ab338c>();
    originalLimiter=injector::ReadMemory<uint32_t>(limiter);
    ApplyFrameRate();
    audioService.fun=injector::MakeCALL(Address<0x88646f4>(),AudioService).get();
    burnoutTurn = safetymips::create_mid(Address<0x8822BF8>(), [](SafetyMipsContext& regs) {
        if (!limited)
            regs.f14 = float(regs.f14) * FrameShare();
    });
    // f22 is the vertical stick; the horizontal one is in f26 and on the stack.
    freeAim = safetymips::create_mid(Address<0x8949184>(), [](SafetyMipsContext& regs) {
        if (limited)
            return;
        const float share = FrameShare();
        regs.f26 = float(regs.f26) * share;
        *reinterpret_cast<float*>(uint32_t(regs.sp) + 0x298) = regs.f26;
        regs.f22 = float(regs.f22) * share;
    });
    rotateObject = safetymips::create_mid(Address<0x89E33E4>(), [](SafetyMipsContext&) {
        if (!limited)
            ScriptFloat(2) *= FrameShare();
    });
    slideObject = safetymips::create_mid(Address<0x89E39D0>(), [](SafetyMipsContext&) {
        if (limited)
            return;
        const float share = FrameShare();
        for (unsigned i = 4; i < 7; ++i)
            ScriptFloat(i) *= share;
    });
    // CRunningScript::ProcessCommands0To99: a0 is the script, and its
    // instruction pointer (+0x18) is past the command, at the operands.
    scriptCommand = safetymips::create_mid(Address<0x8958D50>(), [](SafetyMipsContext& regs) {
        if (!alternating)
            return;
        const auto space = uint32_t(reinterpret_cast<uintptr_t>(Space()));
        const auto ip = *reinterpret_cast<const uint32_t*>(uint32_t(regs.a0) + 0x18);
        const uint32_t operands = ip >= space ? ip - space : ip;
        for (unsigned i = 0; i < activeCount; ++i)
        {
            auto& entry = active[i];
            if (entry.operands != operands || !entry.fix->operand)
                continue;
            entry.skip = !entry.skip;
            Write(entry.at, *entry.fix, entry.skip ? entry.fix->patched : entry.fix->original);
            return;
        }
    });
    // COMMAND_LOAD_AND_LAUNCH_MISSION_INTERNAL runs the new mission's first
    // instructions right after reading it.
    processMission.fun = injector::MakeCALL(Address<0x88E5008>(), BeginMission).get();
    // CPed::AnswerMobile only hands over the phone while it is being raised. A
    // ped that is falling or landing at that moment skips it and talks into an
    // empty hand, so a ped that is already talking gets the phone as well.
    injector::WriteMemory<uint32_t>(Address<0x89A23BC>(), 0x1220FFE8); // beqz $s1, 0x89A2360
}
}
