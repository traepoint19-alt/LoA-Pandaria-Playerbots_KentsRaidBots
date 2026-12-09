/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Terrace of Endless Spring (map 996) raid strategy "mop-toes" - ids, tuning and the shared logic behind its values.
// Every number below comes from src/server/scripts/Pandaria/TerraceOfEndlessSpring.
//
// Protectors of the Endless (Ancient Regail 60585, Ancient Asani 60586, Protector Kaolan 60583),
// boss_protectors_of_the_endless.cpp:
//   - Asani's Cleansing Waters (npc 60646, regen aura 117283) heal the protectors standing in them: a tank whose
//     protector stands in the water walks out so the protector follows.
//   - Kaolan's Defiled Ground (npc 60906, damage 117988) and Expelled Corruption orbs (npc 60886, damage 117955):
//     keep out.
//   - DPS: Corrupting Waters globules (npc 60621) first, then the protectors one at a time: Regail, Asani, Kaolan.
//   Not covered: Lightning Prison and Lightning Storm, Touch of Sha, the Minions of Fear, and Overwhelming Corruption.
//
// Tsulong (62442), boss_tsulong.cpp:
//   - Night (faction 1965): Dread Shadows (debuff 122768) stacks on everybody; standing in the Sunbeam (npc 62849,
//     radius = its object scale) clears it and stops new stacks. Every player who steps in
//     shrinks the beam, so ranged and healers stay inside, melee and tanks step in at TS_MELEE_STACKS stacks.
//   - Night: Shadow Breath (122752) is a frontal cone at the tank; non-tanks step out of it while it is cast.
//   - Day (faction 2104, aura 122453): Tsulong is friendly and is won by healing him to full. Healers heal him when
//     nobody in the group is low. DPS: Unstable Sha (62962) close to Tsulong first, then Embodied Terror (62969),
//     the other Unstable Sha, and the Fright Spawn (62977).
//   Not covered (heroic): Dark of Night and Light of Day.
//
// Lei Shi (62983), boss_lei_shi.cpp:
//   - Spray (123121) stacks on her target: the other tank takes her at LS_SWAP_STACKS once its own stacks are gone,
//     and tanks do not taunt her otherwise.
//   - Protect (123250): she is shielded while Animated Protectors (62995) are up; the DPS kill them, lowest first.
//   - Hide (123244): she teleports to one of four spots and turns unselectable; melee and tanks walk to her so they
//     are on her when she shows up again.
//   Not covered: Get Away (the pushback only moves real clients), heroic Scary Fog.
//
// Sha of Fear (60999), boss_sha_of_fear.cpp, normal (terrace phase):
//   - Pure Light (60788) at SF_LIGHT_X/Y: the player within 3 yards becomes Champion of the Light (117866) and the
//     Sha tanks on him; the main tank holds that spot.
//   - Wall of Light (117999): everybody inside the 60 degree arc in front of the light (facing SF_LIGHT_O) is safe
//     from Breath of Fear (119414), cast whenever the Sha's energy fills. Everybody else stays inside the arc.
//   - Terror Spawns (61034) take 99% less damage from the front (Dark Bulwark 119083): melee DPS hit them from behind
//     while the Sha's energy is below SF_SPAWN_ENERGY_PCT, then go back into the arc.
//   - Ominous Cackle carries players to a shrine; once its bowman is dead, the bot uses the Return to Terrace
//     (65736) there.
//   Not covered: the heroic Dread Expanse phase, Eerie Skull, the bowmen's Dread Spray.

#ifndef PLAYERBOTS_MOPTOESSHARED_H
#define PLAYERBOTS_MOPTOESSHARED_H

#include "Define.h"
#include "ObjectGuid.h"

class Creature;
class Player;

namespace MopToes
{
constexpr uint32 TOES_MAP_ID = 996;

// --- Protectors of the Endless ---
constexpr uint32 TOES_NPC_REGAIL = 60585;
constexpr uint32 TOES_NPC_ASANI = 60586;
constexpr uint32 TOES_NPC_KAOLAN = 60583;
constexpr uint32 TOES_NPC_CLEANSING_WATER = 60646;
constexpr uint32 TOES_NPC_CORRUPTING_WATERS = 60621;
constexpr uint32 TOES_NPC_DEFILED_GROUND = 60906;
constexpr uint32 TOES_NPC_COALESCED_CORRUPTION = 60886;

constexpr uint32 TOES_SPELL_CLEANSING_WATERS_REGEN = 117283;
constexpr uint32 TOES_SPELL_DEFILED_GROUND_DMG = 117988;
constexpr uint32 TOES_SPELL_EXPELLED_CORRUPTION_DMG = 117955;

// --- Tsulong ---
constexpr uint32 TOES_NPC_TSULONG = 62442;
constexpr uint32 TOES_NPC_SUNBEAM = 62849;
constexpr uint32 TOES_NPC_EMBODIED_TERROR = 62969;
constexpr uint32 TOES_NPC_UNSTABLE_SHA = 62962;
constexpr uint32 TOES_NPC_FRIGHT_SPAWN = 62977;

constexpr uint32 TOES_SPELL_DREAD_SHADOWS_DEBUFF = 122768;
constexpr uint32 TOES_SPELL_SHADOW_BREATH = 122752;
constexpr uint32 TOES_SPELL_GOLD_ACTIVE = 122453;

constexpr uint32 TOES_FACTION_TSULONG_DAY = 2104;
constexpr uint32 TOES_FACTION_TSULONG_NIGHT = 1965;

constexpr uint32 TS_MELEE_STACKS = 8;            // melee and tanks walk into the Sunbeam at this many stacks
constexpr float TS_BREATH_HALF_ANGLE = 0.7854f;  // Shadow Breath cone, assumed 90 degrees wide
constexpr float TS_BREATH_LENGTH = 30.0f;
constexpr float TS_UNSTABLE_SHA_CLOSE = 20.0f;   // an Unstable Sha this close to Tsulong is killed first
constexpr float TS_HEAL_GROUP_SAFE_PCT = 50.0f;  // healers only heal Tsulong while nobody is below this

// --- Lei Shi ---
constexpr uint32 TOES_NPC_LEI_SHI = 62983;
constexpr uint32 TOES_NPC_ANIMATED_PROTECTOR = 62995;

constexpr uint32 TOES_SPELL_SPRAY = 123121;
constexpr uint32 TOES_SPELL_HIDE = 123244;

constexpr uint8 LS_SWAP_STACKS = 10;  // tank swap at this many Spray stacks
constexpr float LS_HIDE_REACHED = 4.0f;

// --- Sha of Fear ---
constexpr uint32 TOES_NPC_SHA_OF_FEAR = 60999;
constexpr uint32 TOES_NPC_TERROR_SPAWN = 61034;
constexpr uint32 TOES_NPC_RETURN_TO_TERRACE = 65736;

constexpr uint32 TOES_SPELL_CHAMPION_OF_LIGHT = 117866;
constexpr uint32 TOES_SPELL_OMINOUS_CACKLE_MORPH = 129147;

constexpr float SF_LIGHT_X = -1017.835f;
constexpr float SF_LIGHT_Y = -2771.984f;
constexpr float SF_LIGHT_O = 4.718282f;
constexpr float SF_LIGHT_REACHED = 2.5f;      // Champion of the Light needs 3 yards
constexpr float SF_WALL_HALF_ARC = 0.35f;     // the wall is +-30 degrees; bots aim for +-20
constexpr float SF_WALL_MIN_DIST = 6.0f;
constexpr float SF_WALL_MAX_DIST = 30.0f;
constexpr float SF_SPAWN_ENERGY_PCT = 70.0f;  // melee leave the wall for Terror Spawns only below this
constexpr float SF_BEHIND_DIST = 3.0f;
constexpr float SF_SHRINE_DIST = 100.0f;      // farther than this from the light means "at a shrine"
constexpr float SF_RETURN_SEARCH = 40.0f;

constexpr float PR_WATER_FALLBACK_RADIUS = 8.0f;
constexpr float PR_DEFILED_FALLBACK_RADIUS = 5.0f;
constexpr float PR_ORB_FALLBACK_RADIUS = 4.0f;
constexpr float PR_DRAG_MARGIN = 8.0f;  // the tank stops this far outside the water, so the protector is out too

enum class HazardKind
{
    None,
    PrDefiledGround,
    PrCorruption,
    PrWaterDrag,
    TsShadowBreath,
    TsSunbeam,
    LsHide,
    SfLight,
    SfWall,
    SfBehindSpawn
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

// Tsulong while he is friendly (day phase), else nullptr.
Creature* TsulongInDay(Player* bot);

// Healers: Tsulong in the day phase when he needs healing and nobody in the group is low, else nullptr.
Creature* TsulongToHeal(Player* bot);

// Lei Shi tank swap: this tank should take her now (the tank holding her has LS_SWAP_STACKS, this one has none).
bool LeiShiShouldTaunt(Player* bot);

// Lei Shi: true while she is on another tank and no swap is due (this tank must not taunt).
bool LeiShiBlockTaunt(Player* bot);

// Lei Shi while engaged, else nullptr.
Creature* FindLeiShi(Player* bot);

// Sha of Fear: the usable Return to Terrace next to a bot left at a shrine by Ominous Cackle, else nullptr.
Creature* SfReturnToTerrace(Player* bot);
}  // namespace MopToes

#endif
