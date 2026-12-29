#include "Game.hpp"
#include "Shared/Console/PortableCfg.hpp"
#include "Shared/Console/PortableSettings.hpp"
#include <algorithm>

extern "C"
{
    PSP_MODULE_INFO("SHSM.FusionFix", PSP_MODULE_USER, 1, 0);
}

namespace shsm
{
    namespace
    {
        IniSnapshot settings;
        SafetyMipsInline updateHook;
        injector::hook_back<void()> update;

        void Update()
        {
            RefreshOptions();
            RefreshAspect();
            UpdateStartup();
            // The notices keep their time when they are not skipped.
            Unthrottle(unthrottle && skipIntro && MenuLoading());
            update.fun();
        }

        // To save the battery the game lowers its processor speed in menus and
        // movies. The choice always ends with its full speed instead.
        void KeepFullClock()
        {
            constexpr uint32_t fullSpeed = 0x34060004; // ori a2, zero, 4
            constexpr uint32_t skipSlowest = 0x10000002; // b past the slowest speed
            injector::WriteMemory(sites::chooseClock + 0x64, fullSpeed);
            injector::WriteMemory(sites::chooseClock + 0x68, skipSlowest);
        }

        int Install()
        {
            if (!BeginWithNotice())
                return -1;
            IniValue defaults[] = {{"MAIN", "ForceAspectRatio", "Auto"}, {"MAIN", "FOVFactor", "1.0"},
                                   {"MAIN", "HudScale", "1.0"}, {"MAIN", "CutsceneBorders", "3"},
                                   {"MAIN", "AnimatedCutsceneBorders", "1"}, {"MAIN", "SkipIntro", "1"},
                                   {"MAIN", "UnthrottleEmuDuringLoading", "1"},
                                   {"MAIN", "DualAnalogPatch", "1"}, {"MAIN", "GamepadIcons", "0"}};
            CompleteCfg(cfgPath, defaults);
            LoadOptions(true);
            // Every place is found before the first one is changed.
            if (!FindSites())
            {
                PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
                return -1;
            }
            InstallScreen();
            InstallCamera();
            InstallMovies();
            InstallInput();
            InstallButtons();
            KeepFullClock();
            updateHook = safetymips::create_inline(sites::update, Update);
            update.fun = updateHook.original<decltype(update.fun)>();
            return Finish();
        }
    } // namespace

    bool FindSites()
    {
        struct Site
        {
            uintptr_t& address;
            const char* bytes;
        };
        const Site list[] = {
            {sites::drawPrimitive, "E0 FF BD 27 08 00 B0 AF 0C 00 B1 AF 10 00 B2 AF 14 00 B3 AF 25 80 80 00"},
            {sites::drawIndexed, "D0 FF BD 27 08 00 B0 AF 0C 00 B1 AF 10 00 B2 AF 14 00 B3 AF 18 00 B4 AF 1C 00 B5 AF 25 80 80 00"},
            {sites::drawLine, "E0 FF BD 27 00 00 B0 AF 04 00 B1 AF 08 00 B2 AF 0C 00 B3 AF 25 90 80 00 25 88 E0 00"},
            {sites::drawMap, "10 CD BD 27 ?? ?? 06 3C ?? ?? C6 8C"},
            {sites::placeMap, "?? ?? ?? ?? 25 28 20 02 0C 00 04 8E 10 00 05 8E"},
            {sites::limitMap, "81 6C 16 46 81 73 14 46 A8 00 8D C6"},
            {sites::limitPlayer, "CC 3D 04 3C CD CC 84 34 00 68 84 44 82 7B 0D 46"},
            {sites::limitLetters, "0F 00 04 34 00 00 05 34 25 30 20 02 78 00 AF C7"},
            {sites::limitMarks, "CC 3D 05 3C CD CC A5 34 00 E0 85 44 50 00 B3 27"},
            {sites::drawBorders, "70 FF BD 27 78 00 B0 AF 25 80 80 00 00 00 A5 8C"},
            {sites::drawSprite, "70 FF BD 27 60 00 B4 E7 64 00 B0 AF"},
            {sites::drawHand, "00 FF BD 27 C8 00 B4 E7 00 A0 80 44"},
            {sites::setView, "F0 FF BD 27 86 63 00 46 00 00 AE E7"},
            {sites::copyImage, "D0 FF BD 27 ?? ?? 04 3C 1C 00 B3 AF"},
            {sites::movieFrame, "E0 FF BD 27 10 00 B0 AF 25 80 80 00 14 00 BF AF ?? ?? ?? ?? 25 20 A0 00 25 20 00 02"},
            {sites::startupScreens, "E0 FE BD 27 10 01 B4 AF ?? ?? 14 3C ?? ?? 94 26 00 00 84 8E 0C 01 B3 AF 04 00 13 34 00 01 B0 AF 04 01 B1 AF 08 01 B2 AF 14 01 BF AF 16 00 93 10"},
            {sites::titleMovies, "?? ?? 05 3C 80 20 11 00 ?? ?? A5 24 21 20 85 00 00 00 84 8C ?? ?? ?? ?? 2B 28 10 00"},
            {sites::readNotice, "?? ?? ?? ?? 25 20 20 02 25 80 40 00 ?? ?? ?? ?? 25 20 20 02 2B 00 00 12 00 00 00 00 04 00 04 8E 00 02 07 34"},
            {sites::findPhone, "?? ?? ?? ?? 25 28 60 02 25 80 40 00 25 20 20 02 ?? ?? ?? ?? 25 28 80 02 15 00 00 12"},
            {sites::loadMenu, "F0 FF BD 27 7C 02 80 AC 01 00 05 34"},
            {sites::readPad, "?? ?? ?? ?? 08 00 05 34 06 00 40 10 00 00 00 00 14 00 04 8E"},
            {sites::updateActions, "C0 FF BD 27 20 00 B0 AF 25 80 80 00 10 00 B6 E7"},
            {sites::readMove, "E0 FF BD 27 30 00 88 8C 04 00 B0 AF"},
            {sites::readTurn, "E0 FF BD 27 08 00 B0 AF 0C 00 B1 AF 25 80 E0 00 25 88 C0 00 00 00 B4 E7 04 00 B6 E7 10 00 B2 AF 14 00 B3 AF 18 00 BF AF ?? ?? ?? ?? 25 90 A0 00 0C 00 4C C4 ?? ?? ?? ?? 00 00 4C E6 08 00 4C C4"},
            {sites::updatePitch, "D0 FF BD 27 0C 00 B4 E7 10 00 B6 E7 18 00 B0 AF"},
            {sites::chooseClock, "01 00 07 34 FF 00 A8 30 04 38 87 00"},
            {sites::findTexture, "F0 FF BD 27 00 00 B0 AF 04 00 BF AF ?? ?? ?? ?? FF 00 B0 30 06 00 40 10"},
            {sites::createRaster, "E0 FF BD 27 0C 00 B3 AF 25 98 80 00 08 00 B2 AF"},
            {sites::lockRaster, "F0 FF BD 27 FF 00 A5 30 25 38 80 00"},
            {sites::unlockRaster, "F0 FF BD 27 00 00 B0 AF 25 80 80 00 ?? ?? 04 3C ?? ?? 85 8C 88 00 A7 8C"},
            {sites::destroyRaster, "F0 FF BD 27 00 00 B0 AF 25 80 80 00 ?? ?? 04 3C 25 28 00 02 04 00 B1 AF 08 00 BF AF ?? ?? ?? ?? ?? ?? 84 24 ?? ?? 11 3C"},
            {sites::update, "D0 FF BD 27 ?? ?? 04 3C ?? ?? 84 8C 04 00 B4 E7"},
        };
        for (const auto& site : list)
        {
            site.address = pattern.get_first(site.bytes, 0);
            if (!site.address || pattern.get(1, site.bytes, 0))
                return false;
        }
        return true;
    }

    void LoadOptions(bool startup)
    {
        if (!settings.Read(cfgPath))
            return;
        char ratio[64];
        if (settings.Text("MAIN", "ForceAspectRatio", ratio, sizeof(ratio)))
        {
            const float forced = console::parse_forced_aspect(ratio);
            automaticAspect = forced <= 0.0f;
            if (!automaticAspect)
                targetAspect = forced;
        }
        fovFactor = std::clamp(settings.Real("MAIN", "FOVFactor", fovFactor), 0.5f, 2.0f);
        hudScale = std::clamp(settings.Real("MAIN", "HudScale", hudScale), 0.5f, 1.0f);
        cutsceneBorders = int(std::clamp(settings.Real("MAIN", "CutsceneBorders", float(cutsceneBorders)), 0.0f, 3.0f));
        animatedBorders = settings.Toggle("MAIN", "AnimatedCutsceneBorders", animatedBorders);
        unthrottle = settings.Toggle("MAIN", "UnthrottleEmuDuringLoading", unthrottle);
        if (startup)
        {
            skipIntro = settings.Toggle("MAIN", "SkipIntro", skipIntro);
            dualAnalog = settings.Toggle("MAIN", "DualAnalogPatch", dualAnalog);
            gamepadIcons = int(std::clamp(settings.Real("MAIN", "GamepadIcons", float(gamepadIcons)), 0.0f, 3.0f));
        }
    }

    // Changes to the settings file apply while playing.
    void RefreshOptions()
    {
        static uint32_t lastRead;
        const uint32_t now = sceKernelGetSystemTimeLow();
        if (now - lastRead < 1000000u)
            return;
        lastRead = now;
        LoadOptions(false);
    }
} // namespace shsm

extern "C" int module_start(SceSize, void*)
{
    if (!shsm::StartReported("SilentHill", shsm::cfgPath))
        return 0;
    return shsm::Install();
}
