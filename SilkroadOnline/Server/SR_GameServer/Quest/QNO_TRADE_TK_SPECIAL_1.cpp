#include "SR_GameServer/Quest/QNO_TRADE_TK_SPECIAL_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QTradeSpecial.inl"

#include <vector>

#include "SR_GameServer/Quest/MissionBase.h"            // CMissionBase

// QNO_TRADE_TK_SPECIAL_1.cpp: the quest objects of this .obj and the slots of CQNO_TRADE_TK_SPECIAL_1 (C135: the template
// CQTradeSpecial<TQuest> instantiated with the quest's texts).

// sub_8CCB30 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TRADE_TK_SPECIAL_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TRADE_TK_SPECIAL_1, g_QNO_TRADE_TK_SPECIAL_1, "QNO_TRADE_TK_SPECIAL_1")

QTRADE_SPECIAL_TEXT(CQNO_TRADE_TK_SPECIAL_1, "QNO_TRADE_TK_SPECIAL_1", "NPC_TK_SPECIAL", "NPC_KT_SPECIAL",
                    "MOB_TK_EDIMMU_CLON", 60, FALSE)

// The template's members for this quest: vf55 0x8CCBA0, vf70 0x8CCED0, sub_8CD270 (TalkFirstNPC).
template class CQTradeSpecial<CQNO_TRADE_TK_SPECIAL_1>;

// CQNO_TRADE_TK_SPECIAL_1::vf22 (0x8CD1E0; template Q018): slot 22 (OnEvent01).
QUEST_TRADE_ONEVENT01(CQNO_TRADE_TK_SPECIAL_1)

// sub_8CC8D0 (CQTradeSpecialBase::TalkSecondNPC; the quest in esi; pNPC, event, kind, player):
// CBasicQuest::OnMissionTalk's deliver part without the NPC index and the pay flag: the first
// deliver mission (3) of m_vecMission (by the index of m_vecMissionHandler) whose NPC is pNPC
// gets the handler of the second NPC (m_adwNPCHandler01[1]) and its handler's event; a counted
// talk marks the quest started (saved), closes the menu, updates the spots and checks the
// completion (slot 69 with 0, 1); a talk not counted closes the menu and updates the spots
// unless the page is 10, 9 or 40. Then it returns. The binary returns void: eax is the last
// call's result here (0 when not ready or no mission matched: eax not set / the vector end).
INT_PTR CQTradeSpecialBase::TalkSecondNPC(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;   // eax not set
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    size_t nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DELIVER_ITEM)
            continue;
        CMissionBase* pHandler = *it;
        sQuestMission3* pMission = (sQuestMission3*)m_vecMission.at(nMission);
        if (g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                            pNPC->GetCodeName()))
            continue;
        pMission->m_adw93[10] = m_adwNPCHandler01[1];       // +0BB the NPC's handler
        if (pHandler->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer))
        {
            pData->m_bStarted = 1;
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            return CheckComplete(pPlayer, 0, 1, NULL, 0);
        }
        DWORD dwPage = pContext->m_dwPage;
        if (dwPage == 10 || dwPage == 9 || dwPage == 40)
            return (int)dwPage;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    return 0;       // eax: the vector end
}
