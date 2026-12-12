/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "DcPandariaCompat.h"
#include "BossSpawnIndex.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

#include "CreatureData.h"
#include "CreatureSpawnEntry.h"
#include "DBCStores.h"
#include "DBCStructure.h"
#include "ObjectMgr.h"

std::unordered_map<uint64, std::vector<DungeonBossInfo>> BossSpawnIndex::_store;
std::once_flag BossSpawnIndex::_once;

std::vector<DungeonBossInfo> const& BossSpawnIndex::Get(uint32 mapId, Difficulty difficulty)
{
    EnsureBuilt();
    static std::vector<DungeonBossInfo> const empty;
    auto it = _store.find(MakeKey(mapId, difficulty));
    // DungeonEncounter.dbc defines ICC and Ruby Sanctum encounters for 10N/25N
    // only, so their 10H/25H buckets are never built. Fall back to the same
    // raid size's normal bucket, as Map::UpdateEncounterState does. Dungeon
    // difficulties stop at 1, so only a raid heroic takes this branch.
    // Pandaria port: MoP difficulty ids (10H 5 -> 10N 3, 25H 6 / LFR 7 -> 25N 4,
    // heroic or challenge dungeon -> normal dungeon 1, flex -> 25N).
    if (it == _store.end())
    {
        Difficulty fallback = REGULAR_DIFFICULTY;
        switch (difficulty)
        {
            case RAID_DIFFICULTY_10MAN_HEROIC: fallback = RAID_DIFFICULTY_10MAN_NORMAL; break;
            case RAID_DIFFICULTY_25MAN_HEROIC:
            case RAID_DIFFICULTY_25MAN_LFR:
            case RAID_DIFFICULTY_1025MAN_FLEX: fallback = RAID_DIFFICULTY_25MAN_NORMAL; break;
            case DUNGEON_DIFFICULTY_HEROIC:
            case DUNGEON_DIFFICULTY_CHALLENGE: fallback = DUNGEON_DIFFICULTY_NORMAL; break;
            default: break;
        }
        if (fallback != REGULAR_DIFFICULTY)
            it = _store.find(MakeKey(mapId, fallback));
        // Classic-era 5-mans spawn on REGULAR_DIFFICULTY in some DBC rows.
        if (it == _store.end() && difficulty == DUNGEON_DIFFICULTY_NORMAL)
            it = _store.find(MakeKey(mapId, REGULAR_DIFFICULTY));
    }
    if (it == _store.end())
        return empty;
    return it->second;
}

void BossSpawnIndex::EnsureBuilt()
{
    std::call_once(_once, &BossSpawnIndex::Build);
}

void BossSpawnIndex::Build()
{
    // 1. Build creditEntry -> encounter list, keyed by (mapId, difficulty).
    //    Only kill-creature encounters are usable here.
    struct EncounterRow
    {
        uint32 mapId;
        Difficulty difficulty;
        uint32 encounterIndex;
        std::string name;
        uint32 creditEntry;
    };

    std::unordered_multimap<uint32, EncounterRow> byCreditEntry;

    // Pandaria port: on 5.4.8 the encounter lists are keyed by the difficulty
    // in `instance_encounters` (a row with difficulty 0 is filed under every
    // difficulty the map has), and DungeonEncounter.dbc's own difficulty is
    // often -1 ("any"). So walk each map's lists for every difficulty instead
    // of trusting the DBC column.
    std::set<uint32> maps;
    for (uint32 i = 0; i < sDungeonEncounterStore.GetNumRows(); ++i)
        if (DungeonEncounterEntry const* dbc = sDungeonEncounterStore.LookupEntry(i))
            maps.insert(dbc->mapId);

    for (uint32 mapId : maps)
    {
        for (uint32 d = 0; d < MAX_DIFFICULTY; ++d)
        {
            DungeonEncounterList const* list = sObjectMgr->GetDungeonEncounterList(mapId, Difficulty(d));
            if (!list)
                continue;

            for (DungeonEncounter const* enc : *list)
            {
                if (!enc || !enc->dbcEntry)
                    continue;
                if (enc->creditType != ENCOUNTER_CREDIT_KILL_CREATURE)
                    continue;

                EncounterRow row;
                row.mapId = mapId;
                row.difficulty = Difficulty(d);
                row.encounterIndex = enc->dbcEntry->encounterIndex;
                row.name = enc->dbcEntry->encounterName ? enc->dbcEntry->encounterName : "";
                row.creditEntry = enc->creditEntry;
                byCreditEntry.emplace(row.creditEntry, std::move(row));
            }
        }
    }

    // (No early return: the rank fallback at the end still runs when
    // `instance_encounters` is empty.)

    // 2. Walk every creature spawn once. For each spawn whose entry matches a
    //    boss credit entry on its mapId, record it.
    CreatureDataContainer const& spawns = sObjectMgr->GetAllCreatureData();
    for (auto const& kv : spawns)
    {
        CreatureData const& data = kv.second;
        uint32 const entry = DungeonClear::SpawnEntry(data);
        if (!entry)
            continue;

        auto range = byCreditEntry.equal_range(entry);
        for (auto it = range.first; it != range.second; ++it)
        {
            EncounterRow const& row = it->second;
            if (row.mapId != data.mapId)
                continue;

            // A spawn belongs to a difficulty bucket only when its spawnMask
            // bit says it exists there. Most 5-man spawns are mask 3 (both);
            // a heroic-only placement (Shattered Halls' Porung, mask 2) must
            // not leak coords into the normal bucket, nor a normal-only spawn
            // into heroic. Mask 0 is treated as "no filter" (defensive — some
            // custom rows leave it unset).
            if (data.spawnMask && !(data.spawnMask & (1u << row.difficulty)))
                continue;

            DungeonBossInfo info;
            info.entry = entry;
            info.encounterIndex = row.encounterIndex;
            info.name = row.name;
            info.mapId = row.mapId;
            info.x = data.posX;
            info.y = data.posY;
            info.z = data.posZ;
            _store[MakeKey(row.mapId, row.difficulty)].push_back(info);
        }
    }

    // 2b. Pandaria: fill in DBC encounters that `instance_encounters` leaves
    //     out. The DB often lists only a dungeon's last boss (Temple of the
    //     Jade Serpent had just the Sha of Doubt), so the earlier bosses,
    //     whose doors gate the last one, were never routed to. Match such an
    //     encounter to a spawn on its map by creature name. A gossip NPC (an
    //     event starter such as Lorewalker Stonestep) becomes a travel
    //     objective instead of a kill target.
    {
        auto lower = [](std::string v)
        {
            std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return std::tolower(c); });
            return v;
        };

        // encounter indexes already known per map
        std::unordered_map<uint32, std::set<uint32>> known;
        for (auto const& kv : _store)
            for (DungeonBossInfo const& info : kv.second)
                known[info.mapId].insert(info.encounterIndex);

        struct Missing { uint32 encounterIndex; std::set<int32> difficulties; std::string name; };
        std::unordered_map<uint32, std::vector<Missing>> missingByMap;
        for (uint32 i = 0; i < sDungeonEncounterStore.GetNumRows(); ++i)
        {
            DungeonEncounterEntry const* dbc = sDungeonEncounterStore.LookupEntry(i);
            if (!dbc || !dbc->encounterName || !*dbc->encounterName)
                continue;
            auto const k = known.find(dbc->mapId);
            if (k != known.end() && k->second.count(dbc->encounterIndex))
                continue;
            auto& list = missingByMap[dbc->mapId];
            bool dup = false;
            for (Missing& m : list)
                if (m.encounterIndex == dbc->encounterIndex)
                {
                    m.difficulties.insert(dbc->difficulty);
                    dup = true;
                }
            if (!dup)
                list.push_back({dbc->encounterIndex, {dbc->difficulty}, lower(dbc->encounterName)});
        }

        if (!missingByMap.empty())
        {
            for (auto const& kv : spawns)
            {
                CreatureData const& data = kv.second;
                auto const mit = missingByMap.find(data.mapId);
                if (mit == missingByMap.end())
                    continue;
                uint32 const entry = DungeonClear::SpawnEntry(data);
                CreatureTemplate const* tmpl = entry ? sObjectMgr->GetCreatureTemplate(entry) : nullptr;
                if (!tmpl)
                    continue;
                std::string const name = lower(tmpl->Name);
                for (Missing const& m : mit->second)
                {
                    if (m.name != name)
                        continue;
                    DungeonBossInfo info;
                    info.entry = entry;
                    info.encounterIndex = m.encounterIndex;
                    info.name = tmpl->Name;
                    info.mapId = data.mapId;
                    info.x = data.posX;
                    info.y = data.posY;
                    info.z = data.posZ;
                    if (tmpl->npcflag & UNIT_NPC_FLAG_GOSSIP)
                        info.kind = DungeonAnchorKind::Objective;
                    // A friendly or neutral NPC that carries an encounter's
                    // name (an event host the party cannot attack) is a place
                    // to go to, not a kill target.
                    if (FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(tmpl->faction))
                        if (!ft->IsHostileToPlayers() &&
                            (ft->IsNeutralToAll() || (ft->friendlyMask & FACTION_MASK_PLAYER)))
                            info.kind = DungeonAnchorKind::Objective;
                    for (uint32 d = 0; d < MAX_DIFFICULTY; ++d)
                    {
                        // A DBC difficulty of -1 or 0 means "any": Cataclysm
                        // and Pandaria rows use 0 (Shadowfang Keep, Halls of
                        // Origination, Throne of the Tides...), older rows -1.
                        bool const anyDifficulty = *m.difficulties.begin() <= 0;
                        if (!anyDifficulty && !m.difficulties.count(int32(d)))
                            continue;
                        // spawnMask 0 is "no filter", as in step 2 (Deadmines'
                        // Helix Gearbreaker and Vanessa VanCleef rows).
                        if (data.spawnMask && !(data.spawnMask & (1u << d)))
                            continue;
                        // only into buckets this map really has
                        if (anyDifficulty && !sDBCManager.GetMapDifficultyData(data.mapId, Difficulty(d)))
                            continue;
                        _store[MakeKey(data.mapId, Difficulty(d))].push_back(info);
                    }
                }
            }
        }
    }

    // 3. Sort each bucket by encounter index; deduplicate by entry (keep the
    //    first spawn as the anchor — there is usually only one per dungeon).
    //    A second spawn of the same entry is NOT dropped on the floor: it is
    //    recorded on the kept row's `spawns` list, so a pooled boss (one of
    //    several spawn points rolled per instance) can be resolved to the point
    //    the live creature actually stands at (DungeonBossInfo::spawns,
    //    DungeonBossesValue). The list carries the first spawn too, so it is
    //    the complete set whenever it is non-empty.
    for (auto& kv : _store)
    {
        auto& v = kv.second;
        std::stable_sort(v.begin(), v.end(),
                         [](DungeonBossInfo const& a, DungeonBossInfo const& b)
                         { return a.encounterIndex < b.encounterIndex; });

        std::vector<DungeonBossInfo> deduped;
        deduped.reserve(v.size());
        for (auto const& info : v)
        {
            DungeonBossInfo* kept = nullptr;
            for (auto& k : deduped)
            {
                if (k.entry == info.entry)
                {
                    kept = &k;
                    break;
                }
            }
            if (!kept)
            {
                deduped.push_back(info);
                continue;
            }
            if (kept->spawns.empty())
                kept->spawns.push_back({kept->x, kept->y, kept->z});
            kept->spawns.push_back({info.x, info.y, info.z});
        }
        v = std::move(deduped);
    }

    // 4. Pandaria fallback. Many MoP dungeons have no `instance_encounters`
    //    rows on this database, which leaves them with no boss list at all.
    //    For any dungeon map still without a bucket, use its boss-rank
    //    creatures (rank 3, the skull) in spawn order.
    std::set<uint32> covered;
    for (auto const& kv : _store)
        covered.insert(uint32(kv.first >> 32));

    std::map<uint64, std::vector<std::pair<uint32, DungeonBossInfo>>> extra;
    for (auto const& kv : spawns)
    {
        CreatureData const& data = kv.second;
        if (covered.count(data.mapId))
            continue;
        MapEntry const* mapEntry = sMapStore.LookupEntry(data.mapId);
        if (!mapEntry || !mapEntry->IsDungeon())
            continue;
        uint32 const entry = DungeonClear::SpawnEntry(data);
        CreatureTemplate const* tmpl = entry ? sObjectMgr->GetCreatureTemplate(entry) : nullptr;
        if (!tmpl || tmpl->rank != CREATURE_ELITE_WORLDBOSS)
            continue;

        DungeonBossInfo info;
        info.entry = entry;
        info.name = tmpl->Name;
        info.mapId = data.mapId;
        info.x = data.posX;
        info.y = data.posY;
        info.z = data.posZ;
        for (uint32 d = 0; d < MAX_DIFFICULTY; ++d)
        {
            if (data.spawnMask ? !(data.spawnMask & (1u << d)) : d != 0)
                continue;
            extra[MakeKey(data.mapId, Difficulty(d))].emplace_back(kv.first, info);
        }
    }
    for (auto& kv : extra)
    {
        auto& rows = kv.second;
        std::sort(rows.begin(), rows.end(),
                  [](auto const& a, auto const& b) { return a.first < b.first; });
        std::vector<DungeonBossInfo>& bucket = _store[kv.first];
        for (auto& row : rows)
        {
            bool dup = false;
            for (DungeonBossInfo& k : bucket)
                if (k.entry == row.second.entry)
                {
                    if (k.spawns.empty())
                        k.spawns.push_back({k.x, k.y, k.z});
                    k.spawns.push_back({row.second.x, row.second.y, row.second.z});
                    dup = true;
                    break;
                }
            if (dup)
                continue;
            // Past 31 on purpose: no encounter-mask bit belongs to these rows,
            // so completion rides the live boss (dead or gone), not the mask.
            row.second.encounterIndex = 100u + uint32(bucket.size());
            bucket.push_back(row.second);
        }
    }
}
