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
    triggers.push_back(new TriggerNode("mop soo im heal puddle",
        NextAction::array(0, new NextAction("mop soo im heal puddle", ACTION_MEDIUM_HEAL + 2), nullptr)));

    // --- Fallen Protectors ---
    // Everybody out of Noxious Poison and Defiled Ground; all but the melee DPS into Sun's Dark Meditation field;
    // DPS on the Embodied adds, else the protector with the most health (see the focus value).
    triggers.push_back(new TriggerNode("mop soo fp ground",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop soo fp field",
        NextAction::array(0, new NextAction("mop soo escape", ACTION_EMERGENCY + 2), nullptr)));
}

void MopSooStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new MopSooHazardMultiplier(botAI));
    multipliers.push_back(new MopSooTauntMultiplier(botAI));
}
