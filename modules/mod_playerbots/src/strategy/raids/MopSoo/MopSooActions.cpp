/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopSooActions.h"
#include "AiObjectContext.h"
#include "MopSooShared.h"
#include "Playerbots.h"
#include <cmath>

bool MopSooEscapeAction::Execute(Event /*event*/)
{
    MopSoo::Hazard const hazard = AI_VALUE(MopSoo::Hazard, "mop soo hazard");
    if (hazard.kind == MopSoo::HazardKind::None || IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
        return false;

    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const bz = bot->GetPositionZ();
    float const dist = std::hypot(hazard.x - bx, hazard.y - by);
    if (dist < 0.5f)
        return false;

    float const baseAngle = std::atan2(hazard.y - by, hazard.x - bx);
    static float const turns[] = {0.0f, 0.6f, -0.6f, 1.2f, -1.2f};
    static float const scales[] = {1.0f, 0.7f, 1.4f, 0.45f};
    for (float const turn : turns)
    {
        for (float const scale : scales)
        {
            float const angle = baseAngle + turn;
            float dx = bx + std::cos(angle) * dist * scale;
            float dy = by + std::sin(angle) * dist * scale;
            float dz = bz;
            if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bx, by, bz, dx, dy, dz))
                continue;

            if (MoveTo(bot->GetMapId(), dx, dy, dz, false, false, true, true, MovementPriority::MOVEMENT_COMBAT))
                return true;
        }
    }

    return false;
}

bool MopSooFocusAction::Execute(Event /*event*/)
{
    Unit* target = botAI->GetUnit(AI_VALUE(ObjectGuid, "mop soo focus target"));
    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

bool MopSooImmerseusTankSwapAction::Execute(Event /*event*/)
{
    Creature* immerseus = MopSoo::FindImmerseus(bot);
    if (!immerseus || AI_VALUE(Unit*, "current target") == immerseus)
        return false;

    return Attack(immerseus);
}

bool MopSooNorushenTankSwapAction::Execute(Event /*event*/)
{
    Creature* amalgam = MopSoo::FindAmalgam(bot);
    if (!amalgam || AI_VALUE(Unit*, "current target") == amalgam)
        return false;

    return Attack(amalgam);
}

bool MopSooPrideTankSwapAction::Execute(Event /*event*/)
{
    Creature* sha = MopSoo::FindShaOfPride(bot);
    if (!sha || AI_VALUE(Unit*, "current target") == sha)
        return false;

    return Attack(sha);
}

bool MopSooJuggernautTankSwapAction::Execute(Event /*event*/)
{
    Creature* jugg = MopSoo::FindIronJuggernaut(bot);
    if (!jugg || AI_VALUE(Unit*, "current target") == jugg)
        return false;

    return Attack(jugg);
}

bool MopSooShamansTankSwapAction::Execute(Event /*event*/)
{
    Creature* haromm = MopSoo::FindHaromm(bot);
    if (!haromm || AI_VALUE(Unit*, "current target") == haromm)
        return false;

    return Attack(haromm);
}

bool MopSooNazgrimTankSwapAction::Execute(Event /*event*/)
{
    Creature* nazgrim = MopSoo::FindNazgrim(bot);
    if (!nazgrim || AI_VALUE(Unit*, "current target") == nazgrim)
        return false;

    return Attack(nazgrim);
}

bool MopSooThokTankSwapAction::Execute(Event /*event*/)
{
    Creature* thok = MopSoo::FindThok(bot);
    if (!thok || AI_VALUE(Unit*, "current target") == thok)
        return false;

    return Attack(thok);
}

bool MopSooBlackfuseTankSwapAction::Execute(Event /*event*/)
{
    Creature* blackfuse = MopSoo::FindBlackfuse(bot);
    if (!blackfuse || AI_VALUE(Unit*, "current target") == blackfuse)
        return false;

    return Attack(blackfuse);
}

bool MopSooParagonsTankSwapAction::Execute(Event /*event*/)
{
    Creature* paragon = MopSoo::ParagonToTaunt(bot);
    if (!paragon || AI_VALUE(Unit*, "current target") == paragon)
        return false;

    return Attack(paragon);
}

bool MopSooGarroshTankSwapAction::Execute(Event /*event*/)
{
    Creature* garrosh = MopSoo::FindGarrosh(bot);
    if (!garrosh || AI_VALUE(Unit*, "current target") == garrosh)
        return false;

    return Attack(garrosh);
}

bool MopSooClickAction::Execute(Event /*event*/)
{
    Creature* target = MopSoo::ClickTarget(bot);
    if (!target)
        return false;

    float const range =
        target->GetEntry() == MopSoo::SOO_NPC_CRAWLER_MINE ? MopSoo::IJ_CLICK_RANGE : MopSoo::NR_ORB_CLICK_RANGE;
    if (bot->GetExactDist2d(target) > range)
        return MoveTo(target->GetMapId(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), false,
                      false, false, true, MovementPriority::MOVEMENT_COMBAT);

    bot->StopMoving();
    target->HandleSpellClick(bot);
    return true;
}

bool MopSooHealNpcAction::Execute(Event /*event*/)
{
    Creature* puddle = MopSoo::CreatureToHeal(bot);
    if (!puddle)
        return false;

    static char const* const heals[] = {"greater heal", "heal", "flash heal",                     // priest
                                        "divine light", "holy light", "flash of light",           // paladin
                                        "healing touch", "nourish", "regrowth",                   // druid
                                        "greater healing wave", "healing wave", "healing surge",  // shaman
                                        "surging mist", "enveloping mist"};                       // monk
    for (char const* heal : heals)
        if (botAI->CanCastSpell(heal, puddle) && botAI->CastSpell(heal, puddle))
            return true;

    return false;
}
