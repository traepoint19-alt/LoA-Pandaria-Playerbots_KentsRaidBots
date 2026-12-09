/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// Terrace of Endless Spring strategy "mop-toes" - trigger context.

#ifndef PLAYERBOTS_MOPTOESTRIGGERCONTEXT_H
#define PLAYERBOTS_MOPTOESTRIGGERCONTEXT_H

#include "AiObjectContext.h"
#include "MopToesTriggers.h"
#include "NamedObjectContext.h"

class MopToesTriggerContext : public NamedObjectContext<Trigger>
{
public:
    MopToesTriggerContext()
    {
        creators["mop toes pr defiled ground"] = &MopToesTriggerContext::mop_toes_pr_defiled_ground;
        creators["mop toes pr corruption"] = &MopToesTriggerContext::mop_toes_pr_corruption;
        creators["mop toes pr water drag"] = &MopToesTriggerContext::mop_toes_pr_water_drag;
        creators["mop toes ts shadow breath"] = &MopToesTriggerContext::mop_toes_ts_shadow_breath;
        creators["mop toes ts sunbeam"] = &MopToesTriggerContext::mop_toes_ts_sunbeam;
        creators["mop toes ts heal tsulong"] = &MopToesTriggerContext::mop_toes_ts_heal_tsulong;
        creators["mop toes ls hide"] = &MopToesTriggerContext::mop_toes_ls_hide;
        creators["mop toes ls tank swap"] = &MopToesTriggerContext::mop_toes_ls_tank_swap;
        creators["mop toes sf light"] = &MopToesTriggerContext::mop_toes_sf_light;
        creators["mop toes sf wall"] = &MopToesTriggerContext::mop_toes_sf_wall;
        creators["mop toes sf behind spawn"] = &MopToesTriggerContext::mop_toes_sf_behind_spawn;
        creators["mop toes sf return"] = &MopToesTriggerContext::mop_toes_sf_return;
        creators["mop toes focus target"] = &MopToesTriggerContext::mop_toes_focus_target;
    }

private:
    static Trigger* mop_toes_pr_defiled_ground(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes pr defiled ground", MopToes::HazardKind::PrDefiledGround);
    }

    static Trigger* mop_toes_pr_corruption(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes pr corruption", MopToes::HazardKind::PrCorruption);
    }

    static Trigger* mop_toes_pr_water_drag(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes pr water drag", MopToes::HazardKind::PrWaterDrag);
    }

    static Trigger* mop_toes_ts_shadow_breath(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes ts shadow breath", MopToes::HazardKind::TsShadowBreath);
    }

    static Trigger* mop_toes_ts_sunbeam(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes ts sunbeam", MopToes::HazardKind::TsSunbeam);
    }

    static Trigger* mop_toes_ts_heal_tsulong(PlayerbotAI* botAI) { return new MopToesHealTsulongTrigger(botAI); }

    static Trigger* mop_toes_ls_hide(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes ls hide", MopToes::HazardKind::LsHide);
    }

    static Trigger* mop_toes_ls_tank_swap(PlayerbotAI* botAI) { return new MopToesLeiShiTankSwapTrigger(botAI); }

    static Trigger* mop_toes_sf_light(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes sf light", MopToes::HazardKind::SfLight);
    }

    static Trigger* mop_toes_sf_wall(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes sf wall", MopToes::HazardKind::SfWall);
    }

    static Trigger* mop_toes_sf_behind_spawn(PlayerbotAI* botAI)
    {
        return new MopToesHazardTrigger(botAI, "mop toes sf behind spawn", MopToes::HazardKind::SfBehindSpawn);
    }

    static Trigger* mop_toes_sf_return(PlayerbotAI* botAI) { return new MopToesShaReturnTrigger(botAI); }

    static Trigger* mop_toes_focus_target(PlayerbotAI* botAI) { return new MopToesFocusTrigger(botAI); }
};

#endif
