#include "SR_GameServer/Quest/QNO_TQ_STONEBOARD_4.h"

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
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QuestBase.h"         // COnEventZoneEntered
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::CreatePartyInstance

// QNO_TQ_STONEBOARD_4.cpp: the quest objects of this .obj.

// sub_8DB530 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_STONEBOARD_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_STONEBOARD_2, g_QNO_TQ_STONEBOARD_2, "QNO_TQ_STONEBOARD_2")

// sub_8DE650 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_STONEBOARD_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_STONEBOARD_4, g_QNO_TQ_STONEBOARD_4, "QNO_TQ_STONEBOARD_4")

// QNO_TQ_STONEBOARD_4::OnDeadForGeneral1::vf01 (0x8DBCF0; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_STONEBOARD_4, OnDeadForGeneral1, "MOB_QT_TQ_TOMBGENERAL1", "SN_TALK_QNO_TQ_STONEBOARD_4_09")

// QNO_TQ_STONEBOARD_4::OnDeadForGeneral2::vf01 (0x8DBE50; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_STONEBOARD_4, OnDeadForGeneral2, "MOB_QT_TQ_TOMBGENERAL2", "SN_TALK_QNO_TQ_STONEBOARD_4_12")

// QNO_TQ_STONEBOARD_4::OnDeadForGeneral3::vf01 (0x8DBFB0; template Q006).
QUEST_ON_DEAD_FOR_GENERAL(QNO_TQ_STONEBOARD_4, OnDeadForGeneral3, "MOB_QT_TQ_TOMBGENERAL3", "SN_TALK_QNO_TQ_STONEBOARD_4_15")

// QNO_TQ_STONEBOARD_4::OnAfterActivated::vf01 (0x8DBBD0; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_TQ_STONEBOARD_4)

// 0xC676B8: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_TQ_STONEBOARD_4::g_InstanceWorld = { 1, 1 };

// QNO_TQ_STONEBOARD_4::OnInstanceInvitaionAnswered::vf01 (0x8DBAB0; template Q011).
QUEST_ON_INSTANCE_INVITATION_ANSWERED_PARTY(QNO_TQ_STONEBOARD_4)

// 0xC82730: the quest ID of QNO_TQ_STONEBOARD_4 (C138).
DWORD QNO_TQ_STONEBOARD_4::g_dwQuestID;

// QNO_TQ_STONEBOARD_4::OnSetupQuest::vf01 (0x8DE360; C138).
QUEST_ON_SETUP_INSTANCE(QNO_TQ_STONEBOARD_4)

// QNO_TQ_STONEBOARD_4::OnEnterWorld::vf01 (0x8DDC10; C138).
QUEST_ON_ENTER_WORLD_INSTANCE_TQ(QNO_TQ_STONEBOARD_4)

// QNO_TQ_STONEBOARD_4::OnLeaveWorld::vf01 (0x8DDB70; C138).
QUEST_ON_LEAVE_WORLD_TIMER_TQ(QNO_TQ_STONEBOARD_4)

// QNO_TQ_STONEBOARD_4::OnPartyStatusChanged::vf01 (sub_8D7270, folded; C138).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_TQ_STONEBOARD_4, QUEST_PARTY_LEAVE_BAN)

// QNO_TQ_STONEBOARD_4::OnUpdate::vf01 (0x8DC800; C139 porter, QUEST_ON_UPDATE_TQ).
QUEST_ON_UPDATE_TQ(QNO_TQ_STONEBOARD_4, "MOB_QT_TQ_TOMBGENERAL1", "MOB_QT_TQ_TOMBGENERAL2", "MOB_QT_TQ_TOMBGENERAL3", "MOB_QT_TQ_TOMBGENERAL4", QUEST_TQ_RADIUS_WIDE,
                   "SN_TALK_QNO_TQ_STONEBOARD_4_08", "SN_TALK_QNO_TQ_STONEBOARD_4_11", "SN_TALK_QNO_TQ_STONEBOARD_4_14", "SN_TALK_QNO_TQ_STONEBOARD_4_17",
                   "SN_TALK_QNO_TQ_STONEBOARD_4_28", "SN_TALK_QNO_TQ_STONEBOARD_4_26", "SN_TALK_QNO_TQ_STONEBOARD_4_27",
                   "SN_TALK_QNO_TQ_STONEBOARD_4_10", "SN_TALK_QNO_TQ_STONEBOARD_4_13", "SN_TALK_QNO_TQ_STONEBOARD_4_16", "SN_TALK_QNO_TQ_STONEBOARD_4_19")

// QNO_TQ_STONEBOARD_4::OnDeadForGeneral4::vf01 (0x8DC110; C139 porter, QUEST_ON_DEAD_FOR_GENERAL4).
QUEST_ON_DEAD_FOR_GENERAL4(QNO_TQ_STONEBOARD_4, "MOB_QT_TQ_TOMBGENERAL4", "SN_TALK_QNO_TQ_STONEBOARD_4_18", QUEST_TQ_POINT_RETURN)

// ReturnConst_3 (0x8DBAA0; C127): COnEventZoneEntered::Handle (QuestBase.h).
int COnEventZoneEntered::Handle(CGameEventArg* /*pArg*/)
{
    return 3;
}

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_STONEBOARD_4's slots (C127).

namespace
{
const char* const s_pszStone4Item1 = "ITEM_QNO_TQ_STONEBOARD_4_01";
const char* const s_pszStone4Item2 = "ITEM_QNO_TQ_STONEBOARD_4_02";
const char* const s_pszStone4Item3 = "ITEM_QNO_TQ_STONEBOARD_4_03";
const char* const s_pszStone4Full = "SN_TALK_QNO_TQ_STONEBOARD_4_29";

// The texts of the tomb quest shape (QuestScript::TombTalk; ORNAMENT_4 has no page 30).
const QuestScript::sTombQuestTexts s_Stone4Texts = {
    s_pszStone4Item1, s_pszStone4Item2, s_pszStone4Item3,
    "SN_TALK_QNO_TQ_STONEBOARD_4_11", "SN_TALK_QNO_TQ_STONEBOARD_4_17",
    "SN_TALK_QNO_TQ_STONEBOARD_4_18", "SN_TALK_QNO_TQ_STONEBOARD_4_03",
    "SN_TALK_QNO_TQ_STONEBOARD_4_04"};

inline void SendStone4Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// A place of the range check (+0A is not set in the binary; 0 here).
inline void SetStone4Place(GOBJ_PLACE* pPlace, WORD wRegionID, float x, float y, float z)
{
    pPlace->dw00 = 0;
    pPlace->dw04 = 0;
    pPlace->wRegionID = wRegionID;
    pPlace->w0A = 0;
    pPlace->x = x;
    pPlace->y = y;
    pPlace->z = z;
}
}  // namespace

// vf55 (0x8DE6C0). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the mission.
int CQNO_TQ_STONEBOARD_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_STONEBOARD_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 90;
    m_pCondition->m_nMinLevel = 80;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 0;
    m_bRetryAfterDrop = 1;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_SHAMAN";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_TQ_STONEBOARD_4");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_TQ_STONEBOARD_4::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_TQ_STONEBOARD_4::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_TQ_STONEBOARD_4::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CH_SHAMAN"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_STONEBOARD_4_01";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_TQ_TOMBGENERAL4";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    m_pszTalkReward = "SN_TALK_QNO_TQ_STONEBOARD_4_20";
    m_pszTalkParty = "SN_TALK_QNO_TQ_STONEBOARD_4_20";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_STONEBOARD_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_STONEBOARD_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_STONEBOARD_4_05";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_STONEBOARD_4_06";
    m_pszTalkFail = "SN_TALK_QNO_TQ_STONEBOARD_4_07";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_STONEBOARD_4_21";
    m_pszChatComplete = "SN_TALK_QNO_TQ_STONEBOARD_4_22";
    return LoadReward(m_dwID, 0) && RegisterAtItem(s_pszStone4Item3) != 0;
}

// vf24 (0x8DEA40; player, event, kind, the monster; group Q083 with CQNO_TQ_ORNAMENT_4's
// 0x8DA060). As CQNO_RM_OLDWOMAN_6::OnEvent04: a counted kill marks the missions (100),
// completes the quest and updates the result of mission kind 4; while the player holds _01 it
// and _03 are removed and _02 given (a failed AddItem_EXT is logged with the JID). eax: 0
// without quest data or party, else the handler vector (the loop's end test).
INT_PTR CQNO_TQ_STONEBOARD_4::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::TombKill(this, pPlayer, nEvent, nKind, pMob, s_Stone4Texts);
}

// vf22 (0x8DEC80; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// the progress page 1 in a valid party (slot 90), else the party text (page 2); in progress
// without a reward: holding _01 the "cannot" text, else once a game day (the BYTE m_by09
// against the WORD of the day) the page 20; with a reward the reward window (page 3) or the
// fail text; status 2 the reward window. Kind 2: status 4 page 1 accepts with two free slots
// (_01 and _03 given, the accept page 30 with the answer "_03", the game day); else by page.
// eax: the call results; the paths the binary leaves without a call return 0. C131: the body is
// QuestScript::TombTalk (shared with CQNO_TQ_ORNAMENT_4).
INT_PTR CQNO_TQ_STONEBOARD_4::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::TombTalk(this, pNPC, nKind, pPlayer, s_Stone4Texts);
}

// vf103 (0x8DF3A0): 32 minutes; the members' quest data first; a member without an earlier run
// needs _01 and _03. The binary returns a char.
BOOL CQNO_TQ_STONEBOARD_4::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1920000, s_pszStone4Full,
                                            s_pszStone4Item1, TRUE, s_pszStone4Item3);
}

// vf01 (0x8DF690; player, item). Both range checks are made before the test. The leader's slot
// 103 result is not read. Always 0.
int CQNO_TQ_STONEBOARD_4::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszStone4Item3, pItem->GetCodeName()))
        return 0;
    if (!pPlayer->GetQuestData(m_dwID) || !QuestScript::IsInProgress(pPlayer, m_dwID) ||
        pPlayer->GetTeleportState())
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1)
        return 0;
    if (!QuestScript::InquireItem(pPlayer, s_pszStone4Item1, 2, (DWORD)-1) ||
        !QuestScript::InquireItem(pPlayer, s_pszStone4Item3, 2, (DWORD)-1))
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTomb1;
    GOBJ_PLACE placeTomb2;
    SetStone4Place(&placePlayer, 0, 0.0f, 0.0f, 0.0f);
    SetStone4Place(&placeTomb1, 0, 0.0f, 0.0f, 0.0f);
    SetStone4Place(&placeTomb2, 0, 0.0f, 0.0f, 0.0f);
    GetObjPlace(pPlayer, &placePlayer);
    SetStone4Place(&placeTomb1, 0x8007, -3.0f, 11.0f, 674.0f);
    SetStone4Place(&placeTomb2, 0x8007, 2.0f, 11.0f, 1090.0f);
    BOOL bNear1 = g_pEventGameServer->IsInRange(&placePlayer, &placeTomb1, 600);
    BOOL bNear2 = g_pEventGameServer->IsInRange(&placePlayer, &placeTomb2, 600);
    if (!bNear1 && !bNear2)
    {
        SendStone4Message(pPlayer, "SN_TALK_QNO_TQ_STONEBOARD_4_25");
        return 0;
    }
    if (!IsInSharedParty(pPlayer))
    {
        SendStone4Message(pPlayer, "SN_TALK_QNO_TQ_STONEBOARD_4_23");
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info))
    {
        if (*(const DWORD*)info.ab0D != pPlayer->GetJID())
        {
            SendStone4Message(pPlayer, "SN_TALK_QNO_TQ_STONEBOARD_4_24");
            return 0;
        }
        CreateInstance(pPlayer);
    }
    return 0;
}

// vf23 (0x8DF9A0, event 5; the player in the fourth argument). Not ready: BSAssertFail's eax; a
// kind other than 0 asserts and goes on. eax: CBasicQuest::OnEvent05's without quest data, the
// quest block reset's, or the condition block.
INT_PTR CQNO_TQ_STONEBOARD_4::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    if (!pData)
        return CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
    if (!m_bReady)
        return BSAssertFail();
    if (nKind)
    {
        BSAssertFail();
    }
    else
    {
        StartQuest(pPlayer);
        pMenu->m_dwPage = 30;
        const char* pszAnswer = "SN_TALK_QNO_TQ_STONEBOARD_4_03";
        QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &pszAnswer, 1, m_adwNPCHandler01[0]);
        sBasicQuestData* pNew = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (pNew)
        {
            pNew->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
        }
    }
    if ((GetMissionKinds(pPlayer) & 1) || (GetMissionKinds(pPlayer) & 4) ||
        (GetMissionKinds(pPlayer) & 8) || m_pCondition->m_byResetBlock == 1)
    {
        pPlayer->ResetQuestBlock();
        return 0;   // eax: ResetQuestBlock's (void; the tail jump of the original)
    }
    return (INT_PTR)m_pCondition;
}

// vf29 (0x8DFAE0, event 8; group Q084 with CQNO_TQ_ORNAMENT_4's 0x8DAFE0; the shape of group
// Q069 with three items). The quest data is not checked for NULL. eax: slot 63's result when
// the quest is not ready, else the condition block (read by the repeat test).
INT_PTR CQNO_TQ_STONEBOARD_4::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                        IGObj* /*pOther*/)
{
    return QuestScript::TombDropReset(this, pPlayer, s_pszStone4Item1, s_pszStone4Item2,
                                      s_pszStone4Item3);
}

// vf55 (0x8DB5A0; C141). The stores in the binary's order.
int CQNO_TQ_STONEBOARD_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_STONEBOARD_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 90;
    m_pCondition->m_nMinLevel = 80;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL_SW";
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL_SW"));
    m_dw484 = 4;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 1.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CH_GENARAL_SW";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_STONEBOARD_2_01";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TQ_ROYALSOLDIER";
    pGather->m_nItemNeed = 1;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_TQ_STONEBOARD_2_01";
    m_vecMission.push_back(pGather);
    pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 1.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CH_GENARAL_SW";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_STONEBOARD_2_02";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TQ_ROYALSOLDIER";
    pGather->m_nItemNeed = 1;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_TQ_STONEBOARD_2_02";
    m_vecMission.push_back(pGather);
    pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 1.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 2;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CH_GENARAL_SW";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_STONEBOARD_2_03";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TQ_ROYALSOLDIER";
    pGather->m_nItemNeed = 1;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_TQ_STONEBOARD_2_03";
    m_vecMission.push_back(pGather);
    pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 1.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 3;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CH_GENARAL_SW";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_STONEBOARD_2_04";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_TQ_ROYALSOLDIER";
    pGather->m_nItemNeed = 1;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_TQ_STONEBOARD_2_04";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_SMITH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_STONEBOARD_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_STONEBOARD_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_STONEBOARD_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_STONEBOARD_2_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_STONEBOARD_2_05";
    m_pszChatComplete = "SN_TALK_QNO_TQ_STONEBOARD_2_06";
    return LoadReward(m_dwID, 0) != 0;
}
