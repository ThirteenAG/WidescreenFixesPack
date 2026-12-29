#ifdef WFP_CONSOLE_DEBUG
#include "../Shared/Console/Debug/EEView.hpp"
#endif
#include "Game.hpp"
#include "../Shared/Console/PS2Settings.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
PCSX2F_CFG_SETTINGS()
PCSX2F_CFG_PEER_SETTINGS()
PCSX2F_STATE_LOAD_GENERATION()
PCSX2F_EFFECTIVE_ASPECT()

extern "C"
{
    int CompatibleCRCList[] = {0x61A7E622};
    int CompatibleElfCRCList[] = {0x61A7E622};
    int PCSX2Data[PCSX2Data_Size] = {1};
    char OSDText[OSDStringNum][OSDStringSize] = {{1}};
    char FrameLimitUnthrottle;
}

namespace
{
    using namespace shsm;

    enum Option { SkipIntro, ForceAspectRatio, FOVFactor, HudScale, CutsceneBorders, AnimatedCutsceneBorders, UnthrottleLoading, GamepadIcons };
    constexpr console::ps2settings::Value defaults[] = {
        {"MAIN", "SkipIntro", "1"}, {"MAIN", "ForceAspectRatio", "Auto"},
        {"MAIN", "FOVFactor", "1.0"}, {"MAIN", "HudScale", "1.0"},
        {"MAIN", "CutsceneBorders", "3"}, {"MAIN", "AnimatedCutsceneBorders", "1"},
        {"MAIN", "UnthrottleEmuDuringLoading", "1"}, {"MAIN", "GamepadIcons", "0"}};
    console::ps2settings::Value options[sizeof(defaults) / sizeof(*defaults)];

    bool ReadOptions(bool startup)
    {
        decltype(options) next;
        std::memcpy(next, defaults, sizeof(next));
        if (!(startup ? console::ps2settings::load(next) : console::ps2settings::read(next)))
            return false;
        std::memcpy(options, next, sizeof(options));
        return true;
    }
    float Number(Option option, float low, float high, float fallback)
    {
        char* end = nullptr;
        const float value = std::strtof(options[option].value, &end);
        return end != options[option].value && std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    }
    bool skipIntro, unthrottle;
    void ApplySettings()
    {
        forcedAspect = console::parse_forced_aspect(options[ForceAspectRatio].value);
        fovFactor = Number(FOVFactor, 0.5f, 2.0f, 1.0f);
        hudScale = Number(HudScale, 0.5f, 1.0f, 1.0f);
        cutsceneBorders = int(Number(CutsceneBorders, 0.0f, 3.0f, 3.0f));
        unthrottle = console::ps2settings::boolean(options[UnthrottleLoading], true);
        animatedBorders = console::ps2settings::boolean(options[AnimatedCutsceneBorders], true);
    }

    void Rejected(pcsx2_hook_status status)
    {
        std::snprintf(OSDText[0], OSDStringSize, "Shattered Memories fix disabled: patch validation failed (%u)", unsigned(status));
    }

    // The view window of a camera: half width and half height. A wider screen
    // shows more at the sides; the camera's culling uses the same window.
    pcsx2::GameCallback<int(uintptr_t, float*)> windowCallback;
    injector::hook_back<int(uintptr_t, float*)> setWindow;
    int SetWindow(uintptr_t camera, float* window)
    {
#ifdef WFP_CONSOLE_DEBUG
        const float fovFactor = ee_view::factor ? ee_view::factor : shsm::fovFactor;
#endif
        window[0] *= fovFactor * display.aspect / display.native;
        window[1] *= fovFactor;
        return setWindow.fun(camera, window);
    }

#ifdef WFP_CONSOLE_DEBUG
    // The director places the main camera once per frame. The engine's right
    // vector points to the left of the picture and Y points up.
    pcsx2::GameCallback<int(uintptr_t, const float*, int)> placeCallback;
    injector::hook_back<int(uintptr_t, const float*, int)> place;
    SafetyMipsMid padHook;
    int PlaceCamera(uintptr_t frame, const float* source, int mode)
    {
        using namespace ee_view;
        const auto negate = [](Vector v) -> Vector { return {-v.x, -v.y, -v.z}; };
        Pose pose{yUp(source + 12), yUp(source + 8), yUp(source + 4), negate(yUp(source)), 0};
        if (!publish("Silent Hill: Shattered Memories", pose, fovFactor))
            return place.fun(frame, source, mode);
        alignas(16) float shown[16];
        std::memcpy(shown, source, sizeof(shown));
        yUp(shown, negate(pose.right));
        yUp(shown + 4, pose.up);
        yUp(shown + 8, pose.forward);
        yUp(shown + 12, pose.position);
        return place.fun(frame, shown, mode);
    }
    void PadPacket(SafetyMipsContext& regs)
    {
        constexpr unsigned packet = 12;
        ee_view::neutral(reinterpret_cast<uint8_t*>(uintptr_t(regs.a0) + packet), 20);
    }
#endif

    // The camera director keeps the game's own widescreen choice, normally
    // taken from the console's system settings.
    uintptr_t directorPointer, wideOffset;

    safetymips::GameInline<int64_t(int64_t)> updateHook;
    int64_t Update(int64_t argument)
    {
        static uint32_t frames, lastGeneration;
        const uint32_t generation = *reinterpret_cast<volatile uint32_t*>(&PCSX2FStateLoadGeneration);
#ifdef WFP_CONSOLE_DEBUG
        ee_view::sample(generation, 17);
#endif
        if (generation != lastGeneration || ++frames >= 30)
        {
            lastGeneration = generation;
            frames = 0;
            if (ReadOptions(false))
                ApplySettings();
        }
        display.refresh();
        UpdateStartup();
        // The notices keep their time when they are not skipped.
        FrameLimitUnthrottle = unthrottle && skipIntro && MenuLoading();
        FrameStarts(unthrottle);
        if (const auto director = at<uintptr_t>(directorPointer))
            at<int>(director + wideOffset) = display.wide;
        return updateHook.call(argument);
    }
} // namespace

extern "C" void init()
{
    if (injector::InitializeCheckedRuntime(Rejected) != PCSX2_HOOK_OK)
        return;
    std::memcpy(options, defaults, sizeof(options));
    if (!ReadOptions(true))
        std::snprintf(OSDText[0], OSDStringSize, "CFG settings unavailable: update the plugin injector for CFG support.");
    ApplySettings();
    skipIntro = console::ps2settings::boolean(options[SkipIntro], true);
    display.refresh();

    const auto window = pattern.get(0, "2D 20 A0 00 ? ? ? 0C 2D 28 A0 03", 4);
    const auto update = pattern.get(0, "? ? 02 3C 50 FF BD 27 ? ? 43 8C", 0);
    const auto wide = pattern.get(0, "2D 20 00 02 ? ? ? 0C 02 01 05 24 ? ? 02 3C ? ? 43 8C", 12);
    if (!window || !update || !wide || windowCallback.bind(SetWindow) != PCSX2_HOOK_OK ||
        !InstallScreen() || !InstallMovies(skipIntro) || !InstallLoading() ||
        !InstallButtons(int(Number(GamepadIcons, 0.0f, 3.0f, 0.0f))))
    {
        std::snprintf(OSDText[0], OSDStringSize, "Shattered Memories fix disabled: unsupported game version.");
        return;
    }
    directorPointer = Absolute(wide, wide + 4);
    wideOffset = at<uint16_t>(wide + 8);
    setWindow.fun = injector::MakeCALL(window, windowCallback.address()).get();
#ifdef WFP_CONSOLE_DEBUG
    const auto placeCall = pattern.get(0, "0C 00 42 8E 2D 28 60 02 2D 30 00 00 ? ? ? 0C 04 00 44 8C", 12);
    const auto readPad = pattern.get(0, "80 FF BD 27 30 00 B1 7F 2D 88 80 00", 0);
    if (placeCall && readPad && placeCallback.bind(PlaceCamera) == PCSX2_HOOK_OK)
    {
        place.fun = injector::MakeCALL(placeCall, placeCallback.address()).get();
        padHook = safetymips::create_mid<&PadPacket>(readPad);
    }
    else
        std::snprintf(OSDText[0], OSDStringSize, "Debug camera: not found.");
#endif
    updateHook = safetymips::create_inline_game(update, Update);
    injector::FlushCaches();
}
extern "C" int main()
{
    return 0;
}
