/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder strategy "mop-tot" - triggers.

#ifndef PLAYERBOTS_MOPTOTTRIGGERS_H
#define PLAYERBOTS_MOPTOTTRIGGERS_H

#include "MopTotShared.h"
#include "Trigger.h"

// Active while the "mop tot hazard" value says the bot's current hazard is `kind`.
class MopTotHazardTrigger : public Trigger
{
public:
    MopTotHazardTrigger(PlayerbotAI* botAI, std::string const name, MopTot::HazardKind kind)
        : Trigger(botAI, name), _kind(kind)
    {
    }

    bool IsActive() override;

private:
    MopTot::HazardKind const _kind;
};

// DPS: "mop tot focus target" names a unit the bot is not attacking yet.
class MopTotFocusTrigger : public Trigger
{
public:
    MopTotFocusTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot focus target") {}
    bool IsActive() override;
};

// Jin'rokh: a swap is due and this tank is not on him yet.
class MopTotJinrokhTankSwapTrigger : public Trigger
{
public:
    MopTotJinrokhTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot jr tank swap") {}
    bool IsActive() override;
};

// Horridon: a swap is due and this tank is not on him yet.
class MopTotHorridonTankSwapTrigger : public Trigger
{
public:
    MopTotHorridonTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot hd tank swap") {}
    bool IsActive() override;
};

// Horridon: an Orb of Control lies on the ground and this bot is the one to use it.
class MopTotHorridonOrbTrigger : public Trigger
{
public:
    MopTotHorridonOrbTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot hd use orb") {}
    bool IsActive() override { return MopTot::HorridonOrbForBot(bot) != nullptr; }
};

// Council of Elders: a Malakk swap is due and this tank is not on him yet.
class MopTotMalakkTankSwapTrigger : public Trigger
{
public:
    MopTotMalakkTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot ce tank swap") {}
    bool IsActive() override;
};

// Tortos: this bot stands behind a shelled turtle it should kick.
class MopTotKickShellTrigger : public Trigger
{
public:
    MopTotKickShellTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot tt kick shell") {}
    bool IsActive() override;
};

// Ji-Kun: a swap is due and this tank is not on her yet.
class MopTotJikunTankSwapTrigger : public Trigger
{
public:
    MopTotJikunTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot jk tank swap") {}
    bool IsActive() override;
};

// Durumu: a swap is due and this tank is not on him yet.
class MopTotDurumuTankSwapTrigger : public Trigger
{
public:
    MopTotDurumuTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot du tank swap") {}
    bool IsActive() override;
};

// Primordius: a swap is due and this tank is not on him yet.
class MopTotPrimordiusTankSwapTrigger : public Trigger
{
public:
    MopTotPrimordiusTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot pr tank swap") {}
    bool IsActive() override;
};

// Dark Animus encounter: a Massive golem swap is due and this tank is not on it yet.
class MopTotMassiveGolemTankSwapTrigger : public Trigger
{
public:
    MopTotMassiveGolemTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot da tank swap") {}
    bool IsActive() override;
};

// Dark Animus is casting Interrupting Jolt.
class MopTotJoltTrigger : public Trigger
{
public:
    MopTotJoltTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot da jolt") {}
    bool IsActive() override;
};

// Iron Qon: a quilen swap is due and this tank is not on it yet.
class MopTotQuilenTankSwapTrigger : public Trigger
{
public:
    MopTotQuilenTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot iq tank swap") {}
    bool IsActive() override;
};

// Twin Consorts: a Suen swap is due and this tank is not on her yet.
class MopTotSuenTankSwapTrigger : public Trigger
{
public:
    MopTotSuenTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot tc tank swap") {}
    bool IsActive() override;
};

// Lei Shen: the tank holding him carries Decapitate / Fusion Slash and this tank is not on him yet.
class MopTotLeiShenTankSwapTrigger : public Trigger
{
public:
    MopTotLeiShenTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop tot ls tank swap") {}
    bool IsActive() override;
};

#endif
