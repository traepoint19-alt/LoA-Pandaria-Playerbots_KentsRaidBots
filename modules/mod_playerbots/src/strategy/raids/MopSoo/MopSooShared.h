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
//
// Fallen Protectors (Rook Stonetoe 71475, He Softfoot 71479, Sun Tenderheart 71480), boss_fallen_protectors.cpp:
//   - DPS: an Embodied add first (Misery 71476, Sorrow 71481, Gloom 71477, Anguish 71478, Despair 71474,
//     Desperation 71482), nearest first; otherwise the protector with the most health left, so the three go down
//     together.
//   - Dark Meditation (143546 on Sun): everybody but the melee DPS stands in Sun's field (it cuts the damage); the
//     ranged kill Despair and Desperation from there.
//   - Keep out of Pools of Noxious Poison (area triggers 143235 from He) and Defiled Ground (143960 from Embodied
//     Misery).
//   Not covered: Mark of Anguish passing, Shadow Word: Bane dispels, Clash, Gouge facing, Corrupted Brew.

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

// --- Fallen Protectors ---
constexpr uint32 SOO_NPC_ROOK = 71475;
constexpr uint32 SOO_NPC_HE = 71479;
constexpr uint32 SOO_NPC_SUN = 71480;
constexpr uint32 SOO_NPC_EMBODIED_MISERY = 71476;
constexpr uint32 SOO_NPC_EMBODIED_SORROW = 71481;
constexpr uint32 SOO_NPC_EMBODIED_GLOOM = 71477;
constexpr uint32 SOO_NPC_EMBODIED_ANGUISH = 71478;
constexpr uint32 SOO_NPC_EMBODIED_DESPAIR = 71474;
constexpr uint32 SOO_NPC_EMBODIED_DESPERATION = 71482;

constexpr uint32 SOO_SPELL_DARK_MEDITATION = 143546;
constexpr uint32 SOO_SPELL_NOXIOUS_POISON_AT = 143235;
constexpr uint32 SOO_SPELL_DEFILED_GROUND_AT = 143960;

constexpr float FP_FIELD_STAND = 6.0f;          // assumed: stand this close to Sun to be inside Dark Meditation
constexpr float FP_POISON_RADIUS = 3.0f;        // assumed radius of a Noxious Poison pool
constexpr float FP_DEFILED_RADIUS = 6.0f;       // assumed reach of Defiled Ground

enum class HazardKind
{
    None,
    ImBlast,
    ImSwirl,
    ImGround,
    FpField,
    FpGround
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
