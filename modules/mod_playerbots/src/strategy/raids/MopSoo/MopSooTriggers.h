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

// Iron Juggernaut: an Ignite Armor swap is due and this tank is not on him yet.
class MopSooJuggernautTankSwapTrigger : public Trigger
{
public:
    MopSooJuggernautTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo ij tank swap") {}
    bool IsActive() override;
};

// Kor'kron Dark Shamans: a Froststorm Strike swap is due and this tank is not on Haromm yet.
class MopSooShamansTankSwapTrigger : public Trigger
{
public:
    MopSooShamansTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo ds tank swap") {}
    bool IsActive() override;
};

// General Nazgrim: a Sundering Blow swap is due and this tank is not on him yet.
class MopSooNazgrimTankSwapTrigger : public Trigger
{
public:
    MopSooNazgrimTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo nz tank swap") {}
    bool IsActive() override;
};

// Thok: a tank swap is due and this tank is not on him yet.
class MopSooThokTankSwapTrigger : public Trigger
{
public:
    MopSooThokTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo tk tank swap") {}
    bool IsActive() override;
};

// Siegecrafter Blackfuse: an Electrostatic Charge swap is due and this tank is not on him yet.
class MopSooBlackfuseTankSwapTrigger : public Trigger
{
public:
    MopSooBlackfuseTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo bf tank swap") {}
    bool IsActive() override;
};

// Paragons of the Klaxxi: Kil'ruk or Xaril must change tanks and this tank is not on that Paragon yet.
class MopSooParagonsTankSwapTrigger : public Trigger
{
public:
    MopSooParagonsTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo pk tank swap") {}
    bool IsActive() override;
};

// Garrosh Hellscream: a Gripping Despair swap is due and this tank is not on him yet.
class MopSooGarroshTankSwapTrigger : public Trigger
{
public:
    MopSooGarroshTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo gh tank swap") {}
    bool IsActive() override;
};

// A Purifying Light orb (Norushen) or a Crawler Mine (Iron Juggernaut) is this bot's to click.
class MopSooClickTrigger : public Trigger
{
public:
    MopSooClickTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo click") {}
    bool IsActive() override { return MopSoo::ClickTarget(bot) != nullptr; }
};

// This healer has a puddle (Immerseus) or a trial ally (Norushen) to heal; see MopSoo::CreatureToHeal.
class MopSooHealNpcTrigger : public Trigger
{
public:
    MopSooHealNpcTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop soo heal npc") {}
    bool IsActive() override { return MopSoo::CreatureToHeal(bot) != nullptr; }
};

#endif
