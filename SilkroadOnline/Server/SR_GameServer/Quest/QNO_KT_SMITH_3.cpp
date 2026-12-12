#include "SR_GameServer/Quest/QNO_KT_SMITH_3.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, ShowMenu

// QNO_KT_SMITH_3.cpp: the quest objects of this .obj (C127: CQNO_KT_HORSE_1's slots).

// sub_8A80C0 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class.
CQNO_KT_SMITH_3 g_QNO_KT_SMITH_3("QNO_KT_SMITH_3");

// sub_8A60F0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_KT_ACCESSORY_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_KT_ACCESSORY_3, g_QNO_KT_ACCESSORY_3, "QNO_KT_ACCESSORY_3")

// sub_8A6450 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_KT_HORSE_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_KT_HORSE_1, g_QNO_KT_HORSE_1, "QNO_KT_HORSE_1")

// sub_8A7490 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_KT_SMITH_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_KT_SMITH_2, g_QNO_KT_SMITH_2, "QNO_KT_SMITH_2")

// ---------------------------------------------------------------------------------------------
// CQNO_KT_HORSE_1's slots (C127 rest, third porter).

namespace
{
// The three gather missions of the setup: NPC, item, count, drop ratio (both monsters), gold
// per item (0: not set).
struct sHorse1Gather
{
    const char* pszNPC;
    const char* pszItem;
    int         nItemNeed;
    float       fDropRatio;
    int         nGoldPerItem;
};

const sHorse1Gather s_aHorse1Gather[3] =
{
    { "NPC_KT_HORSE", "ITEM_QNO_KT_HORSE_1_01", 250, 50.0f, 0 },
    { "NPC_WC_HORSE", "ITEM_QNO_KT_HORSE_1_02", 150, 4.0f, 200 },
    { "NPC_CH_HORSE", "ITEM_QNO_KT_HORSE_1_03", 150, 4.0f, 400 },
};

// The pay talk of the WC / CH horse (group Q071; one copy per NPC in the binary). Kind 0: the
// text with the answer SN_TALK_COMMON_REWARD (+514) and the NPC's handler; kind 2: m_byPayStep
// 1 and saved, then the pay (slot 65 with 1): the menu closed and the spots, else the log. eax:
// the call results, the quest data for another kind.
inline INT_PTR Horse1PayTalk(CBasicQuest* pQuest, IGObj* pNPC, IGObj* pPlayer, int nKind,
                         const char* pszText, DWORD_PTR dwHandler)
{
    pPlayer->GetMenuContext();
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (nKind == 0)
        return QuestScript::ShowMenu(pPlayer, pQuest->m_dwID, pszText, &pQuest->m_apszAnswer[5], 1,
                                     dwHandler);
    if (nKind != 2)
        return (INT_PTR)pData;
    pData->m_byPayStep = 1;
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    if (!pQuest->PayQuest(pPlayer, pNPC, 1))
        return g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                       pQuest->m_strCodeName.c_str(), pQuest->m_dwID,
                                       pPlayer->GetCharName());
    pPlayer->TerminateMenu();
    return pQuest->UpdateSpots(pPlayer, pNPC);
}
}  // namespace

// vf55 (0x8A64C0). The stores in the binary's order: the three NPCs, m_bOneKillPerEvent 2,
// three gather missions (their inlined constructor; an index above 2 would assert and push a
// half-set mission), the NPC menu titles and the talk texts; the reward (slot 95 with 1).
int CQNO_KT_HORSE_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 3;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 79;
    m_pCondition->m_nMinLevel = 69;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 3;
    m_pNPCList->m_apszNPC[0] = "NPC_KT_HORSE";
    m_pNPCList->m_apszNPC[1] = "NPC_WC_HORSE";
    m_pNPCList->m_apszNPC[2] = "NPC_CH_HORSE";
    m_vecNPC2.push_back(std::string("NPC_KT_HORSE"));
    m_bOneKillPerEvent = 2;
    m_dw484 = 3;
    for (int i = 0; i < (int)m_dw484; ++i)
    {
        sQuestMission1* pGather = new sQuestMission1;
        pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pGather->m_dw04 = m_dwID;
        pGather->m_by08 = (BYTE)i;
        pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
        pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_KT_HORSE_1";
        pGather->m_nMonsterCount = 2;
        pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TK_BONEGENERAL_CLON";
        pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_TK_BONEGENERAL";
        if (i > 2)
        {
            BSAssertFail();
        }
        else
        {
            const sHorse1Gather& gather = s_aHorse1Gather[i];
            pGather->m_dwNPCCodeName = (DWORD_PTR)gather.pszNPC;
            pGather->m_nItemNeed = gather.nItemNeed;
            if (i != 0)
            {
                pGather->m_bTakeAll = 0;
                pGather->m_nGoldPerItem = gather.nGoldPerItem;
            }
            pGather->m_dwItemCodeName = (DWORD_PTR)gather.pszItem;
            pGather->m_afDropRatio[0] = gather.fDropRatio;
            pGather->m_afDropRatio[1] = gather.fDropRatio;
        }
        m_vecMission.push_back(pGather);
    }
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_KT_HORSE_QS";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_KT_HORSE_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_WC_HORSE_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_CH_HORSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_KT_HORSE_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_KT_HORSE_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_KT_HORSE_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_KT_HORSE_1_04";
    m_pszTalkReward = "SN_TALK_QNO_KT_HORSE_1_05";
    m_pszChatComplete = "SN_TALK_QNO_KT_HORSE_1_06";
    return LoadReward(m_dwID, 1) != 0;
}

// vf31 (0x8A67E0, event 11: the NPC, the player in the fourth argument; from the asm). For each
// gather mission paid at this NPC: at the WC / CH horse the item counts (InquireSameItem 0, -1:
// a slot other than 0xFF); at the KT horse, when it can interact (IsInteractionAble 1), status
// 4 gives CanStart (with 1), a running quest 1. The last mission decides; then the talk menu
// item of the quest name. The binary returns void (the call's result here).
int CQNO_KT_HORSE_1::OnEvent11(IGObj* pNPC, int /*nEvent*/, int /*nKind*/, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    const char* pszCode = pNPC->GetCodeName();
    int bEnable = 0;
    for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
         it != m_vecMission.end(); ++it)
    {
        sQuestMissionHead* pHead = *it;
        if (pHead->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER)
            continue;
        sQuestMission1* pMission = (sQuestMission1*)pHead;
        if (g_pEventGameServer->CompareText(pszCode,
                                            (const char*)pMission->m_dwNPCCodeName))
            continue;
        if (g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[0]))
        {
            bEnable = (BYTE)pPlayer->InquireSameItem(0, pMission->m_dwItemCodeName, 0, (DWORD)-1,
                                                     1) != 0xFF;
            continue;
        }
        BOOL bAble;
        {
            std::string strNPC(m_pNPCList->m_apszNPC[0]);
            bAble = pPlayer->IsInteractionAble((DWORD_PTR)&strNPC) == 1;
        }
        if (!bAble)
            continue;
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
            bEnable = CanStart(pPlayer, pNPC, 1);
        else if (QuestScript::IsInProgress(pPlayer, m_dwID))
            bEnable = 1;
    }
    return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                       (DWORD)bEnable);
}

// vf70 (0x8A6A40; from the asm). Status 4 with an NPC: at the KT horse (CanStart, a level grade
// other than 4) the first NPC's spot (kind 1, 4 below m_dwPartyLevel); at the WC / CH horse the
// NPC's spot (kind 3) while the player holds _02 / _03; another NPC unregisters the spots. Then
// every NPC other than the first unregisters the spots again (the KT spot too, as the binary).
// Running: the NPC's spot (3 with a reward, else 2; the NPC is not checked). Status 6 (dropped):
// status 4 saved, then as the base slot the first NPC's spot or none. eax: the last call's
// result (the status for another one; 0 not ready).
INT_PTR CQNO_KT_HORSE_1::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4 && pNPC)
    {
        const char* pszCode = pNPC->GetCodeName();
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        INT_PTR nResult;
        if (CanStart(pPlayer, pNPC, 1) && nGrade != 4 &&
            !g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[0]))
        {
            DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
            nResult = pPlayer->RegisterSpot_Object(m_dwID, m_apNPC[0]->GetGameID(), 1, dwKind, 1);
        }
        else if (!g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[1]))
        {
            nResult = (BYTE)pPlayer->InquireSameItem(0, (DWORD_PTR)"ITEM_QNO_KT_HORSE_1_02",
                                                     0, (DWORD)-1, 1) != 0xFF;
            if (nResult)
                return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
        }
        else if (!g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[2]))
        {
            nResult = (BYTE)pPlayer->InquireSameItem(0, (DWORD_PTR)"ITEM_QNO_KT_HORSE_1_03",
                                                     0, (DWORD)-1, 1) != 0xFF;
            if (nResult)
                return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
        }
        else
        {
            nResult = pPlayer->UnregisterSpotByQuest(m_dwID);
        }
        if (pNPC == (IGObj*)m_apNPC[0])
            return nResult;
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        DWORD dwKind = HasReward(pPlayer) ? 3 : 2;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, dwKind, 1);
    }
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 6)
        return byStatus;
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                   (BYTE)m_pCondition->m_dwPartyLevel);
    if (!CanStart(pPlayer, pNPC, 1) || nGrade == 4 || !m_apNPC[0])
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
    return pPlayer->RegisterSpot_Object(m_dwID, m_apNPC[0]->GetGameID(), 1, dwKind, 1);
}

// vf22 (0x8A6D90; pNPC, event, the answer kind, player): the talk of the NPC whose code name
// matches (CompareText against the three NPC names in turn); not ready: 0. eax: the talk's
// result, else the last compare's.
INT_PTR CQNO_KT_HORSE_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    const char* pszCode = pNPC->GetCodeName();
    int nResult = g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[0]);
    if (!nResult)
        return m_bReady ? OnTalkKT(pPlayer, pNPC, nKind) : 0;
    nResult = g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[1]);
    if (!nResult)
        return m_bReady ? OnTalkWC(pNPC, pPlayer, nKind) : 0;
    nResult = g_pEventGameServer->CompareText(pszCode, m_pNPCList->m_apszNPC[2]);
    if (!nResult && m_bReady)
        return OnTalkCH(pNPC, pPlayer, nKind);
    return nResult;
}

// sub_8A6E60. Kind 0: status 4 the progress page 1 (no party check); running: the first talk
// only marks m_bStarted (not saved) and closes the menu; then with a reward the reward window
// (page 3) or the fail text, without one the "cannot" text; status 2 the reward window. Kind
// 2: status 4 page 1 accepts (the answer 5; no mission items, no game day), page 2 closes;
// else page 3 pays (slot 65 with 1) and every page closes the menu. eax: the call results;
// kind - 2 for another kind, page - 2 for another status-4 page, the status otherwise.
INT_PTR CQNO_KT_HORSE_1::OnTalkKT(IGObj* pPlayer, IGObj* pNPC, int nKind)
{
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
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 2)
            return byStatus;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return nKind - 2;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage != 1)
        {
            if (pMenu->m_dwPage != 2)
                return (int)pMenu->m_dwPage - 2;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
        int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                     dwHandler);
    }
    BOOL bPaid = FALSE;
    if (pMenu->m_dwPage == 3)
    {
        sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// sub_8A7240 (group Q071).
INT_PTR CQNO_KT_HORSE_1::OnTalkWC(IGObj* pNPC, IGObj* pPlayer, int nKind)
{
    return Horse1PayTalk(this, pNPC, pPlayer, nKind, "SN_TALK_QNO_KT_HORSE_1_07",
                         m_adwNPCHandler01[1]);
}

// sub_8A7330 (group Q071).
INT_PTR CQNO_KT_HORSE_1::OnTalkCH(IGObj* pNPC, IGObj* pPlayer, int nKind)
{
    return Horse1PayTalk(this, pNPC, pPlayer, nKind, "SN_TALK_QNO_KT_HORSE_1_08",
                         m_adwNPCHandler01[2]);
}

// ---------------------------------------------------------------------------------------------
// CQNO_KT_SMITH_2's slots (C134).

namespace
{
// A closed quest of the player reopened (inlined in vf22): when PrepareClosedQuestData gives 1,
// the quest data of dwDataQuest must exist (else the assert ends the talk: FALSE), then status
// 5 is stored (flag 1) and saved. pnResult: the last call's result.
inline BOOL Smith2Reopen(IGObj* pPlayer, DWORD dwQuest, DWORD dwDataQuest, int* pnResult)
{
    *pnResult = pPlayer->PrepareClosedQuestData(dwQuest);
    if (*pnResult != 1)
        return TRUE;
    if (!pPlayer->GetQuestData(dwDataQuest))
    {
        BSAssertFail();
        *pnResult = 0;
        return FALSE;
    }
    pPlayer->UpdateQuestStatus(dwQuest, 5, 0, 1);
    *pnResult = pPlayer->SaveQuestNow(dwQuest);
    return TRUE;
}
}  // namespace

// vf55 (0x8A7500). The stores in the binary's order (no country flag; the answers 3 / 4 of the
// offer replaced by the quest's _02 / _04).
int CQNO_KT_SMITH_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_KT_ACCESSORY_1"));
    m_abPreQuestCount[0] = 3;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 68;
    m_pCondition->m_nMinLevel = 55;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_KT_SMITH";
    m_vecNPC2.push_back(std::string("NPC_KT_SMITH"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_afDropRatio[1] = 20.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_KT_SMITH";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_KT_SMITH_2";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TK_DEVILEYE";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_TK_DEVILEYE_CLON";
    pGather->m_nItemNeed = 100;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_KT_SMITH_2_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_KT_SMITH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_KT_SMITH_2_03";
    m_pszTalkAccept = "SN_TALK_QNO_KT_SMITH_2_06";
    m_pszTalkNoReward = "SN_TALK_QNO_KT_SMITH_2_07";
    m_pszTalkCannot = "SN_TALK_QNO_KT_SMITH_2_08";
    m_pszTalkReward = "SN_TALK_QNO_KT_SMITH_2_09";
    m_pszChatComplete = "SN_TALK_QNO_KT_SMITH_2_10";
    m_apszAnswer[3] = "SN_TALK_QNO_KT_SMITH_2_02";
    m_apszAnswer[4] = "SN_TALK_QNO_KT_SMITH_2_04";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8A77A0; pNPC, event, the answer kind, player; from the asm: IDA lost the arguments).
// Kind 0: status 4 the offer "_01" with the two choices (page 1); running: the first talk only
// marks m_bStarted (not saved) and closes the menu, later ones the reward window (page 4, the
// pay step 1 saved) or the cannot / fail text (page 0); status 2 the reward window. Kind 1: the
// spots. Kind 2, status 4: page 1 choice 5 the progress page with accept / deny (page 2), the
// other choice "_05" (page 3) and this quest and QNO_KT_SMITH_3 reopened; page 2 accept
// (choice 5) prepares and starts the quest with the accept text and reopens QNO_KT_ACCESSORY_2
// / _3 (deny: the no-reward text); page 3 closes. Kind 2 otherwise: page 4 pays (slot 65 with
// 1), every page closes the menu (the end chat after a pay) and refreshes the spots. eax: the
// last call's result (0 where the binary ends on a test or an assert).
INT_PTR CQNO_KT_SMITH_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    int nResult = 0;
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_KT_SMITH_2_01",
                                     (DWORD_PTR)&m_apszAnswer[3], 2, dwHandler, 0, 0);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkCannot,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                dwHandler);
            pMenu->m_dwPage = 4;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 4;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        switch (pMenu->m_dwPage)
        {
        case 1:
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse == 5)
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkProgress,
                                         (DWORD_PTR)&m_apszAnswer[1], 2, dwHandler, 0, 0);
            pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_KT_SMITH_2_05",
                              (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            pMenu->m_dwPage = 3;
            if (!Smith2Reopen(pPlayer, m_dwID, m_dwID, &nResult))
                return nResult;
            DWORD dwSmith3 = g_pEventGameServer->GetQuestIDByCodeName("QNO_KT_SMITH_3");
            // BUG(GS-3891): the quest data checked is the one of the quest ID 42, not QNO_KT_SMITH_3's.
            Smith2Reopen(pPlayer, dwSmith3, 42, &nResult);
            return nResult;
        }
        case 2:
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 3;
            if (dwResponse != 5)
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkNoReward,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
            {
                StartQuest(pPlayer);
                pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkAccept,
                                  (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            DWORD dwAccessory2 = g_pEventGameServer->GetQuestIDByCodeName("QNO_KT_ACCESSORY_2");
            if (!Smith2Reopen(pPlayer, dwAccessory2, dwAccessory2, &nResult))
                return nResult;
            DWORD dwAccessory3 = g_pEventGameServer->GetQuestIDByCodeName("QNO_KT_ACCESSORY_3");
            Smith2Reopen(pPlayer, dwAccessory3, dwAccessory3, &nResult);
            return nResult;
        }
        case 3:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        default:
            return 0;
        }
    }
    BOOL bPaid = FALSE;
    if (pMenu->m_dwPage == 4)
    {
        sBasicQuestData* pPayData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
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

// vf63 (0x8A7D60; nArg is not read). CBasicQuest::DropQuest without the script, the timers and
// the block reset: a ready quest unregisters the handlers of the gather (kind 1: the events 4,
// 9, 15, 21, 32, 33, 59, then every stack of the item taken; a failed deletion asserts and ends
// the slot) and kill (kind 2: event 4) missions; another kind asserts and the loop goes on.
// Then the achievement (m_byCountAchievement), status 6 (flag 1), QNO_KT_ACCESSORY_2 / _3 back
// to status 4, saved, logged 202. eax: LogChar's (void; 0 here); 0 after the assert.
INT_PTR CQNO_KT_SMITH_2::DropQuest(IGObj* pPlayer, int /*nArg*/)
{
    pPlayer->GetQuestData(m_dwID);
    if (m_bReady)
    {
        sBasicQuestHandlers* pHandlers =
            (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
        for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
             it != m_vecMission.end(); ++it)
        {
            sQuestMissionHead* pHead = *it;
            if (pHead->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER)
            {
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent09);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent15);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent21);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent32);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent33);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent59);
                DWORD_PTR dwItem = ((sQuestMission1*)pHead)->m_dwItemCodeName;
                int nTotal = pPlayer->InquireSameItem(0, dwItem, 2, (DWORD)-1, 1);
                DWORD dwResult = 0;
                while (nTotal > 0)
                {
                    int nCount = pPlayer->InquireSameItem(0, dwItem, 1, (DWORD)-1, 1);
                    if (!nCount)
                        break;
                    int nSlot = pPlayer->InquireSameItem(0, dwItem, 0, (DWORD)-1, 1);
                    pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult,
                                         0, 0);
                    if ((WORD)dwResult != 1)
                    {
                        BSAssertFail();
                        return 0;
                    }
                    nTotal -= nCount;
                }
            }
            else if (pHead->m_dw09 == QUEST_MISSION_KILL_MONSTER)
            {
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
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
    DWORD dwAccessory2 = g_pEventGameServer->GetQuestIDByCodeName("QNO_KT_ACCESSORY_2");
    DWORD dwAccessory3 = g_pEventGameServer->GetQuestIDByCodeName("QNO_KT_ACCESSORY_3");
    pPlayer->UpdateQuestStatus(dwAccessory2, 4, 0, 1);
    pPlayer->SaveQuestNow(dwAccessory2);
    pPlayer->UpdateQuestStatus(dwAccessory3, 4, 0, 1);
    pPlayer->SaveQuestNow(dwAccessory3);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    return 0;
}

// vf55 (0x8A6160; C141). The stores in the binary's order.
int CQNO_KT_ACCESSORY_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_KT_ACCESSORY_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 71;
    m_pCondition->m_nMinLevel = 55;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_KT_ACCESSORY";
    m_vecNPC2.push_back(std::string("NPC_KT_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_afDropRatio[1] = 20.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_KT_ACCESSORY";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_KT_ACCESSORY_3";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TK_BONESOLDIER_CLON";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_TK_BONESOLDIER";
    pGather->m_nItemNeed = 100;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_KT_ACCESSORY_3_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_KT_ACCESSORY_QS";
    m_pszTalkProgress = "SN_TALK_QNO_KT_ACCESSORY_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_KT_ACCESSORY_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_KT_ACCESSORY_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_KT_ACCESSORY_3_04";
    m_pszTalkReward = "SN_TALK_QNO_KT_ACCESSORY_3_05";
    m_pszChatComplete = "SN_TALK_QNO_KT_ACCESSORY_3_06";
    return LoadReward(m_dwID, 0) != 0;
}

// vf55 (0x8A8130; C141). The stores in the binary's order.
int CQNO_KT_SMITH_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_KT_SMITH_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 71;
    m_pCondition->m_nMinLevel = 55;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_KT_SMITH";
    m_vecNPC2.push_back(std::string("NPC_KT_SMITH"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_afDropRatio[1] = 20.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_KT_SMITH";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_KT_SMITH_3";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TK_BONESOLDIER_CLON";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_TK_BONESOLDIER";
    pGather->m_nItemNeed = 100;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_KT_SMITH_3_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_KT_SMITH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_KT_SMITH_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_KT_SMITH_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_KT_SMITH_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_KT_SMITH_3_04";
    m_pszTalkReward = "SN_TALK_QNO_KT_SMITH_3_05";
    m_pszChatComplete = "SN_TALK_QNO_KT_SMITH_3_06";
    return LoadReward(m_dwID, 0) != 0;
}
