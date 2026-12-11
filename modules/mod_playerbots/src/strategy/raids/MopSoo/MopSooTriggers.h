/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar strategy "mop-soo" - triggers.

#ifndef PLAYERBOTS_MOPSOOTRIGGERS_H
#define PLAYERBOTS_MOPSOOTRIGGERS_H

#include "MopSooShared.h"
#include "Trigger.h"

// Active while the "mop soo hazard" value says the bot's current hazard is `kind`.
class MopSooHazardTrigger : public Trigger
{
public:
    MopSooHazardTrigger(PlayerbotAI* botAI, std::string const name, MopSoo::HazardKind kind)
        : Trigger(botAI, name), _kind(kind)
    {
    }

    bool IsActive() override;

private:
    MopSoo::HazardKind const _kind;
};

// DPS: "mop soo focus target" names a unit the bot is not attacking yet.
class MopSooFocusTrigger : public Trigger
{
public:
    MopSooFocusTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo focus target") {}
    bool IsActive() override;
};

// Immerseus: a Corrosive Blast swap is due and this tank is not on him yet.
class MopSooImmerseusTankSwapTrigger : public Trigger
{
public:
    MopSooImmerseusTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo im tank swap") {}
    bool IsActive() override;
};

// Norushen: a Self Doubt swap is due and this tank is not on the Amalgam yet.
class MopSooNorushenTankSwapTrigger : public Trigger
{
public:
    MopSooNorushenTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo nr tank swap") {}
    bool IsActive() override;
};

// Sha of Pride: Wounded Pride landed on the other tank and this tank is not on the Sha yet.
class MopSooPrideTankSwapTrigger : public Trigger
{
public:
    MopSooPrideTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo sp tank swap") {}
    bool IsActive() override;
};

// Norushen: a Purifying Light orb is this bot's to take.
class MopSooNorushenOrbTrigger : public Trigger
{
public:
    MopSooNorushenOrbTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo nr orb") {}
    bool IsActive() override { return MopSoo::OrbToTake(bot) != nullptr; }
};

// This healer has a puddle (Immerseus) or a trial ally (Norushen) to heal; see MopSoo::CreatureToHeal.
class MopSooHealNpcTrigger : public Trigger
{
public:
    MopSooHealNpcTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo heal npc") {}
    bool IsActive() override { return MopSoo::CreatureToHeal(bot) != nullptr; }
};

#endif
