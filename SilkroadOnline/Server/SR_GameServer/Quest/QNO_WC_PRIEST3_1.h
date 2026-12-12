#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

#include "SR_GameServer/Quest/QuestBase.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"

class CGObjChar;

class IGObj;

struct sQuestReward;

// QNO_WC_PRIEST3_1.h: the quest QNO_WC_PRIEST3_1 (vftable 0xB2FAA4, 21 slots, 0xDC bytes), a
// CQuestBase with a C++ body of its own (not a CBasicQuest). The priest NPC_WC_PRIEST3 gives the
// quest; the monsters MOB_DH_NACHAL / MOB_DH_NACHAL_CLON drop ITEM_QNO_WC_PRIEST3_1_01 (20%),
// the player has 15 seconds after the pick-up to bring it back (event 14 counts down; at 0 the
// item turns into ITEM_QNO_WC_PRIEST3_1_02 and the quest is dropped). The priest takes the item
// for 50 ITEM_ETC_SCROLL_RETURN_02 and the reward. Offered from level 59 to a player who never
// finished it.
//
// Slots 0, 1, 5 .. 16, 18 and 19 are the CQuestBase ones. The binary's RaiseEvent returns a
// char (the low byte of the last call's eax); the rewrite returns the full value.

// The quest data of a player (IGObj::GetQuestData).
struct sPriest3QuestData
{
    int     m_nRemainSec;           // +0 the seconds left to bring the item back (15 at the pick-up)
    BYTE    m_by04;                 // +4 1 after the pick-up, 0 when the status goes back to 1
};

class CQNO_WC_PRIEST3_1 : public CQuestBase
{
public:
    // sub_898320 (the dynamic initializer of 0xD35C00, chunk 99): CQuestBase with the code name,
    // the vftable, both vectors empty, then the reward block (operator new 0x3DC; NULL when new
    // fails).
    explicit CQNO_WC_PRIEST3_1(const char* pszCodeName);

    // 2 (vf02 0x898B80): the event raise. 1: the talk of the priest; 4: a monster killed: 20%
    // for a handler of its event 6; 5: the quest is given; 6: the monster drops the item; 8: the
    // quest is dropped; 9: an item picked up: the countdown starts; 10: slot 20; 11: the talk
    // menu item shown or not; 14: the second timer; 15: an item used; 20: the block operation of
    // the item; 21: the contents; 60: the reward item chosen (the objects per event: the body).
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x899480): in progress: the player handlers registered again, the priest's ID sent
    // when the item is held (status 8), the time limit and the contents. eax: see the body.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x8989F0, chunk 120): both vectors emptied, the reward block freed.
    virtual int Slot04();
    // 17 (vf17 0x8983F0): the quest ID, the priest, its handlers and talk menu, the registration
    // at the monsters and the priest, the reward. TRUE when everything was found.
    virtual int Slot17();
    // 20 (vf20 0x899A80): the spot of the priest for the player (dwNPC is not read). The binary
    // returns nothing (eax is the last call's or garbage on the early exit: 0 here).
    virtual INT_PTR UpdateSpots(IGObj* pObj, IGObj* pNPC);                      // 20

    // sub_8985E0 (__stdcall, the quest pushed): the quest ID into g_mapRefObjEventIDs at both
    // monsters (once per monster). TRUE; FALSE (asserted) without a reference object.
    int RegisterAtMobs();
    // sub_898850 (__stdcall, the quest pushed): CQuestBase::RegisterAtRefObj of NPC_WC_PRIEST3
    // (inlined copy).
    int RegisterAtPriest();
    // sub_898A80 (__stdcall): the NPC ID of every code name of m_vecNPCName sent to the player.
    // eax: the vector (or BSAssertFail's).
    void SendNpcIDs(IGObj* pObj);
    // sub_899680 (player in eax, quest in ecx): the quest started for the player (status 1, the
    // handlers, one quest item taken, the contents, saved, logged 200).
    int StartQuest(IGObj* pPlayer);
    // sub_899800 (quest in ebx, player in esi): the handlers removed, logged 201, closed (status
    // 4) and saved.
    int CloseQuest(IGObj* pPlayer);
    // sub_8998D0 (quest in ebx, player in esi): the handlers removed, the quest item taken,
    // dropped (status 6), saved, logged 202.
    int DropQuest(IGObj* pPlayer);
    // sub_8999F0 (quest in edi, player in esi): the count of the quest item as the contents;
    // bReset with status 8: back to status 1 first.
    int UpdateContents(IGObj* pPlayer, DWORD dwArg, DWORD_PTR bReset);
    // sub_899BA0 (quest in edi, player in esi): TRUE when the priest offers the quest (not
    // dropped, level 59, never finished).
    BOOL CanOffer(IGObj* pPlayer);
    // sub_899BE0 (player in esi): the quest item for 50 ITEM_ETC_SCROLL_RETURN_02; TRUE when both
    // worked.
    BOOL ExchangeItem(IGObj* pPlayer);
    // sub_899EA0 (quest in eax, player in ecx): TRUE when the player has a free slot per reward
    // item; the reward block pointer (NULL) without one.
    int HasRewardSlots(IGObj* pPlayer);
    // sub_899C60 (__stdcall): the reward items, experience (with the NPC's game ID), gold (at most
    // 10000000, written back), backup, logged 204. 1; 0 when an item fails.
    int GiveReward(IGObj* pPlayer, IGObj* pNPC);
    // sub_899ED0 (quest ID in ecx, quest pushed): the reward block from _RefQuestReward and the
    // first item of every group of _RefQuestRewardItems. The row (TRUE) or NULL.
    static int LoadReward(DWORD dwQuestID, CQNO_WC_PRIEST3_1* pQuest);

public:
    sQuestReward*               m_pReward;          // +030
    CGObjChar*                  m_pPriest;          // +034
    // +038: the handlers of the events 1, 10 and 11 of the priest, then free DWORDs (slot 17
    // zeroes all 0x80 bytes).
    DWORD_PTR                   m_adwHandler[32];
    DWORD                       m_bReady;           // +0B8 1 after slot 17 succeeded
    std::vector<std::string>    m_vecNPCName2;      // +0BC only emptied (slot 4)
    std::vector<std::string>    m_vecNPCName;       // +0CC the NPCs of SendNpcIDs
};

C_ASSERT(FIELD_OFFSET(CQNO_WC_PRIEST3_1, m_pReward) == 0x30);
C_ASSERT(FIELD_OFFSET(CQNO_WC_PRIEST3_1, m_adwHandler) == 0x38);
C_ASSERT(FIELD_OFFSET(CQNO_WC_PRIEST3_1, m_bReady) == 0xB8);
C_ASSERT(FIELD_OFFSET(CQNO_WC_PRIEST3_1, m_vecNPCName) == 0xCC);
C_ASSERT(sizeof(CQNO_WC_PRIEST3_1) == 0xDC);

// 0xD35C00 (dynamic initializer sub_898320, chunk 99).
extern CQNO_WC_PRIEST3_1 g_QNO_WC_PRIEST3_1;
