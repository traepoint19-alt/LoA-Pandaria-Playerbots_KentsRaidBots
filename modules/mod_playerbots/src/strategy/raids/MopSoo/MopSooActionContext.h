/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Siege of Orgrimmar strategy "mop-soo" - action context.

#ifndef PLAYERBOTS_MOPSOOACTIONCONTEXT_H
#define PLAYERBOTS_MOPSOOACTIONCONTEXT_H

#include "Action.h"
#include "AiObjectContext.h"
#include "MopSooActions.h"
#include "NamedObjectContext.h"

class MopSooActionContext : public NamedObjectContext<Action>
{
public:
    MopSooActionContext()
    {
        creators["mop soo escape"] = &MopSooActionContext::mop_soo_escape;
        creators["mop soo focus target"] = &MopSooActionContext::mop_soo_focus_target;
        creators["mop soo im tank swap"] = &MopSooActionContext::mop_soo_im_tank_swap;
        creators["mop soo im heal puddle"] = &MopSooActionContext::mop_soo_im_heal_puddle;
    }

private:
    static Action* mop_soo_escape(PlayerbotAI* botAI) { return new MopSooEscapeAction(botAI); }
    static Action* mop_soo_focus_target(PlayerbotAI* botAI) { return new MopSooFocusAction(botAI); }
    static Action* mop_soo_im_tank_swap(PlayerbotAI* botAI) { return new MopSooImmerseusTankSwapAction(botAI); }
    static Action* mop_soo_im_heal_puddle(PlayerbotAI* botAI) { return new MopSooHealPuddleAction(botAI); }
};

#endif
