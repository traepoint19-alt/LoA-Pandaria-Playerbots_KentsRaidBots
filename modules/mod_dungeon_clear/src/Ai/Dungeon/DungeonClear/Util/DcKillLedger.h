/*
 * mod-dungeon-clear (Pandaria port) — DcKillLedger.h
 *
 * Which creature entries a player has killed in each dungeon instance. It
 * backs up the encounter mask: on 5.4.8 a boss whose `instance_encounters`
 * row is missing (or whose kill credit goes to another entry) never sets its
 * mask bit, and a boss with a second, living copy of its entry on the map
 * never reads as dead from the creature store either.
 */
#ifndef MOD_DUNGEONCLEAR_KILLLEDGER_H
#define MOD_DUNGEONCLEAR_KILLLEDGER_H

#include "Define.h"

class Creature;
class Map;

namespace DcKillLedger
{
    // Record a creature's death on its (dungeon) map. Thread-safe.
    void Record(Creature const* killed);

    // Has a creature of this entry died in this map instance?
    bool Killed(Map const* map, uint32 entry);
}

#endif
