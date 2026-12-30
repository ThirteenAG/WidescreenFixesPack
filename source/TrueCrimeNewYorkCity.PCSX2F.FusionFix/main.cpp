#ifdef WFP_CONSOLE_DEBUG
#include "../Shared/Console/Debug/EEView.hpp"
#endif
#include "Game.hpp"
#include "Sites.hpp"
#include "../Shared/Console/PS2Settings.hpp"
#include "../Shared/Console/Ps2PluginConflict.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
PCSX2F_CFG_SETTINGS()
PCSX2F_CFG_PEER_SETTINGS()
PCSX2F_STATE_LOAD_GENERATION()
PCSX2F_EFFECTIVE_ASPECT()

extern "C"
{
    int CompatibleCRCList[] = {0x42A9C4EC, 0x7A9D67B8, 0x77B4F13C, static_cast<int>(0xB1AC3BEB)};
    int CompatibleElfCRCList[] = {0x42A9C4EC, 0x1118ACD0, 0x7A9D67B8, static_cast<int>(0xB73CDCFA),
                                  0x77B4F13C, static_cast<int>(0xA4334B91), static_cast<int>(0xB1AC3BEB),
                                  static_cast<int>(0xB2D44C6C)};
    int PCSX2Data[PCSX2Data_Size] = {1};
    char OSDText[OSDStringNum][OSDStringSize] = {{1}};
    char FrameLimitUnthrottle;
}

namespace
{
    using namespace tcny;
#ifdef WFP_CONSOLE_DEBUG
    SafetyMipsMid debugView, debugPad;

    void WorldCamera(SafetyMipsContext& regs)
    {
        using namespace ee_view;
        const auto camera = uintptr_t(regs.s0);
        if (!camera || Read<uint32_t>(camera) != gameCamera || Cinema() || (loading && *loading)) return;

        // The stack copy includes the parent transform. Local Y points down.
        // Map world negative Y to host Z and invert the camera's down vector.
        auto* m = reinterpret_cast<float*>(uintptr_t(regs.sp));
        const auto axis = [](const float* v) -> Vector { return { v[0], v[2], -v[1] }; };
        const auto invert = [](Vector v) -> Vector { return { -v.x, -v.y, -v.z }; };
        Pose pose{ axis(m + 12), axis(m + 8), invert(axis(m + 4)), axis(m), 0 };
        if (!publish("True Crime: New York City", pose, fovFactor)) return;
        const auto store = [](float* v, Vector p)
        {
            v[0] = p.x;
            v[1] = -p.z;
            v[2] = p.y;
        };
        store(m, pose.right);
        store(m + 4, invert(pose.up));
        store(m + 8, pose.forward);
        store(m + 12, pose.position);
    }

    void PadPacket(SafetyMipsContext& regs)
    {
        const auto device = uintptr_t(regs.s0);
        if (Read<uint8_t>(device + 0x1D0) || Read<uint8_t>(device + 0x1D1)) return;
        const auto index = Read<uint32_t>(device + 0x1C4);
        if (index < 4)
            ee_view::neutral(reinterpret_cast<uint8_t*>(device + 0x140 + index * 32), unsigned(regs.v0));
    }

#endif
    constexpr console::ps2settings::Value defaults[] = {
        {"MAIN", "SkipIntro", "1"},          {"MAIN", "ForceAspectRatio", "Auto"},
        {"MAIN", "HudAspectRatioConstraint", "Auto"}, {"MAIN", "FOVFactor", "1.0"},
        {"MAIN", "CutsceneBorders", "3"},    {"MAIN", "AnimatedCutsceneBorders", "1"},
        {"MAIN", "FPSLimit", "60"},          {"MAIN", "UnthrottleEmuDuringLoading", "1"},
        {"MAIN", "SkipPressStart", "1"}};
    console::ps2settings::Value options[sizeof(defaults) / sizeof(*defaults)];

    bool ReadOptions(bool startup)
    {
        decltype(options) next;
        std::memcpy(next, defaults, sizeof(next));
        if (!(startup ? console::ps2settings::load(next) : console::ps2settings::read(next)))
        {
            return false;
        }
        std::memcpy(options, next, sizeof(options));
        return true;
    }

    void ApplySettings()
    {
        forcedAspect = console::parse_forced_aspect(options[1].value);
        hudAspect = console::parse_hud_aspect(options[2].value);
        char* end = nullptr;
        const float factor = std::strtof(options[3].value, &end);
        fovFactor = end != options[3].value && std::isfinite(factor) ? std::clamp(factor, 0.5f, 2.0f) : 1.0f;
        cutsceneBorders = std::clamp(std::atoi(options[4].value), 0, 3);
        animatedBorders = console::ps2settings::boolean(options[5], true);
    }
    void Rejected(pcsx2_hook_status status)
    {
        std::snprintf(OSDText[0], OSDStringSize, "True Crime fix disabled: patch validation failed (%u)", unsigned(status));
    }
    uintptr_t Absolute(uintptr_t at)
    {
        return (uintptr_t(injector::ReadMemory<uint16_t>(at)) << 16) + int16_t(injector::ReadMemory<uint16_t>(at + 4));
    }
    bool Required(uintptr_t value, const char* name)
    {
        if (value)
        {
            return true;
        }
        std::snprintf(OSDText[0], OSDStringSize, "True Crime fix disabled: missing %s pattern", name);
        return false;
    }
} // namespace

namespace tcny
{
    // Once per frame: the CFG is read again about every half second and after a state load.
    void PollSettings()
    {
        static uint32_t frames;
        static uint32_t lastAttemptGeneration;
        const uint32_t generation = *reinterpret_cast<volatile uint32_t*>(&PCSX2FStateLoadGeneration);
#ifdef WFP_CONSOLE_DEBUG
        ee_view::sample(generation, enable60 ? 17 : 34);
#endif
        if (generation == lastAttemptGeneration && ++frames < 30)
        {
            return;
        }
        // A new restore tries immediately. If the CFG is busy, the next poll
        // interval retries from defaults even with no additional state load.
        lastAttemptGeneration = generation;
        frames = 0;
        if (ReadOptions(false))
        {
            ApplySettings();
        }
    }
} // namespace tcny

extern "C" void init()
{
    static constexpr const char* oldPlugins[] = {
        "TrueCrimeNewYorkCity.PCSX2F.WidescreenFix.elf",
    };
    if (console::ps2conflict::Found(oldPlugins, OSDText))
        return;
    if (injector::InitializeCheckedRuntime(Rejected) != PCSX2_HOOK_OK)
    {
        return;
    }
    std::memcpy(options, defaults, sizeof(options));
    if (!ReadOptions(true))
    {
        std::snprintf(OSDText[0], OSDStringSize, "CFG settings unavailable: update the plugin injector for CFG support.");
    }
    ApplySettings();
    const bool skipIntro = console::ps2settings::boolean(options[0], true);
    enable60 = std::strtol(options[6].value, nullptr, 10) != 30;
    unthrottle = console::ps2settings::boolean(options[7], true);
    // Fast-forward from boot until the first engine frame reports its loading state.
    FrameLimitUnthrottle = unthrottle;
    // The emulator reports 128 MB of RAM; before starting the next program the game then
    // takes the devkit TLB path, which a retail BIOS doesn't have (the jump to 0x00400397).
    // Both programs keep the retail path.
    const auto memorySize = sites::at_130528();
    if (!Required(memorySize, "memory size check"))
    {
        FrameLimitUnthrottle = 0;
        return;
    }
    injector::WriteMemory<uint32_t>(memorySize + 8, 0x3C020200); // LUI v0, 0x0200 (32 MB)
    // The launcher and the streamed TC2 engine are separate ELF generations.
    if (const auto intro = sites::at_100350())
    {
        if (skipIntro)
        {
            injector::MakeNOP(intro);
        }
        const auto sprite = sites::at_104C90(), picture = sites::at_111F08(), splash = sites::at_105948();
        if (Required(sprite, "start-up sprites") && Required(picture, "start-up video") && Required(splash, "copyright screen"))
        {
            InstallLauncher(sprite, picture, splash);
        }
        injector::FlushCaches();
        return;
    }
    const auto load = sites::at_1FD788(), processCall = sites::at_1FE0C4();
    const auto frameCall = sites::at_4A1C60(), intervalCall = sites::at_4A1CC0();
    const auto wide = sites::at_204EBC(), scale = sites::at_204DD8();
    const auto width = sites::at_2346E8(), layout = sites::at_23C638();
    const auto subtitle = sites::at_20BA48(), models = sites::at_255E88(), map = sites::at_265744();
    const auto menuBlips = sites::at_265224(), radarBlips = sites::at_267F74(), blips = sites::at_268094();
    const auto radar = sites::at_2517A8(), radarDisc = sites::at_2478FC(), radarClip = sites::at_2519D0();
    const auto barsBegin = sites::at_20B4C0(), barsHeight = sites::at_20B66C(), barsEnd = sites::at_20B780();
    const auto barsReset = sites::at_20B430(), cinemaStart = sites::at_1F1318();
    const auto cameraConstructor = sites::at_16B4D8(), projection = sites::at_4A1924(), manager = sites::at_204E1C();
    const auto loadPage = sites::at_234048(), unloadPage = sites::at_234358();
    const auto frontEnd = sites::at_205E20();
#ifdef WFP_CONSOLE_DEBUG
    const auto worldView = pattern.get(0, "2D 28 00 02 ? ? ? 0C 2D 20 A0 03 2D 20 20 02 ? ? ? 0C 2D 28 A0 03", 12);
    const auto padPacket = pattern.get(0, "D1 01 05 92 39 00 40 18 01 00 11 24 D2 01 03 92 13 00 71 10 02 00 62 28", 12);
    if (!Required(worldView, "world transform") || !Required(padPacket, "controller packet"))
    {
        FrameLimitUnthrottle = 0;
        return;
    }
#endif
    const uintptr_t required[] = {load,       processCall, frameCall,  intervalCall, wide,       scale,
                                  width,      layout,      subtitle,   models,       map,        menuBlips,
                                  radarBlips, blips,       radar,      radarDisc,    radarClip,  barsBegin,
                                  barsHeight, barsEnd,     barsReset,  cinemaStart,  cameraConstructor, projection, manager,
                                  loadPage,   unloadPage,  frontEnd};
    const char* names[] = {"loading",    "game state",    "frame",       "interval",       "native widescreen",
                           "projection", "HUD width",     "HUD layout",  "subtitles",      "models",
                           "map",        "menu blips",    "radar blips", "blip origin",    "radar",
                           "radar disc", "radar clip",    "bars",        "bar height",     "bar drawing",
                           "bar reset",  "cinematic",     "game camera", "world camera", "2D manager",
                           "page load",  "page unload",   "front end"};
    for (unsigned i = 0; i < sizeof(required) / sizeof(*required); ++i)
    {
        // Without the per-frame loading check, boot fast-forward would never end.
        if (!Required(required[i], names[i]))
        {
            FrameLimitUnthrottle = 0;
            injector::FlushCaches();
            return;
        }
    }
    display.width = sites::at_204DB0() ? 512.0f : 640.0f;
    display.refresh();
    loading = reinterpret_cast<int*>(Absolute(load));
    mapCallers[0] = menuBlips + 8;
    mapCallers[1] = radarBlips + 8;
    // Cinematic start stores the world flag and passes the world's bars to the reset call.
    cinemaOffset = injector::ReadMemory<uint16_t>(cinemaStart + 8);
    cinemaBarsOffset = injector::ReadMemory<uint16_t>(cinemaStart + 0x10);
    worldPointer = Absolute(barsReset + 0x18);
    runningOffset = injector::ReadMemory<uint16_t>(frontEnd + 0x18);
    // Game camera constructor: lui v1, hi ... addiu v1, v1, lo (its update function).
    gameCamera = (uintptr_t(injector::ReadMemory<uint16_t>(cameraConstructor + 0xC)) << 16) +
                 int16_t(injector::ReadMemory<uint16_t>(cameraConstructor + 0x18));
    hudManager = (uintptr_t(injector::ReadMemory<uint16_t>(manager)) << 16) +
                 int16_t(injector::ReadMemory<uint16_t>(manager + 0x14));
    const auto process = injector::GetBranchDestination(processCall).as_int();
    InstallTiming(process, frameCall + 16, intervalCall, wide, loadPage, unloadPage);
    InstallHud(width, layout, subtitle, models, map, blips, radar, radarDisc, scale);
    InstallCutscene(barsBegin, barsHeight, barsEnd, barsReset);
    InstallCamera(projection);
#ifdef WFP_CONSOLE_DEBUG
    debugView = safetymips::create_mid<&WorldCamera>(worldView);
    debugPad = safetymips::create_mid<&PadPacket>(padPacket);
#endif
    if (console::ps2settings::boolean(options[8], true))
    {
        const auto title = sites::at_2587E0(), modalInput = sites::at_258A38();
        if (title && modalInput)
        {
            InstallTitleSkip(title, Absolute(modalInput));
        }
        else
        {
            std::snprintf(OSDText[0], OSDStringSize, "Skip Press Start could not find the title menu.");
        }
    }
    // Optional: builds without this driver code keep the original zone.
    if (const auto traffic = sites::at_19ABDC())
    {
        InstallTraffic(traffic);
    }
    injector::WriteMemory<uint32_t>(wide, 0x0000282B);      // SLTU a1, zero, zero
    injector::WriteMemory<uint32_t>(radarClip, 0x00073A00); // SLL a3, a3, 8
    // A rejected session installs nothing, including the frame hook that ends boot fast-forward.
    if (injector::FlushCaches() != PCSX2_HOOK_OK)
    {
        FrameLimitUnthrottle = 0;
    }
}
extern "C" int main()
{
    return 0;
}
