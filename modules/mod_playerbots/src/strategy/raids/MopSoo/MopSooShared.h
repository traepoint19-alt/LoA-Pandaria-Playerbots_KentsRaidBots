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
//
// Norushen / Amalgam of Corruption (72276), boss_norushen.cpp:
//   - Everybody starts at 75 Corruption (alternate power), which halves their damage to the Amalgam. A Purifying Light
//     orb (72065, spellclick) sends the clicker into a Look Within trial for its role; winning it drops Corruption to 0.
//     Bots take the orbs: DPS first, then an off-tank, then a healer while another healer stays out; highest
//     Corruption first; the i-th bot in that order takes the i-th orb.
//   - Trials: DPS kill the Manifestation (71977), then the Essence (71976); a tank kills the Titanic Corruption
//     (72051); a healer keeps Sun (72000), Rook (71996) and Leven (71995) alive.
//   - Unleashed Anger stacks Self Doubt (146124) on the tank: the other tank takes over at 3 stacks.
//   - Blind Hatred: a beam from the Amalgam to a Blind Hatred (72565) that circles him; keep out of the line, stepping
//     to the side it has already swept. Purified players (146022) are immune and ignore it.
//   - Below 50 % Manifestations (72264) and Essences (72263) of Corruption come out: DPS kill Manifestations first.
//     Keep out of an Essence's Expel Corruption (144548) path to the Amalgam.
//   - Residual Corruption (72550, left by a dead Manifestation) hurts the raid until someone with 75 or less
//     Corruption touches it: the bot with the least Corruption goes and soaks it.
//   Not covered: the Essence's Dark Bulwark facing, Hurl Corruption interrupts beyond the class defaults, heroic.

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

// --- Norushen ---
constexpr uint32 SOO_NPC_AMALGAM = 72276;
constexpr uint32 SOO_NPC_BLIND_HATRED = 72565;
constexpr uint32 SOO_NPC_PURIFYING_LIGHT = 72065;
constexpr uint32 SOO_NPC_MANIFEST_L = 71977;    // trial (Look Within) Manifestation
constexpr uint32 SOO_NPC_ESSENCE_L = 71976;     // trial Essence
constexpr uint32 SOO_NPC_TITANIC_CORRUPTION = 72051;
constexpr uint32 SOO_NPC_GREATER_CORRUPTION = 72001;
constexpr uint32 SOO_NPC_LEVEN_GC = 71995;
constexpr uint32 SOO_NPC_ROOK_GC = 71996;
constexpr uint32 SOO_NPC_SUN_GC = 72000;
constexpr uint32 SOO_NPC_MANIFEST_N = 72264;    // raid-side Manifestation
constexpr uint32 SOO_NPC_ESSENCE_N = 72263;     // raid-side Essence
constexpr uint32 SOO_NPC_RESIDUAL_CORRUPTION = 72550;

constexpr uint32 SOO_SPELL_SELF_DOUBT = 146124;
constexpr uint32 SOO_SPELL_PURIFIED_IMMUNE = 146022;
constexpr uint32 SOO_SPELL_EXPEL_CORRUPTION = 144548;
constexpr uint32 SOO_SPELL_TEST_DPS = 144849;
constexpr uint32 SOO_SPELL_TEST_HEAL = 144850;
constexpr uint32 SOO_SPELL_TEST_TANK = 144851;

constexpr uint32 NR_SWAP_STACKS = 3;
constexpr uint32 NR_ORB_MIN_CORRUPTION = 50;    // only bots still at 50+ Corruption take an orb
constexpr uint32 NR_SOAK_MAX_CORRUPTION = 75;   // Residual Corruption only takes players at 75 or less
constexpr float NR_BEAM_HALF_WIDTH = 2.5f;      // IsInBetween width used by the beam's target check
constexpr float NR_BEAM_MARGIN = 3.0f;
constexpr float NR_EXPEL_HALF_ANGLE = 0.08f;    // assumed: the Expel Corruption path is a narrow line
constexpr float NR_ORB_CLICK_RANGE = 3.0f;

enum class HazardKind
{
    None,
    ImBlast,
    ImSwirl,
    ImGround,
    FpField,
    FpGround,
    NrBeam,
    NrExpel,
    NrSoak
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

// The friendly unit this healer should heal outside its group: a Contaminated Puddle in the Immerseus split, or a
// Norushen healer-trial ally. nullptr when there is none.
Creature* CreatureToHeal(Player* bot);

// Norushen: the Amalgam while engaged, else nullptr; tank swap / taunt block on Self Doubt.
Creature* FindAmalgam(Player* bot);
bool NorushenShouldTaunt(Player* bot);
bool NorushenBlockTaunt(Player* bot);

// Norushen: the Purifying Light orb this bot should take now, else nullptr.
Creature* OrbToTake(Player* bot);
}  // namespace MopSoo

#endif
