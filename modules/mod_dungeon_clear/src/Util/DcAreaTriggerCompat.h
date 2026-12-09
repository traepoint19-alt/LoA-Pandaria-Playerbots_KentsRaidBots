/*
 * mod-dungeon-clear (Pandaria port) — DcAreaTriggerCompat.h
 *
 * AzerothCore keeps area-trigger geometry in ObjectMgr as `AreaTrigger`
 * (entry, map, x, y, z, radius, box length/width/height, orientation) and the
 * teleport targets as `AreaTriggerTeleport`. The Pandaria core reads the
 * geometry straight from AreaTrigger.dbc (AreaTriggerEntry) and calls the
 * teleport table `AreaTriggerStruct`; in MoP `AreaTrigger` is an unrelated
 * WorldObject class. DcAreaTrigger carries the AzerothCore field names so the
 * module's geometry code is unchanged.
 */
#ifndef MOD_DUNGEONCLEAR_AREATRIGGERCOMPAT_H
#define MOD_DUNGEONCLEAR_AREATRIGGERCOMPAT_H

#include "DcPandariaCompat.h"
#include "Define.h"
#include "DBCStores.h"
#include <unordered_map>

struct DcAreaTrigger
{
    uint32 entry = 0;
    uint32 map = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float radius = 0.0f;
    float length = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float orientation = 0.0f;
    AreaTriggerEntry const* dbc = nullptr;
};

namespace dc_compat
{
    // Thread-safe after first use: the DBC store is read-only once loaded.
    inline DcAreaTrigger const* GetAreaTrigger(uint32 id)
    {
        static std::unordered_map<uint32, DcAreaTrigger> const cache = []
        {
            std::unordered_map<uint32, DcAreaTrigger> built;
            for (uint32 i = 0; i < sAreaTriggerStore.GetNumRows(); ++i)
            {
                AreaTriggerEntry const* e = sAreaTriggerStore.LookupEntry(i);
                if (!e)
                    continue;
                DcAreaTrigger at;
                at.entry = e->ID;
                at.map = e->ContinentID;
                at.x = e->Pos.X;
                at.y = e->Pos.Y;
                at.z = e->Pos.Z;
                at.radius = e->Radius;
                at.length = e->BoxLength;
                at.width = e->BoxWidth;
                at.height = e->BoxHeight;
                at.orientation = e->BoxYaw;
                at.dbc = e;
                built.emplace(e->ID, at);
            }
            return built;
        }();
        auto it = cache.find(id);
        return it == cache.end() ? nullptr : &it->second;
    }
}

#endif
