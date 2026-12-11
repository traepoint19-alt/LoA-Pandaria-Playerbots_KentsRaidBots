/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar (map 1136) raid strategy "mop-soo". Bosses covered: Immerseus, Fallen Protectors.

#ifndef PLAYERBOTS_MOPSOOSTRATEGY_H
#define PLAYERBOTS_MOPSOOSTRATEGY_H

#include "Strategy.h"

class MopSooStrategy : public Strategy
{
public:
    MopSooStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "mop-soo"; }

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

#endif
