/*
 * mod-dungeon-clear (Pandaria port) — DcKillLedger.cpp
 */
#include "DcPandariaCompat.h"
#include "DcKillLedger.h"

#include "Creature.h"
#include "Map.h"

#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace
{
    std::mutex g_mutex;
    // (mapId << 32 | instanceId) -> killed entries
    std::unordered_map<uint64, std::unordered_set<uint32>> g_kills;

    // Instances come and go; past this many tracked instances the whole
    // ledger is dropped. A live run then falls back to the mask / corpse
    // checks until its next kill, which is harmless.
    constexpr size_t MAX_INSTANCES = 2048;

    uint64 Key(Map const* map)
    {
        return (uint64(map->GetId()) << 32) | uint64(map->GetInstanceId());
    }
}

void DcKillLedger::Record(Creature const* killed)
{
    if (!killed)
        return;
    Map const* map = killed->FindMap();
    if (!map || !map->IsDungeon())
        return;

    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_kills.size() >= MAX_INSTANCES && !g_kills.count(Key(map)))
        g_kills.clear();
    g_kills[Key(map)].insert(killed->GetEntry());
}

bool DcKillLedger::Killed(Map const* map, uint32 entry)
{
    if (!map)
        return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_kills.find(Key(map));
    return it != g_kills.end() && it->second.count(entry);
}
