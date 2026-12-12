// QHwan131.inl: the members of CQHwan131<TQuest> (QHwan131.h), included by QNO_CH_HWAN_1_3_1.cpp
// and QNO_EU_HWAN_1_3_1.cpp, which instantiate it for their class (C133: the CQNO_CH_HWAN_1_3_1
// bodies of C132 with the texts of the quest). The addresses: CH / EU slot 1 0x8F41D0 /
// 0x8FBFA0, 22 0x8F3C60 / 0x8FBA30, 24 0x8F4640 / 0x8FC370, 55 0x8F39A0 / 0x8FB770.

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GOBJ_ENTRY_POINT
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, ClearPlace

namespace
{
// The same items, monster and first NPC in both quests.
const char* const s_pszHwan131Bell = "ITEM_QNO_CH_HWAN_1_3_02";
const char* const s_pszHwan131Proof = "ITEM_QNO_CH_HWAN_1_3_03";
const char* const s_pszHwan131Mob = "MOB_QT_CH_TOMBSTONE_01";
const char* const s_pszHwan131Priest = "NPC_CH_PRIEST";
}  // namespace

// vf55 (group Q092). The stores in the binary's order. The binary returns LoadReward's result
// when it is 0, else whether RegisterAtItem of _02 is not 0.
template <class TQuest>
int CQHwan131<TQuest>::SetupConfig()
{
    const sQHwan131Text& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(t.pszPreQuest));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = s_pszHwan131Priest;
    m_pNPCList->m_apszNPC[1] = t.pszSecondNPC;
    m_vecNPC2.push_back(std::string(t.pszSecondNPC));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 0.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_nItemNeed = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)t.pszSecondNPC;
    pGather->m_dw0D = (DWORD_PTR)t.pszContents;
    pGather->m_adwMonster[0] = (DWORD_PTR)s_pszHwan131Mob;
    pGather->m_byPayKind = 0;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszHwan131Proof;
    m_vecMission.push_back(pGather);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_PRIEST_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)t.pszSecondTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[3];
    m_pszTalkNoReward = t.apszTalk[4];
    m_pszTalkCannot = t.apszTalk[5];
    m_pszTalkFail = t.apszTalk[6];
    m_pszTalkReward = t.apszTalk[7];
    m_pszChatDeliver = t.apszTalk[8];
    m_pszChatComplete = t.apszTalk[9];
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return RegisterAtItem(s_pszHwan131Bell) != 0;
}

// vf22 (group Q093; pNPC, event, the answer kind, player). Two NPCs: NPC_CH_PRIEST (handler 0)
// takes the quest, the second NPC (handler 1) pays. Kind 0: status 4 page 1 with the progress
// text (the answers "_02" / COMMON_DENY); running without a reward: at the priest the "cannot"
// text, elsewhere "_11" (handler 1; page 2 both); with a reward: away from the second NPC "_12"
// (page 2), at it the reward window (page 3, handler 1); status 2 the reward window (handler
// 1). Kind 1: the spots. Kind 2, status 4: page 1 accepts (answer 5; the mission items of kind
// 8 first) with a free slot (else the fail text): one _02 given (a failed AddItem_EXT is
// logged), the quest started, the accept text and the save, then the deliver chat; page 2
// closes. Otherwise: page 2 closes and updates the spots, page 3 pays; then the menu closed,
// COMMON_END after a pay and the spots. The binary returns void: eax is the last call's result
// here (0 otherwise).
template <class TQuest>
INT_PTR CQHwan131<TQuest>::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    const sQHwan131Text& t = Text();
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwPriest = m_adwNPCHandler01[0];
    DWORD_PTR dwSecond = m_adwNPCHandler01[1];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            const char* apszAnswer[2] = { t.apszTalk[2], "SN_TALK_COMMON_DENY" };
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, apszAnswer, 2,
                                         dwPriest);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (!HasReward(pPlayer))
            {
                int nOther = g_pEventGameServer->CompareText(s_pszHwan131Priest,
                                                             pNPC->GetCodeName());
                pMenu->m_dwPage = 2;
                if (nOther)
                    return QuestScript::ShowMenu(pPlayer, m_dwID, t.apszTalk[11],
                                                 &m_apszAnswer[0], 1, dwSecond);
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwPriest);
            }
            if (g_pEventGameServer->CompareText(t.pszSecondNPC, pNPC->GetCodeName()))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.apszTalk[12], &m_apszAnswer[0], 1,
                                             dwPriest);
            }
        }
        else if (pPlayer->GetQuestStatus(m_dwID) != 2)
        {
            return 0;
        }
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwSecond);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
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
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwPriest);
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 8) && GiveMissionItems(pPlayer, (IGObj*)dwPriest, byKinds) == 2)
            return 0;
        DWORD dwResult = 0;     // the free slot count, then the AddItem_EXT result
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         dwPriest);
        pPlayer->AddItem_EXT(0, s_pszHwan131Bell, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]",
                                           pPlayer->GetJID());
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
        {
            StartQuest(pPlayer);
            QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwPriest);
            if (pPlayer->GetQuestData(m_dwID))
                pPlayer->SaveQuestNow(m_dwID);
        }
        return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
    }
    BOOL bPaid = FALSE;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 2)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (dwPage == 3)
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

// vf01 (group Q094; player, item): the bell _02 rung while running (7 / 1; else "cannot use")
// by a player without an earlier run (else "cannot use") who has no _03 yet: within 100 of the
// tomb (region 23980, 706 / 230 / 1218; else "_10") MOB_QT_CH_TOMBSTONE_01 is spawned in the
// player's world at the player's position (GetPosInfo, the region of the entry) with a random
// angle (rand() / 32767 * 2 pi, as a WORD) and distance (90 .. 100). 1 when the spawn
// succeeded, else 0. The messages go with 1, 0; a missing monster row asserts.
template <class TQuest>
int CQHwan131<TQuest>::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszHwan131Bell, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID))
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM", 1, 0);
        return 0;
    }
    if (pPlayer->GetQuestAchievementCount(m_dwID))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM", 1, 0);
        return 0;
    }
    if (QuestScript::InquireItem(pPlayer, s_pszHwan131Proof, 2, (DWORD)-1))
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTomb;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeTomb);
    GetObjPlace(pPlayer, &placePlayer);
    placeTomb.x = 706.0f;
    placeTomb.y = 230.0f;
    placeTomb.z = 1218.0f;
    placeTomb.wRegionID = 23980;
    if (g_pEventGameServer->IsInRange(&placePlayer, &placeTomb, 100) != 1)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[10], 1, 0);
        return 0;
    }
    if (QuestScript::InquireItem(pPlayer, s_pszHwan131Proof, 2, (DWORD)-1))
        return 0;
    GOBJ_ENTRY_POINT entry;
    pPlayer->GetPosInfo(&entry);
    GOBJ_PLACE placeSpawn;
    QuestScript::ClearPlace(&placeSpawn);
    placeSpawn.wRegionID = entry.wRegionID;
    placeSpawn.pos = entry.vPos;
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    fUnit = (float)((double)rand() / 32767.0);
    float fRadius = (float)(fUnit * 10.0 + 90.0);
    std::string strMob(s_pszHwan131Mob);
    const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(strMob.c_str()));
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(strMob, 0);
    DWORD dwAngle = (WORD)(int)fAngle;
    GOBJ_POSITION pos;
    const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
    if (g_pEventGameServer->SpawnMonster(pdwWorld, 1, (DWORD)((const RefObjCommon*)pRefMob)->ID, dwAI,
                                         placeSpawn, dwAngle, fRadius, NULL, 0))
        return 1;
    return 0;
}

// vf24 (group Q095; event 4: the player, the killed monster in the fourth argument). With
// quest data, MOB_QT_CH_TOMBSTONE_01 killed and no _03 held: the bell _02 removed, one _03 given
// (a failed AddItem_EXT is logged with the JID), "_09", CBasicQuest::OnEvent04 and slot 69.
// eax: the failing check's value, the log's or slot 69's result.
template <class TQuest>
INT_PTR CQHwan131<TQuest>::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    INT_PTR nResult = pPlayer->GetQuestData(m_dwID);
    if (!nResult)
        return nResult;
    nResult = g_pEventGameServer->CompareText(s_pszHwan131Mob, pMob->GetCodeName());
    if (nResult)
        return nResult;
    nResult = QuestScript::InquireItem(pPlayer, s_pszHwan131Proof, 2, (DWORD)-1);
    if (nResult)
        return nResult;
    QuestScript_RemoveItems((DWORD_PTR)s_pszHwan131Bell, pPlayer);
    DWORD dwResult = 0;
    pPlayer->AddItem_EXT(0, s_pszHwan131Proof, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
        return g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]",
                                       pPlayer->GetJID());
    pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[9], 1, 0);
    CBasicQuest::OnEvent04(pPlayer, nEvent, nKind, pMob);
    return CheckComplete(pPlayer, 0, 0, NULL, 0);
}

// 70 (sub_8F4770, folded; C135, QNO_CH_HWAN_1_4.cpp): CBasicQuest::UpdateHwanSpots.
template <class TQuest>
INT_PTR CQHwan131<TQuest>::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    return UpdateHwanSpots(pPlayer, pNPC);
}
