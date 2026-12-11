/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar (map 1136) strategy "mop-soo". See MopSooShared.h for the mechanics and ids.

#include "MopSooStrategy.h"

#include "MopSooMultipliers.h"
#include "Playerbots.h"

void MopSooStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // DPS: the target named by "mop soo focus target" (each boss decides).
    triggers.push_back(new TriggerNode("mop soo focus target",
        NextAction::array(0, new NextAction("mop soo focus target", ACTION_RAID + 2), nullptr)));

    // --- Immerseus ---
    // Non-tanks out of Corrosive Blast and the Swirl jet; everybody away from spraying cracks and Sha Bolt splashes;
    // tanks swap on Corrosive Blast; in the split DPS kill Sha Puddles and healers heal Contaminated Puddles.
    triggers.push_back(new TriggerNode("mop soo im blast",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo im swirl",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo im ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop soo im tank swap",
        NextAction::array(0, new NextAction("mop soo im tank swap", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo heal npc",
        NextAction::array(0, new NextAction("mop soo heal npc", ACTION_MEDIUM_HEAL + 2), nullptr)));

    // --- Fallen Protectors ---
    // Everybody out of Noxious Poison and Defiled Ground; all but the melee DPS into Sun's Dark Meditation field;
    // DPS on the Embodied adds, else the protector with the most health (see the focus value).
    triggers.push_back(new TriggerNode("mop soo fp ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo fp field",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 2), nullptr)));

    // --- Norushen ---
    // Out of the Blind Hatred beam and an Essence's Expel Corruption path; the least corrupted bot soaks Residual
    // Corruption; tanks swap on Self Doubt; bots take the Purifying Light orbs into their trials; DPS kill
    // Manifestations first and healers keep the trial allies alive (focus value / "mop soo heal npc").
    triggers.push_back(new TriggerNode("mop soo nr beam",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo nr expel",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo nr soak",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 1), nullptr)));
    triggers.push_back(new TriggerNode("mop soo nr tank swap",
        NextAction::array(0, new NextAction("mop soo nr tank swap", ACTION_RAID + 4), nullptr)));
    // (also Iron Juggernaut: landed Crawler Mines)
    triggers.push_back(new TriggerNode("mop soo click",
        NextAction::array(0, new NextAction("mop soo click", ACTION_RAID + 3), nullptr)));

    // --- Sha of Pride ---
    // Away from Reflections about to explode; free bots fill the Corrupted Prison cones; an Aura of Pride holder
    // keeps away from the others; the gifted gather; tanks swap on Wounded Pride; DPS kill Reflections, then
    // Manifestations of Pride.
    triggers.push_back(new TriggerNode("mop soo sp reflection",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo sp prison",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop soo sp spread",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("mop soo sp gift",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 1), nullptr)));
    triggers.push_back(new TriggerNode("mop soo sp tank swap",
        NextAction::array(0, new NextAction("mop soo sp tank swap", ACTION_RAID + 4), nullptr)));

    // --- Galakras ---
    // Out of Flame Arrows fire and Poison Clouds; non-tanks stack on the Flames of Galakrond target; DPS kill the
    // healers and banners of each wave first (focus value).
    triggers.push_back(new TriggerNode("mop soo gk ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo gk stack",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 2), nullptr)));

    // --- Iron Juggernaut ---
    // Non-tanks out of Flame Vents; the Cutter Laser's target runs from it; everybody away from drills, tar and
    // lasers; tanks swap on Ignite Armor; bots stomp landed Crawler Mines ("mop soo click") and DPS kill incoming ones.
    triggers.push_back(new TriggerNode("mop soo ij cone",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo ij kite",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo ij ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop soo ij tank swap",
        NextAction::array(0, new NextAction("mop soo ij tank swap", ACTION_RAID + 4), nullptr)));

    // --- Kor'kron Dark Shamans ---
    // Out of Foul Stream; away from storms, tornadoes, falling ash and Ashen elementals; tanks swap Haromm on
    // Froststorm Strike; DPS kill the wolves first (focus value).
    triggers.push_back(new TriggerNode("mop soo ds line",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo ds ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop soo ds tank swap",
        NextAction::array(0, new NextAction("mop soo ds tank swap", ACTION_RAID + 4), nullptr)));

    // --- General Nazgrim ---
    // Away from Ravagers and Heroic Shockwave landings; tanks swap on Sundering Blow; DPS kill totems and banners,
    // then casters, then the rest (focus value), and leave him alone in Defensive Stance (multiplier).
    triggers.push_back(new TriggerNode("mop soo nz ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo nz tank swap",
        NextAction::array(0, new NextAction("mop soo nz tank swap", ACTION_RAID + 4), nullptr)));

    // --- Malkorok ---
    // Everybody out of the Arcing Smash / Breath of Y'Shaarj arcs; one bot per Implosion stands in it.
    triggers.push_back(new TriggerNode("mop soo mk cone",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo mk soak",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));

    // --- Spoils of Pandaria ---
    // Out of the adds' ground effects; DPS kill healers and summoners first (focus value).
    triggers.push_back(new TriggerNode("mop soo spoils ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));

    // --- Thok the Bloodthirsty ---
    // The fixated player runs; everybody out of Burning Blood; non-tanks on his flanks; tanks swap at 3 stacks of his
    // tank debuff; DPS kill the Jailer (focus value).
    triggers.push_back(new TriggerNode("mop soo tk kite",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo tk ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo tk flank",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 1), nullptr)));
    triggers.push_back(new TriggerNode("mop soo tk tank swap",
        NextAction::array(0, new NextAction("mop soo tk tank swap", ACTION_RAID + 4), nullptr)));

    // --- Siegecrafter Blackfuse ---
    // The Locked On player runs from the laser; everybody away from the laser, its trail, Sawblades and mines;
    // tanks swap on Electrostatic Charge; DPS kill mines and Shredders first (focus value).
    triggers.push_back(new TriggerNode("mop soo bf kite",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo bf ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo bf tank swap",
        NextAction::array(0, new NextAction("mop soo bf tank swap", ACTION_RAID + 4), nullptr)));

    // --- Paragons of the Klaxxi ---
    // Non-tanks leave Kil'ruk's Reave; everybody out of Whirling, Caustic Amber and Canned Heat; tanks swap
    // Kil'ruk on Gouge and Xaril on Tenderizing Strikes; DPS on Amber, Parasites, then the lowest Paragon.
    triggers.push_back(new TriggerNode("mop soo pk reave",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo pk ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo pk tank swap",
        NextAction::array(0, new NextAction("mop soo pk tank swap", ACTION_RAID + 4), nullptr)));

    // --- Garrosh Hellscream ---
    // Out of a rolling Iron Star's path, Garrosh's Whirling Corruption (non-tanks), Desecrated areas and Sha
    // Vortexes; tanks swap on Gripping Despair; DPS on engineers and adds first (focus value).
    triggers.push_back(new TriggerNode("mop soo gh star",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop soo gh whirl",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo gh ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop soo gh tank swap",
        NextAction::array(0, new NextAction("mop soo gh tank swap", ACTION_RAID + 4), nullptr)));
}

void MopSooStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new MopSooHazardMultiplier(botAI));
    multipliers.push_back(new MopSooTauntMultiplier(botAI));
    multipliers.push_back(new MopSooNazgrimStanceMultiplier(botAI));
}
