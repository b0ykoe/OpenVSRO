#include "SR_GameServer/Quest/QEV_CH_EVENT_KISAENG_070919.h"
#include "SR_GameServer/Quest/QEV_PANDORA_BOX_100LV.h"
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009_Event.h"
#include "SR_GameServer/Quest/QEV_CH_EVENT_KISAENG_081201.h"
#include "SR_GameServer/Quest/BasicQuest.h"

#include <map>
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"
#include "SR_GameServer/Quest/QEV_ALL_BASIC_0.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

#include <algorithm>
#include <set>
#include <string.h>

#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData
#include <stdlib.h>
#include "BSLib/BSDebug.h"
#include "ServerCommon/ShardInfo.h"             // sShardInfo::bServerEventSystem
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/ServerEvent_Middleman.h"  // NotifyDetecting / NotifyDetectingCount
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem, sQuestMenuContext
#include <strsafe.h>
#include "SR_GameServer/EDA_ShowMsg.h"            // EDA_SpawnGObj
#include "SR_GameServer/EventArg.h"               // CGameWorldMgr::SpawnMonster
#include "SR_GameServer/GEventDaemon.h"           // CEventDaemonMgr::GenerateEventDaemon
#include "SR_GameServer/GObjMob.h"                // GetSingleton_CEventDaemonMgr
#include "SR_GameServer/GObjPCProvidedB.h"        // GS_DATETIME::GetCurrent
#include "SR_GameServer/Object/GObjPC_MsgHandler_SpecialCommand.h"  // ED_Job
#include "SR_ShardManager/PackedDateTime.h"       // PackedDateTime_GetLocal (game server copy 0x4F9320)

// sub_871BF0
sQuestRewardItem::sQuestRewardItem()
{
    m_dwItemObjID = 0;
    m_dw04 = 0;
    m_dw08 = 0;
    m_strRentCodeName.clear();
}

// sub_871C60
sQuestRewardGroupItem::sQuestRewardGroupItem()
{
    m_str00.clear();
    m_strRentCodeName.clear();
    m_dw1C = 0;
    m_dw20 = 0;
    m_dwItemObjID = 0;
}

// sub_872040
sQuestMission3::sQuestMission3()
{
    m_by19 = 0;
    m_by6A = 0;
    for (int i = 0; i < 10; ++i)
    {
        m_adw1A[i] = 0;
        m_adw6B[i] = 0;
    }
    m_dw10C = 1;
    m_byBF = 0;
    m_by110 = 0;
    m_dw111 = 1;
    m_dw115 = 0;
    m_dw119 = 0;
    m_dw11D = 0;
}

// sub_8720D0
sQuestMission4::sQuestMission4()
{
    for (int i = 0; i < 11; ++i)
        m_adw19[i] = 0;
    m_dw6D = 0;
}

// sub_872110
sQuestMission6::sQuestMission6()
{
    m_by1D = 0;
    m_by6A = 0;
    m_dw6B = 1;
    for (int i = 0; i < 14; ++i)
        m_adw6F[i] = 0;
}

// sub_872170
sQuestMission8::sQuestMission8()
{
    m_dw71 = 1;
    m_dw75 = 1;
    m_by79 = 0;
    m_dw7A = 0;
}

// sub_878050 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QEV_ALL_BASIC_0", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQEV_ALL_BASIC_0, g_QEV_ALL_BASIC_0, "QEV_ALL_BASIC_0")

// CQEV_ALL_BASIC_0::vf23 (0x878600; template Q002): slot 23 (OnEvent05).
QEV_ALL_BASIC_ONEVENT05(CQEV_ALL_BASIC_0, "SN_TALK_QEV_ALL_BASIC_0_03")

// CQEV_ALL_BASIC_0::vf31 (0x878470, C134; event 11, the player in the fourth argument; checked
// in the asm). At the quest's first NPC (strcmp, case-sensitive) the talk menu item is disabled.
// Elsewhere sub_87BE20's status test (a dropped quest that may not start again goes back to 4,
// saved) gives the flag, then the quest data (when there is one) gets the reward key and the
// mission mask 1 and is saved, and the menu item is set. eax: EnableTalkMenuItem's result (the
// binary returns void).
int CQEV_ALL_BASIC_0::OnEvent11(IGObj* pObj, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    if (!m_bReady)
        return 0;
    IGObj* pPlayer = pOther;
    if (!strcmp(pObj->GetCodeName(), m_pNPCList->m_apszNPC[0]))
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                           0);
    DWORD bEnable = 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 4)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            bEnable = 1;
        }
        else if (pPlayer->GetQuestStatus(m_dwID) == 6 && !m_bRetryAfterDrop)
        {
            pPlayer->GetQuestData(m_dwID);
            pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
            pPlayer->SaveQuestNow(m_dwID);
            bEnable = 1;
        }
    }
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (pData)
    {
        pData->m_byRewardKey = 1;
        pData->m_byMissionMask = 1;
        pPlayer->SaveQuestNow(m_dwID);
    }
    return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                       bEnable);
}

// sub_8764C0 (the dynamic initializer; template Q010): CNormalEvent::ctor with "QEV_CH_EVENT_KISAENG_081201", then
// the vftable of the class.
QUEST_SCRIPT_OBJECT(CQEV_CH_EVENT_KISAENG_081201, g_QEV_CH_EVENT_KISAENG_081201, "QEV_CH_EVENT_KISAENG_081201")

// sub_876D80 (the dynamic initializer; template Q010): CNormalEvent::ctor with "QEV_WINTER_EVENT_2009", then
// the vftable of the class.
QUEST_SCRIPT_OBJECT(CQEV_WINTER_EVENT_2009, g_QEV_WINTER_EVENT_2009, "QEV_WINTER_EVENT_2009")

// sub_875EC0 (the dynamic initializer; template Q010): CNormalEvent::ctor with "QEV_CH_EVENT_KISAENG_070919", then
// the vftable of the class.
QUEST_SCRIPT_OBJECT(CQEV_CH_EVENT_KISAENG_070919, g_QEV_CH_EVENT_KISAENG_070919, "QEV_CH_EVENT_KISAENG_070919")

// CQEV_ALL_BASIC_0::vf55 (0x8780C0; template Q014): SetupConfig.
QEV_ALL_BASIC_SETUP(CQEV_ALL_BASIC_0, "QEV_ALL_BASIC_0", 1)

// ---------------------------------------------------------------------------------------------
// C126: CGetHaveQuestID (0x8723C0 .. 0x872AE0).

// BasicQuest.cpp: 0xD26274 / 0xD267F4 / 0xD26D74.
extern RefObjQuestIDMap g_mapRefObjItemQuestIDs;
extern std::set<DWORD> g_setQuestID7F4;
extern std::set<DWORD> g_setQuestIDD74;

namespace
{
// The ID list of the reference object of the code name in the map (the string copy, the hash
// lookup CReferenceData::FindObjByCodeName asserted on a NULL reference data, then find);
// NULL without the object or its entry.
std::vector<DWORD>* FindRefObjIDs(RefObjQuestIDMap& map, const char* pszCodeName)
{
    std::string strCodeName;
    strCodeName.assign(pszCodeName, strlen(pszCodeName));
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pRefObj = g_pGameReferenceData->FindObjByCodeName(strCodeName);
    if (!pRefObj)
        return NULL;
    RefObjQuestIDMap::iterator it = map.find((DWORD)((const RefObjCommon*)pRefObj)->ID);
    if (it == map.end())
        return NULL;
    return it->second;
}

BOOL HasID(RefObjQuestIDMap& map, const char* pszCodeName, DWORD dwID)
{
    std::vector<DWORD>* pIDs = FindRefObjIDs(map, pszCodeName);
    if (!pIDs)
        return FALSE;
    return std::find(pIDs->begin(), pIDs->end(), dwID) != pIDs->end();
}
}  // namespace

// 0xC6769C
CGetHaveQuestID g_GetHaveQuestID;

// vf00
BOOL CGetHaveQuestID::HasEventID(DWORD dwEventID, IGObj* pObj)
{
    return HasID(g_mapRefObjEventIDs, pObj->GetCodeName(), dwEventID);
}

// vf01
int CGetHaveQuestID::GetEventIDs(IGObj* pObj, std::vector<DWORD>* pOut)
{
    std::vector<DWORD>* pIDs = FindRefObjIDs(g_mapRefObjEventIDs, pObj->GetCodeName());
    if (!pIDs)
        return 0;
    for (std::vector<DWORD>::iterator it = pIDs->begin(); it != pIDs->end(); ++it)
        pOut->push_back(*it);
    return 1;
}

// vf02
BOOL CGetHaveQuestID::HasQuestID(DWORD dwQuestID, IGObj* pObj)
{
    return HasID(g_mapRefObjQuestIDs, pObj->GetCodeName(), dwQuestID);
}

// vf03
BOOL CGetHaveQuestID::HasItemQuestID(DWORD dwQuestID, int nEvent, DWORD_PTR dwSource)
{
    const char* pszCodeName = nEvent == 21 ? (const char*)dwSource
                                           : ((IGObj*)dwSource)->GetCodeName();
    return HasID(g_mapRefObjItemQuestIDs, pszCodeName, dwQuestID);
}

// vf04
BOOL CGetHaveQuestID::GetKillPlayerQuestIDs(std::vector<DWORD>* pOut)
{
    for (std::set<DWORD>::iterator it = g_setQuestID7F4.begin(); it != g_setQuestID7F4.end(); ++it)
        pOut->push_back(*it);
    return !pOut->empty();
}

// vf05: find (IDA STL_tree_LowerBound_10, compared with end).
BOOL CGetHaveQuestID::IsReputationQuest(DWORD dwQuestID)
{
    return g_setQuestIDD74.find(dwQuestID) != g_setQuestIDD74.end();
}

// ---------------------------------------------------------------------------------------------
// C133 porter: CQEV_CH_EVENT_KISAENG_070919's slots (0x875F30 .. 0x876450).

// vf21 (0x875F30). The stores in the binary's order (the ratios in percent).
int CQEV_CH_EVENT_KISAENG_070919::SetupConfig()
{
    m_afRatio[0] = 0.3f;
    m_nPayItemCount = 16;
    m_nRatioCount = 16;
    m_afRatio[1] = 0.7f;
    m_dwID = 10077;
    m_dwTalkMenuItem = (DWORD_PTR)"SN_QEV_CH_EVENT_KISAENG_070919";
    m_afRatio[2] = 5.0f;
    m_apszPayItem[0] = "ITEM_ETC_ARCHEMY_MAGICSTONE_LUCK_09";
    m_apszPayItem[1] = "ITEM_ETC_ARCHEMY_MAGICSTONE_LUCK_08";
    m_afRatio[3] = 1.0f;
    m_apszPayItem[2] = "ITEM_ETC_ARCHEMY_MAGICSTONE_LUCK_07";
    m_apszPayItem[3] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_WEAPON_B";
    m_apszPayItem[4] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_SHIELD_B";
    m_afRatio[4] = 5.0f;
    m_apszPayItem[5] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ARMOR_B";
    m_apszPayItem[6] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ACCESSARY_B";
    m_afRatio[5] = 3.0f;
    m_apszPayItem[7] = "ITEM_ETC_E051123_EVATION_SCROLL";
    m_apszPayItem[8] = "ITEM_ETC_E051123_HIT_SCROLL";
    m_afRatio[6] = 5.0f;
    m_apszPayItem[9] = "ITEM_ETC_E051123_SPEED_UP_SCROLL";
    m_apszPayItem[10] = "ITEM_ETC_E051123_AGILITY_SCROLL";
    m_afRatio[7] = 7.0f;
    m_apszPayItem[11] = "ITEM_ETC_E051123_HP500_SCROLL";
    m_afRatio[8] = 7.0f;
    m_apszPayItem[12] = "ITEM_ETC_E051123_MP500_SCROLL";
    m_afRatio[9] = 7.0f;
    m_apszPayItem[13] = "ITEM_ETC_HP_SPOTION_01";
    m_afRatio[10] = 7.0f;
    m_apszPayItem[14] = "ITEM_ETC_MP_SPOTION_01";
    m_apszPayItem[15] = "ITEM_ETC_ALL_SPOTION_01";
    m_afRatio[11] = 10.0f;
    m_apszNPCCodeName[0] = "NPC_CH_EVENT_KISAENG1";
    m_afRatio[12] = 10.0f;
    m_apszDropItem[0] = "ITEM_ETC_E070919_TROPHY";
    m_adw878[0] = (DWORD_PTR)"SN_TALK_QEV_CH_EVENT_KISAENG_070910_B";
    m_afRatio[13] = 13.0f;
    m_adw878[1] = (DWORD_PTR)"SN_TALK_COMMON_EXIT";
    m_afRatio[14] = 13.0f;
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_EVENT_KISAENG1_QS";
    m_psz864 = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_A";
    m_afRatio[15] = 6.0f;
    m_psz854 = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_E";
    m_psz858 = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_D";
    m_afDropRatio[0] = 0.0f;
    m_psz85C = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_C";
    return 1;
}

// vf30 (0x8760F0; the NPC, event, kind, player). Kind 0 (page 0, the answer m_adw878[1]): ten
// trophies and a free slot: slot 25 gives the pay item (the done text _C; another result than 1
// asserts and closes the menu); no free slot: the inventory-full text _D; fewer trophies: _E.
// Kind 2 closes the menu. eax: the call's, else nKind - 2.
INT_PTR CQEV_CH_EVENT_KISAENG_070919::OnEvent30(IGObj* pObj, int /*nEvent*/, int nKind,
                                                IGObj* pPlayer)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(pPlayer);
    int nIndex = FindNPCIndex((DWORD_PTR)pObj);
    if (nKind != 0)
    {
        if (nKind == 2)
        {
            pPlayer->TerminateMenu();
            return 0;   // eax: TerminateMenu's (void)
        }
        return nKind - 2;
    }
    DWORD_PTR dwHandler = m_aadwNPCHandler[nIndex][0];
    DWORD dwResult = 0;
    const char* pszText;
    if ((unsigned int)QuestScript::InquireItem(pPlayer, m_apszDropItem[0], 2, (DWORD)-1) < 10)
    {
        pszText = m_psz854;
    }
    else if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
    {
        pszText = m_psz858;
    }
    else if (GiveEventItems(pPlayer) == 1)
    {
        pszText = m_psz85C;
    }
    else
    {
        BSAssertFail();
        pPlayer->TerminateMenu();
        return 0;   // eax: TerminateMenu's (void)
    }
    pContext->m_dwPage = 0;
    return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)pszText, (DWORD_PTR)&m_adw878[1], 1,
                             dwHandler, 0, 0);
}

// vf25 (0x876240; from the asm, Hex-Rays lost the arguments). More than one free slot needs ten
// trophies (0; with one free slot or none the count is not asked). A pay item by a draw of
// 0 .. 100 against the summed ratios (the first sum not below the draw; index 0 when none is):
// one, ten of the items 13 .. 15 (AddItem_EXT; another result than 1 asserts: 0). Then ten
// trophies are deleted, stack by stack (a failed deletion asserts and is logged: 0). 1.
int CQEV_CH_EVENT_KISAENG_070919::GiveEventItems(IGObj* pObj)
{
    DWORD dwResult = 0;
    if (pObj->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) > 1 &&
        (unsigned int)QuestScript::InquireItem(pObj, m_apszDropItem[0], 2, (DWORD)-1) < 10)
        return 0;
    float fDraw = (float)(rand() / 32767.0);
    float fRoll = (float)(fDraw * 100.0 + 0.0);
    float fSum = 0.0f;
    unsigned int nIndex = 0;
    int nCount = 1;
    for (unsigned int i = 0; (int)i < m_nRatioCount; ++i)
    {
        fSum = (float)(fSum + m_afRatio[i]);
        if (fSum >= fRoll)
        {
            nIndex = i;
            if (i >= 13 && i <= 15)
                nCount = 10;
            break;
        }
    }
    pObj->AddItem_EXT(0, m_apszPayItem[nIndex], nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        return 0;
    }
    unsigned int nLeft = 10;
    do
    {
        // The slot is a BYTE written into the argument slot of pObj; DelItem_EXT gets that DWORD
        // (its high bytes are the float bits the draw left there; the slot is the low byte).
        BYTE bySlot = (BYTE)QuestScript::InquireItem(pObj, m_apszDropItem[0], 0, 0);
        unsigned int nStack = (unsigned int)QuestScript::InquireItem(pObj, m_apszDropItem[0], 1, 0);
        if (nStack > nLeft)
        {
            pObj->DelItem_EXT(0, bySlot, nLeft, (DWORD_PTR)&dwResult, 0, 0);
            nLeft = 0;
        }
        else
        {
            pObj->DelItem_EXT(0, bySlot, (DWORD)-1, (DWORD_PTR)&dwResult, 0, 0);
            nLeft -= nStack;
        }
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x1000000, " don`t have EventItem! CharName[%s] QuestID[%d] code[%d]",
                                    pObj->GetCharName(), m_dwID, (WORD)dwResult);
            return 0;
        }
    }
    while (nLeft);
    return 1;
}

// sub_877A00 (slot 36, folded; mov / jmp): the event 1 to slot 30.
INT_PTR CQEV_CH_EVENT_KISAENG_070919::OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return OnEvent30(pObj, nEvent, nKind, pPlayer);
}

// ---------------------------------------------------------------------------------------------
// C134: CQEV_CH_EVENT_KISAENG_081201's slots (0x876530 .. 0x876CA0).

namespace
{
// The pay items of QEV_CH_EVENT_KISAENG_081201, their counts and ratios (percent; the binary
// stores them one by one).
const int KISAENG081201_PAY_ITEM_COUNT = 15;
const char* const s_apszKisaeng081201Item[KISAENG081201_PAY_ITEM_COUNT] =
{
    "ITEM_ETC_ARCHEMY_MAGICSTONE_LUCK_09", "ITEM_ETC_ARCHEMY_MAGICSTONE_LUCK_08",
    "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_WEAPON_B", "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_SHIELD_B",
    "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ARMOR_B", "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ACCESSARY_B",
    "ITEM_ETC_E051123_EVATION_SCROLL", "ITEM_ETC_E051123_HIT_SCROLL",
    "ITEM_ETC_E051123_SPEED_UP_SCROLL", "ITEM_ETC_E051123_AGILITY_SCROLL",
    "ITEM_ETC_E051123_HP500_SCROLL", "ITEM_ETC_E051123_MP500_SCROLL", "ITEM_ETC_HP_SPOTION_01",
    "ITEM_ETC_MP_SPOTION_01", "ITEM_ETC_ALL_SPOTION_01"
};
const int s_anKisaeng081201Count[KISAENG081201_PAY_ITEM_COUNT] =
{
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 10, 10, 10
};
const float s_afKisaeng081201Ratio[KISAENG081201_PAY_ITEM_COUNT] =
{
    1.0f, 5.0f, 1.0f, 5.0f, 3.0f, 5.0f, 7.0f, 7.0f, 7.0f, 7.0f, 10.0f, 10.0f, 13.0f, 13.0f, 6.0f
};
}  // namespace

// vf21 (0x876530). As CQEV_WINTER_EVENT_2009::SetupConfig: the pay item counts resized to 15
// (-1), then per item an index at or above m_nPayItemCount asserts, the code name, the count
// (vector::at), the ratio. Then the drop item, the NPC and the texts (the 070919 ones).
int CQEV_CH_EVENT_KISAENG_081201::SetupConfig()
{
    m_dwID = 10145;
    m_dwTalkMenuItem = (DWORD_PTR)"SN_QEV_CH_EVENT_KISAENG_081201";
    m_nRatioCount = KISAENG081201_PAY_ITEM_COUNT;
    m_nPayItemCount = KISAENG081201_PAY_ITEM_COUNT;
    m_vecPayItemCount.resize(KISAENG081201_PAY_ITEM_COUNT, -1);
    for (int i = 0; i < KISAENG081201_PAY_ITEM_COUNT; ++i)
    {
        if (m_nPayItemCount <= i)
            BSAssertFail();
        m_apszPayItem[i] = s_apszKisaeng081201Item[i];
        m_vecPayItemCount.at(i) = s_anKisaeng081201Count[i];
        m_afRatio[i] = s_afKisaeng081201Ratio[i];
    }
    m_nDropItemCount2 = 1;
    m_afDropRatio[0] = 0.0f;
    m_apszDropItem[0] = "ITEM_ETC_E080723_ICETROPHY";
    m_apszNPCCodeName[0] = "NPC_CH_EVENT_KISAENG1";
    m_adw878[0] = (DWORD_PTR)"SN_TALK_QEV_CH_EVENT_KISAENG_070919_B";
    m_adw878[1] = (DWORD_PTR)"SN_TALK_COMMON_EXIT";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_EVENT_KISAENG1_QS";
    m_psz864 = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_A";
    m_psz854 = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_E";
    m_psz858 = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_D";
    m_psz85C = "SN_TALK_QEV_CH_EVENT_KISAENG_070919_C";
    return 1;
}

// vf30 (0x8769A0; the NPC, event, kind, player). Kind 0 (page 0, the answer m_adw878[1]): fewer
// than ten trophies _E; a full inventory (the FindEmptySlotNum DWORD 0x1807) _D; slot 25 gave:
// _C; else no menu (slot 25's result). Kind 2 closes the menu. eax: the call's, else nKind - 2.
INT_PTR CQEV_CH_EVENT_KISAENG_081201::OnEvent30(IGObj* pObj, int /*nEvent*/, int nKind,
                                                IGObj* pPlayer)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(pPlayer);
    int nIndex = FindNPCIndex((DWORD_PTR)pObj);
    if (nKind != 0)
    {
        if (nKind == 2)
        {
            pPlayer->TerminateMenu();
            return 0;   // eax: TerminateMenu's (void)
        }
        return nKind - 2;
    }
    DWORD_PTR dwHandler = m_aadwNPCHandler[nIndex][0];
    const char* pszText;
    if ((unsigned int)QuestScript::InquireItem(pPlayer, m_apszDropItem[0], 2, (DWORD)-1) < 10)
    {
        pszText = m_psz854;
    }
    else
    {
        // The FindEmptySlotNum DWORD is the argument slot of pPlayer in the binary (zeroed first).
        DWORD dwResult = 0;
        pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult);
        if ((WORD)dwResult == 0x1807)
        {
            pszText = m_psz858;
        }
        else
        {
            int nGiven = GiveEventItems(pPlayer);
            if (nGiven != 1)
                return nGiven;
            pszText = m_psz85C;
        }
    }
    pContext->m_dwPage = 0;
    return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)pszText, (DWORD_PTR)&m_adw878[1], 1,
                             dwHandler, 0, 0);
}

// vf25 (0x876AE0; checked in the asm). No player: an assert, 0. Fewer than ten trophies or a
// full inventory (the FindEmptySlotNum DWORD 0x1807): 0. The draw of 0 .. 100 against the summed
// ratios of the m_nPayItemCount items (the first sum not below the draw; index 0 when none is)
// comes first; then ten trophies are deleted stack by stack (a failed deletion asserts and is
// logged: 0), then the drawn item with its count (vector::at; another result than 1 asserts:
// 0). 1.
int CQEV_CH_EVENT_KISAENG_081201::GiveEventItems(IGObj* pObj)
{
    if (!pObj)
    {
        BSAssertFail();
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pObj, m_apszDropItem[0], 2, (DWORD)-1) < 10)
        return 0;
    // One DWORD (the argument slot of pObj in the binary) takes every call's result.
    DWORD dwResult = 0;
    pObj->FindEmptySlotNum(0, (DWORD_PTR)&dwResult);
    if ((WORD)dwResult == 0x1807)
        return 0;
    unsigned int nIndex = 0;
    float fDraw = (float)(rand() / 32767.0);
    float fRoll = (float)(fDraw * 100.0 + 0.0);
    float fSum = 0.0f;
    for (int i = 0; i < m_nPayItemCount; ++i)
    {
        fSum = (float)(fSum + m_afRatio[i]);
        if (fSum >= fRoll)
        {
            nIndex = (unsigned int)i;
            break;
        }
    }
    unsigned int nLeft = 10;
    do
    {
        // The slot is a BYTE written into a stack DWORD; DelItem_EXT gets that DWORD (its high
        // bytes are stack leftovers in the binary; the slot is the low byte).
        BYTE bySlot = (BYTE)QuestScript::InquireItem(pObj, m_apszDropItem[0], 0, 0);
        unsigned int nStack = (unsigned int)QuestScript::InquireItem(pObj, m_apszDropItem[0], 1, 0);
        if (nStack > nLeft)
        {
            pObj->DelItem_EXT(0, bySlot, nLeft, (DWORD_PTR)&dwResult, 0, 0);
            nLeft = 0;
        }
        else
        {
            pObj->DelItem_EXT(0, bySlot, (DWORD)-1, (DWORD_PTR)&dwResult, 0, 0);
            nLeft -= nStack;
        }
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x1000000, " don`t have EventItem! CharName[%s] QuestID[%d] code[%d]",
                                    pObj->GetCharName(), m_dwID, (WORD)dwResult);
            return 0;
        }
    }
    while (nLeft);
    int nCount = m_vecPayItemCount.at(nIndex);
    pObj->AddItem_EXT(0, m_apszPayItem[nIndex], nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
        return 1;
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// C133 porter: CQEV_WINTER_EVENT_2009's slots (0x876DF0 .. 0x877FE0).

namespace
{
// The pay items of QEV_WINTER_EVENT_2009 and their ratios (percent; the binary stores them one
// by one, each with its count 1).
const int WINTER2009_PAY_ITEM_COUNT = 35;

const char* const s_apszWinter2009Item[WINTER2009_PAY_ITEM_COUNT] =
{
    "ITEM_EVENT_AVATAR_M_NEWHALLOWEEN", "ITEM_EVENT_AVATAR_M_NEWHALLOWEEN_ATTACH",
    "ITEM_EVENT_AVATAR_M_NEWHALLOWEEN_HAT", "ITEM_EVENT_AVATAR_W_NEWHALLOWEEN",
    "ITEM_EVENT_AVATAR_W_NEWHALLOWEEN_ATTACH", "ITEM_EVENT_AVATAR_W_NEWHALLOWEEN_HAT",
    "ITEM_EU_AXE_11_A", "ITEM_EU_CROSSBOW_11_A", "ITEM_EU_DAGGER_11_A", "ITEM_EU_DARKSTAFF_11_A",
    "ITEM_EU_HARP_11_A", "ITEM_EU_STAFF_11_A", "ITEM_EU_SWORD_11_A", "ITEM_EU_TSTAFF_11_A",
    "ITEM_EU_TSWORD_11_A", "ITEM_CH_BLADE_11_A", "ITEM_CH_BOW_11_A", "ITEM_CH_SPEAR_11_A",
    "ITEM_CH_SWORD_11_A", "ITEM_CH_TBLADE_11_A", "ITEM_EVENT_BALLOON_A_EDENP_DMG_ABS",
    "ITEM_EVENT_BALLOON_A_EDENP_DMG_UP", "ITEM_EVENT_BALLOON_B_EDENP_INT",
    "ITEM_EVENT_BALLOON_B_EDENP_STR", "ITEM_EVENT_DAMAGE_ABS_20P_SCROLL",
    "ITEM_EVENT_DAMAGE_INC_20P_SCROLL", "ITEM_EVENT_GLOBAL_CHATTING",
    "ITEM_EVENT_REVERSE_RETURN_SCROLL", "ITEM_EVENT_RETURN_SCROLL_HIGH_SPEED",
    "ITEM_EVENT_REPAIR_HAMMER", "ITEM_EVENT_COS_C_SCARABAEUS_SCROLL",
    "ITEM_EVENT_COS_C_WILDPIG_SCROLL", "ITEM_EVENT_COS_C_OSTRICH_SCROLL",
    "ITEM_EVENT_COS_C_PEGASUS_SCROLL", "ITEM_EVENT_COS_C_RUDOLPH"
};

const float s_afWinter2009Ratio[WINTER2009_PAY_ITEM_COUNT] =
{
    0.05f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f,
    0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f, 0.045f,
    5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 4.095f, 15.0f, 15.0f,
    6.0f, 6.0f, 6.0f, 6.0f, 6.0f
};
}  // namespace

// vf21 (0x876DF0). The pay item counts resized to 35 (-1), then per item: an index at or above
// m_nPayItemCount asserts, the code name, the count 1 (vector::at: out_of_range past the end),
// the ratio. Then the drop items, the NPC, the texts and the snowman.
int CQEV_WINTER_EVENT_2009::SetupConfig()
{
    m_dwID = 20000;
    m_dwTalkMenuItem = (DWORD_PTR)"SN_QEV_SERVER_EVENT_QUEST_A";
    m_nRatioCount = WINTER2009_PAY_ITEM_COUNT;
    m_nPayItemCount = WINTER2009_PAY_ITEM_COUNT;
    m_vecPayItemCount.resize(WINTER2009_PAY_ITEM_COUNT, -1);
    for (int i = 0; i < WINTER2009_PAY_ITEM_COUNT; ++i)
    {
        if (m_nPayItemCount <= i)
            BSAssertFail();
        m_apszPayItem[i] = s_apszWinter2009Item[i];
        m_vecPayItemCount.at(i) = 1;
        m_afRatio[i] = s_afWinter2009Ratio[i];
    }
    m_afDropRatio[0] = 50.0f;
    m_afDropRatio[1] = 0.0f;
    m_nDropItemCount2 = 1;
    m_apszDropItem[0] = "ITEM_ETC_E091216_SNOWFLAKE";
    m_apszDropItem[1] = "ITEM_ETC_E091216_PINE";
    m_apszNPCCodeName[0] = "NPC_CH_EVENT_KISAENG1";
    m_adw878[0] = (DWORD_PTR)"SN_TALK_QEV_SERVER_EVENT_QUEST_B";
    m_adw878[1] = (DWORD_PTR)"SN_TALK_COMMON_EXIT";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_EVENT_KISAENG1_QS";
    m_psz864 = "SN_TALK_QEV_SERVER_EVENT_QUEST_A";
    m_psz854 = "SN_TALK_QEV_SERVER_EVENT_QUEST_E";
    m_psz858 = "SN_TALK_QEV_SERVER_EVENT_QUEST_D";
    m_psz85C = "SN_TALK_QEV_SERVER_EVENT_QUEST_C";
    const BYTE* pRefMob;
    {
        std::string strMob("MOB_EV_WINTER_SNOWMAN");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pRefMob = g_pGameReferenceData->FindObjByCodeName(strMob);
    }
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    m_dwSnowmanRefObjID = (DWORD)((const RefObjCommon*)pRefMob)->ID;     // the object's ID
    m_dwFlakesPerItem = 10;
    m_byServerEventSystem = g_pEventGameServer->GetShardInfo()->bServerEventSystem;
    return 1;
}

// vf30 (0x877A10; the NPC, event, kind, player; checked in the asm). No NPC or no menu context:
// an assert. Kind 0: the offer _A with the answers _B / exit (page 0). Kind 2, page 0 with the
// answer 5: fewer than ten snowflakes or no pine show _E (page 1) and the talk goes on
// (BUG(GS-3853)); a full inventory (the FindEmptySlotNum DWORD 0x1807) _D; else slot 25: _C when
// it gave, else _E (page 1). Page 0 with the answer 6 or page 1 close the menu. eax: the call's,
// else the value tested last (0 here).
INT_PTR CQEV_WINTER_EVENT_2009::OnEvent30(IGObj* pObj, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(pPlayer);
    if (!pObj || !pContext)
    {
        BSAssertFail();
        return 0;
    }
    int nIndex = FindNPCIndex((DWORD_PTR)pObj);
    DWORD_PTR dwHandler = m_aadwNPCHandler[nIndex][0];
    const DWORD_PTR dwAnswer = (DWORD_PTR)&m_adw878[1];
    if (nKind == 0)
    {
        pContext->m_dwPage = 0;
        return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_psz864, (DWORD_PTR)&m_adw878[0],
                                 2, dwHandler, 0, 0);
    }
    if (nKind != 2)
        return 0;
    if (pContext->m_dwPage != 0 || pContext->m_dwResponse != 5)
    {
        if ((pContext->m_dwPage == 0 && pContext->m_dwResponse == 6) || pContext->m_dwPage == 1)
            pPlayer->TerminateMenu();
        return 0;
    }
    // The FindEmptySlotNum DWORD is the argument slot of pPlayer in the binary (zeroed first).
    DWORD dwResult = 0;
    if (m_dwFlakesPerItem >
        (unsigned int)QuestScript::InquireItem(pPlayer, m_apszDropItem[0], 2, (DWORD)-1))
    {
        pContext->m_dwPage = 1;
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_psz854, dwAnswer, 1, dwHandler, 0, 0);
    }
    if (!QuestScript::InquireItem(pPlayer, m_apszDropItem[1], 2, (DWORD)-1))
    {
        pContext->m_dwPage = 1;
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_psz854, dwAnswer, 1, dwHandler, 0, 0);
    }
    pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult);
    if ((WORD)dwResult == 0x1807)
    {
        pContext->m_dwPage = 1;
        return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_psz858, dwAnswer, 1, dwHandler, 0, 0);
    }
    int nGiven = GiveEventItems(pPlayer);
    pContext->m_dwPage = 1;
    const char* pszText = nGiven == 1 ? m_psz85C : m_psz854;
    return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)pszText, dwAnswer, 1, dwHandler, 0, 0);
}

// vf25 (0x877C50; from the asm, Hex-Rays mixed up the slot locals). No player: an assert, 0.
// Fewer snowflakes than m_dwFlakesPerItem: 0. Then while the player has that many: stop at a
// full inventory (the FindEmptySlotNum DWORD 0x1807) or without a pine; one pine deleted, ten
// snowflakes deleted stack by stack (each search starts at the slot found before), one pay item
// by a draw of 0 .. 100 against the summed ratios of the m_nPayItemCount items (no sum reaching
// the draw: the index m_nPayItemCount, vector::at out_of_range) with its count. A failed
// deletion or AddItem_EXT is logged and asserted: 0. 0 when nothing was given; else, with the
// server event system, the middleman is told the count. 1.
int CQEV_WINTER_EVENT_2009::GiveEventItems(IGObj* pObj)
{
    if (!pObj)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwSlot = 0;           // the snowflake slot (the low byte; the rest stays 0)
    int nGiven = 0;
    unsigned int nTotal = (unsigned int)QuestScript::InquireItem(pObj, m_apszDropItem[0], 2, 0);
    if (nTotal < m_dwFlakesPerItem)
        return 0;
    do
    {
        DWORD dwResult = 0;
        pObj->FindEmptySlotNum(0, (DWORD_PTR)&dwResult);
        if ((WORD)dwResult == 0x1807)
            break;
        // The pine slot is a BYTE written into an otherwise unset DWORD (its high bytes are
        // stack leftovers in the binary).
        BYTE byPine = (BYTE)QuestScript::InquireItem(pObj, m_apszDropItem[1], 0, (DWORD)-1);
        if (byPine == 0xFF)
            break;
        pObj->DelItem_EXT(0, byPine, 1, (DWORD_PTR)&dwResult, 0, 0);
        if ((WORD)dwResult != 1)
        {
            g_pEventGameServer->Log(0x2000001, "Failed to del item. CharName[%s] QuestID[%d] ErrorCode[%d]",
                                    pObj->GetCharName(), m_dwID, (WORD)dwResult);
            BSAssertFail();
            return 0;
        }
        unsigned int nLeft = 10;
        do
        {
            BYTE bySlot = (BYTE)QuestScript::InquireItem(pObj, m_apszDropItem[0], 0, (BYTE)dwSlot);
            dwSlot = (dwSlot & ~0xFFu) | bySlot;
            if (bySlot == 0xFF)
                break;
            unsigned int nCount = (unsigned int)QuestScript::InquireItem(pObj, m_apszDropItem[0], 1, bySlot);
            if (nCount >= nLeft)
                nCount = nLeft;
            pObj->DelItem_EXT(0, dwSlot, nCount, (DWORD_PTR)&dwResult, 0, 0);
            if ((WORD)dwResult != 1)
            {
                g_pEventGameServer->Log(0x2000001,
                                        "Failed to del item. CharName[%s] QuestID[%d] ErrorCode[%d]",
                                        pObj->GetCharName(), m_dwID, (WORD)dwResult);
                BSAssertFail();
                return 0;
            }
            nTotal -= nCount;
            nLeft -= nCount;
        }
        while (nLeft);
        float fDraw = (float)(rand() / 32767.0);
        float fRoll = (float)(fDraw * 100.0 + 0.0);
        float fSum = 0.0f;
        int nIndex = 0;
        for (; nIndex < m_nPayItemCount; ++nIndex)
        {
            fSum = (float)(fSum + m_afRatio[nIndex]);
            if (fSum >= fRoll)
                break;
        }
        int nItemCount = m_vecPayItemCount.at(nIndex);
        pObj->AddItem_EXT(0, m_apszPayItem[nIndex], nItemCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
        {
            g_pEventGameServer->Log(0x2000001, "Failed to add item. CharName[%s] QuestID[%d] ErrorCode[%d]",
                                    pObj->GetCharName(), m_dwID, (WORD)dwResult);
            BSAssertFail();
            return 0;
        }
        ++nGiven;
    }
    while (nTotal >= m_dwFlakesPerItem);
    if (!nGiven)
        return 0;
    if (m_byServerEventSystem == 1)
        GetSingleton_CServerEventMiddleman()->NotifyDetectingCount(m_dwID, pObj->GetJID(), (DWORD)nGiven);
    return 1;
}

// sub_877A00 (slot 36, folded; mov / jmp): the event 1 to slot 30.
INT_PTR CQEV_WINTER_EVENT_2009::OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return OnEvent30(pObj, nEvent, nKind, pPlayer);
}

// vf37 (0x877950, event 4; the player, event, kind, the monster; checked in the asm). No player
// or no monster: an assert; another class than a monster: logged and asserted. A snowman gets
// the quest's event 6 handler (RegisterEventHandler(1, ID, 6)); with the server event system the
// middleman is told the player's JID. The binary returns a char: the value it tested last (0
// here).
INT_PTR CQEV_WINTER_EVENT_2009::OnEvent04(IGObj* pObj, int /*nEvent*/, int /*nKind*/,
                                          IGObj* pPlayer)
{
    IGObj* pMob = pPlayer;
    if (!pObj || !pMob)
    {
        BSAssertFail();
        return 0;
    }
    if (!pMob->IsMonster())
    {
        g_pEventGameServer->Log(0x2000001,
                                "OnEVENT_KILL_MONSTER!! Winter_Event_2009. Monster[%d] is not monster class.",
                                pMob->GetRefObjID());
        BSAssertFail();
        return 0;
    }
    if (m_dwSnowmanRefObjID != pMob->GetRefObjID())
        return 0;
    pMob->RegisterEventHandler(1, m_dwID, 6);
    if (m_byServerEventSystem == 1)
        GetSingleton_CServerEventMiddleman()->NotifyDetecting(m_dwID, pObj->GetJID());
    return 0;
}

// vf38 (0x877870, event 6; the monster, event, kind, the player; checked in the asm). With the
// drop item, a monster and a player: another class than a monster is logged and asserted; a
// snowman drops m_nDropItemCount2 snowflakes for the player by m_afDropRatio[0] (CheckPercent).
// The binary returns void (0 here).
INT_PTR CQEV_WINTER_EVENT_2009::OnEvent06(IGObj* pObj, int /*nEvent*/, int /*nKind*/,
                                          IGObj* pPlayer)
{
    if (!m_apszDropItem[0] || !pObj || !pPlayer)
        return 0;
    if (!pObj->IsMonster())
    {
        g_pEventGameServer->Log(0x2000001,
                                "OnEVENT_MONSTER_DROP_ITEM!! Winter Event 2009. Monster[%d] is not monster class.",
                                pObj->GetRefObjID());
        BSAssertFail();
        return 0;
    }
    if (m_dwSnowmanRefObjID != pObj->GetRefObjID())
        return 0;
    if (!g_pEventGameServer->CheckPercent(m_afDropRatio[0]))
        return 0;
    pObj->ForceDropItem((DWORD_PTR)m_apszDropItem[0], (DWORD)m_nDropItemCount2,
                        pPlayer->GetGameID(), 0, 0, 0, 0, 0);
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CQEV_PANDORA_BOX_100LV (C133; QEV_PANDORA_BOX_100LV.h).

namespace
{
const char* const s_pszPandoraBoxItem = "ITEM_ETC_E060517_MON_GENERATION_BOX";

// vf22's (level, monster) pairs in the binary's order (generated from the pseudocode by
// work\C133_tmp\C133b_pandora.py).
struct sPandoraLevelMob
{
    int         nLevel;
    const char* pszMob;
};

const sPandoraLevelMob s_aPandoraLevelMob[] =
{
    {  21, "MOB_EVE_STRONG_AM_CRAB_CLON" },
    {  22, "MOB_EVE_STRONG_WC_DEVILBUG" },
    {  23, "MOB_EVE_STRONG_AM_CRAB" },
    {  24, "MOB_EVE_STRONG_AM_WOLF_CLON" },
    {  25, "MOB_EVE_STRONG_WC_DEMONHORSE" },
    {  26, "MOB_EVE_STRONG_AM_ARCHER_CLON" },
    {  27, "MOB_EVE_STRONG_WC_EARTHGHOST" },
    {  28, "MOB_EVE_STRONG_WC_EARTHGHOST_CLON" },
    {  28, "MOB_EVE_STRONG_AM_SOLDIER" },
    {  29, "MOB_EVE_STRONG_AM_PUNISHER_CLON" },
    {  30, "MOB_EVE_STRONG_WC_HYEONGCHEON" },
    {  31, "MOB_EVE_STRONG_CA_PERYTON_CLON" },
    {  32, "MOB_EVE_STRONG_OA_SCORPION" },
    {  33, "MOB_EVE_STRONG_CA_ONG_CLON" },
    {  34, "MOB_EVE_STRONG_CA_ONG" },
    {  35, "MOB_EVE_STRONG_OA_YEOWA_CLON" },
    {  36, "MOB_EVE_STRONG_OA_BLACKROBBERARCHER" },
    {  37, "MOB_EVE_STRONG_CA_MONKEY_CLON" },
    {  38, "MOB_EVE_STRONG_OA_BLACKROBBER" },
    {  39, "MOB_EVE_STRONG_CA_GOLEM_CLON" },
    {  40, "MOB_EVE_STRONG_OA_REDSCORPION" },
    {  41, "MOB_EVE_STRONG_OA_REDEYEGHOST" },
    {  42, "MOB_EVE_STRONG_OA_REDEYEGHOST_CLON" },
    {  43, "MOB_EVE_STRONG_KT_ONG_CLON2" },
    {  44, "MOB_EVE_STRONG_KT_BUNWANG_CLON" },
    {  45, "MOB_EVE_STRONG_KT_BUNWANG" },
    {  46, "MOB_EVE_STRONG_KT_DESERTTRUNKZ_CLON" },
    {  47, "MOB_EVE_STRONG_KT_WHITESPIDER_CLON" },
    {  48, "MOB_EVE_STRONG_KT_WHITESPIDER" },
    {  49, "MOB_EVE_STRONG_KT_MUJIGI" },
    {  50, "MOB_EVE_STRONG_KT_MUJIGI_CLON" },
    {  51, "MOB_EVE_STRONG_KK_ISHADE" },
    {  52, "MOB_EVE_STRONG_KK_SPIDER_CLON" },
    {  53, "MOB_EVE_STRONG_KK_SPIDER" },
    {  54, "MOB_EVE_STRONG_KK_PENON_F" },
    {  55, "MOB_EVE_STRONG_KK_PENON_W" },
    {  56, "MOB_EVE_STRONG_KK_PLANAR" },
    {  57, "MOB_EVE_STRONG_KK_PLANAR_CLON" },
    {  58, "MOB_EVE_STRONG_KK_GWHITESPIDER" },
    {  59, "MOB_EVE_STRONG_KK_YETI" },
    {  60, "MOB_EVE_STRONG_KK_YETI_CLON" },
    {  61, "MOB_EVE_STRONG_DH_BUGGHOST_CLON" },
    {  62, "MOB_EVE_STRONG_DH_WORKEARTHGHOST_CLON" },
    {  63, "MOB_EVE_STRONG_DH_BUGGHOST" },
    {  64, "MOB_EVE_STRONG_DH_WORKEARTHGHOST" },
    {  65, "MOB_EVE_STRONG_DH_SOLDIEREARTHGHOST_CLON" },
    {  66, "MOB_EVE_STRONG_DH_SOLDIEREARTHGHOST" },
    {  67, "MOB_EVE_STRONG_DH_BLINDMON_CLON" },
    {  68, "MOB_EVE_STRONG_DH_BLINDMON" },
    {  69, "MOB_EVE_STRONG_DH_YACHA_CLON" },
    {  70, "MOB_EVE_STRONG_RM_FEATHERMASK_CLON" },
    {  71, "MOB_EVE_STRONG_TK_BONESOLDIER_CLON" },
    {  72, "MOB_EVE_STRONG_RM_ROCKY_CLON" },
    {  73, "MOB_EVE_STRONG_RM_FEATHERMASK" },
    {  74, "MOB_EVE_STRONG_TK_BONEHUNTER_CLON" },
    {  75, "MOB_EVE_STRONG_RM_GOAT_CLON" },
    {  76, "MOB_EVE_STRONG_TK_BONEHUNTER" },
    {  77, "MOB_EVE_STRONG_TK_BONEMAGE_CLON" },
    {  78, "MOB_EVE_STRONG_RM_WINGTRIBE_CLON" },
    {  79, "MOB_EVE_STRONG_TK_BONEGENERAL_CLON" },
    {  80, "MOB_EVE_STRONG_RM_WINGTRIBE" },
    {  81, "MOB_EVE_STRONG_TQ_TOMBSOLDIER_CLON2" },
    {  82, "MOB_EVE_STRONG_RM_ANTELOPE_CLON" },
    {  83, "MOB_EVE_STRONG_TQ_QINSHITOMBSTONE_CLON" },
    {  84, "MOB_EVE_STRONG_TQ_TOMBARCHER_CLON2" },
    {  85, "MOB_EVE_STRONG_RM_WINGTRIBESPEAR_CLON" },
    {  86, "MOB_EVE_STRONG_TQ_TOMBSTONEGHOST_CLON2" },
    {  87, "MOB_EVE_STRONG_RM_WINGTRIBESPEAR" },
    {  88, "MOB_EVE_STRONG_TQ_ROYALSOLDIER_CLON2" },
    {  89, "MOB_EVE_STRONG_TQ_ROYALSOLDIER_CLON" },
    {  90, "MOB_EVE_STRONG_TQ_TOMBBUGGHOST_CLON2" },
    {  91, "MOB_EVE_STRONG_TQ_SNAKESLAVE_CLON2" },
    {  92, "MOB_EVE_STRONG_TQ_SNAKEWOMAN_CLON2" },
    {  93, "MOB_EVE_STRONG_TQ_SNAKESLAVE_CLON" },
    {  94, "MOB_EVE_STRONG_TQ_SNAKEDEMON_CLON2" },
    {  95, "MOB_EVE_STRONG_TQ_SNAKESLAVE" },
    {  96, "MOB_EVE_STRONG_TQ_SNAKEDEMON_CLON" },
    {  97, "MOB_EVE_STRONG_TQ_SNAKEMAN_CLON2" },
    {  98, "MOB_EVE_STRONG_TQ_SNAKEMAN_CLON" },
    {  99, "MOB_EVE_STRONG_TQ_SNAKEMAN" },
    { 100, "MOB_EVE_STRONG_TQ_MANGNYANG" },
    { 101, "MOB_EVE_STRONG_SD_WENEG" },
    { 102, "MOB_EVE_STRONG_SD_KEISAS" },
    { 103, "MOB_EVE_STRONG_SD_SAND_HYENA" },
    { 104, "MOB_EVE_STRONG_SD_RERET" },
    { 105, "MOB_EVE_STRONG_SD_MUMMY_RAGE" },
    { 106, "MOB_EVE_STRONG_SD_TELBASTA" },
    { 107, "MOB_EVE_STRONG_SD_EVILBUG" },
    { 108, "MOB_EVE_STRONG_SD_BLOODKHEPRI" },
    { 109, "MOB_EVE_STRONG_SD_AKERU" },
    { 110, "MOB_EVE_STRONG_SD_SOPEDU" }
};
}  // namespace

// sub_872D50 (the dynamic initializer of 0xD239E0; C140 porter): CSummonScrollEvent's
// constructor with "QEV_PANDORA_BOX_100LV", the vftable, the map (sub_528BD0). The exit
// function sub_875E60 runs the destructor (the map, sub_528A70, then sub_9335F0).
CQEV_PANDORA_BOX_100LV g_QEV_PANDORA_BOX_100LV("QEV_PANDORA_BOX_100LV");

// vf21 (0x872DD0)
int CQEV_PANDORA_BOX_100LV::SetupConfig()
{
    m_dwID = 10100;
    m_nDropItemCount = 1;
    m_apszDropItem[0] = s_pszPandoraBoxItem;
    if (!RegisterAtItem(s_pszPandoraBoxItem))
    {
        BSAssertFail();
        return 0;
    }
    m_nDaemonSerial = (int)GetTickCount();
    SetupLevelMonsters();
    return 1;
}

// vf22 (0x872E20): one std::string, a g_pGameReferenceData assert and a reference lookup per
// pair (a missing code name is dereferenced as in the binary), then std::map::insert.
// BUG(GS-3854): level 28 is listed twice; the map keeps MOB_EVE_STRONG_WC_EARTHGHOST_CLON and
// drops MOB_EVE_STRONG_AM_SOLDIER.
void CQEV_PANDORA_BOX_100LV::SetupLevelMonsters()
{
    for (size_t i = 0; i < sizeof(s_aPandoraLevelMob) / sizeof(s_aPandoraLevelMob[0]); ++i)
    {
        std::string strMob(s_aPandoraLevelMob[i].pszMob);
        if (!g_pGameReferenceData)
            BSAssertFail();
        const BYTE* pRefObj = g_pGameReferenceData->FindObjByCodeName(strMob);
        DWORD dwRefObjID = (DWORD)((const RefObjCommon*)pRefObj)->ID;
        m_mapLevelMob.insert(std::map<int, DWORD>::value_type(s_aPandoraLevelMob[i].nLevel,
                                                              dwRefObjID));
    }
}

// vf23 (0x8758F0): the first entry of a level not below nLevel (110 at most; lower_bound, the
// binary's inlined tree walk; none: BSAssertFail and its eax) and up to nine after it (any
// level); with fewer than ten the list starts with copies of the last one, then the found
// ones from the last to the first. *pbyCount and eax: the number written (10).
int CQEV_PANDORA_BOX_100LV::GetLevelMonsters(int nLevel, DWORD* pdwRefObj, BYTE* pbyCount)
{
    *pbyCount = 0;
    if (nLevel >= 110)
        nLevel = 110;
    std::map<int, DWORD>::iterator it = m_mapLevelMob.lower_bound(nLevel);
    if (it == m_mapLevelMob.end())
        return BSAssertFail();
    DWORD adwFound[10];
    memset(adwFound, 0, sizeof(adwFound));
    int nFound = 0;
    for (; it != m_mapLevelMob.end() && nFound < 10; ++it)
        adwFound[nFound++] = it->second;
    int nCount = 0;
    if (nFound < 10 && 10 - nFound > 0)
    {
        for (int i = 0; i < 10 - nFound; ++i)
            pdwRefObj[i] = adwFound[nFound - 1];
        nCount = 10 - nFound;
    }
    for (int i = nFound - 1; i >= 0; --i)
        pdwRefObj[nCount++] = adwFound[i];
    *pbyCount = (BYTE)nCount;
    return nCount;
}

// sub_875A20 (place in ecx, player pushed). The place's WORD +0A is not set by the binary (0
// here).
IGObj* CQEV_PANDORA_BOX_100LV::SpawnPandoraBox(GOBJ_ENTRY_POINT* pPos, IGObj* pPlayer)
{
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    GOBJ_PLACE place;
    QuestScript::ClearPlace(&place);
    place.wRegionID = pPos->wRegionID;
    place.x = pPos->vPos.x;
    place.y = pPos->vPos.y;
    place.z = pPos->vPos.z;
    const BYTE* pRefObj;
    {
        std::string strMob("MOB_EVENT_PANDORA");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pRefObj = g_pGameReferenceData->FindObjByCodeName(strMob);
    }
    if (!pRefObj)
        return NULL;
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    GOBJ_POSITION pos;
    DWORD dwWorld = *(const DWORD*)pPlayer->GetWorldID(&pos);
    IGObj* pBox = (IGObj*)pWorldMgr->SpawnMonster(&place, dwWorld, 0, pRefObj, 0, 0, fAngle,
                                                  20.0f, 0, 0, 0, 0.0f, 1);
    if (pBox)
        pBox->SetBodyMode(2, 255, 0.0f, 0);
    return pBox;
}

// vf24 (0x875BB0; from the asm): the box spawned at pPos (sub_875A20; none: 0); a job
// "E060517_PANDORA_BOX_LV100_<serial>" (+20 1, the local packed time, 5, 240 s) with one
// EDA_SpawnGObj at the box's position (the region of pPos; kind 0, 4, mode 1, the list mode,
// 7, 100, 1, the box) and the ten monsters of the player's level (slot 23). A refused job is
// destroyed and the box removed (life state 3); 0, else 1. The CDateTime::GetCurrent result
// is not used. A failed operator new is used as the binary does (NULL dereferenced).
int CQEV_PANDORA_BOX_100LV::OnUseBox(IGObj* pPlayer, GOBJ_ENTRY_POINT* pPos)
{
    GS_DATETIME now;
    now.GetCurrent();
    DWORD dwPackedTime = 0;
    PackedDateTime_GetLocal(&dwPackedTime);
    IGObj* pBox = SpawnPandoraBox(pPos, pPlayer);
    if (!pBox)
        return 0;
    ED_Job* pJob = new ED_Job;
    char szName[200];
    StringCchPrintfA(szName, 200, "E060517_PANDORA_BOX_LV100_%d", m_nDaemonSerial++);
    pJob->m_strName.assign(szName, strlen(szName));
    pJob->m_by20 = 1;
    pJob->m_dw24 = dwPackedTime;
    pJob->m_dw28 = 5;
    pJob->m_dw2C = 240;
    EDA_SpawnGObj* pSpawn = new EDA_SpawnGObj;
    pSpawn->m_nType = 0;
    GOBJ_ENTRY_POINT boxPos;
    pBox->GetPosInfo(&boxPos);
    pSpawn->m_Pos.wRegion = pPos->wRegionID;
    pSpawn->m_Pos.x = boxPos.vPos.x;
    pSpawn->m_Pos.y = boxPos.vPos.y;
    pSpawn->m_dw278 = (DWORD_PTR)pBox;
    pSpawn->m_Pos.z = boxPos.vPos.z;
    pSpawn->m_byKind = 0;
    pSpawn->m_by19 = 4;
    pSpawn->m_dwMode = 1;
    pSpawn->m_by20 = 1;
    pSpawn->m_byPosMode = 1;
    pSpawn->m_by26C = 7;
    pSpawn->m_w26E = 100;
    pSpawn->m_dw270 = 1;
    GetLevelMonsters(pPlayer->GetLevel(), pSpawn->m_adwRefObj, &pSpawn->m_byCount);
    pJob->m_vecAction.push_back(pSpawn);
    GetSingleton_CEventDaemonMgr();     // the binary asserts 0xD6A9AC only
    GOBJ_POSITION pos;
    DWORD dwPlace = *(const DWORD*)pBox->GetWorldID(&pos);
    if (!CEventDaemonMgr::GenerateEventDaemon(pJob, dwPlace))
    {
        delete pJob;
        pBox->SetLifeState(3, 255, 0.0f);
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CEventAType (C136).

// 0x872220: see QEV_WINTER_EVENT_2009.h.
CEventAType::CEventAType(const char* pszCodeName)
    : CNormalEvent(pszCodeName)
{
}

// ---------------------------------------------------------------------------------------------
// CQuestAType (C141)

// 0x8722F0
CQuestAType::CQuestAType(const char* pszCodeName)
    : CBasicQuest(pszCodeName)
{
}

// ---------------------------------------------------------------------------------------------
// CQEV_GUILD_SUPPORT (C140 porter)

// sub_872B30 (the dynamic initializer): CSummonScrollEvent's constructor with
// "QEV_GUILD_SUPPORT", the vftable.
CQEV_GUILD_SUPPORT g_QEV_GUILD_SUPPORT("QEV_GUILD_SUPPORT");

// vf21 (0x872BA0). The stores in the binary's order; the ratio +0x160 (index 13, past the
// thirteen counted) is set too.
int CQEV_GUILD_SUPPORT::SetupConfig()
{
    m_afRatio[0] = 42.0f;
    m_nPayItemCount = 13;
    m_nRatioCount = 13;
    m_afRatio[1] = 13.0f;
    m_afRatio[2] = 7.0f;
    m_dwID = 11000;
    m_afRatio[3] = 7.5f;
    m_apszPayItem[0] = "ITEM_ETC_GOLD_03";
    m_afRatio[4] = 7.5f;
    m_apszPayItem[1] = "ITEM_ETC_SCROLL_RETURN_01";
    m_afRatio[5] = 7.5f;
    m_apszPayItem[2] = "ITEM_ETC_SCROLL_RETURN_02";
    m_afRatio[6] = 7.5f;
    m_apszPayItem[3] = "ITEM_ETC_E051123_EVATION_SCROLL";
    m_apszPayItem[4] = "ITEM_ETC_E051123_HIT_SCROLL";
    m_afRatio[7] = 0.2f;
    m_apszPayItem[5] = "ITEM_ETC_E051123_SPEED_UP_SCROLL";
    m_apszPayItem[6] = "ITEM_ETC_E051123_AGILITY_SCROLL";
    m_afRatio[8] = 0.80000001f;
    m_apszPayItem[7] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_WEAPON_B";
    m_apszPayItem[8] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ARMOR_B";
    m_afRatio[9] = 1.0f;
    m_apszPayItem[9] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_SHIELD_B";
    m_afRatio[10] = 1.0f;
    m_apszPayItem[10] = "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ACCESSARY_B";
    m_apszPayItem[11] = "ITEM_ETC_E051123_HP500_SCROLL";
    m_afRatio[11] = 2.5f;
    m_apszPayItem[12] = "ITEM_ETC_E051123_MP500_SCROLL";
    m_afRatio[12] = 2.5f;
    m_nDropItemCount = 1;
    m_apszDropItem[0] = "ITEM_ETC_E060526_SUMMON_PARTY_SCROLL_A";
    m_afRatio[13] = 1.0f;
    return RegisterAtItem("ITEM_ETC_E060526_SUMMON_PARTY_SCROLL_A") != 0;
}

// ---------------------------------------------------------------------------------------------
// sQuestReward's destructor (C140 porter)

// sub_871CF0 (__stdcall; from the asm): the items of both maps freed (each sQuestRewardItem, and
// each sQuestRewardGroupItem and the vector of every group), both trees emptied, then the
// members (the maps, the string). The asm runs each free loop only when its map is empty (the
// size tested with jnz past the loop) and never frees the vectors, so all of them leak there.
sQuestReward::~sQuestReward()
{
    if (!m_mapItem.empty())
    {
        for (ItemMap::iterator it = m_mapItem.begin(); it != m_mapItem.end(); ++it)
            delete it->second;
    }
    m_mapItem.clear();
    if (!m_mapGroup.empty())
    {
        for (GroupMap::iterator it = m_mapGroup.begin(); it != m_mapGroup.end(); ++it)
        {
            std::vector<sQuestRewardGroupItem*>* pGroup = it->second;
            for (std::vector<sQuestRewardGroupItem*>::iterator v = pGroup->begin();
                 v != pGroup->end(); ++v)
                delete *v;
            delete pGroup;
        }
    }
    m_mapGroup.clear();
}
