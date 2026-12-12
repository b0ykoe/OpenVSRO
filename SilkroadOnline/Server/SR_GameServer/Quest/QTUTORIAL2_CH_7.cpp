#include "SR_GameServer/Quest/QTUTORIAL2_CH_7.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QTUTORIAL2_CH_7.cpp: the quest objects of this .obj.

// sub_882380 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_CH_7", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_CH_7, g_QTUTORIAL2_CH_7, "QTUTORIAL2_CH_7")

// vf55: the previous step QTUTORIAL2_CH_6, country 0, level 1 (no party level), the general,
// the dialog mission at NPC_CH_SOLDIER_SO1 with the CH_1 texts (no m_dw11 store), the progress
// text and a reward without exp.
int CQTUTORIAL2_CH_7::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QTUTORIAL2_CH_6"));
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = 0;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL";
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL"));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QTUTORIAL2_CH_1";
    pMission->m_dw15 = (DWORD_PTR)"NPC_CH_SOLDIER_SO1";
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_CH_1_05";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_CH_1_06";
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_pszTalkProgress = "SN_TALK_QTUTORIAL2_CH_7_01";
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 0;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}

// sub_882650 (checked in the asm). The NPC index is the count when the NPC is none of the
// list's (as CBasicQuest::OnEvent01); the menu context and the quest data are read and not
// used. eax: the last call's result; 0 when the quest is not ready (the binary leaves the
// caller's eax).
INT_PTR CQTutorial2Step7::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    int nNPC = 0;
    for (; nNPC < m_pNPCList->m_nCount; ++nNPC)
    {
        const char* pszName = m_pNPCList->m_apszNPC[nNPC];
        const char* pszCode = pNPC->GetCodeName();
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode, lstrlenA(pszCode),
                           pszName, lstrlenA(pszName)) == CSTR_EQUAL)
            break;
    }
    pPlayer->GetMenuContext();
    pPlayer->GetQuestData(m_dwID);
    if (nKind)
    {
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkProgress,
                             (DWORD_PTR)&m_apszAnswer[0], 1, m_adwNPCHandler01[nNPC], 0, 0);
}

// sub_888620. eax: UnregisterSpotByQuest's; 0 when not ready (the binary: the caller's eax).
INT_PTR CQTutorial2Step7::UpdateSpots(IGObj* pPlayer, IGObj* /*pNPC*/)
{
    if (!m_bReady)
        return 0;
    return pPlayer->UnregisterSpotByQuest(m_dwID);
}
