/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder (map 1098) raid strategy "mop-tot" - ids, tuning and the shared logic behind its values.
// Every number below comes from src/server/scripts/Pandaria/ThroneOfThunder.
//
// Jin'rokh the Breaker (69465), boss_jinrokh.cpp:
//   - Static Burst gives his target Static Wound (138349, 10 stacks, -1 every 3 s): the other tank takes him once the
//     holder has JR_SWAP_STACKS more stacks than itself; tanks do not taunt him otherwise.
//   - Focused Lightning: an orb (npc 69593) fixates a player (aura 137422) and detonates on reaching him; the target
//     kites it, staying out of Conductive Water (69469) so the blast is not conducted to everybody standing in it.
//   - Lightning Fissures (69609): keep out of them.
//   - Conductive Water: once electrified (visual 137978, or casting Electrify Waters 138568) everybody keeps out;
//     its radius is 3.3 x the water's scale.
//   Not covered: Ionization (heroic), the Lightning Storm strike lines.

#ifndef PLAYERBOTS_MOPTOTSHARED_H
#define PLAYERBOTS_MOPTOTSHARED_H

#include "Define.h"
#include "ObjectGuid.h"

class Creature;
class Player;

namespace MopTot
{
constexpr uint32 TOT_MAP_ID = 1098;

// --- Jin'rokh the Breaker ---
constexpr uint32 TOT_NPC_JINROKH = 69465;
constexpr uint32 TOT_NPC_FOCUSED_LIGHTNING = 69593;
constexpr uint32 TOT_NPC_LIGHTNING_FISSURE = 69609;
constexpr uint32 TOT_NPC_CONDUCTIVE_WATER = 69469;

constexpr uint32 TOT_SPELL_STATIC_WOUND = 138349;
constexpr uint32 TOT_SPELL_FOCUSED_LIGHTNING_FIXATE = 137422;
constexpr uint32 TOT_SPELL_LIGHTNING_FISSURE_AURA = 137484;
constexpr uint32 TOT_SPELL_ELECTRIFY_WATERS = 138568;
constexpr uint32 TOT_SPELL_ELECTRIFIED_WATER_VISUAL = 137978;

constexpr uint8 JR_SWAP_STACKS = 5;            // holder has this many stacks more than the free tank: swap
constexpr float JR_WATER_RADIUS_PER_SCALE = 3.3f;
constexpr float JR_FISSURE_FALLBACK_RADIUS = 4.0f;
constexpr float JR_ORB_KITE_DIST = 10.0f;      // the fixated player keeps this far from its orb

enum class HazardKind
{
    None,
    JrOrbKite,
    JrFissure,
    JrWater
};

struct Hazard
{
    HazardKind kind = HazardKind::None;
    float x = 0.0f;
    float y = 0.0f;
};

// Fills `out` with where the bot has to go right now; false when nothing threatens it.
bool ComputeHazard(Player* bot, Hazard& out);

// The unit the bot's damage should go to; empty for "whatever the bot picks".
ObjectGuid ComputeFocusTarget(Player* bot);

// Jin'rokh tank swap: this tank should take him now.
bool JinrokhShouldTaunt(Player* bot);

// Jin'rokh: true while he is on another tank and no swap is due (this tank must not taunt).
bool JinrokhBlockTaunt(Player* bot);

// Jin'rokh while engaged, else nullptr.
Creature* FindJinrokh(Player* bot);
}  // namespace MopTot

#endif
