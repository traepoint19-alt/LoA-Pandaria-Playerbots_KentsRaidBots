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
//
// Sha of Pride (71734), boss_sha_of_pride.cpp:
//   - Corrupted Prison (144574 / 144636 / 144683 / 144684): a prisoner is freed once someone stands in each of its
//     active prison cones (prison game objects in state ready / active-alternative within 15 yd), 7.15 to 10 yd from
//     the prisoner inside a 60 degree arc around the cone's fixed facing. Free bots (not the tank holding the Sha)
//     fill the cones: ranged first, then healers, then melee, then the off-tank.
//   - Gift of the Titans (146594 DPS / 144359 healer): the gifted gather on the gifted player with the lowest guid.
//   - Self Reflection: Reflections (72172) appear on players and explode a few seconds later; keep away while they
//     still glow (144784), then DPS kill them, then Manifestations of Pride (71946).
//   - Aura of Pride (146817) hurts allies close to its holder: the holder keeps away from others.
//   - Wounded Pride (144358) on the tank: the other tank takes over when it lands.
//   Not covered: Projection (its landing point is not visible to bots), Mark of Arrogance dispels, heroic.
//
// Galakras (72249), boss_galakras.cpp:
//   - Waves: DPS kill healers and buffs first: Healing Tide Totem (73094), Tidal Shaman (72958), War Banner (73088),
//     Flagbearer (72942), then the officers and the rest, nearest first within each step.
//   - Keep out of Flame Arrows fire (area trigger 146764 from Flameslingers 72353) and Poison Clouds (147706 from
//     Korgra the Snake 72456).
//   - Flames of Galakrond (147068 marks a non-tank): the fireball's damage is split by the players it hits, so the
//     other non-tanks stack on the marked player.
//   Not covered: towers, bombs, ropes and the Anti-Air Cannon (a vehicle a real player has to fire, twice, to bring
//   Galakras down), Crusher's Call, cleave facing, heroic Fixate.
//
// Iron Juggernaut (71466), boss_iron_juggernaut.cpp:
//   - Ignite Armor (144467) stacks on the tank: the other tank takes over at 3 stacks.
//   - Flame Vents (144464): non-tanks keep out of his front while he casts it.
//   - Keep away from Borer Drills (71906), Explosive Tar (71950) and Cutter Lasers (72026); the player a Cutter Laser
//     is fixated on (146325) runs from it.
//   - Crawler Mines (72050): DPS kill them on the way in; once one lands it turns clickable and detonates on the raid
//     unless somebody stomps it (spellclick). Bots stomp them: off-tank first, then melee, then ranged, one bot per
//     mine, skipping anybody still under Engulfed Explosion (144791).
//   Not covered: kiting the Cutter Laser through tar, Scatter Laser, heroic Ricochet and Mortar Barrage.
//
// Kor'kron Dark Shamans (Earthbreaker Haromm 71859, Wavebinder Kardris 71858), boss_korkron_dark_shamans.cpp:
//   - Froststorm Strike (144215) stacks on Haromm's tank: the other tank takes Haromm at 5 stacks; tanks do not
//     taunt Haromm otherwise (Kardris and the wolves are free to pick up).
//   - DPS kill the wolves (Bloodclaw 71923, Darkfang 71921) first; the shamans share health.
//   - Keep out of Foul Stream (144090, Haromm's frontal line), away from Toxic Storms (71801), Toxic Tornadoes
//     (71817), falling ash (71789) and Ashen elementals (71827, they attack anybody within 3.5 yd).
//   Not covered: Toxic Mist dispels, Foul Geyser positioning, heroic Iron Tomb / Iron Prison.
//
// General Nazgrim (71515), boss_general_nazgrim.cpp:
//   - Sundering Blow (143494) stacks on the tank: the other tank takes over at 3 stacks.
//   - DPS kill, nearest first within each step: Healing Tide Totems (71610) and Kor'kron Banners (71626); then
//     Warshamans (71773) and Arcweavers (71771); then Assassins (71772), Ironblades (71770) and Snipers (71656).
//     While Nazgrim is in Defensive Stance (143593) hitting him feeds his rage, so DPS stay on the adds.
//   - Keep away from Ravagers (71762) and Heroic Shockwave landings (71697, Aftershock comes out of them).
//   Not covered: Assassin's Mark kiting, Iron Storm, Bonecracker healing, heroic Execute / Hunter's Mark.
//
// Malkorok (71454), boss_malkorok.cpp:
//   - Arcing Smash (142815) and Breath of Y'Shaarj (142816) are cast by the Arcing Smash triggers (71455) along
//     their facing; the smash picks a trigger with players in its 60 degree arc. Everybody, tanks included, steps out
//     of a trigger's arc while it casts either.
//   - Imploding Energy: each Implosion (71470) hits the raid unless somebody stands in it. One bot per Implosion
//     stands in it: ranged first, then healers, then melee; never the tank holding Malkorok.
//   Not covered: Displaced Energy, Blood Rage positioning, heroic Essence of Y'Shaarj / Languish.
//
// Spoils of Pandaria (controller 71889), boss_spoils_of_pandaria.cpp:
//   - Players open the crates (game objects) and pull the levers; bots fight what comes out.
//   - DPS kill, nearest first within each step: the healers and summoners (Shadow Ritualist Phylactery 71392,
//     Burial Urn 71382, Zarthik Amber Priest 71397, Wise Mistweaver Spirit 71428, Setthik Wind Wielder 71405);
//     then Mogu Shadow Ritualists (71393), Srithik Bombardiers (71385), Sparks of Life (71433) and Unstable Sparks
//     (73104); then everything else.
//   - Keep out of Encapsulated Pheromones, Wind Storm, Breath of Fire, Gusting Crane Kick and Path of Blossoms
//     (area triggers 145285 / 145286 / 146222 / 146180 / 146255 of the adds that cast them).
//   Not covered: opening crates and pulling levers, Set to Blow bombs, Crimson Reconstruction interrupts.
//
// Thok the Bloodthirsty (71529), boss_thok_the_bloodthirsty.cpp:
//   - Non-tanks stand on his flanks: out of his front (Fearsome Roar 143426 and the breaths) and his back (Tail Lash
//     143428).
//   - Tank swap at 3 stacks of whichever tank debuff he is using: Fearsome Roar, then Acid Breath (143780),
//     Freezing Breath (143773) or Scorching Breath (143767) once a prisoner is freed.
//   - Blood Frenzy: the player he fixates (143445) runs from him; DPS kill the Kor'kron Jailer (71658).
//   - Keep out of Burning Blood fire (area triggers 143783).
//   Not covered: taking the Jailer's key to the cages (game objects), Icy Blood ice tombs, heroic Wrecking Ball.
//
// Siegecrafter Blackfuse (71504), boss_siegecrafter_blackfuse.cpp:
//   - Electrostatic Charge (143385) stacks on the tank: the other tank takes over at 4 stacks.
//   - DPS kill Crawler Mines (71788) and Automated Shredders (71591) before Blackfuse.
//   - The player a laser turret has Locked On (143828) runs from its target bunny (71740); everybody else keeps away
//     from the bunny and its burning trail (area triggers 143830), from Sawblades (71532) and from Crawler Mines.
//   Not covered: riding the conveyor to break the weapons, Magnetic Crush (heroic), shockwave rings.
//
// Paragons of the Klaxxi (71152-71161), boss_paragons_of_the_klaxxi.cpp:
//   - DPS break the Amber (71407) that heals a Paragon, kill Amber Parasites (71578), then the active Paragon
//     with the lowest health.
//   - The other tank taunts Kil'ruk when his tank is Gouged (143939) and Xaril at 3 Tenderizing Strikes (142929).
//   - Non-tanks leave Kil'ruk while he channels Reave (148676); everybody keeps out of Ka'roz's Whirling (143701)
//     and Caustic Amber pools (143740) and out of Canned Heat (143575).
//   Not covered: the abilities players gain from a dead Paragon, Fiery Edge beams, Aim lines, toxin colours and
//   catalysts, Death from Above, Hungry Kunchong, Eerie Fog.
//
// Garrosh Hellscream (71865), boss_garrosh_hellscream.cpp:
//   - The other tank taunts at 3 stacks of Gripping Despair (145183, empowered 145195).
//   - DPS kill Siege Engineers (71984), Farseers (71983) and Warbringers (71979) first; ranged DPS kill Desecrated
//     Weapons (72154); then Minions of Y'Shaarj (72272); in the realm of Y'Shaarj the Embodied adds (72236-72238).
//   - Everybody leaves the path of a rolling Iron Star (71985) and the Desecrated Weapon areas (144760, 144818),
//     and keeps off Sha Vortexes (72239); non-tanks keep 15 yd from Garrosh while he casts Whirling Corruption.
//   Not covered: Touch of Y'Shaarj mind control, Explosive Despair, heroic phase 4 (Malice, Bombardment, Iron Star
//   fixate), interrupts.

#ifndef PLAYERBOTS_MOPSOOSHARED_H
#define PLAYERBOTS_MOPSOOSHARED_H

#include "Define.h"
#include "ObjectGuid.h"

class Creature;
class Player;
class Unit;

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

// --- Sha of Pride ---
constexpr uint32 SOO_NPC_SHA_OF_PRIDE = 71734;
constexpr uint32 SOO_NPC_REFLECTION = 72172;
constexpr uint32 SOO_NPC_MANIFESTATION_OF_PRIDE = 71946;

constexpr uint32 SOO_SPELL_WOUNDED_PRIDE = 144358;
constexpr uint32 SOO_SPELL_GIFT_DPS = 146594;
constexpr uint32 SOO_SPELL_GIFT_HEAL = 144359;
constexpr uint32 SOO_SPELL_AURA_OF_PRIDE = 146817;
constexpr uint32 SOO_SPELL_REFLECTION_VISUAL = 144784;
constexpr uint32 SOO_SPELL_REFLECTION_EXPLODE = 144788;
constexpr uint32 SOO_SPELL_PRISON_W = 144574;
constexpr uint32 SOO_SPELL_PRISON_S = 144636;
constexpr uint32 SOO_SPELL_PRISON_E = 144683;
constexpr uint32 SOO_SPELL_PRISON_N = 144684;

constexpr float SP_PRISON_STAND = 8.5f;         // between the 7.15 yd floor and the 10 yd reach of the cone check
constexpr float SP_PRISON_GO_RANGE = 15.0f;
constexpr float SP_GIFT_STACK = 4.0f;           // the gift link checks 8 yd
constexpr float SP_AURA_SPREAD = 6.0f;          // assumed reach of Aura of Pride
constexpr float SP_REFLECTION_FALLBACK = 5.0f;

// --- Galakras ---
constexpr uint32 SOO_NPC_GALAKRAS = 72249;
constexpr uint32 SOO_NPC_FLAMESLINGER = 72353;
constexpr uint32 SOO_NPC_KORGRA = 72456;

constexpr uint32 SOO_SPELL_FLAME_ARROWS_AT = 146764;
constexpr uint32 SOO_SPELL_POISON_CLOUD_AT = 147706;
constexpr uint32 SOO_SPELL_FLAMES_MARK = 147068;

constexpr float GK_ARROWS_FALLBACK = 4.0f;
constexpr float GK_CLOUD_FALLBACK = 5.0f;
constexpr float GK_FLAMES_STACK = 3.0f;
constexpr float GK_RANGE = 200.0f;

// --- Iron Juggernaut ---
constexpr uint32 SOO_NPC_IRON_JUGGERNAUT = 71466;
constexpr uint32 SOO_NPC_CRAWLER_MINE = 72050;
constexpr uint32 SOO_NPC_BORER_DRILL = 71906;
constexpr uint32 SOO_NPC_EXPLOSIVE_TAR = 71950;
constexpr uint32 SOO_NPC_CUTTER_LASER = 72026;

constexpr uint32 SOO_SPELL_IGNITE_ARMOR = 144467;
constexpr uint32 SOO_SPELL_FLAME_VENTS = 144464;
constexpr uint32 SOO_SPELL_CUTTER_FIXATE = 146325;
constexpr uint32 SOO_SPELL_ENGULFED_EXPLOSION = 144791;
constexpr uint32 SOO_SPELL_BORER_DRILL_AT = 144220;
constexpr uint32 SOO_SPELL_EXPLOSIVE_TAR_AT = 144525;
constexpr uint32 SOO_SPELL_CUTTER_LASER_AT = 144576;

constexpr uint32 IJ_SWAP_STACKS = 3;
constexpr float IJ_VENTS_HALF_ANGLE = 0.5236f;  // assumed 60 degree cone
constexpr float IJ_VENTS_LENGTH = 25.0f;
constexpr float IJ_GROUND_FALLBACK = 4.0f;
constexpr float IJ_FIXATE_RUN = 10.0f;
constexpr float IJ_CLICK_RANGE = 2.5f;

// --- Kor'kron Dark Shamans ---
constexpr uint32 SOO_NPC_HAROMM = 71859;
constexpr uint32 SOO_NPC_KARDRIS = 71858;
constexpr uint32 SOO_NPC_DARKFANG = 71921;
constexpr uint32 SOO_NPC_BLOODCLAW = 71923;
constexpr uint32 SOO_NPC_TOXIC_STORM = 71801;
constexpr uint32 SOO_NPC_TOXIC_TORNADO = 71817;
constexpr uint32 SOO_NPC_FALLING_ASH = 71789;
constexpr uint32 SOO_NPC_ASHEN_ELEMENTAL = 71827;

constexpr uint32 SOO_SPELL_FROSTSTORM_STRIKE = 144215;
constexpr uint32 SOO_SPELL_FOUL_STREAM = 144090;
constexpr uint32 SOO_SPELL_TOXIC_STORM_AURA = 144006;
constexpr uint32 SOO_SPELL_TOXIC_TORNADO = 144029;
constexpr uint32 SOO_SPELL_FALLING_ASH_EFF = 143987;

constexpr uint32 DS_SWAP_STACKS = 5;
constexpr float DS_STREAM_HALF_ANGLE = 0.2f;    // assumed width of the stream
constexpr float DS_STREAM_LENGTH = 40.0f;
constexpr float DS_STORM_FALLBACK = 8.0f;
constexpr float DS_TORNADO_FALLBACK = 4.0f;
constexpr float DS_ASH_FALLBACK = 6.0f;
constexpr float DS_ELEMENTAL_AVOID = 5.0f;      // they attack within 3.5 yd

// --- General Nazgrim ---
constexpr uint32 SOO_NPC_NAZGRIM = 71515;
constexpr uint32 SOO_NPC_RAVAGER = 71762;
constexpr uint32 SOO_NPC_HEROIC_SHOCKWAVE = 71697;

constexpr uint32 SOO_SPELL_SUNDERING_BLOW = 143494;
constexpr uint32 SOO_SPELL_DEFENSIVE_STANCE = 143593;
constexpr uint32 SOO_SPELL_RAVAGER_EFF = 143873;

constexpr uint32 NZ_SWAP_STACKS = 3;
constexpr float NZ_RAVAGER_FALLBACK = 5.0f;
constexpr float NZ_SHOCKWAVE_AVOID = 10.0f;     // assumed reach of the Aftershock cones

// --- Malkorok ---
constexpr uint32 SOO_NPC_MALKOROK = 71454;
constexpr uint32 SOO_NPC_ARCING_SMASH = 71455;
constexpr uint32 SOO_NPC_IMPLOSION = 71470;

constexpr uint32 SOO_SPELL_ARCING_SMASH = 142815;
constexpr uint32 SOO_SPELL_BREATH_OF_YSHAARJ = 142816;

constexpr float MK_ARC_HALF_ANGLE = 0.5236f;    // HasInArc(M_PI / 3) in the trigger selection
constexpr float MK_ARC_LENGTH = 70.0f;

// --- Spoils of Pandaria ---
constexpr uint32 SOO_NPC_SPOILS = 71889;

constexpr float SP_GROUND_FALLBACK = 5.0f;

// --- Thok the Bloodthirsty ---
constexpr uint32 SOO_NPC_THOK = 71529;
constexpr uint32 SOO_NPC_KORKRON_JAILER = 71658;

constexpr uint32 SOO_SPELL_FEARSOME_ROAR = 143426;
constexpr uint32 SOO_SPELL_ACID_BREATH = 143780;
constexpr uint32 SOO_SPELL_FREEZING_BREATH = 143773;
constexpr uint32 SOO_SPELL_SCORCHING_BREATH = 143767;
constexpr uint32 SOO_SPELL_THOK_FIXATE = 143445;
constexpr uint32 SOO_SPELL_BURNING_BLOOD_AT = 143783;

constexpr uint32 TK_SWAP_STACKS = 3;
constexpr float TK_CONE_HALF_ANGLE = 0.7854f;   // assumed 90 degree front and back cones
constexpr float TK_CONE_LENGTH = 20.0f;
constexpr float TK_FIXATE_RUN = 20.0f;
constexpr float TK_FIRE_FALLBACK = 4.0f;

// --- Siegecrafter Blackfuse ---
constexpr uint32 SOO_NPC_BLACKFUSE = 71504;
constexpr uint32 SOO_NPC_SHREDDER = 71591;
constexpr uint32 SOO_NPC_SAWBLADE = 71532;
constexpr uint32 SOO_NPC_LASER_TARGET = 71740;
constexpr uint32 SOO_NPC_SIEGE_MINE = 71788;

constexpr uint32 SOO_SPELL_ELECTROSTATIC_CHARGE = 143385;
constexpr uint32 SOO_SPELL_LOCKED_ON = 143828;
constexpr uint32 SOO_SPELL_LASER_GROUND_AT = 143830;
constexpr uint32 SOO_SPELL_SAWBLADE_AT = 143329;

constexpr uint32 BF_SWAP_STACKS = 4;
constexpr float BF_LOCKED_RUN = 12.0f;
constexpr float BF_BUNNY_AVOID = 6.0f;
constexpr float BF_MINE_AVOID = 6.0f;
constexpr float BF_GROUND_FALLBACK = 3.0f;

// --- Paragons of the Klaxxi ---
constexpr uint32 SOO_NPC_KILRUK = 71161;
constexpr uint32 SOO_NPC_XARIL = 71157;
constexpr uint32 SOO_NPC_KAZTIK = 71156;
constexpr uint32 SOO_NPC_KORVEN = 71155;
constexpr uint32 SOO_NPC_IYYOKUK = 71160;
constexpr uint32 SOO_NPC_KAROZ = 71154;
constexpr uint32 SOO_NPC_SKEER = 71152;
constexpr uint32 SOO_NPC_RIKKAL = 71158;
constexpr uint32 SOO_NPC_HISEK = 71153;
constexpr uint32 SOO_NPC_KLAXXI_AMBER = 71407;
constexpr uint32 SOO_NPC_AMBER_PARASITE = 71578;

constexpr uint32 SOO_SPELL_GOUGE = 143939;
constexpr uint32 SOO_SPELL_TENDERIZING_STRIKES = 142929;
constexpr uint32 SOO_SPELL_REAVE = 148676;
constexpr uint32 SOO_SPELL_WHIRLING = 143701;
constexpr uint32 SOO_SPELL_CAUSTIC_AMBER = 143740;
constexpr uint32 SOO_SPELL_CANNED_HEAT_AT = 143575;

constexpr uint32 PK_TENDERIZE_SWAP_STACKS = 3;
constexpr float PK_REAVE_AVOID = 14.0f;
constexpr float PK_GROUND_FALLBACK = 5.0f;

// --- Garrosh Hellscream ---
constexpr uint32 SOO_NPC_GARROSH = 71865;
constexpr uint32 SOO_NPC_SIEGE_ENGINEER = 71984;
constexpr uint32 SOO_NPC_WARBRINGER = 71979;
constexpr uint32 SOO_NPC_FARSEER = 71983;
constexpr uint32 SOO_NPC_DESECRATED_WEAPON = 72154;
constexpr uint32 SOO_NPC_DESECRATED_WEAPON_EMP = 72198;
constexpr uint32 SOO_NPC_IRON_STAR = 71985;
constexpr uint32 SOO_NPC_SHA_VORTEX = 72239;
constexpr uint32 SOO_NPC_EMBODIED_DESPAIR_G = 72238;
constexpr uint32 SOO_NPC_EMBODIED_FEAR = 72237;
constexpr uint32 SOO_NPC_EMBODIED_DOUBT = 72236;
constexpr uint32 SOO_NPC_MINION_OF_YSHAARJ = 72272;

constexpr uint32 SOO_SPELL_GRIPPING_DESPAIR = 145183;
constexpr uint32 SOO_SPELL_EMP_GRIPPING_DESPAIR = 145195;
constexpr uint32 SOO_SPELL_DESECRATED_AT = 144760;
constexpr uint32 SOO_SPELL_EMP_DESECRATED_AT = 144818;
constexpr uint32 SOO_SPELL_WHIRLING_CORRUPTION = 144985;
constexpr uint32 SOO_SPELL_EMP_WHIRLING_CORRUPTION = 145037;

constexpr uint32 GH_SWAP_STACKS = 3;
constexpr float GH_STAR_HALF_WIDTH = 6.0f;
constexpr float GH_STAR_PATH = 120.0f;
constexpr float GH_WEAPON_FALLBACK = 10.0f;
constexpr float GH_VORTEX_AVOID = 6.0f;
constexpr float GH_WHIRL_AVOID = 15.0f;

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
    NrSoak,
    SpPrison,
    SpReflection,
    SpSpread,
    SpGift,
    GkGround,
    GkStack,
    IjCone,
    IjGround,
    IjKite,
    DsLine,
    DsGround,
    NzGround,
    MkCone,
    MkSoak,
    SpoilsGround,
    TkKite,
    TkGround,
    TkFlank,
    BfKite,
    BfGround,
    PkReave,
    PkGround,
    GhStar,
    GhGround,
    GhWhirl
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

// Sha of Pride: the Sha while engaged, else nullptr; tank swap / taunt block on Wounded Pride.
Creature* FindShaOfPride(Player* bot);
bool PrideShouldTaunt(Player* bot);
bool PrideBlockTaunt(Player* bot);

// Iron Juggernaut: the Juggernaut while engaged, else nullptr; tank swap / taunt block on Ignite Armor.
Creature* FindIronJuggernaut(Player* bot);
bool JuggernautShouldTaunt(Player* bot);
bool JuggernautBlockTaunt(Player* bot);

// Kor'kron Dark Shamans: Haromm while engaged, else nullptr; tank swap / taunt block on Froststorm Strike.
Creature* FindHaromm(Player* bot);
bool ShamansShouldTaunt(Player* bot);
bool ShamansBlockTaunt(Player* bot, Unit* currentTarget);

// General Nazgrim: Nazgrim while engaged, else nullptr; tank swap / taunt block on Sundering Blow.
Creature* FindNazgrim(Player* bot);
bool NazgrimShouldTaunt(Player* bot);
bool NazgrimBlockTaunt(Player* bot);

// Thok: Thok while engaged, else nullptr; tank swap / taunt block on his tank debuffs.
Creature* FindThok(Player* bot);
bool ThokShouldTaunt(Player* bot);
bool ThokBlockTaunt(Player* bot);

// Siegecrafter Blackfuse: Blackfuse while engaged, else nullptr; tank swap / taunt block on Electrostatic Charge.
Creature* FindBlackfuse(Player* bot);
bool BlackfuseShouldTaunt(Player* bot);
bool BlackfuseBlockTaunt(Player* bot);

// Paragons of the Klaxxi: true while any Paragon is engaged; the Paragon this tank should taunt now (Gouge or
// Tenderizing Strikes on the other tank), and whether a taunt on the current target must wait.
bool ParagonsEngaged(Player* bot);
Creature* ParagonToTaunt(Player* bot);
bool ParagonsBlockTaunt(Player* bot, Unit* currentTarget);

// Garrosh Hellscream: Garrosh while engaged, else nullptr; tank swap / taunt block on Gripping Despair.
Creature* FindGarrosh(Player* bot);
bool GarroshShouldTaunt(Player* bot);
bool GarroshBlockTaunt(Player* bot);

// The unit this bot should walk to and click now (a Norushen Purifying Light orb, an Iron Juggernaut Crawler Mine),
// else nullptr.
Creature* ClickTarget(Player* bot);
}  // namespace MopSoo

#endif
