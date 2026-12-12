/*
 * mod-dungeon-clear — DungeonClearModule.cpp
 *
 * MASTER SWITCH: everything below is gated on `DungeonClear.Enable` (conf,
 * default 1), latched once on the first world tick — see DcModuleEnable.h. With
 * it off the module is compiled in but completely inert: the registrar returns
 * before appending a single context, so NO strategy, action, trigger or value
 * ever reaches a bot's engine, and every hook in this file returns immediately.
 *
 * Drop-in glue against STOCK mod-playerbots. Two scripts:
 *
 *  1. WorldScript — on the first world-update tick (guaranteed after
 *     playerbots' OnBeforeWorldInitialized -> PlayerbotAIConfig::Initialize ->
 *     AiObjectContext::BuildAllSharedContexts has built every shared context),
 *     append the four DungeonClear contexts into the engine's shared
 *     registries. Doing it on the first tick (not in our own
 *     OnBeforeWorldInitialized) sidesteps any module hook-ordering race.
 *
 *     CRITICAL: playerbots does NOT use one global registry. Each bot is built
 *     by AiFactory from a PER-CLASS context (WarriorAiObjectContext, …), and
 *     each of those declares its OWN shared static lists. The base
 *     AiObjectContext lists are only the fallback for class 0 (no real bot).
 *     So we must append into all ten class registries — appending into the
 *     base alone reaches no bot (that was the "dc on: unknown action" bug).
 *     The per-class lists are PUBLIC statics, so we touch them directly; only
 *     the base lists are private, reached via AiObjectContextAccess.h.
 *
 *  2. PlayerScript — on login, apply the single "dungeon clear" strategy to a
 *     bot's non-combat engine. It bundles the party-chat keyword listener
 *     (`dc on`, …), the driving advance/engage/stall ladder, and the
 *     follow-tank trigger. Resident on ALL bots but inert unless that bot's own
 *     "dungeon clear enabled" flag is set — every driving trigger and the
 *     multiplier gate on the flag, and follow-tank no-ops on the tank itself.
 *     Keeping it on every bot (mirroring the AiFactory add stock playerbots
 *     used to carry) is what lets non-tank party bots redirect their follow
 *     target to the tank while a tank has DC enabled, and revert to the player
 *     when it's off — driven purely by the tank's flag (see
 *     DungeonClearPartyTankValue / DungeonClearFollowTankTrigger).
 *
 *     This login hook is a zero-config convenience for bots present at login.
 *     The reliable universal path — and the ONLY one that reaches a self-bot
 *     created mid-session via `.playerbots bot self`, OR survives a
 *     ResetStrategies() (master/group change, talent change, instance entry) —
 *     is having the strategy in the playerbots default strategy set. The
 *     registrar above now injects "+dungeon clear" into that set in code (the
 *     four sPlayerbotAIConfig strategy strings), so no manual
 *     `Playerbots.NonCombatStrategies = "+dungeon clear"` conf line is needed.
 *     The `.dc` slash command (DungeonClearCommand.cpp) needs neither, since it
 *     dispatches the action directly.
 *
 * PANDARIA PORT (LoA-Pandaria-Playerbots, 5.4.8):
 *  - This playerbots fork builds its context lists per bot, so the four
 *    DungeonClear contexts are added through AiObjectContextExtensions
 *    (registered once, here, at startup) instead of the AzerothCore shared
 *    static per-class lists.
 *  - Hooks map onto this core's PlayerScript / UnitScript / WorldScript.
 *    Enter-combat, before-teleport and just-died have no core hook here, so
 *    they are detected on the player's own update tick.
 *  - The AzerothCore-only test harness, lab, queue fills and the classic
 *    dungeon core-script workarounds (Zul'Farrak, Stratholme, BRD, Sunken
 *    Temple) are not part of this port.
 */

#include "DcPandariaCompat.h"

#include "Config.h"
#include "Creature.h"
#include <boost/filesystem.hpp>
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"

#include "Playerbots.h"
#include "PlayerbotAI.h"
#include "AiObjectContextExtensions.h"

#include "DcModuleEnable.h"
#include "DcStrategyGate.h"

#include "Util/DcSpectator.h"
#include "Ai/Dungeon/DungeonClear/Settings/DcSettings.h"
#include "Ai/Dungeon/DungeonClear/DungeonClearActionContext.h"
#include "Ai/Dungeon/DungeonClear/DungeonClearStrategyContext.h"
#include "Ai/Dungeon/DungeonClear/DungeonClearTriggerContext.h"
#include "Ai/Dungeon/DungeonClear/DungeonClearValueContext.h"
#include "Ai/Dungeon/DungeonClear/Util/DcCombatPurge.h"
#include "Ai/Dungeon/DungeonClear/Util/DcFirstContact.h"
#include "Ai/Dungeon/DungeonClear/Util/DcFollowerLifecycle.h"
#include "Ai/Dungeon/DungeonClear/Util/DcKillLedger.h"
#include "Ai/Dungeon/DungeonClear/Data/BossSpawnIndex.h"
#include "Ai/Dungeon/DungeonClear/Util/DcLeaderSignal.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPathWorker.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPullBrake.h"
#include "Ai/Dungeon/DungeonClear/Util/DcStatusPublisher.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/BlackrockDepthsLyceum.h"

#include <unordered_set>

namespace
{
    // Completed-but-uncollected async path results older than this are swept
    // from DcPathWorker's mailbox (orphaned by a logout / dc-off mid-build).
    constexpr uint32 DC_ASYNC_PATH_RESULT_TTL_MS = 30 * 1000;

    // How often the dungeon-gate sweep re-asserts "DC strategies installed iff
    // in a dungeon" across all bots (restores them after a ResetStrategies()).
    constexpr uint32 DC_STRATEGY_GATE_SWEEP_MS = 3 * 1000;

    // Players seen in combat on their previous update: the 0->1 edge stands in
    // for AzerothCore's OnPlayerEnterCombat hook. Touched from map threads, so
    // guarded.
    std::mutex g_combatMutex;
    std::unordered_set<ObjectGuid> g_inCombat;

    bool NoteCombatEdge(Player* player)
    {
        bool const now = player->IsInCombat();
        std::lock_guard<std::mutex> lock(g_combatMutex);
        if (!now)
        {
            g_inCombat.erase(player->GetGUID());
            return false;
        }
        return g_inCombat.insert(player->GetGUID()).second;
    }

    Unit* FirstEnemy(Player* player)
    {
        if (Unit* victim = player->GetVictim())
            return victim;
        for (Unit* attacker : player->getAttackers())
            return attacker;
        return nullptr;
    }
}

// Spectator AI-mover window, opening half. Playerbots drives every bot's AI
// from PlayerScript::OnAfterUpdate, and many bot actions go through packet
// handlers that drop when the session's mover isn't the player (spectate makes
// the mover the camera dummy). Bracket playerbots' hook with a swap of the
// mover back to the player. Scripts run in registration order: this one is
// registered at load (mod_dungeon_clear loads before mod_playerbots), the End
// script on the first world tick, after every load-time script.
class DungeonClearSpectatorMoverBeginScript : public PlayerScript
{
public:
    DungeonClearSpectatorMoverBeginScript() : PlayerScript("DungeonClearSpectatorMoverBeginScript") {}

    void OnAfterUpdate(Player* player, uint32 /*diff*/) override
    {
        if (!DcModule::IsEnabled())
            return;
        DcSpectator::BeginBotAiMoverWindow(player);
    }
};

class DungeonClearSpectatorMoverEndScript : public PlayerScript
{
public:
    DungeonClearSpectatorMoverEndScript() : PlayerScript("DungeonClearSpectatorMoverEndScript") {}

    void OnAfterUpdate(Player* player, uint32 diff) override
    {
        DcSpectator::EndBotAiMoverWindow(player);
        DcSpectator::Tick(player, diff);
    }
};

class DungeonClearWorldScript : public WorldScript
{
public:
    DungeonClearWorldScript() : WorldScript("DungeonClearWorldScript") {}

    void OnUpdate(uint32 diff) override
    {
        if (!_registered)
        {
            _registered = true;
            // Master switch, latched on the first world tick (config loaded,
            // no bot yet). See DcModuleEnable.h.
            DcModule::LatchFromConf();
            if (DcModule::IsEnabled())
            {
                uint32 const startMs = getMSTime();
                BossSpawnIndex::Warm();
                LOG_INFO("module", "mod-dungeon-clear: dungeon boss index built in {} ms", GetMSTimeDiffToNow(startMs));
                new DungeonClearSpectatorMoverEndScript();
                LOG_INFO("module", "mod-dungeon-clear: enabled; DungeonClear contexts are added to every bot.");
            }
        }

        // The Lyceum's room hold: ticked ahead of the gate so it can hand back
        // what it holds when the module goes off.
        DcLyceum::Tick(diff, DcModule::IsEnabled());

        if (!DcModule::IsEnabled())
            return;

        DcFollowerLifecycle::ReapOrphanedFollows();
        DcFollowerLifecycle::ReapStrandedPassives();
        DcPathWorker::Instance().Sweep(DC_ASYNC_PATH_RESULT_TTL_MS);
        DcStatusPublisher::TickStatusPushes(diff);
        DcCombatPurge::Tick(diff);

        _gateSweepAccumMs += diff;
        if (_gateSweepAccumMs >= DC_STRATEGY_GATE_SWEEP_MS)
        {
            _gateSweepAccumMs = 0;
            DcStrategyGate::ReconcileAllBots();
        }
    }

    void OnShutdown() override
    {
        DcPathWorker::Instance().Stop();
    }

    // Load mod_dungeon_clear.conf from next to worldserver.conf, else from the
    // working folder. A missing file is fine: every key has a default.
    void OnConfigLoad(bool reloaded) override
    {
        if (reloaded)
            return;

        namespace fs = boost::filesystem;
        fs::path const mainConf(sConfigMgr->GetFilename());
        std::vector<fs::path> const candidates = {
            mainConf.parent_path() / "mod_dungeon_clear.conf",
            fs::absolute("mod_dungeon_clear.conf"),
        };
        for (fs::path const& file : candidates)
        {
            boost::system::error_code ec;
            if (!fs::exists(file, ec))
                continue;
            std::string err;
            if (sConfigMgr->LoadAdditionalFile(file.generic_string(), true, err))
                LOG_INFO("module", "mod-dungeon-clear: loaded {}", file.generic_string());
            else
                LOG_ERROR("module", "mod-dungeon-clear: could not load {}: {}", file.generic_string(), err);
            return;
        }
        LOG_INFO("module", "mod-dungeon-clear: no mod_dungeon_clear.conf found, using defaults "
                           "(copy mod_dungeon_clear.conf.dist next to worldserver.conf to change them).");
    }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        DcSettings::InvalidateConfCache();
        DcModule::WarnIfConfDiffersFromLatch();
    }

private:
    bool _registered = false;
    uint32 _gateSweepAccumMs = 0;
};

// Dungeon-gate drivers (login / map change), the spectator safety nets, and
// the enter-combat edge, all on the player's own hooks.
class DungeonClearPlayerScript : public PlayerScript
{
public:
    DungeonClearPlayerScript() : PlayerScript("DungeonClearPlayerScript") {}

    void OnLogin(Player* player) override
    {
        DcStrategyGate::Reconcile(player);
        DcStrategyGate::ApplyEntryDefaults(player);
    }

    void OnMapChanged(Player* player) override
    {
        DcStrategyGate::Reconcile(player);
        DcStrategyGate::ApplyEntryDefaults(player);
    }

    void OnBeforeUpdate(Player* player, uint32 /*diff*/) override
    {
        if (!DcModule::IsEnabled() || !player)
            return;

        // Spectator teardown: a teleport or a dead body ends the camera (the
        // core has no before-teleport / just-died hook here).
        if (DcSpectator::IsActive(player) && (player->IsBeingTeleported() || !player->IsAlive()))
            DcSpectator::Stop(player);

        // Pull brake + threat-lead clock + first contact, on the 0->1 edge.
        if (NoteCombatEdge(player))
        {
            DcPullBrake::OnEnterCombat(player);
            DcLeaderSignal::NoteLeaderEnterCombat(player);
            DcFirstContact::OnEnterCombat(player, FirstEnemy(player));
        }
    }

    // Feeds the kill ledger (bots are players here, so their kills count).
    void OnCreatureKill(Player* /*killer*/, Creature* killed) override
    {
        if (DcModule::IsEnabled())
            DcKillLedger::Record(killed);
    }

    void OnLogout(Player* player) override
    {
        if (!DcModule::IsEnabled() || !player)
            return;
        DcSpectator::Stop(player);
        DcSpectator::NotifyWatchedLoggingOut(player);
        std::lock_guard<std::mutex> lock(g_combatMutex);
        g_inCombat.erase(player->GetGUID());
    }
};

// Spectator death guard (a lethal blow tears the possession down before the
// core's charm cleanup can choke on it) and the DC leader's first-hit stamp.
class DungeonClearDamageScript : public UnitScript
{
public:
    DungeonClearDamageScript() : UnitScript("DungeonClearDamageScript", true) {}

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
    {
        if (!DcModule::IsEnabled() || !victim)
            return;

        if (Player* player = victim->ToPlayer())
        {
            if (damage >= victim->GetHealth() && DcSpectator::IsActive(player))
                DcSpectator::Stop(player);
            return;
        }

        if (damage && attacker)
            if (Player* player = attacker->ToPlayer())
                DcLeaderSignal::NoteLeaderHit(player);
    }
};

void AddSC_dungeon_clear_module()
{
    // Every AiObjectContext built from now on gets the four DungeonClear
    // contexts. The strategies themselves are only installed on bots inside a
    // dungeon (DcStrategyGate), and only while the module is enabled.
    AiObjectContextExtensions::Register(
        [](NamedObjectContextList<Strategy>& strategies, NamedObjectContextList<Action>& actions,
           NamedObjectContextList<Trigger>& triggers, NamedObjectContextList<UntypedValue>& values)
        {
            strategies.Add(new DungeonClearStrategyContext());
            actions.Add(new DungeonClearActionContext());
            triggers.Add(new DungeonClearTriggerContext());
            values.Add(new DungeonClearValueContext());
        });

    new DungeonClearWorldScript();
    new DungeonClearPlayerScript();
    new DungeonClearSpectatorMoverBeginScript();
    new DungeonClearDamageScript();
}
