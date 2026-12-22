module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <sstream>
#include <format>
#include <array>
#include <stdexcept>

export module Missions;

import ComVars;

namespace ExtractionOnOtherMaps { void OnGameModeSet(int gameMode); }

SafetyHookInline shLead_SetCurrentGameMode{};
void __cdecl Lead_SetCurrentGameMode(int gameMode, int a2)
{
    CurrentGameMode = gameMode;
    ExtractionOnOtherMaps::OnGameModeSet(gameMode);
    return shLead_SetCurrentGameMode.ccall(gameMode, a2);
}

std::string sExtractionWaveConfigs = "Default";
int nExtractionWaveEnemyMultiplier = 1;
int nExtractionWaveEnemyRandomRangeMin = 0;
int nExtractionWaveEnemyRandomRangeMax = 4;

namespace ExtractionSubWaveEnemy
{
    int curWaveEnemyCount = 0;
    int curStartConditionType = 0;
    injector::hook_back<int(__cdecl*)(const char*)> hbappAtoi;

    int __cdecl appAtoi(const char* String)
    {
        auto i = hbappAtoi.fun(String);
        if (iequals(sExtractionWaveConfigs, "Random"))
            i *= GetRandomInt(nExtractionWaveEnemyRandomRangeMin, nExtractionWaveEnemyRandomRangeMax);
        else
            i *= nExtractionWaveEnemyMultiplier;
        curWaveEnemyCount += i;
        return i;
    }
}

// Charlie missions on the maps of the other co-op modes: the waves are given to the level's AI spawner, a Hunter (Kobin) map's
// AECoopHunterSpawner ignores them (virtual 4FCh is empty), only AECoopExtractionSpawner (derived from it, 548h bytes, the same properties)
// takes them. In Extraction mode such a spawner is made as an extraction spawner when the level loads.
namespace ExtractionOnOtherMaps
{
    void** pHunterSpawnerClass = nullptr;
    void** pExtractionSpawnerClass = nullptr;

    // AECoopExtractionSpawner: an enemy's spawn group (request +520h, FString +10h) is looked up by name among the spawner's groups
    // (+38Ch or +398h, group name FString +368h). The maps of other modes don't have the groups a wave config names, the enemy is then
    // spawned the Hunter way (any of the map's groups).
    SafetyHookInline shSpawnFromGroup{};
    int32_t(__fastcall* SpawnFromAnyGroup)(uint8_t* spawner, void* edx, void* a2, int32_t a3) = nullptr;

    struct FString { const char* data; int32_t count; int32_t max; };

    bool IsA(uint8_t* object, void* objectClass)
    {
        for (auto c = *reinterpret_cast<uint8_t**>(object + 0x24); c; c = *reinterpret_cast<uint8_t**>(c + 0x28)) // UStruct super
            if (c == objectClass)
                return true;
        return false;
    }

    bool SpawnAtAttractionPoint(uint8_t* spawner, uint32_t* spawningInfo, int32_t initial);

    int32_t __fastcall SpawnFromGroup(uint8_t* spawner, void* edx, void* a2, int32_t a3)
    {
        // a spawner made for a map without spawn groups (Grim's maps)
        if (reinterpret_cast<FString*>(spawner + 0x38C)->count == 0 && reinterpret_cast<FString*>(spawner + 0x398)->count == 0)
        {
            return SpawnAtAttractionPoint(spawner, static_cast<uint32_t*>(a2), a3);
        }

        auto request = *reinterpret_cast<uint8_t**>(spawner + 0x520);
        static FString empty{};
        auto& name = request ? *reinterpret_cast<FString*>(request + 0x10) : empty;
        if (request && name.count > 1 && name.data && *name.data)
        {
            auto& groups = *reinterpret_cast<FString*>(spawner + (a3 ? 0x38C : 0x398)); // TArray<group*>: data, count, max
            auto list = reinterpret_cast<uint8_t* const*>(groups.data);
            bool found = false;
            for (int32_t i = 0; i < groups.count && !found; i++)
            {
                auto& groupName = *reinterpret_cast<FString*>(list[i] + 0x368);
                found = list[i] && groupName.count > 1 && groupName.data && _stricmp(groupName.data, name.data) == 0;
            }
            if (!found)
                return SpawnFromAnyGroup(spawner, edx, a2, a3);
        }
        return shSpawnFromGroup.fastcall<int32_t>(spawner, edx, a2, a3);
    }

    bool IsCharlieMap(uint8_t* level)
    {
        // ULevel +5Ch: URL map
        auto& map = *reinterpret_cast<FString*>(level + 0x5C);
        if (map.count <= 1 || !map.data)
            return true;
        std::string_view mapName(map.data);
        for (std::string_view name : { "D_Amman", "D_Bratislava", "D_Kigali", "D_Sanaa" })
            if (std::search(mapName.begin(), mapName.end(), name.begin(), name.end(), [](char a, char b) { return ::tolower(a) == ::tolower(b); }) != mapName.end())
                return true;
        return false;
    }

    // the object's class is at +24h
    void(__cdecl* HunterConstructor)(void*) = nullptr;
    void(__cdecl* ExtractionConstructor)(void*) = nullptr;

    // A Charlie spawner for a map that has no co-op spawner (Grim's maps), made when the first wave starts and handed out as the
    // black box's spawner (AEchelonLevelInfo +12F0h: FBlackBoxInfo { id, spawner })
    void** pAttractionPointClass = nullptr;
    void** pAIPawnClass = nullptr;
    uint8_t* createdSpawner = nullptr;
    uint8_t* createdSpawnerLevelInfo = nullptr;
    int32_t createdSpawnerInfo[2]{};

    SafetyHookInline shGetBlackBoxInfo{};
    int32_t* __fastcall GetBlackBoxInfo(uint8_t* levelInfo, void* edx, int32_t blackBox)
    {
        auto info = shGetBlackBoxInfo.thiscall<int32_t*>(levelInfo, blackBox);
        if (createdSpawner && levelInfo == createdSpawnerLevelInfo && (!info || !info[1]))
        {
            createdSpawnerInfo[0] = blackBox;
            createdSpawnerInfo[1] = reinterpret_cast<int32_t>(createdSpawner);
            return createdSpawnerInfo;
        }
        return info;
    }

    // AEExtractionMatchManager::PreResetCheckpoint was called (dying), until the next wave
    bool resettingCheckpoint = false;

    void CreateSpawner(uint8_t* matchManager)
    {
        resettingCheckpoint = false;
        auto levelInfo = *reinterpret_cast<uint8_t**>(matchManager + 0x318);
        auto level = *reinterpret_cast<uint8_t**>(matchManager + 0x148);
        if (!levelInfo || !level || !*pExtractionSpawnerClass || IsCharlieMap(level))
            return;
        if (createdSpawner && createdSpawnerLevelInfo == levelInfo)
            return;

        auto& list = *reinterpret_cast<FString*>(levelInfo + 0x12F0);
        auto entries = reinterpret_cast<const int32_t*>(list.data);
        for (int32_t i = 0; i < list.count; i++)
            if (entries[i * 2 + 1])
                return; // the map has its own spawner

        // ULevel::SpawnActor(class, name, location, rotation, template, bNoCollisionFail, ...)
        using SpawnActorFn = uint8_t*(__thiscall*)(uint8_t*, void*, uint32_t, float, float, float, int32_t, int32_t, int32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
        auto SpawnActor = reinterpret_cast<SpawnActorFn>((*reinterpret_cast<void***>(level))[0x98 / 4]);
        auto spawner = SpawnActor(level, *pExtractionSpawnerClass, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0);
        if (!spawner)
            return;
        *reinterpret_cast<uint32_t*>(spawner + 0x330) |= 1; // enabled
        createdSpawner = spawner;
        createdSpawnerLevelInfo = levelInfo;
    }

    // a random attraction point (AI position) away from the players
    bool SpawnAtAttractionPoint(uint8_t* spawner, uint32_t* spawningInfo, int32_t initial)
    {
        auto level = *reinterpret_cast<uint8_t**>(spawner + 0x148);
        auto game = *reinterpret_cast<uint8_t**>(spawner + 0x144);
        if (!level || !game || !spawningInfo || !*pAttractionPointClass)
            return false;

        std::vector<const float*> players;
        auto& controllers = *reinterpret_cast<FString*>(game + 0x36C);
        for (int32_t i = 0; i < controllers.count; i++)
        {
            auto controller = reinterpret_cast<uint8_t* const*>(controllers.data)[i];
            auto pawn = controller ? *reinterpret_cast<uint8_t**>(controller + 0x520) : nullptr;
            if (pawn)
                players.push_back(reinterpret_cast<const float*>(pawn + 0x9C));
        }

        std::vector<uint8_t*> nearPoints, farPoints;
        auto& actors = *reinterpret_cast<FString*>(level + 0x28);
        for (int32_t i = 0; i < actors.count; i++)
        {
            auto actor = reinterpret_cast<uint8_t* const*>(actors.data)[i];
            if (!actor || !IsA(actor, *pAttractionPointClass))
                continue;
            auto location = reinterpret_cast<const float*>(actor + 0x9C);
            float closest = FLT_MAX;
            for (auto p : players)
                closest = std::min(closest, std::hypot(location[0] - p[0], location[1] - p[1], location[2] - p[2]));
            if (closest > 2500.0f)
                farPoints.push_back(actor);
            else if (closest > 800.0f)
                nearPoints.push_back(actor);
        }

        auto& points = farPoints.empty() ? nearPoints : farPoints;
        if (points.empty())
            return false;

        // FSpawningInfo { bit 31: initial, attraction point, spawn group }
        spawningInfo[0] = (spawningInfo[0] & 0x7FFFFFFF) | (initial ? 0x80000000 : 0);
        spawningInfo[1] = reinterpret_cast<uint32_t>(points[GetRandomInt(0, int(points.size()) - 1)]);
        spawningInfo[2] = 0;
        return true;
    }

    void OnGameModeSet(int gameMode)
    {
        createdSpawner = nullptr;
        createdSpawnerLevelInfo = nullptr;
        resettingCheckpoint = false;
    }

    // AECoopExtractionSpawner::Destroy frees the wave config (the game's spawners only go with their level), a created spawner is destroyed
    // with the actors a checkpoint reset removes (dying on a co-op campaign map): the match's next wave read the freed config (crash).
    // There the config is kept (the spawner is made again when the next wave starts), when the level goes it's freed (it references
    // the level's actors, the garbage collection after the level crashed on them).
    bool DestroyingCreatedSpawner(uint8_t* spawner)
    {
        if (!spawner || spawner != createdSpawner)
            return false;
        createdSpawner = nullptr;
        createdSpawnerLevelInfo = nullptr;
        auto keepConfig = resettingCheckpoint;
        resettingCheckpoint = false;
        return keepConfig;
    }

    void __cdecl ClassConstructor(void* object)
    {
        if (object && *reinterpret_cast<void**>(static_cast<uint8_t*>(object) + 0x24) == *pExtractionSpawnerClass)
            return ExtractionConstructor(object);
        return HunterConstructor(object);
    }
}

// Charlie missions on the SMI for the maps of Kobin and Grim. They're added to SC6MissionData.xml when the game reads it, as copies of
// those missions in a category of their own (not counted with the Deniable Ops missions), and are purely cosmetic: not saved in the
// profile, not counted in the SMI stat bars or for mastery.
namespace CharlieMissions
{
    constexpr int32_t ContextIDBase = 1000; // contextID of a Charlie copy = 1000 + the original's contextID
    constexpr int32_t KestrelContextIDBase = 2000; // of a Kestrel mission = 2000 + the original's contextID

    bool bAddCharlieCopies = false; // [EXTRACTION] EnableKobinAndGrimMaps
    bool bAddCoopCampaignCopies = false; // [EXTRACTION] EnableCoopCampaignMaps
    bool bAddKestrelMissions = false; // [KESTREL] EnableKestrelDLC

    // The cut Kestrel DLC: 4 "Assassination" missions, 2 of Kobin (Hunter) and 2 of Grim (Ghost), on their maps
    struct KestrelMission { const char* source; const char* title; };
    constexpr KestrelMission KestrelMissions[] = {
        { "H02", "Kestrel: Fish Market" },
        { "H03", "Kestrel: Blood Diamond Mine" },
        { "G02", "Kestrel: Border Crossing" },
        { "G03", "Kestrel: Hackers' Den" },
    };

    struct FArchive
    {
        uintptr_t* vtable() { return *reinterpret_cast<uintptr_t**>(this); }
        void Release() { reinterpret_cast<void(__thiscall*)(FArchive*, int)>(vtable()[0])(this, 1); }
        void Serialize(void* data, int32_t size) { reinterpret_cast<void(__thiscall*)(FArchive*, void*, int32_t)>(vtable()[0x0C / 4])(this, data, size); }
        int32_t TotalSize() { return reinterpret_cast<int32_t(__thiscall*)(FArchive*)>(vtable()[0x48 / 4])(this); }
    };

    // An FArchive reading from memory, with the virtuals CFArchiveStream (the stream the XML parser reads) uses: the destructor (0),
    // Serialize (0Ch), Tell (44h), TotalSize (48h), Seek (50h) and IsError (64h). The game deletes the reader after parsing, this one is static.
    struct MemoryArchive
    {
        void** vtable;
        std::string data;
        size_t position;

        static void* __fastcall Destructor(MemoryArchive* archive, void*, int32_t) { return archive; }
        static void __fastcall Serialize(MemoryArchive* archive, void*, void* out, int32_t size)
        {
            auto count = std::min<size_t>(std::max(size, 0), archive->data.size() - std::min(archive->position, archive->data.size()));
            memcpy(out, archive->data.data() + archive->position, count);
            archive->position += count;
        }
        static int32_t __fastcall Tell(MemoryArchive* archive, void*) { return int32_t(archive->position); }
        static int32_t __fastcall TotalSize(MemoryArchive* archive, void*) { return int32_t(archive->data.size()); }
        static void __fastcall Seek(MemoryArchive* archive, void*, int32_t position) { archive->position = std::clamp<size_t>(position, 0, archive->data.size()); }
        static int32_t __fastcall IsError(MemoryArchive*, void*) { return 0; }
        static int32_t __fastcall Unused(MemoryArchive*, void*) { return 0; }

        MemoryArchive(std::string&& text) : data(std::move(text)), position(0)
        {
            static void* table[32];
            std::fill(std::begin(table), std::end(table), reinterpret_cast<void*>(&Unused));
            table[0x00 / 4] = reinterpret_cast<void*>(&Destructor);
            table[0x0C / 4] = reinterpret_cast<void*>(&Serialize);
            table[0x44 / 4] = reinterpret_cast<void*>(&Tell);
            table[0x48 / 4] = reinterpret_cast<void*>(&TotalSize);
            table[0x50 / 4] = reinterpret_cast<void*>(&Seek);
            table[0x64 / 4] = reinterpret_cast<void*>(&IsError);
            vtable = table;
        }
    };

    // the value of name="..." in a tag
    std::string Attribute(std::string_view tag, std::string_view name)
    {
        auto key = " " + std::string(name) + "=\"";
        auto start = tag.find(key);
        if (start == std::string_view::npos)
            return {};
        start += key.size();
        auto end = tag.find('"', start);
        return end == std::string_view::npos ? std::string() : std::string(tag.substr(start, end - start));
    }

    // the value of <string key="..." value="..." /> in a mission
    std::string StringItem(std::string_view mission, std::string_view key)
    {
        auto start = mission.find("<string key=\"" + std::string(key) + "\"");
        if (start == std::string_view::npos)
            return {};
        return Attribute(mission.substr(start, mission.find('>', start) - start), "value");
    }

    std::unordered_map<int32_t, uint32_t> copyMapAssets; // contextID of a copy -> NetOnlineMapId of its map

    // what a copy doesn't take from its original: its place in the progression (unlocks, locks, conditions) and its debrief sequence
    // (C04's plays the Paladin's scene of Kestrel brought aboard, which needs the campaign's state: black screen after it)
    bool IsOriginalOnly(const std::string& line)
    {
        return line.find("<unlocks") != std::string::npos || line.find("<locks") != std::string::npos || line.find("<condition") != std::string::npos ||
            line.find("key=\"DebriefSequence\"") != std::string::npos;
    }

    std::string AddMissions(const std::string& xml)
    {
        // <mission id="..." ...> ... </mission>
        std::vector<std::string_view> blocks;
        for (size_t start = xml.find("<mission "); start != std::string::npos; start = xml.find("<mission ", start + 1))
        {
            auto end = xml.find("</mission>", start);
            if (end == std::string::npos)
                break;
            blocks.push_back(std::string_view(xml).substr(start, end + 10 - start));
        }

        std::string_view charlie;
        for (auto block : blocks)
        {
            if (Attribute(block.substr(0, block.find('>')), "id") == "E01")
                charlie = block;
        }
        if (charlie.empty())
            return xml;

        std::string missions;
        for (auto block : blocks)
        {
            auto openTag = block.substr(0, block.find('>') + 1);
            auto id = Attribute(openTag, "id");
            // Kobin's (H), Grim's (G) and the co-op campaign's (C) missions
            if (id.size() != 3 || !std::isdigit(uint8_t(id[1])) || !std::isdigit(uint8_t(id[2])))
                continue;
            if (!((id[0] == 'H' || id[0] == 'G') ? bAddCharlieCopies : id[0] == 'C' && bAddCoopCampaignCopies))
                continue;

            auto contextID = ContextIDBase + std::atoi(Attribute(openTag, "contextID").c_str());
            missions += std::format("\t<mission id=\"FFC_{}\" name=\"{}\" itemType=\"5\" initialState=\"1\" contextID=\"{}\">", id, Attribute(openTag, "name"), contextID);
            copyMapAssets[contextID] = std::strtoul(StringItem(block, "NetOnlineMapId").c_str(), nullptr, 16);

            auto body = block.substr(openTag.size());
            for (size_t pos = 0; pos < body.size();)
            {
                auto next = body.find('\n', pos);
                auto line = std::string(body.substr(pos, next == std::string_view::npos ? std::string_view::npos : next - pos));
                pos = next == std::string_view::npos ? body.size() : next + 1;

                if (IsOriginalOnly(line))
                    continue;

                // next to the original on the map
                if (auto smi = line.find("<smi "); smi != std::string::npos)
                {
                    auto x = std::atof(Attribute(line, "locx").c_str()) + 0.012;
                    auto y = std::atof(Attribute(line, "locy").c_str()) + 0.012;
                    line = line.substr(0, smi) + std::format("<smi locx=\"{:.7f}\" locy=\"{:.7f}\" />", x, y);
                }

                // Charlie's briefing and sequences
                for (auto key : { "BriefingSequence", "AcceptSequence", "CancelSequence", "PostBriefingSequence", "MsnSound" })
                {
                    if (auto item = line.find(std::string("<string key=\"") + key + "\""); item != std::string::npos)
                        line = line.substr(0, item) + std::format("<string key=\"{}\" value=\"{}\" />", key, StringItem(charlie, key));
                }

                // the title
                if (auto translation = line.find("</Translation>"); translation != std::string::npos)
                    line.insert(translation, " - Charlie");

                missions += line + "\n";
            }
            if (!missions.ends_with("\n"))
                missions += "\n";
        }

        // the Kestrel missions, copies of the originals in their mode (Hunter, Ghost) on the other side of the original on the map
        for (auto& kestrel : KestrelMissions)
        {
            if (!bAddKestrelMissions)
                break;
            for (auto block : blocks)
            {
                auto openTag = block.substr(0, block.find('>') + 1);
                if (Attribute(openTag, "id") != kestrel.source)
                    continue;

                // the title is the name's LocID, LocID_FFK_<rest> is "KESTREL: " + the original's (KestrelMissions::Localize)
                auto contextID = KestrelContextIDBase + std::atoi(Attribute(openTag, "contextID").c_str());
                auto name = Attribute(openTag, "name");
                if (name.starts_with("LocID_"))
                    name.insert(6, "FFK_");
                missions += std::format("\t<mission id=\"FFK_{}\" name=\"{}\" itemType=\"{}\" initialState=\"1\" contextID=\"{}\">", kestrel.source,
                    name, Attribute(openTag, "itemType"), contextID);

                auto body = block.substr(openTag.size());
                for (size_t pos = 0; pos < body.size();)
                {
                    auto next = body.find('\n', pos);
                    auto line = std::string(body.substr(pos, next == std::string_view::npos ? std::string_view::npos : next - pos));
                    pos = next == std::string_view::npos ? body.size() : next + 1;

                    if (IsOriginalOnly(line))
                        continue;
                    if (auto smi = line.find("<smi "); smi != std::string::npos)
                    {
                        auto x = std::atof(Attribute(line, "locx").c_str()) - 0.012;
                        auto y = std::atof(Attribute(line, "locy").c_str()) + 0.012;
                        line = line.substr(0, smi) + std::format("<smi locx=\"{:.7f}\" locy=\"{:.7f}\" />", x, y);
                    }
                    if (auto translation = line.find("<Translation locale=\"en-US\">"); translation != std::string::npos)
                        line = line.substr(0, translation) + std::format("<Translation locale=\"en-US\">{}</Translation>", kestrel.title);
                    missions += line + "\n";
                }
                if (!missions.ends_with("\n"))
                    missions += "\n";
            }
        }

        auto root = xml.rfind("</root>");
        if (missions.empty() || root == std::string::npos)
            return xml;
        return xml.substr(0, root) + "  <category name=\"FusionFix\">\n" + missions + "  </category>\n" + xml.substr(root);
    }

    // SC6MissionSystem: TMap<FName, SC6Mission> at +4 (pairs +4, count +8, 236 bytes each: hash next, key, mission)
    uint8_t* missionSystem = nullptr;

    template<typename F>
    void ForEachMission(F&& f)
    {
        if (!missionSystem)
            return;
        auto pairs = *reinterpret_cast<uint8_t**>(missionSystem + 4);
        auto count = *reinterpret_cast<int32_t*>(missionSystem + 8);
        for (int32_t i = 0; i < count; i++)
        {
            if (*reinterpret_cast<int32_t*>(pairs + 236 * i) > -2)
                f(pairs + 236 * i + 8);
        }
    }

    // SC6Mission: +152 itemType, +164 contextID, +180 status, +205 mastered difficulties
    bool IsCopy(uint8_t* mission)
    {
        return mission && *reinterpret_cast<int32_t*>(mission + 164) >= ContextIDBase;
    }

    uint8_t* launchedMission = nullptr;

    // the Charlie copies of C01..C04 (contextID 13..16)
    bool IsCoopCampaignCopy(uint8_t* mission)
    {
        auto contextID = mission ? *reinterpret_cast<int32_t*>(mission + 164) : 0;
        return contextID >= ContextIDBase + 13 && contextID <= ContextIDBase + 16;
    }

    // AActor::IsRemovedInGameMode(gameMode): the co-op campaign maps' own enemies (placed AI pawns) are removed in their Charlie copies like
    // actors of another game mode, only the waves' enemies are there
    SafetyHookInline shIsRemovedInGameMode{};
    int32_t __fastcall IsRemovedInGameMode(uint8_t* actor, void* edx, uint8_t gameMode)
    {
        using namespace ExtractionOnOtherMaps;
        if (gameMode == EXTRACTION && *pAIPawnClass && IsCoopCampaignCopy(launchedMission) && IsA(actor, *pAIPawnClass))
            return 1;
        return shIsRemovedInGameMode.thiscall<int32_t>(actor, gameMode);
    }

    bool IsKestrelMission(uint8_t* mission)
    {
        return mission && *reinterpret_cast<int32_t*>(mission + 164) >= KestrelContextIDBase;
    }

    bool IsCopyOf(uint8_t* copy, uint8_t* mission)
    {
        return IsCopy(copy) && mission && !IsCopy(mission) && *reinterpret_cast<int32_t*>(copy + 164) % 1000 == *reinterpret_cast<int32_t*>(mission + 164);
    }

    // The starting wave can be picked on all waves (SC6Mission +184: the last completed extraction wave, +185: the selected starting wave), the
    // SMI offers it on completed missions (+180 status 3). The briefing and the completion are marked as seen (+188, +192), the SMI would show
    // the completed animation every time otherwise, and the icon as hovered (+196, a NEW label otherwise).
    void UnlockWaves(uint8_t* mission)
    {
        auto& status = *reinterpret_cast<int32_t*>(mission + 180);
        if (*reinterpret_cast<int32_t*>(mission + 152) == 5) // Charlie
        {
            mission[184] = std::max<uint8_t>(mission[184], 20);
            mission[185] = std::max<uint8_t>(mission[185], 1);
            status = std::max(status, 3);
        }
        else
            status = std::max(status, 1);
        *reinterpret_cast<int32_t*>(mission + 188) = 1;
        *reinterpret_cast<int32_t*>(mission + 192) = 1;
        *reinterpret_cast<int32_t*>(mission + 196) = 1;
    }

    // The map list of the lobby only has maps made for the mode (NetOnlineMapAsset +38h: game mode flags, Extraction 4); the map of a launched
    // copy is added for Extraction, so the lobby finds the map (its image, the starting waves). Assets: data manager +34h -> +5Ch count, +64h items.
    uint8_t* patchedMapAsset = nullptr;
    uint32_t patchedMapAssetModes = 0;

    void SetMapForExtraction(uint8_t* mission)
    {
        if (patchedMapAsset)
        {
            *reinterpret_cast<uint32_t*>(patchedMapAsset + 0x38) = patchedMapAssetModes;
            patchedMapAsset = nullptr;
        }

        auto it = IsCopy(mission) ? copyMapAssets.find(*reinterpret_cast<int32_t*>(mission + 164)) : copyMapAssets.end();
        if (it == copyMapAssets.end() || !NetOnlineManager)
            return;
        auto dataManager = *reinterpret_cast<uint8_t**>(NetOnlineManager + 8);
        auto maps = dataManager ? *reinterpret_cast<uint8_t**>(dataManager + 0x34) : nullptr;
        if (!maps)
            return;
        auto count = *reinterpret_cast<uint32_t*>(maps + 0x5C);
        auto assets = *reinterpret_cast<uint8_t***>(maps + 0x64);
        for (uint32_t i = 0; i < count; i++)
        {
            if (assets[i] && *reinterpret_cast<uint32_t*>(assets[i]) == it->second)
            {
                patchedMapAsset = assets[i];
                patchedMapAssetModes = *reinterpret_cast<uint32_t*>(patchedMapAsset + 0x38);
                *reinterpret_cast<uint32_t*>(patchedMapAsset + 0x38) |= 4;
                return;
            }
        }
    }

    // the lobby finds the mission by the map asset, which finds the original
    SafetyHookInline shGetMissionInfoFromAssetId{};
    uint8_t* __fastcall GetMissionInfoFromAssetId(uint8_t* system, void* edx, void* assetId)
    {
        auto mission = shGetMissionInfoFromAssetId.thiscall<uint8_t*>(system, assetId);
        if (IsCopyOf(launchedMission, mission))
        {
            UnlockWaves(launchedMission);
            return launchedMission;
        }
        return mission;
    }

    // the current mission is found by the map, which finds the original
    SafetyHookInline shGetMissionInfoFromMap{};
    uint8_t* __fastcall GetMissionInfoFromMap(uint8_t* system, void* edx, void* map)
    {
        auto mission = shGetMissionInfoFromMap.thiscall<uint8_t*>(system, map);
        return IsCopyOf(launchedMission, mission) ? launchedMission : mission;
    }

    SafetyHookInline shGetStaticValues{};
    int32_t __fastcall GetStaticValues(int32_t* screen, void* edx)
    {
        auto result = shGetStaticValues.thiscall<int32_t>(screen);
        ForEachMission([&](uint8_t* mission)
        {
            if (!IsCopy(mission))
                return;
            // totals and completed of the type (+152 itemType 1 Grim, 4 Kobin, 5 Charlie), and of co-op
            int32_t index = 0;
            switch (*reinterpret_cast<int32_t*>(mission + 152))
            {
            case 1: index = 217; break;
            case 4: index = 219; break;
            case 5: index = 223; break;
            default: return;
            }
            screen[index]--;
            screen[215]--;
            if (*reinterpret_cast<int32_t*>(mission + 180) >= 3)
            {
                screen[index + 1]--;
                screen[216]--;
            }
        });
        return result;
    }

    SafetyHookInline shGetNumMissionsMastered{};
    int32_t __fastcall GetNumMissionsMastered(void* system, void* edx, void* a2, void* a3, void* a4, void* a5, int32_t a6, int32_t a7)
    {
        std::vector<std::pair<uint8_t*, std::array<uint8_t, 3>>> saved;
        ForEachMission([&](uint8_t* mission)
        {
            if (!IsCopy(mission))
                return;
            saved.push_back({ mission, { mission[205], mission[206], mission[207] } });
            mission[205] = mission[206] = mission[207] = 0xFF;
        });
        auto result = shGetNumMissionsMastered.thiscall<int32_t>(system, a2, a3, a4, a5, a6, a7);
        for (auto& [mission, mastered] : saved)
            std::copy(mastered.begin(), mastered.end(), mission + 205);
        return result;
    }

    uintptr_t returnFromSerialize = 0; // a retn 4

    // Scoring: the copies use the score settings of their original (Score_Map.xml of the map, by mission id), not read again
    // (a linear archive streams each file once)
    bool IsCopyId(const char* id)
    {
        return id && (std::string_view(id).starts_with("FFC_") || std::string_view(id).starts_with("FFK_"));
    }

    struct TString { const char* data; int32_t count; int32_t max; };

    SafetyHookInline shLoadMapFromXml{};
    int32_t __fastcall LoadMapFromXml(void* scoring, void* edx, TString* id, TString* map)
    {
        if (id && id->count > 0 && IsCopyId(id->data))
            return 1;
        return shLoadMapFromXml.thiscall<int32_t>(scoring, id, map);
    }

    SafetyHookInline shGetMapScoringInfoIndex{};
    int32_t __fastcall GetMapScoringInfoIndex(void* scoring, void* edx, const char* id)
    {
        return shGetMapScoringInfoIndex.thiscall<int32_t>(scoring, IsCopyId(id) ? id + 4 : id);
    }
}

// The Kestrel missions ("Assassination"): Kobin's and Grim's maps with their HVT (config\HighValueTargets.xml) as the target, killing it
// completes the mission. Player 2 is Kestrel instead of Briggs, the engine still has his co-op preset (EPresetType 26h, his goggles).
namespace KestrelMissions
{
    bool IsActive()
    {
        using namespace CharlieMissions;
        return IsKestrelMission(launchedMission) && (CurrentGameMode == eGameMode::HUNTER || CurrentGameMode == eGameMode::GHOST);
    }

    // AECooperativeMatchManager (the match manager global if its EndMission, virtual 5F8h, is the co-op one)
    void* EndMission = nullptr;

    int32_t HVTSkeletalMesh = 0;
    int32_t HVTStaticMesh = 0;

    bool IsHVT(uint8_t* pawn)
    {
        return (*reinterpret_cast<uint32_t*>(pawn + 0x5C) & 0x4000000) &&
            (*reinterpret_cast<void**>(pawn + HVTSkeletalMesh) || *reinterpret_cast<void**>(pawn + HVTStaticMesh));
    }

    void CompleteMission()
    {
        uint8_t* manager = MatchManager;
        if (!manager || (*reinterpret_cast<void***>(manager))[0x5F8 / 4] != EndMission)
            return;
        // EndMission(ECoopMissionEndReason Success, instigator, instant end), what a map's CoopEndMission does
        reinterpret_cast<void(__thiscall*)(uint8_t*, int32_t, void*, int32_t)>(EndMission)(manager, 1, nullptr, 0);
    }

    // Localize(section, key, package, ...): the mission intro of a Kestrel mission has the cut mode's title, LocID_C_HUD_Intro_Assassination
    // ("KESTREL MISSION"), its descriptions only say "Deprecated - Assassination"
    SafetyHookInline shLocalize{};
    const wchar_t* __cdecl Localize(const wchar_t* section, const wchar_t* key, const char* package, const char* language, int32_t optional, void* config)
    {
        // a Kestrel mission's title (CharlieMissions::AddMissions; the SMI's title of a co-op mission is its name key in [COOP_Mission_Locations])
        if (key && wcsncmp(key, L"LocID_FFK_", 10) == 0)
        {
            static std::wstring titles[16];
            static size_t next = 0;
            auto original = L"LocID_" + std::wstring(key + 10);
            auto& title = titles[next++ % std::size(titles)];
            title = L"KESTREL: " + std::wstring(shLocalize.ccall<const wchar_t*>(section, original.c_str(), package, language, optional, config));
            return title.c_str();
        }
        if (key && IsActive())
        {
            if (wcscmp(key, L"LocID_C_HUD_Intro_Hunter") == 0 || wcscmp(key, L"LocID_C_HUD_Intro_Ghost") == 0)
                return shLocalize.ccall<const wchar_t*>(section, L"LocID_C_HUD_Intro_Assassination", package, language, optional, config);
            if (wcscmp(key, L"LocID_C_HUD_Intro_Hunter_Desc") == 0)
                return L"ELIMINATE THE HIGH VALUE TARGET (HVT)\nBONUS: STAY UNDETECTED\nTO AVOID REINFORCEMENTS";
            if (wcscmp(key, L"LocID_C_HUD_Intro_Ghost_Desc") == 0)
                return L"ELIMINATE THE HIGH VALUE TARGET (HVT)\nBONUS: STAY UNDETECTED";
        }
        return shLocalize.ccall<const wchar_t*>(section, key, package, language, optional, config);
    }

    // CHighValueTargetManager (+4: the map's SHighValueTargetDefinition, +0: captured before, saved in the profile, the target isn't
    // set up again then)
    SafetyHookInline shIsCurrentHVTTarget{};
    bool __fastcall IsCurrentHVTTarget(uint8_t* manager, void* edx, void* pawn)
    {
        auto definition = IsActive() ? *reinterpret_cast<uint8_t**>(manager + 4) : nullptr;
        if (!definition || !definition[0])
            return shIsCurrentHVTTarget.thiscall<bool>(manager, pawn);
        definition[0] = 0;
        auto result = shIsCurrentHVTTarget.thiscall<bool>(manager, pawn);
        definition[0] = 1;
        return result;
    }
}

namespace UI
{
    SafetyHookInline shGetIsDifficultyLevelPerfectionist{};
    bool GetIsDifficultyLevelPerfectionist()
    {
        return shGetIsDifficultyLevelPerfectionist.ccall<bool>();
    }

    bool GetIsDifficultyLevelPerfectionistHook()
    {
        return false;
    }
}

namespace FThermalSonarVisionComponent
{
    SafetyHookInline shSetCurrentActiveSonarWaveRange{};
    void __fastcall SetCurrentActiveSonarWaveRange(void* _this, void* edx, float range)
    {
        if (UI::GetIsDifficultyLevelPerfectionist())
            range /= 1.5f;
        return shSetCurrentActiveSonarWaveRange.fastcall(_this, edx, range);
    }
}

// In co-op, an enemy that loses its target (UB_*_Combat::STOP_ATTACK) gives the other player to every enemy in combat with the same target
// (AEAIManager +404h: pawns, +408h: count). Enemies that leave combat are removed from that list, and removing the last one frees it.
// The soldiers' loop reads the count again each time; the drone, dog, machine gunner, sniper, tech and Sadiq loops keep the count from before,
// so they crash if the list is emptied meanwhile. They now read the current count too.
namespace CombatTargetChange
{
    template<int32_t CountOffset>
    void UpdateCount(SafetyHookContext& regs)
    {
        const auto controller = *reinterpret_cast<uint8_t**>(regs.esi + 0xA0);
        const auto manager = *reinterpret_cast<uint8_t**>(controller + 0x584);
        *reinterpret_cast<int32_t*>(regs.ebp - CountOffset) = *reinterpret_cast<int32_t*>(manager + 0x408);
    }

    void Init()
    {
        // the loops' cmp ebx, [count]
        static std::vector<SafetyHookMid> hooks;
        hook::pattern("8B 82 04 04 00 00 8B 0C 98 8B B9 10 09 00 00 8B 8F D0 09 00 00 E8 ? ? ? ? 3B 45 EC 75 0F 8B 55 E8 8B 8F D0 09 00 00 52 E8 ? ? ? ? 43 3B 5D F0 7C C0").count(5).for_each_result([](hook::pattern_match match)
        {
            hooks.push_back(safetyhook::create_mid(match.get<void>(47), UpdateCount<0x10>));
        });

        // Sadiq
        auto pattern = hook::pattern("8B 88 04 04 00 00 8B 14 99 8B BA 10 09 00 00 8B 8F D0 09 00 00 E8 ? ? ? ? 3B 45 FC 75 0F 8B 45 F8 8B 8F D0 09 00 00 50 E8 ? ? ? ? 43 3B 5D F4 7C C0");
        hooks.push_back(safetyhook::create_mid(pattern.get_first(47), UpdateCount<0xC>));
    }
}

export void InitMissions()
{
    auto& settings = FixSettings();
    auto bDisableNightVisionFlash = settings.Int("MAIN.DisableNightVisionFlash") != 0;
    auto bDisablePerfectionistChecks = settings.Int("MAIN.DisablePerfectionistChecks") != 0;
    auto nDefaultMissionFilter = std::clamp(settings.Int("MAIN.DefaultMissionFilter"), 0, 3);
    auto bSMIMapDisableStartupAnimation = settings.Int("MAIN.SMIMapDisableStartupAnimation") != 0;

    sExtractionWaveConfigs = settings.Get("EXTRACTION.ExtractionWaveConfigs");
    nExtractionWaveEnemyMultiplier = std::clamp(settings.Int("EXTRACTION.ExtractionWaveEnemyMultiplier"), 1, 9999);
    nExtractionWaveEnemyRandomRangeMin = std::clamp(settings.Int("EXTRACTION.ExtractionWaveEnemyRandomRangeMin"), 0, 9999);
    nExtractionWaveEnemyRandomRangeMax = std::clamp(settings.Int("EXTRACTION.ExtractionWaveEnemyRandomRangeMax"), 1, 9999);
    auto bEnableKobinAndGrimMaps = settings.Int("EXTRACTION.EnableKobinAndGrimMaps") != 0;
    auto bEnableCoopCampaignMaps = settings.Int("EXTRACTION.EnableCoopCampaignMaps") != 0;
    // Charlie on maps of other modes
    auto bCharlieOnOtherMaps = bEnableKobinAndGrimMaps || bEnableCoopCampaignMaps;
    auto bEnableKestrelDLC = settings.Int("KESTREL.EnableKestrelDLC") != 0;

    static auto sHUNTERReinforcementsNumber = settings.Get("HUNTER.ReinforcementsNumber");
    static auto nHUNTERReinforcementsEnemyMultiplier = std::clamp(settings.Int("HUNTER.ReinforcementsEnemyMultiplier"), 1, 9999);
    static auto nHUNTERReinforcementsEnemyRandomRangeMin = std::clamp(settings.Int("HUNTER.ReinforcementsEnemyRandomRangeMin"), 1, 9999);
    static auto nHUNTERReinforcementsEnemyRandomRangeMax = std::clamp(settings.Int("HUNTER.ReinforcementsEnemyRandomRangeMax"), 1, 9999);

    static auto bGHOSTDisableMissionFailOnDetection = settings.Int("GHOST.DisableMissionFailOnDetection") != 0;

    static auto bCOOPDisableMissionFailOnDetection = settings.Int("COOP.DisableMissionFailOnDetection") != 0;
    static auto sCOOPReinforcementsNumber = settings.Get("COOP.ReinforcementsNumber");
    static auto nCOOPReinforcementsEnemyMultiplier = std::clamp(settings.Int("COOP.ReinforcementsEnemyMultiplier"), 1, 9999);
    static auto nCOOPReinforcementsEnemyRandomRangeMin = std::clamp(settings.Int("COOP.ReinforcementsEnemyRandomRangeMin"), 1, 9999);
    static auto nCOOPReinforcementsEnemyRandomRangeMax = std::clamp(settings.Int("COOP.ReinforcementsEnemyRandomRangeMax"), 1, 9999);

    static auto bCAMPAIGNDisableMissionFailOnDetection = settings.Int("CAMPAIGN.DisableMissionFailOnDetection") != 0;
    auto bEnableRunDuringForcedWalk = settings.Int("CAMPAIGN.EnableRunDuringForcedWalk") != 0;

    CombatTargetChange::Init();

    // GameMode
    auto pattern = hook::pattern("55 8B EC 83 3D ? ? ? ? ? 75 55");
    shLead_SetCurrentGameMode = safetyhook::create_inline(pattern.get_first(), Lead_SetCurrentGameMode);

    // Disable perfectionist checks
    pattern = hook::pattern("53 32 DB E8 ? ? ? ? 85 C0 74 29");
    UI::shGetIsDifficultyLevelPerfectionist = safetyhook::create_inline(pattern.get_first(), bDisablePerfectionistChecks ? UI::GetIsDifficultyLevelPerfectionistHook : UI::GetIsDifficultyLevelPerfectionist);

    pattern = hook::pattern("E8 ? ? ? ? F3 0F 10 46 ? 51 8B CE");
    FThermalSonarVisionComponent::shSetCurrentActiveSonarWaveRange = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), FThermalSonarVisionComponent::SetCurrentActiveSonarWaveRange);

    {
        pattern = hook::pattern("E8 ? ? ? ? 83 C4 04 89 45 E4 85 C0 0F 84"); // quantity in ExtractionWaveConfigXMLParser::LoadSubWaves
        ExtractionSubWaveEnemy::hbappAtoi.fun = injector::MakeCALL(pattern.get_first(0), ExtractionSubWaveEnemy::appAtoi).get();

        pattern = hook::pattern("E8 ? ? ? ? 83 C4 0C 85 C0 75 0C 8B 45 E8"); // ExtractionWaveConfigXMLParser::LoadSubWaves
        static auto KillCountSoftlockFix = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
        {
            auto type = std::string_view((const char*)regs.esi);
            int value = regs.edi;
            if (type == "Kills")
            {
                if (ExtractionSubWaveEnemy::curWaveEnemyCount < value)
                {
                    value = ExtractionSubWaveEnemy::curWaveEnemyCount;
                    regs.edi = value;
                    regs.eax = value;
                }

                ExtractionSubWaveEnemy::curStartConditionType = value;
                ExtractionSubWaveEnemy::curWaveEnemyCount = 0;
            }
            else
            {
                ExtractionSubWaveEnemy::curStartConditionType = 0;
                ExtractionSubWaveEnemy::curWaveEnemyCount = 0;
            }
        });
    }

    if (bCharlieOnOtherMaps)
    {
        // UClass storage of the spawner classes, InitializePrivateStaticClass: push size, push &class (the name is pushed before)
        for (auto [size, out, className] : { std::tuple{ "68 18 05 00 00 68 ? ? ? ? E8", &ExtractionOnOtherMaps::pHunterSpawnerClass, "AECoopHunterSpawner" },
                                             std::tuple{ "68 48 05 00 00 68 ? ? ? ? E8", &ExtractionOnOtherMaps::pExtractionSpawnerClass, "AECoopExtractionSpawner" },
                                             std::tuple{ "68 38 04 00 00 68 ? ? ? ? E8", &ExtractionOnOtherMaps::pAttractionPointClass, "AEAIAttractionPoint" },
                                             std::tuple{ "68 38 0D 00 00 68 ? ? ? ? E8", &ExtractionOnOtherMaps::pAIPawnClass, "AEAIPawn" } })
        {
            uintptr_t found = 0;
            hook::pattern(std::string("68 ? ? ? ? ") + size).for_each_result([&found, className](hook::pattern_match match)
            {
                auto name = *match.get<const char*>(1);
                if (strcmp(name, className) == 0)
                    found = reinterpret_cast<uintptr_t>(match.get<void>(5));
            });
            *out = *reinterpret_cast<void***>(found + 6); // a missing class crashes here
        }

        // UObject::StaticAllocateObject(class, ...), before it reads the class
        pattern = hook::pattern("8B 7D 08 85 FF 75 ? 8B 45 10 8B C8 C1 E9 13 51 8B 0D");
        static auto AllocateObject = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto& objectClass = *reinterpret_cast<void**>(regs.ebp + 8);
            if (CurrentGameMode == EXTRACTION && objectClass && objectClass == *ExtractionOnOtherMaps::pHunterSpawnerClass)
            {
                // the caller then runs the constructor of the class it asked for (UClass +140h), redirected by the object's class
                using namespace ExtractionOnOtherMaps;
                auto& constructor = *reinterpret_cast<void(__cdecl**)(void*)>(static_cast<uint8_t*>(objectClass) + 0x140);
                if (constructor != ClassConstructor)
                {
                    HunterConstructor = constructor;
                    ExtractionConstructor = *reinterpret_cast<void(__cdecl**)(void*)>(static_cast<uint8_t*>(*pExtractionSpawnerClass) + 0x140);
                    constructor = ClassConstructor;
                }
                objectClass = *pExtractionSpawnerClass;
            }
        });

        pattern = hook::pattern("55 8B EC 83 EC 08 57 8B F9 8B 87 20 05 00 00 83 78 14 00 74 05 8B 40 10 EB 05 B8 ? ? ? ? 50 E8 ? ? ? ? 83 C4 04 85 C0 7F 16 8B 45 0C 8B 4D 08 50 51 8B CF E8");
        ExtractionOnOtherMaps::SpawnFromAnyGroup = reinterpret_cast<decltype(ExtractionOnOtherMaps::SpawnFromAnyGroup)>(injector::GetBranchDestination(pattern.get_first(0x36)).as_int());
        ExtractionOnOtherMaps::shSpawnFromGroup = safetyhook::create_inline(pattern.get_first(), ExtractionOnOtherMaps::SpawnFromGroup);

        // AEchelonLevelInfo::GetBlackBoxInfo
        pattern = hook::pattern("55 8B EC 8B 91 F4 12 00 00 56 33 C0 57 85 D2 7E ? 8B B1 F0 12 00 00 8B 7D 08 8B CE");
        ExtractionOnOtherMaps::shGetBlackBoxInfo = safetyhook::create_inline(pattern.get_first(), ExtractionOnOtherMaps::GetBlackBoxInfo);

        // AEExtractionMatchManager::StartWave
        pattern = hook::pattern("8B F1 80 BE A8 04 00 00 04 0F 84 ? ? ? ? E8 ? ? ? ? 0F 57 C0");
        static auto StartWave = safetyhook::create_mid(pattern.get_first(2), [](SafetyHookContext& regs)
        {
            if (CurrentGameMode == EXTRACTION)
                ExtractionOnOtherMaps::CreateSpawner(reinterpret_cast<uint8_t*>(regs.esi));
        });

        // UESEQJobCoopObjectiveAddLocator::Start: the other mode's objective markers (Grim's A, B, C) are not added, as if there was no
        // co-op match manager
        pattern = hook::pattern("8B F1 E8 ? ? ? ? 8B F8 85 FF 0F 84 ? ? ? ? 8B 46 58 6A 00 6A 01");
        static auto CoopObjectiveAddLocator = safetyhook::create_mid(pattern.get_first(7), [](SafetyHookContext& regs)
        {
            auto level = regs.eax ? *reinterpret_cast<uint8_t**>(regs.eax + 0x148) : nullptr;
            if (CurrentGameMode == EXTRACTION && level && !ExtractionOnOtherMaps::IsCharlieMap(level))
                regs.eax = 0;
        });
    }

    {
        // AECoopHunterSpawner
        pattern = hook::pattern("85 5E 08 75 29 8B 06 8B 50 0C 6A 04 8D 8F ? ? ? ? 51 8B CE FF D2 85 5E 08 75 12 8B 06 8B 50 0C 6A 04 8D 8F ? ? ? ? 51 8B CE FF D2 F6 46 08 02");
        static auto FCheckpointPackReaderHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (CurrentGameMode == HUNTER)
            {
                if (iequals(sHUNTERReinforcementsNumber, "Random"))
                    *(uint32_t*)(regs.edi + 0x370) = GetRandomInt(nHUNTERReinforcementsEnemyRandomRangeMin, nHUNTERReinforcementsEnemyRandomRangeMax);
            }
            else if (CurrentGameMode == COOP)
            {
                if (iequals(sCOOPReinforcementsNumber, "Random"))
                    *(uint32_t*)(regs.edi + 0x370) = GetRandomInt(nCOOPReinforcementsEnemyRandomRangeMin, nCOOPReinforcementsEnemyRandomRangeMax);
            }
        });

        pattern = hook::pattern("8B 16 8B 82 ? ? ? ? 8B CE FF D0 8B 16 8B 82 ? ? ? ? 8B CE FF D0 C6 86");
        static auto AECoopHunterSpawnerHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (CurrentGameMode == HUNTER)
            {
                if (iequals(sHUNTERReinforcementsNumber, "Random"))
                    *(uint32_t*)(regs.esi + 0x370) = GetRandomInt(nHUNTERReinforcementsEnemyRandomRangeMin, nHUNTERReinforcementsEnemyRandomRangeMax);
                else
                    *(uint32_t*)(regs.esi + 0x370) *= nHUNTERReinforcementsEnemyMultiplier;
            }
            else if (CurrentGameMode == COOP)
            {
                if (iequals(sCOOPReinforcementsNumber, "Random"))
                    *(uint32_t*)(regs.esi + 0x370) = GetRandomInt(nCOOPReinforcementsEnemyRandomRangeMin, nCOOPReinforcementsEnemyRandomRangeMax);
                else
                    *(uint32_t*)(regs.esi + 0x370) *= nCOOPReinforcementsEnemyMultiplier;
            }
        });
    }

    {
        static auto IsFailOnDetectionDisabled = []()
        {
            return (bGHOSTDisableMissionFailOnDetection && CurrentGameMode == GHOST) ||
                   (bCOOPDisableMissionFailOnDetection && CurrentGameMode == COOP) ||
                   (bCAMPAIGNDisableMissionFailOnDetection && CurrentGameMode == CAMPAIGN);
        };

        pattern = hook::pattern("F6 86 ? ? ? ? ? 0F 84 ? ? ? ? 8B 96 ? ? ? ? 52");
        static auto loc_F1D09C = (uintptr_t)pattern.get_first(0);

        pattern = hook::pattern("0F 86 ? ? ? ? 0F B6 8E");
        struct AECooperativeMatchManager__TickSpecial
        {
            void operator()(injector::reg_pack& regs)
            {
                if (IsFailOnDetectionDisabled())
                    *(uintptr_t*)(regs.esp - 4) = loc_F1D09C;
            }
        }; injector::MakeInline<AECooperativeMatchManager__TickSpecial>(pattern.get_first(0), pattern.get_first(6));

        // UCrashOnGroundState::UpdateGroundIdle: where detection fails the mission (match manager +3D4h, 20h) a downed player can't be
        // revived and dies at once. Without that fail the teammate can revive them, as in the other co-op missions.
        pattern = hook::pattern("C1 E9 05 F6 C1 01 74 ? 8B 46 48 09 ? 48 09 00 00");
        static auto UpdateGroundIdle = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (IsFailOnDetectionDisabled())
                regs.ecx &= ~0x20;
        });
    }

    if (!sExtractionWaveConfigs.empty() && !iequals(sExtractionWaveConfigs, "Default"))
    {
        std::error_code ec;
        std::string prefix = GetOverloadedFilePathA ? "..\\..\\" : ".\\update\\";
        std::filesystem::path xmlPathDefault = prefix + std::string("Data\\ExtractionWaveConfigs\\") + sExtractionWaveConfigs + "\\DefaultWaveConfig.xml";
        std::filesystem::path xmlPath = prefix + std::string("Data\\ExtractionWaveConfigs\\") + sExtractionWaveConfigs + "\\%s.xml";
        auto p = GetExeModulePath() / std::filesystem::path(xmlPath).remove_filename();

        if (std::filesystem::exists(p / "D_Amman.xml", ec) && std::filesystem::exists(p / "D_Bratislava.xml", ec) && std::filesystem::exists(p / "D_Kigali.xml", ec) && std::filesystem::exists(p / "D_Sanaa.xml", ec))
        {
            static std::string s = xmlPath.string();
            auto pattern = find_pattern("68 ? ? ? ? E8 ? ? ? ? 83 C4 08 50 8D 4D D8 E8 ? ? ? ? BB");
            injector::WriteMemory(pattern.get_first(1), s.data(), true);
        }

        if (std::filesystem::exists(GetExeModulePath() / xmlPathDefault, ec))
        {
            static std::string s = xmlPathDefault.string();
            auto pattern = find_pattern("68 ? ? ? ? E8 ? ? ? ? 8B F0 83 C4 08 39 75 D8 74 3D 80 3E 00 74 0C 56 E8 ? ? ? ? 83 C4 04 40 EB 02 33 C0 89 45 DC 39 45 E0 7D 10 6A 01 8D 4D D8 89 45 E0 E8 ? ? ? ? 8B 45 DC 85 C0");
            injector::WriteMemory(pattern.get_first(1), s.data(), true);
        }
    }

    // Charlie missions on the other co-op maps, the Kestrel missions
    if (bCharlieOnOtherMaps || bEnableKestrelDLC)
    {
        using namespace CharlieMissions;
        bAddCharlieCopies = bEnableKobinAndGrimMaps;
        bAddCoopCampaignCopies = bEnableCoopCampaignMaps;
        bAddKestrelMissions = bEnableKestrelDLC;

        // SC6MissionSystem::LoadFromXML, after GFileManager->CreateFileReader("..\..\Data\Config\SC6MissionData.xml", 0, GError, 0)
        auto pattern = hook::pattern("8B 15 ? ? ? ? 8B 0D ? ? ? ? 8B 01 8B 40 10 57 52 57 68 ? ? ? ? FF D0 57 57 6A 21");
        static auto LoadFromXML = safetyhook::create_mid(pattern.get_first(0x1B), [](SafetyHookContext& regs)
        {
            missionSystem = *reinterpret_cast<uint8_t**>(regs.ebp - 0x10);

            auto reader = reinterpret_cast<FArchive*>(regs.eax);
            if (!reader)
                return;
            std::string xml(std::max(reader->TotalSize(), 0), '\0');
            reader->Serialize(xml.data(), int32_t(xml.size()));
            reader->Release();

            // read from memory instead
            static MemoryArchive merged(AddMissions(xml));
            regs.eax = reinterpret_cast<uintptr_t>(&merged);
        });

        // UI::SetupCreationsParams(mission, ...): the mission launched from the SMI
        pattern = hook::pattern("8B 81 98 00 00 00 48 83 F8 04 77 ? FF 24 85");
        static auto SetupCreationsParams = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            launchedMission = reinterpret_cast<uint8_t*>(regs.ecx);
            if (IsCopy(launchedMission))
                UnlockWaves(launchedMission);
            SetMapForExtraction(launchedMission);
        });

        // UI::SMI::ShowSamMakesTheCall: the starting wave of the selected Charlie mission
        pattern = hook::pattern("83 B8 98 00 00 00 05 75 ? 83 B8 B4 00 00 00 03");
        static auto SamMakesTheCall = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (IsCopy(reinterpret_cast<uint8_t*>(regs.eax)))
                UnlockWaves(reinterpret_cast<uint8_t*>(regs.eax));
        });

        // NetOnlineHelpers::GetMapId: the online manager
        pattern = hook::pattern("A1 ? ? ? ? 8B 40 08 83 C0 34 0F 84 ? ? ? ? 8B 38 89 7D ? 85 FF");
        NetOnlineManager.SetAddress(*pattern.get_first<uint8_t**>(1));

        // SC6MissionSystem::GetMissionInfoFromAssetId
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 83 EC 14 53 56 57 A1 ? ? ? ? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8D 79 04 33 F6 89 75 E8 8B 47 04 33 D2 89 7D E0");
        shGetMissionInfoFromAssetId = safetyhook::create_inline(pattern.get_first(), GetMissionInfoFromAssetId);

        pattern = hook::pattern("55 8B EC 6A ? 68 ? ? ? ? 64 A1 ? ? ? ? 50 83 EC 44 53 56 57 A1 ? ? ? ? 33 C5 50 8D 45 F4 64 A3 ? ? ? ? 89 4D F0 68");
        shGetMissionInfoFromMap = safetyhook::create_inline(pattern.get_first(), GetMissionInfoFromMap);

        // UI::SMIHubScreens::GetStaticValues
        pattern = hook::pattern("55 8B EC 6A ? 68 ? ? ? ? 64 A1 ? ? ? ? 50 83 EC 10 53 56 57 A1 ? ? ? ? 33 C5 50 8D 45 F4 64 A3 ? ? ? ? 8B F1 33 FF 89 7D E8");
        shGetStaticValues = safetyhook::create_inline(pattern.get_first(), GetStaticValues);

        // SC6MissionSystem::GetNumMissionsMastered
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 83 EC 10 53 56 57 A1 ? ? ? ? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8B 5D 08 8B 55 0C 8B 75 14 33 C0 89 03 89 02 8B 55 10 89 02");
        shGetNumMissionsMastered = safetyhook::create_inline(pattern.get_first(), GetNumMissionsMastered);

        // UI::BehaviorImageField::SetImage(text, width, height): the images of a mission are named by its id, a copy uses the original's
        pattern = hook::pattern("8B F9 68 ? ? ? ? 8D 4D DC E8 ? ? ? ? 33 DB 89 5D FC 68 ? ? ? ? 8D 4D E8 E8 ? ? ? ? C6 45 FC 01 8B 45 0C 83 F8 FF 74"); // DX11
        if (pattern.empty()) // DX9
            pattern = hook::pattern("8B 5D 0C 8B F1 8B FA 68 ? ? ? ? 8D 4D DC E8 ? ? ? ? C7 45 FC 00 00 00 00 68 ? ? ? ? 8D 4D E8 E8 ? ? ? ? C6 45 FC 01 83 FE FF 74");
        static auto SetImage = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto& text = *reinterpret_cast<const char**>(regs.ebp + 8);
            if (!text || !strstr(text, "img://") || (!strstr(text, "FFC_") && !strstr(text, "FFK_")))
                return;
            static std::string image;
            image = text;
            for (auto prefix : { "FFC_", "FFK_" })
                for (auto pos = image.find(prefix); pos != std::string::npos; pos = image.find(prefix, pos))
                    image.erase(pos, 4);
            text = image.c_str();
        });

        // CScoringSystem::LoadMapFromXml(mission id, map)
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 B8 C0 12 00 00 E8");
        shLoadMapFromXml = safetyhook::create_inline(pattern.get_first(), LoadMapFromXml);

        // CScoringSystem::GetMapScoringInfoIndex(mission id)
        pattern = hook::pattern("55 8B EC 53 56 8B F1 33 DB 57 39 9E D4 00 00 00 7E ? 33 FF");
        shGetMapScoringInfoIndex = safetyhook::create_inline(pattern.get_first(), GetMapScoringInfoIndex);

        // UESEQJobCoopSyncPoint::Update: the co-op campaign maps' sequences wait for the players at sync points, the network state only
        // advances in the co-op campaign mode (in Extraction the job gives up after 60 s): after the intro cutscene the screen stayed
        // black. In their Charlie copies (contextID 1000 + C01..C04's 13..16) it finishes right away.
        pattern = hook::pattern("8B F1 83 3D ? ? ? ? 00 75 1C 8B 06 8B 90 88 00 00 00 FF D2 8B 4D F4 64 89 0D 00 00 00 00 59 5E 8B E5 5D C2 08 00");
        if (bAddCoopCampaignCopies)
        {
            static uintptr_t finishSyncPoint = reinterpret_cast<uintptr_t>(pattern.get_first(11));
            static auto SyncPoint = safetyhook::create_mid(pattern.get_first(2), [](SafetyHookContext& regs)
            {
                if (CurrentGameMode == EXTRACTION && IsCoopCampaignCopy(launchedMission))
                    regs.eip = finishSyncPoint;
            });
        }

        // UESEQJobCoopActivateCoOpsObjective::Start: the co-op campaign's objective markers (where to go) aren't used in their Charlie copies
        // (push 0, call ECoOpsObjective::Activate skipped)
        pattern = hook::pattern("56 8B F1 8B 4E 38 85 C9 74 0F 6A 00 E8 ? ? ? ? 8B CE 5E E9");
        if (bAddCoopCampaignCopies)
        {
            static uintptr_t afterActivate = reinterpret_cast<uintptr_t>(pattern.get_first(17));
            static auto ActivateCoOpsObjective = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
            {
                if (CurrentGameMode == EXTRACTION && IsCoopCampaignCopy(launchedMission))
                    regs.eip = afterActivate;
            });
        }

        // SC6Mission::SerializeProfile(archive): the copies are not saved or loaded, they keep their initial state
        auto retn4 = hook::pattern("F7 D8 1B C0 40 5D C2 04 00");
        pattern = hook::pattern("55 8B EC 83 EC 0C 56 8B F1 83 7E 08 00 57 74 05 8B 46 04 EB 05 B8 ? ? ? ? 6A 05 50 8D 4D F4 E8");
        returnFromSerialize = reinterpret_cast<uintptr_t>(retn4.get_first(6));
        static auto SerializeProfile = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (IsCopy(reinterpret_cast<uint8_t*>(regs.ecx)))
            {
                UnlockWaves(reinterpret_cast<uint8_t*>(regs.ecx));
                regs.eax = 1;
                regs.eip = returnFromSerialize;
            }
        });

        // AActor::IsRemovedInGameMode (its end is the retn 4 above, hooked after it's found)
        pattern = hook::pattern("55 8B EC 8B 45 08 50 81 C1 BC 02 00 00 E8 ? ? ? ? F7 D8 1B C0 40 5D C2 04 00");
        if (bAddCoopCampaignCopies)
            shIsRemovedInGameMode = safetyhook::create_inline(pattern.get_first(), IsRemovedInGameMode);

        // AEExtractionMatchManager::PreResetCheckpoint (vtable +48Ch)
        pattern = hook::pattern("56 8B F1 E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 86 54 04 00 00 85 C0 74 13 50 E8 ? ? ? ? 83 C4 04 C7 86 54 04 00 00 00 00 00 00 A1");
        if (bCharlieOnOtherMaps)
        {
            static auto PreResetCheckpoint = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                ExtractionOnOtherMaps::resettingCheckpoint = true;
            });
        }

        // AECoopExtractionSpawner::Destroy: the wave config's release, skipped for a created spawner in a checkpoint reset
        pattern = hook::pattern("8B CF E8 ? ? ? ? 57 E8 ? ? ? ? 83 C4 04 C7 86 20 05 00 00 00 00 00 00 E8 ? ? ? ? 5F 8B CE");
        if (bCharlieOnOtherMaps)
        {
            static uintptr_t afterRelease = reinterpret_cast<uintptr_t>(pattern.get_first(0x1F));
            static auto SpawnerDestroy = safetyhook::create_mid(pattern.get_first(0x1A), [](SafetyHookContext& regs)
            {
                if (ExtractionOnOtherMaps::DestroyingCreatedSpawner(reinterpret_cast<uint8_t*>(regs.esi)))
                    regs.eip = afterRelease;
            });
        }
    }

    if (bEnableKestrelDLC)
    {
        using namespace KestrelMissions;

        // AECooperativeMatchManager::GetInstance (and the other co-op managers' ones, the same global) and EndMission
        auto pattern = hook::pattern("CC A1 ? ? ? ? 85 C0 74 3F 8B 15");
        MatchManager.SetAddress(*pattern.get_first<uint8_t**>(2));
        pattern = hook::pattern("55 8B EC 80 79 4D 02 74 0B 8B 01 8B 80 F4 05 00 00 5D FF E0");
        EndMission = pattern.get_first();

        // The HVT is the pawn the level designers gave an HVT mesh (AEAIPawn +CB4h skeletal / +CB8h static, read from ScanForHVTLoad's test
        // of them); the HVT manager doesn't always have it as its target (OnHighValueTargetKilled wasn't called), it's checked on every kill
        pattern = hook::pattern("F7 40 5C 00 00 00 04 74 ? 83 B8 ? ? 00 00 00 75 ? 83 B8 ? ? 00 00 00 74");
        HVTSkeletalMesh = *pattern.get_first<int32_t>(11);
        HVTStaticMesh = *pattern.get_first<int32_t>(20);

        // AECooperativeMatchManager::HandlePawnKilled(FKillMsg* message): +0 the killed (or knocked out) pawn
        pattern = hook::pattern("55 8B EC 53 56 57 8B 7D 08 8B 07 8B D9 85 C0 0F 84 ? ? ? ? F7 40 60 00 00 04 00");
        static auto HandlePawnKilled = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            auto message = *reinterpret_cast<uint8_t**>(regs.esp + 4);
            auto pawn = message ? *reinterpret_cast<uint8_t**>(message) : nullptr;
            if (pawn && IsHVT(pawn) && IsActive())
                CompleteMission();
        });

        // CHighValueTargetManager::ScanForHVTLoad: the target is set up when its map's definition isn't captured (+0) and has no state yet (+8),
        // in a Kestrel mission it's checked as never captured
        pattern = hook::pattern("8B D9 8B 43 04 85 C0 0F 84 ? ? ? ? 80 38 00 0F 85");
        static auto ScanForHVTLoad = safetyhook::create_mid(pattern.get_first(13), [](SafetyHookContext& regs)
        {
            static uint8_t definition[0x20];
            if (!IsActive() || !regs.eax)
                return;
            memcpy(definition, reinterpret_cast<void*>(regs.eax), sizeof(definition));
            definition[0] = 0;
            regs.eax = reinterpret_cast<uintptr_t>(definition);
        });

        // Localize(section, key, package, ...)
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 B8 3C 11 00 00 E8 ? ? ? ? A1 ? ? ? ? 33 C5 89 45 F0 53 56 57 50 8D 45 F4 64 A3 00 00 00 00 8B 45 08 8B 4D 10 8B 5D 14 8B 7D 0C");
        shLocalize = safetyhook::create_inline(pattern.get_first(), Localize);

        // CHighValueTargetManager::IsCurrentHVTTarget(pawn)
        pattern = hook::pattern("55 8B EC 32 C0 83 3D ? ? ? ? 00 56 8B F1 75 ? 83 7E 04 00 74");
        shIsCurrentHVTTarget = safetyhook::create_inline(pattern.get_first(), IsCurrentHVTTarget);

        // UEPECInventoryManager::ConstructAdvArmorBodyPartInfo(pawn, ..., head preset, ...): Briggs' co-op head (25h, 29h) is Kestrel's (26h)
        pattern = hook::pattern("8B 5D 14 8B 45 18 84 DB 75 ? 85 F6 74 ? 83 F8 25");
        static auto HeadPreset = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
        {
            auto& head = *reinterpret_cast<int32_t*>(regs.ebp + 0x18);
            if ((head == 0x25 || head == 0x29) && IsActive())
                head = 0x26;
        });

        // ConstructAdvArmorBodyPartInfo: the goggles part of the head (Sam 4, Briggs 8, Kestrel 9); Kestrel's goggles have no textures in the
        // maps (not in their texture streams), he gets Sam's (loaded for player 1)
        pattern = hook::pattern("8B 55 18 B9 04 00 00 00 83 FA 25 74 ? 83 FA 29 74 ? 83 FA 26 75 ? 8D 4A E3 EB ? B9 08 00 00 00 6A 00");
        static auto GogglesPart = safetyhook::create_mid(pattern.get_first(0x21), [](SafetyHookContext& regs)
        {
            if (regs.ecx == 9 && IsActive())
                regs.ecx = 4;
        });

        // UEPECInventoryManager::LoadPackages: the packages of the co-op head preset (his head and goggles)
        pattern = hook::pattern("1B C0 83 E0 25 50 8B 45");
        static auto PackagesHeadPreset = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
        {
            if (regs.eax == 0x25 && IsActive())
                regs.eax = 0x26;
        });
    }

    // ExtractionWaveConfigXMLParser::LoadFile: a map without its own wave config (the maps of the other co-op modes) gets the 20 waves
    // of a random Charlie map instead of DefaultWaveConfig.xml (waves 1, 3, 4 and 6 only, the mission ends after wave 6)
    pattern = hook::pattern("50 68 ? ? ? ? E8 ? ? ? ? 83 C4 08 50 8D 4D D8 E8 ? ? ? ? BB");
    if (bCharlieOnOtherMaps)
    {
        static auto WaveConfigMapName = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            static constexpr const char* charlieMaps[] = { "D_Amman", "D_Bratislava", "D_Kigali", "D_Sanaa" };
            auto mapName = reinterpret_cast<const char*>(regs.eax);
            if (!mapName || !*mapName || std::any_of(std::begin(charlieMaps), std::end(charlieMaps), [&](auto name) { return iequals(mapName, name); }))
                return;

            auto folder = std::filesystem::path("update") / "Data" / "ExtractionWaveConfigs";
            if (!sExtractionWaveConfigs.empty() && !iequals(sExtractionWaveConfigs, "Default"))
                folder /= sExtractionWaveConfigs;
            std::error_code ec;
            if (std::filesystem::exists(GetExeModulePath() / folder / (std::string(mapName) + ".xml"), ec))
                return;

            regs.eax = reinterpret_cast<uintptr_t>(charlieMaps[GetRandomInt(0, std::size(charlieMaps) - 1)]);
        });
    }

    if (bEnableRunDuringForcedWalk)
    {
        pattern = hook::pattern("74 18 8B 80 ? ? ? ? 85 C0 74 0E 8B 4E 3C 83 E1 01 51 8B C8 E8");
        injector::WriteMemory<uint8_t>(pattern.get_first(), 0xEB, true); // jz -> jmp
    }

    if (bDisableNightVisionFlash)
    {
        // FThermalSonarVisionComponent::SetActiveVisionMode
        pattern = hook::pattern("D9 46 70 D9 9E");
        injector::MakeNOP(pattern.get_first(), 9, true);
        static auto SetActiveVisionModeHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            *(float*)(regs.esi + 0x8C) = -0.1f;
        });
    }

    {
        pattern = hook::pattern("B9 ? ? ? ? 89 8E ? ? ? ? F3 0F 7E 05");
        injector::WriteMemory(pattern.get_first(1), nDefaultMissionFilter, true);
    }

    if (bSMIMapDisableStartupAnimation)
    {
        pattern = hook::pattern("0F 8E ? ? ? ? 8D 8E ? ? ? ? E8 ? ? ? ? 80 BE");
        if (pattern.size() != 2)
            throw std::runtime_error("Map-animation signatures not found");
        injector::WriteMemory<uint16_t>(pattern.get(1).get<void>(), 0xE990, true); // jle -> jmp
    }
}
