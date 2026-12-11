/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar strategy "mop-soo" - trigger context.

#ifndef PLAYERBOTS_MOPSOOTRIGGERCONTEXT_H
#define PLAYERBOTS_MOPSOOTRIGGERCONTEXT_H

#include "AiObjectContext.h"
#include "MopSooTriggers.h"
#include "NamedObjectContext.h"

class MopSooTriggerContext : public NamedObjectContext<Trigger>
{
public:
    MopSooTriggerContext()
    {
        creators["mop soo im blast"] = &MopSooTriggerContext::mop_soo_im_blast;
        creators["mop soo im swirl"] = &MopSooTriggerContext::mop_soo_im_swirl;
        creators["mop soo im ground"] = &MopSooTriggerContext::mop_soo_im_ground;
        creators["mop soo im tank swap"] = &MopSooTriggerContext::mop_soo_im_tank_swap;
        creators["mop soo im heal puddle"] = &MopSooTriggerContext::mop_soo_im_heal_puddle;
        creators["mop soo fp field"] = &MopSooTriggerContext::mop_soo_fp_field;
        creators["mop soo fp ground"] = &MopSooTriggerContext::mop_soo_fp_ground;
        creators["mop soo focus target"] = &MopSooTriggerContext::mop_soo_focus_target;
    }

private:
    static Trigger* mop_soo_im_blast(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo im blast", MopSoo::HazardKind::ImBlast);
    }
    static Trigger* mop_soo_im_swirl(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo im swirl", MopSoo::HazardKind::ImSwirl);
    }
    static Trigger* mop_soo_im_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo im ground", MopSoo::HazardKind::ImGround);
    }
    static Trigger* mop_soo_im_tank_swap(PlayerbotAI* botAI) { return new MopSooImmerseusTankSwapTrigger(botAI); }
    static Trigger* mop_soo_im_heal_puddle(PlayerbotAI* botAI) { return new MopSooHealPuddleTrigger(botAI); }
    static Trigger* mop_soo_fp_field(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo fp field", MopSoo::HazardKind::FpField);
    }
    static Trigger* mop_soo_fp_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo fp ground", MopSoo::HazardKind::FpGround);
    }
    static Trigger* mop_soo_focus_target(PlayerbotAI* botAI) { return new MopSooFocusTrigger(botAI); }
};

#endif
