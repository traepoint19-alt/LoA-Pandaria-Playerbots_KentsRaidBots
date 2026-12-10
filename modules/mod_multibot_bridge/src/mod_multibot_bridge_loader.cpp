/*
 * mod-multibot-bridge (Pandaria port) - module entry point. The modules CMake
 * calls AddSC_<folder name>() for every folder under modules/.
 *
 * Also loads the optional MultiBotBridge.conf from next to worldserver.conf
 * (AzerothCore reads module confs on its own; this core does not).
 */
#include "Config.h"
#include "Log.h"
#include "ScriptMgr.h"

#include <boost/filesystem.hpp>

void AddSC_multibot_bridge();

namespace
{
    class MultiBotBridgeConfigScript : public WorldScript
    {
    public:
        MultiBotBridgeConfigScript() : WorldScript("MultiBotBridgeConfigScript") { }

        void OnConfigLoad(bool reloaded) override
        {
            if (reloaded)
                return;

            namespace fs = boost::filesystem;
            fs::path const mainConf(sConfigMgr->GetFilename());
            for (fs::path const& file : { mainConf.parent_path() / "MultiBotBridge.conf", fs::absolute("MultiBotBridge.conf") })
            {
                boost::system::error_code ec;
                if (!fs::exists(file, ec))
                    continue;
                std::string err;
                if (sConfigMgr->LoadAdditionalFile(file.generic_string(), true, err))
                    TC_LOG_INFO("server.loading", "mod-multibot-bridge: loaded %s", file.generic_string().c_str());
                else
                    TC_LOG_ERROR("server.loading", "mod-multibot-bridge: could not load %s: %s", file.generic_string().c_str(), err.c_str());
                return;
            }
        }
    };
}

void AddSC_mod_multibot_bridge()
{
    new MultiBotBridgeConfigScript();
    AddSC_multibot_bridge();
}
