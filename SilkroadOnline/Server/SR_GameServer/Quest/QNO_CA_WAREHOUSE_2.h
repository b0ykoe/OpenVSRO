#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_CA_WAREHOUSE_2.h: the quest QNO_CA_WAREHOUSE_2 (C133 porter, C131 rest): after
// QNO_CA_WAREHOUSE_1 (level 19, party level 29) at NPC_CA_WAREHOUSE; the accept gives
// ITEM_QNO_CA_WAREHOUSE_2_01, then two dialog missions (kind 6) in order: NPC_CA_POTION takes
// _01 and gives _02 (data m_w0C 1), NPC_CA_HORSE takes _02 and pays the quest at once. The
// mission NPC the client gets (m_vecMissionNPC) follows the step (RefreshMissionNPC). Own slot
// 103 (beyond CBasicQuest's 0 .. 102).
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_WAREHOUSE_2)
    // 22 (vf22 0x8C9300): the talk of NPC_CA_WAREHOUSE.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 31 (vf31 0x8C9710, event 11): the quest's talk menu item at the NPC enabled or not.
    virtual int OnEvent11(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 31
    // 58 (vf58 0x8C9DC0): CBasicQuest::ResumeQuest, then RefreshMissionNPC.
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 70 (vf70 0x8C9B20): the spot of the NPC of the current step.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70
    // 85 (vf85 0x8C8E60): the dialog missions at NPC_CA_POTION / NPC_CA_HORSE.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85
    // 103 (vf103 0x8C96E0; retn 4, this is not read): _01 and _02 removed. 1.
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103

    // sub_8C9C60 (usercall: player in edi, quest in esi): running (not 4 / 5) with quest data,
    // m_vecMissionNPC holds only the NPC of the step (POTION, HORSE once m_w0C is set) while
    // slot 75 sends it, then it is emptied; the contents string of the step is sent.
    int RefreshMissionNPC(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD49BF0; dynamic initializer sub_8C8A30, template Q001).
extern CQNO_CA_WAREHOUSE_2 g_QNO_CA_WAREHOUSE_2;
