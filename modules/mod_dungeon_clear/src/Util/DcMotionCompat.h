/*
 * mod-dungeon-clear (Pandaria port) — DcMotionCompat.h
 *
 * AzerothCore's MotionMaster::MovePoint / MoveSplinePath take a ForcedMovement
 * (walk/run override), a speed and a final orientation; the 5.4.8 core's take
 * (id, x, y, z, generatePath) and a Position array. These wrappers keep the
 * AzerothCore call shape at the module's call sites.
 */
#ifndef MOD_DUNGEONCLEAR_MOTIONCOMPAT_H
#define MOD_DUNGEONCLEAR_MOTIONCOMPAT_H

#include "DcPandariaCompat.h"
#include "MotionMaster.h"
#include "MoveSplineInitArgs.h"
#include "Position.h"
#include <vector>

#ifndef DC_HAS_FORCED_MOVEMENT
#define DC_HAS_FORCED_MOVEMENT
enum DcForcedMovement : uint8
{
    FORCED_MOVEMENT_NONE = 0,
    FORCED_MOVEMENT_WALK = 1,
    FORCED_MOVEMENT_RUN  = 2,
};
#endif

namespace dc_compat
{
    inline void MovePoint(MotionMaster* mm, uint32 id, float x, float y, float z,
                          DcForcedMovement /*forced*/ = FORCED_MOVEMENT_NONE, float /*speed*/ = 0.0f,
                          float /*orientation*/ = 0.0f, bool generatePath = true,
                          bool /*forceDestination*/ = true)
    {
        if (mm)
            mm->MovePoint(id, x, y, z, generatePath);
    }

    inline void MoveSplinePath(MotionMaster* mm, Movement::PointsArray const* points,
                               DcForcedMovement forced = FORCED_MOVEMENT_NONE)
    {
        if (!mm || !points || points->empty())
            return;
        std::vector<Position> path;
        path.reserve(points->size());
        for (G3D::Vector3 const& p : *points)
            path.emplace_back(p.x, p.y, p.z, 0.0f);
        mm->MoveSplinePath(path.data(), uint32(path.size()), /*fly*/ false,
                           /*walk*/ forced == FORCED_MOVEMENT_WALK, /*speed*/ 0.0f,
                           /*cyclic*/ false, /*catmullrom*/ false, /*uncompressed*/ true);
    }
}

#endif
