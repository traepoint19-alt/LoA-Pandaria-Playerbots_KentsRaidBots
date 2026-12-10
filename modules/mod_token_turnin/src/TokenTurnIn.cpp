/*
 * mod_token_turnin - Pandaria (5.4.8) port of Zerathane/mod-token-turnin.
 *
 * `.tokenturnin check`  - list what every bot in your party/raid would get
 * `.tokenturnin redeem` - swap each bot's tier tokens for its own tier piece
 *
 * What changed from the AzerothCore original:
 *
 *  - No hand-written token table. The AzerothCore module ships one SQL row per
 *    (token, class, talent tab) for tiers 2.5-10. MoP has three more tiers and
 *    four raid sizes per tier, and the world database already knows every
 *    exchange: a tier piece sold by a vendor (npc_vendor) whose extended cost
 *    (ItemExtendedCost.db2) asks for one token. At startup we read those rows
 *    and build token -> [pieces] for every tier the database has, T4 to T16.
 *
 *  - Spec, not talent tab. MoP has one specialization per character, so we use
 *    Player::GetSpecialization(). Classes with more than one set per slot
 *    (tank / heal / dps) pick the piece with mod-playerbots' StatsWeightCalculator,
 *    the same scoring bots use to pick their own gear, plus a tank check on the
 *    set's name ("... Plate", "Armor of ...") because tank and dps sets of the
 *    same armour type carry the same primary stat.
 *
 *  - Safety: a token whose vendor rows point at more than one slot for this
 *    character (for example the T10 Marks of Sanctification, which buy any
 *    slot) is reported and left alone rather than spent on a guess.
 *
 * Kept from the original: award before destroy (full bags keep the token),
 * SendNewItem so bots re-check and equip the piece, bots only by default.
 */

#include "Bag.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "DB2Stores.h"
#include "DBCStores.h"
#include "Group.h"
#include "Item.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "World.h"

#include <boost/filesystem.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "StatsWeightCalculator.h"

using namespace Trinity::ChatCommands;

namespace
{
    bool configEnable = true;
    bool configIncludeSelf = false;
    bool configIncludeRealPlayers = false;

    // Same permission the playerbots `.bot` command uses (Player Commands role),
    // as mod_dungeon_clear does for `.dc`.
    rbac::RBACPermissions const PERM_PLAYER = static_cast<rbac::RBACPermissions>(1346);

    // token item entry -> every armour/weapon piece a vendor sells for exactly
    // that one token (all classes, all factions).
    std::unordered_map<uint32, std::vector<uint32>> tokenResults;

    void LoadTokenTurnInConfig()
    {
        configEnable = sConfigMgr->GetBoolDefault("TokenTurnIn.Enable", true, true);
        configIncludeSelf = sConfigMgr->GetBoolDefault("TokenTurnIn.IncludeSelf", false, true);
        configIncludeRealPlayers = sConfigMgr->GetBoolDefault("TokenTurnIn.IncludeRealPlayers", false, true);
    }

    // A tier token is a miscellaneous (class 15) item of epic quality or better.
    bool LooksLikeToken(ItemTemplate const* proto)
    {
        return proto && proto->Class == ITEM_CLASS_MISCELLANEOUS && proto->Quality >= ITEM_QUALITY_EPIC;
    }

    void BuildTokenTable()
    {
        tokenResults.clear();

        QueryResult result = WorldDatabase.Query(
            "SELECT DISTINCT item, ExtendedCost FROM npc_vendor WHERE ExtendedCost > 0 AND type = 1");
        if (!result)
        {
            TC_LOG_WARN("server.loading", "TokenTurnIn: no vendor items with an extended cost found - no tokens will convert.");
            return;
        }

        uint32 pairs = 0;
        do
        {
            Field* fields = result->Fetch();
            uint32 itemEntry = fields[0].GetUInt32();
            uint32 extendedCostId = fields[1].GetUInt32();

            ItemTemplate const* piece = sObjectMgr->GetItemTemplate(itemEntry);
            if (!piece || (piece->Class != ITEM_CLASS_ARMOR && piece->Class != ITEM_CLASS_WEAPON))
                continue;

            ItemExtendedCostEntry const* cost = sItemExtendedCostStore.LookupEntry(extendedCostId);
            if (!cost)
                continue;

            // Exactly one required item, one of it. Anything else (an upgrade
            // that also eats the lower piece, a stack of marks) is not a
            // straight token swap.
            uint32 tokenEntry = 0;
            uint32 required = 0;
            for (uint8 i = 0; i < MAX_ITEM_EXT_COST_ITEMS; ++i)
            {
                if (!cost->RequiredItem[i])
                    continue;
                ++required;
                if (cost->RequiredItemCount[i] == 1)
                    tokenEntry = cost->RequiredItem[i];
            }
            if (required != 1 || !tokenEntry)
                continue;

            if (!LooksLikeToken(sObjectMgr->GetItemTemplate(tokenEntry)))
                continue;

            std::vector<uint32>& pieces = tokenResults[tokenEntry];
            if (std::find(pieces.begin(), pieces.end(), itemEntry) == pieces.end())
            {
                pieces.push_back(itemEntry);
                ++pairs;
            }
        } while (result->NextRow());

        TC_LOG_INFO("server.loading", "TokenTurnIn: %u tier tokens found on vendors (%u token -> piece pairs).",
            uint32(tokenResults.size()), pairs);
    }

    class TokenTurnInWorldScript : public WorldScript
    {
    public:
        TokenTurnInWorldScript() : WorldScript("TokenTurnInWorldScript") { }

        // Load mod_token_turnin.conf from next to worldserver.conf, else from
        // the working folder. A missing file is fine: every key has a default.
        void OnConfigLoad(bool reloaded) override
        {
            if (!reloaded)
            {
                namespace fs = boost::filesystem;
                fs::path const mainConf(sConfigMgr->GetFilename());
                std::vector<fs::path> const candidates = {
                    mainConf.parent_path() / "mod_token_turnin.conf",
                    fs::absolute("mod_token_turnin.conf"),
                };
                bool loaded = false;
                for (fs::path const& file : candidates)
                {
                    boost::system::error_code ec;
                    if (!fs::exists(file, ec))
                        continue;
                    std::string err;
                    if (sConfigMgr->LoadAdditionalFile(file.generic_string(), true, err))
                        TC_LOG_INFO("server.loading", "TokenTurnIn: loaded %s", file.generic_string().c_str());
                    else
                        TC_LOG_ERROR("server.loading", "TokenTurnIn: could not load %s: %s", file.generic_string().c_str(), err.c_str());
                    loaded = true;
                    break;
                }
                if (!loaded)
                    TC_LOG_INFO("server.loading", "TokenTurnIn: no mod_token_turnin.conf found, using defaults.");
            }
            LoadTokenTurnInConfig();
        }

        void OnStartup() override
        {
            BuildTokenTable();
        }
    };

    std::string BuildItemLink(uint32 itemEntry)
    {
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemEntry);
        std::ostringstream ss;
        if (!proto)
        {
            ss << "[unknown item " << itemEntry << "]";
            return ss.str();
        }
        ss << "|c" << std::hex << ItemQualityColors[proto->Quality] << std::dec
           << "|Hitem:" << itemEntry << ":0:0:0:0:0:0:0:0:0|h[" << proto->Name1 << "]|h|r";
        return ss.str();
    }

    std::string SpecName(Player* player)
    {
        if (ChrSpecializationEntry const* spec = sChrSpecializationStore.LookupEntry(player->GetSpecialization()))
            if (spec->Name && *spec->Name)
                return spec->Name;
        return "no spec";
    }

    uint32 NormalizedSlot(ItemTemplate const* proto)
    {
        return proto->InventoryType == INVTYPE_ROBE ? uint32(INVTYPE_CHEST) : proto->InventoryType;
    }

    bool CanHavePiece(Player* player, ItemTemplate const* proto)
    {
        if (proto->AllowableClass > 0 && !(uint32(proto->AllowableClass) & player->GetClassMask()))
            return false;
        if (proto->AllowableRace > 0 && !(uint32(proto->AllowableRace) & player->GetRaceMask()))
            return false;
        if ((proto->Flags2 & ITEM_FLAGS_EXTRA_HORDE_ONLY) && player->GetTeam() != HORDE)
            return false;
        if ((proto->Flags2 & ITEM_FLAGS_EXTRA_ALLIANCE_ONLY) && player->GetTeam() != ALLIANCE)
            return false;
        return true;
    }

    // "Ymirjar Lord's Plate", "Plate of the Lost Catacomb", "Armor of the Red
    // Crane": tank sets. "Battleplate" / "Battlegear" are not (whole words).
    bool IsTankSetName(ItemTemplate const* proto)
    {
        if (!proto->ItemSet)
            return false;
        ItemSetEntry const* set = sItemSetStore.LookupEntry(proto->ItemSet);
        if (!set || !set->name)
            return false;
        std::istringstream words(set->name);
        std::string word;
        while (words >> word)
            if (word == "Plate" || word == "Armor")
                return true;
        return false;
    }

    enum class Pick
    {
        None,       // this token has nothing for the character's class/faction
        Ambiguous,  // it buys more than one slot: leave it alone
        Ok,
    };

    Pick PickPiece(Player* player, std::vector<uint32> const& pieces, uint32& chosen)
    {
        std::vector<ItemTemplate const*> candidates;
        std::set<uint32> slots;
        for (uint32 entry : pieces)
        {
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(entry);
            if (!proto || !CanHavePiece(player, proto))
                continue;
            candidates.push_back(proto);
            slots.insert(NormalizedSlot(proto));
        }

        if (candidates.empty())
            return Pick::None;
        if (slots.size() > 1)
            return Pick::Ambiguous;
        if (candidates.size() == 1)
        {
            chosen = candidates.front()->ItemId;
            return Pick::Ok;
        }

        bool const tankSpec = PlayerBotSpec::IsTank(player, true);
        bool anyTankSet = false;
        for (ItemTemplate const* proto : candidates)
            anyTankSet = anyTankSet || IsTankSetName(proto);

        StatsWeightCalculator calculator(player);
        calculator.SetItemSetBonus(false);
        calculator.SetOverflowPenalty(false);

        float bestScore = 0.0f;
        ItemTemplate const* best = nullptr;
        for (ItemTemplate const* proto : candidates)
        {
            float score = calculator.CalculateItem(proto->ItemId);
            if (score < 0.0f)
                score = 0.0f;
            // Role from the set's name decides first, stats break the tie.
            if (anyTankSet && IsTankSetName(proto) == tankSpec)
                score += 1000000.0f;
            if (!best || score > bestScore)
            {
                best = proto;
                bestScore = score;
            }
        }

        chosen = best->ItemId;
        return Pick::Ok;
    }

    std::vector<std::pair<uint32, uint32>> CollectBagItems(Player* target)
    {
        std::vector<std::pair<uint32, uint32>> items;

        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            if (Item* item = target->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                items.emplace_back(item->GetEntry(), item->GetCount());

        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = target->GetBagByPos(bagSlot))
                for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                    if (Item* item = bag->GetItemByPos(slot))
                        items.emplace_back(item->GetEntry(), item->GetCount());

        return items;
    }

    // StoreNewItemInBestSlots alone sends no item push result, which is what
    // makes a playerbot look at its bags and equip an upgrade.
    bool AwardItemAndNotify(Player* target, uint32 itemEntry, uint32 count)
    {
        if (!target->StoreNewItemInBestSlots(itemEntry, count))
            return false;

        if (Item* awarded = target->GetItemByEntry(itemEntry))
            target->SendNewItem(awarded, count, true, false);

        return true;
    }

    struct Totals
    {
        uint32 converted = 0;
        uint32 failed = 0;
        uint32 skipped = 0;
        std::vector<std::string> nothing;
        std::vector<std::string> noSpec;
    };

    void ScanCharacter(ChatHandler* handler, Player* target, bool doConvert, Totals& totals)
    {
        std::string const name = target->GetName();

        if (target->GetSpecialization() == SPEC_NONE)
        {
            totals.noSpec.push_back(name);
            return;
        }

        std::string const spec = SpecName(target);
        char const* verb = doConvert ? "Converted" : "Would convert";
        bool any = false;

        for (auto const& [tokenEntry, count] : CollectBagItems(target))
        {
            auto it = tokenResults.find(tokenEntry);
            if (it == tokenResults.end())
                continue;

            uint32 piece = 0;
            Pick pick = PickPiece(target, it->second, piece);
            if (pick == Pick::None)
                continue; // e.g. a Conqueror token on a rogue: not theirs to use

            any = true;
            if (pick == Pick::Ambiguous)
            {
                handler->PSendSysMessage("[TokenTurnIn] %s (%s): %s buys more than one slot - left alone, trade it in at the vendor.",
                    name.c_str(), spec.c_str(), BuildItemLink(tokenEntry).c_str());
                ++totals.skipped;
                continue;
            }

            if (doConvert)
            {
                if (!AwardItemAndNotify(target, piece, count))
                {
                    handler->PSendSysMessage("[TokenTurnIn] %s (%s): no bag space for %s - %s kept.",
                        name.c_str(), spec.c_str(), BuildItemLink(piece).c_str(), BuildItemLink(tokenEntry).c_str());
                    ++totals.failed;
                    continue;
                }
                target->DestroyItemCount(tokenEntry, count, true);
            }

            if (count > 1)
                handler->PSendSysMessage("[TokenTurnIn] %s (%s): %s %s x%u -> %s x%u",
                    name.c_str(), spec.c_str(), verb, BuildItemLink(tokenEntry).c_str(), count, BuildItemLink(piece).c_str(), count);
            else
                handler->PSendSysMessage("[TokenTurnIn] %s (%s): %s %s -> %s",
                    name.c_str(), spec.c_str(), verb, BuildItemLink(tokenEntry).c_str(), BuildItemLink(piece).c_str());
            ++totals.converted;
        }

        if (!any)
            totals.nothing.push_back(name);
    }

    std::string Join(std::vector<std::string> const& names)
    {
        std::string joined;
        for (size_t i = 0; i < names.size(); ++i)
        {
            if (i)
                joined += ", ";
            joined += names[i];
        }
        return joined;
    }

    bool IsRealPlayer(Player* player)
    {
        return GET_PLAYERBOT_AI(player) == nullptr;
    }

    std::vector<Player*> ResolveScanScope(Player* invoker)
    {
        std::vector<Player*> scope;

        if (configIncludeSelf)
            scope.push_back(invoker);

        if (Group* group = invoker->GetGroup())
        {
            for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
            {
                Player* member = itr->GetSource();
                if (!member || member == invoker || !member->GetSession() || !member->IsInWorld())
                    continue;
                if (!configIncludeRealPlayers && IsRealPlayer(member))
                    continue;
                scope.push_back(member);
            }
        }

        return scope;
    }

    bool RunTokenTurnIn(ChatHandler* handler, bool doConvert)
    {
        if (!configEnable)
        {
            handler->SendSysMessage("[TokenTurnIn] This module is turned off (TokenTurnIn.Enable).");
            return true;
        }

        Player* invoker = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!invoker)
            return false;

        if (tokenResults.empty())
        {
            handler->SendSysMessage("[TokenTurnIn] No tier-token vendors were found in the world database, so there is nothing to convert.");
            return true;
        }

        std::vector<Player*> scope = ResolveScanScope(invoker);
        if (scope.empty())
        {
            if (!invoker->GetGroup())
                handler->SendSysMessage("[TokenTurnIn] Nothing to scan: you are not in a group, and your own tokens are skipped (TokenTurnIn.IncludeSelf).");
            else
                handler->SendSysMessage("[TokenTurnIn] Nothing to scan: no bots in your group.");
            return true;
        }

        handler->PSendSysMessage("[TokenTurnIn] === %s (%u character%s) ===",
            doConvert ? "Redeem" : "Check", uint32(scope.size()), scope.size() == 1 ? "" : "s");

        Totals totals;
        for (Player* target : scope)
            ScanCharacter(handler, target, doConvert, totals);

        if (!totals.noSpec.empty())
            handler->PSendSysMessage("[TokenTurnIn] No specialization chosen, skipped: %s", Join(totals.noSpec).c_str());
        if (!totals.nothing.empty())
            handler->PSendSysMessage("[TokenTurnIn] No tokens on: %s", Join(totals.nothing).c_str());

        handler->PSendSysMessage("[TokenTurnIn] Summary: %u %s, %u failed (bags full), %u left alone.",
            totals.converted, doConvert ? "converted" : "would convert", totals.failed, totals.skipped);
        return true;
    }

    bool HandleCheck(ChatHandler* handler, char const* /*args*/)  { return RunTokenTurnIn(handler, false); }
    bool HandleRedeem(ChatHandler* handler, char const* /*args*/) { return RunTokenTurnIn(handler, true); }
}

class mod_token_turnin_commandscript : public CommandScript
{
public:
    mod_token_turnin_commandscript() : CommandScript("mod_token_turnin_commandscript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable subTable =
        {
            { "check",  &HandleCheck,  PERM_PLAYER, Console::No },
            { "redeem", &HandleRedeem, PERM_PLAYER, Console::No },
        };
        static ChatCommandTable root =
        {
            { "tokenturnin", subTable, PERM_PLAYER, Console::No },
        };
        return root;
    }
};

void AddSC_mod_token_turnin()
{
    new mod_token_turnin_commandscript();
    new TokenTurnInWorldScript();
}
