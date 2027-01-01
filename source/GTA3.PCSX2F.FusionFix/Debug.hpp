#pragma once
#include "Shared/Console/Debug/Stories.hpp"

namespace debug
{
    using namespace emu_debug;
    pcsx2::GameFunction<uintptr_t()> findPlayer, findEntity;
    pcsx2::GameFunction<void(int, int)> setClock;
    pcsx2::GameFunction<void(int)> weatherNow;
    pcsx2::GameFunction<void(uintptr_t, float*)> movePed, moveCar, moveBoat;
    pcsx2::GameFunction<Matrix*(Matrix*)> updateMatrix;
    pcsx2::GameCallback<Matrix*(Matrix*)> matrixCallback;
    uint32_t generation;

    Matrix* Publish(Matrix* matrix)
    {
        if (playing && findPlayer())
        {
            gameFov = *reinterpret_cast<float*>(0x413438);
            view(*matrix, findEntity());
        }
        return updateMatrix(matrix);
    }

    bool Teleport(uintptr_t entity, float* position)
    {
        switch (*reinterpret_cast<uintptr_t*>(entity + 0x50))
        {
            case 0x412080:
                movePed(entity, position);
                break;
            case 0x411D80:
                moveCar(entity, position);
                break;
            case 0x411E00:
                moveBoat(entity, position);
                break;
            default:
                return false;
        }
        return true;
    }

    bool Action(unsigned id)
    {
        if (id >= 8 && id <= 12 && id != 9)
        {
            weatherNow(id == 8 ? 0 : int(id - 9));
            return true;
        }
        if (id == 13)
            id = 10;
        if (id == 9 || id >= sizeof(controls::cheats) / sizeof(*controls::cheats))
            return false;
        controls::Activate(controls::cheats[id]);
        return true;
    }

    struct Mission { unsigned ip; const char* title; };
    // Locations of the native LOAD_AND_LAUNCH_MISSION_INTERNAL instructions
    // in the US main script. Side jobs still need their vehicle and location.
    constexpr Mission missions[] = {
        { 0x90BA, "Diablo Destruction" },
        { 0x9105, "Mafia Massacre" },
        { 0x9150, "Rumpo Rampage" },
        { 0x919B, "Casino Calamity" },
        { 0x9276, "Patriot Playground" },
        { 0x934D, "A Ride In The Park" },
        { 0x942B, "Gripped!" },
        { 0x9504, "Multistorey Mayhem" },
        { 0x9629, "Paramedic" },
        { 0x97B9, "Firefighter" },
        { 0x995E, "Vigilante" },
        { 0x9AEC, "Taxi Driver" },
        { 0x9CAE, "The Crook" },
        { 0x9E3B, "The Thieves" },
        { 0x9FC8, "The Wife" },
        { 0xA155, "Her Lover" },
        { 0xA24E, "Give Me Liberty" },
        { 0xA369, "Don'T Spank Ma Bitch Up" },
        { 0xA49A, "Drive Misty For Me" },
        { 0xA5ED, "Pump-Action Pimp" },
        { 0xA740, "The Fuzz Ball" },
        { 0xA892, "Mike Lips Last Lunch" },
        { 0xAA47, "Farewell 'Chunky' Lee Chong" },
        { 0xAB78, "Van Heist" },
        { 0xACA9, "Cipriani's Chauffeur" },
        { 0xADFC, "Dead Skunk In The Trunk" },
        { 0xAF70, "The Getaway" },
        { 0xB125, "Taking Out The Laundry" },
        { 0xB256, "The Pick-Up" },
        { 0xB387, "Salvatore's Called A Meeting" },
        { 0xB4B8, "Triads And Tribulations" },
        { 0xB5E9, "Blow Fish" },
        { 0xB73D, "Chaperone" },
        { 0xB891, "Cutting The Grass" },
        { 0xB9F0, "Bomb Da Base: Act I" },
        { 0xBB98, "Bomb Da Base: Act Ii" },
        { 0xBCEC, "Last Requests" },
        { 0xBE2B, "Turismo" },
        { 0xBF6A, "I Scream, You Scream" },
        { 0xC0A9, "Trial By Fire" },
        { 0xC1E8, "Big'N'Veiny" },
        { 0xC2FE, "Sayonara Salvatore" },
        { 0xC414, "Under Surveillance" },
        { 0xC52A, "Paparazzi Purge" },
        { 0xC640, "Payday For Ray" },
        { 0xC76A, "Two-Faced Tanner" },
        { 0xC887, "Kanbu Bust-Out" },
        { 0xC9A4, "Grand Theft Auto" },
        { 0xCAC1, "Deal Steal" },
        { 0xCBDE, "Shima" },
        { 0xCCFB, "Smack Down" },
        { 0xCE17, "Silence The Sneak" },
        { 0xCF33, "Arms Shortage" },
        { 0xD04F, "Evidence Dash" },
        { 0xD16B, "Gone Fishing" },
        { 0xD287, "Plaster Blaster" },
        { 0xD39C, "Marked Man" },
        { 0xD4B2, "Liberator" },
        { 0xD5C8, "Waka-Gashira Wipeout!" },
        { 0xD6DE, "A Drop In The Ocean" },
        { 0xD81D, "Bling-Bling Scramble" },
        { 0xD95C, "Uzi Rider" },
        { 0xDA9B, "Gangcar Round-Up" },
        { 0xDBDA, "Kingdom Come" },
        { 0xDCF0, "Grand Theft Aero" },
        { 0xDE06, "Escort Service" },
        { 0xDF1C, "Decoy" },
        { 0xE032, "Love's Disappearance" },
        { 0xE148, "Bait" },
        { 0xE25E, "Espresso-2-Go!" },
        { 0xE374, "S.A.M." },
        { 0xE4B3, "Uzi Money" },
        { 0xE5F2, "Toyminator" },
        { 0xE743, "Rigged To Blow" },
        { 0xE882, "Bullion Run" },
        { 0xE9C1, "Rumble" },
        { 0xEB05, "The Exchange" },
    };

    pcsx2::GameFunction<void(void*)> initialise;
    pcsx2::GameFunction<int(void*)> execute;
    pcsx2::GameFunction<int()> onMission;
    pcsx2::GameFunction<void()> credits, stopCredits;
    pcsx2::GameFunction<void(int, int)> requestModel;
    pcsx2::GameFunction<void(int)> loadModels, releaseModel;
    constexpr int models[] = { 111, 119, 96, 110, 116, 126, 142, 143 };
    unsigned selected, model;

    struct Script
    {
        alignas(16) uint32_t words[40]{};
        void Run(unsigned ip)
        {
            initialise(words);
            words[4] = ip;
            execute(words);
        }
    };

    bool Launch()
    {
        if (selected >= sizeof(missions) / sizeof(*missions) || onMission() ||
            *reinterpret_cast<uint8_t*>(0x416020) || !*reinterpret_cast<uintptr_t*>(0x415FD8) ||
            *reinterpret_cast<uint16_t*>(0x41601C) != 80)
            return false;
        unsigned ip = missions[selected].ip;
        auto code = reinterpret_cast<const uint8_t*>(0x4A06A0 + ip);
        if (code[0] != 0x17 || code[1] != 4 || code[2] != 4 || code[3] != selected + 3)
            return false;
        Script script;
        script.Run(ip);
        return *reinterpret_cast<uint8_t*>(0x416020) != 0;
    }

    bool Spawn()
    {
        const auto actor = findEntity();
        if (!actor || model >= 8)
            return false;
        int id = models[model];
        requestModel(id, 1);
        loadModels(0);
        if (*reinterpret_cast<uint8_t*>(0x5F4FC0 + id * 16 + 8) != 1)
        {
            releaseModel(id);
            return false;
        }
        // CREATE_CAR with four immediate operands, followed by
        // MARK_CAR_AS_NO_LONGER_NEEDED on the resulting local handle.
        const auto& matrix = *reinterpret_cast<const Matrix*>(actor);
        const auto& pos = matrix.position.v;
        const auto& front = matrix.forward.v;
        float coords[] = { pos.x + 7 * front.x, pos.y + 7 * front.y, id >= 142 ? 0.0f : pos.z + 1 };
        uint8_t stream[] = { 0xA5, 0, 5, uint8_t(id), 0, 1, 0,0,0,0, 1, 0,0,0,0, 1, 0,0,0,0,
                             3, 0, 0, 0xC3, 1, 3, 0, 0 };
        for (int i = 0; i < 3; ++i)
            std::memcpy(stream + 6 + 5 * i, &coords[i], 4);
        Script script;
        script.Run(uintptr_t(stream) - 0x4A06A0);
        execute(script.words);
        releaseModel(id);
        return true;
    }

    bool Developer(const Command& command)
    {
        auto& link = WFPDebugLink;
        if (command.id == 101)
            return Launch();
        if (command.id == 102)
            return Spawn();
        if (command.id == 103)
        {
            if (*reinterpret_cast<uint8_t*>(0x4171C4))
                stopCredits();
            else
                credits();
            return true;
        }
        for (unsigned i = 0; i < link.guest.count; ++i)
        {
            auto& row = link.guest.rows[i];
            if (row.id != command.id || row.kind != Choice ||
                !(command.value >= 0 && command.value < row.count))
                continue;
            begin(link.guestSequence);
            row.value = unsigned(command.value);
            if (command.id == 104)
                model = unsigned(row.value);
            else
            {
                selected = (command.id - 200) * 8 + unsigned(row.value);
                label(link.guest.rows[6].name, missions[selected].title);
            }
            finish(link.guestSequence);
            return true;
        }
        return false;
    }

    bool Sample(bool ready)
    {
        auto current = *reinterpret_cast<volatile uint32_t*>(&PCSX2FStateLoadGeneration);
        bool blocked = input(ready && findPlayer(), 33, generation != current);
        generation = current;
        if (playing)
        {
            receiver.drain(WFPDebugLink, [](const Command& command)
            {
                if (command.id >= 100 && command.id < 300)
                    return Developer(command);
                // Host time is expressed in hours. Round to the nearest minute so a
                // representational error cannot turn 16:17 into 16:16 on the EE.
                if (command.id == SetTime && command.value >= 0 && command.value <= 24)
                {
                    const int minute = int(command.value * 60.0f + 0.5f) % 1440;
                    setClock(minute / 60, minute % 60);
                    return true;
                }
                return emu_debug::apply(command, findEntity(), Teleport, [](int h, int m)
                {
                    setClock(h, m);
                }, Action);
            });
        }
        if (blocked)
            std::memset(reinterpret_cast<void*>(controls::pad), 0, 80);
        return blocked;
    }

    void Install()
    {
        initialise.bind(0x220260);
        execute.bind(0x21F660);
        onMission.bind(0x21F960);
        credits.bind(0x385C10);
        stopCredits.bind(0x385C00);
        requestModel.bind(0x2E1F00);
        loadModels.bind(0x2DE230);
        releaseModel.bind(0x2DDE70);
        findPlayer.bind(0x291560);
        findEntity.bind(0x291650);
        movePed.bind(0x1D1CC0);
        moveCar.bind(0x1AD520);
        moveBoat.bind(0x1B8BF0);
        setClock.bind(0x268A50);
        weatherNow.bind(0x2DB7B0);
        hours = 0x4166E4;
        minutes = 0x4166E8;
        scale = 0x4169B8;
        weather = 0x416C84;
        setup("Grand Theft Auto III", true);
        auto& guest = WFPDebugLink.guest;
        begin(WFPDebugLink.guestSequence);
        guest.count = 0;
        std::memset(guest.rows, 0, sizeof(guest.rows));
        auto button = [&](unsigned id, const char* name)
        {
            auto& row = guest.rows[guest.count++];
            row.id = id;
            label(row.section, "Player and world");
            label(row.name, name);
        };
        button(3, "Restore health");
        button(2, "Restore armour");
        button(0, "Give weapons");
        button(5, "Clear wanted level");
        button(4, "Raise wanted level");
        button(13, "Spawn Rhino");
        button(101, missions[selected].title);
        label(guest.rows[6].section, "Start selected mission");
        label(guest.rows[6].help, "Free roam only. Use a disposable save.");
        button(103, "Toggle credits");
        button(102, "Spawn selected vehicle");
        button(104, "Vehicle");
        auto& vehicle = guest.rows[9];
        vehicle.kind = Choice;
        for (auto name : { "Kuruma", "Banshee", "Patriot", "Taxi", "Police", "Dodo", "Speeder", "Reefer" })
            label(vehicle.choices[vehicle.count++], name);
        constexpr const char* groups[] = { "Challenges", "Side jobs", "Luigi and Joey", "Joey and Toni",
            "Salvatore and El Burro", "El Burro and Asuka", "Kenji and Ray", "Ray and Donald",
            "D-Ice and Donald", "Shoreside Vale" };
        for (unsigned i = 0; i < 10; ++i)
        {
            button(200 + i, groups[i]);
            auto& row = guest.rows[guest.count - 1];
            label(row.section, "Select mission");
            row.kind = Choice;
            for (unsigned j = i * 8; j < (i + 1) * 8 && j < sizeof(missions) / sizeof(*missions); ++j)
                label(row.choices[row.count++], missions[j].title);
        }
        finish(WFPDebugLink.guestSequence);
        updateMatrix.bind(0x12A9D8);
        matrixCallback.bind(Publish);
        injector::MakeCALL(0x253C68, matrixCallback.address());
        injector::MakeCALL(0x253E2C, matrixCallback.address());
    }
}
