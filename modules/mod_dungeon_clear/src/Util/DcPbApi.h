/*
 * mod-dungeon-clear (Pandaria port) — DcPbApi.h
 *
 * PlayerbotAI helpers that AzerothCore playerbots has and the LoA Pandaria
 * playerbots does not. Each is written from the same public pieces the
 * Pandaria engine already exposes.
 */
#ifndef MOD_DUNGEONCLEAR_PBAPI_H
#define MOD_DUNGEONCLEAR_PBAPI_H

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include <vector>

namespace dc_pb
{
    // PlayerbotAI::HasSpell(name): the bot knows a spell by that name.
    inline bool HasSpell(PlayerbotAI* botAI, std::string const& name)
    {
        if (!botAI)
            return false;
        uint32 const id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
        return id && botAI->GetBot()->HasSpell(id);
    }

    // PlayerbotAI::GetMainTankGuid(group): the flagged main tank, else the
    // first living tank — the rule PlayerBotSpec::IsMainTank applies.
    inline ObjectGuid GetMainTankGuid(Group* group)
    {
        if (!group)
            return ObjectGuid::Empty;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (PlayerBotSpec::IsMainTank(member))
                    return member->GetGUID();
        return ObjectGuid::Empty;
    }

    // PlayerbotAI::GetRealPlayersInGroup(): the human players (no bot AI, or a
    // bot AI driven by its own player) in the bot's group.
    inline std::vector<Player*> GetRealPlayersInGroup(PlayerbotAI* botAI)
    {
        std::vector<Player*> out;
        Group* group = botAI && botAI->GetBot() ? botAI->GetBot()->GetGroup() : nullptr;
        if (!group)
            return out;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsInWorld())
                continue;
            PlayerbotAI* ai = GET_PLAYERBOT_AI(member);
            if (!ai || ai->IsRealPlayer())
                out.push_back(member);
        }
        return out;
    }
}

#endif
