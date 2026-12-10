/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopTotMultipliers.h"
#include "AiObjectContext.h"
#include "MopTotActions.h"
#include "MopTotShared.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include <string>
#include "ReachTargetActions.h"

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

float MopTotTauntMultiplier::GetValue(Action* action)
{
    if (!IsTaunt(action))
        return 1.0f;

    return MopTot::JinrokhBlockTaunt(bot) || MopTot::HorridonBlockTaunt(bot) || MopTot::MalakkBlockTaunt(bot) ||
                       MopTot::JikunBlockTaunt(bot) || MopTot::DurumuBlockTaunt(bot) ||
                       MopTot::PrimordiusBlockTaunt(bot) || MopTot::MassiveGolemBlockTaunt(bot) ||
                       MopTot::QuilenBlockTaunt(bot) || MopTot::SuenBlockTaunt(bot) ||
                       MopTot::LeiShenBlockTaunt(bot)
               ? 0.0f
               : 1.0f;
}

float MopTotHazardMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;

    if (dynamic_cast<MopTotEscapeAction*>(action))
        return 1.0f;

    auto const& hazard = AI_VALUE_REF(MopTot::Hazard, "mop tot hazard");
    return hazard.kind == MopTot::HazardKind::None ? 1.0f : 0.0f;
}
