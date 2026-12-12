#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_10.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_5.h"   // CQNO_RM_OLDWOMAN_6 (slot 43, C127)
#include "SR_GameServer/Quest/QNO_EU_EASTEU_21.h"    // CQNO_EU_EASTEU_21 (slot 43, C131)
#include "SR_GameServer/Quest/QNO_EU_IVY_3.h"        // CQNO_EU_IVY_3 (slot 43)
#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_16.h" // CQNO_TQ_BAEKRYOUNG_17 (slot 43)
#include "SR_GameServer/Quest/QNO_TQ_ORNAMENT_4.h"   // CQNO_TQ_ORNAMENT_4 (slot 43, C131)
#include "SR_GameServer/Quest/QuestScriptUtil.h"     // QuestScript::KeepEvent26Value

// QNO_TQ_BAEKRYOUNG_10.cpp: the quest objects of this .obj.

// sub_8E46A0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_11", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_11, g_QNO_TQ_BAEKRYOUNG_11, "QNO_TQ_BAEKRYOUNG_11")

// sub_8E2C80 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_9", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_9, g_QNO_TQ_BAEKRYOUNG_9, "QNO_TQ_BAEKRYOUNG_9")

// sub_8E3BE0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_10", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_10, g_QNO_TQ_BAEKRYOUNG_10, "QNO_TQ_BAEKRYOUNG_10")

// 0xC676BC: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_TQ_BAEKRYEOUNG_10::g_InstanceWorld = { 1, 1 };

// QNO_TQ_BAEKRYEOUNG_10::OnInstanceInvitaionAnswered::vf01 (0x8E3070; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_TQ_BAEKRYEOUNG_10)

// 0xC82734: the quest ID of QNO_TQ_BAEKRYEOUNG_10 (0 until a handler of the quest looks it up).
DWORD QNO_TQ_BAEKRYEOUNG_10::g_dwQuestID;

// QNO_TQ_BAEKRYEOUNG_10::OnLeaveWorld::vf01 (0x8E33C0; template Q024).
QUEST_ON_LEAVE_WORLD_STEP(QNO_TQ_BAEKRYEOUNG_10)

// QNO_TQ_BAEKRYEOUNG_10::OnSetupQuest::vf01 (0x8E38F0; C138; the code name QNO_TQ_BAEKRYOUNG_10).
QUEST_ON_SETUP_INSTANCE_NAMED(QNO_TQ_BAEKRYEOUNG_10, "QNO_TQ_BAEKRYOUNG_10")

// QNO_TQ_BAEKRYEOUNG_10::OnEnterWorld::vf01 (0x8E3470; C138).
QUEST_ON_ENTER_WORLD_SCRIPT(QNO_TQ_BAEKRYEOUNG_10, (void)0)

// QNO_TQ_BAEKRYEOUNG_10::OnUpdate::vf01 (0x8E30D0; C138). {player}: 2 without one, in another
// world or before the layer set-up. The ticks since _LastTime go to _ElapsedTime. Step 0: the
// player enters the script mode (slot 196: "QNO_TQ_BAEKRYOUNG_10", 39) and _Step 1. Step 1: while
// the body mode (slot 64) is 2 nothing (0); else after 39 s step 2. Step 2: every user's quest
// data gets m_bStarted 2 and the mission mask 0, is saved and the user leaves (no quest data:
// an assert, the user leaves and 2); the world is closed (slot 30). Then the end check: a user
// with no achievement count of the quest ends it (0) while its status is 1, else it leaves;
// when none ended it the world is closed and the handler unlinks itself. 0.
// In the binary _Step 1 is an 8-byte value with an unwritten high DWORD.
int QNO_TQ_BAEKRYEOUNG_10::OnUpdate::Handle(CGameEventArg* pArg)
{
    IGObj* pPlayer = NULL;
    pArg->Read(&pPlayer, sizeof(pPlayer));
    if (!pPlayer)
        return 2;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != QNO_TQ_BAEKRYEOUNG_10::g_InstanceWorld.wGameWorldID)
        return 2;
    DWORD* pInit = QUEST_LAYER_DWORD(QNO_TQ_BAEKRYEOUNG_10, "Initialized");
    DWORD* pStep = QUEST_LAYER_DWORD(QNO_TQ_BAEKRYEOUNG_10, "Step");
    if (!*pInit)
        return 2;
    GObjUserMap* pUsers = pPlayer->GetInstanceWorldUsers();
    DWORD* pElapsed = QUEST_LAYER_DWORD(QNO_TQ_BAEKRYEOUNG_10, "ElapsedTime");
    DWORD* pLast = QUEST_LAYER_DWORD(QNO_TQ_BAEKRYEOUNG_10, "LastTime");
    *pElapsed += g_pEventGameServer->GetTick() - *pLast;
    *pLast = g_pEventGameServer->GetTick();
    if (*pStep == 0)
    {
        __int64 nStep = 1;
        pPlayer->EnterScriptMode((DWORD_PTR)"QNO_TQ_BAEKRYOUNG_10", 39);
        pPlayer->SetWorldLayerData("QNO_TQ_BAEKRYEOUNG_10_Step", &nStep);
    }
    else if (*pStep == 1)
    {
        if (pPlayer->GetBodyMode() == 2)
            return 0;
        if (*pElapsed >= 39000)
            *pStep = 2;
    }
    else if (*pStep == 2)
    {
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
        {
            CGObj* pUser = it->second;
            if (!pUser)
                continue;
            sBasicQuestData* pData = (sBasicQuestData*)pUser->GetQuestData(
                QNO_TQ_BAEKRYEOUNG_10::g_dwQuestID);
            if (!pData)
            {
                BSAssertFail();
                pUser->LeaveWorldReq();
                return 2;
            }
            pData->m_bStarted = 2;
            pData->m_byMissionMask = 0;
            pUser->SaveQuestNow(QNO_TQ_BAEKRYEOUNG_10::g_dwQuestID);
            pUser->LeaveWorldReq();
        }
        QUEST_CLOSE_INSTANCE_WORLD();
    }
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pUser = it->second;
        if (!pUser)
            continue;
        BYTE byStatus = pUser->GetQuestStatus(QNO_TQ_BAEKRYEOUNG_10::g_dwQuestID);
        if (pUser->GetQuestAchievementCount(QNO_TQ_BAEKRYEOUNG_10::g_dwQuestID))
            continue;
        if (byStatus == 1)
            return 0;
        pUser->LeaveWorldReq();
    }
    QUEST_CLOSE_INSTANCE_WORLD();
    Unlink();
    return 0;
}

// sub_8E3FB0 (C127; slot 43 of CQNO_RM_OLDWOMAN_6 and, by identical code folding, of
// CQNO_CA_GORIA_7 / CQNO_CH_HWAN_1_1 / 1_5 / 2_1 / 2_5 / CQNO_EU_EASTEU_21, whose classes get it
// with their chunks): event 26 (a DWORD value in the fourth argument) kept in the quest data
// when m_w0A and m_w0C are both 0: the high WORD in m_w0A, the low WORD in m_w0C, then saved.
// The quest data is not checked for NULL. eax: the save result, else the quest data.
// C131: the body is QuestScript::KeepEvent26Value; the other classes' slots forward there too.
INT_PTR CQNO_RM_OLDWOMAN_6::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// sub_8E3FB0: slot 43 of CQNO_EU_EASTEU_21, CQNO_TQ_ORNAMENT_4 (C131), CQNO_EU_IVY_3 (C127) and
// CQNO_TQ_BAEKRYOUNG_17 (C128; the class fix of C131).
INT_PTR CQNO_EU_EASTEU_21::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

INT_PTR CQNO_TQ_ORNAMENT_4::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

INT_PTR CQNO_EU_IVY_3::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

INT_PTR CQNO_TQ_BAEKRYOUNG_17::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                         IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_BAEKRYOUNG_10's slots (C133): CQNO_TQ_BAEKRYOUNG_13's setup with a dialog mission at
// NPC_CH_SINMU (diffed) and its own talk.

// vf55 (0x8E3C50). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the mission.
int CQNO_TQ_BAEKRYOUNG_10::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_9"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL_SP";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_SINMU";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_TQ_BAEKRYEONG_10");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_TQ_BAEKRYEOUNG_10::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_TQ_BAEKRYEOUNG_10::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_TQ_BAEKRYEOUNG_10::g_InstanceWorld.wRegionID = 1;
    m_vecMissionNPC.push_back(std::string("NPC_CH_SINMU"));
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL_SP"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_CH_SINMU";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_BAEKRYOUNG_10_01";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_GENARAL_SP_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_SINMU_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_BAEKRYEONG_10_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_10_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_BAEKRYEONG_10_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_BAEKRYEONG_10_09";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8E4000; pNPC, event, the answer kind, player; checked in the asm). Every page uses
// handler 0 (NPC_CH_GENARAL_SP). Kind 0: status 4 page 1 (the progress text, answers 1 / 2);
// running with a reward "SN_TALK_QNO_TQ_BAEKRYEONG_10_09" with the answer "_10" (page 20),
// without one "_15" with the answer "_03" (page 0); status 2 the reward window (page 3).
// Kind 1: the spots. Kind 2, status 4: page 1 accepts (answer 5: the quest started and the
// accept text; another answer the "no reward" text), page 2 closes. Kind 2 otherwise: page 0
// (answer 5: the menu closed, the position saved as the last teleport position and the instance
// entered (slot 104); else closed), page 2 closes (no spots), page 3 pays, page 20 shows "_11"
// with the answer "_12" (page 30), page 30 the reward window "_13" (page 3); then the menu
// closed, COMMON_END after a pay, and the spots. The 7-argument ShowMenu pushes the decompiler
// cut are the usual (0, 0). The binary returns void: eax is the last call's result here (0
// otherwise).
INT_PTR CQNO_TQ_BAEKRYOUNG_10::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    pPlayer->GetQuestData(m_dwID);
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
            if (HasReward(pPlayer))
            {
                pMenu->m_dwPage = 20;
                const char* pszAnswer = "SN_TALK_QNO_TQ_BAEKRYEONG_10_10";
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkReward, &pszAnswer, 1,
                                             dwHandler);
            }
            pMenu->m_dwPage = 0;
            const char* pszAnswer = "SN_TALK_QNO_TQ_BAEKRYEONG_10_03";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_10_15",
                                         &pszAnswer, 1, dwHandler);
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
                                         dwHandler);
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
    {
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        pPlayer->TerminateMenu();
        if (dwResponse == 5)
        {
            pPlayer->SaveCurPosAsLastTelPosition();
            EnterInstance(pPlayer);
        }
        break;
    }
    case 2:
        pPlayer->TerminateMenu();
        return 0;   // eax: TerminateMenu's (void; the tail jump of the original)
    case 3:
    {
        sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (PayQuest(pPlayer, pNPC, 1))
            bPaid = TRUE;
        else
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        break;
    }
    case 20:
    {
        pMenu->m_dwPage = 30;
        const char* pszAnswer = "SN_TALK_QNO_TQ_BAEKRYEONG_10_12";
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_10_11",
                                     &pszAnswer, 1, dwHandler);
    }
    case 30:
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4,
                                         (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_10_13",
                                         dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (0x8E4480, group Q044): 45 s.
BOOL CQNO_TQ_BAEKRYOUNG_10::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateInstanceUnchecked(this, pPlayer, 45000);
}

// sub_902360 (slot 104, folded; QNO_CH_HWAN_2_1.cpp).
int CQNO_TQ_BAEKRYOUNG_10::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// sub_8FA980 (slot 29, folded; QNO_EU_HWAN_1_1.cpp).
INT_PTR CQNO_TQ_BAEKRYOUNG_10::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                         IGObj* /*pOther*/)
{
    return QuestScript::ResetDialogQuest(this, pPlayer, NULL);
}

// sub_8E3FB0 (slot 43, folded; this .obj).
INT_PTR CQNO_TQ_BAEKRYOUNG_10::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                         IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// vf55 (0x8E2CF0; C141). The stores in the binary's order.
int CQNO_TQ_BAEKRYOUNG_9::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_8"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL_SP";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_MOONSHADOW";
    m_vecMissionNPC.push_back(std::string("NPC_CH_MOONSHADOW"));
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL_SP"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw1A[1] = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_MOONSHADOW";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_BAEKRYOUNG_9_01";
    pDeliver->m_by19 = 2;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_TQ_BAEKRYEONG_9_03";
    pDeliver->m_adw42[1] = (DWORD_PTR)"ITEM_QNO_TQ_BAEKRYEONG_9_01";
    pDeliver->m_by6A = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_TQ_BAEKRYEONG_9_02";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_9_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_9_09";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_9_10";
    pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_9_08";
    pDeliver->m_byBF = 1;
    pDeliver->m_adwC0[10] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_9_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_GENARAL_SP_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_MOONSHADOW_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_BAEKRYEONG_9_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_9_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_BAEKRYEONG_9_03";
    m_pszTalkFail = "SN_TALK_QNO_TQ_BAEKRYEONG_9_05";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_BAEKRYEONG_9_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_BAEKRYEONG_9_11";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_BAEKRYEONG_9_12";
    m_pszChatComplete = "SN_TALK_QNO_TQ_BAEKRYEONG_9_13";
    return LoadReward(m_dwID, 0) != 0;
}

// vf55 (0x8E4710; C141). The stores in the binary's order.
int CQNO_TQ_BAEKRYOUNG_11::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_10"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL_SP";
    m_pNPCList->m_apszNPC[1] = "NPC_KT_ACCESSORY";
    m_vecMissionNPC.push_back(std::string("NPC_KT_ACCESSORY"));
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL_SP"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_KT_ACCESSORY";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_BAEKRYOUNG_11_01";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_TQ_BAEKRYEONG_11_01";
    pDeliver->m_by6A = 2;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_TQ_BAEKRYEONG_11_02";
    pDeliver->m_adw6B[1] = 100;
    pDeliver->m_adw93[1] = (DWORD_PTR)"ITEM_QNO_TQ_BAEKRYEONG_11_03";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_11_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_11_07";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_11_08";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_GENARAL_SP_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_KT_ACCESSORY_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_BAEKRYEONG_11_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_11_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_BAEKRYEONG_11_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_BAEKRYEONG_11_04";
    m_pszTalkFail = "SN_TALK_QNO_TQ_BAEKRYEONG_11_05";
    m_pszTalkReward = "SN_TALK_QNO_TQ_BAEKRYEONG_11_09";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_BAEKRYEONG_11_10";
    m_pszChatComplete = "SN_TALK_QNO_TQ_BAEKRYEONG_11_11";
    return LoadReward(m_dwID, 0) != 0;
}
