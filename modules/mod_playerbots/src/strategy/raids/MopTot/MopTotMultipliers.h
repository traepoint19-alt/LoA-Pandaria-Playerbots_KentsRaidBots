/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder strategy "mop-tot" - multipliers.

#ifndef PLAYERBOTS_MOPTOTMULTIPLIERS_H
#define PLAYERBOTS_MOPTOTMULTIPLIERS_H

#include "Multiplier.h"

// While a hazard is active, only "mop tot escape" may move the bot (no chasing or reaching for range).
class MopTotHazardMultiplier : public Multiplier
{
public:
    MopTotHazardMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "mop tot hazard") {}
    float GetValue(Action* action) override;
};

// Jin'rokh, Horridon, Malakk and Ji-Kun: a tank may taunt the boss only when a swap is due, so the two tanks do not fight over him.
class MopTotTauntMultiplier : public Multiplier
{
public:
    MopTotTauntMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "mop tot taunt") {}
    float GetValue(Action* action) override;
};

#endif
