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
//
// Horridon (68476), boss_horridon.cpp:
//   - Triple Puncture (136767) stacks on his target: the other tank takes him at HD_SWAP_STACKS once its own stacks
//     are gone; tanks do not taunt him otherwise.
//   - Double Swipe (136739 front / 136740 back): non-tanks step out of both cones while he casts it.
//   - Keep out of Sand Traps (69346, radius 1.24 x scale), Living Poison (69313), Frozen Orbs (69268) and Lightning
//     Nova Totems (69215).
//   - DPS: the Zandalari Dinomancer (69221) once he jumps down, then Lightning Nova Totems, Venomous Effusions,
//     Venom Priests, Wastewalkers, Frozen Warlords, Beast Shamans, then the other adds.
//   - Orb of Control (go 218193 / 218374 / 218375 / 218376, dropped by the Dinomancer): the DPS bot closest to it
//     walks over and uses it, which stuns Horridon at the door.
//   Not covered: Charge (Horridon follows a random caster, nothing to dodge), heroic Direhorn Spirit.
//
// Council of Elders (Kazra'jin 69134, Sul 69078, Malakk 69131, Mar'li 69132), boss_council_of_elders.cpp:
//   - DPS: a Blessed Loa Spirit (69480, heals a councillor) or Shadowed Loa Spirit (69548, kills its marked player)
//     first; then the councillor Gara'jal possesses (aura 136442); else the nearest councillor. Nobody hits
//     Kazra'jin while Overload (137149) reflects damage.
//   - Keep out of Quicksand: an unselectable Living Sand (69153), radius 7.
//   - Malakk's Frigid Assault (136903) stuns at 15 stacks: the other tank takes him at CE_SWAP_STACKS; tanks do not
//     taunt Malakk otherwise.
//   Not covered: Frostbite / Biting Cold positioning, Reckless Charge lines, heroic Twisted Fate.
//
// Tortos (67977), boss_tortos.cpp:
//   - Rockfall (npc 68219): keep out of the circle until the rock lands.
//   - Whirl Turtles (67966) spin through the room (aura 133974): keep away from a spinning one.
//   - At 5% a turtle hides in its shell (133971). One melee DPS (the one closest to it) stands behind it, facing
//     Tortos, and kicks it (Kick Shell 134031, cast triggered: the turtle flies 80 yards along the kicker's facing);
//     the shell hits Tortos and interrupts Furious Stone Breath.
//   Not covered: interrupting Quake Stomp (left to the class interrupts), the Vampiric Cave Bats (normal combat),
//   heroic Humming Crystal.
//
// Megaera (heads: Flaming 70212, Frozen 70235, Venomous 70247), boss_megaera.cpp:
//   - Keep out of Cinders pools (70432), Icy Ground (70446, radius 8.2) and away from the Torrent of Ice (70439).
//     The Torrent's target (aura 139857) keeps running away from it.
//   - Acid Rain (70435) hurts less with distance from its marker: ranged and healers keep MG_ACID_SAFE away.
//   - DPS: the attackable head with the least health, so one head at a time goes down.
//   Not covered: the per-head tank swaps (Ignite Flesh, Arctic Freeze, Rot Armor), Rampage, heroic Arcane Head and
//   Nether Wyrms.
//
// Ji-Kun (69712), boss_jikun.cpp:
//   - Talon Rake (134366) stacks on her target: the other tank takes her at JK_SWAP_STACKS once its own stacks are
//     gone; tanks do not taunt her otherwise.
//   - Pools of Feed (68188) on the platform: keep out.
//   - DPS: a Juvenile (70095) that reaches the platform first, then Ji-Kun.
//   Not covered: the nest teams (bots cannot use the Daedalian Wings or jump down to the nests), Down Draft (its push
//   only moves real clients), Feed Young globules.
//
// Durumu the Forgotten (68036), boss_durumu.cpp:
//   - Hard Stare hits his target every 13 s; the other tank takes him at DU_SWAP_STACKS Serious Wound (133767)
//     stacks once its own stacks are gone; tanks do not taunt him otherwise.
//   - Lingering Gaze: the Appraising Eye (67858) marks players (134626); a marked bot moves DU_SPREAD away from the
//     others so its pool lands clear of them, and everybody keeps out of the pools (area trigger 133793).
//   - Force of Will: the Mind Eye (67875) faces a player (aura 136932) and knocks back everybody in front of it when
//     the aura ends; everybody, the target included, steps out of its front cone.
//   - Light Spectrum: the Red, Blue and Yellow Eyes (67855 / 67854 / 67856) beam a player each (134123 / 134122 /
//     134124); the beam is a 55 degree cone that hurts every other player in it. The red and blue beam holders walk
//     to the far side of the nearest living fog of their colour (Crimson Fog 69050 / Azure Fog 69052) so the beam
//     reveals it; everybody else keeps out of the beams; the DPS kill revealed fogs.
//   - Disintegration Beam (maze): Durumu sweeps a killing beam counter-clockwise round the room; a bot the beam is
//     about to reach runs DU_MAZE_LEAD radians ahead of it.
//   Not covered: the maze's dark Eye Sore cones (bots only outrun the beam), blocking Life Drain from the Hungry Eye,
//   heroic Ice Walls, Amber fog and Dark Parasite.
//
// Primordius (69017), boss_primordius.cpp:
//   - Malformed Blood (136050) stacks on his target every 15 s: the other tank takes him at PR_SWAP_STACKS once its
//     own stacks are gone; tanks do not taunt him otherwise.
//   - Living Fluids (69069) walk to him and mutate him on arrival: the DPS kill them first, nearest first.
//   - A dead Fluid leaves a Mutagenic Pool (area trigger 136049 on an AT stalker 69081, one use in 10-player, three
//     in 25-player). The non-tanks closest to it who are not yet Fully Mutated (140546) walk in for a mutation; a
//     Fully Mutated player never takes another one (it would be a harmful one).
//   - Acidic Spines (136218) and Erupting Pustules (136246) hit ranged players with splash: while he has either,
//     ranged and healers keep PR_SPREAD apart.
//   Not covered: Volatile Pools (left alone), Caustic Gas soaking (melee already stand together), Volatile Pathogen
//   (left to the healers), heroic Viscous Horrors and Black Blood.
//
// Dark Animus (69427), boss_dark_animus.cpp:
//   - DPS: the smallest active golem first (Anima Golem 69701, then Large 69700, then Massive 69699), then Dark
//     Animus. A dormant golem is immune, so only the woken ones count.
//   - Crimson Wake (69951, from the Large golems) fixates a player (138486): that player kites it DA_WAKE_KITE away,
//     everybody else keeps DA_WAKE_AVOID away.
//   - Explosive Slam (138569) stacks on the Massive golem's target: the other tank takes it at DA_SWAP_STACKS once its
//     own stacks are gone; a tank whose target is the Massive golem does not taunt it otherwise.
//   - Interrupting Jolt (138763) hurts whoever is casting when it lands: every bot stops casting while he casts it.
//   Not covered: Anima Ring (the rooted tank cannot dodge the orbs), Anima Font, Matter Swap dispels, heroic
//   Empower Golem.
//
// Iron Qon (68078, riding Ro'shak 68079, then Quet'zal 68080, then Dam'ren 68081), boss_iron_qon.cpp:
//   - Impale (134691) stacks on the active quilen's target: the other tank takes the quilen at IQ_SWAP_STACKS once its
//     own stacks are gone; a tank whose target is that quilen does not taunt it otherwise.
//   - Throw Spear: the spear (68480) sends waves of Burning Cinders / Storm Cloud / Frozen Blood (area triggers
//     134758 / 136421 / 136451) across the floor: keep out of them.
//   - Dead Zone: Dam'ren shields two of his sides (area triggers 135199 left, 135223 right, 135225 back, 135361 front;
//     90 degree cones from his facing); everybody steps out of the shielded sides.
//   Not covered: soaking Unleashed Flame, Quet'zal's Windstorm and Arcing Lightning, Dam'ren's Freeze, the last phase's
//   quilen pathing and Fist Smash.
//
// Twin Consorts (Lu'lin 68905, Suen 68904), boss_twin_consorts.cpp:
//   - Fan of Flames (137408) stacks on Suen's target: the other tank takes her at TC_SWAP_STACKS once its own stacks
//     are gone; a tank whose target is Suen does not taunt her otherwise.
//   - Keep out of Flames of Passion (area triggers 137416 left by Suen's charge), away from the drifting Moon Lotus
//     waves (69340) and from a blooming Moon Lotus (69456 with 137192).
//   Not covered: Tidal Force (its wave faces a random way from a trigger), Crashing Stars, Beast of Nightmares (only
//   its target can hit it), Ice Comets / Light of Day soaking, the Celestial spirits.
//
// Lei Shen (68397), boss_lei_shen.cpp:
//   - Decapitate (134912, then the 135000 mark) on his target: the hit loses 2.5% per yard up to 75% at 30 yards.
//     The marked tank runs LS_DECAPITATE_RUN away from him and the other tank takes him. Fusion Slash (136478) in
//     the second phase is swapped the same way. Tanks do not taunt him otherwise.
//   - Crashing Thunder patches (area triggers 135150): keep out.
//   - Lightning Whip: while he channels it (136845 / 136850) non-tanks keep out of the line in front of him.
//   Not covered: the conduits (Static Shock soaking, Diffusion Chain, Overcharge, Bouncing Bolt), Thunderstruck,
//   Ball Lightning, the intermission's Overloaded Circuits and Violent Gale Winds, heroic Helm of Command.

#ifndef PLAYERBOTS_MOPTOTSHARED_H
#define PLAYERBOTS_MOPTOTSHARED_H

#include "Define.h"
#include "ObjectGuid.h"

class Creature;
class GameObject;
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

// --- Horridon ---
constexpr uint32 TOT_NPC_HORRIDON = 68476;
constexpr uint32 TOT_NPC_DINOMANCER = 69221;
constexpr uint32 TOT_NPC_SAND_TRAP = 69346;
constexpr uint32 TOT_NPC_LIVING_POISON = 69313;
constexpr uint32 TOT_NPC_VENOMOUS_EFFUSION = 69314;
constexpr uint32 TOT_NPC_FROZEN_ORB = 69268;
constexpr uint32 TOT_NPC_LIGHTNING_NOVA_TOTEM = 69215;
constexpr uint32 TOT_NPC_VENOM_PRIEST = 69164;
constexpr uint32 TOT_NPC_WASTEWALKER = 69175;
constexpr uint32 TOT_NPC_FROZEN_WARLORD = 69178;
constexpr uint32 TOT_NPC_BEAST_SHAMAN = 69176;

constexpr uint32 TOT_GO_ORB_OF_CONTROL_FARRAKI = 218193;
constexpr uint32 TOT_GO_ORB_OF_CONTROL_GURUBASHI = 218374;
constexpr uint32 TOT_GO_ORB_OF_CONTROL_DRAKKARI = 218375;
constexpr uint32 TOT_GO_ORB_OF_CONTROL_AMANI = 218376;

constexpr uint32 TOT_SPELL_TRIPLE_PUNCTURE = 136767;
constexpr uint32 TOT_SPELL_DOUBLE_SWIPE = 136741;
constexpr uint32 TOT_SPELL_DOUBLE_SWIPE_FRONT = 136739;
constexpr uint32 TOT_SPELL_LIVING_POISON = 136646;
constexpr uint32 TOT_SPELL_FROZEN_BOLT = 136573;
constexpr uint32 TOT_SPELL_LIGHTNING_NOVA = 136490;

constexpr uint8 HD_SWAP_STACKS = 9;
constexpr float HD_SWIPE_HALF_ANGLE = 0.7854f;  // assumed 90 degree cones front and back
constexpr float HD_SWIPE_FALLBACK_LENGTH = 15.0f;
constexpr float HD_SAND_TRAP_PER_SCALE = 1.24f;
constexpr float HD_POISON_FALLBACK_RADIUS = 4.0f;
constexpr float HD_FROZEN_FALLBACK_RADIUS = 5.0f;
constexpr float HD_NOVA_FALLBACK_RADIUS = 8.0f;
constexpr float HD_ORB_USE_DIST = 4.0f;

// --- Council of Elders ---
constexpr uint32 TOT_NPC_KAZRAJIN = 69134;
constexpr uint32 TOT_NPC_SUL = 69078;
constexpr uint32 TOT_NPC_MALAKK = 69131;
constexpr uint32 TOT_NPC_MARLI = 69132;
constexpr uint32 TOT_NPC_LIVING_SAND = 69153;
constexpr uint32 TOT_NPC_BLESSED_LOA_SPIRIT = 69480;
constexpr uint32 TOT_NPC_SHADOWED_LOA_SPIRIT = 69548;

constexpr uint32 TOT_SPELL_POSSESSED = 136442;
constexpr uint32 TOT_SPELL_OVERLOAD = 137149;
constexpr uint32 TOT_SPELL_FRIGID_ASSAULT_STACK = 136903;

constexpr uint8 CE_SWAP_STACKS = 10;
constexpr float CE_QUICKSAND_RADIUS = 7.0f;

// --- Tortos ---
constexpr uint32 TOT_NPC_TORTOS = 67977;
constexpr uint32 TOT_NPC_WHIRL_TURTLE = 67966;
constexpr uint32 TOT_NPC_ROCKFALL = 68219;

constexpr uint32 TOT_SPELL_SPINNING_SHELL_VISUAL = 133974;
constexpr uint32 TOT_SPELL_SHELL_BLOCK = 133971;
constexpr uint32 TOT_SPELL_KICK_SHELL = 134031;
constexpr uint32 TOT_SPELL_ROCKFALL_LARGE_AOE = 134476;

constexpr float TT_ROCKFALL_FALLBACK_RADIUS = 5.0f;
constexpr float TT_SPIN_AVOID = 6.0f;
constexpr float TT_KICK_BEHIND = 2.5f;  // the kicker stands this far behind the shell

// --- Megaera ---
constexpr uint32 TOT_NPC_FLAMING_HEAD = 70212;
constexpr uint32 TOT_NPC_FROZEN_HEAD = 70235;
constexpr uint32 TOT_NPC_VENOMOUS_HEAD = 70247;
constexpr uint32 TOT_NPC_CINDERS = 70432;
constexpr uint32 TOT_NPC_TORRENT_OF_ICE = 70439;
constexpr uint32 TOT_NPC_ICY_GROUND = 70446;
constexpr uint32 TOT_NPC_ACID_RAIN = 70435;

constexpr uint32 TOT_SPELL_CINDERS_DMG = 139836;
constexpr uint32 TOT_SPELL_TORRENT_OF_ICE_TARGET = 139857;

constexpr float MG_CINDERS_FALLBACK_RADIUS = 5.0f;
constexpr float MG_ICY_GROUND_RADIUS = 8.2f;
constexpr float MG_TORRENT_AVOID = 8.0f;
constexpr float MG_TORRENT_KITE = 12.0f;
constexpr float MG_ACID_SAFE = 10.0f;

// --- Ji-Kun ---
constexpr uint32 TOT_NPC_JIKUN = 69712;
constexpr uint32 TOT_NPC_POOL_OF_FEED = 68188;
constexpr uint32 TOT_NPC_JIKUN_JUVENILE = 70095;

constexpr uint32 TOT_SPELL_TALON_RAKE = 134366;
constexpr uint32 TOT_SPELL_FEED_POOL_DMG = 138319;

constexpr uint8 JK_SWAP_STACKS = 2;
constexpr float JK_POOL_FALLBACK_RADIUS = 4.0f;

// --- Durumu the Forgotten ---
constexpr uint32 TOT_NPC_DURUMU = 68036;
constexpr uint32 TOT_NPC_MIND_EYE = 67875;
constexpr uint32 TOT_NPC_APPRAISING_EYE = 67858;
constexpr uint32 TOT_NPC_RED_EYE = 67855;
constexpr uint32 TOT_NPC_BLUE_EYE = 67854;
constexpr uint32 TOT_NPC_YELLOW_EYE = 67856;
constexpr uint32 TOT_NPC_CRIMSON_FOG = 69050;
constexpr uint32 TOT_NPC_AZURE_FOG = 69052;

constexpr uint32 TOT_SPELL_SERIOUS_WOUND = 133767;
constexpr uint32 TOT_SPELL_LINGERING_GAZE_MARK = 134626;
constexpr uint32 TOT_SPELL_LINGERING_GAZE_AT = 133793;
constexpr uint32 TOT_SPELL_FORCE_OF_WILL = 136932;
constexpr uint32 TOT_SPELL_INFRARED_FOCUS = 134123;
constexpr uint32 TOT_SPELL_BLUE_RAYS_FOCUS = 134122;
constexpr uint32 TOT_SPELL_BRIGHT_LIGHT_FOCUS = 134124;
constexpr uint32 TOT_SPELL_DISINTEGRATION_PRECAST = 134169;
constexpr uint32 TOT_SPELL_DISINTEGRATION_BEAM = 133776;

constexpr uint8 DU_SWAP_STACKS = 5;               // assumed: Serious Wound stacks at which the tanks swap
constexpr float DU_GAZE_POOL_RADIUS = 6.0f;       // assumed pool radius (the area trigger carries none we can read)
constexpr float DU_SPREAD = 8.0f;
constexpr float DU_FORCE_HALF_ANGLE = 0.5236f;    // assumed 60 degree knockback cone
constexpr float DU_FORCE_LENGTH = 50.0f;
constexpr float DU_BEAM_HALF_ANGLE = 0.48f;       // sat_optic_spectrum: HasInArc(55 degrees)
constexpr float DU_BEAM_LENGTH = 80.0f;
constexpr float DU_FOG_BEYOND = 5.0f;             // the beam holder stands this far past its fog, seen from the eye
constexpr float DU_MAZE_DANGER = 0.6f;            // radians ahead of the disintegration beam that count as in danger
constexpr float DU_MAZE_LEAD = 1.1f;              // radians ahead of the beam the bot runs to

// --- Primordius ---
constexpr uint32 TOT_NPC_PRIMORDIUS = 69017;
constexpr uint32 TOT_NPC_LIVING_FLUID = 69069;
constexpr uint32 TOT_NPC_PRIMORDIUS_AT_STALKER = 69081;

constexpr uint32 TOT_SPELL_MALFORMED_BLOOD = 136050;
constexpr uint32 TOT_SPELL_MUTAGENIC_POOL = 136049;
constexpr uint32 TOT_SPELL_FULLY_MUTATED = 140546;
constexpr uint32 TOT_SPELL_ACIDIC_SPINES = 136218;
constexpr uint32 TOT_SPELL_ACIDIC_SPINES_DMG = 136220;
constexpr uint32 TOT_SPELL_ERUPTING_PUSTULES = 136246;

constexpr uint32 PR_POOL_USES_10 = 1;   // players one Mutagenic Pool mutates in 10-player
constexpr uint32 PR_POOL_USES_25 = 3;   // and in 25-player
constexpr uint8 PR_SWAP_STACKS = 6;           // assumed: Malformed Blood stacks at which the tanks swap
constexpr float PR_SPREAD_FALLBACK = 5.0f;
constexpr float PR_POOL_REACH = 1.5f;         // close enough to the pool's centre
constexpr float PR_POOL_SEARCH = 30.0f;

// --- Dark Animus ---
constexpr uint32 TOT_NPC_DARK_ANIMUS = 69427;
constexpr uint32 TOT_NPC_ANIMA_GOLEM = 69701;
constexpr uint32 TOT_NPC_LARGE_ANIMA_GOLEM = 69700;
constexpr uint32 TOT_NPC_MASSIVE_ANIMA_GOLEM = 69699;
constexpr uint32 TOT_NPC_CRIMSON_WAKE = 69951;

constexpr uint32 TOT_SPELL_CRIMSON_WAKE_FIXATE = 138486;
constexpr uint32 TOT_SPELL_EXPLOSIVE_SLAM = 138569;
constexpr uint32 TOT_SPELL_INTERRUPTING_JOLT = 138763;

constexpr uint8 DA_SWAP_STACKS = 4;     // assumed: Explosive Slam stacks at which the tanks swap the Massive golem
constexpr float DA_WAKE_KITE = 10.0f;
constexpr float DA_WAKE_AVOID = 6.0f;

// --- Iron Qon ---
constexpr uint32 TOT_NPC_IRON_QON = 68078;
constexpr uint32 TOT_NPC_ROSHAK = 68079;
constexpr uint32 TOT_NPC_QUETZAL = 68080;
constexpr uint32 TOT_NPC_DAMREN = 68081;
constexpr uint32 TOT_NPC_IRON_SPEAR = 68480;

constexpr uint32 TOT_SPELL_IMPALE = 134691;
constexpr uint32 TOT_SPELL_BURNING_CINDERS_AT = 134758;
constexpr uint32 TOT_SPELL_STORM_CLOUD_AT = 136421;
constexpr uint32 TOT_SPELL_FROZEN_BLOOD_AT = 136451;
constexpr uint32 TOT_SPELL_DEAD_ZONE_LEFT = 135199;
constexpr uint32 TOT_SPELL_DEAD_ZONE_RIGHT = 135223;
constexpr uint32 TOT_SPELL_DEAD_ZONE_BACK = 135225;
constexpr uint32 TOT_SPELL_DEAD_ZONE_FRONT = 135361;

constexpr uint8 IQ_SWAP_STACKS = 2;          // assumed: Impale stacks at which the tanks swap
constexpr float IQ_SPEAR_GROUND_RADIUS = 3.0f;  // assumed radius of a wave patch
constexpr float IQ_DEAD_ZONE_HALF_ANGLE = 0.7854f;
constexpr float IQ_DEAD_ZONE_LENGTH = 40.0f;

// --- Twin Consorts ---
constexpr uint32 TOT_NPC_LULIN = 68905;
constexpr uint32 TOT_NPC_SUEN = 68904;
constexpr uint32 TOT_NPC_MOON_LOTUS = 69456;
constexpr uint32 TOT_NPC_MOON_LOTUS_WAVE = 69340;

constexpr uint32 TOT_SPELL_FAN_OF_FLAMES = 137408;
constexpr uint32 TOT_SPELL_FLAMES_OF_PASSION_AT = 137416;
constexpr uint32 TOT_SPELL_MOON_LOTUS_BLOOM_AURA = 137192;

constexpr uint8 TC_SWAP_STACKS = 2;             // assumed: Fan of Flames stacks at which the tanks swap
constexpr float TC_PASSION_RADIUS = 4.0f;       // assumed radius of a Flames of Passion patch
constexpr float TC_LOTUS_WAVE_AVOID = 5.0f;
constexpr float TC_LOTUS_BLOOM_AVOID = 6.0f;

// --- Lei Shen ---
constexpr uint32 TOT_NPC_LEI_SHEN = 68397;

constexpr uint32 TOT_SPELL_DECAPITATE = 134912;
constexpr uint32 TOT_SPELL_DECAPITATE_MARK = 135000;
constexpr uint32 TOT_SPELL_FUSION_SLASH = 136478;
constexpr uint32 TOT_SPELL_CRASHING_THUNDER_AT = 135150;
constexpr uint32 TOT_SPELL_LIGHTNING_WHIP_SELECTOR = 136845;
constexpr uint32 TOT_SPELL_LIGHTNING_WHIP = 136850;

constexpr float LS_DECAPITATE_RUN = 32.0f;
constexpr float LS_THUNDER_RADIUS = 5.0f;     // assumed radius of a Crashing Thunder patch
constexpr float LS_WHIP_HALF_ANGLE = 0.35f;   // assumed: the whip is a line, ~20 degrees either side
constexpr float LS_WHIP_LENGTH = 60.0f;

enum class HazardKind
{
    None,
    JrOrbKite,
    JrFissure,
    JrWater,
    HdSwipe,
    HdGround,
    CeQuicksand,
    TtGround,
    TtKickSpot,
    MgGround,
    MgTorrent,
    JkPool,
    DuMaze,
    DuForce,
    DuBeam,
    DuFogSpot,
    DuGround,
    PrPool,
    PrSpread,
    DaWake,
    IqGround,
    IqDeadZone,
    TcGround,
    LsDecapitate,
    LsWhip,
    LsGround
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

// Horridon tank swap / taunt block, as for Jin'rokh.
bool HorridonShouldTaunt(Player* bot);
bool HorridonBlockTaunt(Player* bot);

// Council of Elders: Malakk tank swap / taunt block, as for Jin'rokh.
bool MalakkShouldTaunt(Player* bot);
bool MalakkBlockTaunt(Player* bot);

// Malakk while the council is engaged, else nullptr.
Creature* FindMalakk(Player* bot);

// Tortos: the shelled turtle this bot should kick (it is the melee DPS closest to it), else nullptr.
Creature* TortosShellForBot(Player* bot);

// Tortos while engaged, else nullptr.
Creature* FindTortos(Player* bot);

// Ji-Kun tank swap / taunt block, as for Jin'rokh.
bool JikunShouldTaunt(Player* bot);
bool JikunBlockTaunt(Player* bot);

// Ji-Kun while engaged, else nullptr.
Creature* FindJikun(Player* bot);

// Durumu tank swap / taunt block, as for Jin'rokh.
bool DurumuShouldTaunt(Player* bot);
bool DurumuBlockTaunt(Player* bot);

// Durumu while engaged, else nullptr.
Creature* FindDurumu(Player* bot);

// Primordius tank swap / taunt block, as for Jin'rokh.
bool PrimordiusShouldTaunt(Player* bot);
bool PrimordiusBlockTaunt(Player* bot);

// Primordius while engaged, else nullptr.
Creature* FindPrimordius(Player* bot);

// Dark Animus encounter: the Massive Anima Golem tank swap / taunt block, as for Malakk.
bool MassiveGolemShouldTaunt(Player* bot);
bool MassiveGolemBlockTaunt(Player* bot);

// The Massive Anima Golem while in combat, else nullptr.
Creature* FindMassiveGolem(Player* bot);

// Dark Animus is casting Interrupting Jolt near this bot.
bool AnimusJoltCasting(Player* bot);

// Iron Qon: the quilen he rides now (the one players can attack), else nullptr.
Creature* FindActiveQuilen(Player* bot);

// Iron Qon: tank swap / taunt block on the active quilen, as for Malakk.
bool QuilenShouldTaunt(Player* bot);
bool QuilenBlockTaunt(Player* bot);

// Twin Consorts: Suen while engaged, else nullptr; tank swap / taunt block on her, as for Malakk.
Creature* FindSuen(Player* bot);
bool SuenShouldTaunt(Player* bot);
bool SuenBlockTaunt(Player* bot);

// Lei Shen while engaged, else nullptr; tank swap on Decapitate / Fusion Slash and taunt block.
Creature* FindLeiShen(Player* bot);
bool LeiShenShouldTaunt(Player* bot);
bool LeiShenBlockTaunt(Player* bot);

// Horridon while engaged, else nullptr.
Creature* FindHorridon(Player* bot);

// Horridon: the Orb of Control this bot should use, else nullptr (one DPS bot per orb: the closest).
GameObject* HorridonOrbForBot(Player* bot);
}  // namespace MopTot

#endif
