/*
 * mod-dungeon-clear (Pandaria port) — stand-in for AzerothCore's DetourExtended.h.
 * AzerothCore derives dtQueryFilterExt from dtQueryFilter to add custom costs;
 * the module only sets include/exclude flags on it, which plain dtQueryFilter
 * already does.
 */
#ifndef MOD_DUNGEONCLEAR_DETOUREXTENDED_H
#define MOD_DUNGEONCLEAR_DETOUREXTENDED_H

#include "DcPandariaCompat.h"
#include "DetourNavMeshQuery.h"

class dtQueryFilterExt : public dtQueryFilter
{
};

#endif
