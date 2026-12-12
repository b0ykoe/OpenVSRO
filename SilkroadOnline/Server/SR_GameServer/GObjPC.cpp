#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/WorldContextController.h"

#include <string>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/RefDataTeleport.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OpenMarketMgr.h"

#include <math.h>
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/RefDataQuest.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObjPC_Calls.h"
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"
#include "SR_GameServer/Party.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_ShardManager/PackedDateTime.h"
#include "SR_GameServer/BattleArena.h"          // CBattleArenaManager::AreEnemies / WriteToStream
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/TriggeredActor.h"
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"           // RegionID::GetOffset
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjNPC.h"
#include "SR_GameServer/GObjPCState.h"         // CGObjPC::SetPKState
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/TradeMgr.h"
#include "SR_GameServer/Transaction.h"
#include <time.h>
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncJobMgr.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GItemCOSSummoner.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/PotionRecovery.h"
#include <stdlib.h>
#include "BSNet/IBSNet.h"
#include "SR_GameServer/AgentMsg.h"
#include "SR_GameServer/GObjPCProvidedA.h"
#include "ServerCommon/RecordT.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPCProvidedB.h"
#include "SR_GameServer/GObjPCTokenMap.h"        // Timestamp_GetSpanToNow
#include "SR_GameServer/TrainingCamp.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/BuyBackItem.h"
#include "SR_GameServer/GameWorld.h"
#include "ServerCommon/ShardInfo.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/GSkillObject.h"
#include <vector>
#include <map>
#include "SR_GameServer/GPackageItem.h"
#include "SR_GameServer/AsyncQuery_GDBSelector.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GObjNPCNPC.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/SiegeFortressCommon.h"      // CSiegeFortressMgr::WriteGuildInfo
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/WhisperManager.h"
#include "BSLib/Util/DateTimeUtil.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"
#include "SR_GameServer/InstanceCOS.h"
#include "BSLib/StdextHash.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/InstanceItem.h"
#include <list>
#include "NavMesh_new/RegionManagerBody.h"
#include "BSNet/NetEngineLog.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/ParamKeeper.h"
#include "SR_GameServer/GItemMonsterCapsule.h"
#include "SR_GameServer/GObjPC_Teleport.h"     // CGObjPC::CheckTeleportLink
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/UsedItemLimit.h"
#include "Common/Framework/MassiveMsg.h"
#include <new>
#include <strsafe.h>
#include "SR_GameServer/GObjCOS_Pet.h"
#include "SR_GameServer/AsyncQuery_MutatedItem.h"
#include <stdio.h>
#include "SR_GameServer/AsyncQuery_CollectionBook.h"
#include "SR_GameServer/AsyncQuery_ItemQuotation.h"
#include "SR_GameServer/AsyncQuery_ItemXChanger.h"
#include "SR_GameServer/AsyncQuery_QuestDataManager.h"
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/AsyncQuery_Trijob.h"
#include "SR_GameServer/GStorageOPPool.h"
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/TJ_PremiumKeeper.h"
#include "SR_GameServer/QuestManager.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"    // IBindingOptionOP
#include "SR_GameServer/MessengerMgr.h"           // CMessengerMgr::Logout
#include "ServerCommon/RefDataDrop.h"
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/TrijobMgr.h"
#include "SR_GameServer/EventArg.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/SkillData.h"              // Skill::sSkillActor::End
#include "SR_GameServer/skill/SkillGlobal.h"       // SKILLPTR_msch
#include "SR_GameServer/TJ_CharParamKeeper.h"      // CHAR_PARAM_CODE_THP
#include "SR_GameServer/TJ_CompositeItemKeeper.h"   // COMPOSITE_WORK_*
#include "SR_GameServer/Region.h"                 // CRegion::m_pRef, m_wTime
#include "SR_GameServer/SkillData.h"

// GObjPC_Quest.cpp: the quest, spot and catch slots of CGObjPC (0x4ECE50 .. 0x4ED660, 0x4ED100
// .. 0x4ED160, 0x4EF030, 0x4F03B0 .. 0x4F0400). Most of them hand their arguments to the quest
// manager (+0x1D98), the spot manager (+0x1DE8) or the COS of the player (+0x1CE8).

// GObjPC_TrainingCamp.cpp: the training camp (academy) of a player: the buffs of his member
// (0x3C82, 0xB483), the experience save-up buff, and the checks of the camp requests (the error
// codes 0x6806 .. 0x6824).

// GObjPC_CharState.cpp: the state slots and the small helpers of CGObjPC of 0x4EBD50 ..
// 0x4EBE20, 0x4ECB70, 0x4EF470, 0x4F0550, 0x4F09D0 .. 0x4F0C20, 0x4F0E80 .. 0x4F0F20 and
// 0x4F14C0 .. 0x4F1560.

// GObjPC_World.cpp: a player in the game world: the position saved into the record, the return
// points, the move to another place (slot 222), the leave of the world (the trade, the stall,
// the party, the guild, the COS) and the revive / return to town.

// GObjPC_Equipment.cpp: the weapon, the ammunition and the armor of a player (0x4EBE30 ..
// 0x4EC600, 0x4EEF20, 0x4EF000, 0x4EF3B0 .. 0x4EF450). Inventory slot 6 is the weapon, slot 7
// the shield or the ammunition, slots 0 .. 5 the armor.

// GObjPC_Ride.cpp: riding a COS and the COS slots of CGObjPC (0x4EC640 .. 0x4EC8B0, 0x4EF300 ..
// 0x4EF380, 0x4EF880, 0x4F1230). The COS manager is m_COSManager (+0x1CE8); the ridden object
// is its +0x30 (player +0x1D18, CGObjPC_COSManager::GetRide).

// GObjPC_PK.cpp: the damage between players: the PK partners of a player (the map +0x2030 of
// game ID -> {game ID, 20}), the relation groups of two players (siege, free battle, jobs,
// guild war, PK, flag world, battle arena) and whether one may attack the other, and the kill
// (PK penalty, the trijob experience of a kill).

// GObjPC_Talk.cpp: the talk menus of a player (0x4EC8C0 .. 0x4ECBB0, 0x4EF0C0, 0x4F0420 ..
// 0x4F0730). The menu context is the block +0x2018 (slot 86; +0x2024 / +0x2028 are set by the
// menus); the talk menu items of the NPC are the list m_lst2194 (three DWORDs: the name, a
// DWORD, the enabled flag). The menus are only shown while m_fDropRate (+0x2280) is 1.0.

// GObjPC_Life.cpp: the life cycle of a player object: the destructor, slot 0 (Reset), slot 212
// (Initialize, the creation from the character data), slot 214 (Release), the inventories
// (slots 349 / 352) and the helpers the creation calls.

// GObjPC_Inventory.cpp: the expansion of the inventory and the chest (slots 173 / 174, the quests
// that allow the larger inventory) and the chest / guild chest loaded for an NPC storage request.

// GObjPC_Items.cpp: the item slots of the quest scripts and of the server (0x4ED680 .. 0x4ED880,
// 0x4EE370 .. 0x4EEB70, 0x4EFA00, 0x4F15B0): find, count, add and delete items of the
// inventory of a player (kind 0), of his pet with an inventory (kind 2) or of his chest (kind 3,
// slot 137 only). The changes go to the database as an AQ_StorageUpdater (a new item, a deleted
// stack) or an AQ_CharDataSaver (a changed count).

// GObjPC_Cmd.cpp: the command slot of CGObjPC (slot 358, the requests of the player that come
// through his command source) and the helpers of the requests and the jobs of 0x4F0A00,
// 0x4F0C90 .. 0x4F0E90, 0x4F10D0 and 0x4F1130.

// The death of a player (CGObjPC slot 311): the relation to the killer (sub_4E6590) picks the
// penalty: the trijob death (1), the experience / skill point loss and the item drop of a
// player killed by a player or a monster (3 .. 5), the siege death (6).

// GObjPC_Events.cpp: the slots of CGObjPC that fire the events of the player (19 / 22 / 26 of
// the event handlers +0x40), the teleport of a player, the script mode, the ban to the default
// world and the buffs of the quest scripts (0x4EF120, 0x4EF480, 0x4F1190, 0x4F12B0, 0x4F1800,
// 0x4F1920).

// GObjPC_Gold.cpp: the gold (slot 91) and the skill points (slot 93) of a player, the stat
// update 0x304E, the two fixed gold fees of the guild / training camp parts and the guild master
// check (slot 142).

// The database jobs of CGObjPC: the save of the character data (slot 157), the statements of
// slot 320, the post of a game DB job, the error answer, the NPC of an interaction request and
// the payment of a repair.

// GObjPC_Services.cpp: the slots of CGObjPC about the timed services of the player (the service
// set of the timed job manager +0x1DFC, slot 374; 0x4F0F30 .. 0x4F10C3): the gold time bonus
// (kind 3), the premium play state and the quests of a composite item (kind 5 with the value
// 'UQL1').

// GObjPC_Shard.cpp: the requests a player sends through the shard manager (0xBC00 relays
// sub_4EE090 / sub_4EE1D0, the temple reputation slots 201 / 202) and the silk of the player
// (the three amounts m_adw2188, 0xAA00 from the shard manager).

// GObjPC_Transform.cpp: a player that takes the look of another object (m_Transform, +0x21A0;
// 0x3207 / 0x3208 to the region), the look a player gives (slot 333), a pet that becomes another
// reference object (sub_4EFD10) and the new model of a player's character (DB_Update_CHAR).

// GObjPC_Gacha.cpp: the changes of an item record of a player that go to the database as an
// AQ_MutatedItem (sub_4EF8B0), the gacha items (3-3-14-1 tickets, 3-3-14-2 capsules; sub_4ED910,
// sub_4EDD20, sub_4EDF80) and slot 141 (the reference item of an inventory item changes).

// GObjPC_Params.cpp: the parameters of a player (slot 346), the regeneration tick (slot 362)
// and the place after the creation (slot 215, a town point or a teleport point moves the player
// a random distance away).

// The answers of the asynchronous queries of a player: CGObjPC::vf373 hands a finished job to
// sub_4E73D0 (CGObjPC::_AsyncQuerySucceeded) or sub_4E9110 (failed), by the type of the job.
// Also the storage update answer 0xB034 (sub_4E9480), the currencies of its price block
// (sub_4E9AE0) and the equipment moves of an update (sub_4E9C40).

// The stream and message slots of CGObjPC (291 .. 294, 310): the spawn / character data of a
// player, the map +0x2030 and the buy-back list of the move state, the vital info.

// The COS summon slots of CGObjPC (329, 330) and their wrappers of GItemCOSSummoner.h.

// The experience of a player: CGObjPC slot 92 (OffsetExpPoint: experience, level up / down,
// skill experience), the level change (sub_4E4D90) and the Hwan count (sub_4E4D00).

// The region slots of CGObjPC (235, 299) and the durability slot 312.

// GObjPC_Equip.cpp: the stats of an item a player puts on (sub_4E3760) and takes off
// (CGObjPC::RemoveItemParamEntries): the parameters of the item, the base values of the weapon /
// armour parameters, the speed of an equip set and the ranges of the command actor.

// GObjPC_TrainingCampBuff.cpp: the remaining time of the training camp buffs of a player (sub_4EB860
// / sub_4EBA60; CGObjPC::vf366 every minute, sub_4DEF90). A buff lasts 1440 minutes; the time
// left is sent with the force flag, every ten minutes and in the last ten minutes, and a changed
// buff record is saved with an AQ_TrainingCampQuery.

namespace
{

// The record of a player.
inline CInstancePC* PCRecord(CInstanceObj* pRecord)
{
    return (CInstancePC*)pRecord;
}

// The guild member of a player (+0x1CBC): +0x48 the highest, +0x4C the average level of the
// members (read by the shared tails 0x5D0F40 / 0x5D0F30).
inline const CGuildCommon* PC_GetGuildData(const void* pGuild)
{
    return (const CGuildCommon*)pGuild;
}

// 57.29578018188477 (dbl_B45C38): radians to degrees.
const double RAD_TO_DEG = 57.29578018188477;

inline CInstancePC* PCRecord(CGObjPC* pPC)
{
    return (CInstancePC*)pPC->m_pRecord;
}

inline CGuildCommon* PCGuild(CGObjPC* pPC)
{
    return (CGuildCommon*)pPC->m_pGuildMember;
}

// The party of a player (Party.h).
inline CParty* PCParty(CGObjPC* pPC)
{
    return (CParty*)pPC->m_pParty;
}

// sub_4E7310 and the like: the update flag of the _Char table (dword_D1FBF4 bit 0).
inline BOOL PCTableUpdatable()
{
    return (CInstancePC::s_TableInfo.m_dwFlags & DBTABLE_UPDATE) != 0;
}

// The opcodes of the murder values.
const WORD MSG_PK_PENALTY_POINT     = 0x30CD;

const WORD MSG_DAILY_PK             = 0x30CE;

const WORD MSG_TOTAL_PK             = 0x30D3;

const WORD MSG_GUILD_INFO           = 0x30FF;

const int PK_PENALTY_POINT_MAX      = 200000;

const int PK_COUNT_MAX              = 15;

// The penalty job of a murderer whose record cannot be inserted (kind 2, 172800 s).
const int PK_PENALTY_JOB_KIND       = 2;

const int PK_PENALTY_JOB_TIME       = 172800;

inline CCmdSrcNet* PCCmdSource(CGObjPC* pPC)
{
    return (CCmdSrcNet*)pPC->m_pCmdSource;
}

// The inventory slots of the TypeID helpers.
const int INVENTORY_SLOT_WEAPON     = 6;

const int INVENTORY_SLOT_SHIELD     = 7;

const int AVATAR_SLOT_4             = 4;

// dword_C63F44: the inventory slot of each armour index of sub_4EADC0.
const int s_anArmorSlot[7] = { (int)0x80000000, 0, 2, 1, 4, 3, 5 };

// The TypeID of the equipment in an inventory slot (sub_4EAD40 / sub_4EAD80): 0 for an empty
// slot or a broken equipment (+0x190 read without a kind check).
WORD* GetEquipTypeID(WORD* pOut, CGObjChar* pChar, int nSlot)
{
    CGItem* pItem = pChar->m_Inventory.GetItem(nSlot);
    if (!pItem || static_cast<CGItemEquip*>(pItem)->m_bBroken)
    {
        *pOut = 0;
        return pOut;
    }
    pItem->GetTID(pOut);
    return pOut;
}

}  // namespace

extern IBSNet* g_pBSNet;

namespace
{

// GObjPC_State.cpp: the bytes of the state block of a player (CGObj +0x30, PC_STATE_BLOCK) and
// their setters, the client connection of the player (the command source +0x188) and the
// asynchronous query counter (slot 342).


inline CGObjPC* AsPC(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar);
}

// The client context of the network command source (CCmdSrcNet::m_Info, +0x28), read as the
// part CAgentMsg knows.
inline const AGENT_CLIENT_CONTEXT* CmdSourceContext(CCmdSource* pSource)
{
    return (const AGENT_CLIENT_CONTEXT*)&static_cast<CCmdSrcNet*>(pSource)->m_Info;
}

// The member of the player in his camp, NULL without a camp or member.
TrainingCampMember* FindOwnMember(CGObjPC* pPC)
{
    if (!pPC->m_pTrainingCamp)
        return NULL;
    return pPC->m_pTrainingCamp->FindMember((DWORD)pPC->GetID64());
}

// The minutes left of the 1440 of a buff started at the stamp (0 when they are over).
int MinutesLeft(const TIMESTAMP_STRUCT& stamp)
{
    TIMESTAMP_STRUCT start = stamp;
    LONG nMinutes = Timestamp_GetSpanToNow(2, &start);
    if (nMinutes < 1440)
        return 1440 - nMinutes;
    return 0;
}

// The world / layer of the object (CGObj +0x78) as the DWORD of slot 5.
inline DWORD WorldLayerOf(CGObj* pObj)
{
    GOBJ_POSITION pos;
    return *(const DWORD*)pObj->GetWorldID(&pos);
}

const int PC_SLOT_WEAPON = 6;

const int PC_SLOT_SECOND = 7;

// dword_C63F44: the inventory slot of each equipment kind of slot 400 (kind 0 is 0x80000000,
// no slot).
const DWORD s_adwEquipKindSlot[7] = { 0x80000000, 0, 2, 1, 4, 3, 5 };

// The parameter of the character truncated to an int (fistp with the rounding control set to
// truncation), as a WORD / as the low DWORD of the 64-bit conversion.
inline WORD Param_ToWord(CGObjPC* pPC, WORD wID)
{
    return (WORD)(int)pPC->m_Param.GetValue(wID);
}

inline DWORD Param_ToDword64(CGObjPC* pPC, WORD wID)
{
    return (DWORD)(__int64)pPC->m_Param.GetValue(wID);
}

// The reference item of the item record (NULL when it is not resolved).
inline RefObjItem* ItemRef(CGItem* pItem)
{
    return (RefObjItem*)pItem->GetRecord()->m_pRefObj;
}


// The groups of the operations (their index in the vector of the player).
enum
{
    ALCHEMY_GROUP_RARITY    = 0,
    ALCHEMY_GROUP_OPTLV     = 1,
    ALCHEMY_GROUP_ATTR      = 2,
    ALCHEMY_GROUP_3         = 3,
    ALCHEMY_GROUP_MAGPARAM  = 4,
    ALCHEMY_GROUP_RESULT    = 5,
    ALCHEMY_GROUP_CLASS     = 6,
    ALCHEMY_GROUP_COUNT     = 7
};

// CGItem::GetMagParamNum logs and asserts the same limit.
const BYTE ITEM_MAX_MAGPARAM = 12;

// The attribute values of the variance: twelve 5-bit values (0 .. 31) from bit 0.
const int ATTR_VALUE_BITS = 5;

const int ATTR_VALUE_END = 0x3C;

const double ATTR_VALUE_MAX = 31.0;

typedef std::map<DWORD, PC_MAP2030_VALUE> PKMap;

// The partner gets 20 again, or is added with 20 (the code of sub_4E1DF0 / sub_4E25C0; the
// lookup 0x4B3D50, named STL_tree_LowerBound_2 in the database, is a find).
void RefreshPartner(CGObjPC* pPC, DWORD dwGameID)
{
    PKMap& map = pPC->m_map2030;
    PKMap::iterator it = map.find(dwGameID);
    if (it == map.end())
    {
        PC_MAP2030_VALUE value;
        value.dw00 = dwGameID;
        value.dw04 = 20;
        map.insert(PKMap::value_type(dwGameID, value));
    }
    else
    {
        it->second.dw04 = 20;
    }
}

// The most items of a selection list.
const int TALK_MENU_MAX_ITEMS = 64;

// The shard database slot of CInstanceChestInfo.
const int SHARDDB_SLOT_CHEST_INFO = 0x2F;

// The share of the maximum HP / MP an empty record starts with (dbl_B460F0: 0.4f as a double).
const double EMPTY_RECORD_HPMP_RATE = (double)0.4f;

// The seconds of a day.
const int SECONDS_PER_DAY = 86400;

// The chest (+0x1D74) or guild chest (+0x1FD8) to the client: the gold (0x3047 / 0x3253), the
// slots through g_PCDataStream in parts (0x3049 / 0x3255), then the end (0x3048 / 0x3254).
// 0 when the storage has no owner or no type. The attach / detach of the stream are inlined in
// the original.
BOOL SendStorage(CGObjPC* pPC, CGStorage* pStorage, const __int64* pnGold, WORD wGoldOpcode,
                 WORD wDataOpcode, WORD wEndOpcode)
{
    if (!pStorage->m_pOwner || pStorage->m_nType == -1)
        return FALSE;
    CMsg* pMsg = pPC->AllocMsgForPeer(wGoldOpcode);
    pMsg->WriteBytes(pnGold, 8);
    pPC->SendMsgToPeer(pMsg);
    g_PCDataBuffer.m_nWritePos = 0;
    g_PCDataBuffer.m_nReadPos = 0;
    CMsgStream& stream = g_PCDataStream;
    stream.AttachBuffer(&g_PCDataBuffer);
    pStorage->WriteToStream(&stream, 1);
    stream.DetachBuffer(&g_PCDataBuffer);
    pPC->SendBufferSplit(&g_PCDataBuffer, wDataOpcode);
    pPC->SendMsgToPeer(pPC->AllocMsgForPeer(wEndOpcode));
    return TRUE;
}

// The storage kinds of the item slots.
enum
{
    PC_ITEM_KIND_INVENTORY  = 0,
    PC_ITEM_KIND_COS        = 2,
    PC_ITEM_KIND_CHEST      = 3,
    PC_ITEM_KIND_LINKED     = 6,        // slot 140: the item may be a container
};

// The first inventory slot after the equipment.
const int PC_INVENTORY_FIRST_SLOT = 13;

// The instance table of the items and of the binding options of g_pShardDB.
const unsigned int SHARDDB_TABLE_ITEMS = 4;

const unsigned int SHARDDB_TABLE_BINDING_OPTIONS = 0x34;

// 'pern' (mfunc_desc::m_dwCode of a magic option that raises the durability by a percent).
const DWORD MAGIC_OPT_DUR_PERCENT = 0x6E726570;

// A magic option of AddItem_EXT (the list of the tenth argument): the code name, the value and
// whether the value is used (else the option's descriptor draws one).
struct PC_ADD_ITEM_MAGIC_OPT
{
    std::string     strName;            // +00
    DWORD           dwValue;            // +1C
    DWORD           dwUseValue;         // +20 1: dwValue
};

typedef std::list<PC_ADD_ITEM_MAGIC_OPT> PCAddItemMagicOptList;

inline CDBTable* PC_ShardTable(unsigned int nIndex)
{
    if (!g_pShardDB)
        BSAssertFail();
    return g_pShardDB->GetTable(nIndex);
}

inline RefMagicOptTables* PC_MagicOptTables()
{
    return &GetSingleton_CGameReferenceData()->m_MagicOpt;
}

// The double of an unsigned DWORD (fild and the 2^32 correction of the original).
inline double PC_UnsignedToDouble(DWORD dw)
{
    double d = (double)(int)dw;
    if ((int)dw < 0)
        d += 4294967296.0;
    return d;
}

// The level row of a player (+0x1CB0): +0x08 the experience of the level, +0x1C the base of
// the death penalty.
inline __int64 LevelRow_GetExp(const BYTE* pRow)
{
    return ((const RefLevelData*)pRow)->Exp_C;
}

inline int LevelRow_GetPenaltyBase(const BYTE* pRow)
{
    return ((const RefLevelData*)pRow)->GUST_Mob_Exp;
}

const char s_szGObjPCFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjPC.cpp";

// The CLAMP() log of the original (sub_96CDB0).
void ClampLog(double dMin, double dMax, int nLine)
{
    NetEngineLog(0x2000001, "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                 dMin, dMax, s_szGObjPCFile, nLine);
}

// The parameter that lowers the death penalty by its percent.
const WORD PARAM_DEATH_PENALTY_REDUCE = 0x101;

// The level from which a death costs experience.
const BYTE DEATH_PENALTY_MIN_LEVEL = 10;

// The rates of the experience loss (doubles of float constants in the original).
const double RATE_LOSS_PVP          = (double)0.004f;   // dbl_B46100

const double RATE_LOSS_NORMAL       = (double)0.02f;    // dbl_B45EC8

const double RATE_LOSS_MURDERER     = (double)0.06f;    // dbl_B460F8

const double RATE_THIEF_MONSTER     = 0.5;              // dbl_B45C50

const double RATE_SIEGE             = (double)0.2f;     // dbl_B45EE8

// The penalty points a murderer loses by dying (by the PvP value +0x1CB4).
const int PK_DEATH_LOSS_4           = 600;

const int PK_DEATH_LOSS_3           = 200;

// The penalty of nBase (at least 1, at most nLoss; a loss below 1 is logged at nLine) lowered
// by the percent of the reduce parameter; the rest is taken from the experience.
void ApplyExpPenalty(CGObjPC* pPC, int nBase, int nLoss, int nLine)
{
    if (nLoss >= 1)
    {
        if (nBase < 1)
            nBase = 1;
        else if (nBase >= nLoss)
            nBase = nLoss;
    }
    else
    {
        ClampLog(1.0, (double)nLoss, nLine);
        nBase = 1;
        if (nBase >= nLoss)
            nBase = nLoss;
    }
    int nReduce = (int)(pPC->m_Param.GetValue(PARAM_DEATH_PENALTY_REDUCE) / 100.0 * nBase);
    if (nReduce > 0)
        nBase -= nReduce;
    if (nBase > 0)
    {
        __int64 nExp = -nBase;
        pPC->OffsetExpPoint((int)pPC->m_dwGameID, (DWORD)nExp, (int)(nExp >> 32), 0, 0, 0);
    }
}

// The event argument writes a BYTE as WriteDWORD writes a DWORD (the inlined code of the
// original: the capacity and the lock are asserted, the byte written anyway).
void EventArg_WriteBYTE(CGameEventArg& arg, BYTE byValue)
{
    arg.WriteBYTE(byValue);
}

// The skill of the code name.
const RefSkill* PC_FindSkill(const char* pszCodeName)
{
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    return GetSingleton_CGameReferenceData()->FindSkillByCodeName(strCodeName);
}

// The type filter of the NPC of an interaction request (only its low word is set; the high
// word is what the stack held).
const WORD INTERACTION_NPC_TYPE_FILTER = 0x146;

const WORD ERROR_NO_INTERACTION = 0x1C0D;

// The timed job of a service entry (+0x14).
inline void* ServiceEntry_GetTimedJob(CTimedJob* pEntry)
{
    return static_cast<CTJ_CompositeItemKeeper*>(pEntry)->m_pWork;
}

// The messages of the network engine (vf18 / vf19 of 0xC8258C).
inline CMsg* PC_AllocNetMsg()
{
    return g_pBSNet->AllocMsg(FALSE);
}

}  // namespace

// 0xCD3A80 (PCClientConfig.h). The original's object is plain zero-filled .bss (no initializer,
// no atexit destructor); here the zeroing constructor runs and the destructor asserts at exit
// when a buffer is still attached (never: every use detaches).
CMsgStream g_PCDataStream;

namespace
{

// The stream 0xCD3A80 (g_PCDataStream) as the game server's CMsgStream.
inline CMsgStream& PC_DataMsgStream()
{
    return g_PCDataStream;
}

// Every field of the look back to 0.
inline void PCTransform_Clear(PC_TRANSFORM* pTransform)
{
    pTransform->fWalkSpeed = 0.0f;
    pTransform->pRefObj = NULL;
    pTransform->fRunSpeed = 0.0f;
    pTransform->bFixedSpeed = 0;
    pTransform->by05 = 0;
    for (int i = 0; i < 9; ++i)
        pTransform->adwItem[i] = 0;
}

// The type of the reference object (+0x80).
inline WORD Ref_GetTypeID(const void* pRef)
{
    return ((const RefObjCommon*)pRef)->TypeID;
}

// The inventory slots an item record of slot 141 / sub_4EF8B0 may change (13 .. 111).
inline BOOL PC_IsInventorySlot(unsigned int nSlot)
{
    return (unsigned int)(nSlot - 13) <= 0x62;
}

// The dirty group of the record is set (the __allshl test of the original).
inline BOOL Record_IsGroupDirty(const CDBRecord* pRecord, int nGroup)
{
    return (pRecord->m_qwDirty & ((unsigned __int64)1 << nGroup)) != 0;
}

// The entries of a capsule (MagParam[2 ..], two 64-bit values each): byte 0 is 1, byte 1 the
// kind of the value, bytes 2 / 3 .. the parameter; the second value the amount.
enum
{
    GACHA_VALUE_DATA        = 'D',
    GACHA_VALUE_MAGIC_OPT   = 'M',
    GACHA_VALUE_OPT_LEVEL   = 'O',
    GACHA_VALUE_VARIANCE    = 'V',
};

// The values of a ITEM_OPTION_BLOCK that are set.
enum
{
    ITEM_MUTATION_VARIANCE  = 0x01,
    ITEM_MUTATION_MAGIC_OPT = 0x02,
    ITEM_MUTATION_OPT_LEVEL = 0x04,
    ITEM_MUTATION_DATA      = 0x08,
};

// CLAMP(nValue, 0, nMax) of GObjPC.cpp: a negative maximum is logged and taken.
int ClampToMax(int nValue, int nMax, int nLine)
{
    if (nMax < 0)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     0.0, (double)nMax, s_szGObjPCFile, nLine);
        nValue = 0;
    }
    else if (nValue < 0)
    {
        return 0;
    }
    if (nValue >= nMax)
        nValue = nMax;
    return nValue;
}

// The regeneration of one value: the parameter (25 HP / 26 MP) percent of the maximum, at least
// 1, at most half the maximum (line nLine of the CLAMP).
int CalcRegen(CParamKeeper* pParam, WORD wParam, int nMax, int nLine)
{
    float fMax = (float)(DWORD)nMax;
    int nValue = (int)(pParam->GetValue(wParam) * fMax / 100.0);
    if (nValue < 1)
        nValue = 1;
    return ClampToMax(nValue, (int)(fMax * 0.5), nLine);
}

// The map +0xB8 of the game reference data (the teleport points, CReferenceData::m_mapTeleport).
typedef std::map<DWORD, void*> TeleportMapView;

const char s_szAsyncQuerySucceeded[] = "CGObjPC::_AsyncQuerySucceeded";

// What a handler of sub_4E73D0 leaves to its end: the job's slot 10 (OnUnpost), the error log
// and the disconnection, or nothing (a few paths return at once).
enum QUERY_RESULT
{
    QUERY_DONE,
    QUERY_FAILED,
    QUERY_RETURN,
};

// The inventory slots below 13 are the equipment, from 0x70 on the other storages.
const BYTE INVENTORY_EQUIP_SLOTS = 13;

const BYTE INVENTORY_SLOT_LIMIT = 0x70;

// The bag slot of a storage update that means the gold (0xFE).
const BYTE STORAGE_SLOT_GOLD = 0xFE;

// The result codes of _STRG_ADD_PACKAGEITEM the package item job keeps (+0x68).
const __int64 PACKAGE_RESULT_OUT_OF_STOCK = 6351;

const __int64 PACKAGE_RESULT_6352 = 6352;

const DWORD PACKAGE_RESULT_80010002 = 0x80010002;

const DWORD PACKAGE_RESULT_80010003 = 0x80010003;

// The parameters of the kill experience (CParamKeeper IDs).
const WORD PARAM_EXP_BONUS = 0x100;

const WORD PARAM_SP_BONUS = 0x102;

const WORD PARAM_EXP_BONUS2 = 0xBA;

const WORD PARAM_SP_BONUS2 = 0xCA;

const WORD PARAM_PREMIUM_SP = 0xC2;

// The shared stream 0xCD3A80 attached to a packet (sub_42C8F0 on it).
CMsgStream& AttachPCDataStream(CMsg* pMsg)
{
    CMsgStream& stream = g_PCDataStream;
    new (&stream) CMsgStream(pMsg);
    return stream;
}

// The error line of a failed check of _AsyncQuerySucceeded ("%s, %s, %d").
void LogQueryLine(int nLine)
{
    LogPrintf(0x2000001, "%s, %s, %d", s_szGObjPCFile, s_szAsyncQuerySucceeded, nLine);
}

// The 0xB0C5 notice (1, 8, the pet's ID, the DWORD +0C of the update) to the owner of a COS.
void NotifyPetOwner(CGObjChar* pPet, const STORAGE_UPDATE* pUpdate)
{
    CGObjChar* pOwner = static_cast<CGObjCOS*>(pPet)->m_pOwner;
    if (!pOwner)
        return;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0xB0C5);
    BYTE byResult = 1;
    BYTE byKind = 8;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&pUpdate->m_dwOwnerID, 4);
    pMsg->WriteBytes(&pUpdate->m_dw0C, 4);
    pOwner->SendMsgToPeer(pMsg);
}

// The _LogItem of an update and of its sub-updates, unless the storage type of the operation
// is one of CGStorage::CheckType's. The original first tests the address of the chest (+0x1D74),
// which is never NULL.
void LogStorageUpdates(STORAGE_UPDATE* pUpdate)
{
    if (CGStorage::CheckType(pUpdate->m_byOperation, pUpdate->m_byMoveType))
        return;
    GetSingleton_CLogBuilder()->LogStorageUpdate(pUpdate);
    for (unsigned int i = 0; i < pUpdate->m_vecSub.size(); ++i)
    {
        STORAGE_UPDATE* pSub = &pUpdate->m_vecSub.at(i);
        GetSingleton_CLogBuilder()->LogStorageUpdate(pSub);
    }
}

// An inventory move (operation 0, move type 0 or 3) of an item into or out of an equipment
// slot.
BOOL IsEquipSlotMove(const STORAGE_UPDATE* pUpdate)
{
    if (pUpdate->m_byOperation != 0)
        return FALSE;
    if (pUpdate->m_byMoveType != 0 && pUpdate->m_byMoveType != 3)
        return FALSE;
    BYTE bySrc = pUpdate->m_bySrcSlot;
    BYTE byDst = pUpdate->m_bySlot;
    if (bySrc >= INVENTORY_EQUIP_SLOTS)
        return bySrc < INVENTORY_SLOT_LIMIT && byDst < INVENTORY_EQUIP_SLOTS;
    return byDst >= INVENTORY_EQUIP_SLOTS && byDst < INVENTORY_SLOT_LIMIT;
}

// The error code of the trijob nick name checks: -2 0x4826, -1 0x4825, else 2.
WORD TrijobNameError(int nResult)
{
    if (nResult == -2)
        return 0x4826;
    return nResult != -1 ? 2 : 0x4825;
}

// ---------------------------------------------------------------------------------------------
// The handlers of sub_4E73D0 by job type

// Type 0 (AQ_CharDataLoader): the loaded storage of an NPC request.
QUERY_RESULT OnCharDataLoaded(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_CharDataLoader* pJob = static_cast<AQ_CharDataLoader*>(pBase);
    if (!pJob->m_dw34)
        BSAssertFail();
    if (CGObjNPCNPC::OnStorageLoaded(pJob, pPC))
        return QUERY_DONE;
    return QUERY_FAILED;
}

// Type 1 (AQ_StorageUpdater): the logs, the integrity of the equipment sets, then the answer;
// a job suit put on or taken off moves the player to the nearest structure of the region
// instead (no answer and no OnUnpost).
QUERY_RESULT OnStorageUpdated(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_StorageUpdater* pJob = static_cast<AQ_StorageUpdater*>(pBase);
    STORAGE_UPDATE* pUpdate = &pJob->m_Update;
    LogStorageUpdates(pUpdate);
    if (!pPC->m_Inventory.CheckEquipsetIntegrity())
    {
        LogPrintf(0x2000000, "equipset data has been corrupted!! while StorageUpdater Commit!");
        return QUERY_FAILED;
    }
    if (!pPC->m_AvatarInventory.CheckAvatarsetIntegrity())
    {
        LogPrintf(0x2000000, "Avatarset data has been corrupted!! while StorageUpdater Commit!");
        return QUERY_FAILED;
    }
    if (IsEquipSlotMove(pUpdate))
    {
        CGItem* pItem = pPC->m_Inventory.GetItem(pUpdate->m_bySlot);
        if (!pItem)
            return QUERY_FAILED;
        if (pItem->IsJobSuit())
        {
            WORD wRegionID;
            const BYTE* pStruct =
                GetSingleton_CGameReferenceData()->FindNearestStruct(pPC->GetRegionID(&wRegionID));
            WORD wStructRegion = *(const WORD*)((const RefTeleportRow*)pStruct)->pGenRegion;
            float x = (float)((const RefTeleportRow*)pStruct)->GenPos_X;
            float y = (float)((const RefTeleportRow*)pStruct)->GenPos_Y;
            float z = (float)((const RefTeleportRow*)pStruct)->GenPos_Z;
            GOBJ_POSITION pos;
            DWORD* pdwWorld = (DWORD*)pPC->GetWorldID(&pos);
            pPC->MoveTo(pdwWorld, wStructRegion, x, y, z, 2);
            return QUERY_RETURN;
        }
    }
    pPC->SendStorageUpdate(pJob->m_dwOwnerID, pUpdate);
    return QUERY_DONE;
}

// Type 2 (AQ_ItemXChanger): the answer of a trade of the kinds 3 / 4 to the other side.
QUERY_RESULT OnItemExchanged(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_ItemXChanger* pJob = static_cast<AQ_ItemXChanger*>(pBase);
    if ((unsigned int)(pJob->m_Trade.nContext - 3) > 1)
    {
        BSAssertFail();
        return QUERY_DONE;
    }
    CGObjChar* pOther = CGame::FindObjectByID(pJob->m_Trade.dwContextID);
    if (!pOther)
    {
        BSAssertFail();
        return QUERY_DONE;
    }
    pPC->SendStorageUpdate(pOther->m_dwGameID, &pJob->m_Update);
    return QUERY_DONE;
}

// Type 5 (AQ_COSManipulator): the COS manager of the player; another result than 1 logs out.
QUERY_RESULT OnCOSJob(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_COSManipulator* pJob = static_cast<AQ_COSManipulator*>(pBase);
    WORD wResult = pPC->m_COSManager.OnCOSJob(pJob);
    if (wResult == 1)
        return QUERY_DONE;
    LogPrintf(0x1000000,
              "COS AQ succeeded but OnAQCompleted() error occurred [operation[%d] error[%d]]",
              pJob->m_nKind, (int)wResult);
    pPC->Disconnect(4);
    return QUERY_RETURN;
}

// Type 7 (AQ_QuestDataManager): the quest manager, for the operations 0 .. 2.
QUERY_RESULT OnQuestDataJob(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_QuestDataManager* pJob = static_cast<AQ_QuestDataManager*>(pBase);
    int nKind = pJob->m_byOp;
    if (nKind > 2)
    {
        BSAssertFail();
        return QUERY_DONE;
    }
    GetSingleton_CQuestManager()->OnQuestDataJob(pJob->m_dwQuestID, pPC, nKind, pPC,
                                5, 0);
    return QUERY_DONE;
}

// Type 8 (AQ_SlotUpdater): the answer first, then the logs and the integrity checks.
QUERY_RESULT OnSlotUpdated(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_SlotUpdater* pJob = static_cast<AQ_SlotUpdater*>(pBase);
    STORAGE_UPDATE* pUpdate = &pJob->m_Update;
    pPC->SendStorageUpdate(pJob->m_dwOwnerID, pUpdate);
    LogStorageUpdates(pUpdate);
    if (!pPC->m_Inventory.CheckEquipsetIntegrity())
    {
        LogPrintf(0x2000000, "CheckEquipsetIntegrity() failed!! while SlotUpdater Commit!");
        return QUERY_FAILED;
    }
    if (!pPC->m_AvatarInventory.CheckAvatarsetIntegrity())
    {
        LogPrintf(0x2000000, "CheckAvatarsetIntegrity() failed!! while SlotUpdater Commit!");
        return QUERY_FAILED;
    }
    return QUERY_DONE;
}

// Type 9 (AQ_GDBSelector): the silk amounts of the billing answer.
QUERY_RESULT OnSilkSelected(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_GDBSelector* pJob = static_cast<AQ_GDBSelector*>(pBase);
    pPC->SetSilk(pJob->m_nSilk, pJob->m_nSilkGift, pJob->m_nSilkPoint, 1);
    return QUERY_DONE;
}

// Type 10 (AQ_TimedJob): a timed job to release goes back to its pool (no OnUnpost), else the
// inserted timed job gets its record ID.
QUERY_RESULT OnTimedJobSaved(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_TimedJob* pJob = static_cast<AQ_TimedJob*>(pBase);
    if (pJob->m_dwReleaseIfNoPC == 1 && pJob->m_pTimedJob)
    {
        pJob->m_pTimedJob->ReturnToPool();
        return QUERY_RETURN;
    }
    pPC->m_TimedJobMgr.OnJobInserted((DWORD)pJob->m_nResult, pJob->m_pTimedJob);
    return QUERY_DONE;
}

// AQ_Trijob kind 0 (_QueryOldTrijobInfo): the job joined for the enroll fee 5000 x (level -
// 20); a trader gets the safe trade record of the character too. Then 0xB0E1, the save, the
// log and the job that deletes the old data.
QUERY_RESULT OnTrijobJoined(CGObjPC* pPC, AQ_Trijob* pJob)
{
    if ((int)pJob->m_nResult <= 0)
    {
        pPC->SendError(0xB0E1, 0x4828);
        return QUERY_DONE;
    }
    BYTE byLevel = pPC->GetLevel();
    DWORD dwFee = 5000 * ((int)byLevel - 20);
    pPC->OffsetGold(-(__int64)dwFee, 13, 1, 0);
    BYTE* pbyType = &pJob->m_Data.byValue;
    TRIJOB_OLD_JOB* pOld = &pJob->m_aOldJob[0];
    if (*pbyType == 1)
    {
        InterlockedIncrement(&g_lQueryCount);
        CDBRecordList listSafeTrade;
        char szClause[0xC00];
        if (StringCchPrintfA(szClause, 0xC00, "WHERE CharID = %d", pPC->GetID64()) != S_OK ||
            !GetSingleton_CShardDB()->GetTable(0x31)->SelectWhere(szClause, 1, &listSafeTrade,
                                                                   1))
        {
            BSAssertFail();
            pPC->SendError(0xB0E1, 2);
            return QUERY_DONE;
        }
        if (listSafeTrade.size() != 1)
        {
            BSAssertFail();
            CDBObjectList_DetachAndClear(&listSafeTrade, GetSingleton_CShardDB()->GetTable(0x31));
            pPC->SendError(0xB0E1, 2);
            return QUERY_DONE;
        }
        pPC->m_Trijob.SetTraderJob(
            *pbyType, pOld->byValue, (int)pOld->nValue,
            static_cast<CInstanceCharTrijobSafeTrade*>(listSafeTrade.front()));
    }
    else
    {
        pPC->m_Trijob.SetJob(*pbyType, pOld->byValue, (int)pOld->nValue);
    }

    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0E1);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(pbyType, 1);
    pMsg->WriteBytes(&pOld->byValue, 1);
    pMsg->WriteBytes(&pOld->nValue, 4);
    pPC->SendMsgToPeer(pMsg);
    pPC->BackupData(0x480, 0);

    std::string strJob;
    pPC->m_Trijob.GetJobTypeName(strJob);
    char szLog[0x104];
    sprintf_s(szLog, 0x104, "JobType: %s, Enroll Fee: %u", strJob.c_str(), dwFee);
    GetSingleton_CLogBuilder()->LogChar(szLog, pPC, 0x5D, 0, 0);

    TRIJOB_JOB_DATA data;
    memset(&data, 0, sizeof(data));
    AQ_Trijob* pDelete = AQ_Trijob::Alloc();
    if (!pDelete->Init(pPC, TRIJOB_DELETE_OLD_DATA, data))
    {
        LogPrintf(0x1000000, "Failed to initialize Trijob AQ for Deleting Old Data");
        pDelete->ReturnToPool();
    }
    else if (!GameDBJob_Post(pDelete, 1))
    {
        LogPrintf(0x1000000, "Failed to post Trijob AQ for Deleting Old Data");
    }
    return QUERY_DONE;
}

// AQ_Trijob kind 1 (_CanAssignThisNickName): 0xB0E3 (1, 0, the name) or (2, the error, 0, the
// name).
QUERY_RESULT OnTrijobNickNameChecked(CGObjPC* pPC, AQ_Trijob* pJob)
{
    int nResult = (int)pJob->m_nResult;
    BYTE byKind = 0;
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0E3);
    if (nResult > 0)
    {
        BYTE byResult = 1;
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&byKind, 1);
    }
    else
    {
        WORD wError = TrijobNameError(nResult);
        BYTE byResult = 2;
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&wError, 2);
        pMsg->WriteBytes(&byKind, 1);
    }
    *pMsg << pJob->m_Data.szName;
    pPC->SendMsgToPeer(pMsg);
    return QUERY_DONE;
}

// AQ_Trijob kind 2 (_AssignNickName): a new nick name costs 50000 x level when the player had
// one; the log, the name map of the game, the record, 0xB0E3 (1, 1, the name) and the save;
// (2, the error, 1, the name) when it failed.
QUERY_RESULT OnTrijobNickNameAssigned(CGObjPC* pPC, AQ_Trijob* pJob)
{
    int nResult = (int)pJob->m_nResult;
    BYTE byKind = 1;
    if (nResult <= 0)
    {
        WORD wError = TrijobNameError(nResult);
        BYTE byResult = 2;
        CMsg* pMsg = pPC->AllocMsgForPeer(0xB0E3);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&wError, 2);
        pMsg->WriteBytes(&byKind, 1);
        *pMsg << pJob->m_Data.szName;
        pPC->SendMsgToPeer(pMsg);
        return QUERY_DONE;
    }

    DWORD dwFee = 0;
    if (lstrlenA(pPC->GetNickName()) > 0)
    {
        dwFee = 50000 * pPC->GetLevel();
        pPC->OffsetGold(-(__int64)dwFee, 14, 1, 0);
    }
    const char* pszNewName = pJob->m_Data.szName;
    char szLog[0x400];
    sprintf_s(szLog, 0x400, "NickName Update: %s -> %s, Fee: %u", pPC->GetNickName(), pszNewName,
              dwFee);
    GetSingleton_CLogBuilder()->LogChar(szLog, pPC, 0x5F, 0, 0);
    if (lstrlenA(pPC->GetNickName()) > 0)
    {
        // BUG(GS-695): a player who had a nick name loses it from the name map, the new one is
        // never added.
        const char* pszOldName = pPC->GetNickName();
        GetSingleton_CGame()->RemovePCName2(pszOldName);
    }
    else
    {
        GetSingleton_CGame()->AddPCName2(pszNewName, pPC);
    }
    pPC->PassTextToRecord(pszNewName);

    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0E3);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&byKind, 1);
    *pMsg << pszNewName;
    pPC->SendMsgToPeer(pMsg);
    pPC->BackupData(0x80, 0);
    return QUERY_DONE;
}

// AQ_Trijob kind 5 (_GetOldTrijobData): 0xB0E6 with the three old jobs.
QUERY_RESULT OnTrijobOldDataLoaded(CGObjPC* pPC, AQ_Trijob* pJob)
{
    if ((int)pJob->m_nResult <= 0)
    {
        pPC->SendError(0xB0E6, 0x4829);
        return QUERY_DONE;
    }
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0E6);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    for (int i = 0; i < 3; ++i)
    {
        pMsg->WriteBytes(&pJob->m_aOldJob[i].byValue, 1);
        pMsg->WriteBytes(&pJob->m_aOldJob[i].nValue, 4);
    }
    pPC->SendMsgToPeer(pMsg);
    return QUERY_DONE;
}

// AQ_Trijob kind 6 (_InsertCharTrijobSafeTradeData): the job of kind 0 for the same data; on a
// failure 0xB0E1 (2, 2) and no OnUnpost.
QUERY_RESULT OnTrijobSafeTradeInserted(CGObjPC* pPC, AQ_Trijob* pJob)
{
    AQ_Trijob* pQuery = AQ_Trijob::Alloc();
    if (!pQuery->Init(pPC, TRIJOB_QUERY_OLD_INFO, pJob->m_Data))
    {
        pQuery->ReturnToPool();
        pPC->SendError(0xB0E1, 2);
        return QUERY_RETURN;
    }
    if (GameDBJob_Post(pQuery, 0))
        return QUERY_DONE;
    pPC->SendError(0xB0E1, 2);
    return QUERY_RETURN;
}

// AQ_Trijob kind 7 (_DeleteCharTrijobSafeTradeData): the job is left: the timed job of a week
// (kind 2 / 2), the trijob block, the nick name cleared, the save and 0xB0E2 (1).
QUERY_RESULT OnTrijobLeft(CGObjPC* pPC, AQ_Trijob* pJob)
{
    pPC->RegisterTimedJob(2, 2, 604800, 0, 0, 0, 0, 0, 0, 0);
    pPC->m_Trijob.ResetJob();
    pPC->PassTextToRecord("");
    pPC->BackupData(0x480, 0);
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0E2);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pPC->SendMsgToPeer(pMsg);
    return QUERY_DONE;
}

// Type 13 (AQ_Trijob) by its kind; the kinds 3 and 4 have no answer.
QUERY_RESULT OnTrijobJob(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_Trijob* pJob = static_cast<AQ_Trijob*>(pBase);
    switch (pJob->m_byKind)
    {
    case TRIJOB_QUERY_OLD_INFO:
        return OnTrijobJoined(pPC, pJob);
    case TRIJOB_CAN_ASSIGN_NICKNAME:
        return OnTrijobNickNameChecked(pPC, pJob);
    case TRIJOB_ASSIGN_NICKNAME:
        return OnTrijobNickNameAssigned(pPC, pJob);
    case TRIJOB_GET_OLD_DATA:
        return OnTrijobOldDataLoaded(pPC, pJob);
    case TRIJOB_INSERT_SAFE_TRADE:
        return OnTrijobSafeTradeInserted(pPC, pJob);
    case TRIJOB_DELETE_SAFE_TRADE:
        return OnTrijobLeft(pPC, pJob);
    default:
        return QUERY_DONE;
    }
}

// Type 14 (AQ_MutatedItem): an item whose reference changed is created anew from a copy of its
// record in the same slot; kind 1 then sends the gacha notice of the item.
QUERY_RESULT OnItemMutated(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_MutatedItem* pJob = static_cast<AQ_MutatedItem*>(pBase);
    CInstanceItem* pRecord = pPC->m_Inventory.GetItem(pJob->m_bySlot)->GetRecord();
    if (pRecord->GetTypeID() != pJob->m_w50)
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(4);
        CInstanceItem* pNewRecord = (CInstanceItem*)pTable->CreateRecord();
        pNewRecord->CopyColumns(pRecord);
        GOBJ_POSITION pos;
        DWORD dwPlace = *(const DWORD*)pPC->GetWorldID(&pos);
        CGObjChar* pNew = CGObjFactory::CreateNPC(dwPlace, pNewRecord, NULL, NULL, 1);
        if (!pNew)
        {
            GetSingleton_CShardDB()->GetTable(4)->FreeRecord(pNewRecord);
            return QUERY_FAILED;
        }
        pPC->m_Inventory.RemoveItem(pJob->m_bySlot);
        pPC->m_Inventory.SetItem(pJob->m_bySlot, (CGItem*)(void*)pNew);
    }
    switch (pJob->m_dw28)
    {
    case 1:
        pPC->SendGachaNotice(pPC->m_Inventory.GetItem(pJob->m_bySlot),
                               (const BYTE*)pJob->m_dw54);
        return QUERY_DONE;
    case 2:
        return QUERY_DONE;
    default:
        BSAssertFail();
        return QUERY_DONE;
    }
}

// Type 17 (AQ_StorageExpander): the new size of the inventory (kind 0, the record's
// InventorySize) or of the chest (kind 3, the record +0x21D8), then 0x3092 (1 / 2, the size).
QUERY_RESULT OnStorageExpanded(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_StorageExpander* pJob = static_cast<AQ_StorageExpander*>(pBase);
    int nKind = pJob->m_nKind;
    BYTE bySize;
    BYTE byType;
    CGStorage* pStorage;
    if (nKind == 0)
    {
        bySize = (BYTE)((CInstancePC*)pPC->m_pRecord)->InventorySize;
        pStorage = &pPC->m_Inventory;
        byType = 1;
    }
    else if (nKind == 3)
    {
        bySize = (BYTE)((const CInstanceChestInfo*)pPC->m_pRecord21D8)->ChestSize;
        pStorage = &pPC->m_Chest;
        byType = 2;
    }
    else
    {
        // The CharID as a DWORD (the binary passes the 64-bit ID, so the name is never printed).
        LogPrintf(0x2000001,
                  "Expand Unknow Storage!! Check DB table whether expanded!! "
                  "GSTORAGE_TYPE[%d]CharDBID[%d]Name[%s]",
                  nKind, (DWORD)pPC->GetID64(), pPC->GetCharName());
        return QUERY_FAILED;
    }
    if (pStorage && pStorage->IsValid() && !pStorage->SetSize(bySize))
    {
        // As above.
        LogPrintf(0x2000001,
                  "Expand Storage Failed!! GSTORAGE_TYPE[%d]CharDBID[%d] Name[%s] "
                  "ExpandSize[%d]",
                  nKind, (DWORD)pPC->GetID64(), pPC->GetCharName(), (int)bySize);
        return QUERY_FAILED;
    }
    CMsg* pMsg = pPC->AllocMsgForPeer(0x3092);
    BYTE byNewSize = (BYTE)pStorage->m_nSize;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&byNewSize, 1);
    pPC->SendMsgToPeer(pMsg);
    return QUERY_DONE;
}

// Types 18 / 22 (AQ_StorageUpdaterForPacakageItem): the new items of a package (the count by
// the scraps of the package), their IDs and serials, the price paid, the result (6351: out of
// stock, the items go again), the logs and the answer.
QUERY_RESULT OnPackageItemBought(CGObjPC* pPC, AQ_Base* pBase)
{
    typedef AQ_StorageUpdaterForPacakageItem::RowVector RowVector;
    typedef std::vector<RefScrapOfPackageItem*> ScrapVector;

    AQ_StorageUpdaterForPacakageItem* pJob =
        static_cast<AQ_StorageUpdaterForPacakageItem*>(pBase);
    STORAGE_UPDATE* pUpdate = &pJob->m_Update;
    RefPrice* pPrice = (RefPrice*)&pUpdate->m_List;
    const CPackageItem* pOrder = (const CPackageItem*)pUpdate->m_dwPackageOrder;
    pPrice->dwMask = 0;
    if (!pOrder)
        BSAssertFail();
    const RefPackageItem* pPackage = pOrder->m_pRef;
    if (!pPackage)
        BSAssertFail();
    BYTE byCount = pOrder->ClampBuyCount((short)pUpdate->m_wCount);
    if (pOrder->IsSingleScrap())
    {
        const RefScrapOfPackageItem* pScrap = pPackage->m_vecAssignedScrapOfPackageItems.at(0);
        if (InstanceItem_IsTypeID(pScrap->m_pRefObjItem->TypeID, 3) && !pScrap->m_dwData)
        {
            if (pJob->m_vecItems.size() != 1)
            {
                LogQueryLine(7237);
                return QUERY_FAILED;
            }
        }
        else
        {
            // BUG(GS-696): the WORD of the result never equals the two 32-bit codes.
            DWORD dwResult = (WORD)pJob->m_n68;
            if (pJob->m_vecItems.size() != byCount && dwResult != PACKAGE_RESULT_80010002 &&
                dwResult != PACKAGE_RESULT_80010003)
            {
                LogQueryLine(7275);
                return QUERY_FAILED;
            }
        }
    }
    else if (pJob->m_vecItems.size() !=
             byCount * pPackage->m_vecAssignedScrapOfPackageItems.size())
    {
        LogQueryLine(7284);
        return QUERY_FAILED;
    }

    CGObjPC* pDest = pUpdate->m_pPC2;
    if (!pDest)
    {
        LogQueryLine(7295);
        return QUERY_FAILED;
    }
    for (RowVector::iterator it = pJob->m_vecItems.begin(); it != pJob->m_vecItems.end(); ++it)
    {
        const PACKAGE_ITEM_ROW* pRow = *it;
        CGItem* pItem = pDest->m_Inventory.GetItem(pRow->dwSlot);
        if (!pItem)
        {
            LogQueryLine(7312);
            return QUERY_FAILED;
        }
        if (pItem->GetRefObjID() != *(const DWORD*)pRow->ab15)
        {
            LogQueryLine(7319);
            return QUERY_FAILED;
        }
        if (pItem->GetID64())
        {
            LogQueryLine(7326);
            return QUERY_FAILED;
        }
        if (pItem->GetSerial())
        {
            LogQueryLine(7332);
            return QUERY_FAILED;
        }
        pItem->SetID64(pRow->nValue);
        pItem->SetSerial(*(const __int64*)pRow->ab05);
    }

    // The price: the first currency of each priced row.
    for (RowVector::iterator it = pJob->m_vecPriced.begin(); it != pJob->m_vecPriced.end();
         ++it)
    {
        const PACKAGE_ITEM_ROW* pRow = *it;
        if (pRow->byKind != 1)
            BSAssertFail();
        for (int i = 0; i < REF_PRICE_CURRENCY_COUNT; ++i)
        {
            DWORD dwMask = (DWORD)pRow->nValue;
            RefPrice::GetCurrencyTypeTable();
            if (dwMask & (1 << i))
            {
                if (*(const __int64*)pRow->ab05 >= 0x7FFFFFFF)
                    BSAssertFail();
                pPrice->SetCost(i, (__int64)*(const int*)pRow->ab05);
                break;
            }
        }
    }

    if (pUpdate->m_byOperation == 0x2B)
    {
        if (pJob->m_n68 == (__int64)(int)PACKAGE_RESULT_80010003)
        {
            BSAssertFail();
            return QUERY_FAILED;
        }
        unsigned int nRows = (unsigned int)pJob->m_vec48.size();
        BOOL bMatch = nRows != 0 && nRows == pUpdate->m_vecSub.size();
        for (unsigned int i = 0; bMatch && i < nRows; ++i)
        {
            const PACKAGE_ITEM_ROW* pRow = pJob->m_vec48.at(i);
            if (pRow->dwSlot != pUpdate->m_vecSub.at(i).m_bySrcSlot ||
                *(const DWORD*)pRow->ab15 != pUpdate->m_vecSub.at(i).m_adwParam[1] ||
                *(const __int64*)pRow->ab05 != (__int64)(short)pUpdate->m_vecSub.at(i).m_wCount)
            {
                bMatch = FALSE;
            }
        }
        if (!bMatch)
        {
            BSAssertFail();
            pPC->ReleaseTokens();
            return QUERY_FAILED;
        }
    }

    if (pJob->m_n68)
    {
        if (pJob->m_n68 == PACKAGE_RESULT_OUT_OF_STOCK)
        {
            ((CPackageItem*)pUpdate->m_dwPackageOrder)->SetStockQuantity(0);
            std::vector<BYTE>& vecSlot = pUpdate->m_vec64;
            for (std::vector<BYTE>::iterator it = vecSlot.begin(); it != vecSlot.end(); ++it)
            {
                if (!pDest->m_Inventory.GetItem(*it))
                    BSAssertFail();
                pDest->m_Inventory.RemoveItem(*it);
            }
            vecSlot.erase(vecSlot.begin(), vecSlot.end());
        }
        else if (pJob->m_n68 != PACKAGE_RESULT_6352)
        {
            BSAssertFail();
        }
        // BUG(GS-697): only the low byte of the result goes out as the error code.
        pPC->SendError(0xB034, (BYTE)pJob->m_n68);
        return QUERY_DONE;
    }

    WORD wCount = pUpdate->m_wCount;
    if (!CGStorage::CheckType(pUpdate->m_byOperation, pUpdate->m_byMoveType))
    {
        const CPackageItem* pLogOrder = (const CPackageItem*)pUpdate->m_dwPackageOrder;
        if (!pLogOrder)
            BSAssertFail();
        const RefPackageItem* pLogPackage = pLogOrder->m_pRef;
        if (!pLogPackage)
        {
            BSAssertFail();
            LogQueryLine(7473);
            return QUERY_FAILED;
        }
        BYTE byLogCount = pLogOrder->ClampBuyCount((short)pUpdate->m_wCount);
        if (!byLogCount)
            BSAssertFail();
        const ScrapVector& vecScrap = pLogPackage->m_vecAssignedScrapOfPackageItems;
        if (byLogCount * vecScrap.size() != pUpdate->m_vec64.size())
            BSAssertFail();
        DWORD dwIndex = 0;
        for (ScrapVector::const_iterator it = vecScrap.begin(); it != vecScrap.end();
             ++it, ++dwIndex)
        {
            const RefScrapOfPackageItem* pScrap = *it;
            WORD wTypeID = pScrap->m_pRefObjItem->TypeID;
            if ((wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0xC && (wTypeID & 0x60) == 0x60 &&
                pScrap->m_dwData)
            {
                if (pScrap->m_dwData >= 0x7FFF)
                    BSAssertFail();
                pUpdate->m_wCount = (WORD)pScrap->m_dwData;
            }
            BYTE byBase = (BYTE)(byLogCount * (BYTE)dwIndex);
            for (BYTE j = 0; j < byLogCount; ++j)
            {
                pUpdate->m_bySlot = pUpdate->m_vec64.at(byBase + j);
                GetSingleton_CLogBuilder()->LogStorageUpdate(pUpdate);
            }
        }
        for (STORAGE_UPDATE::SubVector::iterator it = pUpdate->m_vecSub.begin();
             it != pUpdate->m_vecSub.end(); ++it)
        {
            GetSingleton_CLogBuilder()->LogStorageUpdate(&*it);
        }
    }
    if (!pPC->m_Inventory.CheckEquipsetIntegrity())
    {
        LogPrintf(0x2000000, "equipset data has been corrupted!! while StorageUpdater Commit!");
        return QUERY_FAILED;
    }
    if (!pPC->m_AvatarInventory.CheckAvatarsetIntegrity())
    {
        LogPrintf(0x2000000, "Avatarset data has been corrupted!! while StorageUpdater Commit!");
        return QUERY_FAILED;
    }
    pUpdate->m_wCount = wCount;
    pPC->SendStorageUpdate(pJob->m_dwOwnerID, pUpdate);
    return QUERY_DONE;
}

// Type 25 (AQ_WhisperBlockingJob): the blocked whisperers, then 0xB30D (kind, result, the name
// for result 0).
QUERY_RESULT OnWhisperBlocked(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_WhisperBlockingJob* pJob = static_cast<AQ_WhisperBlockingJob*>(pBase);
    BYTE byKind;
    int nResult;
    if (pJob->m_nKind == 1)
    {
        byKind = 1;
        nResult = pPC->m_WhisperMgr.OnAddBlockDone(pJob);
    }
    else if (pJob->m_nKind == 2)
    {
        byKind = 2;
        nResult = pPC->m_WhisperMgr.OnDelBlockDone(pJob);
    }
    else
    {
        BSAssertFail();
        return QUERY_FAILED;
    }
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB30D);
    BYTE byResult = (BYTE)nResult;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byResult, 1);
    if (!nResult)
        *pMsg << pJob->m_szName;
    pPC->SendMsgToPeer(pMsg);
    return QUERY_DONE;
}

// Type 26 (AQ_AvatarSpecial): the _LogItem 0x98 (kind 1) or 0x97 (kind 2) of the job.
QUERY_RESULT OnAvatarSpecialDone(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_AvatarSpecial* pJob = static_cast<AQ_AvatarSpecial*>(pBase);
    BYTE byOperation;
    if (pJob->m_dw2C == 1)
    {
        byOperation = 0x98;
    }
    else if (pJob->m_dw2C == 2)
    {
        byOperation = 0x97;
    }
    else
    {
        BSAssertFail();
        return QUERY_DONE;
    }
    // The log takes the job as its item (FillItemLog reads the serial of the job).
    GetSingleton_CLogBuilder()->LogItem(pPC, NULL, byOperation, 0xFF, 0xFF, 0, 0,
                                        (CGItem*)(void*)pJob, NULL, 0);
    return QUERY_DONE;
}

// Type 27 (AQ_ItemQuotation): 0xB4D4 with the RefItemID and the quotation percent of each
// record: BaseQuot less the stock change, clamped to Quot_LB .. Quot_UB, cut to two decimals
// and expressed through the Price of the item.
QUERY_RESULT OnItemQuotationLoaded(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_ItemQuotation* pJob = static_cast<AQ_ItemQuotation*>(pBase);
    CDBRecordList* pList = pJob->GetRecords();
    if (!pList->size())
        BSAssertFail();
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB4D4);
    WORD wCount = (WORD)pList->size();
    pMsg->WriteBytes(&wCount, 2);
    for (CDBRecordList::iterator it = pList->begin(); it != pList->end(); ++it)
    {
        CInstanceQuot* pQuot = (CInstanceQuot*)*it;
        WORD wPercent = 0;
        if (!g_pGameReferenceData)
            BSAssertFail();
        const RefObjCommon* pRefItem = (const RefObjCommon*)(const BYTE*)((CReferenceData*)(g_pGameReferenceData))->FindRefObj(pQuot->RefItemID);
        if (!pRefItem)
        {
            BSAssertFail();
        }
        else
        {
            float fDelta = (float)((double)(pQuot->CurStockAmount - pQuot->BaseStockAmount) /
                                   (double)pQuot->FluctuateAmount * 0.01);
            float fQuot = pQuot->BaseQuot - fDelta;
            if (pQuot->Quot_UB < pQuot->Quot_LB)
            {
                NetEngineLog(0x2000001,
                             "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                             (double)pQuot->Quot_LB, (double)pQuot->Quot_UB, s_szGObjPCFile,
                             7946);
                fQuot = pQuot->Quot_LB;
            }
            if (pQuot->Quot_LB > fQuot)
                fQuot = pQuot->Quot_LB;
            else if (!(pQuot->Quot_UB > fQuot))
                fQuot = pQuot->Quot_UB;
            DWORD dwPrice = (DWORD)pRefItem->Price;
            DWORD dwCents = (DWORD)(__int64)(fQuot * 100.0);
            float fCut = (float)((double)dwCents / 100.0);
            DWORD dwValue = (DWORD)(__int64)(fCut * (double)dwPrice);
            wPercent = (WORD)(dwValue * 100 / dwPrice);
        }
        DWORD dwRefItemID = pQuot->RefItemID;
        pMsg->WriteBytes(&dwRefItemID, 4);
        pMsg->WriteBytes(&wPercent, 2);
    }
    pPC->SendMsgToPeer(pMsg);
    return QUERY_DONE;
}

// Type 31 (AQ_CollectionBook): event 61 with the item name of the job.
QUERY_RESULT OnCollectionBookSaved(CGObjPC* pPC, AQ_Base* pBase)
{
    AQ_CollectionBook* pJob = static_cast<AQ_CollectionBook*>(pBase);
    pPC->RaiseEvent2(61, 0, pJob->m_szItemName);
    return QUERY_DONE;
}

// The asynchronous job type whose value (+0x10, chopped to a byte) is written for the state
// byte 0x13.
const BYTE ASYNC_JOB_STATE13 = 14;

// The results of the summon slots.
const WORD COS_ERROR_SUMMON_FAILED  = 0x1811;

const WORD COS_ERROR_BUSY           = 0x1878;

const WORD COS_ERROR_NOT_ALIVE      = 0x1889;

const WORD COS_ERROR_RIDING         = 0x1896;

const WORD COS_ERROR_TOO_FAR        = 0x1897;

// The distance within which a stored COS is taken back.
const double COS_STORE_DISTANCE     = 100.0;                // dbl_B45AF0

const BYTE  HWAN_COUNT_MAX          = 5;

const BYTE  LEVEL_CAP_EXP           = 110;      // the experience stops before the next level

const BYTE  LEVEL_NO_EXP            = 140;      // no experience change from this level

const BYTE  LEVEL_MASTERY_40        = 40;

const BYTE  LEVEL_AUTO_INVEST       = 19;

const BYTE  LEVEL_FINE_RATIO        = 50;       // the logged ratio in 1/100 from here

const int   LEVEL_SAVE_EACH_SP      = 74;

const int   SKILL_EXP_PER_POINT     = 400;

const int   GUILD_SP_GATHER         = 10;

const int   STAT_POINTS_PER_LEVEL   = 5;

// The offset of the level row in the level vector that is compared (4 * index; never 0x1B6).
const int   LEVEL_ROW_OFFSET_STOP   = 0x1B6;

const WORD  MSG_LEVEL_UP            = 0x3054;

const WORD  MSG_EXP                 = 0x3056;

const WORD  MSG_SHARD_LEVEL_UP      = 0x6904;

// The experience ratio of the level row (1/100000), as the original divides (64 bit).
inline int ExpRatio(CGObjPC* pPC, const BYTE* pRow)
{
    return (int)(100000LL * PCRecord(pPC)->ExpOffset / LevelRow_GetExp(pRow));
}

// ---------------------------------------------------------------------------------------------
// Slot 420: the experience of a kill


// The parameters of the kill experience (CParamKeeper IDs): the experience / skill experience
// bonus percents (flag 1) and the premium skill experience percent (flags 1 / 2).
const WORD PARAM_KILL_EXP_BONUS = 0x100;

const WORD PARAM_KILL_SP_BONUS = 0x102;

const WORD PARAM_KILL_EXP_BONUS2 = 0xBA;

const WORD PARAM_KILL_SP_BONUS2 = 0xCA;

const WORD PARAM_KILL_PREMIUM_SP = 0xC2;

// The share of the training camp bonus is at most 30% of the experience (0.3f, held as a
// double constant 0xB45CE0) and the camp percent is 10% of the damage share (0.1f, 0xB45EC0).
const double KILL_CAMP_CAP_RATE = 0.300000011920929;

const double KILL_CAMP_PERCENT_RATE = 0.1000000014901161;

const DWORD KILL_CAMP_PERCENT_MAX = 30;

// The world / layer of the player is one the player may return to (sub_5F85A0 1, layer 1):
// then the record follows the position.
BOOL IsSavedWorld(CGObjPC* pPC)
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    return g_pGameWorldMgr->CanReturnTo(pPC->m_WorldContext.m_wWorldID) == 1 &&
           pPC->m_WorldContext.m_wLayerID == 1;
}

// The inventory slots below this are the equipment.
const BYTE INVENTORY_EQUIP_SLOT_COUNT = 0x0D;

// The inventory slots before the first bag slot (the equipment).
const int INVENTORY_FIRST_BAG_SLOT = 13;

// The sub-update of a used token stack.
const BYTE TOKEN_UPDATE_OPERATION = 0x0F;

// The code name of the token item of a kind (6 .. 10), NULL (asserted) for another kind.
const char* TokenKind_GetItemName(int nKind)
{
    switch (nKind)
    {
    case 6:     return "ITEM_ETC_SD_TOKEN_01";
    case 7:     return "ITEM_ETC_SD_TOKEN_02";
    case 8:     return "ITEM_ETC_SD_TOKEN_03";
    case 9:     return "ITEM_ETC_SD_TOKEN_04";
    case 10:    return "ITEM_ETC_ARENA_COIN";
    default:
        BSAssertFail();
        return NULL;
    }
}

// TypeID 3-3-5-1 (the token items).
inline BOOL TypeID_IsToken(WORD wTypeID)
{
    return !(wTypeID & 2) && (wTypeID & 0x1C) == 0x0C && (wTypeID & 0x60) == 0x60 &&
           (wTypeID & 0x780) == 0x280 && (wTypeID & 0xF800) == 0x800;
}

}  // namespace

// 0x3207: the game ID and, while the look is set, the look of the player to the region.
void CGObjPC::SendTransform()
{
    CMsg* pMsg = GameMsg_Alloc(0x3207);
    pMsg->WriteBytes(&m_dwGameID, 4);
    CMsgStream& stream = PC_DataMsgStream();
    new (&stream) CMsgStream(pMsg);                     // sub_42C8F0
    if (m_Transform.pRefObj)
        m_Transform.Write(&g_PCDataStream);
    stream.Detach(pMsg);
    SendToRegion(this, pMsg);
}

// The menu context block +0x2018 (six DWORDs; slot 86 returns it).
DWORD_PTR* CGObjPC::MenuContext()
{
    return m_adw2018;
}

// The menus are shown only at 1.0 (fld1 / fcomp: an exact compare).
BOOL CGObjPC::MenuAllowed()
{
    return 1.0f == m_fDropRate;
}

// The relayed request: the first DWORD of the request, the JID of the player, the rest of the
// request; the opcode stays.
CMsg* CGObjPC::BuildRelay(CMsg* pMsg, DWORD dwFirst)
{
    CMsg* pRelay = PC_AllocNetMsg();
    *pRelay->m_pOpcode = *pMsg->m_pOpcode;
    DWORD dwJID = GetJID();
    pRelay->WriteBytes(&dwFirst, 4);
    pRelay->WriteBytes(&dwJID, 4);
    pRelay->CopyPayloadFrom(pMsg, 1);
    return pRelay;
}

// 0xB0CB: the ride state of the player (BYTE 1, the player, BYTE riding, the COS) to the region.
void CGObjPC::SendRideState(BYTE byRiding, CGObjChar* pRide)
{
    CMsg* pMsg = GameMsg_Alloc(0xB0CB);
    BYTE byOne = 1;
    DWORD dwRideID = pRide->m_dwGameID;
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&byRiding, 1);
    pMsg->WriteBytes(&dwRideID, 4);
    SendToRegion(this, pMsg);
}

// slot 372 / 399 / 400: the item of the slot is missing or not broken.
BOOL CGObjPC::IsSlotUsable(int nSlot)
{
    CGItem* pItem = m_Inventory.GetItem(nSlot);
    if (!pItem)
        return TRUE;
    return static_cast<CGItemEquip*>(pItem)->m_bBroken == 0;
}

// The resistance rates of GObjPC_Params.cpp (0xC640D0); the armour code reads them from 0xC640C8,
// one pair before, by the TypeID group (TID >> 11, from 1).
extern float g_afPCResistRate[6][2];

namespace
{

// The full day of a training camp buff in minutes.
const LONG TRAINING_CAMP_BUFF_MINUTES = 1440;

// The minutes left of a buff that started nElapsed minutes ago.
inline LONG TrainingCamp_RemainMinutes(LONG nElapsed)
{
    return nElapsed < TRAINING_CAMP_BUFF_MINUTES ? TRAINING_CAMP_BUFF_MINUTES - nElapsed : 0;
}

// The time left is sent with the force flag, on a full ten minutes and in the last ten.
inline BOOL TrainingCamp_IsNotifyTime(int bForce, LONG nRemain)
{
    return bForce || !(nRemain % 10) || nRemain <= 10;
}

const WORD MSG_TELEPORT_ANSWER = 0xB05A;

// The kinds of the request.
enum
{
    TELEPORT_KIND_TOWN      = 1,
    TELEPORT_KIND_LINK      = 2,
    TELEPORT_KIND_SPAWN     = 3,
    TELEPORT_KIND_RETURN    = 5
};

// The errors of the answer.
const WORD TELEPORT_ERROR_INVALID           = 2;

const WORD TELEPORT_ERROR_FAILED            = 3;

const WORD TELEPORT_ERROR_NO_GOLD           = 0x1C07;

const WORD TELEPORT_ERROR_UNKNOWN_KIND      = 0x1C0F;

const WORD TELEPORT_ERROR_HAS_CART          = 0x1C10;

const WORD TELEPORT_ERROR_CART_TOO_FAR      = 0x1C13;

const WORD TELEPORT_ERROR_TELEPORTING       = 0x1C14;

const WORD TELEPORT_ERROR_STRUCT_IN_WORLD   = 0x1C16;

const WORD TELEPORT_ERROR_BLOCKED           = 0x1C17;

const WORD TELEPORT_ERROR_TRIJOB            = 0x1C18;

const WORD TELEPORT_ERROR_FORTRESS          = 0x1C1D;

const WORD TELEPORT_ERROR_LEVEL             = 0x1C20;

const WORD TELEPORT_ERROR_NO_RETURN_POINT   = 0x1C21;

const WORD TELEPORT_ERROR_NOT_ALLOWED       = 0x1C2F;

const WORD TELEPORT_ERROR_WORLD_REFUSED     = 0x1C31;

// The interaction filters of the target (a NPC of the NPC kind / another object).
const DWORD TELEPORT_FILTER_NPCNPC = 0x146;

const DWORD TELEPORT_FILTER_OTHER = 0x30;

// The job block of QB_IsBlocked, the levels without a fee, the cart distance.
const DWORD QB_BLOCK_TELEPORT = 0x40000;

const BYTE TELEPORT_FREE_LEVEL = 20;

const BYTE TELEPORT_FREE_LEVEL2 = 10;

const double TELEPORT_MAX_CART_DISTANCE = 1000.0;

// The inventory slot of the job suit; the move mode of a teleport.
const int INVENTORY_SLOT_JOB_SUIT = 8;

const int MOVE_MODE_TELEPORT = 2;

// The answer of a refused request: the rest of the request is skipped first.
void SendTeleportError(CGObjPC* pPC, CMsg* pMsg, WORD wError)
{
    pMsg->SkipRemaining();
    pPC->SendError(MSG_TELEPORT_ANSWER, wError);
}

// The end of a teleport: the log, the event of the request and the answer 1.
void SendTeleportDone(CGObjPC* pPC, BYTE byKind, DWORD_PTR dwTargetID)
{
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 11, 3, 0);
    pPC->RaiseEvent2(0x26, byKind, (void*)dwTargetID);
    CMsg* pAnswer = pPC->AllocMsgForPeer(MSG_TELEPORT_ANSWER);
    BYTE byResult = 1;
    *pAnswer << byResult;
    pPC->SendMsgToPeer(pAnswer);
}

// The code name of the target teleport of a link.
inline const char* TeleLink_GetTargetName(const RefTeleLink* pLink)
{
    return pLink->pTargetTeleport->CodeName128.c_str();
}

// The region (+0x84) and the position (+0x88) of an object.
inline const WORD* Obj_Region(const void* pObj)
{
    return &((const CGObj*)pObj)->m_WorldContext.m_Place.wRegionID;
}

inline const Vector3* Obj_Pos(const void* pObj)
{
    return (const Vector3*)&((const CGObj*)pObj)->m_WorldContext.m_Place.x;
}

}  // namespace

CPCClientConfig::CPCClientConfig()
    : m_dwValue(0), m_pValueRecord(NULL)
{
    for (int i = 0; i < 3; ++i)
    {
        m_aOptionW[i].wValue = 0;
        m_aOptionW[i].pRecord = NULL;
    }
    m_OptionB.byValue = 0;
    m_OptionB.pRecord = NULL;
}

CPCClientConfig::~CPCClientConfig()
{
    ReleaseRecords();
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjPC, NULL, NULL, &CGObjChar::classCGObjChar)

// The pool of the players (0xCD3A20). Its dynamic initializer, AllocItemBlock (sub_4F6530) and
// the other template members are those of BSLib/ChunkAllocator.h.
CChunkAllocatorST<CGObjPC> CGObjPC::s_Pool(NULL, 0, 500, "CGObjPC");

// ---------------------------------------------------------------------------------------------
// CGObjPC

// CGObjPC::ctor (0x4DE300): the members in offset order (their constructors), the bytes of the
// state block (+0x0F is 4), the chat limiter, the transform, the place +0x2284 (+0x228E is not
// set) and the state block as the life state of CGObj (+0x30).
CGObjPC::CGObjPC()
{
    memset(m_StateBlock.ab00, 0, sizeof(m_StateBlock.ab00));
    m_StateBlock.dw08 = 0;
    m_StateBlock.ab0C[0] = 0;
    m_StateBlock.ab0C[1] = 0;
    m_StateBlock.ab0C[2] = 0;
    m_StateBlock.ab0C[3] = 4;
    m_StateBlock.ab0C[4] = 0;
    m_StateBlock.ab0C[5] = 0;
    m_StateBlock.ab0C[6] = 0;
    m_StateBlock.ab0C[7] = 0;
    m_StateBlock.ab0C[8] = 0;

    m_ChatLimiter.by00 = 0;
    for (int i = 0; i < 2; ++i)
    {
        (&m_ChatLimiter.dwFirstShort)[i] = 0;
        (&m_ChatLimiter.byShortCount)[i] = 0;
    }
    m_ChatLimiter.dwBlockedUntil = 0;

    m_adw2188[0] = 0;
    m_adw2188[1] = 0;
    m_adw2188[2] = 0;

    m_Transform.fWalkSpeed = 0.0f;
    m_Transform.fRunSpeed = 0.0f;
    m_Transform.pRefObj = NULL;
    m_Transform.bFixedSpeed = 0;
    m_Transform.by05 = 0;
    for (int i = 0; i < 9; ++i)
        m_Transform.adwItem[i] = 0;

    m_fDropRate = 0.0f;
    m_Place2284.z = 0.0f;
    m_Place2284.dw00 = 0;
    m_Place2284.y = 0.0f;
    m_Place2284.dw04 = 0;
    m_Place2284.wRegionID = 0;
    m_Place2284.x = 0.0f;

    m_pLifeState = (BYTE*)&m_StateBlock;
}

// sub_4DDCC0 (slot 224, the same code in the vftables of the COS classes): CharID of the
// record (the DWORD +0x20), zero-extended.
__int64 CGObjPC::GetID64()
{
    return (unsigned int)PCRecord(m_pRecord)->CharID;
}

// CGObjPC::vf60 (0x4DDC50): NickName16 of the record.
const char* CGObjPC::GetNickName()
{
    return PCRecord(m_pRecord)->NickName16.c_str();
}

// CGObjPC::vf71 / vf72 (0x4DDC80 / 0x4DDC90): bytes 0x0F / 0x10 of the state block.
BYTE CGObjPC::GetJobState()
{
    return m_pLifeState[0x0F];
}

BYTE CGObjPC::GetTeleportState()
{
    return m_pLifeState[0x10];
}

// CGObjPC::vf143 .. vf145 (0x4DDD10 .. 0x4DDD30): the blocked operations (+0x217C). 143 / 144
// return what they leave in eax: the flag / its complement.
BOOL CGObjPC::QB_ForceBlockOperation(DWORD dwArg1)
{
    m_dw217C |= dwArg1;
    return dwArg1;
}

BOOL CGObjPC::QB_ReleaseBlockedJob(DWORD dwArg1)
{
    m_dw217C &= ~dwArg1;
    return ~dwArg1;
}

int CGObjPC::QB_IsBlocked(DWORD dwFlag)
{
    return (m_dw217C & dwFlag) != 0;
}

// CGObjPC::vf189 (0x4DDC70): sub_4FD760 on the COS manager.
int CGObjPC::IHaveMercenary()
{
    return m_COSManager.HasMercenary();
}

// CGObjPC::vf205 (0x4DDD00): RemainSkillPoint of the record.
int CGObjPC::GetRemainSkillPoint()
{
    return PCRecord(m_pRecord)->RemainSkillPoint;
}

// CGObjPC::vf213 (0x4DE2A0): back to s_Pool.
void CGObjPC::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjPC");
}

// CGObjPC::vf321 (0x4DDCD0): byte 0x0C of the state block is 2 or 1.
int CGObjPC::vf321()
{
    BYTE by = m_pLifeState[0x0C];
    return by == 2 || by == 1;
}

// CGObjPC::vf336 (0x4DDCA0): a ridden object (+0x1D18) and byte 0x0E of the state block 1.
int CGObjPC::IsRiding()
{
    if (!m_COSManager.m_pRide)
        return 0;
    return m_pLifeState[0x0E] == 1 ? 1 : 0;
}

// CGObjPC::vf351 (0x4DDCF0): CGStorage::ItemExists of the inventory from slot 13 (the slots
// after the equipment).
BOOL CGObjPC::InventoryHasItem()
{
    return m_Inventory.ItemExists(13);
}

// CGObjPC::vf374 (0x4DDD50): the timed job manager.
CTimedJobManager* CGObjPC::vf374()
{
    return &m_TimedJobMgr;
}

// CGObjPC::vf375 (0x4DDBA0): the COS with the ID (+0x0C of its entry), 0 without one.
INT_PTR CGObjPC::vf375(DWORD dwArg1)
{
    COSData* pEntry = m_COSManager.FindDataByCOSID(dwArg1);
    if (!pEntry)
        return 0;
    return (INT_PTR)pEntry->m_pCOS;
}

// sub_4DE260 (the factory's TypeID 1-1): a player from the pool, reset and in use.
CGObj* GObjPool_NewPC()
{
    return GObjPool_New(CGObjPC::s_Pool);
}

// ---------------------------------------------------------------------------------------------
// The blocks of CGObjPC

// sub_4DD8F0: the entries, then Reset.
PC_MAKESTUFF_STATE::PC_MAKESTUFF_STATE()
{
    for (int i = 0; i < 5; ++i)
    {
        aEntry[i].dwSlot = 0xFF;
        aEntry[i].dw4 = 0;
        aEntry[i].dw8 = 0;
    }
    Reset();
}

// sub_4DE6A0: only the two vectors are freed (the elements of the first stay).
PC_MAKESTUFF_STATE::~PC_MAKESTUFF_STATE()
{
}

void PC_MAKESTUFF_STATE::Reset()
{
    by00 = 0;
    by01 = 0;
    dw02 = 0;
    dw06 = 0;
    dw0A = 0;
    dw0E = 0;
    for (std::vector<PC_MAKESTUFF_ENTRY*>::iterator it = vecOwned.begin(); it != vecOwned.end(); ++it)
    {
        if (*it)
            ::operator delete(*it);
    }
    vecOwned.clear();
    vec22.clear();
    for (int i = 0; i < 5; ++i)
    {
        aEntry[i].dwSlot = 0xFF;
        aEntry[i].dw4 = 0;
        aEntry[i].dw8 = 0;
    }
}

// sub_4DDAE0: refused while the block lasts; the fourth message within 4 s or the sixth within
// 10 s blocks the chat for 10 s (and refuses that message). Both counters start their window
// at their first message.
BYTE PC_CHAT_LIMITER::Check()
{
    DWORD dwNow = GetTickCount();
    if (dwBlockedUntil >= GetTickCount())
        return 0;

    BYTE byShort = ++byShortCount;
    BYTE byLong = ++byLongCount;
    if (byShort == 1)
        dwFirstShort = dwNow;
    if (byLong == 1)
        dwFirstLong = dwNow;

    if (byShort == 4)
    {
        if (dwNow - dwFirstShort <= 4000)
        {
            dwBlockedUntil = dwNow + 10000;
            byShortCount = 0;
            byLongCount = 0;
            return 0;
        }
        byShortCount = 0;
        dwFirstShort = dwNow;
    }
    if (byLong >= 6)
    {
        if (dwNow - dwFirstLong <= 10000)
        {
            dwBlockedUntil = dwNow + 10000;
            byShortCount = 0;
            byLongCount = 0;
            return 0;
        }
        dwFirstLong = dwNow;
        byLongCount = 0;
    }
    return 1;
}

// sub_4DD5D0
BOOL CGObjRelationMgr::HasObserver(CObserver* pObserver)
{
    CPublisher::ObserverSet& set = m_Publisher.m_setObservers;
    return set.find(pObserver) != set.end();
}

CTimedJob* CTimedJobManager::FindThpCharParamJob()
{
    for (std::set<CTimedJob*>::iterator it = m_setJobs.begin();
         it != m_setJobs.end(); ++it)
    {
        CTimedJob* pEntry = *it;
        if (pEntry->GetRecord()->GetCategory() == TIMED_JOB_CHAR_PARAM &&
            pEntry->GetRecord()->GetData1() == (int)CHAR_PARAM_CODE_THP)
            return pEntry;
    }
    return NULL;
}

// The count byte is written as 0 and patched at its position (the low WORD of the write
// position) after the items.
void PC_TRANSFORM::Write(CByteStream* pStream) const
{
    pStream->Write<DWORD>(pRefObj->ID);
    WORD wTypeID = pRefObj->TypeID;
    if (!(wTypeID & 2) || (wTypeID & 0x1C) != 4 || (wTypeID & 0x60) != 0x20)
        return;

    pStream->Write<BYTE>(by05);
    WORD wCountPos = (WORD)pStream->m_nWritePos;
    BYTE byCount = 0;
    pStream->Write<BYTE>(0);
    for (int i = 0; i < 9; ++i)
    {
        DWORD dwItem = adwItem[i];
        if (dwItem)
        {
            pStream->Write<DWORD>(dwItem);
            ++byCount;
        }
    }
    pStream->m_pBuffer[wCountPos] = byCount;
}

const char* CGItem::GetRefParamDesc(int nIndex, CGObj* pItem)
{
    if (nIndex >= RefObjItem::PARAM_COUNT)
        return NULL;
    RefObjItem* pRef = (RefObjItem*)pItem->m_pRecord->m_pRefObj;
    if (!pRef)
        return NULL;
    return pRef->Params[nIndex].Desc.c_str();
}

void CGObj::PassTextToRecord(const char* pszText)
{
    // sub_4F9980 (record, string by value): the NickName16 column of the PC record.
    static_cast<CInstancePC*>(m_pRecord)->SetColumn(&InstancePCData::NickName16, std::string(pszText));
}

void CGame::AddPCName2(const char* pszName, CGObjPC* pPC)
{
    GamePCNameMap::iterator it = m_mapPCByName2.find(std::string(pszName));
    if (it == m_mapPCByName2.end())
        m_mapPCByName2.insert(GamePCNameMap::value_type(std::string(pszName), pPC));
}

void CGame::RemovePCName2(const char* pszName)
{
    GamePCNameMap::iterator it = m_mapPCByName2.find(std::string(pszName));
    if (it != m_mapPCByName2.end())
        m_mapPCByName2.erase(it);
}

unsigned __int64 PackBytes3Dword(const BYTE* pData)
{
    unsigned __int64 n = *(const DWORD*)(pData + 4);
    n = (n << 8) | pData[2];
    n = (n << 8) | pData[1];
    return (n << 8) | pData[0];
}

// sub_4DE0F0
BOOL CPackageItem::IsSingleScrap() const
{
    return m_pRef->m_vecAssignedScrapOfPackageItems.size() == 1;
}

// sub_4DE120
void CPackageItem::SetStockQuantity(short nQuantity)
{
    CInstanceShopItemStockQuantity* pRecord = GetStockRecord();
    if (!pRecord)
        return;
    DBRecord_SetColumn(pRecord, CInstanceShopItemStockQuantity::s_TableInfo,
                       pRecord->StockQuantity, nQuantity, 2);
    pRecord->m_qwDirty = 0;
}

// ---------------------------------------------------------------------------------------------
// Construction and destruction

// CGObjPC::dtor (0x4DE770): the members in reverse order (the compiler's code).
CGObjPC::~CGObjPC()
{
}

// sub_4DE9B0 (slot 0): CGObjChar::Reset, then every member of the player back to its start
// value; the interaction 5 is added and both chests are owned by the player again.
void CGObjPC::Reset()
{
    CGObjChar::Reset();
    m_nChestGold = 0;
    m_dw1CB0 = 0;
    AddAvailableInteraction(5);
    m_fExpRate = 1.0f;
    *(BYTE*)&m_dw1CB4 = 0;
    m_fSpRate = 1.0f;
    m_pParty = NULL;
    m_pGuildMember = NULL;
    m_dwTradeID = 0;
    m_pStall = NULL;
    m_pMessenger = NULL;
    m_pTrainingCamp = NULL;
    m_dwPartyMatchingID = 0;
    m_dwLostExp = 0;
    m_nLockCount = 0;
    // The block +0x2018 is packed: a BYTE, DWORDs at +01 / +05, then +0C / +10 / +14.
    BYTE* p2018 = (BYTE*)m_adw2018;
    *(DWORD*)(p2018 + 0x05) = 0;
    *(DWORD*)(p2018 + 0x01) = 0;
    p2018[0] = 0;
    m_adw2018[3] = 0;
    m_adw2018[4] = 0;
    m_dw22A0 = 0;
    m_dw1CD4 = 0;
    m_adw2018[5] = 0;
    m_dw203C = 0;
    m_dw2178 = 0;
    m_dw217C = 0;
    m_dw2180 = 0;
    m_dw2184 = 0;
    m_map2030.clear();
    m_StorageUpdate.Reset();
    m_adw2188[0] = 0;
    m_adw2188[1] = 0;
    m_adw2188[2] = 0;
    m_Transform.fWalkSpeed = 0.0f;
    m_Transform.fRunSpeed = 0.0f;
    m_Transform.pRefObj = NULL;
    m_Transform.bFixedSpeed = 0;
    m_Transform.by05 = 0;
    for (int i = 0; i < 9; ++i)
        m_Transform.adwItem[i] = 0;
    m_dw2300 = 0;
    memset(m_StateBlock.ab00, 0, sizeof(m_StateBlock.ab00));
    m_StateBlock.dw08 = 0;
    m_StateBlock.ab0C[0] = 0;
    m_StateBlock.ab0C[1] = 0;
    m_StateBlock.ab0C[2] = 0;
    m_StateBlock.ab0C[3] = 4;
    m_StateBlock.ab0C[4] = 0;
    m_StateBlock.ab0C[5] = 0;
    m_StateBlock.ab0C[6] = 0;
    m_StateBlock.ab0C[7] = 0;
    m_StateBlock.ab0C[8] = 0;
    m_dw21D4 = 0;
    m_bTalking = 0;
    m_vec2200.clear();
    m_fDropRate = 0.0f;
    m_dw229C = 0;
    m_BuyBackList.Clear();
    m_pRecord21D8 = NULL;
    m_byFreeBattleTeam = 0;
    m_Chest.m_pOwner = this;
    m_GuildChest.m_pOwner = this;
}

// CGObjPC::vf214 (0x4DEC10): every member block lets its content go (the COS, the potions, the
// chest, quests, spots, timed jobs, the static avatar, the chat limiter, the trijob, the guild
// chest, the look, the make-stuff block, the client config, the whispers, the buy-back list ..).
// The chest info record goes back to its table (a missing table is logged), then
// CGObjChar::Release.
void CGObjPC::Release()
{
    m_COSManager.Release();
    m_PotionRecovery.Clear();
    m_Chest.Clear();
    m_QuestManager.Clear();
    m_SpotManager.Clear();
    m_TimedJobMgr.Clear();
    m_StaticAvatar.Release();

    m_ChatLimiter.by00 = 0;
    for (int i = 0; i < 2; ++i)
    {
        (&m_ChatLimiter.dwFirstShort)[i] = 0;
        (&m_ChatLimiter.byShortCount)[i] = 0;
    }
    m_ChatLimiter.dwBlockedUntil = 0;

    m_Trijob.Release();
    m_GuildChest.Clear();
    m_nGuildChestGold = 0;
    ClearTalkMenu();

    m_Transform.fWalkSpeed = 0.0f;
    m_Transform.fRunSpeed = 0.0f;
    m_Transform.pRefObj = NULL;
    m_Transform.bFixedSpeed = 0;
    m_Transform.by05 = 0;
    for (int i = 0; i < 9; ++i)
        m_Transform.adwItem[i] = 0;

    m_vec21F0.clear();
    m_vec2200.clear();
    m_MakeStuff.Reset();
    m_ClientConfig.ReleaseRecords();
    m_Block1F40.Clear();
    m_WhisperMgr.Release();
    m_BuyBackList.Clear();
    m_fDropRate = 0.0f;
    m_dw229C = 0;

    if (m_pRecord21D8)
    {
        if (!g_pShardDB)
            BSAssertFail();
        CDBTable* pTable = g_pShardDB->GetTable(SHARDDB_SLOT_CHEST_INFO);
        if (pTable)
            ((CDBTable*)pTable)->FreeRecord(m_pRecord21D8);
        else
            LogPrintf(0x2000000,
                      "Can't find ChestInfo's OwnerTable to delete(PermanentData is not NULL)!");
        m_pRecord21D8 = NULL;
    }

    ReleaseTokens();
    DeleteAlchemyMeritOps();
    m_OpenMarketAgent.Clear();
    m_Block22C0.Release();
    CGObjChar::Release();
}

// ---------------------------------------------------------------------------------------------
// The play time

// sub_4DEE90 (player in esi, the WORD of the 0x7803 request pushed): below the first hour of the
// meter rate the drop rate (+0x2280) is 1.0, below the second 0.5, else 0.
void CGObjPC::SetEnterGameValue(WORD wValue)
{
    BYTE* pHours = MeterRateConfig_GetStatic();
    int nStep;
    if (wValue > 3600 * pHours[0])
        nStep = (wValue > 3600 * pHours[1]) + 1;
    else
        nStep = 0;
    switch (nStep)
    {
    case 0:
        m_fDropRate = 1.0f;
        break;
    case 1:
        m_fDropRate = 0.5f;
        break;
    case 2:
        m_fDropRate = 0.0f;
        break;
    default:
        BSAssertFail();
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Leaving the world

// sub_4DEF00 (player in eax; CGObjPC::vf222, sub_4DEF90, sub_50EF70): the open trade is closed
// (error 0x182B), the stall closed (0x3C15 for its owner) and an open market search (state
// byte 6 is 9) ended.
void CGObjPC::CloseTradeAndStall()
{
    if (m_dwTradeID)
    {
        GetSingleton_CTradeMgr()->CloseTradeSession(m_dwGameID, m_dwTradeID, 0x182B);
        m_dwTradeID = 0;
    }
    if (m_pStall)
    {
        if (IsFMarketOwner() == 1)
            CloseOwnFMarket(0x3C15);
        else
            LeaveFMarket();
        m_pStall = NULL;
    }
    if (m_pLifeState[PC_STATE_TRADE] == 9)
        EndOpenMarketSearch();
}

// sub_4DEF90 (player in eax, reason in bl; sub_4DF050): the guild value +0x2184 given back, the
// party left (mode 3, 1 for reason 4), the guild member and the training camp let go, slot 157
// (12, 0) and the COS follow.
void CGObjPC::LeaveWorldMembers(BYTE byReason)
{
    if ((int)m_dw2184 > 0 && m_pGuildMember)
    {
        GetSingleton_CGuildManager();
        CGuild::GatherSkillPoints(this, (int)m_dw2184);
        m_dw2184 = 0;
    }
    LeaveParty(2 * (byReason != 4) + 1);
    m_pParty = NULL;
    GetSingleton_CGuildManager();
    GuildSub5C6080();
    m_pGuildMember = NULL;
    NotifyTrainingCampExpBuff(1);
    NotifyTrainingCampBuffs(1);
    GetSingleton_CTrainingCampManager();
    TrainingCampSub5DEE80();
    m_pTrainingCamp = NULL;
    CloseTradeAndStall();
    BackupData(12, 0);
    m_COSManager.RemoveAll(byReason);
}

// sub_4E0050 (player in edx, reason pushed; sub_4DF050): byte 0x11 becomes 2 / 3 / 5 (reason 2,
// 3, other) and the command source unregisters. 0 (asserted) without a command source, else 1.
int CGObjPC::ReleaseCmdSource(BYTE byReason)
{
    if (!m_pCmdSource)
    {
        BSAssertFail();
        return 0;
    }
    BYTE byState;
    if (byReason == 2)
        byState = 2;
    else if (byReason == 3)
        byState = 3;
    else
        byState = 5;
    SetStateByte11(byState);
    m_pCmdSource->Unregister();
    return 1;
}

// sub_4DF050 (player in ecx, reason pushed; AQ_StorageUpdater::vf07, CGObjChar::vf382 / vf385,
// CloseTradeSession, Exchange, SellFMarketItem, sub_417A80, sub_417B30): a player in the world
// (byte 0x11 is 1 or 4) leaves: the inventories are checked (logged), a battle arena world
// ends his game (reason 4), the open market is let go, the place to log in again is saved
// (the return point of a dead player, the current place for reason 4, both only in a world one
// can return to on layer 1), the members leave, the life state becomes 3, the record is marked
// dirty (group 6) when it is clean, and the command source unregisters. Then sub_5D7580 of the
// messenger manager.
void CGObjPC::Disconnect(int nReason)
{
    BYTE byReason = (BYTE)nReason;
    BYTE byState = m_pLifeState[PC_STATE_11];
    if (byState == 1 || byState == 4)
    {
        if (!m_Inventory.CheckEquipsetIntegrity())
            LogPrintf(0x2000000, " CheckEquipsetIntegrity is failed!!!");
        if (!m_AvatarInventory.CheckAvatarsetIntegrity())
            LogPrintf(0x2000000, " CheckAvatarsetIntegrity is failed!!!");

        if (byReason == 4)
        {
            CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
            if (pMgr->Sub5F6C90(WorldLayerOf(this)))
                (GetSingleton_CBattleArenaManager())->OnMemberEvent(this, (BYTE)4);
        }

        EndOpenMarketSearch();
        m_OpenMarketAgent.Clear();

        if (GetLifeState() == 2)
        {
            if (GetSingleton_CGameWorldMgr()->CanReturnTo(m_WorldContext.m_wWorldID) == 1 &&
                m_WorldContext.m_wLayerID == 1)
            {
                Vector3 vPos = { 0.0f, 0.0f, 0.0f };
                WORD wRegion = 0;
                DWORD dwWorld = 0;
                GetReturnPoint(&wRegion, &vPos, &dwWorld);
                PCRecord(m_pRecord)->SetColumn(&InstancePCData::WorldID, (short)dwWorld);
                PCRecord(m_pRecord)->SetColumn(&InstancePCData::LatestRegion, (short)wRegion);
                (PCRecord(m_pRecord))->SetPosition(&vPos);
            }
        }
        else if (byReason == 4)
        {
            if (GetSingleton_CGameWorldMgr()->CanReturnTo(m_WorldContext.m_wWorldID) == 1 &&
                m_WorldContext.m_wLayerID == 1)
            {
                CInstancePC* pRec = PCRecord(m_pRecord);
                pRec->SetColumn(&InstancePCData::LatestRegion,
                                (short)m_WorldContext.m_wRegionID);
                (PCRecord(m_pRecord))->SetPosition(&m_WorldContext.m_vPos);
                PCRecord(m_pRecord)->SetColumn(&InstancePCData::WorldID,
                                                    (short)m_WorldContext.m_wWorldID);
            }
        }

        LeaveWorldMembers(byReason);
        SetLifeState(3, 0xFF, 0.0f);
        CDBRecord* pRecord = m_pRecord;
        if (pRecord->m_qwDirty == 0)
            pRecord->m_qwDirty |= 0x40;
        if (byReason != 2 && byReason != 3 && byReason != 4)
            BSAssertFail();
        ReleaseCmdSource(byReason);
    }
    GetSingleton_CMessengerMgr()->Logout(this);
}

// GObjPC_Enter.cpp: the end of the world entry of a player (CGame::EnterWorld, slot 391): the
// two-handed weapon taken off a shield, the loaded COS, the enter-world event, the guild, the
// training camp buffs, the siege fortress notices (0x385F) and the silk query.

// ---------------------------------------------------------------------------------------------
// The siege fortress notices (0x385F)

// sub_4E04D0 (player in ebx; CGObjPC::vf391): the fortress data of the player's guild.
void CGObjPC::SendFortressGuildInfo()
{
    CMsg* pMsg = AllocMsgForPeer(0x385F);
    CMsgStream stream(pMsg);
    CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
    pMgr->WriteGuildInfo(&stream, GetGuildID());
    stream.Detach(pMsg);
    SendMsgToPeer(pMsg);
}

// sub_4E05A0 (player in ebx, fortress pushed; CGObjPC::vf391): sent only when the manager wrote
// something, else the message goes back to the network engine.
void CGObjPC::SendFortressInfoA(DWORD dwFortress)
{
    CMsg* pMsg = AllocMsgForPeer(0x385F);
    CMsgStream stream(pMsg);
    BOOL bWritten = GetSingleton_CSiegeFortressMgr()->WriteFortressOwnerState(&stream,
                                               dwFortress, this);
    stream.Detach(pMsg);
    if (bWritten)
        SendMsgToPeer(pMsg);
    else
        g_pBSNet->ReleaseMsg(pMsg);
}

// sub_4E0680 (player in ebx, fortress pushed; CGObjPC::vf391 while a siege runs): always sent.
void CGObjPC::SendFortressInfoB(DWORD dwFortress)
{
    CMsg* pMsg = AllocMsgForPeer(0x385F);
    CMsgStream stream(pMsg);
    GetSingleton_CSiegeFortressMgr()->WriteFortressGuildList(&stream, dwFortress);
    stream.Detach(pMsg);
    SendMsgToPeer(pMsg);
}

// sub_4E0750 (player in ebx, fortress pushed; CGObjPC::vf391 while a siege runs): as
// CGObjPC::SendFortressInfoA with the player passed to the manager.
void CGObjPC::SendFortressInfoC(DWORD dwFortress)
{
    CMsg* pMsg = AllocMsgForPeer(0x385F);
    CMsgStream stream(pMsg);
    BOOL bWritten = GetSingleton_CSiegeFortressMgr()->WriteFortressBattleRecord(this, &stream,
                                               dwFortress);
    stream.Detach(pMsg);
    if (bWritten)
        SendMsgToPeer(pMsg);
    else
        g_pBSNet->ReleaseMsg(pMsg);
}

// ---------------------------------------------------------------------------------------------
// The world entry

// sub_4DF6B0 (__stdcall; CGame::EnterWorld): a two-handed weapon (a bow, a crossbow, or a weapon
// of the TypeID groups 0x2000 / 0x2800) next to a shield is moved into the first empty slot from
// 13 (operation 0 from slot 7, through slot 386); the loaded COS are spawned, the event 23 of
// kind 1 fired, slot 81 (30, 0, 0) and slot 323 (1).
void CGObjPC::OnEnteredWorld()
{
    CGItem* pWeapon = m_Inventory.GetItem(6);
    CGItem* pShield = m_Inventory.GetItem(7);
    if (pWeapon && pShield)
    {
        BOOL bBow = pWeapon->IsBow();
        BOOL bCrossBow = pWeapon->IsCrossBow();
        BOOL bTwoHanded = FALSE;
        if (pWeapon->IsWeapon())
        {
            WORD wTypeID;
            if ((*pWeapon->GetTID(&wTypeID) & 0xF800) == 0x2000)
            {
                bTwoHanded = TRUE;
            }
            else
            {
                WORD wTypeID2;
                if ((*pWeapon->GetTID(&wTypeID2) & 0xF800) == 0x2800)
                    bTwoHanded = TRUE;
            }
        }
        if ((bBow || bCrossBow || bTwoHanded) && pShield->IsShield())
        {
            BYTE bySlot = m_Inventory.FindFirstEmptySlot(13);
            if (bySlot == 0xFF)
            {
                LogPrintf(0x2000001,
                          "Char[%s] disarmed 2-hands weapon, but there are no empty slot!",
                          GetCharName());
            }
            else
            {
                STORAGE_UPDATE update;
                update.m_byOperation = 0;
                update.m_bySrcSlot = 7;
                update.m_bySlot = bySlot;
                update.m_wCount = 1;
                CMsg msg;
                msg.Reset(0);
                update.Write(&msg, 0);
                StorageOperation((DWORD_PTR)&msg);
            }
        }
    }

    m_COSManager.SpawnLoaded();
    if (m_EventHandlers.IsEventBlocked(1, 23) != TRUE)
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        m_EventHandlers.Fire(1, 23, &arg);
    }
    RaiseEvent2(30, 0, NULL);
    NotifyRelations(1);
}

// CGObjPC::vf391 (0x4DF9E0; the name of the CGObjChar slot is kept): the player is in the world.
// 0 (asserted) without a command source, or when the camp buff of slot 0 of a leader is gone
// (asserted only without the member record). Else 1 after CGObjChar's slot 391.
int CGObjPC::OnTownGuardCreated()
{
    if (!m_pCmdSource)
    {
        BSAssertFail();
        return 0;
    }
    m_SkillBlock.EngagePassiveSkills();
    SetStateByte11(1);
    m_pCmdSource->Register();
    SendCharStats();
    if (IsGM())
    {
        SetBodyMode(4, 0xFF, 0.0f, 0);
    }
    else
    {
        CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos;
        CGameWorld* pWorld = pMgr->FindWorld(*(const WORD*)GetWorldID(&pos));
        if (pWorld)
        {
            SetBodyMode(2, 0, pWorld->GetEntryUntouchableTime(), 0);
        }
        else
        {
            BSAssertFail();
            SetBodyMode(2, 0, 6.0f, 0);    // flt_B45B78
        }
    }

    // The guild of the record: the member, 0x34B3, the guild data (0x3101 in parts), 0x34B4, the
    // alliance (0x3102), 0x3109 and the guild notice (sub_4EA2F0).
    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    if (pRecord->GuildID)
    {
        CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pRecord->GuildID);
        if (pGuild)
        {
            pGuild->AttachPC(this);
            SendMsgToPeer(AllocMsgForPeer(0x34B3));
            g_PCDataBuffer.m_nWritePos = 0;
            g_PCDataBuffer.m_nReadPos = 0;
            CMsgStream& stream = g_PCDataStream;
            stream.AttachBuffer(&g_PCDataBuffer);
            pGuild->Serialize(&stream, 0xFF);
            stream.DetachBuffer(&g_PCDataBuffer);
            SendBufferSplit(&g_PCDataBuffer, 0x3101);
            SendMsgToPeer(AllocMsgForPeer(0x34B4));
            CGuildManager* pGuildMgr = GetSingleton_CGuildManager();
            void* pAlliance = pGuildMgr->FindAlliance(pGuild->GetAllianceIDChecked());
            if (pAlliance)
            {
                CMsg* pMsg = AllocMsgForPeer(0x3102);
                ((CAlliance*)pAlliance)->WriteToMsg(pMsg);
                SendMsgToPeer(pMsg);
            }
            if (pGuild->GetByte44() > 0)
            {
                CMsg* pMsg = AllocMsgForPeer(0x3109);
                pGuild->WriteHostileWars(pMsg);
                SendMsgToPeer(pMsg);
            }
            SendGuildInfo();
        }
    }

    // The training camp: its data (0x3C81), the leader step, the member, and the buffs of type 4
    // with a donor (0xB483: 1, the count, then minutes left of 1440, donor, points; an expired
    // buff is ended through sub_4E4580 kind 5).
    CTrainingCampCommon* pCamp = GetSingleton_CTrainingCampManager()->FindCampByCharID(
        ((CInstancePC*)m_pRecord)->CharID);
    if (pCamp)
    {
        static_cast<CTrainingCamp*>(pCamp)->AttachPC(this);
        CMsg* pMsg = AllocMsgForPeer(0x3C81);
        pCamp->WriteToMsg(pMsg, 0xFF);
        SendMsgToPeer(pMsg);
        if (pCamp->IsMemberLeader((DWORD)GetID64()) == 1)
            static_cast<CTrainingCamp*>(pCamp)->RefreshLeaderHonorBuffs();
        static_cast<CTrainingCamp*>(pCamp)->ReloadMemberBuffs(((CInstancePC*)m_pRecord)->CharID);
        TrainingCampMember* pMember = pCamp->FindMember((DWORD)GetID64());
        if (pMember && pMember->m_pRecord)
        {
            int nCount = pMember->CountDonorBuffs();
            if (nCount == -1)
            {
                LogPrintf(0x2000000, "Invalid Buff Count! (CharID:%d)", GetID64());
            }
            else if (nCount > 0)
            {
                CMsg* pBuffMsg = AllocMsgForPeer(0xB483);
                BYTE abHead[2];
                abHead[1] = (BYTE)nCount;
                abHead[0] = 1;
                pBuffMsg->WriteBytes(&abHead[0], 1);
                pBuffMsg->WriteBytes(&abHead[1], 1);
                int nWritten = 0;
                // BUG(GS-671): the loop runs while the index is <= the size (at() throws
                // out_of_range when the count is not reached inside the vector).
                for (DWORD i = 0;; )
                {
                    TrainingCampMemberBuffData* pBuff = pMember->m_vecBuff.at(i);
                    CInstanceTrainingCampBuffStatus* pBuffRec = pBuff->m_pRecord;
                    if (pBuffRec->BuffType == 4 && pBuffRec->DonorCharID)
                    {
                        TIMESTAMP_STRUCT start = pBuffRec->StartingTime;
                        LONG nMinutes = Timestamp_GetSpanToNow(2, &start);
                        int nLeft;
                        if (nMinutes < 1440)
                            nLeft = 1440 - nMinutes;
                        else
                            nLeft = 0;
                        pBuffRec = pBuff->m_pRecord;
                        pBuffMsg->WriteBytes(&nLeft, 4);
                        pBuffMsg->WriteBytes(&pBuffRec->DonorCharID, 4);
                        pBuffMsg->WriteBytes(&pBuffRec->RemainBuffPoint, 4);
                        if (nLeft <= 0)
                            UpdateTrainingCampExpBuff(5, 0, pBuff->m_pRecord->DonorCharID);
                        if (nCount == ++nWritten)
                            break;
                    }
                    ++i;
                    if (i > (DWORD)pMember->m_vecBuff.size())
                        break;
                }
                SendMsgToPeer(pBuffMsg);
            }

            // A member with a buff of type 1 / 2: the buff of slot 0 (1 while minutes are left,
            // else 7) through sub_4E4410.
            if (pMember->m_dwBuffType12 == 1)
            {
                if (!pMember->m_pRecord)
                {
                    BSAssertFail();
                    return 0;
                }
                TrainingCampMemberBuffData* pFirst = pMember->GetSaveUpBuff();
                if (!pFirst || !pFirst->m_pRecord)
                    return 0;
                TIMESTAMP_STRUCT start = pFirst->m_pRecord->StartingTime;
                LONG nMinutes = Timestamp_GetSpanToNow(2, &start);
                int nLeft;
                if (nMinutes < 1440)
                    nLeft = 1440 - nMinutes;
                else
                    nLeft = 0;
                Sub4E4410(nLeft > 0 ? 1 : 7);
            }
        }
    }

    // The siege fortress notices.
    SendFortressGuildInfo();
    GOBJ_POSITION pos;
    if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(*(const DWORD*)GetWorldID(&pos)))
    {
        GOBJ_POSITION pos2;
        GetSingleton_CGameWorldMgr()->Sub5F88C0(*(const DWORD*)GetWorldID(&pos2),
                                                this);
        CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos3;
        DWORD dwFortress = pMgr->OnLoginInSiegeWorld(*(const WORD*)GetWorldID(&pos3));
        SendFortressInfoA(dwFortress);
        // The manager is asserted; the asm does not pass it (ecx is not set).
        if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        {
            SendFortressInfoB(dwFortress);
            SendFortressInfoC(dwFortress);
        }
    }

    // The silk of the player (AQ_GDBSelector).
    AQ_GDBSelector* pJob = AQ_GDBSelector::Alloc();
    if (pJob->Init(GetJID()) == 1)
    {
        CMainProcess* pMain = GetSingleton_CMainProcess();
        pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[0]);
    }
    else
    {
        pJob->ReturnToPool();
    }

    m_TimedJobMgr.Start();
    m_Block1F40.OnEnterWorld();
    SendTrijobState(0x51);
    NotifyClientAPIconStatus();
    CGObjChar::OnTownGuardCreated();
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The state bytes

// sub_4E0B20 (value in bl, player in esi; AJStateChanger::vf02, CGObjPC::vf171, sub_4E1120,
// sub_4E9C40): the job state (byte 0x0F); the COS follow (kind 1) when it changes.
void CGObjChar::SetJobState(BYTE byValue)
{
    CGObjPC* pPC = AsPC(this);
    if (byValue == pPC->GetJobState())
        return;
    pPC->m_pLifeState[PC_STATE_JOB] = byValue;
    pPC->m_COSManager.SendOwnerState(1);
}

// sub_4E0B50 (player in eax, target data in edi; the teleport state, the delay, the target kind
// pushed): the teleport state (byte 0x10) changes and the state message (kind 11) goes out;
// with a state below 4 a teleport job runs after the delay (at least 0.1 s). With the state
// already set, target data of kind 5 (AJ_TARGET_POINT) is freed.
void CGObjChar::SetTeleportState(DWORD_PTR dwData, BYTE b2, BYTE b3, float f, DWORD dw)
{
    CGObjPC* pPC = AsPC(this);
    void* pTarget = (void*)dwData;
    if (b2 == pPC->GetTeleportState())
    {
        if (dw == AJ_TARGET_POINT && pTarget)
            free(pTarget);
        return;
    }

    pPC->SendStateChange(11, b2);
    pPC->m_pLifeState[PC_STATE_TELEPORT] = b2;
    if (!(f > 0.000001f))
        f = 0.1f;
    if (b3 >= 4)
        return;
    if (!(f > 0.0f))
        BSAssertFail();
    AJStateChanger* pJob = AJStateChanger::New(pPC);
    pJob->m_fTimer = f;
    pJob->m_byType = AJ_STATE_TELEPORT;
    pJob->m_byValue = b3;
    pJob->m_nTarget = (int)dw;
    pJob->m_pTarget = pTarget;
    pPC->m_AsyncJobMgr.AddJob(pJob);
}

// sub_4E0C10 (player in eax, value in cl; AJStateChanger::vf02, CGObjPC::vf391, sub_4E0050,
// sub_50EF70): byte 0x11.
void CGObjChar::SetStateByte11(BYTE byValue)
{
    BYTE* pState = m_pLifeState;
    if (pState[PC_STATE_11] != byValue)
        pState[PC_STATE_11] = byValue;
}

// sub_4E0C20 (player in eax, value in bl; CGObjPC::vf171): byte 0x12; a change stops the move
// first.
void CGObjPC::SetStateByte12(BYTE byValue)
{
    if (m_pLifeState[PC_STATE_12] == byValue)
    {
        m_pLifeState[PC_STATE_12] = byValue;
        return;
    }
    StopMove(GetMoveAngle(), 1);
    m_pLifeState[PC_STATE_12] = byValue;
}

// sub_4E0C60 (__stdcall; AJStateChanger::vf02, CGObjChar::vf377 / vf383, CGObjPC::vf322 /
// vf386, sub_4E1DF0, sub_51B7B0, sub_524950): byte 0x13. Set: a job of type 14 for 10 s.
// Cleared: the storage update is reset and a running job of type 14 is removed with the
// 0x3042 notice (game ID, the job's target byte) to the region.
void CGObjChar::SetStateByte13(BYTE byValue)
{
    CGObjPC* pPC = AsPC(this);
    if (byValue == pPC->m_pLifeState[PC_STATE_13])
        return;
    if (byValue)
    {
        AJStateChanger* pJob = AJStateChanger::New(pPC);
        pJob->m_fTimer = 10.0f;
        pJob->m_byType = AJ_STATE_PC_BYTE13;
        pJob->m_byValue = 0;
        pJob->m_nTarget = 0;
        pJob->m_pTarget = NULL;
        pPC->m_AsyncJobMgr.AddJob(pJob);
        pPC->m_pLifeState[PC_STATE_13] = byValue;
        return;
    }

    pPC->m_StorageUpdate.Reset();
    AJStateChanger* pJob = (AJStateChanger*)pPC->m_AsyncJobMgr.FindJob(AJ_STATE_PC_BYTE13);
    if (pJob && pJob->m_fTimer > 0.0f)
    {
        CMsg* pMsg = GameMsg_Alloc(0x3042);
        BYTE byTarget = (BYTE)pJob->m_nTarget;
        pPC->m_AsyncJobMgr.RemoveJob(AJ_STATE_PC_BYTE13, AJ_STATE_PC_BYTE13, 0);
        pMsg->WriteBytes(&pPC->m_dwGameID, 4);
        pMsg->WriteBytes(&byTarget, 1);
        CGObj::SendToRegion(pPC, pMsg);
    }
    pPC->m_pLifeState[PC_STATE_13] = byValue;
}

// sub_4E0D50 (player in edi, target pushed; sub_51B7B0): byte 0x13 becomes 2 with a job of type
// 14 for 10 s (target kind 2, the target).
void CGObjPC::StartState13Job(void* pTarget)
{
    if (m_pLifeState[PC_STATE_13] == 2)
        return;
    AJStateChanger* pJob = AJStateChanger::New(this);
    pJob->m_fTimer = 10.0f;
    pJob->m_byType = AJ_STATE_PC_BYTE13;
    pJob->m_byValue = 0;
    pJob->m_nTarget = 2;
    pJob->m_pTarget = pTarget;
    m_AsyncJobMgr.AddJob(pJob);
    m_pLifeState[PC_STATE_13] = 2;
}

// sub_4E0DB0 (player in eax, value in dl; CGObjPC::vf171): byte 0x14.
void CGObjPC::SetStateByte14(BYTE byValue)
{
    m_pLifeState[PC_STATE_14] = byValue;
}

// ---------------------------------------------------------------------------------------------
// Creation

// CGObjPC::vf212 (0x4E0DC0): the character object from the record and the loaded data
// (dwArg4: the message of the world entry, dwArg5: the PCData). A negative experience offset is
// logged and set to 0. Every member block takes its records; the world records go to the world
// context; the position is read from the message; the inventories are checked (a failure
// disconnects the player, reason 4). The chest info record is taken from the data. FALSE on any
// failure.
BOOL CGObjPC::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                         DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    CMsg* pMsg = (CMsg*)dwArg4;
    PCData* pData = (PCData*)dwArg5;

    if (!CGObjChar::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;

    CInstancePC* pPCRecord = PCRecord(m_pRecord);
    if (pPCRecord->ExpOffset < 0)
    {
        LogPrintf(0x1000000,
                  "%s: PC::Create() ExpOffset is minus!!!!: ExpOffset: %I64d [CurLvl: %d, MaxLvl: "
                  "%d]",
                  GetCharName(), pPCRecord->ExpOffset, (int)pPCRecord->CurLevel,
                  (int)pPCRecord->MaxLevel);
        PCRecord(m_pRecord)->SetColumn(&InstancePCData::ExpOffset, 0);      // group 2
    }

    if (!m_SkillBlock.LoadPCSkills(&pData->m_listSkill, this, &pData->m_listSkillMastery))
        return FALSE;
    ReadMoveState(pMsg);
    // CGObjPC::SetField_0x10 (0x5797D0): the spot manager's owner (+0x10).
    m_SpotManager.SetOwner(this);
    // CTJ_PenaltyKeeper::SetField_0x0 (0x9753F0): the owner of the block +0x1F40 (+0x00).
    m_Block1F40.m_pOwner = this;

    if (!m_Block22C0.Init(this, &pData->m_listCollectionBook))
    {
        LogPrintf(0x2000000, "Create CollectionBook manager failed!! (CharID : %d)", GetID64());
        return FALSE;
    }
    if (!m_QuestManager.Init(this, &pData->m_listQuest) ||
        !m_TimedJobMgr.Init(this, &pData->m_listTimedJob) ||
        !m_StaticAvatar.Take(&pData->m_listStaticAvatar, (DWORD_PTR)this) ||
        !m_Trijob.Init(this, pData->m_pTrijob, pData->m_pSafeTrade))
    {
        return FALSE;
    }

    m_ClientConfig.Load((ClientConfigRecordList*)&pData->m_listClientConfig,
                        PCRecord(pRecord)->CharID);
    if (pData->m_listGameWorldData.size())
    {
        m_WorldContext.AddInstanceData(
            (std::list<CCharInstanceGameWorldData*>*)&pData->m_listGameWorldData);
        pData->m_listGameWorldData.clear();
    }

    std::vector<CharData>* pvecCharData = &pData->m_vecCharData;
    if (!m_COSManager.Initialize(this, pvecCharData))
        return FALSE;

    InitParams();
    UpdateExpRates();
    m_WorldContext.Read(pMsg);
    PostInitialize();
    for (int i = 1; i <= 3; ++i)
    {
        IBindingOptionOP* pOP = GetBindingOptionOP(i);
        if (pOP)
            pOP->Init(this);
    }

    m_Inventory.RefreshEquipParamEntryForPC(0);
    m_Inventory.RefreshEngagedCOSItem(pvecCharData);
    m_AvatarInventory.RefreshEquipParamEntryForPC(0);

    // A new day since the last logout clears the daily PK count.
    TIMESTAMP_STRUCT tsNow;
    GM_GetLocalTimestamp(&tsNow);
    CInstancePC* pRec = PCRecord(m_pRecord);
    if (tsNow.year != pRec->LastLogout.year || tsNow.month != pRec->LastLogout.month ||
        tsNow.day != pRec->LastLogout.day)
    {
        pRec->SetColumn(&InstancePCData::DailyPK, 0);         // group 9
    }

    InitStates();
    m_PotionRecovery.Init(this);
    if (!m_Inventory.CheckEquipsetIntegrity())
    {
        LogPrintf(0x2000001, "CheckEquipsetIntegrity() failed while Creating PC (CharID : %d)",
                  GetID64());
        Disconnect(4);
        return FALSE;
    }
    if (!m_AvatarInventory.CheckAvatarsetIntegrity())
    {
        LogPrintf(0x2000001, "CheckAvatarsetIntegrity() failed while Creating PC (CharID : %d)",
                  GetID64());
        Disconnect(4);
        return FALSE;
    }

    m_WhisperMgr.Init(this, PCRecord(pRecord)->CharID);
    m_byHwanLevel = PCRecord(m_pRecord)->HwanLevel;
    if (!pData->m_pChestInfo)
        return FALSE;
    m_pRecord21D8 = pData->m_pChestInfo;
    pData->m_pChestInfo = NULL;
    if (!m_Inventory.AttachLinkedStorageToItem((DWORD_PTR)pData))
        return FALSE;
    return CreateAlchemyMeritOps() != 0;
}

// sub_4E1120 (player in edi; CGObjPC::vf212): an empty HP / MP of the record becomes 40 % of
// the maximum (params 3 / 4). The PK state: 2 with penalty points, else 1 while the map +0x2030
// has entries; a PK count without the penalty service (kind 2) is logged and turned into one
// penalty point and state 2. The job state starts at 4 and follows the job suit of slot 8.
void CGObjPC::InitStates()
{
    CInstancePC* pRec = PCRecord(m_pRecord);
    if (!pRec->GetHP())
        PCRecord(m_pRecord)->SetHP((int)(GetParam(3) * EMPTY_RECORD_HPMP_RATE));
    if (!PCRecord(m_pRecord)->GetMP())
        PCRecord(m_pRecord)->SetMP((int)(GetParam(4) * EMPTY_RECORD_HPMP_RATE));

    if (PCRecord(m_pRecord)->PKPenaltyPoint > 0)
    {
        SetPKState(2);
    }
    else
    {
        SetPKState(m_map2030.size() != 0 ? 1 : 0);
        if (PCRecord(m_pRecord)->TotalPK > 0)
        {
            if (!vf374()
                || !vf374()->HasJobOfCategory(TIMED_JOB_PENALTY))
            {
                LogPrintf(0x2000001, "kek! Penalty ( record empty ) -_-; [ID: %s]",
                          GetCharName());
                CInstancePC* pPCRec = PCRecord(m_pRecord);
                pPCRec->SetColumn(&InstancePCData::PKPenaltyPoint, 1);   // group 9
                SetPKState(2);
            }
        }
    }

    SetJobState(4);
    CGItem* pSuit = m_Inventory.GetItem(8);
    if (!pSuit || !GObj_Cast(pSuit)->IsJobSuit())
        return;
    if (GObj_Cast(pSuit)->IsTraderSuit())
        SetJobState(1);
    else if (GObj_Cast(pSuit)->IsJobSuitType2())
        SetJobState(2);
    else if (GObj_Cast(pSuit)->IsJobSuitType3())
        SetJobState(3);
}

// ---------------------------------------------------------------------------------------------
// The expansion of the inventory

// sub_4E13B0 (__stdcall; CGObjPC::vf173): 1 when one of the six inventory quests has status 8 or
// a nonzero count (sub_5713D0), else 0.
BOOL CGObjPC::HasExInventoryQuest()
{
    std::vector<std::string> vecName;
    vecName.push_back(std::string("QSP_CH_EXINVENTORY_1"));
    vecName.push_back(std::string("QSP_EU_EXINVENTORY_1"));
    vecName.push_back(std::string("QSP_WC_EXINVENTORY_2"));
    vecName.push_back(std::string("QSP_CA_EXINVENTORY_2"));
    vecName.push_back(std::string("QSP_KT_EXINVENTORY_3"));
    vecName.push_back(std::string("QSP_RM_EXINVENTORY_4"));

    std::vector<DWORD> vecQuestID;
    for (DWORD i = 0; !vecName.empty() && i < vecName.size(); ++i)
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        vecQuestID.push_back(g_pGameReferenceData->FindQuestID(&vecName[i]));
    }

    for (DWORD i = 0; !vecQuestID.empty() && i < vecQuestID.size(); ++i)
    {
        if (m_QuestManager.GetQuestStatus(vecQuestID[i]) == 8)
            return TRUE;
        if (m_QuestManager.GetAchievementCount(vecQuestID.at(i)))
            return TRUE;
    }
    return FALSE;
}

// CGObjPC::vf173 (0x4E1910): the inventory (kind 0: up to 99 slots with one of the quests,
// else 77) or the chest (kind 3: up to 210, the ChestSize of the record +0x21D8, 2 while it is
// 0) grows by byAmount through AQ_StorageExpander. 3 for another kind, 0x18FE above the limit,
// 2 when the job is not set up or not posted, else 1.
WORD CGObjPC::ExpandInventory(DWORD dwArg1, DWORD dwArg2)
{
    int nAmount = (BYTE)dwArg1;
    int nKind = (int)dwArg2;
    if (nKind)
    {
        if (nKind != 3)
            return 3;
        BYTE byChestSize = ((CInstanceChestInfo*)m_pRecord21D8)->ChestSize;
        if (!(byChestSize > 0))
            return 2;
        if (byChestSize + nAmount > 210)
            return 0x18FE;
    }
    else
    {
        int nLimit = HasExInventoryQuest() ? 99 : 77;
        int nCapacity = m_Inventory.m_nCapacity;
        if (nLimit - nCapacity < nAmount)
            return 0x18FE;
        if (nCapacity + nAmount > 99)
            return 0x18FE;
    }
    AQ_StorageExpander* pJob = AQ_StorageExpander::Alloc();
    // A job that fails its Init goes back to the pool (the binary keeps it).
    if (!pJob->Init(this, nAmount, nKind))
    {
        pJob->ReturnToPool();
        return 2;
    }
    return (WORD)(2 - (GameDBJob_Post(pJob, 1) != 0));
}

// CGObjPC::vf174 (0x4E19D0): the inventory grows by byAmount up to 112 slots (kind 0, no quest
// check). 2 above the limit or on failure, else 1.
WORD CGObjPC::ExpandInventory2(DWORD dwArg1)
{
    int nAmount = (BYTE)dwArg1;
    if (m_Inventory.m_nCapacity + nAmount > 112)
        return 2;
    AQ_StorageExpander* pJob = AQ_StorageExpander::Alloc();
    // As in slot 173.
    if (!pJob->Init(this, nAmount, 0))
    {
        pJob->ReturnToPool();
        return 2;
    }
    return (WORD)(2 - (GameDBJob_Post(pJob, 1) != 0));
}

// ---------------------------------------------------------------------------------------------
// The loaded chests (CGObjNPCNPC::OnStorageLoaded)

// sub_4E1A30 (player in ebx, the data in edi): the chest (type 3, ChestSize slots, more loaded
// slots asserted) with its COS items and linked storages, the chest gold, then sub_4E1B70.
// 0 when the storage is not set up, else 1.
BOOL CGObjPC::OnChestLoaded(PCData* pData)
{
    CGObjChar* pChar = this;
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    std::vector<DWORD>* pSlots = &pData->m_vecInventorySlot;
    int nSize = ((CInstanceChestInfo*)pPC->m_pRecord21D8)->ChestSize;
    if ((unsigned int)nSize < pSlots->size())
        BSAssertFail();
    if (!pPC->m_Chest.Init(nSize, nSize, 3, pPC, &pData->m_listItem,
                           &pData->m_listBindingOption, &pData->m_listRentItemInfo,
                           (PCDATA_ITEM_ENTRY*)pSlots))
        return FALSE;
    pPC->m_Chest.RefreshEngagedCOSItem(&pData->m_vecCharData);
    pPC->m_Chest.AttachLinkedStorageToItem((DWORD_PTR)pData);
    pPC->m_nChestGold = ((__int64)pData->m_dwGoldHigh << 32) | pData->m_dwGoldLow;
    pPC->SendChest();
    return TRUE;
}

// sub_4E1AD0 (player in ebx, the data in edi): the guild chest (type 4, 210 slots, the guild's
// size available, below 30 asserted) with its COS items and the guild chest gold, then
// sub_4E1CB0. 0 (logged) when it exists already or when it is not set up, else 1. The name of
// the declaration is kept (it loads the guild chest, not the avatar inventory).
BOOL CGObjPC::OnAvatarInventoryLoaded(PCData* pData)
{
    CGObjChar* pChar = this;
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    int nSize = ((CGuild*)pPC->m_pGuildMember)->GetChestSize();
    if (nSize < 30)
        BSAssertFail();
    if (pPC->m_GuildChest.m_pOwner && pPC->m_GuildChest.m_nType != -1)
    {
        LogPrintf(0x1000000, "Guild Chest was Already Created!");
        return FALSE;
    }
    if (!pPC->m_GuildChest.Init(nSize, 210, 4, pPC, &pData->m_listItem,
                                &pData->m_listBindingOption, &pData->m_listRentItemInfo,
                                (PCDATA_ITEM_ENTRY*)&pData->m_vecInventorySlot))
        return FALSE;
    pPC->m_GuildChest.RefreshEngagedCOSItem(&pData->m_vecCharData);
    pPC->m_nGuildChestGold = ((__int64)pData->m_dwGoldHigh << 32) | pData->m_dwGoldLow;
    pPC->SendGuildChest();
    return TRUE;
}

// sub_4E1B70 (player in esi): the chest to the client (0x3047 / 0x3049 / 0x3048).
BOOL CGObjPC::SendChest()
{
    return SendStorage(this, &m_Chest, &m_nChestGold, 0x3047, 0x3049, 0x3048);
}

// sub_4E1CB0 (player in esi): the guild chest to the client (0x3253 / 0x3255 / 0x3254).
BOOL CGObjPC::SendGuildChest()
{
    return SendStorage(this, &m_GuildChest, &m_nGuildChestGold, 0x3253, 0x3255,
                       0x3254);
}

// ---------------------------------------------------------------------------------------------
// The damage

// sub_4E1EF0 (player in eax; CGObjPC::vf415, sub_4E1DF0): a set +0x2178 is cleared and the game
// ID with the job state goes to the region (0x30CF).
void CGObjPC::ClearState2178()
{
    if (!m_dw2178)
        return;
    m_dw2178 = 0;
    CMsg* pMsg = GameMsg_Alloc(0x30CF);
    BYTE byJobState = GetJobState();
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&byJobState, 1);
    SendToRegion(this, pMsg);
}

// sub_4E1DF0 (attacker in eax, player pushed; CGObjPC / CGObjCOS slots 317 / 318): an attacker
// that is not the town guard sets byte 0x0D (1) and ends the state 0x13; a player attacker of a
// player in PK state 1 becomes his partner (20). Then sub_4E1EF0.
void CGObjPC::OnAttacked(CGObjChar* pAttacker)
{
    BOOL bTownGuard = FALSE;
    if (pAttacker)
        bTownGuard = pAttacker == GetSingleton_CGame()->m_pTownGuard;
    if (!bTownGuard)
    {
        SetStateByte0D(1);
        if (m_pLifeState[PC_STATE_13])
            SetStateByte13(0);
    }
    if (pAttacker && m_pLifeState[PC_STATE_PK] == 1 && pAttacker->IsPC())
        RefreshPartner(this, pAttacker->m_dwGameID);
    ClearState2178();
}

// ---------------------------------------------------------------------------------------------
// The return points

// sub_4E2570 (player in eax, the game ID of the other player pushed; sub_4DF290): the element of
// the game ID in the map +0x2030 is erased when there is one (0x4B3D50 is a find).
void CGObjPC::EraseFromMap2030(DWORD dwGameID)
{
    std::map<DWORD, PC_MAP2030_VALUE>& map = m_map2030;
    std::map<DWORD, PC_MAP2030_VALUE>::iterator it = map.find(dwGameID);
    if (it != map.end())
        map.erase(it);
}

// sub_4DF290 (character in eax, mode pushed; AJStateChanger::vf02, CBattleArenaInfo::vf04,
// CGObjPC::vf416, the flag world checker, sub_4154D0, sub_49FF20, sub_4F2B50, sub_50FEE0): a
// moving player stops; the last attacker, the lost experience and byte +0x1CB4 are cleared;
// the PK partners of state 1 drop the player and the PK state becomes 0, state 2 only empties
// the map. Mode 1 revives the player where he is (every status ends, life state 1, motion 0,
// body mode 2 for 11 s in a siege world or 6 s, 1 HP back); otherwise every status ends and
// the player moves to his return point when its region exists and the world can be returned to.
void CGObjChar::ReturnToTown(int nZero)
{
    CGObjPC* pPC = static_cast<CGObjPC*>(this);
    if (pPC->IsMoving() == 1)
        pPC->StopMove(pPC->GetMoveAngle(), 1);

    Vector3 vPos = { 0.0f, 0.0f, 0.0f };
    WORD wRegion = 0;
    DWORD dwWorld = 0;
    pPC->m_dwLastAttackerID = 0;
    pPC->m_dwLostExp = 0;
    *(BYTE*)&pPC->m_dw1CB4 = 0;

    if (pPC->m_pLifeState[PC_STATE_PK] == 1)
    {
        if (pPC->m_map2030.size())
        {
            std::map<DWORD, PC_MAP2030_VALUE>::iterator it = pPC->m_map2030.begin();
            for (; it != pPC->m_map2030.end(); ++it)
            {
                CGObjChar* pOther = CGame::FindObjectByID(it->first);
                if (pOther)
                    (static_cast<CGObjPC*>(pOther))->EraseFromMap2030(pPC->m_dwGameID);
            }
            pPC->m_map2030.clear();
        }
        pPC->SetPKState(0);
    }
    if (pPC->m_pLifeState[PC_STATE_PK] == 2 && pPC->m_map2030.size())
        pPC->m_map2030.clear();

    if (nZero == 1)
    {
        pPC->m_AbnormalStatus.ClearAll();
        pPC->SetLifeState(1, 0xFF, 0.0f);
        pPC->SetMotionState(0, 0xFF, 0.0f);
        float fTime = GetSingleton_CGameWorldMgr()->IsSiegeWorld(WorldLayerOf(pPC))
                      ? 11.0f : 6.0f;
        pPC->SetBodyMode(2, 0, fTime, 0);
        pPC->Recover(1, 0, 8);
        pPC->m_SkillBlock.EngagePassiveSkills();
        return;
    }

    pPC->m_AbnormalStatus.ClearAll();
    pPC->GetReturnPoint(&wRegion, &vPos, &dwWorld);
    if (!wRegion)
        return;
    if (!MapFindValue(GetSingleton_CGameReferenceData()->GetRegionMap(), wRegion))
        return;
    if (!GetSingleton_CGameWorldMgr()->CanReturnTo((WORD)dwWorld))
        return;
    DWORD dwWorldLayer;
    WORD wWorld = (WORD)dwWorld;
    if (wWorld >= 0xFFFF)
        BSAssertFail();
    ((WORD*)&dwWorldLayer)[0] = wWorld;
    ((WORD*)&dwWorldLayer)[1] = 1;
    pPC->MoveTo(&dwWorldLayer, wRegion, vPos.x, vPos.y, vPos.z, 2);
}

// sub_4E0130 / sub_4E01C0 (position in eax, region in edx, character in ecx, world pushed): the
// teleport point (TelRegion / TelPos / TelWorldID) and the death point (DiedRegion /
// DiedPos / DiedWorldID) of the record. FALSE (region and position 0) without one.
BOOL CGObjChar::GetReturnPointA(WORD* pwRegion, Vector3* pPos, WORD* pwWorld)
{
    *pwRegion = 0;
    pPos->x = 0.0f;
    pPos->y = 0.0f;
    pPos->z = 0.0f;
    if (!PCRecord(m_pRecord)->TelRegion)
        return FALSE;
    CInstancePC* pRec = PCRecord(m_pRecord);
    *pwRegion = pRec->TelRegion;
    pPos->x = pRec->TelPosX;
    pPos->y = pRec->TelPosY;
    pPos->z = pRec->TelPosZ;
    *pwWorld = pRec->TelWorldID;
    return TRUE;
}

BOOL CGObjChar::GetReturnPointB(WORD* pwRegion, Vector3* pPos, WORD* pwWorld)
{
    *pwRegion = 0;
    pPos->x = 0.0f;
    pPos->y = 0.0f;
    pPos->z = 0.0f;
    if (!PCRecord(m_pRecord)->DiedRegion)
        return FALSE;
    CInstancePC* pRec = PCRecord(m_pRecord);
    *pwRegion = pRec->DiedRegion;
    pPos->x = pRec->DiedPosX;
    pPos->y = pRec->DiedPosY;
    pPos->z = pRec->DiedPosZ;
    *pwWorld = pRec->DiedWorldID;
    return TRUE;
}

// sub_4E00F0 (player in eax, region in esi, position in ecx, world pushed; CWicket::vf05,
// sub_51C050): the saved place of the record (LatestRegion, Pos, WorldID).
void CGObjPC::GetSavedPlace(WORD* pwRegion, Vector3* pPos, WORD* pwWorld)
{
    *pwRegion = PCRecord(m_pRecord)->LatestRegion;
    CInstancePC* pRec = PCRecord(m_pRecord);
    pPos->x = pRec->PosX;
    pPos->y = pRec->PosY;
    pPos->z = pRec->PosZ;
    *pwWorld = pRec->WorldID;
}

// sub_4E0A40 (record in edi, region in esi; position, world pushed; sub_4E08A0, sub_4F2B50,
// sub_513590): the point of a teleport record (asserted).
void CGObjPC::GetTeleportPoint(const void* pTeleport, WORD* pwRegion, Vector3* pPos, WORD* pwWorld)
{
    if (!pTeleport)
        BSAssertFail();
    ((const AJ_POINT_RECORD*)pTeleport)->Get48(pPos, pwRegion, pwWorld);
}

// sub_4E08A0 (player in ebx; sub_403020, sub_4DF050, sub_4DF290): the return point. During a
// siege in a siege world it is the world's (CGameWorld slot 36; else the saved place); otherwise
// the teleport of the appointed gate (AppointedTeleport), the saved place for an unknown gate
// (logged).
void CGObjPC::GetReturnPoint(WORD* pwRegion, Vector3* pPos, DWORD* pdwWorld)
{
    WORD* pwWorld = (WORD*)pdwWorld;
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning() == 1 &&
        GetSingleton_CGameWorldMgr()->IsSiegeWorld(WorldLayerOf(this)) == 1)
    {
        CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos;
        CGameWorld* pWorld = pMgr->FindWorld(GetWorldID(&pos)->wGameWorldID);
        if (pWorld->GetReturnPoint(this, pwWorld, pwRegion, pPos))
            return;
        CInstancePC* pRec = PCRecord(m_pRecord);
        *pwRegion = pRec->LatestRegion;
        pPos->x = PCRecord(m_pRecord)->PosX;
        pPos->y = PCRecord(m_pRecord)->PosY;
        pPos->z = PCRecord(m_pRecord)->PosZ;
        *pwWorld = PCRecord(m_pRecord)->WorldID;
        return;
    }

    int nGate = PCRecord(m_pRecord)->AppointedTeleport;
    const BYTE* pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(nGate);
    if (pRefObj)
    {
        const void* pTeleport = ((const RefObjCommon*)pRefObj)->pTeleport;
        if (pTeleport)
        {
            CGObjPC::GetTeleportPoint(pTeleport, pwRegion, pPos, pwWorld);
            return;
        }
    }
    else
    {
        BSAssertFail();
    }
    LogPrintf(0x2000000, "someone designated unknown teleport gate: %d", nGate);
    *pwRegion = PCRecord(m_pRecord)->LatestRegion;
    pPos->x = PCRecord(m_pRecord)->PosX;
    pPos->y = PCRecord(m_pRecord)->PosY;
    pPos->z = PCRecord(m_pRecord)->PosZ;
    *pwWorld = PCRecord(m_pRecord)->WorldID;
}

// CGObjPC::vf153 (0x4E0250): in a world one can return to, the saved place becomes the teleport
// point (TelRegion / TelPos / TelWorldID, group 11).
void CGObjPC::SaveCurPosAsLastTelPosition()
{
    if (!GetSingleton_CGameWorldMgr()->CanReturnTo(PCRecord(m_pRecord)->WorldID))
        return;
    CInstancePC* pRec = PCRecord(m_pRecord);
    pRec->SetColumn(&InstancePCData::TelRegion, pRec->LatestRegion);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::TelPosX, PCRecord(m_pRecord)->PosX);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::TelPosY, PCRecord(m_pRecord)->PosY);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::TelPosZ, PCRecord(m_pRecord)->PosZ);
    pRec = PCRecord(m_pRecord);
    pRec->SetColumn(&InstancePCData::TelWorldID, pRec->WorldID);
}

// sub_4E0330 (player in esi; CGObjPC::vf306 / vf307): in a world one can return to, the saved
// place becomes the death point (DiedRegion / DiedPos / DiedWorldID, group 12).
void CGObjPC::SaveDeathPoint()
{
    if (GetSingleton_CGameWorldMgr()->CanReturnTo(PCRecord(m_pRecord)->WorldID) != 1)
        return;
    CInstancePC* pRec = PCRecord(m_pRecord);
    pRec->SetColumn(&InstancePCData::DiedRegion, pRec->LatestRegion);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::DiedPosX, PCRecord(m_pRecord)->PosX);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::DiedPosY, PCRecord(m_pRecord)->PosY);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::DiedPosZ, PCRecord(m_pRecord)->PosZ);
    pRec = PCRecord(m_pRecord);
    pRec->SetColumn(&InstancePCData::DiedWorldID, pRec->WorldID);
}

// sub_4E0410 (position in eax, region in dx, world in cx, player pushed; sub_403020,
// sub_403730): the place of the player (layer 1) and of the record (group 5), then slot 157
// (0x80, 0).
void CGObjPC::SetPosition(const Vector3* pPos, WORD wRegion, DWORD dwWorld)
{
    WORD wWorld = (WORD)dwWorld;
    m_WorldContext.m_wWorldID = wWorld;
    m_WorldContext.m_wLayerID = 1;
    m_WorldContext.m_wRegionID = wRegion;
    m_WorldContext.m_fX = pPos->x;
    m_WorldContext.m_fY = pPos->y;
    m_WorldContext.m_fZ = pPos->z;
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::WorldID, (short)wWorld);
    PCRecord(m_pRecord)->SetColumn(&InstancePCData::LatestRegion, (short)wRegion);
    (PCRecord(m_pRecord))->SetPosition(pPos);
    BackupData(0x80, 0);
}

// CGObjPC::vf222 (0x4DF590): the move to another place. A region 0 or an unknown region fails
// (FALSE), a layer 0 asserts; the region's game server must be up. The trade and the stall
// close, slot 426 and LeaveWorld run, the target goes into the second context (+0xB8 ..), a
// world one can return to saves it into the record, and the player leaves (nMode).
int CGObjPC::MoveTo(DWORD* pdwWorldRegion, WORD wRegionID, float x, float y, float z, int nMode)
{
    if (!wRegionID)
        return 0;
    if (!((WORD*)pdwWorldRegion)[1])
    {
        BSAssertFail();
        return 0;
    }
    RefRegionData* pRegion =
        MapFindValue(GetSingleton_CGameReferenceData()->GetRegionMap(), wRegionID);
    if (!pRegion)
        return 0;
    WORD wServerID =
        CGame::GetGameServerIDByIndex((BYTE)((const RefRegionRow*)pRegion)->AssocServer);
    if (!GetSingleton_CGame()->IsGameServerOnline(wServerID))
        return 0;

    CloseTradeAndStall();
    vf426();
    LeaveWorld();
    GameWorldContext& next = m_WorldContext.m_Context40;
    *(DWORD*)&next.m_wWorldID = *pdwWorldRegion;
    next.m_fX = x;
    next.m_fY = y;
    next.m_wRegionID = wRegionID;
    next.m_fZ = z;
    if (GetSingleton_CGameWorldMgr()->CanReturnTo(*(WORD*)pdwWorldRegion) == 1)
    {
        // The position is passed as the address of the argument x (x, y, z follow it).
        Vector3 vPos = { x, y, z };
        PCRecord(m_pRecord)->SetColumn(&InstancePCData::LatestRegion, (short)wRegionID);
        (PCRecord(m_pRecord))->SetPosition(&vPos);
        PCRecord(m_pRecord)->SetColumn(&InstancePCData::WorldID, (short)next.m_wWorldID);
    }
    Disconnect((BYTE)nMode);
    return 1;
}

// sub_4E2830 (player in edi, amount pushed; sub_4E1F60, sub_4E6820, the party shares): the
// trijob experience; a gain is scaled by the rate +0x2280 (nothing while it is 0). A changed
// value goes to the client (0x30E6: type, level, experience); slot 157 (0x400, 0).
void CGObjPC::OffsetTrijobExp(int nAmount)
{
    if (!nAmount)
        return;
    if (nAmount > 0)
    {
        float fRate = m_fDropRate;
        if (fRate == 0.0f)
            return;
        nAmount = (int)(fRate * nAmount);
    }
    PC_TRIJOB_BLOCK* pBlock = &m_Trijob;
    if (m_Trijob.AddExp(nAmount))
    {
        CMsg* pMsg = AllocMsgForPeer(0x30E6);
        DWORD dwExp = (DWORD)pBlock->GetExp();
        BYTE byLevel = pBlock->GetLevel();
        BYTE byType = pBlock->GetJobType();
        pMsg->WriteBytes(&byType, 1);
        pMsg->WriteBytes(&byLevel, 1);
        pMsg->WriteBytes(&dwExp, 4);
        SendMsgToPeer(pMsg);
    }
    BackupData(0x400, 0);
}

// sub_4E1F60 (the attack in eax; player, target, the object hit pushed; CGObjPC::vf322): the
// kill of a target. A player target by its PvP kind (the attack +0x5C, else sub_4E6590):
// kind 1 (job PvP) trijob experience (shared in a party) and, when a player itself was hit,
// slot 421 with 3 x the level value of the lower level (log 0x13 / 1); kind 3 (murder) of a
// living player outside the controller: TotalPK + 1, the penalty points from TotalPK, DailyPK
// by the level difference (log 0x13 / 3); kind 5 the guild (log 0x13 / 5). A thief monster of a
// hunter / trader or a hunter monster of a thief gives trijob experience.
void CGObjPC::OnKill(const BYTE* pAttack, CGObjChar* pTarget, CGObjChar* pHit)
{
    if (!pTarget)
        return;
    if (pTarget->IsPC() == 1)
    {
        DWORD dwKind;
        if (pAttack && ((const Skill::sAbnormalStatus*)pAttack)->dwPvPValue)
            dwKind = ((const Skill::sAbnormalStatus*)pAttack)->dwPvPValue;
        else
            dwKind = CGObjPC::GetAbnormalPvPValue(this, pTarget);
        switch (dwKind)
        {
        case 1:
        {
            if (m_pParty)
            {
                m_pParty->ShareTrijobExp(this, pTarget);
            }
            else
            {
                CFormulae* pFormulae = GetSingleton_CFormulae();
                OffsetTrijobExp(pFormulae->CalcLevelValueRate(this, pTarget));
            }
            if (pHit->IsPC() == 1)
            {
                BYTE byTargetLevel = pTarget->GetLevel();
                CGObjChar* pLower = GetLevel() < byTargetLevel ? (CGObjChar*)this : pTarget;
                int nLevel = pLower->GetLevel();
                const BYTE* pLevel =
                    GetSingleton_CGameReferenceData()->GetLevelData(nLevel);
                vf421((DWORD_PTR)pTarget, 3 * (DWORD)((const RefLevelData*)pLevel)->GUST_Mob_Exp);
                GetSingleton_CLogBuilder()->LogChar(NULL, this, 0x13, (DWORD_PTR)pTarget, 1);
            }
            break;
        }
        case 3:
            if (GetCurHP() > 0)
            {
                if (!CallController8((INT_PTR)pTarget))
                {
                    OffsetTotalPK(1, FALSE);
                    int nTotalPK = ((CInstancePC*)m_pRecord)->TotalPK;
                    OffsetPKPenaltyPoint((nTotalPK + 1) / 2 * 1200);
                    int nDailyPK = 1;
                    int nDiff = (int)pTarget->GetLevel() - (int)GetLevel();
                    if (nDiff < 0)
                        nDailyPK = 2 * (abs(nDiff) / 5) + 1;
                    OffsetDailyPK(nDailyPK, TRUE);
                }
                GetSingleton_CLogBuilder()->LogChar(NULL, this, 0x13, (DWORD_PTR)pTarget, 3);
            }
            break;
        case 5:
            GetSingleton_CGuildManager();
            CGuildManager::OnWarKill(pHit, this, (CGObjPC*)pTarget);
            GetSingleton_CLogBuilder()->LogChar(NULL, this, 0x13, (DWORD_PTR)pTarget, 5);
            break;
        }
        return;
    }

    if ((pTarget->IsThiefMonster() && GetJobState() == 3) ||
        (pTarget->IsThiefMonster() && GetJobState() == 1) ||
        (pTarget->IsHunterMonster() && GetJobState() == 2))
    {
        if (m_pParty)
        {
            m_pParty->ShareTrijobExp(this, pTarget);
            return;
        }
        if (!g_pFormulae)
            BSAssertFail();
        OffsetTrijobExp(g_pFormulae->CalcLevelValueRate(this, pTarget));
    }
}

// CGObjPC::vf322 (0x4E27C0): the player dealt damage to pTarget (a COS stands for its owner):
// a kill (dwArg2) goes to sub_4E1F60 with the attack dwArg3, a player becomes a PK partner
// (sub_4E25C0 with 1), byte 0x0D gets 1 and the state 0x13 ends.
void CGObjPC::OnDamageDealt(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3)
{
    CGObjChar* pHit = (CGObjChar*)dwArg1;
    if (!pHit)
        return;
    CGObjChar* pTarget = pHit;
    if (pHit->IsCOS())
        pTarget = static_cast<CGObjCOS*>(pHit)->m_pOwner;
    if (!pTarget)
        return;
    if (dwArg2)
        OnKill((const BYTE*)dwArg3, pTarget, pHit);
    if (pTarget->IsPC())
        OnAttackPC(pTarget, 1);
    SetStateByte0D(1);
    if (m_pLifeState[PC_STATE_13])
        SetStateByte13(0);
}

// ---------------------------------------------------------------------------------------------
// The relation of two players

// sub_4E2260 (__stdcall; sub_4E2200, sub_4E25C0, sub_58CC70): the relation groups of the
// player: 0x10 always, 8 in a guild with byte +0x44, 4 outside job state 4, 2 in a free battle
// team (1 .. 5), 1 in a siege world with a guild of sub_5C5760, 0x20 in a flag world (once its
// manager is 10 s old), 0x40 in a battle arena world. *pdwLast (when given) gets the last group
// set.
BYTE CGObjPC::GetRelationMask(DWORD* pdwLast)
{
    void* pGuild = m_pGuildMember;
    BYTE byMask = 0x10;
    if (pdwLast)
        *pdwLast = 0x10;
    if (pGuild && (BYTE)PC_GetGuildData(pGuild)->m_mapHostile.size() > 0)
    {
        byMask = 0x18;
        if (pdwLast)
            *pdwLast = 8;
    }
    if (GetJobState() != 4)
    {
        byMask |= 4;
        if (pdwLast)
            *pdwLast = 4;
    }
    BYTE byTeam = m_byFreeBattleTeam;
    if (byTeam > 0 && byTeam <= 5)
    {
        byMask |= 2;
        if (pdwLast)
            *pdwLast = 2;
    }
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    GOBJ_POSITION pos;
    if (pWorldMgr->IsSiegeWorld(*(const DWORD*)GetWorldID(&pos)) && pGuild &&
        CGuild::IsInSiege((CGuildCommon*)pGuild))
    {
        byMask |= 1;
        if (pdwLast)
            *pdwLast = 1;
    }
    if (!g_pFlagWorldManager)
        BSAssertFail();
    CFlagWorldManager* pFlagMgr = g_pFlagWorldManager;
    if (pFlagMgr->m_dwTickBase + 10000 <= GetTickCount())
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        pFlagMgr = g_pFlagWorldManager;
        GOBJ_POSITION pos2;
        if (pFlagMgr->HasWorld((const DWORD*)GetWorldID(&pos2)))
        {
            byMask |= 0x20;
            if (pdwLast)
                *pdwLast = 0x20;
        }
    }
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pArenaMgr = g_pBattleArenaManager;
    GOBJ_POSITION pos3;
    if (pArenaMgr->IsArenaSlotTimeOver((const DWORD*)GetWorldID(&pos3)))
    {
        byMask |= 0x40;
        if (pdwLast)
            *pdwLast = 0x40;
    }
    return byMask;
}

// sub_4E2730 (masks in al / cl, players in edi / esi): the first group both masks share in the
// order 1, 0x20, 0x40, 2, 4, 8 (8 also needs a guild war or the same guild), else 0x10.
int CGObjPC::GetCommonRelation(BYTE byMaskA, BYTE byMaskB, CGObjPC* pB)
{
    if ((byMaskA & 1) && (byMaskB & 1))
        return 1;
    if ((byMaskA & 0x20) && (byMaskB & 0x20))
        return 0x20;
    if ((byMaskA & 0x40) && (byMaskB & 0x40))
        return 0x40;
    if ((byMaskA & 2) && (byMaskB & 2))
        return 2;
    if ((byMaskA & 4) && (byMaskB & 4))
        return 4;
    if ((byMaskA & 8) && (byMaskB & 8))
    {
        CGuildCommon* pGuild = (CGuildCommon*)m_pGuildMember;
        if (pGuild->FindHostileEntry(pB->GetGuildID()) ||
            GetGuildID() == pB->GetGuildID())
            return 8;
    }
    return 0x10;
}

// sub_4E23E0 (group in eax, players in edx / ecx, flag pushed): pA may attack pB in the group:
// 1 (siege) not in the same alliance or guild, 2 the abnormal check, 4 job enemies, 8 a hostile
// guild, 0x10 (PK) both from level 20 (flag 1: one has partners or PK state 2; else pB's PK
// state is 2), 0x20 / 0x40 the flag world / battle arena enemies; another group TRUE.
BOOL CGObjPC::CanAttackInRelation(int nRelation, CGObjPC* pB, int nFlag)
{
    switch (nRelation)
    {
    case 1:
        if (GetAllianceID())
        {
            DWORD dwAllianceB = pB->GetAllianceID();
            if (GetAllianceID() == dwAllianceB)
                return FALSE;
        }
        {
            DWORD dwGuildB = pB->GetGuildID();
            if (GetGuildID() == dwGuildB)
                return FALSE;
        }
        return TRUE;
    case 2:
        return CanDamageByAbnormal(pB, 0);
    case 4:
        return IsJobEnemyOf(pB);
    case 8:
        return CGObjPC::IsHostileGuild(pB, this);
    case 0x10:
        if (GetLevel() < 20)
            return FALSE;
        if (pB->GetLevel() < 20)
            return FALSE;
        if (nFlag != 1)
            return pB->m_pLifeState[PC_STATE_PK] == 2;
        if (m_map2030.size() != 0)
            return TRUE;
        if (m_pLifeState[PC_STATE_PK] == 2)
            return TRUE;
        if (pB->m_map2030.size() != 0)
            return TRUE;
        if (pB->m_pLifeState[PC_STATE_PK] != 2)
            return FALSE;
        return TRUE;
    case 0x20:
        return GetSingleton_CFlagWorldManager()->Sub646160(pB, this);
    case 0x40:
        return GetSingleton_CBattleArenaManager()->AreEnemies(pB, this);
    default:
        return TRUE;
    }
}

// sub_4E2200 (pB in eax, pA in ecx; the skill target checks sub_58A020 ..): TRUE when the last
// groups of the two differ, else the attack check of their common group (flag 1).
BOOL CGObjPC::IsHostileTo(CGObjPC* pA)
{
    DWORD dwLastA;
    DWORD dwLastB;
    BYTE byMaskA = pA->GetRelationMask(&dwLastA);
    BYTE byMaskB = GetRelationMask(&dwLastB);
    int nRelation = pA->GetCommonRelation(byMaskA, byMaskB, this);
    if (dwLastA != dwLastB)
        return TRUE;
    if (pA->CanAttackInRelation(nRelation, this, 1))
        return TRUE;
    return FALSE;
}

// sub_4E25C0 (player in eax; other, flag pushed; CGObjPC::vf322, CheckSkillPreEngageCondition):
// a party member is dropped from the partners (the code of sub_4E2570); an attack the groups do
// not allow anyway (flag set; outside the controller, or with partners of the other) makes the
// other a partner (20) and a player in PK state 0 gets PK state 1.
void CGObjPC::OnAttackPC(CGObjChar* pOther, int nFlag)
{
    CGObjPC* pB = static_cast<CGObjPC*>(pOther);
    if (!pB || this == pB)
        return;
    if (m_pParty)
    {
        DWORD dwPartyB = pB->GetPartyID();
        if (GetPartyID() == dwPartyB)
        {
            // The code of sub_4E2570 (find, then erase).
            EraseFromMap2030(pB->m_dwGameID);
            return;
        }
    }
    BYTE byMaskA = GetRelationMask(NULL);
    BYTE byMaskB = pB->GetRelationMask(NULL);
    int nRelation = GetCommonRelation(byMaskA, byMaskB, pB);
    if (CanAttackInRelation(nRelation, pB, 0))
        return;
    if (!nFlag)
        return;
    if (CallController8((INT_PTR)pB) && pB->m_map2030.size() == 0)
        return;
    RefreshPartner(this, pB->m_dwGameID);
    if (m_pLifeState[PC_STATE_PK] == 0)
        SetPKState(1);
}

// sub_4E2910 (value in cl, player in eax; CGObjPC::vf92 / vf171 / vf306 / vf307 / vf322 /
// vf415, sub_4E1DF0): byte 0x0D (state message kind 8); value 1 also sets +0x203C to 20.
void CGObjPC::SetStateByte0D(BYTE byValue)
{
    if (byValue == 1)
        m_dw203C = 20;
    BYTE* pState = m_pLifeState;
    if (pState[PC_STATE_0D] == byValue)
        return;
    pState[PC_STATE_0D] = byValue;
    SendStateChange(8, byValue);
}

// sub_4E2940 (player in esi, value pushed; CGObjPC::vf171 / vf415, sub_4DF290, sub_4E1120,
// sub_4E25C0, sub_4EAE70): the PK state (byte 0x0C, state message kind 7); the COS (kind 2)
// and the timed jobs follow.
void CGObjPC::SetPKState(BYTE byValue)
{
    BYTE* pState = m_pLifeState;
    if (pState[PC_STATE_PK] == byValue)
        return;
    pState[PC_STATE_PK] = byValue;
    SendStateChange(7, byValue);
    m_COSManager.SendOwnerState(2);
    m_TimedJobMgr.OnPKStateChanged(byValue);
}

// ---------------------------------------------------------------------------------------------
// The client of the player

// sub_4E00A0 (player in eax; sub_417B30): the agent server of the client (the WORD +0x30 of the
// command source), 0 (asserted) without a command source.
WORD CGObjPC::GetAgentServerID()
{
    CCmdSource* pSource = m_pCmdSource;
    if (!pSource)
    {
        BSAssertFail();
        return 0;
    }
    return static_cast<CCmdSrcNet*>(pSource)->m_Info.w08;
}

// sub_4E00C0 (player in eax): the client context (the command source +0x28), NULL without a
// command source.
const AGENT_CLIENT_CONTEXT* CGObjPC::GetClientContext()
{
    CCmdSource* pSource = m_pCmdSource;
    if (!pSource)
        return NULL;
    return CmdSourceContext(pSource);
}

// sub_4E00D0 (player in eax; sub_4E3BB0): the client context has byte +0x16 at 3; 0 without
// one.
BOOL CGObjPC::IsClientKind3()
{
    const AGENT_CLIENT_CONTEXT* pContext = GetClientContext();
    if (!pContext)
        return FALSE;
    return ((const BYTE*)pContext)[0x16] == 3;
}

// CGObjPC::vf158 (0x4E0830): a message to the client (0x2209 with the client ID and the
// opcode), NULL without a command source.
CMsg* CGObjPC::AllocMsgForPeer(WORD wOpcode)
{
    if (!m_pCmdSource)
        return NULL;
    return CAgentMsg::AllocForClient(wOpcode, GetClientContext()->dwClientID);
}

// CGObjPC::vf159 (0x4E0860): the message to the agent session of the client, then released
// (the result of ReleaseMsg). The context is not checked.
BOOL CGObjPC::SendMsgToPeer(CMsg* pMsg)
{
    g_pBSNet->SendMsg(GetClientContext()->dwAgentSession, pMsg);
    return g_pBSNet->ReleaseMsg(pMsg);
}

// ---------------------------------------------------------------------------------------------
// The asynchronous queries

// CGObjPC::vf342 (0x4E0A60): counts the pending queries (+0x1CE4, not below 0); the base gets 1
// while one is pending.
void CGObjPC::SetAsyncQueryPending(BYTE byValue)
{
    if (byValue == 0)
        m_nLockCount += -1;
    else
        m_nLockCount += 1;
    if (m_nLockCount < 0)
        m_nLockCount = 0;
    CGObjChar::SetAsyncQueryPending(m_nLockCount > 0 ? 1 : 0);
}

// ---------------------------------------------------------------------------------------------
// The item cooldowns

// sub_4E0AB0 (player in eax, cooldown mask in ebx, delay pushed; CGItemExpendable): a mask not
// set yet in the DWORD +08 of the state block is set, and a state changer of type 6 clears it
// (its low byte) after the delay. A mask byte 0xFF or a delay not above 0 is asserted.
void CGObjPC::StartItemCooldown(int nCoolID, float fDelay)
{
    DWORD dwMask = (DWORD)nCoolID;
    if (!dwMask)
        return;
    DWORD* pdwFlags = (DWORD*)(m_pLifeState + 8);
    if (*pdwFlags & dwMask)
        return;
    *pdwFlags |= dwMask;
    if ((BYTE)dwMask >= 0xFF)
        BSAssertFail();
    if (!(fDelay > 0.0f))
        BSAssertFail();
    AJStateChanger* pJob = AJStateChanger::New(this);
    pJob->m_fTimer = fDelay;
    pJob->m_byType = AJ_STATE_PC_CLEAR_FLAGS;
    pJob->m_byValue = (BYTE)dwMask;
    pJob->m_nTarget = 0;
    pJob->m_pTarget = NULL;
    m_AsyncJobMgr.AddJob(pJob);
}

// sub_4E30D0 (player in esi): with the highest mastery level up to 120, the experience rate is
// 1 - (level - mastery) / 10 and the skill point rate 1 - (mastery - level) / 10, each clamped
// to 0.1 .. 1.9; a higher mastery level gives 1.0 for both.
void CGObjPC::UpdateExpRates()
{
    BYTE byMastery = m_SkillBlock.GetMaxMasteryLevel();
    if (byMastery > 120)
    {
        m_fExpRate = 1.0f;
        m_fSpRate = 1.0f;
        return;
    }

    const double dStep = (double)0.1f;          // dbl_B45EC0
    int nMastery = byMastery;
    int nDiff = GetLevel() - nMastery;
    m_fExpRate = (float)(1.0 - (double)nDiff * dStep);
    nDiff = nMastery - GetLevel();
    float fSp = (float)(1.0 - (double)nDiff * dStep);
    m_fSpRate = fSp;

    if (m_fExpRate < 0.1f)
        m_fExpRate = 0.1f;
    else if (m_fExpRate >= (double)1.9f)
        m_fExpRate = 1.9f;

    if (fSp < (double)0.1f)
        m_fSpRate = 0.1f;
    else if ((double)1.9f <= fSp)
        m_fSpRate = 1.9f;
    else
        m_fSpRate = fSp;
}

// ---------------------------------------------------------------------------------------------
// The inventories

// CGObjPC::vf349 (0x4E12E0): the inventory with the size of the record (asserted not below the
// loaded slots), type 0, the items, binding options and rent infos of the data.
int CGObjPC::CreateInventory(DWORD_PTR dwArg1)
{
    CharData* pData = (CharData*)dwArg1;
    int nSize = PCRecord((CInstanceObj*)pData->m_pRecord)->InventorySize;
    std::vector<DWORD>* pSlots = &pData->m_vecInventorySlot;
    if (!pSlots->empty() && (unsigned int)nSize < pSlots->size())
        BSAssertFail();
    return m_Inventory.Init(nSize, nSize, 0, this, &pData->m_listItem, &pData->m_listBindingOption,
                            &pData->m_listRentItemInfo, (PCDATA_ITEM_ENTRY*)pSlots) != 0;
}

// CGObjPC::vf352 (0x4E1340): the avatar inventory, 5 slots of type 5 (more loaded slots
// assert); a failure is logged.
int CGObjPC::CreateAvatarInventory(DWORD_PTR dwArg1)
{
    CharData* pData = (CharData*)dwArg1;
    std::vector<DWORD>* pSlots = &pData->m_vecAvatarSlot;
    if (!pSlots->empty() && pSlots->size() > 5)
        BSAssertFail();
    if (m_AvatarInventory.Init(5, 5, 5, this, &pData->m_listAvatarItem,
                               &pData->m_listBindingOption, &pData->m_listRentItemInfo,
                               (PCDATA_ITEM_ENTRY*)pSlots))
        return 1;
    LogPrintf(0, "Can't Create Avatar Inventory!");
    return 0;
}

// The resistance rates of the six elements (0xC640D0; pairs of the parameters 38 + i / 44 + i).
float g_afPCResistRate[6][2] =
{
    { 0.032f, 0.052f },
    { 0.027f, 0.043f },
    { 0.042f, 0.067f },
    { 0.034f, 0.055f },
    { 0.025f, 0.039f },
    { 0.03f,  0.049f },
};

// ---------------------------------------------------------------------------------------------
// The parameters

// CGObjPC::vf346 (0x4E3200): the parameters of the player from his record and reference object
// (speeds scaled by PCSpeedRatio, level, strength, intellect, the fixed rates, the level factor
// 1.02 ^ (level - 1)); with dwArg1 1 the keeper is updated and slot 314 called.
void CGObjPC::LoadRefParams(DWORD dwArg1)
{
    CParamKeeper* pParam = &m_Param;
    RefObjChar* pRef = (RefObjChar*)m_pRecord->m_pRefObj;
    WORD wSpeed = pRef ? pRef->Speed1 : 0;
    pParam->Set(0x17, 0, 0, (float)(g_fPCSpeedRatio * (int)wSpeed));
    pRef = (RefObjChar*)m_pRecord->m_pRefObj;
    wSpeed = pRef ? pRef->Speed2 : 0;
    pParam->Set(0x18, 0, 0, (float)(g_fPCSpeedRatio * (int)wSpeed));

    pParam->Link(0x36, 3, 0);
    pParam->Link(0x37, 4, 0);
    pParam->Link(0x34, 0x36, 0);
    pParam->Link(0x35, 0x37, 0);
    pParam->Set(52, 3, 0, 1000.0f);
    pParam->Set(53, 3, 0, 1000.0f);
    pParam->Link(1, 0x34, 0);
    pParam->Link(2, 0x35, 0);
    pParam->Link(0x15, 5, 0);
    pParam->Link(0x16, 6, 0);
    pParam->Link(1, 0x15, 0);
    pParam->Link(2, 0x16, 0);
    pParam->Link(0x11, 0x0D, 0);
    pParam->Link(0x12, 0x0E, 0);
    pParam->Link(0x13, 0x0F, 0);
    pParam->Link(0x14, 0x10, 0);
    pParam->Link(1, 0x11, 0);
    pParam->Link(1, 0x12, 0);
    pParam->Link(2, 0x13, 0);
    pParam->Link(2, 0x14, 0);
    pParam->Link(0x22, 0x11, 3);
    pParam->Link(0x24, 0x12, 3);
    pParam->Link(0x23, 0x13, 3);
    pParam->Link(0x25, 0x14, 3);
    pParam->Link(0x32, 0x15, 3);
    pParam->Link(0x33, 0x16, 3);
    pParam->Link(0x3A, 0x32, 0);
    pParam->Link(0x3B, 0x33, 0);
    pParam->Set(58, 0, 0, 0.0f);
    pParam->Set(59, 0, 0, 0.0f);
    for (int i = 0; i < 6; ++i)
    {
        pParam->Link((WORD)(i + 38), 0x32, 0);
        pParam->Link((WORD)(i + 44), 0x33, 0);
        pParam->Set((WORD)(i + 38), 0, 0, (float)(g_afPCResistRate[i][0] * 100.0));
        pParam->Set((WORD)(i + 44), 0, 0, (float)(g_afPCResistRate[i][1] * 100.0));
    }
    pParam->Set(34, 0, 0, 30.599998f);     // flt_B462A8 0x41F4CCCC (not 30.6f)
    pParam->Set(36, 0, 0, 34.2f);
    pParam->Set(35, 0, 0, 49.0f);
    pParam->Set(37, 0, 0, 54.8f);
    pParam->Set(33, 0, 0, 15.0f);
    pParam->Set(11, 0, 0, 10.0f);
    pParam->Set(9, 0, 0, 10.0f);
    pParam->Link(0, 0x0B, 0);
    pParam->Link(0, 9, 0);

    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    pParam->Set(0, 0, 0, (float)(int)pRecord->CurLevel);
    pRecord = (CInstancePC*)m_pRecord;
    pParam->Set(1, 0, 0, (float)(int)(WORD)pRecord->Strength);
    pRecord = (CInstancePC*)m_pRecord;
    pParam->Set(2, 0, 0, (float)(int)(WORD)pRecord->Intellect);

    float fFactor = (float)pow(1.02, (int)GetLevel() - 1);
    float fRate = (float)(fFactor * 100.0);
    pParam->Set(54, 3, 0, fRate);
    pParam->Set(55, 3, 0, fRate);
    if (dwArg1 == 1)
    {
        pParam->Update();
        UpdateSpeed();
    }
    pParam->Set(140, 0, 0, 100.0f);
    pParam->Set(141, 0, 0, 100.0f);
    pParam->Set(60, 0, 0, 60.0f);
    pParam->Set(194, 0, 0, 0.0f);
    pParam->Set(196, 0, 0, 0.0f);
    pParam->Set(197, 0, 0, 0.0f);
    pParam->Set(195, 0, 0, 0.0f);
    pParam->Set(198, 0, 0, 0.0f);
    pParam->Set(199, 0, 0, 0.0f);
    pParam->Set(200, 0, 0, 0.0f);
}

// ---------------------------------------------------------------------------------------------
// The regeneration

// CGObjPC::vf362 (0x4E2990): a living player with penalty points outside a safe region loses 2%
// of slot 68 to the town guard (slot 319, 0x400); else, without the abnormal state 0x20 and
// with something to fill, standing (motion 0 or 4) he regenerates by the parameters 25 / 26
// (the flags +0xA2D / +0xA2C) through Recover (0x10).
void CGObjPC::RegenerateHPMP()
{
    if (GetLifeState() != 1)
        return;
    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    if (pRecord->PKPenaltyPoint > 0 &&
        !m_pRegion->m_pRef->IsBattleField)
    {
        int nDamage = (int)(GetMaxHP() * 0.019999999552965164);   // dbl_B45EC8, (float)0.02
        if (GetSingleton_CGame()->m_pTownGuard)
            TakeDamage((INT_PTR)GetSingleton_CGame()->m_pTownGuard, nDamage, 0, 0x400, 0);
        return;
    }
    if (m_AbnormalStatus.m_dwMask & 0x20)
        return;
    int nMaxHP = GetMaxHP();
    int nMaxMP = GetMaxMP();
    int nCurHP = GetCurHP();
    int nCurMP = GetCurMP();
    if (nMaxHP == nCurHP && nMaxMP == nCurMP)
        return;
    if (GetMotionState() && GetMotionState() != 4)
        return;
    int nHP = 0;
    int nMP = 0;
    if (m_byRegenHP)
        nHP = CalcRegen(&m_Param, 25, nMaxHP, 3577);
    if (m_byRegenMP)
        nMP = CalcRegen(&m_Param, 26, nMaxMP, 3586);
    Recover(nHP, nMP, 0x10);
}

// ---------------------------------------------------------------------------------------------
// The place after the creation

// sub_4E2C30 (__cdecl, place in edi; race, out, flag): *pOut is the place moved by 0 .. 30 in a
// random direction (TRUE) when the place is near a town point of the race or (flag set) within
// 1.0 of a teleport point of its region; FALSE with *pOut the place when neither, when the cell
// cannot be resolved or the move is refused.
BOOL CGObjPC::RandomizeSpawnPlace(GOBJ_PLACE* pPlace, BYTE byRace, GOBJ_PLACE* pOut, int nFlag)
{
    *pOut = *pPlace;
    if (TownPoint_IsNear(byRace, &pPlace->pos, pPlace->wRegionID) != 1 && nFlag)
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        TeleportMapView& map = (TeleportMapView&)g_pGameReferenceData->m_mapTeleport;
        DWORD dwCount = (DWORD)map.size();
        if (!dwCount)
            return FALSE;
        TeleportMapView::iterator it = map.begin();
        DWORD i = 0;
        for (;;)
        {
            Vector3 vPos;
            WORD wRegion;
            WORD w48;
            ((const AJ_POINT_RECORD*)it->second)->Get48(&vPos, &wRegion, &w48);
            if (wRegion && wRegion == pPlace->wRegionID && w48 >= 1)
            {
                float dx = vPos.x - pPlace->x;
                float dy = vPos.y - pPlace->y;
                float dz = vPos.z - pPlace->z;
                float fDist2 = dy * dy + dx * dx + dz * dz;
                if (sqrt((double)fDist2) <= 1.0f)
                    break;
            }
            ++i;
            ++it;
            if (i >= dwCount)
                return FALSE;
        }
    }

    if (!g_pRegionManager->ResolveCell(pPlace, 0))
        return FALSE;
    int nRoll = rand() % 101;
    float fBase;
    if (nRoll < 50)
        fBase = 20.0f;
    else if (nRoll < 80)
        fBase = 10.0f;
    else
        fBase = 0.0f;
    float fRand = (float)(rand() / 32767.0);
    fRand = (float)(fRand * 10.0);
    float fDist = fRand + fBase;
    float fAngle = (float)(rand() / 32767.0);
    fAngle = (float)(fAngle * 6.2831854820251465 + 0.0);    // dbl_B45C18 (float)(2 pi)
    pOut->x = (float)(cos((double)fAngle) * fDist + pOut->x);
    pOut->z = (float)(sin((double)fAngle) * fDist + pOut->z);
    if (g_pRegionManager->ResolveMove(1, 1, pPlace, pOut, 0, NULL))
    {
        *pOut = *pPlace;
        return FALSE;
    }
    return TRUE;
}

// CGObjPC::vf215 (0x4E2EC0): after CGObjChar's slot 215 the place: in a world one returns to,
// the randomized place (teleport points checked) or else the latest position and world of the
// record (layer 1); elsewhere the randomized place without the teleport check. With
// PCSpeedRatio above 1 the speeds come from the parameters 23 / 24 (slot 303 with 1). +0x1CB0 is
// the level record of the level (0 out of range; the lookup is inlined).
void CGObjPC::PostInitialize()
{
    CGObjChar::PostInitialize();
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = 0;
    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    GOBJ_PLACE* pPlace = &GetPlace();
    if (g_pGameWorldMgr->CanReturnTo(m_WorldContext.m_wWorldID) == 1)
    {
        BYTE byRace = m_pRecord->m_pRefObj->Country;
        if (CGObjPC::RandomizeSpawnPlace(pPlace, byRace, &place, 1) == 1)
        {
            *pPlace = place;
        }
        else
        {
            CInstancePC* pRecord = (CInstancePC*)m_pRecord;
            pPlace->wRegionID = pRecord->LatestRegion;
            pPlace->x = pRecord->PosX;
            pPlace->y = pRecord->PosY;
            pPlace->z = pRecord->PosZ;
            m_WorldContext.m_wWorldID = pRecord->WorldID;
            m_WorldContext.m_wLayerID = 1;
        }
    }
    else
    {
        BYTE byRace = m_pRecord->m_pRefObj->Country;
        if (CGObjPC::RandomizeSpawnPlace(pPlace, byRace, &place, 0) == 1)
            *pPlace = place;
    }

    if (1.0f < g_fPCSpeedRatio)
    {
        m_fWalkSpeed = GetParam(23);
        m_fRunSpeed = GetParam(24);
        SetSpeedMode(1);
    }
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    m_dw1CB0 = (DWORD_PTR)pRef->GetLevelData(GetLevel());
}

// sub_4E3760 (item in eax, owner pushed; the inventory operations slot 31, CGObjPC::vf312,
// CGItemEquip::DetachAbilityByItemOptLevel): an equipment item the player may wear (a devil
// spirit also needs the plus bonus 1) puts its stats and the abilities 1 / 2 / 3 onto him; a
// weapon refreshes the ranges, an armour the speed.
void CGItem::ApplyEquipToOwner(CGObj* pOwner)
{
    CGObjPC* pPC = static_cast<CGObjPC*>(pOwner);
    if (!this)
        return;
    if (!IsEquip())
        return;
    WORD wResult;
    if (!CheckReqLevel(pPC, &wResult))
        return;
    CGItemEquip* pEquip = static_cast<CGItemEquip*>(this);
    if (IsDevilSpirit() == 1)
    {
        wResult = 2;
        pEquip->AttachOptLevelBonus(&wResult);
        if (wResult != 1)
            return;
    }
    if (!RemoveParamKeeperItemEntry(pEquip, pPC))
        return;
    if (pEquip->ApplyItemAbility(pPC, 1, 0) != 1)
        return;
    if (pEquip->ApplyItemAbility(pPC, 2, 0) != 1)
        return;
    if (pEquip->ApplyItemAbility(pPC, 3, 1) != 1)
        return;
    if (IsWeapon())
        pPC->m_AutoCommandActor.RefreshRange();
    else if (IsArmor())
        pPC->UpdateSpeed();
}

// 0x4E3860
void CGObjPC::RemoveItemParamEntries(CGItem* pItem, int nMode)
{
    if (!pItem->IsEquip())
        BSAssertFail();
    CParamKeeper* pParam = &m_Param;
    if ((char)nMode == 1)
        pParam->RemoveFromAll((DWORD_PTR)pItem);
    else
        pParam->RemoveFromAllAndNotify((DWORD_PTR)pItem);
    CGCharSkillBlock* pSkillBlock = &m_SkillBlock;
    pSkillBlock->RemoveItemResists(pItem);
    if (pItem->IsSetItem())
    {
        DWORD dwSet = (DWORD)((const RefObjItem*)pItem->m_pRecord->m_pRefObj)->SetID;
        pParam->RemoveFromAllAndNotify(dwSet);
        pSkillBlock->RemoveItemResists((CGItem*)(DWORD_PTR)dwSet);
    }

    if (pItem->IsWeapon() == 1)
    {
        pParam->Set(33, 0, 0, 15.0f);
        pParam->Set(34, 0, 0, 30.599998f);
        // BUG(GS-674): 36 / 35 get 49.0 / 34.2 here, but 34.2 / 49.0 in slot 346.
        pParam->Set(36, 0, 0, 49.0f);
        pParam->Set(35, 0, 0, 34.2f);
        pParam->Set(37, 0, 0, 54.8f);
        m_AutoCommandActor.RefreshRange();
        return;
    }

    if (pItem->IsArmor() == 1)
    {
        const float* pafRate = &g_afPCResistRate[0][0] - 2;     // 0xC640C8
        WORD wTypeID;
        WORD wTypeID2;
        const WORD* pwType = pItem->GetTID(&wTypeID);
        WORD wID = (WORD)((*pItem->GetTID(&wTypeID2) >> 11) + 37);
        pParam->Set(wID, 0, 0, (float)(pafRate[2 * (*pwType >> 11)] * 100.0));
        pwType = pItem->GetTID(&wTypeID2);
        wID = (WORD)((*pItem->GetTID(&wTypeID) >> 11) + 43);
        pParam->Set(wID, 0, 0, (float)(pafRate[2 * (*pwType >> 11) + 1] * 100.0));

        BYTE byType = 0;
        float fSpeed = 0.0f;
        float fValue = 100.0f;
        if (GetEquipSetType(&byType))
        {
            switch (byType)
            {
            case 3:
            case 0x0B:
                break;
            case 2:
            case 0x0A:
                fSpeed = 10.0f;
                fValue = 90.0f;
                break;
            case 1:
            case 9:
                fSpeed = 20.0f;
                fValue = 80.0f;
                break;
            default:
                BSAssertFail();
                LogPrintf(0x2000000,
                          "RemoveParamKeeperItemEntry() - What the hell this equip set type? -_-; "
                          "(btType: %d)",
                          byType);
                break;
            }
        }
        pParam->Set(23, 2, 0, fSpeed);
        pParam->Set(24, 2, 0, fSpeed);
        pParam->Set(141, 0, 0, fValue);
        UpdateSpeed();
        return;
    }

    if (pItem->IsShield() == 1)
    {
        pParam->Set(58, 0, 0, 0.0f);
        pParam->Set(59, 0, 0, 0.0f);
    }
}

// ---------------------------------------------------------------------------------------------
// The data of the world entry (sub_403020)

// sub_4E3BB0 (player in edi): the player data through g_PCDataStream (the attach / detach and
// the writes are inlined): the local packed time, slot 294 (mode 1), the 64-bit value +0x11 of
// the quest data of "QEVENT_GUIDE" (0 without), the JID, the flags (1 a GM, 2 a client of kind
// 3), the client configuration (sub_4F0E80), the whisper names, the world / layer and
// sub_6149E0; sent as 0x34A5, the data in parts (0x3013), 0x34A6.
void CGObjPC::PrepareEnterWorld()
{
    g_PCDataBuffer.m_nWritePos = 0;
    g_PCDataBuffer.m_nReadPos = 0;
    CMsgStream& stream = g_PCDataStream;
    stream.AttachBuffer(&g_PCDataBuffer);
    DWORD dwNow = 0;
    PackedDateTime_GetLocal(&dwNow);
    stream.Write<DWORD>(dwNow);
    WriteToStream(&g_PCDataStream, 1);
    if (!g_pQuestManager)
        BSAssertFail();
    const BYTE* pQuest = g_pQuestManager->FindQuestByName("QEVENT_GUIDE");
    if (!pQuest)
        BSAssertFail();
    const BYTE* pData = m_QuestManager.FindQuestData((DWORD)((const RefQuest*)pQuest)->ID);
    __int64 nValue;
    if (pData)
        nValue = ((const sQuestManagerData*)pData)->m_nQuestData1;
    else
        nValue = 0;
    stream.Write<__int64>(nValue);        // ByteStream_WriteQword
    stream.Write<DWORD>(GetJID());
    BYTE byFlags = IsGM() != 0;
    if (IsClientKind3())
        byFlags |= 2;
    stream.Write<BYTE>(byFlags);
    SerializeClientConfig();
    m_WhisperMgr.Write();
    GOBJ_POSITION pos;
    stream.Write<DWORD>(*(const DWORD*)GetWorldID(&pos));
    if (!g_pManager_D6A9B0)
        BSAssertFail();
    g_pManager_D6A9B0->WriteToPCDataStream();
    stream.DetachBuffer(&g_PCDataBuffer);
    SendMsgToPeer(AllocMsgForPeer(0x34A5));
    SendBufferSplit(&g_PCDataBuffer, 0x3013);
    SendMsgToPeer(AllocMsgForPeer(0x34A6));
}

// sub_4E3EB0 (player in ebx): 0x3020 with the game ID and the game time (day, hour, minute).
void CGObjPC::SendEnterWorldData()
{
    CMsg* pMsg = AllocMsgForPeer(0x3020);
    pMsg->WriteBytes(&m_dwGameID, 4);
    CGameTime* pTime = &GetSingleton_CGame()->m_Time;
    pMsg->WriteBytes(&pTime->m_wDay, 2);
    pMsg->WriteBytes(&pTime->m_byHour, 1);
    pMsg->WriteBytes(&pTime->m_byMinute, 1);
    SendMsgToPeer(pMsg);
}

// CGObjPC::vf313 (0x4E3F30): the vital change of CGObjChar's slot 313 also goes to the client
// (0x3057: game ID, the dirty WORD +0xA0E, slot 310).
BYTE CGObjPC::SendVitalChange()
{
    BYTE byMode = CGObjChar::SendVitalChange();
    if (byMode)
    {
        CMsg* pMsg = AllocMsgForPeer(0x3057);
        pMsg->WriteBytes(&m_dwGameID, 4);
        pMsg->WriteBytes(&m_wDirty, 2);
        WriteVitalInfo(byMode, pMsg);
        SendMsgToPeer(pMsg);
    }
    return byMode;
}

// sub_4E3FB0 (player in edi; kind, value pushed; CGObjPC::vf201, vf91, vf93, sub_4E4D00): 0x304E
// with the kind and: 1 the gold of the record and the low byte of the value, 2 the skill points
// and the low byte, 3 the stat points, 4 the hwan count and the value, 16 the value; another
// kind is asserted (the kind byte alone is sent).
void CGObjPC::SendStatUpdate(BYTE byKind, DWORD dwValue)
{
    BYTE byValue = (BYTE)dwValue;
    CMsg* pMsg = AllocMsgForPeer(0x304E);
    pMsg->WriteBytes(&byKind, 1);
    CInstancePC* pRecord = PCRecord(m_pRecord);
    switch (byKind)
    {
    case 1:
        pMsg->WriteBytes(&pRecord->RemainGold, 8);
        pMsg->WriteBytes(&byValue, 1);
        break;
    case 2:
        pMsg->WriteBytes(&pRecord->RemainSkillPoint, 4);
        pMsg->WriteBytes(&byValue, 1);
        break;
    case 3:
        pMsg->WriteBytes(&pRecord->RemainStatPoint, 2);
        break;
    case 4:
        pMsg->WriteBytes(&pRecord->RemainHwanCount, 1);
        pMsg->WriteBytes(&dwValue, 4);
        break;
    case 16:
        pMsg->WriteBytes(&dwValue, 4);
        break;
    default:
        BSAssertFail();
        break;
    }
    SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// The buffs

// sub_4E4410 (player in esi, kind pushed; CGObjPC::vf391, sub_4E4170, sub_4E4340): the manager
// takes the buff kind for the player (sub_5E1870); a buff without donor (5, 8, 9) sends 0x3C82
// with the kind, any other kind also the minutes left and the points of the save-up buff (slot
// 0 of his member; nothing without one).
void CGObjPC::Sub4E4410(BYTE byKind)
{
    if (!g_pTrainingCampManager)
        BSAssertFail();
    CTrainingCampManager* pMgr = g_pTrainingCampManager;
    if (!pMgr->OnSaveUpBuffChanged((DWORD)GetID64(), byKind))
        return;
    if (TrainingCamp_IsBuffWithoutDonor(byKind) == 1)
    {
        CMsg* pMsg = AllocMsgForPeer(0x3C82);
        pMsg->WriteBytes(&byKind, 1);
        SendMsgToPeer(pMsg);
        return;
    }
    if (!m_pTrainingCamp)
        return;
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (!pMember)
        return;
    TrainingCampMemberBuffData* pBuff = pMember->GetSaveUpBuff();
    if (!pBuff || !pBuff->m_pRecord)
        return;
    int nLeft = MinutesLeft(pBuff->m_pRecord->StartingTime);
    CMsg* pMsg = AllocMsgForPeer(0x3C82);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&nLeft, 4);
    pMsg->WriteBytes(&pBuff->m_pRecord->RemainBuffPoint, 4);
    SendMsgToPeer(pMsg);
}

// sub_4E4580 (player in eax; kind, value, donor pushed; CGObjPC::vf391, sub_4E4170, the 0x7C85
// packet): the manager handles the buff of the donor (sub_5E1E50); when it did, 0xB483 with the
// kind, 1, its result, the donor and the value.
void CGObjPC::UpdateTrainingCampExpBuff(int nKind, DWORD dwValue, DWORD dwDonor)
{
    DWORD dwResult = 0;
    if (!g_pTrainingCampManager)
        BSAssertFail();
    if (!g_pTrainingCampManager->UpdateExpBuffOfPC(this, nKind, (int)dwValue, dwDonor,
                                                   &dwResult))
        return;
    CMsg* pMsg = AllocMsgForPeer(0xB483);
    BYTE byKind = (BYTE)nKind;
    BYTE byOne = 1;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&dwResult, 4);
    pMsg->WriteBytes(&dwDonor, 4);
    pMsg->WriteBytes(&dwValue, 4);
    SendMsgToPeer(pMsg);
}

// sub_4E4170 (player in eax; sub_4E4D90, the level change): a trainee ends his save-up buff
// (kind 8 for a member with buff 1 / 2) and, once per buff slot, the first donor buff of type 4
// (sub_4E4580 kind 8). The camp and the member are not checked.
void CGObjPC::Sub4E4170()
{
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (pMember->IsTrainee() != 1)
        return;
    if (pMember->m_dwBuffType12 == 1)
        Sub4E4410(8);
    for (DWORD i = 0; i < (DWORD)pMember->m_vecBuff.size(); ++i)
    {
        TrainingCampMemberBuffData* pBuff = pMember->FindDonorBuff();
        if (pBuff)
            UpdateTrainingCampExpBuff(8, 0, pBuff->m_pRecord->DonorCharID);
    }
}

// sub_4E4250 (player in eax, experience in edi; sub_4E41F0): a trainee's save-up buff takes the
// experience into its points (group 4); *pnExp becomes the new points.
void CGObjPC::SaveUpExp(int* pnExp)
{
    if (!m_pTrainingCamp)
        return;
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (!pMember)
        return;
    if (!pMember->IsTrainee())
        return;
    TrainingCampMemberBuffData* pBuff = pMember->GetSaveUpBuff();
    if (!pBuff)
        return;
    CInstanceTrainingCampBuffStatus* pRec = pBuff->m_pRecord;
    DBRecord_SetColumn(pRec, CInstanceTrainingCampBuffStatus::s_TableInfo, pRec->RemainBuffPoint,
                       pRec->RemainBuffPoint + *pnExp, 4);
    *pnExp = pBuff->m_pRecord->RemainBuffPoint;
}

// sub_4E42B0 (player in eax, three outs pushed; sub_4E41F0): the first donor buff of a leader or
// trainee gives up to 10 points (the record keeps the rest, group 4): *pnLeft the points left,
// *pnTaken the points taken, *pdwDonor the donor.
void CGObjPC::TakeDonorBuffPoints(int* pnLeft, int* pnTaken, DWORD* pdwDonor)
{
    if (!m_pTrainingCamp)
        return;
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (!pMember)
        return;
    if (!pMember->IsLeader() && !pMember->IsTrainee())
        return;
    TrainingCampMemberBuffData* pBuff = pMember->FindDonorBuff();
    if (!pBuff)
        return;
    CInstanceTrainingCampBuffStatus* pRec = pBuff->m_pRecord;
    int nPoints = pRec->RemainBuffPoint;
    int nOld = pRec->RemainBuffPoint;
    int nRest = nPoints - 10 < 0 ? 0 : nPoints - 10;
    DBRecord_SetColumn(pRec, CInstanceTrainingCampBuffStatus::s_TableInfo, pRec->RemainBuffPoint,
                       nRest, 4);
    int nNew = pBuff->m_pRecord->RemainBuffPoint;
    *pnLeft = nNew;
    *pnTaken = nOld - nNew;
    *pdwDonor = pBuff->m_pRecord->DonorCharID;
}

// sub_4E4340 (player in eax; sub_4E41F0): a camp member sends the buff state 0 (sub_4E4410).
void CGObjPC::Sub4E4340()
{
    if (m_pTrainingCamp)
        Sub4E4410(0);
}

// sub_4E4360 (player in esi; CGObjPC::vf92, sub_4E41F0): the donor buffs of the member
// (sub_5E3A20), 0 without a camp or member.
int CGObjPC::Sub4E4360()
{
    TrainingCampMember* pMember = FindOwnMember(this);
    if (!pMember)
        return 0;
    return pMember->CountDonorBuffs();
}

// sub_4E43A0 (player in esi; CGObjPC::vf92, sub_4E41F0): the save-up buff of the member is of
// type 2 (NoOp_7, IDA's name of 0x5E3AB0), 0 without a camp or member.
int CGObjPC::Sub4E43A0()
{
    TrainingCampMember* pMember = FindOwnMember(this);
    if (!pMember)
        return 0;
    return pMember->IsSaveUpBuffType2();
}

// sub_4E43E0 (player in esi; CGObjPC::vf92, sub_4E41F0): the buff flag +0x18 of the member, 0
// without a camp or member.
int CGObjPC::Sub4E43E0()
{
    TrainingCampMember* pMember = FindOwnMember(this);
    if (!pMember)
        return 0;
    return (int)pMember->m_dwBuffType12;
}

// sub_4E41F0 (__thiscall on the player, experience in eax; three outs and the kind pushed;
// CGObjPC::vf420): outside kind 2 from level 40 (byte +0x66 of the record): a member with buff
// type 1 / 2 saves the experience up unless that buff is of type 2, others end the buff state
// (sub_4E4340) and save up; with donor buffs the points of the first one are taken.
void CGObjPC::OnGainExpInCamp(int* pnExp, int* pnLeft, int* pnTaken, DWORD* pdwDonor, BYTE byKind)
{
    if (byKind == 2 && ((const CInstancePC*)m_pRecord)->MaxLevel >= 40)
        return;
    if (Sub4E43E0() == 1)
    {
        if (!Sub4E43A0())
            SaveUpExp(pnExp);
    }
    else
    {
        Sub4E4340();
        SaveUpExp(pnExp);
    }
    if (Sub4E4360() > 0)
        TakeDonorBuffPoints(pnLeft, pnTaken, pdwDonor);
}

// ---------------------------------------------------------------------------------------------
// The checks of the camp requests (0 / 1: allowed)

// sub_4E4680 (player in eax, out pushed; sub_518FD0, the creation of a camp): busy (0x6808),
// not alive (0x6807), below level 60 (0x6809), below 100000 gold (0x680A), in a camp (0x6812);
// a running penalty (timed job kind 2 / 7) gives 0x681C with its seconds left in *pdwOut.
WORD CGObjPC::CheckCreateCamp(DWORD* pdwOut)
{
    if (m_pLifeState[4] == 1)
        return 0x6808;
    if (GetLifeState() != 1)
        return 0x6807;
    if (GetLevel() < 60)
        return 0x6809;
    if (((CInstancePC*)m_pRecord)->RemainGold < 100000)
        return 0x680A;
    if (m_pTrainingCamp)
        return 0x6812;
    CTimedJob* pEntry = m_TimedJobMgr.FindJobWithID(TIMED_JOB_PENALTY, 7);
    if (!pEntry)
        return 1;
    // CDateTime::GetCurrent (0x4B51D0), CDateTime(__time32_t) (IDA's CTJ_PenaltyKeeper::
    // SetField_0x24), CDateTime::operator- (sub_975530): the seconds from now to the end.
    CDateTime now = CDateTime::GetCurrent();
    CDateTime end(pEntry->GetTimeToKeep());
    int nSpan = (int)(end - now).GetTotalSeconds();
    *pdwOut = nSpan < 0 ? 0 : nSpan;
    return 0x681C;
}

// Rewrite helper (LINKGAP pass 3; GObjPCProvidedB.h): CDateTime::GetCurrent (0x4B51D0) into the
// GS_DATETIME view of the quest code.
void GS_DATETIME::GetCurrent()
{
    C_ASSERT(sizeof(GS_DATETIME) == sizeof(CDateTime));
    *(CDateTime*)this = CDateTime::GetCurrent();
}

// sub_4E4780 (player in esi, out pushed; sub_519120): busy / not alive, no camp (3), not its
// leader (0x6816); *pdwOut gets sub_5DD350 of the camp, 0x681D when it is set, else 1.
WORD CGObjPC::CheckCampLeaderRequest(DWORD* pdwOut)
{
    if (m_pLifeState[4] == 1)
        return 0x6808;
    if (GetLifeState() != 1)
        return 0x6807;
    if (!m_pTrainingCamp)
        return 3;
    if (!m_pTrainingCamp->IsMemberLeader((DWORD)GetID64()))
        return 0x6816;
    DWORD dwValue = m_pTrainingCamp->GetFirstWeekSecondsLeft();
    *pdwOut = dwValue;
    return dwValue ? 0x681D : 1;
}

// sub_4E4800 (player in esi, game ID pushed; sub_519230): busy / not alive, no camp or the own
// game ID (3), not its leader (0x6816); 0x681F while the timed job kind 2 / 8 runs, else 1.
WORD CGObjPC::CheckCampInvite(DWORD dwGameID)
{
    if (m_pLifeState[4] == 1)
        return 0x6808;
    if (GetLifeState() != 1)
        return 0x6807;
    if (!m_pTrainingCamp)
        return 3;
    if (!m_pTrainingCamp->IsMemberLeader((DWORD)GetID64()))
        return 0x6816;
    if (dwGameID == m_dwGameID)
        return 3;
    return m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, 8) == 1 ? 0x681F : 1;
}

// sub_4E4890 (player in eax, inviter pushed; sub_519230): busy or byte 6 set (0x6806), not alive
// (3), a timed job kind 2 / 9 or 10 (0x681E); in a camp 0x680F for the inviter's camp, else
// 0x6812; 1 without a camp. The inviter's camp is not checked.
WORD CGObjPC::CheckCampJoin(CGObjPC* pInviter)
{
    if (m_pLifeState[4] == 1 || m_pLifeState[6])
        return 0x6806;
    if (GetLifeState() != 1)
        return 3;
    if (m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, 9) == 1 ||
        m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, 10) == 1)
        return 0x681E;
    CTrainingCampCommon* pCamp = m_pTrainingCamp;
    if (!pCamp)
        return 1;
    DWORD dwOther = ((CGuildCommon*)(CGuild*)pInviter->m_pTrainingCamp)->GetID();
    return ((CGuildCommon*)(CGuild*)pCamp)->GetID() != dwOther ? 0x6812 : 0x680F;
}

// CQue_CGObjNPCNPC::vf01 (0x4E4950, IDA's name; player in esi): busy or not alive (0x6808), the
// state 0x13 (0x6823), no camp ID (0x6824), no camp of the ID (3, the lookup takes the lower
// bound), not its leader (0x6816); 0x681F while the timed job kind 2 / 8 runs, else 1.
WORD CGObjPC::CheckCampLeaderAction()
{
    if (m_pLifeState[4] == 1)
        return 0x6808;
    if (GetLifeState() != 1)
        return 0x6808;
    if (m_pLifeState[PC_STATE_13])
        return 0x6823;
    DWORD dwCampID = GetTrainingCampID();
    if (!dwCampID)
        return 0x6824;
    CTrainingCampCommon* pCamp =
        (CTrainingCampCommon*)GetSingleton_CTrainingCampManager()->FindCampByID(dwCampID);
    if (!pCamp)
        return 3;
    if (!pCamp->IsMemberLeader((DWORD)GetID64()))
        return 0x6816;
    return m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, 8) == 1 ? 0x681F : 1;
}

// sub_4E4A10 (player in edi; sub_4E4A90, sub_5DF1E0): busy or not alive (0x6808), no camp ID
// (0x6824), no camp of the ID (3), not its leader (0x6816), else 1.
WORD CGObjPC::CheckCampLeader()
{
    if (m_pLifeState[4] == 1)
        return 0x6808;
    if (GetLifeState() != 1)
        return 0x6808;
    DWORD dwCampID = GetTrainingCampID();
    if (!dwCampID)
        return 0x6824;
    if (!g_pTrainingCampManager)
        BSAssertFail();
    CTrainingCampCommon* pCamp =
        (CTrainingCampCommon*)g_pTrainingCampManager->FindCampByID(dwCampID);
    if (!pCamp)
        return 3;
    return pCamp->IsMemberLeader((DWORD)GetID64()) ? 1 : 0x6816;
}

// sub_4E4A90 (player in edi; sub_5DF210): sub_4E4A10.
WORD CGObjPC::CheckCampLeader2()
{
    return CheckCampLeader();
}

// sub_4E4AA0 (player in esi; sub_5DF260): busy (0x6808), not alive or dead (3), a timed job
// kind 2 / 9 or 10 (0x681E); 0x6812 with a camp ID, else 1.
WORD CGObjPC::CheckCampApply()
{
    if (m_pLifeState[4] == 1)
        return 0x6808;
    if (GetLifeState() != 1 && GetLifeState() != 2)
        return 3;
    if (m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, 9) == 1 ||
        m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, 10) == 1)
        return 0x681E;
    return GetTrainingCampID() ? 0x6812 : 1;
}

// CGObjPC::vf91 (0x4E4B60): the gold of the record (a negative value counts as 0) changes by
// nAmount, at least 0 (group 3); nArg3 1 sends 0x304E kind 1 with nArg4. A reason (low byte)
// with more than 100000 either way, or the reasons 0x13 .. 0x15, writes an _LogItem 0x50. 0 for
// an amount of 0; the original leaves eax otherwise (here TRUE).
BOOL CGObjPC::OffsetGold(__int64 nAmount, int nReason, int nArg3, int nArg4)
{
    if (!nAmount)
        return FALSE;
    CInstancePC* pRecord = PCRecord(m_pRecord);
    __int64 nGold = pRecord->RemainGold;
    if (nGold < 0)
        nGold = 0;
    nGold += nAmount;
    if (nGold < 0)
        nGold = 0;
    DBRecord_SetColumn(pRecord, CInstancePC::s_TableInfo, pRecord->RemainGold, nGold, 3);
    if (nArg3 == 1)
        SendStatUpdate(1, (DWORD)nArg4);
    BYTE byReason = (BYTE)nReason;
    if (byReason)
    {
        if ((unsigned __int64)(nAmount + 100000) > 200000 || byReason == 0x13 ||
            byReason == 0x14 || byReason == 0x15)
        {
            GetSingleton_CLogBuilder()->LogItem(this, NULL, 0x50, 0xFE, 0xFE, byReason, nAmount,
                                                NULL, NULL, 0);
        }
    }
    return TRUE;
}

// CGObjPC::vf93 (0x4E4C60): the skill points of the record (a negative value asserted) change by
// the amount; a result below 0 takes the points to 0 (group 4). 0x304E kind 2 with the low byte
// of dwArg2 follows. FALSE for an amount of 0; the original leaves eax otherwise (here TRUE).
BOOL CGObjPC::OffsetSkillPoint(DWORD dwArg1, DWORD dwArg2)
{
    int nAmount = (int)dwArg1;
    if (!nAmount)
        return FALSE;
    CInstancePC* pRecord = PCRecord(m_pRecord);
    int nPoints = pRecord->RemainSkillPoint;
    if (nPoints < 0)
        BSAssertFail();
    int nSum = nPoints + nAmount;
    // BUG(GS-675): the overflow clamp compares a 32-bit sum with 0x7FFFFFFF (never above it), so
    // an overflowing gain makes the sum negative and the points become 0.
    if (nSum > 0x7FFFFFFF)
        nAmount = nSum - 0x7FFFFFFF;
    else if (nSum < 0)
        nAmount = -nPoints;
    nPoints += nAmount;
    if (nPoints < 0)
    {
        BSAssertFail();
        nPoints = 0;
    }
    DBRecord_SetColumn(pRecord, CInstancePC::s_TableInfo, pRecord->RemainSkillPoint, nPoints, 4);
    SendStatUpdate(2, (BYTE)dwArg2);
    return TRUE;
}

// sub_4E4140 (player in esi; sub_5C8BF0): 500000 gold (reason 4), then slot 157 (0x80, 0).
void CGObjPC::PayGold500000()
{
    OffsetGold(-500000, 4, 1, 0);
    BackupData(0x80, 0);
}

// sub_4E4650 (player in esi; sub_5DFCC0): 100000 gold (reason 0x16), then slot 157 (0x80, 0).
void CGObjPC::PayGold100000()
{
    OffsetGold(-100000, 0x16, 1, 0);
    BackupData(0x80, 0);
}

// CGObjPC::vf142 (0x4E4B30): 1 when the player is the master of his guild (the CharID +0x1C of
// the guild's record +8 is his ID); 0 without a guild.
int CGObjPC::CompareMyAndGuildMaster()
{
    const CGuildCommon* pGuild = PC_GetGuildData(m_pGuildMember);
    if (!pGuild)
        return 0;
    return (DWORD)GetID64() == (DWORD)pGuild->m_pMasterRecord->CharID;
}

// sub_4E4D00: the Hwan count (RemainHwanCount 0 .. 5) offset by nValue (a gain not while the
// body mode is 1), then the stat update 4 (sub_4E3FB0) with nArg.
void CGObjPC::AddHwanCount(int nValue, int nArg)
{
    CGObjChar* pChar = this;
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    if (!nValue)
        return;
    if (nValue > 0 && pPC->GetBodyMode() == 1)
        return;
    CInstancePC* pRecord = PCRecord(pPC);
    int nOld = pRecord->RemainHwanCount;
    int nCount = nOld + nValue;
    if (nCount < 0)
        nCount = 0;
    else if (nCount >= HWAN_COUNT_MAX)
        nCount = HWAN_COUNT_MAX;
    if (nCount == nOld)
        return;
    pRecord->SetColumn(&InstancePCData::RemainHwanCount, (BYTE)nCount);
    pPC->SendStatUpdate(4, (DWORD)nArg);
}

// sub_4E4D90 (__stdcall): the level of the record, the guild and the training camp (kind 6,
// and kind 2 above the old maximum, with the mastery check from level 40), the log 0x16. Above
// the old maximum level: MaxLevel, five stat points a level, the COS and auto invest parts and
// the default quests of the new levels. The level row follows; a level up heals, sends 0x3054
// (and 0x6904 to the shard manager when +0x2300 is 1); the level parameter, event 0x11 for a
// level up, the parameters 0x36 / 0x37 (1.02 ^ (level - 1) * 100), the equipment parameters,
// the stats and relations 8.
void CGObjPC::SetLevel(BYTE byOldLevel, BYTE byLevel)
{
    CInstancePC* pRecord = PCRecord(this);
    WORD wStatPoint = pRecord->RemainStatPoint;
    BYTE byMaxLevel = pRecord->MaxLevel;
    pRecord->SetColumn(&InstancePCData::CurLevel, byLevel);
    if (m_pGuildMember)
    {
        ((CGuild*)m_pGuildMember)->OnMemberLevel((DWORD)GetID64(), byLevel);
    }
    if (m_pTrainingCamp)
    {
        CTrainingCamp::SendMemberChanged(m_pTrainingCamp, (DWORD)GetID64(), 6, byLevel);
        if (byLevel > byMaxLevel)
        {
            if (byLevel >= LEVEL_MASTERY_40)
                Sub4E4170();
            CTrainingCamp::SendMemberChanged(m_pTrainingCamp, (DWORD)GetID64(), 2,
                                       byLevel);
        }
    }
    if (!g_pLogBuilder)
        BSAssertFail();
    int nLevel = byLevel;
    g_pLogBuilder->LogChar(NULL, this, 0x16, byOldLevel, byLevel);

    if (byLevel > byMaxLevel)
    {
        int nGained = nLevel - byMaxLevel;
        PCRecord(this)->SetColumn(&InstancePCData::MaxLevel, byLevel);
        if (wStatPoint >= 0xFFFA)
            BSAssertFail();
        PCRecord(this)->SetColumn(&InstancePCData::RemainStatPoint,
                                 (WORD)(wStatPoint + STAT_POINTS_PER_LEVEL * nGained));
        InvestStatPoints(nGained, nGained);
        m_COSManager.RefreshCartInventory();
        if (byLevel > LEVEL_AUTO_INVEST)
            SetAutoInvest(PCRecord(this)->AutoInvestExp & 0xFE);

        if (!g_pGameReferenceData)
            BSAssertFail();
        CReferenceData::RefDefaultQuestMap& mapQuest =
            ((CReferenceData*)g_pGameReferenceData)->m_mapDefaultQuest;
        size_t nCount = mapQuest.size();
        CReferenceData::RefDefaultQuestMap::iterator it = mapQuest.begin();
        for (size_t i = 0; i < nCount; ++i, ++it)
        {
            RefDefaultQuestRow* pRow = it->second;
            if (!pRow || pRow->b05 > byLevel || pRow->b05 <= byMaxLevel)
                continue;
            if (!g_pQuestManager)
                BSAssertFail();
            const BYTE* pQuest =
                g_pQuestManager->FindQuestByName(pRow->Name.c_str());
            if (pQuest)
                m_QuestManager.PrepareQuestData((DWORD)((const RefQuest*)pQuest)->ID);
        }
    }

    if (!g_pGameReferenceData)
        BSAssertFail();
    m_dw1CB0 = (DWORD_PTR)g_pGameReferenceData->GetLevelData(nLevel);
    if (byLevel > byOldLevel)
    {
        int nHP = GetMaxHP() - GetCurHP();
        int nMP = GetMaxMP() - GetCurMP();
        Recover(nHP, nMP, 0x80);
        CMsg* pMsg = GameMsg_Alloc(MSG_LEVEL_UP);
        *pMsg << m_dwGameID;
        SendToRegion(this, pMsg);
        if (m_dw2300 == 1)
        {
            CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
            pOut->SetOpcode(MSG_SHARD_LEVEL_UP);
            DWORD dwJID = GetJID();
            DWORD dwOne = 1;
            DWORD dwLevel = (DWORD)nLevel;
            *pOut << dwJID;
            *pOut << dwOne;
            *pOut << dwLevel;
            CMainProcess::SendToShardManager(pOut);
        }
    }
    m_Param.Set(0, 0, 0, (float)(int)PCRecord(this)->CurLevel);
    if (byLevel > byOldLevel)
        RaiseEvent2(0x11, 0, 0);

    // 1.02 ^ (level - 1) by squaring (the x87 loop of the original).
    double dBase = 1.02;                                                // dbl_B45EA0
    int nExponent = GetLevel() - 1;
    unsigned int uBits = (nExponent < 0) ? (unsigned int)-nExponent : (unsigned int)nExponent;
    double dResult = 1.0;
    for (;;)
    {
        if (uBits & 1)
            dResult *= dBase;
        uBits >>= 1;
        if (!uBits)
            break;
        dBase *= dBase;
    }
    if (nExponent < 0)
        dResult = 1.0 / dResult;
    float fRate = (float)dResult;
    fRate = (float)(fRate * 100.0);
    m_Param.Set(0x36, 3, 0, fRate);
    m_Param.Set(0x37, 3, 0, fRate);
    m_Inventory.RefreshEquipParamEntryForPC(1);
    m_AvatarInventory.RefreshEquipParamEntryForPC(1);
    UpdateExpRates();
    SendCharStats();
    NotifyRelations(8);
}

// CGObjPC::vf92 (0x4E5250): nArg1 the source (written back), (dwValue, nArg3) the experience,
// (nArg4, nArg5) the skill experience, nArg6 the bonus info (DWORD +0 / +4 / +8). Gains are
// scaled by the rate +0x2280. At level 110 the experience stops one short of the next level;
// above 110 it is dropped. Below level 140 the experience raises levels (row by row) or lowers
// one level; every 400 skill experience is a skill point (guild members gather every 10 for the
// guild). The save, the log 0x17 and 0x3056 follow.
BOOL CGObjPC::OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                             INT_PTR nArg6)
{
    __int64 nExp = (__int64)(((unsigned __int64)(DWORD)nArg3 << 32) | (DWORD)dwValue);
    __int64 nSkillExp = (__int64)(((unsigned __int64)(DWORD)nArg5 << 32) | (DWORD)nArg4);
    const DWORD* pdwBonus = (const DWORD*)nArg6;

    float fRate = m_fDropRate;
    if (nExp > 0)
        nExp = (__int64)((double)nExp * fRate);
    if (nSkillExp > 0)
        nSkillExp = (__int64)((double)nSkillExp * fRate);

    if (nExp > 0)
    {
        CInstancePC* pRecord = PCRecord(this);
        BYTE byCurLevel = pRecord->CurLevel;
        if (byCurLevel > LEVEL_CAP_EXP)
        {
            nExp = 0;
        }
        else if (byCurLevel == LEVEL_CAP_EXP)
        {
            const BYTE* pRow = (const BYTE*)m_dw1CB0;
            __int64 nLevelExp = LevelRow_GetExp(pRow);
            if (pRecord->ExpOffset + nExp >= nLevelExp)
            {
                __int64 nMax = nLevelExp - pRecord->ExpOffset - 1;
                if (nMax < 0)
                {
                    NetEngineLog(0x2000001,
                                 "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, "
                                 "Line: %d",
                                 0.0, (double)nMax, s_szGObjPCFile, 5253);
                    nExp = 0;
                }
                nMax = LevelRow_GetExp((const BYTE*)m_dw1CB0) - PCRecord(this)->ExpOffset - 1;
                if (nExp >= nMax)
                    nExp = nMax;
            }
        }
    }
    if (!nExp && !nSkillExp)
        return 0;

    int nOldLevel = GetLevel();
    int nNewLevel = nOldLevel;
    int nOldRatio = ExpRatio(this, (const BYTE*)m_dw1CB0);
    int nNewRatio = nOldRatio;
    if (GetLevel() < LEVEL_NO_EXP)
    {
        __int64 nRemain = PCRecord(this)->ExpOffset + nExp;
        const BYTE* pRow = (const BYTE*)m_dw1CB0;
        if (nRemain < 0)
        {
            nNewLevel = nOldLevel - 1;
            if (nNewLevel <= 0)
            {
                nNewLevel = 1;
                nRemain = 0;
            }
            else
            {
                if (!g_pGameReferenceData)
                    BSAssertFail();
                pRow = g_pGameReferenceData->GetLevelData(nNewLevel);
                if (pRow)
                    nRemain += LevelRow_GetExp(pRow);
            }
        }
        else if (pRow)
        {
            int nIndex = nOldLevel - 1;
            int nOffset = 4 * nOldLevel - 4;
            for (;;)
            {
                __int64 nLevelExp = LevelRow_GetExp(pRow);
                if (nRemain < nLevelExp)
                    break;
                // BUG(GS-691): the offset is a multiple of 4 and never 0x1B6.
                if (nOffset == LEVEL_ROW_OFFSET_STOP)
                {
                    nRemain = nLevelExp - 1;
                    break;
                }
                nRemain -= nLevelExp;
                ++nNewLevel;
                nOffset += 4;
                ++nIndex;
                if (!g_pGameReferenceData)
                    BSAssertFail();
                pRow = g_pGameReferenceData->GetLevelData(nIndex + 1);
                if (!pRow)
                    break;
            }
        }
        if (nRemain < 0)
        {
            LogPrintf(0x1000000,
                      "%s: RemainExpOffset is minus after Level down: RemainExpOffset: %I64d "
                      "[OldLvl: %d NewLvl: %d]",
                      GetCharName(), nRemain, nOldLevel, nNewLevel);
            nRemain = 0;
        }
        // sub_4F9600: the column setter of ExpOffset.
        PCRecord(this)->SetColumn(&InstancePCData::ExpOffset, nRemain);
        if (nOldLevel != nNewLevel)
            SetLevel((BYTE)nOldLevel, (BYTE)nNewLevel);
        if (pRow)
            nNewRatio = ExpRatio(this, pRow);
    }

    int nSkillPoints = 0;
    if (nSkillExp)
    {
        if (nSkillExp <= 0)
            BSAssertFail();
        __int64 nSum = (__int64)PCRecord(this)->SExpOffset + nSkillExp;
        if (nSum >= SKILL_EXP_PER_POINT)
        {
            nSkillPoints = (int)(nSum / SKILL_EXP_PER_POINT);
            nSum -= SKILL_EXP_PER_POINT * nSkillPoints;
            if (nSum < 0)
                BSAssertFail();
            OffsetSkillPoint((DWORD)nSkillPoints, 0);
            if (nSkillPoints > 0 && m_pGuildMember)
            {
                m_dw2184 += nSkillPoints;
                if ((int)m_dw2184 >= GUILD_SP_GATHER)
                {
                    GetSingleton_CGuildManager();
                    CGuild::GatherSkillPoints(this, (int)m_dw2184);
                    m_dw2184 = 0;
                }
            }
        }
        PCRecord(this)->SetColumn(&InstancePCData::SExpOffset, (int)nSum);
    }
    if (nExp < 0)
        m_dwLostExp = (DWORD)nExp;

    int nOldShown;
    int nNewShown;
    if (nOldLevel >= LEVEL_FINE_RATIO)
    {
        nOldShown = nOldRatio / 100;
        nNewShown = nNewRatio / 100;
    }
    else
    {
        nOldShown = nOldRatio / 1000;
        nNewShown = nNewRatio / 1000;
    }
    if (nOldShown != nNewShown || nOldLevel != nNewLevel)
    {
        BackupData(0x80, 0);
        if (!g_pLogBuilder)
            BSAssertFail();
        g_pLogBuilder->LogChar(NULL, this, 0x17, nOldRatio, nNewRatio);
    }
    if (nNewLevel == LEVEL_SAVE_EACH_SP && nOldShown == nNewShown && nSkillPoints > 0)
        BackupData(0x80, 0);

    BOOL bHigh = pdwBonus && Sub4E4360() > 0;
    BOOL bLow = pdwBonus && Sub4E43E0() == 1 && !Sub4E43A0();
    BYTE byFlags = (BYTE)((bHigh ? 0x10 : 0) | (bLow ? 1 : 0));
    CMsg* pMsg = AllocMsgForPeer(MSG_EXP);
    *pMsg << nArg1;
    *pMsg << nExp;
    *pMsg << nSkillExp;
    *pMsg << byFlags;
    if ((byFlags & 0x0F) == 1)
        *pMsg << pdwBonus[1];
    if ((byFlags & 0xF0) == 0x10)
    {
        *pMsg << pdwBonus[0];
        *pMsg << pdwBonus[2];
    }
    CParty* pParty = m_pParty;
    if (pParty && (pParty->m_byType & 1))
        SetStateByte0D(1);
    if (nNewLevel > nOldLevel)
        *pMsg << PCRecord(this)->RemainStatPoint;
    return SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// Command source

// CGObjPC::vf02 (0x4E5920): the JID of the login data; 0 (asserted) without a source.
DWORD CGObjPC::GetJID()
{
    CCmdSrcNet* pSource = PCCmdSource(this);
    if (!pSource)
    {
        BSAssertFail();
        return 0;
    }
    return pSource->m_Info.dwJID;
}

// CGObjPC::vf335 (0x4E5950)
int CGObjPC::IsGM()
{
    return (BYTE)PCCmdSource(this)->IsGMByLevel();
}

// CGObjPC::vf397 (0x4E5960)
int CGObjPC::vf397(DWORD dwArg1)
{
    return PCCmdSource(this)->HasGMPermission((WORD)dwArg1);
}

// CGObjPC::vf340 / vf341 (0x4E5980 / 0x4E59A0): the extra values 4 / 3 of the source.
int CGObjPC::GetUserExtra4(DWORD_PTR dwArg1)
{
    return (BYTE)PCCmdSource(this)->GetExtra(4, (DWORD*)dwArg1);
}

int CGObjPC::GetUserExtra3(DWORD_PTR dwArg1)
{
    return (BYTE)PCCmdSource(this)->GetExtra(3, (DWORD*)dwArg1);
}

// ---------------------------------------------------------------------------------------------
// Job and state

// sub_4E5940
BOOL CGObjPC::IsStateByte11Set()
{
    return m_pLifeState[0x11] == 1;
}

// CGObjPC::vf337 (0x4E59C0): the job state 3, 1 or 4.
int CGObjPC::IsTraderSideJob()
{
    BYTE byJob = GetJobState();
    return byJob == 3 || byJob == 1 || byJob == 4;
}

// CGObjPC::vf338 (0x4E59E0): the job state 2 or 4 (asked twice).
int CGObjPC::IsThiefSideJob()
{
    if (GetJobState() == 2)
        return 1;
    if (GetJobState() == 4)
        return 1;
    return 0;
}

// CGObjPC::vf294 (0x4E5A10): the record, the free battle team (mode 2 also AutoInvestExp), both
// inventories; mode 1 the skills, quests, spots and the block +0x22C0, mode 2 the transform
// (1 and its data, or 0); then slot 293. Modes other than 1 and 2 assert.
void CGObjPC::WriteToStream(CByteStream* pStream, int nMode)
{
    if (nMode != 1 && nMode != 2)
        BSAssertFail();
    m_pRecord->Write(pStream, nMode);
    pStream->Write<BYTE>(m_byFreeBattleTeam);
    if (nMode == 2)
        pStream->Write<BYTE>(((CInstancePC*)m_pRecord)->AutoInvestExp);
    m_Inventory.WriteToStream(pStream, nMode);
    m_AvatarInventory.WriteToStream(pStream, nMode);
    if (nMode == 1)
    {
        m_SkillBlock.WriteSkillListToStream(pStream);
        m_QuestManager.WriteToStream(pStream);
        m_SpotManager.WriteToStream(pStream);
        m_Block22C0.WriteToStream(pStream, nMode);
    }
    else if (m_Transform.pRefObj)
    {
        pStream->Write<BYTE>(1);
        if (m_Transform.pRefObj)
            m_Transform.Write(pStream);
    }
    else
    {
        pStream->Write<BYTE>(0);
    }
    WriteStateToStream(pStream, nMode);
}

// CGObjPC::vf293 (0x4E5B00): after the base, the names (mode 2: the character name for job
// state 4, else the nickname; other modes both), the trijob block, the state bytes 0x0C, the
// ride state and 0x0D (the game ID of the ridden COS for ride state 1; a ride state 1 without
// a COS is logged and set to 0). Mode 2 adds the job, the teleport state, the trijob value,
// the guild name, for job state 4 the guild block, the stall of its owner and the value of the
// asynchronous job 14. Every mode ends with the arena (and without it the flag world) data.
void CGObjPC::WriteStateToStream(CByteStream* pStream, int nMode)
{
    CGObjChar::WriteStateToStream(pStream, nMode);
    if (nMode == 2)
    {
        const char* pszName = (GetJobState() == 4) ? GetCharName() : GetNickName();
        pStream->WriteString(pszName);
    }
    else
    {
        pStream->WriteString(GetCharName());
        pStream->WriteString(GetNickName());
    }
    m_Trijob.WriteToStream(pStream, nMode);

    BYTE byRide = m_pLifeState[0x0E];
    DWORD dwRideID = m_COSManager.GetRideID();
    if (byRide == 1 && !dwRideID)
    {
        LogPrintf(0x2000001, "On OBJ_RIDESTATE_RIDE state ride cos is null!!!");
        m_pLifeState[0x0E] = 0;
        byRide = 0;
    }
    BYTE by0D = m_pLifeState[0x0D];
    pStream->Write<BYTE>(m_pLifeState[0x0C]).Write<BYTE>(byRide).Write<BYTE>(by0D);
    if (byRide == 1)
        pStream->Write<DWORD>(dwRideID);

    if (nMode == 2)
    {
        BYTE byStall = m_pLifeState[6];
        pStream->Write<BYTE>(GetTeleportState()).Write<BYTE>(byStall);
        pStream->Write<BYTE>(GetTradeScaleLevel());

        std::string strGuildName;
        if (m_pGuildMember)
            ((CGuild*)m_pGuildMember)->GetName(strGuildName);
        pStream->WriteString(strGuildName.c_str());

        if (GetJobState() == 4)
        {
            std::string strNickname;
            DWORD dwGuildCrest = 0;
            DWORD dwAllianceID = 0;
            DWORD dwAllianceCrest = 0;
            BYTE byAuthority = 0;
            BYTE byFlag = 0;
            if (m_pGuildMember)
            {
                CGuildCommon* pGuild = (CGuildCommon*)m_pGuildMember;
                GuildMember* pMember = pGuild->FindMember((DWORD)GetID64());
                if (!pMember)
                    BSAssertFail();
                const char* pszNickname = pMember->GetNickname();
                strNickname.assign(pszNickname, strlen(pszNickname));
                dwGuildCrest = ((CGuildCommon*)m_pGuildMember)->m_pRecord->CurCrestRev;
                dwAllianceID = ((CGuild*)m_pGuildMember)->GetAllianceIDChecked();
                byAuthority = pMember->GetSiegeAuthority();
                if (dwAllianceID)
                {
                    CAlliance* pAlliance =
                        GetSingleton_CGuildManager()->FindAlliance(dwAllianceID);
                    if (pAlliance)
                        dwAllianceCrest = (DWORD)pAlliance->GetCurCrestRevChecked();
                }
                byFlag = (BYTE)PC_GetGuildData(m_pGuildMember)->m_mapHostile.size() == 0;
            }
            pStream->Write<DWORD>(GetGuildID());
            pStream->WriteString(strNickname.c_str());
            pStream->Write<DWORD>(dwGuildCrest).Write<DWORD>(dwAllianceID)
                .Write<DWORD>(dwAllianceCrest);
            pStream->Write<BYTE>(byFlag);
            pStream->Write<BYTE>(byAuthority);
        }

        if (IsFMarketOwner() == 1)
        {
            if (m_pLifeState[6] != 4)
                BSAssertFail();
            pStream->WriteString(((CFleaMarket*)m_pStall)->m_Info.m_strTitle.c_str());
            pStream->Write<DWORD>(GetAvatarNoticeParam());
        }

        BYTE byValue = 0;
        if (m_pLifeState[0x13])
        {
            AsyncJob* pJob = m_AsyncJobMgr.FindJob(ASYNC_JOB_STATE13);
            if (pJob)
                byValue = (BYTE)(int)((AJStateChanger*)pJob)->m_fTimer;
        }
        pStream->Write<BYTE>(byValue);
    }

    if (!g_pBattleArenaManager)
        BSAssertFail();
    if (!g_pBattleArenaManager->WriteToStream(this, pStream))
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        g_pFlagWorldManager->WriteToStream(pStream, this);
    }
}

// CGObjPC::vf292 (0x4E6040): after the base, the entries of the map +0x2030 (a byte count,
// then each value's DWORD and byte), m_dw2300 and the buy-back list.
void CGObjPC::WriteMoveState(CMsg* pMsg, BYTE byValue)
{
    CGObjChar::WriteMoveState(pMsg, byValue);
    BYTE byCount = (BYTE)m_map2030.size();
    *pMsg << byCount;
    for (std::map<DWORD, PC_MAP2030_VALUE>::iterator it = m_map2030.begin();
         it != m_map2030.end(); ++it)
    {
        BYTE byFlag = (BYTE)it->second.dw04;
        *pMsg << it->second.dw00;
        *pMsg << byFlag;
    }
    *pMsg << m_dw2300;
    m_BuyBackList.Write(pMsg);
}

// CGObjPC::vf291 (0x4E6130): after the base, for its results 2 and 3 the entries of the map
// +0x2030 (byte count; DWORD key and byte each, inserted as {key, byte}), then m_dw2300 and for
// results 2 / 3 the buy-back list. Returns the base result.
BYTE CGObjPC::ReadMoveState(CMsg* pMsg)
{
    BYTE byResult = CGObjChar::ReadMoveState(pMsg);
    if (byResult == 2 || byResult == 3)
    {
        BYTE byCount;
        *pMsg >> byCount;
        for (BYTE i = 0; i < byCount; ++i)
        {
            DWORD dwKey;
            BYTE byFlag;
            *pMsg >> dwKey;
            *pMsg >> byFlag;
            PC_MAP2030_VALUE value;
            value.dw00 = dwKey;
            value.dw04 = byFlag;
            m_map2030.insert(std::make_pair(dwKey, value));
        }
    }
    *pMsg >> m_dw2300;
    if (byResult == 2 || byResult == 3)
        m_BuyBackList.Read(pMsg);
    return byResult;
}

// CGObjPC::vf310 (0x4E6330): HP above the maximum is lowered first; then the mode byte, HP (bit
// 0), MP (bit 1) and the abnormal states (bit 2).
void CGObjPC::WriteVitalInfo(BYTE byMode, CMsg* pMsg)
{
    int nMaxHP = GetMaxHP();
    if (GetCurHP() > nMaxHP)
        SetCurHP(GetMaxHP());
    *pMsg << byMode;
    if (byMode & 1)
    {
        int nHP = GetCurHP();
        *pMsg << nHP;
    }
    if (byMode & 2)
    {
        int nMP = GetCurMP();
        *pMsg << nMP;
    }
    if (byMode & 4)
        m_AbnormalStatus.WriteVitalInfo(pMsg);
}

// CGObjPC::vf157 (0x4E64D0): a negative ExpOffset is logged and set to 0; then the character
// data saver for (nArg1, nArg2), which goes back to its pool when it has nothing to save.
BOOL CGObjPC::BackupData(int nArg1, int nArg2)
{
    CInstancePC* pRecord = PCRecord(this);
    if (pRecord->ExpOffset < 0)
    {
        LogPrintf(0x1000000,
                  "%s: ExpOffset is minus while saving char data!: ExpOffset: %I64d "
                  "[CurLvl: %d, MaxLvl: %d]",
                  GetCharName(), pRecord->ExpOffset, (int)pRecord->CurLevel,
                  (int)pRecord->MaxLevel);
        PCRecord(this)->SetColumn(&InstancePCData::ExpOffset, (__int64)0);
    }
    AQ_CharDataSaver* pJob = AQ_CharDataSaver::Alloc();                // sub_441200
    if (!pJob->Init(this, nArg1, nArg2))
    {
        // Returns what slot 3 of the job leaves in eax.
        pJob->ReturnToPool();
        return FALSE;
    }
    return GameDBJob_Post(pJob, 1);
}

// CGObjPC::vf320 (0x4E63F0): the statements of the parts of the mask into the list (nArg1):
// 0x80 the base, 0x40 the inventory, always the COS, 0x10 the quests, 0x01 the chest, 0x100 the
// timed jobs, 0x200 the position, 0x400 the trijob block, 0x800 the client configuration. The
// CharID of the record is asserted.
void CGObjPC::BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID)
{
    if (!PCRecord(this)->CharID)
        BSAssertFail();
    StringList* pList = (StringList*)nArg1;
    if (nArg2 & 0x80)
        CGObjChar::BackupDB(nArg1, nArg2, 0);
    if (nArg2 & 0x40)
        m_Inventory.CollectUpdateQueries(pList);
    m_COSManager.BackupDB((INT_PTR)pList, (BYTE)nArg2, dwGameID);
    if (nArg2 & 0x10)
        m_QuestManager.CollectUpdateQueries(pList);
    if (nArg2 & 0x01)
        m_Chest.CollectUpdateQueries(pList);
    if (nArg2 & 0x100)
        m_TimedJobMgr.CollectUpdateQueries(pList);
    if (nArg2 & 0x200)
        m_WorldContext.CollectSaveQuery(pList);
    if (nArg2 & 0x400)
        m_Trijob.CollectUpdateQueries(pList);
    if (nArg2 & 0x800)
        m_ClientConfig.CollectUpdates(pList);
}

// CGObjPC::vf311 (0x4E67E0): a dead player (life state 2) gets the penalty of his killer (the
// ID +0x22A0, else the last attacker).
void CGObjPC::OnDeath(DWORD_PTR dwArg1)
{
    if (GetLifeState() != 2)
        return;
    DWORD dwKillerID = m_dw22A0;
    if (!dwKillerID)
    {
        dwKillerID = m_dwLastAttackerID;
        if (!dwKillerID)
            return;
    }
    ApplyDeathPenalty(CGame::FindObjectByID(dwKillerID));
}

// sub_4E6EC0: the PvP value is kept in the byte +0x1CB4.
void CGObjPC::ApplyDeathPenalty(CGObjChar* pKiller)
{
    BYTE byValue = (BYTE)CGObjPC::GetAbnormalPvPValue(pKiller, this);
    *(BYTE*)&m_dw1CB4 = byValue;
    switch (byValue)
    {
    case 1:
        TrijobDeathPenalty(pKiller);
        break;
    case 3:
    case 4:
    case 5:
        DeathPenalty(pKiller);
        break;
    case 6:
        SiegeDeathPenalty(pKiller);
        break;
    }
}

// sub_4E6820: the trijob experience lost (the level value of the player, sub_410370), then the
// experience of the lower of the two levels (6 x the penalty base) lowered by the reduce
// parameter.
void CGObjPC::TrijobDeathPenalty(CGObjChar* pKiller)
{
    if (!pKiller)
        return;
    CFormulae* pFormulae = g_pFormulae;
    if (!pFormulae)
        BSAssertFail();
    OffsetTrijobExp(-pFormulae->GetPCLevelValue(this));
    BYTE byKillerLevel = pKiller->GetLevel();
    BYTE byLevel;
    if (GetLevel() >= byKillerLevel)
        byLevel = pKiller->GetLevel();
    else
        byLevel = GetLevel();
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pRow = g_pGameReferenceData->GetLevelData(byLevel);
    if (!pRow)                                  // a level without row: no experience penalty
        return;
    int nBase = 6 * LevelRow_GetPenaltyBase(pRow);
    int nReduce = (int)(m_Param.GetValue(PARAM_DEATH_PENALTY_REDUCE) / 100.0 * nBase);
    if (nReduce > 0)
        nBase -= nReduce;
    if (nBase > 0)
    {
        __int64 nExp = -nBase;
        OffsetExpPoint((int)m_dwGameID, (DWORD)nExp, (int)(nExp >> 32), 0, 0, 0);
    }
}

// sub_4E6930: the chance of the item drop by the penalty points: 5 without, 30 below 4000, 50
// below 15000, 70 below 30000, else 100.
int CGObjPC::GetDeathDropChance()
{
    int nPoint = PCRecord(this)->PKPenaltyPoint;
    if (nPoint <= 0)
        return 5;
    if (nPoint < 4000)
        return 30;
    if (nPoint < 15000)
        return 50;
    return (nPoint >= 30000) ? 100 : 70;
}

// sub_4E6980: a player killer gets the experience of the victim (doubled for a murderer not
// killed in a guild war, PvP value 5). From level 11 the victim loses experience (by killer:
// player 0.4 % or 2 % for a murderer, monster 2 % or 6 % for a murderer, halved base for a thief
// monster) and, as a murderer, skill points (20 / 60); then the item drop by its chance. A
// murderer loses penalty points (600 / 200 for the PvP values 4 / 3) and a daily murder.
void CGObjPC::DeathPenalty(CGObjChar* pKiller)
{
    BOOL bNotGuildWar = *(BYTE*)&m_dw1CB4 != 5;
    BOOL bMurderer = PCRecord(this)->PKPenaltyPoint > 0;
    if (pKiller && pKiller->IsPC())
    {
        if (!g_pFormulae)
            BSAssertFail();
        int nExp = g_pFormulae->CalcPCExp(this, pKiller);
        if (bNotGuildWar && bMurderer)
            nExp += nExp;
        static_cast<CGObjPC*>(pKiller)->vf421((DWORD_PTR)this, (DWORD)nExp);
    }

    if (GetLevel() > DEATH_PENALTY_MIN_LEVEL)
    {
        int nSkillLoss = 0;
        if (pKiller)
        {
            const BYTE* pRow = (const BYTE*)m_dw1CB0;
            int nLoss;
            int nBase;
            if (pKiller->IsPC())
            {
                if (bNotGuildWar && bMurderer)
                {
                    nLoss = (int)((double)LevelRow_GetExp(pRow) * RATE_LOSS_NORMAL);
                    nBase = 100 * LevelRow_GetPenaltyBase(pRow);
                    nSkillLoss = 20;
                }
                else
                {
                    nLoss = (int)((double)LevelRow_GetExp(pRow) * RATE_LOSS_PVP);
                    nBase = 20 * LevelRow_GetPenaltyBase(pRow);
                }
            }
            else
            {
                if (bNotGuildWar && bMurderer)
                {
                    nLoss = (int)((double)LevelRow_GetExp(pRow) * RATE_LOSS_MURDERER);
                    nBase = 300 * LevelRow_GetPenaltyBase(pRow);
                    nSkillLoss = 60;
                }
                else
                {
                    nLoss = (int)((double)LevelRow_GetExp(pRow) * RATE_LOSS_NORMAL);
                    nBase = 100 * LevelRow_GetPenaltyBase(pRow);
                }
                if (pKiller->IsThiefMonster() == 1)
                    nBase = (int)((double)nBase * RATE_THIEF_MONSTER);
            }
            ApplyExpPenalty(this, nBase, nLoss, 6168);
        }

        int nSkillPoint = PCRecord(this)->RemainSkillPoint;
        if (nSkillLoss > 0 && nSkillPoint > 0)
        {
            if (nSkillPoint < nSkillLoss)
                nSkillLoss = nSkillPoint;
            if (nSkillLoss > 0)
                OffsetSkillPoint((DWORD)-nSkillLoss, 1);
        }

        int nChance = GetDeathDropChance();
        if (rand() % 101 <= nChance)
        {
            int nPoint = 0;
            if (bNotGuildWar)
                nPoint = PCRecord(this)->PKPenaltyPoint;
            BYTE bySlot = (BYTE)m_Inventory.RandomSelectNonEmptySlotForDeathPenalty(nPoint);
            if (bySlot != 0xFF)
            {
                STORAGE_UPDATE update;
                update.m_byOperation = 0x17;
                update.m_bySrcSlot = bySlot;
                CMsg msg;
                msg.Reset(0);
                update.Write(&msg, 0);
                StorageOperation((DWORD_PTR)&msg);
            }
        }
    }

    int nPointLoss;
    switch (*(BYTE*)&m_dw1CB4)
    {
    case 4:
        nPointLoss = PK_DEATH_LOSS_4;
        break;
    case 3:
        nPointLoss = PK_DEATH_LOSS_3;
        break;
    default:
        return;
    }
    if (PCRecord(this)->PKPenaltyPoint > 0)
        OffsetPKPenaltyPoint(-nPointLoss);
    if ((char)PCRecord(this)->DailyPK > 0)
        OffsetDailyPK(-1, FALSE);
}

// sub_4E6D60: the siege death; the player killer gets the experience, from level 11 the victim
// loses 20 % of the base (player killer 0.4 %, else 2 % of the level experience at most).
void CGObjPC::SiegeDeathPenalty(CGObjChar* pKiller)
{
    if (pKiller && pKiller->IsPC())
    {
        if (!g_pFormulae)
            BSAssertFail();
        int nExp = g_pFormulae->CalcPCExp(this, pKiller);
        static_cast<CGObjPC*>(pKiller)->vf421((DWORD_PTR)this, (DWORD)nExp);
    }
    if (GetLevel() <= DEATH_PENALTY_MIN_LEVEL || !pKiller)
        return;
    const BYTE* pRow = (const BYTE*)m_dw1CB0;
    int nLoss;
    int nBase;
    if (pKiller->IsPC())
    {
        nLoss = (int)((double)LevelRow_GetExp(pRow) * RATE_LOSS_PVP);
        nBase = 20 * LevelRow_GetPenaltyBase(pRow);
    }
    else
    {
        nLoss = (int)((double)LevelRow_GetExp(pRow) * RATE_LOSS_NORMAL);
        nBase = 100 * LevelRow_GetPenaltyBase(pRow);
    }
    nBase = (int)((double)nBase * RATE_SIEGE);
    ApplyExpPenalty(this, nBase, nLoss, 6300);
}

// CGObjPC::vf332 (0x4E6F30): the DWORD +0x1C of the object +0x1CB0.
int CGObjPC::GetRefObjDword250()
{
    return (int)((const RefLevelData*)m_dw1CB0)->GUST_Mob_Exp;
}

// CGObjPC::vf218 (0x4E6F40): the base, then the connection closed with reason 4. The original
// returns what sub_4DF050 leaves in eax.
BYTE CGObjPC::OnDecayed()
{
    BYTE byResult = CGObj::OnDecayed();
    Disconnect(4);
    return byResult;
}

// sub_4E67B0
void CGObjPC::ResetOnDie()
{
    m_PotionRecovery.Clear();
    m_AsyncJobMgr.RemoveJob(0, 6, 6);
    *(DWORD*)(m_pLifeState + 8) = 0;
}

// CGObjPC::vf235 (0x4E6FE0): the region; in a saved world the region, the position and the
// world of the record (LatestRegion / WorldID inline, the position by sub_4F9850). A player
// that had a region is saved (0x80); 0x3809 sends the region's m_wTime.
void CGObjPC::SetRegion(void* pRegion)
{
    CRegion* pOld = m_pRegion;
    m_pRegion = static_cast<CRegion*>(pRegion);
    if (IsSavedWorld(this))
    {
        PCRecord(this)->SetColumn(&InstancePCData::LatestRegion,
                                  (short)m_WorldContext.m_wRegionID);
        (PCRecord(this))->SetPosition(&m_WorldContext.m_vPos);
        PCRecord(this)->SetColumn(&InstancePCData::WorldID, (short)m_WorldContext.m_wWorldID);
    }
    if (pOld)
        BackupData(0x80, 0);
    CMsg* pMsg = AllocMsgForPeer(0x3809);
    *pMsg << m_pRegion->m_wTime;
    SendMsgToPeer(pMsg);
}

// CGObjPC::vf299 (0x4E6F60): with a region link and dwArg2 0, in a saved world the region,
// position and world of the record (sub_4F9920 / sub_4F9850 / sub_4F9950); then the base.
void CGObjPC::SetRegionLink(void* pLink, DWORD dwArg2)
{
    if (m_pRegionLink && !dwArg2 && IsSavedWorld(this))
    {
        // sub_4F9920 / sub_4F9950: the column setters of LatestRegion / WorldID.
        PCRecord(this)->SetColumn(&InstancePCData::LatestRegion,
                                  (short)m_WorldContext.m_wRegionID);
        (PCRecord(this))->SetPosition(&m_WorldContext.m_vPos);
        PCRecord(this)->SetColumn(&InstancePCData::WorldID, (short)m_WorldContext.m_wWorldID);
    }
    CGObjChar::SetRegionLink(pLink, dwArg2);
}

// CGObjPC::vf312 (0x4E7100; the callers call it directly): an equipment of the inventory slot (the
// byte of nSlot) changes its
// durability by nDelta (nothing for a broken one and no repair). An equipped item (slot below
// 13) that breaks leaves the parameter keeper; one repaired from 0 leaves and enters it again
// (sub_4E3760); both update the skills (sub_59F0E0) and send the stats. Then 0x3052 (slot, new
// durability); 1.
int CGObjPC::OffsetItemDurability(DWORD dwArg1, DWORD dwArg2)
{
    int nSlot = (int)dwArg1;
    int nDelta = (int)dwArg2;
    if (!nDelta)
        return 0;
    BYTE bySlot = (BYTE)nSlot;
    CGItem* pItem = m_Inventory.GetItem(bySlot);
    if (!pItem || !pItem->IsEquip())
        return 0;
    int nOld = pItem->GetRecord()->Data;
    if (!nOld && nDelta <= 0)
        return 0;
    int nNew = static_cast<CGItemEquip*>(pItem)->ChangeDurability(nDelta);
    if (bySlot < INVENTORY_EQUIP_SLOT_COUNT)
    {
        if (!nOld)
        {
            if (nNew)
            {
                RemoveItemParamEntries(pItem, 0);
                pItem->ApplyEquipToOwner(this);
                m_SkillBlock.ReapplyItemBuffs();
                SendCharStats();
            }
        }
        else if (!nNew)
        {
            RemoveItemParamEntries(pItem, 0);
            m_SkillBlock.ReapplyItemBuffs();
            SendCharStats();
        }
    }
    CMsg* pMsg = AllocMsgForPeer(0x3052);
    *pMsg << bySlot;
    *pMsg << nNew;
    SendMsgToPeer(pMsg);
    return 1;
}

// sub_4E7350: the overlap task of the main process (index 1 for nTask 1, else 0); without one
// (asserted) the job goes back to its pool and the result is FALSE. A job the task queue refuses
// goes back to its pool too (SendOverlapJob), so a FALSE result never leaves the job to the
// caller (except an owner-less job, which is asserted).
BOOL GameDBJob_Post(AQ_Base* pJob, int nTask)
{
    CMainProcess* pMain = g_pMainProcess;
    if (!pMain)
    {
        BSAssertFail();
        pMain = g_pMainProcess;
    }
    int nIndex = (nTask == 1) ? 1 : 0;
    CTask* pTask = NULL;
    if (nIndex > 6)
        BSAssertFail();
    else
        pTask = pMain->m_apOverlapTask[nIndex];
    if (!pTask)
    {
        BSAssertFail();
        pJob->ReturnToPool();
        return FALSE;
    }
    if (!pMain)
        BSAssertFail();
    return (BYTE)pMain->PostJobToTask(pJob, pTask);
}

/// sub_4E7250: the answer 2 with the error. eax: the send's result.
BOOL CGObjPC::SendError(WORD wOpcode, WORD wError)
{
    CMsg* pMsg = AllocMsgForPeer(wOpcode);
    BYTE byResult = 2;
    *pMsg << byResult;
    *pMsg << wError;
    return SendMsgToPeer(pMsg);
}

// sub_4E72A0: the NPC of the ID for an interaction of the player (the type filter 0x146); in
// range (1) it must be a NPC NPC (asserted) related to the player (the first relation of the
// player in the relation map of the NPC): 1, else 0x1C0D; otherwise the result of the find.
WORD CGObjPC::FindInteractionNPC(CGObjChar** ppNPC, DWORD dwTargetID)
{
    // BUG(GS-692): the original sets only the low word of the pushed filter.
    DWORD dwFilter = INTERACTION_NPC_TYPE_FILTER;
    *ppNPC = NULL;
    WORD wResult = FindTarget(dwTargetID, ppNPC, dwFilter);
    if (wResult != 1)
        return wResult;
    if (!(*ppNPC)->IsNPCNPC())
        BSAssertFail();
    CGObjRelation* pRelation = m_RelationMgr.GetRelation(0);
    if ((*ppNPC)->m_RelationMgr.HasObserver((CObserver*)pRelation))
        return 1;
    return ERROR_NO_INTERACTION;
}

// sub_4E7210: slot 312 with the repair points; on 1 the gold is paid (reason 0x18).
void CGObjPC::ApplyRepair(BYTE bySlot, int nRepair, __int64 nGold)
{
    CGObjChar* pPC = this;
    CGObjPC* pPlayer = static_cast<CGObjPC*>(pPC);
    int nResult = pPlayer->OffsetItemDurability(bySlot, nRepair);
    if (nResult == 1)
        pPlayer->OffsetGold(-nGold, 0x18, nResult, 0);
}

// ---------------------------------------------------------------------------------------------
// sub_4E73D0 / sub_4E9110

void CGObjPC::OnQuerySucceeded(AQ_Base* pJob)
{
    int nType = pJob->m_nType;
    QUERY_RESULT eResult;
    switch (nType)
    {
    case 0:
        eResult = OnCharDataLoaded(this, pJob);
        break;
    case 1:
        eResult = OnStorageUpdated(this, pJob);
        break;
    case 2:
        eResult = OnItemExchanged(this, pJob);
        break;
    case 3:
    case 24:
    case 29:
        eResult = QUERY_DONE;
        break;
    case 5:
        eResult = OnCOSJob(this, pJob);
        break;
    case 7:
        eResult = OnQuestDataJob(this, pJob);
        break;
    case 8:
        eResult = OnSlotUpdated(this, pJob);
        break;
    case 9:
        eResult = OnSilkSelected(this, pJob);
        break;
    case 10:
        eResult = OnTimedJobSaved(this, pJob);
        break;
    case 13:
        eResult = OnTrijobJob(this, pJob);
        break;
    case 14:
        eResult = OnItemMutated(this, pJob);
        break;
    case 17:
        eResult = OnStorageExpanded(this, pJob);
        break;
    case 18:
    case 22:
        eResult = OnPackageItemBought(this, pJob);
        break;
    case 25:
        eResult = OnWhisperBlocked(this, pJob);
        break;
    case 26:
        eResult = OnAvatarSpecialDone(this, pJob);
        break;
    case 27:
        eResult = OnItemQuotationLoaded(this, pJob);
        break;
    case 31:
        eResult = OnCollectionBookSaved(this, pJob);
        break;
    default:
        BSAssertFail();
        eResult = QUERY_DONE;
        break;
    }

    if (eResult == QUERY_DONE)
    {
        pJob->OnUnpost();
    }
    else if (eResult == QUERY_FAILED)
    {
        LogPrintf(0x1000000, "AQ succeeded but AsyncQueryCompleted() error occurred [AQType: %d]",
                  nType);
        Disconnect(4);
    }
}

// CGObjPC::vf329 (0x4E8F20): a new COS of the reference object (dwArg1) for the item (dwArg2,
// asserted to be an item; 2) by an AQ_COSManipulator of kind 0; *(WORD*)dwArg3 gets 1 or
// 0x1811.
int CGObjPC::vf329(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3)
{
    CGItem* pItem = (CGItem*)dwArg2;
    WORD* pwResult = (WORD*)dwArg3;
    if (!pItem->IsItem())
    {
        BSAssertFail();
        *pwResult = 2;
        return 0;
    }
    AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();               // sub_440040
    if (!pJob->Init((DWORD_PTR)pItem, 0, this, (DWORD_PTR)dwArg1))
    {
        pJob->ReturnToPool();
        *pwResult = COS_ERROR_SUMMON_FAILED;
        return 0;
    }
    if (!GameDBJob_Post(pJob, 1))
    {
        *pwResult = COS_ERROR_SUMMON_FAILED;
        return 0;
    }
    *pwResult = 1;
    return 1;
}

// CGObjPC::vf330 (0x4E8FC0): the COS of the character data (dwArg1; its record +0x20 the COS
// ID) for the item (dwArg2): not while the state byte 0x0D is set (0x1878) or the player is not
// alive (0x1889); an unknown COS is loaded (1). A known one is stored again unless the player
// rides and it can be ridden (0x1896) or it is not within 100 in a near region (0x1897); 1, or 2
// when it cannot be stored.
int CGObjPC::vf330(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3)
{
    CharData* pData = (CharData*)dwArg1;
    WORD* pwResult = (WORD*)dwArg3;
    if (m_pLifeState[0x0D])
    {
        *pwResult = COS_ERROR_BUSY;
        return 0;
    }
    if (GetLifeState() != 1)
    {
        *pwResult = COS_ERROR_NOT_ALIVE;
        return 0;
    }
    DWORD dwCOSID = (DWORD)((CInstanceCOS*)pData->m_pRecord)->ID;
    CGObjPC_COSManager* pMgr = &m_COSManager;
    COSData* pEntry = pMgr->FindDataByCOSID(dwCOSID);
    if (!pEntry)
    {
        pMgr->PostLoadJob(dwCOSID, dwArg2);
        *pwResult = 1;
        return 1;
    }
    CGObj* pCOS = GObj_Cast(pEntry->m_pCOS);
    if (m_pLifeState[0x0E] == 1 && pCOS->CanBeVehicle() == 1)
    {
        *pwResult = COS_ERROR_RIDING;
        return 0;
    }
    const WORD* pCOSRegion = Obj_Region(pCOS);
    const WORD* pRegion = &m_WorldContext.m_wRegionID;
    if (!RegionID::IsNear(pRegion, pCOSRegion))
    {
        *pwResult = COS_ERROR_TOO_FAR;
        return 0;
    }
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &m_WorldContext.m_vPos, Obj_Pos(pCOS),
                       pRegion, pCOSRegion);
    if (!(vOffset.Length() < COS_STORE_DISTANCE))
    {
        *pwResult = COS_ERROR_TOO_FAR;
        return 0;
    }
    int nResult = pMgr->StoreCOS((COSData*)pEntry);
    if (nResult)
    {
        *pwResult = 1;
        return 1;
    }
    *pwResult = 2;
    return nResult;
}

// The slot calls GItemCOSSummoner.cpp uses.
BOOL CGObjPC::SummonNewCOS(const RefObjCommon* pRefCOS, CGItem* pItem, WORD* pwResult)
{
    return vf329((DWORD_PTR)pRefCOS, (DWORD_PTR)pItem, (DWORD_PTR)pwResult);
}

void CGObjPC::SummonCOS(CharData* pData, CGItem* pItem, WORD* pwResult)
{
    vf330((DWORD_PTR)pData, (DWORD_PTR)pItem, (DWORD_PTR)pwResult);
}

void CGObjPC::OnQueryFailed(AQ_Base* pBase)
{
    int nType = pBase->m_nType;
    switch (nType)
    {
    case 1:
    {
        // A dropped item (operations 7, 0x0A, 0x12) that nobody owns leaves the world.
        AQ_StorageUpdater* pJob = static_cast<AQ_StorageUpdater*>(pBase);
        BYTE byOperation = pJob->m_Update.m_byOperation;
        if (byOperation != 7 && byOperation != 0x0A && byOperation != 0x12)
            break;
        CGItem* pItem = (CGItem*)(void*)CGame::FindObjectByID((DWORD)pJob->m_Update.m_adwParam[2]);
        if (!pItem)
            break;
        if ((DWORD_PTR)pItem != pJob->m_Update.m_adwParam[1])
            BSAssertFail();
        if (pItem->m_dwPickOwnerJID != 0xFFFFFFFF)
            BSAssertFail();
        if (!pItem->m_pOwner)
            GetSingleton_CGame()->RemoveObject(pItem);
        else
            BSAssertFail();
        break;
    }
    case 10:
    {
        AQ_TimedJob* pJob = static_cast<AQ_TimedJob*>(pBase);
        if (pJob->m_dwReleaseIfNoPC == 1 && pJob->m_pTimedJob)
        {
            pJob->m_pTimedJob->ReturnToPool();
            return;
        }
        break;
    }
    case 18:
    {
        // (The original read the update at the offset it has in AQ_StorageUpdater, inside the item
        // vectors of this job.)
        const STORAGE_UPDATE* pUpdate =
            &static_cast<AQ_StorageUpdaterForPacakageItem*>(pBase)->m_Update;
        if (pUpdate->m_byOperation == 0x2B && pUpdate->m_pPC)
            pUpdate->m_pPC->ReleaseTokens();
        break;
    }
    case 13:
    {
        AQ_Trijob* pJob = static_cast<AQ_Trijob*>(pBase);
        BYTE byResult = 2;
        DWORD dwError = 2;
        BYTE byKind = 0;
        switch (pJob->m_byKind)
        {
        case TRIJOB_QUERY_OLD_INFO:
        case TRIJOB_INSERT_SAFE_TRADE:
            SendError(0xB0E1, 2);
            break;
        case TRIJOB_ASSIGN_NICKNAME:
            byKind = 1;
            // fall through
        case TRIJOB_CAN_ASSIGN_NICKNAME:
        {
            CMsg* pMsg = AllocMsgForPeer(0xB0E3);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&dwError, 2);
            pMsg->WriteBytes(&byKind, 1);
            *pMsg << pJob->m_Data.szName;
            SendMsgToPeer(pMsg);
            break;
        }
        case TRIJOB_ADD_REWARD:
            LogPrintf(0x1000000, "AQ_Trijob for Update Reward Failed!!");
            break;
        case TRIJOB_DELETE_OLD_DATA:
            LogPrintf(0x1000000, "AQ_Trijob for Deleting Old Trijob Data Failed!!");
            break;
        case TRIJOB_GET_OLD_DATA:
        {
            CMsg* pMsg = AllocMsgForPeer(0xB0E6);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&dwError, 2);
            SendMsgToPeer(pMsg);
            LogPrintf(0x1000000, "AQ_Trijob for Getting Old Trijob Data Failed!!");
            break;
        }
        case TRIJOB_DELETE_SAFE_TRADE:
            LogPrintf(0x1000000, "AQ_Trijob for Deleting Safe Trade Data Failed!!");
            break;
        }
        break;
    }
    case 27:
    {
        CMsg* pMsg = AllocMsgForPeer(0xB4D4);
        DWORD dwCount = 0;
        pMsg->WriteBytes(&dwCount, 2);
        SendMsgToPeer(pMsg);
        break;
    }
    case 31:
        LogPrintf(0x2000001, "AQ_CollectionBook Failed!!");
        break;
    }
    LogPrintf(0x1000000, "AQ Failed! Log out!! [AQType: %d]", nType);
    Disconnect(4);
}

// ---------------------------------------------------------------------------------------------
// sub_4E9480 / sub_4E9AE0 / sub_4E9C40

void CGObjPC::SendStorageUpdate(DWORD dwOwnerID, STORAGE_UPDATE* pUpdate)
{
    BYTE byOperation = pUpdate->m_byOperation;
    if (byOperation == 4 || byOperation == 5)
        BSAssertFail();

    CGObjChar* pOwner;
    CGStorage* pStorage;
    if (dwOwnerID == m_dwGameID)
    {
        pOwner = this;
        pStorage = pUpdate->m_byOperation == 2 ? &m_Chest : &m_Inventory;
    }
    else
    {
        pOwner = CGame::FindObjectByID(dwOwnerID);
        if (!pOwner || !pOwner->IsChar())
            return;
        pStorage = &pOwner->m_Inventory;
    }
    if (!pStorage)
        return;

    // The gold a pet picked up for a party that shares the items: only its owner is told.
    if (pUpdate->m_bySlot == STORAGE_SLOT_GOLD && m_pParty &&
        (m_pParty->m_byType & 2))
    {
        CGObjChar* pPet = CGame::FindObjectByID(pUpdate->m_dwOwnerID);
        if (pPet && pPet->IsCOS() == 1)
            NotifyPetOwner(pPet, pUpdate);
        return;
    }

    CMsg* pMsg = AllocMsgForPeer(0xB034);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pUpdate->Write(pMsg, 1);

    switch (pUpdate->m_byOperation)
    {
    case 0x06:
    case 0x0E:
    case 0x11:
    case 0x15:
    case 0x1C:
    {
        if (pUpdate->m_bySlot == STORAGE_SLOT_GOLD)
        {
            DWORD dwGold = (DWORD)pUpdate->m_List.anValue[0];
            pMsg->WriteBytes(&dwGold, 4);
            break;
        }
        CGItem* pItem = pStorage->GetItem(pUpdate->m_bySlot);
        if (!pItem)
        {
            DWORD dwZero = 0;
            if (pUpdate->m_byOperation == 0x11 && pOwner->IsCart() &&
                pOwner->GetLifeState() == 2)
            {
                pMsg->WriteBytes(&dwZero, 4);
            }
            else if (pUpdate->m_adwParam[0] &&
                     (pUpdate->m_byOperation == 0x06 || pUpdate->m_byOperation == 0x11))
            {
                pMsg->WriteBytes(&dwZero, 4);
            }
            break;
        }
        BYTE byOp = pUpdate->m_byOperation;
        BOOL bPetNotice = FALSE;
        if (byOp == 0x06 || byOp == 0x1C)
        {
            if (pItem->IsQuest_n_EventItem())
                RaiseEvent2(9, 0, pItem);
            bPetNotice = TRUE;
        }
        else if (byOp == 0x11)
        {
            if (IHaveCart())
            {
                GetSingleton_CGame();
                CGame::AddCaravan(m_dwGameID);
            }
            bPetNotice = TRUE;
        }
        else if (byOp == 0x0E && pItem->IsQuest_n_EventItem())
        {
            RaiseEvent2(9, 0, pItem);
        }
        // A pick-up by another pet than the player's pick-up pet: its owner is told too.
        DWORD dwPetID = pUpdate->m_dwOwnerID;
        if (bPetNotice && dwPetID && dwPetID != m_dwGameID)
        {
            CGObjCOS* pPickupPet = m_COSManager.FindSilkPet();
            if (!pPickupPet || dwPetID != pPickupPet->m_dwGameID)
            {
                CGObjChar* pPet = CGame::FindObjectByID(dwPetID);
                if (pPet)
                {
                    if (pPet->IsCOS() != 1)
                        BSAssertFail();
                    if (pPet->IsCOS() == 1)
                        NotifyPetOwner(pPet, pUpdate);
                }
            }
        }
        CMsgStream& stream = AttachPCDataStream(pMsg);
        pItem->WriteToStream(&stream, 1);
        stream.Detach(pMsg);
        break;
    }
    case 0x07:
    case 0x0A:
    case 0x12:
    {
        CGItem* pItem = (CGItem*)(void*)CGame::FindObjectByID((DWORD)pUpdate->m_adwParam[2]);
        if (!pItem)
            break;
        if ((DWORD_PTR)pItem != pUpdate->m_adwParam[1])
            BSAssertFail();
        if (pItem->m_dwPickOwnerJID != 0xFFFFFFFF)
            BSAssertFail();
        if (pItem->m_pOwner)
            Disconnect(4);
        else if (pUpdate->m_dw118)
            pItem->SetPickOwner(pUpdate->m_dw118);
        else
            pItem->ReleasePickOwner();
        break;
    }
    case 0x09:
    {
        DWORD_PTR dwRefObjID = pUpdate->m_adwParam[1];
        const RefObjCommon* pRefObj = (const RefObjCommon*)(const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefObjID);
        if (pRefObj && InstanceItem_IsTypeID(pRefObj->TypeID, 3, 9))
            RaiseEvent2(0x15, 0, (void*)pRefObj->CodeName128.c_str());
        break;
    }
    case 0x08:
    case 0x2B:
    {
        CGItem* pItem = pStorage->GetItem(pUpdate->m_bySlot);
        WORD wTypeID;
        if (pItem && RefObj_TypeIdIsClass0C(*pItem->GetTID(&wTypeID)))
            RaiseEvent2(0x27, 0, pItem);
        ApplyUpdatePrice(pUpdate);
        break;
    }
    case 0x13:
    case 0x18:
        ApplyUpdatePrice(pUpdate);
        break;
    case 0x03:
    {
        CGItem* pItem = pStorage->GetItem(pUpdate->m_bySlot);
        if (pItem && pItem->IsQuest_n_EventItem())
            RaiseEvent2(0x20, 0, pItem);
        break;
    }
    case 0x02:
    {
        CGItem* pItem = pStorage->GetItem(pUpdate->m_bySlot);
        if (pItem && pItem->IsQuest_n_EventItem())
            RaiseEvent2(0x3B, 0, pItem);
        break;
    }
    case 0x2A:
    {
        DWORD dwZero = 0;
        pMsg->WriteBytes(&dwZero, 4);
        break;
    }
    default:
        break;
    }

    byOperation = pUpdate->m_byOperation;
    if (byOperation == 0x2B && pUpdate->m_pPC)
        pUpdate->m_pPC->ReleaseTokens();
    byOperation = pUpdate->m_byOperation;
    if (byOperation == 0x18 || byOperation == 0x2B || byOperation == 0x13 || byOperation == 0x08)
    {
        // The rent infos of the new items.
        CMsgStream& stream = AttachPCDataStream(pMsg);
        int nSlots = (BYTE)pUpdate->m_vec64.size();
        for (int i = 0; i < nSlots; ++i)
        {
            CGItem* pItem = pStorage->GetItem(pUpdate->m_vec64.at(i));
            if (pItem)
                pItem->GetRecord()->WriteRentItemInfo(&stream, 1);
        }
        stream.Detach(pMsg);
    }
    SendMsgToPeer(pMsg);
}

void CGObjPC::ApplyUpdatePrice(STORAGE_UPDATE* pUpdate)
{
    const RefPrice& price = *(const RefPrice*)&pUpdate->m_List;

    // The silk currencies 1, 2 and 4 (the masks 2, 4 and 0x10).
    RefPrice::GetCurrencyTypeTable();
    BOOL bSilk = (price.dwMask & 2) != 0;
    if (!bSilk)
    {
        RefPrice::GetCurrencyTypeTable();
        bSilk = (price.dwMask & 4) != 0;
    }
    if (!bSilk)
    {
        RefPrice::GetCurrencyTypeTable();
        bSilk = (price.dwMask & 0x10) != 0;
    }
    if (bSilk)
    {
        if (price.aCost[1] >= 0x7FFFFFFF || price.aCost[2] >= 0x7FFFFFFF ||
            price.aCost[4] >= 0x7FFFFFFF)
        {
            BSAssertFail();
        }
        SetSilk((int)price.aCost[1], (int)price.aCost[2], (int)price.aCost[4], 1);
    }

    RefPrice::GetCurrencyTypeTable();
    if (price.dwMask & 8)
    {
        if (price.aCost[3] >= 0x7FFFFFFF)
            BSAssertFail();
        if (!g_pGuildManager)
            BSAssertFail();
        g_pGuildManager->SendGatheredSPChange(6, pUpdate->m_dwGuildID, GetJID(), -(int)price.aCost[3]);
        return;
    }

    RefPrice::GetCurrencyTypeTable();
    if (!(price.dwMask & 0x20))
        return;
    if (price.aCost[5] >= 0x7FFFFFFF)
        BSAssertFail();
    DWORD dwCharID = (DWORD)GetID64();
    CTrainingCampCommon* pCamp = m_pTrainingCamp;
    if (!pCamp)
        return;
    TrainingCampMember* pMember = pCamp->FindMember(dwCharID);
    if (!pMember)
        return;
    int nHonor = pMember->AddHonorPoint(-(int)price.aCost[5]);
    CTrainingCamp::SendMemberChanged(pCamp, dwCharID, 3, nHonor);
}

void CGObjPC::OnEquipMoved(STORAGE_UPDATE* pUpdate, std::vector<CGItem*>* pvecEquipped,
                           std::vector<CGItem*>* pvecUnequipped)
{
    // The kind of the move: 1 an inventory move, 2 an avatar move (0x23 / 0x24), 4 the drop of
    // an equipped item (operation 7); 0x4000 an item put on, 0x8000 an item taken off.
    CGStorage* pStorage = NULL;
    DWORD dwKind = 0;
    BYTE byOperation = pUpdate->m_byOperation;
    if (byOperation == 0 && (pUpdate->m_byMoveType == 0 || pUpdate->m_byMoveType == 3))
    {
        pStorage = &m_Inventory;
        BYTE bySrc = pUpdate->m_bySrcSlot;
        dwKind = 1;
        if (bySrc >= INVENTORY_EQUIP_SLOTS)
        {
            if (bySrc < INVENTORY_SLOT_LIMIT && pUpdate->m_bySlot < INVENTORY_EQUIP_SLOTS)
                dwKind = 0x4001;
        }
        else if (pUpdate->m_bySlot >= INVENTORY_EQUIP_SLOTS &&
                 pUpdate->m_bySlot < INVENTORY_SLOT_LIMIT)
        {
            dwKind |= 0x8000;
        }
    }
    else if (byOperation == 0x23 || byOperation == 0x24)
    {
        dwKind = 2;
        if (byOperation == 0x24)
        {
            pStorage = &m_AvatarInventory;
            dwKind = 0x4002;
        }
        if (byOperation == 0x23)
        {
            pStorage = &m_Inventory;
            dwKind |= 0x8000;
        }
    }
    else if (byOperation == 7 && pUpdate->m_bySrcSlot < INVENTORY_EQUIP_SLOTS)
    {
        dwKind = 4;
    }

    if (!(dwKind & 3))
    {
        if (!(dwKind & 4))
            return;
        CGItem* pItem = (CGItem*)pUpdate->m_adwParam[1];
        if (!pItem)
            return;
        CMsg* pMsg = GameMsg_Alloc(0x3039);
        DWORD dwRefObjID = pItem->GetRefObjID();
        pMsg->WriteBytes(&m_dwGameID, 4);
        pMsg->WriteBytes(&pUpdate->m_bySrcSlot, 1);
        pMsg->WriteBytes(&dwRefObjID, 4);
        SendToRegion(this, pMsg);
        if (pItem->IsJobEquip())
            return;
        pvecUnequipped->push_back(pItem);
        if (pItem->IsJobSuit())
            SetJobState(4);
        return;
    }

    if (dwKind & 0x4000)
    {
        CGItem* pItem = pStorage->GetItem(pUpdate->m_bySlot);
        if (!pItem)
            return;
        if (pItem->IsVisibleEquip() == 1)
        {
            CMsg* pMsg = GameMsg_Alloc(0x3038);
            pMsg->WriteBytes(&m_dwGameID, 4);
            pMsg->WriteBytes(&pUpdate->m_bySlot, 1);
            CMsgStream& stream = AttachPCDataStream(pMsg);
            pItem->WriteToStream(&stream, 2);
            stream.Detach(pMsg);
            SendToRegion(this, pMsg);
        }
        if (pItem->IsEquip() == 1)
        {
            pvecEquipped->push_back(pItem);
            m_apBindingOptionOP[2]->PutOnTheBindingItem(this, pItem);
            RaiseEvent2(0x0C, 0, pItem);
            if (pItem->IsJobSuit())
            {
                m_dw2178 = 0x0A;
                BYTE byJob;
                if (pItem->IsTraderSuit())
                    byJob = 1;
                else if (pItem->IsJobSuitType2())
                    byJob = 2;
                else
                    byJob = 3;
                SetJobState(byJob);
            }
        }
        // A swap: the item that was in the equipment slot is taken off.
        if (pUpdate->m_byMoveType != 3)
            return;
        CGItem* pFrom = pStorage->GetItem(pUpdate->m_bySrcSlot);
        if (!pFrom)
        {
            LogPrintf(0x2000000, "Equip swapping, from slot is null while [Name: %s]",
                      GetCharName());
            return;
        }
        if (!pFrom->IsEquip())
            return;
        pvecUnequipped->push_back(pFrom);
        m_apBindingOptionOP[2]->PutoutTheBindingItem(this, pFrom);
        return;
    }

    if (!(dwKind & 0x8000))
        return;
    CGItem* pItem = pStorage->GetItem(pUpdate->m_bySlot);
    if (!pItem)
        return;
    if (pItem->IsVisibleEquip() == 1)
    {
        CMsg* pMsg = GameMsg_Alloc(0x3039);
        DWORD dwRefObjID = pItem->GetRefObjID();
        pMsg->WriteBytes(&m_dwGameID, 4);
        pMsg->WriteBytes(&pUpdate->m_bySrcSlot, 1);
        pMsg->WriteBytes(&dwRefObjID, 4);
        SendToRegion(this, pMsg);
    }
    if (pItem->IsEquip() != 1)
        return;
    pvecUnequipped->push_back(pItem);
    m_apBindingOptionOP[2]->PutoutTheBindingItem(this, pItem);
    if (pItem->IsJobSuit())
        SetJobState(4);
}

// ---------------------------------------------------------------------------------------------
// Trade

// sub_4EA050
BOOL CGObjPC::CanStartTrade()
{
    if (QB_IsBlocked(0x100))
        return FALSE;
    if (GetLifeState() != 1)
        return FALSE;
    BYTE* pState = m_pLifeState;
    if (pState[6] || pState[7] == 1)
        return FALSE;
    if (m_dwTradeID)
        BSAssertFail();
    return TRUE;
}

// sub_4EA0A0
void CGObjPC::SetTradeID(DWORD dwTradeID)
{
    m_dwTradeID = dwTradeID;
    if (dwTradeID)
        m_Inventory.ProtectItemsFromPenaltyDrop(1);
    else
        m_Inventory.ProtectItemsFromPenaltyDrop(0);
}

// sub_4EA0D0: the parameters of the query type (jump table 0x4EA149): 2, 3, 7 the value; 4, 8
// the value and the three DWORDs; 10 three DWORDs the value points to; 1, 5, 6, 9 nothing;
// other types assert. A job that does not start is deleted.
BOOL trs_wait_response::Post(BYTE byQueryType, DWORD_PTR dwValue, CGObjChar* pTarget,
                             DWORD dwRequesterID, DWORD dwRequestValue, DWORD dwParam2,
                             DWORD dwParam3, DWORD dwParam4)
{
    trs_wait_response* pJob = new trs_wait_response(pTarget->m_dwGameID, 0x3080);
    pJob->m_dwRequester = dwRequesterID;
    pJob->m_dwSubjectID = dwRequestValue;
    pJob->m_byQueryType = byQueryType;
    pJob->m_dwTarget = pTarget->m_dwGameID;
    switch (byQueryType)
    {
    case 1:
    case 5:
    case 6:
    case 9:
        break;
    case 2:
    case 3:
    case 7:
        pJob->m_dwParam1 = dwValue;
        break;
    case 4:
    case 8:
        pJob->m_dwParam1 = dwValue;
        pJob->m_dwParam2 = dwParam2;
        pJob->m_dwParam3 = dwParam3;
        pJob->m_dwParam4 = dwParam4;
        break;
    case 10:
    {
        const DWORD* pdwData = (const DWORD*)dwValue;
        DWORD* pdwJob = (DWORD*)&pJob->m_GuildJob;
        pdwJob[0] = pdwData[0];
        pdwJob[1] = pdwData[1];
        pdwJob[2] = pdwData[2];
        break;
    }
    default:
        BSAssertFail();
        break;
    }
    if (!pJob->Start())
    {
        delete pJob;
        return FALSE;
    }
    return TRUE;
}

// sub_4E7310
INT_PTR transaction::Start()
{
    if (!g_pOverlappedJobMgr)
        BSAssertFail();
    if (g_pOverlappedJobMgr->Start(this) == 1)
        return TRUE;
    OnFailure(2);
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// Party

// sub_4EA200
BYTE CGObjPC::GetPartyFlags()
{
    CGObjChar* pPC = this;
    CGObjPC* pPlayer = static_cast<CGObjPC*>(pPC);
    if (!pPlayer->m_pParty)
        BSAssertFail();
    return PCParty(pPlayer)->m_byType;
}

// sub_4EA230
int CGObjPC::GetPartyMemberCount()
{
    CGObjChar* pPC = this;
    CGObjPC* pPlayer = static_cast<CGObjPC*>(pPC);
    if (!pPlayer->m_pParty)
        BSAssertFail();
    return (int)PCParty(pPlayer)->m_listMember.size();
}

// sub_4EA260
void CGObjPC::SetParty(CParty* pParty)
{
    m_pParty = pParty;
    if (pParty)
        m_pLifeState[7] = 2;
    else
        m_pLifeState[7] = 0;
}

// sub_4EA280: 0 also when the object is not a player; the skill code asks every character of an
// area (the original read +0x1CB8 of a monster then).
DWORD CGObjPC::GetPartyID()
{
    CParty* pParty = (CParty*)GetParty();
    if (!pParty)
        return 0;
    return pParty->m_dwID;
}

// sub_4EA5C0
BOOL CGObjPC::IsPartyMaster()
{
    CParty* pParty = PCParty(this);
    if (!pParty)
        return FALSE;
    return GetJID() == pParty->m_dwMasterJID;
}

// CGObjPC::vf420 (0x4EA6A0): the experience and skill experience for the damage dwDamage on
// pTarget, scaled by fRate; with flag 2 the experience ratio of the settings (the party one
// for a party member), with flag 1 the bonus parameters, the premium skill experience, the
// event bonuses and the training camp bonus of a trainee. The gold pets share the kill in any
// case. The original leaves eax of sub_4FCB00 (void).
int CGObjPC::GainKillExp(CGObjChar* pTarget, DWORD dwDamage, float fRate, int nFlags)
{
    if (!dwDamage)
        return 0;

    __int64 nPartyExp = 0;
    __int64 nPartySP = 0;
    __int64 nBonusExp = 0;
    __int64 nBonusSP = 0;
    int nExpBonus = 0;
    int nSpBonus = 0;
    if (nFlags & 1)
    {
        nExpBonus = (int)m_Param.GetValue(PARAM_KILL_EXP_BONUS);
        nSpBonus = (int)m_Param.GetValue(PARAM_KILL_SP_BONUS);
        nExpBonus += (int)m_Param.GetValue(PARAM_KILL_EXP_BONUS2);
        nSpBonus += (int)m_Param.GetValue(PARAM_KILL_SP_BONUS2);
    }
    __int64 nPremium = 0;
    if (nFlags & 3)
        nPremium = (int)m_Param.GetValue(PARAM_KILL_PREMIUM_SP);

    float fFullExp = 0.0f;
    if (!g_pFormulae)
        BSAssertFail();
    float fDamage = (float)dwDamage;
    __int64 nExp = (__int64)g_pFormulae->CalcExp(pTarget, &fFullExp, this, fDamage);
    if (!g_pFormulae)
        BSAssertFail();
    int nSP = g_pFormulae->CalcSkillExp(this, pTarget, fDamage);
    float fExp = (float)nExp;
    DWORD dwExpCap = (DWORD)(__int64)(fExp * KILL_CAMP_CAP_RATE);
    float fSP = (float)nSP;
    DWORD dwSPCap = (DWORD)(__int64)(fSP * KILL_CAMP_CAP_RATE);
    __int64 nDamageExp = nExp;

    if (nExp > 0 || nSP > 0)
    {
        nExp = (__int64)(fExp * fRate);
        nSP = (int)(fSP * fRate);
        if (nFlags & 2)
        {
            float fRatio = m_pParty ? g_fExpRatio2 : g_fExpRatio;
            if (fRatio >= 1.01f)
            {
                nPartyExp = (__int64)((double)nExp * (fRatio - 1.0));
                nPartySP = (int)((fRatio - 1.0) * nSP);
            }
        }
        if (nExpBonus > 0 || nSpBonus > 0)
        {
            nBonusExp = (__int64)(nExpBonus / 100.0 * (double)nExp);
            nBonusSP = (int)(nSpBonus / 100.0 * nSP);
        }
        __int64 nPremiumSP = 0;
        if (nPremium >= 0)
        {
            if (nPremium >= 100)
                nPremium = 100;
            if (nPremium)
                nPremiumSP = (__int64)((double)nPremium / 100.0 * nSP);
        }
        if (nPartyExp < 0)
            nPartyExp = 0;
        if (nPartySP < 0)
            nPartySP = 0;
        if (nBonusExp < 0)
            nBonusExp = 0;
        if (nBonusSP < 0)
            nBonusSP = 0;
        nExp += nBonusExp + nPartyExp;
        nSP += (int)nPartySP + (int)nPremiumSP + (int)nBonusSP;
        if (g_fServerEventExpBonus > 0.0f)
            nExp += (__int64)(g_fServerEventExpBonus * (double)nExp);
        if (g_fServerEventSPBonus > 0.0f)
            nSP += (int)(g_fServerEventSPBonus * nSP);

        // A trainee of a training camp: the camp bonus, at most 30% of the experience.
        DWORD dwCampPercent = 0;
        DWORD dwCampDone = 0;
        DWORD dwCampValue = 0;
        CTrainingCampCommon* pCamp = m_pTrainingCamp;
        if (pCamp)
        {
            TrainingCampMember* pMember = pCamp->FindMember((DWORD)GetID64());
            if (pMember && !pMember->IsMentor())
            {
                dwCampPercent = (DWORD)(__int64)((double)nDamageExp / fFullExp * 100.0 *
                                                 KILL_CAMP_PERCENT_RATE);
                if (dwCampPercent >= KILL_CAMP_PERCENT_MAX)
                    dwCampPercent = KILL_CAMP_PERCENT_MAX;
                DWORD dwBonus = 0;
                OnGainExpInCamp((int*)&dwCampPercent, (int*)&dwCampDone,
                                       (int*)&dwBonus, &dwCampValue,
                                       pMember->m_pRecord->MemberClass);
                if (pMember->CountDonorBuffs() > 0)
                {
                    double dRate = (double)dwBonus / 100.0;
                    __int64 nCampExp = (__int64)((double)nExp * dRate);
                    __int64 nCampSP = (__int64)(dRate * nSP);
                    if (nCampExp < 0)
                        nCampExp = 0;
                    else if (nCampExp >= (__int64)dwExpCap)
                        nCampExp = dwExpCap;
                    if (nCampSP < 0)
                        nCampSP = 0;
                    else if (nCampSP >= (__int64)dwSPCap)
                        nCampSP = dwSPCap;
                    nExp += nCampExp;
                    nSP += (int)nCampSP;
                }
                if (!dwCampDone)
                    UpdateTrainingCampExpBuff(5, 0, dwCampValue);
            }
        }
        OffsetExpPoint((int)pTarget->m_dwGameID, (DWORD)nExp, (int)(nExp >> 32), nSP, nSP >> 31,
                       (INT_PTR)&dwCampValue);
    }
    m_COSManager.ShareExpWithGoldPet(pTarget, dwDamage, fRate, nExpBonus, nSpBonus,
                                     (BYTE)nFlags);
    return 0;
}

// sub_4EACA0: a gold item picked up; the party shares it when its flags share the items, else
// (or when the party does not take it) the player gets it (reason 0x19). More than 1000 is
// saved.
void CGObjPC::AddGold(int nAmount)
{
    CGObjChar* pPC = this;
    CGObjPC* pPlayer = static_cast<CGObjPC*>(pPC);
    DWORD dwAmount = (DWORD)nAmount;
    if (dwAmount == 0)
        return;
    if (!pPlayer->m_pParty || !(pPlayer->GetPartyFlags() & 2) ||
        !((CParty*)pPlayer->m_pParty)->ShareGold(pPlayer, dwAmount,
                         *(GOBJ_PLACE*)&pPlayer->m_WorldContext.m_dw08))
    {
        pPlayer->OffsetGold((__int64)dwAmount, 0x19, 1, 0);
    }
    if (dwAmount > 1000)
        pPlayer->BackupData(0x80, 0);
}

// ---------------------------------------------------------------------------------------------
// Guild

// sub_4EA290
void CGObjPC::SetGuild(CGuild* pGuild)
{
    CInstancePC* pRecord = PCRecord(this);
    DWORD dwGuildID = 0;
    m_pGuildMember = pGuild;
    int nOld = pRecord->GuildID;
    if (pGuild)
        dwGuildID = ((CGuildCommon*)pGuild)->GetID();
    if ((int)dwGuildID == nOld)
        return;
    // BUG(GS-693): stored without the dirty bit of the column group.
    if (PCTableUpdatable())
        pRecord->GuildID = (int)dwGuildID;
    else
        BSAssertFail();
    NotifyRelations(0x10);
}

// sub_4EA580
DWORD CGObjPC::GetGuildID()
{
    if (!m_pGuildMember)
        return 0;
    return ((CGuildCommon*)(CGuild*)m_pGuildMember)->GetID();
}

// sub_4EA630
DWORD CGObjPC::GetAllianceID()
{
    if (!m_pGuildMember)
        return 0;
    return ((CGuild*)m_pGuildMember)->GetAllianceIDChecked();
}

// sub_4EA670
BYTE CGObjPC::GetGuildMercenaryFlags()
{
    if (!m_pGuildMember)
        return 0;
    return (BYTE)PCGuild(this)->m_pRecord->MercenaryAttr;
}

// ---------------------------------------------------------------------------------------------
// Equipment

// sub_4EAD40
WORD* CGObjChar::GetWeaponTypeID(WORD* pOut)
{
    return GetEquipTypeID(pOut, this, INVENTORY_SLOT_WEAPON);
}

// sub_4EAD80
WORD* CGObjChar::GetSlot7TypeID(WORD* pOut)
{
    return GetEquipTypeID(pOut, this, INVENTORY_SLOT_SHIELD);
}

// sub_4EADC0: the index is compared signed (a negative one reads before the table).
WORD* CGObjChar::GetArmorTypeID(int nIndex, WORD* pOut)
{
    if (nIndex <= 6)
    {
        CGItem* pItem = m_Inventory.GetItem(s_anArmorSlot[nIndex]);
        if (pItem && pItem->IsEquip() && !static_cast<CGItemEquip*>(pItem)->m_bBroken)
        {
            pItem->GetTID(pOut);
            return pOut;
        }
    }
    *pOut = 0;
    return pOut;
}

// sub_4EAE20: the missing item's NULL is the 0 stored.
WORD* CGObjChar::GetAvatarSlot4TypeID(WORD* pOut)
{
    CGItem* pItem = m_AvatarInventory.GetItem(AVATAR_SLOT_4);
    if (!pItem)
    {
        *pOut = 0;
        return pOut;
    }
    pItem->GetTID(pOut);
    return pOut;
}

// CGObjPC::vf347 (0x4EAE50): sub_59E650 of the skill block with the weapon.
int CGObjPC::vf347()
{
    WORD wTypeID;
    return m_SkillBlock.GetWeaponSkillID(*GetWeaponTypeID(&wTypeID));
}

// sub_4EB2D0: 2 (asserted) without a controller.
WORD CGObjPC::CheckTrijobEquip(BYTE byKind)
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return 2;
    }
    WORD wResult = 0;
    static_cast<CWorldContextController*>(pController)->CanEnterJobMode(this, byKind, &wResult);
    return wResult;
}

// ---------------------------------------------------------------------------------------------
// COS and items

// sub_4EB2C0
WORD CGObjPC::CanSummonCOS(const RefObjCommon* pRefCOS)
{
    return m_COSManager.CanSummon(pRefCOS);
}

// sub_4EB3D0
BYTE CGObjPC::GetGuildByte44()
{
    if (!m_pGuildMember)
        return 0;
    return (BYTE)PC_GetGuildData(m_pGuildMember)->m_mapHostile.size();
}

// sub_4EA590
BOOL CGObjPC::IsGuildMaster()
{
    CGuildCommon* pGuild = PCGuild(this);
    if (!pGuild)
        return FALSE;
    return pGuild->IsMemberMaster((DWORD)GetID64());
}

// CGObjPC::vf94 (0x4EA640): the name of the guild, empty without one. Returns what
// STL_string_clear / the name leave in eax.
BOOL CGObjPC::GetGuildName(std::string* pstrName)
{
    pstrName->erase();
    if (m_pGuildMember)
        ((CGuild*)m_pGuildMember)->GetName(*pstrName);
    return m_pGuildMember != NULL;
}

// sub_4EA2F0: game ID, guild ID, guild name, nickname in the guild, CurCrestRev of the guild,
// alliance ID, CurCrestRev of the alliance (0 without one), the siege authority and whether
// the byte +0x44 of the guild is 0.
void CGObjPC::SendGuildInfo()
{
    if (!m_pGuildMember)
        return;

    std::string strGuildName;
    ((CGuild*)m_pGuildMember)->GetName(strGuildName);
    std::string strNickname;
    DWORD dwAllianceID = ((CGuild*)m_pGuildMember)->GetAllianceIDChecked();
    DWORD dwAllianceCrest = 0;
    GuildMember* pMember = PCGuild(this)->FindMember((DWORD)GetID64());
    if (!pMember)
        BSAssertFail();
    const char* pszNickname = pMember->GetNickname();
    strNickname.assign(pszNickname, strlen(pszNickname));
    if (dwAllianceID)
    {
        if (!g_pGuildManager)
            BSAssertFail();
        CAlliance* pAlliance = g_pGuildManager->FindAlliance(dwAllianceID);
        if (pAlliance)
            dwAllianceCrest = (DWORD)pAlliance->GetCurCrestRevChecked();
    }

    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_INFO);
    DWORD dwGuildCrest = PCGuild(this)->m_pRecord->CurCrestRev;
    DWORD dwGuildID = GetGuildID();
    *pMsg << m_dwGameID;
    *pMsg << dwGuildID;
    *pMsg << strGuildName.c_str();
    *pMsg << strNickname.c_str();
    *pMsg << dwGuildCrest;
    *pMsg << dwAllianceID;
    *pMsg << dwAllianceCrest;
    BYTE byAuthority = pMember->GetSiegeAuthority();
    *pMsg << byAuthority;
    BYTE byFlag = (BYTE)PC_GetGuildData(m_pGuildMember)->m_mapHostile.size() == 0;
    *pMsg << byFlag;
    SendToRegion(this, pMsg);
}

// sub_4EB390: the guild of pOther asks its slot 7 for the guild of pChar.
BOOL CGObjPC::IsHostileGuild(CGObjChar* pChar, CGObjPC* pOther)
{
    if (!pChar->IsPC())
        return FALSE;
    CGuildCommon* pOtherGuild = PCGuild(pOther);
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    if (!pOtherGuild || !pPC->m_pGuildMember)
        return FALSE;
    return pOtherGuild->IsHostileGuild(((CGuildCommon*)(CGuild*)pPC->m_pGuildMember)->GetID()) == 1;
}

// ---------------------------------------------------------------------------------------------
// Training camp

// sub_4EA5F0
DWORD CGObjPC::GetTrainingCampID()
{
    if (!m_pTrainingCamp)
        return 0;
    // sub_5E4390: the ID (+0x18) of the record (+4) of the object.
    return ((CGuildCommon*)(CGuild*)m_pTrainingCamp)->GetID();
}

// sub_4EA600
DWORD CGObjPC::GetHonorPoint()
{
    if (!m_pTrainingCamp)
        return 0;
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (!pMember)
        return 0;
    return pMember->m_pRecord->HonorPoint;
}

// sub_4EA690
void CGObjPC::ApplyMercenaryGuildBonus()
{
    m_COSManager.ApplyMercenaryGuildBonus();
}

// ---------------------------------------------------------------------------------------------
// Enemies

// sub_4EB320 (declared in GCharAbnormalStatusMgr.h): the other is a player in another free
// battle team (or one of the two in team 5); without the flag, members of the same party are
// never enemies.
BOOL CGObjPC::CanDamageByAbnormal(CGObjChar* pOther, BYTE bIgnoreParty)
{
    CGObjChar* pOwner = this;
    CGObjPC* pPC = static_cast<CGObjPC*>(pOwner);
    if (!pOther || !pOther->IsPC())
        return FALSE;
    CGObjPC* pOtherPC = static_cast<CGObjPC*>(pOther);
    if (!bIgnoreParty && pPC->m_pParty &&
        pPC->GetPartyID() == pOtherPC->GetPartyID())
    {
        return FALSE;
    }
    BYTE byTeam = pPC->m_byFreeBattleTeam;
    BYTE byOtherTeam = pOtherPC->m_byFreeBattleTeam;
    if (!byTeam || !byOtherTeam)
        return FALSE;
    if (byTeam != byOtherTeam)
        return TRUE;
    if (byTeam == 5 || byOtherTeam == 5)
        return TRUE;
    return FALSE;
}

// sub_4EB3F0
BOOL CGObjPC::StartSummonDelay()
{
    if (m_dw2180)
        return FALSE;
    m_dw2180 = 60;
    return TRUE;
}

// sub_4EB410: the cooldown bit of the expendable (TypeID3 / TypeID4): 3-1: 1, 2, 4, 8, 0x10, -,
// 0x20 for 1 .. 7 (other kinds FALSE); 3-2: 0x100 for 1, else 0x40; 3-13-13: bit 0 unless the
// first parameter of the reference is set (then FALSE). The bits are tested against byte 8 of
// the state block of the player.
BOOL CGObjPC::CheckItemCooldown(int* pnCoolID, CGItem* pItem)
{
    if (!pItem->IsExpendables())
        return FALSE;
    int nMask = m_pLifeState[8];
    *pnCoolID = 0;
    WORD wTypeID;
    BYTE byType3 = (BYTE)((*pItem->GetTID(&wTypeID) >> 7) & 0x0F);
    BYTE byType4 = (BYTE)((*pItem->GetTID(&wTypeID) >> 11) & 0x1F);
    switch (byType3)
    {
    case 1:
        switch (byType4)
        {
        case 1:
            *pnCoolID = 1;
            break;
        case 2:
            *pnCoolID = 2;
            break;
        case 3:
            *pnCoolID = 4;
            break;
        case 4:
            *pnCoolID = 8;
            break;
        case 5:
            *pnCoolID = 0x10;
            break;
        case 7:
            *pnCoolID = 0x20;
            break;
        default:
            return FALSE;
        }
        return (*pnCoolID & nMask) == 0;
    case 2:
        *pnCoolID = (byType4 != 1) ? 0x40 : 0x100;
        return (*pnCoolID & nMask) == 0;
    case 13:
    {
        if (byType4 != 13)
            return FALSE;
        RefObjItem* pRef = static_cast<RefObjItem*>(pItem->m_pRecord->m_pRefObj);
        if (pRef && pRef->Params[0].Param != 0)
            return FALSE;
        return (*pnCoolID & nMask) == 0;
    }
    default:
        return FALSE;
    }
}

// ---------------------------------------------------------------------------------------------
// The world context controller and the ticks

// sub_4EB590
int CGObjPC::CallController8(INT_PTR nValue)
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return 0;
    }
    return static_cast<CWorldContextController*>(pController)->Slot08(this, nValue);
}

// sub_4EB620: returns what the other's slot 7 left (0) when the other is not a player.
BOOL CGObjPC::IsJobEnemyOf(CGObjChar* pOther)
{
    CGObjChar* pPC = this;
    BOOL bPC = pOther->IsPC();
    if (!bPC)
        return bPC;
    BYTE byJob = pPC->GetJobState();
    BYTE byOtherJob = pOther->GetJobState();
    if (byJob == 3)
        return byOtherJob == 2;
    if (byJob == 2)
        return byOtherJob == 3 || byOtherJob == 1;
    if (byJob == 1)
        return byOtherJob == 2;
    return FALSE;
}

// CGObjPC::vf339 (0x4EB5C0): the other (a COS stands for its owner) must be a player (both
// asserted).
int CGObjPC::IsJobEnemy(DWORD_PTR dwArg1)
{
    CGObjChar* pOther = (CGObjChar*)dwArg1;
    if (pOther->IsCOS() != 1 && pOther->IsPC() != 1)
        BSAssertFail();
    if (pOther->IsCOS() == 1)
        pOther = static_cast<CGObjCOS*>(pOther)->m_pOwner;
    if (pOther->IsPC() != 1)
        BSAssertFail();
    return IsJobEnemyOf(pOther);
}

// sub_4E6590: 0 for a missing one, 6 in a siege world while a siege runs, 2 for enemies of a
// running flag world (10 s after its start) or of the arena, then by the caster: an NPC 1 when
// it is a thief / hunter monster the owner's job (3 / 1 thief, 2 hunter) fights, else 4; a
// player (a COS: its owner) 2 for a free battle enemy, 1 for a job enemy wearing a job suit, 5
// for a hostile guild, else 3.
DWORD CGObjPC::GetAbnormalPvPValue(CGObjChar* pCaster, CGObjChar* pOwner)
{
    if (!pOwner || !pCaster)
        return 0;
    if (!g_pSiegeFortressMgr)
        BSAssertFail();
    if (g_pSiegeFortressMgr->IsSiegeRunning() == 1)
    {
        if (!g_pGameWorldMgr)
            BSAssertFail();
        GOBJ_POSITION pos;
        CGameWorldMgr* pWorldMgr = g_pGameWorldMgr;
        if (pWorldMgr->IsSiegeWorld(*(DWORD*)pOwner->GetWorldID(&pos)) == 1)
            return 6;
    }
    if (!g_pFlagWorldManager)
        BSAssertFail();
    CFlagWorldManager* pFlagMgr = g_pFlagWorldManager;
    if (pFlagMgr->m_dwTickBase + 10000 <= GetTickCount())
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        pFlagMgr = g_pFlagWorldManager;
        GOBJ_POSITION pos;
        if (pFlagMgr->HasWorld((const DWORD*)pOwner->GetWorldID(&pos)) &&
            GetSingleton_CFlagWorldManager()->Sub646160(pOwner, pCaster))
        {
            return 2;
        }
    }
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pArenaMgr = g_pBattleArenaManager;
    {
        GOBJ_POSITION pos;
        if (pArenaMgr->IsArenaSlotTimeOver((const DWORD*)pOwner->GetWorldID(&pos)))
        {
            if (!g_pBattleArenaManager)
                BSAssertFail();
            if (g_pBattleArenaManager->AreEnemies(pOwner, pCaster))
                return 2;
        }
    }
    if (pCaster->IsNPC())
    {
        switch (pOwner->GetJobState())
        {
        case 1:
        case 3:
            if (pCaster->IsThiefMonster())
                return 1;
            if (pCaster->IsHunterMonster())
                return 1;
            break;
        case 2:
            if (pCaster->IsHunterMonster())
                return 1;
            break;
        }
        return 4;
    }
    if (pCaster->IsCOS())
        pCaster = static_cast<CGObjCOS*>(pCaster)->m_pOwner;
    if (!pCaster || !pCaster->IsPC())
        return 0;
    if (static_cast<CGObjPC*>(pOwner)->CanDamageByAbnormal(pCaster, 1))
        return 2;
    CGItem* pSuit = pCaster->GetInventoryItem(8);
    if (pSuit && pSuit->IsJobSuit() && static_cast<CGObjPC*>(pOwner)->IsJobEnemyOf(pCaster))
        return 1;
    return CGObjPC::IsHostileGuild(pOwner, static_cast<CGObjPC*>(pCaster)) != 1 ? 3 : 5;
}

// ---------------------------------------------------------------------------------------------
// Murder (PK) values

// sub_4EAE70: a nonzero penalty point is the murder state 2; at 0 the state is 1 while the map
// +0x2030 has entries, else 0 unless the player is dead (life state 2). With murders (TotalPK)
// and no penalty point, a failed penalty job registration sets the point to 1 (state 2).
void CGObjPC::OffsetPKPenaltyPoint(int nAmount)
{
    if (!nAmount)
        return;
    CInstancePC* pRecord = PCRecord(this);
    int nOld = pRecord->PKPenaltyPoint;
    int nValue = nAmount + nOld;
    if (nValue < 0)
        nValue = 0;
    else if (nValue >= PK_PENALTY_POINT_MAX)
        nValue = PK_PENALTY_POINT_MAX;
    if (nValue == nOld)
        return;
    pRecord->SetColumn(&InstancePCData::PKPenaltyPoint, nValue);

    if (PCRecord(this)->PKPenaltyPoint)
    {
        SetPKState(2);
    }
    else
    {
        if (m_map2030.size())
            SetPKState(1);
        else if (GetLifeState() != 2)
            SetPKState(0);
        if (PCRecord(this)->TotalPK > 0)
        {
            DWORD dwNow = 0;
            PackedDateTime_GetLocal(&dwNow);                           // sub_4F9320
            if (!m_TimedJobMgr.AddJob(PK_PENALTY_JOB_KIND, 0, PK_PENALTY_JOB_TIME, (int)dwNow, 0,
                                      0, 0, 0, 0, 0))
            {
                // sub_4F95A0: the column setter of PKPenaltyPoint.
                PCRecord(this)->SetColumn(&InstancePCData::PKPenaltyPoint, 1);
                SetPKState(2);
                LogPrintf(0x2000001, "kek! Penalty ( record intert failed ) -_-; [ID: %s]",
                          GetCharName());
            }
        }
    }

    CMsg* pMsg = AllocMsgForPeer(MSG_PK_PENALTY_POINT);
    *pMsg << PCRecord(this)->PKPenaltyPoint;
    SendMsgToPeer(pMsg);
}

// sub_4EAFD0
int CGObjPC::OffsetTotalPK(int nAmount, BOOL bSave)
{
    CInstancePC* pRecord = PCRecord(this);
    int nOld = pRecord->TotalPK;
    int nValue = nOld;
    if (!nAmount)
        return nValue;
    nValue += nAmount;
    if (nValue < 0)
        nValue = 0;
    else if (nValue >= PK_COUNT_MAX)
        nValue = PK_COUNT_MAX;
    if (nValue == nOld)
        return nValue;
    pRecord->SetColumn(&InstancePCData::TotalPK, (short)nValue);
    if (bSave)
        BackupData(0x80, 0);
    CMsg* pMsg = AllocMsgForPeer(MSG_TOTAL_PK);
    *pMsg << PCRecord(this)->TotalPK;
    SendMsgToPeer(pMsg);
    return nValue;
}

// sub_4EB080: nothing when TotalPK is 0 already.
void CGObjPC::ClearPK(BOOL bSave)
{
    CInstancePC* pRecord = PCRecord(this);
    if (pRecord->TotalPK == 0)
        return;
    pRecord->SetColumn(&InstancePCData::TotalPK, (short)0);
    PCRecord(this)->SetColumn(&InstancePCData::PKPenaltyPoint, 0);
    if (bSave)
        BackupData(0x80, 0);
    CMsg* pMsg = AllocMsgForPeer(MSG_TOTAL_PK);
    *pMsg << PCRecord(this)->TotalPK;
    SendMsgToPeer(pMsg);
}

// sub_4EB140: the byte is read signed. The message goes before the save.
void CGObjPC::OffsetDailyPK(int nAmount, BOOL bSave)
{
    if (!nAmount)
        return;
    if (nAmount > PK_COUNT_MAX)
        nAmount = PK_COUNT_MAX;
    CInstancePC* pRecord = PCRecord(this);
    int nOld = (char)pRecord->DailyPK;
    int nValue = nAmount + nOld;
    if (nValue < 0)
        nValue = 0;
    else if (nValue >= PK_COUNT_MAX)
        nValue = PK_COUNT_MAX;
    if (nOld == nValue)
        return;
    pRecord->SetColumn(&InstancePCData::DailyPK, (BYTE)nValue);
    CMsg* pMsg = AllocMsgForPeer(MSG_DAILY_PK);
    *pMsg << PCRecord(this)->DailyPK;
    SendMsgToPeer(pMsg);
    if (bSave)
        BackupData(0x80, 0);
}

// sub_4EB200
void CGObjPC::OnDayChanged()
{
    char chDailyPK = (char)PCRecord(this)->DailyPK;
    if (chDailyPK > 0)
        OffsetDailyPK(-(int)chDailyPK, TRUE);
}

// CGObjPC::vf414 (0x4EB670): controller slot 4.
int CGObjPC::vf414(DWORD dwArg1, DWORD dwArg2)
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return 0;
    }
    return static_cast<CWorldContextController*>(pController)->Slot04(this, dwArg1, dwArg2);
}

// sub_4EB6B0: the murder of an NPC lowers the penalty point by the level grade (NPC level
// against the player's: 10, 7, 5, 3, 1; another grade asserts and lowers by 0).
void CGObjPC::OnKillNPC(CGObjChar* pNPC)
{
    CGObjChar* pPC = this;
    CGObjPC* pPlayer = static_cast<CGObjPC*>(pPC);
    if (PCRecord(pPlayer)->PKPenaltyPoint <= 0)
        return;
    int nDelta = 0;
    BYTE byNPCLevel = pNPC->GetLevel();
    BYTE byLevel = pPlayer->GetLevel();
    switch (CFormulae::GetLevelGrade(byNPCLevel, byLevel))
    {
    case 0:
        nDelta = 10;
        break;
    case 1:
        nDelta = 7;
        break;
    case 2:
        nDelta = 5;
        break;
    case 3:
        nDelta = 3;
        break;
    case 4:
        nDelta = 1;
        break;
    default:
        BSAssertFail();
        break;
    }
    pPlayer->OffsetPKPenaltyPoint(-nDelta);
}

// CGObjPC::vf364 (0x4EB780): controller slot 11.
void CGObjPC::OnTick1s()
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return;
    }
    static_cast<CWorldContextController*>(pController)->Slot11(this);
}

// CGObjPC::vf365 (0x4EB7A0): sub_4F1550; the controller is only asserted.
void CGObjPC::OnTick10s()
{
    CheckAvatarRentalItems();
    if (!m_WorldContext.m_pController)
        BSAssertFail();
}

// CGObjPC::vf366 (0x4EB7C0): the training camp jobs, the rent items of both inventories, the
// open market goods of the ended services (time(0) is called, its value unused), then
// controller slot 12.
void CGObjPC::OnTick60s()
{
    NotifyTrainingCampExpBuff(0);
    NotifyTrainingCampBuffs(0);
    m_Inventory.UpdateRentItemInEquipSlot();
    m_AvatarInventory.UpdateRentItemInEquipSlot();
    time(NULL);
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    COpenMarketMgr::UpdateOpenMarketGoods(0, GetJID());
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return;
    }
    static_cast<CWorldContextController*>(pController)->Slot12(this);
}

// CGObjPC::vf367 (0x4EB850)
void CGObjPC::OnTick600s()
{
    SendLocalTime();
}

// ---------------------------------------------------------------------------------------------
// Region, kills, queries

// CGObjPC::vf220 (0x4EB220): a player of job state 2 with a cart may not leave a region whose
// info (+0x10) has byte 2 set for one without it (0x300C error 0x0C01, 0).
int CGObjPC::CanChangeRegion(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    const CRegion* pNew = (const CRegion*)dwArg2;
    if (!pNew)
        return 0;
    const CRegion* pOld = (const CRegion*)dwArg1;
    if (pOld && IHaveCart() && GetJobState() == 2 && pOld->m_pRef->IsBattleField &&
        !pNew->m_pRef->IsBattleField)
    {
        CMsg* pMsg = AllocMsgForPeer(0x300C);
        WORD wError = 0x0C01;
        *pMsg << wError;
        SendMsgToPeer(pMsg);
        return 0;
    }
    return 1;
}

// CGObjPC::vf421 (0x4EAC40): the experience (sign-extended, no skill experience) of a killed
// player for its game ID, then the COS of the player share the kill. Returns what is left in
// eax.
int CGObjPC::vf421(DWORD_PTR dwArg1, DWORD dwArg2)
{
    CGObjChar* pKilled = (CGObjChar*)dwArg1;
    if (!pKilled || !pKilled->IsPC())
        return 0;
    __int64 nExp = (int)dwArg2;
    OffsetExpPoint((int)pKilled->m_dwGameID, (DWORD)nExp, (int)(nExp >> 32), 0, 0, 0);
    m_COSManager.ShareGoldExp(pKilled);
    return 0;
}

// CGObjPC::vf373 (0x4E9440): the job (asserted) gets the player (slot 11), then the result.
void CGObjPC::OnAsyncQueryResult(DWORD_PTR dwArg1, DWORD dwArg2)
{
    AQ_Base* pJob = (AQ_Base*)dwArg1;
    if (!pJob)
        BSAssertFail();
    pJob->SetPlayer(this);
    if (dwArg2 == 1)
        OnQuerySucceeded(pJob);
    else
        OnQueryFailed(pJob);
}

// sub_4EB860 (__thiscall; CGObjPC::vf366, sub_4DEF90): buff slot 0 (the experience save-up) of
// the member unless its buff type is 2: 0x3C86 with the minutes left, sub_4E4410 (7) when none
// are left; a changed record is saved (kind 1). The job is released and the failure logged
// when the post fails (asserted when the job or the task is missing).
void CGObjPC::NotifyTrainingCampExpBuff(int bForce)
{
    if (!m_pTrainingCamp)
        return;
    TrainingCampMember* pMember =
        m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (!pMember || !pMember->m_dwBuffType12)
        return;
    TrainingCampMemberBuffData* pBuff = pMember->m_vecBuff[0];
    if (!pBuff)
        return;
    CInstanceTrainingCampBuffStatus* pRecord = pBuff->m_pRecord;
    if (!pRecord || pRecord->BuffType == 2)
        return;

    TIMESTAMP_STRUCT start = pRecord->StartingTime;
    LONG nRemain = TrainingCamp_RemainMinutes(Timestamp_GetSpanToNow(2, &start));
    if (!TrainingCamp_IsNotifyTime(bForce, nRemain))
        return;
    if (nRemain > 0)
    {
        CMsg* pMsg = AllocMsgForPeer(0x3C86);
        pMsg->WriteBytes(&nRemain, 4);
        SendMsgToPeer(pMsg);
    }
    else
    {
        Sub4E4410(7);
    }

    if (!pBuff->m_pRecord->m_qwDirty)
        return;
    AQ_TrainingCampQuery* pJob = AQ_TrainingCampQuery::Alloc();
    BOOL bInitFailed;
    {
        std::string str("");
        bInitFailed = !pJob->Init(1, (DWORD)GetID64(), 0, 10, &str, -1);
    }
    if (bInitFailed)
    {
        BSAssertFail();
    }
    else
    {
        CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
        if (!pTask)
            BSAssertFail();
        else if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
            return;
        else
            pJob = NULL;                        // PostJobToTask released it
    }
    if (pJob)
        pJob->ReturnToPool();
    LogPrintf(0x1000000, "Failed TO Post AQ_TrainingCamp!");
}

// sub_4EBA60 (__stdcall; CGObjPC::vf366, sub_4DEF90): the buff slots 1 .. of the member (after
// sub_5E3A20) that are in use: 0x3C87 with the minutes left and the donor, the 0x7C85 notice
// (sub_4E4580 kind 5) when none are left; a changed record is saved (kind 2, the donor). Every
// failure of the save is asserted, the job released and logged.
void CGObjPC::NotifyTrainingCampBuffs(int bForce)
{
    if (!m_pTrainingCamp)
        return;
    TrainingCampMember* pMember =
        m_pTrainingCamp->FindMember((DWORD)GetID64());
    if (!pMember)
        return;
    pMember->CountDonorBuffs();
    int nSlotCount = pMember->GetBuffSlotCount();
    for (unsigned int i = 1; i < (unsigned int)nSlotCount; ++i)
    {
        TrainingCampMemberBuffData* pBuff = pMember->m_vecBuff[i];
        if (!pBuff || pBuff->m_bInUse != 1)
            continue;
        CInstanceTrainingCampBuffStatus* pRecord = pBuff->m_pRecord;
        if (!pRecord)
            continue;

        TIMESTAMP_STRUCT start = pRecord->StartingTime;
        TIMESTAMP_STRUCT now;
        GM_GetLocalTimestamp(&now);
        CDateTime dtStart(start.year, start.month, start.day, start.hour, start.minute,
                          start.second);
        CDateTime dtNow(now.year, now.month, now.day, now.hour, now.minute, now.second);
        LONG nRemain = TrainingCamp_RemainMinutes((dtNow - dtStart).GetTotalMinutes());
        if (!TrainingCamp_IsNotifyTime(bForce, nRemain))
            continue;
        if (nRemain > 0)
        {
            CMsg* pMsg = AllocMsgForPeer(0x3C87);
            pMsg->WriteBytes(&nRemain, 4);
            pMsg->WriteBytes(&pBuff->m_pRecord->DonorCharID, 4);
            SendMsgToPeer(pMsg);
        }
        else
        {
            UpdateTrainingCampExpBuff(5, 0, pBuff->m_pRecord->DonorCharID);
        }

        if (!pBuff->m_pRecord->m_qwDirty)
            continue;
        AQ_TrainingCampQuery* pJob = AQ_TrainingCampQuery::Alloc();
        BOOL bInitFailed;
        {
            std::string str("");
            bInitFailed = !pJob->Init(2, (DWORD)GetID64(), pBuff->m_pRecord->DonorCharID,
                                      10, &str, -1);
        }
        if (!bInitFailed)
        {
            CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
            if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
                continue;
            pJob = NULL;                        // PostJobToTask released it
        }
        BSAssertFail();
        if (pJob)
            pJob->ReturnToPool();
        LogPrintf(0x1000000, "Failed TO Post AQ_TrainingCamp!");
    }
}

// 323 (0x4EBD50): the relations, then the party and (bit 0 only) the training camp hear the
// notice.
void CGObjPC::NotifyRelations(DWORD dwFlags)
{
    CGObjChar::NotifyRelations(dwFlags);
    if (m_pParty)
        m_pParty->SendMemberInfoToShard(this, (BYTE)dwFlags);
    if (m_pTrainingCamp && dwFlags == 1)
        static_cast<CTrainingCamp*>(m_pTrainingCamp)->OnMemberMoved(this);
}

// 370 (0x4EBD90): every player that observes this one stops his actions.
void CGObjPC::ReleaseRelations()
{
    CPublisher::ObserverSet& setObservers = m_RelationMgr.m_Publisher.m_setObservers;
    for (CPublisher::ObserverSet::iterator it = setObservers.begin(); it != setObservers.end();
         ++it)
    {
        CGObjChar* pChar = (*it)->m_pOwner;
        if (pChar && pChar->IsPC())
            pChar->StopActions(0);
    }
}

// 426 (0x4EBE20)
void CGObjPC::vf426()
{
    CGObjChar::StopActions(0);
}

// sub_4EC220 (player in eax; CheckSkillPreEngageCondition_2, sub_5857B0): the ammunition of
// slot 7, NULL when the item there is no bullet.
CGItem* CGObjPC::GetAmmo()
{
    CGItem* pItem = m_Inventory.GetItem(PC_SLOT_SECOND);
    if (!pItem)
        return NULL;
    return pItem->IsBullet() ? pItem : NULL;
}

// sub_4EC250 (player in eax; CGObjPC::vf371, CheckSkillPreEngageCondition_2, sub_5857B0): the
// count of the ammunition, -1 without one (asserted for an item that is no bullet).
int CGObjPC::GetAmmoCount()
{
    CGItem* pItem = m_Inventory.GetItem(PC_SLOT_SECOND);
    if (!pItem)
        return -1;
    if (!pItem->IsBullet())
    {
        BSAssertFail();
        return -1;
    }
    return pItem->GetStockCount();
}

// sub_4EC340 (ammunition in ecx, player pushed; AutoReloadMagazine): the next stack of the same
// TypeID from slot 13 on is moved to slot 7 (operation 0 as a request of the player, slot 386);
// without one the empty ammunition is deleted (DelItem_EXT), the player disconnected when that
// fails. 1 on success.
int CGObjPC::ReloadAmmo(CGItem* pAmmo)
{
    if (!pAmmo || pAmmo->IsBullet() != 1)
        BSAssertFail();
    int nEnd = m_Inventory.m_nSize;
    BYTE bySlot = 0xFF;
    WORD wTypeID;
    CGItem* pNext = m_Inventory.FindItemHasSameTID(TRUE, 13, nEnd,
                                                *GObj_Cast(pAmmo)->GetTID(&wTypeID), &bySlot);
    if (pNext && bySlot != 0xFF)
    {
        STORAGE_UPDATE update;
        update.m_bySrcSlot = bySlot;
        update.m_byOperation = 0;
        update.m_bySlot = PC_SLOT_SECOND;
        update.m_wCount = (WORD)pNext->GetStockCount();
        CMsg msg;
        msg.Reset(0);
        update.Write(&msg, 0);
        StorageOperation((DWORD_PTR)&msg);
        return 1;
    }

    WORD wResult = 1;
    if (DelItem_EXT(0, PC_SLOT_SECOND, (DWORD)-1, (DWORD_PTR)&wResult, 2, 0))
        return 1;
    LogPrintf(0x1000000, "::AutoReloadMagazine() call DelItem_EXT() returned fail!!.");
    Disconnect(4);
    return 0;
}

// AutoReloadMagazine (0x4EC290, player in ebx, used count pushed; sub_5857B0): the ammunition
// loses nUsed (the count stays at least 0); an empty one is reloaded, the player disconnected
// when that fails. 0 without ammunition (asserted) or on that failure.
int CGObjPC::AutoReloadMagazine(int nUsed)
{
    CGItem* pAmmo = m_Inventory.GetItem(PC_SLOT_SECOND);
    if (!pAmmo || !pAmmo->IsBullet())
    {
        BSAssertFail();
        return 0;
    }
    if (pAmmo->GetStockCount() <= 0)
        BSAssertFail();
    int nCount = pAmmo->GetStockCount() - nUsed;
    if (nCount < 0)
        nCount = 0;
    pAmmo->SetStockCount(nCount);
    if (nCount > 0 || ReloadAmmo(pAmmo))
        return 1;
    LogPrintf(0x1000000, "AutoReloadMagazine() failed!! on ::ConsumeAmmo() UserLogOut!");
    Disconnect(4);
    return 0;
}

// 334 (0x4EBE30): 0x303D with the attack and defense values of the parameters; the weapon's
// mastery skill level scales parameters 13 / 14 by 1 + level / 100. The parameters 5, 6, 11 and
// 9 are read before the message is tested.
void CGObjPC::SendCharStats()
{
    CMsg* pMsg = AllocMsgForPeer(0x303D);
    float fParam13 = m_Param.GetValue(13);
    float fParam14 = m_Param.GetValue(14);
    CGItem* pWeapon = m_Inventory.GetItem(PC_SLOT_WEAPON);
    if (pWeapon)
    {
        WORD wTypeID;
        GObj_Cast(pWeapon)->GetTID(&wTypeID);
        DWORD dwSkillID = m_SkillBlock.GetWeaponSkillID(wTypeID);
        const RefSkill* pSkill = m_SkillBlock.FindUsableSkill(dwSkillID);
        if (pSkill)
        {
            int nLevel = m_SkillBlock.GetSkillMasteryLevel(pSkill);
            double dFactor = (double)nLevel / 100.0 + 1.0;
            fParam13 = (float)(fParam13 * dFactor);
            fParam14 = (float)(dFactor * fParam14);
        }
    }
    WORD wParam5 = Param_ToWord(this, 5);
    WORD wParam6 = Param_ToWord(this, 6);
    WORD wParam11 = Param_ToWord(this, 11);
    WORD wParam9 = Param_ToWord(this, 9);
    if (!pMsg)
        return;
    WORD wParam2 = Param_ToWord(this, 2);
    WORD wParam1 = Param_ToWord(this, 1);
    DWORD dwParam4 = Param_ToDword64(this, 4);
    DWORD dwParam3 = Param_ToDword64(this, 3);
    DWORD dwParam16 = Param_ToDword64(this, 16);
    DWORD dwParam15 = Param_ToDword64(this, 15);
    DWORD dwParam14 = (DWORD)(__int64)fParam14;
    DWORD dwParam13 = (DWORD)(__int64)fParam13;

    pMsg->WriteBytes(&dwParam13, 4);
    pMsg->WriteBytes(&dwParam14, 4);
    pMsg->WriteBytes(&dwParam15, 4);
    pMsg->WriteBytes(&dwParam16, 4);
    pMsg->WriteBytes(&wParam5, 2);
    pMsg->WriteBytes(&wParam6, 2);
    pMsg->WriteBytes(&wParam11, 2);
    pMsg->WriteBytes(&wParam9, 2);
    pMsg->WriteBytes(&dwParam3, 4);
    pMsg->WriteBytes(&dwParam4, 4);
    pMsg->WriteBytes(&wParam1, 2);
    pMsg->WriteBytes(&wParam2, 2);
    SendMsgToPeer(pMsg);
}

// 371 (0x4EC510): 1 unless the weapon (asserted to be a 3-1-2-6 item) is of kind 6 (bits 11 ..
// 15) and there is no ammunition.
int CGObjPC::HasAmmo()
{
    CGItem* pWeapon = m_Inventory.GetItem(PC_SLOT_WEAPON);
    if (!pWeapon)
        return 1;
    WORD wTypeID;
    WORD w = *GObj_Cast(pWeapon)->GetTID(&wTypeID);
    if ((w & 2) || (w & 0x1C) != 0x0C || (w & 0x60) != 0x20 || (w & 0x780) != 0x300)
        BSAssertFail();
    if ((*GObj_Cast(pWeapon)->GetTID(&wTypeID) & 0xF800) != 0x3000)
        return 1;
    return GetAmmoCount() != -1 ? 1 : 0;
}

// 372 (0x4EC5A0): the weapon is missing or not broken.
int CGObjPC::vf372()
{
    return IsSlotUsable(PC_SLOT_WEAPON);
}

// 399 (0x4EC5D0): the item of slot 7 is missing or not broken.
int CGObjPC::vf399()
{
    return IsSlotUsable(PC_SLOT_SECOND);
}

// 400 (0x4EC600): the same for the slot of an equipment kind; 0 for a kind above 6 (a negative
// kind reads before the table, as the original).
int CGObjPC::vf400(DWORD dwArg1)
{
    if ((int)dwArg1 > 6)
        return 0;
    return IsSlotUsable((int)s_adwEquipKindSlot[(int)dwArg1]);
}

// sub_4EC640 (ID in eax, result in ecx, player pushed; sub_4FA430, sub_4FB2C0, sub_5119B0): the
// player mounts the COS of the ID (CGObjPC_COSManager::Mount, sub_4FC4D0): the transform buff
// ends, slot 426, the state byte +0x0E becomes 1, the speed and the COS follow, 0xB0CB to the
// region. 0 when the manager refuses or (asserted, result 2) there is no ridden object.
BOOL CGObjPC::MountCOS(WORD* pwResult, DWORD dwGameID)
{
    if (!m_COSManager.Mount(dwGameID, pwResult))
        return FALSE;
    CGObjChar* pRide = m_COSManager.GetRide();
    if (!pRide)
    {
        BSAssertFail();
        *pwResult = 2;
        return FALSE;
    }
    // The transform buff ('msch' 1) ends before the player mounts.
    Skill::sSkillActor* pBuff = m_SkillBlock.m_pTransformBuff;
    if (pBuff)
    {
        Skill::sSkillActorData* pParams = pBuff->pData;
        if (pParams && *pParams->pSkill->ParamValueAt(SKILLPTR_msch) == 1)
            pBuff->End(0);
    }
    vf426();
    m_pLifeState[0x0E] = 1;
    UpdateSpeed();
    static_cast<CGObjCOS*>(pRide)->FollowOwnerSpeedMode();
    *pwResult = 1;
    SendRideState(1, pRide);
    return TRUE;
}

// sub_4EC750 (result in eax, player in ecx; sub_4FBDD0, sub_5119B0): the player gets off (result
// 3 without a ridden object, 0 when sub_4FC6D0 refuses); a vehicle COS is also taken off the
// manager (sub_4FBE20). 0xB0CB to the region.
BOOL CGObjPC::DismountCOS(WORD* pwResult)
{
    CGObjChar* pRide = m_COSManager.GetRide();
    if (!pRide)
    {
        *pwResult = 3;
        return FALSE;
    }
    if (!m_COSManager.Dismount(pwResult))
        return FALSE;
    if (pRide->IsVehicle() == 1)
        m_COSManager.ReleaseCOSByID(pRide->m_dwGameID, 0, 1, (DWORD_PTR)pwResult);
    SendRideState(0, pRide);
    return TRUE;
}

// 303 (0x4EC820): a riding player sets the speed mode of the COS.
void CGObjPC::SetSpeedMode(BYTE byMode)
{
    if (IsRiding())
        m_COSManager.SetRideSpeedMode(byMode);
    else
        CGObjChar::SetSpeedMode(byMode);
}

// sub_4EC860 (character in esi; sub_6182A0): the character has a cart (slot 187) and job state 1.
BOOL CGObjChar::HasCartAndJobState1()
{
    return IHaveCart() == 1 && GetJobState() == 1;
}

// 186 (0x4EC890)
int CGObjPC::IHaveTradeItem()
{
    return m_COSManager.CartHasTradeItem();
}

// 187 (0x4EC8A0)
int CGObjPC::IHaveCart()
{
    return m_COSManager.HasCart();
}

// 188 (0x4EC8B0)
int CGObjPC::GetWorldLayerEventHandlers2()
{
    return m_COSManager.CartHas188();
}

// 84 (0x4EC930): 0x30D4 with the kind and the title; kind 4 adds the selection items, kind 5 the
// items, a text and a DWORD. The count is clamped to 0 .. 64 (logged from 64 on); an
// SN_TALK_COMMON_ACCEPT item becomes SN_TALK_COMMON_MAXQUEST once the player has 33 quests.
// The first and the sixth argument go into the menu context. 0 when menus are not allowed.
int CGObjPC::ShowMenu(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD_PTR dwArg4, DWORD dwArg5,
                      DWORD_PTR dwArg6, DWORD_PTR dwArg7, DWORD dwArg8)
{
    MenuContext()[3] = dwArg1;
    MenuContext()[4] = dwArg6;
    if (!MenuAllowed())
        return 0;

    BYTE byKind = (BYTE)dwArg2;
    CMsg* pMsg = AllocMsgForPeer(0x30D4);
    pMsg->WriteBytes(&byKind, 1);
    *pMsg << (const char*)dwArg3;

    int nCount = (int)dwArg5;
    if (nCount >= TALK_MENU_MAX_ITEMS)
    {
        LogPrintf(0x2000001, "Count is over Max Selection List Item Count! (count:%d, Max:%d)",
                  nCount, TALK_MENU_MAX_ITEMS);
    }
    if (nCount < 0)
        nCount = 0;
    else if (nCount >= TALK_MENU_MAX_ITEMS)
        nCount = TALK_MENU_MAX_ITEMS;

    LPCSTR apszItem[TALK_MENU_MAX_ITEMS];
    memset(apszItem, 0, sizeof(apszItem));
    const LPCSTR* apszIn = (const LPCSTR*)dwArg4;
    for (int i = 0; i < nCount; ++i)
    {
        LPCSTR pszItem = apszIn[i];
        if (CompareStringA(0x400, 0, pszItem, lstrlenA(pszItem), "SN_TALK_COMMON_ACCEPT",
                           lstrlenA("SN_TALK_COMMON_ACCEPT")) == CSTR_EQUAL)
        {
            if (GetRecvQuestCount() >= 0x21)
                apszItem[i] = "SN_TALK_COMMON_MAXQUEST";
            else
                apszItem[i] = apszIn[i];
        }
        else
        {
            apszItem[i] = apszIn[i];
        }
    }

    if (byKind == 4)
    {
        BYTE byCount = (BYTE)nCount;
        pMsg->WriteBytes(&byCount, 1);
        for (int i = 0; i < nCount; ++i)
            *pMsg << apszItem[i];
    }
    else if (byKind == 5)
    {
        BYTE byCount = (BYTE)nCount;
        pMsg->WriteBytes(&byCount, 1);
        for (int i = 0; i < nCount; ++i)
            *pMsg << apszItem[i];
        *pMsg << (const char*)dwArg7;
        pMsg->WriteBytes(&dwArg8, 4);
    }
    SendMsgToPeer(pMsg);
    return 1;
}

// 85 (0x4ECB60): sub_5107C0.
void CGObjPC::TerminateMenu()
{
    TerminateMenuReq();
}

// 86 (0x4ECBB0): the menu context block.
INT_PTR CGObjPC::GetMenuContext()
{
    return (INT_PTR)MenuContext();
}

// 206 (0x4EC8C0): 0x3514 (DWORD, BYTE, text); the first and the fourth argument go into the
// menu context.
int CGObjPC::ShowRewardWindow(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD_PTR dwArg4)
{
    MenuContext()[3] = dwArg1;
    MenuContext()[4] = dwArg4;
    CMsg* pMsg = AllocMsgForPeer(0x3514);
    pMsg->WriteBytes(&dwArg1, 4);
    pMsg->WriteBytes(&dwArg2, 1);
    *pMsg << (const char*)dwArg3;
    SendMsgToPeer(pMsg);
    return 1;
}

// 358 (0x4ECBC0): the requests 0x7034 / 0x7045 / 0x7046 are refused (0xB034 0x181D, 0xB045
// 0x6006, 0xB046 0x1C0B), 0x7074 goes to the auto command actor, 0x70C5 (kinds 2 / 8) answers
// 0xB0C5 with 0x3009 / 0x4414, 0x7155 (1) ends the make-stuff state (logged 0x8B, state 15),
// 0x7158 is the client configuration. Other requests are ignored.
void CGObjPC::OnCmd(CMsg* pMsg)
{
    switch (*pMsg->m_pOpcode)
    {
    case 0x7034:
        SendError(0xB034, 0x181D);
        break;
    case 0x7045:
        SendError(0xB045, 0x6006);
        break;
    case 0x7046:
        SendError(0xB046, 0x1C0B);
        break;
    case 0x7074:
        m_AutoCommandActor.OnRequest(pMsg, TRUE);
        break;
    case 0x70C5:
        {
            DWORD dwID = pMsg->ReadForwardOnly<DWORD>();
            BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
            if (byKind != 8 && byKind != 2)
                break;
            CMsg* pAnswer = AllocMsgForPeer(0xB0C5);
            BYTE byTwo = 2;
            pAnswer->WriteBytes(&byTwo, 1);
            pAnswer->WriteBytes(&byKind, 1);
            if (byKind == 2)
            {
                pMsg->ReadForwardOnly<DWORD>();
                WORD wOpcode = 0x3009;
                pAnswer->WriteBytes(&wOpcode, 2);
                pAnswer->WriteBytes(&dwID, 4);
            }
            else if (byKind == 8)
            {
                DWORD dwValue = pMsg->ReadForwardOnly<DWORD>();
                WORD wOpcode = 0x4414;
                pAnswer->WriteBytes(&wOpcode, 2);
                pAnswer->WriteBytes(&dwID, 4);
                pAnswer->WriteBytes(&dwValue, 4);
            }
            SendMsgToPeer(pAnswer);
        }
        break;
    case 0x7155:
        if (pMsg->ReadForwardOnly<BYTE>() == 1)
        {
            DWORD dwValue = ((DWORD)(WORD)m_MakeStuff.dw0A << 16) | (WORD)m_MakeStuff.dw0E;
            GetSingleton_CLogBuilder()->LogItem(this, NULL, 0x8B, 0xFF, 0xFF, dwValue, 0, NULL,
                                                NULL, 0);
            m_MakeStuff.Reset();
            SetCharacterState(15, 0);
            CMsg* pAnswer = AllocMsgForPeer(0xB155);
            BYTE abyAnswer[2] = { 1, 1 };
            pAnswer->WriteBytes(&abyAnswer[0], 1);
            pAnswer->WriteBytes(&abyAnswer[1], 1);
            SendMsgToPeer(pAnswer);
        }
        else
        {
            SendError(0xB155, 0x5814);
        }
        break;
    case 0x7158:
        OnClientConfigRequest(pMsg);
        break;
    }
}

// 95 (0x4ECE50)
int CGObjPC::GetPCGuildMemberAverageLevel()
{
    return (int)PC_GetGuildData(m_pGuildMember)->m_dwAvgLevel;
}

// 96 (0x4ECE60)
int CGObjPC::GetPCGuildMemberHighestLevel()
{
    return (int)PC_GetGuildData(m_pGuildMember)->m_dwMaxLevel;
}

// 97 (0x4ECE70): the quest data +0x11, NULL without the quest.
INT_PTR CGObjPC::GetQuestData(DWORD dwArg1)
{
    BYTE* pData = m_QuestManager.FindQuestData(dwArg1);
    if (!pData)
        return 0;
    return (INT_PTR)&((sQuestManagerData*)pData)->m_nQuestData1;
}

// 98 (0x4ECE90): the second and the third argument are not used.
int CGObjPC::PrepareQuestData(DWORD dwArg1, DWORD /*dwArg2*/, DWORD /*dwArg3*/)
{
    return m_QuestManager.PrepareQuestData(dwArg1);
}

// 99 (0x4ECEB0)
int CGObjPC::PrepareClosedQuestData(DWORD dwArg1)
{
    return m_QuestManager.PrepareClosedQuestData(dwArg1);
}

// 100 (0x4ECED0)
int CGObjPC::SaveClearQuestNow(DWORD dwArg1)
{
    return m_QuestManager.SaveClearQuestNow(dwArg1);
}

// 101 (0x4ECEF0)
BYTE CGObjPC::GetQuestStatus(DWORD dwArg1)
{
    return m_QuestManager.GetQuestStatus(dwArg1);
}

// 102 (0x4ECF10): the quest of the code name (asserted) gives the ID; the quest is used even
// when the assert fires.
BYTE CGObjPC::GetQuestStatusByName(DWORD_PTR dwArg1)
{
    if (!g_pQuestManager)
        BSAssertFail();
    const BYTE* pQuest = g_pQuestManager->FindQuestByName((const char*)dwArg1);
    if (!pQuest)
        BSAssertFail();
    return m_QuestManager.GetQuestStatus((DWORD)((const RefQuest*)pQuest)->ID);
}

// 103 (0x4ECF50)
BOOL CGObjPC::UpdateQuestStatus(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4)
{
    return m_QuestManager.UpdateQuestStatus(dwArg1, dwArg2, dwArg3, dwArg4);
}

// 104 (0x4ECF80)
BOOL CGObjPC::SaveQuestNow(DWORD dwArg1)
{
    return m_QuestManager.SaveQuestNow(dwArg1);
}

// 105 (0x4ECFA0)
WORD CGObjPC::GetQuestAchievementCount(DWORD dwArg1)
{
    return m_QuestManager.GetAchievementCount(dwArg1);
}

// 106 (0x4ECFC0): the first argument is the buffer of the returned date (returned).
INT_PTR CGObjPC::GetQuestEndDate(DWORD_PTR dwArg1, DWORD dwArg2)
{
    m_QuestManager.GetQuestEndDate(dwArg2, (void*)dwArg1);
    return (int)dwArg1;
}

// 107 (0x4ECFE0)
WORD CGObjPC::GetQuestAchievementCountByName(DWORD_PTR dwArg1)
{
    return m_QuestManager.GetAchievementCountByName(dwArg1);
}

// 108 (0x4ED000)
BOOL CGObjPC::AddQuestAchievementCount(DWORD dwArg1)
{
    return m_QuestManager.AddAchievementCount(dwArg1);
}

// 109 (0x4ED030)
BOOL CGObjPC::SetQuestAchievementCount(DWORD dwArg1, DWORD dwArg2)
{
    return m_QuestManager.SetAchievementCount(dwArg1, (BYTE)dwArg2);
}

// 110 (0x4ED020)
BYTE CGObjPC::GetRecvQuestCount()
{
    return m_QuestManager.GetRecvQuestCount();
}

// 111 (0x4ED050)
BOOL CGObjPC::UpdateQuestContentsString(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD dwArg4,
                                        DWORD dwArg5, DWORD dwArg6, DWORD dwArg7, DWORD dwArg8,
                                        DWORD dwArg9)
{
    return m_QuestManager.UpdateContentsString(dwArg1, dwArg2, dwArg3, dwArg4, dwArg5, dwArg6,
                                               dwArg7, dwArg8, dwArg9);
}

// 112 (0x4ED0C0)
BOOL CGObjPC::UpdateQuestStartDataAll(DWORD dwArg1)
{
    return m_QuestManager.UpdateStartDataAll(dwArg1);
}

// 113 (0x4ED090)
BOOL CGObjPC::UpdateQuestTimeLimit(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4)
{
    return m_QuestManager.UpdateTimeLimit(dwArg1, dwArg2, dwArg3, dwArg4);
}

// 114 (0x4ED0E0)
BOOL CGObjPC::UpdateQuestNpcID(DWORD dwArg1, DWORD dwArg2)
{
    return m_QuestManager.UpdateNpcID(dwArg1, dwArg2);
}

// 115 (0x4ED4A0): 0x30EC with the text; the other two arguments are not used. 0 without a
// message.
BOOL CGObjPC::SendQuestEventMessage(DWORD_PTR dwArg1, DWORD /*dwArg2*/, DWORD /*dwArg3*/)
{
    CMsg* pMsg = AllocMsgForPeer(0x30EC);
    if (!pMsg)
        return FALSE;
    *pMsg << (const char*)dwArg1;
    return SendMsgToPeer(pMsg);
}

// 116 (0x4ED180): 0x3026 kind 0x0C (the game ID of the speaking object, the text) to the
// region of the player.
BOOL CGObjPC::SendQuestNpcChat(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    DWORD dwGameID = ((CGObj*)dwArg1)->GetGameID();
    CMsg* pMsg = GameMsg_Alloc(0x3026);
    BYTE byKind = 0x0C;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwGameID, 4);
    *pMsg << (const char*)dwArg2;
    SendToRegion(this, pMsg);
    // The original returns what sub_484D90 leaves in eax.
    return TRUE;
}

// 117 (0x4ED1F0): 0x30DA (DWORD, BYTE).
BOOL CGObjPC::SendQuestStartTimeBar(DWORD dwArg1, DWORD dwArg2)
{
    CMsg* pMsg = AllocMsgForPeer(0x30DA);
    pMsg->WriteBytes(&dwArg1, 4);
    pMsg->WriteBytes(&dwArg2, 1);
    return SendMsgToPeer(pMsg);
}

// 118 (0x4ED240): 0x30DC (DWORD, BYTE).
BOOL CGObjPC::SendQuestCatchMobResult(DWORD dwArg1, DWORD dwArg2)
{
    CMsg* pMsg = AllocMsgForPeer(0x30DC);
    pMsg->WriteBytes(&dwArg1, 4);
    pMsg->WriteBytes(&dwArg2, 1);
    return SendMsgToPeer(pMsg);
}

// 119 (0x4ED290): the first target is a monster with the code name.
int CGObjPC::IsCatchMob(DWORD_PTR dwArg1)
{
    CGObj* pTarget = GetFirstTarget(this);
    if (!pTarget || !pTarget->IsMonster())
        return 0;
    const char* pszCodeName = pTarget->GetCodeName();
    LPCSTR pszName = (LPCSTR)dwArg1;
    return CompareStringA(0x400, 0, pszCodeName, lstrlenA(pszCodeName), pszName,
                          lstrlenA(pszName)) == CSTR_EQUAL;
}

// 120 (0x4ED310): the place and the angle (degrees, truncated) of the targeted monster, which
// then dies (life state 3). 0 without a monster target.
int CGObjPC::DeleteMobForCatchQuest(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    CGObj* pTarget = GetFirstTarget(this);
    if (!pTarget || !pTarget->IsMonster())
        return 0;
    *(GOBJ_PLACE*)dwArg1 = pTarget->GetPlace();
    float fAngle = (float)atan2(pTarget->m_vDir.z, pTarget->m_vDir.x);
    *(WORD*)dwArg2 = (WORD)(int)(fAngle * RAD_TO_DEG);
    pTarget->SetLifeState(3, 0xFF, 0.0f);
    return 1;
}

// 121 (0x4ED3F0): the second argument is not used.
int CGObjPC::SpawnCatchCOSForCatchQuest(DWORD_PTR dwArg1, DWORD /*dwArg2*/)
{
    CGObj* pCOS = (CGObj*)dwArg1;
    if (pCOS && pCOS->IsCOS())
        return CGObjPC_COSManager::AddMonster((CGObjCOS*)pCOS, &m_COSManager);
    BSAssertFail();
    return 0;
}

// 122 (0x4ED430)
int CGObjPC::SearchHaveCatchMob(DWORD dwArg1)
{
    return m_COSManager.FindMonster(dwArg1) != NULL;
}

// 123 (0x4ED450)
BOOL CGObjPC::DeleteCatchCOS(DWORD dwArg1)
{
    return m_COSManager.RemoveMonster(dwArg1);
}

// 126 (0x4ED460)
BOOL CGObjPC::SetInsDungeonInfo(DWORD dwArg1, DWORD dwArg2)
{
    return m_QuestManager.SetInsDungeonInfo(dwArg1, dwArg2);
}

// 127 (0x4ED470)
int CGObjPC::GetInsDungeonInfo(DWORD dwArg1)
{
    return m_QuestManager.GetInsDungeonInfo(dwArg1);
}

// 128 (0x4ED480)
BOOL CGObjPC::SetEventResultInfo(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3)
{
    return m_QuestManager.SetEventResultInfo(dwArg1, dwArg2, dwArg3);
}

// 129 (0x4ED490)
BYTE CGObjPC::GetEventResultInfo(DWORD dwArg1, DWORD dwArg2)
{
    return m_QuestManager.GetEventResultInfo(dwArg1, dwArg2);
}

// 131 (0x4ED4E0)
INT_PTR CGObjPC::GetVolatileQuestData(DWORD dwArg1)
{
    // NULL for an unknown quest (as slot 97).
    BYTE* pData = (BYTE*)m_QuestManager.FindQuestData(dwArg1);
    return pData ? (INT_PTR)((sQuestManagerData*)pData)->m_ab21 : 0;
}

// 132 (0x4ED500)
INT_PTR CGObjPC::GetVolatileEventData(DWORD dwArg1)
{
    BYTE* pData = (BYTE*)m_QuestManager.FindVolatileEventData(dwArg1);
    return pData ? (INT_PTR)((sEventData*)pData)->m_abData : 0;
}

// 133 (0x4ED520): a spot on the object of the ID (kind 0x82 with the flag, else 2) at its place
// (the WORD +0x0A of the copy is left unset by the original). 0 without the object.
INT_PTR CGObjPC::RegisterSpot_Object(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4,
                                 DWORD dwArg5)
{
    CGObjChar* pObj = CGame::FindObjectByID(dwArg2);
    if (!pObj)
        return 0;
    const GOBJ_PLACE& src = pObj->GetPlace();
    GOBJ_PLACE place;
    place.dw00 = src.dw00;
    place.dw04 = src.dw04;
    place.wRegionID = src.wRegionID;
    place.w0A = 0;
    place.x = src.x;
    place.y = src.y;
    place.z = src.z;
    BYTE byKind = 2;
    if (dwArg3)
        byKind = 0x82;
    return m_SpotManager.RegisterSpot(dwArg1, byKind, dwArg4, dwArg2, dwArg5, place);
}

// 134 (0x4ED5D0): a spot of kind 1 at the region (WORD) and the position of the arguments.
INT_PTR CGObjPC::RegisterSpot_Position(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4,
                                   DWORD dwArg5, DWORD dwArg6, DWORD dwArg7)
{
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = (WORD)dwArg2;
    place.w0A = 0;
    place.x = *(float*)&dwArg3;
    place.y = *(float*)&dwArg4;
    place.z = *(float*)&dwArg5;
    return m_SpotManager.RegisterSpot(dwArg1, 1, 0, (BYTE)dwArg6, dwArg7, place);
}

// 135 (0x4ED640)
BOOL CGObjPC::UnregisterSpot(DWORD dwArg1)
{
    return m_SpotManager.UnregisterSpot(dwArg1);
}

// 136 (0x4ED660)
BOOL CGObjPC::UnregisterSpotByQuest(DWORD dwArg1)
{
    return m_SpotManager.UnregisterSpotByQuest(dwArg1);
}

// 137 (0x4ED680): about the items of the code name (a 3-x item) in the inventory (kind 0), the
// pet (2) or the chest (3), from the first slot (-1: 0): mode 0 the slot of the first one (0xFF
// none), 1 its count, 2 the number of the items (bInDB the fifth argument). 0 otherwise.
int CGObjPC::InquireSameItem(DWORD dwArg1, DWORD_PTR dwArg2, DWORD dwArg3, DWORD dwArg4,
                             DWORD dwArg5)
{
    std::string strCodeName((const char*)dwArg2, strlen((const char*)dwArg2));
    const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (!pRef)
        return 0;
    WORD wTypeID = pRef->TypeID;
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0x0C)
        return 0;

    CGStorage* pStorage;
    switch (dwArg1)
    {
    case PC_ITEM_KIND_INVENTORY:
        pStorage = &m_Inventory;
        break;
    case PC_ITEM_KIND_COS:
        {
            DWORD dwUsable = 0;
            CGObjChar* pCOS = (CGObjChar*)m_COSManager.FindCartWithInventory((int*)&dwUsable);
            if (!pCOS)
                return 0;
            pStorage = &pCOS->m_Inventory;
        }
        break;
    case PC_ITEM_KIND_CHEST:
        pStorage = &m_Chest;
        break;
    default:
        return 0;
    }

    int nFirst = (int)dwArg4;
    if (nFirst == -1)
        nFirst = 0;
    switch (dwArg3)
    {
    case 0:
        {
            BYTE bySlot = 0xFF;
            pStorage->FindItemHasSameRefObj(nFirst, pStorage->m_nSize,
                                           (RefObjCommon*)pRef, &bySlot);
            return bySlot;
        }
    case 1:
        {
            BYTE bySlot = 0xFF;
            CGItem* pItem = pStorage->FindItemHasSameRefObj(nFirst, pStorage->m_nSize,
                                                           (RefObjCommon*)pRef, &bySlot);
            if (!pItem)
                return 0;
            return pItem->GetStockCount();
        }
    case 2:
        return pStorage->CountItemsHasSameRefObj((BOOL)dwArg5, nFirst,
                                                pStorage->m_nSize, (RefObjCommon*)pRef);
    default:
        BSAssertFail();
        return 0;
    }
}

// 138 (0x4ED880): the empty slots of the inventory from slot 13 (kind 0) or of the pet (2);
// 0x1843 for another kind (kind 3 asserted) or without a usable pet, 0x1807 when there is none.
BYTE CGObjPC::FindEmptySlotNum(DWORD dwArg1, DWORD_PTR dwArg2)
{
    WORD* pwResult = (WORD*)dwArg2;
    *pwResult = 1;
    CGObjChar* pOwner;
    CGStorage* pStorage;
    int nFirst = 0;
    switch (dwArg1)
    {
    case PC_ITEM_KIND_INVENTORY:
        pOwner = this;
        nFirst = PC_INVENTORY_FIRST_SLOT;
        pStorage = &m_Inventory;
        break;
    case PC_ITEM_KIND_COS:
        {
            DWORD dwUsable = 0;
            pOwner = (CGObjChar*)m_COSManager.FindCartWithInventory((int*)&dwUsable);
            if (!pOwner || !dwUsable)
            {
                *pwResult = 0x1843;
                return 0;
            }
            pStorage = &pOwner->m_Inventory;
        }
        break;
    case PC_ITEM_KIND_CHEST:
        BSAssertFail();
        // fall through
    default:
        *pwResult = 0x1843;
        return 0;
    }
    if (!pOwner || !pStorage)
        BSAssertFail();
    BYTE byCount = pStorage->FindTotalEmptySlot(nFirst);
    if (!byCount)
        *pwResult = 0x1807;
    return byCount;
}

// sub_4EE090 (__thiscall player, request pushed; a handler of the request table): the request
// (its second DWORD is replaced by the JID) to the shard manager as 0xBC00 / 0xB02E; the request
// is released.
void CGObjPC::RelayRequestB02E(CMsg* pMsg)
{
    DWORD dwFirst;
    DWORD dwSecond;
    *pMsg >> dwFirst;
    *pMsg >> dwSecond;
    CMsg* pRelay = BuildRelay(pMsg, dwFirst);
    GetSingleton_CGame();
    GameMsg_SendBC00(pRelay, 0xB02E);
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
}

// sub_4EE1D0 (__thiscall player, request pushed; a handler of the request table): 0xB031 2 /
// 0x18C1 while the player is blocked (0x20000), dead, teleporting, in state +0x0C 2, with a cart
// or trading (+6 above 1); otherwise the request goes to the shard manager as 0xBC00 / 0xB030
// (released) and 0xB031 1.
void CGObjPC::RelayRequestB030(CMsg* pMsg)
{
    CMsg* pAnswer = AllocMsgForPeer(0xB031);
    if (QB_IsBlocked(0x20000) || GetLifeState() == 2 || GetTeleportState() ||
        m_pLifeState[0x0C] == 2 || IHaveCart() ||
        (m_pLifeState[6] != 0 && m_pLifeState[6] != 1))
    {
        pMsg->SkipRemaining();
        BYTE byResult = 2;
        WORD wError = 0x18C1;
        pAnswer->WriteBytes(&byResult, 1);
        pAnswer->WriteBytes(&wError, 2);
    }
    else
    {
        DWORD dwFirst;
        DWORD dwSecond;
        *pMsg >> dwFirst;
        *pMsg >> dwSecond;
        CMsg* pRelay = BuildRelay(pMsg, dwFirst);
        GetSingleton_CGame();
        GameMsg_SendBC00(pRelay, 0xB030);
        pMsg->SkipRemaining();
        g_pBSNet->ReleaseMsg(pMsg);
        BYTE byResult = 1;
        pAnswer->WriteBytes(&byResult, 1);
    }
    SendMsgToPeer(pAnswer);
}

// 139 (0x4EE370): adds nCount items of the code name (a 3-x item) to the inventory (kind 0) or
// to the pet (2). Unless bNewStack, a binding option set that does not allow it (sub_6AD800) or
// there is no stack that takes them (sub_4B26C0), they go onto a stack of the player's inventory
// (result 0x189A; the item unless nMode is set). Otherwise a new item record on the first empty
// slot (0x1807 without one; nMode 1 only checks): equipment with the durability of the reference
// and the plus nOptLevel (at most 12), expendables nCount (1 .. MaxStack), the plus of a 3-3-11-1
// / -2 item nOptLevel2, the random (bRandomOpt) or the listed magic options, the binding option
// set of the name; it goes to the database with an AQ_StorageUpdater (result 1, the job;
// 0x1811 when the job fails, 0x1842 when the record does not become an item).
INT_PTR CGObjPC::AddItem_EXT(int nArg1, const char* pszCodeName, int nCount, DWORD* pdwResult,
                         int nArg5, int nArg6, int nArg7, int nArg8, INT_PTR nArg9, int nArg10,
                         int nArg11, INT_PTR nArg12)
{
    WORD* pwResult = (WORD*)pdwResult;
    int bRandomOpt = nArg6;
    int nMode = nArg7;
    DWORD dwOptLevel = (DWORD)nArg8;
    PCAddItemMagicOptList* pMagicOpts = (PCAddItemMagicOptList*)nArg9;
    int bNewStack = nArg10;
    DWORD dwOptLevel2 = (DWORD)nArg11;
    const char* pszBindingOptions = (const char*)nArg12;

    if (!pszCodeName)
    {
        *pwResult = 3;
        return 0;
    }
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    RefRentItem* pBindingOptions = NULL;
    if (pszBindingOptions)
    {
        pBindingOptions = GetSingleton_CGameReferenceData()->FindRentItem(pszBindingOptions);
        if (!pBindingOptions)
        {
            *pwResult = 2;
            // A fixed format with the set and the name (the binary passes the character name as
            // the format string).
            LogPrintf(0x2000001, "AddItem_EXT: no binding option set %s [%s]", pszBindingOptions,
                      GetCharName());
            return 0;
        }
    }
    *pwResult = 1;
    WORD wTypeID = pRef ? pRef->TypeID : 0;
    if (!pRef || (wTypeID & 2) || (wTypeID & 0x1C) != 0x0C)
    {
        *pwResult = 3;
        return 0;
    }

    STORAGE_UPDATE update;
    update.m_pPC = this;
    update.m_by08 = (BYTE)nArg5;
    CGObjChar* pOwner;
    CGStorage* pStorage;
    int nFirst = 0;
    switch (nArg1)
    {
    case PC_ITEM_KIND_INVENTORY:
        update.m_byOperation = 0x0E;
        pOwner = this;
        update.m_dw30 = m_dwGameID;
        nFirst = PC_INVENTORY_FIRST_SLOT;
        pStorage = &m_Inventory;
        break;
    case PC_ITEM_KIND_COS:
        {
            DWORD dwUsable = 0;
            CGObjChar* pCOS = (CGObjChar*)m_COSManager.FindCartWithInventory((int*)&dwUsable);
            if (!pCOS || !dwUsable)
                return 0;
            pOwner = pCOS;
            update.m_byOperation = 0x15;
            pStorage = &pCOS->m_Inventory;
        }
        break;
    case PC_ITEM_KIND_CHEST:
        BSAssertFail();
        // fall through
    default:
        *pwResult = 0x1843;
        return 0;
    }
    update.m_pPC2 = (CGObjPC*)pOwner;

    BOOL bEquip = InstanceItem_IsTypeID(wTypeID, 1);
    if (bEquip == 1)
    {
        update.m_wCount = 1;
    }
    else if (InstanceItem_IsTypeID(wTypeID, 2) == 1)
    {
        update.m_wCount = 0;
    }
    else if (nCount > 0 && (unsigned int)nCount <= (unsigned int)pRef->MaxStack)
    {
        update.m_wCount = (WORD)nCount;
    }
    else
    {
        BSAssertFail();
        update.m_wCount = (WORD)pRef->MaxStack;
    }

    BYTE bySlot;
    if (!bNewStack && (!pBindingOptions || pBindingOptions->HasNoValueList()) &&
        (bySlot = FindStackSlotByCodeName(pszCodeName, nCount)) != 0xFF)
    {
        // BUG(GS-712): the stack is looked up in the player's inventory for a pet too.
        CGItem* pItem = NULL;
        if (!nMode)
        {
            pItem = GetInventoryItem(bySlot);
            update.m_adwParam[0] = 1;
            pItem->AddStockCount(nCount);
            SendItemChange(NULL, bySlot, 8, 0, 0);
        }
        *pwResult = 0x189A;
        return (INT_PTR)pItem;
    }

    if (!pOwner || !pStorage)
        BSAssertFail();
    bySlot = pStorage->FindFirstEmptySlot(nFirst);
    if (bySlot == 0xFF)
    {
        *pwResult = 0x1807;
        return 0;
    }
    if (nMode == 1)
    {
        *pwResult = 1;
        return 0;
    }
    update.m_bySlot = bySlot;

    CInstanceItem* pRecord =
        (CInstanceItem*)((CDBTable*)(PC_ShardTable(SHARDDB_TABLE_ITEMS)))->CreateRecord();
    pRecord->InitData();
    if (dwOptLevel >= 12)
        dwOptLevel = 12;
    const CDBTableInfo& info = CInstanceItem::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, pRef->ID, 0);       // sub_42EC60
    DBRecord_SetColumn(pRecord, info, pRecord->Variance, 0, 4);              // sub_42FB80
    DBRecord_SetColumn(pRecord, info, pRecord->OptLevel, bEquip ? (BYTE)dwOptLevel : 0, 3);
    int nData;
    if (bEquip)
    {
        float fDur = pRef->Dur.L;
        nData = (int)fDur;
    }
    else
    {
        nData = (short)update.m_wCount;
    }
    DBRecord_SetColumn(pRecord, info, pRecord->Data, nData, 2);              // sub_42FC10
    if (InstanceItem_IsTypeID(wTypeID, 2) == 1)
    {
        if (update.m_wCount || pRecord->Data)
            BSAssertFail();
        update.m_wCount = 0;
        DBRecord_SetColumn(pRecord, info, pRecord->Data, 0, 2);
    }
    if (dwOptLevel2)
    {
        BYTE byOpt = 0;
        if (InstanceItem_IsTypeID(wTypeID, 3, 11, 2) || InstanceItem_IsTypeID(wTypeID, 3, 11, 1))
            byOpt = (BYTE)dwOptLevel2;
        DBRecord_SetColumn(pRecord, info, pRecord->OptLevel, byOpt, 3);
    }
    DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);           // sub_42EC80
    pRecord->ResolveRefObj();
    if (bRandomOpt == 1)
        pRecord->InitVariance();

    if (pMagicOpts && pMagicOpts->size())
    {
        for (PCAddItemMagicOptList::iterator it = pMagicOpts->begin(); it != pMagicOpts->end();
             ++it)
        {
            PC_ADD_ITEM_MAGIC_OPT& opt = *it;
            if (!opt.strName.size())
                continue;
            RefMagicOptGroupByName* pGroup =
                PC_MagicOptTables()->FindMagicOptByCodeName(opt.strName);
            if (!pGroup)
                continue;
            RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, opt.dwValue);
            if (!pLevel)
                continue;
            unsigned int nIndex = pRecord->MagParamNum;
            if ((int)nIndex >= (int)((const RefObjItem*)pRecord->m_pRefObj)->MaxMagicOptCount)
                continue;
            DWORD dwValue = opt.dwUseValue == 1 ? opt.dwValue : pLevel->pDesc->Random();
            __int64 nParam = ((__int64)dwValue << 32) | pLevel->ID;
            pRecord->SetMagParam(nIndex, nParam);
            DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, (BYTE)(nIndex + 1), 5);
            if (pLevel->pDesc->m_dwCode == MAGIC_OPT_DUR_PERCENT)
            {
                DWORD dwPercent = static_cast<const mfunc_single_value*>(pLevel->pDesc)->m_dwValue;
                DWORD dwDur = (DWORD)pRecord->Data;
                int nAdd = (int)(PC_UnsignedToDouble(dwPercent) / 100.0 *
                                 PC_UnsignedToDouble(dwDur));
                if (nAdd < 0)
                    nAdd = 0;
                DBRecord_SetColumn(pRecord, info, pRecord->Data, (int)(dwDur + nAdd), 2);
            }
        }
    }

    CGItem* pItem = NULL;
    if (!pBindingOptions ||
        ((CInstanceItem*)pRecord)->CreateRentInfo(PC_ShardTable(SHARDDB_TABLE_BINDING_OPTIONS), pBindingOptions))
    {
        GOBJ_POSITION pos;
        pItem = GetSingleton_CGObjFactory()->CreateItem(pRecord, 
                                       *(DWORD*)GetWorldID(&pos), 0, 0, 1);
    }
    if (!pItem)
    {
        ((CDBTable*)(PC_ShardTable(SHARDDB_TABLE_ITEMS)))->FreeRecord(pRecord);  // sub_972210
        *pwResult = 0x1842;
        return 0;
    }
    update.m_nItemSerial = pItem->GetSerial();
    pStorage->SetItem(bySlot, pItem);

    AQ_StorageUpdater* pJob = AQ_StorageUpdater::Alloc();
    // Only a job that fails its Init goes back to the pool here: GameDBJob_Post gives a job it
    // cannot post back itself (the original returns it a second time).
    BOOL bInit = pJob->Init(&update);
    if (bInit && GameDBJob_Post(pJob, 1))
    {
        GetSingleton_CLogBuilder()->LogStorageUpdate(&update);
        return (INT_PTR)pJob;
    }
    update.m_byOperation = 0xFF;
    pStorage->RemoveItemByUpdate(&update, 1);
    *pwResult = 0x1811;
    if (!bInit)
        pJob->ReturnToPool();
    return 0;
}

// 140 (0x4EEB70): deletes nCount (-1 or more than there are: all) of the item in the slot of the
// inventory (kind 0), of the pet (2) or, for kind 6, of the item in the storage of a 3-2-3-1
// container in the slot. Equipment only one by one (0x1814); nMode 1 only checks. A whole stack
// goes with an AQ_StorageUpdater, a part of it with an AQ_CharDataSaver (0x40 / 4); 0x1811
// when the job fails (the player is disconnected). The job on success.
INT_PTR CGObjPC::DelItem_EXT(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4,
                             DWORD dwArg5,
                         DWORD dwArg6)
{
    int nKind = (int)dwArg1;
    int nCount = (int)dwArg3;
    WORD* pwResult = (WORD*)dwArg4;
    *pwResult = 1;
    STORAGE_UPDATE update;
    update.m_pPC = this;
    update.m_by08 = (BYTE)dwArg5;

    CGStorage* pStorage;
    switch (dwArg1)
    {
    case PC_ITEM_KIND_INVENTORY:
        update.m_byOperation = 0x0F;
        update.m_pPC2 = this;
        pStorage = &m_Inventory;
        break;
    case PC_ITEM_KIND_COS:
        {
            DWORD dwUsable = 0;
            CGObjChar* pCOS = (CGObjChar*)m_COSManager.FindCartWithInventory((int*)&dwUsable);
            if (!pCOS || !dwUsable)
                return 0;
            update.m_byOperation = 0x16;
            update.m_pPC2 = (CGObjPC*)pCOS;
            update.m_dw30 = pCOS->m_dwGameID;
            pStorage = &pCOS->m_Inventory;
        }
        break;
    case PC_ITEM_KIND_LINKED:
        update.m_byOperation = 0x29;
        update.m_pPC2 = this;
        pStorage = &m_Inventory;
        break;
    case PC_ITEM_KIND_CHEST:
        BSAssertFail();
        // fall through
    default:
        *pwResult = 0x1843;
        return 0;
    }

    DWORD dwSlot = (BYTE)dwArg2;
    CGItem* pItem = pStorage->GetItem(dwSlot);
    if (!pItem)
    {
        *pwResult = 0x1809;
        return 0;
    }
    WORD wTypeID;
    if (nKind == PC_ITEM_KIND_LINKED &&
        InstanceItem_IsTypeID(*GObj_Cast(pItem)->GetTID(&wTypeID), 2, 3, 1))
    {
        pStorage = pItem->GetLinkedStorage();
        BYTE bySub = pStorage->GetLatestAvailableSlot();
        pItem = pStorage->GetItem(bySub);
        if (!pItem)
        {
            *pwResult = 0x1809;
            return 0;
        }
        update.m_bySrcSlot = bySub;
        update.m_adwParam[2] = dwSlot;
        update.m_adwParam[3] = pStorage->CountItemsHasSameRefObj(TRUE, 0, 0, NULL);
    }
    else
    {
        update.m_bySrcSlot = (BYTE)dwArg2;
    }
    if (pItem->IsEquip() && nCount != 1)
    {
        *pwResult = 0x1814;
        return 0;
    }
    int nStock = pItem->GetStockCount();
    if (nCount < 0 || nCount > nStock)
        nCount = nStock;
    if (dwArg6 == 1)
    {
        *pwResult = 1;
        return 0;
    }
    update.m_wCount = (WORD)nCount;
    update.m_adwParam[1] = pItem->GetRefObjID();

    BOOL bWhole = nCount >= nStock;
    AQ_Base* pJob;
    if (bWhole)
    {
        update.m_nItemSerial = pItem->GetSerial();
        pStorage->RemoveItemByUpdate(&update, 0);
        AQ_StorageUpdater* pUpdater = AQ_StorageUpdater::Alloc();
        pJob = pUpdater;
        if (!pUpdater->Init(&update))
        {
            *pwResult = 0x1811;
            pUpdater->ReturnToPool();
            pJob = NULL;
        }
    }
    else
    {
        if (!pItem->IsExpendables())
            BSAssertFail();
        pItem->AddStockCount(-nCount);
        AQ_CharDataSaver* pSaver = AQ_CharDataSaver::Alloc();
        pJob = pSaver;
        BOOL bInit;
        if (nKind == PC_ITEM_KIND_INVENTORY)
        {
            bInit = pSaver->Init(this, 0x40, 0);
        }
        else if (nKind == PC_ITEM_KIND_COS)
        {
            bInit = pSaver->Init(this, 4, 0);
        }
        else
        {
            BSAssertFail();
            bInit = FALSE;
        }
        if (!bInit)
        {
            *pwResult = 1;
            pSaver->ReturnToPool();
            pJob = NULL;
        }
    }

    // GameDBJob_Post gives a job it cannot post back to its pool itself (the original returns
    // it a second time).
    if (*pwResult == 1 && pJob && !GameDBJob_Post(pJob, 1))
    {
        *pwResult = 0x1811;
        pJob = NULL;
    }
    if (*pwResult != 1)
    {
        if (*pwResult == 0x1811)
        {
            LogPrintf(0x1000000, "::DelItem_EXT() call AsyncQuery failed!! [MsgProcState: %d]",
                      m_pLifeState[4]);
            Disconnect(4);
        }
        return 0;
    }
    if (!bWhole)
        SendItemChange(NULL, update.m_bySrcSlot, 8, 0, 0);
    if (!pJob)
        BSAssertFail();
    return (INT_PTR)pJob;
}

// 146 (0x4EEF20): the armor type (TypeID bits 7 .. 10) of the first item before slot 6, or with
// a vector of end slots the first item before the last of them (every entry is looked up, the
// last result counts). 0 without an item.
BYTE CGObjPC::GetCurArmorType(DWORD_PTR dwArg1)
{
    const std::vector<DWORD>* pvecEnd = (const std::vector<DWORD>*)dwArg1;
    BYTE bySlot = 0xFF;
    CGItem* pItem = NULL;
    if (!pvecEnd)
    {
        pItem = m_Inventory.GetFirstItem(PC_SLOT_WEAPON, &bySlot);
    }
    else
    {
        if (!pvecEnd->size())
            return 0;
        for (unsigned int i = 0; i < pvecEnd->size(); ++i)
            pItem = m_Inventory.GetFirstItem((int)(*pvecEnd)[i], &bySlot);
    }
    if (!pItem)
        return 0;
    WORD wTypeID;
    return (BYTE)((*GObj_Cast(pItem)->GetTID(&wTypeID) >> 7) & 0x0F);
}

// 154 (0x4EF000): bits 7 .. 10 and 11 .. 15 of the TypeID of the weapon (sub_4EAD40).
BOOL CGObjPC::GetEquipedWeaponType(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    WORD wTypeID;
    GetWeaponTypeID(&wTypeID);
    DWORD dwTypeID = wTypeID;
    *(DWORD*)dwArg1 = (dwTypeID >> 7) & 0x0F;
    *(DWORD*)dwArg2 = dwTypeID >> 11;
    return (BOOL)(dwTypeID >> 11);
}

// 155 (0x4EF030): 0x30EB with the eight bytes +0x11 of the quest data of QEVENT_GUIDE (the
// quest and its data are not tested).
void CGObjPC::RefreshEventGuideData()
{
    if (!g_pQuestManager)
        BSAssertFail();
    const BYTE* pQuest = g_pQuestManager->FindQuestByName("QEVENT_GUIDE");
    if (!pQuest)
        BSAssertFail();
    BYTE* pData = m_QuestManager.FindQuestData((DWORD)((const RefQuest*)pQuest)->ID);
    DWORD adwGuide[2];
    memcpy(adwGuide, &((const sQuestManagerData*)pData)->m_nQuestData1, sizeof(adwGuide));
    CMsg* pMsg = AllocMsgForPeer(0x30EB);
    pMsg->WriteBytes(adwGuide, 8);
    SendMsgToPeer(pMsg);
}

// 227 (0x4EF0C0): the interactions of the object (sub_484EE0: the count, then the kinds), the
// job state and, unless it is 4, the trijob level.
void CGObjPC::WriteAvailableInteractions(DWORD_PTR /*dwArg1*/, CMsg* pMsg)
{
    BYTE byJobState = GetJobState();
    BYTE byCount = (BYTE)m_setInteraction.size();
    pMsg->WriteBytes(&byCount, 1);
    for (std::set<BYTE>::const_iterator it = m_setInteraction.begin();
         it != m_setInteraction.end(); ++it)
    {
        pMsg->WriteBytes(&*it, 1);
    }
    pMsg->WriteBytes(&byJobState, 1);
    if (byJobState != 4)
    {
        BYTE byLevel = m_Trijob.GetLevel();
        pMsg->WriteBytes(&byLevel, 1);
    }
}

// 419 (0x4EF120): event 22 of kind 1 with (the player, the BYTE, the DWORD) unless it is blocked.
int CGObjPC::vf419(DWORD dwArg1, DWORD dwArg2)
{
    if (m_EventHandlers.IsEventBlocked(1, 22))
        return TRUE;
    CGameEventArg arg;
    arg.WritePtr(this);
    EventArg_WriteBYTE(arg, (BYTE)dwArg1);
    arg.WriteDWORD(dwArg2);
    return m_EventHandlers.Fire(1, 22, &arg);
}

// 300 (0x4EF340): a riding player stops the COS too.
void CGObjPC::StopMove(float fAngle, int nArg2)
{
    CGObjChar::StopMove(fAngle, nArg2);
    if (IsRiding() == 1)
        m_COSManager.StopRide(&fAngle, &nArg2);
}

// 304 (0x4EF380): the ridden object moves while the player rides.
BOOL CGObjPC::IsMoving()
{
    if (IsRiding() == 1)
    {
        CGObjChar* pRide = m_COSManager.GetRide();
        if (pRide)
            return pRide->IsMoving();
    }
    return CGObjMobile::IsMoving();
}

// 305 (0x4EF300): a riding player does not move by itself (1); otherwise slot 392 must allow
// the step.
int CGObjPC::MoveBy(const Vector3* pStep)
{
    if (IsRiding() == 1)
        return 1;
    if (!vf392((DWORD_PTR)pStep))
        return 0;
    return CGObjMobile::MoveBy(pStep);
}

// sub_4EF3B0 (player in eax, out pushed; RemoveParamKeeperItemEntry, _2): the armor type of the
// set when the six armor slots hold armor of one type (asserted when none was found); FALSE
// otherwise.
BOOL CGObjPC::GetEquipSetType(BYTE* pbyType)
{
    BYTE byType = 0xFF;
    for (int i = 0; i < 6; ++i)
    {
        CGItem* pItem = m_Inventory.GetItem(i);
        if (!pItem || !pItem->IsArmor())
            return FALSE;
        WORD wTypeID;
        BYTE byItemType = (BYTE)((*GObj_Cast(pItem)->GetTID(&wTypeID) >> 7) & 0x0F);
        if (!i)
            byType = byItemType;
        else if (byType != byItemType)
            return FALSE;
    }
    if (byType == 0xFF)
        BSAssertFail();
    *pbyType = byType;
    return TRUE;
}

// sub_4EF450 (HP in ecx, MP in eax, flag in edx, player pushed; CGItemExpendable::vf308): the
// potion recovery +0x1D58.
void CGObjPC::AddPotionRecovery(int nHP, int nMP, BOOL bOverTime)
{
    m_PotionRecovery.Add(bOverTime, nHP, nMP);
}

// 74 (0x4EF470): MaxLevel of the character record.
BYTE CGObjPC::GetMaxLevel()
{
    return static_cast<CInstancePC*>(m_pRecord)->MaxLevel;
}

// 90 (0x4ECB70): the gold of the character record against the amount (as an int): 1 more, 0
// equal, -1 less.
int CGObjPC::CompareGold(DWORD dwArg1)
{
    __int64 nGold = static_cast<CInstancePC*>(m_pRecord)->RemainGold;
    __int64 nAmount = (int)dwArg1;
    if (nGold > nAmount)
        return 1;
    if (nGold == nAmount)
        return 0;
    return -1;
}

// 309 (0x4EF480): after the base teleport (its result when it fails), the world hears event
// 0x10301 (the world, the JID, the target, the flag). A TELEPORT target then moves the player
// along the first link of the teleport (sub_513A70 checks it; a refused link answers 0xB05A):
// 0x300C 0x0C03 while teleporting standing still with +0xC04 unset, 0x0C04 while riding or
// trading, nothing for the thief gate of the temple on a teenage shard. 0.
int CGObjPC::UseTeleport(const DWORD* pTarget, int nFlag)
{
    int nResult = CGObjChar::UseTeleport(pTarget, nFlag);
    if (nResult)
        return nResult;

    GOBJ_POSITION pos;
    GetWorldID(&pos);
    DWORD dwEvent = 0x10301;
    CGameEventArg arg;
    DWORD dwJID = GetJID();
    arg.WriteDWORD(*(DWORD*)&pos);
    arg.WriteDWORD(dwJID);
    arg.WriteDWORD(pTarget[0]);
    EventArg_WriteBYTE(arg, (BYTE)nFlag);
    GetSingleton_CGameWorldMgr();
    CGameWorldMgr::FireTriggerEvent(*(DWORD*)&pos, &dwEvent, &arg);

    const std::string& strType = reinterpret_cast<const RefTeleportLinkedEvent*>(pTarget)->str20;
    LPCSTR pszType = strType.c_str();
    if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszType, lstrlenA(pszType),
                       "TELEPORT", lstrlenA("TELEPORT")) != CSTR_EQUAL)
    {
        return 0;
    }

    WORD wError;
    if (GetTeleportState() && !m_SkillBlock.m_dw1D4 && !IsMoving())
    {
        wError = 0x0C03;
    }
    else if (m_COSManager.GetRide() || m_COSManager.GetCart())
    {
        wError = 0x0C04;
    }
    else
    {
        DWORD dwTeleportID = reinterpret_cast<const RefTeleportLinkedEvent*>(pTarget)->adwParam[4];
        if (!dwTeleportID)
            BSAssertFail();
        const RefTeleportRow* pTeleport = (const RefTeleportRow*)DwordPtrMap_Find(
            (DwordPtrMap*)&GetSingleton_CGameReferenceData()->m_mapTeleport, dwTeleportID);
        if (GetSingleton_CMainProcess()->m_ShardInfo.bTeenage == 1)
        {
            const std::string& strCodeName = pTeleport->CodeName128;
            if (!Util_StrCmpNoCase(strCodeName.c_str(), "GATE_TEMPLE_THIEF_GATE"))
                return 0;
        }
        if (pTeleport->GetLinkCount() != 1)
            BSAssertFail();
        const RefTeleLink* pLink = pTeleport->GetLink(0);
        if (!pLink || !pLink->pTargetTeleport)
        {
            BSAssertFail();
            return 0;
        }
        WORD wResult = CheckTeleportLink(pLink);
        if (wResult != 1)
        {
            SendError(0xB05A, wResult);
            return 0;
        }
        if (!pLink->pTargetTeleport)
            BSAssertFail();
        // flt_B45DF8
        SetTeleportState(reinterpret_cast<DWORD_PTR>(pLink->pTargetTeleport), 1, 3, 0.01f, 1);
        return 0;
    }
    CMsg* pMsg = AllocMsgForPeer(0x300C);
    pMsg->WriteBytes(&wError, 2);
    SendMsgToPeer(pMsg);
    return 0;
}

// 360 (0x4EF880): casting, or the first command of the auto command actor runs a skill chain.
BOOL CGObjPC::IsCasting()
{
    if (CGObjChar::IsCasting())
        return TRUE;
    return m_AutoCommandActor.IsChainRunning() ? TRUE : FALSE;
}

// sub_4EF8B0 (__stdcall; sub_4ED910, sub_4EDD20): the record of the item in an inventory slot
// (13 .. 111, asserted) was changed: bit 0 resolves the reference object again; the bits 1 / 2
// / 3 / 4 / 5 stay only while the groups 3 / 4 / 2 / 2 / 5 of the record are dirty. The left
// bits go to the database (AQ_MutatedItem, the result of its Init is not tested) and to the
// player (0x3040). 1 when nothing is left; 0 without the item or when the post fails.
BOOL CGObjPC::SaveMutatedItem(BYTE bySlot, BYTE byFlags, DWORD dw28, WORD w50, DWORD_PTR dw54)
{
    if ((BYTE)(bySlot - 13) > 0x62)
    {
        BSAssertFail();
        return FALSE;
    }
    CGItem* pItem = GetInventoryItem(bySlot);
    if (!pItem)
        return FALSE;
    CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
    if (byFlags & MUTATED_ITEM_REFITEMID)
    {
        pRecord->m_pRefObj = NULL;
        pRecord->ResolveRefObj();
    }
    if ((byFlags & 0x02) && !Record_IsGroupDirty(pRecord, 3))
        byFlags &= ~0x02;
    if ((byFlags & 0x04) && !Record_IsGroupDirty(pRecord, 4))
        byFlags &= ~0x04;
    if ((byFlags & 0x08) && !Record_IsGroupDirty(pRecord, 2))
        byFlags &= ~0x08;
    if ((byFlags & 0x10) && !Record_IsGroupDirty(pRecord, 2))
        byFlags &= ~0x10;
    if ((byFlags & 0x20) && !Record_IsGroupDirty(pRecord, 5))
        byFlags &= ~0x20;
    if (!byFlags)
        return TRUE;

    AQ_MutatedItem* pJob = AQ_MutatedItem::Alloc();
    pJob->Init(byFlags, GetJID(), bySlot, pRecord, dw28, w50, dw54);
    // GameDBJob_Post gives a job it cannot post back to its pool itself.
    if (!GameDBJob_Post(pJob, 1))
        return FALSE;
    SendItemChange(NULL, bySlot, byFlags, 0, 0);
    return TRUE;
}

// sub_4ED910 (__stdcall player; sub_4C8130, interaction 18): every rented capsule (3-3-14-2,
// rent state 1) of the inventory from slot 13 becomes the ticket it came from again: the
// RefItemID from MagParam[0], the count of an expendable from MagParam[1] (else 0), and the
// values of its entries are gathered (the magic parameters are cleared: with up to two only
// they are zeroed). The record is saved (flags 0x27, 0x37 for equipment, 0x2F for expendables)
// and logged (0x71). 0 when a save fails (the rest stays), else 1.
BOOL CGObjPC::Sub4ED910()
{
    CGObjChar* pChar = this;
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    BOOL bResult = TRUE;
    int nCapacity = pPC->m_Inventory.m_nCapacity;
    for (int nSlot = 13; nSlot < nCapacity; ++nSlot)
    {
        CGItem* pItem = pPC->m_Inventory.GetItem(nSlot);
        if (!pItem || !pItem->IsTypeID_3_3_14_2() || pItem->GetRentState() != 1)
            continue;
        WORD wTypeID;
        GObj_Cast(pItem)->GetTID(&wTypeID);
        CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
        const CDBTableInfo& info = CInstanceItem::s_TableInfo;
        DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, (int)(DWORD)pRecord->MagParam[0],
                           0);
        pRecord->m_pRefObj = NULL;
        pRecord->ResolveRefObj();
        WORD wRefTypeID = ((const RefObjCommon*)pRecord->m_pRefObj)->TypeID;
        if (InstanceItem_IsTypeID(wRefTypeID, 3))
            DBRecord_SetColumn(pRecord, info, pRecord->Data, (int)(DWORD)pRecord->MagParam[1],
                               2);
        else
            DBRecord_SetColumn(pRecord, info, pRecord->Data, 0, 2);

        ITEM_OPTION_BLOCK mutation;
        mutation.Reset();
        BYTE byParamNum = pRecord->MagParamNum;
        if (byParamNum <= 2)
        {
            for (unsigned int i = 0; i < pRecord->MagParamNum; ++i)
            {
                if (i >= 12)
                    BSAssertFail();
                DBRecord_SetColumn(pRecord, info, pRecord->MagParam[i], 0, 5);
            }
            DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);
        }
        else
        {
            int nValues = byParamNum - 2;
            DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);
            const __int64* pEntry = &pRecord->MagParam[2];
            for (int n = ((nValues - 1) >> 1) + 1; n; --n, pEntry += 2)
            {
                const BYTE* pbyEntry = (const BYTE*)pEntry;
                if (pbyEntry[0] != 1)
                {
                    BSAssertFail();
                    continue;
                }
                BYTE byKind = pbyEntry[1];
                BYTE byLevel = pbyEntry[2];
                DWORD dwParam = (DWORD)(pEntry[0] >> 24);
                __int64 nAmount = pEntry[1];
                switch (byKind)
                {
                case GACHA_VALUE_DATA:
                    mutation.dwFlags |= ITEM_MUTATION_DATA;
                    mutation.dwData = (DWORD)nAmount;
                    break;
                case GACHA_VALUE_MAGIC_OPT:
                    {
                        RefMagicOptGroupByName* pGroup =
                            GetSingleton_CGameReferenceData()->m_MagicOpt.FindMagicOptById(
                                dwParam);
                        if (!pGroup)
                        {
                            BSAssertFail();
                            break;
                        }
                        RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, byLevel);
                        if (!pLevel)
                        {
                            BSAssertFail();
                            break;
                        }
                        BYTE byIndex = mutation.byMagParamNum;
                        if (byIndex < 12)
                        {
                            mutation.dwFlags |= ITEM_MUTATION_MAGIC_OPT;
                            mutation.anMagParam[byIndex] =
                                ((__int64)(DWORD)nAmount << 32) | pLevel->ID;
                            mutation.byMagParamNum = byIndex + 1;
                        }
                    }
                    break;
                case GACHA_VALUE_OPT_LEVEL:
                    mutation.dwFlags |= ITEM_MUTATION_OPT_LEVEL;
                    mutation.byOptLevel = (BYTE)nAmount;
                    break;
                case GACHA_VALUE_VARIANCE:
                    mutation.dwFlags |= ITEM_MUTATION_VARIANCE;
                    mutation.nVariance = nAmount;
                    break;
                default:
                    BSAssertFail();
                    break;
                }
            }
        }
        if (!g_pGameReferenceData)
            BSAssertFail();
        CRefDropData::InitItemOptions(pRecord, &mutation);
        // The binary takes a message of the network engine here that it never uses or releases.

        BYTE byFlags = 0x27;
        if (!pRecord->m_pRefObj)
            BSAssertFail();
        WORD wNewTypeID = ((const RefObjCommon*)pRecord->m_pRefObj)->TypeID;
        if (InstanceItem_IsTypeID(wNewTypeID, 1))
        {
            byFlags = 0x37;
        }
        else
        {
            if (!pRecord->m_pRefObj)
                BSAssertFail();
            if (InstanceItem_IsTypeID(((const RefObjCommon*)pRecord->m_pRefObj)->TypeID, 3))
                byFlags = 0x2F;
        }
        bResult = pPC->SaveMutatedItem((BYTE)nSlot, byFlags, 2, wTypeID, 0);
        if (!bResult)
            return FALSE;
        GetSingleton_CLogBuilder()->LogItem(pPC, NULL, 0x71, (BYTE)nSlot, 0xFF,
                                            (DWORD)pRecord->Data, 0, NULL, NULL, 0);
    }
    return bResult;
}

// sub_4EDD20 (the parameter index in ecx; player, slot, RefItemID, count, reward pushed;
// sub_4C7E20): the ticket (3-3-14-1) of the slot becomes the capsule (3-3-14-2) whose code name
// is Desc of its parameter nIndex: MagParam[0] the RefItemID, [1] the count, then two values for
// each entry of the reward that starts with 1. The record is saved (flags 0x21). 0 on failure
// (RefItemID 0 asserted).
BOOL CGObjPC::ExchangeGachaItem(BOOL bWin, BYTE bySlot, DWORD dwRefItemID, WORD wCount,
                                const RefGachaItemSetRow* pReward)
{
    CGObjChar* pChar = this;
    int nIndex = (int)bWin;
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    if (!dwRefItemID)
    {
        BSAssertFail();
        return FALSE;
    }
    CGItem* pItem = pPC->m_Inventory.GetItem(bySlot);
    if (!pItem || !pItem->IsTypeID_3_3_14_1())
        return FALSE;
    const RefObjCommon* pRef;
    {
        const char* pszCodeName = nIndex >= 0 ? CGItem::GetRefParamDesc(nIndex, pItem) : NULL;
        std::string strCodeName(pszCodeName);
        pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRef)
        return FALSE;
    if (!InstanceItem_IsTypeID(pRef->TypeID, 3, 14, 2))
        return FALSE;

    CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
    WORD wOldTypeID = pRecord->GetTypeID();
    const CDBTableInfo& info = CInstanceItem::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, pRef->ID, 0);       // sub_42EC60
    DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 2, 5);           // sub_42EC80
    DBRecord_SetColumn(pRecord, info, pRecord->MagParam[0], (__int64)dwRefItemID, 5);
    DBRecord_SetColumn(pRecord, info, pRecord->MagParam[1], (__int64)wCount, 5);

    const std::vector<CGachaFreeParamEntry*>& vecEntry = pReward->pFreeParam->m_vecEntry;
    unsigned int nParam = 2;
    for (unsigned int i = 0; i < vecEntry.size(); ++i)
    {
        const CGachaFreeParamEntry* pEntry = vecEntry[i];
        if (pRecord->MagParamNum > 12)
            BSAssertFail();
        if (pRecord->MagParamNum > 9)
            BSAssertFail();
        if (pEntry->bValid != 1)
            continue;
        pRecord->SetMagParam(nParam, (__int64)PackBytes3Dword((const BYTE*)pEntry));
        pRecord->SetMagParam(nParam + 1, pEntry->nValue);
        DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum,
                           (BYTE)(pRecord->MagParamNum + 2), 5);
        nParam += 2;
    }
    return pPC->SaveMutatedItem(bySlot, 0x21, 1, wOldTypeID, (DWORD_PTR)pReward);
}

// sub_4EDF80 (capsule in eax, player in edi, the gacha request pushed; sub_4E73D0): 0xB118 (1,
// the notice flag: Params[0] of the capsule's reference); with the flag (and the request's
// BYTE +0x14 when there is a request) 0x3120 with the RefItemID and the count to every player.
void CGObjPC::SendGachaNotice(CGItem* pItem, const BYTE* pRequest)
{
    if (!pItem)
    {
        BSAssertFail();
        return;
    }
    CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
    const BYTE* pRef = (const BYTE*)pRecord->m_pRefObj;
    if (!InstanceItem_IsTypeID(((const RefObjCommon*)pRef)->TypeID, 3, 14, 2))
    {
        BSAssertFail();
        return;
    }
    BYTE byNotice = (BYTE)((const RefObjItem*)pRef)->Params[0].Param;
    CMsg* pMsg = AllocMsgForPeer(0xB118);
    BYTE byOne = 1;
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&byNotice, 1);
    SendMsgToPeer(pMsg);
    if (!byNotice || (pRequest && !pRequest[0x14]))
        return;
    DWORD dwRefItemID = (DWORD)pRecord->MagParam[0];
    DWORD dwCount = (WORD)pRecord->MagParam[1];
    CMsg* pNotice = GameMsg_Alloc(0x3120);
    pNotice->WriteBytes(&dwRefItemID, 4);
    pNotice->WriteBytes(&dwCount, 2);
    // The broadcast releases the notice itself.
    GetSingleton_CGameWorldMgr()->Broadcast(pNotice);
}

// sub_4EFA00 (__stdcall, the inventory in esi unused; CGItemCOSSummoner::vf325 / vf326,
// CGObjPC::vf139 / vf140, sub_491890, sub_4EF8B0, sub_4FA8B0, sub_4FAAB0): 0x3040 with the
// slot, the mask and the fields of the item record it selects (1 RefItemID, 2 OptLevel, 4
// Variance, 8 the WORD / 0x10 the DWORD Data, 0x20 the magic parameters, 0x40 byValue, 0x80
// dwValue). 0 when the slot is empty.
int CGObjPC::SendItemChange(CGStorage* /*pInventory*/, BYTE bySlot, BYTE byMask, BYTE byValue,
                            DWORD dwValue)
{
    CGObj* pOwner = this;
    CGObjPC* pPC = (CGObjPC*)pOwner;
    CGItem* pItem = pPC->GetInventoryItem(bySlot);
    if (!pItem)
        return 0;
    CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
    CMsg* pMsg = pPC->AllocMsgForPeer(0x3040);
    pMsg->WriteBytes(&bySlot, 1);
    pMsg->WriteBytes(&byMask, 1);
    if (byMask & 1)
        pMsg->WriteBytes(&pRecord->RefItemID, 4);
    if (byMask & 2)
        pMsg->WriteBytes(&pRecord->OptLevel, 1);
    if (byMask & 4)
        pMsg->WriteBytes(&pRecord->Variance, 8);
    if (byMask & 8)
    {
        WORD wData = (WORD)pRecord->Data;
        pMsg->WriteBytes(&wData, 2);
    }
    else if (byMask & 0x10)
    {
        pMsg->WriteBytes(&pRecord->Data, 4);
    }
    if (byMask & 0x20)
    {
        pMsg->WriteBytes(&pRecord->MagParamNum, 1);
        for (unsigned int i = 0; i < pRecord->MagParamNum; ++i)
            pMsg->WriteBytes(&pRecord->MagParam[i], 8);
    }
    if (byMask & 0x40)
        pMsg->WriteBytes(&byValue, 1);
    if (byMask & 0x80)
        pMsg->WriteBytes(&dwValue, 4);
    return pPC->SendMsgToPeer(pMsg);
}

// 141 (0x4EFB60): the item in an inventory slot (13 .. 111, asserted) becomes the reference item
// of the code name: the RefItemID, the reference object again, the REFITEMID update as a brutal
// query and 0x3040 (mask 1) to the player. 1 also when it is that item already; 0 without the
// item or the reference, or when the statement does not fit (asserted).
int CGObjPC::MutateItemAt(DWORD dwArg1, DWORD_PTR dwArg2)
{
    if (!PC_IsInventorySlot(dwArg1))
    {
        BSAssertFail();
        return 0;
    }
    CGItem* pItem = GetInventoryItem((int)dwArg1);
    if (!pItem)
        return 0;
    const RefObjCommon* pRef;
    {
        std::string strCodeName((const char*)dwArg2);
        pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRef)
        return 0;
    DWORD dwRefItemID = pRef->ID;
    if (pItem->GetRefObjID() == dwRefItemID)
        return 1;
    CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->RefItemID, (int)dwRefItemID,
                       0);
    pRecord->m_pRefObj = NULL;
    pRecord->ResolveRefObj();
    char szQuery[0xC00];
    if (StringCchPrintfA(szQuery, 0xC00, "UPDATE _ITEMS SET REFITEMID = %d WHERE ID64 = %I64d",
                         dwRefItemID, pRecord->ID64) != S_OK)
    {
        BSAssertFail();
        return 0;
    }
    AQ_BrutalQuery::Post(szQuery);
    CMsg* pMsg = AllocMsgForPeer(0x3040);
    BYTE abyHead[2];
    abyHead[0] = (BYTE)dwArg1;
    abyHead[1] = 1;
    pMsg->WriteBytes(&abyHead[0], 1);
    pMsg->WriteBytes(&abyHead[1], 1);
    pMsg->WriteBytes(&dwRefItemID, 4);
    SendMsgToPeer(pMsg);
    return 1;
}

// 333 (0x4F0320): the look of this player for another one: the reference object, kind 2 (+04),
// the scale (+05) and the RefObjIDs of the inventory slots 0 .. 8.
INT_PTR CGObjPC::vf333(DWORD_PTR dwArg1)
{
    PC_TRANSFORM* pTransform = (PC_TRANSFORM*)dwArg1;
    PCTransform_Clear(pTransform);
    CInstancePC* pRecord = static_cast<CInstancePC*>(m_pRecord);
    pTransform->pRefObj = (RefObjCommon*)pRecord->m_pRefObj;
    pTransform->bFixedSpeed = 2;
    pTransform->by05 = pRecord->Scale;
    for (int i = 0; i < 9; ++i)
    {
        CGItem* pItem = m_Inventory.GetItem(i);
        pTransform->adwItem[i] = pItem ? pItem->GetRefObjID() : 0;
    }
    // The original returns what the last write leaves in eax.
    return (int)pTransform->adwItem[8];
}

// sub_4F0040 (object in eax, player pushed; sub_593F50): the player takes the look of a player
// or a monster (its slot 333); 0 while he has a look or for another object.
BOOL CGObjPC::TransformToObject(CGObjChar* pObj)
{
    if (m_Transform.pRefObj || !pObj)
        return FALSE;
    if (!pObj->IsPC() && !pObj->IsMonster())
        return FALSE;
    pObj->vf333((DWORD_PTR)&m_Transform);
    SendTransform();
    return TRUE;
}

// sub_4F00F0 (reference object in ecx, player in ebx; sub_593F50): the player takes the look of
// a character reference (TypeID 1-1 with bit 1): its walk / run speeds (+0xE4 / +0xE6) are
// fixed, the parameters 23 / 24 get the modifier 0.
void CGObjPC::TransformToRef(const RefObjCommon* pRef)
{
    if (!pRef)
        return;
    WORD wTypeID = Ref_GetTypeID(pRef);
    if (!(wTypeID & 2) || (wTypeID & 0x1C) != 4)
        return;
    PC_TRANSFORM& transform = m_Transform;
    PCTransform_Clear(&transform);
    transform.pRefObj = (RefObjCommon*)pRef;
    transform.bFixedSpeed = 1;
    transform.fWalkSpeed = (float)(int)pRef->Speed1;
    transform.fRunSpeed = (float)(int)pRef->Speed2;
    m_Param.Set(23, 3, 0, 0.0f);
    m_Param.Set(24, 3, 0, 0.0f);
    UpdateSpeed();
    SendTransform();
}

// sub_4F0210 (__stdcall player; sub_5829D0): the look ends; a 1-1-2-1 look (with bit 1) gives the
// parameters 23 / 24 their modifier 100 back. 0x3208 to the region.
void CGObjPC::EndTransform()
{
    PC_TRANSFORM& transform = m_Transform;
    if (!transform.pRefObj)
        return;
    WORD wTypeID = Ref_GetTypeID(transform.pRefObj);
    if ((wTypeID & 2) && (wTypeID & 0x1C) == 4 && (wTypeID & 0x60) == 0x40 &&
        (wTypeID & 0x780) == 0x80)
    {
        m_Param.Set(23, 3, 0, 100.0f);             // flt_B45E10
        m_Param.Set(24, 3, 0, 100.0f);
    }
    PCTransform_Clear(&transform);
    UpdateSpeed();
    CMsg* pMsg = GameMsg_Alloc(0x3208);
    SendToRegion(this, pMsg);
}

// sub_4EFD10 (pet in eax, reference object in ebx, owner pushed; sub_4D6210): the pet becomes
// another reference object of the same TypeID and +0x199: RefCharID, the level of the reference
// (+0x198), its HP / MP (+0x19C / +0x1A0), HGP 10000; the owner saves (slot 157, 8), the
// parameters and the skills of the pet start again, 0x30C9 kind 7 to the region. 5 when it does
// not change.
WORD CGObjPC::MutateCOS(CGObjCOS* pCOS, const BYTE* pRefObj, CGObjChar* pOwner)
{
    if (!pCOS || !pRefObj)
        return 5;
    CInstanceCOS* pRecord = static_cast<CInstanceCOS*>(pCOS->m_pRecord);
    const BYTE* pCurRef = (const BYTE*)pRecord->m_pRefObj;
    if (pCurRef == pRefObj || Ref_GetTypeID(pRefObj) != Ref_GetTypeID(pCurRef) ||
        ((const RefObjChar*)pCurRef)->CharGender != ((const RefObjChar*)pRefObj)->CharGender)
    {
        return 5;
    }
    pRecord->m_pRefObj = NULL;
    // sub_426540
    pRecord->SetColumn(&InstanceCOSData::RefCharID, ((const RefObjCommon*)pRefObj)->ID);
    pRecord->ResolveRefObj();
    pRecord->SetColumn(&InstanceCOSData::Lvl, ((const RefObjChar*)pRefObj)->Lvl);  // sub_44A7D0
    pRecord->SetColumn(&InstanceCOSData::HP, ((const RefObjChar*)pRefObj)->MaxHP);  // sub_426510
    pRecord->SetColumn(&InstanceCOSData::MP, ((const RefObjChar*)pRefObj)->MaxMP);  // sub_4264E0
    pRecord->SetColumn(&InstanceCOSData::HGP, (short)10000);                       // sub_44A770
    pOwner->BackupData(8, (int)pCOS->m_dwGameID);
    pCOS->InitParams();
    ((CGCharSkillBlock*)(&pCOS->m_SkillBlock))->ResetDefaultSkills(pCOS);
    ((AI::CTactics*)pCOS->m_pCmdSource)->InitSkills();
    CMsg* pMsg = GameMsg_Alloc(0x30C9);
    BYTE byKind = 7;
    pMsg->WriteBytes(&pCOS->m_dwGameID, 4);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&((const RefObjCommon*)pRefObj)->ID, 4);
    SendToRegion(pCOS, pMsg);
    return 1;
}

// DB_Update_CHAR (0x4EFE50, RefObjID in ebx, player and scale pushed; CGItemExpendable::vf309):
// the character becomes another player model (TypeID 1-1-1 with bit 1) of the same race (+0x88);
// a model of the other gender (+0x199) needs the equipment (slots 0 .. 5 and 8) and the avatar
// inventory (0 .. 4) empty (0x1892). RefObjID and Scale go to the record and as an UPDATE to the
// database, the relations hear 0x40, the training camp the new model, then sub_4E0B50 (4). 2
// for a wrong model or a statement that does not fit (asserted).
WORD DB_Update_CHAR(DWORD dwRefObjID, CGObjPC* pPC, BYTE byScale)
{
    const BYTE* pRef = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefObjID);
    if (!pRef)
        return 2;
    WORD wTypeID = Ref_GetTypeID(pRef);
    if (!(wTypeID & 2) || (wTypeID & 0x1C) != 4 || (wTypeID & 0x60) != 0x20)
        return 2;
    CInstancePC* pRecord = static_cast<CInstancePC*>(pPC->m_pRecord);
    const BYTE* pCurRef = (const BYTE*)pRecord->m_pRefObj;
    if (((const RefObjCommon*)pRef)->Country != ((const RefObjCommon*)pCurRef)->Country)
        return 2;
    if (((const RefObjChar*)pCurRef)->CharGender != ((const RefObjChar*)pRef)->CharGender)
    {
        for (int i = 0; i < 6; ++i)
        {
            if (pPC->m_Inventory.GetItem(i))
                return 0x1892;
        }
        if (pPC->m_Inventory.GetItem(8))
            return 0x1892;
        for (int i = 0; i < 5; ++i)
        {
            if (pPC->m_AvatarInventory.GetItem(i))
                return 0x1892;
        }
    }
    const CDBTableInfo& info = CInstancePC::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->RefObjID, (int)dwRefObjID, 0);
    DBRecord_SetColumn(pRecord, info, pRecord->Scale, byScale, 0);
    pRecord->m_pRefObj = NULL;
    pRecord->ResolveRefObj();
    pRecord->m_qwDirty |= 0x20;
    char szQuery[0xC00];
    if (StringCchPrintfA(szQuery, 0xC00,
                         "UPDATE _CHAR SET REFOBJID = %d, SCALE = %d WHERE CHARID = %d",
                         dwRefObjID, byScale, (DWORD)pPC->GetID64()) != S_OK)
    {
        BSAssertFail();
        return 2;
    }
    AQ_BrutalQuery::Post(szQuery);
    pPC->NotifyRelations(0x40);
    if (pPC->m_pTrainingCamp)
        CTrainingCamp::SendMemberChanged(pPC->m_pTrainingCamp, (DWORD)pPC->GetID64(), 7, dwRefObjID);
    pPC->SetTeleportState(0, 1, 3, 1.0f, 4);
    return 1;
}

// 165 (0x4F03B0)
void CGObjPC::ResetQuestBlock()
{
    m_QuestManager.ResetQuestBlock();
}

// 166 (0x4F03C0)
int CGObjPC::RegisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2)
{
    return m_QuestManager.RegisterNPCInteractionBlock(dwArg1, dwArg2);
}

// 167 (0x4F03E0)
int CGObjPC::UnregisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2)
{
    return m_QuestManager.UnregisterNPCInteractionBlock(dwArg1, dwArg2);
}

// 168 (0x4F0400)
int CGObjPC::IsInteractionAble(DWORD_PTR dwArg1)
{
    return m_QuestManager.IsInteractionAble(dwArg1);
}

// 185 (0x4ED300)
INT_PTR CGObjPC::GetCurSelectedObj()
{
    return (INT_PTR)GetFirstTarget(this);
}

// 423 (0x4ED100)
int CGObjPC::vf423(DWORD dwArg1)
{
    if (!g_pQuestManager)
        BSAssertFail();
    return g_pQuestManager->Sub580AB0(dwArg1);
}

// 424 (0x4ED120): the public quest count of the party; logged without a party.
void CGObjPC::vf424(DWORD dwEventID, BYTE byNext, DWORD dwShare02)
{
    if (m_pParty)
    {
        ((CParty*)m_pParty)->SetShareNext(dwEventID, byNext, dwShare02);
        return;
    }
    LogPrintf(0x2000001, "SetAddCountByPublicQuest (%d, %d, %d)", dwEventID, byNext, dwShare02);
}

// 425 (0x4ED160): the share of the party (asserted).
BOOL CGObjPC::vf425(GOBJ_PARTY_SHARE* pShare, DWORD dwEventID)
{
    if (!m_pParty)
    {
        BSAssertFail();
        return FALSE;
    }
    return ((CParty*)m_pParty)->FillShare(pShare, dwEventID);
}

// sub_4F0540 (player in eax; CGObjPC::vf214, sub_4F0420, sub_5107C0): the talk menu items go.
void CGObjPC::ClearTalkMenu()
{
    m_lst2194.clear();
}

// sub_4F0420 (count in eax, player in ecx, the items pushed; CGObjChar::vf227): the talk menu
// items of an NPC become the player's (each one enabled: its third DWORD is set to 1 in the
// caller's array too). Only while menus are allowed.
void CGObjPC::ShowTalkMenu(DWORD dwCount, GOBJ_TALK_MENU_ITEM* pItems)
{
    CGObjChar* pChar = this;
    CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
    pPC->ClearTalkMenu();
    if (!pPC->MenuAllowed() || (int)dwCount <= 0)
        return;
    for (int n = (int)dwCount; n; --n, ++pItems)
    {
        pItems->adw[2] = 1;
        PC_LIST2194_ENTRY entry;
        entry.adw[0] = pItems->adw[0];
        entry.adw[1] = pItems->adw[1];
        entry.adw[2] = pItems->adw[2];
        pPC->m_lst2194.push_back(entry);
    }
}

// 70 (0x4F0550): the first own relation has a publisher. Without relations both asserts fire
// and the original reads +8 of a NULL relation.
BYTE CGObjPC::IsTargeting()
{
    ObjRelationVector& vecRelation = m_RelationMgr.m_vecRelation;
    if (vecRelation.empty())
        BSAssertFail();
    if (vecRelation.empty())
    {
        BSAssertFail();
        return 0;
    }
    return vecRelation[0].m_pPublisher != NULL;
}

// 162 (0x4F0730): menus are allowed and the player has talk menu items.
int CGObjPC::IsFirstTalkMenuEnable()
{
    return MenuAllowed() && m_lst2194.size() != 0;
}

// 163 (0x4F05D0): the enabled talk menu items as a selection menu (kind 4) titled by the NPC
// (+0x1D20) that is the first target and allows it (slot 162); the menu ends (sub_5107C0)
// without an NPC target. An empty selection throws (out of range).
void CGObjPC::ShowFirstTalkMenu()
{
    CGObjChar* pNPC = (CGObjChar*)GetFirstTarget(this);
    if (!pNPC || !pNPC->IsNPCNPC())
    {
        TerminateMenuReq();
        return;
    }
    if (!pNPC->IsFirstTalkMenuEnable())
        return;
    std::vector<DWORD_PTR> vecItem;
    for (std::list<PC_LIST2194_ENTRY>::iterator it = m_lst2194.begin(); it != m_lst2194.end();
         ++it)
    {
        if (it->adw[2])
            vecItem.push_back(it->adw[0]);
    }
    DWORD_PTR* pItems = &vecItem[0];
    ShowMenu(0, 4, static_cast<CGObjNPCNPC*>(pNPC)->m_dwTalkMenuTitle, (DWORD_PTR)pItems,
             (DWORD)vecItem.size(), 0, 0,
             0);
}

// 164 (0x4F0490): without the second argument (always while menus are not allowed) the first
// item of the name (case-insensitive) is removed; with it nothing changes. The original returns
// a pointer in both cases (nonzero).
BOOL CGObjPC::EnableTalkMenuItem(DWORD_PTR dwArg1, DWORD dwArg2)
{
    if (!MenuAllowed())
        dwArg2 = 0;
    LPCSTR pszName = (LPCSTR)dwArg1;
    for (std::list<PC_LIST2194_ENTRY>::iterator it = m_lst2194.begin(); it != m_lst2194.end();
         ++it)
    {
        LPCSTR pszItem = (LPCSTR)it->adw[0];
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszItem, lstrlenA(pszItem),
                           pszName, lstrlenA(pszName)) == CSTR_EQUAL && !dwArg2)
        {
            m_lst2194.erase(it);
            return TRUE;
        }
    }
    return TRUE;
}

// 76 (0x4F09D0): the party info (sub_5BDD70); 0 without a party or an argument.
int CGObjPC::GetPartyInfo(DWORD_PTR dwArg1)
{
    if (!m_pParty || !dwArg1)
        return 0;
    ((CParty*)m_pParty)->GetInfo((PARTY_INFO*)dwArg1);
    return 1;
}

// sub_4F0A00 (player in edi, kind pushed; CGItemExpendable::vf307, CGObjChar::vf382,
// sub_471D90, sub_5154E0, sub_515F10, sub_516270, sub_516EA0, sub_518120): 0x3405 with the kind
// and the time the command source keeps for it (kind 0: extra 4, kind 1: extra 3, packed). 1
// when the source has one; 0 for another object or without.
int CGObjPC::NotifyIfBlocked(BYTE byKind)
{
    if (!IsPC())
        return 0;
    CCmdSource* pSource = m_pCmdSource;
    if (!pSource)
        return 0;
    BYTE byExtra = 0;
    if (byKind == 0)
        byExtra = 4;
    else if (byKind == 1)
        byExtra = 3;
    else
        BSAssertFail();
    SYSTEMTIME time;
    if (((CCmdSrcNet*)pSource)->GetExtra(byExtra, (DWORD*)&time) != 1)
        return 0;
    CMsg* pMsg = AllocMsgForPeer(0x3405);
    pMsg->WriteBytes(&byKind, 1);
    DWORD dwPacked;
    pMsg->WriteBytes(SystemTime_Pack(&time, &dwPacked), 4);
    SendMsgToPeer(pMsg);
    return 1;
}

// 171 (0x4F0AD0): one of the state values of the player (2 .. 15; 4, 5 and 14 are asserted).
BOOL CGObjPC::SetCharacterState(DWORD dwArg1, DWORD dwArg2)
{
    switch ((BYTE)dwArg1)
    {
    case 2:
        m_pLifeState[6] = (BYTE)dwArg2;
        break;
    case 3:
        m_pLifeState[7] = (BYTE)dwArg2;
        break;
    case 6:
        *(DWORD*)(m_pLifeState + 8) = dwArg2;
        break;
    case 7:
        SetPKState((BYTE)dwArg2);
        break;
    case 8:
        SetStateByte0D((BYTE)dwArg2);
        break;
    case 9:
        m_pLifeState[0x0E] = (BYTE)dwArg2;
        break;
    case 10:
        SetJobState((BYTE)dwArg2);
        break;
    case 11:
        SetTeleportState(0, (BYTE)dwArg2, 0xFF, 0.0f, 0);
        break;
    case 12:
        m_pLifeState[0x11] = (BYTE)dwArg2;
        break;
    case 13:
        SetStateByte12((BYTE)dwArg2);
        break;
    case 15:
        if (dwArg2 == 1 || dwArg2 == 2)
            StopMove(GetMoveAngle(), 1);
        SetStateByte14((BYTE)dwArg2);
        break;
    default:
        BSAssertFail();
        break;
    }
    // The original returns what the case leaves in eax.
    return TRUE;
}

// 398 (0x4F0C20): 0 while the chat is blocked; 0x302D (10) and -1 when the limiter refuses now;
// 1 otherwise.
int CGObjPC::CheckChatLimit()
{
    if (m_ChatLimiter.dwBlockedUntil >= GetTickCount())
        return 0;
    if (m_ChatLimiter.Check())
        return 1;
    CMsg* pMsg = AllocMsgForPeer(0x302D);
    BYTE byError = 10;
    pMsg->WriteBytes(&byError, 1);
    SendMsgToPeer(pMsg);
    return -1;
}

// sub_4F0C90 (__stdcall; AJStateChanger::vf02): the delayed move of the storage update +0x2040
// (a job equipment moved between the equipment slots 0 .. 12 and the inventory 13 .. 111). A
// state changer job 14 of kind 2 sets the free battle team instead. Equipment going off is
// checked by its slot 301 (a job suit also clears the trijob state 0x40) and goes to the first
// empty slot when the target is taken; equipment going on by slot 302 (the target must be
// empty). The move goes to the database (sub_50FA50); every failure answers 0xB034.
void CGObjChar::ApplyJobEquipMove()
{
    CGObjPC* pPC = static_cast<CGObjPC*>(this);
    WORD wResult = 1;
    AJStateChanger* pJob = (AJStateChanger*)pPC->m_AsyncJobMgr.FindJob(AJ_STATE_PC_BYTE13);
    if (pJob && (BYTE)pJob->m_nTarget == 2)
    {
        pPC->SetFreeBattleTeam((BYTE)(DWORD_PTR)pJob->m_pTarget);
        return;
    }
    STORAGE_UPDATE& update = pPC->m_StorageUpdate;
    CGStorage& inventory = pPC->m_Inventory;
    if (update.m_bySrcSlot == update.m_bySlot || update.m_bySrcSlot >= inventory.m_nSize ||
        update.m_bySlot >= inventory.m_nSize)
    {
        pPC->SendError(0xB034, 0x1806);
        return;
    }
    CGItem* pItem = inventory.GetItem(update.m_bySrcSlot);
    if (!pItem)
    {
        pPC->SendError(0xB034, 2);
        return;
    }
    if (!pItem->IsJobEquip())
    {
        pPC->SendError(0xB034, 0x1806);
        return;
    }

    if (update.m_bySrcSlot < 13)
    {
        if (update.m_bySlot >= 13 && update.m_bySlot < 0x70)
        {
            if (!pItem->CheckUnequip(&wResult))
            {
                if (wResult != 1)
                    pPC->SendError(0xB034, wResult);
                return;
            }
            if (pItem->IsJobSuit() == 1)
                pPC->SendTrijobState(0x40);
            if (inventory.GetItem(update.m_bySlot))
            {
                BYTE bySlot = inventory.FindFirstEmptySlot(13);
                if (bySlot == 0xFF)
                {
                    pPC->SendError(0xB034, 0x1807);
                    return;
                }
                update.m_bySlot = bySlot;
                update.m_byMoveType = 0;
            }
        }
    }
    else if (update.m_bySrcSlot < 0x70 && update.m_bySlot < 13)
    {
        if (!pItem->CheckEquip(&wResult))
        {
            if (wResult != 1)
                pPC->SendError(0xB034, wResult);
            return;
        }
        if (inventory.GetItem(update.m_bySlot))
        {
            pPC->SendError(0xB034, 2);
            return;
        }
    }

    update.m_byMoveType = 0;
    if (!inventory.MoveItem(update.m_bySrcSlot, update.m_bySlot))
    {
        pPC->SendError(0xB034, 2);
        return;
    }
    wResult = update.Post();
    if (wResult != 1)
        pPC->SendError(0xB034, wResult);
}

// sub_4F0E80 (player in eax; sub_4E3BB0): the client configuration into the player data stream.
void CGObjPC::SerializeClientConfig()
{
    m_ClientConfig.Serialize();
}

// sub_4F0E90 (__thiscall player, team pushed; sub_4F0C90): the free battle team (kept below 6)
// and 0xB516 (1, the player, the team) to the region.
void CGObjPC::SetFreeBattleTeam(BYTE byTeam)
{
    if (byTeam < 6)
        m_byFreeBattleTeam = byTeam;
    CMsg* pMsg = GameMsg_Alloc(0xB516);
    BYTE byOne = 1;
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&byTeam, 1);
    SendToRegion(this, pMsg);
}

// sub_4F0F00 (player in edx; CGObjPC::vf293, sub_4723C0): the DWORD of the 0x30B8 notice: +0x21D4
// when set, else the parameter of the static avatar.
DWORD CGObjPC::GetAvatarNoticeParam()
{
    DWORD dwValue = (DWORD)m_StaticAvatar.GetParam();
    if (m_dw21D4)
        dwValue = m_dw21D4;
    return dwValue;
}

// Obj::SetField_0x21D4 (0x4F0F20, player in eax, value in ecx; sub_472CF0, sub_654790)
void CGObjPC::SetField21D4(DWORD dwValue)
{
    m_dw21D4 = dwValue;
}

// 177 (0x4F0F30): the player has the composite item quest service of the ID.
int CGObjPC::IsQuestByCompositeItem(DWORD dwArg1)
{
    if (!vf374())
        return 0;
    return vf374()->FindCompositeItemJob(COMPOSITE_WORK_USED_QUEST_LIMIT, (int)dwArg1) != NULL;
}

// 178 (0x4F0F70): one use of the quest service of the ID while it has uses left and its slot 7
// allows it (1).
int CGObjPC::UseQuestByCompositeItem(DWORD dwArg1)
{
    CTimedJob* pEntry =
        m_TimedJobMgr.FindCompositeItemJob(COMPOSITE_WORK_USED_QUEST_LIMIT, (int)dwArg1);
    if (!pEntry)
        return 0;
    void* pJob = ServiceEntry_GetTimedJob(pEntry);
    if (!pJob || !(BYTE)((CCompositeItemWork*)pJob)->GetRemainCount()
        || ((CUsedObjectLimit*)pJob)->Use(NULL) != 1)
        return 0;
    ((CCompositeItemWork*)pJob)->UseOnce();
    return 1;
}

// 179 (0x4F0FD0): the uses left of the quest service of the ID, 0 without one.
BYTE CGObjPC::GetRemainCountOfQuestByCompositeItem(DWORD dwArg1)
{
    CTimedJob* pEntry =
        m_TimedJobMgr.FindCompositeItemJob(COMPOSITE_WORK_USED_QUEST_LIMIT, (int)dwArg1);
    if (!pEntry)
        return 0;
    void* pJob = ServiceEntry_GetTimedJob(pEntry);
    if (!pJob)
        return 0;
    return (BYTE)((CCompositeItemWork*)pJob)->GetRemainCount();
}

// 180 (0x4F1000): the uses the quest service of the ID started with, 0 without one.
BYTE CGObjPC::GetMaxCountOfQuestByCompositeItem(DWORD dwArg1)
{
    CTimedJob* pEntry =
        m_TimedJobMgr.FindCompositeItemJob(COMPOSITE_WORK_USED_QUEST_LIMIT, (int)dwArg1);
    if (!pEntry)
        return 0;
    void* pJob = ServiceEntry_GetTimedJob(pEntry);
    if (!pJob)
        return 0;
    return (BYTE)((CCompositeItemWork*)pJob)->GetMaxCount();
}

// 175 (0x4F1030): the gold time service (kind 3) runs its bonus time (sub_653510).
int CGObjPC::IsUsingBunusTimeOfGoldTimeItem()
{
    if (!vf374() || !vf374()->HasJobOfCategory(TIMED_JOB_PREMIUM))
        return 0;
    CTimedJob* pEntry = m_TimedJobMgr.FindByCategory(TIMED_JOB_PREMIUM);
    if (!pEntry)
        return 0;
    return reinterpret_cast<CTJ_PremiumKeeper*>(pEntry)->IsBonusTime();
}

// 176 (0x4F1080): the gold time service (kind 3) is in its premium play state (slot 32 of its
// item is 0).
int CGObjPC::IsPremiumItemPlayState()
{
    if (!vf374() || !vf374()->HasJobOfCategory(TIMED_JOB_PREMIUM))
        return 0;
    CTimedJob* pEntry = m_TimedJobMgr.FindByCategory(TIMED_JOB_PREMIUM);
    if (!pEntry)
        return 0;
    return pEntry->GetRecord()->GetData4() == 0;
}

// sub_4F10D0 (character in eax, the structure value pushed; sub_4AD8E0): the reference of the
// value (the map +0xD0) and slot 28 of 0xCC387C between the place of the character and its
// place +0x2284 with the reference's +0xDC.
BOOL CGObjChar::CanUseStructure(DWORD dwValue)
{
    const BYTE* pRef = GetSingleton_CGameReferenceData()->Find0D0(dwValue);
    if (!pRef)
        return FALSE;
    CGObjPC* pPC = static_cast<CGObjPC*>(this);
    return g_pRegionManager->Slot28(&GetPlace(), &pPC->m_Place2284,
                                    (SNavCallBack*)((const RefTeleportLinkedEvent*)pRef)->dwDC) ?
                                        TRUE : FALSE;
}

// sub_4F1130 (player in edi, result pushed; sub_58D480): 0x3047 unless the weapon's reference
// (+0x320) allows the siege authority of the player in his guild (+0x1CBC).
void CGObjPC::CheckSiegeWeaponAuthority(WORD* pwResult)
{
    CGItem* pWeapon = m_Inventory.GetItem(6);
    if (pWeapon)
    {
        const BYTE* pRef = (const BYTE*)pWeapon->m_pRecord->m_pRefObj;
        CGuildCommon* pGuild = (CGuildCommon*)m_pGuildMember;
        if (pRef && pGuild)
        {
            GuildMember* pMember = pGuild->FindMember((DWORD)GetID64());
            if (pMember &&
                (pMember->GetSiegeAuthority() & (BYTE)((const RefObjItem*)pRef)->Params[4].Param))
                return;
        }
    }
    *pwResult = 0x3047;
}

// 190 (0x4F1190): nothing in a world the player may return to (sub_5F85A0); without a delay the
// player leaves the world (slot 183), otherwise he goes back after 1 .. 10 (sub_4E0B50, 6).
BOOL CGObjPC::BanToDefaultWorld(DWORD dwArg1)
{
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    GOBJ_POSITION pos;
    if (pMgr->CanReturnTo(*(const WORD*)GetWorldID(&pos)) == 1)
        return TRUE;
    DWORD dwDelay = dwArg1;
    if (!dwDelay)
        return LeaveWorldReq();
    if (dwDelay < 1)
        dwDelay = 1;
    else if (dwDelay >= 10)
        dwDelay = 10;
    SetTeleportState(0, 2, 3, (float)dwDelay, 6);
    // The original returns what sub_4E0B50 leaves in eax.
    return FALSE;
}

// 392 (0x4F1230): the COS manager checks the step (sub_4FD1D0); when it refuses, 0x30E7 with
// its error and the player stops at his angle. 1 when the step is allowed.
int CGObjPC::vf392(DWORD_PTR dwArg1)
{
    BYTE byError = 0;
    if (m_COSManager.CanMoveBy((const Vector3*)dwArg1, &byError))
        return 1;
    CMsg* pMsg = AllocMsgForPeer(0x30E7);
    pMsg->WriteBytes(&byError, 1);
    SendMsgToPeer(pMsg);
    StopMove(GetMoveAngle(), 1);
    return 0;
}

// 196 (0x4F12B0): a player enters the script mode: event 26 of kind 1 (the player, the time)
// unless it is blocked, body mode 2 for the time, 0x3CA2 (the text, the time). 1; 0 for another
// object.
int CGObjPC::EnterScriptMode(DWORD_PTR dwArg1, DWORD dwArg2)
{
    if (!IsPC())
        return 0;
    if (!m_EventHandlers.IsEventBlocked(1, 26))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        arg.WriteDWORD(dwArg2);
        m_EventHandlers.Fire(1, 26, &arg);
    }
    SetBodyMode(2, 0, (float)dwArg2, 0);
    CMsg* pMsg = AllocMsgForPeer(0x3CA2);
    *pMsg << (const char*)dwArg1;
    pMsg->WriteBytes(&dwArg2, 4);
    SendMsgToPeer(pMsg);
    return 1;
}

// sub_4F14C0 (player in eax; CUsedItemLimit::vf07): sub_4DD620 on the service set of the timed
// job manager (+0x1DFC).
CTimedJob* CGObjPC::FindKind10Service()
{
    return m_TimedJobMgr.FindThpCharParamJob();
}

// sub_4F14D0 (player in eax; CGObjPC::vf394): the second DWORDs of the map +0x2030 add up to 1.
BOOL CGObjPC::IsMap2030Total1()
{
    int nTotal = 0;
    for (std::map<DWORD, PC_MAP2030_VALUE>::iterator it = m_map2030.begin();
         it != m_map2030.end(); ++it)
    {
        nTotal += it->second.dw04;
    }
    return nTotal == 1;
}

// sub_4F1550 (player in eax; CGObjPC::vf365): the rental items of the avatar inventory.
void CGObjPC::CheckAvatarRentalItems()
{
    m_AvatarInventory.CheckRentalItemValidity();
}

// sub_4F1560 (player in esi; CGObjPC::vf367): 0x34BE with the packed local time.
void CGObjPC::SendLocalTime()
{
    DWORD dwTime = 0;
    PackedDateTime_GetLocal(&dwTime);
    CMsg* pMsg = AllocMsgForPeer(0x34BE);
    pMsg->WriteBytes(&dwTime, 4);
    SendMsgToPeer(pMsg);
}

// 199 (0x4F15B0): the empty slots of the inventory from nFirst to nEnd (-1: the used size);
// 0x1807 when there is none, 0x1843 for another kind.
int CGObjPC::CountEmptyInventory(DWORD dwArg1, DWORD_PTR dwArg2, DWORD dwArg3, DWORD dwArg4)
{
    WORD* pwResult = (WORD*)dwArg2;
    CGStorage* pStorage = NULL;
    int nFirst = 0;
    int nEnd = 0;
    *pwResult = 1;
    switch (dwArg1)
    {
    case PC_ITEM_KIND_INVENTORY:
        nEnd = (int)dwArg4;
        nFirst = (int)dwArg3;
        pStorage = &m_Inventory;
        if (nEnd == -1)
            nEnd = pStorage->m_nSize;
        if (!this || !pStorage)
            BSAssertFail();
        break;
    case PC_ITEM_KIND_COS:
        BSAssertFail();
        *pwResult = 0x1843;
        BSAssertFail();
        return 0;
    case PC_ITEM_KIND_CHEST:
        BSAssertFail();
        // fall through
    default:
        *pwResult = 0x1843;
        return 0;
    }
    int nEmpty = pStorage->CountEmptySlot(nFirst, nEnd);
    if (!nEmpty)
        *pwResult = 0x1807;
    return nEmpty;
}

// 201 (0x4F1640): 0x74DB (the name, the job state, the value) to the shard manager; then
// sub_4E3FB0 (16) with the value. 1.
int CGObjPC::PostTempleReputationSetReq(std::string strArg1, DWORD dwArg2)
{
    CMsg* pMsg = PC_AllocNetMsg();
    *pMsg->m_pOpcode = 0x74DB;
    BYTE byJobState = GetJobState();
    *pMsg << strArg1.c_str();
    pMsg->WriteBytes(&byJobState, 1);
    pMsg->WriteBytes(&dwArg2, 4);
    CMainProcess::SendToShardManager(pMsg);
    SendStatUpdate(16, dwArg2);
    return 1;
}

// 202 (0x4F1740): 0x7CDC (the JID, the name) to the shard manager. 1.
int CGObjPC::PostTempleReputationCheckReq(std::string strArg1)
{
    CMsg* pMsg = PC_AllocNetMsg();
    *pMsg->m_pOpcode = 0x7CDC;
    DWORD dwJID = GetJID();
    pMsg->WriteBytes(&dwJID, 4);
    *pMsg << strArg1;
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_4F0750 (request in eax, player in ecx; the 0xAA00 handler): the remaining silk of one of
// the three cash types (0 .. 2) after an update for one of six reasons (0 .. 5): 0x3154 (the
// reason, the type, the offset) to the player, then the three amounts (0x3153). An unknown type
// or reason is asserted and logged.
void CGObjPC::OnShardMsgAA00(CMsg* pMsg)
{
    DWORD dwRemain;
    DWORD dwOffset;
    BYTE byType;
    BYTE byReason;
    *pMsg >> dwRemain;
    *pMsg >> dwOffset;
    *pMsg >> byType;
    *pMsg >> byReason;
    if (byType > 2)
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "Silk is updated by unknown cashtype!! [type: %d, offset: %d, remain: %d]",
                  byType, dwOffset, dwRemain);
        return;
    }
    if (byReason > 5)
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "Silk is updated by unknown reason!! [reason: %d, type: %d, offset: %d, "
                  "remain: %d]",
                  byReason, byType, dwOffset, dwRemain);
        return;
    }
    CMsg* pNotice = AllocMsgForPeer(0x3154);
    pNotice->WriteBytes(&byReason, 1);
    pNotice->WriteBytes(&byType, 1);
    pNotice->WriteBytes(&dwOffset, 4);
    SendMsgToPeer(pNotice);
    m_adw2188[byType] = dwRemain;
    SetSilk((int)m_adw2188[0], (int)m_adw2188[1], (int)m_adw2188[2],
                   1);
}

// sub_4F0940 (the amounts in eax / edx / ecx, player in esi, flag pushed; sub_4E73D0, sub_4E9AE0,
// sub_4F0750, sub_618930): the three silk amounts (negative ones as 0); with the flag 1 0x3153
// to the player.
void CGObjPC::SetSilk(int nSilk0, int nSilk1, int nSilk2, int nSend)
{
    if (nSilk0 < 0)
        nSilk0 = 0;
    if (nSilk1 < 0)
        nSilk1 = 0;
    if (nSilk2 < 0)
        nSilk2 = 0;
    m_adw2188[0] = (DWORD)nSilk0;
    m_adw2188[1] = (DWORD)nSilk1;
    m_adw2188[2] = (DWORD)nSilk2;
    if (nSend != 1)
        return;
    CMsg* pMsg = AllocMsgForPeer(0x3153);
    pMsg->WriteBytes(&m_adw2188[0], 4);
    pMsg->WriteBytes(&m_adw2188[1], 4);
    pMsg->WriteBytes(&m_adw2188[2], 4);
    SendMsgToPeer(pMsg);
}

// 200 (0x4F1800): the buff of the skill (asserted to exist) starts again: a running one ends
// first. The second argument is not used.
BOOL CGObjPC::EngageBuffSkill(DWORD_PTR dwArg1, DWORD_PTR /*dwArg2*/)
{
    const RefSkill* pSkill = PC_FindSkill((const char*)dwArg1);
    if (!pSkill)
    {
        BSAssertFail();
        return FALSE;
    }
    Skill::sSkillActor* pBuff = m_SkillBlock.FindBuff(pSkill->GetID(), 0);
    if (pBuff)
        pBuff->End(0);
    return m_SkillBlock.UseSkill(pSkill, 0, 0);
}

// 204 (0x4F1920): the buff of the skill runs (0, asserted, without the skill).
int CGObjPC::IsActiveBuff(DWORD_PTR dwArg1)
{
    const RefSkill* pSkill = PC_FindSkill((const char*)dwArg1);
    if (!pSkill)
    {
        BSAssertFail();
        return 0;
    }
    return m_SkillBlock.FindBuff(pSkill->GetID(), 0) != NULL;
}

std::vector<GOBJPC_TOKEN>* CGObjPC::GetTokens(int nKind, int bRefresh)
{
    const char* pszName = TokenKind_GetItemName(nKind);
    GObjPCTokenMap& mapToken = m_mapToken;

    if (bRefresh == 1)
    {
        std::vector<GOBJPC_TOKEN> vecToken;
        int nSize = m_Inventory.m_nSize;
        for (int nSlot = INVENTORY_FIRST_BAG_SLOT; nSlot < nSize; ++nSlot)
        {
            CGItem* pItem = GetInventoryItem(nSlot);
            if (!pItem)
                continue;
            WORD wTypeID;
            if (!TypeID_IsToken(*pItem->GetTID(&wTypeID)))
                continue;
            const char* pszCodeName = pItem->GetCodeName();
            int nNameLen = lstrlenA(pszName);
            if (CompareStringA(LOCALE_USER_DEFAULT, 0, pszCodeName, lstrlenA(pszCodeName), pszName,
                               nNameLen) != CSTR_EQUAL)
                continue;
            GOBJPC_TOKEN token;
            token.nSlot = nSlot;
            token.pItem = pItem;
            token.nCount = pItem->GetStockCount();
            vecToken.push_back(token);
        }

        // BUG(GS-732): an empty search keeps the stacks of the last search.
        GObjPCTokenMap::iterator it = mapToken.find((DWORD)nKind);
        if (it == mapToken.end())
        {
            if (!vecToken.empty())
                mapToken.insert(std::make_pair((DWORD)nKind, vecToken));
        }
        else if (!vecToken.empty())
        {
            mapToken.erase(it);
            mapToken.insert(std::make_pair((DWORD)nKind, vecToken));
        }
    }

    GObjPCTokenMap::iterator it = mapToken.find((DWORD)nKind);
    if (it == mapToken.end())
        return NULL;
    return &it->second;
}

void CGObjPC::ReleaseTokens()
{
    GObjPCTokenMap& mapToken = m_mapToken;
    for (GObjPCTokenMap::iterator it = mapToken.begin(); it != mapToken.end(); ++it)
    {
        // A copy of the stacks is emptied; the entry itself is left as it is.
        std::vector<GOBJPC_TOKEN> vecToken;
        vecToken = it->second;
        vecToken.erase(vecToken.begin(), vecToken.end());
    }
    mapToken.clear();
}

void CGObjPC::PayWithTokens(STORAGE_UPDATE* pUpdate, int nKind)
{
    std::vector<GOBJPC_TOKEN>* pTokens = GetTokens(nKind, 0);
    if (!pTokens)                               // no stacks of the kind: nothing to pay with
        return;
    __int64 nRemain = pUpdate->m_List.anValue[nKind];
    size_t nCount = pTokens->size();
    for (size_t i = 0; i < nCount; ++i)
    {
        STORAGE_UPDATE update;
        update.m_pPC = this;
        update.m_pPC2 = this;
        update.m_byOperation = TOKEN_UPDATE_OPERATION;
        update.m_bySrcSlot = (BYTE)pTokens->at(i).nSlot;
        update.m_adwParam[1] = pTokens->at(i).pItem->GetRefObjID();
        update.m_adwParam[2] = (WORD)nKind | ((DWORD)(WORD)pTokens->at(i).nCount << 16);
        update.m_adwParam[3] = 2;
        update.m_nItemSerial = pTokens->at(i).pItem->GetSerial();
        update.m_by08 = 8;

        GOBJPC_TOKEN& token = pTokens->at(i);
        if (nRemain < (__int64)(DWORD)token.nCount)
        {
            token.nCount -= (DWORD)nRemain;
            update.m_wCount = (WORD)token.nCount;
            pTokens->at(i).pItem->AddStockCount(-(int)(DWORD)nRemain);
            pTokens->at(i).pItem->ClearDirty(2);
            nRemain = 0;
        }
        else
        {
            nRemain -= (DWORD)token.nCount;
            token.nCount = 0;
            update.m_wCount = 0;
            pTokens->at(i).pItem = NULL;
            m_Inventory.RemoveItem(pTokens->at(i).nSlot);
        }
        pUpdate->m_vecSub.push_back(update);
        if (nRemain == 0)
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// AlchemyMeritOp

float AlchemyMeritOp::GetMerit(int nCategory, BYTE byValue)
{
    if (!g_pGameReferenceData)
        BSAssertFail();
    return ((CReferenceData*)g_pGameReferenceData)->GetAlchemyMerit(nCategory, m_dwGroup,
                                                                    byValue);
}

float AlchemyMeritOp::GetItemMerit(CGItem* pItem)
{
    int nCategory = GetCategory(pItem);
    if (nCategory == 4)
        return 0.0f;
    BYTE byValue = (BYTE)GetValue(pItem);
    if (!g_pGameReferenceData)
        BSAssertFail();
    return ((CReferenceData*)g_pGameReferenceData)->GetAlchemyMerit(nCategory, m_dwGroup,
                                                                    byValue);
}

int AlchemyMeritOp::GetCategory(CGItem* pItem)
{
    if (pItem->IsWeapon())
        return 0;
    if (pItem->IsArmor())
        return 1;
    if (pItem->IsAccessory())
        return 2;
    if (pItem->IsShield())
        return 3;
    BSAssertFail();
    return 4;
}

__int64 RarityGroupOp::GetValue(CGItem* pItem)
{
    RefObjItem* pRef = ItemRef(pItem);
    if (!pRef)
        return 0;
    return pRef->Rarity;
}

__int64 OptLvGroupOp::GetValue(CGItem* pItem)
{
    return pItem->GetOptLevel(1, 0);
}

__int64 ATTRGroupOp::GetValue(CGItem* pItem)
{
    return pItem->GetRecord()->Variance;
}

__int64 ClassGroupOp::GetValue(CGItem* pItem)
{
    RefObjItem* pRef = ItemRef(pItem);
    if (!pRef)
        return 0;
    BYTE byClass = pRef->ItemClass;
    return (BYTE)(byClass - (BYTE)(((byClass + 2) / 3 - 1) * 3));
}

// ---------------------------------------------------------------------------------------------
// The operations of a player

BOOL CGObjPC::CreateAlchemyMeritOps()
{
    for (int i = 0; i < ALCHEMY_GROUP_COUNT; ++i)
    {
        AlchemyMeritOp* pOp;
        switch (i)
        {
        case ALCHEMY_GROUP_RARITY:
            pOp = new RarityGroupOp;
            break;
        case ALCHEMY_GROUP_OPTLV:
            pOp = new OptLvGroupOp;
            break;
        case ALCHEMY_GROUP_ATTR:
            pOp = new ATTRGroupOp;
            break;
        case ALCHEMY_GROUP_3:
        case ALCHEMY_GROUP_MAGPARAM:
        case ALCHEMY_GROUP_RESULT:
            pOp = new AlchemyMeritOp(i);
            break;
        case ALCHEMY_GROUP_CLASS:
            pOp = new ClassGroupOp;
            break;
        default:
            BSAssertFail();
            return 0;
        }
        m_vecAlchemyMeritOp.push_back(pOp);
    }
    return 1;
}

void CGObjPC::DeleteAlchemyMeritOps()
{
    std::vector<AlchemyMeritOp*>& vecOp = m_vecAlchemyMeritOp;
    size_t nCount = vecOp.size();
    for (size_t i = 0; i < nCount; ++i)
    {
        if (vecOp.at(i))
        {
            delete vecOp.at(i);
            vecOp.at(i) = NULL;
        }
    }
    vecOp.erase(vecOp.begin(), vecOp.end());
}

float CGObjPC::CalcAlchemyMerit(CGItem* pItem)
{
    if (!pItem->CanTrade())
        return 0.0f;

    std::vector<AlchemyMeritOp*>& vecOp = m_vecAlchemyMeritOp;
    int nCategory = vecOp.at(ALCHEMY_GROUP_RESULT)->GetCategory(pItem);
    if (nCategory >= 4)
        return 0.0f;

    std::vector<float> vecMerit;
    vecMerit.resize(ALCHEMY_GROUP_COUNT, 0.0f);
    for (int i = 0; i < ALCHEMY_GROUP_COUNT; ++i)
    {
        if (i != ALCHEMY_GROUP_RESULT && i != ALCHEMY_GROUP_ATTR)
            vecMerit.at(i) = vecOp.at(i)->GetItemMerit(pItem);
    }

    // The attributes: each 5-bit value of the variance (as a part of 31) weighs the attribute
    // merit in percent by the merit of group 3.
    float fWeight3 = vecMerit.at(ALCHEMY_GROUP_3);
    __int64 nVariance = vecOp.at(ALCHEMY_GROUP_ATTR)->GetValue(pItem);
    int nAttr = 0;
    for (int nShift = 0; nShift < ATTR_VALUE_END; nShift += ATTR_VALUE_BITS)
    {
        int nValue = (BYTE)(nVariance >> nShift) & 0x1F;
        float fRatio = (float)(nValue / ATTR_VALUE_MAX);
        if (fRatio != 0.0)
        {
            float fAttrMerit = vecOp.at(ALCHEMY_GROUP_ATTR)->GetMerit(nCategory, (BYTE)nAttr);
            vecMerit.at(ALCHEMY_GROUP_ATTR) =
                (float)(fRatio / 100.0 * fAttrMerit * fWeight3 + vecMerit.at(ALCHEMY_GROUP_ATTR));
        }
        ++nAttr;
    }

    // The magic parameters: the value of each in units of its maximum, times Param10 of the
    // option, weighed by the merit of group 4.
    float fMagParam = 0.0f;
    float fWeight4 = vecMerit.at(ALCHEMY_GROUP_MAGPARAM);
    BYTE byNum = pItem->GetRecord()->MagParamNum;
    if (byNum > ITEM_MAX_MAGPARAM)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
        BSAssertFail();
    }
    for (int i = 0; i < byNum; ++i)
    {
        WORD wID;
        WORD wHigh;
        DWORD dwValue;
        mfunc_desc* pDesc = pItem->GetMagParamAt(i, &wID, &wHigh, &dwValue);
        if (!pDesc)
            continue;
        if (!g_pGameReferenceData)
            BSAssertFail();
        // A code without option in the reference data counts as Param10 0.
        const RefMagicOptGroupByName* pOpt =
            g_pGameReferenceData->m_MagicOpt.FindMagicOptById(pDesc->m_dwCode);
        DWORD dwParam10 = pOpt ? pOpt->dwParam10 : 0;
        DWORD dwMax = pDesc->GetMax();
        if (dwValue && dwMax && dwParam10)
        {
            DWORD dwUnits = dwParam10 * (dwValue / dwMax);
            fMagParam = (float)((double)dwUnits * fWeight4 + fMagParam);
        }
    }

    vecMerit.at(ALCHEMY_GROUP_RESULT) = vecMerit.at(1) + fMagParam + vecMerit.at(2) +
                                        vecMerit.at(6) * vecMerit.at(0);
    if (vecMerit.at(ALCHEMY_GROUP_RESULT) >= 255.0)
        BSAssertFail();
    return vecOp.at(ALCHEMY_GROUP_RESULT)->GetMerit(
        nCategory, (BYTE)(int)vecMerit.at(ALCHEMY_GROUP_RESULT));
}

// ---------------------------------------------------------------------------------------------
// The collection book of the player (PC_BLOCK_22C0, +0x22C0)

// sub_4F2A80
BOOL CGObjPC::RegisterCollectionBookItem(const char* pszCodeName)
{
    CGObjChar* pPC = this;
    return static_cast<CGObjPC*>(pPC)->m_Block22C0.RegisterItem(pszCodeName);
}

// CGObjPC::vf207 (0x4F2AB0)
int CGObjPC::IsAccomplishedCollectionBook_Theme(DWORD dwArg1)
{
    return m_Block22C0.IsThemeAccomplished(dwArg1);
}

// CGObjPC::vf208 (0x4F2A90): the theme by its code name.
int CGObjPC::IsAccomplishedCollectionBook_Theme2(DWORD_PTR dwArg1)
{
    return m_Block22C0.IsThemeAccomplishedByName((const char*)dwArg1);
}

// CGObjPC::vf209 (0x4F2AF0): the theme ID, then the slot.
int CGObjPC::IsRegisteredCollectionBook_Item(DWORD dwArg1, DWORD dwArg2)
{
    return m_Block22C0.IsItemRegistered(dwArg2, dwArg1);
}

// CGObjPC::vf210 (0x4F2AD0): the item by its code name.
int CGObjPC::IsRegisteredCollectionBook_Item2(DWORD_PTR dwArg1)
{
    return m_Block22C0.IsItemRegisteredByName((const char*)dwArg1);
}

// ---------------------------------------------------------------------------------------------
// Helpers

// sub_4F2B10: the time of the first open market ticket in whole days.
int CGObjPC::GetOpenMarketTicketDays()
{
    CTimedJob* pEntry = m_TimedJobMgr.FindByCategory(TIMED_JOB_OPEN_MARKET_TICKET);
    if (!pEntry)
        return 0;
    return pEntry->GetRecord()->GetData2() / SECONDS_PER_DAY;
}

void CGObjPC::OnTeleportRequest(CMsg* pMsg)
{
    DWORD dwTargetID;
    BYTE byKind = 0;
    *pMsg >> dwTargetID;
    *pMsg >> byKind;

    CGObjChar* pNPC = CGame::FindObjectByID(dwTargetID);
    if (!pNPC)
        return;

    DWORD dwFilter = pNPC->IsNPCNPC() ? TELEPORT_FILTER_NPCNPC : TELEPORT_FILTER_OTHER;
    if (GetTeleportState())
    {
        SendTeleportError(this, pMsg, TELEPORT_ERROR_TELEPORTING);
        return;
    }
    WORD wResult = FindTarget(dwTargetID, &pNPC, dwFilter);
    if (wResult != 1)
    {
        SendTeleportError(this, pMsg, wResult);
        return;
    }
    if (!pNPC->HasAnyInteraction_8_28_9_30())
    {
        SendTeleportError(this, pMsg, TELEPORT_ERROR_FAILED);
        return;
    }

    switch (byKind)
    {
    case TELEPORT_KIND_TOWN:
        if (IHaveCart() == 1)
        {
            SendTeleportError(this, pMsg, TELEPORT_ERROR_HAS_CART);
            return;
        }
        ReturnToTown(0);
        SendTeleportDone(this, byKind, dwTargetID);
        return;

    case TELEPORT_KIND_LINK:
        {
            if (QB_IsBlocked(QB_BLOCK_TELEPORT) && pNPC->IsStruct())
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_BLOCKED);
                return;
            }
            if (IHaveCart())
            {
                // BUG(GS-733): without the cart object the distance of an unset vector is used.
                Vector3 vOffset;
                CGObjCOS* pCart = m_COSManager.GetCart();
                if (pCart)
                    RegionID::GetOffsetChecked(&vOffset, Obj_Pos(pCart), Obj_Pos(this),
                                            Obj_Region(this), Obj_Region(pCart));
                if (vOffset.Length() > TELEPORT_MAX_CART_DISTANCE)
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_CART_TOO_FAR);
                    return;
                }
            }

            DWORD dwLinkID;
            *pMsg >> dwLinkID;
            RefTeleLink* pLink = pNPC->FindTeleportLink(dwLinkID);
            if (!pLink || !pLink->pTargetTeleport)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            if (!Util_StrCmpNoCase(TeleLink_GetTargetName(pLink), "GATE_TD"))
            {
                if (QB_IsBlocked(QB_BLOCK_TELEPORT))
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_BLOCKED);
                    return;
                }
                BYTE byJob = m_Trijob.GetJobType();
                if (byJob == 3 || byJob == 1)
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_TRIJOB);
                    return;
                }
            }
            wResult = CheckTeleportLink(pLink);
            if (wResult != 1)
            {
                SendTeleportError(this, pMsg, wResult);
                return;
            }

            // The fee: none up to level 20, plus the fortress tax of the teleport.
            DWORD dwFee = pLink->Fee;
            if (GetMaxLevel() <= TELEPORT_FREE_LEVEL)
                dwFee = 0;
            if (GetMaxLevel() <= TELEPORT_FREE_LEVEL2)
                dwFee = 0;
            if (pNPC->HasFortressID())
            {
                DWORD dwGuildID = GetGuildID();
                dwFee += (DWORD)pNPC->GetFortressTax(dwGuildID, dwFee);
            }
            if (((CInstancePC*)m_pRecord)->RemainGold < (__int64)dwFee)
            {
                pMsg->SkipRemaining();
                SendTeleportError(this, pMsg, TELEPORT_ERROR_NO_GOLD);
                return;
            }

            if (!pLink->pTargetTeleport)
                BSAssertFail();
            Vector3 vPos = { 0.0f, 0.0f, 0.0f };
            WORD wWorldID = 0;
            WORD wRegionID = 0;
            DWORD dwWorld = 0;
            DWORD dwRegion = 0;
            CGObjPC::GetTeleportPoint(pLink->pTargetTeleport, (WORD*)&dwRegion, &vPos,
                                    (WORD*)&dwWorld);
            wWorldID = (WORD)dwWorld;
            wRegionID = (WORD)dwRegion;
            DWORD dwKey = MAKELONG(wWorldID, 1);

            if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(LOWORD(dwKey)))
            {
                DWORD dwFortressID =
                    GetSingleton_CGameWorldMgr()->OnLoginInSiegeWorld(LOWORD(dwKey));
                RefTeleportRow* pTeleport = (RefTeleportRow*)DwordPtrMap_Find(
                    (DwordPtrMap*)&GetSingleton_CGameReferenceData()->m_mapTeleport, dwLinkID);
                if (!pTeleport || !pTeleport->pAssocRefObj)
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                    return;
                }
                WORD wTypeID = pTeleport->pAssocRefObj->TypeID;
                if (TypeID_Is4_1_1_1(&wTypeID))
                {
                    if (!GetSingleton_CSiegeFortressMgr()->CanPassGate(dwFortressID, this,
                                                      &wResult))
                    {
                        SendTeleportError(this, pMsg, wResult);
                        return;
                    }
                }
                else if (!GetSingleton_CSiegeFortressMgr()->Sub6353F0(
                                                     dwFortressID, GetGuildID()) &&
                         !GetSingleton_CSiegeFortressMgr()->Sub635440(
                                                     dwFortressID, GetGuildID()))
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_FORTRESS);
                    return;
                }
            }
            else
            {
                // GetPosInfo writes a whole GOBJ_ENTRY_POINT (the original passes [esp+0xA8],
                // 0x4F30A4); only its region is compared (0x4F30CE).
                GOBJ_ENTRY_POINT npcPos;
                pNPC->GetPosInfo(&npcPos);
                GOBJ_POSITION pos;
                if (((GetWorldID(&pos)->wGameWorldID == 1 && LOWORD(dwKey) == 1) ||
                     npcPos.wRegionID == 0x8002) &&
                    m_pLifeState[0x0C] == 2 && pNPC->IsStruct())
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_STRUCT_IN_WORLD);
                    return;
                }
            }

            CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
            if (!pWorld)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            DWORD dwInstance = 0;
            DWORD dwEntry = pWorld->CheckEnter(this, 0);
            if ((WORD)dwEntry == 1)
            {
                switch (pWorld->GetEntryKind(this, &dwInstance))
                {
                case 1:
                    dwKey = MAKELONG(*(const WORD*)pWorld->GetRef(), (WORD)dwInstance);
                    break;
                case 3:
                    dwEntry = pWorld->CreateEntry(this, &dwInstance);
                    if ((WORD)dwEntry == 15)
                    {
                        LogPrintf(0x2000000, "CREATE GAMEWORLD SUCCESSED!!!");
                        return;
                    }
                    if ((WORD)dwEntry == 1)
                        dwKey = GameWorld_MakeKey(*(const WORD*)pWorld->GetRef(),
                                                  (WORD)dwInstance);
                    break;
                case 30:
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_WORLD_REFUSED);
                    return;
                default:
                    BSAssertFail();
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                    return;
                }
            }
            if ((WORD)dwEntry != 1)
            {
                GetSingleton_CGameWorldMgr()->ToErrorCode(&wResult, &dwEntry);
                SendTeleportError(this, pMsg, wResult);
                return;
            }

            // The job gates of the temple need the job suit.
            if (!Util_StrCmpNoCase(TeleLink_GetTargetName(pLink),
                                   "GATE_TEMPLE_MERCHANT_HUNTER_GATE"))
            {
                CGItem* pSuit = m_Inventory.GetItem(INVENTORY_SLOT_JOB_SUIT);
                if (!pSuit || (pSuit->IsJobSuitType3() != 1 && pSuit->IsTraderSuit() != 1))
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_NOT_ALLOWED);
                    return;
                }
            }
            else if (!Util_StrCmpNoCase(TeleLink_GetTargetName(pLink), "GATE_TEMPLE_THIEF_GATE"))
            {
                CGItem* pSuit = m_Inventory.GetItem(INVENTORY_SLOT_JOB_SUIT);
                if (!pSuit || !pSuit->IsJobSuitType2())
                {
                    SendTeleportError(this, pMsg, TELEPORT_ERROR_NOT_ALLOWED);
                    return;
                }
            }

            CGameWorldLayer* pInstance = pWorld->GetLayer(HIWORD(dwKey));
            if (!pInstance)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            if (pInstance->m_dw6C == 1)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_NOT_ALLOWED);
                return;
            }
            if (MoveTo(&dwKey, wRegionID, vPos.x, vPos.y, vPos.z, MOVE_MODE_TELEPORT) != 1)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_FAILED);
                return;
            }

            // The fee (not for GATE_TD): the part above the link's fee goes to the fortress.
            if (Util_StrCmpNoCase(TeleLink_GetTargetName(pLink), "GATE_TD"))
            {
                if (pNPC->HasFortressID() && pLink->Fee < dwFee)
                    pNPC->AddFortressTax((__int64)(dwFee - pLink->Fee));
                OffsetGold(-(__int64)dwFee, 7, 1, 0);
            }
            SendTeleportDone(this, byKind, dwTargetID);
            return;
        }

    case TELEPORT_KIND_SPAWN:
        {
            if (HasAvailableInteraction(0x1C) == 1)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_FAILED);
                return;
            }
            if (QB_IsBlocked(QB_BLOCK_TELEPORT))
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_BLOCKED);
                return;
            }
            if (IHaveCart() == 1)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_HAS_CART);
                return;
            }
            const GOBJ_SPAWN_INFO* pSpawnInfo = &pNPC->m_SpawnInfo;
            if (!pSpawnInfo->Check(this))
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_NOT_ALLOWED);
                return;
            }
            BYTE byPoint = 0;
            *pMsg >> byPoint;
            DWORD dwKey = MAKELONG(1, 1);
            DWORD dwRegion = 0;
            Vector3 vPos;
            if (!pSpawnInfo->GetTarget(byPoint, this, (WORD*)&dwKey, (WORD*)&dwRegion, &vPos))
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }

            const RefObjCommon* pRefObj = (const RefObjCommon*)(const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(pNPC->GetRefObjID());
            CGameWorld* pWorld =
                GetSingleton_CGameWorldMgr()->FindWorld(LOWORD(dwKey));
            if (!pWorld)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            DWORD dwEntry = pWorld->CheckEnter(this, HIWORD(dwKey));
            if ((WORD)dwEntry != 1)
            {
                GetSingleton_CGameWorldMgr()->ToErrorCode(&wResult, &dwEntry);
                SendTeleportError(this, pMsg, wResult);
                return;
            }

            // The instance world of the first link with RunTimeTeleportMethod 1.
            if (pRefObj && pRefObj->pTeleport)
            {
                int nLinks = pRefObj->pTeleport->GetLinkCount();
                RefTeleLink* pLink = NULL;
                for (int i = 0; i < nLinks; ++i)
                {
                    pLink = pRefObj->pTeleport->GetLink(i);
                    if (pLink && pLink->pTargetTeleport && pLink->RunTimeTeleportMethod == 1)
                        break;
                }
                if (nLinks > 0 && pLink)
                {
                    // BUG(GS-736): without a matching link the last link is checked.
                    wResult = CheckTeleportLink(pLink);
                    if (wResult != 1)
                    {
                        SendTeleportError(this, pMsg, wResult);
                        return;
                    }
                    if (pLink->RunTimeTeleportMethod == 1)
                    {
                        WORD wWorldID = LOWORD(dwKey);
                        const BYTE* pWorldRef = GetSingleton_CGameReferenceData()->FindWorldRef(wWorldID);
                        if (!pWorldRef)
                        {
                            BSAssertFail();
                            return;
                        }
                        GAMEWORLD_CREATE_REQUEST request;
                        request.wWorldID = wWorldID;
                        request.wLayer = 1;
                        request.Param.m_dw0 = GetJID();
                        request.Param.m_b4 = ((const RefGameWorld*)pWorldRef)->WorldEntryType;
                        request.Param.m_dw8 = 0;
                        request.Param.m_b12 = ((const RefGameWorld*)pWorldRef)->WorldEntranceType;
                        request.Param.m_b13 = ((const RefGameWorld*)pWorldRef)->WorldLeaveType;
                        request.Param.m_dwDuration =
                            (DWORD)((const RefGameWorld*)pWorldRef)->WorldDurationTime;
                        request.Param.m_dwEmptyRemainTime =
                            (DWORD)((const RefGameWorld*)pWorldRef)->WorldEmptyRemainTime;
                        request.Param.m_b24 = 0;
                        CParty* pParty = m_pParty;
                        if (pParty && ((const RefGameWorld*)pWorldRef)->WorldEntryType == 6)
                        {
                            PartyMemberList& lstMember = pParty->m_listMember;
                            for (PartyMemberList::iterator it = lstMember.begin();
                                 it != lstMember.end(); ++it)
                            {
                                if (*it)
                                    request.Param.m_vecParam.push_back((*it)->m_Info.m_dwID);
                            }
                        }
                        else
                        {
                            request.Param.m_vecParam.push_back(GetJID());
                        }
                        // BUG(GS-734): a refused instance world is answered with the error 1.
                        if (GetSingleton_CGameWorldMgr()->CreateInstanceWorld(
                                this, (const DWORD*)&request, &request.Param) != 1)
                            SendTeleportError(this, pMsg, wResult);
                        return;
                    }
                }
            }

            if (!MoveTo(&dwKey, (WORD)dwRegion, vPos.x, vPos.y, vPos.z,
                             MOVE_MODE_TELEPORT))
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_FAILED);
                return;
            }
            SendTeleportDone(this, byKind, dwTargetID);
            return;
        }

    case TELEPORT_KIND_RETURN:
        {
            if (HasAvailableInteraction(0x1E) == 1)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_FAILED);
                return;
            }
            if (QB_IsBlocked(QB_BLOCK_TELEPORT))
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_BLOCKED);
                return;
            }
            if (IHaveCart() == 1)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_HAS_CART);
                return;
            }
            if (GetMaxLevel() > TELEPORT_FREE_LEVEL)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_LEVEL);
                return;
            }
            BYTE byPoint = pMsg->ReadForwardOnly<BYTE>();
            if (byPoint != 2 && byPoint != 3)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            Vector3 vPos = { 0.0f, 0.0f, 0.0f };
            DWORD dwWorld = 0;
            DWORD dwRegion = 0;
            BOOL bFound = (byPoint == 2)
                ? GetReturnPointA((WORD*)&dwRegion, &vPos, (WORD*)&dwWorld)
                : GetReturnPointB((WORD*)&dwRegion, &vPos, (WORD*)&dwWorld);
            if (!bFound)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            if ((WORD)dwRegion == 0)
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_NO_RETURN_POINT);
                return;
            }
            DWORD dwKey = GameWorld_MakeKey((WORD)dwWorld, 1);
            if (!MoveTo(&dwKey, (WORD)dwRegion, vPos.x, vPos.y, vPos.z,
                             MOVE_MODE_TELEPORT))
            {
                SendTeleportError(this, pMsg, TELEPORT_ERROR_INVALID);
                return;
            }
            SendTeleportDone(this, byKind, dwTargetID);
            return;
        }

    default:
        SendTeleportError(this, pMsg, TELEPORT_ERROR_UNKNOWN_KIND);
        return;
    }
}

GAMEWORLD_CREATE_REQUEST::GAMEWORLD_CREATE_REQUEST()
{
    wWorldID = 1;
    wLayer = 1;
}

GAMEWORLD_CREATE_REQUEST::~GAMEWORLD_CREATE_REQUEST()
{
}

// sub_865D50
void CPackageItem::ReduceStockQuantity(BYTE byCount)
{
    CInstanceShopItemStockQuantity* pRecord = GetStockRecord();
    WORD wQuantity = pRecord ? pRecord->StockQuantity : 0;
    if (wQuantity <= byCount)
        SetStockQuantity(0);
    else if (pRecord)
        SetStockQuantity((short)(pRecord->StockQuantity - byCount));
    else
        SetStockQuantity((short)-byCount);
}

// sub_4DE170
BYTE CPackageItem::ClampBuyCount(short nCount) const
{
    const std::vector<RefScrapOfPackageItem*>& vec = m_pRef->m_vecAssignedScrapOfPackageItems;
    if (vec.size() == 1)
    {
        if (vec.empty())
            BSAssertFail();
        WORD wTypeID = vec.at(0)->m_pRefObjItem->TypeID;
        if (!(wTypeID & 2) && (wTypeID & 0x1C) == 0x0C && (wTypeID & 0x60) == 0x60 &&
            vec.at(0)->m_dwData == 0)
            return 1;
    }
    if (nCount < 1)
        return 1;
    if (nCount >= 5)
        return 5;
    return (BYTE)nCount;
}

// sub_937800 (__cdecl; GS194): 0x2209 {client ID, the opcode WORD}.
CMsg* CAgentMsg::AllocForClient(int nOpcode, DWORD dwClientID)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x2209);
    pMsg->WriteBytes(&dwClientID, 4);
    pMsg->WriteBytes(&nOpcode, 2);
    return pMsg;
}

// ---------------------------------------------------------------------------------------------
// Former inline wrappers (R4b3), defined here because their headers cannot see the class

// (moved from AsyncQuery_CharDataLoader.h: the class is incomplete there)
// The BYTE +0x11 of the object +0x30 of the player (1: AQ_CharDataSaver reports to the player).
BOOL CGObjPC::IsSaveReportedToPC()
{
    return *(this->m_pLifeState + 0x11) == 1;
}

// (moved from AsyncQuery_Trijob.h: the class is incomplete there)
// +0x1FB8: the CInstanceCharTrijob record, +0x1FBC: the CInstanceCharTrijobSafeTrade record.
CDBRecord* CGObjPC::GetTrijobRecord()
{
    return (CDBRecord*)this->m_Trijob.m_pTrijob;
}

// (moved from AsyncQuery_Trijob.h: the class is incomplete there)
CDBRecord* CGObjPC::GetTrijobSafeTradeRecord()
{
    return (CDBRecord*)this->m_Trijob.m_pSafeTrade;
}

// (moved from FleaMarket.h: the class is incomplete there)
// slot 139 (+0x22C): creates the item of the code name for the player; *pdwResult is written.
// CFleaMarket::OnBought passes (0, "ITEM_ETC_WARENETWORK_EVENT", 1, &dw, 5, 0, 0, 0, 0, 1, 0, 0).
void CGObjPC::CreateItemByCodeName(int nArg1, const char* pszCodeName, int nCount,
                                          DWORD* pdwResult, int nArg5, int nArg6, int nArg7,
                                          int nArg8, int nArg9, int nArg10, int nArg11, int nArg12)
{
    GObj_Cast(this)->AddItem_EXT(nArg1, pszCodeName, nCount, pdwResult, nArg5, nArg6, nArg7,
                                nArg8, nArg9, nArg10, nArg11, nArg12);
}

// (moved from GItemCOSSummoner.h: the class is incomplete there)
// +0xC0C of the player (non-zero blocks the summon).
DWORD CGObjPC::GetC0C()
{
    return m_SkillBlock.m_pShieldBuff != NULL;
}

// (moved from GameExtern.h: the class is incomplete there)
// +0x1CF0 of a player and sub_4C8B90 (__stdcall): the 10 minute job of the player.
DWORD CGObjPC::Field1CF0()
{
    return (DWORD)this->m_COSManager.m_Positioner.m_nCount;
}

// (moved from GameServerExtern.h: the class is incomplete there)
// slot 158 (+0x278)
CMsg* CGObjPC::AllocClientMsg(WORD wOpcode)
{
    return GObj_Cast(this)->AllocMsgForPeer(wOpcode);
}

// (moved from GameServerExtern.h: the class is incomplete there)
// slot 159 (+0x27C)
void CGObjPC::SendClientMsg(CMsg* pMsg)
{
    GObj_Cast(this)->SendMsgToPeer(pMsg);
}

// (moved from GameServerExtern.h: the class is incomplete there)
// slot 224 (+0x380)
DWORD CGObjPC::GetCharID()
{
    return (DWORD)GObj_Cast(this)->GetID64();
}

// (moved from GameServerExtern.h: the class is incomplete there)
// Slot 224 returns a 64-bit value (edx:eax); CGObjPC::GetCharID is its low DWORD. Callers that
// test or compare all 64 bits in the original use this one.
__int64 CGObjPC::GetCharID64()
{
    return GObj_Cast(this)->GetID64();
}

// (moved from GameWorldExtern.h: the class is incomplete there)
// slot 60 (+0xF0): the second name of the player (the map +0x2268), "" without one.
const char* CGObjPC::GetName2()
{
    return GObj_Cast(this)->GetNickName();
}

// (moved from GameWorldExtern.h: the class is incomplete there)
CCmdSrcNet* CGObjPC::GetCmdSource()
{
    return (CCmdSrcNet*)this->m_pCmdSource;
}

// (moved from GameWorldExtern.h: the class is incomplete there)
// The state block of a player (+0x30): BYTE +6, +7 (cleared by 0x706D), +0xD.
BYTE* CGObjPC::StateBlock()
{
    return this->m_pLifeState;
}

// (moved from GameWorldExtern.h: the class is incomplete there)
// +0x128 (its +0x10 block, BYTE +2 == 1) and +0x1CBC (BYTE +0x44) of a player: the checks of the
// instance entry.
BOOL CGObjPC::IsInSpecialState128()
{
    return m_pRegion && m_pRegion->m_pRef->IsBattleField == 1;
}

// (moved from GameWorldExtern.h: the class is incomplete there)
BOOL CGObjPC::IsBusy1CBC()
{
    return m_pGuildMember && (BYTE)PC_GetGuildData(m_pGuildMember)->m_mapHostile.size();
}

// (moved from GameWorldExtern.h: the class is incomplete there)
// The +0x128 block of a character: its +0x10 points to the data whose std::string +0x30 the
// 0x780B "find player" answer shows.
const std::string* CGObjPC::GetBlock128Name(BOOL* pbFound)
{
    *pbFound = m_pRegion != NULL;
    if (!m_pRegion)
        return NULL;
    return &m_pRegion->m_pRef->AreaName;
}

// (moved from InstanceItem.h: the class is incomplete there)
// The character record of a player (+0x34).
CInstancePC* CGObjPC::GetRecord()
{
    return (CInstancePC*)this->m_pRecord;
}

// (moved from InstanceItem.h: the class is incomplete there)
// slot 91 (+0x16C): the gold of the player changes (amount, reason 0x23, 1, 1).
void CGObjPC::ChangeGold(__int64 nAmount, int nReason, int n1, int n2)
{
    GObj_Cast(this)->OffsetGold(nAmount, nReason, n1, n2);
}

// (moved from OpenMarketAgent.h: the class is incomplete there)
// The open market agent of a player (+0x21DC).
COpenMarketAgent* CGObjPC::GetOpenMarketAgent()
{
    return (COpenMarketAgent*)&m_OpenMarketAgent;
}
