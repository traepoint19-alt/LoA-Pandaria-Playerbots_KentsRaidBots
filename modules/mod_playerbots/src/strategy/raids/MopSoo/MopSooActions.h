/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar strategy "mop-soo" - actions.

#ifndef PLAYERBOTS_MOPSOOACTIONS_H
#define PLAYERBOTS_MOPSOOACTIONS_H

#include "AttackActions.h"
#include "MovementActions.h"

// Walks to the point the "mop soo hazard" value computed: the point first, then shorter and slightly turned steps so
// a wall on the line does not leave the bot standing still (same fan as raids/MopTot/MopTotActions.cpp).
class MopSooEscapeAction : public MovementAction
{
public:
    MopSooEscapeAction(PlayerbotAI* botAI) : MovementAction(botAI, "mop soo escape") {}
    bool Execute(Event event) override;
};

// Attacks the unit named by "mop soo focus target".
class MopSooFocusAction : public AttackAction
{
public:
    MopSooFocusAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo focus target") {}
    bool Execute(Event event) override;
};

// Immerseus tank swap: target him; the class "lose aggro" taunt then takes him (MopSooTauntMultiplier lets it through).
class MopSooImmerseusTankSwapAction : public AttackAction
{
public:
    MopSooImmerseusTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo im tank swap") {}
    bool Execute(Event event) override;
};

// Norushen tank swap on Self Doubt: target the Amalgam; the class taunt then takes him.
class MopSooNorushenTankSwapAction : public AttackAction
{
public:
    MopSooNorushenTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo nr tank swap") {}
    bool Execute(Event event) override;
};

// Sha of Pride tank swap on Wounded Pride: target the Sha; the class taunt then takes him.
class MopSooPrideTankSwapAction : public AttackAction
{
public:
    MopSooPrideTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo sp tank swap") {}
    bool Execute(Event event) override;
};

// Norushen: walk to this bot's Purifying Light orb and click it (enters the Look Within trial).
class MopSooNorushenOrbAction : public MovementAction
{
public:
    MopSooNorushenOrbAction(PlayerbotAI* botAI) : MovementAction(botAI, "mop soo nr take orb") {}
    bool Execute(Event event) override;
};

// Heals the unit MopSoo::CreatureToHeal names (as raids/MopToes heals Tsulong).
class MopSooHealNpcAction : public Action
{
public:
    MopSooHealNpcAction(PlayerbotAI* botAI) : Action(botAI, "mop soo heal npc") {}
    bool Execute(Event event) override;
};

#endif
