#include "SR_GameServer/Quest/QNO_WC_WAREHOUSE_W_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem

// QNO_WC_WAREHOUSE_W_3.cpp: the quest objects of this .obj and CQNO_WC_WAREHOUSE_W_3's slots
// (C137).

// sub_896D60 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_WC_WAREHOUSE_W_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_WC_WAREHOUSE_W_3, g_QNO_WC_WAREHOUSE_W_3, "QNO_WC_WAREHOUSE_W_3")

namespace
{
const char* const s_pszWarehouseW3Item01 = "ITEM_QNO_WC_WAREHOUSE_W_2_01";
const char* const s_pszWarehouseW3Item02 = "ITEM_QNO_WC_WAREHOUSE_W_2_02";
const char* const s_pszWarehouseW3Item03 = "ITEM_QNO_WC_WAREHOUSE_W_2_03";
}  // namespace

// vf55 (0x896DD0; diffed with CQNO_WC_WAREHOUSE_W_2's 0x895420). The stores in the binary's
// order; two runs of W_2 needed (m_abPreQuestCount[0] 2); the reward (slot 95 with 1).
int CQNO_WC_WAREHOUSE_W_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_WC_WAREHOUSE_W_2"));
    m_abPreQuestCount[0] = 2;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 29;
    m_pCondition->m_nMinLevel = 18;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_WAREHOUSE_W";
    m_vecNPC2.push_back(std::string("NPC_WC_WAREHOUSE_W"));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_WAREHOUSE_W_2_02";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszWarehouseW3Item01;
    pChange->m_dw19 = 130;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszWarehouseW3Item02;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 50.0f;
    pGather->m_afDropRatio[1] = 50.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_WC_WAREHOUSE_W";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_WAREHOUSE_W_2_02";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_WC_EARTHKING";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_WC_EARTHKING_CLON";
    pGather->m_nItemNeed = 10000;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszWarehouseW3Item01;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_WC_WAREHOUSE_W_QS";
    m_pszTalkProgress = "SN_TALK_QNO_WC_WAREHOUSE_W_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_WC_WAREHOUSE_W_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_WC_WAREHOUSE_W_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_WC_WAREHOUSE_W_3_04";
    m_pszTalkFail = "SN_TALK_QNO_WC_WAREHOUSE_W_3_05";
    m_pszTalkReward = "SN_TALK_QNO_WC_WAREHOUSE_W_3_06";
    m_pszChatComplete = "SN_TALK_QNO_WC_WAREHOUSE_W_3_07";
    return LoadReward(m_dwID, 1) != 0;
}

// vf01 (0x8970F0; player, item; diffed with CQNO_WC_WAREHOUSE_W_2's 0x895BC0: the limit 130).
// Only ITEM_QNO_WC_WAREHOUSE_W_2_01 (CompareText), with quest data and status 7 / 8. Below 130
// x _02 (InquireSameItem 2, -1): by rand() % 2 one _02 (given with status 7: slot 69, 1) or
// one _03 (given with status 7: 1); else 0. (Another rand value would assert: unreachable.)
int CQNO_WC_WAREHOUSE_W_3::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszWarehouseW3Item01, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8))
        return 0;
    DWORD dwResult = 0;
    int nRand = rand() % 2;
    if (nRand == 0)
    {
        if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWarehouseW3Item02, 2, (DWORD)-1) >=
            130)
            return 0;
        pPlayer->AddItem_EXT(0, s_pszWarehouseW3Item02, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1 || pPlayer->GetQuestStatus(m_dwID) != 7)
            return 0;
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        return 1;
    }
    if (nRand != 1)
    {
        BSAssertFail();
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWarehouseW3Item02, 2, (DWORD)-1) >= 130)
        return 0;
    pPlayer->AddItem_EXT(0, s_pszWarehouseW3Item03, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    return (WORD)dwResult == 1 && pPlayer->GetQuestStatus(m_dwID) == 7;
}
