#include "SR_GameServer/Quest/QNO_RM_MEETROC_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_RM_MEETROC_2.cpp: the quest objects of this .obj and the slots of CQNO_RM_MEETROC_2 (C140
// porter).

// sub_90BDF0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_MEETROC_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_MEETROC_2, g_QNO_RM_MEETROC_2, "QNO_RM_MEETROC_2")

// vf55 (0x90BE60). The stores in the binary's order; two gather missions (kind 1, m_by08 0 / 1)
// paid at the village chief.
int CQNO_RM_MEETROC_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecAnyPreQuest.push_back(std::string("QNO_RM_MEETROC_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 80;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_VILLAGECHIEF";
    m_vecNPC2.push_back(std::string("NPC_RM_VILLAGECHIEF"));
    m_dw484 = 2;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_nMonsterCount = 2;
    pGather->m_afDropRatio[1] = 20.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_RM_VILLAGECHIEF";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_2_01";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_WINGTRIBE_CLON";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_RM_WINGTRIBE";
    pGather->m_nItemNeed = 5;
    pGather->m_byPayKind = 0;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_RM_MEETROC_2_01";
    m_vecMission.push_back(pGather);
    pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 15.0f;
    pGather->m_afDropRatio[1] = 15.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_RM_VILLAGECHIEF";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_2_02";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_WINGTRIBESPEAR_CLON";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_RM_WINGTRIBESPEAR";
    pGather->m_nItemNeed = 7;
    pGather->m_byPayKind = 0;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_RM_MEETROC_2_02";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_VILLAGECHIEF_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_MEETROC_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_MEETROC_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_MEETROC_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_RM_MEETROC_2_04";
    m_pszTalkReward = "SN_TALK_QNO_RM_MEETROC_2_05";
    m_pszChatComplete = "SN_TALK_QNO_RM_MEETROC_2_06";
    return LoadReward(m_dwID, 0) != 0;
}

// vf29 (0x90C1C0; event 8). The quest data is asked (not read), slot 63 (1); a ready quest
// updates the spots (no NPC) and gives back a repeat. Then QNO_RM_MEETROC_1's quest data (none:
// the assert's eax) gets the dialog count, the started flag and the reward key cleared and the
// mission mask 0xFF, its achievement count 0 (slot 109), saved, and its event 8 raised (the
// result). CQNO_RM_MEETROC_6::OnEvent08's reset of QNO_RM_MEETROC_2 in the other direction.
INT_PTR CQNO_RM_MEETROC_2::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                     IGObj* /*pOther*/)
{
    pPlayer->GetQuestData(m_dwID);
    DropQuest(pPlayer, 1);
    if (m_bReady)
    {
        UpdateSpots(pPlayer, NULL);
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
            ++pCond->m_nRepeatLeft;
    }
    DWORD dwQuest1 = g_pEventGameServer->GetQuestIDByCodeName("QNO_RM_MEETROC_1");
    sBasicQuestData* pData1 = (sBasicQuestData*)pPlayer->GetQuestData(dwQuest1);
    if (!pData1)
    {
        BSAssertFail();
        return 0;   // eax: the assert's
    }
    pData1->m_w0C = 0;
    pData1->m_bStarted = 0;
    pData1->m_byMissionMask = 0xFF;
    pData1->m_byRewardKey = 0;
    pPlayer->SetQuestAchievementCount(dwQuest1, 0);
    pPlayer->SaveQuestNow(dwQuest1);
    return pPlayer->RaiseEvent(dwQuest1, 8, 0, 0);
}
