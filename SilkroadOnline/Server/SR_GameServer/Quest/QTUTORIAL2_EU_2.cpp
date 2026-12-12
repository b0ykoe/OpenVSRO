#include "SR_GameServer/Quest/QTUTORIAL2_EU_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QTUTORIAL2_CH_2.h"     // CQTUTORIAL2_CH_2 (slot 61, C125)
#include "SR_GameServer/GObj.h"

#include "BSLib/BSDebug.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, InquireItem

// QTUTORIAL2_EU_2.cpp: the quest objects of this .obj.

// sub_884710 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_EU_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_EU_2, g_QTUTORIAL2_EU_2, "QTUTORIAL2_EU_2")

// The texts of the quest (sQTutorial2Step2Text).
const sQTutorial2Step2Text CQTUTORIAL2_EU_2::s_Text =
{
    "QTUTORIAL2_EU_2",
    "QTUTORIAL2_EU_1",
    "QTUTORIAL2_EU_3",
    "ITEM_EU_NECKLACE_01_A",
    "SN_CON_QTUTORIAL2_EU_2",
    "NPC_EU_ADVICE3",
    "NPC_EU_ACCESSORY",
    "SN_NPC_EU_ADVICE3_QS",
    "SN_NPC_EU_ACCESSORY_QS",
    {
        NULL,
        "SN_TALK_QTUTORIAL2_EU_2_01",
        "SN_TALK_QTUTORIAL2_EU_2_02",
        "SN_TALK_QTUTORIAL2_EU_2_03",
        "SN_TALK_QTUTORIAL2_EU_2_04",
        NULL,
        NULL,
        "SN_TALK_QTUTORIAL2_EU_2_07",
        "SN_TALK_QTUTORIAL2_EU_2_08",
        "SN_TALK_QTUTORIAL2_EU_2_09",
    },
    {
        NULL,
        "SN_TALK_QTUTORIAL2_EU_3_01",
        "SN_TALK_QTUTORIAL2_EU_3_02",
        NULL,
        NULL,
        NULL,
        "SN_TALK_QTUTORIAL2_EU_3_06",
    },
    1,
};

// vf55 (0x884780)
int CQTUTORIAL2_EU_2::SetupConfig()
{
    return SetupConfigText(s_Text);
}

// vf58 (0x8849D0)
int CQTUTORIAL2_EU_2::ResumeQuest(IGObj* pPlayer)
{
    return ResumeQuestText(pPlayer, s_Text);
}

// vf50 (0x884A90)
INT_PTR CQTUTORIAL2_EU_2::OnEvent39(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pItem)
{
    return OnEvent39Text(pPlayer, pItem, s_Text);
}

// vf85 (0x884B70)
int CQTUTORIAL2_EU_2::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return OnMissionTalkText(pNPC, nEvent, nKind, pPlayer, s_Text);
}

// sub_884A50 (C125; CQTUTORIAL2_CH_2 slot 61, also CQTUTORIAL2_EU_2's): the event 39 handler
// into the volatile quest data, then CBasicQuest::StartQuest.
int CQTUTORIAL2_CH_2::StartQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    pHandlers->m_dwEvent39 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 39);
    return CBasicQuest::StartQuest(pPlayer);
}

// ---------------------------------------------------------------------------------------------
// sub_8850D0 (C134): CQTUTORIAL2_CH_2::TalkDialogMission (checked in the asm; called by the slots 85 of
// QTUTORIAL2_CH_2 and QTUTORIAL2_EU_2): sub_87D910's pages; the mission without pages needs
// ITEM_ETC_HP_POTION_01 (InquireSameItem 0, -1 not 255; else its "not yet" text with OK from
// quest ID 0, page 9) and the quest's CanPayQuest (else its fail text, page 9) before the
// REWARD page (10).
int CQTUTORIAL2_CH_2::TalkDialogMission(IGObj* pPlayer, sQuestMission6* pMission,
                                CQTUTORIAL2_CH_2* pQuest,
                                CMissionBase* pHandler, IGObj* pNPC, int nKind)
{
    Quest::CGameServer* pServer = pMission->GetServer();
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(pMission->m_dw04);
    if (!pData)
        return 0;
    if (pMission->m_adw6F[3])
    {
        BOOL bFound = FALSE;
        for (int i = 0; i < 10; ++i)
        {
            const char* pszName = (const char*)pMission->m_adw6F[4 + i];
            if (pszName && !pServer->CompareText(pNPC->GetCodeName(), pszName))
                bFound = TRUE;
        }
        if (!bFound)
            return 0;
    }
    else if (pServer->CompareText(pNPC->GetCodeName(), (const char*)pMission->m_dw15))
    {
        return 0;
    }
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    const char* pszOK = "SN_TALK_COMMON_OK";
    if (nKind == 0)
    {
        if (!((BYTE)(1 << pMission->m_by08) & pData->m_byMissionMask) || pData->m_w0A != 1)
        {
            pMenu->m_dwPage = 9;
            pPlayer->ShowMenu(pMission->m_dw04, 4, pMission->m_adw1E[1], (DWORD_PTR)&pszOK, 1,
                              pMission->m_dw19, 0, 0);
            return 0;
        }
        const char* pszReward = "SN_TALK_COMMON_REWARD";
        const char* const* ppszAnswer;
        if (pMission->m_by1D)
        {
            pMenu->m_dwPage = 40;
            pMenu->m_by00 = 1;
            ppszAnswer = (const char* const*)&pMission->m_adw1E[10];
        }
        else
        {
            if (QuestScript::InquireItem(pPlayer, "ITEM_ETC_HP_POTION_01", 0, (DWORD)-1) == 0xFF)
            {
                pPlayer->ShowMenu(0, 4, pMission->m_adw1E[1], (DWORD_PTR)&pszOK, 1,
                                  pMission->m_dw19, 0, 0);
                pMenu->m_dwPage = 9;
                return 0;
            }
            if (!pQuest->CanPayQuest(pPlayer))
            {
                pPlayer->ShowMenu(0, 4, (DWORD_PTR)pQuest->m_pszTalkFail,
                                  (DWORD_PTR)pQuest->m_apszAnswer, 1, pMission->m_dw19, 0, 0);
                pMenu->m_dwPage = 9;
                return 0;
            }
            pMenu->m_dwPage = 10;
            ppszAnswer = &pszReward;
        }
        pPlayer->ShowMenu(0, 4, pMission->m_adw1E[0], (DWORD_PTR)ppszAnswer, 1,
                          pMission->m_dw19, 0, 0);
        return 0;
    }
    if (nKind != 2)
        return 0;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 40)
    {
        BYTE byPage = pMenu->m_by00;
        BYTE byCount = pMission->m_by1D;
        if (byPage == byCount)
        {
            pMenu->m_dwPage = 10;
            pPlayer->ShowMenu(0, 4, pMission->m_adw1E[byPage + 1], (DWORD_PTR)&pszOK, 1,
                              pMission->m_dw19, 0, 0);
            return 0;
        }
        if (byPage >= byCount)
        {
            BSAssertFail();
            return 0;
        }
        pMenu->m_by00 = byPage + 1;
        pMenu->m_dwPage = 40;
        pPlayer->ShowMenu(0, 4, pMission->m_adw1E[byPage + 1],
                          (DWORD_PTR)&pMission->m_adw1E[10 + byPage], 1, pMission->m_dw19, 0, 0);
        return 0;
    }
    if (dwPage == 10)
    {
        pMenu->m_dwPage = 20;
        if (pMission->m_dw6B)
        {
            pData->m_bStarted = 2;
            pData->m_byMissionMask &= (BYTE)~(1 << pMission->m_by08);
            pPlayer->SaveQuestNow(pMission->m_dw04);
            pHandler->UpdateContents(pMission, pPlayer, 0, 0, 0);
        }
        return 1;
    }
    pMenu->m_dwPage = 21;
    return 0;
}
