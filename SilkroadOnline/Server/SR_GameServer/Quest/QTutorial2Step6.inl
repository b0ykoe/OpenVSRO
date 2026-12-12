// QTutorial2Step6.inl: the members of CQTutorial2Step6<TQuest> (QTutorial2Step6.h), included by
// QTUTORIAL2_EU_6.cpp, which instantiates it for CQTUTORIAL2_CH_6 and CQTUTORIAL2_EU_6 (C133:
// the CQTUTORIAL2_CH_6 bodies of C125 with the texts of the quest). The addresses: CH_6 / EU_6
// slot 22 0x889730 / 0x88A970, 51 0x889690 / 0x88A690, 55 0x888F40 / 0x889E30, 58 0x8895D0 /
// 0x88A610, 67 0x8891D0 / 0x88A0D0, GiveArmor sub_8893E0 / sub_88A2E0; folded: 61 sub_889650,
// 62 sub_889590, 63 sub_88A5C0, 66 sub_88A490.

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, GiveSlotReward

namespace
{

inline sBasicQuestData* Step6QuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline sBasicQuestHandlers* Step6Handlers(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
}

// IGObj::ShowMenu (kind 4) with the answers and the NPC handler.
inline int ShowStep6Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                         const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

}  // namespace

// vf55. The stores in the binary's order.
template <class TQuest>
int CQTutorial2Step6<TQuest>::SetupConfig()
{
    const sQTutorial2Step6Text& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(t.pszPreQuest));
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = t.byCountry;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = t.pszNPC;
    m_vecNPC2.push_back(std::string(t.pszNPC));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw11 = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)t.pszContents;
    pMission->m_dw15 = (DWORD_PTR)t.pszNPC;
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)t.apszMissionTalk[0];
    pMission->m_adw1E[1] = (DWORD_PTR)t.apszMissionTalk[1];
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)t.pszTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[2];
    m_pszTalkNoReward = t.apszTalk[3];
    m_pszTalkCannot = t.apszTalk[10];
    m_pszTalkFail = t.pszTalkFail;
    m_pszTalkReward = t.apszTalk[4];
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 1100;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}

// GiveArmor (group Q058).
template <class TQuest>
BOOL CQTutorial2Step6<TQuest>::GiveArmor(DWORD* pdwResult, IGObj* pPlayer)
{
    const sQTutorial2Step6Text& t = Text();
    BYTE byArmor = pPlayer->GetCurArmorType(0);
    int nType = byArmor == t.byClothes ? 0 : byArmor == t.byLight ? 1 : 2;
    const char* const* ppszPair = NULL;
    if (pPlayer->GetGender())
    {
        if (pPlayer->GetGender() == 1)
            ppszPair = t.apszArmor[1][nType];
    }
    else
    {
        ppszPair = t.apszArmor[0][nType];
    }
    if (ppszPair)
    {
        // Both results go to the same DWORD; only the second one is checked.
        pPlayer->AddItem_EXT(0, ppszPair[0], 1, pdwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        pPlayer->AddItem_EXT(0, ppszPair[1], 1, pdwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    }
    return (WORD)*pdwResult == 1;
}

// vf67 (group Q016)
template <class TQuest>
int CQTutorial2Step6<TQuest>::GiveReward(IGObj* pPlayer, IGObj* pNPC)
{
    return QuestScript::GiveSlotReward(this, pPlayer, pNPC, &CQTutorial2Step6<TQuest>::GiveArmor);
}

// sub_889590 (slot 62; both quests)
template <class TQuest>
int CQTutorial2Step6<TQuest>::CloseQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = Step6Handlers(pPlayer, m_dwID);
    pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent40);
    return CBasicQuest::CloseQuest(pPlayer);
}

// vf58 (group Q059)
template <class TQuest>
int CQTutorial2Step6<TQuest>::ResumeQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = Step6Handlers(pPlayer, m_dwID);
    pHandlers->m_dwEvent40 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 40);
    int nResult = CBasicQuest::ResumeQuest(pPlayer);
    if (HasReward(pPlayer))
        pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)Text().pszContents, 1, 1,
                                           0, 0, 0, 2);
    return nResult;
}

// sub_889650 (slot 61; both quests)
template <class TQuest>
int CQTutorial2Step6<TQuest>::StartQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = Step6Handlers(pPlayer, m_dwID);
    pHandlers->m_dwEvent40 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 40);
    return CBasicQuest::StartQuest(pPlayer);
}

// vf51 (group Q060; event 40: the player = pPlayer). 0 without quest data.
template <class TQuest>
INT_PTR CQTutorial2Step6<TQuest>::OnEvent40(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                        IGObj* /*pOther*/)
{
    DWORD dwRefObjID = g_pEventGameServer->GetRefObjIDByCodeName(m_pNPCList->m_apszNPC[0]);
    CGObjChar* pNPC = g_pEventGameServer->FindObject(dwRefObjID);
    sBasicQuestData* pData = Step6QuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    pData->m_byMissionMask = 1;
    pData->m_w0A = 1;
    pData->m_byRewardKey = 1;
    pPlayer->SaveQuestNow(m_dwID);
    pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)Text().pszContents, 1, 1, 0,
                                       0, 0, 0);
    return UpdateSpots(pPlayer, (IGObj*)pNPC);
}

// vf22 (group Q061; pNPC, event, the answer kind, player). As CQTUTORIAL2_CH_2::OnEvent01
// without the mission talk (slot 85) and with other conditions on the accept (a free slot, an
// equipped weapon) and the reward page (armour worn). A quest that is not ready or a kind other
// than 0 .. 2 returns the binary's leftover eax (0 here). The binary keeps the quest data and
// the paid flag in the argument slot of the player, and the weapon type outputs in the slots of
// the kind and the player.
template <class TQuest>
INT_PTR CQTutorial2Step6<TQuest>::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    const sQTutorial2Step6Text& t = Text();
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
    if (m_pNPCList->m_nCount <= 0)
        nNPC = 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[nNPC];
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = Step6QuestData(pPlayer, m_dwID);
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (pMenu->m_dwPage != 1)
            {
                if (pMenu->m_dwPage != 2)
                    return 0;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                     dwHandler);
            DWORD dwSlot = 0;
            if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot) < 1)
                return ShowStep6Menu(pPlayer, m_dwID, t.apszTalk[7], &m_apszAnswer[0], 1,
                                     dwHandler);
            DWORD dwWeapon = 0;
            DWORD dwWeaponIndex = 0;
            pPlayer->GetEquipedWeaponType((DWORD_PTR)&dwWeapon,
                                          (DWORD_PTR)&dwWeaponIndex);
            if (!dwWeaponIndex)
                return ShowStep6Menu(pPlayer, m_dwID, t.apszTalk[9], &m_apszAnswer[0], 1,
                                     dwHandler);
            TQuest::GiveWeapon(pPlayer);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        }
        BOOL bPaid = FALSE;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 0)
        {
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        else if (dwPage == 2)
        {
            if (m_pszChatDeliver)
                pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        else if (dwPage == 3)
        {
            sBasicQuestData* pPayData = Step6QuestData(pPlayer, m_dwID);
            if (pPayData)
            {
                pPayData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (PayQuest(pPlayer, pNPC, 1))
                    bPaid = TRUE;
                else
                    g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                            m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
            else
            {
                g_pEventGameServer->Log(0x2000000,
                                        "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
        }
        pPlayer->TerminateMenu();
        if (bPaid && m_dw48C)
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
        {
            pMenu->m_dwPage = 2;
            return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2, dwHandler);
        return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        if (!HasReward(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
        }
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!CanPayQuest(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        if (!pPlayer->GetCurArmorType(0))
        {
            pMenu->m_dwPage = 0;
            return ShowStep6Menu(pPlayer, m_dwID, t.apszTalk[8], &m_apszAnswer[0], 1, dwHandler);
        }
        int nResult = ShowStep6Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1,
                                    dwHandler);
        pMenu->m_dwPage = 3;
        return nResult;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return ShowStep6Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
}

// sub_88A490 (slot 66; both quests)
template <class TQuest>
int CQTutorial2Step6<TQuest>::CanPayQuest(IGObj* pPlayer)
{
    return QuestScript::CanPaySlotReward(this, pPlayer, 2);
}

// sub_88A5C0 (slot 63; both quests)
template <class TQuest>
INT_PTR CQTutorial2Step6<TQuest>::DropQuest(IGObj* pPlayer, int nArg)
{
    sBasicQuestHandlers* pHandlers = Step6Handlers(pPlayer, m_dwID);
    if (m_bReady)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent40);
    return CBasicQuest::DropQuest(pPlayer, nArg);
}
