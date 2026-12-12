#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_CH_BIGMAN_1.h: the quest QNO_CH_BIGMAN_1, a CBasicQuest with a vftable of its own.
//
// C130: the gambling quest of NPC_CH_BIGMAN (QNO_CH_LOTTERY_2 running, level 25): the player
// bets the lottery items (ITEM_QNO_CH_EUROPE_3_04 .. _06, ITEM_QNO_CH_POTION_5_04 .. _06; each
// has a value 10 .. 60) until their sum hits a random target (150 .. 200 in steps of 10); a hit
// with ITEM_QNO_WC_FERRY4_1_01 mutates it into ITEM_QNO_CH_BIGMAN_1_01 (or buys it for 50000
// gold) and completes QNO_CH_LOTTERY_2's step. The bet state lives in the quest object (+0x574
// ..), not per player. The constructor is CBasicQuest's (template Q001): the members of its own
// are not initialised (the global object is zero).
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_BIGMAN_1)
    // 22 (vf22 0x893C20): the talk of NPC_CH_BIGMAN (the bet pages 10 / 20, the result pages
    // 1 / 2 / 3 / 11).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 103 (vf103 0x8937A0): the bet answers built from the lottery items the player holds
    // (bContinue 0: a new round, the sum 0 and a new target; 1: the answer "_15" appended).
    virtual int BuildBetAnswers(IGObj* pPlayer, BYTE bContinue);              // 103
    // 104 (vf104 0x8939A0; ecx not read): one lottery item of the value taken. TRUE when
    // DelItem_EXT gave 1 (another value asserts and gives TRUE).
    virtual BOOL TakeBetItem(IGObj* pPlayer, int nValue);                    // 104
    // 105 (vf105 0x893B20; ecx not read): every stack of the six lottery items taken; FALSE
    // when a deletion fails.
    virtual BOOL TakeAllBetItems(IGObj* pPlayer);                            // 105

    int                 m_nBetAnswerCount;  // +574 the answers in m_apszBetAnswer
    int                 m_anBetValue[6];    // +578 the value of each answer
    int                 m_nBetSum;          // +590 the values bet this round
    int                 m_nBetTarget;       // +594 10 * (15 .. 20)
    const char*         m_apszBetAnswer[7]; // +598 the answer texts (six items and "_15")
BASIC_QUEST_CLASS_END()

C_ASSERT(FIELD_OFFSET(CQNO_CH_BIGMAN_1, m_nBetAnswerCount) == 0x574);
C_ASSERT(FIELD_OFFSET(CQNO_CH_BIGMAN_1, m_nBetSum) == 0x590);
C_ASSERT(FIELD_OFFSET(CQNO_CH_BIGMAN_1, m_apszBetAnswer) == 0x598);

// The global object (0xD31A20; dynamic initializer sub_8933F0, template Q001).
extern CQNO_CH_BIGMAN_1 g_QNO_CH_BIGMAN_1;
