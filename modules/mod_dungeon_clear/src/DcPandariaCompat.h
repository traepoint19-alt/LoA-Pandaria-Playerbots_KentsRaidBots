/*
 * mod-dungeon-clear (Pandaria port) — DcPandariaCompat.h
 *
 * The module was written against AzerothCore + current mod-playerbots. This
 * header maps the AzerothCore names it uses onto the LoA Pandaria (TrinityCore
 * 5.4.8) core so the rest of the source can stay close to upstream.
 */
#ifndef MOD_DUNGEONCLEAR_PANDARIACOMPAT_H
#define MOD_DUNGEONCLEAR_PANDARIACOMPAT_H

#include "Define.h"
#include "Log.h"
#include "Config.h"
#include "MovementDefines.h"
#include <type_traits>
#include "fmt/format.h"
#include "fmt/printf.h"
#include <string>
#include <string_view>
#include <utility>

// ---- logging: AzerothCore LOG_* take {}-style fmt strings ------------------
namespace dc_compat
{
    template <typename... Args>
    inline std::string Fmt(std::string const& f, Args&&... args)
    {
        try
        {
            return fmt::format(f, std::forward<Args>(args)...);
        }
        catch (std::exception const& e)
        {
            return "format error in \"" + f + "\": " + e.what();
        }
    }
}

#define DC_LOG_IMPL(LVL, filter, ...)                                                   \
    do                                                                                 \
    {                                                                                  \
        if (sLog->ShouldLog(filter, LVL))                                              \
            sLog->outMessage(filter, LVL, "%s", dc_compat::Fmt(__VA_ARGS__).c_str());  \
    } while (0)

#ifndef LOG_TRACE
#define LOG_TRACE(filter, ...) DC_LOG_IMPL(LOG_LEVEL_TRACE, filter, __VA_ARGS__)
#define LOG_DEBUG(filter, ...) DC_LOG_IMPL(LOG_LEVEL_DEBUG, filter, __VA_ARGS__)
#define LOG_INFO(filter, ...) DC_LOG_IMPL(LOG_LEVEL_INFO, filter, __VA_ARGS__)
#define LOG_WARN(filter, ...) DC_LOG_IMPL(LOG_LEVEL_WARN, filter, __VA_ARGS__)
#define LOG_ERROR(filter, ...) DC_LOG_IMPL(LOG_LEVEL_ERROR, filter, __VA_ARGS__)
#define LOG_FATAL(filter, ...) DC_LOG_IMPL(LOG_LEVEL_FATAL, filter, __VA_ARGS__)
#endif

// ---- motion types ----------------------------------------------------------
// AzerothCore's escort generator; Trinity escorts run on waypoint movement.
static constexpr MovementGeneratorType ESCORT_MOTION_TYPE = WAYPOINT_MOTION_TYPE;

// ---- ConfigMgr::GetOption<T> ----------------------------------------------
namespace dc_compat
{
    template <typename T>
    inline T GetOption(std::string const& name, T const& def, bool showLogs = true)
    {
        bool const quiet = !showLogs;  // AzerothCore passes showLogs; TrinityCore takes quiet
        if constexpr (std::is_same_v<T, bool>)
            return sConfigMgr->GetBoolDefault(name, def, quiet);
        else if constexpr (std::is_same_v<T, std::string>)
            return sConfigMgr->GetStringDefault(name, def, quiet);
        else if constexpr (std::is_floating_point_v<T>)
            return static_cast<T>(sConfigMgr->GetFloatDefault(name, static_cast<float>(def), quiet));
        else
            return static_cast<T>(sConfigMgr->GetIntDefault(name, static_cast<int>(def), quiet));
    }
}

// ---- WorldObject::GetCreatureListWithEntryInGrid(list, vector<entry>, r) -----
// AzerothCore has an overload taking several entries; Trinity takes one.
namespace dc_compat
{
    template <class Obj, class List>
    inline void CreatureListInGrid(Obj const* obj, List& out, uint32 entry, float range)
    {
        obj->GetCreatureListWithEntryInGrid(out, entry, range);
    }

    template <class Obj, class List, class Entries>
    inline void CreatureListInGrid(Obj const* obj, List& out, Entries const& entries, float range)
    {
        for (uint32 entry : entries)
        {
            List part;
            obj->GetCreatureListWithEntryInGrid(part, entry, range);
            out.splice(out.end(), part);
        }
    }
}

namespace dc_compat
{
    template <class Obj, class List, class Entries>
    inline void GameObjectListInGrid(Obj const* obj, List& out, Entries const& entries, float range)
    {
        for (uint32 entry : entries)
        {
            List part;
            obj->GetGameObjectListWithEntryInGrid(part, entry, range);
            out.splice(out.end(), part);
        }
    }
}

// ---- Unit::EngageWithTarget (TrinityCore master / AzerothCore) -------------
namespace dc_compat
{
    template <class U, class T>
    inline void EngageWithTarget(U* self, T* enemy)
    {
        if (!self || !enemy)
            return;
        if (self->GetThreatManager().CanHaveThreatList())
            self->GetThreatManager().AddThreat(enemy, 0.0f, nullptr, true, true);
        else
            self->SetInCombatWith(enemy);
    }
}

// ---- ChatHandler::SendSysMessage(std::string) -------------------------------
namespace dc_compat
{
    template <class H>
    inline void SysMsg(H* h, std::string const& msg) { dc_compat::SysMsg(h, msg.c_str()); }
    template <class H>
    inline void SysMsg(H* h, char const* msg) { dc_compat::SysMsg(h, msg); }
    template <class H>
    inline void SysMsg(H* h, std::string_view msg) { dc_compat::SysMsg(h, std::string(msg).c_str()); }
}

// ---- Acore:: namespace -----------------------------------------------------
namespace Trinity {}
namespace Acore
{
    // Grid searchers/checks keep their AzerothCore names under Trinity:: here.
    using namespace Trinity;

    template <typename... Args>
    inline std::string StringFormat(std::string const& f, Args&&... args)
    {
        return dc_compat::Fmt(f, std::forward<Args>(args)...);
    }
}

#endif
