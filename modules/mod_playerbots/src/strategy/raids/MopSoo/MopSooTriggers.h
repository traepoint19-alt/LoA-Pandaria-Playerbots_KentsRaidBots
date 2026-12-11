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

// Immerseus split: this healer has a Contaminated Puddle to heal.
class MopSooHealPuddleTrigger : public Trigger
{
public:
    MopSooHealPuddleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo im heal puddle") {}
    bool IsActive() override { return MopSoo::PuddleToHeal(bot) != nullptr; }
};

#endif
