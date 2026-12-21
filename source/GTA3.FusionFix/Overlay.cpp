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
    constexpr wchar_t Property[] = L"GTA3.FusionFix.Debug";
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
    void (*requestModel)(int, int);
    void (*loadModels)(bool);
    int (__thiscall* closestNode)(void*, CVector, uint8_t, float, bool, bool);
    void* (*allocateCar)(size_t);
    CEntity* (__thiscall* constructCar)(void*, int, uint8_t);
    void (*addToWorld)(CEntity*);
    uint8_t *modelStates, *paths;

    void SpawnCar(int model, CVector origin)
    {
        requestModel(model, 0);
        loadModels(false);
        if (modelStates[20 * model] != 1)
            return;
        int node = closestNode(paths, origin, 0, 100.0f, false, false);
        if (node < 0)
            return;
        auto memory = allocateCar(0x5a8);
        if (!memory)
            return;
        auto car = constructCar(memory, model, 2);
        auto& road = *reinterpret_cast<CVector*>(paths + 32 * node);
        car->SetPosition(road.x, road.y, road.z + 4.0f);
        car->SetStatus(STATUS_ABANDONED);
        *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(car) + 0x224) = 1; // Unlocked
        addToWorld(car);
    }

    void (__thiscall* setWanted)(CEntity*, int);
    void (__thiscall* giveWeapon)(CEntity*, int, unsigned);
    using Clear = void (*)(float, float, float, float, float, float);
    Clear clearCars, clearPeds;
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
        if (cmd.weather == 4)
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
        weather = *forced < 0 ? 4 : *forced;
        speed = *scale;
        cars = *carDensity;
        peds = *pedDensity;
        auto data = reinterpret_cast<uint8_t*>(ped);
        if (cmd.health)
            *reinterpret_cast<float*>(data + 704) = 100.0f;
        if (cmd.armour)
            *reinterpret_cast<float*>(data + 708) = 100.0f;
        static CEntity* protectedPed{};
        if (protectedPed != ped)
            protectedPed = nullptr;
        if (god && data[1412])
        {
            protectedPed = ped;
            data[1412] = 0;
        }
        else if (!god && protectedPed)
        {
            data[1412] = 1;
            protectedPed = nullptr;
        }
        if (cmd.wanted >= 0)
            setWanted(ped, cmd.wanted);
        if (cmd.weapons)
        {
            constexpr unsigned ammo[]{ 0, 0, 100, 100, 20, 200, 200, 5, 5, 200, 5, 5 };
            for (int i = 1; i < std::size(ammo); ++i)
                giveWeapon(ped, i, ammo[i]);
        }
        if (cmd.clear && !car)
        {
            for (auto clear : { clearCars, clearPeds })
                clear(pos.x - 30, pos.y - 30, pos.z - 10, pos.x + 30, pos.y + 30, pos.z + 10);
        }
        if (cmd.model >= 0)
            SpawnCar(cmd.model, pos);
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
            static const std::vector<std::string> models{ "Rhino", "Idaho", "Stinger", "Sentinel", "Patriot",
                "Stretch", "Infernus", "Cheetah", "Taxi", "Police", "Stallion", "Rumpo" };
            constexpr int ids[]{ 122, 91, 92, 95, 96, 99, 101, 105, 110, 116, 129, 130 };
            ui.Combo("Vehicle", selected, models);
            if (ui.Button("Spawn vehicle", "Spawn at a nearby road node.", "Spawn"))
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
    auto clock = hook::pattern("A1 ? ? ? ? 66 C7 05 ? ? ? ? 00 00 A3 ? ? ? ? 8A 44 24 04 A2").get_first<uint8_t>();
    setClock = reinterpret_cast<decltype(setClock)>(clock);
    hour = *reinterpret_cast<uint8_t**>(clock + 24);
    minute = *reinterpret_cast<uint8_t**>(clock + 33);
    forceWeather = reinterpret_cast<decltype(forceWeather)>(hook::pattern("8B 4C 24 04 66 89 0D ? ? ? ? 66 A1 ? ? ? ? 66 A3 ? ? ? ? 66 89 0D ? ? ? ? C3").get_first());
    auto release = hook::pattern("66 83 0D ? ? ? ? FF C3 00 00 00 00 00 00 00 53 56 57 55").get_first<uint8_t>();
    releaseWeather = reinterpret_cast<decltype(releaseWeather)>(release);
    forced = *reinterpret_cast<short**>(release + 3);
    player = reinterpret_cast<decltype(player)>(hook::pattern("0F B6 05 ? ? ? ? 6B C0 4F 8B 04 85 ? ? ? ? C3").get_first());
    vehicle = reinterpret_cast<decltype(vehicle)>(hook::pattern("0F B6 05 ? ? ? ? 6B C0 4F 8B 0C 85 ? ? ? ? 85 C9 74 10 80 B9 14 03").get_first());
    setWanted = reinterpret_cast<decltype(setWanted)>(hook::pattern("8B 44 24 04 8B 89 3C 05 00 00 50 E8 ? ? ? ? C2 04 00 ? ? ? ? ? ? ? ? ? ? ? ? ? 8B 44 24 04 8B 89 3C 05 00 00").get_first());
    giveWeapon = reinterpret_cast<decltype(giveWeapon)>(hook::pattern("53 56 55 8B 6C 24 10 89 EB 89 CE 8D 1C DD 00 00 00 00").get_first());
    clearCars = reinterpret_cast<Clear>(hook::pattern("53 8B 1D ? ? ? ? 56 57 89 DE 55 83 EC 10 8B 46 08 31 FF").get_first());
    clearPeds = reinterpret_cast<Clear>(hook::pattern("53 56 8B 35 ? ? ? ? 57 89 F2 55 83 EC 08 8B 42 08 31 DB").get_first());
    scale = *hook::pattern("D9 05 ? ? ? ? D8 1D ? ? ? ? DF E0 59 59 80 E4 05 80 FC").get_first<float*>(2);
    auto density = hook::pattern("C7 05 ? ? ? ? 00 00 80 3F C7 05 ? ? ? ? 00 00 80 3F E8 ? ? ? ? B9 ? ? ? ? 8B 80 3C 05 00 00").get_first<uint8_t>();
    pedDensity = *reinterpret_cast<float**>(density + 2);
    carDensity = *reinterpret_cast<float**>(density + 12);
    pad = *hook::pattern("8B 44 24 04 69 C0 FC 00 00 00 05 ? ? ? ? C3").get_first<uint8_t*>(11);
    auto streaming = hook::pattern("6A 00 6A 7A E8 ? ? ? ? 59 59 6A 00 E8 ? ? ? ? 80 3D ? ? ? ? 01 59 0F 85").get_first<uint8_t>();
    requestModel = reinterpret_cast<decltype(requestModel)>(injector::GetBranchDestination(streaming + 4).as_int());
    loadModels = reinterpret_cast<decltype(loadModels)>(injector::GetBranchDestination(streaming + 13).as_int());
    modelStates = *reinterpret_cast<uint8_t**>(streaming + 20) - 122 * 20;
    auto road = hook::pattern("B9 ? ? ? ? FF 74 24 18 FF 74 24 18 FF 74 24 18 E8 ? ? ? ? 89 C6 85 F6 0F 8C").get_first<uint8_t>();
    paths = *reinterpret_cast<uint8_t**>(road + 1);
    closestNode = reinterpret_cast<decltype(closestNode)>(injector::GetBranchDestination(road + 17).as_int());
    auto create = hook::pattern("68 A8 05 00 00 E8 ? ? ? ? 89 C5 59 85 ED 74 0D 89 E9 6A 02 6A 7A E8").get_first<uint8_t>();
    allocateCar = reinterpret_cast<decltype(allocateCar)>(injector::GetBranchDestination(create + 5).as_int());
    constructCar = reinterpret_cast<decltype(constructCar)>(injector::GetBranchDestination(create + 23).as_int());
    auto add = hook::pattern("8A 45 50 24 07 0C 20 88 45 50 C7 85 24 02 00 00 01 00 00 00 E8 ? ? ? ? 59 83 C4 18").get_first(20);
    addToWorld = reinterpret_cast<decltype(addToWorld)>(injector::GetBranchDestination(add).as_int());
    mouse = *hook::pattern("D9 05 ? ? ? ? 88 0D").get_first<uint8_t*>(2) - 8;
    auto keys = hook::pattern("66 A3 ? ? ? ? 66 A1 ? ? ? ? 66 89 15 ? ? ? ? 66 A3 ? ? ? ? 5F 5E 5B C3").get_first<uint8_t>();
    keyboard = *reinterpret_cast<uint8_t**>(keys + 21) - 622;
    static auto input = safetyhook::create_mid(keys + 19, [](SafetyHookContext& regs)
    {
        if (overlay.IsOpen() || (FreeCamera::BlocksGameInput() && !CMenuManager::m_bIsActive))
        {
            std::memset(pad, 0, 84);
            std::memset(mouse, 0, 16);
            std::memset(keyboard, 0, 624);
            regs.eax &= 0xffff0000;
        }
    });
    static auto tick = safetyhook::create_mid(hook::pattern("84 C0 74 0A B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 80 3D ? ? ? ? 01 74 05 E8").get_first(14), Tick);
    asi_debug::Menu::SetTime({ [] { return hours; }, [](float h) { pending.hours = h; } });
    asi_debug::Menu::SetSpeed({ [] { return speed; }, [](float s) { pending.speed = s; }, 0.05f });
    asi_debug::Menu::SetWeather({ { "Sunny", "Cloudy", "Rainy", "Foggy", "Set by the game" },
        [] { return weather; }, [](int w) { pending.weather = w; } });
    asi_debug::Menu::SetTeleport({ [](Vector& v) { v = position; return available; },
        [](const Vector& v) { pending.destination = v; } });
    asi_debug::AddMenuPage();
    overlay.AddPage("Debug", "Player and world", Draw);
    WFP::onEndScene() += Present;
}
#endif
