/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopSooTriggers.h"
#include "AiObjectContext.h"
#include "Creature.h"
#include "Playerbots.h"

bool MopSooHazardTrigger::IsActive()
{
    auto const& hazard = AI_VALUE_REF(MopSoo::Hazard, "mop soo hazard");
    return hazard.kind == _kind;
}

bool MopSooFocusTrigger::IsActive()
{
    if (!bot->IsInCombat())
        return false;

    ObjectGuid const focus = AI_VALUE(ObjectGuid, "mop soo focus target");
    if (focus.IsEmpty())
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetGUID() != focus;
}

bool MopSooImmerseusTankSwapTrigger::IsActive()
{
    if (!MopSoo::ImmerseusShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_IMMERSEUS;
}

bool MopSooPrideTankSwapTrigger::IsActive()
{
    if (!MopSoo::PrideShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_SHA_OF_PRIDE;
}

bool MopSooJuggernautTankSwapTrigger::IsActive()
{
    if (!MopSoo::JuggernautShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_IRON_JUGGERNAUT;
}

bool MopSooShamansTankSwapTrigger::IsActive()
{
    if (!MopSoo::ShamansShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_HAROMM;
}

bool MopSooNazgrimTankSwapTrigger::IsActive()
{
    if (!MopSoo::NazgrimShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_NAZGRIM;
}

bool MopSooThokTankSwapTrigger::IsActive()
{
    if (!MopSoo::ThokShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_THOK;
}

bool MopSooBlackfuseTankSwapTrigger::IsActive()
{
    if (!MopSoo::BlackfuseShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_BLACKFUSE;
}

bool MopSooParagonsTankSwapTrigger::IsActive()
{
    Creature* paragon = MopSoo::ParagonToTaunt(bot);
    return paragon && AI_VALUE(Unit*, "current target") != paragon;
}

bool MopSooGarroshTankSwapTrigger::IsActive()
{
    if (!MopSoo::GarroshShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_GARROSH;
}

bool MopSooNorushenTankSwapTrigger::IsActive()
{
    if (!MopSoo::NorushenShouldTaunt(bot))
        return false;

    Unit* current = AI_VALUE(Unit*, "current target");
    return !current || current->GetEntry() != MopSoo::SOO_NPC_AMALGAM;
}
