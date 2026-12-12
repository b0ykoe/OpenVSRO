#include "SR_GameServer/Quest/QNO_CA_WAREHOUSE_3.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, DeleteStacksByCount

// QNO_CA_WAREHOUSE_3.cpp: the quest objects of this .obj (C127: the slots of
// CQNO_CA_WAREHOUSE_3; slot 3 is in QNO_CA_WAREHOUSE_1.cpp by address).

// sub_8C9E50 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_WAREHOUSE_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_WAREHOUSE_3, g_QNO_CA_WAREHOUSE_3, "QNO_CA_WAREHOUSE_3")

namespace
{
const char* const s_pszWh3Drop = "ITEM_QNO_CA_WAREHOUSE_3_01";
const char* const s_pszWh3Item = "ITEM_QNO_CA_WAREHOUSE_3_02";
const char* const s_pszWh3Contents = "SN_CON_QNO_CA_WAREHOUSE_3";
}  // namespace

// vf55 (0x8C9EC0). The stores in the binary's order.
int CQNO_CA_WAREHOUSE_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 3;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 35;
    m_pCondition->m_nMinLevel = 25;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_WAREHOUSE";
    m_vecNPC2.push_back(std::string("NPC_CA_WAREHOUSE"));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)s_pszWh3Contents;
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszWh3Drop;
    pChange->m_dw19 = 20;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszWh3Item;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 30.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_WAREHOUSE";
    pGather->m_dw0D = (DWORD_PTR)s_pszWh3Contents;
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_CA_HUNARCHER_CLON";
    pGather->m_nItemNeed = 20;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszWh3Drop;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_WAREHOUSE_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_WAREHOUSE_3_03";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_WAREHOUSE_3_05";
    m_pszTalkCannot = "SN_TALK_QNO_CA_WAREHOUSE_3_06";
    m_pszTalkReward = "SN_TALK_QNO_CA_WAREHOUSE_3_07";
    m_pszChatComplete = "SN_TALK_QNO_CA_WAREHOUSE_3_09";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x8CA170; pNPC, event, the answer kind, player). One NPC (handler 0). The first talk of
// a player who can take the quest switches the accept text of the quest object (m_pszTalkAccept,
// shared by every player) by the achievement count: "_04" after an earlier run, else "_03"
// (as CQNO_EU_EASTEU_1). eax: the call results; the paths without a call return 0.
INT_PTR CQNO_CA_WAREHOUSE_3::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage == 2)
            {
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (dwPage != 1)
                return 0;
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                             dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        BOOL bPaid = FALSE;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 0 || dwPage == 2)
        {
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        else if (dwPage == 3)
        {
            bPaid = QuestScript::PayAndTakeItems(this, pPlayer, pNPC);
        }
        pPlayer->TerminateMenu();
        if (bPaid && m_dw48C)
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        WORD wDone = pPlayer->GetQuestAchievementCount(m_dwID);
        pMenu->m_dwPage = 1;
        if (wDone)
        {
            m_pszTalkAccept = "SN_TALK_QNO_CA_WAREHOUSE_3_04";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_WAREHOUSE_3_02",
                                         &m_apszAnswer[1], 2, dwHandler);
        }
        m_pszTalkAccept = "SN_TALK_QNO_CA_WAREHOUSE_3_03";
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                     dwHandler);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        int nCount = QuestScript::InquireItem(pPlayer, s_pszWh3Item, 2, (DWORD)-1);
        const char* pszText;
        if (HasReward(pPlayer) && nCount >= 20)
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (CanPayQuest(pPlayer))
            {
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                        (DWORD_PTR)m_pszTalkReward, dwHandler);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            pMenu->m_dwPage = 0;
            pszText = m_pszTalkFail;
        }
        else
        {
            pMenu->m_dwPage = 0;
            pszText = m_pszTalkCannot;
        }
        return QuestScript::ShowMenu(pPlayer, m_dwID, pszText, &m_apszAnswer[0], 1, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
}

// vf103 (0x8CA640; group Q037)
int CQNO_CA_WAREHOUSE_3::TakeQuestItems(IGObj* pPlayer)
{
    return QuestScript::DeleteStacksByCount(pPlayer, s_pszWh3Drop);
}

// vf38 (0x8CA6E0, event 24): the CQNO_EU_EASTEU_1 shape (group Q073) with the chance the other
// way round (rand() % 101 >= 50 gives the item) and slot 69 without the code name. eax is
// (pData & ~0xFF) | the low byte of the last call's result.
int CQNO_CA_WAREHOUSE_3::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    DWORD dwResult = 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    DWORD dwHigh = (DWORD_PTR)pData & ~0xFFu;
    BYTE byLeft = pData->m_byRemainTime;
    if (!byLeft)
        return (int)dwHigh;
    pData->m_byRemainTime = byLeft - 1;
    BYTE byLow = (BYTE)pPlayer->SaveQuestNow(m_dwID);
    if (pData->m_byRemainTime)
        return (int)(dwHigh | byLow);
    if (rand() % 101 >= 50)
    {
        byLow = (BYTE)pPlayer->AddItem_EXT(0, s_pszWh3Item, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult == 1)
            byLow = (BYTE)CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else
    {
        byLow = (BYTE)pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_3_08",
                                                     1, 0);
    }
    return (int)(dwHigh | byLow);
}

// vf01 (0x8CA7B0; player, item). Not running: 0 without a message. The binary leaves the WORD
// +0x0A of both places unset (stack values; 0 here).
int CQNO_CA_WAREHOUSE_3::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszWh3Drop, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || !QuestScript::IsInProgress(pPlayer, m_dwID))
        return 0;
    DWORD dwSlots = 0;
    GOBJ_PLACE placePlayer;
    placePlayer.z = 0.0f;
    placePlayer.y = 0.0f;
    placePlayer.x = 0.0f;
    placePlayer.dw00 = 0;
    placePlayer.dw04 = 0;
    placePlayer.wRegionID = 0;
    placePlayer.w0A = 0;
    GOBJ_PLACE placeTarget;
    placeTarget.dw00 = 0;
    placeTarget.dw04 = 0;
    GetObjPlace(pPlayer, &placePlayer);
    placeTarget.x = 1525.0f;
    placeTarget.y = 152.0f;
    placeTarget.z = 1495.0f;
    placeTarget.wRegionID = 26219;
    placeTarget.w0A = 0;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 500))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_3_10", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWh3Item, 2, (DWORD)-1) >= 20)
        return 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_3_11", 1, 0);
        return 0;
    }
    pPlayer->SendQuestStartTimeBar(m_dwID, 10);
    pData->m_byRemainTime = 10;
    pPlayer->SaveQuestNow(m_dwID);
    return 1;
}

// vf104 (0x8CA990; this is not read). The count of the item is asked with the fourth argument
// 0 (not -1).
int CQNO_CA_WAREHOUSE_3::DropMissionItem(sQuestMissionHead* pMission, IGObj* pObj, int /*nEvent*/,
                                         int /*nKind*/, IGObj* pPlayer)
{
    sQuestMission1* p = (sQuestMission1*)pMission;
    if (!QuestScript::IsInProgress(pPlayer, p->m_dw04))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, p->m_dw04);
    if (!pData || !p->GetServer()->CheckPercent(p->m_afDropRatio[pData->m_by05]))
        return 0;
    if ((unsigned int)QuestScript::InquireItem(pPlayer, (const char*)p->m_dwItemCodeName,
                                               2, 0) >= 20)
        return 0;
    if (p->m_byPayKind != 1)
        return 0;
    DWORD dwGameID = pPlayer->GetGameID();
    pObj->ForceDropItem(p->m_dwItemCodeName, p->m_dw245, dwGameID, 0, 0, 0, 0, 0);
    return 1;
}
