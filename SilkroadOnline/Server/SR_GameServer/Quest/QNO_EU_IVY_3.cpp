#include "SR_GameServer/Quest/QNO_EU_IVY_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddHandler / AddBeforeHandler
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // GOBJ_PARTY_INFO
#include "SR_GameServer/GObjPC.h"                  // FindPCByJID (OnDeadForEventMonster)
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::CreatePartyInstance
#include "SR_GameServer/Quest/QNO_EU_IVY_1.h"      // QNO_EU_GENERAL_2::OnTimer (C137)
#include "SR_GameServer/GameEventArg.h"

// QNO_EU_IVY_3.cpp: the quest objects of this .obj.

// sub_8BABE0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_IVY_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_IVY_2, g_QNO_EU_IVY_2, "QNO_EU_IVY_2")

// sub_8BDB30 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_IVY_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_IVY_3, g_QNO_EU_IVY_3, "QNO_EU_IVY_3")

// QNO_EU_IVY_3::OnAfterActivated::vf01 (0x8BBA20; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_EU_IVY_3)

// 0xC676A8: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_EU_IVY_3::g_InstanceWorld = { 1, 1 };

// QNO_EU_IVY_3::OnInstanceInvitaionAnswered::vf01 (0x8BB900; template Q011).
QUEST_ON_INSTANCE_INVITATION_ANSWERED_PARTY(QNO_EU_IVY_3)

// 0xC8271C: the quest ID of QNO_EU_IVY_3 (0 until a handler of the quest looks it up).
DWORD QNO_EU_IVY_3::g_dwQuestID;

// QNO_EU_IVY_3::OnLeaveWorld::vf01 (0x8BD160; template Q022).
QUEST_ON_LEAVE_WORLD_TIMER(QNO_EU_IVY_3)

// QNO_EU_IVY_3::OnSetupQuest::vf01 (0x8BD840; C137, diffed with the other instance quests).
QUEST_ON_SETUP_INSTANCE(QNO_EU_IVY_3)

// QNO_EU_IVY_3::OnEnterWorld::vf01 (0x8BD250; C137).
QUEST_ON_ENTER_WORLD_INSTANCE(QNO_EU_IVY_3)

// QNO_EU_IVY_3::OnPartyStatusChanged::vf01 (sub_8BBB40, folded; C137).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_EU_IVY_3, QUEST_PARTY_LEAVE_REQ)

// QNO_EU_IVY_3::OnDead::vf01 (0x8BBF10; C137).
QUEST_ON_DEAD_TELEPORT(QNO_EU_IVY_3, "MOB_QT_01_IVY", "SN_TALK_QNO_EU_IVY_3_21", 0, 0)

// QNO_EU_IVY_3::OnUpdate::vf01 (0x8BC5C0; C138: the talk chain of state 0, no time limit in step 2
// state 3).
QUEST_ON_UPDATE_INSTANCE(QNO_EU_IVY_3, "MOB_QT_01_IVY", "IVY", QUEST_UPDATE_FETCH_STATE2(QNO_EU_IVY_3),
    QUEST_UPDATE_STATE0_TALK3(QNO_EU_IVY_3, "IVY", "SN_TALK_QNO_EU_IVY_3_11", "SN_TALK_QNO_EU_IVY_3_12",
                              "SN_TALK_QNO_EU_IVY_3_13"), 0,
    "SN_TALK_QNO_EU_IVY_3_24", "SN_TALK_QNO_EU_IVY_3_14", "SN_TALK_QNO_EU_IVY_3_15",
    "SN_TALK_QNO_EU_IVY_3_22", QUEST_USER_STATE_LEAVE(QNO_EU_IVY_3), QUEST_USER_LEAVE_STATE(QNO_EU_IVY_3))

// ---------------------------------------------------------------------------------------------
// CQNO_EU_IVY_2's slots (C131; slots 3 / 37 are the folded bodies in QNO_CA_WAREHOUSE_1.cpp).

namespace
{
const char* const s_pszIvy2Source = "ITEM_QNO_EU_IVY_2_01";
const char* const s_pszIvy2Item = "ITEM_QNO_EU_IVY_2_02";
const char* const s_pszIvy2Drop = "ITEM_QNO_EU_IVY_2_03";
}  // namespace

// vf55 (0x8BAC50). The stores in the binary's order.
int CQNO_EU_IVY_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_bRepeatable = 1;
    m_vecRunningQuest.push_back(std::string("QNO_EU_IVY_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 30;
    m_pCondition->m_nMinLevel = 20;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_ADVENTURER";
    m_vecNPC2.push_back(std::string("NPC_EU_ADVENTURER"));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_IVY_2";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszIvy2Source;
    pChange->m_dw19 = 14;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszIvy2Item;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 25.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_HORSE";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_IVY_2";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_AM_SOLDIER";
    pGather->m_nItemNeed = 500;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszIvy2Drop;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_ADVENTURER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_IVY_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_IVY_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_IVY_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_IVY_2_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_IVY_2_06";
    m_pszTalkReward = "SN_TALK_QNO_EU_IVY_2_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_IVY_2_08";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x8BAF60; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the progress page 1 for a first run; after a run (achievement count): holding _01 "_13",
// without a free slot "_14", the same game day (the WORD m_w0C) "_16" (page 2 each), else the
// give-again page 10 ("_05", the answer "_11"); running: with a reward pay step 1, saved, the
// reward window (page 3) or the fail text, without one the "cannot" text (page 0); status 2
// the reward window. Kind 1: the spots. Kind 2, status 4 by page: 1 accepts (the answer 5; the
// game day in m_w0C), 2 closes, 10 shows "_12" (page 20), 20 gives five _01 (slot 103; the day,
// closed, the spots); otherwise: pages 0 / 2 close and update the spots, page 3 pays (the day
// first) and removes _01 .. _03; then the menu closed, COMMON_END after a pay and the spots.
// The quest data of the top is not NULL-checked (as in the binary). The binary returns void:
// eax is the last call's result here (0 otherwise).
INT_PTR CQNO_EU_IVY_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if (!pPlayer->GetQuestAchievementCount(m_dwID))
            {
                pMenu->m_dwPage = 1;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1],
                                             2, dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszIvy2Source, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_2_13",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            DWORD dwSlots = 0;
            if (!(BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_2_14",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            if (pData->m_w0C == (WORD)g_pEventGameServer->GetGameDay())
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_2_16",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_EU_IVY_2_11";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_2_05", &pszAnswer, 1,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            const char* pszText;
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
        switch (pMenu->m_dwPage)
        {
        case 1:
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0],
                                             1, dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            int nResult = QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0],
                                                1, dwHandler);
            sBasicQuestData* pNew = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
            if (!pNew)
                return nResult;
            pNew->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
            return pPlayer->SaveQuestNow(m_dwID);
        }
        case 2:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 10:
            pMenu->m_dwPage = 20;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_2_12",
                                         &m_apszAnswer[0], 1, dwHandler);
        case 20:
        {
            int nGiven = GiveSourceItems(pPlayer);
            if (!nGiven)
                return nGiven;
            pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        default:
            return 0;
        }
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
        sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            pPayData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
            {
                QuestScript_RemoveItems((DWORD_PTR)s_pszIvy2Source, pPlayer);
                QuestScript_RemoveItems((DWORD_PTR)s_pszIvy2Item, pPlayer);
                QuestScript_RemoveItems((DWORD_PTR)s_pszIvy2Drop, pPlayer);
                bPaid = TRUE;
            }
            else
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (0x8BB5A0): five _01 given; a failed AddItem_EXT (the WORD result not 1) asserts.
int CQNO_EU_IVY_2::GiveSourceItems(IGObj* pPlayer)
{
    DWORD dwResult = 0;
    pPlayer->AddItem_EXT(0, s_pszIvy2Source, 5, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
        return 1;
    BSAssertFail();
    return 0;
}

// vf38 (0x8BB5F0; event 24): the item when the roll is at least 50.
int CQNO_EU_IVY_2::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::TimeBarItemRoll(this, pPlayer, 50, s_pszIvy2Item, "SN_TALK_QNO_EU_IVY_2_10",
                                        TRUE);
}

// vf01 (0x8BB6C0; player, item). The "cannot use" message goes with the flags 0, 1; the place's
// WORD +0x0A is not set by the binary (a stack value; 0 here).
int CQNO_EU_IVY_2::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszIvy2Drop, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM", 0, 1);
        return 0;
    }
    if (pData->m_byRemainTime)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    placeTarget.x = 253.0f;
    placeTarget.y = 85.0f;
    placeTarget.z = 449.0f;
    placeTarget.wRegionID = 25950;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 600))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_IVY_2_09", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszIvy2Item, 2, (DWORD)-1) >= 20)
        return 0;
    DWORD dwSlots = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_IVY_2_15", 1, 0);
        return 0;
    }
    pPlayer->SendQuestStartTimeBar(m_dwID, 10);
    pData->m_byRemainTime = 10;
    pPlayer->SaveQuestNow(m_dwID);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CQNO_EU_IVY_3's slots (C127 rest, third porter).

// Util_StrCompareLocale (0x426F30; defined in GObjPC_2.cpp): 0 when the strings are equal.
int Util_StrCompareLocale(const char* psz1, const char* psz2);

namespace
{
const char* const s_pszIvy3Bundle = "ITEM_QNO_EU_IVY_3_01";
const char* const s_pszIvy3Change = "ITEM_QNO_EU_IVY_3_05";
const char* const s_pszIvy3Key = "ITEM_QNO_EU_IVY_3_06";
const char* const s_pszIvy3Proof = "ITEM_QNO_EU_IVY_3_08";
const char* const s_pszIvy3Content = "SN_CON_QNO_EU_IVY_3";

inline void SendIvy3Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// A place of the range checks (+0A is not set in the binary; 0 here).
inline void SetIvy3Place(GOBJ_PLACE* pPlace, WORD wRegionID, float x, float y, float z)
{
    pPlace->dw00 = 0;
    pPlace->dw04 = 0;
    pPlace->wRegionID = wRegionID;
    pPlace->w0A = 0;
    pPlace->x = x;
    pPlace->y = y;
    pPlace->z = z;
}

// The three spawn places of CheckRaise (a stack table of 5 DWORDs each: region, x, y, z, the
// range), the item that marks the place as done and the monster spawned there.
struct sIvy3SpawnPlace
{
    DWORD   dwRegionID;
    int     x;
    int     y;
    int     z;
    int     nRange;
};

const sIvy3SpawnPlace s_aIvy3Place[3] =
{
    { 27237, 1057, 218, 634, 1000 },
    { 25954, 1661, 180, 210, 700 },
    { 25187, 646, 182, 204, 600 },
};

const char* const s_apszIvy3PlaceItem[3] =
{
    "ITEM_QNO_EU_IVY_3_04", "ITEM_QNO_EU_IVY_3_03", "ITEM_QNO_EU_IVY_3_02"
};

const char* const s_apszIvy3PlaceMob[3] =
{
    "MOB_QT_01_PUNISHER", "MOB_QT_03_PUNISHER_CLON", "MOB_QT_01_SOLDIER_CLON"
};
// The five gather missions of the setup (the binary's switch on the index).
struct sIvy3Gather
{
    const char* pszMob;
    const char* pszItem;
    float       fDropRatio;
};

const sIvy3Gather s_aIvy3Gather[5] =
{
    { "MOB_QT_01_IVY", "ITEM_QNO_EU_IVY_3_08", 100.0f },
    { "MOB_QT_01_SOLDIER_CLON", "ITEM_QNO_EU_IVY_3_02", 100.0f },
    { "MOB_QT_03_PUNISHER_CLON", "ITEM_QNO_EU_IVY_3_03", 100.0f },
    { "MOB_QT_01_PUNISHER", "ITEM_QNO_EU_IVY_3_04", 100.0f },
    { "MOB_AM_PUNISHER", "ITEM_QNO_EU_IVY_3_05", 5.0f },
};
}  // namespace

// vf55 (0x8BDBA0). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions. The five gather missions (kind 1, one
// monster, one item each; the drop ratio 100, 5 for MOB_AM_PUNISHER; m_bTakeAll 0 except the
// first) and the kind-4 mission (5 x _01 at the NPC) are new'd with their inlined constructors.
int CQNO_EU_IVY_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_IVY_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 30;
    m_pCondition->m_nMinLevel = 20;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_EU_IVY_3");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_IVY_3::OnSetupQuest, &m_HandlerLinks);
    QNO_EU_IVY_3::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_EU_IVY_3::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 6;
    for (int i = 0; i < 5; ++i)
    {
        sQuestMission1* pGather = new sQuestMission1;
        pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pGather->m_dw04 = m_dwID;
        pGather->m_by08 = (BYTE)i;
        pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
        pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_GENERAL";
        pGather->m_dw0D = (DWORD_PTR)s_pszIvy3Content;
        pGather->m_nMonsterCount = 1;
        pGather->m_adwMonster[0] = (DWORD_PTR)s_aIvy3Gather[i].pszMob;
        pGather->m_dwItemCodeName = (DWORD_PTR)s_aIvy3Gather[i].pszItem;
        if (i != 0)
            pGather->m_bTakeAll = 0;
        pGather->m_afDropRatio[0] = s_aIvy3Gather[i].fDropRatio;
        pGather->m_nItemNeed = 1;
        m_vecMission.push_back(pGather);
    }
    sQuestMission4* pBundle = new sQuestMission4;
    pBundle->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBundle->m_dw04 = m_dwID;
    pBundle->m_by08 = 6;
    pBundle->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBundle->m_dw0D = (DWORD_PTR)s_pszIvy3Content;
    pBundle->m_adw19[0] = 1;
    pBundle->m_dw15 = (DWORD_PTR)"NPC_EU_GENERAL";
    pBundle->m_adw45[0] = (DWORD_PTR)s_pszIvy3Bundle;
    pBundle->m_adw19[1] = 5;
    pBundle->m_dw6D = 0;
    m_vecMission.push_back(pBundle);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_IVY_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_IVY_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_IVY_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_IVY_3_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_IVY_3_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_IVY_3_06";
    m_pszChatComplete = "SN_TALK_QNO_EU_IVY_3_20";
    m_pszTalkParty = "SN_TALK_QNO_EU_IVY_3_23";
    if (!LoadReward(m_dwID, 1))
        return 0;
    RegisterAtItem(s_pszIvy3Key);
    return 1;
}

// vf26 (0x8BE090; event 6: the monster, the player in the fourth argument). As
// CBasicQuest::OnEvent06 for MOB_AM_PUNISHER only (CompareStringA locale 0x400, flags 0): every
// gather mission's matching monster gets the event and the contents (6); a counted one marks
// the missions (100) and saves. No stop after the first kill. eax: 0 without quest data,
// CompareStringA - 2 for another monster, else the handler vector (the loop's end).
INT_PTR CQNO_EU_IVY_3::OnEvent06(IGObj* pMob, int nEvent, int nKind, IGObj* pPlayer)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    const char* pszCode = pMob->GetCodeName();
    int nPunisherLen = lstrlenA("MOB_AM_PUNISHER");
    int nCmp = CompareStringA(0x400, 0, pszCode, lstrlenA(pszCode), "MOB_AM_PUNISHER",
                              nPunisherLen) - CSTR_EQUAL;
    if (nCmp)
        return nCmp;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        sQuestMissionHead* pHead = m_vecMission.at(nMission);
        if (pHead->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER)
            continue;
        sQuestMission1* pMission = (sQuestMission1*)m_vecMission.at(nMission);
        for (int i = 0; i < pMission->m_nMonsterCount; ++i)
        {
            if (g_pEventGameServer->CompareText(pMob->GetCodeName(),
                                                (const char*)pMission->m_adwMonster[i]))
                continue;
            int bCounted = (*it)->OnEvent(pMission, pMob, nEvent, nKind, pPlayer);
            UpdateMissionResult(pPlayer, 6, pMission->m_by08, 1);
            if (bCounted)
            {
                pData->m_byMissionMask = 100;
                pPlayer->SaveQuestNow(m_dwID);
            }
        }
    }
    return (INT_PTR)&m_vecMissionHandler;
}

// vf24 (0x8BE2B0; player, event, kind, the monster). In a valid party the first gather mission
// whose handler counts the kill completes the check (slot 69); a kill of MOB_QT_01_IVY then
// takes every _01 and, while the player holds _06, every _06, gives _08 (its result is not
// read), slot 113 (0, 1, 0) and the contents of the quest (2, 1 then 2, 0). The binary
// returns void (0 here).
INT_PTR CQNO_EU_IVY_3::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    if (!pPlayer || !pMob)
        return 0;
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    if (!CheckParty(pPlayer))
        return 0;
    BOOL bGathered = FALSE;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER || bGathered)
            continue;
        if (!(*it)->OnEvent(m_vecMission.at(nMission), pPlayer, nEvent, nKind, pMob))
            continue;
        CheckComplete(pPlayer, 0, 1, NULL, 0);
        bGathered = TRUE;
        if (Util_StrCompareLocale(pMob->GetCodeName(), "MOB_QT_01_IVY"))
            continue;
        QuestScript_RemoveItems((DWORD_PTR)s_pszIvy3Bundle, pPlayer);
        if (!QuestScript::InquireItem(pPlayer, s_pszIvy3Key, 2, (DWORD)-1))
            continue;
        QuestScript_RemoveItems((DWORD_PTR)s_pszIvy3Key, pPlayer);
        DWORD dwResult = 0;
        pPlayer->AddItem_EXT(0, s_pszIvy3Proof, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 1, 0);
        pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)s_pszIvy3Content, 1, 1, 0,
                                           0, 2, 1);
        pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)s_pszIvy3Content, 1, 1, 0,
                                           0, 2, 0);
    }
    return 0;
}

// vf22 (0x8BE530; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the progress page 1 in a valid party (slot 90), else the party text (page 2); in progress
// with a reward the reward window (page 3) or the fail text; without one: holding _06 the text
// _04, holding _01 the "cannot" text, else once a game day (the BYTE m_by09 against the WORD
// of the day) the page 20; status 2 the reward window. Kind 1: the spots. Kind 2: status 4
// page 1 accepts (the mission items of kind 2 first), page 2 closes; else by page (3: the pay
// needs _08; 10: five _01 given; 20: the text _18). The binary returns void: eax is the last
// call's result here, 0 on the paths without a call.
INT_PTR CQNO_EU_IVY_3::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if (CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 1;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1],
                                             2, dwHandler);
            }
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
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
            if (QuestScript::InquireItem(pPlayer, s_pszIvy3Key, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_3_04",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszIvy3Bundle, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (pData->m_by09 == wDay)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_3_19",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_EU_IVY_3_17";
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_3_16", &pszAnswer, 1,
                                  dwHandler);
            pData->m_by09 = (BYTE)wDay;
            return pPlayer->SaveQuestNow(m_dwID);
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
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 2) && GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        sBasicQuestData* pNew = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pNew)
            return 0;
        pNew->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
        return pPlayer->SaveQuestNow(m_dwID);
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
        if (!QuestScript::InquireItem(pPlayer, s_pszIvy3Proof, 2, (DWORD)-1))
        {
            // BUG(GS-3754): the return skips
            // TerminateMenu / UpdateSpots, the menu stays open.
            return g_pEventGameServer->Log(
                0x2000000, "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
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
    {
        DWORD dwResult = 0;
        if ((BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
        {
            pPlayer->AddItem_EXT(0, s_pszIvy3Bundle, 5, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        else
        {
            pMenu->m_dwPage = 0;
        }
        break;
    }
    case 20:
        pMenu->m_dwPage = 10;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_3_18", &m_apszAnswer[0],
                                     1, dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendIvy3Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf29 (0x8BEC10; event 8): every _06 removed, then CBasicQuest::OnEvent08 (its result).
INT_PTR CQNO_EU_IVY_3::OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    QuestScript_RemoveItems((DWORD_PTR)s_pszIvy3Key, pPlayer);
    return CBasicQuest::OnEvent08(pPlayer, nEvent, nKind, pOther);
}

// vf103 (0x8BEC40, group Q042): 21 minutes; the members' quest data after the world test; a
// member without an earlier run needs _06. The binary returns a char.
BOOL CQNO_EU_IVY_3::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1260000, "SN_TALK_QNO_EU_IVY_3_27",
                                            s_pszIvy3Key, FALSE);
}

// vf01 (0x8BEF10; player, item). _01 / _05 / _06 only (CompareText); a teleporting player or
// one without the running quest: 0.
// _01: in a shared party (else _26) the first of the three places in range whose item the
// player does not hold yet (none: _25) spawns its monster near the player (world {1, 1}, a
// random angle 0 .. 2 pi truncated to a WORD, radius 20 .. 100); it gets an OnTimer (kind 1,
// event 20, once after 300000 ms) and an OnDeadForEventMonster with the place's item (kind 0,
// event 2). 1 (also when the spawn fails: asserted).
// _05: with a free slot and all three place items, _06 is given and one of each place item
// deleted (InquireSameItem 0, 0; a failed deletion asserts): 1; else 0.
// _06: in the default world (1) near the gate (600) in a shared party, the party leader
// creates the instance world (slot 103, its result not read); else the texts _10 / _08 / _09.
// 0.
int CQNO_EU_IVY_3::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    BYTE byRaise;
    if (!g_pEventGameServer->CompareText(s_pszIvy3Bundle, pItem->GetCodeName()))
        byRaise = 1;
    else if (!g_pEventGameServer->CompareText(s_pszIvy3Change, pItem->GetCodeName()))
        byRaise = 2;
    else if (!g_pEventGameServer->CompareText(s_pszIvy3Key, pItem->GetCodeName()))
        byRaise = 3;
    else
        return 0;
    if (pPlayer->GetTeleportState() || !pPlayer->GetQuestData(m_dwID) ||
        !QuestScript::IsInProgress(pPlayer, m_dwID))
        return 0;
    DWORD dwResult = 0;
    if (byRaise == 1)
    {
        if (!IsInSharedParty(pPlayer))
        {
            SendIvy3Message(pPlayer, "SN_TALK_QNO_EU_IVY_3_26");
            return 0;
        }
        GOBJ_PLACE placePlayer;
        GOBJ_PLACE placeSpot;
        SetIvy3Place(&placePlayer, 0, 0.0f, 0.0f, 0.0f);
        SetIvy3Place(&placeSpot, 0, 0.0f, 0.0f, 0.0f);
        GetObjPlace(pPlayer, &placePlayer);
        int nPlace = 0;
        for (;;)
        {
            const sIvy3SpawnPlace& spot = s_aIvy3Place[nPlace];
            placeSpot.wRegionID = (WORD)spot.dwRegionID;
            placeSpot.x = (float)spot.x;
            placeSpot.y = (float)spot.y;
            placeSpot.z = (float)spot.z;
            if (g_pEventGameServer->IsInRange(&placePlayer, &placeSpot, spot.nRange) &&
                !QuestScript::InquireItem(pPlayer, s_apszIvy3PlaceItem[nPlace], 2, (DWORD)-1))
                break;
            if (++nPlace >= 3)
            {
                SendIvy3Message(pPlayer, "SN_TALK_QNO_EU_IVY_3_25");
                return 0;
            }
        }
        float fUnit = (float)((double)rand() / 32767.0);
        float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
        fUnit = (float)((double)rand() / 32767.0);
        float fRadius = (float)(fUnit * 80.0 + 20.0);
        const char* pszMob = s_apszIvy3PlaceMob[nPlace];
        const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(pszMob));
        if (!pRefMob)
            return 0;
        DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(pszMob), 0);
        DWORD dwWorld = 0x00010001;     // the WORDs 1, 1
        DWORD dwAngle = (WORD)(int)fAngle;
        IGObj* pMob = (IGObj*)g_pEventGameServer->SpawnMonster(
            &dwWorld, 1, (DWORD)((const RefObjCommon*)pRefMob)->ID, dwAI, placePlayer, dwAngle,
                fRadius,
            NULL, 0);
        if (!pMob)
        {
            BSAssertFail();
            return 1;
        }
        QNO_EU_IVY_3::OnTimer* pTimer = new QNO_EU_IVY_3::OnTimer;
        pTimer->SetTimer(300000, 0);
        pMob->GetEventHandlers()->AddHandler(1, 20, pTimer, NULL);
        QNO_EU_IVY_3::OnDeadForEventMonster* pDead = new QNO_EU_IVY_3::OnDeadForEventMonster;
        pDead->m_strItem = s_apszIvy3PlaceItem[nPlace];
        pMob->GetEventHandlers()->AddHandler(0, 2, pDead, NULL);
        return 1;
    }
    if (byRaise == 2)
    {
        if (!(BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
            return 0;
        for (int i = 0; i < 3; ++i)
        {
            if (!QuestScript::InquireItem(pPlayer, s_apszIvy3PlaceItem[i], 2, (DWORD)-1))
                return 0;
        }
        pPlayer->AddItem_EXT(0, s_pszIvy3Key, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return 0;
        for (int i = 0; i < 3; ++i)
        {
            int nSlot = QuestScript::InquireItem(pPlayer, s_apszIvy3PlaceItem[i], 0, 0);
            pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
            if ((WORD)dwResult != 1)
            {
                BSAssertFail();
                return 0;
            }
        }
        return 1;
    }
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeGate;
    SetIvy3Place(&placePlayer, 0, 0.0f, 0.0f, 0.0f);
    SetIvy3Place(&placeGate, 0, 0.0f, 0.0f, 0.0f);
    GetObjPlace(pPlayer, &placePlayer);
    SetIvy3Place(&placeGate, 25183, 1882.0f, -169.0f, 632.0f);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeGate, 600))
    {
        SendIvy3Message(pPlayer, "SN_TALK_QNO_EU_IVY_3_10");
        return 0;
    }
    if (!IsInSharedParty(pPlayer))
    {
        SendIvy3Message(pPlayer, "SN_TALK_QNO_EU_IVY_3_08");
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (!pPlayer->GetPartyInfo((DWORD_PTR)&info))
        return 0;
    if (*(const DWORD*)info.ab0D == pPlayer->GetJID())
        CreateInstance(pPlayer);
    else
        SendIvy3Message(pPlayer, "SN_TALK_QNO_EU_IVY_3_09");
    return 0;
}

// ---------------------------------------------------------------------------------------------
// sub_8BBBE0 (C137): slot 1 of QNO_EU_IVY_3::OnTimer, QNO_EU_GENERAL_2::OnTimer and
// QNO_CA_TREASURE_5::OnTimer (one body, identical code folding). {monster}: 2 without one; else
// the spawned monster dies (SetLifeState 3, 255, 0.0) and the handler unlinks itself. 0.
namespace
{
int QuestMonsterTimeOut(CEVENTHandler* pHandler, CGameEventArg* pArg)
{
    IGObj* pMob = NULL;
    pArg->Read(&pMob, sizeof(pMob));
    if (!pMob)
        return 2;
    pMob->SetLifeState(3, 255, 0.0f);
    pHandler->Unlink();
    return 0;
}
}  // namespace

int QNO_EU_IVY_3::OnTimer::Handle(CGameEventArg* pArg)
{
    return QuestMonsterTimeOut(this, pArg);
}

int QNO_EU_GENERAL_2::OnTimer::Handle(CGameEventArg* pArg)
{
    return QuestMonsterTimeOut(this, pArg);
}

int QNO_CA_TREASURE_5::OnTimer::Handle(CGameEventArg* pArg)
{
    return QuestMonsterTimeOut(this, pArg);
}

// ---------------------------------------------------------------------------------------------
// QNO_EU_IVY_3::OnDeadForEventMonster (C137).

// 0x8BF7F0 (__stdcall): CEVENTHandler::CEVENTHandler (GetTickCount_wrap_8), the vftable, the
// string empty.
QNO_EU_IVY_3::OnDeadForEventMonster::OnDeadForEventMonster()
{
}

// 0x8BBC40 (from the asm): {dead monster, killer}: 2 without one of them or when the killer's
// party information fails (slot 76). Every member JID of the party (FindPCByJID; members not
// found are skipped) in the killer's game world whose place is within 1000 of the monster's
// (the monster's position read once) and who holds neither ITEM_QNO_EU_IVY_3_06 nor the item
// of the place (m_strItem) gets that item dropped by the monster (ForceDropItem: 1, the
// member's game ID). The handler unlinks itself; 0.
int QNO_EU_IVY_3::OnDeadForEventMonster::Handle(CGameEventArg* pArg)
{
    IGObj* pDead = NULL;
    IGObj* pKiller = NULL;
    pArg->Read(&pDead, sizeof(pDead));
    pArg->Read(&pKiller, sizeof(pKiller));
    if (!pDead || !pKiller)
        return 2;
    GOBJ_PARTY_INFO party;
    if (!pKiller->GetPartyInfo((DWORD_PTR)&party))
        return 2;
    GOBJ_ENTRY_POINT entryDead;
    pDead->GetPosInfo(&entryDead);
    for (std::vector<DWORD>::iterator it = party.vecMemberJID.begin(); it != party.vecMemberJID.end();
         ++it)
    {
        IGObj* pMember = g_pEventGameServer->FindPCByJID(*it);
        if (!pMember)
            continue;
        GOBJ_POSITION posMember;
        GOBJ_POSITION posKiller;
        WORD wMemberWorld = pMember->GetWorldID(&posMember)->wGameWorldID;
        if (pKiller->GetWorldID(&posKiller)->wGameWorldID != wMemberWorld)
            continue;
        GOBJ_ENTRY_POINT entryMember;
        pMember->GetPosInfo(&entryMember);
        GOBJ_PLACE placeDead;
        GOBJ_PLACE placeMember;
        QuestScript::ClearPlace(&placeDead);
        QuestScript::ClearPlace(&placeMember);
        placeDead.wRegionID = entryDead.wRegionID;
        placeDead.x = entryDead.vPos.x;
        placeDead.y = entryDead.vPos.y;
        placeDead.z = entryDead.vPos.z;
        placeMember.wRegionID = entryMember.wRegionID;
        placeMember.x = entryMember.vPos.x;
        placeMember.y = entryMember.vPos.y;
        placeMember.z = entryMember.vPos.z;
        if (g_pEventGameServer->IsInRange(&placeDead, &placeMember, 1000) != 1)
            continue;
        if (QuestScript::InquireItem(pMember, "ITEM_QNO_EU_IVY_3_06", 2, (DWORD)-1))
            continue;
        if (QuestScript::InquireItem(pMember, m_strItem.c_str(), 2, (DWORD)-1))
            continue;
        pDead->ForceDropItem((DWORD_PTR)m_strItem.c_str(), 1, pMember->GetGameID(), 0, 0, 0, 0,
                             0);
    }
    Unlink();
    return 0;
}
