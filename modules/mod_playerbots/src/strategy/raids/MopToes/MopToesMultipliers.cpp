/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopToesMultipliers.h"
#include "AiObjectContext.h"
#include "MopToesActions.h"
#include "MopToesShared.h"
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

float MopToesTauntMultiplier::GetValue(Action* action)
{
    if (!IsTaunt(action))
        return 1.0f;

    return MopToes::LeiShiBlockTaunt(bot) ? 0.0f : 1.0f;
}

float MopToesHazardMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;

    if (dynamic_cast<MopToesEscapeAction*>(action))
        return 1.0f;

    auto const& hazard = AI_VALUE_REF(MopToes::Hazard, "mop toes hazard");
    return hazard.kind == MopToes::HazardKind::None ? 1.0f : 0.0f;
}
