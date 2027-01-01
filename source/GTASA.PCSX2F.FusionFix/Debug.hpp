#pragma once
#include "Shared/Console/Debug/Stories.hpp"

namespace sa::debug
{
    inline pcsx2::GameFunction<void()> drawHud;
    inline pcsx2::GameCallback<void()> hudHook;
    inline unsigned hudRow{};
    inline bool hideHud{};
    inline pcsx2::GameFunction<uintptr_t(int, int)> findVehicle;
    inline pcsx2::GameFunction<int(void*, int)> missionCommand;
    inline pcsx2::GameFunction<void(int)> spawn;
    inline constexpr struct Vehicle
    {
        int model;
        const char* name;
    } vehicles[] = {
        { 411, "Infernus" }, { 522, "NRG-500" }, { 481, "BMX" },
        { 452, "Speeder" }, { 460, "Skimmer" }, { 596, "Police car" }, { 556, "Monster" }
    };
    inline constexpr unsigned vehicleCount = sizeof(vehicles) / sizeof(*vehicles);
    inline unsigned vehicleRow{}, selectedVehicle{};
    inline pcsx2::GameFunction<void(int)> nightVision, thermalVision;
    inline pcsx2::GameFunction<void()> startCredits, stopCredits;
    inline constexpr const char* missions[] = {
        "Big Smoke", "Ryder", "Tagging up Turf", "Cleaning the Hood",
        "Drive-thru", "Nines and AK's", "Drive-By", "Sweet's Girl",
        "Cesar Vialpando", "Los Sepulcros", "Doberman", "Burning Desire",
        "Gray Imports", "Home Invasion", "Catalyst", "Robbing Uncle Sam",
        "OG Loc", "Running Dog", "Wrong Side", "Just Business",
        "Life's a Beach", "Madd Dogg's Rhymes", "Management Issues", "House Party",
        "Street races", "Cesar", "Reuniting Families", "The Green Sabre",
        "Badlands", "Catalina", "Local Liquor Store", "Small Town Bank",
        "Tanker Commander", "Against All Odds", "Big Smoke's Cash", "Body Harvest",
        "San Fierro trip", "Wu Zi Mu", "Wear Flowers", "Deconstruction",
        "555 WE TIP", "Snail Trail", "Mountain Cloud Boys", "Ran Fa Li",
        "Lure", "Amphibious Assault", "The Da Nang Thang", "Photo Opportunity",
        "Jizzy", "Outrider", "Ice Cold Killa", "Toreno's Flight",
        "Yay Ka-Boom-Boom", "Pier 69", "T-Bone Mendez", "Mike Toreno",
        "Zeroing In", "Test Drive", "Customs Fast Track", "Puncture Wounds",
        "Back to School", "Air Raid", "Supply Lines...", "New Model Army",
        "Monster", "Highjack", "Interdiction", "Verdant Meadows",
        "N.O.E.", "Stowaway", "Black Project", "Green Goo",
        "Learning to Fly", "Fender Ketchup", "Explosive Situation", "You've had Chips",
        "Fish in a Barrel", "Don Peyote", "Intensive Care", "The Meat Business",
        "Freefall", "Saint Mark's Bistro", "Misappropriation", "High Noon",
        "Madd Dogg", "Architect plans", "Key to her Heart", "Dam and Blast",
        "Cop Wheels", "Up, Up and Away!", "Breaking the Bank", "A Home In The Hills",
        "Vertical Bird", "Home Coming", "Cut Throat Business", "Beat Down on B Dup",
        "Grove 4 Life", "Riot", "Los Desperados", "End Of The Line A",
        "End Of The Line B", "End Of The Line C", "Shooting range", "Los Santos gym",
        "San Fierro gym", "Las Venturas gym", "Trucking", "Quarry",
        "Boat school", "Bike school", "Taxi", "Paramedic",
        "Firefighter", "Vigilante", "Burglar", "Freight",
        "Pimping", "Blood Ring", "Trials Stadium", "Triathlon",
        "Courier", "Mountain bike", "Stunt challenge", "Buy property",
        "2P Rampage", "2P Bikes", "2P Cars", "2P Helicopter",
        "2P Pedestrians", "2P Los Santos", "2P Las Venturas", "2P San Fierro",
        "2P Desert", "2P Countryside", "2P Millie", "2P Partner (Suzi)",
        "2P Barbara", "2P Partner (Kylie)", "2P Partner (Coch)", "2P Michelle"
    };
    inline constexpr unsigned missionCount = sizeof(missions) / sizeof(*missions);
    static_assert(missionCount == 151 - 11);
    inline unsigned selectedMission{}, missionRow{};

    inline void UpdateMission()
    {
        using namespace emu_debug;
        auto& row = WFPDebugLink.guest.rows[missionRow];
        const unsigned base = selectedMission & ~7u;
        row.count = missionCount - base < 8 ? missionCount - base : 8;
        row.value = float(selectedMission - base);
        std::snprintf(row.help, sizeof(row.help), "Script %u", selectedMission + 11);
        for (unsigned i = 0; i < row.count; ++i)
            label(row.choices[i], missions[base + i]);
    }

    inline void Mission(const emu_debug::Command& cmd)
    {
        using namespace emu_debug;
        if (cmd.id == 203)
        {
            if (*reinterpret_cast<const uint8_t*>(0x66BCE0) || *reinterpret_cast<const int16_t*>(0x66BCD8) ||
                *reinterpret_cast<const uint8_t*>(0x66BFE0))
                return;
            // Opcode 0417 reads a tagged integer at the thread's current instruction pointer.
            alignas(16) uint32_t thread[64]{};
            const uint8_t argument[] = { 1, uint8_t(selectedMission + 11), 0, 0, 0 };
            thread[5] = reinterpret_cast<uintptr_t>(argument);
            auto& parameter = *reinterpret_cast<uint32_t*>(0x6FEB10);
            const uint32_t saved = parameter;
            missionCommand(thread, 0x417);
            parameter = saved;
            return;
        }
        const unsigned base = selectedMission & ~7u;
        if (cmd.id == 200)
            selectedMission = base ? base - 8 : (missionCount - 1) & ~7u;
        if (cmd.id == 201)
            selectedMission = base + 8 < missionCount ? base + 8 : 0;
        if (cmd.id == 202 && cmd.value >= 0 && cmd.value < 8 && base + unsigned(cmd.value) < missionCount)
            selectedMission = base + unsigned(cmd.value);
        begin(WFPDebugLink.guestSequence);
        UpdateMission();
        finish(WFPDebugLink.guestSequence);
    }

    inline uintptr_t Actor()
    {
        const auto player = *reinterpret_cast<const uintptr_t*>(0x70A160);
        if (!player)
            return 0;
        const auto vehicle = findVehicle(0, 0);
        return vehicle ? vehicle : player;
    }

    inline void TeleportActor(const emu_debug::Vector& point)
    {
        const auto actor = Actor();
        if (!actor || !emu_debug::pointValid(point))
            return;
        // The PS2 vtable has two header words before its first virtual method.
        const auto table = *reinterpret_cast<const uintptr_t* const*>(actor);
        const auto teleport = table[2 + 14];
        if (teleport != 0x19CB20 && teleport != 0x14F910 && teleport != 0x32A780 && teleport != 0x161530)
            return;
        alignas(16) const float target[] = { point.x, point.y, point.z, 0.0f };
        reinterpret_cast<void (*)(uintptr_t, const float*, int)>(teleport)(actor, target, 0);
    }

    inline void Sample()
    {
        using namespace emu_debug;
        const bool ready = *reinterpret_cast<const uintptr_t*>(0x70A160) &&
            !*reinterpret_cast<const uint8_t*>(0x700508) && !*reinterpret_cast<const uint8_t*>(0x6FF0CD);
        if (input(ready, *reinterpret_cast<const uint8_t*>(0x66804C) == 1 ? 17 : 33))
        {
            for (unsigned i = 0; i < 2; ++i)
                std::memset(reinterpret_cast<void*>(0x7016C0 + i * 148), 0, 80);
        }
        if (!ready)
            return;
        receiver.drain(WFPDebugLink, [](const Command& cmd)
        {
            if (cmd.id == 101 && hudRow)
            {
                hideHud = cmd.value != 0.0f;
                begin(WFPDebugLink.guestSequence);
                WFPDebugLink.guest.rows[hudRow].value = hideHud ? 1.0f : 0.0f;
                finish(WFPDebugLink.guestSequence);
            }
            if (cmd.id == Move)
                TeleportActor(cmd.point);
            if (cmd.id >= 200 && cmd.id <= 203 && missionRow)
                Mission(cmd);
            if (cmd.id == SetTime && cmd.value >= 0.0f && cmd.value <= 24.0f)
            {
                const int total = int(cmd.value * 60.0f + 0.5f) % 1440;
                *reinterpret_cast<uint8_t*>(hours) = total / 60;
                *reinterpret_cast<uint8_t*>(minutes) = total % 60;
            }
            if (cmd.id == SetSpeed && cmd.value >= 0.25f && cmd.value <= 4.0f)
                *reinterpret_cast<float*>(scale) = cmd.value;
            if (cmd.id == SetWeather && cmd.value >= 0.0f && cmd.value <= 4.0f)
            {
                constexpr int types[] = { 1, 0, 4, 16, 9 };
                reinterpret_cast<void (*)(int)>(0x2BDF60)(types[int(cmd.value)]);
                begin(WFPDebugLink.guestSequence);
                WFPDebugLink.guest.weather = cmd.value;
                finish(WFPDebugLink.guestSequence);
            }
            if (cmd.id == 100)
                reinterpret_cast<void (*)()>(0x59E4A0)();
            if (cmd.id == 102 && nightVision && thermalVision)
            {
                nightVision(0);
                thermalVision(0);
            }
            if (cmd.id == 103 && nightVision)
                nightVision(1);
            if (cmd.id == 104 && thermalVision)
                thermalVision(1);
            if (cmd.id == 105 && startCredits)
                startCredits();
            if (cmd.id == 106 && stopCredits)
                stopCredits();
            if (cmd.id == 310 && vehicleRow && cmd.value >= 0.0f && cmd.value < vehicleCount)
            {
                selectedVehicle = unsigned(cmd.value);
                begin(WFPDebugLink.guestSequence);
                WFPDebugLink.guest.rows[vehicleRow].value = float(selectedVehicle);
                finish(WFPDebugLink.guestSequence);
            }
            if (cmd.id == 311 && spawn)
                spawn(vehicles[selectedVehicle].model);
            if (cmd.id >= 300 && cmd.id < 300 + vehicleCount && spawn)
                spawn(vehicles[cmd.id - 300].model);
            if (cmd.id < 92)
                sa::cheats::Apply(cmd.id, false);
        });
    }

    inline bool ApplyView(uintptr_t camera)
    {
        using namespace emu_debug;
        if (!playing || camera != *reinterpret_cast<const uintptr_t*>(0x66CA7C))
            return false;

        // Submit the debug pose to RenderWare without changing the gameplay camera.
        const auto frame = *reinterpret_cast<const uintptr_t*>(camera + 4);
        auto& local = *reinterpret_cast<Matrix*>(frame + 0x10);
        auto& world = *reinterpret_cast<Matrix*>(frame + 0x50);
        auto pose = local;
        const auto actor = Actor();
        view(pose, actor ? *reinterpret_cast<const uintptr_t*>(actor + 0x14) : 0);
        if (receiver.current.flags & Flying)
        {
            local = pose;
            world = pose;
            return true;
        }
        return false;
    }

    inline void Install()
    {
        using namespace emu_debug;
        if (findVehicle.bind(0x263E40))
            return;
        hours = 0x66BF2C;
        minutes = 0x66BF30;
        scale = 0x66C1A8;
        auto& guest = WFPDebugLink.guest;
        begin(WFPDebugLink.guestSequence);
        guest.count = 0;
        static_assert(vehicleCount <= 8 && 8 + 2 + 4 + 4 + 5 + 1 <= capacity);
        label(guest.game, "GTA San Andreas");
        guest.capabilities = Camera | Time | Speed | Lens | Weather | Teleport;
        guest.weather = -1;
        const auto button = [&](Word id, const char* section, const char* name)
        {
            auto& row = guest.rows[guest.count++];
            row.id = id;
            row.kind = Button;
            label(row.section, section);
            label(row.name, name);
        };
        button(100, "Player", "Restore health");
        button(0, "Player", "Weapon set 1");
        button(1, "Player", "Weapon set 2");
        button(2, "Player", "Weapon set 3");
        button(63, "Player", "Parachute");
        button(64, "Player", "Jetpack");
        button(4, "Player", "Raise wanted level");
        button(5, "Player", "Clear wanted level");
        if (!spawn.bind(0x59EBE0))
        {
            vehicleRow = guest.count;
            button(310, "Vehicles", "Model");
            auto& row = guest.rows[vehicleRow];
            row.kind = Choice;
            row.count = vehicleCount;
            for (unsigned i = 0; i < vehicleCount; ++i)
                label(row.choices[i], vehicles[i].name);
            button(311, "Vehicles", "Spawn selected vehicle");
        }
        button(17, "Vehicles", "Rhino");
        button(84, "Vehicles", "Hunter");
        button(85, "Vehicles", "Quadbike");
        button(88, "Vehicles", "Stuntplane");
        if (!nightVision.bind(0x513830) && !thermalVision.bind(0x513860))
        {
            button(102, "Camera", "Normal vision");
            button(103, "Camera", "Night vision");
            button(104, "Camera", "Thermal vision");
        }
        if (!startCredits.bind(0x322FD0) && !stopCredits.bind(0x323010))
        {
            button(105, "Camera", "Start credits");
            button(106, "Camera", "Stop credits");
        }
        if (!missionCommand.bind(0x32FFB0))
        {
            button(200, "Missions", "Previous group");
            button(201, "Missions", "Next group");
            missionRow = guest.count;
            button(202, "Missions", "Mission");
            guest.rows[missionRow].kind = Choice;
            UpdateMission();
            button(203, "Missions", "Start selected mission");
            label(guest.rows[guest.count - 1].help, "Free roam only. Use a disposable save.");
        }
        // Keep borders, full-screen fades and the pause menu active.
        if (*reinterpret_cast<const uint32_t*>(0x247244) == (0x0C000000u | (0x2B00B0 >> 2)) &&
            !drawHud.bind(0x2B00B0) && !hudHook.bind([] { if (!hideHud) drawHud(); }))
        {
            hudRow = guest.count;
            button(101, "Camera", "Hide HUD");
            guest.rows[hudRow].kind = Toggle;
            injector::MakeCALL(0x247244, hudHook.address());
        }
        ++guest.generation;
        finish(WFPDebugLink.guestSequence);
    }
}
