/*
 * mod-dungeon-clear — DungeonClearCommand.cpp
 *
 * Slash command `.dc on|off|skip|status|bosses`. A convenience entry point that
 * works with zero config (unlike the chat keywords, which need the
 * "dungeon clear" strategy applied — see DungeonClearModule.cpp).
 *
 * Each subcommand dispatches the matching DungeonClear action ("dc on", …) to
 * the issuing player's tank bot(s) via PlayerbotAI::DoSpecificAction. The
 * actions already self-authorize (owner must be a real player in the bot's
 * group) and self-gate (e.g. `dc on` is tank-only), so we carry the issuing
 * player as the Event owner and let the existing action logic decide.
 */

#include "DcPandariaCompat.h"
#include "ScriptMgr.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Group.h"
#include "InstanceSaveMgr.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <unordered_map>
#include <vector>

#include "PlayerbotAIConfig.h"

#include "DcModuleEnable.h"
#include "DungeonClearDispatch.h"
#include "TestRun/DcTestDungeonRegistry.h"
#include "Util/DcPlayerbotsConfig.h"
#include "Util/DcSpectator.h"
#include "Util/DcWatchHop.h"
#include "Ai/Dungeon/DungeonClear/Settings/DcSettings.h"
#include "Ai/Dungeon/DungeonClear/Settings/DcSettingsRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearUtil.h"

using namespace Trinity::ChatCommands;

// Pandaria port: the 5.4.8 core's command table takes plain
// bool(ChatHandler*, char const*) handlers and RBAC permissions. AzerothCore's
// typed handlers (Optional<std::string>, Tail, std::string) are kept and
// wrapped by dc_cmd::Wrap, which parses the argument string the same way.
namespace dc_cmd
{
    // AzerothCore's Tail: everything left on the line.
    struct Tail : std::string_view
    {
        Tail() = default;
        explicit Tail(std::string_view s) : std::string_view(s) {}
        explicit operator std::string() const { return std::string(data(), size()); }
    };

    inline std::string_view TrimLeft(std::string_view s)
    {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
            s.remove_prefix(1);
        return s;
    }

    inline std::string NextToken(std::string_view& rest)
    {
        rest = TrimLeft(rest);
        size_t end = rest.find_first_of(" \t");
        std::string tok(rest.substr(0, end));
        rest = end == std::string_view::npos ? std::string_view() : rest.substr(end);
        return tok;
    }

    template <class T> struct ArgParser;
    template <> struct ArgParser<Tail>
    {
        static bool Parse(std::string_view& rest, Tail& out)
        {
            rest = TrimLeft(rest);
            while (!rest.empty() && (rest.back() == ' ' || rest.back() == '\t'))
                rest.remove_suffix(1);
            out = Tail(rest);
            rest = {};
            return true;
        }
    };
    template <> struct ArgParser<std::string>
    {
        static bool Parse(std::string_view& rest, std::string& out)
        {
            out = NextToken(rest);
            return !out.empty();
        }
    };
    template <> struct ArgParser<Optional<std::string>>
    {
        static bool Parse(std::string_view& rest, Optional<std::string>& out)
        {
            std::string tok = NextToken(rest);
            if (tok.empty())
                out.reset();
            else
                out = tok;
            return true;
        }
    };

    template <auto Fn> struct Wrapper;
    template <bool (*Fn)(ChatHandler*)> struct Wrapper<Fn>
    {
        static bool Call(ChatHandler* h, char const*) { return Fn(h); }
    };
    template <class A, bool (*Fn)(ChatHandler*, A)> struct Wrapper<Fn>
    {
        static bool Call(ChatHandler* h, char const* args)
        {
            std::string_view rest(args ? args : "");
            std::decay_t<A> a{};
            if (!ArgParser<std::decay_t<A>>::Parse(rest, a))
                return false;
            return Fn(h, a);
        }
    };

    template <auto Fn>
    inline bool Wrap(ChatHandler* h, char const* args) { return Wrapper<Fn>::Call(h, args); }

    // Player-level commands reuse the playerbots `.bot` permission (linked to
    // the Player Commands role); GM tooling uses the GM-only pmon permission,
    // as the playerbots module does for its own GM commands.
    static rbac::RBACPermissions const PERM_PLAYER = static_cast<rbac::RBACPermissions>(1346);
    static rbac::RBACPermissions const PERM_GM = rbac::RBAC_PERM_COMMAND_PMON;
}
using dc_cmd::Tail;

namespace
{
    // Master switch, checked at the top of every `.dc` subcommand. With the
    // module disabled nothing is registered with mod-playerbots, so a dispatch
    // would silently do nothing at all — say why instead of leaving the operator
    // to guess. Returns true when the command must stop here.
    // See DcModuleEnable.h.
    bool DcDisabledNotice(ChatHandler* handler)
    {
        if (DcModule::IsEnabled())
            return false;

        dc_compat::SysMsg(handler, 
            "mod-dungeon-clear is disabled on this server (DungeonClear.Enable = 0 "
            "in mod_dungeon_clear.conf). Set it to 1 and restart the worldserver.");
        return true;
    }

    bool RunDcCommand(ChatHandler* handler, std::string const& action, std::string const& param = "")
    {
        if (DcDisabledNotice(handler))
            return true;

        Player* issuer = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!issuer)
        {
            dc_compat::SysMsg(handler, "This command must be used in-game.");
            return true;
        }

        if (!DungeonClearDispatch::DispatchToTankBots(issuer, action, param))
            dc_compat::SysMsg(handler, "No tank bot found in your group.");

        return true;
    }

    // Format a resolved raw double per the registry type, so the printout reads
    // the way the conf line is written (true/false, ints, floats).
    std::string FormatDcValue(DcSettingDef const& d, double raw)
    {
        switch (d.type)
        {
            case DcType::Bool:
                return raw != 0.0 ? "true" : "false";
            case DcType::UInt:
            case DcType::Int:
                return Acore::StringFormat("{}", static_cast<int64>(std::lround(raw)));
            case DcType::Float:
            default:
                return Acore::StringFormat("{:.2f}", raw);
        }
    }

    // Dumps every DungeonClear tunable as the module actually reads it: the live
    // conf/default value, plus the per-run effective value when the issuer's run
    // has an addon override active. This is a pure read of sConfigMgr through the
    // DcSettings accessor, so it reflects exactly what the AI sees this tick —
    // use it to confirm whether a conf edit took effect (no `.reload config`).
    bool HandleConfig(ChatHandler* handler)
    {
        if (DcDisabledNotice(handler))
            return true;

        Player* issuer = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!issuer)
        {
            dc_compat::SysMsg(handler, "This command must be used in-game.");
            return true;
        }

        // Resolve the run owner (leader tank) so we can surface per-run overrides.
        // Empty when the issuer isn't in a DC run — then only conf/defaults show.
        Player* leader = DcLeaderSignal::FindLeaderTank(issuer);
        ObjectGuid const runOwner = leader ? leader->GetGUID() : ObjectGuid::Empty;

        dc_compat::SysMsg(handler, 
            "DungeonClear config (effective values; * = addon override, H = heroic default):");
        for (DcSettingDef const& d : kDcSettings)
        {
            // confVal reads with no owner, so it never picks up the heroic layer:
            // it is the "what this would be outside the run" baseline both markers
            // are shown against. effVal is what the run is actually using.
            double const confVal = DcSettings::GetEffectiveRaw(ObjectGuid::Empty, d);
            double const effVal  = DcSettings::GetEffectiveRaw(runOwner, d);
            bool const overridden =
                !runOwner.IsEmpty() && DcSettings::HasOverride(runOwner, d.key);

            std::string line;
            if (overridden)
                line = Acore::StringFormat("  * DungeonClear.{} = {} (conf {})",
                                           d.key, FormatDcValue(d, effVal),
                                           FormatDcValue(d, confVal));
            else if (effVal != confVal)
                // Not overridden but not the conf value either: the run is heroic
                // and this row carries a heroic default. Without the marker the
                // number looks like the conf line is being ignored.
                line = Acore::StringFormat("  H DungeonClear.{} = {} (normal {})",
                                           d.key, FormatDcValue(d, effVal),
                                           FormatDcValue(d, confVal));
            else
                line = Acore::StringFormat("    DungeonClear.{} = {}",
                                           d.key, FormatDcValue(d, confVal));
            dc_compat::SysMsg(handler, line);
        }
        return true;
    }

    // Spectator camera toggle. Acts on the ISSUER directly (session plumbing,
    // not bot behavior) — it must NOT go through DispatchToTankBots or the
    // action pipeline: the issuer may not even be the tank, and the camera
    // belongs to their session alone. See Util/DcSpectator.h.
    //
    // Bare `.dc spectate` is the free-flying camera; `.dc spectate follow
    // [name]` rides a bot instead. From a live follow camera (which is what
    // `.dc test watch` leaves you in) bare `.dc spectate` steps INTO the free
    // camera at the bot you were watching rather than ending the camera — press
    // it again to stop. Neither needs a group — that gate lives only
    // in the addon's party-channel transport, which is why a GM watching from
    // outside the party has to type the command.
    bool HandleSpectate(ChatHandler* handler, Optional<std::string> param)
    {
        if (DcDisabledNotice(handler))
            return true;

        Player* issuer = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!issuer)
        {
            dc_compat::SysMsg(handler, "This command must be used in-game.");
            return true;
        }

        std::string arg = param ? *param : "";
        std::string sub;
        std::string name;
        {
            std::istringstream in(arg);
            in >> sub >> name;
        }
        std::transform(sub.begin(), sub.end(), sub.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        std::string whyNot;

        // Seat selection. `next`/`prev` walk every bot in the instance, not just
        // tanks — one key to start watching and to move down the party.
        if (sub == "next" || sub == "n")
        {
            if (!DcSpectator::CycleFollow(issuer, +1, &whyNot))
                dc_compat::SysMsg(handler, whyNot);
            return true;
        }
        if (sub == "prev" || sub == "previous" || sub == "p")
        {
            if (!DcSpectator::CycleFollow(issuer, -1, &whyNot))
                dc_compat::SysMsg(handler, whyNot);
            return true;
        }
        if (sub == "list" || sub == "who")
        {
            dc_compat::SysMsg(handler, DcSpectator::RosterText(issuer));
            return true;
        }

        if (sub == "follow")
        {
            // Named seat: switch to it, whether or not a camera is already up.
            // Bare `follow` stays a toggle — that is how you turn the camera off.
            if (!name.empty())
            {
                Player* target = DcSpectator::FindWatchableByName(issuer, name);
                if (!target)
                {
                    dc_compat::SysMsg(handler, Acore::StringFormat(
                        "No watchable bot matching '{}' here. Try `.dc spectate list`.", name));
                    return true;
                }
                if (!DcSpectator::SeatFollow(issuer, target, &whyNot))
                    dc_compat::SysMsg(handler, whyNot);
                return true;
            }

            if (!DcSpectator::ToggleFollow(issuer, nullptr, &whyNot))
                dc_compat::SysMsg(handler, whyNot);
            return true;
        }

        if (!sub.empty() && sub != "free")
        {
            dc_compat::SysMsg(handler, 
                "Usage: .dc spectate [follow [name] | next | prev | list]");
            return true;
        }

        if (!DcSpectator::Toggle(issuer, &whyNot))
            dc_compat::SysMsg(handler, whyNot);
        return true;
    }
}

class dungeon_clear_command_script : public CommandScript
{
public:
    dungeon_clear_command_script() : CommandScript("dungeon_clear_command_script") {}

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable dcTable =
        {
            { "on",     &dc_cmd::Wrap<&HandleOn>,     dc_cmd::PERM_PLAYER, Console::No },
            { "off",    &dc_cmd::Wrap<&HandleOff>,    dc_cmd::PERM_PLAYER, Console::No },
            { "skip",   &dc_cmd::Wrap<&HandleSkip>,   dc_cmd::PERM_PLAYER, Console::No },
            { "pause",  &dc_cmd::Wrap<&HandlePause>,  dc_cmd::PERM_PLAYER, Console::No },
            { "pull",   &dc_cmd::Wrap<&HandlePull>,   dc_cmd::PERM_PLAYER, Console::No },
            { "status", &dc_cmd::Wrap<&HandleStatus>, dc_cmd::PERM_PLAYER, Console::No },
            { "bosses", &dc_cmd::Wrap<&HandleBosses>, dc_cmd::PERM_PLAYER, Console::No },
            { "go",     &dc_cmd::Wrap<&HandleGo>,     dc_cmd::PERM_PLAYER, Console::No },
            { "wing",   &dc_cmd::Wrap<&HandleWing>,   dc_cmd::PERM_PLAYER, Console::No },
            { "config", &dc_cmd::Wrap<&HandleConfig>, dc_cmd::PERM_PLAYER, Console::No },
            { "spectate", &dc_cmd::Wrap<&HandleSpectate>, dc_cmd::PERM_PLAYER, Console::No },
        };
        static ChatCommandTable root = { { "dc", dcTable, dc_cmd::PERM_PLAYER, Console::Yes } };
        return root;
    }

    // `.dc on [wing]` — the optional wing (lbrs / ubrs, brd-db / brd-uc) picks the
    // half of a map whose wings are chosen per run (Blackrock Spire/Depths).
    // `.dc wing [wing]` shows or changes it without toggling the run.
    static bool HandleOn(ChatHandler* handler, Optional<std::string> wing) { return RunDcCommand(handler, "dc on", wing ? *wing : ""); }
    static bool HandleOff(ChatHandler* handler)    { return RunDcCommand(handler, "dc off"); }
    static bool HandleSkip(ChatHandler* handler)   { return RunDcCommand(handler, "dc skip"); }
    static bool HandlePause(ChatHandler* handler)  { return RunDcCommand(handler, "dc pause"); }
    static bool HandlePull(ChatHandler* handler, Optional<std::string> param) { return RunDcCommand(handler, "dc pull", param ? *param : ""); }
    static bool HandleStatus(ChatHandler* handler, Optional<std::string> param) { return RunDcCommand(handler, "dc status", param ? *param : ""); }
    static bool HandleBosses(ChatHandler* handler, Optional<std::string> param) { return RunDcCommand(handler, "dc bosses", param ? *param : ""); }
    static bool HandleGo(ChatHandler* handler, Tail targetBoss) { return RunDcCommand(handler, "dc go", std::string(targetBoss)); }
    static bool HandleWing(ChatHandler* handler, Optional<std::string> wing) { return RunDcCommand(handler, "dc wing", wing ? *wing : ""); }
};

void AddSC_dungeon_clear_command()
{
    new dungeon_clear_command_script();
}
