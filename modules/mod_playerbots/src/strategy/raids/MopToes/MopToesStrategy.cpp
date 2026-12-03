/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Terrace of Endless Spring (map 996) strategy "mop-toes". See MopToesShared.h for the mechanics and ids.

#include "MopToesStrategy.h"
#include "MopToesMultipliers.h"
#include "Playerbots.h"

void MopToesStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // DPS: the target named by "mop toes focus target" (each boss decides).
    triggers.push_back(new TriggerNode("mop toes focus target",
        NextAction::array(0, new NextAction("mop toes focus target", ACTION_RAID + 2), nullptr)));

    // --- Protectors of the Endless ---
    // Everybody out of Defiled Ground and away from Expelled Corruption; a tank drags its protector out of Cleansing
    // Waters; the DPS kill the Corrupting Waters, then Regail, Asani, Kaolan.
    triggers.push_back(new TriggerNode("mop toes pr defiled ground",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop toes pr corruption",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop toes pr water drag",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_RAID + 4), nullptr)));

    // --- Tsulong ---
    // Night: non-tanks out of Shadow Breath; ranged and healers stand in the Sunbeam, melee and tanks step in at
    // 8 Dread Shadows stacks. Day: healers heal Tsulong, the DPS kill the adds (see MopToesShared.h).
    triggers.push_back(new TriggerNode("mop toes ts shadow breath",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_EMERGENCY + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop toes ts sunbeam",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop toes ts heal tsulong",
        NextAction::array(0, new NextAction("mop toes heal tsulong", ACTION_MEDIUM_HEAL + 2), nullptr)));

    // --- Lei Shi ---
    // Tanks swap at 10 Spray stacks (no taunting otherwise, see MopToesTauntMultiplier); melee and tanks wait on her
    // spot while she hides; the DPS kill the Animated Protectors (see the focus value).
    triggers.push_back(new TriggerNode("mop toes ls tank swap",
        NextAction::array(0, new NextAction("mop toes ls tank swap", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop toes ls hide",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_RAID + 3), nullptr)));

    // --- Sha of Fear ---
    // The main tank holds the Pure Light (Champion of the Light); everybody else stays in the Wall of Light arc; melee
    // DPS hit Terror Spawns from behind while the Sha's energy is low; bots at a shrine use the Return to Terrace.
    triggers.push_back(new TriggerNode("mop toes sf light",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_RAID + 5), nullptr)));
    triggers.push_back(new TriggerNode("mop toes sf wall",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_RAID + 4), nullptr)));
    triggers.push_back(new TriggerNode("mop toes sf behind spawn",
        NextAction::array(0, new NextAction("mop toes escape", ACTION_RAID + 3), nullptr)));
    triggers.push_back(new TriggerNode("mop toes sf return",
        NextAction::array(0, new NextAction("mop toes sf return", ACTION_RAID + 3), nullptr)));
}

void MopToesStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new MopToesHazardMultiplier(botAI));
    multipliers.push_back(new MopToesTauntMultiplier(botAI));
}
