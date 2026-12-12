#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

#include "SR_GameServer/Quest/QuestBase.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"
#include "SR_GameServer/Quest/QSP_ALL_POTION_1.h"   // QSP_POTION_NPC_*, g_apszQSPPotionNPC

class CGObjChar;

class IGObj;

struct sQuestReward;

// QSP_ALL_POTION_3.h: the quest QSP_ALL_POTION_3 (vftable 0xB2DB2C, 22 slots, 0x394 bytes), a
// CQuestBase with a C++ body of its own: a quest of the composite (premium) items. The potion
// merchants take 100 .. 500 ITEM_QSP_ALL_POTION_3_01 (dropped by monsters, at most 500 held)
// for the skill points of the reward group 4 whose count matches. Slot 4 (vf04 0x88EC90) comes
// with chunk 120.
//
// Slots 0, 1, 5 .. 16, 18 and 19 are the CQuestBase ones. The binary's RaiseEvent returns a
// char (the low byte of the last call's eax); the rewrite returns the full value.

// The common answers of the talks (m_apszCommon).
enum
{
    QSP_POTION3_TEXT_OK = 0,        // SN_TALK_COMMON_OK
    QSP_POTION3_TEXT_ACCEPT,        // SN_TALK_COMMON_ACCEPT (with DENY: the two answers)
    QSP_POTION3_TEXT_DENY,          // SN_TALK_COMMON_DENY
    QSP_POTION3_TEXT_PREVIOUS,      // SN_TALK_COMMON_PREVIOUS
    QSP_POTION3_TEXT_NEXT,          // SN_TALK_COMMON_NEXT
    QSP_POTION3_TEXT_REWARD,        // SN_TALK_COMMON_REWARD
    QSP_POTION3_TEXT_COUNT
};

class CQSP_ALL_POTION_3 : public CQuestBase
{
public:
    // sub_88E700 (the dynamic initializer of 0xD2F040, chunk 98): CQuestBase with the code name,
    // the vftable, the vector empty, the reward block (operator new 0x3DC; NULL when new
    // fails), m_nRequired 0.
    explicit CQSP_ALL_POTION_3(const char* pszCodeName);

    // 2 (vf02 0x88EE70): the event raise. 1: the talk of a merchant; 4: a monster killed (the
    // drop chance); 5: the quest is given; 6: the monster drops the item; 8: the quest is
    // dropped; 9: an item picked up; 11: the talk menu item; 15: an item used; 21: the contents;
    // 60: the reward item chosen (the objects per event: the body).
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x88F930): in progress (status 1 with quest data): the player handlers of the
    // events 4, 9, 15 and 21 registered again, then the contents.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x88EC90; C140 porter): the reward block deleted and cleared.
    virtual int Slot04();
    // 17 (vf17 0x88E7C0): the quest ID, the talk tables, the merchants with the handlers of
    // their events 1, 10 and 11, their talk menus and the registration at their reference
    // objects (slot 21; FALSE ends it), then the reward. 0 without a quest ID.
    virtual int Slot17();
    // 20 (vf20 0x88ECF0): the NPC ID of every code name of m_vecNPCName sent to the player.
    virtual void SendNpcIDs(IGObj* pObj);                                   // 20
    // 21 (vf21 0x88EAF0; the code of CQuestBase::RegisterAtRefObj, 0x926B20).
    virtual int RegisterAtNPC(const char* pszCodeName);                     // 21

    // sub_88ECC0 (quest in edx, NPC in esi): the talk text nIndex of the merchant; NULL
    // (asserted) for another NPC.
    const char* GetTalkText(IGObj* pNPC, int nIndex);
    // sub_88EDF0 (quest in eax, choice in dl, player in ecx): the count of the choice (0 .. 4:
    // 100 .. 500) into m_nRequired; TRUE when the player holds that many items. Another choice
    // asserts (FALSE, m_nRequired kept).
    BOOL CheckPayCount(int nChoice, IGObj* pPlayer);
    // sub_88F9E0 (player in eax, quest in edi): the quest started (status 1, the handlers, the
    // achievement count = the composite item's uses so far, the contents, saved, logged 200).
    int StartQuest(IGObj* pPlayer);
    // sub_88FB00 (quest in ebx, player in esi): the handlers removed, logged 201, closed (status
    // 4; not saved).
    int CloseQuest(IGObj* pPlayer);
    // sub_88FBA0 (player in esi, quest pushed): the handlers removed, every quest item deleted,
    // status 4, saved, logged 202.
    int DropQuest(IGObj* pPlayer);
    // sub_88FCE0 (quest in ebx, player in esi): the count of the quest item as the contents
    // (status 1 with quest data only); at 500 the message SN_TALK_QSP_ALL_POTION_3_13.
    int UpdateContents(IGObj* pPlayer, DWORD dwArg);
    // sub_88FD70 (quest ID in ecx, quest pushed): QuestScript::LoadRewardGroups into the
    // reward block of the quest.
    static int LoadReward(DWORD dwQuestID, CQSP_ALL_POTION_3* pQuest);
    // sub_890250 (player in edi, quest and count pushed): the item of reward group 4 whose
    // count (m_dw1C) is nCount: that many of its code name (m_str00) are deleted and m_dw20
    // skill points given (backup, logged 204). 1; 1 without such an item; 0 without the group,
    // with too few items or a negative skill point value.
    int PayReward(IGObj* pPlayer, int nCount);

public:
    CGObjChar*                  m_apNPC[QSP_POTION_NPC_COUNT];              // +030
    // +044 per merchant: the handlers of the events 1, 10 and 11, then free DWORDs.
    DWORD_PTR                       m_aadwHandler[QSP_POTION_NPC_COUNT][32];
    const char*                 m_aapszTalk[QSP_POTION_NPC_COUNT][8];       // +2C4
    const char*                 m_apszCommon[QSP_POTION3_TEXT_COUNT];       // +364
    sQuestReward*               m_pReward;          // +37C
    int                         m_nRequired;        // +380 the count of the last choice
    std::vector<std::string>    m_vecNPCName;       // +384 the NPCs of slot 20
};

C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_3, m_aapszTalk) == 0x2C4);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_3, m_apszCommon) == 0x364);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_3, m_pReward) == 0x37C);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_3, m_vecNPCName) == 0x384);
C_ASSERT(sizeof(CQSP_ALL_POTION_3) == 0x394);

// 0xD2F040 (dynamic initializer sub_88E700, chunk 98).
extern CQSP_ALL_POTION_3 g_QSP_ALL_POTION_3;
