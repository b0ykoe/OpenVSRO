#include "SR_GameServer/Quest/QNO_EU_EASTEU_12.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include "SR_GameServer/Quest/QNO_EU_EASTEU_11_1.h"
#include "SR_GameServer/Quest/QNO_EU_EASTEU_14_1.h"
#include "SR_GameServer/Quest/QNO_EU_EASTEU_17_1.h"
#include "SR_GameServer/Quest/QNO_EU_EASTEU_21.h"   // CQNO_EU_EASTEU_19 (slot 23, C131)
#include "SR_GameServer/Quest/QNO_EU_EASTEU_5.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_EASTEU_12.cpp: the quest objects of this .obj.

// sub_8AED10 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_12", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_12, g_QNO_EU_EASTEU_12, "QNO_EU_EASTEU_12")

// sub_8AEC40 (C126; slot 23 of CQNO_EU_EASTEU_5 and, by identical code folding, of
// CQNO_CA_GORIA_6 / CQNO_EU_EASTEU_11_1 / 14_1 / 17_1 / 19, whose classes get it with their
// chunks): the game day into the quest data of the player (saved), then the base slot. C127:
// the body is the static CQNO_EU_EASTEU_5::SaveGameDayEvent05 the folded slots forward to.
INT_PTR CQNO_EU_EASTEU_5::SaveGameDayEvent05(CBasicQuest* pQuest, IGObj* pObj, int nEvent,
                                             int nKind,
                                         IGObj* pPlayer)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(pQuest->m_dwID);
    if (pData)
    {
        pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(pQuest->m_dwID);
    }
    return pQuest->CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
}

INT_PTR CQNO_EU_EASTEU_5::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8AEC40: slot 23 of CQNO_EU_EASTEU_11_1 / 14_1 (C127; the same folded body).
INT_PTR CQNO_EU_EASTEU_11_1::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return CQNO_EU_EASTEU_5::SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

INT_PTR CQNO_EU_EASTEU_14_1::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return CQNO_EU_EASTEU_5::SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8AEC40: slot 23 of CQNO_EU_EASTEU_17_1 (C131; the same folded body).
INT_PTR CQNO_EU_EASTEU_17_1::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return CQNO_EU_EASTEU_5::SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8AEC40: slot 23 of CQNO_EU_EASTEU_19 (C131; the same folded body).
INT_PTR CQNO_EU_EASTEU_19::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return CQNO_EU_EASTEU_5::SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// vf55 (0x8AED80; C141). The stores in the binary's order.
int CQNO_EU_EASTEU_12::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 16;
    m_pCondition->m_nMinLevel = 6;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_ADVENTURER";
    m_vecMissionNPC.push_back(std::string("NPC_EU_ADVENTURER"));
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_EU_ADVENTURER";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_12";
    pDialog->m_by6A = 1;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_12_05";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_ADVENTURER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_12_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_12_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_12_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_12_04";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_12_06";
    return LoadReward(m_dwID, 0) != 0;
}
