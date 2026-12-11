/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopSooShared.h"

#include "Creature.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <cmath>
#include <list>

namespace MopSoo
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

// Sideways step out of a cone of half angle `halfAngle` from (ox, oy) along `facing` (raids/MopTot EscapeFromCone).
bool EscapeFromCone(float ox, float oy, float facing, float halfAngle, float length, float margin, float bx, float by,
                    float& outX, float& outY)
{
    float const dx = bx - ox;
    float const dy = by - oy;
    float const fx = std::cos(facing);
    float const fy = std::sin(facing);
    float const forward = dx * fx + dy * fy;
    float const lateral = -dx * fy + dy * fx;
    if (forward < -2.0f || forward > length + margin)
        return false;

    float const width = 2.0f + std::max(forward, 0.0f) * std::tan(halfAngle) + margin;
    float const absLateral = std::fabs(lateral);
    if (absLateral >= width)
        return false;

    float const side = lateral >= 0.0f ? 1.0f : -1.0f;
    float const step = forward < width - absLateral ? width + 1.0f : width - absLateral + 1.0f;
    outX = bx - fy * side * step;
    outY = by + fx * side * step;
    return true;
}

// `boss` on another tank (a player tank), else nullptr.
Player* OtherTankOn(Player* bot, Creature* boss)
{
    if (!bot || !bot->IsAlive() || !PlayerBotSpec::IsTank(bot) || !boss)
        return nullptr;

    Unit* victim = boss->GetVictim();
    if (!victim || victim == bot)
        return nullptr;

    Player* victimPlayer = victim->ToPlayer();
    return victimPlayer && PlayerBotSpec::IsTank(victimPlayer) ? victimPlayer : nullptr;
}

// The nearest living, attackable creature of `entry` within `range`.
Creature* NearestAttackable(Player* bot, uint32 entry, float range)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, entry, range);
    Creature* best = nullptr;
    for (Creature* c : found)
        if (c && c->IsAlive() && bot->IsValidAttackTarget(c) &&
            (!best || bot->GetExactDist2d(c) < bot->GetExactDist2d(best)))
            best = c;

    return best;
}

// --- Immerseus ---
bool ImmerseusHazard(Player* bot, Creature* immerseus, Hazard& out)
{
    bool const tank = PlayerBotSpec::IsTank(bot);

    if (!tank && CurrentCast(immerseus, SOO_SPELL_CORROSIVE_BLAST) &&
        EscapeFromCone(immerseus->GetPositionX(), immerseus->GetPositionY(), immerseus->GetOrientation(),
                       IM_BLAST_HALF_ANGLE, IM_BLAST_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x,
                       out.y))
    {
        out.kind = HazardKind::ImBlast;
        return true;
    }

    if (!tank && CurrentCast(immerseus, SOO_SPELL_SWIRL))
    {
        float facing = immerseus->GetOrientation();
        ObjectGuid const targetGuid = immerseus->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT);
        if (!targetGuid.IsEmpty())
            if (Unit* target = ObjectAccessor::GetUnit(*immerseus, targetGuid))
                facing = immerseus->GetAngle(target);

        if (EscapeFromCone(immerseus->GetPositionX(), immerseus->GetPositionY(), facing, IM_SWIRL_HALF_ANGLE,
                           IM_SWIRL_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x, out.y))
        {
            out.kind = HazardKind::ImSwirl;
            return true;
        }
    }

    std::list<Creature*> cracks;
    bot->GetCreatureListWithEntryInGrid(cracks, SOO_NPC_SWIRL, 30.0f);
    for (Creature* crack : cracks)
        if (crack && crack->HasAura(SOO_SPELL_SWIRL_SPRAY_AT) &&
            SetAway(bot, crack->GetPositionX(), crack->GetPositionY(), IM_CRACK_AVOID, out.x, out.y))
        {
            out.kind = HazardKind::ImGround;
            return true;
        }

    float const splash = SpellRadius(SOO_SPELL_SHA_SPLASH_EFF, IM_SPLASH_FALLBACK) + 1.5f;
    std::list<Creature*> bolts;
    bot->GetCreatureListWithEntryInGrid(bolts, SOO_NPC_SHA_BOLT, 30.0f);
    for (Creature* bolt : bolts)
        if (bolt && SetAway(bot, bolt->GetPositionX(), bolt->GetPositionY(), splash, out.x, out.y))
        {
            out.kind = HazardKind::ImGround;
            return true;
        }

    return false;
}

bool ImmerseusEngaged(Player* bot)
{
    Creature* immerseus = bot->FindNearestCreature(SOO_NPC_IMMERSEUS, 150.0f);
    return immerseus && immerseus->IsAlive() && immerseus->IsInCombat();
}
}  // namespace

Creature* FindImmerseus(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* immerseus = bot->FindNearestCreature(SOO_NPC_IMMERSEUS, 150.0f);
    return immerseus && immerseus->IsAlive() && immerseus->IsInCombat() ? immerseus : nullptr;
}

bool ImmerseusShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindImmerseus(bot));
    return holder && holder->HasAura(SOO_SPELL_CORROSIVE_BLAST) && !bot->HasAura(SOO_SPELL_CORROSIVE_BLAST);
}

bool ImmerseusBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindImmerseus(bot)) && !ImmerseusShouldTaunt(bot);
}

Creature* PuddleToHeal(Player* bot)
{
    if (!bot || !bot->IsAlive() || !bot->IsInCombat() || bot->GetMapId() != SOO_MAP_ID || !PlayerBotSpec::IsHeal(bot) ||
        !ImmerseusEngaged(bot))
        return nullptr;

    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsAlive() && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
                    member->GetHealthPct() < IM_HEAL_GROUP_SAFE_PCT)
                    return nullptr;

    std::list<Creature*> puddles;
    bot->GetCreatureListWithEntryInGrid(puddles, SOO_NPC_CONTAMINATED_PUDDLE, 40.0f);
    Creature* best = nullptr;
    for (Creature* puddle : puddles)
        if (puddle && puddle->IsAlive() && puddle->GetHealthPct() < 100.0f &&
            (!best || puddle->GetHealthPct() < best->GetHealthPct()))
            best = puddle;

    return best;
}

bool ComputeHazard(Player* bot, Hazard& out)
{
    out = Hazard();
    if (!bot || !bot->IsAlive() || bot->GetMapId() != SOO_MAP_ID)
        return false;

    if (Creature* immerseus = FindImmerseus(bot))
        return ImmerseusHazard(bot, immerseus, out);

    return false;
}

ObjectGuid ComputeFocusTarget(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->GetMapId() != SOO_MAP_ID || !PlayerBotSpec::IsDps(bot))
        return ObjectGuid::Empty;

    if (ImmerseusEngaged(bot))
    {
        Creature* puddle = NearestAttackable(bot, SOO_NPC_SHA_PUDDLE, 80.0f);
        return puddle ? puddle->GetGUID() : ObjectGuid::Empty;
    }

    return ObjectGuid::Empty;
}
}  // namespace MopSoo
