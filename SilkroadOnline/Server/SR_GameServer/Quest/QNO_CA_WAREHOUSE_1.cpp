#include "SR_GameServer/Quest/QNO_CA_WAREHOUSE_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"                  // CGObjPC
#include "SR_GameServer/Quest/QNO_CA_WAREHOUSE_3.h" // CQNO_CA_WAREHOUSE_3 (slot 3, C127)
#include "SR_GameServer/Quest/QNO_EU_EASTEU_1.h"   // CQNO_EU_EASTEU_1 (slot 3, C127)
#include "SR_GameServer/Quest/QuestScriptUtil.h"  // QuestScript::ResumeWithoutTimeBar
#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_5.h"   // CQNO_RM_OLDWOMAN_5 (slot 37, C131)
#include "SR_GameServer/Quest/QNO_EU_EASTEU_21.h"    // CQNO_EU_EASTEU_19 (slots 3 / 37, C131)
#include "SR_GameServer/Quest/QNO_EU_IVY_3.h"        // CQNO_EU_IVY_2 (slots 3 / 37, C131)
#include "SR_GameServer/Quest/QNO_TQ_ORNAMENT_4.h"   // CQNO_TQ_ORNAMENT_3 (slots 3 / 37, C131)
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/QuestGameServer.h"

#include <string>

// QNO_CA_WAREHOUSE_1.cpp: the quest objects of this .obj (C131: CQNO_CA_WAREHOUSE_1's slots and
// the folded slot 37 body sub_8C8770).

// sub_8C7DA0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_WAREHOUSE_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_WAREHOUSE_1, g_QNO_CA_WAREHOUSE_1, "QNO_CA_WAREHOUSE_1")

// sub_8C8620 (C127; slot 3 of CQNO_EU_EASTEU_1, the address is in this .obj): the body is
// QuestScript::ResumeWithoutTimeBar (QuestScriptUtil.h), shared by identical code folding with
// slot 3 of CQNO_CA_WAREHOUSE_1 / 3, CQNO_EU_EASTEU_19, CQNO_EU_IVY_2, CQNO_TQ_ORNAMENT_3.
INT_PTR CQNO_EU_EASTEU_1::OnAccepted(CGObjPC* pPC)
{
    return QuestScript::ResumeWithoutTimeBar(this, pPC);
}

// sub_8C8620: slot 3 of CQNO_CA_WAREHOUSE_3 (C127; the same folded body).
INT_PTR CQNO_CA_WAREHOUSE_3::OnAccepted(CGObjPC* pPC)
{
    return QuestScript::ResumeWithoutTimeBar(this, pPC);
}

// sub_8C8620: slot 3 of CQNO_CA_WAREHOUSE_1 (C131; the same folded body).
INT_PTR CQNO_CA_WAREHOUSE_1::OnAccepted(CGObjPC* pPC)
{
    return QuestScript::ResumeWithoutTimeBar(this, pPC);
}

// sub_8C8770 (C131; slot 37 of CQNO_CA_WAREHOUSE_1 / 3, CQNO_EU_EASTEU_1, CQNO_RM_OLDWOMAN_5 and,
// by identical code folding, of CQNO_EU_EASTEU_19 / CQNO_EU_IVY_2 / CQNO_CH_HWAN_2_4 /
// CQNO_EU_HWAN_2_4, whose classes get it with their chunks): QuestScript::ClearTimeBar.
int CQNO_CA_WAREHOUSE_1::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

int CQNO_CA_WAREHOUSE_3::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

int CQNO_EU_EASTEU_1::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

int CQNO_RM_OLDWOMAN_5::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

// sub_8C8620 / sub_8C8770: slots 3 and 37 of CQNO_EU_EASTEU_19 (C131; the same folded bodies).
INT_PTR CQNO_EU_EASTEU_19::OnAccepted(CGObjPC* pPC)
{
    return QuestScript::ResumeWithoutTimeBar(this, pPC);
}

int CQNO_EU_EASTEU_19::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

// sub_8C8620 / sub_8C8770: slots 3 and 37 of CQNO_EU_IVY_2 (C131; the same folded bodies).
INT_PTR CQNO_EU_IVY_2::OnAccepted(CGObjPC* pPC)
{
    return QuestScript::ResumeWithoutTimeBar(this, pPC);
}

int CQNO_EU_IVY_2::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

// sub_8C8620 / sub_8C8770: slots 3 and 37 of CQNO_TQ_ORNAMENT_3 (C131; the same folded bodies).
INT_PTR CQNO_TQ_ORNAMENT_3::OnAccepted(CGObjPC* pPC)
{
    return QuestScript::ResumeWithoutTimeBar(this, pPC);
}

int CQNO_TQ_ORNAMENT_3::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

// ---------------------------------------------------------------------------------------------
// CQNO_CA_WAREHOUSE_1 (C131)

namespace
{
const char* const s_pszWh1Source = "ITEM_QNO_CA_WAREHOUSE_1_02";
const char* const s_pszWh1Item = "ITEM_QNO_CA_WAREHOUSE_1_01";
}  // namespace

// vf55 (0x8C7E10). The stores in the binary's order.
int CQNO_CA_WAREHOUSE_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_HORSE_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 29;
    m_pCondition->m_nMinLevel = 19;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_WAREHOUSE";
    m_apszAnswer[5] = "SN_TALK_COMMON_OK";
    m_vecNPC2.push_back(std::string("NPC_CA_WAREHOUSE"));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_WAREHOUSE_1";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszWh1Source;
    pChange->m_dw19 = 10;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszWh1Item;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 100.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_HORSE";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_WAREHOUSE_1";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_ARCHER_CLON";
    pGather->m_nItemNeed = 5;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszWh1Source;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_WAREHOUSE_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_WAREHOUSE_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_WAREHOUSE_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_WAREHOUSE_1_04";
    m_pszTalkFail = "SN_TALK_QNO_CA_WAREHOUSE_1_05";
    m_pszTalkReward = "SN_TALK_QNO_CA_WAREHOUSE_1_06";
    m_pszChatComplete = "SN_TALK_QNO_CA_WAREHOUSE_1_07";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x8C8130; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the progress page 1; running with a reward pay step 1, saved and the reward window (page 3)
// when CanPayQuest, else m_pszTalkFail (page 0); without a reward "cannot" (page 0); status 2
// the reward window. Kind 1: the spots. Kind 2, status 4: page 1 accepts (the answer 5), page
// 2 closes; otherwise page 3 pays and takes the source items (QuestScript::PayAndTakeItems),
// pages 0 / 2 close and update the spots twice; then the menu closed, COMMON_END after a pay
// and the spots. The binary returns void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_CA_WAREHOUSE_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            const char* pszText;
            if (HasReward(pPlayer))
            {
                // The quest data is not NULL-checked (as in the binary).
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (CanPayQuest(pPlayer))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                            (DWORD_PTR)m_pszTalkReward,
                                                            dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                pszText = m_pszTalkFail;
            }
            else
            {
                pMenu->m_dwPage = 0;
                pszText = m_pszTalkCannot;
            }
            return QuestScript::ShowMenu(pPlayer, m_dwID, pszText, &m_apszAnswer[0], 1, dwHandler);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage != 1)
        {
            if (dwPage != 2)
                return 0;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                     dwHandler);
    }
    BOOL bPaid = FALSE;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 0 || dwPage == 2)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (dwPage == 3)
    {
        bPaid = QuestScript::PayAndTakeItems(this, pPlayer, pNPC);
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (0x8C8580; group Q037).
int CQNO_CA_WAREHOUSE_1::TakeQuestItems(IGObj* pPlayer)
{
    return QuestScript::DeleteStacksByCount(pPlayer, s_pszWh1Source);
}

// vf38 (0x8C86A0; event 24).
int CQNO_CA_WAREHOUSE_1::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::TimeBarItemRoll(this, pPlayer, 67, s_pszWh1Item,
                                        "SN_TALK_QNO_CA_WAREHOUSE_1_09");
}

// vf01 (0x8C87B0; player, item). The place's WORD +0x0A of the player is not set by the binary
// (a stack value; 0 here).
int CQNO_CA_WAREHOUSE_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszWh1Source, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if ((pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1) ||
        pPlayer->GetQuestAchievementCount(m_dwID))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWh1Item, 2, (DWORD)-1) >= 10)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    placeTarget.x = 1057.0f;
    placeTarget.y = 218.0f;
    placeTarget.z = 634.0f;
    placeTarget.wRegionID = 27237;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 1000))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_1_08", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWh1Item, 2, (DWORD)-1) >= 10)
        return 0;
    DWORD dwSlots = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_1_10", 1, 0);
        return 0;
    }
    pPlayer->SendQuestStartTimeBar(m_dwID, 10);
    pData->m_byRemainTime = 10;
    pPlayer->SaveQuestNow(m_dwID);
    return 1;
}
