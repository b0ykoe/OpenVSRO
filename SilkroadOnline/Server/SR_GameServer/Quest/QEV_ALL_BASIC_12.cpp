#include "SR_GameServer/Quest/QEV_ALL_BASIC_12.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

// QEV_ALL_BASIC_12.cpp: the quest objects of this .obj.

// sub_87C000 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QEV_ALL_BASIC_12", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQEV_ALL_BASIC_12, g_QEV_ALL_BASIC_12, "QEV_ALL_BASIC_12")

// sub_87B9F0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QEV_ALL_BASIC_11", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQEV_ALL_BASIC_11, g_QEV_ALL_BASIC_11, "QEV_ALL_BASIC_11")

// CQEV_ALL_BASIC_11::vf23 (0x87BF10; template Q002): slot 23 (OnEvent05).
QEV_ALL_BASIC_ONEVENT05(CQEV_ALL_BASIC_11, "SN_TALK_QEV_ALL_BASIC_11_03")

// CQEV_ALL_BASIC_11 slot 31 (sub_87BE20, folded; QEV_ALL_BASIC_12.cpp).
QEV_ALL_BASIC_ONEVENT11(CQEV_ALL_BASIC_11)

// CQEV_ALL_BASIC_12::vf23 (0x87C430; template Q002): slot 23 (OnEvent05).
QEV_ALL_BASIC_ONEVENT05(CQEV_ALL_BASIC_12, "SN_TALK_QEV_ALL_BASIC_12_03")

// CQEV_ALL_BASIC_12 slot 31 (sub_87BE20, folded; QEV_ALL_BASIC_12.cpp).
QEV_ALL_BASIC_ONEVENT11(CQEV_ALL_BASIC_12)

// sub_87BE20 (C134; slot 31 of CQEV_ALL_BASIC_1 .. 12, folded): see QuestTemplates.h.
int QEV_AllBasicTalkMenu(CBasicQuest* pQuest, IGObj* pPlayer)
{
    if (!pQuest->m_bReady)
        return 0;
    DWORD dwID = pQuest->m_dwID;
    DWORD bEnable = 0;
    if (pPlayer->GetQuestStatus(dwID) != 4)
    {
        if (pPlayer->GetQuestStatus(dwID) == 1 || pPlayer->GetQuestStatus(dwID) == 7 ||
            pPlayer->GetQuestStatus(dwID) == 8)
        {
            bEnable = 1;
        }
        else if (pPlayer->GetQuestStatus(dwID) == 6 && !pQuest->m_bRetryAfterDrop)
        {
            pPlayer->GetQuestData(dwID);
            pPlayer->UpdateQuestStatus(dwID, 4, 1, 1);
            pPlayer->SaveQuestNow(dwID);
            bEnable = 1;
        }
    }
    const char* pszName = g_pEventGameServer->GetQuestName(dwID);
    return pPlayer->EnableTalkMenuItem((DWORD_PTR)pszName, bEnable);
}

// CQEV_ALL_BASIC_11::vf55 (0x87BA60; template Q015, C136): SetupConfig (level 50).
QEV_ALL_BASIC_SETUP(CQEV_ALL_BASIC_11, "QEV_ALL_BASIC_11", 50)

// CQEV_ALL_BASIC_12::vf55 (0x87C070; template Q015, C136): SetupConfig (level 60).
QEV_ALL_BASIC_SETUP(CQEV_ALL_BASIC_12, "QEV_ALL_BASIC_12", 60)
