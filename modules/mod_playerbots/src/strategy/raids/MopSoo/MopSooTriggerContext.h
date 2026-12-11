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
        creators["mop soo heal npc"] = &MopSooTriggerContext::mop_soo_heal_npc;
        creators["mop soo fp field"] = &MopSooTriggerContext::mop_soo_fp_field;
        creators["mop soo fp ground"] = &MopSooTriggerContext::mop_soo_fp_ground;
        creators["mop soo nr beam"] = &MopSooTriggerContext::mop_soo_nr_beam;
        creators["mop soo nr expel"] = &MopSooTriggerContext::mop_soo_nr_expel;
        creators["mop soo nr soak"] = &MopSooTriggerContext::mop_soo_nr_soak;
        creators["mop soo nr tank swap"] = &MopSooTriggerContext::mop_soo_nr_tank_swap;
        creators["mop soo click"] = &MopSooTriggerContext::mop_soo_click;
        creators["mop soo sp prison"] = &MopSooTriggerContext::mop_soo_sp_prison;
        creators["mop soo sp reflection"] = &MopSooTriggerContext::mop_soo_sp_reflection;
        creators["mop soo sp spread"] = &MopSooTriggerContext::mop_soo_sp_spread;
        creators["mop soo sp gift"] = &MopSooTriggerContext::mop_soo_sp_gift;
        creators["mop soo sp tank swap"] = &MopSooTriggerContext::mop_soo_sp_tank_swap;
        creators["mop soo gk ground"] = &MopSooTriggerContext::mop_soo_gk_ground;
        creators["mop soo gk stack"] = &MopSooTriggerContext::mop_soo_gk_stack;
        creators["mop soo ij cone"] = &MopSooTriggerContext::mop_soo_ij_cone;
        creators["mop soo ij ground"] = &MopSooTriggerContext::mop_soo_ij_ground;
        creators["mop soo ij kite"] = &MopSooTriggerContext::mop_soo_ij_kite;
        creators["mop soo ij tank swap"] = &MopSooTriggerContext::mop_soo_ij_tank_swap;
        creators["mop soo ds line"] = &MopSooTriggerContext::mop_soo_ds_line;
        creators["mop soo ds ground"] = &MopSooTriggerContext::mop_soo_ds_ground;
        creators["mop soo ds tank swap"] = &MopSooTriggerContext::mop_soo_ds_tank_swap;
        creators["mop soo nz ground"] = &MopSooTriggerContext::mop_soo_nz_ground;
        creators["mop soo nz tank swap"] = &MopSooTriggerContext::mop_soo_nz_tank_swap;
        creators["mop soo mk cone"] = &MopSooTriggerContext::mop_soo_mk_cone;
        creators["mop soo mk soak"] = &MopSooTriggerContext::mop_soo_mk_soak;
        creators["mop soo spoils ground"] = &MopSooTriggerContext::mop_soo_spoils_ground;
        creators["mop soo tk kite"] = &MopSooTriggerContext::mop_soo_tk_kite;
        creators["mop soo tk ground"] = &MopSooTriggerContext::mop_soo_tk_ground;
        creators["mop soo tk flank"] = &MopSooTriggerContext::mop_soo_tk_flank;
        creators["mop soo tk tank swap"] = &MopSooTriggerContext::mop_soo_tk_tank_swap;
        creators["mop soo bf kite"] = &MopSooTriggerContext::mop_soo_bf_kite;
        creators["mop soo bf ground"] = &MopSooTriggerContext::mop_soo_bf_ground;
        creators["mop soo bf tank swap"] = &MopSooTriggerContext::mop_soo_bf_tank_swap;
        creators["mop soo pk reave"] = &MopSooTriggerContext::mop_soo_pk_reave;
        creators["mop soo pk ground"] = &MopSooTriggerContext::mop_soo_pk_ground;
        creators["mop soo pk tank swap"] = &MopSooTriggerContext::mop_soo_pk_tank_swap;
        creators["mop soo gh star"] = &MopSooTriggerContext::mop_soo_gh_star;
        creators["mop soo gh ground"] = &MopSooTriggerContext::mop_soo_gh_ground;
        creators["mop soo gh whirl"] = &MopSooTriggerContext::mop_soo_gh_whirl;
        creators["mop soo gh tank swap"] = &MopSooTriggerContext::mop_soo_gh_tank_swap;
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
    static Trigger* mop_soo_heal_npc(PlayerbotAI* botAI) { return new MopSooHealNpcTrigger(botAI); }
    static Trigger* mop_soo_fp_field(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo fp field", MopSoo::HazardKind::FpField);
    }
    static Trigger* mop_soo_fp_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo fp ground", MopSoo::HazardKind::FpGround);
    }
    static Trigger* mop_soo_nr_beam(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo nr beam", MopSoo::HazardKind::NrBeam);
    }
    static Trigger* mop_soo_nr_expel(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo nr expel", MopSoo::HazardKind::NrExpel);
    }
    static Trigger* mop_soo_nr_soak(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo nr soak", MopSoo::HazardKind::NrSoak);
    }
    static Trigger* mop_soo_nr_tank_swap(PlayerbotAI* botAI) { return new MopSooNorushenTankSwapTrigger(botAI); }
    static Trigger* mop_soo_click(PlayerbotAI* botAI) { return new MopSooClickTrigger(botAI); }
    static Trigger* mop_soo_sp_prison(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo sp prison", MopSoo::HazardKind::SpPrison);
    }
    static Trigger* mop_soo_sp_reflection(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo sp reflection", MopSoo::HazardKind::SpReflection);
    }
    static Trigger* mop_soo_sp_spread(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo sp spread", MopSoo::HazardKind::SpSpread);
    }
    static Trigger* mop_soo_sp_gift(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo sp gift", MopSoo::HazardKind::SpGift);
    }
    static Trigger* mop_soo_sp_tank_swap(PlayerbotAI* botAI) { return new MopSooPrideTankSwapTrigger(botAI); }
    static Trigger* mop_soo_gk_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo gk ground", MopSoo::HazardKind::GkGround);
    }
    static Trigger* mop_soo_gk_stack(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo gk stack", MopSoo::HazardKind::GkStack);
    }
    static Trigger* mop_soo_ij_cone(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo ij cone", MopSoo::HazardKind::IjCone);
    }
    static Trigger* mop_soo_ij_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo ij ground", MopSoo::HazardKind::IjGround);
    }
    static Trigger* mop_soo_ij_kite(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo ij kite", MopSoo::HazardKind::IjKite);
    }
    static Trigger* mop_soo_ij_tank_swap(PlayerbotAI* botAI) { return new MopSooJuggernautTankSwapTrigger(botAI); }
    static Trigger* mop_soo_ds_line(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo ds line", MopSoo::HazardKind::DsLine);
    }
    static Trigger* mop_soo_ds_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo ds ground", MopSoo::HazardKind::DsGround);
    }
    static Trigger* mop_soo_ds_tank_swap(PlayerbotAI* botAI) { return new MopSooShamansTankSwapTrigger(botAI); }
    static Trigger* mop_soo_nz_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo nz ground", MopSoo::HazardKind::NzGround);
    }
    static Trigger* mop_soo_nz_tank_swap(PlayerbotAI* botAI) { return new MopSooNazgrimTankSwapTrigger(botAI); }
    static Trigger* mop_soo_mk_cone(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo mk cone", MopSoo::HazardKind::MkCone);
    }
    static Trigger* mop_soo_mk_soak(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo mk soak", MopSoo::HazardKind::MkSoak);
    }
    static Trigger* mop_soo_spoils_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo spoils ground", MopSoo::HazardKind::SpoilsGround);
    }
    static Trigger* mop_soo_tk_kite(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo tk kite", MopSoo::HazardKind::TkKite);
    }
    static Trigger* mop_soo_tk_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo tk ground", MopSoo::HazardKind::TkGround);
    }
    static Trigger* mop_soo_tk_flank(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo tk flank", MopSoo::HazardKind::TkFlank);
    }
    static Trigger* mop_soo_tk_tank_swap(PlayerbotAI* botAI) { return new MopSooThokTankSwapTrigger(botAI); }
    static Trigger* mop_soo_bf_kite(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo bf kite", MopSoo::HazardKind::BfKite);
    }
    static Trigger* mop_soo_bf_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo bf ground", MopSoo::HazardKind::BfGround);
    }
    static Trigger* mop_soo_bf_tank_swap(PlayerbotAI* botAI) { return new MopSooBlackfuseTankSwapTrigger(botAI); }
    static Trigger* mop_soo_pk_reave(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo pk reave", MopSoo::HazardKind::PkReave);
    }
    static Trigger* mop_soo_pk_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo pk ground", MopSoo::HazardKind::PkGround);
    }
    static Trigger* mop_soo_pk_tank_swap(PlayerbotAI* botAI) { return new MopSooParagonsTankSwapTrigger(botAI); }
    static Trigger* mop_soo_gh_star(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo gh star", MopSoo::HazardKind::GhStar);
    }
    static Trigger* mop_soo_gh_ground(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo gh ground", MopSoo::HazardKind::GhGround);
    }
    static Trigger* mop_soo_gh_whirl(PlayerbotAI* botAI)
    {
        return new MopSooHazardTrigger(botAI, "mop soo gh whirl", MopSoo::HazardKind::GhWhirl);
    }
    static Trigger* mop_soo_gh_tank_swap(PlayerbotAI* botAI) { return new MopSooGarroshTankSwapTrigger(botAI); }
    static Trigger* mop_soo_focus_target(PlayerbotAI* botAI) { return new MopSooFocusTrigger(botAI); }
};

#endif
