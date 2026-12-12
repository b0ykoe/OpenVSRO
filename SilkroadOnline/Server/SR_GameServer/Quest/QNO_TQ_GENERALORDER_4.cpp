#include "SR_GameServer/Quest/QNO_TQ_GENERALORDER_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // GOBJ_PARTY_INFO
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/QuestBase.h"         // COnEventZoneEntered
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::CreatePartyInstance

// QNO_TQ_GENERALORDER_4.cpp: the quest objects of this .obj.

// sub_8D5E70 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_ORNAMENT_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_ORNAMENT_2, g_QNO_TQ_ORNAMENT_2, "QNO_TQ_ORNAMENT_2")

// sub_8D1E20 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_GENERALORDER_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_GENERALORDER_1, g_QNO_TQ_GENERALORDER_1, "QNO_TQ_GENERALORDER_1")

// sub_8D4D80 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_GENERALORDER_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_GENERALORDER_4, g_QNO_TQ_GENERALORDER_4, "QNO_TQ_GENERALORDER_4")

// QNO_TQ_GENERALORDER_4::OnDeadForGeneral1::vf01 (0x8D23C0; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_GENERALORDER_4, OnDeadForGeneral1, "MOB_QT_TQ_NORTHGUARDIAN", "SN_TALK_QNO_TQ_GENERALORDER_4_07")

// QNO_TQ_GENERALORDER_4::OnDeadForGeneral2::vf01 (0x8D2520; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_GENERALORDER_4, OnDeadForGeneral2, "MOB_QT_TQ_SOUTHGUARDIAN", "SN_TALK_QNO_TQ_GENERALORDER_4_10")

// QNO_TQ_GENERALORDER_4::OnDeadForGeneral3::vf01 (0x8D2680; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_GENERALORDER_4, OnDeadForGeneral3, "MOB_QT_TQ_WESTGUARDIAN", "SN_TALK_QNO_TQ_GENERALORDER_4_13")

// QNO_TQ_GENERALORDER_4::OnAfterActivated::vf01 (0x8D22A0; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_TQ_GENERALORDER_4)

// 0xC676B0: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_TQ_GENERALORDER_4::g_InstanceWorld = { 1, 1 };

// QNO_TQ_GENERALORDER_4::OnInstanceInvitaionAnswered::vf01 (0x8D2180; template Q011).
QUEST_ON_INSTANCE_INVITATION_ANSWERED_PARTY(QNO_TQ_GENERALORDER_4)

// 0xC82728: the quest ID of QNO_TQ_GENERALORDER_4 (C138).
DWORD QNO_TQ_GENERALORDER_4::g_dwQuestID;

// QNO_TQ_GENERALORDER_4::OnSetupQuest::vf01 (0x8D4A90; C138).
QUEST_ON_SETUP_INSTANCE(QNO_TQ_GENERALORDER_4)

// QNO_TQ_GENERALORDER_4::OnEnterWorld::vf01 (0x8D4340; C138).
QUEST_ON_ENTER_WORLD_INSTANCE_TQ(QNO_TQ_GENERALORDER_4)

// QNO_TQ_GENERALORDER_4::OnLeaveWorld::vf01 (0x8D42A0; C138).
QUEST_ON_LEAVE_WORLD_TIMER_TQ(QNO_TQ_GENERALORDER_4)

// QNO_TQ_GENERALORDER_4::OnPartyStatusChanged::vf01 (sub_8D7270, folded; C138).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_TQ_GENERALORDER_4, QUEST_PARTY_LEAVE_BAN)

// QNO_TQ_GENERALORDER_4::OnUpdate::vf01 (0x8D2F00; C139 porter, QUEST_ON_UPDATE_TQ).
QUEST_ON_UPDATE_TQ(QNO_TQ_GENERALORDER_4, "MOB_QT_TQ_NORTHGUARDIAN", "MOB_QT_TQ_SOUTHGUARDIAN", "MOB_QT_TQ_WESTGUARDIAN", "MOB_QT_TQ_EASTGUARDIAN", QUEST_TQ_RADIUS_GENERAL,
                   "SN_TALK_QNO_TQ_GENERALORDER_4_06", "SN_TALK_QNO_TQ_GENERALORDER_4_09", "SN_TALK_QNO_TQ_GENERALORDER_4_12", "SN_TALK_QNO_TQ_GENERALORDER_4_15",
                   "SN_TALK_QNO_TQ_GENERALORDER_4_24", "SN_TALK_QNO_TQ_GENERALORDER_4_22", "SN_TALK_QNO_TQ_GENERALORDER_4_23",
                   "SN_TALK_QNO_TQ_GENERALORDER_4_08", "SN_TALK_QNO_TQ_GENERALORDER_4_11", "SN_TALK_QNO_TQ_GENERALORDER_4_14", "SN_TALK_QNO_TQ_GENERALORDER_4_17")

// QNO_TQ_GENERALORDER_4::OnDeadForGeneral4::vf01 (0x8D27E0; C139 porter, QUEST_ON_DEAD_FOR_GENERAL4).
QUEST_ON_DEAD_FOR_GENERAL4(QNO_TQ_GENERALORDER_4, "MOB_QT_TQ_EASTGUARDIAN", "SN_TALK_QNO_TQ_GENERALORDER_4_16", QUEST_TQ_POINT_GENERAL)

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_GENERALORDER_4's slots (C132).

// vf55 (0x8D4DF0). CQNO_TQ_ORNAMENT_4's setup with the general's texts (diffed; no item
// registered, the deliver chat _21). Without the instance world (or one that is not of type 1)
// 0 before the handler and the mission.
int CQNO_TQ_GENERALORDER_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_GENERALORDER_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 90;
    m_pCondition->m_nMinLevel = 88;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 0;
    m_bRetryAfterDrop = 1;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_TQ_GENERALORDER_4");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_TQ_GENERALORDER_4::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_TQ_GENERALORDER_4::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_TQ_GENERALORDER_4::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_GENERALORDER_4_01";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_TQ_EASTGUARDIAN";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_GENERALORDER_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_GENERALORDER_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_GENERALORDER_4_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_GENERALORDER_4_04";
    m_pszTalkFail = "SN_TALK_QNO_TQ_GENERALORDER_4_05";
    m_pszTalkReward = "SN_TALK_QNO_TQ_GENERALORDER_4_18";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_GENERALORDER_4_21";
    m_pszChatComplete = "SN_TALK_QNO_TQ_GENERALORDER_4_19";
    m_pszTalkParty = "SN_TALK_QNO_TQ_GENERALORDER_4_26";
    return LoadReward(m_dwID, 0) != 0;
}

// vf24 (0x8D5150; player, event, kind, the monster; CQNO_EU_EASTEU_21::OnEvent04 without the
// item removal). The kill missions (kind 2): a counted kill marks the missions (100), completes
// the quest and updates the result of mission kind 4. eax: 0 without quest data or party, else
// the handler vector (the loop's end test).
INT_PTR CQNO_TQ_GENERALORDER_4::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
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
    }
    return (INT_PTR)&m_vecMissionHandler;
}

// vf22 (0x8D52F0; pNPC, event, the answer kind, player). Kind 0: status 4 the progress page 1;
// running with a reward the pay step 1, saved, the reward window (page 3) or the fail text
// (page 0); without one in a valid party (slot 90) the party leader (the party DWORD +0D
// against the JID) gets "_25" when the start state is 5 (page 0), else page 20 with "_27"
// (the answers "_28" / COMMON_DENY; saved); another member "_30" (page 0); no party info no
// text; an invalid party the party text (page 2). Kind 1: the spots. Kind 2, status 4: page 1
// accepts (answer 5), page 2 closes. Otherwise: pages 0 / 2 close and update the spots, page 3
// pays, page 10 gives the items again (2: page 0, else closed and the spots), page 20 with the
// answer 5 enters the instance (slot 104) in a shared party (else the party text, page 2),
// another answer "_29" (page 0); then the menu closed, COMMON_END after a pay and the spots.
// The quest data read at the start is not NULL-checked (as in the binary). The binary returns
// void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_TQ_GENERALORDER_4::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if (HasReward(pPlayer))
            {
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
            if (!CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            int nResult = 0;
            GOBJ_PARTY_INFO info;
            if (!pPlayer->GetPartyInfo((DWORD_PTR)&info))
            {
                pMenu->m_dwPage = 2;
                nResult = QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_GENERALORDER_4_26",
                                                &m_apszAnswer[0], 1, dwHandler);
            }
            else if (*(const DWORD*)info.ab0D != pPlayer->GetJID())
            {
                pMenu->m_dwPage = 0;
                nResult = QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_GENERALORDER_4_30",
                                                &m_apszAnswer[0], 1, dwHandler);
            }
            else if (GetStartState(pPlayer, 1) == 5)
            {
                pMenu->m_dwPage = 0;
                nResult = QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_GENERALORDER_4_25",
                                                &m_apszAnswer[0], 1, dwHandler);
            }
            else
            {
                pMenu->m_dwPage = 20;
                const char* apszAnswer[2] =
                {
                    "SN_TALK_QNO_TQ_GENERALORDER_4_28", "SN_TALK_COMMON_DENY"
                };
                QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_GENERALORDER_4_27", apszAnswer,
                                      2, dwHandler);
                nResult = pPlayer->SaveQuestNow(m_dwID);
            }
            return nResult;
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
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0],
                                             1, dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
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
    case 10:
        if (GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8) == 2)
        {
            pMenu->m_dwPage = 0;
        }
        else
        {
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        break;
    case 20:
        if (pMenu->m_dwResponse != 5)
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_GENERALORDER_4_29",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        if (!IsInSharedParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        pPlayer->TerminateMenu();
        return EnterInstance(pPlayer);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (0x8D5920; CQNO_RM_OLDWOMAN_6::CreateInstance's copy): 31 minutes; the members' quest
// data first; no earlier-run / item test. The binary returns a char.
BOOL CQNO_TQ_GENERALORDER_4::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1860000,
                                            "SN_TALK_QNO_TQ_GENERALORDER_4_36", NULL, TRUE);
}

// vf104 (0x8D5BB0, group Q081).
int CQNO_TQ_GENERALORDER_4::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::LeaderRaiseInstance(this, pPlayer, "SN_TALK_QNO_TQ_GENERALORDER_4_21",
                                            "SN_TALK_QNO_TQ_GENERALORDER_4_26");
}

// sub_8B5F90 (slot 23, folded; QNO_EU_EASTEU_21.cpp by address).
INT_PTR CQNO_TQ_GENERALORDER_4::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::StampDayThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp by address).
INT_PTR CQNO_TQ_GENERALORDER_4::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                          IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// vf55 (0x8D1E90; C141). The stores in the binary's order.
int CQNO_TQ_GENERALORDER_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_INDIA";
    m_vecMissionNPC.push_back(std::string("NPC_CH_INDIA"));
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_INDIA";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_GENERALORDER_1_01";
    pDeliver->m_by19 = 0;
    pDeliver->m_adw1A[0] = 0;
    pDeliver->m_adw42[0] = 0;
    pDeliver->m_by6A = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_TQ_GENERALORDER_1_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_TQ_GENERALORDER_1_05";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_TQ_GENERALORDER_1_06";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_TQ_GENERALORDER_1_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_INDIA_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_GENERALORDER_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_GENERALORDER_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_GENERALORDER_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_GENERALORDER_1_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_GENERALORDER_1_08";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_GENERALORDER_1_09";
    m_pszChatComplete = "SN_TALK_QNO_TQ_GENERALORDER_1_10";
    return LoadReward(m_dwID, 0) != 0;
}

// vf55 (0x8D5EE0; C141). The stores in the binary's order.
int CQNO_TQ_ORNAMENT_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_ORNAMENT_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 94;
    m_pCondition->m_nMinLevel = 84;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_ACCESSORY";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_POTION";
    m_vecMissionNPC.push_back(std::string("NPC_CH_POTION"));
    m_vecNPC2.push_back(std::string("NPC_CH_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_POTION";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_ORNAMENT_2_01";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_TQ_ORNAMENT_2_01";
    pDeliver->m_by6A = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_TQ_ORNAMENT_2_02";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_2_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_2_07";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_2_08";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_ACCESSORY_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_POTION_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_ORNAMENT_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_ORNAMENT_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_ORNAMENT_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_ORNAMENT_2_04";
    m_pszTalkFail = "SN_TALK_QNO_TQ_ORNAMENT_2_05";
    m_pszTalkReward = "SN_TALK_QNO_TQ_ORNAMENT_2_09";
    m_pszChatComplete = "SN_TALK_QNO_TQ_ORNAMENT_2_11";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_ORNAMENT_2_10";
    return LoadReward(m_dwID, 0) != 0;
}
