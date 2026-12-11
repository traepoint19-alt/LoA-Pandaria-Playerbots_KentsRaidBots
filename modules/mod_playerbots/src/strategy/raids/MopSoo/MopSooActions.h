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

// Iron Juggernaut tank swap on Ignite Armor: target him; the class taunt then takes him.
class MopSooJuggernautTankSwapAction : public AttackAction
{
public:
    MopSooJuggernautTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo ij tank swap") {}
    bool Execute(Event event) override;
};

// Kor'kron Dark Shamans tank swap on Froststorm Strike: target Haromm; the class taunt then takes him.
class MopSooShamansTankSwapAction : public AttackAction
{
public:
    MopSooShamansTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo ds tank swap") {}
    bool Execute(Event event) override;
};

// General Nazgrim tank swap on Sundering Blow: target him; the class taunt then takes him.
class MopSooNazgrimTankSwapAction : public AttackAction
{
public:
    MopSooNazgrimTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo nz tank swap") {}
    bool Execute(Event event) override;
};

// Thok tank swap: target him; the class taunt then takes him.
class MopSooThokTankSwapAction : public AttackAction
{
public:
    MopSooThokTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo tk tank swap") {}
    bool Execute(Event event) override;
};

// Siegecrafter Blackfuse tank swap on Electrostatic Charge: target him; the class taunt then takes him.
class MopSooBlackfuseTankSwapAction : public AttackAction
{
public:
    MopSooBlackfuseTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo bf tank swap") {}
    bool Execute(Event event) override;
};

// Paragons of the Klaxxi tank swap: target the Paragon MopSoo::ParagonToTaunt names; the class taunt then takes it.
class MopSooParagonsTankSwapAction : public AttackAction
{
public:
    MopSooParagonsTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo pk tank swap") {}
    bool Execute(Event event) override;
};

// Garrosh tank swap on Gripping Despair: target him; the class taunt then takes him.
class MopSooGarroshTankSwapAction : public AttackAction
{
public:
    MopSooGarroshTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop soo gh tank swap") {}
    bool Execute(Event event) override;
};

// Walk to the unit MopSoo::ClickTarget names and click it: a Purifying Light orb (Norushen trial) or a landed
// Crawler Mine (Iron Juggernaut stomp).
class MopSooClickAction : public MovementAction
{
public:
    MopSooClickAction(PlayerbotAI* botAI) : MovementAction(botAI, "mop soo click") {}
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
