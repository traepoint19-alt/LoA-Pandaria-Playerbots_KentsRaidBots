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
#include "fmt/format.h"
#include "fmt/printf.h"
#include <string>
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
