#include "SR_GameServer/Quest/QNO_RM_ARCHEMY_8.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

#include "SR_GameServer/Quest/QArchemy.inl"

// QNO_RM_ARCHEMY_8.cpp: the quest objects of QNO_RM_ARCHEMY_4 .. QNO_RM_ARCHEMY_8.

// The dynamic initializers: CBasicQuest::ctor with the code name, then the vftable of the class.
// sub_910B40
CQNO_RM_ARCHEMY_4 g_QNO_RM_ARCHEMY_4("QNO_RM_ARCHEMY_4");
// sub_9113D0
CQNO_RM_ARCHEMY_5 g_QNO_RM_ARCHEMY_5("QNO_RM_ARCHEMY_5");
// sub_911C60
CQNO_RM_ARCHEMY_6 g_QNO_RM_ARCHEMY_6("QNO_RM_ARCHEMY_6");
// sub_9124F0
CQNO_RM_ARCHEMY_7 g_QNO_RM_ARCHEMY_7("QNO_RM_ARCHEMY_7");
// sub_912D80
CQNO_RM_ARCHEMY_8 g_QNO_RM_ARCHEMY_8("QNO_RM_ARCHEMY_8");

// CQNO_RM_ARCHEMY_4::vf55 (0x910BB0; template Q005): SetupConfig.
QUEST_SETUP_GATHER_AT_NPC(CQNO_RM_ARCHEMY_4, "QNO_RM_ARCHEMY_4", "ITEM_QNO_RM_ARCHEMY_4", "NPC_KT_MANAGER", "MOB_RM_ROC", 3)

// CQNO_RM_ARCHEMY_5::vf55 (0x911440; template Q005): SetupConfig.
QUEST_SETUP_GATHER_AT_NPC(CQNO_RM_ARCHEMY_5, "QNO_RM_ARCHEMY_5", "ITEM_QNO_RM_ARCHEMY_5", "NPC_KT_MANAGER", "MOB_RM_ROC", 3)

// CQNO_RM_ARCHEMY_6::vf55 (0x911CD0; template Q005): SetupConfig.
QUEST_SETUP_GATHER_AT_NPC(CQNO_RM_ARCHEMY_6, "QNO_RM_ARCHEMY_6", "ITEM_QNO_RM_ARCHEMY_6", "NPC_KT_MANAGER", "MOB_RM_ROC", 3)

// CQNO_RM_ARCHEMY_7::vf55 (0x912560; template Q005): SetupConfig.
QUEST_SETUP_GATHER_AT_NPC(CQNO_RM_ARCHEMY_7, "QNO_RM_ARCHEMY_7", "ITEM_QNO_RM_ARCHEMY_7", "NPC_KT_MANAGER", "MOB_RM_ROC", 3)

// CQNO_RM_ARCHEMY_8::vf55 (0x912DF0; template Q005): SetupConfig.
QUEST_SETUP_GATHER_AT_NPC(CQNO_RM_ARCHEMY_8, "QNO_RM_ARCHEMY_8", "ITEM_QNO_RM_ARCHEMY_8", "NPC_KT_MANAGER", "MOB_RM_ROC", 3)

// sub_9108B0 (C136; slot 63 of the MEETROC_ECT / ARCHEMY quests, folded; nArg is not read): the
// quest data asked (not read); a ready quest unregisters the player handlers of the time limit
// (m_nTimeLimit above 0: the event 14 one), of event 17 (m_bEvent17), of the event 24 timer
// (m_byTimerKind: the same DWORD, when set) and of every gather mission (kind 1: the events 4,
// 9, 15, 21, 32, 33, 59); another mission kind asserts and the loop goes on. Then the
// achievement (m_byCountAchievement), status 6 (flag 1), saved, logged 202 and the quest block
// reset (slot 165, void: eax 0 here).
int CBasicQuest::DropGatherQuest(IGObj* pPlayer, int /*nArg*/)
{
    pPlayer->GetQuestData(m_dwID);
    if (m_bReady)
    {
        sBasicQuestHandlers* pHandlers =
            (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
        if (m_pCondition->m_nTimeLimit > 0)
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent14);
        if (m_bEvent17)
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent17);
        if (m_pCondition->m_byTimerKind && pHandlers->m_dwEvent14)
            pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent14);
        for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
             it != m_vecMission.end(); ++it)
        {
            if ((*it)->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER)
            {
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent09);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent15);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent21);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent32);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent33);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent59);
            }
            else
            {
                BSAssertFail();
            }
        }
    }
    if (m_pCondition->m_byCountAchievement == 1)
        pPlayer->AddQuestAchievementCount(m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 6, 0, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    pPlayer->ResetQuestBlock();
    return 0;   // the binary returns slot 165's eax (void)
}

// The pay item of CQArchemy<CQNO_RM_ARCHEMY_4> (C140 porter).
const char* const CQNO_RM_ARCHEMY_4::s_pszItem = "ITEM_QNO_RM_ARCHEMY_4";

// CQNO_RM_ARCHEMY_4::vf22 (0x910E40) and slot 63 (sub_9108B0): QArchemy.inl.
template class CQArchemy<CQNO_RM_ARCHEMY_4>;

// The pay item of CQArchemy<CQNO_RM_ARCHEMY_5> (C140 porter).
const char* const CQNO_RM_ARCHEMY_5::s_pszItem = "ITEM_QNO_RM_ARCHEMY_5";

// CQNO_RM_ARCHEMY_5::vf22 (0x9116D0) and slot 63 (sub_9108B0): QArchemy.inl.
template class CQArchemy<CQNO_RM_ARCHEMY_5>;

// The pay item of CQArchemy<CQNO_RM_ARCHEMY_6> (C140 porter).
const char* const CQNO_RM_ARCHEMY_6::s_pszItem = "ITEM_QNO_RM_ARCHEMY_6";

// CQNO_RM_ARCHEMY_6::vf22 (0x911F60) and slot 63 (sub_9108B0): QArchemy.inl.
template class CQArchemy<CQNO_RM_ARCHEMY_6>;

// The pay item of CQArchemy<CQNO_RM_ARCHEMY_7> (C140 porter).
const char* const CQNO_RM_ARCHEMY_7::s_pszItem = "ITEM_QNO_RM_ARCHEMY_7";

// CQNO_RM_ARCHEMY_7::vf22 (0x9127F0) and slot 63 (sub_9108B0): QArchemy.inl.
template class CQArchemy<CQNO_RM_ARCHEMY_7>;

// The pay item of CQArchemy<CQNO_RM_ARCHEMY_8> (C140 porter).
const char* const CQNO_RM_ARCHEMY_8::s_pszItem = "ITEM_QNO_RM_ARCHEMY_8";

// CQNO_RM_ARCHEMY_8::vf22 (0x913080) and slot 63 (sub_9108B0): QArchemy.inl.
template class CQArchemy<CQNO_RM_ARCHEMY_8>;
