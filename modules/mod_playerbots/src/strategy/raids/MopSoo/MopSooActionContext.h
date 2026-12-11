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
        creators["mop soo nr tank swap"] = &MopSooActionContext::mop_soo_nr_tank_swap;
        creators["mop soo click"] = &MopSooActionContext::mop_soo_click;
        creators["mop soo sp tank swap"] = &MopSooActionContext::mop_soo_sp_tank_swap;
        creators["mop soo ij tank swap"] = &MopSooActionContext::mop_soo_ij_tank_swap;
        creators["mop soo ds tank swap"] = &MopSooActionContext::mop_soo_ds_tank_swap;
        creators["mop soo nz tank swap"] = &MopSooActionContext::mop_soo_nz_tank_swap;
        creators["mop soo tk tank swap"] = &MopSooActionContext::mop_soo_tk_tank_swap;
        creators["mop soo bf tank swap"] = &MopSooActionContext::mop_soo_bf_tank_swap;
        creators["mop soo pk tank swap"] = &MopSooActionContext::mop_soo_pk_tank_swap;
        creators["mop soo gh tank swap"] = &MopSooActionContext::mop_soo_gh_tank_swap;
        creators["mop soo heal npc"] = &MopSooActionContext::mop_soo_heal_npc;
    }

private:
    static Action* mop_soo_escape(PlayerbotAI* botAI) { return new MopSooEscapeAction(botAI); }
    static Action* mop_soo_focus_target(PlayerbotAI* botAI) { return new MopSooFocusAction(botAI); }
    static Action* mop_soo_im_tank_swap(PlayerbotAI* botAI) { return new MopSooImmerseusTankSwapAction(botAI); }
    static Action* mop_soo_nr_tank_swap(PlayerbotAI* botAI) { return new MopSooNorushenTankSwapAction(botAI); }
    static Action* mop_soo_click(PlayerbotAI* botAI) { return new MopSooClickAction(botAI); }
    static Action* mop_soo_sp_tank_swap(PlayerbotAI* botAI) { return new MopSooPrideTankSwapAction(botAI); }
    static Action* mop_soo_ij_tank_swap(PlayerbotAI* botAI) { return new MopSooJuggernautTankSwapAction(botAI); }
    static Action* mop_soo_ds_tank_swap(PlayerbotAI* botAI) { return new MopSooShamansTankSwapAction(botAI); }
    static Action* mop_soo_nz_tank_swap(PlayerbotAI* botAI) { return new MopSooNazgrimTankSwapAction(botAI); }
    static Action* mop_soo_tk_tank_swap(PlayerbotAI* botAI) { return new MopSooThokTankSwapAction(botAI); }
    static Action* mop_soo_bf_tank_swap(PlayerbotAI* botAI) { return new MopSooBlackfuseTankSwapAction(botAI); }
    static Action* mop_soo_pk_tank_swap(PlayerbotAI* botAI) { return new MopSooParagonsTankSwapAction(botAI); }
    static Action* mop_soo_gh_tank_swap(PlayerbotAI* botAI) { return new MopSooGarroshTankSwapAction(botAI); }
    static Action* mop_soo_heal_npc(PlayerbotAI* botAI) { return new MopSooHealNpcAction(botAI); }
};

#endif
