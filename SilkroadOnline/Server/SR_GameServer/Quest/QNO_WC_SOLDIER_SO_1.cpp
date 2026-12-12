#include "SR_GameServer/Quest/QNO_WC_SOLDIER_SO_1.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataQuest.h"          // CReferenceData::FindQuestReward
#include "ServerCommon/ReferenceData.h"         // RefQuestReward
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward

// QNO_WC_SOLDIER_SO_1.cpp: the quest object of QNO_WC_SOLDIER_SO_1 (0x89A1A0 .. 0x89C020).

namespace
{

const char* const s_pszItem01 = "ITEM_QNO_WC_SOLDIER_SO_1_01";
const char* const s_pszItem02 = "ITEM_QNO_WC_SOLDIER_SO_1_02";
const char* const s_pszItem03 = "ITEM_QNO_WC_SOLDIER_SO_1_03";

// The quest data of the player: its first DWORD is the step of the quest.
inline DWORD* GetStep(IGObj* pObj, DWORD dwQuestID)
{
    return (DWORD*)pObj->GetQuestData(dwQuestID);
}

inline sQuestMenuContext* GetMenuContext(IGObj* pObj)
{
    return (sQuestMenuContext*)pObj->GetMenuContext();
}

// IGObj::ShowMenu with the text and its answers (the handler of the NPC's event 1).
inline int ShowMenu(IGObj* pObj, DWORD dwQuestID, const char* pszText, const char** ppszAnswer,
                    int nAnswerCount, DWORD_PTR dwHandler)
{
    return pObj->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                          (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// The number of stacks of the item code name the object has (slot 137 with 2).
inline int HasItem(IGObj* pObj, const char* pszCodeName)
{
    return pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, 2, 0, 1);
}

// The slot of an item of the code name (slot 137 with 0).
inline int FindItemSlot(IGObj* pObj, const char* pszCodeName)
{
    return pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, 0, 0, 1);
}

// One item of the slot deleted; the WORD result (1 on success).
inline WORD DeleteOneItem(IGObj* pObj, int nSlot)
{
    DWORD dwResult = 0;
    pObj->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
    return (WORD)dwResult;
}

// The quest is in progress (status 1, 7 or 8).
inline BOOL IsInProgress(IGObj* pObj, DWORD dwQuestID)
{
    return pObj->GetQuestStatus(dwQuestID) == 1 || pObj->GetQuestStatus(dwQuestID) == 7 ||
           pObj->GetQuestStatus(dwQuestID) == 8;
}

}  // namespace

// sub_89A1A0 (chunk 99)
CQNO_WC_SOLDIER_SO_1 g_QNO_WC_SOLDIER_SO_1("QNO_WC_SOLDIER_SO_1");

CQNO_WC_SOLDIER_SO_1::CQNO_WC_SOLDIER_SO_1(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_pReward = new sQuestReward;
}

// vf02
INT_PTR CQNO_WC_SOLDIER_SO_1::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind,
                                         DWORD_PTR dwPlayer)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    switch (dwEvent)
    {
    case 1:
    {
        IGObj* pNPC = (IGObj*)dwArg1;
        if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_SOLDIER])
            return OnTalkSoldier(pNPC, (int)dwEvent, (int)dwKind, pPlayer);
        if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_ISLAM])
            return OnTalkIslam(pNPC, (int)dwEvent, (int)dwKind, pPlayer);
        if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_HORSE])
            return OnTalkHorse(pNPC, (int)dwEvent, (int)dwKind, pPlayer);
        return (int)dwArg1;     // eax still holds the object
    }
    case 5:
    {
        const char* apszAnswer[1] = { "SN_TALK_COMMON_OK" };
        GetMenuContext(pPlayer)->m_dwPage = 1;
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_SO_1_02",
                          (DWORD_PTR)apszAnswer, 1,
                          m_aadwHandler[SOLDIER_SO_1_NPC_SOLDIER][0], 0, 0);
        *GetStep(pPlayer, m_dwID) = 1;
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 1);
        pPlayer->UpdateQuestStatus(m_dwID, 1, 0, 1);
        UpdateContents(pPlayer, 1);
        m_vecNPCName.push_back(std::string("NPC_CH_ISLAM"));
        SendNpcIDs(pPlayer);
        m_vecNPCName.clear();
        pPlayer->UpdateQuestStartDataAll(m_dwID);
        pPlayer->SaveQuestNow(m_dwID);
        // The binary returns LogChar's eax.
        g_pEventGameServer->LogChar(pPlayer, 200, m_dwID, 0, 0);
        return 0;
    }
    case 8:
    {
        // The quest is dropped: every quest item goes (dwArg1 is the player here).
        IGObj* pObj = (IGObj*)dwArg1;
        const char* apszItem[3] = { s_pszItem01, s_pszItem02, s_pszItem03 };
        for (int i = 0; i < 3; ++i)
        {
            if (HasItem(pObj, apszItem[i]))
            {
                if (DeleteOneItem(pObj, FindItemSlot(pObj, apszItem[i])) != 1)
                    BSAssertFail();
            }
        }
        m_vecNPCName.clear();
        m_vecNPCName2.clear();
        pObj->UpdateQuestStatus(m_dwID, 6, 0, 1);
        pObj->SaveQuestNow(m_dwID);
        g_pEventGameServer->LogChar(pObj, 202, m_dwID, 0, 0);
        return UpdateSpots(pObj, NULL);
    }
    case 10:
        return UpdateSpots(pPlayer, (IGObj*)dwArg1);
    case 11:
    {
        DWORD bEnable = 0;
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus == 6)
            return byStatus;
        IGObj* pNPC = (IGObj*)dwArg1;
        if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_SOLDIER])
        {
            if (pPlayer->GetQuestStatus(m_dwID) == 4)
            {
                // Offered again from level 54 to a player who never finished it but finished
                // QNO_WC_GENARAL_SW_1.
                if (pPlayer->GetLevel() >= 0x36 && pPlayer->GetQuestAchievementCount(m_dwID) < 1)
                {
                    DWORD dwOther = g_pEventGameServer->GetQuestIDByCodeName("QNO_WC_GENARAL_SW_1");
                    if (pPlayer->GetQuestAchievementCount(dwOther) >= 1)
                        bEnable = 1;
                }
            }
            else
            {
                DWORD* pStep = GetStep(pPlayer, m_dwID);
                if (pStep)
                {
                    if (*pStep == 1 || (*pStep == 3 && HasItem(pPlayer, s_pszItem03)))
                        bEnable = 1;
                }
            }
        }
        else if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_ISLAM])
        {
            if (IsInProgress(pPlayer, m_dwID))
            {
                DWORD* pStep = GetStep(pPlayer, m_dwID);
                if (pStep && ((*pStep == 1 && HasItem(pPlayer, s_pszItem01)) || *pStep == 2))
                    bEnable = 1;
            }
        }
        else if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_HORSE])
        {
            if (IsInProgress(pPlayer, m_dwID))
            {
                DWORD* pStep = GetStep(pPlayer, m_dwID);
                if (pStep && ((*pStep == 2 && HasItem(pPlayer, s_pszItem02)) || *pStep == 3))
                    bEnable = 1;
            }
        }
        const char* pszName = g_pEventGameServer->GetQuestName(m_dwID);
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)pszName, bEnable);
    }
    case 60:
    {
        if (!m_pReward)
            return 0;
        // BUG(GS-2430): the chosen reward item is looked up by the quest ID instead of the item
        // ID of the event (dwKind, as CNormalEvent::OnEvent60 does); the choice is not marked.
        sQuestReward::ItemMap::iterator it = m_pReward->m_mapItem.find(m_dwID);
        if (it == m_pReward->m_mapItem.end())
            return 0;   // the binary leaves the comparison's al here
        sQuestRewardItem* pItem = it->second;
        if (pItem && m_pReward->m_byType == 1)
            pItem->m_dw08 = 1;
        return (INT_PTR)pItem;
    }
    default:
        // eax: the jump table index of the default (6), or dwEvent - 1 outside 1 .. 60.
        if (dwEvent - 1 > 0x3B)
            return (int)(dwEvent - 1);
        return 6;
    }
}

// vf03
INT_PTR CQNO_WC_SOLDIER_SO_1::OnAccepted(CGObjPC* pPC)
{
    IGObj* pObj = pPC;
    DWORD* pStep = GetStep(pObj, m_dwID);
    if (pObj->GetQuestStatus(m_dwID) == 8)
    {
        SendNpcIDs2(pObj);
    }
    else
    {
        // The step is read without a NULL check.
        if (*pStep == 1)
            m_vecNPCName.push_back(std::string("NPC_CH_ISLAM"));
        else if (*pStep == 2)
            m_vecNPCName.push_back(std::string("NPC_KT_HORSE"));
        SendNpcIDs(pObj);
        m_vecNPCName.erase(m_vecNPCName.begin(), m_vecNPCName.end());
    }
    return UpdateContents(pObj, 0);
}

// vf17
int CQNO_WC_SOLDIER_SO_1::Slot17()
{
    m_dwID = g_pEventGameServer->GetQuestIDByCodeName(m_strCodeName.c_str());
    m_by2D = 1;
    m_byGlobalEvent = 1;
    if (!m_dwID)
        return 0;

    static const char* const s_apszNPC[SOLDIER_SO_1_NPC_COUNT] =
    {
        "NPC_WC_SOLDIER_SO", "NPC_CH_ISLAM", "NPC_KT_HORSE"
    };
    static const char* const s_apszTitle[SOLDIER_SO_1_NPC_COUNT] =
    {
        "SN_NPC_WC_SOLDIER_SO_QS", "SN_NPC_CH_ISLAM_QS", "SN_NPC_KT_HORSE_QS"
    };
    memset(m_aadwHandler, 0, sizeof(m_aadwHandler));
    for (int i = 0; i < SOLDIER_SO_1_NPC_COUNT; ++i)
    {
        CGObjChar* pChar = g_pEventGameServer->FindNPCByCodeName(s_apszNPC[i]);
        m_apNPC[i] = pChar;
        if (!pChar)
            continue;
        IGObj* pNPC = pChar;
        DWORD_PTR* pHandler = m_aadwHandler[i];
        pHandler[0] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
        pHandler[1] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 10);
        pHandler[2] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
        pNPC->AddAvailableInteraction(2);
        pNPC->SetTalkMenuTitle((DWORD_PTR)s_apszTitle[i]);
        const char* pszName = g_pEventGameServer->GetQuestName(m_dwID);
        pNPC->RegisterTalkMenuItem((DWORD_PTR)pszName, pHandler[0], 0);
        RegisterAtNPC(s_apszNPC[i]);
    }
    return LoadReward(m_dwID) != 0;
}

// vf20
int CQNO_WC_SOLDIER_SO_1::UpdateContents(IGObj* pObj, DWORD dwArg)
{
    static const char* const s_apszContents[3] =
    {
        "SN_CON_QNO_WC_SOLDIER_SO_1_01", "SN_CON_QNO_WC_SOLDIER_SO_1_02",
        "SN_CON_QNO_WC_SOLDIER_SO_1_03"
    };
    DWORD* pStep = GetStep(pObj, m_dwID);
    if (!pStep)
        return 0;
    int nStep = (int)*pStep;
    if (nStep < 1 || nStep > 3)
        return nStep;
    return pObj->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)s_apszContents[nStep - 1],
                                           0, 0, 0, 0, 1, dwArg);
}

// vf21: status 6 (dropped): the quest is closed (status 4) and saved first. A closed quest
// (status 4) drops its spots unless the soldier offers it again (level grade 4 to level 64 is
// not, the quest never finished, QNO_WC_GENARAL_SW_1 finished): then the soldier's spot. In
// progress: the spot of the next NPC when the player talks to the one before it.
INT_PTR CQNO_WC_SOLDIER_SO_1::UpdateSpots(IGObj* pObj, IGObj* pNPC)
{
    if (pObj->GetQuestStatus(m_dwID) == 6)
    {
        pObj->UpdateQuestStatus(m_dwID, 4, 1, 1);
        pObj->SaveQuestNow(m_dwID);
    }
    else
    {
        DWORD* pStep = GetStep(pObj, m_dwID);
        if (IsInProgress(pObj, m_dwID))
        {
            // The step is read without a NULL check.
            DWORD dwStep = *pStep;
            DWORD dwKind;
            DWORD dwKind2;
            IGObj* pSpotNPC = pNPC;
            if (dwStep == 1)
            {
                if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_SOLDIER])
                {
                    int nResult = HasItem(pObj, s_pszItem01);
                    if (!nResult)
                        return nResult;
                    dwKind = 1;
                    dwKind2 = 2;
                }
                else if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_ISLAM])
                {
                    int nResult = HasItem(pObj, s_pszItem01);
                    if (!nResult)
                        return nResult;
                    dwKind = 1;
                    dwKind2 = 1;
                }
                else
                {
                    return 0;
                }
            }
            else if (dwStep == 2)
            {
                if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_ISLAM])
                {
                    int nResult = HasItem(pObj, s_pszItem02);
                    if (!nResult)
                        return nResult;
                    dwKind = 1;
                    dwKind2 = 2;
                }
                else if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_HORSE])
                {
                    int nResult = HasItem(pObj, s_pszItem02);
                    if (!nResult)
                        return nResult;
                    dwKind = 1;
                    dwKind2 = 1;
                }
                else
                {
                    return 0;
                }
            }
            else if (dwStep == 3)
            {
                if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_SOLDIER])
                {
                    int nResult = HasItem(pObj, s_pszItem03);
                    if (!nResult)
                        return nResult;
                    dwKind = 0;
                    dwKind2 = 3;
                }
                else if (pNPC == m_apNPC[SOLDIER_SO_1_NPC_HORSE])
                {
                    int nResult = HasItem(pObj, s_pszItem03);
                    if (!nResult)
                        return nResult;
                    dwKind = 1;
                    dwKind2 = 2;
                }
                else
                {
                    return 0;
                }
            }
            else
            {
                return (int)(dwStep - 3);
            }
            return pObj->RegisterSpot_Object(m_dwID, pSpotNPC->GetGameID(), dwKind, dwKind2, 1);
        }
        BYTE byStatus = pObj->GetQuestStatus(m_dwID);
        if (byStatus != 4)
            return byStatus;
    }

    // Closed (status 4).
    if (g_pEventGameServer->GetLevelGrade(pObj->GetLevel(), 0x40) == 4)
        return pObj->UnregisterSpotByQuest(m_dwID);
    if (pObj->GetQuestAchievementCount(m_dwID) >= 1)
        return pObj->UnregisterSpotByQuest(m_dwID);
    DWORD dwOther = g_pEventGameServer->GetQuestIDByCodeName("QNO_WC_GENARAL_SW_1");
    if (pObj->GetQuestAchievementCount(dwOther) < 1 || !m_apNPC[SOLDIER_SO_1_NPC_SOLDIER])
        return pObj->UnregisterSpotByQuest(m_dwID);
    IGObj* pSoldier = m_apNPC[SOLDIER_SO_1_NPC_SOLDIER];
    if (pObj->GetLevel() < 0x40)
        return pObj->RegisterSpot_Object(m_dwID, pSoldier->GetGameID(), 1, 4, 1);
    return pObj->RegisterSpot_Object(m_dwID, pSoldier->GetGameID(), 1, 1, 1);
}

// vf22 / vf23: the hash map lookup of CReferenceData::FindObjByCodeName is inlined; a missing
// code name (or a NULL object) asserts and ends the loop.
void CQNO_WC_SOLDIER_SO_1::SendNpcIDsOf(IGObj* pObj, const std::vector<std::string>& vecName)
{
    for (std::vector<std::string>::const_iterator it = vecName.begin(); it != vecName.end(); ++it)
    {
        const BYTE* pRefObj =
            GetSingleton_CGameReferenceData()->FindObjByCodeName(*it);
        if (!pRefObj)
        {
            BSAssertFail();
            return;
        }
        // the object's ID
        pObj->UpdateQuestNpcID(m_dwID, (DWORD)((const RefObjCommon*)pRefObj)->ID);
    }
}

// vf22
void CQNO_WC_SOLDIER_SO_1::SendNpcIDs(IGObj* pObj)
{
    SendNpcIDsOf(pObj, m_vecNPCName);
}

// vf23
void CQNO_WC_SOLDIER_SO_1::SendNpcIDs2(IGObj* pObj)
{
    SendNpcIDsOf(pObj, m_vecNPCName2);
}

// vf25: the soldier gives the quest (item 01) and takes item 03 back for the reward.
INT_PTR CQNO_WC_SOLDIER_SO_1::OnTalkSoldier(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pCtx = GetMenuContext(pPlayer);
    DWORD_PTR dwHandler = m_aadwHandler[SOLDIER_SO_1_NPC_SOLDIER][0];
    const char* apszOk[1] = { "SN_TALK_COMMON_OK" };
    if (nKind)
    {
        if (nKind != 2)
            return nKind - 2;
        switch (pCtx->m_dwPage)
        {
        case 0:
        {
            if (pCtx->m_dwResponse != 5)
            {
                pCtx->m_dwPage = 10;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_03", apszOk, 1,
                                dwHandler);
            }
            DWORD dwResult = 0;
            pPlayer->AddItem_EXT(0, s_pszItem01, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
            {
                pCtx->m_dwPage = 10;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_05", apszOk, 1,
                                dwHandler);
            }
            int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nResult != 1)
                return nResult;
            pCtx->m_dwPage = 1;
            ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_02", apszOk, 1, dwHandler);
            *GetStep(pPlayer, m_dwID) = 1;
            pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 1);
            UpdateContents(pPlayer, 1);
            m_vecNPCName.push_back(std::string("NPC_CH_ISLAM"));
            SendNpcIDs(pPlayer);
            m_vecNPCName.clear();
            pPlayer->UpdateQuestStatus(m_dwID, 1, 0, 1);
            pPlayer->UpdateQuestStartDataAll(m_dwID);
            pPlayer->SaveQuestNow(m_dwID);
            // The binary returns LogChar's eax.
            g_pEventGameServer->LogChar(pPlayer, 200, m_dwID, 0, 0);
            return 0;
        }
        case 1:
            pPlayer->TerminateMenu();
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_SO_1_06", 1,
                                           0);
            return UpdateSpots(pPlayer, pNPC);
        case 10:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 20:
        {
            int nSlot = FindItemSlot(pPlayer, s_pszItem03);
            if (DeleteOneItem(pPlayer, nSlot) != 1)
                return BSAssertFail();
            GiveReward(pNPC, pPlayer);
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        default:
            // eax: the jump table index of the default (4), or the page above 20.
            return pCtx->m_dwPage > 20 ? (int)pCtx->m_dwPage : 4;
        }
    }

    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        const char* apszAnswer[2] = { "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY" };
        pCtx->m_dwPage = 0;
        return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_01", apszAnswer, 2,
                        dwHandler);
    }
    // The step is read without a NULL check.
    DWORD dwStep = *GetStep(pPlayer, m_dwID);
    if (dwStep == 1)
    {
        pCtx->m_dwPage = 10;
        return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_04", apszOk, 1, dwHandler);
    }
    if (dwStep == 3)
    {
        pCtx->m_dwPage = 20;
        return pPlayer->ShowRewardWindow(m_dwID, 4,
                                         (DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_SO_1_22",
                                         dwHandler);
    }
    return BSAssertFail();
}

// vf26: Islam turns item 01 into item 02 and sends the player on to the horse.
INT_PTR CQNO_WC_SOLDIER_SO_1::OnTalkIslam(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pCtx = GetMenuContext(pPlayer);
    DWORD_PTR dwHandler = m_aadwHandler[SOLDIER_SO_1_NPC_ISLAM][0];
    const char* apszOk[1] = { "SN_TALK_COMMON_OK" };
    if (nKind)
    {
        if (nKind != 2)
            return nKind - 2;
        switch (pCtx->m_dwPage)
        {
        case 0:
        {
            const char* apszAnswer[2] = { "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY" };
            pCtx->m_dwPage = 1;
            // The first argument is 0 here, not the quest ID.
            return ShowMenu(pPlayer, 0, "SN_TALK_QNO_WC_SOLDIER_SO_1_09", apszAnswer, 2,
                            dwHandler);
        }
        case 1:
        {
            if (pCtx->m_dwResponse != 5)
            {
                pCtx->m_dwPage = 10;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_11", apszOk, 1,
                                dwHandler);
            }
            int nSlot = FindItemSlot(pPlayer, s_pszItem01);
            if (nSlot > 0 && !pPlayer->MutateItemAt((DWORD)nSlot, (DWORD_PTR)s_pszItem02))
            {
                pCtx->m_dwPage = 10;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_13", apszOk, 1,
                                dwHandler);
            }
            *GetStep(pPlayer, m_dwID) = 2;
            pPlayer->SaveQuestNow(m_dwID);
            m_vecNPCName.push_back(std::string("NPC_KT_HORSE"));
            SendNpcIDs(pPlayer);
            m_vecNPCName.clear();
            UpdateContents(pPlayer, 0);
            pCtx->m_dwPage = 2;
            return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_10", apszOk, 1,
                            dwHandler);
        }
        case 2:
            pPlayer->TerminateMenu();
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_SO_1_14", 1,
                                           0);
            return UpdateSpots(pPlayer, pNPC);
        case 10:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        default:
            // eax: the jump table index of the default (4), or the page above 10.
            return pCtx->m_dwPage > 10 ? (int)pCtx->m_dwPage : 4;
        }
    }

    DWORD* pStep = GetStep(pPlayer, m_dwID);
    if (!pStep)
        return 0;
    if (*pStep == 1)
    {
        const char* apszNext[1] = { "SN_TALK_COMMON_NEXT" };
        pCtx->m_dwPage = 0;
        return ShowMenu(pPlayer, 0, "SN_TALK_QNO_WC_SOLDIER_SO_1_08", apszNext, 1, dwHandler);
    }
    pCtx->m_dwPage = 10;
    return ShowMenu(pPlayer, 0, "SN_TALK_QNO_WC_SOLDIER_SO_1_12", apszOk, 1, dwHandler);
}

// vf27: the horse turns item 02 into item 03 and sends the player back to the soldier.
INT_PTR CQNO_WC_SOLDIER_SO_1::OnTalkHorse(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pCtx = GetMenuContext(pPlayer);
    DWORD_PTR dwHandler = m_aadwHandler[SOLDIER_SO_1_NPC_HORSE][0];
    const char* apszOk[1] = { "SN_TALK_COMMON_OK" };
    const char* apszNext[1] = { "SN_TALK_COMMON_NEXT" };
    if (nKind)
    {
        if (nKind != 2)
            return nKind - 2;
        switch (pCtx->m_dwPage)
        {
        case 0:
            pCtx->m_dwPage = 1;
            return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_17", apszNext, 1,
                            dwHandler);
        case 1:
        {
            const char* apszAnswer[2] = { "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY" };
            pCtx->m_dwPage = 2;
            return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_18", apszAnswer, 2,
                            dwHandler);
        }
        case 2:
        {
            if (pCtx->m_dwResponse != 5)
            {
                pCtx->m_dwPage = 10;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_20", apszOk, 1,
                                dwHandler);
            }
            int nSlot = FindItemSlot(pPlayer, s_pszItem02);
            if (nSlot > 0 && !pPlayer->MutateItemAt((DWORD)nSlot, (DWORD_PTR)s_pszItem03))
            {
                pPlayer->TerminateMenu();
                return BSAssertFail();
            }
            *GetStep(pPlayer, m_dwID) = 3;
            pPlayer->SaveQuestNow(m_dwID);
            m_vecNPCName2.push_back(std::string("NPC_WC_SOLDIER_SO"));
            SendNpcIDs2(pPlayer);
            m_vecNPCName2.clear();
            UpdateContents(pPlayer, 0);
            pPlayer->UpdateQuestStatus(m_dwID, 8, 1, 1);
            pCtx->m_dwPage = 3;
            return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_19", apszOk, 1,
                            dwHandler);
        }
        case 3:
            pPlayer->TerminateMenu();
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_SO_1_23", 1,
                                           0);
            return UpdateSpots(pPlayer, pNPC);
        case 10:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        default:
            // eax: the jump table index of the default (5), or the page above 10.
            return pCtx->m_dwPage > 10 ? (int)pCtx->m_dwPage : 5;
        }
    }

    DWORD* pStep = GetStep(pPlayer, m_dwID);
    if (!pStep)
        return 0;
    if (*pStep != 2)
    {
        pCtx->m_dwPage = 10;
        return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_21", apszOk, 1, dwHandler);
    }
    pCtx->m_dwPage = 0;
    return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SOLDIER_SO_1_16", apszNext, 1, dwHandler);
}

// sub_89BE90
int CQNO_WC_SOLDIER_SO_1::GiveReward(IGObj* pNPC, IGObj* pPlayer)
{
    if (!m_pReward)
        return 1;
    if (m_pReward->m_nExp > 0 || m_pReward->m_nSPExp > 0)
    {
        int nExp = m_pReward->m_nExp;
        int nSPExp = m_pReward->m_nSPExp;
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)nExp, nExp >> 31, nSPExp,
                                nSPExp >> 31, 0);
    }
    int nGold = m_pReward->m_nGold;
    if (nGold > 0)
    {
        if (nGold >= 10000000)
            nGold = 10000000;
        m_pReward->m_nGold = nGold;
        pPlayer->OffsetGold((__int64)m_pReward->m_nGold, 1, 1, 1);
    }
    pPlayer->BackupData(0x80, 0);
    pPlayer->AddQuestAchievementCount(m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, 0, 0);
    return 1;
}

// sub_89BF80
int CQNO_WC_SOLDIER_SO_1::LoadReward(DWORD dwQuestID)
{
    RefQuestReward* pRow =
        GetSingleton_CGameReferenceData()->FindQuestReward(dwQuestID);
    if (!pRow)
        return 0;
    m_pReward->m_nGold = (int)pRow->dw08;
    m_pReward->m_nExp = (int)pRow->dw0C;
    m_pReward->m_nSPExp = (int)pRow->dw10;
    m_pReward->m_by3DB = pRow->b39;
    m_pReward->m_byType = pRow->b04;
    m_pReward->m_byItemCount = pRow->b05;
    m_pReward->m_dwSkillPoint = pRow->dw14;
    m_pReward->m_n30 = pRow->n18;
    m_pReward->m_strQuestCodeName.assign(pRow->QuestCodeName, 0, std::string::npos);
    m_pReward->m_by50 = pRow->b38;
    return 1;
}

// vf24 (0x89A3F0): the same code as CBasicQuest::vf79 (0x926B20).
int CQNO_WC_SOLDIER_SO_1::RegisterAtNPC(const char* pszCodeName)
{
    return RegisterAtRefObj(pszCodeName);
}

// vf04 (0x89A590; C141). Both vectors emptied (erase of begin .. end, sub_46FD20), then the reward
// block deleted (sQuestReward's destructor sub_871CF0) and cleared. The binary returns nothing
// (0 here).
int CQNO_WC_SOLDIER_SO_1::Slot04()
{
    m_vecNPCName.erase(m_vecNPCName.begin(), m_vecNPCName.end());
    m_vecNPCName2.erase(m_vecNPCName2.begin(), m_vecNPCName2.end());
    if (m_pReward)
    {
        delete m_pReward;
        m_pReward = NULL;
    }
    return 0;
}
