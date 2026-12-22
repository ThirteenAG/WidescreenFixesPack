module;

#include <stdafx.h>
#include <dolphin/plugin.h>
#include "module/ModuleData.h"
#include <algorithm>
#include <cmath>

export module Overlay;

import Game;

// The plugin's page in the developer overlay, Debug builds only: the player's place, health and room and the last door.
// The rooms are drawn behind fixed camera angles, so there is no free camera.
#ifdef ASI_OVERLAY
namespace
{
    using namespace DolphinOverlay;

    enum PageRow : Word
    {
        HealthRow = 1,
        FullHealthRow,
        RoomRow,
        ItemRow = 100,              // one row for each slot of the inventory
    };

    // The game's own item names, in the order of its item numbers
    constexpr const char* Resident2Items[] =
    {
        nullptr, "Knife", "Hand Gun", "Hand Gun", "C. Hand Gun", "Magnum", "C. Magnum", "Shotgun", "C. Shotgun",
        "G. Launcher", "G. Launcher", "G. Launcher", "Bow Gun", "Colt S.A.A.", "Spark Shot", "S. Machine Gun",
        "Flamethrower", "R. Launcher", "Gatling Gun", "Hand Gun", "H. Gun Bullets", "Shotgun Shells", "M. Bullets",
        "Fuel", "G. Rounds", "Flame Rounds", "Acid Rounds", "M.G. Bullets", "S. Shot Bullets", "Bow Gun Bolts",
        "Ink Ribbon", "Small Key", "H. Gun Parts", "Magnum Parts", "Shotgun Parts", "F. Aid Spray", "Anti-virus bomb",
        "Chemical AC-W24", "Green Herb", "Red Herb", "Blue Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb",
        "Mixed Herb", "Mixed Herb", "Mixed Herb", "Lighter", "Lockpick", "Picture", "Valve Handle", "Red Jewel",
        "Red Card Key", "Blue Card Key", "Serpent Stone", "Jaguar Stone", "Blue Stone", "Blue Stone", "Eagle Stone",
        "Bishop Plug", "Rook Plug", "Knight Plug", "King Plug", "W. Box Key", "Detonator", "Plastic Bomb",
        "Bomb & Det.", "Crank", "Film", "Film", "Film", "Unicorn Medal", "Eagle Medal", "Wolf Medal", "G. Cogwheel",
        "Manhole Opener", "Main Fuse", "Fuse Case", "Vaccine", "Vaccine Cart.", "Film", "Base Vaccine", "G-virus",
        "Special Key", "Joint S Plug", "Joint N Plug", "Cord", "Picture", "Cabin Key", "Precinct Key", "Precinct Key",
        "Precinct Key", "Precinct Key", "C. Panel Key", "C. Panel Key", "P. Room Key", "MO disk", "Lab Card Key",
        "Master Key", "Platform Key", nullptr, nullptr, nullptr, nullptr, "CHRIS's diary", "Mail to Chris",
        "Memo to LEON", "Police memorandum", "Operation report 1", "Mail to the chief", "Mail to the chief",
        "Secretary's diary A", "Secretary's diary B", "Operation report 2", "User registration", "Film A", "Film B",
        "Film C", "Patrol report", "Watchman's diary", "Chief's diary", "Sewer manager diary", "Sewer manager fax",
        "Film D", "Vaccine synthesis", "Lab security manual", "P-epsilon report", "Rookie files", "Rookie files",
        nullptr, "Spade Key", "Diamond Key", "Desk Key", "Heart Key", "Club Key", "Virgin Heart", "Square Crank",
        "Down Key", "Up Key", "Locker Key",
    };

    // The game's own item names, in the order of its item numbers
    constexpr const char* Resident3Items[] =
    {
        nullptr, "Knife", "Merc's Handgun", "Hand Gun", "Shotgun", "Magnum", "G. Launcher", "G. Launcher",
        "G. Launcher", "G. Launcher", "R. Launcher", "Gatling Gun", "Mine Thrower", "EAGLE 6.0", "Assault Rifle",
        "Assault Rifle", "Western Custom", "SIGPRO E", "M92F E", "Benelli M3S E", "M. Thrower E", "H. Gun Bullets",
        "Magnum Bullets", "Shotgun Shells", "Grenade Rounds", "Flame Rounds", "Acid Rounds", "Freeze Rounds",
        "M.T. Rounds", "A.R. Bullets", "H.G. Bullets E", "S.G. Shell E", "F. Aid Spray", "Green Herb", "Blue Herb",
        "Red Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb", "F. Aid Box",
        "Crank", nullptr, nullptr, nullptr, "S.T.A.R.S. Card", nullptr, "Battery", "Fire Hook", "Power Cable", "Fuse",
        nullptr, "Oil Additive", "Card Case", "S.T.A.R.S. Card", "Machine Oil", "Mixed Oil", nullptr, "Wrench",
        "Iron Pipe", nullptr, "Fire Hose", "Tape Recorder", "Lighter Oil", "Lighter", "Lighter", "Green Gem",
        "Blue Gem", "Amber Ball", "Obsidian Ball", "Crystal Ball", nullptr, nullptr, nullptr, "Gold Gear",
        "Silver Gear", "Chronos Gear", "Bronze Book", "Bronze Compass", "Vaccine Medium", "Vaccine Base", nullptr,
        nullptr, "Vaccine", nullptr, nullptr, "Medium Base", "EAGLE Parts A", "EAGLE Parts B", "M37 Parts A",
        "M37 Parts B", nullptr, "Chronos Chain", "Rusted Crank", "Card Key", "Gun Powder A", "Gun Powder B",
        "Gun Powder C", "Gun Powder AA", "Gun Powder BB", "Gun Powder AC", "Gun Powder BC", "Gun Powder CC",
        "Gun Powder AAA", "Gun Powder AAB", "Gun Powder BBA", "Gun Powder BBB", "Gun Powder CCC", "Inf. Bullets",
        "Water Sample", "System Disk", "Dummy Key", "Lockpick", "Warehouse Key", "Sickroom Key", "Emblem Key", nullptr,
        "Clock T. Key", "Clock T. Key", "Chronos Key", nullptr, "Park Key", "Park Key", "Park Key", "Facility Key",
        "Facility Key", "Boutique Key", "Ink Ribbon", "Reloading Tool", "Game Inst. A", "Game Inst. B",
        "Game Instructions A", "Dario's Memo", "Merc's Diary", "Business Fax", "Marvin's Report", "David's Memo",
        "City Guide", "Reporter's Memo",
    };

    // The slots whose count can be changed: weapons, where it is the ammunition loaded, and ammunition
    bool CountChanges(GameVersion version, uint32_t id)
    {
        if (version == RE3)
            return id >= 0x02 && id <= 0x1F;
        return id >= 0x02 && id <= 0x1D;
    }

    class ResidentEvilPage : public Page
    {
        GameVersion version = UNDEFINED;
        uint32_t player = 0;        // the player's structure
        uint32_t stage = 0;         // the stage and the room, two half words
        uint32_t position = 0;      // x, y, z, whole numbers
        uint32_t health = 0;        // a half word
        uint32_t fullHealth = 0;    // a half word, 0 when the full health is always the same
        uint32_t game = 0;          // RE3: the main structure
        uint32_t items = 0;         // the inventory: an item number, a count and two bytes for each slot
        uint32_t character = 0;     // RE3: the word with the player's character, whose inventory is items + character * stride
        uint32_t stride = 0;
        uint32_t slots = 0;
        ULONGLONG nextSearch = 0;

        static int32_t Half(const uint8_t* p)
        {
            return int16_t(p[0] << 8 | p[1]);
        }

        // The main program is loaded at the start of the memory and stays there
        static hook::pattern Find(std::string_view bytes)
        {
            return hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryStart + 0x200000, bytes);
        }

        void Search()
        {
            if ((player && items) || GetTickCount64() < nextSearch)
                return;
            nextSearch = GetTickCount64() + 1000;
            SearchItems();
            if (player)
                return;
            if (version == RE3)
            {
                // The main structure and its parts are the same in the American and the European game
                if (!items)
                    return;
                stage = game + 0x7846;
                player = game + 0x2494;
                position = player + 0x34;
                health = player + 0xCC;
                fullHealth = player + 0xCE;
            }
            else if (version == RE2)
            {
                // The main program, loaded at the start of the memory. lis r3 / addi r3, the main structure /
                // addi r0, r3, the player / cmplw r31, r0
                auto playerCheck = Find("3C 60 ? ? 38 63 ? ? 38 03 ? ? 7C 1F 00 40 41 82 00 0C");
                // lis r4 / addi r4, the main structure / addis r4, r4, 1 / lha r4, stage(r4) / addi r0, r4, 1
                auto stageCheck = Find("94 21 FF F0 93 E1 00 0C 3C 80 ? ? 38 84 ? ? 3C 84 00 01 A8 84 ? ? 38 04 00 01");
                // sth r4, 0x62(r3) / lhz r4, 0x158(r30) / lhz r5, health(r30)
                auto healthCheck = Find("B0 83 00 62 A0 9E ? ? A0 BE ? ? 54 84 40 2E");
                if (playerCheck.empty() || stageCheck.empty() || healthCheck.empty())
                    return;
                const auto p = playerCheck.get_first<uint8_t>(0);
                const uint32_t main = (uint32_t(Half(p + 2)) << 16) + Half(p + 6);
                player = main + Half(p + 10);
                const auto s = stageCheck.get_first<uint8_t>(0);
                stage = (uint32_t(Half(s + 10)) << 16) + Half(s + 14) + 0x10000 + Half(s + 22);
                position = player + 0x38;
                health = player + Half(healthCheck.get_first<uint8_t>(0) + 10);
                fullHealth = 0;
            }
        }

        void SearchItems()
        {
            if (items)
                return;
            if (version == RE3)
            {
                // lis r3 / addi r3, the main structure / lwz r0, the character(r3) / mulli r4, r0, 0x140 / lis r3 / addi r0, r3, the
                // main structure / add r3, r0, r4 / addi r0, r3, the inventory. The same code is in three places, in the main
                // program of the American game and in the language's module of the European one.
                auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "3C 60 ? ? 38 63 ? ? 80 03 ? ? 1C 80 01 40 3C 60 ? ? 38 03 ? ? 7C 60 22 14 38 03 ? ?");
                if (pattern.empty())
                    return;
                const auto p = pattern.get(0).get<uint8_t>(0);
                const uint32_t main = (uint32_t(Half(p + 2)) << 16) + Half(p + 6);
                if (!IsGameAddress(main) || !IsGameAddress(main + 0x8000))
                    return;
                game = main;
                character = game + Half(p + 10);
                stride = Half(p + 14);
                items = game + Half(p + 30);
                slots = 10;
            }
            else if (version == RE2)
            {
                // In the game's code, which is loaded when a game starts: lis r3 / addi r3, the main structure / addis r31, r3, 1 /
                // addi r31, r31, the inventory / li r29, the slots
                // While a story loads, the memory can hold a part of the code with other addresses
                auto pattern = hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryEnd, "3C 60 ? ? 38 63 ? ? 3F E3 00 01 3B FF ? ? 3B A0 00 ?");
                pattern.for_each_result([&](hook::pattern_match match)
                {
                    const auto p = match.get<uint8_t>(0);
                    const uint32_t address = (uint32_t(Half(p + 2)) << 16) + Half(p + 6) + 0x10000 + Half(p + 14);
                    if (!items && IsGameAddress(address) && IsGameAddress(address + p[19] * 4))
                    {
                        items = address;
                        slots = p[19];
                    }
                });
            }
        }

        // The inventory of the player's character, 0 while the character is not known
        uint32_t Inventory()
        {
            if (!items)
                return 0;
            if (!character)
                return items;
            const auto index = Read<uint32_t>(character);
            return index < 4 ? items + index * stride : 0;
        }

        bool Detect() override
        {
            const auto detected = Game::Detect();
            if (detected != version)
            {
                Forget();
                version = detected;
            }
            return detected != UNDEFINED;
        }

        void Forget() override
        {
            player = stage = position = health = fullHealth = 0;
            game = items = character = stride = slots = 0;
            nextSearch = 0;
        }

        void Publish(Guest& guest) override
        {
            Search();
            Copy(guest.game, version == RE3 ? "Resident Evil 3: Nemesis" : "Resident Evil 2");
            guest.capabilities = Teleport;
            guest.havePlayer = player != 0;
            if (!player)
                return;
            guest.player = { float(Read<int32_t>(position)), float(Read<int32_t>(position + 4)), float(Read<int32_t>(position + 8)) };
            AddText(guest, HealthRow, "Player", "Health", Percent(Read<int16_t>(health), Full()));
            AddButton(guest, FullHealthRow, "Player", "Full health", "Heals the player completely.");
            // The room's file is named after the stage counted from 1 and the room in hexadecimal
            char room[32];
            snprintf(room, sizeof(room), "Stage %d, room %02X", Read<int16_t>(stage) + 1, Read<int16_t>(stage + 2) & 0xFF);
            AddText(guest, RoomRow, "Player", "Room", room);
            if (const auto inventory = Inventory())
            {
                for (uint32_t slot = 0; slot < slots; ++slot)
                {
                    const auto id = Read<uint8_t>(inventory + slot * 4);
                    if (!id)
                        continue;
                    const auto name = version == RE3 ? ItemName(Resident3Items, id) : ItemName(Resident2Items, id);
                    const int count = Read<uint8_t>(inventory + slot * 4 + 1);
                    if (CountChanges(version, id))
                        AddCount(guest, ItemRow + slot, "Items", name, count, 255, "The ammunition loaded or carried.");
                    else
                        AddText(guest, ItemRow + slot, "Items", name, std::to_string(count));
                }
            }
        }

        int Full()
        {
            const auto full = fullHealth ? Read<int16_t>(fullHealth) : 0;
            return full > 0 ? full : 200;
        }

        void Apply(const Command& command) override
        {
            if (!player)
                return;
            if (command.id == Move && pointValid(command.point))
            {
                Write(position, int32_t(std::lround(command.point.x)));
                Write(position + 4, int32_t(std::lround(command.point.y)));
                Write(position + 8, int32_t(std::lround(command.point.z)));
            }
            else if (command.id == FullHealthRow)
                Write(health, int16_t(Full()));
            else if (command.id >= ItemRow && command.id < ItemRow + slots)
            {
                const auto inventory = Inventory();
                const auto slot = inventory + (command.id - ItemRow) * 4;
                if (inventory && CountChanges(version, Read<uint8_t>(slot)))
                    Write(slot + 1, uint8_t(std::clamp(std::lround(command.value), 0L, 255L)));
            }
        }

        int Loading() override
        {
            if (!Dolphin::ModuleRunning() || !Dolphin::ModuleData<ModuleData>().doorPhase)
                return -1;
            return Dolphin::ModuleData<ModuleData>().loading ? 1 : 0;
        }
    };
}
#endif

export namespace Overlay
{
    void Init()
    {
#ifdef ASI_OVERLAY
        static auto& page = *new ResidentEvilPage;
        page.Start();
#endif
    }
}
