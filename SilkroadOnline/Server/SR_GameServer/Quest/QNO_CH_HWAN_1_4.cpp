#include "SR_GameServer/Quest/QNO_CH_HWAN_1_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::GetQuestData
#include <string>

// QNO_CH_HWAN_1_4.cpp: the quest objects of this .obj and the folded slot 70 of the Hwan quests
// (C135).

// sub_8F4770 (C135; from the asm). CBasicQuest::UpdateSpots with the statuses read one call
// each (4, then 1 / 7 / 8, then 6) and another in-progress mark for several NPCs: with a reward
// the NPC named m_apszNPC[1] gets 3, without one the NPC named m_apszNPC[0] gets 2 (another
// NPC gets nothing); then the progress marks of the other NPCs by the player's key bits as
// in the base. Not ready: eax is not set (0 here). eax: the last call's, the first NPC when
// pNPC is NULL or the first NPC, the NPC list after the loop.
INT_PTR CBasicQuest::UpdateHwanSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;   // eax not set
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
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
            return (INT_PTR)pFirst;
        if (!HasReward(pPlayer))
            return 0;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7 &&
        pPlayer->GetQuestStatus(m_dwID) != 8)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 6 && !m_bRetryAfterDrop)
        {
            pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
            pPlayer->SaveQuestNow(m_dwID);
            int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                           (BYTE)m_pCondition->m_dwPartyLevel);
            if (CanStart(pPlayer, pNPC, 1) && nGrade != 4 && m_apNPC[0])
            {
                IGObj* pFirst = m_apNPC[0];
                DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
                return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, dwKind, 1);
            }
        }
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    }
    sQuestNPCList* pList = m_pNPCList;
    if ((pList->m_dwFlags & 1) && pList->m_nCount == 1)
    {
        if (HasReward(pPlayer) &&
            !g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
            return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 2, 1);
    }
    if (HasReward(pPlayer))
    {
        if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[1]))
            pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    else if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
    {
        pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 2, 1);
    }
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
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

// sub_8F4C90 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_1_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_1_4, g_QNO_CH_HWAN_1_4, "QNO_CH_HWAN_1_4")

// vf55 (0x8F4D00; C141). The stores in the binary's order.
int CQNO_CH_HWAN_1_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_HWAN_1_3_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_SHAMAN";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_GENARAL_SW";
    m_vecMissionNPC.push_back(std::string("NPC_CH_GENARAL_SW"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_GENARAL_SW";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_1_4";
    pDeliver->m_by110 = 1;
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CH_HWAN_1_4_03";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CH_HWAN_1_4_05";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_GENARAL_SW_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_HWAN_1_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_HWAN_1_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_HWAN_1_4_03";
    m_pszTalkCannot = "SN_TALK_QNO_CH_HWAN_1_4_07";
    m_pszTalkFail = "SN_TALK_QNO_CH_HWAN_1_4_04";
    m_pszChatDeliver = "SN_TALK_QNO_CH_HWAN_1_4_06";
    return LoadReward(m_dwID, 0) != 0;
}
