#ifdef ASI_OVERLAY
#include <stdafx.h>
#include <optional>
#include "common.h"
#include <d3d9.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#include "overlay/shaders/Page.hpp"

import Skeleton;
import Menu;
import Entity;

namespace
{
    using namespace asi_debug;
    asi_overlay::D3D9Overlay overlay;
    constexpr wchar_t Property[] = L"GTASA.FusionFix.Debug";
    HMODULE module;

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto previous = reinterpret_cast<WNDPROC>(GetPropW(hwnd, Property));
        LRESULT result{};
        if (overlay.Message(hwnd, msg, wp, lp, result))
            return result;
        if (FreeCamera::Message(msg, wp, lp) && wp != VK_ESCAPE && !FrontendMenuManager->m_bMenuActive)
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
        if (!pD3D9Device || !*pD3D9Device)
            return;
        auto device = reinterpret_cast<IDirect3DDevice9*>(*pD3D9Device);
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
        asi_overlay::shaders::Attach<IDirect3DVertexShader9*, IDirect3DPixelShader9*>(device, true, true);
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
        if (overlay.IsOpen() && FreeCamera::Active())
        {
            eye = FreeCamera::Position();
            forward = FreeCamera::Forward();
            up = forward.Cross(up.Cross(forward).Normalized());
        }
        else if (!FreeCamera::Update(dt, eye, forward, up))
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
    CEntity* (*vehicle)(int, bool);
    void (*setClock)(uint8_t, uint8_t, uint8_t);
    short *oldWeather, *newWeather;
    constexpr short weatherIds[]{ 0, 1, 4, 9, 16, 19, -1 };
    void (*releaseWeather)();
    CEntity* (*spawnCar)(int);
    void (__thiscall* setWanted)(CEntity*, int);
    void (*giveWeapons)();
    using Clear = void (*)(float, float, float, float, float, float);
    Clear clearCars, clearPeds;
    uint8_t *hour, *minute, *pad, *mouse, *keyboard;
    short* forced;
    float *scale, *carDensity, *pedDensity;

    using Reference = void (__thiscall*)(CEntity*, CEntity**);
    Reference registerRef, removeRef;

    // The engine clears registered pointers when an entity is destroyed.
    struct Protection
    {
        CEntity* target{};
        uint32_t saved{};
        bool damageable{};

        void Apply(CEntity* next, bool isCar)
        {
            constexpr uint32_t proofs = 0xbc0000;
            auto flags = [](CEntity* e) -> uint32_t& { return *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(e) + 0x40); };
            auto carFlags = [](CEntity* e) -> uint8_t& { return reinterpret_cast<uint8_t*>(e)[0x42a]; };
            if (target && target != next)
            {
                flags(target) = (flags(target) & ~proofs) | saved;
                if (isCar && damageable)
                    carFlags(target) |= 0x20;
                removeRef(target, &target);
                target = nullptr;
            }
            if (!next)
                return;
            if (!target)
            {
                target = next;
                registerRef(target, &target);
                // The reference pool can be exhausted.
                auto head = *reinterpret_cast<uintptr_t**>(reinterpret_cast<uint8_t*>(target) + 0x24);
                if (!head || head[1] != reinterpret_cast<uintptr_t>(&target))
                {
                    target = nullptr;
                    return;
                }
                saved = flags(target) & proofs;
                damageable = isCar && (carFlags(target) & 0x20);
            }
            flags(target) |= proofs;
            if (isCar)
                carFlags(target) &= ~0x20;
        }
    };

    void Tick(SafetyHookContext&)
    {
        auto cmd = std::exchange(pending, Commands{});
        auto ped = FindPlayerPed(-1);
        available = ped != nullptr;
        auto car = ped ? vehicle(-1, false) : nullptr;
        static Protection playerProtection, carProtection;
        playerProtection.Apply(god ? ped : nullptr, false);
        carProtection.Apply(god ? car : nullptr, true);
        if (!ped)
            return;
        auto entity = car ? car : ped;
        if (cmd.destination)
        {
            auto v = *cmd.destination;
            using TeleportEntity = void (__thiscall*)(CEntity*, CVector, bool);
            auto methods = *reinterpret_cast<TeleportEntity**>(entity);
            methods[14](entity, CVector(v.x, v.y, v.z), false);
        }
        auto& pos = entity->GetCoords();
        position = { pos.x, pos.y, pos.z };
        if (cmd.hours)
        {
            int minutes = int(*cmd.hours * 60) % 1440;
            setClock(uint8_t(minutes / 60), uint8_t(minutes % 60), 0);
        }
        if (cmd.weather == 6)
            releaseWeather();
        else if (cmd.weather >= 0)
            *forced = *oldWeather = *newWeather = weatherIds[cmd.weather];
        if (cmd.speed)
            *scale = *cmd.speed;
        if (cmd.cars)
            *carDensity = *cmd.cars;
        if (cmd.peds)
            *pedDensity = *cmd.peds;
        hours = *hour + *minute / 60.0f;
        weather = -1;
        for (int i = 0; i < std::size(weatherIds); ++i)
            if (weatherIds[i] == *forced)
                weather = i;
        speed = *scale;
        cars = *carDensity;
        peds = *pedDensity;
        auto data = reinterpret_cast<uint8_t*>(ped);
        if (cmd.health)
            *reinterpret_cast<float*>(data + 0x540) = 100.0f;
        if (cmd.armour)
            *reinterpret_cast<float*>(data + 0x548) = 100.0f;
        if (cmd.wanted >= 0)
            setWanted(ped, cmd.wanted);
        if (cmd.weapons)
            giveWeapons();
        if (cmd.clear && !car)
        {
            for (auto clear : { clearCars, clearPeds })
                clear(pos.x - 30, pos.y - 30, pos.z - 10, pos.x + 30, pos.y + 30, pos.z + 10);
        }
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
            ui.Toggle("God mode", god, "Protect the player and current vehicle from damage.");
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
            static const std::vector<std::string> models{ "Rhino", "Bloodring Banger", "Rancher", "Hotring A",
                "Hotring B", "Romero", "Stretch", "Trashmaster", "Caddy", "Hydra", "Vortex", "Hunter", "Quad" };
            constexpr int ids[]{ 432, 504, 505, 502, 503, 442, 409, 408, 457, 520, 539, 425, 471 };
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
    registerRef = reinterpret_cast<Reference>(hook::pattern("55 8B E9 8A 45 36 24 07 3C 01 75 14 F7 45 1C 00 00 40 04").get_first());
    removeRef = reinterpret_cast<Reference>(hook::pattern("8B 41 24 83 C1 24 85 C0 74 2E 8B 54 24 04 8B FF 39 50 04").get_first());
    auto clock = hook::pattern("A1 ? ? ? ? 8A 4C 24 04 8A 54 24 08 A3 ? ? ? ? 8A 44 24 0C 84 C0").get_first<uint8_t>();
    setClock = reinterpret_cast<decltype(setClock)>(clock);
    hour = *reinterpret_cast<uint8_t**>(clock + 26);
    minute = *reinterpret_cast<uint8_t**>(clock + 32);
    auto weatherState = hook::pattern("66 C7 05 ? ? ? ? FF FF 66 A3 ? ? ? ? 66 A3 ? ? ? ? 83 C4 0C C3").get_first<uint8_t>();
    oldWeather = *reinterpret_cast<short**>(weatherState + 11);
    newWeather = *reinterpret_cast<short**>(weatherState + 17);
    auto release = hook::pattern("66 C7 05 ? ? ? ? FF FF C3 90 90 90 90 90 90 0F BF 05").get_first<uint8_t>();
    releaseWeather = reinterpret_cast<decltype(releaseWeather)>(release);
    forced = *reinterpret_cast<short**>(release + 3);
    vehicle = reinterpret_cast<decltype(vehicle)>(hook::pattern("8B 44 24 04 85 C0 7D 07 0F B6 05 ? ? ? ? 69 C0 90 01 00 00 8B 88 ? ? ? ? 85 C9").get_first());
    setWanted = reinterpret_cast<decltype(setWanted)>(hook::pattern("8B 81 80 04 00 00 85 C0 74 09 8B 00 8B C8 E9 4D 85 F5 FF 33 C0 8B C8 E9").get_first());
    giveWeapons = reinterpret_cast<decltype(giveWeapons)>(hook::pattern("6A 02 68 4B 01 00 00 E8 ? ? ? ? 6A 02 68 50 01 00 00").get_first());
    clearCars = reinterpret_cast<Clear>(hook::pattern("83 EC 1C 53 55 57 8B 3D ? ? ? ? 8B 5F 08 33 ED 3B DD").get_first());
    clearPeds = reinterpret_cast<Clear>(hook::pattern("83 EC 10 53 8B 1D ? ? ? ? 8B 43 08 57 33 FF 85 C0 89 44 24 08").get_first());
    scale = *hook::pattern("D9 05 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 8B 44 24 04 A3 ? ? ? ? C3").get_first<float*>(2);
    auto density = hook::pattern("C7 05 ? ? ? ? 00 00 80 3F C7 05 ? ? ? ? 00 00 80 3F 74 18").get_first<uint8_t>();
    pedDensity = *reinterpret_cast<float**>(density + 2);
    carDensity = *reinterpret_cast<float**>(density + 12);
    pad = *hook::pattern("6A 00 B9 ? ? ? ? E8 ? ? ? ? 6A 01 B9 ? ? ? ? E8 ? ? ? ? B9 9C 00 00 00 BE").get_first<uint8_t*>(3);
    spawnCar = reinterpret_cast<decltype(spawnCar)>(injector::GetBranchDestination(hook::pattern("68 B0 01 00 00 E8 ? ? ? ? 59 C3 90 90 90 90 68 F8 01 00 00 E8").get_first(5)).as_int());
    mouse = *hook::pattern("A0 ? ? ? ? 84 C0 74 0C A0 2C").get_first<uint8_t*>(1);
    auto keys = hook::pattern("B9 9C 00 00 00 BE ? ? ? ? BF ? ? ? ? F3 A5 B9 9C 00 00 00 BE ? ? ? ? BF ? ? ? ? F3 A5 5F 5E C3").get_first<uint8_t>();
    keyboard = *reinterpret_cast<uint8_t**>(keys + 28);
    static auto input = safetyhook::create_mid(keys + 27, [](SafetyHookContext& regs)
    {
        if (overlay.IsOpen() || (FreeCamera::BlocksGameInput() && !FrontendMenuManager->m_bMenuActive))
        {
            std::memset(pad, 0, 96);
            std::memset(mouse, 0, 20);
            std::memset(keyboard, 0, 624);
            if (!overlay.IsOpen())
                std::memcpy(keyboard + 0x218, reinterpret_cast<void*>(regs.esi + 0x218), 2); // Escape
            regs.ecx = 0; // Skip the incoming keyboard copy.
        }
    });
    static auto tick = safetyhook::create_mid(hook::pattern("84 C0 B9 ? ? ? ? 74 07 E8 ? ? ? ? EB 05 E8 ? ? ? ? E8 ? ? ? ? 38 1D ? ? ? ? 74 0A").get_first(21), Tick);
    asi_debug::Menu::SetTime({ [] { return hours; }, [](float h) { pending.hours = h; } });
    asi_debug::Menu::SetSpeed({ [] { return speed; }, [](float s) { pending.speed = s; }, 0.05f });
    asi_debug::Menu::SetWeather({ { "Extra sunny", "Sunny", "Overcast", "Foggy", "Rainy", "Sandstorm", "Set by the game" },
        [] { return weather; }, [](int w) { pending.weather = w; } });
    asi_debug::Menu::SetTeleport({ [](Vector& v) { v = position; return available; },
        [](const Vector& v) { pending.destination = v; } });
    asi_debug::AddMenuPage();
    overlay.AddPage("Debug", "Player and world", Draw);
    static auto created = safetyhook::create_mid(hook::pattern("A1 ? ? ? ? 3B C5 74 1F 8D 4C 24 10 51 50 FF 15 ? ? ? ? 8B 54 24 18").get_first(), [](SafetyHookContext&)
    {
        asi_overlay::shaders::Attach<IDirect3DVertexShader9*, IDirect3DPixelShader9*>(*pD3D9Device, true);
    });
    static auto releasing = safetyhook::create_mid(hook::pattern("A1 ? ? ? ? 50 8B 10 FF 52 08 89 1D ? ? ? ? B8 01 00 00 00 5B 59").get_first(), [](SafetyHookContext&)
    {
        asi_overlay::shaders::Capture<IDirect3DDevice9, IDirect3DVertexShader9*, IDirect3DPixelShader9*>::Detach(*pD3D9Device);
        overlay.ShutdownRenderer();
    });
    WFP::onBeforeReset() += [] { overlay.BeforeReset(); };
    WFP::onEndScene() += Present;
}
#endif
