/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopTotShared.h"

#include "Creature.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <cmath>
#include <list>

namespace MopTot
{
namespace
{
float SpellRadius(uint32 spellId, float fallback)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return fallback;

    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        float const radius = effect.CalcRadius();
        if (radius > 0.0f)
            return radius;
    }

    return fallback;
}

bool SetAway(Player* bot, float ox, float oy, float safeDist, float& outX, float& outY)
{
    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const dist = std::hypot(bx - ox, by - oy);
    if (dist >= safeDist)
        return false;

    float const ux = dist < 0.1f ? std::cos(bot->GetOrientation()) : (bx - ox) / dist;
    float const uy = dist < 0.1f ? std::sin(bot->GetOrientation()) : (by - oy) / dist;
    float const step = safeDist - dist + 1.0f;
    outX = bx + ux * step;
    outY = by + uy * step;
    return true;
}

bool CurrentCast(Unit* unit, uint32 spellId)
{
    for (uint32 type = CURRENT_GENERIC_SPELL; type <= CURRENT_CHANNELED_SPELL; ++type)
        if (Spell* spell = unit->GetCurrentSpell(CurrentSpellTypes(type)))
            if (spell->GetSpellInfo() && spell->GetSpellInfo()->Id == spellId)
                return true;

    return false;
}

uint8 StaticWoundStacks(Unit* unit)
{
    Aura* aura = unit ? unit->GetAura(TOT_SPELL_STATIC_WOUND) : nullptr;
    return aura ? aura->GetStackAmount() : 0;
}

float WaterRadius(Creature* water) { return JR_WATER_RADIUS_PER_SCALE * water->GetObjectScale(); }

bool WaterElectrified(Creature* water)
{
    return water->HasAura(TOT_SPELL_ELECTRIFIED_WATER_VISUAL) || CurrentCast(water, TOT_SPELL_ELECTRIFY_WATERS);
}

bool InsideAnyWater(Player* bot, float x, float y, bool electrifiedOnly)
{
    std::list<Creature*> waters;
    bot->GetCreatureListWithEntryInGrid(waters, TOT_NPC_CONDUCTIVE_WATER, 80.0f);
    for (Creature* water : waters)
        if (water && water->IsAlive() && (!electrifiedOnly || WaterElectrified(water)) &&
            std::hypot(x - water->GetPositionX(), y - water->GetPositionY()) <= WaterRadius(water) + 1.5f)
            return true;

    return false;
}

// Out of the given water kind: the nearest edge, plus a margin.
bool OutOfWater(Player* bot, bool electrifiedOnly, Hazard& out)
{
    std::list<Creature*> waters;
    bot->GetCreatureListWithEntryInGrid(waters, TOT_NPC_CONDUCTIVE_WATER, 80.0f);
    for (Creature* water : waters)
    {
        if (!water || !water->IsAlive() || (electrifiedOnly && !WaterElectrified(water)))
            continue;

        if (SetAway(bot, water->GetPositionX(), water->GetPositionY(), WaterRadius(water) + 2.5f, out.x, out.y))
        {
            out.kind = HazardKind::JrWater;
            return true;
        }
    }

    return false;
}

bool JinrokhHazard(Player* bot, Hazard& out)
{
    // Focused Lightning: the fixated player keeps away from its orb and out of any water
    if (bot->HasAura(TOT_SPELL_FOCUSED_LIGHTNING_FIXATE))
    {
        if (OutOfWater(bot, false, out))
            return true;

        std::list<Creature*> orbs;
        bot->GetCreatureListWithEntryInGrid(orbs, TOT_NPC_FOCUSED_LIGHTNING, 60.0f);
        for (Creature* orb : orbs)
        {
            if (!orb || !orb->IsAlive())
                continue;

            float x = 0.0f;
            float y = 0.0f;
            if (SetAway(bot, orb->GetPositionX(), orb->GetPositionY(), JR_ORB_KITE_DIST, x, y) &&
                !InsideAnyWater(bot, x, y, false))
            {
                out.kind = HazardKind::JrOrbKite;
                out.x = x;
                out.y = y;
                return true;
            }
        }
    }

    // Lightning Fissures
    float const fissure = SpellRadius(TOT_SPELL_LIGHTNING_FISSURE_AURA, JR_FISSURE_FALLBACK_RADIUS) + 1.5f;
    std::list<Creature*> fissures;
    bot->GetCreatureListWithEntryInGrid(fissures, TOT_NPC_LIGHTNING_FISSURE, 30.0f);
    for (Creature* c : fissures)
        if (c && c->IsAlive() && SetAway(bot, c->GetPositionX(), c->GetPositionY(), fissure, out.x, out.y))
        {
            out.kind = HazardKind::JrFissure;
            return true;
        }

    // electrified water
    return OutOfWater(bot, true, out);
}

// Jin'rokh on another tank (a player tank), else nullptr.
Player* JinrokhOtherTank(Player* bot)
{
    if (!bot || !bot->IsAlive() || !PlayerBotSpec::IsTank(bot))
        return nullptr;

    Creature* jinrokh = FindJinrokh(bot);
    if (!jinrokh)
        return nullptr;

    Unit* victim = jinrokh->GetVictim();
    if (!victim || victim == bot)
        return nullptr;

    Player* victimPlayer = victim->ToPlayer();
    return victimPlayer && PlayerBotSpec::IsTank(victimPlayer) ? victimPlayer : nullptr;
}
}  // namespace

Creature* FindJinrokh(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* jinrokh = bot->FindNearestCreature(TOT_NPC_JINROKH, 150.0f);
    return jinrokh && jinrokh->IsAlive() && jinrokh->IsInCombat() ? jinrokh : nullptr;
}

bool JinrokhShouldTaunt(Player* bot)
{
    Player* holder = JinrokhOtherTank(bot);
    if (!holder)
        return false;

    uint8 const theirs = StaticWoundStacks(holder);
    return theirs >= 10 && theirs >= StaticWoundStacks(bot) + JR_SWAP_STACKS;
}

bool JinrokhBlockTaunt(Player* bot) { return JinrokhOtherTank(bot) && !JinrokhShouldTaunt(bot); }

bool ComputeHazard(Player* bot, Hazard& out)
{
    out = Hazard();
    if (!bot || !bot->IsAlive() || bot->GetMapId() != TOT_MAP_ID)
        return false;

    if (FindJinrokh(bot))
        return JinrokhHazard(bot, out);

    return false;
}

ObjectGuid ComputeFocusTarget(Player* /*bot*/)
{
    // Jin'rokh has no adds in normal mode
    return ObjectGuid::Empty;
}
}  // namespace MopTot
