/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder (map 1098) strategy "mop-tot". See MopTotShared.h for the mechanics and ids.

#include "MopTotStrategy.h"
#include "MopTotMultipliers.h"
#include "Playerbots.h"

void MopTotStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // DPS: the target named by "mop tot focus target" (each boss decides).
    triggers.push_back(new TriggerNode("mop tot focus target",
        NextAction::array(0, new NextAction("mop tot focus target", ACTION_RAID + 2), nullptr)));

    // --- Jin'rokh the Breaker ---
    // The Focused Lightning target kites its orb away from the water; everybody keeps out of Lightning Fissures and
    // electrified water; tanks swap after each Static Burst (no taunting otherwise, see MopTotTauntMultiplier).
    triggers.push_back(new TriggerNode("mop tot jr orb kite",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop tot jr fissure",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot jr water",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot jr tank swap",
        NextAction::array(0, new NextAction("mop tot jr tank swap", ACTION_RAID + 4), nullptr)));

    // --- Horridon ---
    // Non-tanks out of Double Swipe; everybody out of Sand Traps, Living Poison, Frozen Orbs (ranged also away from
    // Lightning Nova Totems); tanks swap at 9 Triple Puncture stacks; the closest DPS uses the Orb of Control.
    triggers.push_back(new TriggerNode("mop tot hd swipe",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop tot hd ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot hd tank swap",
        NextAction::array(0, new NextAction("mop tot hd tank swap", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot hd use orb",
        NextAction::array(0, new NextAction("mop tot hd use orb", ACTION_RAID + 5), nullptr)));

    // --- Council of Elders ---
    // Everybody out of Quicksand; tanks swap Malakk at 10 Frigid Assault stacks; DPS on the Loa Spirits, then the
    // possessed councillor, never on an Overloaded Kazra'jin (see the focus value).
    triggers.push_back(new TriggerNode("mop tot ce quicksand",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot ce tank swap",
        NextAction::array(0, new NextAction("mop tot ce tank swap", ACTION_RAID + 4), nullptr)));

    // --- Tortos ---
    // Everybody out of Rockfall and away from spinning turtles; the melee DPS closest to a shelled turtle walks
    // behind it and kicks it into Tortos.
    triggers.push_back(new TriggerNode("mop tot tt ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot tt kick spot",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot tt kick shell",
        NextAction::array(0, new NextAction("mop tot tt kick shell", ACTION_RAID + 5), nullptr)));

    // --- Megaera ---
    // Everybody away from the Torrent of Ice (its target kites it) and out of Cinders and Icy Ground; ranged and
    // healers keep clear of Acid Rain markers; the DPS kill one head at a time (see the focus value).
    triggers.push_back(new TriggerNode("mop tot mg torrent",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot mg ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));

    // --- Ji-Kun ---
    // Everybody out of the Pools of Feed; tanks swap at 2 Talon Rake stacks; DPS on Juveniles reaching the platform.
    triggers.push_back(new TriggerNode("mop tot jk pool",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot jk tank swap",
        NextAction::array(0, new NextAction("mop tot jk tank swap", ACTION_RAID + 4), nullptr)));

    // --- Durumu the Forgotten ---
    // Outrun the Disintegration Beam; out of the Mind Eye's Force of Will cone and the spectrum beams; red / blue
    // beam holders walk their beam onto the hidden fogs; out of Lingering Gaze pools (marked bots spread); tanks
    // swap at 5 Serious Wound stacks; DPS on revealed fogs (see the focus value).
    triggers.push_back(new TriggerNode("mop tot du maze",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 6), nullptr)));
    triggers.push_back(new TriggerNode("mop tot du force",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop tot du beam",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot du fog spot",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot du ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot du tank swap",
        NextAction::array(0, new NextAction("mop tot du tank swap", ACTION_RAID + 4), nullptr)));

    // --- Primordius ---
    // The closest non-tank who is not Fully Mutated walks into each Mutagenic Pool; ranged spread while he has
    // Acidic Spines or Erupting Pustules; tanks swap at 6 Malformed Blood stacks; DPS on Living Fluids first.
    triggers.push_back(new TriggerNode("mop tot pr pool",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot pr spread",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("mop tot pr tank swap",
        NextAction::array(0, new NextAction("mop tot pr tank swap", ACTION_RAID + 4), nullptr)));

    // --- Dark Animus ---
    // Everybody stops casting during Interrupting Jolt; the Crimson Wake's target kites it and the rest keep clear;
    // tanks swap the Massive golem at 4 Explosive Slam stacks; DPS kill the small golems first (see the focus value).
    triggers.push_back(new TriggerNode("mop tot da jolt",
        NextAction::array(0, new NextAction("mop tot da stop casting", ACTION_EMERGENCY + 7), nullptr)));
    triggers.push_back(new TriggerNode("mop tot da wake",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot da tank swap",
        NextAction::array(0, new NextAction("mop tot da tank swap", ACTION_RAID + 4), nullptr)));

    // --- Iron Qon ---
    // Everybody out of the spear waves and Dam'ren's Dead Zone sides; tanks swap the quilen at 2 Impale stacks.
    triggers.push_back(new TriggerNode("mop tot iq dead zone",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot iq ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot iq tank swap",
        NextAction::array(0, new NextAction("mop tot iq tank swap", ACTION_RAID + 4), nullptr)));

    // --- Twin Consorts ---
    // Everybody out of Flames of Passion and away from Moon Lotus waves and blooming lotuses; tanks swap Suen at 2
    // Fan of Flames stacks.
    triggers.push_back(new TriggerNode("mop tot tc ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot tc tank swap",
        NextAction::array(0, new NextAction("mop tot tc tank swap", ACTION_RAID + 4), nullptr)));

    // --- Lei Shen ---
    // The Decapitated tank runs 32 yards away and the other tank takes him (also on Fusion Slash); non-tanks keep
    // out of Lightning Whip; everybody out of Crashing Thunder.
    triggers.push_back(new TriggerNode("mop tot ls decapitate",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop tot ls whip",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop tot ls ground",
        NextAction::array(0, new NextAction("mop tot escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop tot ls tank swap",
        NextAction::array(0, new NextAction("mop tot ls tank swap", ACTION_RAID + 5), nullptr)));
}

void MopTotStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new MopTotHazardMultiplier(botAI));
    multipliers.push_back(new MopTotTauntMultiplier(botAI));
}
