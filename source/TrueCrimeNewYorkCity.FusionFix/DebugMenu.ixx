module;

#include <stdafx.h>
#include "overlay/Debug.hpp"
#include <cmath>
#include <mutex>
#include <optional>

export module DebugMenu;

import ComVars;

// Debug builds: the free camera (Ctrl+B) and the debug menu's world controls.
//
// The free camera replaces the camera's world matrix the frame is drawn with, just before the view is made from it;
// the game's camera itself keeps running untouched, so Ctrl+B back returns to it without a jump. The matrix rows are
// right, down and forward, then the position; the world's y axis points down.
//
// The clock counts 1/60 s from midnight (a day is 5184000); scripts set it, the world update advances it. The rain
// intensity (0..1) and the number of drops go through the game's own setters, as its random weather does; scripts
// set the rain again all the time, so a chosen weather is set again every frame before the world is drawn. The world
// timer's scale multiplies the world's step; the game sets it back to 1 after its own slow motion.
namespace TCDebug
{
    struct Row
    {
        float x, y, z, w;
    };

    struct Matrix
    {
        Row x, y, z, p;
    };

    constexpr int DayLength = 5184000;
    GameRef<int> Clock;
    GameRef<float> WorldTimeScale;
    void (__cdecl* SetRainIntensity)(float) = nullptr;
    int (__cdecl* SetRainDrops)(float) = nullptr;
    void (__fastcall* PlayerMoved)(void* player, void* edx, int flags, int unused) = nullptr;
    void (__fastcall* PlayerPlaced)(void* player) = nullptr;
    float* SettleTime = nullptr;
    SafetyHookMid ViewHook;

    // Changes from the menu (overlay thread), made at the view hook on the game's thread
    std::mutex PendingMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    std::optional<int> PendingClock;
    std::atomic_int Weather{ 0 };     // 0 = the game's, 1 = dry, 2 = rain
    std::atomic_bool ClockFrozen{ false };
    std::atomic<float> Speed{ 1.0f };
    int FrozenClock = 0;

    asi_debug::Vector ToDebug(const Row& row) { return { row.x, row.y, row.z }; }
    Row FromDebug(const asi_debug::Vector& v, float w) { return { v.x, v.y, v.z, w }; }

    // The player on its own: with a parent (a vehicle, or someone holding it) its place follows the parent
    uint8_t* PlayerOnFoot()
    {
        auto player = static_cast<uint8_t*>(pPlayer.get());
        if (!player || *reinterpret_cast<void**>(player + 48))
            return nullptr;
        return player;
    }

    Matrix& PlayerMatrix(uint8_t* player)
    {
        return *reinterpret_cast<Matrix*>(player + 80);
    }

    // As the game's own debug camera moves the player: the position, then its update and its controller's reset
    void Teleport(uint8_t* player, const asi_debug::Vector& position)
    {
        PlayerMatrix(player).p = FromDebug(position, 1.0f);
        PlayerMoved(player, nullptr, 24, 0);
        auto controller = *reinterpret_cast<uint8_t**>(player + 224);
        reinterpret_cast<void(__thiscall*)(void*)>((*reinterpret_cast<void***>(controller))[6])(controller);
        controller = *reinterpret_cast<uint8_t**>(player + 224);
        *reinterpret_cast<float*>(controller + 1040) = *SettleTime;
        PlayerPlaced(player);
    }

    void ApplyPending()
    {
        std::lock_guard lock(PendingMutex);
        if (PendingTeleport)
        {
            if (auto player = PlayerOnFoot())
                Teleport(player, *PendingTeleport);
            PendingTeleport.reset();
        }
        if (PendingClock)
        {
            Clock = *PendingClock;
            FrozenClock = *PendingClock;
            PendingClock.reset();
        }
        if (const int weather = Weather.load())
        {
            const float rain = weather == 2 ? 1.0f : 0.0f;
            SetRainIntensity(rain);
            SetRainDrops(rain);
        }
        if (ClockFrozen)
            Clock = FrozenClock;
        else
            FrozenClock = Clock;
        // Held while not 1; back to 1 once when the menu returns to normal speed
        static float applied = 1.0f;
        const float speed = Speed.load();
        if (speed != 1.0f || applied != 1.0f)
            WorldTimeScale = speed;
        applied = speed;
    }

    void View(Matrix& view)
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        ApplyPending();

        // A new level (a new player) ends the flight: the camera would be where the last level was
        static void* lastPlayer = nullptr;
        if (pPlayer.get() != lastPlayer)
        {
            lastPlayer = pPlayer.get();
            asi_debug::FreeCamera::Set(false);
        }

        // How the game's rows relate to the world's up and to each other, kept from the game's own view
        static float upSign = 1.0f, handedness = 1.0f;
        const asi_debug::Vector worldUp{ 0.0f, -1.0f, 0.0f };
        auto position = ToDebug(view.p);
        auto forward = ToDebug(view.z).Normalized();
        auto up = worldUp;
        if (!asi_debug::FreeCamera::Active())
        {
            const auto rowUp = ToDebug(view.y);
            if (std::fabs(rowUp.Dot(worldUp)) > 0.2f)
                upSign = rowUp.Dot(worldUp) > 0.0f ? 1.0f : -1.0f;
            const auto x = ToDebug(view.x);
            handedness = x.Dot(rowUp.Cross(forward)) < 0.0f ? -1.0f : 1.0f;
            if (std::fabs(forward.Dot(worldUp)) < 0.9f)
                asi_debug::FreeCamera::rightHanded = forward.Cross(worldUp).Dot(x) > 0.0f;
        }
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
            return;
        const auto y = up.Normalized() * upSign;
        const auto x = y.Cross(forward) * handedness;
        view.x = FromDebug(x, view.x.w);
        view.y = FromDebug(y, view.y.w);
        view.z = FromDebug(forward, view.z.w);
        view.p = FromDebug(position, view.p.w);
    }

    void Init()
    {
        // The world render: the current camera's world matrix (its own and its parents'), then handed to the view
        // setter (push eax)
        auto view = hook::pattern("8B 4D 0C 68 ? ? ? ? 51 8D 54 24 ? 52 E8 ? ? ? ? 83 C4 0C 8D 44 24 ? 50 B9 ? ? ? ? E8 ? ? ? ? 8D 4C 24 ? 51 8B CE E8 ? ? ? ? 50 B9");
        ViewHook = safetyhook::create_mid(view.get_first(49), [](SafetyHookContext& context)
        {
            View(*reinterpret_cast<Matrix*>(context.eax));
        });

        // The world update advancing the clock: clock = (clock + rate) % day
        Clock.SetAddress(*hook::pattern("03 C1 33 D2 B9 00 1A 4F 00 F7 F1 89 15").get_first<int*>(13));
        // The rain setters: intensity (clamped to 1) and the number of drops
        SetRainIntensity = hook::pattern("F3 0F 10 0D ? ? ? ? F3 0F 10 44 24 04 0F 2F C1 F3 0F 11 0D ? ? ? ? 77 08").get_first<void(__cdecl)(float)>();
        SetRainDrops = hook::pattern("F3 0F 10 44 24 04 F3 0F 59 05 ? ? ? ? F3 0F 2C C0 85 C0 7F 08").get_first<int(__cdecl)(float)>();
        // The end of the game's slow motion: the world timer's scale back to 1
        WorldTimeScale.SetAddress(*hook::pattern("32 C0 A2 ? ? ? ? A2 ? ? ? ? F3 0F 11 05").get_first<float*>(16));
        // The game's debug camera moving the player (two copies of the same code)
        auto teleport = hook::pattern("6A 18 E8 ? ? ? ? A1 ? ? ? ? 8B 88 E0 00 00 00 8B 11 FF 52 18 A1 ? ? ? ? 8B 88 E0 00 00 00 F3 0F 10 05 ? ? ? ? F3 0F 11 81 10 04 00 00 8B 0D ? ? ? ? E8").count(2);
        PlayerMoved = reinterpret_cast<decltype(PlayerMoved)>(injector::GetBranchDestination(teleport.get(0).get<void>(2)).as_int());
        SettleTime = *teleport.get(0).get<float*>(38);
        PlayerPlaced = reinterpret_cast<decltype(PlayerPlaced)>(injector::GetBranchDestination(teleport.get(0).get<void>(56)).as_int());

        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 200.0f;
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                auto player = PlayerOnFoot();
                if (player)
                    position = ToDebug(PlayerMatrix(player).p);
                return player != nullptr;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
        asi_debug::Menu::SetTime({
            []() { return float(Clock.get()) * 24.0f / float(DayLength); },
            [](float hours)
            {
                std::lock_guard lock(PendingMutex);
                PendingClock = std::clamp(int(std::lround(hours / 24.0f * float(DayLength))) % DayLength, 0, DayLength - 1);
            },
            []() { return ClockFrozen.load(); },
            [](bool frozen) { ClockFrozen = frozen; } });
        asi_debug::Menu::SetWeather({
            { "Game's", "Dry", "Rain" },
            []() { return Weather.load(); },
            [](int index) { Weather = index; } });
        asi_debug::Menu::SetSpeed({
            []() { return Speed.load(); },
            [](float speed) { Speed = speed; } });
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        if constexpr (WFP::DeveloperOverlay)
        {
            WFP::onInitEvent() += []()
            {
                TCDebug::Init();
            };
        }
    }
} DebugMenu;
