/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar strategy "mop-soo" - the values behind the triggers (shape of raids/MopMsv/MopMsvValueContext.h).

#ifndef PLAYERBOTS_MOPSOOVALUECONTEXT_H
#define PLAYERBOTS_MOPSOOVALUECONTEXT_H

#include "MopSooShared.h"
#include "NamedObjectContext.h"
#include "Value.h"

// "mop soo hazard": where this bot has to go right now.
class MopSooHazardValue : public CalculatedValue<MopSoo::Hazard>
{
public:
    MopSooHazardValue(PlayerbotAI* botAI) : CalculatedValue<MopSoo::Hazard>(botAI, "mop soo hazard", 250) {}

protected:
    MopSoo::Hazard Calculate() override
    {
        MopSoo::Hazard hazard;
        MopSoo::ComputeHazard(bot, hazard);
        return hazard;
    }
};

// "mop soo focus target": the unit this bot's damage should go to, empty for the normal target choice.
class MopSooFocusTargetValue : public CalculatedValue<ObjectGuid>
{
public:
    MopSooFocusTargetValue(PlayerbotAI* botAI) : CalculatedValue<ObjectGuid>(botAI, "mop soo focus target", 500) {}

protected:
    ObjectGuid Calculate() override { return MopSoo::ComputeFocusTarget(bot); }
};

class MopSooValueContext : public NamedObjectContext<UntypedValue>
{
public:
    MopSooValueContext()
    {
        creators["mop soo hazard"] = &MopSooValueContext::mop_tot_hazard;
        creators["mop soo focus target"] = &MopSooValueContext::mop_tot_focus_target;
    }

private:
    static UntypedValue* mop_tot_hazard(PlayerbotAI* botAI) { return new MopSooHazardValue(botAI); }
    static UntypedValue* mop_tot_focus_target(PlayerbotAI* botAI) { return new MopSooFocusTargetValue(botAI); }
};

#endif
