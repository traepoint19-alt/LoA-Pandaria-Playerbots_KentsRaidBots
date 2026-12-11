/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar strategy "mop-soo" - multipliers.

#ifndef PLAYERBOTS_MOPSOOMULTIPLIERS_H
#define PLAYERBOTS_MOPSOOMULTIPLIERS_H

#include "Multiplier.h"

// While a hazard is active, only "mop soo escape" may move the bot (no chasing or reaching for range).
class MopSooHazardMultiplier : public Multiplier
{
public:
    MopSooHazardMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "mop soo hazard") {}
    float GetValue(Action* action) override;
};

// Tank-swap bosses: a tank may taunt the boss only when a swap is due, so the two tanks do not fight over him.
class MopSooTauntMultiplier : public Multiplier
{
public:
    MopSooTauntMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "mop soo taunt") {}
    float GetValue(Action* action) override;
};

// General Nazgrim: in Defensive Stance damage feeds his rage, so DPS do not cast at him while he is in it (the
// focus value moves them onto the adds).
class MopSooNazgrimStanceMultiplier : public Multiplier
{
public:
    MopSooNazgrimStanceMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "mop soo nazgrim stance") {}
    float GetValue(Action* action) override;
};

#endif
