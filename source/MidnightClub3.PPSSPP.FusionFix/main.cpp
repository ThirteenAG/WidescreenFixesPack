#include "Game.hpp"
#include "Shared/Console/PortableCfg.hpp"
extern "C"
{
    PSP_MODULE_INFO("MidnightClub3.FusionFix", PSP_MODULE_USER, 2, 0);
}
namespace mcdub
{
    namespace
    {
        int Install()
        {
            if (!BeginWithNotice())
                return -1;
            IniValue defaults[] = {{"MAIN", "DualAnalogPatch", "1"},     {"MAIN", "ForceAspectRatio", "Auto"},
                                   {"MAIN", "HudScale", "1.0"},          {"MAIN", "HudAspectRatioConstraint", "Auto"},
                                   {"MAIN", "SkipIntro", "1"},           {"MAIN", "FOVFactor", "1.0"},
                                   {"MAIN", "CutsceneBorders", "3"},     {"MAIN", "TextLanguage", "auto"},
                                   {"MAIN", "GamepadCameraSpeed", "1.0"}, {"MAIN", "FPSLimit", "30"}};
            CompleteCfg(cfgPath, defaults);
            ReadMenuOptions();
            // Resolve all game sites before any feature writes or dereferences them.
            constexpr const char* sites[] = {
                hudManagerPattern,
                "00 00 90 C4 04 00 8F C4 80 41 04 3C",
                "20 FD BD 27 0C 00 85 90 B4 02 B4 E7",
                "34 01 18 C6 0E 3C 04 3C 35 FA 84 34",
                "50 FD BD 27 88 02 B1 AF 25 88 80 00",
                "70 FF BD 27 7C 00 B0 AF 25 80 80 00",
                "80 20 04 00 21 20 04 02 0C 00 84 8C 00 02 05 34 03 00 06 34",
                "90 02 86 90 21 00 C0 10 FF 00 A5 30",
                "90 FF BD 27 48 00 B3 AF 00 00 25 8D",
                "?? ?? ?? ?? 01 00 05 34 AA 3F 04 3C",
                "B0 FF BD 27 04 00 86 8C 2C 00 B2 AF",
                "B0 FF BD 27 25 30 80 00 2C 00 B1 AF",
                "B0 FF BD 27 38 00 B2 AF ?? ?? 12 3C ?? ?? 52 26 38 00 44 8E",
                "B0 FF BD 27 84 00 86 90 38 00 B7 AF",
                "C0 FE BD 27 ?? ?? 86 8F 1C 01 B1 AF",
                "C0 FF BD 27 00 00 85 8C 2C 00 B0 AF",
                "D0 FF BD 27 10 00 B0 AF 14 00 B1 AF 25 80 80 00 25 88 A0 00 08 00 24 8E",
                "E0 FF BD 27 10 00 B4 E7 14 00 B6 E7",
                "E0 FF BD 27 10 00 BF AF ?? ?? 84 8F",
                "E0 FF BD 27 30 01 85 8C 10 00 B0 AF 25 80 80 00 01 00 A4 30",
                "E0 FF BD 27 44 00 85 8C 10 00 BF AF 01 00 A6 30",
                "E0 FF BD 27 ?? ?? 85 8F 10 00 BF AF 06 00 85 50",
                "F0 FF BD 27 1C 00 A2 8F FF 00 43 30",
                "FF 00 2A 31 ?? ?? 09 3C 19 00 40 15",
            };
            for (const auto* site : sites)
            {
                if (!pattern.get_first(site, 0))
                {
                    PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
                    return -1;
                }
            }
            const auto hudManager = pattern.get_first(hudManagerPattern, 0);
            if (!range_pattern.get_first(hudManager, hudManagerSize, hudElementPattern, 0) ||
                range_pattern.get(maxHudElementHooks, hudManager, hudManagerSize, hudElementPattern, 0))
            {
                PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
                return -1;
            }
            InstallAspect();
            InstallHud();
            InstallMovie();
            InstallFrame();
            InstallCamera();
            InstallIntro();
            InstallNativeMenu();
#ifndef NDEBUG
            logger.WriteF("Patches: %u aspect %f", unsigned(injector::detail::startup.error), double(targetAspect));
#endif
            return Finish();
        }
    } // namespace
} // namespace mcdub
extern "C" int module_start(SceSize, void*)
{
    if (!mcdub::StartReported("MC3", mcdub::cfgPath))
        return 0;
    return mcdub::Install();
}
