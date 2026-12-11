/*
 * mod-multibot-bridge (Pandaria port) — MbPandariaCompat.h (copied from mod_dungeon_clear)
 *
 * The module was written against AzerothCore + current mod-playerbots. This
 * header maps the AzerothCore names it uses onto the LoA Pandaria (TrinityCore
 * 5.4.8) core so the rest of the source can stay close to upstream.
 */
#ifndef MOD_MULTIBOT_PANDARIACOMPAT_H
#define MOD_MULTIBOT_PANDARIACOMPAT_H

#include "Common.h"
#include "DatabaseEnv.h"
#include "Map.h"
#include "Player.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DynamicObject.h"
#include "Corpse.h"
#include "AreaTrigger.h"
#include "GameObject.h"
#include "ObjectMgr.h"
#include "ItemPrototype.h"
#include "DBCStores.h"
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
namespace mb_compat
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

#define MB_LOG_IMPL(LVL, filter, ...)                                                   \
    do                                                                                 \
    {                                                                                  \
        if (sLog->ShouldLog(filter, LVL))                                              \
            sLog->outMessage(filter, LVL, "%s", mb_compat::Fmt(__VA_ARGS__).c_str());  \
    } while (0)

#ifndef LOG_TRACE
#define LOG_TRACE(filter, ...) MB_LOG_IMPL(LOG_LEVEL_TRACE, filter, __VA_ARGS__)
#define LOG_DEBUG(filter, ...) MB_LOG_IMPL(LOG_LEVEL_DEBUG, filter, __VA_ARGS__)
#define LOG_INFO(filter, ...) MB_LOG_IMPL(LOG_LEVEL_INFO, filter, __VA_ARGS__)
#define LOG_WARN(filter, ...) MB_LOG_IMPL(LOG_LEVEL_WARN, filter, __VA_ARGS__)
#define LOG_ERROR(filter, ...) MB_LOG_IMPL(LOG_LEVEL_ERROR, filter, __VA_ARGS__)
#define LOG_FATAL(filter, ...) MB_LOG_IMPL(LOG_LEVEL_FATAL, filter, __VA_ARGS__)
#endif

// ---- motion types ----------------------------------------------------------
// AzerothCore's escort generator; Trinity escorts run on waypoint movement.
static constexpr MovementGeneratorType ESCORT_MOTION_TYPE = WAYPOINT_MOTION_TYPE;

// ---- ConfigMgr::GetOption<T> ----------------------------------------------
namespace mb_compat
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
namespace mb_compat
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

namespace mb_compat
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
namespace mb_compat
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
namespace mb_compat
{
    template <class H>
    inline void SysMsg(H* h, std::string const& msg) { h->SendSysMessage(msg.c_str()); }
    template <class H>
    inline void SysMsg(H* h, char const* msg) { h->SendSysMessage(msg); }
    template <class H>
    inline void SysMsg(H* h, std::string_view msg) { h->SendSysMessage(std::string(msg).c_str()); }
    // ChatHandler(session).SendSysMessage(...) on a temporary
    template <class H, class M>
        requires(!std::is_pointer_v<std::remove_reference_t<H>>)
    inline void SysMsg(H&& h, M&& msg) { SysMsg(&h, std::forward<M>(msg)); }
}

// ---- calls whose AzerothCore form has extra trailing arguments -------------
namespace mb_compat
{
    // NearTeleportTo(x, y, z, o, casting, vehicleTeleport, withPet): 5.4.8 has (x, y, z, o, casting)
    template <class P, class... Rest>
    inline void NearTeleport(P* p, float x, float y, float z, float o, bool casting = false, Rest&&...)
    {
        p->NearTeleportTo(x, y, z, o, casting);
    }

    // SetClientControl(target, allowMove, packetOnly): 5.4.8 has (target, allowMove)
    template <class P, class T, class... Rest>
    inline void SetClientControl(P* p, T* target, bool allowMove, Rest&&...)
    {
        p->SetClientControl(target, allowMove);
    }

    // GetNearPoint(searcher, x, y, z, searcherSize, distance2d, absAngle):
    // 5.4.8 has no searcherSize; it adds the searcher's size itself.
    template <class O, class S>
    inline void GetNearPoint(O* o, S* searcher, float& x, float& y, float& z, float /*searcherSize*/,
                             float distance2d, float absAngle)
    {
        o->GetNearPoint(searcher, x, y, z, distance2d, absAngle);
    }

    // InstanceScript::GetPersistentData is AzerothCore-only; the 5.4.8
    // instance scripts keep no such store.
    template <class I>
    inline uint32 GetPersistentData(I* inst, uint32 index)
    {
        if constexpr (requires { inst->GetPersistentData(index); })
            return inst->GetPersistentData(index);
        else
            return 0;
    }
}

// ---- InstanceScript::GetCreature(type) (AzerothCore) ------------------------
namespace mb_compat
{
    template <class I>
    inline auto InstCreature(I* inst, uint32 type)
    {
        return inst->instance->GetCreature(inst->GetGuidData(type));
    }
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
        return mb_compat::Fmt(f, std::forward<Args>(args)...);
    }
}

namespace mb_compat
{
    // Player has no public SetRewardedQuest on this core: run the quest
    // through the ordinary add / complete / reward path instead.
    inline void MarkQuestRewarded(Player* bot, uint32 questId)
    {
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest || bot->GetQuestRewardStatus(questId))
            return;
        if (bot->GetQuestStatus(questId) == QUEST_STATUS_NONE)
            bot->AddQuest(quest, nullptr);
        bot->CompleteQuest(questId);
        bot->RewardQuest(quest, 0, bot, false);
    }
}

// ---- AzerothCore Database.Query("... {}", args...) --------------------------
namespace mb_compat
{
    template <class Pool, typename... Args>
    inline QueryResult DbQuery(Pool& pool, std::string const& sql, Args&&... args)
    {
        if constexpr (sizeof...(Args) == 0)
            return pool.Query(sql.c_str());
        else
            return pool.Query(Fmt(sql, std::forward<Args>(args)...).c_str());
    }
}

// ---- 5.4.8 client packets, written in the order this core's handlers read --
// AzerothCore builds these through typed WorldPackets::* classes with 3.3.5
// field orders; this core takes raw packets, often bit-packed.
#include "Opcodes.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "QuestDef.h"
#include "Spell.h"
#include "Item.h"

namespace mb_compat
{
    inline void AutoEquip(Player* bot, uint8 bag, uint8 slot)
    {
        WorldPacket p(CMSG_AUTOEQUIP_ITEM, 2);
        p << slot << bag;
        bot->GetSession()->HandleAutoEquipItemOpcode(p);
    }

    inline void AutoStore(Player* bot, uint8 srcBag, uint8 srcSlot, uint8 dstBag)
    {
        WorldPacket p(CMSG_AUTOSTORE_BAG_ITEM, 3);
        p << srcSlot << srcBag << dstBag;
        bot->GetSession()->HandleAutoStoreBagItemOpcode(p);
    }

    inline void DestroyItem(Player* bot, uint8 bag, uint8 slot, uint32 count)
    {
        WorldPacket p(CMSG_DESTROY_ITEM, 6);
        p << int32(count) << int8(slot) << int8(bag);
        bot->GetSession()->HandleDestroyItemOpcode(p);
    }

    inline void QuestLogRemove(Player* bot, uint8 slot)
    {
        WorldPacket p(CMSG_QUESTLOG_REMOVE_QUEST, 1);
        p << slot;
        bot->GetSession()->HandleQuestLogRemoveQuest(p);
    }

    inline void SetTradeItem(Player* bot, uint8 tradeSlot, uint8 bag, uint8 slot)
    {
        WorldPacket p(CMSG_SET_TRADE_ITEM, 3);
        p << tradeSlot << slot << bag;
        bot->GetSession()->HandleSetTradeItemOpcode(p);
    }

    inline void OpenItem(Player* bot, uint8 bag, uint8 slot)
    {
        WorldPacket p(CMSG_OPEN_ITEM, 2);
        p << bag << slot;
        bot->GetSession()->HandleOpenItemOpcode(p);
    }

    // Same layout as mod_playerbots' SellAction (HandleSellItemOpcode).
    inline void SellItem(Player* bot, ObjectGuid vendorguid, ObjectGuid itemguid, uint32 count)
    {
        WorldPacket p(CMSG_SELL_ITEM, 4 + 8);
        p << uint32(count);
        p.WriteBit(itemguid[4]);
        p.WriteBit(itemguid[3]);
        p.WriteBit(itemguid[7]);
        p.WriteBit(vendorguid[6]);
        p.WriteBit(vendorguid[5]);
        p.WriteBit(vendorguid[1]);
        p.WriteBit(itemguid[5]);
        p.WriteBit(itemguid[2]);
        p.WriteBit(itemguid[1]);
        p.WriteBit(vendorguid[2]);
        p.WriteBit(itemguid[6]);
        p.WriteBit(vendorguid[4]);
        p.WriteBit(vendorguid[0]);
        p.WriteBit(vendorguid[7]);
        p.WriteBit(vendorguid[3]);
        p.WriteBit(itemguid[0]);
        p.FlushBits();
        p.WriteByteSeq(vendorguid[6]);
        p.WriteByteSeq(vendorguid[3]);
        p.WriteByteSeq(vendorguid[1]);
        p.WriteByteSeq(itemguid[1]);
        p.WriteByteSeq(vendorguid[2]);
        p.WriteByteSeq(itemguid[7]);
        p.WriteByteSeq(itemguid[5]);
        p.WriteByteSeq(vendorguid[7]);
        p.WriteByteSeq(itemguid[2]);
        p.WriteByteSeq(vendorguid[0]);
        p.WriteByteSeq(vendorguid[5]);
        p.WriteByteSeq(itemguid[3]);
        p.WriteByteSeq(itemguid[6]);
        p.WriteByteSeq(vendorguid[4]);
        p.WriteByteSeq(itemguid[4]);
        p.WriteByteSeq(itemguid[0]);
        bot->GetSession()->HandleSellItemOpcode(p);
    }

    // HandleBuybackItem: uint32 slot, 8 guid bits, 8 bytes.
    inline void BuybackItem(Player* bot, ObjectGuid vendorGuid, uint32 slot)
    {
        WorldPacket p(CMSG_BUYBACK_ITEM, 4 + 8);
        p << uint32(slot);
        p.WriteBit(vendorGuid[2]);
        p.WriteBit(vendorGuid[3]);
        p.WriteBit(vendorGuid[0]);
        p.WriteBit(vendorGuid[4]);
        p.WriteBit(vendorGuid[1]);
        p.WriteBit(vendorGuid[7]);
        p.WriteBit(vendorGuid[5]);
        p.WriteBit(vendorGuid[6]);
        p.FlushBits();
        p.WriteByteSeq(vendorGuid[0]);
        p.WriteByteSeq(vendorGuid[6]);
        p.WriteByteSeq(vendorGuid[1]);
        p.WriteByteSeq(vendorGuid[7]);
        p.WriteByteSeq(vendorGuid[5]);
        p.WriteByteSeq(vendorGuid[2]);
        p.WriteByteSeq(vendorGuid[3]);
        p.WriteByteSeq(vendorGuid[4]);
        bot->GetSession()->HandleBuybackItem(p);
    }

    // Quest-starting item: accept the quest directly (what the handler does).
    inline void AcceptQuestFromItem(Player* bot, Item* item, uint32 questId)
    {
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest || !bot->CanTakeQuest(quest, false) || !bot->CanAddQuest(quest, false))
            return;
        bot->AddQuestAndCheckCompletion(quest, item);
    }

    // Use an item on the bot itself / on another item (what CMSG_USE_ITEM ends in).
    inline void UseItemOnSelf(Player* bot, Item* item, bool unitTarget)
    {
        SpellCastTargets targets;
        if (unitTarget)
            targets.SetUnitTarget(bot);
        bot->CastItemUseSpell(item, targets, 1, 0);
    }

    inline void UseItemOnItem(Player* bot, Item* item, Item* target)
    {
        SpellCastTargets targets;
        targets.SetItemTarget(target);
        bot->CastItemUseSpell(item, targets, 1, 0);
    }
}

// ---- playerbots helpers this fork's PlayerbotAI does not have ----------------
#include "Bag.h"
#include "Playerbots.h"
#include "PlayerbotAI.h"
#include "PlayerbotSpec.h"
#include <vector>

namespace mb_compat
{
    inline std::vector<Item*> InventoryItems(Player* bot)
    {
        std::vector<Item*> items;
        if (!bot)
            return items;
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                items.push_back(item);
        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = bot->GetBagByPos(bagSlot))
                for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                    if (Item* item = bag->GetItemByPos(slot))
                        items.push_back(item);
        return items;
    }

    inline std::vector<Item*> InventoryAndEquippedItems(Player* bot)
    {
        std::vector<Item*> items = InventoryItems(bot);
        if (!bot)
            return items;
        for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                items.push_back(item);
        return items;
    }

    // AzerothCore "self bot": a real player whose character runs on playerbot AI.
    inline bool IsSelfBot(Player* player)
    {
        PlayerbotAI* ai = player ? GET_PLAYERBOT_AI(player) : nullptr;
        return ai && ai->IsRealPlayer();
    }

    inline bool HasItemTotemCategory(Player* bot, uint32 category)
    {
        for (Item* item : InventoryAndEquippedItems(bot))
            if (ItemTemplate const* proto = item->GetTemplate())
                if (proto->TotemCategory && DBCManager::IsTotemCategoryCompatibleWith(proto->TotemCategory, category))
                    return true;
        return false;
    }
}

namespace mb_compat
{
    inline PartyResult CanUninvite(Player* requester, ObjectGuid target)
    {
        uint32 val = 0;
        return requester->CanUninviteFromGroup(nullptr, target, val);
    }
}

#include "GameObject.h"
#include <sstream>
namespace mb_compat
{
    // AzerothCore ChatHelper::FormatGameobject: the "found" link the addon parses.
    inline std::string FormatGameobject(GameObject* go)
    {
        std::ostringstream out;
        out << "|cFFFFFF00|Hfound:" << go->GetGUID().GetRawValue() << ":" << go->GetEntry() << ":"
            << "|h[" << go->GetGOInfo()->name << "]|h|r";
        return out.str();
    }
}


#include "DBCStores.h"
namespace mb_compat
{
    inline std::vector<SkillLineAbilityEntry const*> SkillLineAbilitiesBySkillLine(uint32 skillId)
    {
        std::vector<SkillLineAbilityEntry const*> out;
        for (uint32 i = 0; i < sSkillLineAbilityStore.GetNumRows(); ++i)
            if (SkillLineAbilityEntry const* entry = sSkillLineAbilityStore.LookupEntry(i))
                if (entry->SkillLine == skillId)
                    out.push_back(entry);
        return out;
    }
}

#endif
