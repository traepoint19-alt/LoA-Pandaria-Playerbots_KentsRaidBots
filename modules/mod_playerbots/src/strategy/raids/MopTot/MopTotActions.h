/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder strategy "mop-tot" - actions.

#ifndef PLAYERBOTS_MOPTOTACTIONS_H
#define PLAYERBOTS_MOPTOTACTIONS_H

#include "AttackActions.h"
#include "MovementActions.h"

// Walks to the point the "mop tot hazard" value computed: the point first, then shorter and slightly turned steps so
// a wall on the line does not leave the bot standing still (same fan as raids/MopMsv/MopMsvActions.cpp).
class MopTotEscapeAction : public MovementAction
{
public:
    MopTotEscapeAction(PlayerbotAI* botAI) : MovementAction(botAI, "mop tot escape") {}
    bool Execute(Event event) override;
};

// Attacks the unit named by "mop tot focus target".
class MopTotFocusAction : public AttackAction
{
public:
    MopTotFocusAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot focus target") {}
    bool Execute(Event event) override;
};

// Jin'rokh tank swap: target him; the class "lose aggro" taunt then takes him (MopTotTauntMultiplier lets it through).
class MopTotJinrokhTankSwapAction : public AttackAction
{
public:
    MopTotJinrokhTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot jr tank swap") {}
    bool Execute(Event event) override;
};

// Horridon tank swap: target him; the class "lose aggro" taunt then takes him.
class MopTotHorridonTankSwapAction : public AttackAction
{
public:
    MopTotHorridonTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot hd tank swap") {}
    bool Execute(Event event) override;
};

// Horridon: walks to the Orb of Control and uses it.
class MopTotHorridonOrbAction : public MovementAction
{
public:
    MopTotHorridonOrbAction(PlayerbotAI* botAI) : MovementAction(botAI, "mop tot hd use orb") {}
    bool Execute(Event event) override;
};

// Council of Elders: Malakk tank swap: target him; the class "lose aggro" taunt then takes him.
class MopTotMalakkTankSwapAction : public AttackAction
{
public:
    MopTotMalakkTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot ce tank swap") {}
    bool Execute(Event event) override;
};

// Tortos: kicks the shelled turtle toward Tortos once standing behind it (the escape action walks there).
class MopTotKickShellAction : public Action
{
public:
    MopTotKickShellAction(PlayerbotAI* botAI) : Action(botAI, "mop tot tt kick shell") {}
    bool Execute(Event event) override;
};

// Ji-Kun tank swap: target her; the class "lose aggro" taunt then takes her.
class MopTotJikunTankSwapAction : public AttackAction
{
public:
    MopTotJikunTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot jk tank swap") {}
    bool Execute(Event event) override;
};

// Durumu tank swap: target him; the class "lose aggro" taunt then takes him.
class MopTotDurumuTankSwapAction : public AttackAction
{
public:
    MopTotDurumuTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot du tank swap") {}
    bool Execute(Event event) override;
};

// Primordius tank swap: target him; the class "lose aggro" taunt then takes him.
class MopTotPrimordiusTankSwapAction : public AttackAction
{
public:
    MopTotPrimordiusTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot pr tank swap") {}
    bool Execute(Event event) override;
};

// Dark Animus encounter: target the Massive golem; the class "lose aggro" taunt then takes it.
class MopTotMassiveGolemTankSwapAction : public AttackAction
{
public:
    MopTotMassiveGolemTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot da tank swap") {}
    bool Execute(Event event) override;
};

// Interrupting Jolt: stop casting and hold (this action wins every tick while he casts it).
class MopTotStopCastingAction : public Action
{
public:
    MopTotStopCastingAction(PlayerbotAI* botAI) : Action(botAI, "mop tot da stop casting") {}
    bool Execute(Event event) override;
};

// Iron Qon tank swap: target the active quilen; the class "lose aggro" taunt then takes it.
class MopTotQuilenTankSwapAction : public AttackAction
{
public:
    MopTotQuilenTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot iq tank swap") {}
    bool Execute(Event event) override;
};

// Twin Consorts tank swap: target Suen; the class "lose aggro" taunt then takes her.
class MopTotSuenTankSwapAction : public AttackAction
{
public:
    MopTotSuenTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot tc tank swap") {}
    bool Execute(Event event) override;
};

// Lei Shen tank swap: target him; the class "lose aggro" taunt then takes him.
class MopTotLeiShenTankSwapAction : public AttackAction
{
public:
    MopTotLeiShenTankSwapAction(PlayerbotAI* botAI) : AttackAction(botAI, "mop tot ls tank swap") {}
    bool Execute(Event event) override;
};

#endif
