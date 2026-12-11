/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopSooMultipliers.h"
#include "AiObjectContext.h"
#include "MopSooActions.h"
#include "MopSooShared.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include <string>
#include "ReachTargetActions.h"
#include "GenericSpellActions.h"
#include "PlayerbotSpec.h"
#include "Unit.h"

namespace
{
// The class taunts by action name (same list as raids/MopMsv/MopMsvMultipliers.cpp).
bool IsTaunt(Action* action)
{
    static char const* const names[] = {"taunt", "growl", "dark command", "death grip", "hand of reckoning",
                                        "provoke", "challenging roar", "righteous defense"};
    std::string const name = action->getName();
    for (char const* taunt : names)
        if (name == taunt)
            return true;

    return false;
}
}  // namespace

float MopSooTauntMultiplier::GetValue(Action* action)
{
    if (!IsTaunt(action))
        return 1.0f;

    return MopSoo::ImmerseusBlockTaunt(bot) || MopSoo::NorushenBlockTaunt(bot) ||
           MopSoo::PrideBlockTaunt(bot) || MopSoo::JuggernautBlockTaunt(bot) ||
           MopSoo::ShamansBlockTaunt(bot, AI_VALUE(Unit*, "current target")) ||
           MopSoo::NazgrimBlockTaunt(bot) || MopSoo::ThokBlockTaunt(bot) ||
           MopSoo::BlackfuseBlockTaunt(bot) ||
           MopSoo::ParagonsBlockTaunt(bot, AI_VALUE(Unit*, "current target")) ||
           MopSoo::GarroshBlockTaunt(bot) ? 0.0f : 1.0f;
}

float MopSooNazgrimStanceMultiplier::GetValue(Action* action)
{
    if (!PlayerBotSpec::IsDps(bot) || !dynamic_cast<CastSpellAction*>(action))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || target->GetEntry() != MopSoo::SOO_NPC_NAZGRIM || !target->HasAura(MopSoo::SOO_SPELL_DEFENSIVE_STANCE))
        return 1.0f;

    return 0.0f;
}

float MopSooHazardMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;

    if (dynamic_cast<MopSooEscapeAction*>(action))
        return 1.0f;

    auto const& hazard = AI_VALUE_REF(MopSoo::Hazard, "mop soo hazard");
    return hazard.kind == MopSoo::HazardKind::None ? 1.0f : 0.0f;
}
