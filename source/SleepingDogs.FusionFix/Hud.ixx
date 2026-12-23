module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Hud;

import Engine;

// The HUD is one Flash movie made for 1920x1080. It is fitted into the screen, so on other shapes it stays in a 16:9
// box in the middle. Its clips at the left and the right move out to the sides of the screen, or of the box chosen with
// MAIN.HudAspectRatioConstraint, and on screens narrower than 16:9 the clips at the top and the bottom move up and down.
// The clips are moved once, when the movie starts and when the screen or the setting changes. The game draws the map
// under the ring of the movie itself, so its place is moved with the ring. The marker of the objective is limited to the
// same area as the clips.

namespace Hud
{
    constexpr double StageWidth = 1920.0;
    constexpr double StageHeight = 1080.0;

    std::atomic<float> fConstraint = 0.0f;      // 0: the screen

    enum Side
    {
        Near = -1,      // left, top
        Middle = 0,
        Far = 1,        // right, bottom
    };

    struct Clip
    {
        std::string_view name;
        Side horizontal, vertical;
    };

    constexpr Clip Clips[] = {
        { "mc_HealthBar", Near, Far },
        { "circle_mask", Near, Far },
        { "mcOuterRing", Near, Far },
        { "mc_MinimapPulse", Near, Far },
        { "mc_secondaryTutorial", Near, Far },
        { "mcHeatMeter", Near, Far },
        { "mc_healthupdate", Near, Far },
        { "mc_xpFlasher", Near, Far },
        { "mc_CombatMeter", Near, Middle },
        { "mc_TallyList", Near, Middle },
        { "mc_MissionHealthTarget", Near, Middle },
        { "mc_RadioStations", Near, Near },
        { "mc_WeaponSwitcher", Far, Near },
        { "mc_Money", Middle, Near },
        { "mc_RaceHUD", Far, Near },
        { "mc_socialWidget", Far, Far },
        { "mc_smartphone_anim", Far, Middle },
        { "mc_smartphone", Far, Middle },
        { "mc_smartphoneReminderIcon", Far, Far },
        { "mc_infoFlasher", Middle, Near },
        { "mc_regionIndicator", Middle, Near },
        { "mc_GameplayHelp", Middle, Far },
    };

    // Where the scripts put a clip back to
    constexpr const char* RightPositions[] = { "STATGAME_X_POS_NORMAL", "STATGAME_X_POS_TWEENED" };

    struct Offset
    {
        double x = 0.0, y = 0.0;
        bool operator==(const Offset&) const = default;
    };

    // How far the sides of the area are from the sides of the movie's stage
    Offset Area()
    {
        const double screen = Engine::AspectRatio();
        double area = screen;
        if (fConstraint > 0.0f)
            area = ClampHudAspectRatio(fConstraint, float(screen));
        const double stage = StageWidth / StageHeight;
        if (screen >= stage)
            return { std::round((area / stage - 1.0) * StageWidth / 2.0), 0.0 };
        return { 0.0, std::round((stage / screen - 1.0) * StageHeight / 2.0) };
    }

    // What the clips of a movie were moved by is kept in the movie, a new one starts without it
    Offset Applied(Flash::Movie* movie)
    {
        return { Flash::Number(movie, "gFixOffsetX").value_or(0.0), Flash::Number(movie, "gFixOffsetY").value_or(0.0) };
    }

    void Move(Flash::Movie* movie, const std::string& path, double distance)
    {
        if (!distance)
            return;
        if (auto position = Flash::Number(movie, path.c_str()))
            Flash::Set(movie, path.c_str(), *position + distance);
    }

    // How much larger the screen is than the stage
    Offset Cover()
    {
        const double ratio = Engine::AspectRatio() / (StageWidth / StageHeight);
        return { std::max(ratio, 1.0), std::max(1.0 / ratio, 1.0) };
    }

    // The low health effect covers the 16:9 stage, and narrower screens when the movie starts
    void CoverScreen(Flash::Movie* movie)
    {
        constexpr double StageScale = 150.0;
        const Offset cover = Cover();
        const Offset applied{ Flash::Number(movie, "gFixCoverX").value_or(1.0), Flash::Number(movie, "gFixCoverY").value_or(1.0) };
        if (cover == applied)
            return;
        Flash::Set(movie, "mc_lowHealth._xscale", StageScale * cover.x);
        Flash::Set(movie, "mc_lowHealth._yscale", StageScale * cover.y);
        Flash::Set(movie, "mc_lowHealth._x", (1.0 - cover.x) * StageWidth / 2.0);
        Flash::Set(movie, "mc_lowHealth._y", (1.0 - cover.y) * StageHeight / 2.0);
        Flash::Set(movie, "gFixCoverX", cover.x);
        Flash::Set(movie, "gFixCoverY", cover.y);
    }

    // The script puts the money beside the weapon or the race display, or to the edge, at fixed places
    void PlaceMoney(Flash::Movie* movie, double distance)
    {
        constexpr double Beside = 1210.0, AtEdge = 1530.0;
        static double placed = 0.0;
        auto position = Flash::Number(movie, "mc_Money._x");
        if (!distance || !position || *position == placed)
            return;
        const bool beside = Flash::Number(movie, "mc_WeaponSwitcher.mc_equipped._alpha").value_or(0.0) > 0.0 || Flash::Boolean(movie, "mc_RaceHUD._visible");
        placed = (beside ? Beside : AtEdge) + distance;
        Flash::Set(movie, "mc_Money._x", placed);
    }

    // The camera of the phone has its own box for the objective, so the box is also placed each time it is shown
    void PlaceObjective(Flash::Movie* movie, const Offset& area)
    {
        Flash::Set(movie, "mc_ObjectiveFlasherTarget._x", area.x * Near);
    }

    SafetyHookInline shShowObjective{};
    void ShowObjective(void* widget, void* screen, const char* text, const char* type)
    {
        if (auto movie = Flash::Of(screen))
            PlaceObjective(movie, Area());
        shShowObjective.unsafe_call<void>(widget, screen, text, type);
    }

    using ReadMapPositionFn = void (*)(void* map, void* screen);
    ReadMapPositionFn ReadMapPosition = nullptr;

    // Where the game draws the map under the ring
    GameRef<float> fMapCenterX, fMapCenterY;
    double nMapCenterX = 0.0, nMapCenterY = 0.0;

    void Update(void* screen)
    {
        constexpr size_t Minimap = 0x90;
        constexpr size_t LastRotation = 0x4C;
        auto movie = Flash::Of(screen);
        if (!movie)
            return;
        CoverScreen(movie);
        const Offset area = Area();
        const Offset applied = Applied(movie);
        PlaceMoney(movie, area.x);
        if (area == applied)
            return;

        const Offset move{ area.x - applied.x, area.y - applied.y };
        for (auto& clip : Clips)
        {
            Move(movie, std::string(clip.name) + "._x", move.x * clip.horizontal);
            Move(movie, std::string(clip.name) + "._y", move.y * clip.vertical);
        }
        for (auto position : RightPositions)
            Move(movie, position, move.x);
        PlaceObjective(movie, area);
        Flash::Set(movie, "gFixOffsetX", area.x);
        Flash::Set(movie, "gFixOffsetY", area.y);
        auto map = static_cast<uint8_t*>(screen) + Minimap;
        ReadMapPosition(map, screen);
        fMapCenterX = float(nMapCenterX - area.x);
        fMapCenterY = float(nMapCenterY + area.y);
        // The map is only drawn anew when it turns or moves
        Engine::Field<float>(map, LastRotation) = -1000.0f;
    }

    SafetyHookInline shUpdate{};
    void OnUpdate(void* screen, float delta)
    {
        Update(screen);
        shUpdate.unsafe_call<void>(screen, delta);
    }
}

namespace ObjectiveMarker
{
    // The marker's place on the stage is moved so that the whole area starts at 0, the limits grow by the same, and the
    // result is moved back
    Hud::Offset area;

    void Hook()
    {
        auto position = hook::pattern("F3 0F 10 10 F3 0F 10 40 04 F3 0F 10 48 08");
        static auto shPosition = safetyhook::create_mid(position.get_first(), [](SafetyHookContext& regs)
        {
            area = Hud::Area();
            auto place = reinterpret_cast<float*>(regs.rax);
            place[0] += float(area.x);
            place[1] += float(area.y);
        });

        auto stage = hook::pattern("F3 44 0F 11 AD 98 02 00 00");
        static auto shStage = safetyhook::create_mid(stage.get_first(), [](SafetyHookContext& regs)
        {
            regs.xmm15.f32[0] += float(area.x * 2.0);
            regs.xmm13.f32[0] += float(area.y * 2.0);
        });

        auto result = hook::pattern("48 8B 4C 24 70 48 8B 01 4C 8D 45 50 48 8B 55 80 FF 90 E0 00 00 00 4C 89 65 30");
        static auto shResult = safetyhook::create_mid(result.get_first(), [](SafetyHookContext& regs)
        {
            auto place = reinterpret_cast<double*>(regs.rbp + 0x50);
            place[0] -= area.x;
            place[1] -= area.y;
        });
    }
}

class HudFix
{
public:
    HudFix()
    {
        WFP::onInitEvent() += []()
        {
            auto read = []()
            {
                Hud::fConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint")).value_or(0.0f);
            };
            read();
            FixSettings().OnChange("MAIN.HudAspectRatioConstraint", read);

            auto readMapPosition = hook::pattern("40 57 48 83 EC 60 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 70 48 89 74 24 78 48 8B F9 48 8B 42 60");
            Hud::ReadMapPosition = reinterpret_cast<Hud::ReadMapPositionFn>(readMapPosition.get_first());

            auto mapCenter = hook::pattern("F3 44 0F 2C 05 ? ? ? ? F3 0F 2C 15");
            Hud::fMapCenterY.SetAddress(Engine::Operand<float>(mapCenter.get_first(5)));
            Hud::fMapCenterX.SetAddress(Engine::Operand<float>(mapCenter.get_first(13)));
            Hud::nMapCenterX = Hud::fMapCenterX;
            Hud::nMapCenterY = Hud::fMapCenterY;

            auto update = hook::pattern("48 89 74 24 10 57 48 83 EC 60 33 F6");
            Hud::shUpdate = safetyhook::create_inline(update.get_first(), Hud::OnUpdate);

            auto showObjective = hook::pattern("4C 8B DC 57 41 54 41 56 48 81 EC A0 00 00 00 48 C7 44 24 30 FE FF FF FF 49 89 5B 08 49 89 6B 10 49 89 73 18 4D 8B F1 49 8B E8 48 8B DA");
            Hud::shShowObjective = safetyhook::create_inline(showObjective.get_first(), Hud::ShowObjective);

            ObjectiveMarker::Hook();
        };
    }
} HudFix;
