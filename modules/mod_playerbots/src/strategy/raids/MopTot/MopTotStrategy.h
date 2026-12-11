/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder (map 1098) raid strategy "mop-tot". Bosses covered: Jin'rokh the Breaker, Horridon, Council of Elders, Tortos, Megaera, Ji-Kun, Durumu the Forgotten, Primordius, Dark Animus, Iron Qon, Twin Consorts, Lei Shen.

#ifndef PLAYERBOTS_MOPTOTSTRATEGY_H
#define PLAYERBOTS_MOPTOTSTRATEGY_H

#include "Strategy.h"

class MopTotStrategy : public Strategy
{
public:
    MopTotStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "mop-tot"; }

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

#endif
