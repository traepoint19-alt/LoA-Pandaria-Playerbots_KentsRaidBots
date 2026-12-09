/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopToesShared.h"

#include "Creature.h"
#include "Group.h"
#include "SpellAuras.h"
#include "PlayerbotSpec.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <cmath>
#include <list>

namespace MopToes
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

bool AwayFromAny(Player* bot, uint32 entry, float safe, float search, HazardKind kind, Hazard& out)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, entry, search);
    for (Creature* c : found)
    {
        if (!c || !c->IsAlive())
            continue;

        if (SetAway(bot, c->GetPositionX(), c->GetPositionY(), safe, out.x, out.y))
        {
            out.kind = kind;
            return true;
        }
    }

    return false;
}

// Sideways step out of a cone of half angle `halfAngle` from (ox, oy) along `facing` (raids/MopMsv EscapeFromCone).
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

    if (forward < width - absLateral)
    {
        outX = bx - fx * (forward + 3.0f);
        outY = by - fy * (forward + 3.0f);
        return true;
    }

    float const side = lateral >= 0.0f ? 1.0f : -1.0f;
    float const step = width - absLateral + 1.0f;
    outX = bx - fy * side * step;
    outY = by + fx * side * step;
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

Creature* TsulongAtNight(Player* bot)
{
    Creature* tsulong = bot->FindNearestCreature(TOES_NPC_TSULONG, 150.0f);
    if (!tsulong || !tsulong->IsAlive() || !tsulong->IsInCombat() ||
        tsulong->GetFaction() != TOES_FACTION_TSULONG_NIGHT || tsulong->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC))
        return nullptr;

    return tsulong;
}

uint32 DreadShadowsStacks(Player* bot)
{
    Aura* aura = bot->GetAura(TOES_SPELL_DREAD_SHADOWS_DEBUFF);
    return aura ? aura->GetStackAmount() : 0;
}

bool TsulongHazard(Player* bot, Creature* tsulong, Hazard& out)
{
    // Shadow Breath: non-tanks out of the cone toward the tank
    if (!PlayerBotSpec::IsTank(bot) && CurrentCast(tsulong, TOES_SPELL_SHADOW_BREATH) &&
        EscapeFromCone(tsulong->GetPositionX(), tsulong->GetPositionY(), tsulong->GetOrientation(),
                       TS_BREATH_HALF_ANGLE, TS_BREATH_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x,
                       out.y))
    {
        out.kind = HazardKind::TsShadowBreath;
        return true;
    }

    // Sunbeam: ranged and healers live in it, melee and tanks step in once the stacks pile up
    Creature* beam = bot->FindNearestCreature(TOES_NPC_SUNBEAM, 80.0f);
    if (!beam || !beam->IsAlive())
        return false;

    bool const stayer = PlayerBotSpec::IsRanged(bot) || PlayerBotSpec::IsHeal(bot);
    if (!stayer && DreadShadowsStacks(bot) < TS_MELEE_STACKS)
        return false;

    // the beam's radius is its object scale, and it shrinks with every player who steps in
    if (bot->GetExactDist2d(beam) <= std::max(beam->GetObjectScale() - 0.5f, 0.5f))
        return false;

    out.kind = HazardKind::TsSunbeam;
    out.x = beam->GetPositionX();
    out.y = beam->GetPositionY();
    return true;
}

Creature* ShaOfFearEngaged(Player* bot)
{
    Creature* sha = bot->FindNearestCreature(TOES_NPC_SHA_OF_FEAR, 120.0f);
    return sha && sha->IsAlive() && sha->IsInCombat() ? sha : nullptr;
}

bool MeleeHuntsSpawns(Player* bot, Creature* sha)
{
    return PlayerBotSpec::IsDps(bot) && !PlayerBotSpec::IsRanged(bot) && sha->GetMaxPower(POWER_ENERGY) > 0 &&
           sha->GetPower(POWER_ENERGY) * 100.0f / sha->GetMaxPower(POWER_ENERGY) < SF_SPAWN_ENERGY_PCT;
}

Creature* NearestTerrorSpawn(Player* bot)
{
    Creature* spawn = bot->FindNearestCreature(TOES_NPC_TERROR_SPAWN, 80.0f);
    return spawn && spawn->IsAlive() && bot->IsValidAttackTarget(spawn) ? spawn : nullptr;
}

bool ShaOfFearHazard(Player* bot, Creature* sha, Hazard& out)
{
    if (bot->HasAura(TOES_SPELL_OMINOUS_CACKLE_MORPH))
        return false;

    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const dist = std::hypot(bx - SF_LIGHT_X, by - SF_LIGHT_Y);
    if (dist > SF_SHRINE_DIST)
        return false;  // at a shrine

    // the main tank holds the light (Champion of the Light, the Sha follows him)
    if (PlayerBotSpec::IsTank(bot) && EncounterHelpers::GetGroupMainTank(bot) == bot)
    {
        if (dist <= SF_LIGHT_REACHED)
            return false;

        out.kind = HazardKind::SfLight;
        out.x = SF_LIGHT_X;
        out.y = SF_LIGHT_Y;
        return true;
    }

    // melee DPS: behind a Terror Spawn while the breath is far off
    if (MeleeHuntsSpawns(bot, sha))
    {
        if (Creature* spawn = NearestTerrorSpawn(bot))
        {
            float const o = spawn->GetOrientation();
            float const tx = spawn->GetPositionX() - std::cos(o) * SF_BEHIND_DIST;
            float const ty = spawn->GetPositionY() - std::sin(o) * SF_BEHIND_DIST;
            if (std::hypot(bx - tx, by - ty) <= 1.5f)
                return false;

            out.kind = HazardKind::SfBehindSpawn;
            out.x = tx;
            out.y = ty;
            return true;
        }
    }

    // everybody else inside the Wall of Light arc
    if (bot->HasAura(TOES_SPELL_CHAMPION_OF_LIGHT))
        return false;

    float const angle = std::atan2(by - SF_LIGHT_Y, bx - SF_LIGHT_X);
    float const rel = std::remainder(angle - SF_LIGHT_O, 2.0f * float(M_PI));
    bool const inArc = std::fabs(rel) <= SF_WALL_HALF_ARC + 0.1f && dist >= SF_WALL_MIN_DIST - 1.0f;
    if (inArc)
        return false;

    float const d = std::clamp(dist, SF_WALL_MIN_DIST, SF_WALL_MAX_DIST);
    float const a = SF_LIGHT_O + std::clamp(rel, -SF_WALL_HALF_ARC, SF_WALL_HALF_ARC);
    out.kind = HazardKind::SfWall;
    out.x = SF_LIGHT_X + std::cos(a) * d;
    out.y = SF_LIGHT_Y + std::sin(a) * d;
    return true;
}

constexpr uint32 PROTECTORS[] = {TOES_NPC_REGAIL, TOES_NPC_ASANI, TOES_NPC_KAOLAN};  // kill order

bool ProtectorsEngaged(Player* bot)
{
    for (uint32 entry : PROTECTORS)
        if (Creature* protector = bot->FindNearestCreature(entry, 150.0f))
            if (protector->IsAlive() && protector->IsInCombat())
                return true;

    return false;
}

// A tank whose protector stands in Cleansing Waters walks out of the water (the protector follows).
bool ProtectorWaterDrag(Player* bot, Hazard& out)
{
    if (!PlayerBotSpec::IsTank(bot))
        return false;

    std::list<Creature*> waters;
    bot->GetCreatureListWithEntryInGrid(waters, TOES_NPC_CLEANSING_WATER, 60.0f);
    if (waters.empty())
        return false;

    float const radius = SpellRadius(TOES_SPELL_CLEANSING_WATERS_REGEN, PR_WATER_FALLBACK_RADIUS);
    for (uint32 entry : PROTECTORS)
    {
        Creature* protector = bot->FindNearestCreature(entry, 60.0f);
        if (!protector || !protector->IsAlive() || protector->GetVictim() != bot)
            continue;

        for (Creature* water : waters)
        {
            if (!water || !water->IsAlive() || protector->GetExactDist2d(water) > radius + 1.0f)
                continue;

            if (SetAway(bot, water->GetPositionX(), water->GetPositionY(), radius + PR_DRAG_MARGIN, out.x, out.y))
            {
                out.kind = HazardKind::PrWaterDrag;
                return true;
            }
        }
    }

    return false;
}
}  // namespace

bool ComputeHazard(Player* bot, Hazard& out)
{
    out = Hazard();
    if (!bot || !bot->IsAlive() || bot->GetMapId() != TOES_MAP_ID)
        return false;

    if (ProtectorsEngaged(bot))
        return AwayFromAny(bot, TOES_NPC_DEFILED_GROUND,
                           SpellRadius(TOES_SPELL_DEFILED_GROUND_DMG, PR_DEFILED_FALLBACK_RADIUS) + 1.5f, 30.0f,
                           HazardKind::PrDefiledGround, out) ||
               AwayFromAny(bot, TOES_NPC_COALESCED_CORRUPTION,
                           SpellRadius(TOES_SPELL_EXPELLED_CORRUPTION_DMG, PR_ORB_FALLBACK_RADIUS) + 1.5f, 30.0f,
                           HazardKind::PrCorruption, out) ||
               ProtectorWaterDrag(bot, out);

    if (Creature* tsulong = TsulongAtNight(bot))
        return TsulongHazard(bot, tsulong, out);

    if (Creature* sha = ShaOfFearEngaged(bot))
        return ShaOfFearHazard(bot, sha, out);

    // Lei Shi hides: melee and tanks wait on her spot
    if (Creature* leiShi = FindLeiShi(bot))
        if (leiShi->HasAura(TOES_SPELL_HIDE) && !PlayerBotSpec::IsRanged(bot) && !PlayerBotSpec::IsHeal(bot) &&
            bot->GetExactDist2d(leiShi) > LS_HIDE_REACHED)
        {
            out.kind = HazardKind::LsHide;
            out.x = leiShi->GetPositionX();
            out.y = leiShi->GetPositionY();
            return true;
        }

    return false;
}

Creature* TsulongInDay(Player* bot)
{
    if (!bot || bot->GetMapId() != TOES_MAP_ID)
        return nullptr;

    Creature* tsulong = bot->FindNearestCreature(TOES_NPC_TSULONG, 150.0f);
    if (!tsulong || !tsulong->IsAlive() || tsulong->GetFaction() != TOES_FACTION_TSULONG_DAY ||
        !tsulong->HasAura(TOES_SPELL_GOLD_ACTIVE) || tsulong->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC))
        return nullptr;

    return tsulong;
}

Creature* TsulongToHeal(Player* bot)
{
    if (!bot || !bot->IsAlive() || !bot->IsInCombat() || !PlayerBotSpec::IsHeal(bot))
        return nullptr;

    Creature* tsulong = TsulongInDay(bot);
    if (!tsulong || tsulong->GetHealthPct() >= 99.0f)
        return nullptr;

    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsAlive() && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
                    member->GetHealthPct() < TS_HEAL_GROUP_SAFE_PCT)
                    return nullptr;

    return tsulong;
}

Creature* SfReturnToTerrace(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->GetMapId() != TOES_MAP_ID || bot->HasAura(TOES_SPELL_OMINOUS_CACKLE_MORPH) ||
        std::hypot(bot->GetPositionX() - SF_LIGHT_X, bot->GetPositionY() - SF_LIGHT_Y) <= SF_SHRINE_DIST)
        return nullptr;

    Creature* portal = bot->FindNearestCreature(TOES_NPC_RETURN_TO_TERRACE, SF_RETURN_SEARCH);
    if (!portal || portal->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE))
        return nullptr;

    return portal;
}

Creature* FindLeiShi(Player* bot)
{
    if (!bot || bot->GetMapId() != TOES_MAP_ID)
        return nullptr;

    Creature* leiShi = bot->FindNearestCreature(TOES_NPC_LEI_SHI, 150.0f);
    return leiShi && leiShi->IsAlive() && leiShi->IsInCombat() ? leiShi : nullptr;
}

namespace
{
uint8 SprayStacks(Unit* unit)
{
    Aura* aura = unit ? unit->GetAura(TOES_SPELL_SPRAY) : nullptr;
    return aura ? aura->GetStackAmount() : 0;
}

// Lei Shi on another tank (a player tank), else nullptr.
Player* LeiShiOtherTank(Player* bot, Creature*& leiShi)
{
    if (!bot || !bot->IsAlive() || !PlayerBotSpec::IsTank(bot))
        return nullptr;

    leiShi = FindLeiShi(bot);
    if (!leiShi)
        return nullptr;

    Unit* victim = leiShi->GetVictim();
    if (!victim || victim == bot)
        return nullptr;

    Player* victimPlayer = victim->ToPlayer();
    return victimPlayer && PlayerBotSpec::IsTank(victimPlayer) ? victimPlayer : nullptr;
}
}  // namespace

bool LeiShiShouldTaunt(Player* bot)
{
    Creature* leiShi = nullptr;
    Player* holder = LeiShiOtherTank(bot, leiShi);
    return holder && SprayStacks(holder) >= LS_SWAP_STACKS && SprayStacks(bot) == 0;
}

bool LeiShiBlockTaunt(Player* bot)
{
    Creature* leiShi = nullptr;
    return LeiShiOtherTank(bot, leiShi) && !LeiShiShouldTaunt(bot);
}

namespace
{
ObjectGuid TsulongDayFocus(Player* bot, Creature* tsulong)
{
    Creature* farSha = nullptr;
    std::list<Creature*> shas;
    bot->GetCreatureListWithEntryInGrid(shas, TOES_NPC_UNSTABLE_SHA, 80.0f);
    for (Creature* sha : shas)
    {
        if (!sha || !sha->IsAlive() || !bot->IsValidAttackTarget(sha))
            continue;

        if (sha->GetExactDist2d(tsulong) <= TS_UNSTABLE_SHA_CLOSE)
            return sha->GetGUID();

        if (!farSha || sha->GetExactDist2d(tsulong) < farSha->GetExactDist2d(tsulong))
            farSha = sha;
    }

    if (Creature* terror = bot->FindNearestCreature(TOES_NPC_EMBODIED_TERROR, 80.0f))
        if (bot->IsValidAttackTarget(terror))
            return terror->GetGUID();

    if (farSha)
        return farSha->GetGUID();

    if (Creature* fright = bot->FindNearestCreature(TOES_NPC_FRIGHT_SPAWN, 60.0f))
        if (bot->IsValidAttackTarget(fright))
            return fright->GetGUID();

    return ObjectGuid::Empty;
}
}  // namespace

ObjectGuid ComputeFocusTarget(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->GetMapId() != TOES_MAP_ID || !PlayerBotSpec::IsDps(bot))
        return ObjectGuid::Empty;

    if (Creature* tsulong = TsulongInDay(bot))
        return TsulongDayFocus(bot, tsulong);

    // Sha of Fear: melee DPS on a Terror Spawn while the breath is far off
    if (Creature* sha = ShaOfFearEngaged(bot))
    {
        if (MeleeHuntsSpawns(bot, sha))
            if (Creature* spawn = NearestTerrorSpawn(bot))
                return spawn->GetGUID();

        return ObjectGuid::Empty;
    }

    // Lei Shi: the Animated Protectors while they are up, lowest health first
    if (FindLeiShi(bot))
    {
        Creature* best = nullptr;
        std::list<Creature*> protectors;
        bot->GetCreatureListWithEntryInGrid(protectors, TOES_NPC_ANIMATED_PROTECTOR, 80.0f);
        for (Creature* protector : protectors)
            if (protector && protector->IsAlive() && bot->IsValidAttackTarget(protector) &&
                (!best || protector->GetHealthPct() < best->GetHealthPct()))
                best = protector;

        return best ? best->GetGUID() : ObjectGuid::Empty;
    }

    if (!ProtectorsEngaged(bot))
        return ObjectGuid::Empty;

    // Corrupting Waters globules first
    if (Creature* globule = bot->FindNearestCreature(TOES_NPC_CORRUPTING_WATERS, 60.0f))
        if (bot->IsValidAttackTarget(globule))
            return globule->GetGUID();

    // then the protectors one at a time
    for (uint32 entry : PROTECTORS)
        if (Creature* protector = bot->FindNearestCreature(entry, 120.0f))
            if (protector->IsInCombat() && bot->IsValidAttackTarget(protector))
                return protector->GetGUID();

    return ObjectGuid::Empty;
}
}  // namespace MopToes
