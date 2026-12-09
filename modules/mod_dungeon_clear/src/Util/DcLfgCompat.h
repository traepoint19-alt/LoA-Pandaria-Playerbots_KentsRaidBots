// MoP LFG keeps one state per queue id. These helpers give the AzerothCore
// one-queue view the module was written against: the first queue that is not
// idle wins.
#ifndef MOD_DUNGEONCLEAR_LFGCOMPAT_H
#define MOD_DUNGEONCLEAR_LFGCOMPAT_H

#include "LFGMgr.h"

namespace dc_lfg
{
    inline uint32 BusyQueueId(ObjectGuid guid)
    {
        if (guid.IsGroup())
        {
            if (auto const* qs = sLFGMgr->GetGroupQueues(guid))
                for (auto const& [id, q] : *qs)
                    if (q.State != lfg::LFG_STATE_NONE)
                        return id;
        }
        else if (auto const* qs = sLFGMgr->GetPlayerQueues(guid))
            for (auto const& [id, q] : *qs)
                if (q.State != lfg::LFG_STATE_NONE)
                    return id;
        return sLFGMgr->GetActiveQueueId(guid);
    }

    inline lfg::LfgState GetState(ObjectGuid guid)
    {
        uint32 const id = BusyQueueId(guid);
        return id ? dc_lfg::GetState(guid, id) : lfg::LFG_STATE_NONE;
    }

    inline uint8 GetRoles(ObjectGuid guid)
    {
        uint32 const id = BusyQueueId(guid);
        return id ? dc_lfg::GetRoles(guid, id) : 0;
    }

    inline lfg::LfgDungeonSet const& GetSelectedDungeons(ObjectGuid guid)
    {
        static lfg::LfgDungeonSet const empty;
        uint32 const id = BusyQueueId(guid);
        return id ? dc_lfg::GetSelectedDungeons(guid, id) : empty;
    }
}

#endif
