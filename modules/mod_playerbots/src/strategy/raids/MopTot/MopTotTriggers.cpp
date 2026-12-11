/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopTotTriggers.h"
#include "AiObjectContext.h"
#include "Creature.h"
#include "Playerbots.h"

bool MopTotHazardTrigger::IsActive()
{
    auto const& hazard = AI_VALUE_REF(MopTot::Hazard, "mop tot hazard");
    return hazard.kind == _kind;
}

bool MopTotFocusTrigger::IsActive()
{
    if (!bot->IsInCombat())
        return false;

    ObjectGuid const focus = AI_VALUE(ObjectGuid, "mop tot focus target");
    if (focus.IsEmpty())
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetGUID() != focus;
}

bool MopTotJinrokhTankSwapTrigger::IsActive()
{
    if (!MopTot::JinrokhShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_JINROKH;
}

bool MopTotHorridonTankSwapTrigger::IsActive()
{
    if (!MopTot::HorridonShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_HORRIDON;
}

bool MopTotMalakkTankSwapTrigger::IsActive()
{
    if (!MopTot::MalakkShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_MALAKK;
}

bool MopTotKickShellTrigger::IsActive()
{
    Creature* shell = MopTot::TortosShellForBot(bot);
    return shell && bot->GetExactDist2d(shell) <= MopTot::TT_KICK_BEHIND + 2.0f &&
           AI_VALUE_REF(MopTot::Hazard, "mop tot hazard").kind != MopTot::HazardKind::TtKickSpot;
}

bool MopTotJikunTankSwapTrigger::IsActive()
{
    if (!MopTot::JikunShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_JIKUN;
}

bool MopTotDurumuTankSwapTrigger::IsActive()
{
    if (!MopTot::DurumuShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_DURUMU;
}

bool MopTotPrimordiusTankSwapTrigger::IsActive()
{
    if (!MopTot::PrimordiusShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_PRIMORDIUS;
}

bool MopTotMassiveGolemTankSwapTrigger::IsActive()
{
    if (!MopTot::MassiveGolemShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_MASSIVE_ANIMA_GOLEM;
}

bool MopTotJoltTrigger::IsActive() { return MopTot::AnimusJoltCasting(bot); }

bool MopTotQuilenTankSwapTrigger::IsActive()
{
    if (!MopTot::QuilenShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current != MopTot::FindActiveQuilen(bot);
}

bool MopTotSuenTankSwapTrigger::IsActive()
{
    if (!MopTot::SuenShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_SUEN;
}

bool MopTotLeiShenTankSwapTrigger::IsActive()
{
    if (!MopTot::LeiShenShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopTot::TOT_NPC_LEI_SHEN;
}
