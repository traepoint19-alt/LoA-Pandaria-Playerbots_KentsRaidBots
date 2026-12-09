/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder strategy "mop-tot" - the values behind the triggers (shape of raids/MopMsv/MopMsvValueContext.h).

#ifndef PLAYERBOTS_MOPTOTVALUECONTEXT_H
#define PLAYERBOTS_MOPTOTVALUECONTEXT_H

#include "MopTotShared.h"
#include "NamedObjectContext.h"
#include "Value.h"

// "mop tot hazard": where this bot has to go right now.
class MopTotHazardValue : public CalculatedValue<MopTot::Hazard>
{
public:
    MopTotHazardValue(PlayerbotAI* botAI) : CalculatedValue<MopTot::Hazard>(botAI, "mop tot hazard", 250) {}

protected:
    MopTot::Hazard Calculate() override
    {
        MopTot::Hazard hazard;
        MopTot::ComputeHazard(bot, hazard);
        return hazard;
    }
};

// "mop tot focus target": the unit this bot's damage should go to, empty for the normal target choice.
class MopTotFocusTargetValue : public CalculatedValue<ObjectGuid>
{
public:
    MopTotFocusTargetValue(PlayerbotAI* botAI) : CalculatedValue<ObjectGuid>(botAI, "mop tot focus target", 500) {}

protected:
    ObjectGuid Calculate() override { return MopTot::ComputeFocusTarget(bot); }
};

class MopTotValueContext : public NamedObjectContext<UntypedValue>
{
public:
    MopTotValueContext()
    {
        creators["mop tot hazard"] = &MopTotValueContext::mop_tot_hazard;
        creators["mop tot focus target"] = &MopTotValueContext::mop_tot_focus_target;
    }

private:
    static UntypedValue* mop_tot_hazard(PlayerbotAI* botAI) { return new MopTotHazardValue(botAI); }
    static UntypedValue* mop_tot_focus_target(PlayerbotAI* botAI) { return new MopTotFocusTargetValue(botAI); }
};

#endif
