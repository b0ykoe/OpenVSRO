// QHwan16.inl: the members of CQHwan16<TQuest> (QHwan16.h), included by QNO_EU_HWAN_1_1.cpp
// (CQNO_CH_HWAN_1_6) and QNO_CH_HWAN_2_1.cpp (CQNO_EU_HWAN_1_6), which instantiate it for their
// class (C135). The addresses are in QHwan16.h.

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::DeliverTalkAt, GetMenuContext

// vf22 (sub_8F8610 / sub_90B7C0, folded with the HWAN_2_6 quests).
template <class TQuest>
INT_PTR CQHwan16<TQuest>::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::DeliverTalkAt(this, Text().pszSecondNPC, pNPC, nEvent, nKind, pPlayer);
}

// vf55. The stores in the binary's order: the deliver mission (kind 3) takes the item at the
// second NPC (the reward window flag m_by110), two talk pages (m_byBF 2: _06, then _08 with the
// answers _07 / _09).
template <class TQuest>
int CQHwan16<TQuest>::SetupConfig()
{
    const sQHwan16Text& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(t.pszPreQuest));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = t.nLevel;
    m_pCondition->m_nMinLevel = t.nLevel;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = t.pszFirstNPC;
    m_pNPCList->m_apszNPC[1] = t.pszSecondNPC;
    if (t.bEU)
        m_vecNPC2.push_back(std::string(t.pszSecondNPC));
    else
        m_vecMissionNPC.push_back(std::string(t.pszSecondNPC));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)t.pszSecondNPC;
    pDeliver->m_dw0D = (DWORD_PTR)t.pszContents;
    pDeliver->m_by110 = 1;
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)t.pszItem;
    pDeliver->m_adwC0[0] = (DWORD_PTR)t.apszTalk[6];
    pDeliver->m_adwC0[1] = (DWORD_PTR)t.apszTalk[8];
    pDeliver->m_adwC0[2] = (DWORD_PTR)t.apszTalk[8];
    pDeliver->m_adwC0[3] = (DWORD_PTR)t.apszTalk[8];
    if (t.bFifthTalk)
        pDeliver->m_adwC0[4] = (DWORD_PTR)t.apszTalk[8];
    pDeliver->m_byBF = 2;
    pDeliver->m_adwC0[10] = (DWORD_PTR)t.apszTalk[7];
    pDeliver->m_adwC0[11] = (DWORD_PTR)t.apszTalk[9];
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)t.pszFirstTitle;
    m_adwTalkMenuTitle[1] = (DWORD_PTR)t.pszSecondTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[2];
    m_pszTalkNoReward = t.apszTalk[3];
    m_pszTalkCannot = t.apszTalk[4];
    m_pszTalkFail = t.apszTalk[5];
    m_pszChatDeliver = t.apszTalk[10];
    return LoadReward(m_dwID, 0) != 0;
}

// vf103 (pMission, pNPC, event, kind, player). CMissionDeliverItem::OnEvent01 with these
// changes: the menus carry m_dwID and the second NPC's handler m_adwNPCHandler01[1] (the
// inventory-full page: the mission's m_dw04 and, CH, the same handler, EU the mission's
// m_adw93[10]; from the asm); kind 0 has no reward-window branch; kind 2 has only the page 40
// flow (another page: 21): past the last page (page 20) a mission without m_dw10C ends at once;
// else the free slots are tested, the items of list 1 taken (m_dw111), nothing given, the quest
// data m_bStarted 2 (saved), the completion checked (slot 69 with 0), the pay step 1 (saved) and
// the quest paid at pNPC (slot 65 with 1: COMMON_END, the menu closed, the spots; else the pay
// log); then the Hwan level is updated (slot 197 with dwHwanLevel), the menu closed and 1
// returned.
template <class TQuest>
int CQHwan16<TQuest>::DeliverTalk(sQuestMission3* pMission, IGObj* pNPC, int /*nEvent*/,
                                  int nKind, IGObj* pPlayer)
{
    sQuestMission3* p = pMission;
    if (pPlayer->GetQuestStatus(p->m_dw04) == 4)
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, p->m_dw04);
    if (!pData)
        return 0;
    if (p->GetServer()->CompareText(pNPC->GetCodeName(), (const char*)p->m_dw15))
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    DWORD dwResult = 1;
    if (nKind == 0)
    {
        for (int i = 0; i < p->m_by19; ++i)
        {
            if (pPlayer->InquireSameItem(0, p->m_adw42[i], 2, 0, 1) < (int)p->m_adw1A[i])
                dwResult = 0;
        }
        for (int i = 0; i < p->m_by6A; ++i)
        {
            if (pPlayer->InquireSameItem(0, p->m_adw93[i], 2, 0, 1) == (int)p->m_adw6B[i])
                dwResult = 0;
        }
        if (pData->m_bStarted == 1 && dwResult)
        {
            pMenu->m_dwPage = 10;
            const char* apszAnswer[2] = { "SN_TALK_COMMON_OK", "SN_TALK_COMMON_REWARD" };
            if (p->m_byBF)
            {
                pMenu->m_dwPage = 40;
                pMenu->m_by00 = 1;
                pPlayer->ShowMenu(m_dwID, 4, p->m_adwC0[0], (DWORD_PTR)&p->m_adwC0[10], 1,
                                  m_adwNPCHandler01[1], 0, 0);
                return 0;
            }
            // two answers, the count pushed is 1
            pPlayer->ShowMenu(m_dwID, 4, p->m_adwC0[0], (DWORD_PTR)apszAnswer, 1,
                              m_adwNPCHandler01[1], 0, 0);
        }
        else
        {
            pMenu->m_dwPage = 9;
            const char* pszOK = "SN_TALK_COMMON_OK";
            pPlayer->ShowMenu(m_dwID, 4, p->m_adwC0[1], (DWORD_PTR)&pszOK, 1,
                              m_adwNPCHandler01[1], 0, 0);
        }
        return 0;
    }
    if (nKind != 2)
        return 0;
    if (pMenu->m_dwPage != 40)
    {
        pMenu->m_dwPage = 21;
        return 0;
    }
    BYTE byPage = pMenu->m_by00;
    if (byPage != p->m_byBF)
    {
        if (byPage >= p->m_byBF)
        {
            BSAssertFail();
            return 0;
        }
        ++byPage;
        pMenu->m_by00 = byPage;
        pMenu->m_dwPage = 40;
        pPlayer->ShowMenu(m_dwID, 4, p->m_adwC0[byPage], (DWORD_PTR)&p->m_adwC0[9 + byPage],
                          1, m_adwNPCHandler01[1], 0, 0);
        return 0;
    }
    pMenu->m_dwPage = 20;
    if (p->m_dw10C)
    {
        dwResult = 0;
        if ((int)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) <
                (int)p->m_by6A - (int)p->m_by19 &&
            p->m_adwC0[2])
        {
            pMenu->m_dwPage = 9;
            const char* pszOK = "SN_TALK_COMMON_OK";
            DWORD_PTR dwHandler = Text().bMissionHandler ? p->m_adw93[10] : m_adwNPCHandler01[1];
            pPlayer->ShowMenu(p->m_dw04, 4, p->m_adwC0[2], (DWORD_PTR)&pszOK, 1, dwHandler,
                              0, 0);
            return 0;
        }
        pMenu->m_dwPage = 20;
        if (p->m_dw111)
        {
            // the binary also keeps each count in a local array nobody reads
            for (int i = 0; i < p->m_by19; ++i)
            {
                int nHave = pPlayer->InquireSameItem(0, p->m_adw42[i], 0, 0, 1);
                pPlayer->DelItem_EXT(0, (BYTE)nHave, p->m_adw1A[i], (DWORD_PTR)&dwResult, 0,
                                     0);
                if ((WORD)dwResult != 1)
                {
                    pData->m_bStarted = 1;
                    return 0;
                }
            }
        }
        pData->m_bStarted = 2;
        pPlayer->SaveQuestNow(m_dwID);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (PayQuest(pPlayer, pNPC, 1))
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        else
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
    }
    pPlayer->UpdateHwanLevel(Text().dwHwanLevel);
    pPlayer->TerminateMenu();
    return 1;
}
