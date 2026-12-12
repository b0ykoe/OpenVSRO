#include "SR_GameServer/Quest/QNO_EU_EASTEU_21.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData, GOBJ_ENTRY_POINT
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // GOBJ_PARTY_INFO
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QNO_EU_IVY_3.h"      // CQNO_EU_IVY_3 (slot 23)
#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_16.h" // CQNO_TQ_BAEKRYOUNG_17 (slot 23)
#include "SR_GameServer/Quest/QNO_TQ_ORNAMENT_4.h" // CQNO_TQ_ORNAMENT_4 (slot 23)
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TombTalk

// QNO_EU_EASTEU_21.cpp: the quest objects of this .obj.

// sub_8B6130 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_HORSE_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_HORSE_3, g_QNO_CA_HORSE_3, "QNO_CA_HORSE_3")

// sub_8B4DD0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_21", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_21, g_QNO_EU_EASTEU_21, "QNO_EU_EASTEU_21")

// sub_8B20C0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_19", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_19, g_QNO_EU_EASTEU_19, "QNO_EU_EASTEU_19")

// QNO_EU_EASTEU_21::OnAfterActivated::vf01 (0x8B3160; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_EU_EASTEU_21)

// 0xC676A4: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_EU_EASTEU_21::g_InstanceWorld = { 1, 1 };

// QNO_EU_EASTEU_21::OnInstanceInvitaionAnswered::vf01 (0x8B3040; template Q011).
QUEST_ON_INSTANCE_INVITATION_ANSWERED_PARTY(QNO_EU_EASTEU_21)

// 0xC82708: the quest ID of QNO_EU_EASTEU_21 (0 until a handler of the quest looks it up).
DWORD QNO_EU_EASTEU_21::g_dwQuestID;

// QNO_EU_EASTEU_21::OnLeaveWorld::vf01 (0x8B4400; template Q022).
QUEST_ON_LEAVE_WORLD_TIMER(QNO_EU_EASTEU_21)

// QNO_EU_EASTEU_21::OnSetupQuest::vf01 (0x8B4AE0; C137, diffed with the other instance quests).
QUEST_ON_SETUP_INSTANCE(QNO_EU_EASTEU_21)

// QNO_EU_EASTEU_21::OnEnterWorld::vf01 (0x8B44F0; C137).
QUEST_ON_ENTER_WORLD_INSTANCE(QNO_EU_EASTEU_21)

// QNO_EU_EASTEU_21::OnPartyStatusChanged::vf01 (sub_8BBB40, folded; C137).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_EU_EASTEU_21, QUEST_PARTY_LEAVE_REQ)

// QNO_EU_EASTEU_21::OnDead::vf01 (0x8B3280; C137).
QUEST_ON_DEAD_TELEPORT(QNO_EU_EASTEU_21, "MOB_QT_01_KERBEROS", "SN_TALK_QNO_EU_EASTEU_21_15", 1, 0)

// QNO_EU_EASTEU_21::OnUpdate::vf01 (0x8B3910; C138).
QUEST_ON_UPDATE_INSTANCE(QNO_EU_EASTEU_21, "MOB_QT_01_KERBEROS", "KERBEROS", (void)0,
    QUEST_UPDATE_STATE0_TALK(QNO_EU_EASTEU_21, "KERBEROS", "SN_TALK_QNO_EU_EASTEU_21_14"), 1,
    "SN_TALK_QNO_EU_EASTEU_21_21", "SN_TALK_QNO_EU_EASTEU_21_16", "SN_TALK_QNO_EU_EASTEU_21_17",
    "SN_TALK_QNO_EU_EASTEU_21_19", QUEST_USER_STATE_LEAVE_TIME(QNO_EU_EASTEU_21),
    QUEST_USER_LEAVE_STATE(QNO_EU_EASTEU_21))

// ---------------------------------------------------------------------------------------------
// CQNO_EU_EASTEU_19's slots (C131; slots 3 / 37 are the folded bodies in QNO_CA_WAREHOUSE_1.cpp,
// slot 23 the one in QNO_EU_EASTEU_12.cpp).

namespace
{
const char* const s_pszEast19Item1 = "ITEM_QNO_EU_EASTEU_19_01";
const char* const s_pszEast19Item2 = "ITEM_QNO_EU_EASTEU_19_02";
const char* const s_pszEast19Item3 = "ITEM_QNO_EU_EASTEU_19_03";
const char* const s_pszEast19Mob = "MOB_QT_01_LADON";

inline void SendEast19Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// The place of vf01 (region 25420, 126 / -41 / 1863); +0A is a stack value (0 here).
inline void SetEast19Place(GOBJ_PLACE* pPlace)
{
    QuestScript::ClearPlace(pPlace);
    pPlace->wRegionID = 25420;
    pPlace->x = 126.0f;
    pPlace->y = -41.0f;
    pPlace->z = 1863.0f;
}
}  // namespace

// vf55 (0x8B2130). The stores in the binary's order; the gather mission's item count is not
// set (as the binary: the constructor leaves it). With the reward the item _01 is registered
// (its result not read) and 1 returned.
int CQNO_EU_EASTEU_19::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 19;
    m_pCondition->m_nMinLevel = 9;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 2;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 50.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_WITCH";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_19";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)s_pszEast19Mob;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszEast19Item2;
    m_vecMission.push_back(pGather);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_19";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszEast19Item3;
    pBring->m_adw19[1] = 30;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_19_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_19_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_19_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_19_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_19_14";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_19_05";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_19_06";
    int nResult = LoadReward(m_dwID, 1);
    if (!nResult)
        return nResult;
    RegisterAtItem(s_pszEast19Item1);
    return 1;
}

// vf22 (0x8B2420; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the progress page 1; running with a reward: pay step 1, saved, the reward window (page 3) or
// the fail text (page 0); without one: holding _03 the "cannot" text (page 0), else the same
// game day (the WORD m_w0C) "_10" (page 0) or the give-again page 10 ("_07", the answer "_08");
// status 2: page 3 with the reward text as a menu (the answer m_apszAnswer[5]). Kind 1: the
// spots. Kind 2, status 4: page 1 accepts with a free slot (30 _03 given, the AddItem_EXT
// result not read; no slot: the fail text with the answer m_apszAnswer[5]), page 2 closes;
// otherwise page 3 pays and takes the items (QuestScript::PayAndTakeItems, slot 103), page 10
// gives the NPC mission items (kind 2) again (2: page 0; else the game day, saved, closed and the
// spots), pages 0 / 2 close and update the spots; then the menu closed, COMMON_END after a pay
// and the spots. The binary returns void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_EU_EASTEU_19::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
        if (pPlayer->GetQuestStatus(m_dwID) == 2)
        {
            pMenu->m_dwPage = 3;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1,
                                         dwHandler);
        }
        if (!QuestScript::IsInProgress(pPlayer, m_dwID))
            return 0;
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
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (QuestScript::InquireItem(pPlayer, s_pszEast19Item3, 2, (DWORD)-1))
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (pData->m_w0C == (WORD)g_pEventGameServer->GetGameDay())
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_19_10",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 10;
        const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_19_08";
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_19_07", &pszAnswer,
                                     1, dwHandler);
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
        DWORD dwSlots = 0;
        if (!(BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[5], 1,
                                         dwHandler);
        DWORD dwResult = 0;
        pPlayer->AddItem_EXT(0, s_pszEast19Item3, 30, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                     dwHandler);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
        bPaid = QuestScript::PayAndTakeItems(this, pPlayer, pNPC);
        break;
    case 10:
        if (GiveMissionItems(pPlayer, (IGObj*)dwHandler, 2) == 2)
        {
            pMenu->m_dwPage = 0;
        }
        else
        {
            pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        break;
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (0x8B29E0; __stdcall in the binary, the quest is not read): 1.
int CQNO_EU_EASTEU_19::TakeQuestItems(IGObj* pPlayer)
{
    QuestScript_RemoveItems((DWORD_PTR)s_pszEast19Item1, pPlayer);
    QuestScript_RemoveItems((DWORD_PTR)s_pszEast19Item2, pPlayer);
    QuestScript_RemoveItems((DWORD_PTR)s_pszEast19Item3, pPlayer);
    return 1;
}

// vf38 (0x8B2A10; event 24): no roll, the item always (slot 69 with the code name).
int CQNO_EU_EASTEU_19::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::TimeBarItemRoll(this, pPlayer, -1, s_pszEast19Item1, NULL);
}

// vf01 (0x8B2AB0; player, item). _03 (not running 1 / 7 / 8 or no data: "cannot use"): within
// 400 of the place, below 20 _01 and with a free slot the time bar of 10 (data +4), else _12 /
// "cannot use" / _11. _01 (also not at status 8): below 20 _02, within 400: MOB_QT_01_LADON
// spawned in the quest's world (m_570) at the player's position (copied without the region
// test of slot 86) with a random angle (rand() / 32767 * 2 pi, as a WORD) and distance (20 ..
// 100); else "cannot use" / _13. The monster's result is not read. The messages go with 1, 0.
int CQNO_EU_EASTEU_19::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    BYTE byRaise = 1;
    if (g_pEventGameServer->CompareText(s_pszEast19Item3, pItem->GetCodeName()))
    {
        if (g_pEventGameServer->CompareText(s_pszEast19Item1, pItem->GetCodeName()))
            return 0;
        byRaise = 2;
    }
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || !QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        SendEast19Message(pPlayer, "UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM");
        return 0;
    }
    DWORD dwSlots = 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    if (byRaise == 1)
    {
        QuestScript::ClearPlace(&placePlayer);
        GetObjPlace(pPlayer, &placePlayer);
        SetEast19Place(&placeTarget);
        if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 400))
        {
            SendEast19Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_19_12");
            return 0;
        }
        if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszEast19Item1, 2, (DWORD)-1) >= 20)
        {
            SendEast19Message(pPlayer, "UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM");
            return 0;
        }
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
        {
            SendEast19Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_19_11");
            return 0;
        }
        pPlayer->SendQuestStartTimeBar(m_dwID, 10);
        pData->m_byRemainTime = 10;
        pPlayer->SaveQuestNow(m_dwID);
        return 1;
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 8 ||
        (unsigned int)QuestScript::InquireItem(pPlayer, s_pszEast19Item2, 2, (DWORD)-1) >= 20)
    {
        SendEast19Message(pPlayer, "UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM");
        return 0;
    }
    QuestScript::ClearPlace(&placePlayer);
    GetObjPlace(pPlayer, &placePlayer);
    SetEast19Place(&placeTarget);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 400))
    {
        SendEast19Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_19_13");
        return 0;
    }
    GOBJ_ENTRY_POINT* pPos = (GOBJ_ENTRY_POINT*)operator new(sizeof(GOBJ_ENTRY_POINT));
    pPlayer->GetPosInfo(pPos);
    if (!pPos)
    {
        operator delete(NULL);
        return 0;
    }
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    fUnit = (float)((double)rand() / 32767.0);
    float fRadius = (float)(fUnit * 80.0 + 20.0);
    GOBJ_PLACE placeSpawn;
    QuestScript::ClearPlace(&placeSpawn);
    placeSpawn.wRegionID = pPos->wRegionID;
    placeSpawn.pos = pPos->vPos;
    const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszEast19Mob));
    if (!pRefMob)
    {
        operator delete(pPos);
        return 0;
    }
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszEast19Mob), 0);
    DWORD dwAngle = (WORD)(int)fAngle;
    g_pEventGameServer->SpawnMonster((const DWORD*)&m_570, 1,
                                     (DWORD)((const RefObjCommon*)pRefMob)->ID,
                                     dwAI, placeSpawn, dwAngle, fRadius, NULL, 0);
    operator delete(pPos);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CQNO_EU_EASTEU_21's slots (C131).

namespace
{
const char* const s_pszEast21Key = "ITEM_QNO_EU_EASTEU_21_01";

// The talk of the tomb quest shape: the key item is the only item (no use / done item); the
// accept gives no items; the pay deletes the key.
const QuestScript::sTombQuestTexts s_East21Texts = {
    s_pszEast21Key, s_pszEast21Key, s_pszEast21Key,
    "SN_TALK_QNO_EU_EASTEU_21_11", "SN_TALK_QNO_EU_EASTEU_21_17",
    "SN_TALK_QNO_EU_EASTEU_21_18", NULL, NULL, TRUE, TRUE};
}  // namespace

// vf55 (0x8B4E40). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions.
int CQNO_EU_EASTEU_21::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_20"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 20;
    m_pCondition->m_nMinLevel = 9;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_bRetryAfterDrop = 1;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_EU_EASTEU_21");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_EASTEU_21::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_EU_EASTEU_21::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_EU_EASTEU_21::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_21";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_KERBEROS";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_21";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszEast21Key;
    pBring->m_adw19[1] = 1;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_21_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_21_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_21_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_21_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_21_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_21_06";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_21_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_21_18";
    m_pszTalkParty = "SN_TALK_QNO_EU_EASTEU_21_20";
    return LoadReward(m_dwID, 1) != 0;
}

// vf24 (0x8B5220; player, event, kind, the monster; group with CQNO_TQ_GENERALORDER_4's
// 0x8D5150). The kill missions (kind 2): a counted kill marks the missions (100), completes the
// quest, updates the result of mission kind 4 and removes _01. eax: 0 without quest data or
// party, else the handler vector (the loop's end test).
INT_PTR CQNO_EU_EASTEU_21::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    if (!CheckParty(pPlayer))
        return 0;
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        sQuestMissionHead* pMission = m_vecMission.at(nMission);
        if (!(*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pMob))
            continue;
        pData->m_byMissionMask = 100;
        pPlayer->SaveQuestNow(m_dwID);
        CheckComplete(pPlayer, 0, 1, NULL, 0);
        UpdateMissionResult(pPlayer, 4, pMission->m_by08, 1);
        QuestScript_RemoveItems((DWORD_PTR)s_pszEast21Key, pPlayer);
    }
    return (INT_PTR)&m_vecMissionHandler;
}

// vf22 (0x8B53D0): the tomb talk with the mission accept and the key deleted by the pay.
INT_PTR CQNO_EU_EASTEU_21::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::TombTalk(this, pNPC, nKind, pPlayer, s_East21Texts);
}

// vf103 (0x8B5A70, group Q042 with CQNO_EU_IVY_3 / CQNO_CA_GORIA_7): 21 minutes; the members'
// quest data after the world test; a member without an earlier run needs _01. The binary
// returns a char.
BOOL CQNO_EU_EASTEU_21::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1260000, "SN_TALK_QNO_EU_EASTEU_21_22",
                                            s_pszEast21Key, FALSE);
}

// vf01 (0x8B5D40; player, item). The leader's slot 103 result is not read. Always 0.
int CQNO_EU_EASTEU_21::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszEast21Key, pItem->GetCodeName()))
        return 0;
    if (!pPlayer->GetQuestData(m_dwID) || !QuestScript::IsInProgress(pPlayer, m_dwID) ||
        pPlayer->GetTeleportState())
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeGate;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeGate);
    GetObjPlace(pPlayer, &placePlayer);
    placeGate.x = 886.0f;
    placeGate.y = 854.0f;
    placeGate.z = 8.0f;
    placeGate.wRegionID = 24902;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeGate, 600))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_21_10", 1, 0);
        return 0;
    }
    if (!IsInSharedParty(pPlayer))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_21_08", 1, 0);
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info))
    {
        if (*(const DWORD*)info.ab0D != pPlayer->GetJID())
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_21_09", 1, 0);
            return 0;
        }
        CreateInstance(pPlayer);
    }
    return 0;
}

// sub_8B5F90 (slot 23 of CQNO_EU_EASTEU_21 and, by identical code folding, of
// CQNO_TQ_ORNAMENT_4, CQNO_EU_IVY_3, CQNO_TQ_BAEKRYOUNG_17, CQNO_CA_GORIA_7,
// CQNO_TQ_GENERALORDER_4 (the last two get it with their chunks)).
INT_PTR CQNO_EU_EASTEU_21::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::StampDayThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

INT_PTR CQNO_TQ_ORNAMENT_4::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::StampDayThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

INT_PTR CQNO_EU_IVY_3::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::StampDayThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

INT_PTR CQNO_TQ_BAEKRYOUNG_17::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::StampDayThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// vf55 (0x8B61A0; C141). The stores in the binary's order.
int CQNO_CA_HORSE_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_HORSE_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 29;
    m_pCondition->m_nMinLevel = 19;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HORSE";
    m_pNPCList->m_apszNPC[1] = "NPC_CA_WAREHOUSE";
    m_apszAnswer[5] = "SN_TALK_COMMON_OK";
    m_vecMissionNPC.push_back(std::string("NPC_CA_WAREHOUSE"));
    m_vecNPC2.push_back(std::string("NPC_CA_HORSE"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CA_WAREHOUSE";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_HORSE_3";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 30;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CA_HORSE_2_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CA_HORSE_3_06";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CA_HORSE_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_HORSE_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_HORSE_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_HORSE_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_HORSE_3_04";
    m_pszTalkFail = "SN_TALK_QNO_CA_HORSE_3_05";
    m_pszChatDeliver = "SN_TALK_QNO_CA_HORSE_3_07";
    return LoadReward(m_dwID, 0) != 0;
}
