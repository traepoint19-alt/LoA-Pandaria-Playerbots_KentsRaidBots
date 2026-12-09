/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DCSPELLCOOLDOWNCOMPAT_H
#define _PLAYERBOT_DCSPELLCOOLDOWNCOMPAT_H

#include "DcPandariaCompat.h"
#include "Player.h"

// AC #28578 replaced the per-unit cooldown API (HasSpellCooldown,
// RemoveAllSpellCooldown, ...) with Unit::GetSpellHistory(). The Playerbot core
// branch does not carry it yet; SpellHistory.h is new in that PR, so its
// presence selects the API.
//
// Once the core branch carries it, call GetSpellHistory() directly and delete
// this header.
#include "SpellHistory.h"
#include "SpellMgr.h"

namespace DcCooldown
{
    // itemId: the item whose use casts spellId, or 0 for a plain spell. With
    // SpellHistory, category cooldowns block only same-source spells, so an item
    // use must name its item to see a shared item-category block.
    inline bool Has(Player const* player, uint32 spellId, uint32 itemId = 0)
    {
        // Pandaria port: SpellHistory::HasCooldown takes the SpellInfo and has
        // no per-item source split.
        (void)itemId;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        return info && !player->GetSpellHistory()->IsReady(spellId);
    }

    inline void ResetAll(Player* player)
    {
        player->GetSpellHistory()->RemoveAllCooldowns();
    }
}

#endif
