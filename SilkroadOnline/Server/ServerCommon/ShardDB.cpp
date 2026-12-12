#include "ServerCommon/ShardDB.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/StringCheck.h"
#include "BSLib/Util/StringUtil.h"
#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan (SetFromRentItem)
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/RefInstanceGenerator.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/RefDataMisc.h"           // sDataStream
#include "ServerCommon/RefDataObj.h"            // RefObjCommon, RefTypeID_Is
#include "ServerCommon/RefDataShop.h"           // RefPackageItem, RefScrapOfPackageItem
#include "ServerCommon/TableKeeper.h"           // CDBObjectList_DetachAndClear

static const char s_szShardDBFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\ServerCommon\\ShardDB.cpp";

// The substrings CheckSqlInjection rejects, in the order of the original list (the quote and
// double quote entries are found by the character scan first).
static const char* const s_apszSqlKeyword[] =
{
    "--", "'", "\"", "/*", "*/", "%%", ";",
    "_accountjid", "_alliedclans", "_char", "_charcos", "_charnamelist", "_charnicknamelist",
    "_charquest", "_charskill", "_charskillmastery", "_chartrijob", "_chest", "_clientconfig",
    "_deletedchar", "_friend", "_guild", "_guildmember", "_guildwar", "_invcos", "_inventory",
    "_itempool", "_itemquotation", "_items", "_latestitemserial", "_memo", "_staticavatar",
    "_exploitlog", "_timedjob", "_trijobrewards", "_user", "_ref", "tab_ref", "sysobjects",
    "xp_cmdshell", "xp_", "_gacha", "_siege",
    // BUG(SM-083): the input is lower-cased, these mixed-case entries never match.
    "_BindingOptionWithItem", "_OpenMarket", "_ShopItemStockQuantity", "_TempChest",
    "_ChestInfo", "_InventoryForMagicCube", "_RentItemInfo", "_KeepDelCharName",
    "_TradeBagInventory", "_EquipInvCos", "_SupportGoldConfig",
};


// The static object 0x89BCB0 (destroyed at exit).
static CShardDB s_ShardDB;

CShardDB::CShardDB()
    : m_nMode(0),
      m_pSession(NULL),
      m_pLogSession(NULL),
      m_dw60(0)
{

    for (unsigned int i = 0; i < sizeof(s_apszSqlKeyword) / sizeof(s_apszSqlKeyword[0]); ++i)
    {
        std::string strKeyword(s_apszSqlKeyword[i], strlen(s_apszSqlKeyword[i]));
        m_vecSqlKeywords.push_back(strKeyword);
    }
}

CShardDB::~CShardDB()
{
}

CShardDB* GetSingleton_CShardDB()
{
    if (!g_pShardDB)
        BSAssertFail();
    return g_pShardDB;
}

int CShardDB::CheckSqlInjection(const std::string& str, std::string& strFound)
{
    std::string strLower(str, 0, std::string::npos);
    String_ToLowerMbcs(str.c_str(), &strLower);

    const char* psz = strLower.c_str();
    if (!psz)
        return 1;

    while (*psz)
    {
        if (*psz >= 0)
        {
            if (*psz == '\'')
            {
                strFound.assign("quotation", 9);
                return 1;
            }
            if (*psz == '"')
            {
                strFound.assign("dbl quotation", 13);
                return 1;
            }
        }
        psz = BSCharNext(psz);
    }

    for (std::vector<std::string>::iterator it = m_vecSqlKeywords.begin();
         it != m_vecSqlKeywords.end(); ++it)
    {
        if (strLower.find(it->c_str(), 0, it->size()) != std::string::npos)
        {
            strFound.assign(*it, 0, std::string::npos);
            return 1;
        }
    }
    return 0;
}

// The mode Connect sets: the same source is built into SR_ShardManager (0x5275e0, mode 1) and
// SR_GameServer (0x731540, mode 2); the game server's objects of this file are compiled with
// SR_GAMESERVER.
#ifdef SR_GAMESERVER
#define SHARDDB_CONNECT_MODE    2
#else
#define SHARDDB_CONNECT_MODE    1
#endif

BOOL CShardDB::Connect(const char* pszConString, const char* pszLogConString)
{
    if (!CDatabase::InitEnvironment(pszConString))
        return FALSE;

    if ((!pszConString || lstrlenA(pszConString) <= 0)
        && !BSAssertDialog(299, s_szShardDBFile,
                           "lpszConString != NULL && ::lstrlen(lpszConString) > 0"))
    {
        DebugBreak();
    }
    if ((!pszLogConString || lstrlenA(pszLogConString) <= 0)
        && !BSAssertDialog(300, s_szShardDBFile,
                           "lpszLogConString != NULL && ::lstrlen(lpszLogConString) > 0"))
    {
        DebugBreak();
    }

    m_pSession = CDatabase::CreateSession(8, pszConString);
    m_pLogSession = CDatabase::CreateSession(7, pszLogConString);
    m_nMode = SHARDDB_CONNECT_MODE;
    return m_pSession && m_pLogSession;
}

void CShardDB::Disconnect()
{
    if (m_pSession)
    {
        CDatabase::DestroySession(m_pSession);
        m_pSession = NULL;
    }
    if (m_pLogSession)
    {
        CDatabase::DestroySession(m_pLogSession);
        m_pLogSession = NULL;
    }
    CDatabase::DestroyAllSessions();
}

// ---------------------------------------------------------------------------------------------
// Table registration
//
// The original has one CTableKeeper::RegisterTable_<T> per record class and calls them one after
// the other; here the calls are tables of CTableKeeper::RegisterTable<T, slot> instances in the
// original order (record class, slot, bMT, bDescribe; the comment is the original instance).
// The results are not checked, as in the original.

// CTableKeeper::RegisterTable takes the sample record by value, so the tables hold this
// two-argument call of each instance. The sample is passed explicitly: VC8 binds the default
// argument of a member template to its first instance, so with the default every caller built a
// CRefClimate (0x30 bytes) while the callee popped its own record (ret 0x40 for
// CRefRegionBindAssocServer) and returned the caller to address 0.
typedef BOOL (*PFN_REGISTER_TABLE)(CTableKeeper& keeper, BOOL bMT, BOOL bDescribe);

template <class T, unsigned int nIndex>
static BOOL ShardDB_RegisterTable(CTableKeeper& keeper, BOOL bMT, BOOL bDescribe)
{
    return keeper.RegisterTable<T, nIndex>(bMT, bDescribe, T());
}

struct SHARD_TABLE_DEF
{
    PFN_REGISTER_TABLE  pfnRegister;
    BOOL                bMT;
    BOOL                bDescribe;
};

#define SHARD_TABLE(record_class, slot, mt, describe) \
    { &ShardDB_RegisterTable<record_class, slot>, mt, describe }

// RegisterRefTables, always first.
static const SHARD_TABLE_DEF s_aRefClimate[] =
{
    SHARD_TABLE(CRefClimate,                               0x01, FALSE, TRUE),  // 0x532c60
};

// RegisterRefTables, mode 2: every _Ref table.
static const SHARD_TABLE_DEF s_aRefAll[] =
{
    SHARD_TABLE(CRefLevel,                                 0x00, FALSE, TRUE),  // 0x532e60
    SHARD_TABLE(CRefRegionBindAssocServer,                 0x02, FALSE, TRUE),  // 0x533060
    SHARD_TABLE(CRefRegion,                                0x03, FALSE, TRUE),  // 0x533240
    SHARD_TABLE(CRefSkill,                                 0x05, FALSE, TRUE),  // 0x533440
    SHARD_TABLE(CRefSkillMastery,                          0x04, FALSE, TRUE),  // 0x533620
    SHARD_TABLE(CRefObjCommon,                             0x0B, FALSE, TRUE),  // 0x533800
    SHARD_TABLE(CRefObjItem,                               0x0C, FALSE, TRUE),  // 0x533a00
    SHARD_TABLE(CRefObjChar,                               0x0D, FALSE, TRUE),  // 0x533c00
    SHARD_TABLE(CRefObjStruct,                             0x0E, FALSE, TRUE),  // 0x533e00
    SHARD_TABLE(CRefMagicOpt,                              0x07, FALSE, TRUE),  // 0x534000
    SHARD_TABLE(CRefMagicOptAssign,                        0x08, FALSE, TRUE),  // 0x5341e0
    SHARD_TABLE(CRefTeleport,                              0x12, FALSE, TRUE),  // 0x5343c0
    SHARD_TABLE(CRefTeleLink,                              0x13, FALSE, TRUE),  // 0x5345c0
    SHARD_TABLE(CRefEventZone,                             0x14, FALSE, TRUE),  // 0x5347c0
    SHARD_TABLE(CRefMappingShopWithTab,                    0x15, FALSE, TRUE),  // 0x5349c0
    SHARD_TABLE(CRefScrapOfPackageItem,                    0x16, FALSE, TRUE),  // 0x534bc0
    SHARD_TABLE(CRefPackageItem,                           0x17, FALSE, TRUE),  // 0x534dc0
    SHARD_TABLE(CRefPricePolicyOfItem,                     0x18, FALSE, TRUE),  // 0x534fc0
    SHARD_TABLE(CRefAccessPermissionOfShop,                0x19, FALSE, TRUE),  // 0x5351c0
    SHARD_TABLE(CRefTreatItemOfShop,                       0x1A, FALSE, TRUE),  // 0x5353c0
    SHARD_TABLE(CRefRewardPolicyToSellPackageItem,         0x1B, FALSE, TRUE),  // 0x5355c0
    SHARD_TABLE(CRefRewardPolicyToBuyScrapItem,            0x1C, FALSE, TRUE),  // 0x5357c0
    SHARD_TABLE(CRefConditionToSellPackageItem,            0x20, FALSE, TRUE),  // 0x5359c0
    SHARD_TABLE(CRefRewardPolicyToSellScrapItem,           0x1E, FALSE, TRUE),  // 0x535bc0
    SHARD_TABLE(CRefConditionToSellScrapItem,              0x1F, FALSE, TRUE),  // 0x535dc0
    SHARD_TABLE(CRefConditionToBuyScrapItem,               0x1D, FALSE, TRUE),  // 0x535fc0
    SHARD_TABLE(CRefShopGroup,                             0x21, FALSE, TRUE),  // 0x5361c0
    SHARD_TABLE(CRefMappingShopGroup,                      0x22, FALSE, TRUE),  // 0x5363c0
    SHARD_TABLE(CRefShopTabGroup,                          0x23, FALSE, TRUE),  // 0x5365c0
    SHARD_TABLE(CRefShopGoods,                             0x25, FALSE, TRUE),  // 0x5367c0
    SHARD_TABLE(CRefShopTab,                               0x26, FALSE, TRUE),  // 0x5369c0
    SHARD_TABLE(CRefShop,                                  0x27, FALSE, TRUE),  // 0x536bc0
    SHARD_TABLE(CRefDropGold,                              0x28, FALSE, TRUE),  // 0x536dc0
    SHARD_TABLE(CRefDropOptLevelSel,                       0x29, FALSE, TRUE),  // 0x536fc0
    SHARD_TABLE(CRefDropClassSel_Equip,                    0x2A, FALSE, TRUE),  // 0x5371c0
    SHARD_TABLE(CRefDropClassSel_RareEquip,                0x2B, FALSE, TRUE),  // 0x5373c0
    SHARD_TABLE(CRefDropClassSel_Recover,                  0x2C, FALSE, TRUE),  // 0x5375c0
    SHARD_TABLE(CRefDropClassSel_Cure,                     0x2D, FALSE, TRUE),  // 0x5377c0
    SHARD_TABLE(CRefDropClassSel_Ammo,                     0x2E, FALSE, TRUE),  // 0x5379c0
    SHARD_TABLE(CRefDropClassSel_Scroll,                   0x2F, FALSE, TRUE),  // 0x537bc0
    SHARD_TABLE(CRefDropClassSel_Reinforce,                0x30, FALSE, TRUE),  // 0x537dc0
    SHARD_TABLE(CRefDropClassSel_AlchemyTablet,            0x31, FALSE, TRUE),  // 0x537fc0
    SHARD_TABLE(CRefDropClassSel_AlchemyMagicStone,        0x32, FALSE, TRUE),  // 0x5381c0
    SHARD_TABLE(CRefDropClassSel_AlchemyATTRStone,         0x33, FALSE, TRUE),  // 0x5383c0
    SHARD_TABLE(CRefDropItemAssign,                        0x34, FALSE, TRUE),  // 0x5385c0
    SHARD_TABLE(CRefCharGenData,                           0x37, FALSE, TRUE),  // 0x5387c0
    SHARD_TABLE(CRefHive,                                  0x38, FALSE, TRUE),  // 0x5389c0
    SHARD_TABLE(CRefTactics,                               0x3A, FALSE, TRUE),  // 0x538bc0
    SHARD_TABLE(CRefNest,                                  0x3B, FALSE, TRUE),  // 0x538dc0
    SHARD_TABLE(CRefAISkill,                               0x39, FALSE, TRUE),  // 0x538fc0
    SHARD_TABLE(CRefQuest,                                 0x3C, FALSE, TRUE),  // 0x5391c0
    SHARD_TABLE(CRefGameWorld,                             0x3D, FALSE, TRUE),  // 0x5393a0
    SHARD_TABLE(CRefInstanceWorldRegion,                   0x3E, FALSE, TRUE),  // 0x539580
    SHARD_TABLE(CRefInstanceWorldStartPos,                 0x3F, FALSE, TRUE),  // 0x539790
    SHARD_TABLE(CRefRankingTraderActivity,                 0x40, FALSE, TRUE),  // 0x5399a0
    SHARD_TABLE(CRefRankingRobberActivity,                 0x42, FALSE, TRUE),  // 0x539ba0
    SHARD_TABLE(CRefRankingHunterActivity,                 0x44, FALSE, TRUE),  // 0x539da0
    SHARD_TABLE(CRefRankingTraderContribution,             0x41, FALSE, TRUE),  // 0x539fa0
    SHARD_TABLE(CRefRankingRobberContribution,             0x43, FALSE, TRUE),  // 0x53a1a0
    SHARD_TABLE(CRefRankingHunterContribution,             0x45, FALSE, TRUE),  // 0x53a3a0
    SHARD_TABLE(CRefGachaCode,                             0x46, FALSE, TRUE),  // 0x53a5a0
    SHARD_TABLE(CRefGachaItemSet,                          0x47, FALSE, TRUE),  // 0x53a780
    SHARD_TABLE(CRefGachaNpcMap,                           0x06, FALSE, TRUE),  // 0x53a980
    SHARD_TABLE(CRefSiegeFortress,                         0x48, FALSE, TRUE),  // 0x53ab80
    SHARD_TABLE(CRefSiegeFortressGuard,                    0x49, FALSE, TRUE),  // 0x53ad60
    SHARD_TABLE(CRefSiegeFortressItemForge,                0x4A, FALSE, TRUE),  // 0x53af70
    SHARD_TABLE(CRefSiegeFortressBattleRank,               0x4B, FALSE, TRUE),  // 0x53b180
    SHARD_TABLE(CRefSiegeStructUpgrade,                    0x4C, FALSE, TRUE),  // 0x53b360
    SHARD_TABLE(CRefSiegeLvlSummonMonster,                 0x4D, FALSE, TRUE),  // 0x53b540
    SHARD_TABLE(CRefSiegeFortressRewards,                  0x4E, FALSE, TRUE),  // 0x53b750
    SHARD_TABLE(CRefSiegeBlessBuff,                        0x4F, FALSE, TRUE),  // 0x53b960
    SHARD_TABLE(CRefSiegeDungeon,                          0x50, FALSE, TRUE),  // 0x53bb70
    SHARD_TABLE(CRefSiegeQuest,                            0x51, FALSE, TRUE),  // 0x53bd80
    SHARD_TABLE(CRefSiegeQuestReward,                      0x52, FALSE, TRUE),  // 0x53bf60
    SHARD_TABLE(CRefHWANLevel,                             0x53, FALSE, TRUE),  // 0x53c170
    SHARD_TABLE(CRefEvent,                                 0x54, FALSE, TRUE),  // 0x53c370
    SHARD_TABLE(CRefMonster_AssignedItemDrop,              0x56, FALSE, TRUE),  // 0x53c570
    SHARD_TABLE(CRefCustomizingReservedItemDropForMonster, 0x57, FALSE, TRUE),  // 0x53c770
    SHARD_TABLE(CRefMagicOptGroup,                         0x09, FALSE, TRUE),  // 0x53c970
    SHARD_TABLE(CRefDropItemGroup,                         0x35, FALSE, TRUE),  // 0x53cb70
    SHARD_TABLE(CRefMonster_AssignedItemRndDrop,           0x36, FALSE, TRUE),  // 0x53cd70
    SHARD_TABLE(CRefDefaultQuest,                          0x58, FALSE, TRUE),  // 0x53cf70
    SHARD_TABLE(CRefSkillByItemOptLevel,                   0x10, FALSE, TRUE),  // 0x53d170
    SHARD_TABLE(CRefMagicOptByItemOptLevel,                0x0F, FALSE, TRUE),  // 0x53d370
    SHARD_TABLE(CRefAbilityByItemOptLevel,                 0x11, FALSE, TRUE),  // 0x53d570
    SHARD_TABLE(CRefOptionalTeleport,                      0x59, FALSE, TRUE),  // 0x53d770
    SHARD_TABLE(CRefShardContentConfig,                    0x5A, FALSE, TRUE),  // 0x53d950
    SHARD_TABLE(CRefSetItemGroup,                          0x0A, FALSE, TRUE),  // 0x53db30
    SHARD_TABLE(CRefShopItemStockPeriod,                   0x5B, FALSE, TRUE),  // 0x53dd30
    SHARD_TABLE(CRefGameWorldNPC,                          0x5C, FALSE, TRUE),  // 0x53df30
    SHARD_TABLE(CRefObjCharExtraSkill,                     0x5D, FALSE, TRUE),  // 0x53e130
    SHARD_TABLE(CRefGameWorldConfig,                       0x5E, FALSE, TRUE),  // 0x53e330
    SHARD_TABLE(CRefAlchemyMerit,                          0x5F, FALSE, TRUE),  // 0x53e530
    SHARD_TABLE(CRefServerEvent,                           0x60, FALSE, TRUE),  // 0x53e730
    SHARD_TABLE(CRefServerEventReward,                     0x61, FALSE, TRUE),  // 0x53e930
    SHARD_TABLE(CRefServerEventReward_ExpUPForPlayers,     0x62, FALSE, TRUE),  // 0x53eb30
    SHARD_TABLE(CRefServerEventReward_SpawnMonster,        0x63, FALSE, TRUE),  // 0x53ed30
    SHARD_TABLE(CRefRentItem,                              0x55, FALSE, TRUE),  // 0x53ef30
    SHARD_TABLE(CRefQuestReward,                           0x64, FALSE, TRUE),  // 0x53f130
    SHARD_TABLE(CRefQuestRewardItems,                      0x65, FALSE, TRUE),  // 0x53f330
    SHARD_TABLE(CRefEventReward,                           0x66, FALSE, TRUE),  // 0x53f530
    SHARD_TABLE(CRefEventRewardItems,                      0x67, FALSE, TRUE),  // 0x53f730
    SHARD_TABLE(CRefCollectionBook_Theme,                  0x68, FALSE, TRUE),  // 0x53f930
    SHARD_TABLE(CRefCollectionBook_Item,                   0x69, FALSE, TRUE),  // 0x53fb30
    SHARD_TABLE(CRefUIString,                              0x6A, FALSE, TRUE),  // 0x53fd30
    SHARD_TABLE(CRefGameWorldBindTriggerCategory,          0x6B, FALSE, TRUE),  // 0x53ff10
    SHARD_TABLE(CRefTriggerCategory,                       0x6C, FALSE, TRUE),  // 0x540110
    SHARD_TABLE(CRefTriggerCategoryBindTrigger,            0x6D, FALSE, TRUE),  // 0x5402f0
    SHARD_TABLE(CRefTrigger,                               0x6E, FALSE, TRUE),  // 0x5404f0
    SHARD_TABLE(CRefTriggerVariable,                       0x6F, FALSE, TRUE),  // 0x5406d0
    SHARD_TABLE(CRefTriggerBindEvent,                      0x70, FALSE, TRUE),  // 0x5408b0
    SHARD_TABLE(CRefTriggerBindCondition,                  0x71, FALSE, TRUE),  // 0x540ab0
    SHARD_TABLE(CRefTriggerBindAction,                     0x72, FALSE, TRUE),  // 0x540cb0
    SHARD_TABLE(CRefTriggerCommon,                         0x73, FALSE, TRUE),  // 0x540eb0
    SHARD_TABLE(CRefTriggerEvent,                          0x74, FALSE, TRUE),  // 0x541090
    SHARD_TABLE(CRefTriggerCondition,                      0x75, FALSE, TRUE),  // 0x541290
    SHARD_TABLE(CRefTriggerAction,                         0x76, FALSE, TRUE),  // 0x541470
    SHARD_TABLE(CRefTriggerConditionParam,                 0x77, FALSE, TRUE),  // 0x541650
    SHARD_TABLE(CRefTriggerActionParam,                    0x78, FALSE, TRUE),  // 0x541830
    SHARD_TABLE(CRefGameWorldBindGameWorldGroup,           0x79, FALSE, TRUE),  // 0x541a10
    SHARD_TABLE(CRefGameWorldGroup,                        0x7A, FALSE, TRUE),  // 0x541c10
    SHARD_TABLE(CRefGameWorldGroup_Config,                 0x7B, FALSE, TRUE),  // 0x541df0
};

// RegisterRefTables, mode 1 (the mode Connect sets).
static const SHARD_TABLE_DEF s_aRefMode1[] =
{
    SHARD_TABLE(CRefRegionBindAssocServer,                 0x02, FALSE, TRUE),  // 0x533060
    SHARD_TABLE(CRefRegion,                                0x03, FALSE, TRUE),  // 0x533240
    SHARD_TABLE(CRefSkill,                                 0x05, FALSE, TRUE),  // 0x533440
    SHARD_TABLE(CRefSkillMastery,                          0x04, FALSE, TRUE),  // 0x533620
    SHARD_TABLE(CRefObjCommon,                             0x0B, FALSE, TRUE),  // 0x533800
    SHARD_TABLE(CRefObjItem,                               0x0C, FALSE, TRUE),  // 0x533a00
    SHARD_TABLE(CRefObjChar,                               0x0D, FALSE, TRUE),  // 0x533c00
    SHARD_TABLE(CRefObjStruct,                             0x0E, FALSE, TRUE),  // 0x533e00
    SHARD_TABLE(CRefMagicOpt,                              0x07, FALSE, TRUE),  // 0x534000
    SHARD_TABLE(CRefTeleport,                              0x12, FALSE, TRUE),  // 0x5343c0
    SHARD_TABLE(CRefTeleLink,                              0x13, FALSE, TRUE),  // 0x5345c0
    SHARD_TABLE(CRefCharGenData,                           0x37, FALSE, TRUE),  // 0x5387c0
    SHARD_TABLE(CRefQuest,                                 0x3C, FALSE, TRUE),  // 0x5391c0
    SHARD_TABLE(CRefGameWorld,                             0x3D, FALSE, TRUE),  // 0x5393a0
    SHARD_TABLE(CRefInstanceWorldRegion,                   0x3E, FALSE, TRUE),  // 0x539580
    SHARD_TABLE(CRefInstanceWorldStartPos,                 0x3F, FALSE, TRUE),  // 0x539790
    SHARD_TABLE(CRefSiegeFortress,                         0x48, FALSE, TRUE),  // 0x53ab80
    SHARD_TABLE(CRefEvent,                                 0x54, FALSE, TRUE),  // 0x53c370
    SHARD_TABLE(CRefMonster_AssignedItemDrop,              0x56, FALSE, TRUE),  // 0x53c570
    SHARD_TABLE(CRefCustomizingReservedItemDropForMonster, 0x57, FALSE, TRUE),  // 0x53c770
    SHARD_TABLE(CRefGameWorldConfig,                       0x5E, FALSE, TRUE),  // 0x53e330
    SHARD_TABLE(CRefServerEvent,                           0x60, FALSE, TRUE),  // 0x53e730
    SHARD_TABLE(CRefServerEventReward,                     0x61, FALSE, TRUE),  // 0x53e930
    SHARD_TABLE(CRefServerEventReward_ExpUPForPlayers,     0x62, FALSE, TRUE),  // 0x53eb30
    SHARD_TABLE(CRefServerEventReward_SpawnMonster,        0x63, FALSE, TRUE),  // 0x53ed30
    SHARD_TABLE(CRefRentItem,                              0x55, FALSE, TRUE),  // 0x53ef30
};

// RegisterInstanceTables, every mode.
static const SHARD_TABLE_DEF s_aInstanceCommon[] =
{
    SHARD_TABLE(CInstanceUser,                             0x00, TRUE, TRUE),  // 0x541fd0
    SHARD_TABLE(CInstancePC,                               0x01, TRUE, TRUE),  // 0x5421d0
    SHARD_TABLE(CInstanceInventory,                        0x02, TRUE, TRUE),  // 0x5423b0
    SHARD_TABLE(CInstanceItem,                             0x04, TRUE, TRUE),  // 0x5425b0
    SHARD_TABLE(CInstanceCOS,                              0x07, TRUE, TRUE),  // 0x542790
    SHARD_TABLE(CInstanceGuild,                            0x0B, TRUE, TRUE),  // 0x542970
    SHARD_TABLE(CInstanceGPHistory,                        0x0F, TRUE, TRUE),  // 0x542b50
    SHARD_TABLE(CInstanceGuildMember,                      0x0C, TRUE, TRUE),  // 0x542d30
    SHARD_TABLE(CInstanceAlliedClan,                       0x0D, TRUE, TRUE),  // 0x542f10
    SHARD_TABLE(CInstanceGuildWar,                         0x0E, TRUE, TRUE),  // 0x543110
    SHARD_TABLE(CInstanceSkill,                            0x05, TRUE, TRUE),  // 0x543310
    SHARD_TABLE(CInstanceSkillMastery,                     0x06, TRUE, TRUE),  // 0x543510
    SHARD_TABLE(CInstanceChest,                            0x03, TRUE, TRUE),  // 0x543710
    SHARD_TABLE(CInstanceFriend,                           0x14, TRUE, TRUE),  // 0x543910
    SHARD_TABLE(CInstanceMemo,                             0x15, TRUE, TRUE),  // 0x543af0
    SHARD_TABLE(CInstanceQuest,                            0x0A, TRUE, TRUE),  // 0x543cd0
    SHARD_TABLE(CInstanceInvCOS,                           0x08, TRUE, TRUE),  // 0x543ed0
    SHARD_TABLE(CInstanceGuildChest,                       0x20, TRUE, TRUE),  // 0x5440d0
    SHARD_TABLE(CCharInstanceGameWorldData,                0x1A, TRUE, TRUE),  // 0x5442e0
    SHARD_TABLE(CInstanceCharTrijob,                       0x1F, TRUE, TRUE),  // 0x5444e0
    SHARD_TABLE(CInstanceTrainingCamp,                     0x16, TRUE, TRUE),  // 0x5446e0
    SHARD_TABLE(CInstanceTrainingCampMember,               0x17, TRUE, TRUE),  // 0x5448c0
    SHARD_TABLE(CInstanceTrainingCampBuffStatus,           0x19, TRUE, TRUE),  // 0x544aa0
    SHARD_TABLE(CInstanceSiegeFortress,                    0x25, TRUE, TRUE),  // 0x544ca0
    SHARD_TABLE(CInstanceSiegeFortressRequest,             0x28, TRUE, TRUE),  // 0x544e80
    SHARD_TABLE(CInstanceSiegeFortressStruct,              0x2A, TRUE, TRUE),  // 0x545090
    SHARD_TABLE(CInstanceInventoryForAvatar,               0x2E, TRUE, TRUE),  // 0x545290
    SHARD_TABLE(CInstanceInventoryForLinkedStorage,        0x30, TRUE, TRUE),  // 0x5454a0
    SHARD_TABLE(CInstanceBindingOptionWithItem,            0x33, TRUE, TRUE),  // 0x5456b0
    SHARD_TABLE(CInstanceRentItemInfo,                     0x34, TRUE, TRUE),  // 0x5458c0
    SHARD_TABLE(CInstanceOpenMarket,                       0x38, TRUE, TRUE),  // 0x545ad0
};

// RegisterInstanceTables, mode 2 (_Struct, _Dummy and _EventDaemon: single-threaded pool, not
// described).
static const SHARD_TABLE_DEF s_aInstanceMode2[] =
{
    SHARD_TABLE(CInstanceQuot,                             0x09, TRUE, TRUE),  // 0x545cb0
    SHARD_TABLE(CInstanceTimedJob,                         0x11, TRUE, TRUE),  // 0x545eb0
    SHARD_TABLE(CInstanceTimedJobForPet,                   0x12, TRUE, TRUE),  // 0x5460b0
    SHARD_TABLE(CInstanceStruct,                           0x1B, FALSE, FALSE),  // 0x5462b0
    SHARD_TABLE(CInstanceDummy,                            0x1C, FALSE, FALSE),  // 0x5464b0
    SHARD_TABLE(CInstanceEventDaemon,                      0x1D, FALSE, FALSE),  // 0x5466b0
    SHARD_TABLE(CInstanceStaticAvatar,                     0x13, TRUE, TRUE),  // 0x5468b0
    SHARD_TABLE(CInstanceClientConfig,                     0x21, TRUE, TRUE),  // 0x546ab0
    SHARD_TABLE(CInstanceFleaMarketNetwork,                0x22, TRUE, TRUE),  // 0x546cc0
    SHARD_TABLE(CInstanceShopItemStockQuantity,            0x23, TRUE, TRUE),  // 0x546ed0
    SHARD_TABLE(CInstanceBlockedWhispererEntity,           0x24, TRUE, TRUE),  // 0x5470b0
    SHARD_TABLE(CInstanceTrainingCampHonorRank,            0x18, TRUE, TRUE),  // 0x547290
    SHARD_TABLE(CInstanceSiegeFortressObject,              0x26, TRUE, TRUE),  // 0x547490
    SHARD_TABLE(CInstanceSiegeFortressItemForge,           0x27, TRUE, TRUE),  // 0x547690
    SHARD_TABLE(CInstanceSiegeFortressBattleRecord,        0x29, TRUE, TRUE),  // 0x5478a0
    SHARD_TABLE(CInstanceSiegeFortressStoneState,          0x2B, TRUE, TRUE),  // 0x547ab0
    SHARD_TABLE(CInstanceChestInfo,                        0x2F, TRUE, TRUE),  // 0x547cc0
    SHARD_TABLE(CInstanceCharTrijobSafeTrade,              0x31, TRUE, TRUE),  // 0x547ed0
    SHARD_TABLE(CInstanceServerEvent,                      0x35, TRUE, TRUE),  // 0x5480e0
    SHARD_TABLE(CInstanceServerEventReward,                0x36, TRUE, TRUE),  // 0x5482f0
    SHARD_TABLE(CInstanceCollectionBook,                   0x37, TRUE, TRUE),  // 0x548500
};

// RegisterInstanceTables, mode 1.
static const SHARD_TABLE_DEF s_aInstanceMode1[] =
{
    SHARD_TABLE(CInstanceDeletedChar,                      0x10, TRUE, TRUE),  // 0x548710
    SHARD_TABLE(CInstanceAssociatedReputation,             0x32, TRUE, TRUE),  // 0x548910
    SHARD_TABLE(CInstanceServerEvent,                      0x35, TRUE, TRUE),  // 0x5480e0
    SHARD_TABLE(CInstanceServerEventReward,                0x36, TRUE, TRUE),  // 0x5482f0
    SHARD_TABLE(CInstanceCollectionBook,                   0x37, TRUE, TRUE),  // 0x548500
};

// RegisterInstanceTables, mode 3.
static const SHARD_TABLE_DEF s_aInstanceMode3[] =
{
    SHARD_TABLE(CInstanceShopItemStockQuantity,            0x23, TRUE, TRUE),  // 0x546ed0
};

// RegisterInstanceTables, the log tables (mode 1 only).
static const SHARD_TABLE_DEF s_aLogMode1[] =
{
    SHARD_TABLE(CInstanceLogChar,                          0x00, TRUE, TRUE),  // 0x548af0
    SHARD_TABLE(CInstanceLogItem,                          0x01, TRUE, TRUE),  // 0x548cc0
    SHARD_TABLE(CInstanceLogSiegeFortress,                 0x03, TRUE, TRUE),  // 0x548ea0
    SHARD_TABLE(CInstanceLogServerEvent,                   0x05, TRUE, TRUE),  // 0x549080
    SHARD_TABLE(CInstanceLogSchedule,                      0x06, TRUE, TRUE),  // 0x549260
};

#undef SHARD_TABLE

template <int nCount>
static void ShardDB_RegisterTables(CTableKeeper& keeper, const SHARD_TABLE_DEF (&aTable)[nCount])
{
    for (int i = 0; i < nCount; ++i)
        aTable[i].pfnRegister(keeper, aTable[i].bMT, aTable[i].bDescribe);
}

BOOL CShardDB::RegisterRefTables()
{
    CTableKeeper keeper;
    if (!keeper.Init(m_pSession, REF_TABLE_SLOT_COUNT))
        return FALSE;

    ShardDB_RegisterTables(keeper, s_aRefClimate);
    if (m_nMode == 2)
        ShardDB_RegisterTables(keeper, s_aRefAll);
    else if (m_nMode == 1)
        ShardDB_RegisterTables(keeper, s_aRefMode1);
    else
        BSAssertFail();

    RefTableVector vecEntries;
    if (keeper.LoadAllTables(vecEntries))
    {
        CReferenceData* pData = CReferenceData::GetInstance();
        pData->m_pTables = &vecEntries;
        if (static_cast<CRefInstanceGenerator*>(pData)->BuildAllTables())
        {
            RefTableVector_DeleteAll(CReferenceData::GetInstance());
            keeper.DeleteAllTables();
            return TRUE;
        }
    }
    // The row entries are freed and the pointer to the local vector cleared on failure too (the
    // original leaves both).
    CReferenceData* pData = CReferenceData::GetInstance();
    pData->m_pTables = &vecEntries;
    RefTableVector_DeleteAll(pData);
    return FALSE;
}

BOOL CShardDB::RegisterInstanceTables()
{
    if (!m_InstanceTables.Init(m_pSession, 0x39))
        return FALSE;

    ShardDB_RegisterTables(m_InstanceTables, s_aInstanceCommon);
    if (m_nMode == 2)
        ShardDB_RegisterTables(m_InstanceTables, s_aInstanceMode2);
    else if (m_nMode == 1)
        ShardDB_RegisterTables(m_InstanceTables, s_aInstanceMode1);
    else if (m_nMode == 3)
        ShardDB_RegisterTables(m_InstanceTables, s_aInstanceMode3);

    if (!m_LogTables.Init(m_pLogSession, 7))
        return FALSE;
    if (m_nMode == 1)
        ShardDB_RegisterTables(m_LogTables, s_aLogMode1);
    return TRUE;
}

CDBTable* ShardDB_GetLogTable(int nIndex)
{
    return g_pShardDB->GetLogTable(nIndex);
}

// ---------------------------------------------------------------------------------------------
// The rent info accessors of CInstanceItem (0x845A10 .. 0x845E00 of SR_GameServer).

// sub_8459B0 (chunk 97)
void CInstanceItem::ReleaseRentInfo()
{
    CInstanceRentItemInfo* pInfo = m_pRentItemInfo;
    if (!pInfo)
        return;
    CDBTable* pTable = pInfo->GetOwner();
    if (!pTable)
        return;
    pTable->FreeRecord(pInfo);
    m_pRentItemInfo = NULL;
}

// 0x8459E0 (LINKGAP pass 3; rizin): the two halves of the IDs compared.
BYTE CInstanceItem::AttachRentInfo(CInstanceRentItemInfo* pRentInfo)
{
    if (m_pRentItemInfo)
        return 0;
    if (ID64 != pRentInfo->nItemDBID)
        return 0;
    m_pRentItemInfo = pRentInfo;
    return 1;
}

// sub_845E50 (chunk 97)
void CInstanceItem::ReleaseBindingOptions()
{
    if (!m_mapBindingOptions.size())
        return;
    for (BindingOptionMap::iterator it = m_mapBindingOptions.begin();
         it != m_mapBindingOptions.end(); ++it)
    {
        BindingOptionList& list = it->second;
        if (!list.size())
            continue;
        for (BindingOptionList::iterator itOpt = list.begin(); itOpt != list.end(); ++itOpt)
        {
            if (!*itOpt)
                continue;
            CDBTable* pTable = (*itOpt)->GetOwner();
            if (pTable)
            {
                pTable->FreeRecord(*itOpt);
                *itOpt = NULL;
            }
            else
            {
                BSAssertFail();
            }
        }
        list.clear();
    }
    m_mapBindingOptions.clear();
}

// sub_845A10
BYTE CInstanceItem::SetRentItemDBID(__int64 nItemDBID)
{
    if (!m_pRentItemInfo)
    {
        BSAssertFail();
        return 0;
    }
    DBRecord_SetColumn(m_pRentItemInfo, CInstanceRentItemInfo::s_TableInfo,
                       m_pRentItemInfo->nItemDBID, nItemDBID, 0);
    return 1;
}

// sub_845A60. The other item's nCanDelete is read once, before the period check; the MeterRateTime
// goes to the buffer of the period end.
BOOL CInstanceItem::IsSameRent(const CInstanceItem* pOther) const
{
    const CInstanceRentItemInfo* pInfo = m_pRentItemInfo;
    if (!pInfo || !pOther)
        return FALSE;
    int nRentType = GetRentType();
    if (nRentType != pOther->GetRentType())
        return FALSE;
    WORD wCanDelete = (WORD)pOther->GetRentCanDelete();
    TIMESTAMP_STRUCT tBegin;
    TIMESTAMP_STRUCT tEnd;
    if (nRentType & 1)
    {
        pOther->GetRentPeriod(&tBegin, &tEnd);
        if (InstanceRecord_TimeDiffers(&tBegin, &pInfo->PeriodBeginTime)
            || InstanceRecord_TimeDiffers(&tEnd, &pInfo->PeriodEndTime)
            || (WORD)pInfo->nCanDelete != wCanDelete)
            return FALSE;
    }
    if (nRentType & 2)
    {
        if (InstanceRecord_TimeDiffers(pOther->GetRentMeterRateTime(&tEnd), &pInfo->MeterRateTime)
            || pInfo->nCanRecharge != pOther->GetRentCanRecharge()
            || (WORD)pInfo->nCanDelete != wCanDelete)
            return FALSE;
    }
    return TRUE;
}

// sub_845B70
__int64 CInstanceItem::GetRentItemDBID() const
{
    if (m_pRentItemInfo)
        return m_pRentItemInfo->nItemDBID;
    return 0;
}

// sub_845B90
int CInstanceItem::GetRentType() const
{
    if (m_pRentItemInfo)
        return m_pRentItemInfo->nRentType;
    return 0;
}

#ifdef SR_GAMESERVER
// sub_845BA0 (game server only: CInstanceRentItemInfo::CheckPeriod is in SR_GameServer\GItem.cpp;
// SR_ShardManager's copy of this file has no rent period check)
int CInstanceItem::CheckRentPeriod() const
{
    if (m_pRentItemInfo)
        return m_pRentItemInfo->CheckPeriod();
    return 1;
}
#endif

// sub_845BC0
TIMESTAMP_STRUCT* CInstanceItem::GetRentPeriod(TIMESTAMP_STRUCT* pBegin,
                                               TIMESTAMP_STRUCT* pEnd) const
{
    if (!m_pRentItemInfo)
    {
        // 2000-01-01 00:00:00 into both (the fractions are not set) ...
        pBegin->year = 2000;
        pBegin->month = 1;
        pBegin->day = 1;
        pBegin->hour = 0;
        pBegin->minute = 0;
        pBegin->second = 0;
        pEnd->year = 2000;
        pEnd->month = 1;
        pEnd->day = 1;
        pEnd->hour = 0;
        pEnd->minute = 0;
        pEnd->second = 0;
        return pEnd;
    }
    *pBegin = m_pRentItemInfo->PeriodBeginTime;
    *pEnd = m_pRentItemInfo->PeriodEndTime;
    return pEnd;
}

// sub_845C50
TIMESTAMP_STRUCT* CInstanceItem::GetRentMeterRateTime(TIMESTAMP_STRUCT* pOut) const
{
    if (m_pRentItemInfo)
    {
        *pOut = m_pRentItemInfo->MeterRateTime;
        return pOut;
    }
    pOut->year = 2000;
    pOut->month = 1;
    pOut->day = 1;
    pOut->hour = 0;
    pOut->minute = 0;
    pOut->second = 0;
    // The binary copies an uninitialised local into the fraction.
    return pOut;
}

// sub_845CC0
short CInstanceItem::GetRentCanDelete() const
{
    if (m_pRentItemInfo)
        return m_pRentItemInfo->nCanDelete;
    return 0;
}

// sub_845CE0
short CInstanceItem::GetRentCanRecharge() const
{
    if (m_pRentItemInfo)
        return m_pRentItemInfo->nCanRecharge;
    return 0;
}

// sub_845E00
int CInstanceItem::GetRentPacking(short* pnState, int* pnTime) const
{
    *pnState = m_pRentItemInfo->nPackingState;
    *pnTime = m_pRentItemInfo->nPackingTime;
    return *pnTime;
}

// sub_47EC50 (SR_GameServer\OpenMarketAgent.cpp; declared here because this shared file does not
// include server headers): the local time of pTime into the timestamp, fraction 0.
void OpenMarket_ToTimestamp(TIMESTAMP_STRUCT* pStamp, CDateTime* pTime);

#ifdef SR_GAMESERVER
// sub_845D00 (game server only, like SetFromRentItem below)
BYTE CInstanceItem::CreateRentInfo(CDBTable* pTable, const RefRentItem* pRent)
{
    if (!pTable || !pRent)
    {
        BSAssertFail();
        return 0;
    }
    CInstanceRentItemInfo* pInfo = (CInstanceRentItemInfo*)pTable->CreateRecord();
    pInfo->InitData();
    pInfo->SetFromRentItem(pRent);
    DBRecord_SetColumn(pInfo, CInstanceRentItemInfo::s_TableInfo, pInfo->nItemDBID, ID64, 0);
    m_pRentItemInfo = pInfo;
    return 1;
}

// sub_85FB80 (game server only: OpenMarket_ToTimestamp is in SR_GameServer\OpenMarketAgent.cpp)
void CInstanceRentItemInfo::SetFromRentItem(const RefRentItem* pRent)
{
    DBRecord_SetColumn(this, s_TableInfo, nRentType, (int)pRent->dwFlags, 2);
    DBRecord_SetColumn(this, s_TableInfo, nCanDelete, (short)pRent->b04, 2);
    if (nRentType & 1)
    {
        DBRecord_SetColumn(this, s_TableInfo, PeriodBeginTime, pRent->ts0C, 2);
        DBRecord_SetColumn(this, s_TableInfo, PeriodEndTime, pRent->ts1C, 2);
    }
    if (nRentType & 2)
    {
        // CTimeSpan(0, 0, minutes, 0): the hours argument is folded away in the binary.
        CTimeSpan span(0, 0, (int)pRent->PickValue(), 0);
        CDateTime now = CDateTime::GetCurrent();
        now += span;
        OpenMarket_ToTimestamp(&MeterRateTime, &now);
        DBRecord_SetColumn(this, s_TableInfo, nCanRecharge, (short)pRent->b05, 2);
    }
}
#endif

// sub_845D80
BYTE CInstanceItem::CreatePackedRentInfo(CDBTable* pTable, const RefRentItem* pRent)
{
    if (!pTable || !pRent)
    {
        BSAssertFail();
        return 0;
    }
    CInstanceRentItemInfo* pInfo = (CInstanceRentItemInfo*)pTable->CreateRecord();
    pInfo->InitData();
    pInfo->SetFromPackedRentItem(pRent);
    DBRecord_SetColumn(pInfo, CInstanceRentItemInfo::s_TableInfo, pInfo->nItemDBID, ID64, 0);
    m_pRentItemInfo = pInfo;
    return 1;
}

// sub_85FCA0
void CInstanceRentItemInfo::SetFromPackedRentItem(const RefRentItem* pRent)
{
    DBRecord_SetColumn(this, s_TableInfo, nRentType, (int)pRent->dwFlags, 2);
    DBRecord_SetColumn(this, s_TableInfo, nCanDelete, (short)pRent->b04, 2);
    if (nRentType & 1)
    {
        DBRecord_SetColumn(this, s_TableInfo, PeriodBeginTime, pRent->ts0C, 2);   // SetTime_40
        DBRecord_SetColumn(this, s_TableInfo, PeriodEndTime, pRent->ts1C, 2);     // SetTime_56
    }
    if (nRentType & 2)
    {
        DBRecord_SetColumn(this, s_TableInfo, nCanRecharge, (short)pRent->b05, 2);
        DBRecord_SetColumn(this, s_TableInfo, nPackingState, (short)1, 2);
        DBRecord_SetColumn(this, s_TableInfo, nPackingTime, (int)pRent->PickValue(), 2);
    }
}

// sub_85FDD0
void CInstanceRentItemInfo::StartMeterFromPacking()
{
    if (nPackingState)
        DBRecord_SetColumn(this, s_TableInfo, nPackingState, (short)0, 2);
    // CTimeSpan(0, 0, minutes, 0): the hours argument is folded away in the binary.
    CTimeSpan span(0, 0, nPackingTime, 0);
    CDateTime tMeter = CDateTime::GetCurrent() + span;
    MeterRateTime.year = (SQLSMALLINT)tMeter.GetYear();
    MeterRateTime.month = (SQLUSMALLINT)tMeter.GetMonth();
    MeterRateTime.day = (SQLUSMALLINT)tMeter.GetDay();
    MeterRateTime.hour = (SQLUSMALLINT)tMeter.GetHour();
    MeterRateTime.minute = (SQLUSMALLINT)tMeter.GetMinute();
    MeterRateTime.second = (SQLUSMALLINT)tMeter.GetSecond();
    MeterRateTime.fraction = 0;
}

// sub_845E30
void CInstanceItem::StartPackedRentMeter()
{
    CInstanceRentItemInfo* pInfo = m_pRentItemInfo;
    if (pInfo && pInfo->nPackingState == 1)
        pInfo->StartMeterFromPacking();
}

// sub_862DF0
BOOL InstanceRecord_TimeDiffers(const TIMESTAMP_STRUCT* pA, const TIMESTAMP_STRUCT* pB)
{
    return pB->year != pA->year || pB->month != pA->month || pB->day != pA->day
        || pB->hour != pA->hour || pB->minute != pA->minute || pB->second != pA->second;
}

// sub_8461A0 (record in eax, type pushed): the list of the type, NULL without one.
CInstanceItem::BindingOptionList* CInstanceItem::FindBindingOptions(BYTE byType)
{
    BindingOptionMap::iterator it = m_mapBindingOptions.find(byType);
    if (it == m_mapBindingOptions.end())
        return NULL;
    return &it->second;
}

// sub_8460F0 (record in eax, slot pushed): the first type 1 option of the slot (find_if on
// nSlot, j_STL_list_Xinvarg_13_2), NULL without the list or the option.
CInstanceBindingOptionWithItem* CInstanceItem::FindBindingOption(BYTE bySlot)
{
    BindingOptionMap::iterator it = m_mapBindingOptions.find(1);
    if (it == m_mapBindingOptions.end())
        return NULL;
    BindingOptionList& options = it->second;
    for (BindingOptionList::iterator itOption = options.begin(); itOption != options.end();
         ++itOption)
    {
        if ((*itOption)->nSlot == bySlot)
            return *itOption;
    }
    return NULL;
}

// sub_846460. Every list of the map, empty ones included (the size test only skips the loop).
void CInstanceItem::SetBindingOptionsDBID(__int64 nItemDBID)
{
    for (BindingOptionMap::iterator it = m_mapBindingOptions.begin();
         it != m_mapBindingOptions.end(); ++it)
    {
        BindingOptionList& options = it->second;
        if (!options.size())
            continue;
        for (BindingOptionList::iterator itOption = options.begin(); itOption != options.end();
             ++itOption)
        {
            CInstanceBindingOptionWithItem* pOption = *itOption;
            DBRecord_SetColumn(pOption, CInstanceBindingOptionWithItem::s_TableInfo,
                               pOption->nItemDBID, nItemDBID, 0);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// CPackageItem

// sub_865670
CPackageItem::CPackageItem()
    : m_pRef(NULL), m_pOwner(NULL), m_pRecord18(NULL), m_pStockPeriod(NULL)
{
}

// CPackageItem::dtor
CPackageItem::~CPackageItem()
{
    CPackageItem::Clear();
}

// CPackageItem::vf01
int CPackageItem::Initialize(CShopApp* pOwner, const RefPackageItem* pRef)
{
    m_pRef = pRef;
    m_pOwner = pOwner;
    BuildRecords();
    return 1;
}

// CPackageItem::vf02. The tables are slots 4 and 0x23 of the instance tables (GetTable asserts
// and gives NULL for a short vector).
void CPackageItem::Clear()
{
    CDBObjectList_DetachAndClear(&m_listRecord, GetSingleton_CShardDB()->GetTable(4));
    if (m_pRecord18)
        GetSingleton_CShardDB()->GetTable(0x23)->FreeRecord(m_pRecord18);   // sub_972210
    m_pRecord18 = NULL;
    m_pStockPeriod = NULL;
}

// ---------------------------------------------------------------------------------------------
// sDataStream (RefDataMisc.h)

// sub_864AA0
BYTE sDataStream::GetStatusKind() const
{
    if (!m_strName.compare("INC_INVENTORY_SIZE"))
        return 1;
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CPackageItem prices (chunk 119)

// sub_865D90. The product is computed twice (once for the assert); __allmul, no overflow test.
__int64 CPackageItem::GetCurrencyCost(int nCurrency, WORD wCount) const
{
    __int64 nCount = (short)wCount;
    if (m_pRef->Price.aCost[nCurrency] * nCount == 0x7FFFFFFFFFFFFFFFi64)
        BSAssertFail();
    return m_pRef->Price.aCost[nCurrency] * nCount;
}

// sub_865DF0. The currency table is fetched (RefPrice::GetCurrencyTypeTable, sub_462690) and
// not used; the mask is read before it.
WORD CPackageItem::CalcCurrencyPrice(int nCurrency, __int64* pnPrice, WORD wCount)
{
    if (m_pRef->m_vecAssignedScrapOfPackageItems.empty())
        BSAssertFail();
    DWORD dwMask = m_pRef->Price.dwMask;
    RefPrice::GetCurrencyTypeTable();
    if (nCurrency >= REF_PRICE_CURRENCY_COUNT)
    {
        BSAssertFail();
        BSAssertFail();
    }
    if (!((1 << nCurrency) & dwMask))
        BSAssertFail();
    *pnPrice = GetCurrencyCost(nCurrency, wCount);
    return 1;
}

// CPackageItem::vf03
WORD CPackageItem::CalcPrice(__int64* pnPrice, WORD* pwCount, void* pBuyer)
{
    return CalcCurrencyPrice(0, pnPrice, *pwCount);
}

// sub_8658B0
BOOL CPackageItem::CheckPetSummonScroll(CInstanceItem* pItem)
{
    if (!pItem->m_pRefObj)
        BSAssertFail();
    if (!RefTypeID_Is(pItem->m_pRefObj->GetTypeID(), 0, 3, 2) || !pItem->Data)
        return TRUE;
    BSAssertFail();
    BSMessageBoxPrintf("can't assign overlap count greater than 1 to pet summon scroll ! "
                       "[cur overlap count: %d]", pItem->Data);
    return FALSE;
}

// sub_865910. The setters are the inlined column setters of CInstanceItem (the MagParam index
// asserted below 12); the rent code is compared on its first three characters and its length.
void CPackageItem::BuildRecords()
{
    if (!m_pRef)
        BSAssertFail();
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(4);
    const std::vector<RefScrapOfPackageItem*>& vecScrap = m_pRef->m_vecAssignedScrapOfPackageItems;
    for (std::vector<RefScrapOfPackageItem*>::const_iterator it = vecScrap.begin();
         it != vecScrap.end(); ++it)
    {
        const RefScrapOfPackageItem* pScrap = *it;
        CInstanceItem* pItem = static_cast<CInstanceItem*>(pTable->CreateRecord());
        pItem->InitData();
        pItem->SetColumn(&InstanceItemData::ID64, (__int64)0);
        pItem->SetColumn(&InstanceItemData::RefItemID, (int)pScrap->RefItemID);
        pItem->SetColumn(&InstanceItemData::OptLevel, pScrap->OptLevel);
        pItem->SetColumn(&InstanceItemData::Variance, pScrap->Variance);
        pItem->SetColumn(&InstanceItemData::Data, (int)pScrap->m_dwData);
        pItem->SetColumn(&InstanceItemData::MagParamNum, pScrap->m_btMagParamNum);
        for (unsigned int i = 0; (int)i < (int)pItem->MagParamNum; ++i)
        {
            if (i >= 12)
                BSAssertFail();
            DBRecord_SetColumn(pItem, CInstanceItem::s_TableInfo, pItem->MagParam[i],
                               (__int64)pScrap->MagParam[i], 5);
        }
        pItem->ResolveRefObj();
        pItem->m_qwDirty = 0;
        if (!CheckPetSummonScroll(pItem))
        {
            // The remaining scrap items are not built; the record goes back to its table.
            BSAssertFail();
            pTable->FreeRecord(pItem);
            return;
        }
        m_listRecord.push_back(pItem);

        std::string strRent(pScrap->aParam[0].Desc.c_str());
        if (strRent.compare(0, 3, "xxx", 3) != 0 || strRent.size() != 3)
        {
            if (strRent.size())
            {
                const RefRentItem* pRent =
                    CReferenceData::GetInstance()->FindRentItem(strRent.c_str());
                if (pRent)
                {
                    m_mapRentItem.insert(std::map<DWORD, const RefRentItem*>::value_type(
                        (DWORD)pItem->RefItemID, pRent));               // sub_865F60
                }
            }
        }
    }
}

// sub_865E80
const RefRentItem* CPackageItem::FindRentItem(DWORD dwRefItemID)
{
    if (m_mapRentItem.empty())
        return NULL;
    std::map<DWORD, const RefRentItem*>::iterator it = m_mapRentItem.find(dwRefItemID);
    if (it == m_mapRentItem.end())
        return NULL;
    return it->second;
}
