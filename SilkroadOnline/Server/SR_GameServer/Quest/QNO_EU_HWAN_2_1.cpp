#include "SR_GameServer/Quest/QNO_EU_HWAN_2_1.h"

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
#include "SR_GameServer/Quest/QHwan2x.inl"
#include "SR_GameServer/Quest/QHwan16.inl"

// QNO_EU_HWAN_2_1.cpp: the quest objects of this .obj.

// sub_9057B0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_2_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_2_6, g_QNO_CH_HWAN_2_6, "QNO_CH_HWAN_2_6")

// The texts of CQNO_CH_HWAN_2_6 and the template's members for it (C140 porter: vf55 0x905820,
// vf103 sub_905AB0 (folded with CQNO_EU_HWAN_2_6), vf22 sub_8F8610 (QNO_EU_HWAN_1_1.cpp)).
QHWAN16_TEXT_EX(CQNO_CH_HWAN_2_6, "QNO_CH_HWAN_2_6", "QNO_CH_HWAN_2_5", "NPC_CH_SHAMAN",
                "NPC_CH_GENARAL", FALSE, 100, "ITEM_QNO_CH_HWAN_2_5_02", FALSE, TRUE, 2)

template class CQHwan16<CQNO_CH_HWAN_2_6>;

// sub_904B80 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_2_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_2_5, g_QNO_CH_HWAN_2_5, "QNO_CH_HWAN_2_5")

// sub_9076E0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_2_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_2_1, g_QNO_EU_HWAN_2_1, "QNO_EU_HWAN_2_1")

// sub_9033A0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_2_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_2_4, g_QNO_CH_HWAN_2_4, "QNO_CH_HWAN_2_4")

// 0xC676E4: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_CH_HWAN_2_5::g_InstanceWorld = { 1, 1 };

// QNO_CH_HWAN_2_5::OnInstanceInvitaionAnswered::vf01 (0x903A40; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_CH_HWAN_2_5)

// 0xC676E8: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_EU_HWAN_2_1::g_InstanceWorld = { 1, 1 };

// QNO_EU_HWAN_2_1::OnInstanceInvitaionAnswered::vf01 (0x905FC0; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_EU_HWAN_2_1)

// 0xC82770: the quest ID of QNO_CH_HWAN_2_5 (0 until a handler of the quest looks it up).
DWORD QNO_CH_HWAN_2_5::g_dwQuestID;

// QNO_CH_HWAN_2_5::OnSetupQuest::vf01 (0x904860; C139 porter).
QUEST_ON_SETUP_INSTANCE_TIME(QNO_CH_HWAN_2_5)

// QNO_CH_HWAN_2_5::OnEnterWorld::vf01 (0x9043F0; C139 porter).
QUEST_ON_ENTER_WORLD_HWAN(QNO_CH_HWAN_2_5)

// QNO_CH_HWAN_2_5::OnDeadForGhost::vf01 (0x903AA0; C139 porter, template Q027).
QUEST_ON_DEAD_FOR_GHOST(QNO_CH_HWAN_2_5, "MOB_QT_CH_CHARGHOST_02", "SN_TALK_QNO_CH_HWAN_2_5_09", "ITEM_QNO_CH_HWAN_2_5_01",
                        "ITEM_QNO_CH_HWAN_2_5_02")

// QNO_CH_HWAN_2_5::OnUpdate::vf01 (0x903CD0; C139 porter, from the asm).
QUEST_ON_UPDATE_HWAN_GHOST(QNO_CH_HWAN_2_5, "MOB_QT_CH_CHARGHOST_02", 25253, 177.0f, 233.0f, 684.0f, 0, 0,
                           "SN_TALK_QNO_CH_HWAN_2_5_10")

// QNO_CH_HWAN_2_5::OnLeaveWorld::vf01 (0x904340; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_CH_HWAN_2_5)

// 0xC82774: the quest ID of QNO_EU_HWAN_2_1 (0 until a handler of the quest looks it up).
DWORD QNO_EU_HWAN_2_1::g_dwQuestID;

// QNO_EU_HWAN_2_1::OnDeadForSoldier_2_1::vf01 (0x906020; C139 porter, template Q025).
QUEST_ON_DEAD_FOR_SOLDIER(QNO_EU_HWAN_2_1, OnDeadForSoldier_2_1, "MOB_QT_EU_SOLDIER_02_1")

// QNO_EU_HWAN_2_1::OnSetupQuest::vf01 (0x9073C0; C140 porter).
QUEST_ON_SETUP_INSTANCE_TIME_WORLD(QNO_EU_HWAN_2_1)

// QNO_EU_HWAN_2_1::OnEnterWorld::vf01 (0x906F10; C140 porter).
QUEST_ON_ENTER_WORLD_SOLDIER(QNO_EU_HWAN_2_1, "DOCTOR")

// QNO_EU_HWAN_2_1::OnUpdate::vf01 (0x9062D0; C140 porter; GS-3995).
QUEST_ON_UPDATE_HWAN_SOLDIER(QNO_EU_HWAN_2_1,
    "MOB_QT_EU_SOLDIER_02_1", 22454, 1102.0f, 91.0f, 704.0f, QNO_EU_HWAN_2_1::OnDeadForSoldier_2_1,
    "MOB_QT_EU_SOLDIER_02_2", 22454, 1149.0f, 91.0f, 653.0f, QNO_EU_HWAN_2_1::OnDeadForSoldier_2_2,
    TRUE, 600000, "SN_TALK_QNO_EU_HWAN_2_1_14", "SN_TALK_QNO_EU_HWAN_2_1_12", "SN_TALK_QNO_EU_HWAN_2_1_11", FALSE, FALSE)

// QNO_EU_HWAN_2_1::OnDeadForSoldier_2_2::vf01 (0x906190; C139 porter, template Q102).
QUEST_ON_DEAD_FOR_SOLDIER_RESPAWN(QNO_EU_HWAN_2_1, OnDeadForSoldier_2_2, "MOB_QT_EU_SOLDIER_02_2")

// QNO_EU_HWAN_2_1::OnTimer_Second::vf01 (0x906230; C139 porter, template Q103).
QUEST_ON_TIMER_WAKE_SOLDIER(QNO_EU_HWAN_2_1, "MOB_QT_EU_SOLDIER_02_1", "MOB_QT_EU_SOLDIER_02_2")

// QNO_EU_HWAN_2_1::OnLeaveWorld::vf01 (0x906E60; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_EU_HWAN_2_1)

// CQNO_CH_HWAN_2_5::vf29 (0x905530; template Q012): slot 29 (OnEvent08).
QUEST_DROP_TAKE_ITEMS(CQNO_CH_HWAN_2_5, "ITEM_QNO_CH_HWAN_2_5_01", "ITEM_QNO_CH_HWAN_2_5_02")

// ---------------------------------------------------------------------------------------------
// CQNO_EU_HWAN_2_1's slots (C132): CQNO_CH_HWAN_2_1's bodies (QNO_CH_HWAN_2_1.cpp) with the
// Europe texts.

namespace
{
const char* const s_pszEuHwan21Item = "ITEM_QNO_EU_WHAN_2_1_01";
}  // namespace

// vf55 (0x907750). The stores in the binary's order; without the instance world 0 before the
// handler and the missions. m_dw484 is 1 here (2 in the CH quest); the catch mission keeps the
// CH NPC and contents (the binary's).
int CQNO_EU_HWAN_2_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_HWAN_1_6"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_EU_HWAN_2_1");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_HWAN_2_1::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_EU_HWAN_2_1::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_EU_HWAN_2_1::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_2_1";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_EU_SOLDIER_02_1";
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
    pCatch->m_adw45[0] = (DWORD_PTR)s_pszEuHwan21Item;
    pCatch->m_dw71 = 0;
    pCatch->m_by79 = 1;
    pCatch->m_dw7A = (DWORD_PTR)s_pszEuHwan21Item;
    m_vecMission.push_back(pCatch);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_HWAN_2_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_HWAN_2_1_03";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_HWAN_2_1_02";
    m_pszTalkCannot = "SN_TALK_QNO_EU_HWAN_2_1_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_HWAN_2_1_06";
    m_pszTalkReward = "SN_TALK_QNO_EU_HWAN_2_1_10";
    m_pszChatComplete = "SN_TALK_QNO_EU_HWAN_2_1_12";
    return LoadReward(m_dwID, 1) && RegisterAtItem(s_pszEuHwan21Item) != 0;
}

// vf22 (0x907B40, group Q104).
INT_PTR CQNO_EU_HWAN_2_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, s_pszEuHwan21Item, 50,
                                     "SN_TALK_QNO_EU_HWAN_2_1_05");
}

// vf103 (0x907FD0, group Q026): 15 minutes; the text of QNO_CH_HWAN_1_1 (_10), as the binary.
BOOL CQNO_EU_HWAN_2_1::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateJobInstance(this, pPlayer, 900000, "SN_TALK_QNO_CH_HWAN_1_1_10");
}

// sub_902360 (slot 104, folded; QNO_CH_HWAN_2_1.cpp).
int CQNO_EU_HWAN_2_1::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// vf29 (0x908100, group Q105).
QUEST_DROP_RESET_TAKE_ITEM(CQNO_EU_HWAN_2_1, s_pszEuHwan21Item)

// vf01 (0x908190, group Q106).
QUEST_CHECK_RAISE_ASK_DATA(CQNO_EU_HWAN_2_1, s_pszEuHwan21Item)

// vf41 (0x9081E0; event 29).
INT_PTR CQNO_EU_HWAN_2_1::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pMob)
{
    static const char* const s_apszMob[2] = { "MOB_QT_EU_SOLDIER_02_1", "MOB_QT_EU_SOLDIER_02_2" };
    static const char* const s_apszLayer[2] =
    {
        "QNO_EU_HWAN_2_1_SOLDIER", "QNO_EU_HWAN_2_1_SOLDIER_DOCTOR"
    };
    return QuestScript::WakeLayerSoldier<QNO_EU_HWAN_2_1::OnTimer_Second>(this, pPlayer, pMob,
                                                                          s_apszMob, s_apszLayer);
}

// sub_90B300 (slot 32, folded; QNO_EU_HWAN_2_5.cpp by address).
INT_PTR CQNO_EU_HWAN_2_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::CountDownInWorld(this, pPlayer);
}

// sub_908350 (slot 42; folded with the slots 42 of CQNO_CH_HWAN_1_1 / 2_1 and CQNO_EU_HWAN_1_1,
// which forward to the same helper).
INT_PTR CQNO_EU_HWAN_2_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::ResendInstanceTime(this, pPlayer);
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp by address).
INT_PTR CQNO_EU_HWAN_2_1::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// ---------------------------------------------------------------------------------------------
// CQNO_CH_HWAN_2_5's slots (C134): CQNO_EU_HWAN_1_5's shape (diffed: the CH texts, QNO_CH_HWAN_2_4, level 100, MOB_QT_CH_CHARGHOST_02
// without the kill mission's +109 / +10D).

// vf55 (0x904BF0). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions.
int CQNO_CH_HWAN_2_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_HWAN_2_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_SHAMAN";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_CH_HWAN_2_5");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_CH_HWAN_2_5::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_CH_HWAN_2_5::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_CH_HWAN_2_5::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CH_SHAMAN"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_2_5";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_CH_CHARGHOST_02";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_2_5";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_CH_SHAMAN";
    pBring->m_adw45[0] = (DWORD_PTR)"ITEM_QNO_CH_HWAN_2_5_01";
    pBring->m_adw19[1] = 1;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_HWAN_2_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_HWAN_2_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_HWAN_2_5_05";
    m_pszTalkCannot = "SN_TALK_QNO_CH_HWAN_2_5_03";
    m_pszTalkReward = "SN_TALK_QNO_CH_HWAN_2_5_07";
    m_pszChatComplete = "SN_TALK_QNO_CH_HWAN_2_5_08";
    m_pszTalkFail = "SN_TALK_QNO_CH_HWAN_2_5_06";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x904FA0, group Q028): one _01 given at the accept; the "cannot" text is the literal
// "_03" with the answer "_04"; the pay removes ITEM_QNO_CH_HWAN_2_5_02.
INT_PTR CQNO_CH_HWAN_2_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, "ITEM_QNO_CH_HWAN_2_5_01", 1,
                                     "SN_TALK_QNO_CH_HWAN_2_5_04", "SN_TALK_QNO_CH_HWAN_2_5_03",
                                     "ITEM_QNO_CH_HWAN_2_5_02");
}

// sub_8F7E70 (slot 24, folded).
INT_PTR CQNO_CH_HWAN_2_5::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::HwanKillMissions(this, pPlayer, nEvent, nKind, pMob);
}

// vf103 (0x905410, group Q029): 12 minutes, no job test; the CH_HWAN_1_1 text (as the binary).
BOOL CQNO_CH_HWAN_2_5::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateJobInstance(this, pPlayer, 720000, "SN_TALK_QNO_CH_HWAN_1_1_10",
                                          FALSE);
}

// sub_902360 (slot 104, folded).
int CQNO_CH_HWAN_2_5::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// sub_9055D0 (with the tick text byte_AE07FC, the empty string) (slot 32, folded).
INT_PTR CQNO_CH_HWAN_2_5::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::CountDownInWorld(this, pPlayer, "");
}

// sub_8E3FB0 (slot 43, folded).
INT_PTR CQNO_CH_HWAN_2_5::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// vf55 0x903410, vf01 0x903730, vf38 0x9038D0 (C136), slot 37 sub_8C8770: CQHwan24<CQNO_CH_HWAN_2_4> (QHwan2x.inl).
QHWAN2X_TEXT(CQNO_CH_HWAN_2_4, "QNO_CH_HWAN_2_4", "QNO_CH_HWAN_2_3", "NPC_CH_SHAMAN")
template class CQHwan24<CQNO_CH_HWAN_2_4>;
