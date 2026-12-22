module;

#include <stdafx.h>
#include <dolphin/plugin.h>
#include "module/ModuleData.h"
#include <bit>
#include <cmath>

export module Overlay;

import Game;

// The plugin's page in the developer overlay, Debug builds only: the player's place, health and room, the last door and
// a free camera. The game's rooms are real 3D, a world with y up; the module builds the camera from the free camera's
// place and angles while it flies.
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
    constexpr const char* Items[] =
    {
        nullptr, "Rocket Launcher", "Assault Rifle", "Sniper Rifle", "Shotgun", "Handgun", "Grenade Launcher",
        "Bow Gun", "Combat Knife", "Handgun", "Custom Handgun", "Linear Launcher", "Handgun Bullets", "Magnum Bullets",
        "Shotgun Shells", "Grenade Rounds", "Acid Rounds", "Flame Rounds", "Bow Gun Arrows", "M93R Part",
        "F. Aid Spray", "Green Herb", "Red Herb", "Blue Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb", "Mixed Herb",
        "Mixed Herb", "Mixed Herb", "Magnum Bullets", "Ink Ribbon", "Magnum", "Gold Lugers", "Sub Machine Gun",
        "Bow Gun Powder", "Gun Powder Arrow", "BOW Gas Rounds", "M.Gun Bullets", "Gas Mask", "Rifle Bullets",
        "Duralumin Case", "A.Rifle Bullets", "Alexander's Pierce", "Alexander's Jewel", "Alfred's Ring",
        "Alfred's Jewel", "Prisoner's Diary", "Director's Memo", "Instructions", "Lockpick", "Glass Eye", "Piano Roll",
        "Steering Wheel", "Crane Key", "Lighter", "Eagle Plate", "Side Pack", "Map", "Hawk Emblem", "Queen Ant Object",
        "King Ant Object", "Biohazard Card", "Duralumin Case", "Detonator", "Control Lever", "Gold Dragonfly",
        "Silver Key", "Gold Key", "Army Proof", "Navy Proof", "Air Force Proof", "Key with Tag", "ID Card", "Map",
        "Airport Key", "Emblem Card", "Skeleton Picture", "Music Box Plate", "Dragonfly Object", "Album", "Halberd",
        "Extinguisher", "Briefcase", "Padlock Key", "TG-01", "Sp. Alloy Emblem", "Valve Handle", "Octa Valve Handle",
        "Machine Room Key", "Mining Room Key", "Bar Code Sticker", "Sterile Room Key", "Door Knob", "Battery Pack",
        "Hemostatic", "Turn Table Key", "Chem.Storage Key", "Clement Alpha", "Clement Sigma", "Tank Object",
        "Sp. Alloy Emblem", "Alfred's Memo", "Rusted Sword", "Hemostatic", "Security Card", "Security File",
        "Alexia's Choker", "Alexia's Jewel", "Queen Ant Relief", "King Ant Relief", "Red Jewel", "Blue Jewel",
        "Socket", "Sq. Valve Handle", "Serum", "Earthenware Vase", "Paper Weight", "Silver Dragonfly",
        "Silver Dragonfly", "Wing Object", "Crystal", "Gold Dragonfly", "Gold Dragonfly", "Gold Dragonfly", "File",
        "Plant Pot", "Picture B", "Duralumin Case", "Duralumin Case", "Bow Gun Powder", "Enhanced Handgun", "Memo",
        "Board Clip", "Card", "Newspaper Clip", "Luger Replica", "Queen Ant Relief", "Family Picture", "File",
        "Remote Controller", nullptr, "M-100P", "Calico Bullets", "Clement Mixture", "Playing Manual", nullptr,
        nullptr, nullptr, "EmptyExtinguisher", "Square Socket", nullptr, "Crest Key S", "Crest Key G", nullptr,
        nullptr, nullptr, nullptr, "Storage Key", "Playing Manual", "Facility Ent. Fax", "TG-01 Product Des.",
        "User's Manual", "Pass Number Memo", "Memo to New Master", "Security File", "Alloy Report", "Prisoner's Diary",
        "Anatomist's Note", "Secretary's Note", "D.I.J. Diary", "Newspaper Clip", "Message Card", "Hunk's Report",
        "Worker's Diary", "Alexander's Memo", "Butler's Letter", "Confession Letter", "Passage Memo",
        "Veronica Report", "Alfred's Diary", "Queen Ant Report", "Virus Report",
    };

    // The slots whose count can be changed: weapons, where it is the ammunition loaded, and ammunition
    bool CountChanges(uint32_t id)
    {
        return (id >= 0x01 && id <= 0x07) || (id >= 0x09 && id <= 0x12) || id == 0x1E || (id >= 0x20 && id <= 0x26) || id == 0x28 ||
            id == 0x2A || id == 0x8F;
    }

    constexpr float Pi = 3.14159265f;
    constexpr float Turn = 65536.0f;    // the game's angles: a full turn
    constexpr int32_t FullHealth = 160;

    // The player
    constexpr uint32_t PlayerPosition = 0x10;   // x, y, z
    constexpr uint32_t PlayerHealth = 0x40C;
    // The game's main structure
    constexpr uint32_t StateStage = 0x89;
    constexpr uint32_t StateRoom = 0x8A;
    // A character's inventory: a word with the equipped slot, then slots of a byte of flags, the item number and a half
    // word count
    constexpr uint32_t InventorySlots = 15;
    // The camera
    constexpr uint32_t CameraFov = 0x84;        // of a full turn
    constexpr uint32_t CameraMatrix = 0x9C;     // the view's matrix, set from the place and the angles

    class CodeVeronicaPage : public Page
    {
        uint32_t statePointer = 0;
        uint32_t playerPointer = 0;
        uint32_t camera = 0;
        uint32_t cameraApply = 0;
        uint32_t characterOffset = 0;   // in the main structure: the player's character
        uint32_t inventoryOffset = 0;   // in the main structure: the inventories, 0x40 bytes for each character
        ULONGLONG nextSearch = 0;
        bool flying = false;

        static hook::pattern Find(std::string_view bytes)
        {
            return hook::pattern(Dolphin::GameMemoryStart, Dolphin::GameMemoryStart + 0x500000, bytes);
        }

        static ModuleData& Data()
        {
            return Dolphin::ModuleData<ModuleData>();
        }

        // While it shows the start-up screens the game gives up a heap, the module's too: no hooks before
        static bool HeapsReady()
        {
            const auto heaps = Dolphin::Heaps();
            return heaps.size() == 5 && std::all_of(heaps.begin(), heaps.end(), [](const auto& heap) { return heap.size != 0; });
        }

        void Search()
        {
            if ((statePointer && playerPointer && camera) || GetTickCount64() < nextSearch)
                return;
            nextSearch = GetTickCount64() + 1000;
            // lis r13 / ori r13: the base register of the game's variables
            auto base = Find("3D A0 ? ? 61 AD ? ? 4E 80 00 20");
            // The door task: lwz r31, state(r13) / addis r30, r31, 3 / lbz r0, doorStep(r30) / cmplwi r0, 11
            auto door = Find("83 ED ? ? 3F DF 00 03 88 1E A5 F0 28 00 00 0B");
            // The player's posture depends on the health: lwz r3, player(r13) / lwz r0, 0x40C(r3) / cmpwi r0, 120 /
            // blt / stb r5, 0x94(r30)
            auto player = Find("80 6D ? ? 80 03 04 0C 2C 00 00 78 41 80 00 10 98 BE 00 94");
            // The function that sets the camera's matrices: lis r3 / addi r3, the camera / lwz r3, fov(r3)
            auto apply = Find("94 21 FF C0 7C 08 02 A6 90 01 00 44 39 61 00 40 ? ? ? ? 3C 60 ? ? 38 83 ? ? 80 64 00 00 80 04 00 04 "
                "90 61 00 14 90 01 00 18 80 04 00 08 90 01 00 1C 3C 60 ? ? 38 63 ? ? 80 63 00 84");
            // Taking the inventory of the player's character: lwz r5, state(r13) / lbz r0, character(r5) / extsb r0, r0 /
            // slwi r4, r0, 6 / addi r0, r4, the inventories / add r0, r5, r0
            auto inventory = Find("80 AD ? ? 88 05 ? ? 7C 00 07 74 54 04 30 32 38 04 ? ? 7C 05 02 14");
            if (base.empty() || door.empty() || player.empty() || apply.empty() || inventory.empty())
                return;
            const auto i = inventory.get_first<uint8_t>(0);
            characterOffset = uint16_t(i[6] << 8 | i[7]);
            inventoryOffset = uint16_t(i[18] << 8 | i[19]);
            const auto b = base.get_first<uint32_t>(0);
            const auto variables = DolphinGame::Word(b) << 16 | (DolphinGame::Word(b + 1) & 0xFFFF);
            statePointer = variables + int16_t(DolphinGame::Word(door.get_first<uint32_t>(0)));
            playerPointer = variables + int16_t(DolphinGame::Word(player.get_first<uint32_t>(0)));
            const auto a = apply.get_first<uint32_t>(0);
            camera = (DolphinGame::Word(a + 13) << 16) + int16_t(DolphinGame::Word(a + 14));
            cameraApply = DolphinGame::Address(a);
        }

        // The free camera needs the module's hook on the camera
        bool CameraReady()
        {
            if (!camera || !Dolphin::ModuleRunning())
                return false;
            if (Data().cameraApply != cameraApply || Data().camera != camera)
            {
                if (!HeapsReady())
                    return false;
                Data().flying = 0;
                Data().camera = camera;
                Data().cameraApply = cameraApply;
                Data().changes = Data().changes + 1;
            }
            return Dolphin::IsHooked(cameraApply);
        }

        uint32_t Player()
        {
            const auto player = playerPointer ? Read<uint32_t>(playerPointer) : 0;
            return IsGameAddress(player) ? player : 0;
        }

        bool Detect() override
        {
            return Game::Detect();
        }

        void Forget() override
        {
            statePointer = playerPointer = camera = cameraApply = characterOffset = inventoryOffset = 0;
            nextSearch = 0;
            flying = false;
        }

        void Publish(Guest& guest) override
        {
            Search();
            Copy(guest.game, "Resident Evil Code: Veronica X");
            guest.capabilities = YUp | Lens | Teleport;
            if (CameraReady())
                guest.capabilities |= Camera;

            if (camera)
            {
                const auto matrix = Read<uint32_t>(camera + CameraMatrix);
                if (IsGameAddress(matrix))
                {
                    float m[12];
                    for (int i = 0; i < 12; ++i)
                        m[i] = Read<float>(matrix + i * 4);
                    // The view's rows are the camera's right, up and back; its place is -R^T t
                    const Vector right{ m[0], m[1], m[2] }, up{ m[4], m[5], m[6] }, back{ m[8], m[9], m[10] };
                    guest.view.position = { -(right.x * m[3] + up.x * m[7] + back.x * m[11]), -(right.y * m[3] + up.y * m[7] + back.y * m[11]),
                        -(right.z * m[3] + up.z * m[7] + back.z * m[11]) };
                    guest.view.forward = { -back.x, -back.y, -back.z };
                    guest.view.up = up;
                    guest.view.right = right;
                }
                guest.view.fov = float(Read<int32_t>(camera + CameraFov)) * 360.0f / Turn;
            }

            const auto player = Player();
            guest.havePlayer = player != 0;
            if (player)
            {
                guest.player = { Read<float>(player + PlayerPosition), Read<float>(player + PlayerPosition + 4), Read<float>(player + PlayerPosition + 8) };
                AddText(guest, HealthRow, "Player", "Health", Percent(Read<int32_t>(player + PlayerHealth), FullHealth));
                AddButton(guest, FullHealthRow, "Player", "Full health", "Heals the player completely.");
            }
            const auto state = statePointer ? Read<uint32_t>(statePointer) : 0;
            if (IsGameAddress(state))
            {
                char room[32];
                snprintf(room, sizeof(room), "Stage %d, room %02d", Read<uint8_t>(state + StateStage), Read<uint8_t>(state + StateRoom));
                AddText(guest, RoomRow, "Player", "Room", room);
                if (const auto inventory = Inventory(state))
                {
                    for (uint32_t slot = 1; slot <= InventorySlots; ++slot)
                    {
                        const auto id = Read<uint8_t>(inventory + slot * 4 + 1);
                        if (!id)
                            continue;
                        const auto name = ItemName(Items, id);
                        const int count = Read<uint16_t>(inventory + slot * 4 + 2);
                        if (CountChanges(id))
                            AddCount(guest, ItemRow + slot, "Items", name, count, 999, "The ammunition loaded or carried.");
                        else
                            AddText(guest, ItemRow + slot, "Items", name, std::to_string(count));
                    }
                }
            }
        }

        // The inventory of the player's character
        uint32_t Inventory(uint32_t state)
        {
            const auto character = Read<int8_t>(state + characterOffset);
            return inventoryOffset && character >= 0 && character < 4 ? state + inventoryOffset + character * 0x40 : 0;
        }

        void Apply(const Command& command) override
        {
            if (command.id > ItemRow && command.id <= ItemRow + InventorySlots)
            {
                const auto state = statePointer ? Read<uint32_t>(statePointer) : 0;
                const auto inventory = IsGameAddress(state) ? Inventory(state) : 0;
                const auto slot = inventory + (command.id - ItemRow) * 4;
                if (inventory && CountChanges(Read<uint8_t>(slot + 1)))
                    Write(slot + 2, uint16_t(std::clamp(std::lround(command.value), 0L, 999L)));
                return;
            }
            const auto player = Player();
            if (!player)
                return;
            if (command.id == Move && pointValid(command.point))
            {
                Write(player + PlayerPosition, command.point.x);
                Write(player + PlayerPosition + 4, command.point.y);
                Write(player + PlayerPosition + 8, command.point.z);
            }
            else if (command.id == FullHealthRow)
                Write(player + PlayerHealth, FullHealth);
        }

        void Fly(const Pose* view) override
        {
            if (!view)
            {
                if (flying && Dolphin::ModuleRunning())
                    Data().flying = 0;
                flying = false;
                return;
            }
            if (!CameraReady())
                return;
            // The camera turns about y, then tilts about x, then rolls about z
            const auto& f = view->forward;
            const float length = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
            if (length < 1.e-6f)
                return;
            const Vector forward{ f.x / length, f.y / length, f.z / length };
            const float tilt = std::asin(std::clamp(-forward.y, -1.0f, 1.0f));
            const float turn = std::atan2(forward.x, -forward.z);
            // The level camera's right and up, against which the roll is measured
            Vector right{ -forward.z, 0.0f, forward.x };
            const float side = std::sqrt(right.x * right.x + right.z * right.z);
            float roll = 0.0f;
            if (side > 1.e-6f)
            {
                right = { right.x / side, 0.0f, right.z / side };
                const Vector level{ right.y * forward.z - right.z * forward.y, right.z * forward.x - right.x * forward.z, right.x * forward.y - right.y * forward.x };
                const auto& u = view->up;
                roll = std::atan2(u.x * right.x + u.y * right.y + u.z * right.z, u.x * level.x + u.y * level.y + u.z * level.z);
            }
            auto angle = [](float radians) { return uint32_t(int32_t(std::lround(radians / (2.0f * Pi) * Turn))); };
            auto& data = Data();
            data.view[0] = std::bit_cast<uint32_t>(view->position.x);
            data.view[1] = std::bit_cast<uint32_t>(view->position.y);
            data.view[2] = std::bit_cast<uint32_t>(view->position.z);
            data.view[3] = angle(tilt);
            data.view[4] = angle(turn);
            data.view[5] = angle(roll);
            data.view[6] = uint32_t(int32_t(std::lround(view->fov * Turn / 360.0f)));
            data.flying = 1;
            flying = true;
        }

        int Loading() override
        {
            if (!Dolphin::ModuleRunning() || !Data().game)
                return -1;
            return Data().loading ? 1 : 0;
        }
    };
}
#endif

export namespace Overlay
{
    // Before the plugin starts: the free camera needs the module
    void Init()
    {
#ifdef ASI_OVERLAY
        static auto& page = *new CodeVeronicaPage;
        moduleWanted = true;
        page.Start();
#endif
    }
}
