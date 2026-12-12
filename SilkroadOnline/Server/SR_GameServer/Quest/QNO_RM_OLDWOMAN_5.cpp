#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_5.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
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
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::CreatePartyInstance

// 0xD6A9F0: the global event handlers (GameServer_2.cpp).
extern CEventHandlers* g_pGlobalEventHandlers;

// QNO_RM_OLDWOMAN_5.cpp: the quest objects of this .obj and CQNO_RM_OLDWOMAN_6's slots (C127);
// CQNO_RM_OLDWOMAN_5's slots (C131).

// sub_8A3030 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_OLDWOMAN_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_OLDWOMAN_6, g_QNO_RM_OLDWOMAN_6, "QNO_RM_OLDWOMAN_6")

// sub_8A0060 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_OLDWOMAN_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_OLDWOMAN_5, g_QNO_RM_OLDWOMAN_5, "QNO_RM_OLDWOMAN_5")

// QNO_RM_OLDWOMAN_6::OnAfterActivated::vf01 (0x8A1170; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_RM_OLDWOMAN_6)

// 0xC676A0: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_RM_OLDWOMAN_6::g_InstanceWorld = { 1, 1 };

// QNO_RM_OLDWOMAN_6::OnInstanceInvitaionAnswered::vf01 (0x8A1050; template Q011).
QUEST_ON_INSTANCE_INVITATION_ANSWERED_PARTY(QNO_RM_OLDWOMAN_6)

// 0xC826FC: the quest ID of QNO_RM_OLDWOMAN_6 (0 until a handler of the quest looks it up).
DWORD QNO_RM_OLDWOMAN_6::g_dwQuestID;

// QNO_RM_OLDWOMAN_6::OnLeaveWorld::vf01 (0x8A2660; template Q022).
QUEST_ON_LEAVE_WORLD_TIMER(QNO_RM_OLDWOMAN_6)

// QNO_RM_OLDWOMAN_6::OnSetupQuest::vf01 (0x8A2D40; C137, diffed with the other instance quests).
QUEST_ON_SETUP_INSTANCE(QNO_RM_OLDWOMAN_6)

// QNO_RM_OLDWOMAN_6::OnEnterWorld::vf01 (0x8A2750; C137).
QUEST_ON_ENTER_WORLD_INSTANCE(QNO_RM_OLDWOMAN_6)

// QNO_RM_OLDWOMAN_6::OnPartyStatusChanged::vf01 (sub_8D7270, folded; C137).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_RM_OLDWOMAN_6, QUEST_PARTY_LEAVE_BAN)

// QNO_RM_OLDWOMAN_6::OnDead::vf01 (0x8A1290; C137).
QUEST_ON_DEAD_TELEPORT(QNO_RM_OLDWOMAN_6, "MOB_QT_01_TAHOMET", "SN_TALK_QNO_RM_OLDWOMAN_6_12", 2, 1)

// QNO_RM_OLDWOMAN_6::OnUpdate::vf01 (0x8A1940; C138). QUEST_ON_UPDATE_INSTANCE's frame with other
// timers: _ElapsedTime runs on (never reset); every timer is _ElapsedTime + n (step 1: 2 s
// after the spawn, 5 s per talk, 10 min at state 1) or grows by n (step 2: 5 min, 5 min,
// 10 s). Step 1 state 0 is a chain of five talks (TAHOMET, player, TAHOMET, player, TAHOMET;
// the last one moves the state on); state 1 sets the users' time limit 20 only for status 1
// or 7. Step 2 states 0 / 1 send their message to every user (no NULL check), state 2 talks
// and starts the AI, state 3 sends everyone out (the state before the leave) and closes the
// world. The end check: a user with no achievement count leaves when its quest is dropped (6),
// else it keeps the world open; when none kept it, every user whose quest is not dropped gets
// UIIT_MSG_QUEST_INS_CONDITION and is banned to the default world (slot 190), the world is
// closed and the handler unlinks itself.
int QNO_RM_OLDWOMAN_6::OnUpdate::Handle(CGameEventArg* pArg)
{
    IGObj* pPlayer = NULL;
    pArg->Read(&pPlayer, sizeof(pPlayer));
    GOBJ_POSITION pos;
    if (!pPlayer ||
        pPlayer->GetWorldID(&pos)->wGameWorldID != QNO_RM_OLDWOMAN_6::g_InstanceWorld.wGameWorldID ||
        !*QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "Initialized"))
        return 2;
    GObjUserMap* pUsers = pPlayer->GetInstanceWorldUsers();
    DWORD* pStep = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "Step");
    DWORD* pSpawned = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "UniqueSpawned");
    DWORD* pElapsed = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "ElapsedTime");
    DWORD* pLast = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "LastTime");
    *pElapsed += g_pEventGameServer->GetTick() - *pLast;
    *pLast = g_pEventGameServer->GetTick();
    if (*pStep == 0)
    {
        if (*pElapsed < 30000)
            return 0;
        *pStep = 1;
    }
    else if (*pStep == 1)
    {
        if (!*pSpawned)
        {
            // In the binary the timer is an 8-byte value with an unwritten high DWORD.
            QUEST_UPDATE_SPAWN_UNIQUE(QNO_RM_OLDWOMAN_6, "MOB_QT_01_TAHOMET", "TAHOMET",
                {
                    __int64 nTimer = *pElapsed + 2000;
                    pPlayer->SetWorldLayerData("QNO_RM_OLDWOMAN_6_EVENT_TIMER", &nTimer);
                })
        }
        DWORD* pTimer = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "EVENT_TIMER");
        if (*pElapsed >= *pTimer)
        {
            DWORD* pState = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "CURRENT_EVENT_STATE");
            DWORD* pState2 = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "CURRENT_EVENT_STATE2");
            if (*pState == 0)
            {
                IGObj* pMob = QUEST_LAYER_OBJ(QNO_RM_OLDWOMAN_6, "TAHOMET");
                if (pMob)
                {
                    switch (*pState2)
                    {
                    case 0:
                        QUEST_MOB_TALK(pMob, "SN_TALK_QNO_RM_OLDWOMAN_6_25")
                        ++*pState2;
                        *pTimer = *pElapsed + 5000;
                        break;
                    case 1:
                        QUEST_MOB_TALK(pPlayer, "SN_TALK_QNO_RM_OLDWOMAN_6_08")
                        ++*pState2;
                        *pTimer = *pElapsed + 5000;
                        break;
                    case 2:
                        QUEST_MOB_TALK(pMob, "SN_TALK_QNO_RM_OLDWOMAN_6_09")
                        ++*pState2;
                        *pTimer = *pElapsed + 5000;
                        break;
                    case 3:
                        QUEST_MOB_TALK(pPlayer, "SN_TALK_QNO_RM_OLDWOMAN_6_10")
                        ++*pState2;
                        *pTimer = *pElapsed + 5000;
                        break;
                    case 4:
                        QUEST_MOB_TALK(pMob, "SN_TALK_QNO_RM_OLDWOMAN_6_11")
                        ++*pState2;
                        ++*pState;
                        *pTimer = *pElapsed + 5000;
                        break;
                    default:
                        BSAssertFail();
                        break;
                    }
                }
            }
            else if (*pState == 1)
            {
                IGObj* pMob = QUEST_LAYER_OBJ(QNO_RM_OLDWOMAN_6, "TAHOMET");
                if (pMob)
                {
                    pMob->SetChangeObjActiveState();
                    DWORD* pClear = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "CURRENT_EVENT_STATE");
                    *pTimer = *pElapsed + 600000;
                    *pStep = 2;
                    *pClear = 0;
                    QUEST_FOR_INSTANCE_USERS(
                        pUser->SetCharacterState(13, 0);
                        if (pUser->GetQuestStatus(QNO_RM_OLDWOMAN_6::g_dwQuestID) == 1 ||
                            pUser->GetQuestStatus(QNO_RM_OLDWOMAN_6::g_dwQuestID) == 7)
                            pUser->UpdateQuestTimeLimit(QNO_RM_OLDWOMAN_6::g_dwQuestID, 0, 20, 0);
                        pUser->SendQuestEventMessage(
                            (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_6_34", 1, 0))
                }
            }
        }
    }
    else if (*pStep == 2)
    {
        DWORD* pTimer = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "EVENT_TIMER");
        if (*pElapsed >= *pTimer)
        {
            DWORD* pState = QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "CURRENT_EVENT_STATE");
            switch (*pState)
            {
            case 0:
                for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
                {
                    if (it->second)
                        it->second->SendQuestEventMessage(
                            (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_6_30", 1, 0);
                }
                *pTimer += 300000;
                ++*pState;
                break;
            case 1:
                for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
                {
                    if (it->second)
                        it->second->SendQuestEventMessage(
                            (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_6_31", 1, 0);
                }
                *pTimer += 300000;
                ++*pState;
                break;
            case 2:
            {
                IGObj* pMob = QUEST_LAYER_OBJ(QNO_RM_OLDWOMAN_6, "TAHOMET");
                if (pMob)
                {
                    QUEST_MOB_TALK(pMob, "SN_TALK_QNO_RM_OLDWOMAN_6_17")
                    pMob->ActivateAI(0);
                    *pTimer += 10000;
                    ++*pState;
                    QUEST_FOR_INSTANCE_USERS(pUser->SetCharacterState(13, 1))
                }
                break;
            }
            case 3:
                QUEST_FOR_INSTANCE_USERS(QUEST_USER_STATE_LEAVE(QNO_RM_OLDWOMAN_6))
                QUEST_CLOSE_INSTANCE_WORLD();
                break;
            }
        }
    }
    else if (*pStep == 3)
    {
        if (*pElapsed >= *QUEST_LAYER_DWORD(QNO_RM_OLDWOMAN_6, "EVENT_TIMER"))
        {
            QUEST_FOR_INSTANCE_USERS(QUEST_USER_LEAVE_STATE(QNO_RM_OLDWOMAN_6))
            QUEST_CLOSE_INSTANCE_WORLD();
        }
    }
    if (*pStep < 1)
        return 0;
    bool bKeep = false;
    QUEST_FOR_INSTANCE_USERS(
        BYTE byStatus = pUser->GetQuestStatus(QNO_RM_OLDWOMAN_6::g_dwQuestID);
        if (pUser->GetQuestAchievementCount(QNO_RM_OLDWOMAN_6::g_dwQuestID))
            continue;
        if (byStatus == 6)
            pUser->LeaveWorldReq();
        else
            bKeep = true)
    if (bKeep)
        return 0;
    QUEST_FOR_INSTANCE_USERS(
        if (pUser->GetQuestStatus(QNO_RM_OLDWOMAN_6::g_dwQuestID) == 6)
            continue;
        pUser->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_INS_CONDITION", 1, 0);
        pUser->BanToDefaultWorld(0))
    QUEST_CLOSE_INSTANCE_WORLD();
    Unlink();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CQNO_RM_OLDWOMAN_6 (C127)

namespace
{
const char* const s_pszOldwoman6Item1 = "ITEM_QNO_RM_OLDWOMAN_7_01";
const char* const s_pszOldwoman6Item3 = "ITEM_QNO_RM_OLDWOMAN_7_03";
const char* const s_pszOldwoman6NPC = "NPC_RM_SLAVE2";
const char* const s_pszOldwoman6Contents = "SN_CON_QNO_RM_OLDWOMAN_6";
const char* const s_pszOldwoman6Full = "SN_TALK_QNO_RM_OLDWOMAN_6_36";

inline int ShowOldwoman6Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                             const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}
}  // namespace

// vf55 (0x8A30A0). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions.
int CQNO_RM_OLDWOMAN_6::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_OLDWOMAN_5"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 20;
    m_pCondition->m_nMinLevel = 10;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_bRetryAfterDrop = 1;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = s_pszOldwoman6NPC;
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_RM_OLDWOMAN_6");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_RM_OLDWOMAN_6::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_RM_OLDWOMAN_6::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_RM_OLDWOMAN_6::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string(s_pszOldwoman6NPC));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)s_pszOldwoman6Contents;
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_TAHOMET";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission4* pGather = new sQuestMission4;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pGather->m_dw0D = (DWORD_PTR)s_pszOldwoman6Contents;
    pGather->m_adw19[0] = 1;
    pGather->m_dw15 = (DWORD_PTR)s_pszOldwoman6NPC;
    pGather->m_adw45[0] = (DWORD_PTR)s_pszOldwoman6Item3;
    pGather->m_adw19[1] = 1;
    pGather->m_dw6D = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_SLAVE2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_OLDWOMAN_6_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_6_03";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_OLDWOMAN_6_04";
    m_pszTalkCannot = "SN_TALK_QNO_RM_OLDWOMAN_6_07";
    m_pszTalkFail = "SN_TALK_QNO_RM_OLDWOMAN_6_27";
    m_pszTalkReward = "SN_TALK_QNO_RM_OLDWOMAN_6_19";
    m_pszChatComplete = "SN_TALK_QNO_RM_OLDWOMAN_6_21";
    m_pszTalkParty = "SN_TALK_QNO_RM_OLDWOMAN_6_06";
    return LoadReward(m_dwID, 1) != 0;
}

// vf24 (0x8A3480; player, event, kind, the monster). Every kill mission's handler checks the
// kill (CMissionBase::OnEvent); a counted one marks the missions (100), completes the quest,
// updates the result of mission kind 4 and, while the player holds _7_03, turns it into
// _7_01 (a failed AddItem_EXT asserts). eax: 0 without quest data or party, else the handler
// vector (the loop's end test).
INT_PTR CQNO_RM_OLDWOMAN_6::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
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
        if (QuestScript::InquireItem(pPlayer, s_pszOldwoman6Item3, 2, (DWORD)-1))
        {
            DWORD dwResult = 0;
            QuestScript_RemoveItems((DWORD_PTR)s_pszOldwoman6Item3, pPlayer);
            pPlayer->AddItem_EXT(0, s_pszOldwoman6Item1, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
                BSAssertFail();
        }
    }
    return (INT_PTR)&m_vecMissionHandler;
}

// vf22 (0x8A3690; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: the
// progress page 1 (status 4); in progress without a reward the instance page 1 ("_07", or
// "_02" once entered: the menu BYTE +0), with a reward the reward window (page 3) or "_27";
// status 2 the reward window. Kind 2: status 4 page 1 accepts (the kind-4 items given, the
// quest started with the game day, "_24"); else by page: 1 the instance entry of the party
// leader (slot 104), 2 the gather items (the game day, the deliver chat), 3 the pay (the items
// _7_01 deleted), 4 / 10 the kind-8 items, 20 the page 10 "_18". eax: the call results; the
// paths the binary leaves without a call return 0.
INT_PTR CQNO_RM_OLDWOMAN_6::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage == 2)
            {
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (dwPage != 1)
                return 0;
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowOldwoman6Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
            BYTE byKinds = GetMissionKinds(pPlayer);
            if ((byKinds & 2) &&
                GiveMissionItems(pPlayer, (IGObj*)m_adwNPCHandler01[0], byKinds) == 2)
                return 2;   // eax: slot 83's result
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
            {
                StartQuest(pPlayer);
                ShowOldwoman6Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
                sBasicQuestData* pNew = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
                if (pNew)
                {
                    pNew->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
                    pPlayer->SaveQuestNow(m_dwID);
                }
            }
            return pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_6_24",
                                                  1, 0);
        }
        BOOL bPaid = FALSE;
        switch (pMenu->m_dwPage)
        {
        case 0:
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            break;
        case 1:
        {
            if (pMenu->m_dwResponse != 5)
            {
                pMenu->m_dwPage = 0;
                return ShowOldwoman6Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_6_05",
                                         &m_apszAnswer[0], 1, dwHandler);
            }
            GOBJ_PARTY_INFO info;
            const char* pszText = "SN_TALK_QNO_RM_OLDWOMAN_6_26";
            if (pPlayer->GetPartyInfo((DWORD_PTR)&info))
            {
                if (GetStartState(pPlayer, 1) == 5)
                {
                    pszText = "SN_TALK_QNO_RM_OLDWOMAN_6_35";
                }
                else if (*(const DWORD*)info.ab0D == pPlayer->GetJID())
                {
                    if (CheckParty(pPlayer))
                    {
                        pPlayer->TerminateMenu();
                        TryCreateInstance(pPlayer);
                        pMenu->m_by00 = 1;
                        return 0;   // eax: the party info destructor's
                    }
                    pszText = "SN_TALK_QNO_RM_OLDWOMAN_6_06";
                }
            }
            pMenu->m_dwPage = 0;
            return ShowOldwoman6Menu(pPlayer, m_dwID, pszText, &m_apszAnswer[0], 1, dwHandler);
        }
        case 2:
            pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            break;
        case 3:
        {
            sBasicQuestData* pPayData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
            if (!pPayData)
            {
                g_pEventGameServer->Log(0x2000000,
                                        "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                break;
            }
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!PayQuest(pPlayer, pNPC, 1))
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                break;
            }
            // the stacks of _7_01 deleted one item at a time (DelItem_EXT count 1)
            while (QuestScript::InquireItem(pPlayer, s_pszOldwoman6Item1, 1, (DWORD)-1))
            {
                int nSlot = QuestScript::InquireItem(pPlayer, s_pszOldwoman6Item1, 0, (DWORD)-1);
                if (QuestScript::DeleteItem(pPlayer, nSlot, 1, 0) != 1)
                    break;
            }
            bPaid = TRUE;
            break;
        }
        case 4:
            pPlayer->TerminateMenu();
            TryCreateInstance(pPlayer);
            // fall through: the kind-8 items as page 10
        case 10:
            if (GiveMissionItems(pPlayer, (IGObj*)m_adwNPCHandler01[0], 8) == 2)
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
            pMenu->m_dwPage = 10;
            return ShowOldwoman6Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_6_18",
                                     &m_apszAnswer[0], 1, dwHandler);
        default:
            break;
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
        pMenu->m_dwPage = 1;
        return ShowOldwoman6Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                 dwHandler);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        if (!HasReward(pPlayer))
        {
            BOOL bFirst = pMenu->m_by00 == 0;
            pMenu->m_dwPage = 1;
            const char* apszAnswer[2] = {"SN_TALK_QNO_RM_OLDWOMAN_6_28", "SN_TALK_COMMON_DENY"};
            return ShowOldwoman6Menu(pPlayer, m_dwID,
                                     bFirst ? "SN_TALK_QNO_RM_OLDWOMAN_6_07"
                                            : "SN_TALK_QNO_RM_OLDWOMAN_6_02",
                                     apszAnswer, 2, dwHandler);
        }
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (CanPayQuest(pPlayer))
        {
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        pMenu->m_dwPage = 0;
        return ShowOldwoman6Menu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
}

// vf103 (0x8A3E40): 22 minutes; the members' quest data first.
BOOL CQNO_RM_OLDWOMAN_6::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1320000, s_pszOldwoman6Full,
                                            s_pszOldwoman6Item3, TRUE);
}

// vf104 (0x8A4110). Slot 103 is called through the vftable.
int CQNO_RM_OLDWOMAN_6::TryCreateInstance(IGObj* pPlayer)
{
    if (!pPlayer->GetQuestData(m_dwID) || !QuestScript::IsInProgress(pPlayer, m_dwID) ||
        pPlayer->GetTeleportState())
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1 || !IsInSharedParty(pPlayer))
        return 0;
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info) &&
        *(const DWORD*)info.ab0D == pPlayer->GetJID())
        CreateInstance(pPlayer);
    return 0;
}

// vf23 (0x8A4260, event 5; the player in the fourth argument). eax: CBasicQuest::OnEvent05's
// without quest data, else the menu context.
INT_PTR CQNO_RM_OLDWOMAN_6::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pData)
        return CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
    pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
    pPlayer->SaveQuestNow(m_dwID);
    CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    pMenu->m_dwPage = 0;
    return (INT_PTR)pMenu;
}

// vf29 (0x8A42F0, event 8; group Q069 with CQNO_CA_THIEF_2's 0x8C59A0). The quest data is not
// checked for NULL. eax: slot 63's result when the quest is not ready, else the condition
// block (read by the repeat test).
INT_PTR CQNO_RM_OLDWOMAN_6::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                      IGObj* /*pOther*/)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    pData->m_w0C = 0;
    pData->m_bStarted = 0;
    pData->m_byMissionMask = 0xFF;
    pData->m_byRewardKey = 0;
    pPlayer->SaveQuestNow(m_dwID);
    INT_PTR nResult = DropQuest(pPlayer, 1);
    if (!m_bReady)
        return nResult;
    UpdateSpots(pPlayer, NULL);
    QuestScript_RemoveItems((DWORD_PTR)s_pszOldwoman6Item1, pPlayer);
    sQuestCondition* pCond = m_pCondition;
    if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
        ++pCond->m_nRepeatLeft;
    return (INT_PTR)pCond;
}

// ---------------------------------------------------------------------------------------------
// CQNO_RM_OLDWOMAN_5 (C131)

namespace
{
const char* const s_pszOldwoman5Dig = "ITEM_QNO_RM_OLDWOMAN_5_08";
const char* const s_pszOldwoman5Found = "ITEM_QNO_RM_OLDWOMAN_7_03";
const char* const s_pszOldwoman5Contents = "SN_CON_QNO_RM_OLDWOMAN_5_08";

// The dig spots of vf01 (a stack table there): the region, the position, the range and the
// seconds of the time bar.
struct sOldwoman5Spot
{
    int nRegion;
    int nX;
    int nY;
    int nZ;
    int nRange;
    int nSeconds;
};

const sOldwoman5Spot s_aOldwoman5Spot[7] = {
    { 24180, 1081, 5775, 1631, 270,  5 },
    { 24427, 1282, 5590,  285, 280, 10 },
    { 23664,   44, 4767, 1898, 300, 15 },
    { 23153, 1825, 4689, 1871, 270, 20 },
    { 22893, 1322, 4378, 1761, 270, 25 },
    { 22132, 1023, 5785, 1845, 270, 30 },
    { 22379, 1013, 5910,   85, 280, 40 },
};

// vf38's chance per spot (rand() % 101 at most this).
const int s_anOldwoman5Chance[7] = { 25, 30, 40, 50, 60, 75, 100 };

inline int ShowOldwoman5Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                             const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}
}  // namespace

// vf55 (0x8A00D0). The stores in the binary's order.
int CQNO_RM_OLDWOMAN_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_OLDWOMAN_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 89;
    m_pCondition->m_nMinLevel = 79;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = s_pszOldwoman6NPC;
    m_vecNPC2.push_back(std::string(s_pszOldwoman6NPC));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)s_pszOldwoman5Contents;
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszOldwoman5Dig;
    pChange->m_dw19 = 7;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszOldwoman5Found;
    pChange->m_dw21 = 1;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 100.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)s_pszOldwoman6NPC;
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_OLDWOMAN_2";
    pGather->m_nMonsterCount = 1;
    pGather->m_dw10D = 1;
    pGather->m_ab111[0] = 4;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_ROCKY";
    pGather->m_nItemNeed = 1000;
    pGather->m_dw245 = 5;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszOldwoman5Dig;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_SLAVE2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_OLDWOMAN_5_09";
    m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_5_10";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_OLDWOMAN_5_11";
    m_pszTalkCannot = "SN_TALK_QNO_RM_OLDWOMAN_5_12";
    m_pszTalkReward = "SN_TALK_QNO_RM_OLDWOMAN_5_13";
    m_pszChatComplete = "SN_TALK_QNO_RM_OLDWOMAN_5_15";
    return LoadReward(m_dwID, 1) != 0;
}

// sub_8A0E60.
int CQNO_RM_OLDWOMAN_5::UpdateDigState(IGObj* pPlayer)
{
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus == 4)
        return byStatus;
    byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus == 5)
        return byStatus;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)s_pszOldwoman5Contents,
                                                  0, 0, 0, 0, 1, 0);
    if ((BYTE)(pData->m_bStarted - 1) > 6)
    {
        pData->m_byRewardKey = 1;
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        return CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)s_pszOldwoman5Contents, 0, 0, 0, 0,
                                       1, 0);
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf03 (0x8A08E0). eax: the third status read when not running, 0 without quest data, else
// slot 58's.
INT_PTR CQNO_RM_OLDWOMAN_5::OnAccepted(CGObjPC* pPC)
{
    IGObj* pPlayer = (IGObj*)pPC;
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 8)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    pData->m_byMissionMask = 0;
    pData->m_byRemainTime = 0;
    pPlayer->SaveQuestNow(m_dwID);
    return ResumeQuest(pPlayer);
}

// vf01 (0x8A0AA0; the player, the item used). retn 8. The spot test is the asm's: the spot
// index must be m_bStarted - 1, the player within its range and below 7 found items.
int CQNO_RM_OLDWOMAN_5::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszOldwoman5Dig, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8))
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeSpot;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeSpot);
    GetObjPlace(pPlayer, &placePlayer);
    int nSpot = 0;
    for (;; ++nSpot)
    {
        if (nSpot >= 7)
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_5_17", 1, 0);
            return 0;
        }
        const sOldwoman5Spot& spot = s_aOldwoman5Spot[nSpot];
        placeSpot.wRegionID = (WORD)spot.nRegion;
        placeSpot.x = (float)spot.nX;
        placeSpot.y = (float)spot.nY;
        placeSpot.z = (float)spot.nZ;
        if (nSpot == pData->m_bStarted - 1 &&
            g_pEventGameServer->IsInRange(&placePlayer, &placeSpot, (DWORD)spot.nRange) &&
            (unsigned int)QuestScript::InquireItem(pPlayer, s_pszOldwoman5Found, 2, (DWORD)-1) < 7)
            break;
    }
    DWORD dwSlots = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_5_16", 1, 0);
        return 0;
    }
    int nSeconds = s_aOldwoman5Spot[nSpot].nSeconds;
    pPlayer->SendQuestStartTimeBar(m_dwID, (DWORD)nSeconds);
    pData->m_byMissionMask = (BYTE)nSpot;
    pData->m_byRemainTime = (BYTE)nSeconds;
    return 1;
}

// vf22 (0x8A03F0; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the intro page 10 ("_01" / "_02"); running with a reward the reward window (page 3, pay step
// 1), else "cannot" (page 0); status 2 the reward window. Kind 1: the spots. Kind 2, status 4:
// the intro pages 10 -> 20 -> 30 -> 40 -> 1 (the progress page with accept / deny), page 1
// accepts (the answer 5: started, the accept text) and updates the state, page 2 closes.
// Otherwise page 3 pays (slot 65 with 1); pages 0 / 2 close the menu and update the spots
// twice (the binary falls into the common tail); then the menu closed, COMMON_END after a pay
// and the spots. The binary returns void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_RM_OLDWOMAN_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_RM_OLDWOMAN_5_02";
            return ShowOldwoman5Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_5_01", &pszAnswer, 1,
                                     dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (HasReward(pPlayer))
            {
                // The quest data is not NULL-checked (as in the binary).
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                        dwHandler);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            pMenu->m_dwPage = 0;
            return ShowOldwoman5Menu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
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
        const char* pszAnswer;
        switch (pMenu->m_dwPage)
        {
        case 1:
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowOldwoman5Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
            {
                StartQuest(pPlayer);
                ShowOldwoman5Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
            }
            return UpdateDigState(pPlayer);
        }
        case 2:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 10:
            pMenu->m_dwPage = 20;
            pszAnswer = "SN_TALK_QNO_RM_OLDWOMAN_5_04";
            return ShowOldwoman5Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_5_03", &pszAnswer, 1,
                                     dwHandler);
        case 20:
            pMenu->m_dwPage = 30;
            pszAnswer = "SN_TALK_QNO_RM_OLDWOMAN_5_06";
            return ShowOldwoman5Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_5_05", &pszAnswer, 1,
                                     dwHandler);
        case 30:
            pMenu->m_dwPage = 40;
            pszAnswer = "SN_TALK_QNO_RM_OLDWOMAN_5_08";
            return ShowOldwoman5Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_5_07", &pszAnswer, 1,
                                     dwHandler);
        case 40:
            pMenu->m_dwPage = 1;
            return ShowOldwoman5Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_5_09", &m_apszAnswer[1],
                                     2, dwHandler);
        default:
            return 0;
        }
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
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf23 (0x8A0F60; event 5). Without quest data only CBasicQuest's slot (its result); else the
// game day into +9 (a BYTE), saved, CBasicQuest's slot, then the state (its result).
INT_PTR CQNO_RM_OLDWOMAN_5::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
    pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
    pPlayer->SaveQuestNow(m_dwID);
    CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
    return UpdateDigState(pPlayer);
}

// vf38 (0x8A0970; event 24, the time bar). The quest data is not NULL-checked. At 0 the roll
// (rand() % 101 at most the spot's chance) gives ITEM_QNO_RM_OLDWOMAN_7_03 (a WORD result 1
// marks the change mission: slot 69 with 2 and the item as the fifth argument), the next spot
// and the state; a miss sends _18. The binary returns a char: the time BYTE, or the last
// call's result.
int CQNO_RM_OLDWOMAN_5::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    BYTE byTime = pData->m_byRemainTime;
    if (!byTime)
        return 0;
    pData->m_byRemainTime = --byTime;
    if (byTime)
        return byTime;
    if (rand() % 101 > s_anOldwoman5Chance[pData->m_byMissionMask])
        return (char)pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_5_18", 1,
                                                    0);
    DWORD dwResult = 0;
    pPlayer->AddItem_EXT(0, s_pszOldwoman5Found, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
        CheckComplete(pPlayer, 2, 0, NULL, (INT_PTR)s_pszOldwoman5Found);
    ++pData->m_bStarted;
    return (char)UpdateDigState(pPlayer);
}

// vf58 (0x8A0F40).
int CQNO_RM_OLDWOMAN_5::ResumeQuest(IGObj* pPlayer)
{
    int nResult = CBasicQuest::ResumeQuest(pPlayer);
    UpdateDigState(pPlayer);
    return nResult;
}
