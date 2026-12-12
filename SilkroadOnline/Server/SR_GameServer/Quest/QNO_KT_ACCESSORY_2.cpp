#include "SR_GameServer/Quest/QNO_KT_ACCESSORY_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::PlainTalk

// QNO_KT_ACCESSORY_2.cpp: the quest objects of this .obj, CQNO_KT_ACCESSORY_2's slots and the
// folded slot 22 QuestScript::PlainTalk (C137).

// sub_8A58F0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_KT_ACCESSORY_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_KT_ACCESSORY_2, g_QNO_KT_ACCESSORY_2, "QNO_KT_ACCESSORY_2")

// vf55 (0x8A5960). The stores in the binary's order; the reward (slot 95 with 0).
int CQNO_KT_ACCESSORY_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_KT_ACCESSORY_1"));
    m_abPreQuestCount[0] = 3;
    m_vecFinishedQuest.push_back(std::string("QNO_KT_SMITH_2"));
    m_vecFinishedQuest.push_back(std::string("QNO_KT_SMITH_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 68;
    m_pCondition->m_nMinLevel = 55;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_KT_ACCESSORY";
    m_vecNPC2.push_back(std::string("NPC_KT_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_afDropRatio[1] = 20.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_KT_ACCESSORY";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_KT_ACCESSORY_2";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TK_DEVILEYE_CLON";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_TK_DEVILEYE";
    pGather->m_nItemNeed = 100;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_KT_SMITH_2_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_KT_ACCESSORY_QS";
    m_pszTalkProgress = "SN_TALK_QNO_KT_ACCESSORY_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_KT_ACCESSORY_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_KT_ACCESSORY_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_KT_ACCESSORY_2_04";
    m_pszTalkReward = "SN_TALK_QNO_KT_ACCESSORY_2_05";
    m_pszChatComplete = "SN_TALK_QNO_KT_ACCESSORY_2_06";
    return LoadReward(m_dwID, 0) != 0;
}

// sub_8A5CA0 (slot 22).
INT_PTR CQNO_KT_ACCESSORY_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::PlainTalk(this, pNPC, nKind, pPlayer);
}

// sub_8A5CA0 (from the asm; pNPC, the answer kind, player). One NPC (handler 0). Kind 0: status
// 4: a used-up repeat count (m_nRepeatMax > 0, m_nRepeatLeft 0) shows m_pszTalkRepeat (page
// 2), else m_pszTalkProgress with accept / deny (page 1); running (1 / 7 / 8): the first talk
// only sets the data +0 to 1, closes the menu and updates the spots; later without a reward
// (slot 59) m_pszTalkCannot (page 0); with one pay step 1, saved, then the reward window
// m_pszTalkReward (page 3) or, when slot 66 fails, m_pszTalkFail (page 0); status 2: the reward
// window (page 3). Kind 1: the spots (the menu stays). Kind 2, status 4: page 1 (page 2 first):
// the accept starts the quest when PrepareQuestData gives 1 (slot 61, m_pszTalkAccept; another
// result returns), the deny shows m_pszTalkNoReward; page 2 closes the menu and updates the
// spots. Kind 2, another status: page 3 pays (pay step 1, saved, slot 65 with 1; the logs of
// QuestScript::PayAndTakeItems); then the menu closed, COMMON_END after a pay (m_dw48C) and the
// spots. The binary keeps the pay flag in the player argument's slot. It returns void: eax is
// the last call's result here (0 otherwise).
INT_PTR QuestScript::PlainTalk(CBasicQuest* pQuest, IGObj* pNPC, int nKind, IGObj* pPlayer)
{
    if (!pQuest->m_bReady)
        return 0;
    DWORD dwID = pQuest->m_dwID;
    sQuestMenuContext* pMenu = GetMenuContext(pPlayer);
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
    DWORD_PTR dwHandler = pQuest->m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(dwID) == 4)
        {
            sQuestCondition* pCond = pQuest->m_pCondition;
            if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
            {
                pMenu->m_dwPage = 2;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkRepeat, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            }
            pMenu->m_dwPage = 1;
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkProgress, &pQuest->m_apszAnswer[1], 2,
                            dwHandler);
        }
        if (IsInProgress(pPlayer, dwID))
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return pQuest->UpdateSpots(pPlayer, pNPC);
            }
            if (!pQuest->HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkCannot, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(dwID);
            if (!pQuest->CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkFail, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return pQuest->UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(dwID) == 4)
    {
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkNoReward, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            int nPrepared = pPlayer->PrepareQuestData(dwID, 0, 0);
            if (nPrepared != 1)
                return nPrepared;
            pQuest->StartQuest(pPlayer);
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkAccept, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return pQuest->UpdateSpots(pPlayer, pNPC);
    }
    BOOL bPaid = FALSE;
    if (pMenu->m_dwPage == 3)
    {
        sBasicQuestData* pPay = GetQuestData<sBasicQuestData>(pPlayer, dwID);
        if (!pPay)
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
        }
        else
        {
            pPay->m_byPayStep = 1;
            pPlayer->SaveQuestNow(dwID);
            if (pQuest->PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && pQuest->m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return pQuest->UpdateSpots(pPlayer, pNPC);
}
