#ifdef ASI_OVERLAY
#include <stdafx.h>
#include <optional>
#include "common.h"
#include <minidx8/d3d8.h>
#include "overlay/OverlayD3D8.hpp"
#include "overlay/DebugPage.hpp"

import Skeleton;
import Menu;
import Entity;

namespace
{
    using namespace asi_debug;
    asi_overlay::D3D8Overlay overlay;
    constexpr wchar_t Property[] = L"GTAVC.FusionFix.Debug";
    HMODULE module;

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto previous = reinterpret_cast<WNDPROC>(GetPropW(hwnd, Property));
        LRESULT result{};
        if (overlay.Message(hwnd, msg, wp, lp, result))
            return result;
        if (FreeCamera::Message(msg, wp, lp))
            return 0;
        if (msg == WM_NCDESTROY)
        {
            RemovePropW(hwnd, Property);
            FreeCamera::window = nullptr;
            FreeCamera::Set(false);
        }
        return CallWindowProcW(previous, hwnd, msg, wp, lp);
    }

    void Present()
    {
        if (!pD3D8Device || !*pD3D8Device)
            return;
        auto device = reinterpret_cast<IDirect3DDevice8*>(*pD3D8Device);
        D3DDEVICE_CREATION_PARAMETERS parameters{};
        if (FAILED(device->GetCreationParameters(&parameters)))
            return;
        auto hwnd = parameters.hFocusWindow;
        if (!GetPropW(hwnd, Property))
        {
            auto previous = GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
            if (!previous || !SetPropW(hwnd, Property, reinterpret_cast<HANDLE>(previous)))
                return;
            if (!SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)))
            {
                RemovePropW(hwnd, Property);
                return;
            }
        }
        FreeCamera::window = hwnd;
        overlay.Present(device, module);
    }

    // The game builds the inverse view and copies these axes to the RW frame next.
    void Fly(CMatrix& m)
    {
        Vector eye{ m.px, m.py, m.pz }, forward{ m.fx, m.fy, m.fz }, up{ 0, 0, 1 };
        auto now = std::chrono::steady_clock::now();
        static auto last = now;
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        if (!FreeCamera::Update(dt, eye, forward, up))
            return;
        auto right = up.Cross(forward).Normalized();
        m.GetRight() = CVector(right.x, right.y, right.z);
        m.GetForward() = CVector(forward.x, forward.y, forward.z);
        m.GetUp() = CVector(up.x, up.y, up.z);
        m.GetPosition() = CVector(eye.x, eye.y, eye.z);
    }

    struct Commands
    {
        std::optional<Vector> destination;
        std::optional<float> hours, speed, cars, peds;
        int weather = -1, wanted = -1;
        int model = -1;
        bool health{}, armour{}, weapons{}, clear{};
    } pending;

    // Presentation and CGame::Process run on the main thread.
    Vector position;
    bool available{}, god{};
    float hours{}, speed{ 1.0f }, cars{ 1.0f }, peds{ 1.0f };
    int weather{ -1 };
    CEntity* (*player)();
    CEntity* (*vehicle)();
    void (*setClock)(uint8_t, uint8_t);
    void (*forceWeather)(short);
    void (*releaseWeather)();
    int (*spawnCar)(int);
    void (__thiscall* setWanted)(CEntity*, int);
    int (*giveWeapons)();
    void (*clearArea)(const CVector*, float, char);
    uint8_t *hour, *minute, *pad, *mouse, *keyboard;
    short* forced;
    float *scale, *carDensity, *pedDensity;

    void Tick(SafetyHookContext&)
    {
        auto cmd = std::exchange(pending, Commands{});
        auto ped = player();
        available = ped != nullptr;
        if (!ped)
            return;
        auto car = vehicle();
        auto entity = car ? car : ped;
        if (cmd.destination)
        {
            auto v = *cmd.destination;
            entity->Teleport(CVector(v.x, v.y, v.z));
        }
        auto& pos = entity->GetPosition();
        position = { pos.x, pos.y, pos.z };
        if (cmd.hours)
        {
            int minutes = int(*cmd.hours * 60) % 1440;
            setClock(uint8_t(minutes / 60), uint8_t(minutes % 60));
        }
        if (cmd.weather == 6)
            releaseWeather();
        else if (cmd.weather >= 0)
            forceWeather(short(cmd.weather));
        if (cmd.speed)
            *scale = *cmd.speed;
        if (cmd.cars)
            *carDensity = *cmd.cars;
        if (cmd.peds)
            *pedDensity = *cmd.peds;
        hours = *hour + *minute / 60.0f;
        weather = *forced < 0 ? 6 : *forced;
        speed = *scale;
        cars = *carDensity;
        peds = *pedDensity;
        auto data = reinterpret_cast<uint8_t*>(ped);
        if (cmd.health)
            *reinterpret_cast<float*>(data + 0x354) = 100.0f;
        if (cmd.armour)
            *reinterpret_cast<float*>(data + 0x358) = 100.0f;
        static CEntity* protectedPed{};
        if (protectedPed != ped)
            protectedPed = nullptr;
        static uint8_t savedProofs{}, savedCollision{};
        if (god && !protectedPed)
        {
            protectedPed = ped;
            savedProofs = data[83] & 0x1e;
            savedCollision = data[82] & 2;
            data[83] |= 0x1e;
            data[82] |= 2;
        }
        else if (!god && protectedPed)
        {
            data[83] = (data[83] & ~0x1e) | savedProofs;
            data[82] = (data[82] & ~2) | savedCollision;
            protectedPed = nullptr;
        }
        if (cmd.wanted >= 0)
            setWanted(ped, cmd.wanted);
        if (cmd.weapons)
            giveWeapons();
        if (cmd.clear && !car)
            clearArea(&pos, 30.0f, 0);
        if (cmd.model >= 0)
            spawnCar(cmd.model);
    }

    void Draw(asi_overlay::OverlayUI& ui)
    {
        if (!available)
        {
            ui.Value("Player", "Unavailable");
            return;
        }
        if (ui.Section("Player"))
        {
            pending.health |= ui.Button("Health", nullptr, "Restore");
            pending.armour |= ui.Button("Armour", nullptr, "Restore");
            ui.Toggle("God mode", god, "Block damage to the player.");
            pending.weapons |= ui.Button("Weapons and ammunition", nullptr, "Give");
            static int stars{};
            static const std::vector<std::string> levels{ "0", "1", "2", "3", "4", "5", "6" };
            if (ui.Combo("Wanted level", stars, levels))
                pending.wanted = stars;
            if (ui.Button("Clear wanted level", nullptr, "Clear"))
                pending.wanted = stars = 0;
        }
        if (ui.Section("World"))
        {
            static int selected{};
            static const std::vector<std::string> models{ "Rhino", "Caddy", "Romero", "Love Fist", "Sabre Turbo",
                "Trashmaster", "Hotring A", "Hotring B", "Bloodring A", "Bloodring B" };
            constexpr int ids[]{ 162, 187, 172, 201, 206, 138, 232, 233, 234, 235 };
            ui.Combo("Vehicle", selected, models);
            if (ui.Button("Spawn vehicle", nullptr, "Spawn"))
                pending.model = ids[selected];
            if (ui.Percent("Traffic density", cars, 0.0f, 2.0f))
                pending.cars = cars;
            if (ui.Percent("Pedestrian density", peds, 0.0f, 2.0f))
                pending.peds = peds;
            pending.clear |= ui.Button("Clear area", "On foot only. Remove nearby traffic and pedestrians.", "Clear");
        }
    }
}

extern "C" void UpdateDebugCamera(CMatrix& matrix)
{
    Fly(matrix);
}

void InitGtaOverlay()
{
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&InitGtaOverlay), &module);
    auto clock = hook::pattern("8B 4C 24 08 A1 ? ? ? ? 80 F9 3C A3 ? ? ? ? 8A 54 24 04 66 C7 05").get_first<uint8_t>();
    setClock = reinterpret_cast<decltype(setClock)>(clock);
    hour = *reinterpret_cast<uint8_t**>(clock + 64);
    minute = *reinterpret_cast<uint8_t**>(clock + 46);
    forceWeather = reinterpret_cast<decltype(forceWeather)>(hook::pattern("8B 4C 24 04 66 89 0D ? ? ? ? 66 A1 ? ? ? ? 66 A3 ? ? ? ? 66 89 0D ? ? ? ? C3").get_first());
    auto release = hook::pattern("66 83 0D ? ? ? ? FF C3 00 00 00 00 00 00 00 8B 4C 24 04 66 89 0D").get_first<uint8_t>();
    releaseWeather = reinterpret_cast<decltype(releaseWeather)>(release);
    forced = *reinterpret_cast<short**>(release + 3);
    player = reinterpret_cast<decltype(player)>(hook::pattern("0F B6 05 ? ? ? ? 6B C0 2E 8B 04 C5 ? ? ? ? C3").get_first());
    vehicle = reinterpret_cast<decltype(vehicle)>(hook::pattern("0F B6 05 ? ? ? ? 6B C0 2E 8B 0C C5 ? ? ? ? 85 C9 74 10 80 B9 AC 03").get_first());
    setWanted = reinterpret_cast<decltype(setWanted)>(hook::pattern("8B 44 24 04 8B 89 F4 05 00 00 50 E8 ? ? ? ? C2 04 00 ? ? ? ? ? ? ? ? ? ? ? ? ? 53").get_first());
    giveWeapons = reinterpret_cast<decltype(giveWeapons)>(hook::pattern("B9 ? ? ? ? 6A 00 6A 01 68 ? ? ? ? E8 ? ? ? ? 50 E8 ? ? ? ? 83 C4 0C 6A 01 68 03 01 00 00").get_first());
    clearArea = reinterpret_cast<decltype(clearArea)>(hook::pattern("53 56 57 8B 3D ? ? ? ? 89 FA 55 A1 ? ? ? ? 83 EC 40 8B 5C 24 54").get_first());
    scale = *hook::pattern("D9 05 ? ? ? ? D8 1D ? ? ? ? DF E0 83 C4 0C 80 E4 05 80 FC 01").get_first<float*>(2);
    auto density = hook::pattern("C7 05 ? ? ? ? 00 00 80 3F 66 C7 05 ? ? ? ? 01 00 C7 05 ? ? ? ? 00 00 80 3F").get_first<uint8_t>();
    pedDensity = *reinterpret_cast<float**>(density + 21);
    carDensity = *reinterpret_cast<float**>(density + 2);
    pad = *hook::pattern("B9 ? ? ? ? 6A 00 E8 ? ? ? ? BA ? ? ? ? 89 D0").get_first<uint8_t*>(1);
    spawnCar = reinterpret_cast<decltype(spawnCar)>(hook::pattern("53 56 57 B9 ? ? ? ? 83 EC 20 8B 74 24 30 6A 00 6A 01 68").get_first());
    mouse = *hook::pattern("D9 1D ? ? ? ? D9 05 ? ? ? ? D9 1D ? ? ? ? 83").get_first<uint8_t*>(2) - 8;
    auto keys = hook::pattern("66 A3 ? ? ? ? 66 A1 ? ? ? ? 66 89 35 ? ? ? ? 66 A3 ? ? ? ? 5F 5E 5B C3").get_first<uint8_t>();
    keyboard = *reinterpret_cast<uint8_t**>(keys + 21) - 622;
    static auto input = safetyhook::create_mid(keys + 19, [](SafetyHookContext& regs)
    {
        if (overlay.IsOpen() || (FreeCamera::BlocksGameInput() && !FrontendMenuManager->m_bMenuActive))
        {
            std::memset(pad, 0, 84);
            std::memset(mouse, 0, 16);
            std::memset(keyboard, 0, 624);
            regs.eax &= 0xffff0000;
        }
    });
    static auto tick = safetyhook::create_mid(hook::pattern("84 C0 74 0A B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 80 3D ? ? ? ? 01 74 05 E8").get_first(19), Tick);
    asi_debug::Menu::SetTime({ [] { return hours; }, [](float h) { pending.hours = h; } });
    asi_debug::Menu::SetSpeed({ [] { return speed; }, [](float s) { pending.speed = s; }, 0.05f });
    asi_debug::Menu::SetWeather({ { "Sunny", "Cloudy", "Rainy", "Foggy", "Extra sunny", "Hurricane", "Set by the game" },
        [] { return weather; }, [](int w) { pending.weather = w; } });
    asi_debug::Menu::SetTeleport({ [](Vector& v) { v = position; return available; },
        [](const Vector& v) { pending.destination = v; } });
    asi_debug::AddMenuPage();
    overlay.AddPage("Debug", "Player and world", Draw);
    WFP::onEndScene() += Present;
}
#endif
