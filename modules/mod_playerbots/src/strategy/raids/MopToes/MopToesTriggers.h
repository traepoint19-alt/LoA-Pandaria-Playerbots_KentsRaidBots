/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Terrace of Endless Spring strategy "mop-toes" - triggers.

#ifndef PLAYERBOTS_MOPTOESTRIGGERS_H
#define PLAYERBOTS_MOPTOESTRIGGERS_H

#include "MopToesShared.h"
#include "Trigger.h"

// Active while the "mop toes hazard" value says the bot's current hazard is `kind`.
class MopToesHazardTrigger : public Trigger
{
public:
    MopToesHazardTrigger(PlayerbotAI* botAI, std::string const name, MopToes::HazardKind kind)
        : Trigger(botAI, name), _kind(kind)
    {
    }

    bool IsActive() override;

private:
    MopToes::HazardKind const _kind;
};

// DPS: "mop toes focus target" names a unit the bot is not attacking yet.
class MopToesFocusTrigger : public Trigger
{
public:
    MopToesFocusTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop toes focus target") {}
    bool IsActive() override;
};

// Healers: Tsulong is friendly, hurt, and nobody in the group is low.
class MopToesHealTsulongTrigger : public Trigger
{
public:
    MopToesHealTsulongTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop toes ts heal tsulong") {}
    bool IsActive() override { return MopToes::TsulongToHeal(bot) != nullptr; }
};

// Lei Shi: a swap is due and this tank is not on her yet.
class MopToesLeiShiTankSwapTrigger : public Trigger
{
public:
    MopToesLeiShiTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop toes ls tank swap") {}
    bool IsActive() override;
};

// Sha of Fear: the bot is at a shrine and its Return to Terrace is usable.
class MopToesShaReturnTrigger : public Trigger
{
public:
    MopToesShaReturnTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mop toes sf return") {}
    bool IsActive() override { return MopToes::SfReturnToTerrace(bot) != nullptr; }
};

#endif
