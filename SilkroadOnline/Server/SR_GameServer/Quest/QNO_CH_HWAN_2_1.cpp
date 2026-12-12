#include "SR_GameServer/Quest/QNO_CH_HWAN_2_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddHandler / AddBeforeHandler
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::HwanItemTalk, CreateJobInstance

#include "SR_GameServer/Quest/QHwan141.inl"
#include "SR_GameServer/Quest/QHwan16.inl"

// QNO_CH_HWAN_2_1.cpp: the quest objects of this .obj (C128: CQNO_CH_HWAN_2_1's slots and the
// folded slot 104 sub_902360).

// sub_8FF9F0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_1_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_1_6, g_QNO_EU_HWAN_1_6, "QNO_EU_HWAN_1_6")

// The texts of CQNO_EU_HWAN_1_6 and the template's members for it
// (C135: vf55 0x8FFA60, vf103 0x8FFCF0, vf22 sub_90B7C0).
QHWAN16_TEXT(CQNO_EU_HWAN_1_6, "QNO_EU_HWAN_1_6", "QNO_EU_HWAN_1_5", "NPC_EU_WITCH", "NPC_EU_GENERAL", TRUE)

template class CQHwan16<CQNO_EU_HWAN_1_6>;

// sub_8FEE50 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_1_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_1_5, g_QNO_EU_HWAN_1_5, "QNO_EU_HWAN_1_5")

// sub_901940 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_2_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_2_1, g_QNO_CH_HWAN_2_1, "QNO_CH_HWAN_2_1")

// sub_8FCBF0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_1_4_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_1_4_1, g_QNO_EU_HWAN_1_4_1, "QNO_EU_HWAN_1_4_1")

// 0xC676DC: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_EU_HWAN_1_5::g_InstanceWorld = { 1, 1 };

// QNO_EU_HWAN_1_5::OnInstanceInvitaionAnswered::vf01 (0x8FDD10; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_EU_HWAN_1_5)

// 0xC676E0: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_CH_HWAN_2_1::g_InstanceWorld = { 1, 1 };

// QNO_CH_HWAN_2_1::OnInstanceInvitaionAnswered::vf01 (0x900200; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_CH_HWAN_2_1)

// 0xC82768: the quest ID of QNO_EU_HWAN_1_5 (0 until a handler of the quest looks it up).
DWORD QNO_EU_HWAN_1_5::g_dwQuestID;

// QNO_EU_HWAN_1_5::OnSetupQuest::vf01 (0x8FEB30; C139 porter).
QUEST_ON_SETUP_INSTANCE_TIME(QNO_EU_HWAN_1_5)

// QNO_EU_HWAN_1_5::OnEnterWorld::vf01 (0x8FE6C0; C139 porter).
QUEST_ON_ENTER_WORLD_HWAN(QNO_EU_HWAN_1_5)

// QNO_EU_HWAN_1_5::OnDeadForGhost::vf01 (0x8FDD70; C139 porter, template Q027).
QUEST_ON_DEAD_FOR_GHOST(QNO_EU_HWAN_1_5, "MOB_QT_CH_CHARGHOST_01", "SN_TALK_QNO_EU_HWAN_1_5_09", "ITEM_QNO_EU_HWAN_1_5_01",
                        "ITEM_QNO_CH_HWAN_1_5_02")

// QNO_EU_HWAN_1_5::OnUpdate::vf01 (0x8FDFA0; C139 porter, from the asm).
QUEST_ON_UPDATE_HWAN_GHOST(QNO_EU_HWAN_1_5, "MOB_QT_CH_CHARGHOST_01", 27728, 1752.0f, 693.0f, 1673.0f, 1, 1,
                           "SN_TALK_QNO_EU_HWAN_1_5_10")

// QNO_EU_HWAN_1_5::OnLeaveWorld::vf01 (0x8FE610; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_EU_HWAN_1_5)

// 0xC8276C: the quest ID of QNO_CH_HWAN_2_1 (0 until a handler of the quest looks it up).
DWORD QNO_CH_HWAN_2_1::g_dwQuestID;

// QNO_CH_HWAN_2_1::OnDeadForSoldier_2_1::vf01 (0x900260; C139 porter, template Q025).
QUEST_ON_DEAD_FOR_SOLDIER(QNO_CH_HWAN_2_1, OnDeadForSoldier_2_1, "MOB_QT_CH_SOLDIER_02_1")

// QNO_CH_HWAN_2_1::OnSetupQuest::vf01 (0x901600; C140 porter).
QUEST_ON_SETUP_INSTANCE_TIME_WORLD(QNO_CH_HWAN_2_1)

// QNO_CH_HWAN_2_1::OnEnterWorld::vf01 (0x901150; C140 porter).
QUEST_ON_ENTER_WORLD_SOLDIER(QNO_CH_HWAN_2_1, "DOCTOR")

// QNO_CH_HWAN_2_1::OnUpdate::vf01 (0x900510; C140 porter; GS-3995).
QUEST_ON_UPDATE_HWAN_SOLDIER(QNO_CH_HWAN_2_1,
    "MOB_QT_CH_SOLDIER_02_1", 22966, 893.0f, 52.0f, 1087.0f, QNO_CH_HWAN_2_1::OnDeadForSoldier_2_1,
    "MOB_QT_CH_SOLDIER_02_2", 22966, 893.0f, 52.0f, 1087.0f, QNO_CH_HWAN_2_1::OnDeadForSoldier_2_2,
    TRUE, 600000, "SN_TALK_QNO_CH_HWAN_2_1_14", "SN_TALK_QNO_CH_HWAN_2_1_12", "SN_TALK_QNO_CH_HWAN_2_1_11", FALSE, FALSE)

// QNO_CH_HWAN_2_1::OnDeadForSoldier_2_2::vf01 (0x9003D0; C139 porter, template Q102).
QUEST_ON_DEAD_FOR_SOLDIER_RESPAWN(QNO_CH_HWAN_2_1, OnDeadForSoldier_2_2, "MOB_QT_CH_SOLDIER_02_2")

// QNO_CH_HWAN_2_1::OnTimer_Second::vf01 (0x900470; C139 porter, template Q103).
QUEST_ON_TIMER_WAKE_SOLDIER(QNO_CH_HWAN_2_1, "MOB_QT_CH_SOLDIER_02_1", "MOB_QT_CH_SOLDIER_02_2")

// QNO_CH_HWAN_2_1::OnLeaveWorld::vf01 (0x9010A0; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_CH_HWAN_2_1)

// CQNO_EU_HWAN_1_5::vf29 (0x8FF810; template Q012): slot 29 (OnEvent08).
QUEST_DROP_TAKE_ITEMS(CQNO_EU_HWAN_1_5, "ITEM_QNO_EU_HWAN_1_5_01", "ITEM_QNO_CH_HWAN_1_5_02")

// ---------------------------------------------------------------------------------------------
// CQNO_CH_HWAN_2_1's slots (C128).

namespace
{
const char* const s_pszHwan21Item = "ITEM_QNO_CH_WHAN_2_1_01";
}  // namespace

// vf55 (0x9019B0). The stores in the binary's order; without the instance world 0 before the
// handler and the missions (its type is not checked).
int CQNO_CH_HWAN_2_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_HWAN_1_6"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_CH_HWAN_2_1");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_CH_HWAN_2_1::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_CH_HWAN_2_1::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_CH_HWAN_2_1::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CH_GENARAL"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_2_1";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_CH_SOLDIER_02_1";
    pKill->m_dw109 = 1;
    pKill->m_ab10D[0] = 1;
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission8* pCatch = new sQuestMission8;
    pCatch->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pCatch->m_dw04 = m_dwID;
    pCatch->m_by08 = 1;
    pCatch->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pCatch->m_dw15 = (DWORD_PTR)"NPC_CH_GENARAL";
    pCatch->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_2_1";
    pCatch->m_adw19[0] = 1;
    pCatch->m_adw19[1] = 50;
    pCatch->m_adw45[0] = (DWORD_PTR)s_pszHwan21Item;
    pCatch->m_dw71 = 0;
    pCatch->m_by79 = 1;
    pCatch->m_dw7A = (DWORD_PTR)s_pszHwan21Item;
    m_vecMission.push_back(pCatch);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_HWAN_2_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_HWAN_2_1_03";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_HWAN_2_1_02";
    m_pszTalkCannot = "SN_TALK_QNO_CH_HWAN_2_1_04";
    m_pszTalkFail = "SN_TALK_QNO_CH_HWAN_2_1_06";
    m_pszTalkReward = "SN_TALK_QNO_CH_HWAN_2_1_10";
    m_pszChatComplete = "SN_TALK_QNO_CH_HWAN_2_1_12";
    return LoadReward(m_dwID, 1) && RegisterAtItem(s_pszHwan21Item) != 0;
}

// vf22 (0x901DA0, group Q104).
INT_PTR CQNO_CH_HWAN_2_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, s_pszHwan21Item, 50,
                                     "SN_TALK_QNO_CH_HWAN_2_1_05");
}

// vf103 (0x902230, group Q026): 15 minutes; the text of QNO_CH_HWAN_1_1 (_10), as the binary.
BOOL CQNO_CH_HWAN_2_1::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateJobInstance(this, pPlayer, 900000, "SN_TALK_QNO_CH_HWAN_1_1_10");
}

// sub_902360 (slot 104; folded with the slots 104 of CQNO_CH_HWAN_1_1 / 1_5 / 2_5 and
// CQNO_EU_HWAN_1_1 / 1_5, which forward to the same helper).
int CQNO_CH_HWAN_2_1::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// vf29 (0x9023F0, group Q105).
QUEST_DROP_RESET_TAKE_ITEM(CQNO_CH_HWAN_2_1, s_pszHwan21Item)

// vf01 (0x902480, group Q106).
QUEST_CHECK_RAISE_ASK_DATA(CQNO_CH_HWAN_2_1, s_pszHwan21Item)

// vf41 (0x9024D0; event 29): QuestScript::WakeLayerSoldier (C132 moved the body there; the
// shape of CQNO_EU_HWAN_2_1's vf41 0x9081E0).
INT_PTR CQNO_CH_HWAN_2_1::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pMob)
{
    static const char* const s_apszMob[2] = { "MOB_QT_CH_SOLDIER_02_1", "MOB_QT_CH_SOLDIER_02_2" };
    static const char* const s_apszLayer[2] =
    {
        "QNO_CH_HWAN_2_1_SOLDIER", "QNO_CH_HWAN_2_1_SOLDIER_DOCTOR"
    };
    return QuestScript::WakeLayerSoldier<QNO_CH_HWAN_2_1::OnTimer_Second>(this, pPlayer, pMob,
                                                                          s_apszMob, s_apszLayer);
}

// sub_908350 (slot 42, folded; QNO_EU_HWAN_2_1.cpp by address; C132 class fix).
INT_PTR CQNO_CH_HWAN_2_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::ResendInstanceTime(this, pPlayer);
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp by address; C132 class fix).
INT_PTR CQNO_CH_HWAN_2_1::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// vf32 (0x902640; event 14). In the quest's instance world (the WORD of the player's world
// against m_570): a set mission mask and the seconds left are each counted down by one and
// saved. The binary returns void (0 here).
INT_PTR CQNO_CH_HWAN_2_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    if (!pPlayer)
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != m_570.wValue)
        return 0;
    if (pData->m_byMissionMask)
    {
        --pData->m_byMissionMask;
        pPlayer->SaveQuestNow(m_dwID);
    }
    if (pData->m_byRemainTime)
    {
        --pData->m_byRemainTime;
        pPlayer->SaveQuestNow(m_dwID);
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CQNO_EU_HWAN_1_4_1 (C133): the template CQHwan141 (QHwan141.inl) with these texts.

// 0xC82760: the quest game server of the handlers (copied by the setup).
Quest::CGameServer* QNO_EU_HWAN_1_4_1::g_pQuestServer = NULL;

// 0xC82764: the quest ID of QNO_EU_HWAN_1_4_1 (C139 porter).
DWORD QNO_EU_HWAN_1_4_1::g_dwQuestID;

// QNO_EU_HWAN_1_4_1::OnPreUseItem::vf01 (0x8FC850; C139 porter, template Q096, from the asm).
QUEST_ON_PRE_USE_ITEM_SLOT(QNO_EU_HWAN_1_4_1, "ITEM_QNO_CH_HWAN_1_4_04", "SN_TALK_QNO_EU_HWAN_1_4_1_11",
                           "ITEM_QNO_CH_HWAN_1_4_01")

// QNO_EU_HWAN_1_4_1::OnSetupQuest::vf01 (0x8FC950; C139 porter).
QUEST_ON_SETUP_PRE_USE_ITEM(QNO_EU_HWAN_1_4_1, "QNO_EU_HWAN_1_4_1")

// QNO_EU_HWAN_1_4_1::OnAbortQuest::vf01 (0x8FCB30; C139 porter, template Q097).
QUEST_ON_ABORT_PRE_USE_ITEM3(QNO_EU_HWAN_1_4_1, "QNO_EU_HWAN_1_4_1", "ITEM_QNO_CH_HWAN_1_4_01", "ITEM_QNO_CH_HWAN_1_4_02",
                             "ITEM_QNO_CH_HWAN_1_4_04")

const sQHwan141Text CQNO_EU_HWAN_1_4_1::s_Text =
{
    "QNO_EU_HWAN_1_4",
    "NPC_EU_HUNTER",
    "NPC_EU_WITCH",
    "SN_CON_QNO_EU_HWAN_1_4_1",
    "SN_NPC_EU_HUNTER_QS",
    "SN_NPC_EU_WITCH_QS",
    {
        NULL,
        "SN_TALK_QNO_EU_HWAN_1_4_1_01",
        "SN_TALK_QNO_EU_HWAN_1_4_1_02",
        "SN_TALK_QNO_EU_HWAN_1_4_1_03",
        "SN_TALK_QNO_EU_HWAN_1_4_1_04",
        "SN_TALK_QNO_EU_HWAN_1_4_1_05",
        "SN_TALK_QNO_EU_HWAN_1_4_1_06",
        "SN_TALK_QNO_EU_HWAN_1_4_1_07",
        "SN_TALK_QNO_EU_HWAN_1_4_1_08",
        "SN_TALK_QNO_EU_HWAN_1_4_1_09",
        "SN_TALK_QNO_EU_HWAN_1_4_1_10",
        "SN_TALK_QNO_EU_HWAN_1_4_1_11",
        "SN_TALK_QNO_EU_HWAN_1_4_1_12",
        "SN_TALK_QNO_EU_HWAN_1_4_1_13",
        "SN_TALK_QNO_EU_HWAN_1_4_1_14"
    },
    "SN_TALK_QNO_EU_EASTEU_14_1_11",
    "ITEM_QNO_EU_HWAN_1_4_10",
    TRUE        // BUG(GS-3871): every item but _04 is taken as the fetch item
};

// ---------------------------------------------------------------------------------------------
// CQNO_EU_HWAN_1_5's slots (C133): CQNO_CH_HWAN_1_5 with the EU texts (diffed; slot 29 is the
// template Q012 above).

namespace
{
const char* const s_pszEuHwan15Item = "ITEM_QNO_EU_HWAN_1_5_01";
}  // namespace

// vf55 (0x8FEEC0). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions.
int CQNO_EU_HWAN_1_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_HWAN_1_4_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_EU_HWAN_1_5");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_HWAN_1_5::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_EU_HWAN_1_5::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_EU_HWAN_1_5::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_1_5";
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
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_1_5";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszEuHwan15Item;
    pBring->m_adw19[1] = 1;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_HWAN_1_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_HWAN_1_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_HWAN_1_5_05";
    m_pszTalkCannot = "SN_TALK_QNO_EU_HWAN_1_5_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_HWAN_1_5_06";
    m_pszChatComplete = "SN_TALK_QNO_EU_HWAN_1_5_07";
    m_pszTalkFail = "SN_TALK_QNO_EU_HWAN_1_5_08";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x8FF280, group Q028): one _01 given at the accept; the "cannot" text is the literal
// "_03" with the answer "_04" (m_pszTalkCannot); the pay removes ITEM_QNO_CH_HWAN_1_5_02 (the CH
// item, as the binary).
INT_PTR CQNO_EU_HWAN_1_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, s_pszEuHwan15Item, 1,
                                     "SN_TALK_QNO_EU_HWAN_1_5_04", "SN_TALK_QNO_EU_HWAN_1_5_03",
                                     "ITEM_QNO_CH_HWAN_1_5_02");
}

// sub_8F7E70 (slot 24, folded; QNO_EU_HWAN_1_1.cpp).
INT_PTR CQNO_EU_HWAN_1_5::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::HwanKillMissions(this, pPlayer, nEvent, nKind, pMob);
}

// vf103 (0x8FF6F0, group Q029): 12 minutes, no job test; the text of QNO_CH_HWAN_1_1 (_10), as
// the binary (the CH_1_5 copy has it too).
BOOL CQNO_EU_HWAN_1_5::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateJobInstance(this, pPlayer, 720000, "SN_TALK_QNO_CH_HWAN_1_1_10",
                                          FALSE);
}

// sub_902360 (slot 104, folded; this .obj).
int CQNO_EU_HWAN_1_5::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// sub_9055D0 (slot 32, folded; QNO_EU_HWAN_2_1.cpp by address): QuestScript::CountDownInWorld
// with the tick text (byte_AE07FC, the empty string).
INT_PTR CQNO_EU_HWAN_1_5::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::CountDownInWorld(this, pPlayer, "");
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp by address).
INT_PTR CQNO_EU_HWAN_1_5::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}
