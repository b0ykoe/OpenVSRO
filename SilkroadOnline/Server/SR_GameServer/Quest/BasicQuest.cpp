#include "SR_GameServer/Quest/BasicQuest.h"

#include <algorithm>
#include <map>
#include <set>
#include <string.h>
#include <strsafe.h>

#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData

#include "SR_GameServer/GObjNPCNPC.h"
#include "BSLib/BSDebug.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/RefDataTeleport.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/QuestGameServer.h"         // Quest::CGameServer
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase, the static mission handlers
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, QuestScript::CopyQuestReward
#include "SR_GameServer/GameEventArg.h"            // CGameEventArg
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // GOBJ_PARTY_INFO
#include "SR_GameServer/GObjPC.h"                  // CReferenceData::FindB0CByName
#include "SR_GameServer/EventHandlers.h"           // CReferenceData::FindQuestByName
#include "SR_GameServer/QuestScriptLua.h"          // QuestScript_LoadFiles
#include "ServerCommon/RefDataObj.h"               // RefObjCommon, RefObjItem, RefObjChar
#include "ServerCommon/RefDataQuest.h"             // CReferenceData::FindQuestReward
#include "ServerCommon/ShardInfo.h"                // sShardInfo
#include "BSLib/thread/ScriptState.h"              // g_QuestScriptState
#include "BSLib/Util/TimeSpan.h"                   // CDateTime
#include "SR_GameServer/Quest/QuestScriptObjects.h"  // the registry objects (C141)
#include "SR_GameServer/GameTime.h"                // g_bWinterEvent2009
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // CQuestAType, CEventAType, g_GetHaveQuestID

// 0xD6A9F0: the global event handlers (GameServer_2.cpp).
extern CEventHandlers* g_pGlobalEventHandlers;

RefObjQuestIDMap g_mapRefObjQuestIDs;

// 0xD24E84 (QuestBase.h).
RefObjQuestIDMap g_mapRefObjEventIDs;

// CBasicQuest::vf79 (0x926B20).
int CQuestBase::RegisterAtRefObj(const char* pszCodeName)
{
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pRefObj = g_pGameReferenceData->FindObjByCodeName(strCodeName);
    if (!pRefObj)
    {
        BSAssertFail();
        return 0;
    }
    const DWORD& dwRefObjID = (DWORD)((const RefObjCommon*)pRefObj)->ID;
    RefObjQuestIDMap::iterator it = g_mapRefObjQuestIDs.find(dwRefObjID);
    if (it == g_mapRefObjQuestIDs.end())
    {
        std::vector<DWORD>* pVec = new std::vector<DWORD>;
        pVec->push_back(m_dwID);
        g_mapRefObjQuestIDs.insert(RefObjQuestIDMap::value_type(dwRefObjID, pVec));
        return 1;
    }
    g_mapRefObjQuestIDs[dwRefObjID]->push_back(m_dwID);
    return 1;
}

// sub_91B900 (checked iterators: find, then the value of the node).
CReferenceData::RefQuestRewardItemGroupMap* CReferenceData::FindQuestRewardItems(DWORD dwQuestID)
{
    RefQuestRewardItemsMap::iterator it = m_mapQuestRewardItems.find(dwQuestID);
    if (it == m_mapQuestRewardItems.end())
        return NULL;
    return it->second;
}

// Obj::SetField_0x56C (0x927A40)
CBasicQuest* CBasicQuest::Set56C(BYTE byValue)
{
    m_by56C = byValue;
    return this;
}

// Obj::SetField_0x484 (0x927A50)
CBasicQuest* CBasicQuest::Set484(DWORD dwValue)
{
    m_dw484 = dwValue;
    return this;
}

// Obj::GetField_0x48C (0x9286D0)
DWORD CBasicQuest::Get48C() const
{
    return m_dw48C;
}

// sub_9286E0
void CBasicQuest::AddReward(sQuestReward* pReward)
{
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
}

// sub_928720
int CBasicQuest::CallSlot93(DWORD_PTR dwValue)
{
    return GetStartState((IGObj*)dwValue, 1);
}

// sub_928730
BASIC_QUEST_570* CBasicQuest::Get570(BASIC_QUEST_570* pOut)
{
    *pOut = m_570;
    return pOut;
}

// sub_928740
CBasicQuest* CBasicQuest::Set570(WORD wValue)
{
    m_570.wValue = wValue;
    m_570.wSet = 1;
    return this;
}

// sub_928760: the arguments go to the slot in the other order.
INT_PTR CBasicQuest::CallSlot70(DWORD_PTR dwFirst, DWORD_PTR dwSecond)
{
    return UpdateSpots((IGObj*)dwSecond, (IGObj*)dwFirst);
}

// sub_927A30 (C129)
int CBasicQuest::CallSlot61(IGObj* pPlayer)
{
    return StartQuest(pPlayer);
}

// sub_9286B0 (C129)
int CBasicQuest::CallSlot65(DWORD_PTR dwNPC, IGObj* pPlayer)
{
    return PayQuest(pPlayer, (IGObj*)dwNPC, 1);
}

// sub_928780
int CBasicQuest::CallSlot59(DWORD_PTR dwValue)
{
    return HasReward((IGObj*)dwValue);
}

// sub_928790
INT_PTR CBasicQuest::CallSlot63(DWORD_PTR dwValue)
{
    return DropQuest((IGObj*)dwValue, 0);
}

// Obj::GetField_0x308 (0x9287A0)
sQuestCondition* CBasicQuest::Get308() const
{
    return m_pCondition;
}

// Obj::GetField_0x300 (0x9287B0)
DWORD CBasicQuest::Get300() const
{
    return m_bReady;
}

// sub_91B9E0. +31 stays as it is.
sQuestMission12::sQuestMission12()
{
    m_by1B = 3;
    m_by1C = 3;
    m_dw15 = 0;
    m_by19 = 0;
    m_by1A = 0;
    m_byCount = 0;
    *(DWORD*)&m_ab1E[0] = 0;
    *(WORD*)&m_ab1E[4] = 0;
    m_by24 = 2;
    m_by35 = 0;
    m_dw36 = 1;
}

// sub_AD0840.
sQuestWorldLayer g_aBaekryoung17WorldLayer[BAEKRYOUNG17_WORLD_LAYER_COUNT];

// ---------------------------------------------------------------------------------------------
// Chunk 59

// 0xD6750C
std::vector<CQuestBase*> g_vecBasicQuest;

// sub_9186A0
int BasicQuest_GetCount()
{
    return (int)g_vecBasicQuest.size();
}

// sub_9154E0: the code names as C strings (the short-string buffer below 16 characters).
bool QuestEntry_LessByLevel(CQuestBase* pA, CQuestBase* pB)
{
    BYTE byLevelA = (BYTE)g_pEventGameServer->GetQuestLevelByCodeName(pA->m_strCodeName.c_str());
    BYTE byLevelB = (BYTE)g_pEventGameServer->GetQuestLevelByCodeName(pB->m_strCodeName.c_str());
    return byLevelA < byLevelB;
}

// sub_915530: the result WORD of slot 140 starts at 0.
void QuestScript_RemoveItems(DWORD_PTR dwItem, IGObj* pObj)
{
    DWORD dwResult = 0;
    INT_PTR nResult = pObj->InquireSameItem(0, dwItem, 1, (DWORD)-1, 1);
    for (INT_PTR nCount = nResult; nResult; nCount = nResult)
    {
        int nSlot = pObj->InquireSameItem(0, dwItem, 0, (DWORD)-1, 1);
        nResult = pObj->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult,
                                    0, 0);
        if ((WORD)dwResult != 1)
            break;
        nResult = pObj->InquireSameItem(0, dwItem, 1, (DWORD)-1, 1);
    }
}

// ---------------------------------------------------------------------------------------------
// C141: the quest script registry (0x915470 .. 0x916A30).

// 0xC826F8
Quest::CGameServer* g_pQuestListGameServer = NULL;

// sub_9155B0. The two tests read the settings the server's slots 38 / 39 return.
void QuestScripts_RegisterEvents(Quest::CGameServer* pServer)
{
    // In the original binary, slot 38 returned &g_fExpRatio (0xC82518) and +0x4C was
    // g_bWinterEvent2009 (0xC82564). Here the settings are separate globals (GameTime.h),
    // so read g_bWinterEvent2009 directly instead of offsetting from &g_fExpRatio.
    g_vecBasicQuest.push_back(&g_QEV_GUILD_SUPPORT);
    g_vecBasicQuest.push_back(&g_QEV_PANDORA_BOX_100LV);
    g_vecBasicQuest.push_back(&g_QEV_CHINS_COURAGE_BOX);
    g_vecBasicQuest.push_back(&g_QEV_CHINS_TRIAL_BOX);
    g_vecBasicQuest.push_back(&g_QEV_CHINS_CHALLENGE_BOX);
    g_vecBasicQuest.push_back(&g_QEV_CHINS_HERO_BOX);
    if (pServer->GetShardInfo()->bFlagEvent == 1)
        g_vecBasicQuest.push_back(&g_QEV_CH_EVENT_KISAENG_081201);
    if (g_bWinterEvent2009 == 1)
        g_vecBasicQuest.push_back(&g_QEV_WINTER_EVENT_2009);
}

// sub_915680.
void QuestScripts_RegisterObjects()
{
    g_vecBasicQuest.push_back(&g_QEVENT_GUIDE);                              // 0xD2EB44
    g_vecBasicQuest.push_back(&g_QSP_ALL_POTION_3);                          // 0xD2F040
    g_vecBasicQuest.push_back(&g_QNO_CH_PRIEST_1);                           // 0xD31FD8
    g_vecBasicQuest.push_back(&g_QNO_CH_SHAMAN_1);                           // 0xD32550
    g_vecBasicQuest.push_back(&g_QNO_CH_POTION_2);                           // 0xD2FEC8
    g_vecBasicQuest.push_back(&g_QNO_CH_SHAMAN_2);                           // 0xD309B8
    g_vecBasicQuest.push_back(&g_QNO_CH_POTION_4);                           // 0xD2F3D8
    g_vecBasicQuest.push_back(&g_QNO_CH_LOTTERY_1);                          // 0xD30F30
    g_vecBasicQuest.push_back(&g_QNO_CH_POTION_5);                           // 0xD2F950
    g_vecBasicQuest.push_back(&g_QNO_CH_EUROPE_3);                           // 0xD30440
    g_vecBasicQuest.push_back(&g_QNO_CH_BIGMAN_1);                           // 0xD31A20
    g_vecBasicQuest.push_back(&g_QNO_CH_LOTTERY_2);                          // 0xD314A8
    g_vecBasicQuest.push_back(&g_QNO_WC_SMITH_3);                            // 0xD340A8
    g_vecBasicQuest.push_back(&g_QNO_WC_SOLDIER_EA2_3);                      // 0xD32AC8
    g_vecBasicQuest.push_back(&g_QNO_WC_WAREHOUSE_W_2);                      // 0xD335B8
    g_vecBasicQuest.push_back(&g_QNO_WC_POTION_3);                           // 0xD33B30
    g_vecBasicQuest.push_back(&g_QNO_WC_POTION_4);                           // 0xD34B98
    g_vecBasicQuest.push_back(&g_QNO_WC_ACCESSORY_3);                        // 0xD33040
    g_vecBasicQuest.push_back(&g_QNO_WC_WAREHOUSE_W_3);                      // 0xD34620
    g_vecBasicQuest.push_back(&g_QNO_WC_ARMOR_1);                            // 0xD35110
    g_vecBasicQuest.push_back(&g_QNO_WC_PRIEST1_1);                          // 0xD35688
    g_vecBasicQuest.push_back(&g_QNO_WC_SOLDIER_SO_1);                       // 0xD35CE0
    g_vecBasicQuest.push_back(&g_QNO_WC_PRIEST3_1);                          // 0xD35C00
    g_vecBasicQuest.push_back(&g_QNO_KT_SMITH_2);                            // 0xD3AB50
    g_vecBasicQuest.push_back(&g_QNO_KT_ACCESSORY_2);                        // 0xD39AE8
    g_vecBasicQuest.push_back(&g_QNO_KT_SMITH_3);                            // 0xD3B0C8
    g_vecBasicQuest.push_back(&g_QNO_KT_ACCESSORY_3);                        // 0xD3A060
    g_vecBasicQuest.push_back(&g_QNO_KT_HORSE_1);                            // 0xD3A5D8
    g_vecBasicQuest.push_back(&g_QSP_ALL_POTION_1);                          // 0xD2EB78
    g_vecBasicQuest.push_back(&g_QNO_RM_FLYSHIP2_2);                         // 0xD369B0
    g_vecBasicQuest.push_back(&g_QNO_RM_FLYSHIP1_2);                         // 0xD35EC0
    g_vecBasicQuest.push_back(&g_QNO_RM_FLYSHIP1_3);                         // 0xD36438
    g_vecBasicQuest.push_back(&g_QNO_RM_SLAVE1_3);                           // 0xD38FF8
    g_vecBasicQuest.push_back(&g_QNO_RM_SLAVE2_2);                           // 0xD39570
    g_vecBasicQuest.push_back(&g_QNO_RM_OLDWOMAN_2);                         // 0xD36F28
    g_vecBasicQuest.push_back(&g_QNO_RM_OLDWOMAN_3);                         // 0xD374A0
    g_vecBasicQuest.push_back(&g_QNO_RM_OLDWOMAN_4);                         // 0xD37A18
    g_vecBasicQuest.push_back(&g_QNO_RM_OLDWOMAN_5);                         // 0xD37F90
    g_vecBasicQuest.push_back(&g_QNO_RM_OLDWOMAN_6);                         // 0xD38508
    g_vecBasicQuest.push_back(&g_QNO_RM_OLDWOMAN_7);                         // 0xD38A80
    g_vecBasicQuest.push_back(&g_QSP_ALL_POTION_2);                          // 0xD2EEC8
    g_vecBasicQuest.push_back(&g_QNO_EU_CONS_2);                             // 0xD3B640
    g_vecBasicQuest.push_back(&g_QNO_EU_CONS_3_1);                           // 0xD3BBB8
    g_vecBasicQuest.push_back(&g_QNO_EU_CONS_4);                             // 0xD3C130
    g_vecBasicQuest.push_back(&g_QNO_EU_CONS_6);                             // 0xD3C6A8
    g_vecBasicQuest.push_back(&g_QNO_EU_CONS_7);                             // 0xD3CC20
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_1);                           // 0xD3D198
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_2);                           // 0xD3D710
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_3);                           // 0xD3DC88
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_4);                           // 0xD3E200
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_5);                           // 0xD3E778
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_8);                           // 0xD3ECF0
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_9);                           // 0xD3F268
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_11);                          // 0xD3F7E0
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_11_1);                        // 0xD3FD58
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_12);                          // 0xD402D0
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_14);                          // 0xD40848
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_14_1);                        // 0xD40DC0
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_15);                          // 0xD41338
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_17);                          // 0xD418B0
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_17_1);                        // 0xD41E28
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_19);                          // 0xD423A0
    g_vecBasicQuest.push_back(&g_QNO_EU_EASTEU_21);                          // 0xD42918
    g_vecBasicQuest.push_back(&g_QNO_CA_HORSE_3);                            // 0xD42E90
    g_vecBasicQuest.push_back(&g_QNO_EU_ADVENTURER_1);                       // 0xD43408
    g_vecBasicQuest.push_back(&g_QNO_EU_FERRY2_1);                           // 0xD43980
    g_vecBasicQuest.push_back(&g_QNO_EU_GENERAL_1);                          // 0xD43EF8
    g_vecBasicQuest.push_back(&g_QNO_EU_GENERAL_2);                          // 0xD44470
    g_vecBasicQuest.push_back(&g_QNO_EU_IVY_1);                              // 0xD449E8
    g_vecBasicQuest.push_back(&g_QNO_EU_IVY_2);                              // 0xD44F60
    g_vecBasicQuest.push_back(&g_QNO_EU_IVY_3);                              // 0xD454D8
    g_vecBasicQuest.push_back(&g_QNO_EU_WITCH_1);                            // 0xD45A50
    g_vecBasicQuest.push_back(&g_QNO_EU_WITCH_1_1);                          // 0xD45FC8
    g_vecBasicQuest.push_back(&g_QNO_CA_GORIA_2);                            // 0xD46540
    g_vecBasicQuest.push_back(&g_QNO_CA_GORIA_3);                            // 0xD46AB8
    g_vecBasicQuest.push_back(&g_QNO_CA_GORIA_6);                            // 0xD47030
    g_vecBasicQuest.push_back(&g_QNO_CA_GORIA_7);                            // 0xD475A8
    g_vecBasicQuest.push_back(&g_QNO_CA_THIEF_2);                            // 0xD47B20
    g_vecBasicQuest.push_back(&g_QNO_CA_THIEF_4);                            // 0xD48098
    g_vecBasicQuest.push_back(&g_QNO_CA_THIEF_5);                            // 0xD48610
    g_vecBasicQuest.push_back(&g_QNO_CA_TREASURE_4);                         // 0xD48B88
    g_vecBasicQuest.push_back(&g_QNO_CA_TREASURE_5);                         // 0xD49100
    g_vecBasicQuest.push_back(&g_QNO_CA_WAREHOUSE_1);                        // 0xD49678
    g_vecBasicQuest.push_back(&g_QNO_CA_WAREHOUSE_2);                        // 0xD49BF0
    g_vecBasicQuest.push_back(&g_QNO_CA_WAREHOUSE_3);                        // 0xD4A168
    g_vecBasicQuest.push_back(&g_QNO_CA_WAREHOUSE_4);                        // 0xD4A6E0
    g_vecBasicQuest.push_back(&g_QNO_EU_CONS_11);                            // 0xD4AC58
    g_vecBasicQuest.push_back(&g_QNO_TQ_FINDTHIEF_1);                        // 0xD4EDF8
    g_vecBasicQuest.push_back(&g_QNO_TQ_FINDTHIEF_2);                        // 0xD4F370
    g_vecBasicQuest.push_back(&g_QNO_TQ_GENERALORDER_1);                     // 0xD4F8E8
    g_vecBasicQuest.push_back(&g_QNO_TQ_GENERALORDER_4);                     // 0xD4FE60
    g_vecBasicQuest.push_back(&g_QNO_TQ_ORNAMENT_2);                         // 0xD503D8
    g_vecBasicQuest.push_back(&g_QNO_TQ_ORNAMENT_3);                         // 0xD50950
    g_vecBasicQuest.push_back(&g_QNO_TQ_ORNAMENT_4);                         // 0xD50EC8
    g_vecBasicQuest.push_back(&g_QNO_TQ_STONEBOARD_1);                       // 0xD51440
    g_vecBasicQuest.push_back(&g_QNO_TQ_STONEBOARD_2);                       // 0xD519B8
    g_vecBasicQuest.push_back(&g_QNO_TQ_STONEBOARD_4);                       // 0xD51F30
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_2);                       // 0xD524A8
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_4);                       // 0xD52A20
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_5);                       // 0xD52F98
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_6);                       // 0xD53510
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_9);                       // 0xD53A88
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_10);                      // 0xD54000
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_11);                      // 0xD54578
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_12);                      // 0xD54AF0
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_13);                      // 0xD55068
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_14);                      // 0xD555E0
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_15);                      // 0xD55B58
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_16);                      // 0xD560D0
    g_vecBasicQuest.push_back(&g_QNO_TQ_BAEKRYOUNG_17);                      // 0xD56648
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_1);                           // 0xD56BC0
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_2);                           // 0xD57138
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_3);                           // 0xD576B0
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_3_1);                         // 0xD57C28
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_4);                           // 0xD581A0
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_4_1);                         // 0xD58718
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_5);                           // 0xD58C90
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_1_6);                           // 0xD59208
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_1);                           // 0xD59780
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_2);                           // 0xD59CF8
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_3);                           // 0xD5A270
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_3_1);                         // 0xD5A7E8
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_4);                           // 0xD5AD60
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_4_1);                         // 0xD5B2D8
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_5);                           // 0xD5B850
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_1_6);                           // 0xD5BDC8
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_2_1);                           // 0xD5C340
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_2_2);                           // 0xD5C8B8
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_2_3);                           // 0xD5CE30
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_2_4);                           // 0xD5D3A8
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_2_5);                           // 0xD5D920
    g_vecBasicQuest.push_back(&g_QNO_CH_HWAN_2_6);                           // 0xD5DE98
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_2_1);                           // 0xD5E410
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_2_2);                           // 0xD5E988
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_2_3);                           // 0xD5EF00
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_2_4);                           // 0xD5F478
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_2_5);                           // 0xD5F9F0
    g_vecBasicQuest.push_back(&g_QNO_EU_HWAN_2_6);                           // 0xD5FF68
    g_vecBasicQuest.push_back(&g_QNO_RM_MEETROC_1);                          // 0xD604E0
    g_vecBasicQuest.push_back(&g_QNO_RM_MEETROC_2);                          // 0xD60A58
    g_vecBasicQuest.push_back(&g_QNO_RM_MEETROC_6);                          // 0xD60FD0
    g_vecBasicQuest.push_back(&g_QNO_RM_MEETROC_ECT_1);                      // 0xD61548
    g_vecBasicQuest.push_back(&g_QNO_RM_MEETROC_ECT_2);                      // 0xD61AC0
    g_vecBasicQuest.push_back(&g_QNO_RM_MEETROC_ECT_3);                      // 0xD62038
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_1);                          // 0xD625B0
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_2);                          // 0xD62B28
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_3);                          // 0xD630A0
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_4);                          // 0xD63618
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_5);                          // 0xD63B90
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_6);                          // 0xD64108
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_7);                          // 0xD64680
    g_vecBasicQuest.push_back(&g_QNO_RM_ARCHEMY_8);                          // 0xD64BF8
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_0);                           // 0xD25780
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_1);                           // 0xD25D00
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_2);                           // 0xD26280
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_3);                           // 0xD26800
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_4);                           // 0xD26D80
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_5);                           // 0xD272F8
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_6);                           // 0xD27870
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_7);                           // 0xD27DE8
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_8);                           // 0xD28360
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_9);                           // 0xD288D8
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_10);                          // 0xD28E50
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_11);                          // 0xD293C8
    g_vecBasicQuest.push_back(&g_QEV_ALL_BASIC_12);                          // 0xD29940
    g_vecBasicQuest.push_back(&g_QNO_TRADE_CH_SPECIAL2_1);                   // 0xD4B1D0
    g_vecBasicQuest.push_back(&g_QNO_TRADE_WC_SPECIAL2_1);                   // 0xD4B748
    g_vecBasicQuest.push_back(&g_QNO_TRADE_TK_SPECIAL_1);                    // 0xD4BCC0
    g_vecBasicQuest.push_back(&g_QNO_TRADE_RM_SPECIAL_1);                    // 0xD4C238
    g_vecBasicQuest.push_back(&g_QNO_TRADE_AM_SPECIAL_1);                    // 0xD4C7B0
    g_vecBasicQuest.push_back(&g_QSP_CH_EXINVENTORY_1);                      // 0xD4CD28
    g_vecBasicQuest.push_back(&g_QSP_WC_EXINVENTORY_2);                      // 0xD4D2A0
    g_vecBasicQuest.push_back(&g_QSP_KT_EXINVENTORY_3);                      // 0xD4D818
    g_vecBasicQuest.push_back(&g_QSP_RM_EXINVENTORY_4);                      // 0xD4DD90
    g_vecBasicQuest.push_back(&g_QSP_EU_EXINVENTORY_1);                      // 0xD4E308
    g_vecBasicQuest.push_back(&g_QSP_CA_EXINVENTORY_2);                      // 0xD4E880
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_1);                           // 0xD29EB8
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_2);                           // 0xD2A430
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_3);                           // 0xD2A9A8
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_4);                           // 0xD2AF20
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_5);                           // 0xD2B498
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_7);                           // 0xD2BA10
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_1);                           // 0xD2BF88
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_2);                           // 0xD2C500
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_3);                           // 0xD2CA78
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_4);                           // 0xD2CFF0
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_5);                           // 0xD2D568
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_7);                           // 0xD2DAE0
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_CH_6);                           // 0xD2E058
    g_vecBasicQuest.push_back(&g_QTUTORIAL2_EU_6);                           // 0xD2E5D0
}

// sub_916330
BOOL QuestScripts_CreateQuest(const char* pszCodeName)
{
    g_vecBasicQuest.push_back(new CQuestAType(pszCodeName));
    return TRUE;
}

// sub_9163B0
BOOL QuestScripts_CreateEvent(const char* pszCodeName)
{
    g_vecBasicQuest.push_back(new CEventAType(pszCodeName));
    return TRUE;
}

// sub_916430. The names are copied (at(), a missing one throws) into a local vector first, the
// objects are made from the copy; the copy is emptied between the lists. BUG(GS-2030): the
// script hosts are locals of the function (both script states opened again, the old data leaks).
int QuestScripts_LoadLists(Quest::CGameServer* pServer)
{
    CEventScriptHost eventHost;
    EventScriptData_ResetListCounts();
    EventScript_LoadFiles();
    g_EventScriptState.DoString("EVENT_LIST()");
    int nCount = g_pEventScriptData->m_ListA.m_nCount;
    g_pEventListGameServer = pServer;
    std::vector<std::string> vecName;
    for (int i = 0; i < nCount; ++i)
        vecName.push_back(g_pEventScriptData->m_ListA.m_vecName.at(i));
    for (int i = 0; i < nCount; ++i)
        QuestScripts_CreateEvent(vecName.at(i).c_str());
    vecName.erase(vecName.begin(), vecName.end());
    CQuestScriptHost questHost;
    QuestScriptData_Reset();
    QuestScript_LoadFiles();
    g_QuestScriptState.DoString("QUEST_LIST()");
    nCount = g_pQuestScriptData->m_ListB.m_nCount;
    g_pQuestListGameServer = pServer;
    for (int i = 0; i < nCount; ++i)
        vecName.push_back(g_pQuestScriptData->m_ListB.m_vecName.at(i));
    for (int i = 0; i < nCount; ++i)
        QuestScripts_CreateQuest(vecName.at(i).c_str());
    vecName.erase(vecName.begin(), vecName.end());
    return 0;
}

// sub_916710. Every event list entry of the object's name calls slot 18 (all of them, not the
// first); the quest list stops at the first. The registration flag set by an event match is
// cleared only after a registration (it never carries over: an event match always registers).
std::vector<CQuestBase*>* QuestScripts_InitializeAll(Quest::CGameServer* pServer)
{
    BOOL bRegister = FALSE;
    CEventScriptHost eventHost;
    EventScriptData_ResetListCounts();
    EventScript_LoadFiles();
    g_EventScriptState.DoString("EVENT_LIST()");
    int nEvents = g_pEventScriptData->m_ListA.m_nCount;
    CQuestScriptHost questHost;
    QuestScriptData_Reset();
    QuestScript_LoadFiles();
    g_QuestScriptState.DoString("QUEST_LIST()");
    int nQuests = g_pQuestScriptData->m_ListB.m_nCount;
    for (size_t n = 0; n < g_vecBasicQuest.size(); ++n)
    {
        CQuestBase* pQuest = g_vecBasicQuest.at(n);
        if (!n)
            pQuest->Slot15();
        BOOL bEvent = FALSE;
        for (int i = 0; i < nEvents; ++i)
        {
            if (!strcmp(g_pEventScriptData->m_ListA.m_vecName.at(i).c_str(), pQuest->GetName()))
            {
                pQuest->Slot18(pQuest->GetName());
                bEvent = TRUE;
                bRegister = TRUE;
            }
        }
        BOOL bQuestList = FALSE;
        for (int i = 0; i < nQuests; ++i)
        {
            if (!strcmp(g_pQuestScriptData->m_ListB.m_vecName.at(i).c_str(), pQuest->GetName()))
            {
                bQuestList = TRUE;
                break;
            }
        }
        BOOL bDoRegister;
        if (bQuestList)
        {
            pQuest->Slot19();
            bDoRegister = TRUE;
        }
        else if (bEvent)
        {
            bDoRegister = bRegister;
        }
        else if (pQuest->Slot17())
        {
            bDoRegister = TRUE;
        }
        else
        {
            const char* pszName = pQuest->GetName();
            DWORD dwID = pQuest->GetID();
            pServer->Log(0x1000000, "quest initialize fail [%d][%s] : basic skill play", dwID,
                         pszName);
            bDoRegister = bRegister;
        }
        if (bDoRegister)
        {
            pServer->RegisterQuest(pQuest->GetID(), (DWORD_PTR)pQuest);
            const char* pszName = pQuest->GetName();
            DWORD dwID = pQuest->GetID();
            pServer->Log(0, "quest initialize [%d][%s]", dwID, pszName);
            bRegister = FALSE;
        }
    }
    return &g_vecBasicQuest;
}

// sub_915470. std::sort is the binary's sub_91B330 (VC8 std::_Sort with the element count). The
// handler is the .data object g_GetHaveQuestID: CGetHaveQuestID has the six slots of
// IQuestEventHandler (QuestManager.h) but is typed on its own (cast).
BYTE QuestScripts_Initialize()
{
    Quest::CGameServer* pServer = g_pQuestGameServer;
    g_pEventGameServer = g_pQuestGameServer;
    QuestScripts_RegisterEvents(pServer);
    QuestScripts_RegisterObjects();
    QuestScripts_LoadLists(pServer);
    QuestScripts_InitializeAll(pServer);
    std::sort(g_vecBasicQuest.begin(), g_vecBasicQuest.end(), QuestEntry_LessByLevel);
    pServer->SetQuestEventHandler((Quest::IQuestEventHandler*)(void*)&g_GetHaveQuestID);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 63x: the CBasicQuest slots (0x91E7F0 .. 0x9295F0)

namespace
{
// Reads the player's quest data / volatile handlers / menu context of the quest.
inline sBasicQuestData* QuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline sBasicQuestHandlers* QuestHandlers(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
}

inline sQuestMenuContext* MenuContext(IGObj* pPlayer)
{
    return (sQuestMenuContext*)pPlayer->GetMenuContext();
}

// The quest is in progress for the player (status 1, 7 or 8; three calls as in the binary).
inline BOOL IsQuestRunning(IGObj* pPlayer, DWORD dwQuestID)
{
    return pPlayer->GetQuestStatus(dwQuestID) == 1 || pPlayer->GetQuestStatus(dwQuestID) == 7 ||
           pPlayer->GetQuestStatus(dwQuestID) == 8;
}

// IGObj::ShowMenu of the quest (kind 4) with the text, the answer list and the NPC handler.
inline int ShowQuestMenu(IGObj* pPlayer, DWORD dwQuestID, DWORD_PTR dwText,
                         const char* const* ppszAnswer,
                         int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, dwText, (DWORD_PTR)ppszAnswer,
                             (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// The object row of a code name (the hash map lookup the binary inlines in places).
inline const RefObjCommon* FindRefObj(const char* pszCodeName)
{
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    if (!g_pGameReferenceData)
        BSAssertFail();
    return (const RefObjCommon*)g_pGameReferenceData->FindObjByCodeName(strCodeName);
}

// The gold of a reward capped as the quests cap it (0 .. 10000000).
inline int CapRewardGold(int nGold)
{
    if (nGold < 0)
        return 0;
    if (nGold >= 10000000)
        return 10000000;
    return nGold;
}
}  // namespace

// The map 0xD267F4 / 0xD26D74 (std::set<DWORD> of quest IDs; slots 80 / 81). Their static
// constructors / destructors are not identified yet.
std::set<DWORD> g_setQuestID7F4;
std::set<DWORD> g_setQuestIDD74;

// The map 0xD26274: the quest IDs registered at an item object (slot 89; CGetHaveQuestID::vf03,
// chunk 71). Static constructor / destructor not identified yet.
RefObjQuestIDMap g_mapRefObjItemQuestIDs;

// sub_91B950
sQuestCondition::sQuestCondition()
{
    m_dwFlags = 0;
    m_nMinLevel = 0;
    m_nTimeKind = 0;
    m_nRepeatMax = 0;
    m_nRepeatLeft = 0;
    m_nLastHour = 0;
    m_nTimeLimit = 0;
    m_byTimerKind = 0;
    m_by1D = 0;
    m_byGender = 0;
    m_byCountAchievement = 0;
    m_byJob = 0;
    m_bJobEqual = 0;
    m_byResetBlock = 0;
    m_dwPartyLevel = 0;
    m_byCountry = 3;
}

// The head of the slots that run a quest script function (inlined in the binary): the
// player, and the quest's NPC handlers (as many as the script data asks for).
void CBasicQuest::PrepareScriptData(IGObj* pPlayer, IGObj* pObj, int nKind)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_pObject = pObj;
    block.m_nKind = nKind;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
}

// "%s()" of the script function.
bool CBasicQuest::RunScript(int nFunc)
{
    char szText[0x100];
    StringCchPrintfA(szText, sizeof(szText), "%s()", m_apszScriptFunc[nFunc]);
    bool bResult = g_QuestScriptState.DoString(szText);
    if (!bResult)
        BSAssertFail();
    return bResult;
}

// "%s(%d,%d,\"%s\")" of the script function: the quest ID, the kind and the character name.
bool CBasicQuest::RunScript(int nFunc, int nKind, IGObj* pObj)
{
    char szText[0x100];
    StringCchPrintfA(szText, sizeof(szText), "%s(%d,%d,\"%s\")", m_apszScriptFunc[nFunc], m_dwID,
                     nKind, pObj->GetCharName());
    bool bResult = g_QuestScriptState.DoString(szText);
    if (!bResult)
        BSAssertFail();
    return bResult;
}

// The deletion loop the quest slots repeat: the total count, then stack after stack.
BOOL CBasicQuest::DeleteItemStacks(IGObj* pPlayer, const char* pszCodeName, DWORD dwArg6)
{
    DWORD_PTR dwCode = (DWORD_PTR)pszCodeName;
    for (int nTotal = pPlayer->InquireSameItem(0, dwCode, 2, (DWORD)-1, 1); nTotal > 0; )
    {
        int nCount = pPlayer->InquireSameItem(0, dwCode, 1, (DWORD)-1, 1);
        if (!nCount)
            break;
        int nSlot = pPlayer->InquireSameItem(0, dwCode, 0, (DWORD)-1, 1);
        DWORD dwResult = 0;
        pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult, 0, dwArg6);
        if ((WORD)dwResult != 1)
            return FALSE;
        nTotal -= nCount;
    }
    return TRUE;
}

// The NPC index loop of slots 22 / 85 (CompareStringA, case-insensitive, user locale).
int CBasicQuest::FindNPCIndex(IGObj* pNPC)
{
    int i = 0;
    for (; i < m_pNPCList->m_nCount; ++i)
    {
        const char* pszName = m_pNPCList->m_apszNPC[i];
        const char* pszCode = pNPC->GetCodeName();
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode,
                           lstrlenA(pszCode), pszName, lstrlenA(pszName)) == CSTR_EQUAL)
            break;
    }
    return i;
}

// The player event handlers of the missions (the switch slots 58 and 61 share; slot 61 also
// marks the dialog missions in the quest data). The kinds 4, 9 and 10 register nothing; the
// kinds 5, 7 and unknown ones assert.
void CBasicQuest::RegisterMissionHandlers(IGObj* pPlayer, sBasicQuestHandlers* pHandlers,
                                          sBasicQuestData* pData, BOOL bMarkMissions)
{
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it)
    {
        switch ((*it)->m_dw09)
        {
        case QUEST_MISSION_GATHER_FROM_MONSTER:
        {
            DWORD_PTR dw04 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 4);
            DWORD_PTR dw09 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 9);
            DWORD_PTR dw15 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 15);
            DWORD_PTR dw21 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 21);
            DWORD_PTR dw32 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 32);
            DWORD_PTR dw33 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 33);
            DWORD_PTR dw59 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 59);
            if (dw04 && dw09 && dw15 && dw21 && dw32 && dw33 && dw59)
            {
                pHandlers->m_dwEvent04 = dw04;
                pHandlers->m_dwEvent09 = dw09;
                pHandlers->m_dwEvent15 = dw15;
                pHandlers->m_dwEvent21 = dw21;
                pHandlers->m_dwEvent32 = dw32;
                pHandlers->m_dwEvent33 = dw33;
                pHandlers->m_dwEvent59 = dw59;
            }
            break;
        }
        case QUEST_MISSION_KILL_MONSTER:
        {
            DWORD_PTR dw04 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 4);
            if (dw04)
                pHandlers->m_dwEvent04 = dw04;
            break;
        }
        case QUEST_MISSION_DELIVER_ITEM:
        {
            DWORD_PTR dw21 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 21);
            if (dw21)
                pHandlers->m_dwEvent21 = dw21;
            break;
        }
        case QUEST_MISSION_GATHER_FROM_NPC:
        case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
        case QUEST_MISSION_CHANGE_ITEM:
            break;
        case QUEST_MISSION_DIALOG:
            if (bMarkMissions)
                pData->m_byMissionMask |= (BYTE)(1 << (*it)->m_by08);
            break;
        case QUEST_MISSION_CATCH_MONSTER:
        {
            DWORD_PTR dw25 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 25);
            DWORD_PTR dw29 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 29);
            DWORD_PTR dw30 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 30);
            if (dw25 && dw29 && dw30)
            {
                pHandlers->m_dwEvent25 = dw25;
                pHandlers->m_dwEvent29 = dw29;
                pHandlers->m_dwEvent30 = dw30;
            }
            break;
        }
        case QUEST_MISSION_TIME_CHECK:
            pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
            break;
        case QUEST_MISSION_KILL_PLAYER:
        {
            DWORD_PTR dw53 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 53);
            if (dw53)
                pHandlers->m_dwEvent53 = dw53;
            break;
        }
        case QUEST_MISSION_TALISMAN:
            pHandlers->m_dwEvent61 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 61);
            break;
        default:
            BSAssertFail();
            break;
        }
    }
}

// vf17: the binary keeps the eax of the failed checks (0) and of the last line (1).
int CBasicQuest::Slot17()
{
    m_dwID = g_pEventGameServer->GetQuestIDByCodeName(CodeName());
    if (!m_dwID)
        return 0;
    // nullsub_1 (an empty trace call)
    m_pCondition = new sQuestCondition;
    m_pNPCList = new sQuestNPCList;
    if (m_pNPCList)
    {
        m_pNPCList->m_dwFlags = 0;
        m_pNPCList->m_nCount = 0;
    }
    m_pCatchMonster = new sQuestCatchMonster;
    if (m_pCatchMonster)
    {
        m_pCatchMonster->m_dwRefObjID = 0;
        m_pCatchMonster->m_dwAI = 0;
        m_pCatchMonster->m_byLevel = 0;
        m_pCatchMonster->m_byArg = 0;
    }
    if (!SetupConfig())
    {
        BSAssertFail();
        g_pEventGameServer->Log(0x2000000, "Quest SetupConfig fail : %d", m_dwID);
        return 0;
    }
    if (!SetupMissionHandlers(TRUE))
        return 0;
    return FinishSetup();
}

// vf19: slot 17 with the missions of the code name (sub_929660) instead of SetupConfig; the
// script data gets the quest ID first.
int CBasicQuest::Slot19()
{
    m_dwID = g_pEventGameServer->GetQuestIDByCodeName(CodeName());
    g_pQuestScriptData->m_Block.m_dwQuestID = m_dwID;
    if (!m_dwID)
        return 0;
    m_pCondition = new sQuestCondition;
    m_pNPCList = new sQuestNPCList;
    if (m_pNPCList)
    {
        m_pNPCList->m_dwFlags = 0;
        m_pNPCList->m_nCount = 0;
    }
    m_pCatchMonster = new sQuestCatchMonster;
    if (m_pCatchMonster)
    {
        m_pCatchMonster->m_dwRefObjID = 0;
        m_pCatchMonster->m_dwAI = 0;
        m_pCatchMonster->m_byLevel = 0;
        m_pCatchMonster->m_byArg = 0;
    }
    BuildMissions(CodeName());
    if (!SetupMissionHandlers(FALSE))
        return 0;
    return FinishSetup();
}

// The mission loop of slots 17 / 19 (inlined in both; bInit: slot 17's variant, which knows
// no talisman missions and reports a sellable deliver item differently). Every code name must
// be a reference object; the monsters are registered (slot 78), the items too (slot 89), and
// the static handler of the kind is pushed. FALSE (logged / asserted) on the first failure.
BOOL CBasicQuest::SetupMissionHandlers(BOOL bInit)
{
    int nMission = 0;
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = *it;
        switch (pHead->m_dw09)
        {
        case QUEST_MISSION_GATHER_FROM_MONSTER:
        {
            sQuestMission1* pMission = (sQuestMission1*)pHead;
            for (int i = 0; i < pMission->m_nMonsterCount; ++i)
            {
                const char* pszMob = (const char*)pMission->m_adwMonster[i];
                if (!g_pEventGameServer->IsRefObjCodeName(pszMob))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(0x2000000, "false codename[ MONSTER] in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pszMob);
                    return FALSE;
                }
                if (!RegisterAtMob(nMission, i))
                {
                    BSAssertFail();
                    return FALSE;
                }
            }
            const char* pszItem = (const char*)pMission->m_dwItemCodeName;
            if (!g_pEventGameServer->IsRefObjCodeName(pszItem))
            {
                BSAssertFail();
                g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                        CodeName(), m_dwID, pszItem);
                return FALSE;
            }
            if (!RegisterAtItem(pszItem))
            {
                BSAssertFail();
                return FALSE;
            }
            m_vecMissionHandler.push_back(&g_MissionGatherItemFromMonster);
            break;
        }
        case QUEST_MISSION_KILL_MONSTER:
        {
            sQuestMission2* pMission = (sQuestMission2*)pHead;
            for (int i = 0; i < pMission->m_nMonsterCount; ++i)
            {
                const char* pszMob = (const char*)pMission->m_adwMonster[i];
                if (!g_pEventGameServer->IsRefObjCodeName(pszMob))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(0x2000000, "false codename[ MONSTER] in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pszMob);
                    return FALSE;
                }
                if (!RegisterAtMob(nMission, i))
                {
                    BSAssertFail();
                    return FALSE;
                }
            }
            m_vecMissionHandler.push_back(&g_MissionKillMonster);
            break;
        }
        case QUEST_MISSION_DELIVER_ITEM:
        {
            sQuestMission3* pMission = (sQuestMission3*)pHead;
            for (int i = 0; i < pMission->m_by19; ++i)
            {
                const char* pszItem = (const char*)pMission->m_adw42[i];
                if (!g_pEventGameServer->IsRefObjCodeName(pszItem))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pszItem);
                    return FALSE;
                }
                const RefObjCommon* pRef = FindRefObj(pszItem);
                if (bInit)
                {
                    // slot 17 reads the flags without a NULL check
                    if (pRef->Flags & 2)
                        g_pEventGameServer->Log(0x1000000,
                                                "codename[ ITEM] in Deliver Quest : %s[%d] -> %s can Sell",
                                                CodeName(), m_dwID, pszItem);
                }
                else
                {
                    if (!pRef)
                        BSAssertFail();
                    if (pRef->Flags & 2)
                    {
                        BSAssertFail();
                        g_pEventGameServer->Log(0x2000001, "[%s] Cannot sell DeliverItem[%s]",
                                                CodeName(), pszItem);
                    }
                }
                if (!RegisterAtItem(pszItem))
                {
                    BSAssertFail();
                    return FALSE;
                }
            }
            for (int i = 0; i < pMission->m_by6A; ++i)
            {
                const char* pszItem = (const char*)pMission->m_adw93[i];
                if (!g_pEventGameServer->IsRefObjCodeName(pszItem))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pszItem);
                    return FALSE;
                }
                const RefObjCommon* pRef = FindRefObj(pszItem);
                if (bInit)
                {
                    if (pRef->Flags & 2)
                        BSAssertFail();
                }
                else
                {
                    if (!pRef)
                        BSAssertFail();
                    if (pRef->Flags & 2)
                    {
                        BSAssertFail();
                        g_pEventGameServer->Log(0x2000001, "[%s] Cannot sell DeliverItem[%s]",
                                                CodeName(), pszItem);
                    }
                }
                if (!RegisterAtItem(pszItem))
                {
                    BSAssertFail();
                    return FALSE;
                }
            }
            m_vecMissionHandler.push_back(&g_MissionDeliverItem);
            break;
        }
        case QUEST_MISSION_GATHER_FROM_NPC:
        {
            sQuestMission4* pMission = (sQuestMission4*)pHead;
            for (int i = 0; i < (int)pMission->m_adw19[0]; ++i)
            {
                const char* pszItem = (const char*)pMission->m_adw45[i];
                if (!g_pEventGameServer->IsRefObjCodeName(pszItem))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pszItem);
                    return FALSE;
                }
                if (!RegisterAtItem(pszItem))
                {
                    BSAssertFail();
                    return FALSE;
                }
            }
            m_vecMissionHandler.push_back(&g_MissionGatherItemFromNpc);
            break;
        }
        case QUEST_MISSION_DIALOG:
            m_vecMissionHandler.push_back(&g_MissionDialog);
            break;
        case QUEST_MISSION_CATCH_MONSTER:
        {
            sQuestMission8* pMission = (sQuestMission8*)pHead;
            for (int i = 0; i < (int)pMission->m_adw19[0]; ++i)
            {
                const char* pszItem = (const char*)pMission->m_adw45[i];
                if (!g_pEventGameServer->IsRefObjCodeName(pszItem))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pszItem);
                    return FALSE;
                }
                if (!RegisterAtItem(pszItem))
                {
                    BSAssertFail();
                    return FALSE;
                }
            }
            if (pMission->m_by79 == 1 &&
                !g_pEventGameServer->IsRefObjCodeName((const char*)pMission->m_dw7A))
            {
                BSAssertFail();
                g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                        CodeName(), m_dwID, (const char*)pMission->m_dw7A);
                return FALSE;
            }
            m_vecMissionHandler.push_back(&g_MissionCatchMonster);
            break;
        }
        case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
            m_vecMissionHandler.push_back(&g_MissionDifferentQuestClear);
            break;
        case QUEST_MISSION_CHANGE_ITEM:
        {
            sQuestMission10* pMission = (sQuestMission10*)pHead;
            const char* pszItem = (const char*)pMission->m_dwItemCodeName;
            if (!g_pEventGameServer->IsRefObjCodeName(pszItem))
            {
                BSAssertFail();
                g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                        CodeName(), m_dwID, pszItem);
                return FALSE;
            }
            if (!RegisterAtItem(pszItem))
            {
                BSAssertFail();
                return FALSE;
            }
            const char* pszItem2 = (const char*)pMission->m_dwItem2CodeName;
            if (!g_pEventGameServer->IsRefObjCodeName(pszItem2))
            {
                BSAssertFail();
                g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                        CodeName(), m_dwID, pszItem2);
                return FALSE;
            }
            if (!RegisterAtItem(pszItem2))
            {
                BSAssertFail();
                return FALSE;
            }
            m_vecMissionHandler.push_back(&g_MissionChangeItem);
            break;
        }
        case QUEST_MISSION_TIME_CHECK:
            m_vecMissionHandler.push_back(&g_MissionTimeCheck);
            break;
        case QUEST_MISSION_KILL_PLAYER:
        {
            sQuestMission12* pMission = (sQuestMission12*)pHead;
            if (!pMission->m_dw31)
            {
                g_pEventGameServer->Log(0x2000000, "false KillPlayer count in Quest : %s[%d] -> %d",
                                        CodeName(), m_dwID, pMission->m_dw31);
                return FALSE;
            }
            AddToKillPlayerSet();
            m_vecMissionHandler.push_back(&g_MissionKillPlayer);
            break;
        }
        case QUEST_MISSION_TALISMAN:
            if (!bInit)
            {
                sQuestMission13* pMission = (sQuestMission13*)pHead;
                std::string strTheme(pMission->m_pszThemeCodeName);
                if (!g_pGameReferenceData)
                    BSAssertFail();
                if (!g_pGameReferenceData->FindCollectionBookTheme(strTheme))
                {
                    g_pEventGameServer->Log(0x2000000, "false Talisman Code in Quest : %s[%d] -> %s",
                                            CodeName(), m_dwID, pMission->m_pszThemeCodeName);
                    return FALSE;
                }
                m_vecMissionHandler.push_back(&g_MissionTalismanCollection);
                break;
            }
            // slot 17 knows no talisman missions
        default:
            BSAssertFail();
            break;
        }
    }
    return TRUE;
}

// The tail of slots 17 / 19: the rewards with a reputation go into the set 0xD26D74, the NPCs
// are set up, the repeat timer starts. 1.
int CBasicQuest::FinishSetup()
{
    for (RewardMap::iterator it = m_mapReward.begin(); it != m_mapReward.end(); ++it)
    {
        if (it->second->m_n30 > 0)
            AddToReputationSet();
    }
    SetupNPCs();
    if (m_pCondition->m_nRepeatMax > 0)
    {
        g_pEventGameServer->AddTimer(m_dwID, 5000);
        m_pCondition->m_nRepeatLeft = m_pCondition->m_nRepeatMax;
    }
    m_bReady = 1;
    return 1;
}

// vf04: the slot's eax is the one of slot 82 (jmp).
int CBasicQuest::Slot04()
{
    g_pEventGameServer->Log(0, "Quest Uninitialize: %s[%d]", CodeName(), m_dwID);
    for (int i = 0; i < m_pNPCList->m_nCount; ++i)
    {
        CGObjChar* pNPC = m_apNPC[i];
        if (!pNPC)
            continue;
        IGObj* pObj = pNPC;
        pObj->UnregisterEventHandler(m_adwNPCHandler01[i]);
        pObj->UnregisterEventHandler(m_adwNPCHandler10[i]);
        pObj->UnregisterEventHandler(m_adwNPCHandler11[i]);
        pObj->UnregisterEventHandler(m_adwNPCHandler60[i]);
    }
    Clear();
    return 0;
}

// vf82. The release order is the binary's: the mission heads (freed, not destroyed), the
// mission handlers (only emptied: they are the shared static objects of the mission kinds),
// the rewards, the value lists, four of the
// string vectors, the condition block, the NPC list and the catch block.
void CBasicQuest::Clear()
{
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it)
    {
        if (*it)
            operator delete(*it);
    }
    m_vecMission.clear();
    m_vecMissionHandler.clear();
    for (RewardMap::iterator it = m_mapReward.begin(); it != m_mapReward.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapReward.clear();
    for (ValueListMap::iterator it = m_mapValueList.begin(); it != m_mapValueList.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapValueList.clear();
    m_vecPreQuest.clear();
    m_vecMissionNPC.clear();
    m_vecNPC2.clear();
    m_vecAnyPreQuest.clear();
    if (m_pCondition)
        delete m_pCondition;
    // The NPC list and the catch block are freed but the pointers stay (the binary's).
    operator delete(m_pNPCList);
    operator delete(m_pCatchMonster);
}

// vf57: the binary leaves the quest in eax.
INT_PTR CBasicQuest::SetRewardKey(const sQuestReward* pReward)
{
    int i = 0;
    if (m_byRewardIndexCount)
    {
        m_byRewardKey = 0;
        do
        {
            m_byRewardKey |= (BYTE)(1 << (BYTE)pReward->m_adw00[i]);
            ++i;
        }
        while (i < m_byRewardIndexCount);
    }
    else
    {
        // without an index list the bits 0 .. m_dw484 - 1 are added (m_byRewardKey is not
        // cleared first)
        for (; i < (int)m_dw484; ++i)
            m_byRewardKey |= (BYTE)(1 << i);
    }
    return (INT_PTR)this;
}

// vf02: the binary returns nothing (eax is the slot's, or OutputDebugStringA's).
INT_PTR CBasicQuest::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer)
{
    IGObj* pObj = (IGObj*)dwArg1;
    IGObj* pOther = (IGObj*)dwPlayer;
    int nKind = (int)dwKind;
    switch (dwEvent)
    {
    case 1:  return OnEvent01(pObj, 1, nKind, pOther);
    case 2:  return OnEvent02(pObj, 2, nKind, pOther);
    case 4:  return OnEvent04(pObj, 4, nKind, pOther);
    case 5:  return OnEvent05(pObj, 5, nKind, pOther);
    case 6:  return OnEvent06(pObj, 6, nKind, pOther);
    case 7:  return OnEvent07(pObj, 7, nKind, pOther);
    case 8:  return OnEvent08(pObj, 8, nKind, pOther);
    case 9:  return OnEvent09(pObj, 9, nKind, pOther);
    case 10: return OnEvent10(pObj, 10, nKind, pOther);
    case 11: return OnEvent11(pObj, 11, nKind, pOther);
    case 12: return OnEvent12(pObj, 12, nKind, pOther);
    case 14: return OnEvent14(pObj, 14, nKind, pOther);
    case 15: return OnEvent15(pObj, 15, nKind, pOther);
    case 17: return OnEvent17(pObj, 17, nKind, pOther);
    case 20: return OnEvent20(pObj, 20, nKind, pOther);
    case 21: return OnEvent21(pObj, 21, nKind, pOther);
    case 23: return OnEvent23(pObj, 23, nKind, pOther);
    case 24: return OnEvent24(pObj, 24, nKind, pOther);
    case 25: return OnEvent25(pObj, 25, nKind, pOther);
    case 26: return OnEvent26(pObj, 26, nKind, pOther);
    case 27: return OnEvent27(pObj, 27, nKind, pOther);
    case 28: return OnEvent28(pObj, 28, nKind, pOther);
    case 29: return OnEvent29(pObj, 29, nKind, pOther);
    case 30: return OnEvent30(pObj, 30, nKind, pOther);
    case 32: return OnEvent32(pObj, 32, nKind, pOther);
    case 33: return OnEvent33(pObj, 33, nKind, pOther);
    case 38: return OnEvent38(pObj, 38, nKind, pOther);
    case 39: return OnEvent39(pObj, 39, nKind, pOther);
    case 40: return OnEvent40(pObj, 40, nKind, pOther);
    case 53: return OnEvent53(pObj, 53, nKind, pOther);
    case 54: return OnEvent54(pObj, 54, nKind, pOther);
    case 59: return OnEvent59(pObj, 59, nKind, pOther);
    case 60: return OnEvent60(pObj, 60, nKind, pOther);
    case 61: return OnEvent61(pObj, 61, nKind, pOther);
    default:
        BSAssertFail();
        StringCchPrintfA(g_szQuestDebugText, sizeof(g_szQuestDebugText),
                         "UNHANDLED QUEST EVENT!! EVENTID[%d]", dwEvent);
        OutputDebugStringA(g_szQuestDebugText);
        return 0;
    }
}

// vf21 (event 2: the hour changed). Real-time quests use the local hour, the others the game
// hour. The step 19 -> 20 (kind 1) or 3 -> 4 (kind 2) refills the repeat count. The binary
// returns nothing.
int CBasicQuest::OnEvent02(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)
{
    if (!m_bReady)
        return 0;
    int nHour;
    if (m_pCondition->m_dwFlags & 0x100000)
        nHour = CDateTime::GetCurrent().GetHour();
    else
        nHour = g_pEventGameServer->GetGameHour();
    if (m_pCondition->m_nLastHour == nHour)
        return 0;
    int nKindOfTime = m_pCondition->m_nTimeKind;
    if ((nKindOfTime == 1 && m_pCondition->m_nLastHour == 19 && nHour == 20) ||
        (nKindOfTime == 2 && m_pCondition->m_nLastHour == 3 && nHour == 4))
        m_pCondition->m_nRepeatLeft = m_pCondition->m_nRepeatMax;
    m_pCondition->m_nLastHour = nHour;
    return 0;
}

// vf85 (pNPC, event, kind, player): a deliver (3) or dialog (6) mission of the NPC the player
// talks to. A mission that counts either pays the quest (the mission's pay flag: the reward
// window flow of slot 65) or marks the quest started and refreshes the spots. 0 when a
// mission took the talk (or the NPC is not one of the quest's), 1 when none did.
int CBasicQuest::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pMenu = MenuContext(pPlayer);
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    int nNPC = FindNPCIndex(pNPC);
    if (nNPC >= m_pNPCList->m_nCount)
        return 0;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        BYTE byPay;
        if (pHead->m_dw09 == QUEST_MISSION_DELIVER_ITEM)
        {
            sQuestMission3* pMission = (sQuestMission3*)pHead;
            if (g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                                pNPC->GetCodeName()))
                continue;
            pMission->m_adw93[10] = m_adwNPCHandler01[nNPC];    // +0BB the NPC's handler
            if (!(*it)->OnEvent(pHead, pNPC, nEvent, nKind, pPlayer))
                goto NotCounted;
            byPay = pMission->m_by110;
        }
        else if (pHead->m_dw09 == QUEST_MISSION_DIALOG)
        {
            sQuestMission6* pMission = (sQuestMission6*)pHead;
            if (g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                                pNPC->GetCodeName()))
                continue;
            pMission->m_dw19 = m_adwNPCHandler01[pHead->m_by08 + 1];
            if (!(*it)->OnEvent(pHead, pNPC, nEvent, nKind, pPlayer))
                goto NotCounted;
            byPay = pMission->m_by6A;
        }
        else
        {
            continue;
        }
        if (byPay == 1)
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!PayQuest(pPlayer, pNPC, 1))
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", CodeName(),
                                        m_dwID, pPlayer->GetCharName());
                return 0;
            }
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            return 0;
        }
        pData->m_bStarted = 1;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        CheckComplete(pPlayer, 0, 1, NULL, 0);
        return 0;

NotCounted:
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage == 10 || dwPage == 9 || dwPage == 40)
                return 0;
        }
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        return 0;
    }
    return 1;
}

// vf22 (event 1, the talk: pNPC, event, the answer kind, player). A quest with a talk script
// function leaves the talk to the script. Else: the mission talks (slot 85), then the menu
// pages: 0 the offer / progress, 1 an accept answer, 2 the reward pages.
INT_PTR CBasicQuest::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_pObject = pNPC;
    block.m_nKind = nKind;
    for (int i = 0; i < 8; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 0)
    {
        RunScript(QUEST_SCRIPT_TALK, nKind, pNPC);
        return 0;
    }
    // the index of the NPC (the count when it is none: the handler read then is the first
    // entry of m_adwNPCHandler10, as in the binary)
    int nNPC = 0;
    if (m_pNPCList->m_nCount > 0)
        nNPC = FindNPCIndex(pNPC);
    DWORD_PTR dwHandler = m_adwNPCHandler01[nNPC];
    sQuestMenuContext* pMenu = MenuContext(pPlayer);
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    if (!OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return 0;
    if (nKind == 1)
    {
        UpdateSpots(pPlayer, pNPC);
        return 0;
    }
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (pMenu->m_dwPage != 1)
            {
                if (pMenu->m_dwPage == 2)
                {
                    pPlayer->TerminateMenu();
                    UpdateSpots(pPlayer, pNPC);
                }
                return 0;
            }
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkNoReward,
                                     &m_apszAnswer[0], 1, dwHandler);
            BYTE byKinds = GetMissionKinds(pPlayer);
            BYTE byDeliver = byKinds & 1;
            if ((byKinds & 1) || (byKinds & 0xA))
            {
                BYTE byResult = GiveMissionItems(pPlayer, (IGObj*)m_adwNPCHandler01[0],
                                                 byKinds);
                if (byResult == 1)
                {
                    if (byDeliver && m_pszChatDeliver)
                        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
                }
                else if (byResult == 2)
                {
                    return 0;
                }
            }
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkAccept,
                                 &m_apszAnswer[0], 1, dwHandler);
        }
        BOOL bPaid = FALSE;
        switch (pMenu->m_dwPage)
        {
        case 0:
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            break;
        case 2:
            if (m_pszChatDeliver)
                pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            break;
        case 3:
        {
            sBasicQuestData* pPayData = QuestData(pPlayer, m_dwID);
            if (pPayData)
            {
                pPayData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (PayQuest(pPlayer, pNPC, 1))
                    bPaid = TRUE;
                else
                    g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", CodeName(),
                                            m_dwID, pPlayer->GetCharName());
            }
            else
            {
                // %s for the code name (the binary formats it with %d).
                g_pEventGameServer->Log(0x2000000,
                                        "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                        CodeName(), m_dwID, pPlayer->GetCharName());
            }
            break;
        }
        default:
            break;
        }
        pPlayer->TerminateMenu();
        if (bPaid && m_dw48C)
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        UpdateSpots(pPlayer, pNPC);
        return 0;
    }
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
        {
            pMenu->m_dwPage = 2;
            return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkRepeat,
                                 &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkParty,
                                 &m_apszAnswer[0], 1, dwHandler);
        }
        if ((m_pCondition->m_dwFlags & 0x100000) &&
            m_by2D <= pPlayer->GetQuestAchievementCount(m_dwID))
        {
            pMenu->m_dwPage = 2;
            return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkRepeat,
                                 &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkStarted,
                                 &m_apszAnswer[1], 2, dwHandler);
        return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkProgress,
                             &m_apszAnswer[1], 2, dwHandler);
    }
    if (IsQuestRunning(pPlayer, m_dwID))
    {
        if (!HasReward(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkCannot,
                                 &m_apszAnswer[0], 1, dwHandler);
        }
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (CanPayQuest(pPlayer))
        {
            pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
            pMenu->m_dwPage = 3;
            return 0;
        }
        pMenu->m_dwPage = 0;
        return ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkFail, &m_apszAnswer[0], 1,
                             dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 2)
    {
        pMenu->m_dwPage = 3;
        pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    return 0;
}

// vf83 (player, NPC, the kinds of slot 84): the deliver items (kind 3, bit 1) and the gather
// items (kinds 4 / 8, bits 2 / 8) handed to the player. First a dry run (AddItem_EXT with the
// test flag 1) counts the stacks; when one fails or the free slots are fewer, the "OK" menu of
// m_pszTalkFail is shown and 2 returned. Then the items are given for real (a failure is
// asserted). Returns 0 without such missions, 1 when given. pNPC is the NPC's handler (slot 22
// passes m_adwNPCHandler01[0]).
BYTE CBasicQuest::GiveMissionItems(IGObj* pPlayer, IGObj* pNPC, BYTE byKinds)
{
    BYTE byResult = 0;
    BYTE byStacks = 0;
    DWORD dwResult = 0;
    unsigned int i = 0;
    while (i < m_vecMissionHandler.size())
    {
        sQuestMissionHead* pHead = m_vecMission.at(i);
        DWORD_PTR* pdwName = NULL;
        DWORD* pdwCount = NULL;
        int nCount = 0;
        if (pHead->m_dw09 == QUEST_MISSION_DELIVER_ITEM && (byKinds & 1))
        {
            sQuestMission3* pMission = (sQuestMission3*)pHead;
            if ((int)pMission->m_adw1A[0] <= 0)
            {
                ++i;
                continue;
            }
            pdwName = pMission->m_adw42;
            pdwCount = pMission->m_adw1A;
            nCount = pMission->m_by19;
        }
        else if (pHead->m_dw09 == QUEST_MISSION_GATHER_FROM_NPC && (byKinds & 2))
        {
            sQuestMission4* pMission = (sQuestMission4*)pHead;
            if ((int)pMission->m_adw19[1] <= 0)
            {
                ++i;
                continue;
            }
            pdwName = pMission->m_adw45;
            pdwCount = &pMission->m_adw19[1];
            nCount = (int)pMission->m_adw19[0];
        }
        else if (pHead->m_dw09 == QUEST_MISSION_CATCH_MONSTER && (byKinds & 8))
        {
            sQuestMission8* pMission = (sQuestMission8*)pHead;
            if ((int)pMission->m_adw19[1] <= 0)
            {
                ++i;
                continue;
            }
            pdwName = pMission->m_adw45;
            pdwCount = &pMission->m_adw19[1];
            nCount = (int)pMission->m_adw19[0];
        }
        else
        {
            ++i;
            continue;
        }
        byResult = 1;
        BOOL bFailed = FALSE;
        for (int n = 0; n < nCount; ++n)
        {
            pPlayer->AddItem_EXT(0, (const char*)pdwName[n], (int)pdwCount[n], &dwResult,
                                 0, 0, 1, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
            {
                bFailed = TRUE;
                break;
            }
            ++byStacks;
        }
        if (bFailed)
            byResult = 2;   // the dry run of this mission failed; the scan goes on
        ++i;
    }
    if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) < byStacks)
        goto Full;
    if (!byResult)
        return 0;
    if (byResult == 2)
        goto Full;
    for (i = 0; i < m_vecMissionHandler.size(); ++i)
    {
        sQuestMissionHead* pHead = m_vecMission.at(i);
        DWORD_PTR* pdwName = NULL;
        DWORD* pdwCount = NULL;
        int nCount = 0;
        if (pHead->m_dw09 == QUEST_MISSION_DELIVER_ITEM && (byKinds & 1))
        {
            sQuestMission3* pMission = (sQuestMission3*)pHead;
            pdwName = pMission->m_adw42;
            pdwCount = pMission->m_adw1A;
            nCount = pMission->m_by19;
        }
        else if (pHead->m_dw09 == QUEST_MISSION_GATHER_FROM_NPC && (byKinds & 2))
        {
            sQuestMission4* pMission = (sQuestMission4*)pHead;
            pdwName = pMission->m_adw45;
            pdwCount = &pMission->m_adw19[1];
            nCount = (int)pMission->m_adw19[0];
        }
        else if (pHead->m_dw09 == QUEST_MISSION_CATCH_MONSTER && (byKinds & 8))
        {
            sQuestMission8* pMission = (sQuestMission8*)pHead;
            pdwName = pMission->m_adw45;
            pdwCount = &pMission->m_adw19[1];
            nCount = (int)pMission->m_adw19[0];
        }
        else
        {
            continue;
        }
        for (int n = 0; n < nCount; ++n)
        {
            pPlayer->AddItem_EXT(0, (const char*)pdwName[n], (int)pdwCount[n], &dwResult,
                                 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
            {
                BSAssertFail();
                break;
            }
        }
    }
    return byResult;

Full:
    {
        const char* pszOK = "SN_TALK_COMMON_OK";
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail, (DWORD_PTR)&pszOK, 1,
                          (DWORD_PTR)pNPC, 0, 0);
    }
    return 2;
}

// vf84: pPlayer is not read. The binary's loop stops at the end of the handler vector.
BYTE CBasicQuest::GetMissionKinds(IGObj* pPlayer)
{
    BYTE byKinds = 0;
    for (unsigned int i = 0; i < m_vecMissionHandler.size(); ++i)
    {
        DWORD dwKind = m_vecMission.at(i)->m_dw09;
        if (dwKind == QUEST_MISSION_DELIVER_ITEM && !(byKinds & 1))
            byKinds |= 1;
        else if (dwKind == QUEST_MISSION_DIALOG && !(byKinds & 4))
            byKinds |= 4;
        else if (dwKind == QUEST_MISSION_GATHER_FROM_NPC && !(byKinds & 2))
            byKinds |= 2;
        else if (dwKind == QUEST_MISSION_CATCH_MONSTER && !(byKinds & 8))
            byKinds |= 8;
    }
    return byKinds;
}

// vf23 (event 5, the quest given: player = pOther). Kind 1 sets the status 5, kind 2 the
// status 4 (both need the quest data, else an assert ends the slot), kind 0 starts the quest
// and shows the accept text. Then a deliver / dialog / catch mission or m_byResetBlock resets
// the player's quest block. The binary's eax: the asserts' or the last call's.
INT_PTR CBasicQuest::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
    {
        BSAssertFail();
        return 0;
    }
    if (nKind == 1 || nKind == 2)
    {
        if (!pPlayer->GetQuestData(m_dwID))
        {
            BSAssertFail();
            return 0;
        }
        pPlayer->UpdateQuestStatus(m_dwID, nKind == 1 ? 5 : 4, 0, 1);
        pPlayer->SaveQuestNow(m_dwID);
    }
    else if (nKind == 0)
    {
        StartQuest(pPlayer);
        ShowQuestMenu(pPlayer, m_dwID, (DWORD_PTR)m_pszTalkAccept, &m_apszAnswer[0], 1,
                      m_adwNPCHandler01[0]);
    }
    if ((GetMissionKinds(pPlayer) & 1) || (GetMissionKinds(pPlayer) & 4))
    {
        pPlayer->ResetQuestBlock();
        return 0;
    }
    // without a reset the eax is the third mission-kind result (al; the upper bytes of slot
    // 84's eax are not set there)
    BYTE byKinds = GetMissionKinds(pPlayer);
    if ((byKinds & 8) || m_pCondition->m_byResetBlock == 1)
    {
        pPlayer->ResetQuestBlock();
        return 0;
    }
    return byKinds;
}

// vf24 (event 4, a monster killed: player = pObj). The result info of the quest is reset; a
// kill mission (2) that counts updates the contents and its result bit; the first gather
// mission (1) that counts updates the contents.
INT_PTR CBasicQuest::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    if (!CheckParty(pPlayer))
        return 0;
    BOOL bGathered = FALSE;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 == QUEST_MISSION_KILL_MONSTER)
        {
            if ((*it)->OnEvent(pHead, pPlayer, nEvent, nKind, pOther))
            {
                CheckComplete(pPlayer, 0, 1, NULL, 0);
                UpdateMissionResult(pPlayer, 4, pHead->m_by08, 1);
            }
        }
        if (m_vecMission.at(nMission)->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER && !bGathered)
        {
            if ((*it)->OnEvent(m_vecMission.at(nMission), pPlayer, nEvent, nKind, pOther))
            {
                CheckComplete(pPlayer, 0, 1, NULL, 0);
                bGathered = TRUE;
            }
        }
    }
    // eax: the address of the handler vector (left by the loop's bounds checks)
    return (INT_PTR)&m_vecMissionHandler;
}

// vf25 (event 53, a player killed: player = pObj): the kill-player missions (12).
INT_PTR CBasicQuest::OnEvent53(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    if (!CheckParty(pPlayer))
        return 0;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 != QUEST_MISSION_KILL_PLAYER)
            continue;
        if ((*it)->OnEvent(pHead, pPlayer, nEvent, nKind, pOther))
        {
            CheckComplete(pPlayer, 0, 1, NULL, 0);
            UpdateMissionResult(pPlayer, 53, pHead->m_by08, 1);
        }
    }
    // eax: the address of the handler vector (left by the loop's bounds checks)
    return (INT_PTR)&m_vecMissionHandler;
}

// vf26 (event 6, a monster drops: monster = pObj, player = pOther): every gather mission (1)
// whose monster is the dying one gets the event; a counted drop sets the mission's result
// bit, and without m_bOneKillPerEvent the slot ends there.
INT_PTR CBasicQuest::OnEvent06(IGObj* pMonster, int nEvent, int nKind, IGObj* pPlayer)
{
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER)
            continue;
        sQuestMission1* pMission = (sQuestMission1*)pHead;
        for (int i = 0; i < pMission->m_nMonsterCount; ++i)
        {
            if (g_pEventGameServer->CompareText(pMonster->GetCodeName(),
                                                (const char*)pMission->m_adwMonster[i]))
                continue;
            if (!(*it)->OnEvent(pHead, pMonster, nEvent, nKind, pPlayer))
                continue;
            UpdateMissionResult(pPlayer, 6, pHead->m_by08, 1);
            if (!m_bOneKillPerEvent)
                return 0;   // slot 88's eax (void; 0 here)
        }
    }
    // eax: the address of the handler vector (left by the loop's bounds checks)
    return (INT_PTR)&m_vecMissionHandler;
}

// vf27 (event 9, an item picked up: item = pOther): the first gather mission (1) of the item
// gets the event, then the contents; 0 otherwise.
INT_PTR CBasicQuest::OnEvent09(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem)
{
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER)
            continue;
        sQuestMission1* pMission = (sQuestMission1*)pHead;
        if (g_pEventGameServer->CompareText(pItem->GetCodeName(),
                                            (const char*)pMission->m_dwItemCodeName))
            continue;
        (*it)->OnEvent(pHead, pPlayer, nEvent, nKind, pItem);
        return CheckComplete(pPlayer, 0, 1, NULL, 0);
    }
    // eax: the address of the handler vector (left by the loop's bounds checks)
    return (INT_PTR)&m_vecMissionHandler;
}

// vf29 (event 8: player = pObj): the quest is dropped (slot 63 with 1); a ready quest updates
// the spots and gives a repeat back.
INT_PTR CBasicQuest::OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    INT_PTR nResult = DropQuest(pPlayer, 1);
    if (!m_bReady)
        return nResult;
    UpdateSpots(pPlayer, NULL);
    sQuestCondition* pCond = m_pCondition;
    if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
        ++pCond->m_nRepeatLeft;
    return (INT_PTR)pCond;
}

// vf30 (event 10: NPC = pObj, player = pOther): the spots.
INT_PTR CBasicQuest::OnEvent10(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (m_bReady)
        return UpdateSpots(pPlayer, pNPC);
    return 0;
}

// vf31 (event 11, the talk menu of the NPC: NPC = pObj, player = pOther): the quest's talk
// menu item is enabled (1) or disabled (0) for the player. The binary returns nothing.
int CBasicQuest::OnEvent11(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    if (g_pEventGameServer->GetShardInfo()->bTeenage == 1 && m_dw304 == 1)
    {
        pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID), 0);
        return 0;
    }
    std::string strNPC(m_pNPCList->m_apszNPC[0], strlen(m_pNPCList->m_apszNPC[0]));
    BOOL bBlocked = pPlayer->IsInteractionAble((DWORD_PTR)&strNPC) == 0;
    if (bBlocked)
    {
        pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID), 0);
        return 0;
    }
    DWORD dwEnable = 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (CanStart(pPlayer, pNPC, 1))
            dwEnable = 1;
    }
    else if (IsQuestRunning(pPlayer, m_dwID))
    {
        dwEnable = 1;
    }
    else if (pPlayer->GetQuestStatus(m_dwID) == 6 && !m_bRetryAfterDrop)
    {
        pPlayer->GetQuestData(m_dwID);
        pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
        pPlayer->SaveQuestNow(m_dwID);
        dwEnable = 1;
    }
    pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                dwEnable);
    return 0;
}

// vf32 (event 14, the second timer: player = pObj). A quest with the start script function
// (more than three functions) leaves the second to the script. Else the time limit counts
// down: every 10 seconds the time bar, at 0 the quest is dropped and the time-over chat sent.
INT_PTR CBasicQuest::OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pOther;
    block.m_pObject = pPlayer;
    block.m_nKind = nKind;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 3)
        return RunScript(QUEST_SCRIPT_START, nKind, pPlayer);   // DoString's eax (al)
    if (m_pCondition->m_nTimeLimit <= 0)
        return (INT_PTR)m_pCondition;    // eax: the condition block just read
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    if (pData->m_byRemainTime)
        --pData->m_byRemainTime;
    BYTE byRemain = pData->m_byRemainTime;
    if (byRemain)
    {
        int nSecond = byRemain % 60;
        if (!(nSecond % 10))
            pPlayer->UpdateQuestTimeLimit(m_dwID, byRemain / 60, nSecond, 0);
        return pPlayer->SaveQuestNow(m_dwID);
    }
    DropQuest(pPlayer, 0);
    UpdateSpots(pPlayer, NULL);
    return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatTimeOver, 1, 0);
}

// vf33 (event 15, an item used: item = pOther): every gather mission (1) and mission of kind 5
// whose item is the used one gets the event.
INT_PTR CBasicQuest::OnEvent15(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem)
{
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER &&
            m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_5)
            continue;
        // kind 5 keeps its item at the same offset as kind 1
        sQuestMission1* pMission = (sQuestMission1*)m_vecMission.at(nMission);
        const char* pszCode = pItem->GetCodeName();
        const char* pszItem = (const char*)pMission->m_dwItemCodeName;
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszItem, lstrlenA(pszItem),
                           pszCode, lstrlenA(pszCode)) == CSTR_EQUAL)
            (*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pItem);
    }
    // eax: the address of the handler vector (left by the loop's bounds checks)
    return (INT_PTR)&m_vecMissionHandler;
}

// vf34 (event 21, the contents: the code name = pOther).
int CBasicQuest::OnEvent21(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    return CheckComplete(pPlayer, 0, 0, (const char*)pOther, 0);
}

// vf36 (event 20, the block operation: player = pObj): a quest with deliver / dialog / catch
// missions in progress blocks 0x60000 once per dialog mission whose +0x11 is not 1; a quest
// with m_byBlockOperation blocks it always. A quest with such missions that is not in progress
// (or has no quest data) ends the slot before the m_byBlockOperation check (eax: the status
// byte / 0).
int CBasicQuest::OnEvent20(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    BYTE byDeliver = GetMissionKinds(pPlayer) & 1;
    BYTE byDialog = GetMissionKinds(pPlayer) & 4;
    BYTE byCatch = GetMissionKinds(pPlayer) & 8;
    if (byDeliver || byDialog || byCatch)
    {
        if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
        {
            BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
            if (byStatus != 8)
                return byStatus;
        }
        if (!pPlayer->GetQuestData(m_dwID))
            return 0;
        if (GetMissionKinds(pPlayer) & 4)
        {
            for (unsigned int i = 0; i < m_vecMissionHandler.size(); ++i)
            {
                if (m_vecMission.at(i)->m_dw11 != 1)
                    pPlayer->QB_ForceBlockOperation(0x60000);
            }
        }
    }
    if (m_byBlockOperation)
        pPlayer->QB_ForceBlockOperation(0x60000);
    return 0;
}

// vf40 (event 54: player = pObj): the event-54 script function ("%s()", more than one
// function). The script data gets the quest ID.
int CBasicQuest::OnEvent54(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_pObject = pOther;
    block.m_nKind = nKind;
    block.m_dwQuestID = m_dwID;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 1)
        return RunScript(QUEST_SCRIPT_EVENT54);     // DoString's eax (al)
    return 0;   // the binary's eax: the copy loop's pointer (not reproduced)
}

// vf43 (event 26: the object = pObj, player = pOther): the script function of index 1 with the
// kind and the object's name (more than one function).
INT_PTR CBasicQuest::OnEvent26(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    PrepareScriptData(pPlayer, pObj, nKind);
    if (m_nScriptFuncCount > 1)
        return RunScript(QUEST_SCRIPT_DROP, nKind, pObj);   // DoString's eax (al)
    return 0;   // the binary's eax: the copy loop's pointer (not reproduced)
}

// vf46 (the events 32, 33 and 59: player = pObj, the item = pOther): the contents of the item's
// code name. (The decompile shows the event number as the player: it takes the push of the 0
// fifth argument for an argument of GetCodeName; the asm reads the first argument.)
int CBasicQuest::OnEvent32(IGObj* pObj, int nEvent, int nKind, IGObj* pItem)
{
    const char* pszCode = pItem->GetCodeName();
    return CheckComplete(pObj, 0, 0, pszCode, 0);
}

// vf53 (event 60, the reward item chosen: the item ID = nKind, player = pOther): the item is
// marked in a choice reward (type 1); the scan ends at the first match (eax: the item). A node
// without item ends the scan (0); the end of the map leaves the map's address in eax.
INT_PTR CBasicQuest::OnEvent60(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestReward* pReward = GetReward(pPlayer);
    if (!pReward || pReward->m_byType != 1)
        return (INT_PTR)pReward;
    for (sQuestReward::ItemMap::iterator it = pReward->m_mapItem.begin();
         it != pReward->m_mapItem.end(); ++it)
    {
        sQuestRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        if ((DWORD)nKind == pItem->m_dwItemObjID)
        {
            pItem->m_dw08 = 1;
            return (INT_PTR)pItem;
        }
    }
    return (INT_PTR)&pReward->m_mapItem;
}

// vf54 (event 61, a talisman picked up: the item code name = pOther): the talisman missions
// (13) of the item's collection book theme get the event, then the contents.
INT_PTR CBasicQuest::OnEvent61(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    const char* pszSource = (const char*)pOther;
    std::string strCodeName(pszSource, strlen(pszSource));
    const RefCollectionBookItem* pItem = (const RefCollectionBookItem*)
        GetSingleton_CGameReferenceData()->FindQuestByName(strCodeName);
    strCodeName.clear();
    if (!pItem)
        return g_pEventGameServer->Log(0x2000000, "OnEVENT_TALISMANITEM_PICK : %d, %s", m_dwID,
                                       pszSource);
    RefCollectionBookTheme* pTheme =
        GetSingleton_CGameReferenceData()->FindCollectionBookThemeByID(pItem->ThemeID);
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 != QUEST_MISSION_TALISMAN)
            continue;
        sQuestMission13* pMission = (sQuestMission13*)m_vecMission.at(nMission);
        if (!g_pEventGameServer->CompareText(pTheme->CodeName.c_str(), pMission->m_pszThemeCodeName))
        {
            (*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pOther);
            return CheckComplete(pPlayer, 0, 1, NULL, 0);
        }
    }
    // eax: the end pointer of the handler vector (an empty vector with storage leaves its
    // _Mylast there; NULL here)
    return m_vecMissionHandler.empty()
               ? 0
               : (INT_PTR)(&m_vecMissionHandler.back() + 1);
}

// vf03: an accepted quest in progress with quest data resumes (slot 58). eax: the slot's or
// the last call's.
INT_PTR CBasicQuest::OnAccepted(CGObjPC* pPC)
{
    IGObj* pPlayer = pPC;
    if (!IsQuestRunning(pPlayer, m_dwID))
        return 0;
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    return ResumeQuest(pPlayer);
}

// vf86: the position of the object (operator new 0x0E) copied into the place when the
// region is a known one. The region map lookup is MapFindValue (sub_404CC0).
void CBasicQuest::GetObjPlace(IGObj* pObj, GOBJ_PLACE* pPlace)
{
    GOBJ_ENTRY_POINT* pPos = (GOBJ_ENTRY_POINT*)operator new(sizeof(GOBJ_ENTRY_POINT));
    pObj->GetPosInfo(pPos);
    if (!pPos)
    {
        operator delete(NULL);
        return;
    }
    if (MapFindValue(GetSingleton_CGameReferenceData()->GetRegionMap(),
                     (DWORD)pPos->wRegionID))
    {
        pPlace->wRegionID = pPos->wRegionID;
        pPlace->pos = pPos->vPos;
    }
    operator delete(pPos);
}

// vf87
int CBasicQuest::SendNpcChat(IGObj* pObj, DWORD dwArg1, DWORD dwArg2)
{
    return pObj->SendQuestNpcChat(dwArg1, dwArg2);
}

// vf88: the result info 2 when the mission's bit is set in the player's key, else 1 when
// forced. The binary returns the low byte of the last call (or of the quest data).
void CBasicQuest::UpdateMissionResult(IGObj* pPlayer, DWORD dwArg, BYTE byBit, int bForce)
{
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    if (!pData)
        return;
    if ((BYTE)(1 << byBit) & pData->m_byRewardKey)
        pPlayer->SetEventResultInfo(m_dwID, dwArg, 2);
    else if (bForce)
        pPlayer->SetEventResultInfo(m_dwID, dwArg, 1);
}

// vf78 (mission index, monster index): the quest ID into g_mapRefObjEventIDs at the monster's
// reference object (kind 1: the monsters of +0x1D, kind 2: those of +0x19), once per quest.
// An object ID 0 asserts (0); 1 otherwise (other mission kinds too).
int CBasicQuest::RegisterAtMob(int nMission, int nIndex)
{
    sQuestMissionHead* pHead = m_vecMission.at(nMission);
    const char* pszMob;
    if (pHead->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER)
        pszMob = (const char*)((sQuestMission1*)pHead)->m_adwMonster[nIndex];
    else if (m_vecMission.at(nMission)->m_dw09 == QUEST_MISSION_KILL_MONSTER)
        pszMob = (const char*)((sQuestMission2*)m_vecMission.at(nMission))->m_adwMonster[nIndex];
    else
        return 1;
    std::string strMob(pszMob);
    const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(strMob);
    strMob.clear();
    // a missing object is read at NULL + 8 (the binary's)
    if (!pRef->ID)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwRefObjID = (DWORD)pRef->ID;
    RefObjQuestIDMap::iterator it = g_mapRefObjEventIDs.find(dwRefObjID);
    if (it == g_mapRefObjEventIDs.end())
    {
        std::vector<DWORD>* pVec = new std::vector<DWORD>;
        pVec->push_back(m_dwID);
        g_mapRefObjEventIDs.insert(RefObjQuestIDMap::value_type(dwRefObjID, pVec));
        return 1;
    }
    std::vector<DWORD>* pVec = it->second;
    if (std::find(pVec->begin(), pVec->end(), m_dwID) == pVec->end())
        pVec->push_back(m_dwID);
    return 1;
}

// vf58: the quest resumes for the player (after a login): the resume script function, the
// timers, the mission handlers, the event 26 / 27 handlers, the mission NPC IDs and the
// contents. 1.
int CBasicQuest::ResumeQuest(IGObj* pPlayer)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_dwQuestID = m_dwID;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 1)
        RunScript(QUEST_SCRIPT_RESUME);
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    sBasicQuestHandlers* pHandlers = QuestHandlers(pPlayer, m_dwID);
    if (!pData->m_bStarted)
        pData->m_bStarted = 1;
    if (m_bReady)
    {
        if (m_pCondition->m_nTimeLimit > 0)
        {
            pPlayer->UpdateQuestTimeLimit(m_dwID, pData->m_byRemainTime / 60,
                                          pData->m_byRemainTime % 60, 0);
            pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
        }
        if (m_bEvent17)
            pHandlers->m_dwEvent17 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 17);
        BYTE byKind = m_pCondition->m_byTimerKind;
        if (byKind == 1 || byKind == 4)
            pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
        else if (byKind == 2)
            pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 24);
    }
    RegisterMissionHandlers(pPlayer, pHandlers, pData, FALSE);
    if (m_by56C == 1)
    {
        pHandlers->m_dwEvent26 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 26);
        pHandlers->m_dwEvent27 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 27);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 8)
        SendMissionNpcIDs(pPlayer);
    CheckComplete(pPlayer, 2, 0, NULL, 0);
    pPlayer->ResetQuestBlock();
    return 1;
}

// vf59: a reward exists for the player's key (find 0x6C4A70: the descent, then the key
// compared). Without quest data its eax is 0.
int CBasicQuest::HasReward(IGObj* pPlayer)
{
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    return m_mapReward.find(pData->m_byRewardKey) != m_mapReward.end();
}

// vf60: NULL player (asserted), no quest data or no reward of the key: 0.
sQuestReward* CBasicQuest::GetReward(IGObj* pPlayer)
{
    if (!pPlayer)
    {
        BSAssertFail();
        return NULL;
    }
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    if (!pData)
        return NULL;
    RewardMap::iterator it = m_mapReward.find(pData->m_byRewardKey);
    if (it == m_mapReward.end())
        return NULL;
    return it->second;
}

// vf61: the quest starts for the player: the start script function, status 1, the timers, the
// mission handlers; then the global event 17 (kind 0); unless a handler refuses (3): the
// event 26 / 27 handlers, the contents, the mission NPC IDs, the start data, one repeat used,
// saved, logged 200, the quest block reset, the AP icon and the event 17 of kind 2. eax: the
// result of the last FireChecked.
int CBasicQuest::StartQuest(IGObj* pPlayer)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_dwQuestID = m_dwID;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 1)
        RunScript(QUEST_SCRIPT_START);
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    sBasicQuestHandlers* pHandlers = QuestHandlers(pPlayer, m_dwID);
    pData->m_bStarted = 1;
    pPlayer->UpdateQuestStatus(m_dwID, 1, 0, 1);
    if (m_pCondition->m_nTimeLimit > 0)
    {
        BYTE byTime = (BYTE)m_pCondition->m_nTimeLimit;
        pData->m_byRemainTime = byTime;
        pPlayer->UpdateQuestTimeLimit(m_dwID, byTime / 60, byTime % 60, 1);
        pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
    }
    BYTE byKind = m_pCondition->m_byTimerKind;
    if (byKind == 1)
    {
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 1);
        pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
    }
    else if (byKind == 4)
    {
        pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
    }
    else if (byKind == 2)
    {
        pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 24);
    }
    if (m_bEvent17)
        pHandlers->m_dwEvent17 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 17);
    RegisterMissionHandlers(pPlayer, pHandlers, pData, TRUE);
    int nResult;
    {
        CGameEventArg arg;
        arg.WritePtr(pPlayer);
        arg.WriteDWORD(m_dwID);
        nResult = g_pGlobalEventHandlers->FireChecked(0, 17, &arg);
    }
    if (nResult == 3)
        return nResult;
    if (m_by56C == 1)
    {
        pHandlers->m_dwEvent26 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 26);
        pHandlers->m_dwEvent27 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 27);
    }
    CheckComplete(pPlayer, 1, 0, NULL, 0);
    if (pPlayer->GetQuestStatus(m_dwID) != 8)
        SendMissionNpcIDs(pPlayer);
    pPlayer->UpdateQuestStartDataAll(m_dwID);
    sQuestCondition* pCond = m_pCondition;
    if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft > 0)
        --pCond->m_nRepeatLeft;
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 200, m_dwID, 0, 0);
    pPlayer->ResetQuestBlock();
    RefreshAPIcon(pPlayer);
    CGameEventArg arg;
    arg.WritePtr(pPlayer);
    arg.WriteDWORD(m_dwID);
    return g_pGlobalEventHandlers->FireChecked(2, 17, &arg);
}

// The player event handlers of the missions unregistered (slots 62 / 63; the kinds 4, 6, 9 and
// 10 have none, the kinds 5, 7 and unknown ones assert).
static void UnregisterMissionHandler(IGObj* pPlayer, DWORD dwKind, sBasicQuestHandlers* pH)
{
    switch (dwKind)
    {
    case QUEST_MISSION_GATHER_FROM_MONSTER:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent04);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent09);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent15);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent21);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent32);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent33);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent59);
        break;
    case QUEST_MISSION_KILL_MONSTER:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent04);
        break;
    case QUEST_MISSION_DELIVER_ITEM:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent21);
        break;
    case QUEST_MISSION_GATHER_FROM_NPC:
    case QUEST_MISSION_DIALOG:
    case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
    case QUEST_MISSION_CHANGE_ITEM:
        break;
    case QUEST_MISSION_CATCH_MONSTER:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent25);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent29);
        pPlayer->UnregisterEventHandler(pH->m_dwEvent30);
        break;
    case QUEST_MISSION_TIME_CHECK:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent14);
        break;
    case QUEST_MISSION_KILL_PLAYER:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent53);
        break;
    case QUEST_MISSION_TALISMAN:
        pPlayer->UnregisterEventHandler(pH->m_dwEvent61);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// vf62: the quest is closed for the player: the close script function, every player handler
// off, the spots off, logged 201 (with the achievement count), the quest block reset, the AP
// icon. eax: slot 68's (void; 0 here).
int CBasicQuest::CloseQuest(IGObj* pPlayer)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_dwQuestID = m_dwID;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 1)
        RunScript(QUEST_SCRIPT_CLOSE);
    sBasicQuestHandlers* pHandlers = QuestHandlers(pPlayer, m_dwID);
    if (m_pCondition->m_nTimeLimit > 0)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent14);
    if (m_bEvent17)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent17);
    if (m_pCondition->m_byTimerKind && pHandlers->m_dwEvent14)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent14);
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it)
    {
        UnregisterMissionHandler(pPlayer, (*it)->m_dw09, pHandlers);
    }
    if (m_by56C == 1)
    {
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent26);
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent27);
    }
    pPlayer->UnregisterSpotByQuest(m_dwID);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, wCount, 0);
    pPlayer->ResetQuestBlock();
    RefreshAPIcon(pPlayer);
    return 0;
}

// vf63 (nArg is not read): the quest is dropped: the drop script function; a ready quest
// unregisters the player handlers and takes the mission items (a failed deletion asserts and
// ends the slot); an achievement is counted when the condition asks; status 6, saved, logged
// 202, the quest block reset. eax: ResetQuestBlock's (void; 0 here) or the assert's.
INT_PTR CBasicQuest::DropQuest(IGObj* pPlayer, int nArg)
{
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_pPlayer = pPlayer;
    block.m_dwQuestID = m_dwID;
    for (int i = 0; i < block.m_nNPCHandlerCount; ++i)
        block.m_adwNPCHandler[i] = m_adwNPCHandler01[i];
    if (m_nScriptFuncCount > 1)
        RunScript(QUEST_SCRIPT_DROP);
    pPlayer->GetQuestData(m_dwID);
    if (m_bReady)
    {
        sBasicQuestHandlers* pHandlers = QuestHandlers(pPlayer, m_dwID);
        if (m_pCondition->m_nTimeLimit > 0)
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent14);
        if (m_bEvent17)
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent17);
        if (m_pCondition->m_byTimerKind && pHandlers->m_dwEvent14)
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent14);
        for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
             it != m_vecMission.end(); ++it)
        {
            sQuestMissionHead* pHead = *it;
            switch (pHead->m_dw09)
            {
            case QUEST_MISSION_GATHER_FROM_MONSTER:
                UnregisterMissionHandler(pPlayer, pHead->m_dw09, pHandlers);
                if (!DeleteItemStacks(pPlayer,
                                      (const char*)((sQuestMission1*)pHead)->m_dwItemCodeName, 0))
                {
                    BSAssertFail();
                    return 0;
                }
                break;
            case QUEST_MISSION_KILL_MONSTER:
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
                break;
            case QUEST_MISSION_DELIVER_ITEM:
            {
                sQuestMission3* pMission = (sQuestMission3*)pHead;
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent21);
                for (int i = 0; i < pMission->m_by19; ++i)
                {
                    if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw42[i], 0))
                    {
                        BSAssertFail();
                        return 0;
                    }
                }
                for (int i = 0; i < pMission->m_by6A; ++i)
                {
                    if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw93[i], 0))
                    {
                        BSAssertFail();
                        return 0;
                    }
                }
                break;
            }
            case QUEST_MISSION_GATHER_FROM_NPC:
            {
                sQuestMission4* pMission = (sQuestMission4*)pHead;
                for (int i = 0; i < (int)pMission->m_adw19[0]; ++i)
                {
                    if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw45[i], 0))
                    {
                        BSAssertFail();
                        return 0;
                    }
                }
                break;
            }
            case QUEST_MISSION_DIALOG:
            case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
                break;
            case QUEST_MISSION_CATCH_MONSTER:
            {
                sQuestMission8* pMission = (sQuestMission8*)pHead;
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent25);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent29);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent30);
                for (int i = 0; i < (int)pMission->m_adw19[0]; ++i)
                {
                    if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw45[i], 0))
                    {
                        BSAssertFail();
                        return 0;
                    }
                }
                if (pMission->m_by79 == 1)
                {
                    if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_dw7A, 0))
                    {
                        BSAssertFail();
                        return 0;
                    }
                }
                else if (pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID) == 1)
                {
                    pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
                }
                break;
            }
            case QUEST_MISSION_CHANGE_ITEM:
                if (!DeleteItemStacks(pPlayer,
                                      (const char*)((sQuestMission10*)pHead)->m_dwItemCodeName, 0))
                {
                    BSAssertFail();
                    return 0;
                }
                break;
            default:
                UnregisterMissionHandler(pPlayer, pHead->m_dw09, pHandlers);
                break;
            }
        }
        if (m_by56C == 1)
        {
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent26);
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent27);
        }
    }
    if (m_pCondition->m_byCountAchievement == 1)
        pPlayer->AddQuestAchievementCount(m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 6, 0, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    pPlayer->ResetQuestBlock();
    return 0;
}

// vf65 (player, NPC, the status flag of UpdateQuestStatus): the missions paid at the NPC. A
// gather mission (1) of this NPC in the pay step takes its items: everything (m_bTakeAll: the
// items above m_nItemNeed pay gold / exp / SP per item first) or all items with the rewards
// per item; kind 3 takes its second item list, kind 8 its items (and the catch item), kind 10
// its item. When something was paid: the reward (slot 67); a quest in step 8 counts an
// achievement, is closed (status 4) and its spots refreshed. 1; 0 when an item could not be
// taken or the reward failed (logged).
int CBasicQuest::PayQuest(IGObj* pPlayer, IGObj* pNPC, int nArg)
{
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    BOOL bPaid = FALSE;
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it)
    {
        sQuestMissionHead* pHead = *it;
        switch (pHead->m_dw09)
        {
        case QUEST_MISSION_GATHER_FROM_MONSTER:
        {
            sQuestMission1* pMission = (sQuestMission1*)pHead;
            const char* pszNPC = (const char*)pMission->m_dwNPCCodeName;
            const char* pszItem = (const char*)pMission->m_dwItemCodeName;
            if (g_pEventGameServer->CompareText(pszNPC, pNPC->GetCodeName()))
                break;
            BYTE byPayKind = pMission->m_byPayKind;
            BOOL bPerItem = pMission->m_nExpPerItem > 0 || pMission->m_nGoldPerItem > 0 ||
                            pMission->m_nSPExpPerItem > 0;
            if (byPayKind || pData->m_byPayStep != 1)
            {
                if (byPayKind != 1 || pData->m_byPayStep != 1 || !bPerItem ||
                    g_pEventGameServer->CompareText(pszNPC, pNPC->GetCodeName()))
                    break;
                int nTotal = pPlayer->InquireSameItem(0, (DWORD_PTR)pszItem, 2, (DWORD)-1, 1);
                if (pMission->m_bTakeAll)
                {
                    if (nTotal > pMission->m_nItemNeed)
                    {
                        int nExtra = nTotal - pMission->m_nItemNeed;
                        if (pMission->m_nGoldPerItem > 0)
                        {
                            int nGold = CapRewardGold(pMission->m_nGoldPerItem * nExtra);
                            pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
                        }
                        if (pMission->m_nExpPerItem > 0)
                        {
                            int nExp = pMission->m_nExpPerItem * nExtra;
                            pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)nExp, nExp >> 31,
                                                    0, 0, 0);
                        }
                        if (pMission->m_nSPExpPerItem > 0)
                        {
                            int nSP = pMission->m_nSPExpPerItem * nExtra;
                            pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), 0, 0, nSP, nSP >> 31, 0);
                        }
                        pPlayer->BackupData(128, 0);
                    }
                    if (nTotal > 0 && !DeleteItemStacks(pPlayer, pszItem, 0, nTotal))
                        return 0;
                    bPaid = TRUE;
                    break;
                }
                PayPerItem(pPlayer, pNPC, pMission, nTotal);
                if (nTotal > 0 && !DeleteItemStacks(pPlayer, pszItem, 0, nTotal))
                    return 0;
                break;
            }
            if (pMission->m_bTakeAll)
            {
                if (!DeleteItemStacks(pPlayer, pszItem, 0))
                    return 0;
                bPaid = TRUE;
                break;
            }
            if (bPerItem && g_pEventGameServer->CompareText(pszNPC, pNPC->GetCodeName()))
                break;
            int nTotal = pPlayer->InquireSameItem(0, (DWORD_PTR)pszItem, 2, (DWORD)-1, 1);
            PayPerItem(pPlayer, pNPC, pMission, nTotal);
            if (nTotal > 0 && !DeleteItemStacks(pPlayer, pszItem, 0, nTotal))
                return 0;
            break;
        }
        case QUEST_MISSION_KILL_MONSTER:
        case QUEST_MISSION_GATHER_FROM_NPC:
        case QUEST_MISSION_DIALOG:
        case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
        case QUEST_MISSION_TIME_CHECK:
        case QUEST_MISSION_KILL_PLAYER:
        case QUEST_MISSION_TALISMAN:
            bPaid = TRUE;
            break;
        case QUEST_MISSION_DELIVER_ITEM:
        {
            sQuestMission3* pMission = (sQuestMission3*)pHead;
            if (pData->m_byPayStep != 1)
                break;
            for (int i = 0; i < pMission->m_by6A; ++i)
            {
                if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw93[i], 0))
                    return 0;
            }
            bPaid = TRUE;
            break;
        }
        case QUEST_MISSION_CATCH_MONSTER:
        {
            sQuestMission8* pMission = (sQuestMission8*)pHead;
            if (pData->m_byPayStep != 1)
                break;
            for (int i = 0; i < (int)pMission->m_adw19[0]; ++i)
            {
                if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw45[i], 0))
                    return 0;
            }
            if (pMission->m_by79 == 1 &&
                !DeleteItemStacks(pPlayer, (const char*)pMission->m_dw7A, 0))
                return 0;
            bPaid = TRUE;
            break;
        }
        case QUEST_MISSION_CHANGE_ITEM:
        {
            sQuestMission10* pMission = (sQuestMission10*)pHead;
            if (pData->m_byPayStep != 1)
                break;
            const char* pszItem = (const char*)pMission->m_dwItemCodeName;
            int nTotal = pPlayer->InquireSameItem(0, (DWORD_PTR)pszItem, 2, (DWORD)-1, 1);
            if (nTotal > 0 && !DeleteItemStacks(pPlayer, pszItem, 0, nTotal))
                return 0;
            bPaid = TRUE;
            break;
        }
        default:
            BSAssertFail();
            break;
        }
    }
    if (!bPaid)
        return 1;
    if (GiveReward(pPlayer, pNPC))
    {
        if (pData->m_byPayStep == 8)
        {
            pPlayer->AddQuestAchievementCount(m_dwID);
            pPlayer->UpdateQuestStatus(m_dwID, 4, 1, (DWORD)nArg);
            pPlayer->SaveQuestNow(m_dwID);
            CloseQuest(pPlayer);
            UpdateSpots(pPlayer, pNPC);
        }
        return 1;
    }
    ClearRewardSelection(pPlayer);
    g_pEventGameServer->Log(0x2000001, "##%s %d## Can not PayQuestItem [QuestID : %d] [CharName : %s]!",
                            "CBasicQuest::PayQuest", 3838, m_dwID, pPlayer->GetCharName());
    return 0;
}

// The gold / exp / SP per item of a gather mission for nCount items (PayQuest; inlined twice
// in the binary), then the backup.
void CBasicQuest::PayPerItem(IGObj* pPlayer, IGObj* pNPC, const sQuestMission1* pMission,
                             int nCount)
{
    if (pMission->m_nGoldPerItem > 0)
    {
        int nGold = CapRewardGold(nCount * pMission->m_nGoldPerItem);
        pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
    }
    if (pMission->m_nExpPerItem > 0)
    {
        int nExp = nCount * pMission->m_nExpPerItem;
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)nExp, nExp >> 31, 0, 0, 0);
    }
    if (pMission->m_nSPExpPerItem > 0)
    {
        int nSP = nCount * pMission->m_nSPExpPerItem;
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), 0, 0, nSP, nSP >> 31, 0);
    }
    pPlayer->BackupData(128, 0);
}

// The deletion loop with a total the caller already asked for.
BOOL CBasicQuest::DeleteItemStacks(IGObj* pPlayer, const char* pszCodeName, DWORD dwArg6, int nTotal)
{
    DWORD_PTR dwCode = (DWORD_PTR)pszCodeName;
    do
    {
        int nCount = pPlayer->InquireSameItem(0, dwCode, 1, (DWORD)-1, 1);
        if (!nCount)
            break;
        int nSlot = pPlayer->InquireSameItem(0, dwCode, 0, (DWORD)-1, 1);
        DWORD dwResult = 0;
        pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult, 0, dwArg6);
        if ((WORD)dwResult != 1)
            return FALSE;
        nTotal -= nCount;
    }
    while (nTotal > 0);
    return TRUE;
}

// vf66: the dry run of the pay: every reward item stack can be given (GiveItem with the test
// flag 1; the stacks counted), the free slots suffice (a choice reward: also for its item
// count), and the mission items can be taken (DelItem_EXT with the test flag 1). 1 / 0.
int CBasicQuest::CanPayQuest(IGObj* pPlayer)
{
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    BYTE byStacks = 0;
    sQuestReward* pReward = GetReward(pPlayer);
    if (!pReward)
        return 0;
    for (sQuestReward::ItemMap::iterator it = pReward->m_mapItem.begin();
         it != pReward->m_mapItem.end(); ++it)
    {
        sQuestRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        if (pReward->m_byType == 1 && !pItem->m_dw08)
            continue;
        const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObj(pItem->m_dwItemObjID);
        if (!pRef)
            return 0;
        int nMaxStack = pRef->MaxStack;
        if (!nMaxStack)
        {
            g_pEventGameServer->Log(0x2000001, "QuestRewardItem(%s) MaxStack is 0. Cannot Pay Quest Item",
                                    pRef->CodeName128.c_str());
            return 0;
        }
        int nFull = (int)pItem->m_dw04 / nMaxStack;
        int nRest = (int)pItem->m_dw04 % nMaxStack;
        for (int i = 0; i < nFull; ++i)
        {
            if (!GiveItem(pPlayer, pRef->CodeName128.c_str(), nMaxStack,
                          pItem->m_strRentCodeName.c_str(), 1))
                return 0;
            ++byStacks;
        }
        if (nRest)
        {
            if (!GiveItem(pPlayer, pRef->CodeName128.c_str(), nRest,
                          pItem->m_strRentCodeName.c_str(), 1))
                return 0;
            ++byStacks;
        }
    }
    DWORD dwSlot = 0;
    BYTE byFree = pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot);
    if (byFree < byStacks || (pReward->m_byType == 1 && byFree < pReward->m_byItemCount))
        return 0;
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it)
    {
        sQuestMissionHead* pHead = *it;
        switch (pHead->m_dw09)
        {
        case QUEST_MISSION_GATHER_FROM_MONSTER:
        {
            sQuestMission1* pMission = (sQuestMission1*)pHead;
            BYTE byPayKind = pMission->m_byPayKind;
            if (byPayKind && !(byPayKind == 1 && pData->m_byPayStep == 1))
                break;
            if (!byPayKind && pData->m_byPayStep != 1)
                break;
            if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_dwItemCodeName, 1))
                return 0;
            break;
        }
        case QUEST_MISSION_KILL_MONSTER:
        case QUEST_MISSION_GATHER_FROM_NPC:
        case QUEST_MISSION_DIALOG:
        case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
        case QUEST_MISSION_TIME_CHECK:
        case QUEST_MISSION_KILL_PLAYER:
        case QUEST_MISSION_TALISMAN:
            break;
        case QUEST_MISSION_DELIVER_ITEM:
        {
            sQuestMission3* pMission = (sQuestMission3*)pHead;
            if (pData->m_byPayStep != 1)
                break;
            for (int i = 0; i < pMission->m_by6A; ++i)
            {
                if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw93[i], 1))
                    return 0;
            }
            break;
        }
        case QUEST_MISSION_CATCH_MONSTER:
        {
            sQuestMission8* pMission = (sQuestMission8*)pHead;
            if (pData->m_byPayStep != 1)
                break;
            for (int i = 0; i < (int)pMission->m_adw19[0]; ++i)
            {
                if (!DeleteItemStacks(pPlayer, (const char*)pMission->m_adw45[i], 1))
                    return 0;
            }
            if (pMission->m_by79 == 1 &&
                !DeleteItemStacks(pPlayer, (const char*)pMission->m_dw7A, 1))
                return 0;
            break;
        }
        case QUEST_MISSION_CHANGE_ITEM:
        {
            sQuestMission10* pMission = (sQuestMission10*)pHead;
            if (pData->m_byPayStep != 1)
                break;
            const char* pszItem = (const char*)pMission->m_dwItemCodeName;
            int nTotal = pPlayer->InquireSameItem(0, (DWORD_PTR)pszItem, 2, (DWORD)-1, 1);
            if (nTotal > 0 && !DeleteItemStacks(pPlayer, pszItem, 1, nTotal))
                return 0;
            break;
        }
        default:
            BSAssertFail();
            break;
        }
    }
    return 1;
}

// vf67 (player, NPC): the reward of the player's key: the room is checked (slot 96), every
// item stack given (a missing object or a max stack 0 ends the slot with 0), the choice marks
// cleared, then exp / SP (with the NPC's game ID), gold (capped and written back), the
// inventory expansion, skill points, the temple reputation, the Hwan level; the quest data's
// pay step counts 2 .. 8 along. Backup, logged 204. 1 (also without a reward: nothing is
// given then).
int CBasicQuest::GiveReward(IGObj* pPlayer, IGObj* pNPC)
{
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    sQuestReward* pReward = GetReward(pPlayer);
    if (!pReward)
        return 1;
    if (!HasRewardSlots(pPlayer, pReward))
        return 0;
    for (sQuestReward::ItemMap::iterator it = pReward->m_mapItem.begin();
         it != pReward->m_mapItem.end(); ++it)
    {
        sQuestRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        if (pReward->m_byType == 1 && !pItem->m_dw08)
            continue;
        const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObj(pItem->m_dwItemObjID);
        if (!pRef)
            return 0;
        int nMaxStack = pRef->MaxStack;
        if (!nMaxStack)
        {
            g_pEventGameServer->Log(0x2000001, "QuestRewardItem(%s) MaxStack is 0. Cannot Pay Quest Item",
                                    pRef->CodeName128.c_str());
            return 0;
        }
        int nFull = (int)pItem->m_dw04 / nMaxStack;
        int nRest = (int)pItem->m_dw04 % nMaxStack;
        for (int i = 0; i < nFull; ++i)
        {
            if (!GiveItem(pPlayer, pRef->CodeName128.c_str(), nMaxStack,
                          pItem->m_strRentCodeName.c_str(), 0))
                return 0;
        }
        if (nRest && !GiveItem(pPlayer, pRef->CodeName128.c_str(), nRest,
                               pItem->m_strRentCodeName.c_str(), 0))
            return 0;
    }
    ClearRewardSelection(pPlayer);
    pData->m_byPayStep = 2;
    if (pReward->m_nExp > 0 || pReward->m_nSPExp > 0)
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)pReward->m_nExp, pReward->m_nExp >> 31,
                                pReward->m_nSPExp, pReward->m_nSPExp >> 31, 0);
    pData->m_byPayStep = 3;
    int nGold = pReward->m_nGold;
    if (nGold > 0)
    {
        if (nGold >= 10000000)
            nGold = 10000000;
        pReward->m_nGold = nGold;
        pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
    }
    pData->m_byPayStep = 4;
    if (pReward->m_by3DB)
        pPlayer->ExpandInventory2(pReward->m_by3DB);
    pData->m_byPayStep = 5;
    if ((int)pReward->m_dwSkillPoint > 0)
        pPlayer->OffsetSkillPoint(pReward->m_dwSkillPoint, 1);
    pData->m_byPayStep = 6;
    if (pReward->m_n30 > 0)
        pPlayer->PostTempleReputationSetReq(std::string(pReward->m_strQuestCodeName),
                                            (DWORD)pReward->m_n30);
    pData->m_byPayStep = 7;
    if (pReward->m_by50)
        pPlayer->UpdateHwanLevel(pReward->m_by50);
    pData->m_byPayStep = 8;
    pPlayer->BackupData(128, 0);
    g_pEventGameServer->LogChar(pPlayer, 204, m_dwID, 0, 0);
    return 1;
}

// vf68: a reward with a temple reputation notices the player's AP icon (once).
void CBasicQuest::RefreshAPIcon(IGObj* pPlayer)
{
    if (!pPlayer)
        return;
    for (RewardMap::iterator it = m_mapReward.begin(); it != m_mapReward.end(); ++it)
    {
        if (it->second->m_n30 > 0)
        {
            pPlayer->NotifyClientAPIconStatus();
            return;
        }
    }
}

// vf69 (player, the status flag, bNoMission, the item code name or NULL, unread): with a code
// name, a mission item of it (kind 1 with m_bTakeAll, kind 3, kind 10 with +0x21) resets the
// player's key and the status to 1 (kind 10 also passes -1 as the code name below). Without
// bNoMission every mission handler refreshes its contents. Then the contents string; a quest
// with a reward is completed: the complete chat, the NPC IDs, status 8, +8 1 -> 2, saved.
int CBasicQuest::CheckComplete(IGObj* pPlayer, int nArg, int bNoMission, const char* pszCodeName,
                               INT_PTR nArg5)
{
    BOOL bChangeItem = FALSE;
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pszCodeName)
    {
        BOOL bDeliverItem = FALSE;
        for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
             it != m_vecMission.end(); ++it)
        {
            sQuestMissionHead* pHead = *it;
            BOOL bReset = FALSE;
            if (pHead->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER)
            {
                sQuestMission1* pMission = (sQuestMission1*)pHead;
                if (!g_pEventGameServer->CompareText((const char*)pMission->m_dwItemCodeName,
                                                     pszCodeName) &&
                    pMission->m_bTakeAll)
                    bReset = TRUE;
            }
            else if (pHead->m_dw09 == QUEST_MISSION_DELIVER_ITEM)
            {
                sQuestMission3* pMission = (sQuestMission3*)pHead;
                for (int i = 0; i < pMission->m_by19; ++i)
                {
                    if (!g_pEventGameServer->CompareText((const char*)pMission->m_adw42[i],
                                                         pszCodeName))
                    {
                        bDeliverItem = TRUE;    // kept for the later missions (the binary's)
                        break;
                    }
                }
                for (int i = 0; i < pMission->m_by6A && !bReset; ++i)
                {
                    if (!g_pEventGameServer->CompareText((const char*)pMission->m_adw93[i],
                                                         pszCodeName))
                        bReset = TRUE;
                }
                if (bDeliverItem)
                    bReset = TRUE;
            }
            else if (pHead->m_dw09 == QUEST_MISSION_CHANGE_ITEM)
            {
                sQuestMission10* pMission = (sQuestMission10*)pHead;
                if (!g_pEventGameServer->CompareText((const char*)pMission->m_dwItemCodeName,
                                                     pszCodeName) &&
                    pMission->m_dw21)
                {
                    bChangeItem = TRUE;
                    bReset = TRUE;
                }
            }
            if (bReset)
            {
                pData->m_byRewardKey = 0;
                pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
                pPlayer->SaveQuestNow(m_dwID);
                break;
            }
        }
    }
    if (!bNoMission)
    {
        unsigned int i = 0;
        for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
             it != m_vecMissionHandler.end(); ++it, ++i)
        {
            sQuestMissionHead* pHead = m_vecMission.at(i);
            DWORD_PTR dwCode = bChangeItem ? (DWORD)-1 : (DWORD_PTR)pszCodeName;
            (*it)->UpdateContents(pHead, pPlayer, nArg, dwCode, 0);
        }
    }
    if (m_bContents)
        pPlayer->UpdateQuestContentsString(m_dwID, 1, m_dwContentsText, 0, 0, 0, 0, 1, (DWORD)nArg);
    if (!HasReward(pPlayer))
        return 0;
    if (m_pszChatComplete && pPlayer->GetQuestStatus(m_dwID) != 8)
        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatComplete, 1, 0);
    SendNpcIDs2(pPlayer);
    pPlayer->UpdateQuestStatus(m_dwID, 8, (BYTE)nArg ? 0 : 1, 1);
    if (pData->m_by08 == 1)
        pData->m_by08 = 2;
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf70 (player, NPC or NULL): the quest marks (RegisterSpot_Object kind 1 offer, 4 offer
// below the party level, 3 reward, 2 progress) of the NPCs for the player. Not ready: nothing.
// Status 4: the offer at the first NPC (or the reward mark at another NPC with a reward)
// when the player may start it and the level grade is not 4, else the spots are removed.
// A dropped quest (6) without m_bRetryAfterDrop goes back to status 4 first. In progress:
// the reward / progress mark at the NPC, and the progress marks of the other NPCs (more
// than one NPC) by the player's key bits. eax: the last call's.
INT_PTR CBasicQuest::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 4 && !IsQuestRunning(pPlayer, m_dwID))
    {
        if (pPlayer->GetQuestStatus(m_dwID) != 6 || m_bRetryAfterDrop)
            return pPlayer->UnregisterSpotByQuest(m_dwID);
        pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
        pPlayer->SaveQuestNow(m_dwID);
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        if (!CanStart(pPlayer, pNPC, 1) || nGrade == 4 || !m_apNPC[0])
            return pPlayer->UnregisterSpotByQuest(m_dwID);
        IGObj* pFirst = m_apNPC[0];
        DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
        return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, dwKind, 1);
    }
    if (byStatus == 4)
    {
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        if (!CanStart(pPlayer, pNPC, 1) || nGrade == 4)
            return pPlayer->UnregisterSpotByQuest(m_dwID);
        IGObj* pFirst = m_apNPC[0];
        if (pFirst && pFirst == pNPC)
        {
            DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
            return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, dwKind, 1);
        }
        if (!pNPC || pFirst == pNPC)
            return (INT_PTR)pFirst;  // eax: the first NPC just compared
        if (!HasReward(pPlayer))
            return 0;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    sQuestNPCList* pList = m_pNPCList;
    if ((pList->m_dwFlags & 1) && pList->m_nCount == 1)
    {
        if (HasReward(pPlayer) &&
            !g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
            return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 2, 1);
    }
    BOOL bReward = HasReward(pPlayer);
    const char* pszFirst = m_pNPCList->m_apszNPC[0];
    if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), pszFirst))
        pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, bReward ? 3 : 2, 1);
    sBasicQuestData* pData = QuestData(pPlayer, m_dwID);
    for (int i = 1; i < m_pNPCList->m_nCount; ++i)
    {
        if (!((GetMissionKinds(pPlayer) & 1) || (GetMissionKinds(pPlayer) & 4)) ||
            (IGObj*)m_apNPC[i] != pNPC)
            continue;
        IGObj* pOther = m_apNPC[i];
        DWORD dwKind = (pData->m_byRewardKey & (BYTE)(1 << (i - 1))) ? 2 : 1;
        pPlayer->RegisterSpot_Object(m_dwID, pOther->GetGameID(), 1, dwKind, 1);
    }
    // eax: the NPC list (read by the loop condition)
    return (INT_PTR)m_pNPCList;
}

// vf71 (player, NPC or NULL, bTimerFree): the start conditions (the flags of m_pCondition):
// the first NPC (more than one NPC), not dropped, the level, the daily count of a real-time
// quest (reset on a new day), the quest lists, the item lists, the time limit, the country,
// the gender, the job, the time of day and the repeat count. TRUE when every check passes.
int CBasicQuest::CanStart(IGObj* pPlayer, IGObj* pNPC, int bTimerFree)
{
    sQuestNPCList* pList = m_pNPCList;
    if ((pList->m_dwFlags & 1) && pList->m_nCount > 1 && pNPC)
    {
        if (g_pEventGameServer->CompareText(m_pNPCList->m_apszNPC[0], pNPC->GetCodeName()))
            return 0;
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 6)
        return 0;
    sQuestCondition* pCond = m_pCondition;
    if ((pCond->m_dwFlags & 1) && pPlayer->GetLevel() < pCond->m_nMinLevel)
        return 0;
    if ((pCond->m_dwFlags & 0x100000) && pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        WORD awDate[8];
        int nDay = CDateTime::GetCurrent().GetDay();
        const WORD* pwEnd = (const WORD*)pPlayer->GetQuestEndDate(
            (DWORD_PTR)awDate, m_dwID);
        BOOL bOtherDay = pwEnd[2] != nDay;
        if (!bOtherDay)
        {
            WORD awDate2[8];
            int nMonth = CDateTime::GetCurrent().GetMonth();
            pwEnd = (const WORD*)pPlayer->GetQuestEndDate((DWORD_PTR)awDate2,
                                                                    m_dwID);
            bOtherDay = pwEnd[1] != nMonth;
        }
        if (bOtherDay && m_by2D <= pPlayer->GetQuestAchievementCount(m_dwID))
            pPlayer->SetQuestAchievementCount(m_dwID, 0);
    }
    if (m_pCondition->m_dwFlags & 2)
    {
        if (m_by2D && pPlayer->GetQuestAchievementCount(m_dwID) >= m_by2D && !m_bRepeatable &&
            !(m_pCondition->m_dwFlags & 0x100000))
            return 0;
        unsigned int nIndex = 0;
        std::vector<std::string>::iterator it;
        for (it = m_vecPreQuest.begin(); it != m_vecPreQuest.end(); ++it, ++nIndex)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestAchievementCount(dwQuestID) < m_abPreQuestCount[nIndex])
                return 0;
        }
        for (it = m_vecFinishedQuest.begin(); it != m_vecFinishedQuest.end(); ++it)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestAchievementCount(dwQuestID))
                return 0;
            if (pPlayer->GetQuestStatusByName((DWORD_PTR)it->c_str()) != 5)
                return 0;
        }
        for (it = m_vecNoAchievementQuest.begin(); it != m_vecNoAchievementQuest.end(); ++it)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestAchievementCount(dwQuestID))
                return 0;
        }
        for (it = m_vecRunningQuest.begin(); it != m_vecRunningQuest.end(); ++it)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (!IsQuestRunning(pPlayer, dwQuestID))
                return 0;
        }
        if (!m_vecAnyPreQuest.empty())
        {
            BOOL bAny = FALSE;
            for (it = m_vecAnyPreQuest.begin(); it != m_vecAnyPreQuest.end(); ++it)
            {
                DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
                // BUG(GS-2461): the needed count is m_abPreQuestCount[nIndex] with the index the
                // m_vecPreQuest loop ended at (not one per entry of this list).
                if (pPlayer->GetQuestAchievementCount(dwQuestID) >= m_abPreQuestCount[nIndex])
                    bAny = TRUE;
            }
            if (!bAny)
                return 0;
        }
    }
    if (m_pCondition->m_dwFlags & 4)
    {
        std::vector<std::string>& vecAll = m_pCondition->m_vecAllItem;
        for (std::vector<std::string>::iterator it = vecAll.begin(); it != vecAll.end(); ++it)
        {
            if (!pPlayer->InquireSameItem(0, (DWORD_PTR)it->c_str(), 2, 0, 1))
                return 0;
        }
        std::vector<std::string>& vecAny = m_pCondition->m_vecAnyItem;
        BOOL bAny = FALSE;
        for (std::vector<std::string>::iterator it = vecAny.begin(); it != vecAny.end(); ++it)
        {
            if (pPlayer->InquireSameItem(0, (DWORD_PTR)it->c_str(), 2, 0, 1))
                bAny = TRUE;
        }
        if (!bAny && !vecAny.empty())
            return 0;
    }
    sQuestCondition* pFlags = m_pCondition;
    if ((pFlags->m_dwFlags & 8) && !pFlags->m_nTimeLimit)
        return 0;
    if (pFlags->m_dwFlags & 0x100)
    {
        const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObj(pPlayer->GetRefObjID());
        if (!pRef)
            BSAssertFail();
        BYTE byCountry = m_pCondition->m_byCountry;
        // without an object row the binary reads the country at NULL + 0x88
        if (byCountry != 3 && byCountry != pRef->Country)
            return 0;
    }
    pFlags = m_pCondition;
    if ((pFlags->m_dwFlags & 0x200) && pFlags->m_byGender != pPlayer->GetGender())
        return 0;
    pFlags = m_pCondition;
    if (pFlags->m_dwFlags & 0x1000)
    {
        BYTE byJob = pPlayer->GetJobState();
        if (m_pCondition->m_bJobEqual)
        {
            if (m_pCondition->m_byJob != byJob)
                return 0;
        }
        else if (m_pCondition->m_byJob == byJob)
        {
            return 0;
        }
    }
    pFlags = m_pCondition;
    if (pFlags->m_dwFlags & 0x20000)
    {
        int nTimeKind = pFlags->m_nTimeKind;
        if (nTimeKind)
        {
            if (nTimeKind == 1 && g_pEventGameServer->GetGameHour() >= 4 &&
                g_pEventGameServer->GetGameHour() < 20)
                return 0;
            if (m_pCondition->m_nTimeKind == 2 && (g_pEventGameServer->GetGameHour() < 4 ||
                                                   g_pEventGameServer->GetGameHour() >= 20))
                return 0;
        }
        sQuestCondition* pCond2 = m_pCondition;
        if (pCond2->m_nRepeatMax > 0 && !pCond2->m_nRepeatLeft && !bTimerFree)
            return 0;
    }
    return 1;
}

// vf72: the NPCs of m_pNPCList (when set up): found by code name, their handlers of the events
// 1, 10, 11 and 60, the interaction 2, the talk menu title (the single title for one NPC, the
// NPC's own for more) and the quest's talk menu item; the quest registered at the NPC.
int CBasicQuest::SetupNPCs()
{
    if (!(m_pNPCList->m_dwFlags & 1))
        return 1;
    for (int i = 0; i < m_pNPCList->m_nCount; ++i)
    {
        CGObjChar* pChar = g_pEventGameServer->FindNPCByCodeName(m_pNPCList->m_apszNPC[i]);
        m_apNPC[i] = pChar;
        if (!pChar)
            continue;
        IGObj* pNPC = pChar;
        m_adwNPCHandler01[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
        m_adwNPCHandler10[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 10);
        m_adwNPCHandler11[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
        m_adwNPCHandler60[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 60);
        pNPC->AddAvailableInteraction(2);
        int nCount = m_pNPCList->m_nCount;
        if (nCount == 1)
            pNPC->SetTalkMenuTitle(m_dwTalkMenuTitle);
        else if (nCount > 1)
            pNPC->SetTalkMenuTitle(m_adwTalkMenuTitle[i]);
        pNPC->RegisterTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                   m_adwNPCHandler01[i], 0);
        RegisterAtNPC(m_pNPCList->m_apszNPC[i]);
    }
    return 1;
}

// vf74: slot 72 for m_pNPCList2 (the same NPC and handler arrays; no registration).
int CBasicQuest::SetupNPCs2(DWORD /*dwUnused*/)
{
    if (!(m_pNPCList2->m_dwFlags & 1))
        return 1;
    for (int i = 0; i < m_pNPCList2->m_nCount; ++i)
    {
        CGObjChar* pChar = g_pEventGameServer->FindNPCByCodeName(m_pNPCList2->m_apszNPC[i]);
        m_apNPC[i] = pChar;
        if (!pChar)
            continue;
        IGObj* pNPC = pChar;
        m_adwNPCHandler01[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
        m_adwNPCHandler10[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 10);
        m_adwNPCHandler11[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
        m_adwNPCHandler60[i] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 60);
        pNPC->AddAvailableInteraction(2);
        int nCount = m_pNPCList2->m_nCount;
        if (nCount == 1)
            pNPC->SetTalkMenuTitle(m_dwTalkMenuTitle);
        else if (nCount > 1)
            pNPC->SetTalkMenuTitle(m_adwTalkMenuTitle[i]);
        pNPC->RegisterTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                   m_adwNPCHandler01[i], 0);
    }
    return 1;
}

// vf75: a missing NPC object is logged ("CBasicQuest::SetupMissionNPC"; pPlayer may be NULL)
// and asserted; the slot ends there (eax: the assert's; 0 here). After the loop eax is the
// vector's end pointer (an empty vector with storage leaves its _Mylast there; 0 here).
INT_PTR CBasicQuest::SendMissionNpcIDs(IGObj* pPlayer)
{
    for (std::vector<std::string>::iterator it = m_vecMissionNPC.begin();
         it != m_vecMissionNPC.end(); ++it)
    {
        const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(*it);
        if (!pRef)
        {
            const char* pszChar = pPlayer ? pPlayer->GetCharName() : "";
            g_pEventGameServer->Log(0x2000001,
                                    "[Quest ReportLog] [%s] [QuestID:%d] [MissionNPC:%s] [CharID:%s]",
                                    "CBasicQuest::SetupMissionNPC", m_dwID, it->c_str(), pszChar);
            BSAssertFail();
            return 0;
        }
        pPlayer->UpdateQuestNpcID(m_dwID, (DWORD)pRef->ID);
    }
    return m_vecMissionNPC.empty() ? 0 : (INT_PTR)(&m_vecMissionNPC.back() + 1);
}

// vf76: a missing NPC object asserts and ends the slot. eax as in slot 75.
INT_PTR CBasicQuest::SendNpcIDs2(IGObj* pPlayer)
{
    for (std::vector<std::string>::iterator it = m_vecNPC2.begin(); it != m_vecNPC2.end(); ++it)
    {
        const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(*it);
        if (!pRef)
        {
            BSAssertFail();
            return 0;
        }
        pPlayer->UpdateQuestNpcID(m_dwID, (DWORD)pRef->ID);
    }
    return m_vecNPC2.empty() ? 0 : (INT_PTR)(&m_vecNPC2.back() + 1);
}

// vf80 / vf81: the quest ID inserted into the set; TRUE when it was not there yet.
BOOL CBasicQuest::AddToKillPlayerSet()
{
    return g_setQuestID7F4.insert(m_dwID).second;
}

BOOL CBasicQuest::AddToReputationSet()
{
    return g_setQuestIDD74.insert(m_dwID).second;
}

// vf89: the quest ID into g_mapRefObjItemQuestIDs at the item's object (a new vector for its
// first quest; a quest is added again on every call). Without object (or ID) an assert (0).
int CBasicQuest::RegisterAtItem(const char* pszCodeName)
{
    const RefObjCommon* pRef = FindRefObj(pszCodeName);
    if (!pRef || !pRef->ID)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwRefObjID = (DWORD)pRef->ID;
    RefObjQuestIDMap::iterator it = g_mapRefObjItemQuestIDs.find(dwRefObjID);
    if (it == g_mapRefObjItemQuestIDs.end())
    {
        std::vector<DWORD>* pVec = new std::vector<DWORD>;
        pVec->push_back(m_dwID);
        g_mapRefObjItemQuestIDs.insert(RefObjQuestIDMap::value_type(dwRefObjID, pVec));
        return 1;
    }
    g_mapRefObjItemQuestIDs[dwRefObjID]->push_back(m_dwID);
    return 1;
}

// vf90: m_by2E 0 / 5: TRUE; 1: the player is in a shared party (the party info new'd and
// freed); anything else FALSE.
int CBasicQuest::CheckParty(IGObj* pPlayer)
{
    switch (m_by2E)
    {
    case 0:
    case 5:
        return 1;
    case 1:
    {
        int nResult = 0;
        GOBJ_PARTY_INFO* pInfo = new GOBJ_PARTY_INFO;
        if (pPlayer->GetPartyInfo((DWORD_PTR)pInfo))
        {
            BYTE byFlags = pInfo->byFlags;
            if ((byFlags & 1) && (byFlags & 2))
                nResult = 1;
        }
        if (pInfo)
            delete pInfo;
        return nResult;
    }
    default:
        return 0;
    }
}

// vf91: the catch-monster target from the monster's object row and AI. A missing value
// asserts (0); a missing object leaves the block as it is (0). 1 when every value is set.
int CBasicQuest::SetCatchMonster(const char* pszCodeName, BYTE byArg)
{
    const RefObjChar* pRef = (const RefObjChar*)FindRefObj(pszCodeName);
    if (!pRef)
        return 0;
    m_pCatchMonster->m_dwRefObjID = (DWORD)pRef->ID;
    m_pCatchMonster->m_byLevel = pRef->Lvl;
    m_pCatchMonster->m_dwAI = g_pEventGameServer->GetAIOfCodeName(
        std::string(pszCodeName, strlen(pszCodeName)), 0);
    m_pCatchMonster->m_byArg = byArg;
    sQuestCatchMonster* pCatch = m_pCatchMonster;
    if (pCatch->m_dwRefObjID && pCatch->m_byLevel && pCatch->m_dwAI && pCatch->m_byArg)
        return 1;
    BSAssertFail();
    return 0;
}

// vf92: the value added once to the list of the key (find 0x5A2090; a new key gets a new list,
// an existing one is taken with operator[]).
void CBasicQuest::AddListValue(DWORD dwKey, DWORD dwValue)
{
    if (m_mapValueList.find(dwKey) == m_mapValueList.end())
    {
        std::vector<DWORD>* pVec = new std::vector<DWORD>;
        pVec->push_back(dwValue);
        m_mapValueList.insert(ValueListMap::value_type(dwKey, pVec));
        return;
    }
    std::vector<DWORD>* pVec = m_mapValueList[dwKey];
    if (std::find(pVec->begin(), pVec->end(), dwValue) == pVec->end())
        m_mapValueList[dwKey]->push_back(dwValue);
}

// vf93 (player, bParty): 2 teleporting, 5 with a cart; with bParty 1 a shared party's member
// must be within 1000 of the leader (3 otherwise; 1 without a shared party). Then 4 dropped,
// 0 in progress (1 / 7), else 0 with an achievement and 4 without.
int CBasicQuest::GetStartState(IGObj* pPlayer, BYTE byParty)
{
    if (pPlayer->GetTeleportState())
        return 2;
    if (pPlayer->IHaveCart())
        return 5;
    if (byParty == 1)
    {
        if (!IsInSharedParty(pPlayer))
            return 1;
        GOBJ_PARTY_INFO info;
        if (!pPlayer->GetPartyInfo((DWORD_PTR)&info))
            return 1;
        GOBJ_PLACE placeLeader;
        GOBJ_PLACE placeMine;
        memset(&placeLeader, 0, sizeof(placeLeader));
        memset(&placeMine, 0, sizeof(placeMine));
        GetObjPlace(pPlayer, &placeMine);
        DWORD dwLeaderJID = *(const DWORD*)info.ab0D;    // +0D the leader's JID
        if (pPlayer->GetJID() != dwLeaderJID)
        {
            if (!g_pEventGameServer->GetPlaceByJID(dwLeaderJID, &placeLeader) ||
                !g_pEventGameServer->IsInRange(&placeLeader, &placeMine, 1000))
                return 3;
        }
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 6)
        return 4;
    if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7)
        return 0;
    return pPlayer->GetQuestAchievementCount(m_dwID) != 0 ? 0 : 4;
}

// vf94
BYTE CBasicQuest::IsInSharedParty(IGObj* pPlayer)
{
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info) && (info.byFlags & 1) && (info.byFlags & 2))
        return 1;
    return 0;
}

// vf95 (quest ID, index count): a new reward block (0x3DC) from the _RefQuestReward row of the
// quest: the index list 0 .. byIndexCount, the scalars (QuestScript::CopyQuestReward), then
// every _RefQuestRewardItems row: group 0 into the item map (an item already there adds its
// count; the lookups are find 0x5A2090), groups 1 .. 5 into the group map
// (QuestScript::LoadRewardGroups' rules; a group above 5 ends the load with 0 and the block is
// deleted, which the binary leaks). Finally the block is added under the key slot 57 makes (AddReward). Without a
// reward row: asserted, logged, 0.
int CBasicQuest::LoadReward(DWORD dwQuestID, BYTE byIndexCount)
{
    RefQuestReward* pRow = GetSingleton_CGameReferenceData()->FindQuestReward(dwQuestID);
    if (!pRow)
    {
        BSAssertFail();
        g_pEventGameServer->Log(0x2000000, "Can not find QuestRewardData : QuestID [%d] ", dwQuestID);
        return 0;
    }
    m_byRewardIndexCount = byIndexCount;
    sQuestReward* pReward = new sQuestReward;
    // At most the 8 entries of m_adw00 are written (the binary writes byIndexCount + 1 and runs
    // into the gold, exp ... above 7, which the copy right after overwrites up to index 12).
    for (int i = 0; i <= byIndexCount && i < 8; ++i)
        pReward->m_adw00[i] = (DWORD)i;
    QuestScript::CopyQuestReward(pReward, pRow);
    CReferenceData::RefQuestRewardItemGroupMap* pGroups =
        GetSingleton_CGameReferenceData()->FindQuestRewardItems(dwQuestID);
    if (pGroups)
    {
        typedef std::vector<sQuestRewardGroupItem*> GroupVector;
        for (CReferenceData::RefQuestRewardItemGroupMap::iterator itGroup = pGroups->begin();
             itGroup != pGroups->end(); ++itGroup)
        {
            BYTE byGroup = itGroup->first;
            CReferenceData::RefQuestRewardItemList* pList = itGroup->second;
            if (!byGroup)
            {
                for (CReferenceData::RefQuestRewardItemList::iterator itRow = pList->begin();
                     itRow != pList->end(); ++itRow)
                {
                    const RefQuestRewardItemsRow* pItemRow = itRow->second;
                    DWORD dwItemID = pItemRow->ItemObjID;
                    sQuestReward::ItemMap::iterator it = pReward->m_mapItem.find(dwItemID);
                    if (it == pReward->m_mapItem.end())
                    {
                        sQuestRewardItem* pItem = new sQuestRewardItem;
                        pItem->m_dwItemObjID = dwItemID;
                        pItem->m_dw04 = pItemRow->dw2C;
                        pItem->m_dw08 = 0;
                        pItem->m_strRentCodeName.assign(pItemRow->str30, 0, std::string::npos);
                        pReward->m_mapItem.insert(sQuestReward::ItemMap::value_type(dwItemID, pItem));
                    }
                    else
                    {
                        it->second->m_dw04 += pItemRow->dw2C;
                    }
                }
                continue;
            }
            if (byGroup > 5)
            {
                delete pReward;
                return 0;
            }
            sQuestReward::GroupMap::iterator it = pReward->m_mapGroup.find(byGroup);
            if (it == pReward->m_mapGroup.end())
            {
                GroupVector* pVec = new GroupVector;
                for (CReferenceData::RefQuestRewardItemList::iterator itRow = pList->begin();
                     itRow != pList->end(); ++itRow)
                {
                    pVec->push_back(QuestScript::NewRewardGroupItem(itRow->second));
                }
                pReward->m_mapGroup.insert(sQuestReward::GroupMap::value_type(byGroup, pVec));
                continue;
            }
            GroupVector* pVec = it->second;
            for (CReferenceData::RefQuestRewardItemList::iterator itRow = pList->begin();
                 itRow != pList->end(); ++itRow)
            {
                const RefQuestRewardItemsRow* pItemRow = itRow->second;
                BOOL bFound = FALSE;
                for (GroupVector::iterator itItem = pVec->begin(); itItem != pVec->end(); ++itItem)
                {
                    if ((*itItem)->m_str00 == pItemRow->str0C && (*itItem)->m_dw1C == pItemRow->dw28)
                    {
                        bFound = TRUE;
                        break;
                    }
                }
                if (!bFound)
                    pVec->push_back(QuestScript::NewRewardGroupItem(pItemRow));
            }
        }
    }
    AddReward(pReward);
    return 1;
}

// vf96: the free slots against the stacks of the reward items (a choice reward: only the
// chosen ones). 0 without reward, with a missing node / object or a max stack 0 (logged).
BOOL CBasicQuest::HasRewardSlots(IGObj* pPlayer, sQuestReward* pReward)
{
    if (!pReward)
        return 0;
    int nStacks = 0;
    for (sQuestReward::ItemMap::iterator it = pReward->m_mapItem.begin();
         it != pReward->m_mapItem.end(); ++it)
    {
        sQuestRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        if (pReward->m_byType == 1 && !pItem->m_dw08)
            continue;
        const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObj(pItem->m_dwItemObjID);
        if (!pRef)
            return 0;
        int nMaxStack = pRef->MaxStack;
        if (!nMaxStack)
        {
            g_pEventGameServer->Log(0x2000001, "QuestRewardItem(%s) MaxStack is 0. Cannot Pay Quest Item",
                                    pRef->CodeName128.c_str());
            return 0;
        }
        int nFull = (int)pItem->m_dw04 / nMaxStack;
        if ((int)pItem->m_dw04 % nMaxStack)
            nStacks += nFull + 1;
        else
            nStacks += nFull;
    }
    DWORD dwSlot = 0;
    return pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot) >= nStacks;
}

// vf97 (player, NPC, group 1 .. 4, count): the group item whose unit (+1C) is the count is
// taken from the player (nCount of it) for its amount: 1 gold (capped and written back), 2
// exp, 3 SP, 4 skill points. Backup, logged 204, 1. 0 when the group or the item object is
// missing, the player has fewer items or the amount is negative; 1 (nothing done) when no
// item of the group has the count as its unit.
int CBasicQuest::ExchangeReward(IGObj* pPlayer, IGObj* pNPC, BYTE byGroup, int nCount)
{
    sQuestReward* pReward = GetReward(pPlayer);
    sQuestReward::GroupMap::iterator itGroup = pReward->m_mapGroup.find(byGroup);
    if (itGroup == pReward->m_mapGroup.end())
        return 0;
    std::vector<sQuestRewardGroupItem*>* pVec = itGroup->second;
    std::vector<sQuestRewardGroupItem*>::iterator it = pVec->begin();
    for (; it != pVec->end(); ++it)
    {
        if ((int)(*it)->m_dw1C == nCount)
            break;
    }
    if (it == pVec->end())
        return 1;   // no item of the count: nothing taken, 1 (the binary's)
    sQuestRewardGroupItem* pItem = *it;
    const char* pszName = pItem->m_str00.c_str();
    const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObj(pItem->m_dwItemObjID);
    if (!pRef || pPlayer->InquireSameItem(0, (DWORD_PTR)pszName, 2, (DWORD)-1, 1) < nCount)
        return 0;
    TakeItems(pPlayer, pRef->CodeName128.c_str(), nCount);
    int nAmount = (int)pItem->m_dw20;
    if (nAmount < 0)
        return 0;
    switch (byGroup)
    {
    case 1:
        if (nAmount >= 10000000)
            nAmount = 10000000;
        pItem->m_dw20 = (DWORD)nAmount;
        pPlayer->OffsetGold((__int64)nAmount, 1, 1, 1);
        break;
    case 2:
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)nAmount, nAmount >> 31, 0, 0, 0);
        break;
    case 3:
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), 0, 0, nAmount, nAmount >> 31, 0);
        break;
    case 4:
        pPlayer->OffsetSkillPoint((DWORD)nAmount, 1);
        break;
    default:
        break;
    }
    pPlayer->BackupData(128, 0);
    g_pEventGameServer->LogChar(pPlayer, 204, m_dwID, 0, 0);
    return 1;
}

// vf98: every item of group 0 of the reward is exchanged: what the player has of the item
// (+00) in units of +1C becomes stacks of the item object (with the rent code), stack by stack
// while a free slot exists. 0 when there is no group 0, an object is missing, the inventory is
// full or an item cannot be given; 1 at the end.
int CBasicQuest::ExchangeAll(IGObj* pPlayer)
{
    sQuestReward* pReward = GetReward(pPlayer);
    sQuestReward::GroupMap::iterator itGroup = pReward->m_mapGroup.find(0);
    if (itGroup == pReward->m_mapGroup.end())
        return 0;
    std::vector<sQuestRewardGroupItem*>* pVec = itGroup->second;
    for (std::vector<sQuestRewardGroupItem*>::iterator it = pVec->begin(); it != pVec->end(); ++it)
    {
        sQuestRewardGroupItem* pItem = *it;
        const char* pszName = pItem->m_str00.c_str();
        const char* pszRent = pItem->m_strRentCodeName.c_str();
        const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObj(pItem->m_dwItemObjID);
        if (!pRef)
            return 0;
        const char* pszCode = pRef->CodeName128.c_str();
        int nMaxStack = pRef->MaxStack;
        int nUnit = (int)pItem->m_dw1C;
        int nHave = pPlayer->InquireSameItem(0, (DWORD_PTR)pszName, 2, (DWORD)-1, 1);
        int nRest = nHave / nUnit % nMaxStack;
        int nFull = nHave / nUnit / nMaxStack;
        DWORD dwSlot = 0;
        for (int i = 0; i < nFull; ++i)
        {
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
                return 0;
            TakeItems(pPlayer, pszName, nMaxStack * nUnit);
            if (!GiveItem(pPlayer, pszCode, nMaxStack, pszRent, 0))
                return 0;
        }
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
            return 0;
        TakeItems(pPlayer, pszName, nUnit * nRest);
        if (!GiveItem(pPlayer, pszCode, nRest, pszRent, 0))
            return 0;
    }
    return 1;
}

// vf99 (player, code name, count, rent code name, the test flag): AddItem_EXT (the rent code
// only when it is a known rent entry). 1 given; else logged (the WORD result), 0.
int CBasicQuest::GiveItem(IGObj* pPlayer, const char* pszCodeName, int nCount,
                          const char* pszRentCodeName, int nArg)
{
    DWORD dwResult = (DWORD)(DWORD_PTR)this;    // the binary reuses the slot of ecx
    if (GetSingleton_CGameReferenceData()->FindRentItem(pszRentCodeName))
        pPlayer->AddItem_EXT(0, pszCodeName, nCount, &dwResult, 0, 0, nArg, 0, 0, 1, 0,
                             (INT_PTR)pszRentCodeName);
    else
        pPlayer->AddItem_EXT(0, pszCodeName, nCount, &dwResult, 0, 0, nArg, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
        return 1;
    g_pEventGameServer->Log(0x1000000, " don`t have QuestItem! CharName[%s] PayQuestItem code[%d]",
                            pPlayer->GetCharName(), (WORD)dwResult);
    return 0;
}

// sub_929540 (C136; slot 100 of CBasicQuest, by identical code folding also slot 34 of
// CNormalEvent / CEventAType; the object is not used): nCount items of the code name taken
// from pObj stack by stack (InquireSameItem 1: the first stack's count, 0: its slot). 1 when
// nCount is not above 0 or all are taken; 0 when the player has no more stacks (no assert) or a
// deletion's WORD result is not 1 (asserts).
static int TakeItemStacks(IGObj* pObj, const char* pszCodeName, int nCount)
{
    DWORD dwResult = 0;
    while (nCount > 0)
    {
        int nStack = pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, 1, (DWORD)-1, 1);
        if (!nStack)
            return 0;
        int nSlot = pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, 0, (DWORD)-1, 1);
        if (nCount < nStack)
        {
            pObj->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult, 0, 0);
            if ((WORD)dwResult == 1)
                return 1;
            BSAssertFail();
            return 0;
        }
        pObj->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nStack, (DWORD_PTR)&dwResult, 0, 0);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            return 0;
        }
        nCount -= nStack;
    }
    return 1;
}

int CBasicQuest::TakeItems(IGObj* pObj, const char* pszCodeName, int nCount)
{
    return TakeItemStacks(pObj, pszCodeName, nCount);
}

int CNormalEvent::TakeItems(IGObj* pObj, const char* pszCodeName, int nCount)
{
    return TakeItemStacks(pObj, pszCodeName, nCount);
}

// vf101: the choice marks of the reward items cleared (no node check). eax: the item map's
// address (0 without a reward).
INT_PTR CBasicQuest::ClearRewardSelection(IGObj* pPlayer)
{
    sQuestReward* pReward = GetReward(pPlayer);
    if (!pReward)
        return 0;
    for (sQuestReward::ItemMap::iterator it = pReward->m_mapItem.begin();
         it != pReward->m_mapItem.end(); ++it)
    {
        it->second->m_dw08 = 0;
    }
    return (INT_PTR)&pReward->m_mapItem;
}

// vf13 (__thiscall, the quest not read): the quest's script file run in the quest scripts'
// state (CScriptState::DoFile); a failure asserts.
void CBasicQuest::OnScriptReset13(DWORD dwID, const char* pszCodeName)
{
    std::string strPath;
    strPath.assign("./Script/VIETNAM/", 0x11);
    strPath.append(pszCodeName, strlen(pszCodeName));
    g_pQuestScriptData->m_Block.m_dwQuestID = dwID;
    if (!g_QuestScriptState.DoFile(strPath.c_str()))
        BSAssertFail();
}

// vf14
void CBasicQuest::OnScriptReset14(DWORD dwID, const char* pszCodeName)
{
    g_pQuestScriptData->m_Block.m_dwQuestID = dwID;
    BuildMissions(pszCodeName);
}

// vf15 (jmp sub_869B60).
void CBasicQuest::Slot15()
{
    QuestScript_LoadFiles();
}

// ---------------------------------------------------------------------------------------------
// C124: the constructor, the destructor and the mission set-up of the script (sub_929660)

// CBasicQuest::ctor (0x91E200; the code name in edx, the object pushed). The script host
// (sub_869AE0) runs for every quest object: BUG(GS-3676).
CBasicQuest::CBasicQuest(const char* pszCodeName)
    : CQuestBase(pszCodeName), m_bReady(0), m_dw304(0), m_byBlockOperation(0), m_bContents(0),
      m_bEvent17(0), m_dw484(0), m_bOneKillPerEvent(0), m_dw48C(1), m_byRewardIndexCount(0),
      m_byRewardKey(0), m_bRepeatable(0), m_bRetryAfterDrop(0), m_by56C(0)
{
    m_apszAnswer[0] = "SN_TALK_COMMON_OK";
    m_apszAnswer[1] = "SN_TALK_COMMON_ACCEPT";
    m_apszAnswer[2] = "SN_TALK_COMMON_DENY";
    m_apszAnswer[3] = "SN_TALK_COMMON_PREVIOUS";
    m_apszAnswer[4] = "SN_TALK_COMMON_NEXT";
    m_apszAnswer[5] = "SN_TALK_COMMON_REWARD";
    memset(m_abPreQuestCount, 1, sizeof(m_abPreQuestCount));
    m_dwID = 0;
    m_570.wValue = 1;
    m_570.wSet = 1;
}

// CBasicQuest::dtor (0x91E4F0): the compiler's (the vectors, the two maps, the handler links,
// then ~CQuestBase); the objects the vectors point to are not freed here (slot 82 does).
CBasicQuest::~CBasicQuest()
{
}

// sub_929660 (code name in ecx, quest in edx): the script function "<code name>()" fills the
// script block; its values are copied into the quest, the missions are built by kind and the
// reward is loaded (slot 95). A script that fails asserts and leaves the quest as it is.
void CBasicQuest::BuildMissions(const char* pszCodeName)
{
    std::string strCall;
    strCall.assign(pszCodeName, strlen(pszCodeName));
    strCall.append("()", 2);
    if (!g_QuestScriptState.DoString(strCall.c_str()))
    {
        BSAssertFail();
        return;
    }
    m_vecPreQuest.erase(m_vecPreQuest.begin(), m_vecPreQuest.end());
    m_vecMissionNPC.erase(m_vecMissionNPC.begin(), m_vecMissionNPC.end());
    m_vecNPC2.erase(m_vecNPC2.begin(), m_vecNPC2.end());
    m_vecAnyPreQuest.erase(m_vecAnyPreQuest.begin(), m_vecAnyPreQuest.end());
    m_pCondition->m_vecAllItem.erase(m_pCondition->m_vecAllItem.begin(),
                                     m_pCondition->m_vecAllItem.end());

    sQuestScriptBlock* pBlock = &g_pQuestScriptData->m_Block;
    m_pCondition->m_dwFlags = pBlock->m_dwFlags;
    m_by2D = pBlock->m_byAchievementLimit;
    m_pCondition->m_dwPartyLevel = pBlock->m_dwPartyLevel;
    m_pCondition->m_nMinLevel = pBlock->m_nMinLevel;
    m_pCondition->m_byJob = pBlock->m_byJob;
    m_by2E = pBlock->m_byDivideType;
    m_pCondition->m_bJobEqual = pBlock->m_bJobEqual;
    m_pCondition->m_byCountry = pBlock->m_byCountry;
    // Only the first needed item is taken.
    if (!pBlock->m_vec2F94.empty())
        m_pCondition->m_vecAllItem.push_back(std::string(pBlock->m_vec2F94.at(0).c_str()));

    m_pNPCList->m_dwFlags = pBlock->m_dwStartMethod;
    m_pNPCList->m_nCount = pBlock->m_nNPCHandlerCount;
    for (int i = 0; i < m_pNPCList->m_nCount; ++i)
        m_pNPCList->m_apszNPC[i] = pBlock->m_apszStartNPC[i];

    for (size_t i = 0; i < pBlock->m_vec2FA4.size(); ++i)
        m_vecPreQuest.push_back(std::string(pBlock->m_vec2FA4.at(i).c_str()));
    for (size_t i = 0; i < pBlock->m_vec2FB4.size(); ++i)
        m_vecAnyPreQuest.push_back(std::string(pBlock->m_vec2FB4.at(i).c_str()));
    for (size_t i = 0; i < pBlock->m_vec2F74.size(); ++i)
        m_vecMissionNPC.push_back(std::string(pBlock->m_vec2F74.at(i).c_str()));
    for (size_t i = 0; i < pBlock->m_vec2F84.size(); ++i)
        m_vecNPC2.push_back(std::string(pBlock->m_vec2F84.at(i).c_str()));

    m_pCondition->m_nTimeLimit = pBlock->m_nTimeLimit;
    m_pCondition->m_by1D = pBlock->m_byDifferentString;
    // At most eight counts fit m_abPreQuestCount.
    for (int i = 0; pBlock->m_nDependencyCount > i && i < 8; ++i)
        ((BYTE*)m_abPreQuestCount)[i] = (BYTE)pBlock->m_anDependency[i];
    m_pCondition->m_nTimeKind = pBlock->m_nTimeKind;
    m_pCondition->m_nRepeatMax = pBlock->m_nRepeatMax;

    // The missions (m_dw484 is the mission count of LuaSetMissionDataSize).
    m_dw484 = (DWORD)pBlock->m_nMissionCount;
    for (int m = 0; m < (int)m_dw484; ++m)
    {
        pBlock = &g_pQuestScriptData->m_Block;
        switch (pBlock->m_anMissionKind[m])
        {
        case QUEST_MISSION_KILL_MONSTER:
        {
            sQuestMission2* pMission = new sQuestMission2;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = (DWORD)pBlock->m_anMissionKind[m];
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_nMonsterCount = pBlock->m_anMonsterCount[m];
            pMission->m_dw109 = (DWORD)pBlock->m_anMission1780[m];
            if (pBlock->m_abyExtended[m] == 1)
            {
                for (int i = 0; pBlock->m_anMonster880Count[m] > i; ++i)
                    pMission->m_ab10D[i] = (BYTE)pBlock->m_aanMonster880[m][i];
                pMission->m_dw14E = (DWORD)pBlock->m_anMission1F90[m];
            }
            else
            {
                pMission->m_ab10D[0] = (BYTE)pBlock->m_aanMonster880[m][0];
            }
            for (int i = 0; pBlock->m_anMonsterCount[m] > i; ++i)
                pMission->m_adwMonster[i] = (DWORD_PTR)pBlock->m_aapszMonster[m][i];
            pMission->m_dw149 = (DWORD)pBlock->m_anMission17A0[m];
            pMission->m_by14D = (BYTE)pBlock->m_anMission17C0[m];
            m_vecMission.push_back(pMission);
            break;
        }
        case QUEST_MISSION_KILL_PLAYER:
        {
            sQuestMission12* pMission = new sQuestMission12;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = (DWORD)pBlock->m_anMissionKind[m];
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_dw31 = (DWORD)pBlock->m_anMission17A0[m];
            pMission->m_dw15 = pBlock->m_adwKillPlayerFlags[m];
            pMission->m_setWord.insert(pBlock->m_wKillPlayerSet);
            pMission->m_by19 = (BYTE)pBlock->m_anKillPlayer820[m];
            pMission->m_byCount = (BYTE)pBlock->m_anKillPlayerCount[m];
            if (pMission->m_byCount > 6)                // the six BYTEs of m_ab1E
                pMission->m_byCount = 6;
            for (int i = 0; i < pMission->m_byCount; ++i)
                ((BYTE*)pMission->m_ab1E)[i] = pBlock->m_aabyKillPlayer[m][i];
            m_vecMission.push_back(pMission);
            break;
        }
        case QUEST_MISSION_GATHER_FROM_MONSTER:
        {
            sQuestMission1* pMission = new sQuestMission1;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = (DWORD)pBlock->m_anMissionKind[m];
            pMission->m_dwNPCCodeName = (DWORD_PTR)pBlock->m_apszMissionNPC[m];
            if (pBlock->m_abyExtended[m] == 1)
            {
                pMission->m_bTakeAll = (DWORD)pBlock->m_anMission1CD4[m];
                pMission->m_byPayKind = (BYTE)pBlock->m_anPayKind[m];
                pMission->m_dw10D = (DWORD)pBlock->m_anMission1780[m];
                for (int i = 0; pBlock->m_anMonster880Count[m] > i; ++i)
                    pMission->m_ab111[i] = (BYTE)pBlock->m_aanMonster880[m][i];
                pMission->m_nGoldPerItem = pBlock->m_anGoldPerItem[m];
                pMission->m_nExpPerItem = pBlock->m_anExpPerItem[m];
                pMission->m_nSPExpPerItem = pBlock->m_anSPExpPerItem[m];
            }
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_nMonsterCount = pBlock->m_anMonsterCount[m];
            for (int i = 0; i < pMission->m_nMonsterCount; ++i)
            {
                pMission->m_adwMonster[i] = (DWORD_PTR)pBlock->m_aapszDropMonster[m][i];
                pMission->m_afDropRatio[i] = pBlock->m_aafDropRatio[m][i];
            }
            pMission->m_nItemNeed = pBlock->m_anItemNeed[m];
            pMission->m_dwItemCodeName = (DWORD_PTR)pBlock->m_apszItemCodeName[m];
            m_vecMission.push_back(pMission);
            break;
        }
        case QUEST_MISSION_DIFFERENT_QUEST_CLEAR:
        {
            // BUG(GS-3673): the mission is filled but never added to m_vecMission (it leaks and
            // the quest has no kind-9 mission).
            sQuestMission9* pMission = new sQuestMission9;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = (DWORD)pBlock->m_anMissionKind[m];
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_dw15 = (DWORD)pBlock->m_anDifferentQuest[m];
            pMission->m_pszQuestCodeName = pBlock->m_apszDifferentQuest[m];
            break;
        }
        case QUEST_MISSION_DIALOG:
        {
            sQuestMission6* pMission = new sQuestMission6;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = QUEST_MISSION_DIALOG;
            // The second start NPC of the block for every dialog mission (+0xD8, as the
            // original).
            pMission->m_dw15 = (DWORD_PTR)pBlock->m_apszStartNPC[1];
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_by6A = 1;
            pMission->m_adw1E[0] = (DWORD_PTR)pBlock->m_aapszTalk[m][0];
            m_vecMission.push_back(pMission);
            break;
        }
        case QUEST_MISSION_DELIVER_ITEM:
        {
            sQuestMission3* pMission = new sQuestMission3;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
            pMission->m_dw15 = (DWORD_PTR)pBlock->m_apszDeliverNPC[m];
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_by110 = 1;
            BYTE byCount = (BYTE)pBlock->m_anDeliverCount[m];
            pMission->m_by19 = byCount;
            for (int i = 0; i < byCount; ++i)
            {
                pMission->m_adw1A[i] = (DWORD)pBlock->m_aanDeliverCount[m][i];
                pMission->m_adw42[i] = (DWORD_PTR)pBlock->m_aapszDeliverItem[m][i];
            }
            if (pBlock->m_abyExtended[m] == 1)
            {
                pMission->m_by6A = pBlock->m_abyDeliver2Count[m];
                for (int i = 0; pBlock->m_abyDeliver2Count[m] > i; ++i)
                {
                    pMission->m_adw6B[i] = (DWORD)pBlock->m_aanDeliver2Count[m][i];
                    pMission->m_adw93[i] = (DWORD_PTR)pBlock->m_aapszDeliver2Item[m][i];
                }
                pMission->m_byBF = pBlock->m_abyDeliverTalkCount[m];
                for (int i = 0; pBlock->m_abyDeliverTalkCount[m] > i; ++i)
                    pMission->m_adwC0[10 + i] = (DWORD_PTR)pBlock->m_aapszDeliverTalk[m][i];
                pMission->m_adwC0[18] = (DWORD_PTR)pBlock->m_apszMission1CB4[m];
                pMission->m_dw10C = (DWORD)pBlock->m_anMission1CD4[m];
                pMission->m_by110 = pBlock->m_abyMission1CF4[m];
                pMission->m_dw111 = (DWORD)pBlock->m_anMission1CFC[m];
                pMission->m_dw115 = (DWORD)pBlock->m_anGoldPerItem[m];
                pMission->m_dw119 = (DWORD)pBlock->m_anExpPerItem[m];
                pMission->m_dw11D = (DWORD)pBlock->m_anSPExpPerItem[m];
                for (int i = 0; pBlock->m_anTalkCount[m] > i; ++i)
                    pMission->m_adwC0[i] = (DWORD_PTR)pBlock->m_aapszTalk[m][i];
            }
            else
            {
                pMission->m_adwC0[0] = (DWORD_PTR)pBlock->m_aapszTalk[m][0];
            }
            m_vecMission.push_back(pMission);
            break;
        }
        case QUEST_MISSION_TALISMAN:
        {
            sQuestMission13* pMission = new sQuestMission13;
            pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
            pMission->m_dw04 = m_dwID;
            pMission->m_by08 = pBlock->m_abyMissionIndex[m];
            pMission->m_dw09 = QUEST_MISSION_TALISMAN;
            pMission->m_dw0D = (DWORD_PTR)pBlock->m_apszContents[m];
            pMission->m_dw15 = (DWORD_PTR)pBlock->m_apszMissionNPC[m];
            pMission->m_pszThemeCodeName = pBlock->m_apszTalismanTheme[m];
            pMission->m_dw1D = (DWORD)pBlock->m_anMission1CD4[m];
            m_vecMission.push_back(pMission);
            break;
        }
        }
    }

    pBlock = &g_pQuestScriptData->m_Block;
    m_byRewardIndexCount = (BYTE)pBlock->m_nRewardIndexCount;
    LoadReward(m_dwID, m_byRewardIndexCount);

    // The NPCs and their menu strings. The talk strings +0x4C0 .. +0x4FF are the first NPC's
    // sixteen (copied again for every NPC); the talk menu title of each NPC is its GREETING
    // when the block has more than one start NPC.
    pBlock = &g_pQuestScriptData->m_Block;
    for (int i = 0; i < pBlock->m_nNPCCount; ++i)
    {
        m_apszNPCCodeName[i] = pBlock->m_apszNPC[i];
        memcpy(&m_pszTalkProgress, pBlock->m_aapszMenu[0], 16 * sizeof(const char*));
        for (int k = 0; k < 16; ++k)
            m_aapszNPCMenu[i][k] = pBlock->m_aapszMenu[i][k];
        pBlock = &g_pQuestScriptData->m_Block;
        if (pBlock->m_nNPCHandlerCount > 1)
            m_adwTalkMenuTitle[i] = (DWORD_PTR)pBlock->m_aapszMenu[i][8];
    }

    m_nScriptFuncCount = pBlock->m_nScriptFuncCount;
    if (m_nScriptFuncCount <= 0)
    {
        m_nScriptFuncCount = 0;
    }
    else
    {
        for (int i = 0; i < 10; ++i)
            m_apszScriptFunc[i] = pBlock->m_apszScriptFunc[i];
    }
    m_dw304 = pBlock->m_dwBC;

    // BUG(GS-3674): the mission NPC list (m_vec2F74) is not emptied: without a new
    // LuaSetStartCodition the next quest gets these NPCs too.
    pBlock->m_vec2FA4.erase(pBlock->m_vec2FA4.begin(), pBlock->m_vec2FA4.end());
    pBlock->m_vec2FB4.erase(pBlock->m_vec2FB4.begin(), pBlock->m_vec2FB4.end());
    pBlock->m_vec2F94.erase(pBlock->m_vec2F94.begin(), pBlock->m_vec2F94.end());
    pBlock->m_vec2F84.erase(pBlock->m_vec2F84.begin(), pBlock->m_vec2F84.end());
}

// ---------------------------------------------------------------------------------------------
// Chunk 124m: the mission handlers (0x91BB70 .. 0x91E200; MissionBase.h). The event slots get
// (mission, object, event, kind, other object); the kill / gather slots count for the player
// pObj, the talk slots (event 1) are the NPC's (pObj) with the player in pOther, the drop slot
// (event 6) is the monster's with the player in pOther.

// The static mission handlers (template Q004: the dynamic initializers sub_91BB80 .. sub_91DFD0
// run CMissionBase's constructor sub_934DD0 and store the vftable of the kind; their atexit
// destructors sub_AD7760 .. sub_AD7A80 are the compiler's).
CMissionKillMonster             g_MissionKillMonster;               // 0xD6751C sub_91BB80
CMissionKillPlayer              g_MissionKillPlayer;                // 0xD67520 sub_91BF90
CMissionGatherItemFromMonster   g_MissionGatherItemFromMonster;     // 0xD67524 sub_91C470
CMissionDeliverItem             g_MissionDeliverItem;               // 0xD67528 sub_91C9A0
CMissionGatherItemFromNpc       g_MissionGatherItemFromNpc;         // 0xD6752C sub_91D0E0
CMissionDifferentQuestClear     g_MissionDifferentQuestClear;       // 0xD67530 sub_91D310
CMissionChangeItem              g_MissionChangeItem;                // 0xD67534 sub_91D4E0
CMissionDialog                  g_MissionDialog;                    // 0xD67538 sub_91D710
CMissionCatchMonster            g_MissionCatchMonster;              // 0xD6753C sub_91DBE0
CMissionTimeCheck               g_MissionTimeCheck;                 // 0xD67540 sub_91DE00
CMissionTalismanCollection      g_MissionTalismanCollection;        // 0xD67544 sub_91DFD0

// The kill counter of the player's quest data a kill mission counts in (sQuestMission2::m_by14D,
// sQuestMission12::m_by35); NULL (the caller asserts) for another value.
static WORD* MissionKillCounter(sBasicQuestData* pData, BYTE byCounter)
{
    switch (byCounter)
    {
    case 0: return &pData->m_w06;
    case 1: return &pData->m_w0A;
    case 2: return &pData->m_w0C;
    }
    return NULL;
}

// The end of the slots 2: the mission's bit in m_byRewardKey. Set already, or without the
// flag (bFlag FALSE): 0. Else it is set, the data saved, 2.
static BYTE MissionSetDone(sQuestMissionHead* pMission, IGObj* pPlayer, sBasicQuestData* pData,
                           BOOL bFlag)
{
    BYTE byBit = (BYTE)(1 << pMission->m_by08);
    if ((pData->m_byRewardKey & byBit) || !bFlag)
        return 0;
    pData->m_byRewardKey |= byBit;
    pPlayer->SaveQuestNow(pMission->m_dw04);
    return 2;
}

// The kill step of OnEvent04 / OnEvent53 (inlined in both): the counter + 1 below the count
// needed (the quest data's m_by08 1 when it is reached; status 1 -> 7; saved).
static void MissionCountKill(sQuestMissionHead* pMission, IGObj* pPlayer, sBasicQuestData* pData,
                             BYTE byCounter, int nNeed)
{
    WORD* pwCounter = MissionKillCounter(pData, byCounter);
    if (!pwCounter)
    {
        BSAssertFail();
        return;
    }
    if ((int)*pwCounter >= nNeed)
        return;
    WORD wCount = (WORD)(*pwCounter + 1);
    *pwCounter = wCount;
    if (nNeed == (int)wCount)
        pData->m_by08 = 1;
    if (pPlayer->GetQuestStatus(pMission->m_dw04) == 1)
        pPlayer->UpdateQuestStatus(pMission->m_dw04, 7, 1, 1);
    pPlayer->SaveQuestNow(pMission->m_dw04);
}

// The kill count of the slots 2 (inlined): 1 (not done) below the count needed; an unknown
// counter is asserted and counts as reached.
static BOOL MissionKillsMissing(sBasicQuestData* pData, BYTE byCounter, int nNeed)
{
    WORD* pwCounter = MissionKillCounter(pData, byCounter);
    if (!pwCounter)
    {
        BSAssertFail();
        return FALSE;
    }
    return (int)*pwCounter < nNeed;
}

// The count of the slots 3 of the kill missions: the counter's value, 0 (asserted) for an
// unknown counter.
static int MissionKillCount(const WORD* pData, BYTE byCounter)
{
    switch (byCounter)
    {
    case 0: return pData[3];
    case 1: return pData[5];
    case 2: return pData[6];
    }
    BSAssertFail();
    return 0;
}

int SendMissionContents(CMissionBase* pHandler, sQuestMissionHead* pMission, IGObj* pPlayer,
                        int nArg, DWORD_PTR dwCodeName, int nCount)
{
    BYTE byState = pHandler->CheckMission(pMission, pPlayer, nArg, dwCodeName);
    // the low byte of the pushed mission pointer replaced (the binary's stack slot reuse)
    DWORD dwState = ((DWORD_PTR)pMission & ~0xFFu) | byState;
    return pPlayer->UpdateQuestContentsString(pMission->m_dw04, (BYTE)(pMission->m_by08 + 1),
                                              pMission->m_dw0D, 1, (DWORD)nCount, 0, 0, dwState,
                                              (DWORD)nArg);
}

// --- CMissionKillMonster (kind 2, sQuestMission2) ---

// vf07 (0x91BBE0, event 4: pObj the player, pOther the monster). A running quest (status 1 /
// 7) counts the monster when it is one of the mission's (and of its class, with m_dw109);
// 0 otherwise. 1 after the count (the contents sent with m_dw14E).
int CMissionKillMonster::OnEvent04(MISSION_EVENT_ARGS)
{
    sQuestMission2* p = (sQuestMission2*)pMission;
    if (pObj->GetQuestStatus(p->m_dw04) != 1 && pObj->GetQuestStatus(p->m_dw04) != 7)
        return 0;
    sBasicQuestData* pData = QuestData(pObj, p->m_dw04);
    if (!pData)
        return 0;
    if (p->m_nMonsterCount <= 0)
        return 0;
    int i = 0;
    for (;;)
    {
        if (!p->GetServer()->CompareText(pOther->GetCodeName(),
                                         (const char*)p->m_adwMonster[i]) &&
            (!p->m_dw109 || p->m_ab10D[i] == pOther->GetMonsterClass()))
        {
            break;
        }
        if (++i >= p->m_nMonsterCount)
            return 0;
    }
    MissionCountKill(p, pObj, pData, p->m_by14D, (int)p->m_dw149);
    if (p->m_dw14E)
        UpdateContents(p, pObj, 0, 0, 0);
    return 1;
}

// vf02 (0x91BDB0)
BYTE CMissionKillMonster::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                       DWORD_PTR dwCode)
{
    sQuestMission2* p = (sQuestMission2*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if (MissionKillsMissing(pData, p->m_by14D, (int)p->m_dw149))
        return 1;
    return MissionSetDone(p, pPlayer, pData, TRUE);
}

// vf03 (0x91BE70): the kill counter as the count.
INT_PTR CMissionKillMonster::UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                        DWORD_PTR dwCodeName, INT_PTR nZero)
{
    sQuestMission2* p = (sQuestMission2*)pMission;
    INT_PTR nResult = pPlayer->GetQuestData(p->m_dw04);
    if (!nResult || !p->m_dw14E)
        return nResult;
    int nCount = MissionKillCount((const WORD*)nResult, p->m_by14D);
    return SendMissionContents(this, p, pPlayer, nArg, dwCodeName, nCount);
}

// --- CMissionKillPlayer (kind 12, sQuestMission12) ---

// sub_91C130
BOOL CMissionKillPlayer::IsTarget(const sQuestMission12* pMission, IGObj* pVictim)
{
    if (pVictim->GetLevel() < pMission->m_by19)
        return FALSE;
    if (pMission->m_by1A && pVictim->GetLevel() > pMission->m_by1A)
        return FALSE;
    const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj((int)pVictim->GetRefObjID());
    if (!pRef)
        BSAssertFail();
    if (pMission->m_by1B != 3 && pMission->m_by1B != pRef->Country)
        return FALSE;
    if (pMission->m_by1C != 3 && pMission->m_by1C == pRef->Country)
        return FALSE;
    pRef = GetSingleton_CGameReferenceData()
               ->FindRefObj((int)pVictim->GetRefObjID());
    if (!pRef)
        BSAssertFail();
    if (pMission->m_by24 != 2 && pMission->m_by24 != ((const RefObjChar*)pRef)->CharGender)
        return FALSE;
    if (!pMission->m_byCount)
        return FALSE;
    BOOL bJob = FALSE;
    for (BYTE i = 0; i < pMission->m_byCount; ++i)
    {
        if (pMission->m_ab1E[i] == pVictim->GetJobState())
            bJob = TRUE;
    }
    if (!bJob)
        return FALSE;
    GOBJ_ENTRY_POINT pos;
    pVictim->GetPosInfo(&pos);
    return pMission->m_setWord.find(pos.wRegionID) != pMission->m_setWord.end();
}

// vf08 (0x91BFF0, event 53: pObj the player, pOther the victim).
int CMissionKillPlayer::OnEvent53(MISSION_EVENT_ARGS)
{
    sQuestMission12* p = (sQuestMission12*)pMission;
    if (pObj->GetQuestStatus(p->m_dw04) != 1 && pObj->GetQuestStatus(p->m_dw04) != 7)
        return 0;
    sBasicQuestData* pData = QuestData(pObj, p->m_dw04);
    if (!pData || !IsTarget(p, pOther))
        return 0;
    MissionCountKill(p, pObj, pData, p->m_by35, (int)p->m_dw31);
    if (p->m_dw36)
        UpdateContents(p, pObj, 0, 0, 0);
    return 1;
}

// vf02 (0x91C2A0)
BYTE CMissionKillPlayer::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                      DWORD_PTR dwCode)
{
    sQuestMission12* p = (sQuestMission12*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if (MissionKillsMissing(pData, p->m_by35, (int)p->m_dw31))
        return 1;
    return MissionSetDone(p, pPlayer, pData, TRUE);
}

// vf03 (0x91C350)
INT_PTR CMissionKillPlayer::UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                       DWORD_PTR dwCodeName, INT_PTR nZero)
{
    sQuestMission12* p = (sQuestMission12*)pMission;
    INT_PTR nResult = pPlayer->GetQuestData(p->m_dw04);
    if (!nResult || !p->m_dw36)
        return nResult;
    int nCount = MissionKillCount((const WORD*)nResult, p->m_by35);
    return SendMissionContents(this, p, pPlayer, nArg, dwCodeName, nCount);
}

// --- CMissionGatherItemFromMonster (kind 1, sQuestMission1) ---

// The quest states the gather slots work in (1, 7 and 8: paid quests still drop).
static BOOL GatherQuestRunning(IGObj* pPlayer, DWORD dwQuestID)
{
    return pPlayer->GetQuestStatus(dwQuestID) == 1 || pPlayer->GetQuestStatus(dwQuestID) == 7 ||
           pPlayer->GetQuestStatus(dwQuestID) == 8;
}

// vf07 (0x91C4D0, event 4: pObj the player, pOther the monster). The monster of the mission
// (index kept in the quest data's m_by05) gets the drop handler (event 6) while the item count
// is not reached or the mission pays per item (m_byPayKind 1); status -> 7.
int CMissionGatherItemFromMonster::OnEvent04(MISSION_EVENT_ARGS)
{
    sQuestMission1* p = (sQuestMission1*)pMission;
    if (!GatherQuestRunning(pObj, p->m_dw04))
        return 0;
    sBasicQuestData* pData = QuestData(pObj, p->m_dw04);
    if (!pData)
        return 0;
    if (p->m_nMonsterCount <= 0)
        return 0;
    int i = 0;
    for (;;)
    {
        if (!p->GetServer()->CompareText(pOther->GetCodeName(),
                                         (const char*)p->m_adwMonster[i]) &&
            (!p->m_dw10D || p->m_ab111[i] == pOther->GetMonsterClass()))
        {
            break;
        }
        if (++i >= p->m_nMonsterCount)
            return 0;
    }
    if (CheckMission(p, pObj, 0, 0) != 1 && p->m_byPayKind != 1)
        return 0;
    if (!p->m_byPayKind && pObj->GetQuestStatus(p->m_dw04) == 8)
        return 0;
    pData->m_by05 = (BYTE)i;
    pObj->UpdateQuestStatus(p->m_dw04, 7, 1, 1);
    pObj->SaveQuestNow(p->m_dw04);
    pOther->RegisterEventHandler(1, p->m_dw04, 6);
    return 1;
}

// vf09 (0x91C660, event 6: pObj the monster, pOther the player): the drop ratio of the
// monster index; the item dropped for the player (ForceDropItem: the item, m_dw245, the
// player's game ID).
int CMissionGatherItemFromMonster::OnEvent06(MISSION_EVENT_ARGS)
{
    sQuestMission1* p = (sQuestMission1*)pMission;
    if (!GatherQuestRunning(pOther, p->m_dw04))
        return 0;
    sBasicQuestData* pData = QuestData(pOther, p->m_dw04);
    if (!pData || !p->GetServer()->CheckPercent(p->m_afDropRatio[pData->m_by05]))
        return 0;
    if (CheckMission(p, pOther, 0, 0) != 1 && p->m_byPayKind != 1)
        return 0;
    DWORD dwGameID = pOther->GetGameID();
    pObj->ForceDropItem(p->m_dwItemCodeName, p->m_dw245, dwGameID, 0, 0, 0, 0, 0);
    return 1;
}

// 0x91E030 (slot 10, event 9: also CMissionTalismanCollection's slot 22): the contents sent;
// 1.
int CMissionGatherItemFromMonster::OnEvent09(MISSION_EVENT_ARGS)
{
    UpdateContents(pMission, pObj, 0, 0, 0);
    return 1;
}

// vf16 (0x91C750, event 15: pObj the player, pOther the item). The mission's item: event
// result 0 while the count is not reached, 1 for a pay-per-item mission. 0 without mission.
int CMissionGatherItemFromMonster::OnEvent15(MISSION_EVENT_ARGS)
{
    sQuestMission1* p = (sQuestMission1*)pMission;
    if (!p)
        return 0;
    const char* pszItem = pOther->GetCodeName();
    const char* pszMission = (const char*)p->m_dwItemCodeName;
    int nItemLen = lstrlenA(pszItem);
    int nMissionLen = lstrlenA(pszMission);
    if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszMission, nMissionLen,
                       pszItem, nItemLen) == CSTR_EQUAL)
    {
        if (!CheckMission(p, pObj, 0, 0))
            pObj->SetEventResult(0);
        if (p->m_byPayKind == 1)
            pObj->SetEventResult(1);
    }
    return 1;
}

// vf02 (0x91C7F0): the items needed in the inventory (InquireSameItem kind 2). C124m: the
// flag m_bTakeAll (+0x249, BuildMissions' m_anMission1CD4) is the contents flag of every kind.
BYTE CMissionGatherItemFromMonster::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer,
                                                 int nArg, DWORD_PTR dwCode)
{
    sQuestMission1* p = (sQuestMission1*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if (pPlayer->InquireSameItem(0, p->m_dwItemCodeName, 2, (DWORD)-1, 0) < p->m_nItemNeed)
        return 1;
    return MissionSetDone(p, pPlayer, pData, p->m_bTakeAll);
}

// vf03 (0x91C890): the item count as the count.
INT_PTR CMissionGatherItemFromMonster::UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer,
                                                  int nArg, DWORD_PTR dwCodeName, INT_PTR nZero)
{
    sQuestMission1* p = (sQuestMission1*)pMission;
    INT_PTR nResult = pPlayer->GetQuestData(p->m_dw04);
    if (!nResult || !p->m_bTakeAll)
        return nResult;
    int nCount = pPlayer->InquireSameItem(0, p->m_dwItemCodeName, 2, (DWORD)-1, 0);
    return SendMissionContents(this, p, pPlayer, nArg, dwCodeName, nCount);
}

// --- CMissionDeliverItem (kind 3, sQuestMission3) ---
// m_adwC0: [0] the reward text, [1] the not-ready text, [2] the inventory-full text, [1 + p] /
// [2 + p] the pages, [9 + p] / [10] their answers; m_adw93[10] (+0xBB) the NPC's handler.

static const char* const s_pszTalkOK = "SN_TALK_COMMON_OK";

// vf05 (0x91CA00, event 1: pObj the NPC, pOther the player; kind 0: the talk opened, 2: an
// answer). The items of list 1 (m_adw42 / m_adw1A) are taken, the ones of list 2 (m_adw93 /
// m_adw6B) given; 1 when that was done, 0 otherwise.
int CMissionDeliverItem::OnEvent01(MISSION_EVENT_ARGS)
{
    sQuestMission3* p = (sQuestMission3*)pMission;
    IGObj* pPlayer = pOther;
    if (pPlayer->GetQuestStatus(p->m_dw04) == 4)
        return 0;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
        return 0;
    if (p->GetServer()->CompareText(pObj->GetCodeName(), (const char*)p->m_dw15))
        return 0;
    sQuestMenuContext* pMenu = MenuContext(pPlayer);
    DWORD dwResult = 1;
    if (nKind == 0)
    {
        for (int i = 0; i < p->m_by19; ++i)
        {
            if (pPlayer->InquireSameItem(0, p->m_adw42[i], 2, 0, 1) < (int)p->m_adw1A[i])
                dwResult = 0;
        }
        for (int i = 0; i < p->m_by6A; ++i)
        {
            if (pPlayer->InquireSameItem(0, p->m_adw93[i], 2, 0, 1) == (int)p->m_adw6B[i])
                dwResult = 0;
        }
        if (pData->m_bStarted == 1 && dwResult)
        {
            pMenu->m_dwPage = 10;
            const char* apszAnswer[2] = { "SN_TALK_COMMON_OK", "SN_TALK_COMMON_REWARD" };
            if (p->m_byBF)
            {
                pMenu->m_dwPage = 40;
                pMenu->m_by00 = 1;
                pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[0], (DWORD_PTR)&p->m_adwC0[10], 1,
                                  p->m_adw93[10], 0, 0);
                return 0;
            }
            if (p->m_by110 == 1)
            {
                pData->m_byRewardKey = 1;
                pPlayer->SaveQuestNow(p->m_dw04);
                pPlayer->ShowRewardWindow(p->m_dw04, 4, p->m_adwC0[0], p->m_adw93[10]);
                return 0;
            }
            // two answers, the count pushed is 1
            pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[0], (DWORD_PTR)apszAnswer, 1,
                              p->m_adw93[10], 0, 0);
        }
        else
        {
            pMenu->m_dwPage = 9;
            const char* pszOK = s_pszTalkOK;
            pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[1], (DWORD_PTR)&pszOK, 1,
                              p->m_adw93[10], 0, 0);
        }
        return 0;
    }
    if (nKind != 2)
        return 0;
    if (pMenu->m_dwPage == 40)
    {
        BYTE byPage = pMenu->m_by00;
        if (byPage == p->m_byBF)
        {
            pMenu->m_dwPage = 10;
            const char* pszOK = s_pszTalkOK;
            if (p->m_by110 == 1)
            {
                pData->m_byRewardKey = 1;
                pPlayer->ShowRewardWindow(p->m_dw04, 4, p->m_adwC0[2 + byPage], p->m_adw93[10]);
                return 0;
            }
            pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[2 + byPage], (DWORD_PTR)&pszOK, 1,
                              p->m_adw93[10], 0, 0);
            return 0;
        }
        if (byPage >= p->m_byBF)
        {
            BSAssertFail();
            return 0;
        }
        ++byPage;
        pMenu->m_by00 = byPage;
        pMenu->m_dwPage = 40;
        pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[1 + byPage],
                          (DWORD_PTR)&p->m_adwC0[9 + byPage], 1, p->m_adw93[10], 0, 0);
        return 0;
    }
    if (pMenu->m_dwPage != 10)
    {
        pMenu->m_dwPage = 21;
        return 0;
    }
    dwResult = 0;
    if ((int)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) <
            (int)p->m_by6A - (int)p->m_by19 &&
        p->m_adwC0[2])
    {
        pMenu->m_dwPage = 9;
        const char* pszOK = s_pszTalkOK;
        pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[2], (DWORD_PTR)&pszOK, 1,
                          p->m_adw93[10], 0, 0);
        return 0;
    }
    pMenu->m_dwPage = 20;
    if (p->m_dw111)
    {
        // the binary also keeps each count in a local array nobody reads
        for (int i = 0; i < p->m_by19; ++i)
        {
            int nHave = pPlayer->InquireSameItem(0, p->m_adw42[i], 0, 0, 1);
            pPlayer->DelItem_EXT(0, (BYTE)nHave, p->m_adw1A[i], (DWORD_PTR)&dwResult, 0, 0);
            if ((WORD)dwResult != 1)
            {
                pData->m_bStarted = 1;
                return 0;
            }
        }
    }
    for (int i = 0; i < p->m_by6A; ++i)
    {
        pPlayer->AddItem_EXT(0, (const char*)p->m_adw93[i], (int)p->m_adw6B[i],
                             &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
        {
            pData->m_bStarted = 1;
            return 0;
        }
    }
    pData->m_bStarted = 2;
    pPlayer->SaveQuestNow(p->m_dw04);
    UpdateContents(p, pPlayer, 0, 0, 0);
    return 1;
}

// vf02 (0x91CEB0): done when the items of list 1 are gone and the ones of list 2 there (the
// quest data's m_bStarted 1). nArg 1: not done; a code name: the data saved, not done.
BYTE CMissionDeliverItem::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                       DWORD_PTR dwCode)
{
    sQuestMission3* p = (sQuestMission3*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if ((BYTE)nArg == 1)
        return 1;
    for (int i = 0; i < p->m_by19; ++i)
    {
        if (pPlayer->InquireSameItem(0, p->m_adw42[i], 2, 0, 1))
            return 1;
        if (dwCode)
        {
            pData->m_byRewardKey = pData->m_byRewardKey;    // the binary stores it back
            pPlayer->SaveQuestNow(p->m_dw04);
            return 1;
        }
    }
    for (int i = 0; i < p->m_by6A; ++i)
    {
        if (!pPlayer->InquireSameItem(0, p->m_adw93[i], 2, 0, 1) && pData->m_bStarted == 1)
            return 1;
        if (dwCode)
        {
            pData->m_byRewardKey = pData->m_byRewardKey;
            pPlayer->SaveQuestNow(p->m_dw04);
            return 1;
        }
    }
    return MissionSetDone(p, pPlayer, pData, p->m_dw10C);
}

// vf03 (0x91CFF0; template Q013)
MISSION_UPDATE_CONTENTS_FLAG(CMissionDeliverItem, sQuestMission3, m_dw10C)

// --- CMissionGatherItemFromNpc (kind 4, sQuestMission4) ---
// m_adw19[0] the item count, m_adw19[1 + i] the counts, m_adw45 the items.

// vf02 (0x91D140)
BYTE CMissionGatherItemFromNpc::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer,
                                             int nArg, DWORD_PTR dwCode)
{
    sQuestMission4* p = (sQuestMission4*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    for (int i = 0; i < (int)p->m_adw19[0]; ++i)
    {
        if ((unsigned int)pPlayer->InquireSameItem(0, p->m_adw45[i], 2, 0, 1) < p->m_adw19[1 + i])
            return 1;
        if (dwCode)
        {
            pData->m_byRewardKey = pData->m_byRewardKey;    // the binary stores it back
            pPlayer->SaveQuestNow(p->m_dw04);
            return 1;
        }
    }
    return MissionSetDone(p, pPlayer, pData, p->m_dw6D);
}

// vf03 (0x91D220; template Q013)
MISSION_UPDATE_CONTENTS_FLAG(CMissionGatherItemFromNpc, sQuestMission4, m_dw6D)

// --- CMissionDifferentQuestClear (kind 9, sQuestMission9) ---

// vf02 (0x91D370): the other quest cleared m_dw15 times (no flag).
BYTE CMissionDifferentQuestClear::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer,
                                               int nArg, DWORD_PTR dwCode)
{
    sQuestMission9* p = (sQuestMission9*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    DWORD dwQuestID = p->GetServer()->GetQuestIDByCodeName(p->m_pszQuestCodeName);
    if ((int)p->m_dw15 > (int)pPlayer->GetQuestAchievementCount(dwQuestID))
        return 1;
    return MissionSetDone(p, pPlayer, pData, TRUE);
}

// vf03 (0x91D400): sent whenever there is quest data.
INT_PTR CMissionDifferentQuestClear::UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer,
                                                int nArg, DWORD_PTR dwCodeName, INT_PTR nZero)
{
    INT_PTR nResult = pPlayer->GetQuestData(pMission->m_dw04);
    if (!nResult)
        return nResult;
    return SendMissionContents(this, pMission, pPlayer, nArg, dwCodeName, 0);
}

// --- CMissionChangeItem (kind 10, sQuestMission10) ---

// vf02 (0x91D540): m_dw19 items of m_dwItemCodeName.
BYTE CMissionChangeItem::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                      DWORD_PTR dwCode)
{
    sQuestMission10* p = (sQuestMission10*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if (pPlayer->InquireSameItem(0, p->m_dwItemCodeName, 2, (DWORD)-1, 0) < (int)p->m_dw19)
        return 1;
    return MissionSetDone(p, pPlayer, pData, p->m_dw21);
}

// vf03 (0x91D5E0): with a code name (the fifth argument) only for the mission's item (eax:
// the comparison's result otherwise).
INT_PTR CMissionChangeItem::UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                       DWORD_PTR dwCodeName, INT_PTR nZero)
{
    sQuestMission10* p = (sQuestMission10*)pMission;
    INT_PTR nResult = pPlayer->GetQuestData(p->m_dw04);
    if (!nResult)
        return nResult;
    nResult = nZero;
    if (nZero)
    {
        nResult = p->GetServer()->CompareText((const char*)nZero,
                                              (const char*)p->m_dwItemCodeName);
        if (nResult)
            return nResult;
    }
    if (!p->m_dw21)
        return nResult;
    int nCount = pPlayer->InquireSameItem(0, p->m_dwItemCodeName, 2, (DWORD)-1, 0);
    return SendMissionContents(this, p, pPlayer, nArg, dwCodeName, nCount);
}

// --- CMissionDialog (kind 6, sQuestMission6) ---
// m_adw1E: [0] the first text, [1] the not-ready text, [p] / [1 + p] the pages, [9 + p] / [10]
// their answers; m_dw19 the NPC's handler; m_adw6F[3] (+0x7B) the NPC list m_adw6F[4 ..] is
// used (else the NPC m_dw15).

// vf05 (0x91D770, event 1: pObj the NPC, pOther the player). 1 when the talk ended with the
// mission done (status 2, the mission's bit of m_byMissionMask cleared).
int CMissionDialog::OnEvent01(MISSION_EVENT_ARGS)
{
    sQuestMission6* p = (sQuestMission6*)pMission;
    IGObj* pPlayer = pOther;
    if (pPlayer->GetQuestStatus(p->m_dw04) == 4)
        return 0;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
        return 0;
    if (p->m_adw6F[3])
    {
        BOOL bFound = FALSE;
        for (int i = 0; i < 10; ++i)
        {
            DWORD_PTR dwNPC = p->m_adw6F[4 + i];
            if (dwNPC && !p->GetServer()->CompareText(pObj->GetCodeName(),
                                                      (const char*)dwNPC))
            {
                bFound = TRUE;
            }
        }
        if (!bFound)
            return 0;
    }
    else if (p->GetServer()->CompareText(pObj->GetCodeName(), (const char*)p->m_dw15))
    {
        return 0;
    }
    sQuestMenuContext* pMenu = MenuContext(pPlayer);
    BYTE byBit = (BYTE)(1 << p->m_by08);
    if (nKind == 0)
    {
        if (byBit & pData->m_byMissionMask)
        {
            pMenu->m_dwPage = 10;
            if (!p->m_by1D)
            {
                pPlayer->ShowRewardWindow(p->m_dw04, 4, p->m_adw1E[0], p->m_dw19);
                return 0;
            }
            pMenu->m_dwPage = 40;
            pMenu->m_by00 = 1;
            pPlayer->ShowMenu(0, 4, p->m_adw1E[0], (DWORD_PTR)&p->m_adw1E[10], 1, p->m_dw19,
                              0, 0);
            return 0;
        }
        pMenu->m_dwPage = 9;
        const char* pszOK = s_pszTalkOK;
        pPlayer->ShowMenu(p->m_dw04, 4, p->m_adw1E[1], (DWORD_PTR)&pszOK, 1, p->m_dw19, 0,
                          0);
        return 0;
    }
    if (nKind != 2)
        return 0;
    if (pMenu->m_dwPage == 40)
    {
        BYTE byPage = pMenu->m_by00;
        if (byPage == p->m_by1D)
        {
            pMenu->m_dwPage = 10;
            const char* pszOK = s_pszTalkOK;
            if (p->m_by6A == 1)
            {
                pPlayer->ShowRewardWindow(p->m_dw04, 4, p->m_adw1E[1 + byPage], p->m_dw19);
                return 0;
            }
            pPlayer->ShowMenu(0, 4, p->m_adw1E[1 + byPage], (DWORD_PTR)&pszOK, 1, p->m_dw19,
                              0, 0);
            return 0;
        }
        if (byPage >= p->m_by1D)
        {
            BSAssertFail();
            return 0;
        }
        ++byPage;
        pMenu->m_by00 = byPage;
        pMenu->m_dwPage = 40;
        pPlayer->ShowMenu(0, 4, p->m_adw1E[byPage], (DWORD_PTR)&p->m_adw1E[9 + byPage], 1,
                          p->m_dw19, 0, 0);
        return 0;
    }
    if (pMenu->m_dwPage != 10)
    {
        pMenu->m_dwPage = 21;
        return 0;
    }
    pMenu->m_dwPage = 20;
    if (p->m_dw6B)
    {
        pData->m_bStarted = 2;
        pData->m_byMissionMask &= (BYTE)~(1 << p->m_by08);
        pPlayer->SaveQuestNow(p->m_dw04);
        UpdateContents(p, pPlayer, 0, 0, 0);
    }
    return 1;
}

// vf02 (0x91DA60): not done while the mission's bit of m_byMissionMask is set (the talk not
// held yet) or for nArg 1.
BYTE CMissionDialog::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                  DWORD_PTR dwCode)
{
    sQuestMission6* p = (sQuestMission6*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if ((BYTE)nArg == 1)
        return 1;
    if ((BYTE)(1 << p->m_by08) & pData->m_byMissionMask)
        return 1;
    return MissionSetDone(p, pPlayer, pData, p->m_dw6B);
}

// vf03 (0x91DAF0; template Q013)
MISSION_UPDATE_CONTENTS_FLAG(CMissionDialog, sQuestMission6, m_dw6B)

// --- CMissionCatchMonster (kind 8, sQuestMission8) ---

// vf02 (0x91DC40): the catch step in the quest data's m_w0A (5: caught, 10: delivered).
BYTE CMissionCatchMonster::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                        DWORD_PTR dwCode)
{
    sQuestMission8* p = (sQuestMission8*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    WORD wStep = pData->m_w0A;
    BYTE byBit = (BYTE)(1 << p->m_by08);
    if (wStep == 5)
    {
        // BUG(GS-3694): the masked bit is compared with 1: only the mission of index 0 gets its
        // done bit cleared again at step 5.
        if ((BYTE)(pData->m_byRewardKey & byBit) == 1)
        {
            pData->m_byRewardKey &= (BYTE)~byBit;
            pPlayer->SaveQuestNow(p->m_dw04);
            return 1;
        }
        wStep = pData->m_w0A;
    }
    if (wStep == 10)
    {
        if (!(pData->m_byRewardKey & byBit))
        {
            pData->m_byRewardKey |= byBit;
            pPlayer->SaveQuestNow(p->m_dw04);
            return 2;
        }
        return pData->m_w0A != 10;
    }
    return 1;
}

// vf03 (0x91DD10; template Q013)
MISSION_UPDATE_CONTENTS_FLAG(CMissionCatchMonster, sQuestMission8, m_dw71)

// --- CMissionTimeCheck (kind 11, sQuestMission11) ---

// vf02 (0x91DE60): done when the quest data's byte +2 is 100.
BYTE CMissionTimeCheck::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                                     DWORD_PTR dwCode)
{
    sQuestMission11* p = (sQuestMission11*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    if (pData->m_byMissionMask != 100)
        return 1;
    return MissionSetDone(p, pPlayer, pData, p->m_dw21);
}

// vf03 (0x91DEE0; template Q013)
MISSION_UPDATE_CONTENTS_FLAG(CMissionTimeCheck, sQuestMission11, m_dw21)

// --- CMissionTalismanCollection (kind 13, sQuestMission13) ---

// vf02 (0x91E050): the theme of the collection book accomplished.
BYTE CMissionTalismanCollection::CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer,
                                              int nArg, DWORD_PTR dwCode)
{
    sQuestMission13* p = (sQuestMission13*)pMission;
    sBasicQuestData* pData = QuestData(pPlayer, p->m_dw04);
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    BYTE byBit = (BYTE)(1 << p->m_by08);
    if (pPlayer->IsAccomplishedCollectionBook_Theme2((DWORD_PTR)p->m_pszThemeCodeName) &&
        !(pData->m_byRewardKey & byBit) && p->m_dw1D)
    {
        pData->m_byRewardKey |= byBit;
        pPlayer->SaveQuestNow(p->m_dw04);
        return 2;
    }
    BYTE byKey = pData->m_byRewardKey;
    // BUG(GS-3695): bit 0 is tested, not the mission's bit: a talisman mission of another
    // index is "done before" only through mission 0.
    if (byKey & 1)
        return 0;
    pData->m_byRewardKey = byKey;                           // the binary stores it back
    pPlayer->SaveQuestNow(p->m_dw04);
    return 1;
}

// vf03 (0x91E110; template Q013)
MISSION_UPDATE_CONTENTS_FLAG(CMissionTalismanCollection, sQuestMission13, m_dw1D)

// 0x91E030 (slot 22, event 61; the body of CMissionGatherItemFromMonster::OnEvent09).
int CMissionTalismanCollection::OnEvent61(MISSION_EVENT_ARGS)
{
    UpdateContents(pMission, pObj, 0, 0, 0);
    return 1;
}
