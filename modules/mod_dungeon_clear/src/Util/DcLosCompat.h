/*
 * mod-dungeon-clear (Pandaria port) — DcLosCompat.h
 *
 * AzerothCore line-of-sight calls take a LineOfSightChecks mask choosing static
 * geometry (VMAP), dynamic game objects (doors), or both. The 5.4.8 core always
 * tests both. These wrappers restore the choice: VMAP is asked directly, and the
 * dynamic tree through Map::getObjectHitPos.
 */
#ifndef MOD_DUNGEONCLEAR_LOSCOMPAT_H
#define MOD_DUNGEONCLEAR_LOSCOMPAT_H

#include "DcPandariaCompat.h"
#include "DisableMgr.h"
#include "Map.h"
#include "Object.h"
#include "VMapFactory.h"
#include "VMapManager2.h"

#ifndef DC_HAS_LOS_CHECKS
#define DC_HAS_LOS_CHECKS
enum DcLineOfSightChecks : uint8
{
    LINEOFSIGHT_CHECK_VMAP          = 0x1,
    LINEOFSIGHT_CHECK_GOBJECT_WMO   = 0x2,
    LINEOFSIGHT_CHECK_GOBJECT_M2    = 0x4,
    LINEOFSIGHT_CHECK_GOBJECT_ALL   = LINEOFSIGHT_CHECK_GOBJECT_WMO | LINEOFSIGHT_CHECK_GOBJECT_M2,
    LINEOFSIGHT_ALL_CHECKS          = LINEOFSIGHT_CHECK_VMAP | LINEOFSIGHT_CHECK_GOBJECT_ALL,
};
#endif

namespace dc_compat
{
    inline bool LineOfSight(Map const* map, float x1, float y1, float z1, float x2, float y2, float z2,
                            uint32 phasemask, uint8 checks,
                            VMAP::ModelIgnoreFlags ignoreFlags = VMAP::ModelIgnoreFlags::Nothing)
    {
        if (!map)
            return true;
        if ((checks & LINEOFSIGHT_CHECK_VMAP) &&
            !DisableMgr::IsDisabledFor(DISABLE_TYPE_VMAP, map->GetId(), nullptr, VMAP_DISABLE_LOS) &&
            !VMAP::VMapFactory::createOrGetVMapManager()->isInLineOfSight(map->GetId(), x1, y1, z1, x2, y2, z2,
                                                                          ignoreFlags))
            return false;
        if (checks & LINEOFSIGHT_CHECK_GOBJECT_ALL)
        {
            float rx, ry, rz;
            if (const_cast<Map*>(map)->getObjectHitPos(phasemask, x1, y1, z1, x2, y2, z2, rx, ry, rz, 0.0f))
                return false;
        }
        return true;
    }

    // AzerothCore argument order: (..., phasemask, checks, ignoreFlags)
    inline bool LineOfSight(Map const* map, float x1, float y1, float z1, float x2, float y2, float z2,
                            uint32 phasemask, DcLineOfSightChecks checks, VMAP::ModelIgnoreFlags ignoreFlags)
    {
        return LineOfSight(map, x1, y1, z1, x2, y2, z2, phasemask, uint8(checks), ignoreFlags);
    }

    // AzerothCore WorldObject::IsWithinLOS(x, y, z, ignoreFlags, checks)
    inline bool WithinLOS(WorldObject const* self, float ox, float oy, float oz,
                          VMAP::ModelIgnoreFlags ignoreFlags = VMAP::ModelIgnoreFlags::Nothing,
                          uint8 checks = LINEOFSIGHT_ALL_CHECKS)
    {
        if (!self || !self->IsInWorld())
            return true;
        oz += self->GetCollisionHeight();
        float x, y, z;
        if (self->GetTypeId() == TYPEID_PLAYER)
        {
            self->GetPosition(x, y, z);
            z += self->GetCollisionHeight();
        }
        else
            self->GetHitSpherePointFor({ ox, oy, oz }, x, y, z);
        return LineOfSight(self->GetMap(), x, y, z, ox, oy, oz, self->GetPhaseMask(), checks, ignoreFlags);
    }

    // AzerothCore WorldObject::IsWithinLOSInMap(obj, ignoreFlags, checks)
    inline bool WithinLOSInMap(WorldObject const* self, WorldObject const* obj,
                               VMAP::ModelIgnoreFlags ignoreFlags = VMAP::ModelIgnoreFlags::Nothing,
                               uint8 checks = LINEOFSIGHT_ALL_CHECKS)
    {
        if (!self || !obj || !self->IsInMap(obj))
            return false;
        float ox, oy, oz;
        if (obj->GetTypeId() == TYPEID_PLAYER)
        {
            obj->GetPosition(ox, oy, oz);
            oz += self->GetCollisionHeight();
        }
        else
            obj->GetHitSpherePointFor({ self->GetPositionX(), self->GetPositionY(),
                                        self->GetPositionZ() + self->GetCollisionHeight() }, ox, oy, oz);
        float x, y, z;
        if (self->GetTypeId() == TYPEID_PLAYER)
        {
            self->GetPosition(x, y, z);
            z += self->GetCollisionHeight();
        }
        else
            self->GetHitSpherePointFor({ obj->GetPositionX(), obj->GetPositionY(),
                                         obj->GetPositionZ() + obj->GetCollisionHeight() }, x, y, z);
        return LineOfSight(self->GetMap(), x, y, z, ox, oy, oz, self->GetPhaseMask(), checks, ignoreFlags);
    }
}

#endif
