/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Throne of Thunder strategy "mop-tot" - trigger context.

#ifndef PLAYERBOTS_MOPTOTTRIGGERCONTEXT_H
#define PLAYERBOTS_MOPTOTTRIGGERCONTEXT_H

#include "AiObjectContext.h"
#include "MopTotTriggers.h"
#include "NamedObjectContext.h"

class MopTotTriggerContext : public NamedObjectContext<Trigger>
{
public:
    MopTotTriggerContext()
    {
        creators["mop tot jr orb kite"] = &MopTotTriggerContext::mop_tot_jr_orb_kite;
        creators["mop tot jr fissure"] = &MopTotTriggerContext::mop_tot_jr_fissure;
        creators["mop tot jr water"] = &MopTotTriggerContext::mop_tot_jr_water;
        creators["mop tot jr tank swap"] = &MopTotTriggerContext::mop_tot_jr_tank_swap;
        creators["mop tot hd swipe"] = &MopTotTriggerContext::mop_tot_hd_swipe;
        creators["mop tot hd ground"] = &MopTotTriggerContext::mop_tot_hd_ground;
        creators["mop tot hd tank swap"] = &MopTotTriggerContext::mop_tot_hd_tank_swap;
        creators["mop tot hd use orb"] = &MopTotTriggerContext::mop_tot_hd_use_orb;
        creators["mop tot ce quicksand"] = &MopTotTriggerContext::mop_tot_ce_quicksand;
        creators["mop tot ce tank swap"] = &MopTotTriggerContext::mop_tot_ce_tank_swap;
        creators["mop tot tt ground"] = &MopTotTriggerContext::mop_tot_tt_ground;
        creators["mop tot tt kick spot"] = &MopTotTriggerContext::mop_tot_tt_kick_spot;
        creators["mop tot tt kick shell"] = &MopTotTriggerContext::mop_tot_tt_kick_shell;
        creators["mop tot mg ground"] = &MopTotTriggerContext::mop_tot_mg_ground;
        creators["mop tot mg torrent"] = &MopTotTriggerContext::mop_tot_mg_torrent;
        creators["mop tot jk pool"] = &MopTotTriggerContext::mop_tot_jk_pool;
        creators["mop tot jk tank swap"] = &MopTotTriggerContext::mop_tot_jk_tank_swap;
        creators["mop tot du maze"] = &MopTotTriggerContext::mop_tot_du_maze;
        creators["mop tot du force"] = &MopTotTriggerContext::mop_tot_du_force;
        creators["mop tot du beam"] = &MopTotTriggerContext::mop_tot_du_beam;
        creators["mop tot du fog spot"] = &MopTotTriggerContext::mop_tot_du_fog_spot;
        creators["mop tot du ground"] = &MopTotTriggerContext::mop_tot_du_ground;
        creators["mop tot du tank swap"] = &MopTotTriggerContext::mop_tot_du_tank_swap;
        creators["mop tot pr pool"] = &MopTotTriggerContext::mop_tot_pr_pool;
        creators["mop tot pr spread"] = &MopTotTriggerContext::mop_tot_pr_spread;
        creators["mop tot pr tank swap"] = &MopTotTriggerContext::mop_tot_pr_tank_swap;
        creators["mop tot da wake"] = &MopTotTriggerContext::mop_tot_da_wake;
        creators["mop tot da tank swap"] = &MopTotTriggerContext::mop_tot_da_tank_swap;
        creators["mop tot da jolt"] = &MopTotTriggerContext::mop_tot_da_jolt;
        creators["mop tot iq ground"] = &MopTotTriggerContext::mop_tot_iq_ground;
        creators["mop tot iq dead zone"] = &MopTotTriggerContext::mop_tot_iq_dead_zone;
        creators["mop tot iq tank swap"] = &MopTotTriggerContext::mop_tot_iq_tank_swap;
        creators["mop tot tc ground"] = &MopTotTriggerContext::mop_tot_tc_ground;
        creators["mop tot tc tank swap"] = &MopTotTriggerContext::mop_tot_tc_tank_swap;
        creators["mop tot ls decapitate"] = &MopTotTriggerContext::mop_tot_ls_decapitate;
        creators["mop tot ls whip"] = &MopTotTriggerContext::mop_tot_ls_whip;
        creators["mop tot ls ground"] = &MopTotTriggerContext::mop_tot_ls_ground;
        creators["mop tot ls tank swap"] = &MopTotTriggerContext::mop_tot_ls_tank_swap;
        creators["mop tot focus target"] = &MopTotTriggerContext::mop_tot_focus_target;
    }

private:
    static Trigger* mop_tot_jr_orb_kite(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot jr orb kite", MopTot::HazardKind::JrOrbKite);
    }

    static Trigger* mop_tot_jr_fissure(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot jr fissure", MopTot::HazardKind::JrFissure);
    }

    static Trigger* mop_tot_jr_water(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot jr water", MopTot::HazardKind::JrWater);
    }

    static Trigger* mop_tot_hd_swipe(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot hd swipe", MopTot::HazardKind::HdSwipe);
    }

    static Trigger* mop_tot_hd_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot hd ground", MopTot::HazardKind::HdGround);
    }

    static Trigger* mop_tot_hd_tank_swap(PlayerbotAI* botAI) { return new MopTotHorridonTankSwapTrigger(botAI); }
    static Trigger* mop_tot_hd_use_orb(PlayerbotAI* botAI) { return new MopTotHorridonOrbTrigger(botAI); }

    static Trigger* mop_tot_ce_quicksand(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot ce quicksand", MopTot::HazardKind::CeQuicksand);
    }

    static Trigger* mop_tot_ce_tank_swap(PlayerbotAI* botAI) { return new MopTotMalakkTankSwapTrigger(botAI); }

    static Trigger* mop_tot_tt_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot tt ground", MopTot::HazardKind::TtGround);
    }

    static Trigger* mop_tot_tt_kick_spot(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot tt kick spot", MopTot::HazardKind::TtKickSpot);
    }

    static Trigger* mop_tot_tt_kick_shell(PlayerbotAI* botAI) { return new MopTotKickShellTrigger(botAI); }

    static Trigger* mop_tot_mg_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot mg ground", MopTot::HazardKind::MgGround);
    }

    static Trigger* mop_tot_mg_torrent(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot mg torrent", MopTot::HazardKind::MgTorrent);
    }

    static Trigger* mop_tot_jk_pool(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot jk pool", MopTot::HazardKind::JkPool);
    }

    static Trigger* mop_tot_jk_tank_swap(PlayerbotAI* botAI) { return new MopTotJikunTankSwapTrigger(botAI); }

    static Trigger* mop_tot_du_maze(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot du maze", MopTot::HazardKind::DuMaze);
    }
    static Trigger* mop_tot_du_force(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot du force", MopTot::HazardKind::DuForce);
    }
    static Trigger* mop_tot_du_beam(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot du beam", MopTot::HazardKind::DuBeam);
    }
    static Trigger* mop_tot_du_fog_spot(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot du fog spot", MopTot::HazardKind::DuFogSpot);
    }
    static Trigger* mop_tot_du_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot du ground", MopTot::HazardKind::DuGround);
    }
    static Trigger* mop_tot_du_tank_swap(PlayerbotAI* botAI) { return new MopTotDurumuTankSwapTrigger(botAI); }
    static Trigger* mop_tot_pr_pool(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot pr pool", MopTot::HazardKind::PrPool);
    }
    static Trigger* mop_tot_pr_spread(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot pr spread", MopTot::HazardKind::PrSpread);
    }
    static Trigger* mop_tot_pr_tank_swap(PlayerbotAI* botAI) { return new MopTotPrimordiusTankSwapTrigger(botAI); }
    static Trigger* mop_tot_da_wake(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot da wake", MopTot::HazardKind::DaWake);
    }
    static Trigger* mop_tot_da_tank_swap(PlayerbotAI* botAI) { return new MopTotMassiveGolemTankSwapTrigger(botAI); }
    static Trigger* mop_tot_da_jolt(PlayerbotAI* botAI) { return new MopTotJoltTrigger(botAI); }
    static Trigger* mop_tot_iq_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot iq ground", MopTot::HazardKind::IqGround);
    }
    static Trigger* mop_tot_iq_dead_zone(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot iq dead zone", MopTot::HazardKind::IqDeadZone);
    }
    static Trigger* mop_tot_iq_tank_swap(PlayerbotAI* botAI) { return new MopTotQuilenTankSwapTrigger(botAI); }
    static Trigger* mop_tot_tc_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot tc ground", MopTot::HazardKind::TcGround);
    }
    static Trigger* mop_tot_tc_tank_swap(PlayerbotAI* botAI) { return new MopTotSuenTankSwapTrigger(botAI); }
    static Trigger* mop_tot_ls_decapitate(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot ls decapitate", MopTot::HazardKind::LsDecapitate);
    }
    static Trigger* mop_tot_ls_whip(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot ls whip", MopTot::HazardKind::LsWhip);
    }
    static Trigger* mop_tot_ls_ground(PlayerbotAI* botAI)
    {
        return new MopTotHazardTrigger(botAI, "mop tot ls ground", MopTot::HazardKind::LsGround);
    }
    static Trigger* mop_tot_ls_tank_swap(PlayerbotAI* botAI) { return new MopTotLeiShenTankSwapTrigger(botAI); }
    static Trigger* mop_tot_jr_tank_swap(PlayerbotAI* botAI) { return new MopTotJinrokhTankSwapTrigger(botAI); }
    static Trigger* mop_tot_focus_target(PlayerbotAI* botAI) { return new MopTotFocusTrigger(botAI); }
};

#endif
