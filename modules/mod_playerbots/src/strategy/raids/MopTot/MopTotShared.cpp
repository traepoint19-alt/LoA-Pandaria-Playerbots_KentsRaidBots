/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MopTotShared.h"

#include "Creature.h"
#include "GameObject.h"
#include "AreaTrigger.h"
#include "Group.h"
#include "ObjectAccessor.h"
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
        // too close to the apex to step sideways: step sideways anyway (backing off would enter the other cone)
        float const side = lateral >= 0.0f ? 1.0f : -1.0f;
        outX = bx - fy * side * (width + 1.0f);
        outY = by + fx * side * (width + 1.0f);
        return true;
    }

    float const side = lateral >= 0.0f ? 1.0f : -1.0f;
    float const step = width - absLateral + 1.0f;
    outX = bx - fy * side * step;
    outY = by + fx * side * step;
    return true;
}

bool AwayFromAny(Player* bot, uint32 entry, float safe, HazardKind kind, Hazard& out, bool scaled = false)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, entry, 40.0f);
    for (Creature* c : found)
    {
        if (!c || !c->IsAlive())
            continue;

        float const radius = scaled ? safe * c->GetObjectScale() + 1.5f : safe;
        if (SetAway(bot, c->GetPositionX(), c->GetPositionY(), radius, out.x, out.y))
        {
            out.kind = kind;
            return true;
        }
    }

    return false;
}

bool HorridonHazard(Player* bot, Creature* horridon, Hazard& out)
{
    // Double Swipe: non-tanks out of the front and the back cone
    if (!PlayerBotSpec::IsTank(bot) && CurrentCast(horridon, TOT_SPELL_DOUBLE_SWIPE))
    {
        float const length = SpellRadius(TOT_SPELL_DOUBLE_SWIPE_FRONT, HD_SWIPE_FALLBACK_LENGTH);
        float const facing = horridon->GetOrientation();
        for (float const dir : {facing, facing + float(M_PI)})
            if (EscapeFromCone(horridon->GetPositionX(), horridon->GetPositionY(), dir, HD_SWIPE_HALF_ANGLE, length,
                               2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x, out.y))
            {
                out.kind = HazardKind::HdSwipe;
                return true;
            }
    }

    return AwayFromAny(bot, TOT_NPC_SAND_TRAP, HD_SAND_TRAP_PER_SCALE, HazardKind::HdGround, out, true) ||
           AwayFromAny(bot, TOT_NPC_LIVING_POISON,
                       SpellRadius(TOT_SPELL_LIVING_POISON, HD_POISON_FALLBACK_RADIUS) + 1.5f, HazardKind::HdGround,
                       out) ||
           AwayFromAny(bot, TOT_NPC_FROZEN_ORB, SpellRadius(TOT_SPELL_FROZEN_BOLT, HD_FROZEN_FALLBACK_RADIUS) + 1.5f,
                       HazardKind::HdGround, out) ||
           (!PlayerBotSpec::IsMelee(bot) &&
            AwayFromAny(bot, TOT_NPC_LIGHTNING_NOVA_TOTEM,
                        SpellRadius(TOT_SPELL_LIGHTNING_NOVA, HD_NOVA_FALLBACK_RADIUS) + 1.5f, HazardKind::HdGround,
                        out));
}

constexpr uint32 COUNCILLORS[] = {TOT_NPC_KAZRAJIN, TOT_NPC_SUL, TOT_NPC_MALAKK, TOT_NPC_MARLI};

bool CouncilEngaged(Player* bot)
{
    for (uint32 entry : COUNCILLORS)
        if (Creature* c = bot->FindNearestCreature(entry, 150.0f))
            if (c->IsAlive() && c->IsInCombat())
                return true;

    return false;
}

bool CouncilHazard(Player* bot, Hazard& out)
{
    std::list<Creature*> sands;
    bot->GetCreatureListWithEntryInGrid(sands, TOT_NPC_LIVING_SAND, 40.0f);
    for (Creature* sand : sands)
        if (sand && sand->IsAlive() && sand->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE) &&
            SetAway(bot, sand->GetPositionX(), sand->GetPositionY(), CE_QUICKSAND_RADIUS + 1.5f, out.x, out.y))
        {
            out.kind = HazardKind::CeQuicksand;
            return true;
        }

    return false;
}

ObjectGuid CouncilFocus(Player* bot)
{
    for (uint32 entry : {TOT_NPC_BLESSED_LOA_SPIRIT, TOT_NPC_SHADOWED_LOA_SPIRIT})
        if (Creature* spirit = bot->FindNearestCreature(entry, 80.0f))
            if (bot->IsValidAttackTarget(spirit))
                return spirit->GetGUID();

    Creature* nearest = nullptr;
    for (uint32 entry : COUNCILLORS)
    {
        Creature* c = bot->FindNearestCreature(entry, 150.0f);
        if (!c || !c->IsAlive() || !bot->IsValidAttackTarget(c) || c->HasAura(TOT_SPELL_OVERLOAD))
            continue;

        if (c->HasAura(TOT_SPELL_POSSESSED))
            return c->GetGUID();

        if (!nearest || bot->GetExactDist2d(c) < bot->GetExactDist2d(nearest))
            nearest = c;
    }

    return nearest ? nearest->GetGUID() : ObjectGuid::Empty;
}

// The spot behind `shell` as seen from `tortos`.
void KickSpot(Creature* tortos, Creature* shell, float& x, float& y)
{
    float const dx = shell->GetPositionX() - tortos->GetPositionX();
    float const dy = shell->GetPositionY() - tortos->GetPositionY();
    float const d = std::max(std::hypot(dx, dy), 0.1f);
    x = shell->GetPositionX() + dx / d * TT_KICK_BEHIND;
    y = shell->GetPositionY() + dy / d * TT_KICK_BEHIND;
}

bool TortosHazard(Player* bot, Creature* tortos, Hazard& out)
{
    float const rock = SpellRadius(TOT_SPELL_ROCKFALL_LARGE_AOE, TT_ROCKFALL_FALLBACK_RADIUS) + 1.5f;
    std::list<Creature*> rocks;
    bot->GetCreatureListWithEntryInGrid(rocks, TOT_NPC_ROCKFALL, 30.0f);
    for (Creature* r : rocks)
        if (r && r->IsAlive() && SetAway(bot, r->GetPositionX(), r->GetPositionY(), rock, out.x, out.y))
        {
            out.kind = HazardKind::TtGround;
            return true;
        }

    std::list<Creature*> turtles;
    bot->GetCreatureListWithEntryInGrid(turtles, TOT_NPC_WHIRL_TURTLE, 30.0f);
    for (Creature* t : turtles)
        if (t && t->IsAlive() && t->HasAura(TOT_SPELL_SPINNING_SHELL_VISUAL) &&
            SetAway(bot, t->GetPositionX(), t->GetPositionY(), TT_SPIN_AVOID, out.x, out.y))
        {
            out.kind = HazardKind::TtGround;
            return true;
        }

    if (Creature* shell = TortosShellForBot(bot))
    {
        float x = 0.0f;
        float y = 0.0f;
        KickSpot(tortos, shell, x, y);
        if (std::hypot(bot->GetPositionX() - x, bot->GetPositionY() - y) > 1.5f)
        {
            out.kind = HazardKind::TtKickSpot;
            out.x = x;
            out.y = y;
            return true;
        }
    }

    return false;
}

constexpr uint32 MEGAERA_HEADS[] = {TOT_NPC_FLAMING_HEAD, TOT_NPC_FROZEN_HEAD, TOT_NPC_VENOMOUS_HEAD};

bool MegaeraEngaged(Player* bot)
{
    for (uint32 entry : MEGAERA_HEADS)
        if (Creature* head = bot->FindNearestCreature(entry, 150.0f))
            if (head->IsAlive() && head->IsInCombat())
                return true;

    return false;
}

bool MegaeraHazard(Player* bot, Hazard& out)
{
    // the Torrent of Ice's target keeps running from it, everybody else just keeps clear
    float const torrent = bot->HasAura(TOT_SPELL_TORRENT_OF_ICE_TARGET) ? MG_TORRENT_KITE : MG_TORRENT_AVOID;
    if (AwayFromAny(bot, TOT_NPC_TORRENT_OF_ICE, torrent, HazardKind::MgTorrent, out))
        return true;

    if (AwayFromAny(bot, TOT_NPC_CINDERS, SpellRadius(TOT_SPELL_CINDERS_DMG, MG_CINDERS_FALLBACK_RADIUS) + 1.5f,
                     HazardKind::MgGround, out) ||
        AwayFromAny(bot, TOT_NPC_ICY_GROUND, MG_ICY_GROUND_RADIUS + 1.5f, HazardKind::MgGround, out))
        return true;

    return (PlayerBotSpec::IsRanged(bot) || PlayerBotSpec::IsHeal(bot)) &&
           AwayFromAny(bot, TOT_NPC_ACID_RAIN, MG_ACID_SAFE, HazardKind::MgGround, out);
}

ObjectGuid MegaeraFocus(Player* bot)
{
    Creature* best = nullptr;
    for (uint32 entry : MEGAERA_HEADS)
    {
        std::list<Creature*> heads;
        bot->GetCreatureListWithEntryInGrid(heads, entry, 150.0f);
        for (Creature* head : heads)
            if (head && head->IsAlive() && bot->IsValidAttackTarget(head) &&
                (!best || head->GetHealthPct() < best->GetHealthPct()))
                best = head;
    }

    return best ? best->GetGUID() : ObjectGuid::Empty;
}

uint8 StacksOf(Unit* unit, uint32 spellId);

// --- Durumu ---
float NormalizeAngle(float a)
{
    while (a > float(M_PI))
        a -= 2.0f * float(M_PI);
    while (a <= -float(M_PI))
        a += 2.0f * float(M_PI);
    return a;
}

// The first living group member (not the bot) with aura `spellId`, else nullptr.
Player* GroupMemberWithAura(Player* bot, uint32 spellId, bool includeBot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return includeBot && bot->HasAura(spellId) ? bot : nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInWorld() || member->GetMapId() != bot->GetMapId())
            continue;

        if ((includeBot || member != bot) && member->HasAura(spellId))
            return member;
    }

    return nullptr;
}

// Away from the nearest living group member closer than `dist`.
bool SpreadFrom(Player* bot, float dist, HazardKind kind, Hazard& out)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInWorld() &&
            member->GetMapId() == bot->GetMapId() &&
            SetAway(bot, member->GetPositionX(), member->GetPositionY(), dist, out.x, out.y))
        {
            out.kind = kind;
            return true;
        }
    }

    return false;
}

// Disintegration Beam: run ahead of the sweep (it turns counter-clockwise) when it is about to reach the bot.
bool DurumuMazeHazard(Player* bot, Creature* durumu, Hazard& out)
{
    if (!durumu->HasAura(TOT_SPELL_DISINTEGRATION_PRECAST) && !durumu->HasAura(TOT_SPELL_DISINTEGRATION_BEAM))
        return false;

    float beam = durumu->GetOrientation();
    ObjectGuid const moverGuid = durumu->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT);
    if (!moverGuid.IsEmpty())
        if (Unit* mover = ObjectAccessor::GetUnit(*durumu, moverGuid))
            beam = durumu->GetAngle(mover);

    float const ahead = NormalizeAngle(durumu->GetAngle(bot) - beam);
    if (ahead < -0.1f || ahead > DU_MAZE_DANGER)
        return false;

    float const radius = std::max(bot->GetExactDist2d(durumu), 10.0f);
    float const angle = beam + DU_MAZE_LEAD;
    out.x = durumu->GetPositionX() + radius * std::cos(angle);
    out.y = durumu->GetPositionY() + radius * std::sin(angle);
    out.kind = HazardKind::DuMaze;
    return true;
}

// Light Spectrum: the eye's beam points at its holder.
bool OutOfBeams(Player* bot, Hazard& out)
{
    static uint32 const eyes[][2] = {{TOT_NPC_RED_EYE, TOT_SPELL_INFRARED_FOCUS},
                                     {TOT_NPC_BLUE_EYE, TOT_SPELL_BLUE_RAYS_FOCUS},
                                     {TOT_NPC_YELLOW_EYE, TOT_SPELL_BRIGHT_LIGHT_FOCUS}};
    for (auto const& eyeDef : eyes)
    {
        if (bot->HasAura(eyeDef[1]))
            continue;  // our own beam

        Player* holder = GroupMemberWithAura(bot, eyeDef[1], false);
        Creature* eye = holder ? bot->FindNearestCreature(eyeDef[0], 120.0f) : nullptr;
        if (!eye)
            continue;

        if (EscapeFromCone(eye->GetPositionX(), eye->GetPositionY(), eye->GetAngle(holder), DU_BEAM_HALF_ANGLE,
                           DU_BEAM_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x, out.y))
        {
            out.kind = HazardKind::DuBeam;
            return true;
        }
    }

    return false;
}

// Red / blue beam holder: stand past the nearest living fog of the beam's colour, so the beam lights it up.
bool FogSpot(Player* bot, Hazard& out)
{
    uint32 eyeEntry = 0;
    uint32 fogEntry = 0;
    if (bot->HasAura(TOT_SPELL_INFRARED_FOCUS))
        eyeEntry = TOT_NPC_RED_EYE, fogEntry = TOT_NPC_CRIMSON_FOG;
    else if (bot->HasAura(TOT_SPELL_BLUE_RAYS_FOCUS))
        eyeEntry = TOT_NPC_BLUE_EYE, fogEntry = TOT_NPC_AZURE_FOG;
    else
        return false;

    Creature* eye = bot->FindNearestCreature(eyeEntry, 120.0f);
    if (!eye)
        return false;

    std::list<Creature*> fogs;
    bot->GetCreatureListWithEntryInGrid(fogs, fogEntry, 120.0f);
    Creature* best = nullptr;
    for (Creature* fog : fogs)
        if (fog && fog->IsAlive() && (!best || bot->GetExactDist2d(fog) < bot->GetExactDist2d(best)))
            best = fog;

    if (!best)
        return false;

    float const dist = eye->GetExactDist2d(best);
    if (dist < 0.5f)
        return false;

    float const x = best->GetPositionX() + (best->GetPositionX() - eye->GetPositionX()) / dist * DU_FOG_BEYOND;
    float const y = best->GetPositionY() + (best->GetPositionY() - eye->GetPositionY()) / dist * DU_FOG_BEYOND;
    if (std::hypot(bot->GetPositionX() - x, bot->GetPositionY() - y) < 3.0f)
        return false;

    out.x = x;
    out.y = y;
    out.kind = HazardKind::DuFogSpot;
    return true;
}

bool DurumuHazard(Player* bot, Creature* durumu, Hazard& out)
{
    if (DurumuMazeHazard(bot, durumu, out))
        return true;

    // Force of Will: out of the Mind Eye's front while its target carries the aura
    if (Player* target = GroupMemberWithAura(bot, TOT_SPELL_FORCE_OF_WILL, true))
        if (Creature* mindEye = bot->FindNearestCreature(TOT_NPC_MIND_EYE, 120.0f))
            if (EscapeFromCone(mindEye->GetPositionX(), mindEye->GetPositionY(), mindEye->GetAngle(target),
                               DU_FORCE_HALF_ANGLE, DU_FORCE_LENGTH, 2.0f, bot->GetPositionX(),
                               bot->GetPositionY(), out.x, out.y))
            {
                out.kind = HazardKind::DuForce;
                return true;
            }

    if (OutOfBeams(bot, out) || FogSpot(bot, out))
        return true;

    // Lingering Gaze pools (area triggers owned by the Appraising Eye)
    std::list<Creature*> eyes;
    bot->GetCreatureListWithEntryInGrid(eyes, TOT_NPC_APPRAISING_EYE, 150.0f);
    eyes.push_back(durumu);
    for (Creature* eye : eyes)
    {
        if (!eye)
            continue;

        std::list<AreaTrigger*> pools;
        eye->GetAreaTriggerList(pools, TOT_SPELL_LINGERING_GAZE_AT);
        for (AreaTrigger* pool : pools)
            if (pool && SetAway(bot, pool->GetPositionX(), pool->GetPositionY(), DU_GAZE_POOL_RADIUS + 1.5f, out.x,
                                out.y))
            {
                out.kind = HazardKind::DuGround;
                return true;
            }
    }

    // a marked player drops its pool where it stands: keep clear of the others
    return bot->HasAura(TOT_SPELL_LINGERING_GAZE_MARK) && SpreadFrom(bot, DU_SPREAD, HazardKind::DuGround, out);
}

// --- Primordius ---
uint32 PositiveMutations(Player* player)
{
    static uint32 const positive[] = {136180, 136182, 136184, 136186};  // Keen Eyesight, Improved Synapses,
                                                                         // Thick Bones, Clear Mind
    uint32 count = 0;
    for (uint32 spellId : positive)
        count += StacksOf(player, spellId);

    return count;
}

bool WantsMutation(Player* player)
{
    return player && player->IsAlive() && !PlayerBotSpec::IsTank(player) &&
           !player->HasAura(TOT_SPELL_FULLY_MUTATED) && PositiveMutations(player) < 5;
}

// The usable Mutagenic Pool this bot should take: it wants a mutation and is among the closest such group members
// (a pool takes one player in 10-player, three in 25-player).
Creature* PoolForBot(Player* bot)
{
    if (!WantsMutation(bot))
        return nullptr;

    std::list<Creature*> stalkers;
    bot->GetCreatureListWithEntryInGrid(stalkers, TOT_NPC_PRIMORDIUS_AT_STALKER, PR_POOL_SEARCH);
    stalkers.sort([bot](Creature* a, Creature* b) { return bot->GetExactDist2d(a) < bot->GetExactDist2d(b); });
    for (Creature* stalker : stalkers)
    {
        if (!stalker || !stalker->GetAreaTrigger(TOT_SPELL_MUTAGENIC_POOL))
            continue;

        uint32 const uses = bot->GetMap()->Is25ManRaid() ? PR_POOL_USES_25 : PR_POOL_USES_10;
        float const mine = bot->GetExactDist2d(stalker);
        uint32 closer = 0;
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref && closer < uses; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (member && member != bot && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
                    WantsMutation(member) && member->GetExactDist2d(stalker) < mine)
                    ++closer;
            }

        if (closer < uses)
            return stalker;
    }

    return nullptr;
}

bool PrimordiusHazard(Player* bot, Creature* primordius, Hazard& out)
{
    if (Creature* pool = PoolForBot(bot))
        if (bot->GetExactDist2d(pool) > PR_POOL_REACH)
        {
            out.x = pool->GetPositionX();
            out.y = pool->GetPositionY();
            out.kind = HazardKind::PrPool;
            return true;
        }

    if ((PlayerBotSpec::IsRanged(bot) || PlayerBotSpec::IsHeal(bot)) &&
        (primordius->HasAura(TOT_SPELL_ACIDIC_SPINES) || primordius->HasAura(TOT_SPELL_ERUPTING_PUSTULES)))
        return SpreadFrom(bot, SpellRadius(TOT_SPELL_ACIDIC_SPINES_DMG, PR_SPREAD_FALLBACK) + 1.0f,
                          HazardKind::PrSpread, out);

    return false;
}

bool AnimusEngaged(Player* bot)
{
    static uint32 const entries[] = {TOT_NPC_DARK_ANIMUS, TOT_NPC_ANIMA_GOLEM, TOT_NPC_LARGE_ANIMA_GOLEM,
                                     TOT_NPC_MASSIVE_ANIMA_GOLEM};
    for (uint32 entry : entries)
        if (Creature* c = bot->FindNearestCreature(entry, 150.0f))
            if (c->IsAlive() && c->IsInCombat())
                return true;

    return false;
}

bool IronQonEngaged(Player* bot)
{
    Creature* qon = bot->FindNearestCreature(TOT_NPC_IRON_QON, 150.0f);
    return qon && qon->IsAlive() && qon->IsInCombat();
}

bool IronQonHazard(Player* bot, Hazard& out)
{
    // Dead Zone: out of Dam'ren's shielded sides
    if (Creature* damren = bot->FindNearestCreature(TOT_NPC_DAMREN, 100.0f))
    {
        static std::pair<uint32, float> const sides[] = {{TOT_SPELL_DEAD_ZONE_LEFT, float(M_PI) / 2.0f},
                                                         {TOT_SPELL_DEAD_ZONE_RIGHT, -float(M_PI) / 2.0f},
                                                         {TOT_SPELL_DEAD_ZONE_BACK, float(M_PI)},
                                                         {TOT_SPELL_DEAD_ZONE_FRONT, 0.0f}};
        for (auto const& side : sides)
            if (damren->IsAlive() && damren->GetAreaTrigger(side.first) &&
                EscapeFromCone(damren->GetPositionX(), damren->GetPositionY(), damren->GetOrientation() + side.second,
                               IQ_DEAD_ZONE_HALF_ANGLE, IQ_DEAD_ZONE_LENGTH, 1.5f, bot->GetPositionX(),
                               bot->GetPositionY(), out.x, out.y))
            {
                out.kind = HazardKind::IqDeadZone;
                return true;
            }
    }

    // Throw Spear waves (area triggers owned by the spear)
    std::list<Creature*> spears;
    bot->GetCreatureListWithEntryInGrid(spears, TOT_NPC_IRON_SPEAR, 120.0f);
    for (Creature* spear : spears)
    {
        if (!spear)
            continue;

        for (uint32 spellId : {TOT_SPELL_BURNING_CINDERS_AT, TOT_SPELL_STORM_CLOUD_AT, TOT_SPELL_FROZEN_BLOOD_AT})
        {
            std::list<AreaTrigger*> patches;
            spear->GetAreaTriggerList(patches, spellId);
            for (AreaTrigger* patch : patches)
                if (patch && SetAway(bot, patch->GetPositionX(), patch->GetPositionY(), IQ_SPEAR_GROUND_RADIUS + 1.5f,
                                     out.x, out.y))
                {
                    out.kind = HazardKind::IqGround;
                    return true;
                }
        }
    }

    return false;
}

bool ConsortsEngaged(Player* bot)
{
    for (uint32 entry : {TOT_NPC_LULIN, TOT_NPC_SUEN})
        if (Creature* c = bot->FindNearestCreature(entry, 150.0f))
            if (c->IsAlive() && c->IsInCombat())
                return true;

    return false;
}

bool ConsortsHazard(Player* bot, Hazard& out)
{
    if (Creature* suen = bot->FindNearestCreature(TOT_NPC_SUEN, 150.0f))
    {
        std::list<AreaTrigger*> patches;
        suen->GetAreaTriggerList(patches, TOT_SPELL_FLAMES_OF_PASSION_AT);
        for (AreaTrigger* patch : patches)
            if (patch && SetAway(bot, patch->GetPositionX(), patch->GetPositionY(), TC_PASSION_RADIUS + 1.5f, out.x,
                                 out.y))
            {
                out.kind = HazardKind::TcGround;
                return true;
            }
    }

    if (AwayFromAny(bot, TOT_NPC_MOON_LOTUS_WAVE, TC_LOTUS_WAVE_AVOID, HazardKind::TcGround, out))
        return true;

    std::list<Creature*> lotuses;
    bot->GetCreatureListWithEntryInGrid(lotuses, TOT_NPC_MOON_LOTUS, 40.0f);
    for (Creature* lotus : lotuses)
        if (lotus && lotus->IsAlive() && lotus->HasAura(TOT_SPELL_MOON_LOTUS_BLOOM_AURA) &&
            SetAway(bot, lotus->GetPositionX(), lotus->GetPositionY(), TC_LOTUS_BLOOM_AVOID, out.x, out.y))
        {
            out.kind = HazardKind::TcGround;
            return true;
        }

    return false;
}

bool LeiShenHazard(Player* bot, Creature* leiShen, Hazard& out)
{
    // Decapitate: the marked tank gets far away so the hit is cut by 75%
    if (bot->HasAura(TOT_SPELL_DECAPITATE_MARK) || bot->HasAura(TOT_SPELL_DECAPITATE))
        if (SetAway(bot, leiShen->GetPositionX(), leiShen->GetPositionY(), LS_DECAPITATE_RUN, out.x, out.y))
        {
            out.kind = HazardKind::LsDecapitate;
            return true;
        }

    if (!PlayerBotSpec::IsTank(bot) &&
        (CurrentCast(leiShen, TOT_SPELL_LIGHTNING_WHIP_SELECTOR) || CurrentCast(leiShen, TOT_SPELL_LIGHTNING_WHIP)) &&
        EscapeFromCone(leiShen->GetPositionX(), leiShen->GetPositionY(), leiShen->GetOrientation(), LS_WHIP_HALF_ANGLE,
                       LS_WHIP_LENGTH, 2.0f, bot->GetPositionX(), bot->GetPositionY(), out.x, out.y))
    {
        out.kind = HazardKind::LsWhip;
        return true;
    }

    std::list<AreaTrigger*> patches;
    leiShen->GetAreaTriggerList(patches, TOT_SPELL_CRASHING_THUNDER_AT);
    for (AreaTrigger* patch : patches)
        if (patch &&
            SetAway(bot, patch->GetPositionX(), patch->GetPositionY(), LS_THUNDER_RADIUS + 1.5f, out.x, out.y))
        {
            out.kind = HazardKind::LsGround;
            return true;
        }

    return false;
}

bool HasSwapDebuff(Unit* unit)
{
    return unit && (unit->HasAura(TOT_SPELL_DECAPITATE) || unit->HasAura(TOT_SPELL_DECAPITATE_MARK) ||
                    unit->HasAura(TOT_SPELL_FUSION_SLASH));
}

uint8 StacksOf(Unit* unit, uint32 spellId)
{
    Aura* aura = unit ? unit->GetAura(spellId) : nullptr;
    return aura ? aura->GetStackAmount() : 0;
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

    if (Creature* horridon = FindHorridon(bot))
        return HorridonHazard(bot, horridon, out);

    if (CouncilEngaged(bot))
        return CouncilHazard(bot, out);

    if (Creature* tortos = FindTortos(bot))
        return TortosHazard(bot, tortos, out);

    if (MegaeraEngaged(bot))
        return MegaeraHazard(bot, out);

    if (Creature* durumu = FindDurumu(bot))
        return DurumuHazard(bot, durumu, out);

    if (Creature* primordius = FindPrimordius(bot))
        return PrimordiusHazard(bot, primordius, out);

    if (IronQonEngaged(bot))
        return IronQonHazard(bot, out);

    if (ConsortsEngaged(bot))
        return ConsortsHazard(bot, out);

    if (Creature* leiShen = FindLeiShen(bot))
        return LeiShenHazard(bot, leiShen, out);

    if (AnimusEngaged(bot))
        return AwayFromAny(bot, TOT_NPC_CRIMSON_WAKE,
                           bot->HasAura(TOT_SPELL_CRIMSON_WAKE_FIXATE) ? DA_WAKE_KITE : DA_WAKE_AVOID,
                           HazardKind::DaWake, out);

    if (FindJikun(bot))
        return AwayFromAny(bot, TOT_NPC_POOL_OF_FEED,
                           SpellRadius(TOT_SPELL_FEED_POOL_DMG, JK_POOL_FALLBACK_RADIUS) + 1.5f, HazardKind::JkPool, out);

    return false;
}

Creature* FindHorridon(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* horridon = bot->FindNearestCreature(TOT_NPC_HORRIDON, 200.0f);
    return horridon && horridon->IsAlive() && horridon->IsInCombat() ? horridon : nullptr;
}

bool HorridonShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindHorridon(bot));
    return holder && StacksOf(holder, TOT_SPELL_TRIPLE_PUNCTURE) >= HD_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_TRIPLE_PUNCTURE) == 0;
}

bool HorridonBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindHorridon(bot)) && !HorridonShouldTaunt(bot);
}

Creature* FindTortos(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* tortos = bot->FindNearestCreature(TOT_NPC_TORTOS, 150.0f);
    return tortos && tortos->IsAlive() && tortos->IsInCombat() ? tortos : nullptr;
}

Creature* TortosShellForBot(Player* bot)
{
    if (!bot || !bot->IsAlive() || !PlayerBotSpec::IsDps(bot) || PlayerBotSpec::IsRanged(bot) || !FindTortos(bot))
        return nullptr;

    Creature* shell = nullptr;
    std::list<Creature*> turtles;
    bot->GetCreatureListWithEntryInGrid(turtles, TOT_NPC_WHIRL_TURTLE, 60.0f);
    for (Creature* t : turtles)
        if (t && t->IsAlive() && t->HasAura(TOT_SPELL_SHELL_BLOCK) &&
            (!shell || bot->GetExactDist2d(t) < bot->GetExactDist2d(shell)))
            shell = t;

    if (!shell)
        return nullptr;

    // only the melee DPS closest to this shell goes (ties: lower guid)
    float const mine = bot->GetExactDist2d(shell);
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
                member->GetMapId() != bot->GetMapId() || !PlayerBotSpec::IsDps(member) ||
                PlayerBotSpec::IsRanged(member))
                continue;

            float const theirs = member->GetExactDist2d(shell);
            if (theirs < mine || (theirs == mine && member->GetGUID() < bot->GetGUID()))
                return nullptr;
        }

    return shell;
}

Creature* FindJikun(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* jikun = bot->FindNearestCreature(TOT_NPC_JIKUN, 150.0f);
    return jikun && jikun->IsAlive() && jikun->IsInCombat() ? jikun : nullptr;
}

bool JikunShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindJikun(bot));
    return holder && StacksOf(holder, TOT_SPELL_TALON_RAKE) >= JK_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_TALON_RAKE) == 0;
}

bool JikunBlockTaunt(Player* bot) { return OtherTankOn(bot, FindJikun(bot)) && !JikunShouldTaunt(bot); }

Creature* FindDurumu(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* durumu = bot->FindNearestCreature(TOT_NPC_DURUMU, 150.0f);
    return durumu && durumu->IsAlive() && durumu->IsInCombat() ? durumu : nullptr;
}

bool DurumuShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindDurumu(bot));
    return holder && StacksOf(holder, TOT_SPELL_SERIOUS_WOUND) >= DU_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_SERIOUS_WOUND) == 0;
}

bool DurumuBlockTaunt(Player* bot) { return OtherTankOn(bot, FindDurumu(bot)) && !DurumuShouldTaunt(bot); }

Creature* FindPrimordius(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* primordius = bot->FindNearestCreature(TOT_NPC_PRIMORDIUS, 150.0f);
    return primordius && primordius->IsAlive() && primordius->IsInCombat() ? primordius : nullptr;
}

bool PrimordiusShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindPrimordius(bot));
    return holder && StacksOf(holder, TOT_SPELL_MALFORMED_BLOOD) >= PR_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_MALFORMED_BLOOD) == 0;
}

bool PrimordiusBlockTaunt(Player* bot)
{
    return OtherTankOn(bot, FindPrimordius(bot)) && !PrimordiusShouldTaunt(bot);
}

Creature* FindMassiveGolem(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* golem = bot->FindNearestCreature(TOT_NPC_MASSIVE_ANIMA_GOLEM, 150.0f);
    return golem && golem->IsAlive() && golem->IsInCombat() ? golem : nullptr;
}

bool MassiveGolemShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindMassiveGolem(bot));
    return holder && StacksOf(holder, TOT_SPELL_EXPLOSIVE_SLAM) >= DA_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_EXPLOSIVE_SLAM) == 0;
}

bool MassiveGolemBlockTaunt(Player* bot)
{
    if (!OtherTankOn(bot, FindMassiveGolem(bot)))
        return false;

    // only while this tank's target is the Massive golem (it may taunt Dark Animus or the other golems)
    Unit* target = bot->GetSelectedUnit();
    return target && target->GetEntry() == TOT_NPC_MASSIVE_ANIMA_GOLEM && !MassiveGolemShouldTaunt(bot);
}

bool AnimusJoltCasting(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return false;

    Creature* animus = bot->FindNearestCreature(TOT_NPC_DARK_ANIMUS, 150.0f);
    return animus && animus->IsAlive() && CurrentCast(animus, TOT_SPELL_INTERRUPTING_JOLT);
}

Creature* FindActiveQuilen(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    for (uint32 entry : {TOT_NPC_ROSHAK, TOT_NPC_QUETZAL, TOT_NPC_DAMREN})
        if (Creature* quilen = bot->FindNearestCreature(entry, 150.0f))
            if (quilen->IsAlive() && quilen->IsInCombat() && bot->IsValidAttackTarget(quilen))
                return quilen;

    return nullptr;
}

bool QuilenShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindActiveQuilen(bot));
    return holder && StacksOf(holder, TOT_SPELL_IMPALE) >= IQ_SWAP_STACKS && StacksOf(bot, TOT_SPELL_IMPALE) == 0;
}

bool QuilenBlockTaunt(Player* bot)
{
    Creature* quilen = FindActiveQuilen(bot);
    if (!OtherTankOn(bot, quilen))
        return false;

    Unit* target = bot->GetSelectedUnit();
    return target && target == quilen && !QuilenShouldTaunt(bot);
}

Creature* FindSuen(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* suen = bot->FindNearestCreature(TOT_NPC_SUEN, 150.0f);
    return suen && suen->IsAlive() && suen->IsInCombat() && bot->IsValidAttackTarget(suen) ? suen : nullptr;
}

bool SuenShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindSuen(bot));
    return holder && StacksOf(holder, TOT_SPELL_FAN_OF_FLAMES) >= TC_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_FAN_OF_FLAMES) == 0;
}

bool SuenBlockTaunt(Player* bot)
{
    if (!OtherTankOn(bot, FindSuen(bot)))
        return false;

    // only while this tank's target is Suen (it may taunt Lu'lin)
    Unit* target = bot->GetSelectedUnit();
    return target && target->GetEntry() == TOT_NPC_SUEN && !SuenShouldTaunt(bot);
}

Creature* FindLeiShen(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* leiShen = bot->FindNearestCreature(TOT_NPC_LEI_SHEN, 150.0f);
    return leiShen && leiShen->IsAlive() && leiShen->IsInCombat() ? leiShen : nullptr;
}

bool LeiShenShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindLeiShen(bot));
    return holder && HasSwapDebuff(holder) && !HasSwapDebuff(bot);
}

bool LeiShenBlockTaunt(Player* bot) { return OtherTankOn(bot, FindLeiShen(bot)) && !LeiShenShouldTaunt(bot); }

Creature* FindMalakk(Player* bot)
{
    if (!bot || bot->GetMapId() != TOT_MAP_ID)
        return nullptr;

    Creature* malakk = bot->FindNearestCreature(TOT_NPC_MALAKK, 150.0f);
    return malakk && malakk->IsAlive() && malakk->IsInCombat() ? malakk : nullptr;
}

bool MalakkShouldTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindMalakk(bot));
    return holder && StacksOf(holder, TOT_SPELL_FRIGID_ASSAULT_STACK) >= CE_SWAP_STACKS &&
           StacksOf(bot, TOT_SPELL_FRIGID_ASSAULT_STACK) == 0;
}

bool MalakkBlockTaunt(Player* bot)
{
    Player* holder = OtherTankOn(bot, FindMalakk(bot));
    if (!holder)
        return false;

    // only block taunts while this tank's current target is Malakk (it may taunt the other councillors)
    Unit* target = bot->GetSelectedUnit();
    return target && target->GetEntry() == TOT_NPC_MALAKK && !MalakkShouldTaunt(bot);
}

GameObject* HorridonOrbForBot(Player* bot)
{
    if (!bot || !bot->IsAlive() || !PlayerBotSpec::IsDps(bot) || !FindHorridon(bot))
        return nullptr;

    static uint32 const orbs[] = {TOT_GO_ORB_OF_CONTROL_FARRAKI, TOT_GO_ORB_OF_CONTROL_GURUBASHI,
                                  TOT_GO_ORB_OF_CONTROL_DRAKKARI, TOT_GO_ORB_OF_CONTROL_AMANI};
    GameObject* orb = nullptr;
    for (uint32 entry : orbs)
        if (GameObject* go = bot->FindNearestGameObject(entry, 120.0f))
            if (go->isSpawned() && (!orb || bot->GetExactDist2d(go) < bot->GetExactDist2d(orb)))
                orb = go;

    if (!orb)
        return nullptr;

    // only the DPS closest to the orb goes (ties: lower guid)
    float const mine = bot->GetExactDist2d(orb);
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
                member->GetMapId() != bot->GetMapId() || !PlayerBotSpec::IsDps(member))
                continue;

            float const theirs = member->GetExactDist2d(orb);
            if (theirs < mine || (theirs == mine && member->GetGUID() < bot->GetGUID()))
                return nullptr;
        }

    return orb;
}

ObjectGuid ComputeFocusTarget(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->GetMapId() != TOT_MAP_ID || !PlayerBotSpec::IsDps(bot))
        return ObjectGuid::Empty;

    if (CouncilEngaged(bot))
        return CouncilFocus(bot);

    if (MegaeraEngaged(bot))
        return MegaeraFocus(bot);

    if (AnimusEngaged(bot))
    {
        // the smallest woken golem first (dormant ones are immune), nearest within each size; then Dark Animus
        static uint32 const order[] = {TOT_NPC_ANIMA_GOLEM, TOT_NPC_LARGE_ANIMA_GOLEM, TOT_NPC_MASSIVE_ANIMA_GOLEM};
        for (uint32 entry : order)
        {
            std::list<Creature*> golems;
            bot->GetCreatureListWithEntryInGrid(golems, entry, 80.0f);
            Creature* best = nullptr;
            for (Creature* golem : golems)
                if (golem && golem->IsAlive() && golem->IsInCombat() && bot->IsValidAttackTarget(golem) &&
                    (!best || bot->GetExactDist2d(golem) < bot->GetExactDist2d(best)))
                    best = golem;

            if (best)
                return best->GetGUID();
        }

        return ObjectGuid::Empty;
    }

    if (FindPrimordius(bot))
    {
        // Living Fluids before they reach him (a volatile one turns unselectable when "killed")
        std::list<Creature*> fluids;
        bot->GetCreatureListWithEntryInGrid(fluids, TOT_NPC_LIVING_FLUID, 60.0f);
        Creature* best = nullptr;
        for (Creature* fluid : fluids)
            if (fluid && fluid->IsAlive() && bot->IsValidAttackTarget(fluid) &&
                (!best || bot->GetExactDist2d(fluid) < bot->GetExactDist2d(best)))
                best = fluid;

        return best ? best->GetGUID() : ObjectGuid::Empty;
    }

    if (FindDurumu(bot))
    {
        // revealed fogs first (an unrevealed fog is not attackable)
        Creature* best = nullptr;
        for (uint32 entry : {TOT_NPC_CRIMSON_FOG, TOT_NPC_AZURE_FOG})
        {
            std::list<Creature*> fogs;
            bot->GetCreatureListWithEntryInGrid(fogs, entry, 120.0f);
            for (Creature* fog : fogs)
                if (fog && fog->IsAlive() && fog->IsVisible() && bot->IsValidAttackTarget(fog) &&
                    (!best || bot->GetExactDist2d(fog) < bot->GetExactDist2d(best)))
                    best = fog;
        }

        return best ? best->GetGUID() : ObjectGuid::Empty;
    }

    if (FindJikun(bot))
    {
        if (Creature* juvenile = bot->FindNearestCreature(TOT_NPC_JIKUN_JUVENILE, 40.0f))
            if (bot->IsValidAttackTarget(juvenile) && std::fabs(juvenile->GetPositionZ() - bot->GetPositionZ()) < 8.0f)
                return juvenile->GetGUID();

        return ObjectGuid::Empty;
    }

    if (!FindHorridon(bot))
        return ObjectGuid::Empty;

    // Horridon: the Dinomancer, then the dangerous adds, nearest first within each kind
    static uint32 const priority[] = {TOT_NPC_DINOMANCER,     TOT_NPC_LIGHTNING_NOVA_TOTEM, TOT_NPC_VENOMOUS_EFFUSION,
                                      TOT_NPC_VENOM_PRIEST,   TOT_NPC_WASTEWALKER,          TOT_NPC_FROZEN_WARLORD,
                                      TOT_NPC_BEAST_SHAMAN};
    for (uint32 entry : priority)
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, entry, 80.0f);
        Creature* best = nullptr;
        for (Creature* c : found)
            if (c && c->IsAlive() && bot->IsValidAttackTarget(c) &&
                (!best || bot->GetExactDist2d(c) < bot->GetExactDist2d(best)))
                best = c;

        if (best)
            return best->GetGUID();
    }

    return ObjectGuid::Empty;
}
}  // namespace MopTot
