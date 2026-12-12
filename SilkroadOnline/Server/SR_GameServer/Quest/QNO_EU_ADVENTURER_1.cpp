#include "SR_GameServer/Quest/QNO_EU_ADVENTURER_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ClearPlace

// QNO_EU_ADVENTURER_1.cpp: the quest objects of this .obj and CQNO_EU_ADVENTURER_1's slots
// (C137).

// sub_8B64D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_ADVENTURER_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_ADVENTURER_1, g_QNO_EU_ADVENTURER_1, "QNO_EU_ADVENTURER_1")

namespace
{
const char* const s_pszAdventurerItem = "ITEM_QNO_EU_ADVENTURER_1_01";
const char* const s_pszAdventurerMob = "MOB_QT_01_CRAB";
}  // namespace

// vf55 (0x8B6540). The stores in the binary's order; two gather missions (kind 1): five _02
// from MOB_QT_01_CRAB (bit 0) and five _01 from MOB_AM_ARCHER_CLON (bit 1, m_bTakeAll 0); the
// counted accept text (m_by1D 1, m_pszTalkStarted); the reward (slot 95 with 1).
int CQNO_EU_ADVENTURER_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 3;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 26;
    m_pCondition->m_nMinLevel = 16;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_by1D = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_ADVENTURER";
    m_vecNPC2.push_back(std::string("NPC_EU_ADVENTURER"));
    m_dw484 = 2;
    sQuestMission1* pCrab = new sQuestMission1;
    pCrab->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pCrab->m_afDropRatio[0] = 50.0f;
    pCrab->m_dw04 = m_dwID;
    pCrab->m_by08 = 0;
    pCrab->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pCrab->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_ADVENTURER";
    pCrab->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_ADVENTURER_1";
    pCrab->m_nMonsterCount = 1;
    pCrab->m_adwMonster[0] = (DWORD_PTR)s_pszAdventurerMob;
    pCrab->m_nItemNeed = 5;
    pCrab->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_EU_ADVENTURER_1_02";
    m_vecMission.push_back(pCrab);
    sQuestMission1* pArcher = new sQuestMission1;
    pArcher->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pArcher->m_afDropRatio[0] = 50.0f;
    pArcher->m_dw04 = m_dwID;
    pArcher->m_by08 = 1;
    pArcher->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pArcher->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_ADVENTURER";
    pArcher->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_ADVENTURER_1";
    pArcher->m_nMonsterCount = 1;
    pArcher->m_adwMonster[0] = (DWORD_PTR)"MOB_AM_ARCHER_CLON";
    pArcher->m_nItemNeed = 5;
    pArcher->m_dwItemCodeName = (DWORD_PTR)s_pszAdventurerItem;
    pArcher->m_bTakeAll = 0;
    m_vecMission.push_back(pArcher);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_ADVENTURER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_ADVENTURER_1_01";
    m_pszTalkStarted = "SN_TALK_QNO_EU_ADVENTURER_1_02";
    m_pszTalkAccept = "SN_TALK_QNO_EU_ADVENTURER_1_03";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_ADVENTURER_1_04";
    m_pszTalkCannot = "SN_TALK_QNO_EU_ADVENTURER_1_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_ADVENTURER_1_06";
    m_pszChatComplete = "SN_TALK_QNO_EU_ADVENTURER_1_07";
    return LoadReward(m_dwID, 1) != 0;
}

// vf01 (0x8B6840; player, item). Only ITEM_QNO_EU_ADVENTURER_1_01 (CompareText) with quest data:
// status 8 "_09" (1, 0); status 7 / 1: the player's place (slot 86) within 420 of the beach
// (region 26714, 986 / 20 / 340): MOB_QT_01_CRAB spawned in the quest's world (m_570) at the
// player's place with a random angle (rand() / 32767 * 2 pi, as a WORD) and distance (20 ..
// 100), 1 (the monster's result is not read; a missing reference object asserts, 0); farther
// "_08" (1, 0). Else 0.
int CQNO_EU_ADVENTURER_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszAdventurerItem, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID))
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 8)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_ADVENTURER_1_09", 1, 0);
        return 0;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    placeTarget.x = 986.0f;
    placeTarget.y = 20.0f;
    placeTarget.z = 340.0f;
    placeTarget.wRegionID = 26714;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 420))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_ADVENTURER_1_08", 1, 0);
        return 0;
    }
    const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszAdventurerMob));
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszAdventurerMob), 0);
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    fUnit = (float)((double)rand() / 32767.0);
    float fRadius = (float)(fUnit * 80.0 + 20.0);
    DWORD dwAngle = (WORD)(int)fAngle;
    g_pEventGameServer->SpawnMonster((const DWORD*)&m_570, 1,
                                     (DWORD)((const RefObjCommon*)pRefMob)->ID, dwAI,
                                     placePlayer, dwAngle, fRadius, NULL, 0);
    return 1;
}
