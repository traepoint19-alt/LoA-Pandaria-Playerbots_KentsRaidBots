/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "DcPandariaCompat.h"
#include "QuestDef.h"
#include "Util/DcDungeonAccess.h"

// Pandaria port: AzerothCore AreaDefines.h has no counterpart here.
static constexpr uint32 MAP_HALLS_OF_REFLECTION = 668;
#include "DBCStores.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"

namespace
{
    // The death knight class spell the Ebon Hold intro chain grants; the core
    // uses knowing it as the proof that a death knight has finished the
    // starting zone and may leave it (Player::TeleportTo, and again in the
    // battleground join handler).
    constexpr std::uint32_t SPELL_DEATH_GATE = 50977;

    void Append(std::string& summary, std::string const& item)
    {
        if (!summary.empty())
            summary += ", ";
        summary += item;
    }

    // HALLS OF REFLECTION (668) ONLY: the quest that unlocks the SHORTCUT.
    //
    // This is the one grant here that is not an entry gate. The dungeon's whole
    // first act is a gossip on Jaina/Sylvanas offering two options, and both are
    // gated on the SELECTING player's quest log:
    //
    //   option 0  "Can you remove the sword?"   24710 (A) / 24712 (H)  -> 224.5s
    //   option 1  "...I think I hear Arthas"    24500 (A) / 24802 (H)  ->  75.5s
    //
    // The first of those IS the dungeon_access_requirements row, so the loop below
    // already rewards it and every bot the harness teleports in can start the full
    // intro. The second is not required for anything; it only shortens the
    // cutscene, and without it a party stands in an entrance corridor for three
    // and a half minutes per run.
    //
    // WHY IT IS GRANTED ANYWAY, and what it costs. A ten-run battery on this map
    // pays TWENTY-FIVE MINUTES for cutscenes that are identical in every
    // mechanical respect: the skip path reaches the same DATA_INTRO, the same
    // StartNextWave and the same wave 1, and the only things it removes are yells
    // and RP walks. The plan's own test note asks for at least a third of the
    // battery to run the FULL path anyway, which is what an ordinary human party
    // gets — that is a run-selection question, not a reason to make every run slow.
    //
    // Faction is read from the ORIGINAL team, exactly as the access-requirement
    // loop below does, so a bot never receives the opposite faction's quest.
    // The map id is the CORE's own MAP_HALLS_OF_REFLECTION (AreaDefines.h, 668),
    // which this TU already includes — Player::TeleportTo special-cases the same
    // constant for this dungeon's entry lock, so sharing it keeps the two halves
    // of "can this bot get in" naming the same map.
    constexpr std::uint32_t QUEST_WRATH_OF_THE_LICH_KING_A = 24500;
    constexpr std::uint32_t QUEST_WRATH_OF_THE_LICH_KING_H = 24802;
}

namespace DcDungeonAccess
{
    using dc_compat::MarkQuestRewarded;

    bool UnlockTravel(Player* bot)
    {
        // Pandaria port: a fresh death knight in Mists of Pandaria leaves
        // Acherus through its starting quest chain like any other start zone;
        // there is no Death Gate lock to lift.
        (void)bot;
        return false;
    }

    std::string GrantEntry(Player* bot, std::uint32_t mapId, Difficulty difficulty)
    {
        if (!bot)
            return {};

        std::string summary;

        // The Halls of Reflection intro shortcut — not an entry gate, so it is
        // granted BEFORE the requirement lookup and survives the `!ar` early
        // return below. See the note by the constants.
        if (mapId == MAP_HALLS_OF_REFLECTION)
        {
            std::uint32_t const skip = bot->GetTeamId() == TEAM_HORDE
                                           ? QUEST_WRATH_OF_THE_LICH_KING_H
                                           : QUEST_WRATH_OF_THE_LICH_KING_A;
            if (!bot->GetQuestRewardStatus(skip))
            {
                MarkQuestRewarded(bot, skip);
                Append(summary, Acore::StringFormat("quest {} (skips the 224.5s intro)", skip));
            }
        }

        // Pandaria port: 5.4.8 keeps one flat AccessRequirement row per map
        // and difficulty (an item or two, a quest per faction, an achievement).
        AccessRequirement const* ar = sObjectMgr->GetAccessRequirement(mapId, difficulty);
        if (!ar)
            return summary;

        std::uint32_t const quest = bot->GetTeamId() == TEAM_HORDE ? ar->quest_H : ar->quest_A;
        if (quest && !bot->GetQuestRewardStatus(quest))
        {
            MarkQuestRewarded(bot, quest);
            Append(summary, Acore::StringFormat("quest {}", quest));
        }

        if (ar->achievement && !bot->HasAchieved(ar->achievement))
            if (AchievementEntry const* entry = sAchievementStore.LookupEntry(ar->achievement))
            {
                bot->CompletedAchievement(entry);
                Append(summary, Acore::StringFormat("achievement {}", ar->achievement));
            }

        for (std::uint32_t item : { ar->item, ar->item2 })
        {
            if (!item || bot->HasItemCount(item, 1))
                continue;
            if (bot->AddItem(item, 1))
                Append(summary, Acore::StringFormat("item {}", item));
        }

        if (!summary.empty())
            LOG_INFO("playerbots.dungeonclear",
                     "ACCESS granted {} entry to map {} (difficulty {}): {}", bot->GetName(),
                     mapId, std::uint32_t(difficulty), summary);

        return summary;
    }
}
