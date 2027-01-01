#pragma once
#include "Shared/Console/Debug/Stories.hpp"

namespace vc::debug
{
    using namespace emu_debug;

    pcsx2::GameFunction<uintptr_t()> player, entity;
    pcsx2::GameFunction<void(int, int)> setTime;
    pcsx2::GameFunction<void(int)> setWeather;
    pcsx2::GameFunction<Matrix*(Matrix*)> update;
    pcsx2::GameCallback<Matrix*(Matrix*)> publish;
    uint32_t generation;
    struct Spawn { const char* name; const char* keyword; uint8_t model = 0; };
    constexpr Spawn vehicles[] = {
        { "Sabre Turbo", "GETTHEREFAST" },
        { "Romero's Hearse", "THELASTRIDE" },
        { "Love Fist limo", "ROCKANDROLLCAR" },
        { "Trashmaster", "RUBBISHCAR" },
        { "Caddy", "BETTERTHANWALKING" },
        { "PCJ-600", nullptr, 191 },
        { "Speeder", nullptr, 182 }
    };

    // Original 0417 commands in the resident part of the US 3.00 script.
    struct Mission { unsigned ip, index; const char* title; };
    constexpr Mission missions[] = {
        { 45747, 3, "The Party" },
        { 45933, 4, "Back Alley Brawl" },
        { 46119, 5, "Jury Fury" },
        { 46305, 6, "Riot" },
        { 46479, 7, "Treacherous Swine" },
        { 46653, 8, "Mall Shootout" },
        { 46827, 9, "Guardian Angels" },
        { 47001, 10, "Sir, Yes Sir!" },
        { 47175, 11, "All Hands On Deck!" },
        { 47349, 12, "The Chase" },
        { 47523, 13, "Phnom Penh '86" },
        { 47697, 14, "The Fastest Boat" },
        { 47871, 15, "Supply & Demand" },
        { 48058, 16, "Rub Out" },
        { 48238, 17, "Death Row" },
        { 48405, 18, "Four Iron" },
        { 48572, 19, "Demolition Man" },
        { 48739, 20, "Two Bit Hit" },
        { 48913, 21, "No Escape?" },
        { 49087, 22, "The Shootist" },
        { 49261, 23, "The Driver" },
        { 49435, 24, "The Job" },
        { 49951, 25, "Gun Runner" },
        { 50125, 26, "Boomshine Saigon" },
        { 50299, 27, "Recruitment Drive" },
        { 50473, 28, "Dildo Dodo" },
        { 50647, 29, "Martha's Mug Shot" },
        { 50821, 30, "G-spotlight" },
        { 50994, 31, "Shakedown" },
        { 51167, 32, "Bar Brawl" },
        { 51340, 33, "Cop Land" },
        { 51514, 34, "Spilling the Beans" },
        { 51688, 35, "Hit the Courier" },
        { 53472, 51, "Cap the Collector" },
        { 53664, 52, "Keep your Friends Close..." },
        { 55430, 53, "Alloy Wheels of Steel" },
        { 55604, 54, "Messing with the Man" },
        { 55778, 55, "Hog Tied" },
        { 55951, 56, "Stunt Boat Challenge" },
        { 56124, 57, "Cannon Fodder" },
        { 56297, 58, "Naval Engagement" },
        { 56698, 59, "Trojan Voodoo" },
        { 56970, 60, "Juju Scramble" },
        { 57144, 61, "Bombs Away!" },
        { 57318, 62, "Dirty Lickin's" },
        { 57492, 63, "Love Juice" },
        { 57666, 64, "Psycho Killer" },
        { 57858, 65, "Publicity Tour" },
        { 58531, 67, "Road Kill" },
        { 58864, 68, "Waste the Wife" },
        { 59197, 69, "Autocide" },
        { 59530, 70, "Check Out at the Check In" },
        { 59863, 71, "Loose Ends" },
        { 60155, 72, "V.I.P." },
        { 60511, 73, "Friendly Rivalry" },
        { 60867, 74, "Cabmaggedon" },
        { 63367, 79, "HOTRING" },
        { 63418, 80, "BLOODRING" },
        { 63469, 81, "DIRTRING" },
        { 64220, 83, "Distribution" },
        { 65805, 90, "'PCJ Playground'" },
        { 65998, 91, "'CONE CRAZY'" },
        { 66535, 93, "RC Raider Pickup" },
        { 66776, 94, "RC Bandit Race" },
        { 67027, 95, "RC Baron Race" },
        { 67300, 96, "Checkpoint Charlie" },
    };
    constexpr unsigned missionCount = sizeof(missions) / sizeof(*missions);
    pcsx2::GameFunction<int()> onMission;
    pcsx2::GameFunction<void(void*)> initScript;
    pcsx2::GameFunction<int(void*)> execute;
    unsigned selection, launchRow;
    bool hideHud;

    bool MissionCommand(const Command& command)
    {
        if (command.id == 110)
        {
            hideHud = command.value != 0;
            begin(WFPDebugLink.guestSequence);
            for (auto& row : WFPDebugLink.guest.rows)
                if (row.id == 110) row.value = hideHud;
            finish(WFPDebugLink.guestSequence);
            return true;
        }
        if (!launchRow) return false;
        if (command.id >= 120 && command.id < 129)
        {
            if (!(command.value >= 0 && command.value < 8))
                return false;
            const unsigned selected = (command.id - 120) * 8 + unsigned(command.value);
            if (selected >= missionCount)
                return false;
            selection = selected;
            begin(WFPDebugLink.guestSequence);
            auto& guest = WFPDebugLink.guest;
            auto& start = guest.rows[launchRow];
            label(start.name, missions[selection].title);
            label(start.help, missions[selection].index == 83 ?
                "Enter Mr Whoopee first. Use a disposable save." : "Free roam only. Use a disposable save.");
            for (unsigned i = launchRow + 1; i < guest.count; ++i)
                if (guest.rows[i].id == command.id)
                    guest.rows[i].value = command.value;
            finish(WFPDebugLink.guestSequence);
            return true;
        }
        if (command.id != 111 || selection >= missionCount || onMission() ||
            *reinterpret_cast<const uint8_t*>(0x4BA338) || !*reinterpret_cast<const uintptr_t*>(0x4BA2EC) ||
            *reinterpret_cast<const uint16_t*>(0x4BA330) != 97)
            return false;
        const auto& m = missions[selection];
        const auto op = reinterpret_cast<const uint8_t*>(0x555880 + m.ip);
        if (op[0] != 0x17 || op[1] != 4 || op[2] != 4 || op[3] != m.index)
            return false;
        alignas(16) uint32_t script[48]{};
        initScript(script);
        script[4] = m.ip;
        execute(script);
        return *reinterpret_cast<const uint8_t*>(0x4BA338) != 0;
    }

    bool localCamera;
    Matrix freeView;

    bool ApplyView(uintptr_t address)
    {
        if (!localCamera)
            return false;
        // Set the gameplay basis before VC derives the frustum and
        // converts its second-axis forward vector to a RenderWare camera.
        auto& m = *reinterpret_cast<Matrix*>(address);
        m.right.v = freeView.right.v;
        m.up.v = freeView.up.v;
        m.forward.v = freeView.forward.v;
        m.position.v = freeView.position.v;
        return true;
    }

    Matrix* Publish(Matrix* matrix)
    {
        if (playing && player())
            view(*matrix, entity());
        return update(matrix);
    }

    bool Teleport(uintptr_t actor, float* position)
    {
        const auto table = *reinterpret_cast<const uintptr_t*>(actor + 0x40);
        if (table < 0x4B3010 || table > 0x4B3900 || (table & 3))
            return false;
        const auto move = *reinterpret_cast<const uintptr_t*>(table + 0x34);
        switch (move)
        {
            case 0x1A6420:
            case 0x1673A0:
            case 0x175C70:
            case 0x399740:
                reinterpret_cast<void (*)(uintptr_t, float*)>(move)(actor, position);
                return true;
            default:
                return false;
        }
    }

    unsigned vehicleRow;

    bool SpawnModel(uint8_t model)
    {
        const auto actor = entity();
        if (!actor || !launchRow || onMission())
            return false;
        const auto& matrix = *reinterpret_cast<const Matrix*>(actor);
        const auto& pos = matrix.position.v;
        const auto& dir = matrix.up.v;
        // Spawn the Speeder at the height of the marina boat generators.
        const float coords[] = { pos.x + 7 * dir.x, pos.y + 7 * dir.y, model == 182 ? 5.7f : pos.z + 1 };
        // Same sequence as the parked vehicles in the resident script.
        // Keep the handle in local 0 of an isolated thread.
        uint8_t code[] = {
            0x47, 2, 5, model, 0, 0x8B, 3, // Request model and load it.
            0xA5, 0, 5, model, 0, 6, 0,0,0,0, 6, 0,0,0,0, 6, 0,0,0,0, 3, 0, 0,
            0xC3, 1, 3, 0, 0, // Release vehicle to traffic.
            0x49, 2, 5, model, 0
        };
        for (unsigned i = 0; i < 3; ++i)
            std::memcpy(code + 13 + 5*i, coords + i, 4);
        alignas(16) uint32_t script[48]{};
        initScript(script);
        script[4] = uintptr_t(code) - 0x555880;
        execute(script);
        execute(script);
        const bool loaded = *reinterpret_cast<const uint8_t*>(0x699B08 + 16 * model) == 1;
        if (loaded)
        {
            execute(script);
            execute(script);
        }
        script[4] = uintptr_t(code + sizeof(code) - 5) - 0x555880;
        execute(script);
        return loaded;
    }

    bool Action(unsigned id)
    {
        if (id >= 14 && id < 14 + sizeof(vehicles) / sizeof(*vehicles))
        {
            if (const auto model = vehicles[id - 14].model)
                return SpawnModel(model);
            for (const auto& cheat : cheats)
                if (!std::strcmp(vehicles[id - 14].keyword, cheat.keyword))
                {
                    Activate(cheat);
                    return true;
                }
            return false;
        }
        if (id >= 8 && id <= 12)
        {
            constexpr int weatherTypes[] = { 0, 4, 1, 2, 3 };
            setWeather(weatherTypes[id - 8]);
            return true;
        }
        if (id == 13)
            id = 3;
        if (id > 7)
            return false;
        Activate(cheats[id]);
        return true;
    }

    bool Dispatch(const Command& command)
    {
        auto& models = WFPDebugLink.guest.rows[vehicleRow];
        if (command.id == 101)
        {
            if (!(command.value >= 0 && command.value < models.count)) return false;
            begin(WFPDebugLink.guestSequence);
            models.value = unsigned(command.value);
            finish(WFPDebugLink.guestSequence);
            return true;
        }
        if (command.id == 102)
            return Action(14 + unsigned(models.value));
        if (command.id >= 110 && command.id < 129)
            return MissionCommand(command);
        return emu_debug::apply(command, entity(), Teleport, [](int h, int m)
        {
            setTime(h, m);
        }, Action);
    }

    bool LocalInput(bool reset);

    bool Sample(bool ready)
    {
        const auto current = *reinterpret_cast<volatile uint32_t*>(&PCSX2FStateLoadGeneration);
        const auto step = *reinterpret_cast<const float*>(0x4BAB64);
        const bool block = emu_debug::input(ready && player(), step > 0 && step < 3 ? Word(step * 20 + 0.5f) : 33, generation != current);
        if (playing) receiver.drain(WFPDebugLink, Dispatch);
        const bool capture = LocalInput(generation != current) || block;
        generation = current;
        if (capture)
        {
            // Advance both mouse counters while blocked. Don't replay
            // accumulated motion or clicks when the overlay closes.
            vc::input.sample(KeyboardState[0], reinterpret_cast<console::Mouse&>(MouseState[0]), MouseStateV2, MouseStateV3);
            std::memset(reinterpret_cast<void*>(pad), 0, 80);
        }
        return capture;
    }

    void Install()
    {
        hours = 0x4BA778;
        minutes = 0x4BA77C;
        scale = 0x4BAB60;
        weather = 0x4BAF40;
        player.bind(0x28FA20);
        entity.bind(0x28FAF0);
        setTime.bind(0x261510);
        setWeather.bind(0x2E3DE0);
        setup("Vice City", true);
        begin(WFPDebugLink.guestSequence);
        auto& guest = WFPDebugLink.guest;
        vehicleRow = guest.count++;
        auto& models = guest.rows[vehicleRow];
        models.kind = Choice;
        models.id = 101;
        label(models.section, "Spawn vehicle");
        label(models.name, "Model");
        for (const auto& vehicle : vehicles)
            label(models.choices[models.count++], vehicle.name);
        auto& spawn = guest.rows[guest.count++];
        spawn.id = 102;
        label(spawn.section, "Spawn vehicle");
        label(spawn.name, "Spawn selected vehicle");
        label(spawn.help, "Face the water for the Speeder. Avoid saving.");
        auto& hud = guest.rows[guest.count++];
        hud.id = 110;
        hud.kind = Toggle;
        label(hud.name, "Hide HUD");
        label(hud.section, "Display");
        if (*reinterpret_cast<const uint32_t*>(0x21081C) == (0x0C000000u | (0x210550 >> 2)) &&
            *reinterpret_cast<const uint32_t*>(0x211018) == (0x0C000000u | (0x2117B0 >> 2)) &&
            *reinterpret_cast<const uint32_t*>(0x2108F0) == 0x8F84E780 &&
            onMission.bind(0x2108F0) == PCSX2_HOOK_OK && initScript.bind(0x2117B0) == PCSX2_HOOK_OK &&
            execute.bind(0x210550) == PCSX2_HOOK_OK)
        {
            launchRow = guest.count++;
            auto& start = guest.rows[launchRow];
            start.id = 111;
            label(start.section, "Start mission");
            label(start.name, missions[0].title);
            label(start.help, "Free roam only. Use a disposable save.");
            for (unsigned i = 0; i * 8 < missionCount && guest.count < capacity; ++i)
            {
                auto& row = guest.rows[guest.count++];
                row.id = 120 + i;
                row.kind = Choice;
                label(row.section, "Select mission");
                label(row.name, "Group 1");
                row.name[6] += i;
                for (unsigned j = i * 8; j < (i+1)*8 && j < missionCount; ++j)
                    label(row.choices[row.count++], missions[j].title);
            }
        }
        finish(WFPDebugLink.guestSequence);
        update.bind(0x3A7A28);
        publish.bind(Publish);
        injector::MakeCALL(0x248658, publish.address());
    }
}
