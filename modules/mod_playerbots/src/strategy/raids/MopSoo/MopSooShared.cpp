/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopSooShared.h"

#include "Creature.h"
#include "GameObject.h"
#include "AreaTrigger.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <vector>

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

// --- Fallen Protectors ---
constexpr uint32 PROTECTORS[] = {SOO_NPC_ROOK, SOO_NPC_HE, SOO_NPC_SUN};
constexpr uint32 EMBODIED[] = {SOO_NPC_EMBODIED_MISERY,  SOO_NPC_EMBODIED_SORROW,  SOO_NPC_EMBODIED_GLOOM,
                               SOO_NPC_EMBODIED_ANGUISH, SOO_NPC_EMBODIED_DESPAIR, SOO_NPC_EMBODIED_DESPERATION};

bool ProtectorsEngaged(Player* bot)
{
    for (uint32 entry : PROTECTORS)
        if (Creature* c = bot->FindNearestCreature(entry, 150.0f))
            if (c->IsAlive() && c->IsInCombat())
                return true;

    return false;
}

bool AwayFromAreaTriggers(Player* bot, Unit* owner, uint32 spellId, float radius, Hazard& out)
{
    if (!owner)
        return false;

    std::list<AreaTrigger*> triggers;
    owner->GetAreaTriggerList(triggers, spellId);
    for (AreaTrigger* at : triggers)
        if (at && SetAway(bot, at->GetPositionX(), at->GetPositionY(), radius, out.x, out.y))
        {
            out.kind = HazardKind::FpGround;
            return true;
        }

    return false;
}

bool ProtectorsHazard(Player* bot, Hazard& out)
{
    if (AwayFromAreaTriggers(bot, bot->FindNearestCreature(SOO_NPC_HE, 150.0f), SOO_SPELL_NOXIOUS_POISON_AT,
                             FP_POISON_RADIUS + 1.5f, out))
        return true;

    std::list<Creature*> miseries;
    bot->GetCreatureListWithEntryInGrid(miseries, SOO_NPC_EMBODIED_MISERY, 100.0f);
    for (Creature* misery : miseries)
        if (AwayFromAreaTriggers(bot, misery, SOO_SPELL_DEFILED_GROUND_AT, FP_DEFILED_RADIUS + 1.5f, out))
            return true;

    // Dark Meditation: into Sun's field (the melee DPS go out for the adds)
    if (Creature* sun = bot->FindNearestCreature(SOO_NPC_SUN, 150.0f))
        if (sun->IsAlive() && sun->HasAura(SOO_SPELL_DARK_MEDITATION) &&
            !(PlayerBotSpec::IsDps(bot) && !PlayerBotSpec::IsRanged(bot)) && bot->GetExactDist2d(sun) > FP_FIELD_STAND)
        {
            float const dist = bot->GetExactDist2d(sun);
            float const step = FP_FIELD_STAND - 1.5f;
            out.x = sun->GetPositionX() + (bot->GetPositionX() - sun->GetPositionX()) / dist * step;
            out.y = sun->GetPositionY() + (bot->GetPositionY() - sun->GetPositionY()) / dist * step;
            out.kind = HazardKind::FpField;
            return true;
        }

    return false;
}

ObjectGuid ProtectorsFocus(Player* bot)
{
    Creature* best = nullptr;
    for (uint32 entry : EMBODIED)
        if (Creature* add = NearestAttackable(bot, entry, 80.0f))
            if (!best || bot->GetExactDist2d(add) < bot->GetExactDist2d(best))
                best = add;

    if (best)
        return best->GetGUID();

    // the protector with the most health left, so the three go down together
    for (uint32 entry : PROTECTORS)
        if (Creature* protector = NearestAttackable(bot, entry, 80.0f))
            if (protector->IsInCombat() && (!best || protector->GetHealthPct() > best->GetHealthPct()))
                best = protector;

    return best ? best->GetGUID() : ObjectGuid::Empty;
}

// --- Norushen ---
uint32 Corruption(Player* player) { return player->GetPower(POWER_ALTERNATE_POWER); }

bool InTrial(Player* player)
{
    return player->GetPhaseMask() != 1 || player->HasAura(SOO_SPELL_TEST_DPS) || player->HasAura(SOO_SPELL_TEST_HEAL) ||
           player->HasAura(SOO_SPELL_TEST_TANK);
}

bool AmalgamEngaged(Player* bot)
{
    Creature* amalgam = bot->FindNearestCreature(SOO_NPC_AMALGAM, 150.0f);
    return amalgam && amalgam->IsAlive() && amalgam->IsInCombat();
}

// Step sideways out of the line from (ox, oy) to (tx, ty), to the side `sweep` (a direction) is not heading to.
bool EscapeFromLine(Player* bot, float ox, float oy, float tx, float ty, float halfWidth, float sweepX, float sweepY,
                    Hazard& out)
{
    float const lx = tx - ox;
    float const ly = ty - oy;
    float const len = std::hypot(lx, ly);
    if (len < 0.5f)
        return false;

    float const dx = lx / len;
    float const dy = ly / len;
    float const bx = bot->GetPositionX() - ox;
    float const by = bot->GetPositionY() - oy;
    float const along = bx * dx + by * dy;
    if (along < -1.0f || along > len + 1.0f)
        return false;

    float const lateral = -bx * dy + by * dx;  // + is the left of the line
    if (std::fabs(lateral) >= halfWidth)
        return false;

    // the left normal is (-dy, dx); go to the side the sweep moves away from
    float side = lateral >= 0.0f ? 1.0f : -1.0f;
    float const sweepLeft = -sweepX * dy + sweepY * dx;
    if (std::fabs(sweepLeft) > 0.1f)
        side = sweepLeft > 0.0f ? -1.0f : 1.0f;

    float const step = halfWidth + 1.5f;
    out.x = ox + dx * along - dy * side * step;
    out.y = oy + dy * along + dx * side * step;
    return true;
}

bool NorushenHazard(Player* bot, Creature* amalgam, Hazard& out)
{
    if (InTrial(bot))
        return false;

    // Blind Hatred beam (purified players are immune)
    if (!bot->HasAura(SOO_SPELL_PURIFIED_IMMUNE))
        if (Creature* hatred = bot->FindNearestCreature(SOO_NPC_BLIND_HATRED, 100.0f))
        {
            float const o = hatred->GetOrientation();
            float sweepX = 0.0f;
            float sweepY = 0.0f;
            if (hatred->isMoving())
            {
                sweepX = std::cos(o);
                sweepY = std::sin(o);
            }

            if (EscapeFromLine(bot, amalgam->GetPositionX(), amalgam->GetPositionY(), hatred->GetPositionX(),
                               hatred->GetPositionY(), NR_BEAM_HALF_WIDTH + NR_BEAM_MARGIN, sweepX, sweepY, out))
            {
                out.kind = HazardKind::NrBeam;
                return true;
            }
        }

    // Expel Corruption: an Essence's path to the Amalgam
    std::list<Creature*> essences;
    bot->GetCreatureListWithEntryInGrid(essences, SOO_NPC_ESSENCE_N, 60.0f);
    for (Creature* essence : essences)
        if (essence && essence->IsAlive() && CurrentCast(essence, SOO_SPELL_EXPEL_CORRUPTION) &&
            EscapeFromCone(essence->GetPositionX(), essence->GetPositionY(), essence->GetAngle(amalgam),
                           NR_EXPEL_HALF_ANGLE, essence->GetExactDist2d(amalgam) + 5.0f, 2.0f, bot->GetPositionX(),
                           bot->GetPositionY(), out.x, out.y))
        {
            out.kind = HazardKind::NrExpel;
            return true;
        }

    // Residual Corruption: the bot with the least Corruption soaks it
    std::list<Creature*> residuals;
    bot->GetCreatureListWithEntryInGrid(residuals, SOO_NPC_RESIDUAL_CORRUPTION, 80.0f);
    Creature* residual = nullptr;
    for (Creature* r : residuals)
        if (r && r->IsAlive() && (!residual || bot->GetExactDist2d(r) < bot->GetExactDist2d(residual)))
            residual = r;

    if (!residual || Corruption(bot) > NR_SOAK_MAX_CORRUPTION || amalgam->GetVictim() == bot)
        return false;

    Player* soaker = nullptr;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || !member->IsInWorld() || member->GetMapId() != bot->GetMapId() ||
                !GET_PLAYERBOT_AI(member) || InTrial(member) || amalgam->GetVictim() == member ||
                Corruption(member) > NR_SOAK_MAX_CORRUPTION)
                continue;

            if (!soaker || Corruption(member) < Corruption(soaker) ||
                (Corruption(member) == Corruption(soaker) && member->GetGUID() < soaker->GetGUID()))
                soaker = member;
        }

    if (soaker != bot || bot->GetExactDist2d(residual) < 1.0f)
        return false;

    out.x = residual->GetPositionX();
    out.y = residual->GetPositionY();
    out.kind = HazardKind::NrSoak;
    return true;
}

ObjectGuid NorushenFocus(Player* bot)
{
    uint32 const* order = nullptr;
    size_t count = 0;
    static uint32 const dpsTrial[] = {SOO_NPC_MANIFEST_L, SOO_NPC_ESSENCE_L};
    static uint32 const tankTrial[] = {SOO_NPC_TITANIC_CORRUPTION};
    static uint32 const raid[] = {SOO_NPC_MANIFEST_N, SOO_NPC_ESSENCE_N};
    if (bot->HasAura(SOO_SPELL_TEST_DPS))
        order = dpsTrial, count = 2;
    else if (bot->HasAura(SOO_SPELL_TEST_TANK))
        order = tankTrial, count = 1;
    else if (PlayerBotSpec::IsDps(bot) && !InTrial(bot))
        order = raid, count = 2;

    for (size_t i = 0; i < count; ++i)
        if (Creature* add = NearestAttackable(bot, order[i], 80.0f))
            return add->GetGUID();

    return ObjectGuid::Empty;
}


// --- Sha of Pride ---
struct PrisonCone
{
    uint32 goEntry;
    float facing;
};

struct PrisonSet
{
    uint32 spellId;
    PrisonCone cones[3];
};

// boss_sha_of_pride.cpp invShaPrisonsType / invShaPrisonsAngleType
constexpr PrisonSet PRISONS[] = {
    {SOO_SPELL_PRISON_S, {{221761, 5.69f}, {221760, 3.58f}, {221756, 1.50f}}},
    {SOO_SPELL_PRISON_W, {{221758, 4.11f}, {221759, 6.20f}, {221757, 2.03f}}},
    {SOO_SPELL_PRISON_N, {{221755, 2.55f}, {221750, 4.62f}, {221754, 0.42f}}},
    {SOO_SPELL_PRISON_E, {{221753, 5.19f}, {221751, 0.99f}, {221752, 3.04f}}},
};

bool Gifted(Player* player) { return player->HasAura(SOO_SPELL_GIFT_DPS) || player->HasAura(SOO_SPELL_GIFT_HEAL); }

PrisonSet const* PrisonOf(Player* player)
{
    for (PrisonSet const& set : PRISONS)
        if (player->HasAura(set.spellId))
            return &set;

    return nullptr;
}

bool ShaOfPrideEngaged(Player* bot)
{
    Creature* sha = bot->FindNearestCreature(SOO_NPC_SHA_OF_PRIDE, 150.0f);
    return sha && sha->IsAlive() && sha->IsInCombat();
}

// Where this bot stands to open a prison cone, if it has one to fill.
bool PrisonDuty(Player* bot, Creature* sha, float& outX, float& outY)
{
    Group* group = bot->GetGroup();
    if (!group || PrisonOf(bot) || sha->GetVictim() == bot)
        return false;

    std::vector<Player*> prisoners;
    std::vector<Player*> helpers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInWorld() || member->GetMapId() != bot->GetMapId())
            continue;

        if (PrisonOf(member))
            prisoners.push_back(member);
        else if (GET_PLAYERBOT_AI(member) && sha->GetVictim() != member)
            helpers.push_back(member);
    }

    if (prisoners.empty())
        return false;

    auto byGuid = [](Player* a, Player* b) { return a->GetGUID() < b->GetGUID(); };
    std::sort(prisoners.begin(), prisoners.end(), byGuid);
    auto rank = [](Player* p) {
        if (PlayerBotSpec::IsTank(p))
            return 3;
        if (PlayerBotSpec::IsHeal(p))
            return 1;
        return PlayerBotSpec::IsRanged(p) ? 0 : 2;
    };
    std::sort(helpers.begin(), helpers.end(), [&](Player* a, Player* b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : a->GetGUID() < b->GetGUID();
    });

    size_t index = 0;
    for (Player* prisoner : prisoners)
    {
        PrisonSet const* set = PrisonOf(prisoner);
        for (PrisonCone const& cone : set->cones)
        {
            GameObject* go = prisoner->FindNearestGameObject(cone.goEntry, SP_PRISON_GO_RANGE);
            if (!go || (go->GetGoState() != GO_STATE_READY && go->GetGoState() != GO_STATE_ACTIVE_ALTERNATIVE))
                continue;

            if (index >= helpers.size())
                return false;

            if (helpers[index] == bot)
            {
                outX = prisoner->GetPositionX() + std::cos(cone.facing) * SP_PRISON_STAND;
                outY = prisoner->GetPositionY() + std::sin(cone.facing) * SP_PRISON_STAND;
                return true;
            }

            ++index;
        }
    }

    return false;
}

bool ShaOfPrideHazard(Player* bot, Creature* sha, Hazard& out)
{
    if (PrisonOf(bot))
        return false;

    // Reflections about to explode
    float const blast = SpellRadius(SOO_SPELL_REFLECTION_EXPLODE, SP_REFLECTION_FALLBACK) + 1.5f;
    std::list<Creature*> reflections;
    bot->GetCreatureListWithEntryInGrid(reflections, SOO_NPC_REFLECTION, 40.0f);
    for (Creature* reflection : reflections)
        if (reflection && reflection->IsAlive() && reflection->HasAura(SOO_SPELL_REFLECTION_VISUAL) &&
            SetAway(bot, reflection->GetPositionX(), reflection->GetPositionY(), blast, out.x, out.y))
        {
            out.kind = HazardKind::SpReflection;
            return true;
        }

    // Prison cones; the hazard stays on while the bot stands in its cone so nothing pulls it out
    if (PrisonDuty(bot, sha, out.x, out.y))
    {
        out.kind = HazardKind::SpPrison;
        return true;
    }

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    // Aura of Pride: its holder keeps away from the others (the tank stays on the Sha)
    if (bot->HasAura(SOO_SPELL_AURA_OF_PRIDE) && sha->GetVictim() != bot)
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member != bot && member->IsAlive() && member->IsInWorld() &&
                member->GetMapId() == bot->GetMapId() && !Gifted(member) &&
                SetAway(bot, member->GetPositionX(), member->GetPositionY(), SP_AURA_SPREAD, out.x, out.y))
            {
                out.kind = HazardKind::SpSpread;
                return true;
            }
        }

    // Gift of the Titans: gather on the gifted player with the lowest guid
    if (Gifted(bot))
    {
        Player* anchor = nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
                Gifted(member) && !PrisonOf(member) && (!anchor || member->GetGUID() < anchor->GetGUID()))
                anchor = member;
        }

        if (anchor && anchor != bot && bot->GetExactDist2d(anchor) > SP_GIFT_STACK)
        {
            float const dist = bot->GetExactDist2d(anchor);
            float const step = SP_GIFT_STACK - 1.5f;
            out.x = anchor->GetPositionX() + (bot->GetPositionX() - anchor->GetPositionX()) / dist * step;
            out.y = anchor->GetPositionY() + (bot->GetPositionY() - anchor->GetPositionY()) / dist * step;
            out.kind = HazardKind::SpGift;
            return true;
        }
    }

    return false;
}

ObjectGuid ShaOfPrideFocus(Player* bot)
{
    for (uint32 entry : {SOO_NPC_REFLECTION, SOO_NPC_MANIFESTATION_OF_PRIDE})
        if (Creature* add = NearestAttackable(bot, entry, 80.0f))
            return add->GetGUID();

    return ObjectGuid::Empty;
}

// --- Galakras ---
bool GalakrasEngaged(Player* bot)
{
    Creature* galakras = bot->FindNearestCreature(SOO_NPC_GALAKRAS, GK_RANGE);
    return galakras && galakras->IsAlive() && galakras->IsInCombat();
}

bool AwayFromOwnersTriggers(Player* bot, uint32 ownerEntry, uint32 spellId, float radius, Hazard& out,
                            HazardKind kind = HazardKind::GkGround)
{
    std::list<Creature*> owners;
    bot->GetCreatureListWithEntryInGrid(owners, ownerEntry, 100.0f);
    for (Creature* owner : owners)
    {
        if (!owner)
            continue;

        std::list<AreaTrigger*> triggers;
        owner->GetAreaTriggerList(triggers, spellId);
        for (AreaTrigger* at : triggers)
            if (at && SetAway(bot, at->GetPositionX(), at->GetPositionY(), radius, out.x, out.y))
            {
                out.kind = kind;
                return true;
            }
    }

    return false;
}

bool GalakrasHazard(Player* bot, Hazard& out)
{
    if (AwayFromOwnersTriggers(bot, SOO_NPC_FLAMESLINGER, SOO_SPELL_FLAME_ARROWS_AT,
                               SpellRadius(SOO_SPELL_FLAME_ARROWS_AT, GK_ARROWS_FALLBACK) + 1.5f, out) ||
        AwayFromOwnersTriggers(bot, SOO_NPC_KORGRA, SOO_SPELL_POISON_CLOUD_AT,
                               SpellRadius(SOO_SPELL_POISON_CLOUD_AT, GK_CLOUD_FALLBACK) + 1.5f, out))
        return true;

    // Flames of Galakrond: the other non-tanks stack on the marked player
    if (PlayerBotSpec::IsTank(bot) || bot->HasAura(SOO_SPELL_FLAMES_MARK))
        return false;

    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* marked = ref->GetSource();
            if (!marked || marked == bot || !marked->IsAlive() || !marked->IsInWorld() ||
                marked->GetMapId() != bot->GetMapId() || !marked->HasAura(SOO_SPELL_FLAMES_MARK))
                continue;

            float const dist = bot->GetExactDist2d(marked);
            if (dist <= GK_FLAMES_STACK || dist > 60.0f)
                return false;

            float const step = GK_FLAMES_STACK - 1.0f;
            out.x = marked->GetPositionX() + (bot->GetPositionX() - marked->GetPositionX()) / dist * step;
            out.y = marked->GetPositionY() + (bot->GetPositionY() - marked->GetPositionY()) / dist * step;
            out.kind = HazardKind::GkStack;
            return true;
        }

    return false;
}

ObjectGuid GalakrasFocus(Player* bot)
{
    // healers and buffs first, then the officers, then anything else of the waves
    static uint32 const steps[][6] = {
        {73094, 72958, 0, 0, 0, 0},              // Healing Tide Totem, Tidal Shaman
        {73088, 72942, 0, 0, 0, 0},              // War Banner, Flagbearer
        {72456, 72356, 72355, 72357, 72945, 0},  // Korgra, Dagryn, Thranok, Krugruk, Bonecrusher
        {72353, 72352, 72943, 72941, 73530, 0},  // Flameslinger, Ebon Stalker, Proto Drake, Grunts
    };

    for (auto const& step : steps)
    {
        Creature* best = nullptr;
        for (uint32 entry : step)
            if (entry)
                if (Creature* add = NearestAttackable(bot, entry, 45.0f))
                    if (add->IsInCombat() && (!best || bot->GetExactDist2d(add) < bot->GetExactDist2d(best)))
                        best = add;

        if (best)
            return best->GetGUID();
    }

    return ObjectGuid::Empty;
}

// --- Iron Juggernaut ---
bool IronJuggernautHazard(Player* bot, Creature* jugg, Hazard& out)
{
    if (!PlayerBotSpec::IsTank(bot) && CurrentCast(jugg, SOO_SPELL_FLAME_VENTS) &&
        EscapeFromCone(jugg->GetPositionX(), jugg->GetPositionY(), jugg->GetOrientation(), IJ_VENTS_HALF_ANGLE,
                       IJ_VENTS_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x, out.y))
    {
        out.kind = HazardKind::IjCone;
        return true;
    }

    // the fixated player runs from its Cutter Laser
    if (bot->HasAura(SOO_SPELL_CUTTER_FIXATE))
        if (Creature* laser = bot->FindNearestCreature(SOO_NPC_CUTTER_LASER, 40.0f))
            if (SetAway(bot, laser->GetPositionX(), laser->GetPositionY(), IJ_FIXATE_RUN, out.x, out.y))
            {
                out.kind = HazardKind::IjKite;
                return true;
            }

    struct GroundHazard
    {
        uint32 entry;
        uint32 spellId;
    };
    static GroundHazard const grounds[] = {{SOO_NPC_CUTTER_LASER, SOO_SPELL_CUTTER_LASER_AT},
                                           {SOO_NPC_BORER_DRILL, SOO_SPELL_BORER_DRILL_AT},
                                           {SOO_NPC_EXPLOSIVE_TAR, SOO_SPELL_EXPLOSIVE_TAR_AT}};
    for (GroundHazard const& ground : grounds)
    {
        float const radius = SpellRadius(ground.spellId, IJ_GROUND_FALLBACK) + 1.5f;
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, ground.entry, 40.0f);
        for (Creature* c : found)
            if (c && c->IsAlive() && SetAway(bot, c->GetPositionX(), c->GetPositionY(), radius, out.x, out.y))
            {
                out.kind = HazardKind::IjGround;
                return true;
            }
    }

    return false;
}

// The landed Crawler Mine this bot should stomp, else nullptr.
Creature* MineToStomp(Player* bot, Creature* jugg)
{
    if (!bot->IsAlive() || jugg->GetVictim() == bot || bot->HasAura(SOO_SPELL_ENGULFED_EXPLOSION))
        return nullptr;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, SOO_NPC_CRAWLER_MINE, 100.0f);
    std::vector<Creature*> mines;
    for (Creature* mine : found)
        if (mine && mine->IsAlive() && mine->HasNpcFlag(UNIT_NPC_FLAG_SPELLCLICK))
            mines.push_back(mine);

    if (mines.empty())
        return nullptr;

    std::sort(mines.begin(), mines.end(), [](Creature* a, Creature* b) { return a->GetGUID() < b->GetGUID(); });

    Group* group = bot->GetGroup();
    if (!group)
        return mines.front();

    std::vector<Player*> stompers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
            GET_PLAYERBOT_AI(member) && jugg->GetVictim() != member && !PlayerBotSpec::IsHeal(member) &&
            !member->HasAura(SOO_SPELL_ENGULFED_EXPLOSION))
            stompers.push_back(member);
    }

    auto rank = [](Player* p) {
        if (PlayerBotSpec::IsTank(p))
            return 0;
        return PlayerBotSpec::IsRanged(p) ? 2 : 1;
    };
    std::sort(stompers.begin(), stompers.end(), [&](Player* a, Player* b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : a->GetGUID() < b->GetGUID();
    });

    for (size_t i = 0; i < stompers.size() && i < mines.size(); ++i)
        if (stompers[i] == bot)
            return mines[i];

    return nullptr;
}

// --- Kor'kron Dark Shamans ---
bool ShamansEngaged(Player* bot)
{
    for (uint32 entry : {SOO_NPC_HAROMM, SOO_NPC_KARDRIS})
        if (Creature* c = bot->FindNearestCreature(entry, 150.0f))
            if (c->IsAlive() && c->IsInCombat())
                return true;

    return false;
}

bool ShamansHazard(Player* bot, Hazard& out)
{
    if (Creature* haromm = bot->FindNearestCreature(SOO_NPC_HAROMM, 100.0f))
        if (haromm->IsAlive() && CurrentCast(haromm, SOO_SPELL_FOUL_STREAM) && haromm->GetVictim() != bot &&
            EscapeFromCone(haromm->GetPositionX(), haromm->GetPositionY(), haromm->GetOrientation(),
                           DS_STREAM_HALF_ANGLE, DS_STREAM_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(),
                           out.x, out.y))
        {
            out.kind = HazardKind::DsLine;
            return true;
        }

    struct GroundHazard
    {
        uint32 entry;
        float radius;
    };
    GroundHazard const grounds[] = {
        {SOO_NPC_TOXIC_STORM, SpellRadius(SOO_SPELL_TOXIC_STORM_AURA, DS_STORM_FALLBACK) + 1.5f},
        {SOO_NPC_TOXIC_TORNADO, SpellRadius(SOO_SPELL_TOXIC_TORNADO, DS_TORNADO_FALLBACK) + 1.5f},
        {SOO_NPC_FALLING_ASH, SpellRadius(SOO_SPELL_FALLING_ASH_EFF, DS_ASH_FALLBACK) + 1.5f},
        {SOO_NPC_ASHEN_ELEMENTAL, DS_ELEMENTAL_AVOID}};
    for (GroundHazard const& ground : grounds)
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, ground.entry, 50.0f);
        for (Creature* c : found)
            if (c && c->IsAlive() && SetAway(bot, c->GetPositionX(), c->GetPositionY(), ground.radius, out.x, out.y))
            {
                out.kind = HazardKind::DsGround;
                return true;
            }
    }

    return false;
}

ObjectGuid ShamansFocus(Player* bot)
{
    Creature* best = nullptr;
    for (uint32 entry : {SOO_NPC_BLOODCLAW, SOO_NPC_DARKFANG})
        if (Creature* wolf = NearestAttackable(bot, entry, 60.0f))
            if (!best || wolf->GetHealthPct() < best->GetHealthPct())
                best = wolf;

    return best ? best->GetGUID() : ObjectGuid::Empty;
}

// --- General Nazgrim ---
bool NazgrimHazard(Player* bot, Hazard& out)
{
    struct GroundHazard
    {
        uint32 entry;
        float radius;
    };
    GroundHazard const grounds[] = {{SOO_NPC_RAVAGER, SpellRadius(SOO_SPELL_RAVAGER_EFF, NZ_RAVAGER_FALLBACK) + 1.5f},
                                    {SOO_NPC_HEROIC_SHOCKWAVE, NZ_SHOCKWAVE_AVOID}};
    for (GroundHazard const& ground : grounds)
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, ground.entry, 50.0f);
        for (Creature* c : found)
            if (c && c->IsAlive() && SetAway(bot, c->GetPositionX(), c->GetPositionY(), ground.radius, out.x, out.y))
            {
                out.kind = HazardKind::NzGround;
                return true;
            }
    }

    return false;
}

ObjectGuid NazgrimFocus(Player* bot)
{
    static uint32 const steps[][3] = {
        {71610, 71626, 0},      // Healing Tide Totem, Kor'kron Banner
        {71773, 71771, 0},      // Warshaman, Arcweaver
        {71772, 71770, 71656},  // Assassin, Ironblade, Sniper
    };

    for (auto const& step : steps)
    {
        Creature* best = nullptr;
        for (uint32 entry : step)
            if (entry)
                if (Creature* add = NearestAttackable(bot, entry, 50.0f))
                    if (!best || bot->GetExactDist2d(add) < bot->GetExactDist2d(best))
                        best = add;

        if (best)
            return best->GetGUID();
    }

    // no adds: the class rotation goes back to Nazgrim (MopSooNazgrimStanceMultiplier holds DPS spells in Defensive
    // Stance)
    return ObjectGuid::Empty;
}

// --- Malkorok ---
bool MalkorokEngaged(Player* bot)
{
    Creature* malkorok = bot->FindNearestCreature(SOO_NPC_MALKOROK, 150.0f);
    return malkorok && malkorok->IsAlive() && malkorok->IsInCombat();
}

bool MalkorokHazard(Player* bot, Hazard& out)
{
    std::list<Creature*> triggers;
    bot->GetCreatureListWithEntryInGrid(triggers, SOO_NPC_ARCING_SMASH, 100.0f);
    for (Creature* trigger : triggers)
        if (trigger && (CurrentCast(trigger, SOO_SPELL_ARCING_SMASH) || CurrentCast(trigger, SOO_SPELL_BREATH_OF_YSHAARJ)) &&
            EscapeFromCone(trigger->GetPositionX(), trigger->GetPositionY(), trigger->GetOrientation(),
                           MK_ARC_HALF_ANGLE, MK_ARC_LENGTH, 3.0f, bot->GetPositionX(), bot->GetPositionY(), out.x,
                           out.y))
        {
            out.kind = HazardKind::MkCone;
            return true;
        }

    // Imploding Energy: one bot per Implosion
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, SOO_NPC_IMPLOSION, 100.0f);
    std::vector<Creature*> implosions(found.begin(), found.end());
    implosions.erase(std::remove(implosions.begin(), implosions.end(), nullptr), implosions.end());
    Group* group = bot->GetGroup();
    if (implosions.empty() || !group)
        return false;

    Creature* malkorok = bot->FindNearestCreature(SOO_NPC_MALKOROK, 150.0f);
    std::sort(implosions.begin(), implosions.end(), [](Creature* a, Creature* b) { return a->GetGUID() < b->GetGUID(); });

    std::vector<Player*> soakers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
            GET_PLAYERBOT_AI(member) && (!malkorok || malkorok->GetVictim() != member) && !PlayerBotSpec::IsTank(member))
            soakers.push_back(member);
    }

    auto rank = [](Player* p) {
        if (PlayerBotSpec::IsHeal(p))
            return 1;
        return PlayerBotSpec::IsRanged(p) ? 0 : 2;
    };
    std::sort(soakers.begin(), soakers.end(), [&](Player* a, Player* b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : a->GetGUID() < b->GetGUID();
    });

    for (size_t i = 0; i < soakers.size() && i < implosions.size(); ++i)
        if (soakers[i] == bot)
        {
            // stays on while the bot stands in it, so nothing else moves it out
            out.x = implosions[i]->GetPositionX();
            out.y = implosions[i]->GetPositionY();
            out.kind = HazardKind::MkSoak;
            return true;
        }

    return false;
}

// --- Spoils of Pandaria ---
bool SpoilsEngaged(Player* bot)
{
    Creature* spoils = bot->FindNearestCreature(SOO_NPC_SPOILS, 300.0f);
    return spoils && spoils->IsAlive() && spoils->IsInCombat();
}

bool SpoilsHazard(Player* bot, Hazard& out)
{
    static uint32 const owners[] = {71388, 71405, 71427, 71428, 71430};  // Kunchong, Wind Wielder, the spirits
    static uint32 const spells[] = {145285, 145286, 146222, 146180, 146255};
    for (uint32 owner : owners)
        for (uint32 spellId : spells)
            if (AwayFromOwnersTriggers(bot, owner, spellId, SpellRadius(spellId, SP_GROUND_FALLBACK) + 1.5f, out,
                                       HazardKind::SpoilsGround))
                return true;

    return false;
}

ObjectGuid SpoilsFocus(Player* bot)
{
    static uint32 const steps[][5] = {
        {71392, 71382, 71397, 71428, 71405},  // Phylactery, Burial Urn, Amber Priest, Mistweaver Spirit, Wind Wielder
        {71393, 71385, 71433, 73104, 0},      // Shadow Ritualist, Bombardier, Spark of Life, Unstable Spark
    };

    for (auto const& step : steps)
    {
        Creature* best = nullptr;
        for (uint32 entry : step)
            if (entry)
                if (Creature* add = NearestAttackable(bot, entry, 40.0f))
                    if (add->IsInCombat() && (!best || bot->GetExactDist2d(add) < bot->GetExactDist2d(best)))
                        best = add;

        if (best)
            return best->GetGUID();
    }

    return ObjectGuid::Empty;
}

// --- Thok the Bloodthirsty ---
bool ThokHazard(Player* bot, Creature* thok, Hazard& out)
{
    if (bot->HasAura(SOO_SPELL_THOK_FIXATE) &&
        SetAway(bot, thok->GetPositionX(), thok->GetPositionY(), TK_FIXATE_RUN, out.x, out.y))
    {
        out.kind = HazardKind::TkKite;
        return true;
    }

    if (AwayFromAreaTriggers(bot, thok, SOO_SPELL_BURNING_BLOOD_AT,
                             SpellRadius(SOO_SPELL_BURNING_BLOOD_AT, TK_FIRE_FALLBACK) + 1.5f, out))
    {
        out.kind = HazardKind::TkGround;
        return true;
    }

    // non-tanks on his flanks; not while he chases a fixate target
    if (PlayerBotSpec::IsTank(bot) || thok->GetVictim() == bot)
        return false;

    for (float facing : {thok->GetOrientation(), thok->GetOrientation() + float(M_PI)})
        if (EscapeFromCone(thok->GetPositionX(), thok->GetPositionY(), facing, TK_CONE_HALF_ANGLE, TK_CONE_LENGTH, 2.0f,
                           bot->GetPositionX(), bot->GetPositionY(), out.x, out.y))
        {
            out.kind = HazardKind::TkFlank;
            return true;
        }

    return false;
}

// --- Siegecrafter Blackfuse ---
bool BlackfuseHazard(Player* bot, Hazard& out)
{
    std::list<Creature*> bunnies;
    bot->GetCreatureListWithEntryInGrid(bunnies, SOO_NPC_LASER_TARGET, 60.0f);

    // Locked On: run from the laser's target bunny
    if (bot->HasAura(SOO_SPELL_LOCKED_ON))
        for (Creature* bunny : bunnies)
            if (bunny && SetAway(bot, bunny->GetPositionX(), bunny->GetPositionY(), BF_LOCKED_RUN, out.x, out.y))
            {
                out.kind = HazardKind::BfKite;
                return true;
            }

    float const trail = SpellRadius(SOO_SPELL_LASER_GROUND_AT, BF_GROUND_FALLBACK) + 1.5f;
    for (Creature* bunny : bunnies)
    {
        if (!bunny)
            continue;

        if (SetAway(bot, bunny->GetPositionX(), bunny->GetPositionY(), BF_BUNNY_AVOID, out.x, out.y) ||
            AwayFromAreaTriggers(bot, bunny, SOO_SPELL_LASER_GROUND_AT, trail, out))
        {
            out.kind = HazardKind::BfGround;
            return true;
        }
    }

    struct GroundHazard
    {
        uint32 entry;
        float radius;
    };
    GroundHazard const grounds[] = {
        {SOO_NPC_SAWBLADE, SpellRadius(SOO_SPELL_SAWBLADE_AT, BF_GROUND_FALLBACK) + 1.5f},
        {SOO_NPC_SIEGE_MINE, BF_MINE_AVOID}};
    for (GroundHazard const& ground : grounds)
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, ground.entry, 40.0f);
        for (Creature* c : found)
            if (c && c->IsAlive() && SetAway(bot, c->GetPositionX(), c->GetPositionY(), ground.radius, out.x, out.y))
            {
                out.kind = HazardKind::BfGround;
                return true;
            }
    }

    return false;
}

ObjectGuid BlackfuseFocus(Player* bot)
{
    for (uint32 entry : {SOO_NPC_SIEGE_MINE, SOO_NPC_SHREDDER})
        if (Creature* add = NearestAttackable(bot, entry, 50.0f))
            return add->GetGUID();

    return ObjectGuid::Empty;
}

// --- Paragons of the Klaxxi ---
uint32 const PARAGON_ENTRIES[] = {SOO_NPC_KILRUK, SOO_NPC_XARIL, SOO_NPC_KAZTIK, SOO_NPC_KORVEN, SOO_NPC_IYYOKUK,
                                  SOO_NPC_KAROZ, SOO_NPC_SKEER, SOO_NPC_RIKKAL, SOO_NPC_HISEK};

Creature* EngagedParagon(Player* bot, uint32 entry)
{
    Creature* paragon = bot->FindNearestCreature(entry, 150.0f);
    return paragon && paragon->IsAlive() && paragon->IsInCombat() && bot->IsValidAttackTarget(paragon) ? paragon
                                                                                                         : nullptr;
}

bool IsParagon(Unit* unit)
{
    if (!unit)
        return false;

    for (uint32 entry : PARAGON_ENTRIES)
        if (unit->GetEntry() == entry)
            return true;

    return false;
}

bool ParagonsHazard(Player* bot, Hazard& out)
{
    if (!PlayerBotSpec::IsTank(bot))
        if (Creature* kilruk = EngagedParagon(bot, SOO_NPC_KILRUK))
            if (CurrentCast(kilruk, SOO_SPELL_REAVE) &&
                SetAway(bot, kilruk->GetPositionX(), kilruk->GetPositionY(), PK_REAVE_AVOID, out.x, out.y))
            {
                out.kind = HazardKind::PkReave;
                return true;
            }

    float const groundRadius = PK_GROUND_FALLBACK + 1.5f;
    if (AwayFromOwnersTriggers(bot, SOO_NPC_KAROZ, SOO_SPELL_WHIRLING, SpellRadius(SOO_SPELL_WHIRLING, PK_GROUND_FALLBACK) + 1.5f,
                               out, HazardKind::PkGround) ||
        AwayFromOwnersTriggers(bot, SOO_NPC_KAROZ, SOO_SPELL_CAUSTIC_AMBER,
                               SpellRadius(SOO_SPELL_CAUSTIC_AMBER, PK_GROUND_FALLBACK) + 1.5f, out, HazardKind::PkGround) ||
        AwayFromOwnersTriggers(bot, SOO_NPC_XARIL, SOO_SPELL_CANNED_HEAT_AT, groundRadius, out, HazardKind::PkGround))
        return true;

    // Canned Heat may belong to the player who carried the toxin
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member->GetMapId() != bot->GetMapId())
                continue;

            std::list<AreaTrigger*> triggers;
            member->GetAreaTriggerList(triggers, SOO_SPELL_CANNED_HEAT_AT);
            for (AreaTrigger* at : triggers)
                if (at && SetAway(bot, at->GetPositionX(), at->GetPositionY(), groundRadius, out.x, out.y))
                {
                    out.kind = HazardKind::PkGround;
                    return true;
                }
        }

    return false;
}

ObjectGuid ParagonsFocus(Player* bot)
{
    for (uint32 entry : {SOO_NPC_KLAXXI_AMBER, SOO_NPC_AMBER_PARASITE})
        if (Creature* add = NearestAttackable(bot, entry, 60.0f))
            return add->GetGUID();

    Creature* lowest = nullptr;
    for (uint32 entry : PARAGON_ENTRIES)
        if (Creature* paragon = EngagedParagon(bot, entry))
            if (!lowest || paragon->GetHealthPct() < lowest->GetHealthPct())
                lowest = paragon;

    return lowest ? lowest->GetGUID() : ObjectGuid::Empty;
}

// --- Garrosh Hellscream ---
uint32 DespairStacks(Unit* unit)
{
    uint32 stacks = 0;
    for (uint32 spell : {SOO_SPELL_GRIPPING_DESPAIR, SOO_SPELL_EMP_GRIPPING_DESPAIR})
        if (Aura const* aura = unit->GetAura(spell))
            stacks += aura->GetStackAmount();

    return stacks;
}

bool GarroshHazard(Player* bot, Creature* garrosh, Hazard& out)
{
    // a rolling Iron Star runs straight ahead
    std::list<Creature*> stars;
    bot->GetCreatureListWithEntryInGrid(stars, SOO_NPC_IRON_STAR, 150.0f);
    for (Creature* star : stars)
    {
        if (!star || !star->IsAlive() || !star->isMoving())
            continue;

        float const sx = star->GetPositionX();
        float const sy = star->GetPositionY();
        float const o = star->GetOrientation();
        if (EscapeFromLine(bot, sx, sy, sx + std::cos(o) * GH_STAR_PATH, sy + std::sin(o) * GH_STAR_PATH,
                           GH_STAR_HALF_WIDTH, 0.0f, 0.0f, out))
        {
            out.kind = HazardKind::GhStar;
            return true;
        }
    }

    if (!PlayerBotSpec::IsTank(bot) &&
        (CurrentCast(garrosh, SOO_SPELL_WHIRLING_CORRUPTION) || CurrentCast(garrosh, SOO_SPELL_EMP_WHIRLING_CORRUPTION) ||
         garrosh->HasAura(SOO_SPELL_WHIRLING_CORRUPTION) || garrosh->HasAura(SOO_SPELL_EMP_WHIRLING_CORRUPTION)) &&
        SetAway(bot, garrosh->GetPositionX(), garrosh->GetPositionY(), GH_WHIRL_AVOID, out.x, out.y))
    {
        out.kind = HazardKind::GhWhirl;
        return true;
    }

    if (AwayFromOwnersTriggers(bot, SOO_NPC_DESECRATED_WEAPON, SOO_SPELL_DESECRATED_AT,
                               SpellRadius(SOO_SPELL_DESECRATED_AT, GH_WEAPON_FALLBACK) + 1.5f, out, HazardKind::GhGround) ||
        AwayFromOwnersTriggers(bot, SOO_NPC_DESECRATED_WEAPON_EMP, SOO_SPELL_EMP_DESECRATED_AT,
                               SpellRadius(SOO_SPELL_EMP_DESECRATED_AT, GH_WEAPON_FALLBACK) + 1.5f, out,
                               HazardKind::GhGround))
        return true;

    std::list<Creature*> vortexes;
    bot->GetCreatureListWithEntryInGrid(vortexes, SOO_NPC_SHA_VORTEX, 40.0f);
    for (Creature* vortex : vortexes)
        if (vortex && vortex->IsAlive() &&
            SetAway(bot, vortex->GetPositionX(), vortex->GetPositionY(), GH_VORTEX_AVOID, out.x, out.y))
        {
            out.kind = HazardKind::GhGround;
            return true;
        }

    return false;
}

ObjectGuid GarroshFocus(Player* bot)
{
    for (uint32 entry : {SOO_NPC_SIEGE_ENGINEER, SOO_NPC_FARSEER, SOO_NPC_WARBRINGER})
        if (Creature* add = NearestAttackable(bot, entry, 80.0f))
            return add->GetGUID();

    // the weapon sits in its own Desecrated area: ranged only
    if (PlayerBotSpec::IsRanged(bot))
        if (Creature* weapon = NearestAttackable(bot, SOO_NPC_DESECRATED_WEAPON, 60.0f))
            return weapon->GetGUID();

    for (uint32 entry : {SOO_NPC_MINION_OF_YSHAARJ, SOO_NPC_EMBODIED_FEAR, SOO_NPC_EMBODIED_DESPAIR_G,
                         SOO_NPC_EMBODIED_DOUBT})
        if (Creature* add = NearestAttackable(bot, entry, 60.0f))
            return add->GetGUID();

    return ObjectGuid::Empty;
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

Creature* CreatureToHeal(Player* bot)
{
    if (!bot || !bot->IsAlive() || !bot->IsInCombat() || bot->GetMapId() != SOO_MAP_ID || !PlayerBotSpec::IsHeal(bot))
        return nullptr;

    // Norushen healer trial: keep Sun, Rook and Leven alive, lowest health first
    if (bot->HasAura(SOO_SPELL_TEST_HEAL))
    {
        Creature* best = nullptr;
        for (uint32 entry : {SOO_NPC_SUN_GC, SOO_NPC_ROOK_GC, SOO_NPC_LEVEN_GC})
            if (Creature* ally = bot->FindNearestCreature(entry, 60.0f))
                if (ally->IsAlive() && ally->GetHealthPct() < 100.0f &&
                    (!best || ally->GetHealthPct() < best->GetHealthPct()))
                    best = ally;

        return best;
    }

    if (!ImmerseusEngaged(bot))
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

Creature* FindAmalgam(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* amalgam = bot->FindNearestCreature(SOO_NPC_AMALGAM, 150.0f);
    return amalgam && amalgam->IsAlive() && amalgam->IsInCombat() ? amalgam : nullptr;
}

bool NorushenShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindAmalgam(bot));
    if (!holder || InTrial(bot))
        return false;

    Aura const* doubt = holder->GetAura(SOO_SPELL_SELF_DOUBT);
    return doubt && doubt->GetStackAmount() >= NR_SWAP_STACKS && !bot->HasAura(SOO_SPELL_SELF_DOUBT);
}

bool NorushenBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindAmalgam(bot)) && !NorushenShouldTaunt(bot);
}

Creature* FindShaOfPride(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* sha = bot->FindNearestCreature(SOO_NPC_SHA_OF_PRIDE, 150.0f);
    return sha && sha->IsAlive() && sha->IsInCombat() ? sha : nullptr;
}

bool PrideShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindShaOfPride(bot));
    return holder && holder->HasAura(SOO_SPELL_WOUNDED_PRIDE) && !bot->HasAura(SOO_SPELL_WOUNDED_PRIDE) &&
           !PrisonOf(bot);
}

bool PrideBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindShaOfPride(bot)) && !PrideShouldTaunt(bot);
}

Creature* OrbToTake(Player* bot);

Creature* FindIronJuggernaut(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* jugg = bot->FindNearestCreature(SOO_NPC_IRON_JUGGERNAUT, 150.0f);
    return jugg && jugg->IsAlive() && jugg->IsInCombat() ? jugg : nullptr;
}

bool JuggernautShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindIronJuggernaut(bot));
    if (!holder)
        return false;

    Aura const* armor = holder->GetAura(SOO_SPELL_IGNITE_ARMOR);
    return armor && armor->GetStackAmount() >= IJ_SWAP_STACKS && !bot->HasAura(SOO_SPELL_IGNITE_ARMOR);
}

bool JuggernautBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindIronJuggernaut(bot)) && !JuggernautShouldTaunt(bot);
}

Creature* FindHaromm(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* haromm = bot->FindNearestCreature(SOO_NPC_HAROMM, 150.0f);
    return haromm && haromm->IsAlive() && haromm->IsInCombat() ? haromm : nullptr;
}

bool ShamansShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindHaromm(bot));
    if (!holder)
        return false;

    Aura const* strike = holder->GetAura(SOO_SPELL_FROSTSTORM_STRIKE);
    return strike && strike->GetStackAmount() >= DS_SWAP_STACKS && !bot->HasAura(SOO_SPELL_FROSTSTORM_STRIKE);
}

bool ShamansBlockTaunt(Player* bot, Unit* currentTarget)
{
    Creature* haromm = FindHaromm(bot);
    return haromm && currentTarget == haromm && OtherTankOn(bot, haromm) && !ShamansShouldTaunt(bot);
}

Creature* FindNazgrim(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* nazgrim = bot->FindNearestCreature(SOO_NPC_NAZGRIM, 150.0f);
    return nazgrim && nazgrim->IsAlive() && nazgrim->IsInCombat() ? nazgrim : nullptr;
}

bool NazgrimShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindNazgrim(bot));
    if (!holder)
        return false;

    Aura const* blow = holder->GetAura(SOO_SPELL_SUNDERING_BLOW);
    return blow && blow->GetStackAmount() >= NZ_SWAP_STACKS && !bot->HasAura(SOO_SPELL_SUNDERING_BLOW);
}

bool NazgrimBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindNazgrim(bot)) && !NazgrimShouldTaunt(bot);
}

Creature* FindThok(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* thok = bot->FindNearestCreature(SOO_NPC_THOK, 150.0f);
    return thok && thok->IsAlive() && thok->IsInCombat() ? thok : nullptr;
}

bool ThokShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindThok(bot));
    if (!holder)
        return false;

    for (uint32 spellId :
         {SOO_SPELL_FEARSOME_ROAR, SOO_SPELL_ACID_BREATH, SOO_SPELL_FREEZING_BREATH, SOO_SPELL_SCORCHING_BREATH})
        if (Aura const* debuff = holder->GetAura(spellId))
            if (debuff->GetStackAmount() >= TK_SWAP_STACKS && !bot->HasAura(spellId))
                return true;

    return false;
}

bool ThokBlockTaunt(Player* bot)
{
    Creature* thok = FindThok(bot);
    return thok && OtherTankOn(bot, thok) && !ThokShouldTaunt(bot);
}

Creature* FindBlackfuse(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* blackfuse = bot->FindNearestCreature(SOO_NPC_BLACKFUSE, 150.0f);
    return blackfuse && blackfuse->IsAlive() && blackfuse->IsInCombat() ? blackfuse : nullptr;
}

bool BlackfuseShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindBlackfuse(bot));
    if (!holder)
        return false;

    Aura const* charge = holder->GetAura(SOO_SPELL_ELECTROSTATIC_CHARGE);
    return charge && charge->GetStackAmount() >= BF_SWAP_STACKS && !bot->HasAura(SOO_SPELL_ELECTROSTATIC_CHARGE);
}

bool BlackfuseBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindBlackfuse(bot)) && !BlackfuseShouldTaunt(bot);
}

bool ParagonsEngaged(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return false;

    for (uint32 entry : PARAGON_ENTRIES)
        if (EngagedParagon(bot, entry))
            return true;

    return false;
}

Creature* ParagonToTaunt(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    if (Creature* kilruk = EngagedParagon(bot, SOO_NPC_KILRUK))
        if (Player* holder = OtherTankOn(bot, kilruk))
            if (holder->HasAura(SOO_SPELL_GOUGE) && !bot->HasAura(SOO_SPELL_GOUGE))
                return kilruk;

    if (Creature* xaril = EngagedParagon(bot, SOO_NPC_XARIL))
        if (Player* holder = OtherTankOn(bot, xaril))
        {
            Aura const* strikes = holder->GetAura(SOO_SPELL_TENDERIZING_STRIKES);
            if (strikes && strikes->GetStackAmount() >= PK_TENDERIZE_SWAP_STACKS &&
                !bot->HasAura(SOO_SPELL_TENDERIZING_STRIKES))
                return xaril;
        }

    return nullptr;
}

bool ParagonsBlockTaunt(Player* bot, Unit* currentTarget)
{
    if (!IsParagon(currentTarget) || !currentTarget->ToCreature())
        return false;

    return OtherTankOn(bot, currentTarget->ToCreature()) && ParagonToTaunt(bot) != currentTarget;
}

Creature* FindGarrosh(Player* bot)
{
    if (!bot || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    Creature* garrosh = bot->FindNearestCreature(SOO_NPC_GARROSH, 200.0f);
    return garrosh && garrosh->IsAlive() && garrosh->IsInCombat() ? garrosh : nullptr;
}

bool GarroshShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindGarrosh(bot));
    return holder && DespairStacks(holder) >= GH_SWAP_STACKS && DespairStacks(bot) == 0;
}

bool GarroshBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindGarrosh(bot)) && !GarroshShouldTaunt(bot);
}

Creature* ClickTarget(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->GetMapId() != SOO_MAP_ID)
        return nullptr;

    if (Creature* jugg = FindIronJuggernaut(bot))
        return MineToStomp(bot, jugg);

    return OrbToTake(bot);
}

Creature* OrbToTake(Player* bot)
{
    Creature* amalgam = FindAmalgam(bot);
    if (!amalgam || !bot->IsAlive() || InTrial(bot) || Corruption(bot) < NR_ORB_MIN_CORRUPTION)
        return nullptr;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, SOO_NPC_PURIFYING_LIGHT, 100.0f);
    std::vector<Creature*> orbs;
    for (Creature* orb : found)
        if (orb && orb->IsAlive() && orb->HasNpcFlag(UNIT_NPC_FLAG_SPELLCLICK))
            orbs.push_back(orb);

    if (orbs.empty())
        return nullptr;

    std::sort(orbs.begin(), orbs.end(), [](Creature* a, Creature* b) { return a->GetGUID() < b->GetGUID(); });

    Group* group = bot->GetGroup();
    if (!group)
        return orbs.front();

    // who is already in a trial, and how many healers are still out
    bool healerIn = false;
    bool tankIn = false;
    uint32 healersOut = 0;
    std::vector<Player*> candidates;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInWorld() || member->GetMapId() != bot->GetMapId())
            continue;

        if (InTrial(member))
        {
            healerIn |= PlayerBotSpec::IsHeal(member);
            tankIn |= PlayerBotSpec::IsTank(member);
            continue;
        }

        if (PlayerBotSpec::IsHeal(member))
            ++healersOut;

        if (GET_PLAYERBOT_AI(member) && Corruption(member) >= NR_ORB_MIN_CORRUPTION && amalgam->GetVictim() != member)
            candidates.push_back(member);
    }

    auto rank = [](Player* p) { return PlayerBotSpec::IsTank(p) ? 1 : PlayerBotSpec::IsHeal(p) ? 2 : 0; };
    std::sort(candidates.begin(), candidates.end(), [&](Player* a, Player* b) {
        if (rank(a) != rank(b))
            return rank(a) < rank(b);
        if (Corruption(a) != Corruption(b))
            return Corruption(a) > Corruption(b);
        return a->GetGUID() < b->GetGUID();
    });

    size_t index = 0;
    for (Player* member : candidates)
    {
        if (PlayerBotSpec::IsTank(member))
        {
            if (tankIn)
                continue;
            tankIn = true;
        }
        else if (PlayerBotSpec::IsHeal(member))
        {
            if (healerIn || healersOut < 2)
                continue;
            healerIn = true;
        }

        if (index >= orbs.size())
            return nullptr;

        if (member == bot)
            return orbs[index];

        ++index;
    }

    return nullptr;
}

bool ComputeHazard(Player* bot, Hazard& out)
{
    out = Hazard();
    if (!bot || !bot->IsAlive() || bot->GetMapId() != SOO_MAP_ID)
        return false;

    if (Creature* immerseus = FindImmerseus(bot))
        return ImmerseusHazard(bot, immerseus, out);

    if (ProtectorsEngaged(bot))
        return ProtectorsHazard(bot, out);

    if (Creature* amalgam = FindAmalgam(bot))
        return NorushenHazard(bot, amalgam, out);

    if (Creature* sha = FindShaOfPride(bot))
        return ShaOfPrideHazard(bot, sha, out);

    if (GalakrasEngaged(bot))
        return GalakrasHazard(bot, out);

    if (Creature* jugg = FindIronJuggernaut(bot))
        return IronJuggernautHazard(bot, jugg, out);

    if (ShamansEngaged(bot))
        return ShamansHazard(bot, out);

    if (FindNazgrim(bot))
        return NazgrimHazard(bot, out);

    if (MalkorokEngaged(bot))
        return MalkorokHazard(bot, out);

    if (SpoilsEngaged(bot))
        return SpoilsHazard(bot, out);

    if (Creature* thok = FindThok(bot))
        return ThokHazard(bot, thok, out);

    if (FindBlackfuse(bot))
        return BlackfuseHazard(bot, out);

    if (ParagonsEngaged(bot))
        return ParagonsHazard(bot, out);

    if (Creature* garrosh = FindGarrosh(bot))
        return GarroshHazard(bot, garrosh, out);

    return false;
}

ObjectGuid ComputeFocusTarget(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->GetMapId() != SOO_MAP_ID)
        return ObjectGuid::Empty;

    // Norushen trials also give tanks a target, so this comes before the DPS-only bosses
    if (AmalgamEngaged(bot) || bot->HasAura(SOO_SPELL_TEST_DPS) || bot->HasAura(SOO_SPELL_TEST_TANK))
        return NorushenFocus(bot);

    if (!PlayerBotSpec::IsDps(bot))
        return ObjectGuid::Empty;

    if (ImmerseusEngaged(bot))
    {
        Creature* puddle = NearestAttackable(bot, SOO_NPC_SHA_PUDDLE, 80.0f);
        return puddle ? puddle->GetGUID() : ObjectGuid::Empty;
    }

    if (ProtectorsEngaged(bot))
        return ProtectorsFocus(bot);

    if (ShaOfPrideEngaged(bot))
        return ShaOfPrideFocus(bot);

    if (GalakrasEngaged(bot))
        return GalakrasFocus(bot);

    if (ShamansEngaged(bot))
        return ShamansFocus(bot);

    if (FindNazgrim(bot))
        return NazgrimFocus(bot);

    if (SpoilsEngaged(bot))
        return SpoilsFocus(bot);

    if (FindBlackfuse(bot))
        return BlackfuseFocus(bot);

    if (ParagonsEngaged(bot))
        return ParagonsFocus(bot);

    if (FindGarrosh(bot))
        return GarroshFocus(bot);

    if (FindThok(bot))
    {
        Creature* jailer = NearestAttackable(bot, SOO_NPC_KORKRON_JAILER, 80.0f);
        return jailer ? jailer->GetGUID() : ObjectGuid::Empty;
    }

    if (FindIronJuggernaut(bot))
    {
        Creature* mine = NearestAttackable(bot, SOO_NPC_CRAWLER_MINE, 60.0f);
        return mine ? mine->GetGUID() : ObjectGuid::Empty;
    }

    return ObjectGuid::Empty;
}
}  // namespace MopSoo
