#include "SR_GameServer/Quest/QNO_EU_HWAN_2_5.h"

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
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::HwanItemTalk, CreateJobInstance
#include "SR_GameServer/Quest/QHwan2x.inl"
#include "SR_GameServer/Quest/QHwan16.inl"

// QNO_EU_HWAN_2_5.cpp: the quest objects of this .obj.

// sub_90A8B0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_2_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_2_5, g_QNO_EU_HWAN_2_5, "QNO_EU_HWAN_2_5")

// sub_9090D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_HWAN_2_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_2_4, g_QNO_EU_HWAN_2_4, "QNO_EU_HWAN_2_4")

// sub_90B4C0 (the dynamic initializer; template Q001; C141): CBasicQuest::ctor with
// "QNO_EU_HWAN_2_6", then the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_HWAN_2_6, g_QNO_EU_HWAN_2_6, "QNO_EU_HWAN_2_6")

// The texts of CQNO_EU_HWAN_2_6 and the template's members for it (C141: vf55 0x90B530; vf22
// sub_90B7C0; vf103 sub_905AB0, folded with CQNO_CH_HWAN_2_6, QNO_EU_HWAN_2_1.cpp).
QHWAN16_TEXT_EX(CQNO_EU_HWAN_2_6, "QNO_EU_HWAN_2_6", "QNO_EU_HWAN_2_5", "NPC_EU_WITCH",
                "NPC_EU_GENERAL", FALSE, 100, "ITEM_QNO_CH_HWAN_2_5_02", FALSE, TRUE, 2)

template class CQHwan16<CQNO_EU_HWAN_2_6>;

// 0xC676EC: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_EU_HWAN_2_5::g_InstanceWorld = { 1, 1 };

// QNO_EU_HWAN_2_5::OnInstanceInvitaionAnswered::vf01 (0x909770; template Q003).
QUEST_ON_INSTANCE_INVITATION_ANSWERED(QNO_EU_HWAN_2_5)

// 0xC82778: the quest ID of QNO_EU_HWAN_2_5 (0 until a handler of the quest looks it up).
DWORD QNO_EU_HWAN_2_5::g_dwQuestID;

// C140 porter: the ghost handler set (diffed with QNO_CH_HWAN_2_5: the names, the place of the
// ghost and the first item; the ghost is the CH MOB_QT_CH_CHARGHOST_02, the second item the CH
// ITEM_QNO_CH_HWAN_2_5_02).
// QNO_EU_HWAN_2_5::OnSetupQuest::vf01 (0x90A590).
QUEST_ON_SETUP_INSTANCE_TIME(QNO_EU_HWAN_2_5)

// QNO_EU_HWAN_2_5::OnEnterWorld::vf01 (0x90A120).
QUEST_ON_ENTER_WORLD_HWAN(QNO_EU_HWAN_2_5)

// QNO_EU_HWAN_2_5::OnDeadForGhost::vf01 (0x9097D0; template Q027).
QUEST_ON_DEAD_FOR_GHOST(QNO_EU_HWAN_2_5, "MOB_QT_CH_CHARGHOST_02", "SN_TALK_QNO_EU_HWAN_2_5_09",
                        "ITEM_QNO_EU_HWAN_2_5_01", "ITEM_QNO_CH_HWAN_2_5_02")

// QNO_EU_HWAN_2_5::OnUpdate::vf01 (0x909A00).
QUEST_ON_UPDATE_HWAN_GHOST(QNO_EU_HWAN_2_5, "MOB_QT_CH_CHARGHOST_02", 27728, 1752.0f, 693.0f,
                           1673.0f, 0, 0, "SN_TALK_QNO_EU_HWAN_2_5_10")

// QNO_EU_HWAN_2_5::OnLeaveWorld::vf01 (0x90A070; template Q008).
QUEST_ON_LEAVE_WORLD(QNO_EU_HWAN_2_5)

// CQNO_EU_HWAN_2_5::vf29 (0x90B260; template Q012): slot 29 (OnEvent08).
QUEST_DROP_TAKE_ITEMS(CQNO_EU_HWAN_2_5, "ITEM_QNO_EU_HWAN_2_5_01", "ITEM_QNO_CH_HWAN_2_5_02")

// ---------------------------------------------------------------------------------------------
// CQNO_EU_HWAN_2_5's slots (C134): CQNO_EU_HWAN_1_5's shape (diffed with CQNO_CH_HWAN_2_5: the EU texts, NPC,
// world and item).

// vf55 (0x90A920). The stores in the binary's order; without the instance world (or one that is
// not of type 1) 0 before the handler and the missions.
int CQNO_EU_HWAN_2_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_HWAN_2_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_EU_HWAN_2_5");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_HWAN_2_5::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_EU_HWAN_2_5::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_EU_HWAN_2_5::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_2_5";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_CH_CHARGHOST_02";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_HWAN_2_5";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pBring->m_adw45[0] = (DWORD_PTR)"ITEM_QNO_EU_HWAN_2_5_01";
    pBring->m_adw19[1] = 1;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_HWAN_2_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_HWAN_2_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_HWAN_2_5_05";
    m_pszTalkCannot = "SN_TALK_QNO_EU_HWAN_2_5_03";
    m_pszTalkReward = "SN_TALK_QNO_EU_HWAN_2_5_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_HWAN_2_5_08";
    m_pszTalkFail = "SN_TALK_QNO_EU_HWAN_2_5_06";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x90ACD0, group Q028): one _01 given at the accept; the "cannot" text is the literal
// "_03" with the answer "_04"; the pay removes ITEM_QNO_CH_HWAN_2_5_02 (the CH item, as the binary).
INT_PTR CQNO_EU_HWAN_2_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    return QuestScript::HwanItemTalk(this, pNPC, nKind, pPlayer, "ITEM_QNO_EU_HWAN_2_5_01", 1,
                                     "SN_TALK_QNO_EU_HWAN_2_5_04", "SN_TALK_QNO_EU_HWAN_2_5_03",
                                     "ITEM_QNO_CH_HWAN_2_5_02");
}

// sub_8F7E70 (slot 24, folded).
INT_PTR CQNO_EU_HWAN_2_5::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::HwanKillMissions(this, pPlayer, nEvent, nKind, pMob);
}

// vf103 (0x90B140, group Q029): 12 minutes, no job test; the CH_HWAN_1_1 text (as the binary).
BOOL CQNO_EU_HWAN_2_5::CreateInstance(IGObj* pPlayer)
{
    return QuestScript::CreateJobInstance(this, pPlayer, 720000, "SN_TALK_QNO_CH_HWAN_1_1_10",
                                          FALSE);
}

// sub_902360 (slot 104, folded).
int CQNO_EU_HWAN_2_5::EnterInstance(IGObj* pPlayer)
{
    return QuestScript::RaiseInstance(this, pPlayer);
}

// sub_90B300 (this .obj) (slot 32, folded).
INT_PTR CQNO_EU_HWAN_2_5::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return QuestScript::CountDownInWorld(this, pPlayer);
}

// sub_8E3FB0 (slot 43, folded).
INT_PTR CQNO_EU_HWAN_2_5::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}

// vf55 0x909140, vf01 0x909460, vf38 0x909600 (C136), slot 37 sub_8C8770: CQHwan24<CQNO_EU_HWAN_2_4> (QHwan2x.inl).
QHWAN2X_TEXT(CQNO_EU_HWAN_2_4, "QNO_EU_HWAN_2_4", "QNO_EU_HWAN_2_3", "NPC_EU_WITCH")
template class CQHwan24<CQNO_EU_HWAN_2_4>;
