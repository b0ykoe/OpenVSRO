#include "SR_GameServer/Quest/QNO_EU_HWAN_1_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::HwanItemTalk, HwanKillMissions

#include "SR_GameServer/Quest/QHwan141.inl"
#include "SR_GameServer/Quest/QHwan16.inl"

// QNO_EU_HWAN_1_1.cpp: the quest objects of this .obj.

// sub_8FABE0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_1_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_1_2, g_QNO_EU_HWAN_1_2, "QNO_EU_HWAN_1_2")

// sub_8F75D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_1_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_1_5, g_QNO_CH_HWAN_1_5, "QNO_CH_HWAN_1_5")

// sub_8F8310 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_1_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_1_6, g_QNO_CH_HWAN_1_6, "QNO_CH_HWAN_1_6")

// The texts of CQNO_CH_HWAN_1_6 and the template's members for it
// (C135: vf55 0x8F8380, vf103 0x8F8700, vf22 sub_8F8610).
QHWAN16_TEXT(CQNO_CH_HWAN_1_6, "QNO_CH_HWAN_1_6", "QNO_CH_HWAN_1_5", "NPC_CH_SHAMAN", "NPC_CH_GENARAL", FALSE)

template class CQHwan16<CQNO_CH_HWAN_1_6>;

// sub_8FA120 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_1_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_1_1, g_QNO_EU_HWAN_1_1, "QNO_EU_HWAN_1_1")

// sub_8F5370 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_1_4_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_1_4_1, g_QNO_CH_HWAN_1_4_1, "QNO_CH_HWAN_1_4_1")

// 0xC676D4: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_CH_HWAN_1_5::g_InstanceWorld = { 1, 1 };

// QNO_CH_HWAN_1_5::OnInstanceInvitaionAnswered::vf01 (0x8F6490; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_CH_HWAN_1_5)

// 0xC676D8: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_EU_HWAN_1_1::g_InstanceWorld = { 1, 1 };

// QNO_EU_HWAN_1_1::OnInstanceInvitaionAnswered::vf01 (0x8F8C10; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_EU_HWAN_1_1)

// 0xC82758: the quest ID of QNO_CH_HWAN_1_5 (0 until a handler of the quest looks it up).
DWORD QNO_CH_HWAN_1_5::g_dwQuestID;

// QNO_CH_HWAN_1_5::OnSetupQuest::vf01 (0x8F72B0; C139 porter).
QUEST_ON_SETUP_INSTANCE_TIME(QNO_CH_HWAN_1_5)

// QNO_CH_HWAN_1_5::OnEnterWorld::vf01 (0x8F6E40; C139 porter).
QUEST_ON_ENTER_WORLD_HWAN(QNO_CH_HWAN_1_5)

// QNO_CH_HWAN_1_5::OnDeadForGhost::vf01 (0x8F64F0; C139 porter, template Q027).
QUEST_ON_DEAD_FOR_GHOST(QNO_CH_HWAN_1_5, "MOB_QT_CH_CHARGHOST_01", "SN_TALK_QNO_CH_HWAN_1_5_09", "ITEM_QNO_CH_HWAN_1_5_01",
                        "ITEM_QNO_CH_HWAN_1_5_02")

// QNO_CH_HWAN_1_5::OnUpdate::vf01 (0x8F6720; C139 porter, from the asm).
QUEST_ON_UPDATE_HWAN_GHOST(QNO_CH_HWAN_1_5, "MOB_QT_CH_CHARGHOST_01", 25253, 177.0f, 233.0f, 684.0f, 1, 1,
                           "SN_TALK_QNO_CH_HWAN_1_5_10")

// QNO_CH_HWAN_1_5::OnLeaveWorld::vf01 (0x8F6D90; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_CH_HWAN_1_5)

// 0xC8275C: the quest ID of QNO_EU_HWAN_1_1 (0 until a handler of the quest looks it up).
DWORD QNO_EU_HWAN_1_1::g_dwQuestID;

// QNO_EU_HWAN_1_1::OnDeadForSoldier_1_1::vf01 (0x8F8C70; C139 porter, template Q025).
QUEST_ON_DEAD_FOR_SOLDIER(QNO_EU_HWAN_1_1, OnDeadForSoldier_1_1, "MOB_QT_EU_SOLDIER_01_1")

// QNO_EU_HWAN_1_1::OnSetupQuest::vf01 (0x8F9DE0; C140 porter).
QUEST_ON_SETUP_INSTANCE_TIME_WORLD(QNO_EU_HWAN_1_1)

// QNO_EU_HWAN_1_1::OnEnterWorld::vf01 (0x8F9930; C140 porter).
QUEST_ON_ENTER_WORLD_SOLDIER(QNO_EU_HWAN_1_1, "ARCHER")

// QNO_EU_HWAN_1_1::OnUpdate::vf01 (0x8F8DE0; C140 porter; GS-3995).
QUEST_ON_UPDATE_HWAN_SOLDIER(QNO_EU_HWAN_1_1,
    "MOB_QT_EU_SOLDIER_01_1", 22454, 1102.0f, 91.0f, 704.0f, QNO_EU_HWAN_1_1::OnDeadForSoldier_1_1,
    "MOB_QT_EU_SOLDIER_01_2", 22454, 1149.0f, 91.0f, 653.0f, QNO_EU_HWAN_1_1::OnDeadForSoldier_1_1,
    FALSE, 30000, "SN_TALK_QNO_EU_HWAN_1_1_11", "SN_TALK_QNO_EU_HWAN_1_1_09", "SN_TALK_QNO_EU_HWAN_1_1_08", TRUE, TRUE)

// QNO_EU_HWAN_1_1::OnLeaveWorld::vf01 (0x8F9880; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_EU_HWAN_1_1)

// CQNO_CH_HWAN_1_5::vf29 (0x8F8130; template Q012): slot 29 (OnEvent08).
QUEST_DROP_TAKE_ITEMS(CQNO_CH_HWAN_1_5, "ITEM_QNO_CH_HWAN_1_5_01", "ITEM_QNO_CH_HWAN_1_5_02")

// ---------------------------------------------------------------------------------------------
// CQNO_CH_HWAN_1_5's slots (C132; slot 29 is the template Q012 above).

namespace
{
const char* const s_pszChHwan15Item = "ITEM_QNO_CH_HWAN_1_5_01";
}  // namespace

// vf55 (0x8F7640). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions.
int CQNO_CH_HWAN_1_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_HWAN_1_4_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_SHAMAN";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_CH_HWAN_1_5");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_CH_HWAN_1_5::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_CH_HWAN_1_5::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_CH_HWAN_1_5::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CH_SHAMAN"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_1_5";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_CH_CHARGHOST_01";
    pKill->m_dw109 = 1;
    pKill->m_ab10D[0] = 1;
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_1_5";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_CH_SHAMAN";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszChHwan15Item;
    pBring->m_adw19[1] = 1;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_HWAN_1_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_HWAN_1_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_HWAN_1_5_05";
    m_pszTalkCannot = "SN_TALK_QNO_CH_HWAN_1_5_04";
    m_pszTalkReward = "SN_TALK_QNO_CH_HWAN_1_5_06";
    m_pszChatComplete = "SN_TALK_QNO_CH_HWAN_1_5_07";
    m_pszTalkFail = "SN_TALK_QNO_CH_HWAN_1_5_08";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x8F7A00, group Q028): one _01 given at the accept; the "cannot" text is the literal
// "_03" with the answer "_04" (m_pszTalkCannot); the pay removes ITEM_QNO_CH_HWAN_1_5_02.
INT_PTR CQNO_CH_HWAN_1_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, s_pszChHwan15Item, 1,
                                     "SN_TALK_QNO_CH_HWAN_1_5_04", "SN_TALK_QNO_CH_HWAN_1_5_03",
                                     "ITEM_QNO_CH_HWAN_1_5_02");
}

// sub_8F7E70 (slot 24; folded with the slots 24 of CQNO_CH_HWAN_2_5 and CQNO_EU_HWAN_1_5 / 2_5,
// which forward to the same helper).
INT_PTR CQNO_CH_HWAN_1_5::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::HwanKillMissions(this, pPlayer, nEvent, nKind, pMob);
}

// vf103 (0x8F8010, group Q029): 12 minutes, no job test; the text of QNO_CH_HWAN_1_1 (_10), as
// the binary.
BOOL CQNO_CH_HWAN_1_5::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateJobInstance(this, pPlayer, 720000, "SN_TALK_QNO_CH_HWAN_1_1_10",
                                          FALSE);
}

// sub_902360 (slot 104, folded; QNO_CH_HWAN_2_1.cpp).
int CQNO_CH_HWAN_1_5::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// sub_9055D0 (slot 32, folded; QNO_EU_HWAN_2_1.cpp by address): QuestScript::CountDownInWorld
// with the tick text (byte_AE07FC, the empty string).
INT_PTR CQNO_CH_HWAN_1_5::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::CountDownInWorld(this, pPlayer, "");
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp by address).
INT_PTR CQNO_CH_HWAN_1_5::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// ---------------------------------------------------------------------------------------------
// CQNO_EU_HWAN_1_1's slots (C133): CQNO_CH_HWAN_1_1 with the EU texts (diffed).

// vf55 (0x8FA190). The stores in the binary's order; without the instance world 0 before the
// handler and the mission.
int CQNO_EU_HWAN_1_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pCondition->m_byTimerKind = 1;
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_EU_HWAN_1_1");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_HWAN_1_1::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_EU_HWAN_1_1::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_EU_HWAN_1_1::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_1_1";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_EU_SOLDIER_01_1";
    pKill->m_dw109 = 1;
    pKill->m_ab10D[0] = 1;
    pKill->m_dw149 = 1;
    pKill->m_by08 = 0;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_HWAN_1_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_HWAN_1_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_HWAN_1_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_HWAN_1_1_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_HWAN_1_1_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_HWAN_1_1_09";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8FA490, group Q088).
INT_PTR CQNO_EU_HWAN_1_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, NULL, 0,
                                     "SN_TALK_QNO_EU_HWAN_1_1_05");
}

// vf103 (0x8FA850, group Q026): 12 minutes.
BOOL CQNO_EU_HWAN_1_1::CreateInstance(IGObj* pPlayer)
{
    // BUG(GS-3870): the "no job" text of QNO_CH_HWAN_1_1, not this quest's.
    return QuestScript::CreateJobInstance(this, pPlayer, 720000, "SN_TALK_QNO_CH_HWAN_1_1_10");
}

// sub_902360 (slot 104, folded; QNO_CH_HWAN_2_1.cpp).
int CQNO_EU_HWAN_1_1::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// sub_8FA980 (slot 29, folded; this .obj).
INT_PTR CQNO_EU_HWAN_1_1::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::ResetDialogQuest(this, pPlayer, NULL);
}

// vf32 (0x8FAA00; event 14): sub_9055D0's body (the empty tick text byte_AE07FC) without the 5 s
// tick.
INT_PTR CQNO_EU_HWAN_1_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::CountDownInWorld(this, pPlayer, "", FALSE);
}

// sub_908350 (slot 42, folded; QNO_EU_HWAN_2_1.cpp).
INT_PTR CQNO_EU_HWAN_1_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::ResendInstanceTime(this, pPlayer);
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp).
INT_PTR CQNO_EU_HWAN_1_1::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// ---------------------------------------------------------------------------------------------
// CQNO_CH_HWAN_1_4_1 (C133): the template CQHwan141 (QHwan141.inl) with these texts.

// 0xC82750: the quest game server of the handlers (copied by the setup).
Quest::CGameServer* QNO_CH_HWAN_1_4_1::g_pQuestServer = NULL;

// 0xC82754: the quest ID of QNO_CH_HWAN_1_4_1 (C139 porter).
DWORD QNO_CH_HWAN_1_4_1::g_dwQuestID;

// QNO_CH_HWAN_1_4_1::OnPreUseItem::vf01 (0x8F4FD0; C139 porter, template Q096, from the asm).
QUEST_ON_PRE_USE_ITEM_SLOT(QNO_CH_HWAN_1_4_1, "ITEM_QNO_CH_HWAN_1_4_04", "SN_TALK_QNO_CH_HWAN_1_4_1_11",
                           "ITEM_QNO_CH_HWAN_1_4_01")

// QNO_CH_HWAN_1_4_1::OnSetupQuest::vf01 (0x8F50D0; C139 porter).
QUEST_ON_SETUP_PRE_USE_ITEM(QNO_CH_HWAN_1_4_1, "QNO_CH_HWAN_1_4_1")

// QNO_CH_HWAN_1_4_1::OnAbortQuest::vf01 (0x8F52B0; C139 porter, template Q097).
QUEST_ON_ABORT_PRE_USE_ITEM3(QNO_CH_HWAN_1_4_1, "QNO_CH_HWAN_1_4_1", "ITEM_QNO_CH_HWAN_1_4_01", "ITEM_QNO_CH_HWAN_1_4_02",
                             "ITEM_QNO_CH_HWAN_1_4_04")

const sQHwan141Text CQNO_CH_HWAN_1_4_1::s_Text =
{
    "QNO_CH_HWAN_1_4",
    "NPC_CH_GENARAL_SW",
    "NPC_CH_SHAMAN",
    "SN_CON_QNO_CH_HWAN_1_4_1",
    "SN_NPC_CH_GENARAL_SW_QS",
    "SN_NPC_CH_SHAMAN_QS",
    {
        NULL,
        "SN_TALK_QNO_CH_HWAN_1_4_1_01",
        "SN_TALK_QNO_CH_HWAN_1_4_1_02",
        "SN_TALK_QNO_CH_HWAN_1_4_1_03",
        "SN_TALK_QNO_CH_HWAN_1_4_1_04",
        "SN_TALK_QNO_CH_HWAN_1_4_1_05",
        "SN_TALK_QNO_CH_HWAN_1_4_1_06",
        "SN_TALK_QNO_CH_HWAN_1_4_1_07",
        "SN_TALK_QNO_CH_HWAN_1_4_1_08",
        "SN_TALK_QNO_CH_HWAN_1_4_1_09",
        "SN_TALK_QNO_CH_HWAN_1_4_1_10",
        "SN_TALK_QNO_CH_HWAN_1_4_1_11",
        "SN_TALK_QNO_CH_HWAN_1_4_1_12",
        "SN_TALK_QNO_CH_HWAN_1_4_1_13",
        "SN_TALK_QNO_CH_HWAN_1_4_1_14"
    },
    "SN_TALK_QNO_EU_EASTEU_14_1_10",
    "ITEM_QNO_CH_HWAN_1_4_10",
    FALSE
};

// vf55 (0x8FAC50; C141). The stores in the binary's order.
int CQNO_EU_HWAN_1_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_HWAN_1_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_WITCH";
    m_vecMissionNPC.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_1_2";
    pDialog->m_by6A = 1;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_EU_HWAN_1_2_05";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_HWAN_1_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_HWAN_1_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_HWAN_1_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_HWAN_1_2_04";
    m_pszChatDeliver = "SN_TALK_QNO_EU_HWAN_1_2_06";
    return LoadReward(m_dwID, 0) != 0;
}
