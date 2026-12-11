/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopTotActions.h"
#include "AiObjectContext.h"
#include "MopTotShared.h"
#include "GameObject.h"
#include "Playerbots.h"
#include <cmath>

bool MopTotEscapeAction::Execute(Event /*event*/)
{
    MopTot::Hazard const hazard = AI_VALUE(MopTot::Hazard, "mop tot hazard");
    if (hazard.kind == MopTot::HazardKind::None || IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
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

bool MopTotJinrokhTankSwapAction::Execute(Event /*event*/)
{
    Creature* jinrokh = MopTot::FindJinrokh(bot);
    if (!jinrokh || AI_VALUE(Unit*, "current target") == jinrokh)
        return false;

    return Attack(jinrokh);
}

bool MopTotHorridonTankSwapAction::Execute(Event /*event*/)
{
    Creature* horridon = MopTot::FindHorridon(bot);
    if (!horridon || AI_VALUE(Unit*, "current target") == horridon)
        return false;

    return Attack(horridon);
}

bool MopTotHorridonOrbAction::Execute(Event /*event*/)
{
    GameObject* orb = MopTot::HorridonOrbForBot(bot);
    if (!orb)
        return false;

    if (bot->GetExactDist2d(orb) > MopTot::HD_ORB_USE_DIST)
        return MoveTo(orb->GetMapId(), orb->GetPositionX(), orb->GetPositionY(), orb->GetPositionZ(), false, false,
                      false, true, MovementPriority::MOVEMENT_COMBAT);

    bot->StopMoving();
    orb->Use(bot);
    return true;
}

bool MopTotMalakkTankSwapAction::Execute(Event /*event*/)
{
    Creature* malakk = MopTot::FindMalakk(bot);
    if (!malakk || AI_VALUE(Unit*, "current target") == malakk)
        return false;

    return Attack(malakk);
}

bool MopTotKickShellAction::Execute(Event /*event*/)
{
    Creature* shell = MopTot::TortosShellForBot(bot);
    Creature* tortos = MopTot::FindTortos(bot);
    if (!shell || !tortos || bot->GetExactDist2d(shell) > MopTot::TT_KICK_BEHIND + 2.0f)
        return false;

    // the shell flies along the kicker's facing, so face Tortos first
    bot->StopMoving();
    bot->SetFacingTo(bot->GetAngle(tortos));
    bot->CastSpell(shell, MopTot::TOT_SPELL_KICK_SHELL, true);
    return true;
}

bool MopTotJikunTankSwapAction::Execute(Event /*event*/)
{
    Creature* jikun = MopTot::FindJikun(bot);
    if (!jikun || AI_VALUE(Unit*, "current target") == jikun)
        return false;

    return Attack(jikun);
}

bool MopTotDurumuTankSwapAction::Execute(Event /*event*/)
{
    Creature* durumu = MopTot::FindDurumu(bot);
    if (!durumu || AI_VALUE(Unit*, "current target") == durumu)
        return false;

    return Attack(durumu);
}

bool MopTotPrimordiusTankSwapAction::Execute(Event /*event*/)
{
    Creature* primordius = MopTot::FindPrimordius(bot);
    if (!primordius || AI_VALUE(Unit*, "current target") == primordius)
        return false;

    return Attack(primordius);
}

bool MopTotMassiveGolemTankSwapAction::Execute(Event /*event*/)
{
    Creature* golem = MopTot::FindMassiveGolem(bot);
    if (!golem || AI_VALUE(Unit*, "current target") == golem)
        return false;

    return Attack(golem);
}

bool MopTotStopCastingAction::Execute(Event /*event*/)
{
    if (bot->IsNonMeleeSpellCasted(false))
        bot->InterruptNonMeleeSpells(false);

    return true;
}

bool MopTotQuilenTankSwapAction::Execute(Event /*event*/)
{
    Creature* quilen = MopTot::FindActiveQuilen(bot);
    if (!quilen || AI_VALUE(Unit*, "current target") == quilen)
        return false;

    return Attack(quilen);
}

bool MopTotSuenTankSwapAction::Execute(Event /*event*/)
{
    Creature* suen = MopTot::FindSuen(bot);
    if (!suen || AI_VALUE(Unit*, "current target") == suen)
        return false;

    return Attack(suen);
}

bool MopTotLeiShenTankSwapAction::Execute(Event /*event*/)
{
    Creature* leiShen = MopTot::FindLeiShen(bot);
    if (!leiShen || AI_VALUE(Unit*, "current target") == leiShen)
        return false;

    return Attack(leiShen);
}

bool MopTotFocusAction::Execute(Event /*event*/)
{
    Unit* target = botAI->GetUnit(AI_VALUE(ObjectGuid, "mop tot focus target"));
    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}
