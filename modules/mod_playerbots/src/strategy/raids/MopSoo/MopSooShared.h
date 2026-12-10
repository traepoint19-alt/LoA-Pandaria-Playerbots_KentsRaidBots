/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar (map 1136) raid strategy "mop-soo" - ids, tuning and the shared logic behind its values.
// Every number below comes from src/server/scripts/Pandaria/SiegeOfOrgrimmar.
//
// Immerseus (71543), boss_immerseus.cpp:
//   - Corrosive Blast (143436) hits his target and leaves a 45 s debuff: the other tank takes him once the holder has
//     it and it does not; tanks do not taunt him otherwise. Non-tanks keep out of his front while he casts it.
//   - Swirl: he channels a water jet at a Swirl Target (71550) that circles the room; non-tanks keep out of the line
//     between him and it, and everybody keeps away from spraying cracks (Swirl 71548 with 143410).
//   - Sha Bolt splashes (71544): keep out.
//   - Split: DPS kill the Sha Puddles (71603), nearest first; healers heal the Contaminated Puddles (71604), lowest
//     health first, while nobody in the group is low.
//   Not covered: heroic Swelling Corruption, the Sha Pool's growth.

#ifndef PLAYERBOTS_MOPSOOSHARED_H
#define PLAYERBOTS_MOPSOOSHARED_H

#include "Define.h"
#include "ObjectGuid.h"

class Creature;
class Player;

namespace MopSoo
{
constexpr uint32 SOO_MAP_ID = 1136;

// --- Immerseus ---
constexpr uint32 SOO_NPC_IMMERSEUS = 71543;
constexpr uint32 SOO_NPC_SHA_BOLT = 71544;
constexpr uint32 SOO_NPC_SWIRL = 71548;
constexpr uint32 SOO_NPC_SWIRL_TARGET = 71550;
constexpr uint32 SOO_NPC_SHA_PUDDLE = 71603;
constexpr uint32 SOO_NPC_CONTAMINATED_PUDDLE = 71604;

constexpr uint32 SOO_SPELL_CORROSIVE_BLAST = 143436;
constexpr uint32 SOO_SPELL_SWIRL = 143309;
constexpr uint32 SOO_SPELL_SWIRL_SPRAY_AT = 143410;
constexpr uint32 SOO_SPELL_SHA_SPLASH_EFF = 143297;

constexpr float IM_BLAST_HALF_ANGLE = 0.5236f;   // assumed 60 degree cone
constexpr float IM_BLAST_LENGTH = 30.0f;
constexpr float IM_SWIRL_HALF_ANGLE = 0.2f;      // assumed width of the jet
constexpr float IM_SWIRL_LENGTH = 70.0f;
constexpr float IM_CRACK_AVOID = 4.0f;
constexpr float IM_SPLASH_FALLBACK = 4.0f;
constexpr float IM_HEAL_GROUP_SAFE_PCT = 60.0f;  // healers turn to the puddles only while everybody is above this

enum class HazardKind
{
    None,
    ImBlast,
    ImSwirl,
    ImGround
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

// Immerseus while engaged, else nullptr; tank swap / taunt block on Corrosive Blast.
Creature* FindImmerseus(Player* bot);
bool ImmerseusShouldTaunt(Player* bot);
bool ImmerseusBlockTaunt(Player* bot);

// Immerseus split: the Contaminated Puddle this healer should heal, else nullptr.
Creature* PuddleToHeal(Player* bot);
}  // namespace MopSoo

#endif
