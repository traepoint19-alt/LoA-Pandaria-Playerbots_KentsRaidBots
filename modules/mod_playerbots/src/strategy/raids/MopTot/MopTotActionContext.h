/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder strategy "mop-tot" - action context.

#ifndef PLAYERBOTS_MOPTOTACTIONCONTEXT_H
#define PLAYERBOTS_MOPTOTACTIONCONTEXT_H

#include "Action.h"
#include "AiObjectContext.h"
#include "MopTotActions.h"
#include "NamedObjectContext.h"

class MopTotActionContext : public NamedObjectContext<Action>
{
public:
    MopTotActionContext()
    {
        creators["mop tot escape"] = &MopTotActionContext::mop_tot_escape;
        creators["mop tot focus target"] = &MopTotActionContext::mop_tot_focus_target;
        creators["mop tot jr tank swap"] = &MopTotActionContext::mop_tot_jr_tank_swap;
        creators["mop tot hd tank swap"] = &MopTotActionContext::mop_tot_hd_tank_swap;
        creators["mop tot hd use orb"] = &MopTotActionContext::mop_tot_hd_use_orb;
        creators["mop tot ce tank swap"] = &MopTotActionContext::mop_tot_ce_tank_swap;
        creators["mop tot tt kick shell"] = &MopTotActionContext::mop_tot_tt_kick_shell;
        creators["mop tot jk tank swap"] = &MopTotActionContext::mop_tot_jk_tank_swap;
        creators["mop tot du tank swap"] = &MopTotActionContext::mop_tot_du_tank_swap;
        creators["mop tot pr tank swap"] = &MopTotActionContext::mop_tot_pr_tank_swap;
        creators["mop tot da tank swap"] = &MopTotActionContext::mop_tot_da_tank_swap;
        creators["mop tot da stop casting"] = &MopTotActionContext::mop_tot_da_stop_casting;
        creators["mop tot iq tank swap"] = &MopTotActionContext::mop_tot_iq_tank_swap;
        creators["mop tot tc tank swap"] = &MopTotActionContext::mop_tot_tc_tank_swap;
        creators["mop tot ls tank swap"] = &MopTotActionContext::mop_tot_ls_tank_swap;
    }

private:
    static Action* mop_tot_escape(PlayerbotAI* botAI) { return new MopTotEscapeAction(botAI); }
    static Action* mop_tot_focus_target(PlayerbotAI* botAI) { return new MopTotFocusAction(botAI); }
    static Action* mop_tot_jr_tank_swap(PlayerbotAI* botAI) { return new MopTotJinrokhTankSwapAction(botAI); }
    static Action* mop_tot_hd_tank_swap(PlayerbotAI* botAI) { return new MopTotHorridonTankSwapAction(botAI); }
    static Action* mop_tot_hd_use_orb(PlayerbotAI* botAI) { return new MopTotHorridonOrbAction(botAI); }
    static Action* mop_tot_ce_tank_swap(PlayerbotAI* botAI) { return new MopTotMalakkTankSwapAction(botAI); }
    static Action* mop_tot_tt_kick_shell(PlayerbotAI* botAI) { return new MopTotKickShellAction(botAI); }
    static Action* mop_tot_jk_tank_swap(PlayerbotAI* botAI) { return new MopTotJikunTankSwapAction(botAI); }
    static Action* mop_tot_du_tank_swap(PlayerbotAI* botAI) { return new MopTotDurumuTankSwapAction(botAI); }
    static Action* mop_tot_pr_tank_swap(PlayerbotAI* botAI) { return new MopTotPrimordiusTankSwapAction(botAI); }
    static Action* mop_tot_da_tank_swap(PlayerbotAI* botAI) { return new MopTotMassiveGolemTankSwapAction(botAI); }
    static Action* mop_tot_da_stop_casting(PlayerbotAI* botAI) { return new MopTotStopCastingAction(botAI); }
    static Action* mop_tot_iq_tank_swap(PlayerbotAI* botAI) { return new MopTotQuilenTankSwapAction(botAI); }
    static Action* mop_tot_tc_tank_swap(PlayerbotAI* botAI) { return new MopTotSuenTankSwapAction(botAI); }
    static Action* mop_tot_ls_tank_swap(PlayerbotAI* botAI) { return new MopTotLeiShenTankSwapAction(botAI); }
};

#endif
