// MoP addon packets carry the prefix on its own: the 3.3.5 one-line form
// "DC\tX\tY" goes out as prefix "DC" with body "X\tY".
#ifndef MOD_DUNGEONCLEAR_ADDONPACKET_H
#define MOD_DUNGEONCLEAR_ADDONPACKET_H

#include "Chat.h"
#include "WorldPacket.h"
#include <string>

namespace dc_compat
{
    inline void BuildAddonPacket(WorldPacket& data, ChatMsg type, WorldObject const* sender,
                                 WorldObject const* receiver, std::string const& payload)
    {
        std::string prefix = payload;
        std::string body;
        auto const tab = payload.find('\t');
        if (tab != std::string::npos)
        {
            prefix = payload.substr(0, tab);
            body = payload.substr(tab + 1);
        }
        ChatHandler::BuildChatPacket(data, type, LANG_ADDON, sender, receiver, body, 0, "",
                                     DEFAULT_LOCALE, prefix);
    }
}

#endif
