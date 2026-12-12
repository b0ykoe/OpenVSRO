#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

#include "SR_GameServer/Quest/QuestBase.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"
#include "SR_GameServer/Quest/QSP_ALL_POTION_1.h"   // g_apszQSPPotionNPC

class CGObjChar;
class CGObjPC;
class IGObj;

struct sQuestReward;

// QSP_ALL_POTION_2.h: the .obj of the quest QSP_ALL_POTION_2 (0x88CBF0 .. 0x88E670).
//
// CQSP_ALL_POTION_2 (vftable 0xB2DACC, 22 slots, 0x174 bytes; C125): a CQuestBase with a C++ body
// of its own, the potion quest of the merchants NPC_EU_POTION / NPC_CA_POTION (the last two of
// g_apszQSPPotionNPC; players of level 20 and up). The merchants turn every 10 herbs
// ITEM_QSP_ALL_POTION_2_02 (dropped by monsters) into potions ITEM_QSP_ALL_POTION_2_01 (capped by
// 30 minus the ITEM_QSP_ALL_POTION_1_01 held). Slots 0, 1, 5 .. 16, 18 and 19 are the CQuestBase
// ones. The binary's RaiseEvent returns a char (the low byte of the last call's eax); the
// rewrite returns the full value.
//
// The shapes shared with CQSP_ALL_POTION_1 (StartQuest / DropQuest / UpdateContents / the talk
// lookups) are the same code with two merchants; CloseQuest is CQSP_ALL_POTION_1's function
// (sub_88C270, identical code folding), written out here as a member.

// The merchants of QSP_ALL_POTION_2 (g_apszQSPPotionNPC + 3, 0xC805E8).
const int QSP_POTION2_NPC_COUNT = 2;
const int QSP_POTION2_NPC_FIRST = 3;

class CQSP_ALL_POTION_2 : public CQuestBase
{
public:
    // sub_88CD20 (the dynamic initializer of 0xD2EEC8, chunk 137; defined in C125 for the class):
    // CQuestBase with the code name, the vftable, the vector empty, the reward block (operator
    // new 0x3DC; NULL when new fails).
    explicit CQSP_ALL_POTION_2(const char* pszCodeName);

    // 2 (vf02 0x88D240): the event raise. 1: the talk of a merchant; 4: a monster killed (the
    // drop chance); 5: the quest is given; 6: the monster drops the herb; 8: the quest is
    // dropped; 9 / 21: the contents; 11: the talk menu item; 18: the first talk page; 60: the
    // reward item chosen.
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x88DB40): in progress (status 1 with quest data): the player handlers of the
    // events 4, 9 and 21 registered again, then the contents.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x88D110; group Q036): the reward block destroyed (sub_871CF0, then free) and
    // cleared.
    virtual int Slot04();
    // 17 (vf17 0x88CE40): the quest ID, the talk tables, the merchants with the handlers of
    // their events 18, 1 and 11 and the registration at their reference objects (slot 21, the
    // result is not checked), then the reward. TRUE when the reward was found; 0 without a
    // quest ID.
    virtual int Slot17();
    // 20 (vf20 0x88D140): the NPC ID of every code name of m_vecNPCName sent to the player.
    virtual void SendNpcIDs(IGObj* pObj);                                   // 20
    // 21 (vf21 0x88CF70; the code of CQuestBase::RegisterAtRefObj, 0x926B20).
    virtual int RegisterAtNPC(const char* pszCodeName);                     // 21

    // sub_88CDD0 (NPC in edx, quest in esi): the handler of the merchant's event 1; 0 (asserted)
    // for another NPC.
    DWORD_PTR GetTalkHandler(IGObj* pNPC);
    // sub_88CE00 (quest in edx, NPC in esi): the talk text nIndex of the merchant; NULL
    // (asserted) for another NPC.
    const char* GetTalkText(IGObj* pNPC, int nIndex);
    // sub_88DBE0 (player in eax, quest in ecx): the quest started (status 1, the handlers, the
    // contents, saved, logged 200).
    int StartQuest(IGObj* pPlayer);
    // sub_88C270 (CQSP_ALL_POTION_1's function, quest in edi, player in esi): the handlers
    // removed, logged 201, closed (status 4; not saved).
    int CloseQuest(IGObj* pPlayer);
    // sub_88DCB0 (player in esi, quest pushed): the handlers removed, every herb deleted, status
    // 4, saved, logged 202.
    int DropQuest(IGObj* pPlayer);
    // sub_88DDE0 (quest in edi, player in esi): the count of the herbs as the contents (status 1
    // with quest data only).
    int UpdateContents(IGObj* pPlayer, DWORD dwArg);
    // sub_88DE50 (quest ID in ecx, quest pushed): QuestScript::LoadRewardGroups into the reward
    // block of the quest.
    static int LoadReward(DWORD dwQuestID, CQSP_ALL_POTION_2* pQuest);
    // sub_88E330 (quest in eax, player pushed; group Q063, CQSP_ALL_POTION_1's copy sub_88C980):
    // every item of reward group 0: the units of its code name (m_str00, m_dw1C per unit, capped
    // by 30 minus the ITEM_QSP_ALL_POTION_1_01 held) are exchanged stack by stack (MaxStack of
    // the reward item's object) for the reward item (QSP_GivePotionItem). 1; 0 without the
    // reward block or group 0, an unknown object, no free slot or a failed give.
    int ExchangeGroupItems(IGObj* pPlayer);

public:
    CGObjChar*                  m_apNPC[QSP_POTION2_NPC_COUNT];             // +030
    // +038 per merchant: the handlers of the events 18, 1 and 11, then free DWORDs.
    DWORD_PTR                       m_aadwHandler[QSP_POTION2_NPC_COUNT][32];
    sQuestReward*               m_pReward;          // +138
    const char*                 m_aapszTalk[QSP_POTION2_NPC_COUNT][5];      // +13C
    std::vector<std::string>    m_vecNPCName;       // +164 the NPCs of slot 20
};

C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_2, m_aadwHandler) == 0x38);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_2, m_pReward) == 0x138);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_2, m_aapszTalk) == 0x13C);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_2, m_vecNPCName) == 0x164);
C_ASSERT(sizeof(CQSP_ALL_POTION_2) == 0x174);

// 0xD2EEC8 (dynamic initializer sub_88CD20, chunk 137).
extern CQSP_ALL_POTION_2 g_QSP_ALL_POTION_2;

// sub_88CBF0 (count in eax, player in esi, code name pushed): nCount items of the code name are
// to be deleted from the stacks of the player in turn. TRUE for a count of 0 or less; FALSE
// when the player has no such item or a deletion fails (asserted).
BOOL QSP_DeleteItemCount(int nCount, IGObj* pObj, const char* pszCodeName);

// sub_88E5A0 (count in ebx, player in edi, code name and rent code name pushed; C137,
// QSP_ALL_POTION_2.cpp): nCount of the item given (with the binding option of the rent code name when it
// is one); 1, else logged " don`t have QuestItem! ..." and 0.
int QSP_GivePotionItem(int nCount, IGObj* pPlayer, const char* pszCodeName,
                       const char* pszRentCodeName);
