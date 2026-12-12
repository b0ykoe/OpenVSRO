#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

#include "SR_GameServer/Quest/QuestBase.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

class CGObjChar;

class IGObj;

struct sQuestReward;

// QNO_WC_SOLDIER_SO_1.h: the quest QNO_WC_SOLDIER_SO_1 (vftable 0xB2FAFC, 28 slots, 0x1E0 bytes),
// a CQuestBase with a C++ body of its own (not a CBasicQuest): the soldier NPC_WC_SOLDIER_SO
// sends the player to NPC_CH_ISLAM and NPC_KT_HORSE; the items ITEM_QNO_WC_SOLDIER_SO_1_01 .. 03
// are handed on and turned into each other at every NPC. The quest data (IGObj::GetQuestData)
// holds the step: 1 Islam, 2 horse, 3 back to the soldier.
//
// Slots 0, 1, 5 .. 16, 18 and 19 are the CQuestBase ones.

// sQuestMenuContext: QuestScriptUtil.h.

// The NPCs of the quest (the order of m_apNPC, m_aadwHandler and slot 17's tables).
enum
{
    SOLDIER_SO_1_NPC_SOLDIER = 0,   // NPC_WC_SOLDIER_SO
    SOLDIER_SO_1_NPC_ISLAM,         // NPC_CH_ISLAM
    SOLDIER_SO_1_NPC_HORSE,         // NPC_KT_HORSE
    SOLDIER_SO_1_NPC_COUNT
};

class CQNO_WC_SOLDIER_SO_1 : public CQuestBase
{
public:
    // sub_89A1A0 (the dynamic initializer of 0xD35CE0, chunk 99): CQuestBase with the code name,
    // the vftable, both vectors empty, then the reward block (operator new 0x3DC; NULL when new
    // fails). The NPCs and the handlers are not set.
    explicit CQNO_WC_SOLDIER_SO_1(const char* pszCodeName);

    // 2 (vf02 0x89AA00): the event raise. 1: the talk of the NPC (slot 25 / 26 / 27 by NPC);
    // 5: the quest is given; 8: the quest is dropped; 10: slot 21; 11: the talk menu item of the
    // quest shown or not; 60: the reward item chosen.
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x89A820): the NPC IDs of the step sent again, then the contents (slot 20).
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x89A590, chunk 120): both vectors emptied, the reward block freed.
    virtual int Slot04();
    // 17 (vf17 0x89A270): the quest ID of the code name, the NPCs, their handlers and talk menus,
    // then the reward (LoadReward). TRUE when the reward was found; 0 without a quest ID.
    virtual int Slot17();

    // 20 (vf20 0x89A980): the contents string of the step (SN_CON_QNO_WC_SOLDIER_SO_1_0<step>).
    virtual int UpdateContents(IGObj* pObj, DWORD dwArg);                   // 20
    // 21 (vf21 0x89BBB0): the spot of the next NPC registered for the player (or every spot of
    // the quest dropped).
    virtual INT_PTR UpdateSpots(IGObj* pObj, IGObj* pNPC);                      // 21
    // 22 / 23 (vf22 0x89A620 / vf23 0x89A720): the NPC ID of every code name of m_vecNPCName /
    // m_vecNPCName2 sent to the player (IGObj::UpdateQuestNpcID).
    virtual void SendNpcIDs(IGObj* pObj);                                   // 22
    virtual void SendNpcIDs2(IGObj* pObj);                                  // 23
    // 24 (vf24 0x89A3F0; the same code as CBasicQuest's 0x926B20, CQuestBase::RegisterAtRefObj):
    // the quest is registered at the reference object of the NPC code name.
    virtual int RegisterAtNPC(const char* pszCodeName);                     // 24
    // 25 / 26 / 27 (vf25 0x89B0D0 / vf26 0x89B530 / vf27 0x89B870): the talk of the soldier, of
    // Islam and of the horse (the NPC, the event, the menu kind: 0 opened, 2 answered; the
    // player).
    virtual INT_PTR OnTalkSoldier(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 25
    virtual INT_PTR OnTalkIslam(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);    // 26
    virtual INT_PTR OnTalkHorse(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);    // 27

    // sub_89BE90 (NPC in ecx, quest in edi, player in esi): the reward given (exp / SP exp,
    // gold up to 10000000, written back), the quest closed (status 4), saved and logged (201).
    // Returns 1.
    int GiveReward(IGObj* pNPC, IGObj* pPlayer);
    // sub_89BF80 (quest in edi, quest ID pushed): the reward block filled from the
    // _RefQuestReward row of the quest. 1; 0 without a row.
    int LoadReward(DWORD dwQuestID);

private:
    void SendNpcIDsOf(IGObj* pObj, const std::vector<std::string>& vecName);

public:
    sQuestReward*               m_pReward;          // +030
    CGObjChar*                  m_apNPC[SOLDIER_SO_1_NPC_COUNT];    // +034
    // +040 per NPC: the handlers of the events 1, 10 and 11 (IGObj::RegisterEventHandler), then
    // free DWORDs (slot 17 zeroes all 0x180 bytes).
    DWORD_PTR                       m_aadwHandler[SOLDIER_SO_1_NPC_COUNT][32];
    std::vector<std::string>    m_vecNPCName;       // +1C0 the NPCs of slot 22
    std::vector<std::string>    m_vecNPCName2;      // +1D0 the NPCs of slot 23
};

C_ASSERT(FIELD_OFFSET(CQNO_WC_SOLDIER_SO_1, m_pReward) == 0x30);
C_ASSERT(FIELD_OFFSET(CQNO_WC_SOLDIER_SO_1, m_aadwHandler) == 0x40);
C_ASSERT(FIELD_OFFSET(CQNO_WC_SOLDIER_SO_1, m_vecNPCName) == 0x1C0);
C_ASSERT(FIELD_OFFSET(CQNO_WC_SOLDIER_SO_1, m_vecNPCName2) == 0x1D0);
C_ASSERT(sizeof(CQNO_WC_SOLDIER_SO_1) == 0x1E0);

// 0xD35CE0 (dynamic initializer sub_89A1A0, chunk 99).
extern CQNO_WC_SOLDIER_SO_1 g_QNO_WC_SOLDIER_SO_1;
