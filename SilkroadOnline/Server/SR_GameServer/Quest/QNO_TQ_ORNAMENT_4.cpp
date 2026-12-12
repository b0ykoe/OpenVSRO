#include "SR_GameServer/Quest/QNO_TQ_ORNAMENT_4.h"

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
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TombTalk / TimeBarItemRoll

// QNO_TQ_ORNAMENT_4.cpp: the quest objects of this .obj.

// sub_8D6240 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_ORNAMENT_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_ORNAMENT_3, g_QNO_TQ_ORNAMENT_3, "QNO_TQ_ORNAMENT_3")

// sub_8D9C70 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_ORNAMENT_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_ORNAMENT_4, g_QNO_TQ_ORNAMENT_4, "QNO_TQ_ORNAMENT_4")

// QNO_TQ_ORNAMENT_4::OnDeadForGeneral1::vf01 (0x8D7310; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_ORNAMENT_4, OnDeadForGeneral1, "MOB_QT_TQ_SNAKEGENERAL1", "SN_TALK_QNO_TQ_ORNAMENT_4_07")

// QNO_TQ_ORNAMENT_4::OnDeadForGeneral2::vf01 (0x8D7470; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_ORNAMENT_4, OnDeadForGeneral2, "MOB_QT_TQ_SNAKEGENERAL2", "SN_TALK_QNO_TQ_ORNAMENT_4_10")

// QNO_TQ_ORNAMENT_4::OnDeadForGeneral3::vf01 (0x8D75D0; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_ORNAMENT_4, OnDeadForGeneral3, "MOB_QT_TQ_SNAKEGENERAL3", "SN_TALK_QNO_TQ_ORNAMENT_4_13")

// QNO_TQ_ORNAMENT_4::OnAfterActivated::vf01 (0x8D7150; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_TQ_ORNAMENT_4)

// 0xC676B4: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_TQ_ORNAMENT_4::g_InstanceWorld = { 1, 1 };

// QNO_TQ_ORNAMENT_4::OnInstanceInvitaionAnswered::vf01 (0x8D7030; template Q011).
QUEST_ON_INSTANCE_INVITATION_ANSWERED_PARTY(QNO_TQ_ORNAMENT_4)

// 0xC8272C: the quest ID of QNO_TQ_ORNAMENT_4 (C138).
DWORD QNO_TQ_ORNAMENT_4::g_dwQuestID;

// QNO_TQ_ORNAMENT_4::OnSetupQuest::vf01 (0x8D9980; C138).
QUEST_ON_SETUP_INSTANCE(QNO_TQ_ORNAMENT_4)

// QNO_TQ_ORNAMENT_4::OnEnterWorld::vf01 (0x8D9230; C138).
QUEST_ON_ENTER_WORLD_INSTANCE_TQ(QNO_TQ_ORNAMENT_4)

// QNO_TQ_ORNAMENT_4::OnLeaveWorld::vf01 (0x8D9190; C138).
QUEST_ON_LEAVE_WORLD_TIMER_TQ(QNO_TQ_ORNAMENT_4)

// QNO_TQ_ORNAMENT_4::OnPartyStatusChanged::vf01 (sub_8D7270, folded; C138).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_TQ_ORNAMENT_4, QUEST_PARTY_LEAVE_BAN)

// QNO_TQ_ORNAMENT_4::OnUpdate::vf01 (0x8D7E20; C139 porter, QUEST_ON_UPDATE_TQ).
QUEST_ON_UPDATE_TQ(QNO_TQ_ORNAMENT_4, "MOB_QT_TQ_SNAKEGENERAL1", "MOB_QT_TQ_SNAKEGENERAL2", "MOB_QT_TQ_SNAKEGENERAL3", "MOB_QT_TQ_SNAKEGENERAL4", QUEST_TQ_RADIUS_WIDE,
                   "SN_TALK_QNO_TQ_ORNAMENT_4_06", "SN_TALK_QNO_TQ_ORNAMENT_4_09", "SN_TALK_QNO_TQ_ORNAMENT_4_12", "SN_TALK_QNO_TQ_ORNAMENT_4_15",
                   "SN_TALK_QNO_TQ_ORNAMENT_4_26", "SN_TALK_QNO_TQ_ORNAMENT_4_24", "SN_TALK_QNO_TQ_ORNAMENT_4_25",
                   "SN_TALK_QNO_TQ_ORNAMENT_4_08", "SN_TALK_QNO_TQ_ORNAMENT_4_11", "SN_TALK_QNO_TQ_ORNAMENT_4_14", "SN_TALK_QNO_TQ_ORNAMENT_4_17")

// QNO_TQ_ORNAMENT_4::OnDeadForGeneral4::vf01 (0x8D7730; C139 porter, QUEST_ON_DEAD_FOR_GENERAL4).
QUEST_ON_DEAD_FOR_GENERAL4(QNO_TQ_ORNAMENT_4, "MOB_QT_TQ_SNAKEGENERAL4", "SN_TALK_QNO_TQ_ORNAMENT_4_16", QUEST_TQ_POINT_RETURN)

// CQNO_TQ_ORNAMENT_3::vf29 (0x8D6F20; template Q012): slot 29 (OnEvent08).
QUEST_DROP_TAKE_ITEMS(CQNO_TQ_ORNAMENT_3, "ITEM_QNO_TQ_ORNAMENT_3_01", "ITEM_QNO_TQ_ORNAMENT_3_02")

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_ORNAMENT_3's slots (C131; slots 3 / 37 are the folded bodies in QNO_CA_WAREHOUSE_1.cpp).

namespace
{
const char* const s_pszOrn3Source = "ITEM_QNO_TQ_ORNAMENT_3_01";
const char* const s_pszOrn3Item = "ITEM_QNO_TQ_ORNAMENT_3_02";

// The four places of vf01 (region 0x8005; x / y / z).
const float s_afOrn3Place[4][3] = {
    { -16604.0f, 1150.0f, 9113.0f },
    { 8497.0f, 1171.0f, 16664.0f },
    { 16754.0f, 1163.0f, -8286.0f },
    { -8440.0f, 1204.0f, -17074.0f },
};
}  // namespace

// vf55 (0x8D62B0). The stores in the binary's order.
int CQNO_TQ_ORNAMENT_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_ORNAMENT_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 94;
    m_pCondition->m_nMinLevel = 84;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_ACCESSORY";
    m_psz518 = "SN_TALK_QNO_TQ_ORNAMENT_3_06";
    m_vecNPC2.push_back(std::string("NPC_CH_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_ORNAMENT_3_01";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszOrn3Source;
    pChange->m_dw19 = 10;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszOrn3Item;
    m_vecMission.push_back(pChange);
    // The talk menu title is NPC_CA_WAREHOUSE's (as the binary).
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_ORNAMENT_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_ORNAMENT_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_ORNAMENT_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_ORNAMENT_3_04";
    m_pszTalkGiveAgain = "SN_TALK_QNO_TQ_ORNAMENT_3_05";
    m_pszTalkFail = "SN_TALK_QNO_TQ_ORNAMENT_3_08";
    m_pszTalkReward = "SN_TALK_QNO_TQ_ORNAMENT_3_10";
    m_pszChatComplete = "SN_TALK_QNO_TQ_ORNAMENT_3_11";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x8D6510; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the progress page 1; running without a reward: holding no _01 page 2 with "_09" once a game
// day (the WORD m_w06 against the day) or else page 10, the give-again text with the answer
// "_06"; holding _01 the "cannot" text (page 0); with a reward pay step 1, saved, the reward
// window (page 3) or the fail text (page 0); status 2 the reward window. Kind 1: the spots.
// Kind 2, status 4: page 1 accepts with a free slot (30 _01 given; the AddItem_EXT result goes
// in the slot count's DWORD), page 2 closes; otherwise page 3 pays and removes _01 / _02, page
// 10 gives 30 _01 again ("_07", the BYTE of the game day in m_w06), pages 0 / 2 close and update
// the spots twice; then the menu closed, COMMON_END after a pay and the spots. The binary returns
// void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_TQ_ORNAMENT_3::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if (!HasReward(pPlayer))
            {
                if (QuestScript::InquireItem(pPlayer, s_pszOrn3Source, 2, (DWORD)-1))
                {
                    pMenu->m_dwPage = 0;
                    return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot,
                                                 &m_apszAnswer[0], 1, dwHandler);
                }
                pMenu->m_dwPage = 2;
                // The quest data is not NULL-checked (as in the binary).
                if ((WORD)g_pEventGameServer->GetGameDay() == pData->m_w06)
                    return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_ORNAMENT_3_09",
                                                 &m_apszAnswer[0], 1, dwHandler);
                pMenu->m_dwPage = 10;
                const char* pszAnswer = "SN_TALK_QNO_TQ_ORNAMENT_3_06";
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkGiveAgain, &pszAnswer, 1,
                                             dwHandler);
            }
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
        DWORD dwResult = 0;
        if ((BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) < 1)
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         dwHandler);
        pPlayer->AddItem_EXT(0, s_pszOrn3Source, 30, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1 || pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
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
        if (!PayQuest(pPlayer, pNPC, 1))
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        bPaid = TRUE;
        QuestScript_RemoveItems((DWORD_PTR)s_pszOrn3Source, pPlayer);
        QuestScript_RemoveItems((DWORD_PTR)s_pszOrn3Item, pPlayer);
        break;
    }
    case 10:
    {
        pMenu->m_dwPage = 2;
        DWORD dwResult = 0;
        if (!(BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         dwHandler);
        pPlayer->AddItem_EXT(0, s_pszOrn3Source, 30, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
        {
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_ORNAMENT_3_07",
                                  &m_apszAnswer[0], 1, dwHandler);
            // The data read at the top (not NULL-checked); the BYTE of the day, zero-extended.
            pData->m_w06 = (BYTE)g_pEventGameServer->GetGameDay();
            return pPlayer->SaveQuestNow(m_dwID);
        }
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

// vf38 (0x8D6B10; event 24; group Q073).
int CQNO_TQ_ORNAMENT_3::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::TimeBarItemRoll(this, pPlayer, 50, s_pszOrn3Item,
                                        "SN_TALK_QNO_TQ_ORNAMENT_3_13");
}

// vf01 (0x8D6BE0; player, item). The places' WORD +0x0A is not set by the binary (a stack value;
// 0 here); the range tests stop at the first place in range (300).
int CQNO_TQ_ORNAMENT_3::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszOrn3Source, pItem->GetCodeName()))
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
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszOrn3Item, 2, (DWORD)-1) >= 10)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE aPlace[4];
    QuestScript::ClearPlace(&placePlayer);
    for (int i = 0; i < 4; ++i)
        QuestScript::ClearPlace(&aPlace[i]);
    GetObjPlace(pPlayer, &placePlayer);
    for (int i = 0; i < 4; ++i)
    {
        aPlace[i].wRegionID = 0x8005;
        aPlace[i].x = s_afOrn3Place[i][0];
        aPlace[i].y = s_afOrn3Place[i][1];
        aPlace[i].z = s_afOrn3Place[i][2];
    }
    BOOL bNear = FALSE;
    for (int i = 0; i < 4 && !bNear; ++i)
        bNear = g_pEventGameServer->IsInRange(&placePlayer, &aPlace[i], 300);
    if (!bNear)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_3_12", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszOrn3Item, 2, (DWORD)-1) >= 10)
        return 0;
    DWORD dwSlots = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_3_14", 1, 0);
        return 0;
    }
    pPlayer->SendQuestStartTimeBar(m_dwID, 10);
    pData->m_byRemainTime = 10;
    pPlayer->SaveQuestNow(m_dwID);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_ORNAMENT_4's slots (C131; the CQNO_TQ_STONEBOARD_4 shape, diffed).

namespace
{
const char* const s_pszOrn4Item1 = "ITEM_QNO_TQ_ORNAMENT_4_01";
const char* const s_pszOrn4Item2 = "ITEM_QNO_TQ_ORNAMENT_4_02";
const char* const s_pszOrn4Item4 = "ITEM_QNO_TQ_ORNAMENT_4_04";
const char* const s_pszOrn4Full = "SN_TALK_QNO_TQ_ORNAMENT_4_27";

// The texts of the tomb quest shape: no page 30 (the accept answer is m_apszAnswer[0]).
const QuestScript::sTombQuestTexts s_Orn4Texts = {
    s_pszOrn4Item1, s_pszOrn4Item2, s_pszOrn4Item4,
    "SN_TALK_QNO_TQ_ORNAMENT_4_11", "SN_TALK_QNO_TQ_ORNAMENT_4_17",
    "SN_TALK_QNO_TQ_ORNAMENT_4_18", NULL, NULL};
}  // namespace

// vf55 (0x8D9CE0). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the mission.
int CQNO_TQ_ORNAMENT_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_ORNAMENT_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 84;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 0;
    m_bRetryAfterDrop = 1;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_ACCESSORY";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_TQ_ORNAMENT_4");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_TQ_ORNAMENT_4::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_TQ_ORNAMENT_4::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_TQ_ORNAMENT_4::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CH_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_ORNAMENT_4_01";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_TQ_SNAKEGENERAL4";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_ACCESSORY_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_ORNAMENT_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_ORNAMENT_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_ORNAMENT_4_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_ORNAMENT_4_04";
    m_pszTalkFail = "SN_TALK_QNO_TQ_ORNAMENT_4_05";
    m_pszTalkReward = "SN_TALK_QNO_TQ_ORNAMENT_4_18";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_ORNAMENT_4_19";
    m_pszChatComplete = "SN_TALK_QNO_TQ_ORNAMENT_4_20";
    m_pszTalkParty = "SN_TALK_QNO_TQ_ORNAMENT_4_21";
    return LoadReward(m_dwID, 0) && RegisterAtItem(s_pszOrn4Item4) != 0;
}

// vf24 (0x8DA060; group Q083).
INT_PTR CQNO_TQ_ORNAMENT_4::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::TombKill(this, pPlayer, nEvent, nKind, pMob, s_Orn4Texts);
}

// vf22 (0x8DA2A0): STONEBOARD_4's talk without the page 30 (the accept page keeps page 2).
INT_PTR CQNO_TQ_ORNAMENT_4::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::TombTalk(this, pNPC, nKind, pPlayer, s_Orn4Texts);
}

// vf103 (0x8DA980): 31 minutes; the members' quest data first; a member without an earlier run
// needs _01 and _04; only the members in the leader's region. The binary returns a char.
BOOL CQNO_TQ_ORNAMENT_4::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1860000, s_pszOrn4Full, s_pszOrn4Item1,
                                            TRUE, s_pszOrn4Item4, NULL, FALSE, TRUE);
}

// vf01 (0x8DAD20; player, item). One place (range 2000 and the same region, & 0x7FFF); the
// shared party test after the range test. The leader's slot 103 result is not read. Always 0.
int CQNO_TQ_ORNAMENT_4::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszOrn4Item4, pItem->GetCodeName()))
        return 0;
    if (!pPlayer->GetQuestData(m_dwID) || !QuestScript::IsInProgress(pPlayer, m_dwID) ||
        pPlayer->GetTeleportState())
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1)
        return 0;
    if (!QuestScript::InquireItem(pPlayer, s_pszOrn4Item1, 2, (DWORD)-1) ||
        !QuestScript::InquireItem(pPlayer, s_pszOrn4Item4, 2, (DWORD)-1))
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeSnake;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeSnake);
    GetObjPlace(pPlayer, &placePlayer);
    placeSnake.x = 184.0f;
    placeSnake.y = 72.0f;
    placeSnake.z = 157.0f;
    placeSnake.wRegionID = 0x8005;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeSnake, 2000) ||
        ((placeSnake.wRegionID ^ placePlayer.wRegionID) & 0x7FFF) != 0)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_4_23", 1, 0);
        return 0;
    }
    if (!IsInSharedParty(pPlayer))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_4_21", 1, 0);
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info))
    {
        if (*(const DWORD*)info.ab0D != pPlayer->GetJID())
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_TQ_ORNAMENT_4_22", 1, 0);
            return 0;
        }
        CreateInstance(pPlayer);
    }
    return 0;
}

// vf29 (0x8DAFE0, event 8; group Q084): the items removed in the order _01, _04, _02.
INT_PTR CQNO_TQ_ORNAMENT_4::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                      IGObj* /*pOther*/)
{
    return QuestScript::TombDropReset(this, pPlayer, s_pszOrn4Item1, s_pszOrn4Item4, s_pszOrn4Item2);
}
