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

// QSP_ALL_POTION_1.h: the quest QSP_ALL_POTION_1 (vftable 0xB2DA6C, 22 slots, 0x350 bytes), a
// CQuestBase with a C++ body of its own: the potion merchants of the five towns (the NPCs of
// g_apszQSPPotionNPC) and the quest item ITEM_QSP_ALL_POTION_1_02. Slot 2 (vf02 0x88B760) and
// slot 4 (vf04 0x88B630) come with chunk 120.
//
// Slots 0, 1, 5 .. 16, 18 and 19 are the CQuestBase ones.

// The merchants of the quests QSP_ALL_POTION_* (the order of m_apNPC, m_aadwHandler and the talk
// tables).
enum
{
    QSP_POTION_NPC_CH = 0,          // NPC_CH_POTION
    QSP_POTION_NPC_WC,              // NPC_WC_POTION
    QSP_POTION_NPC_KT,              // NPC_KT_POTION
    QSP_POTION_NPC_EU,              // NPC_EU_POTION
    QSP_POTION_NPC_CA,              // NPC_CA_POTION
    QSP_POTION_NPC_COUNT
};

class CQSP_ALL_POTION_1 : public CQuestBase
{
public:
    // sub_88B180 (the dynamic initializer of 0xD2EB78, chunk 98): CQuestBase with the code name,
    // the vftable, the vector empty, then the reward block (operator new 0x3DC; NULL when new
    // fails).
    explicit CQSP_ALL_POTION_1(const char* pszCodeName);

    // 2 (vf02 0x88B760; C141): the event raise (the shape of CQSP_ALL_POTION_2::RaiseEvent).
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x88C100): in progress (status 1 with quest data): the player handlers of the
    // events 4, 9 and 21 registered again, then the contents. eax: the status / data / contents.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x88B630; C140 porter): the reward block deleted (sQuestReward's destructor
    // sub_871CF0) and cleared.
    virtual int Slot04();
    // 17 (vf17 0x88B2A0): the quest ID, the talk tables, the merchants with the handlers of
    // their events 18, 1 and 11 and the registration at their reference objects (slot 21, the
    // result is not checked), then the reward. TRUE when the reward was found; 0 without a
    // quest ID.
    virtual int Slot17();
    // 20 (vf20 0x88B660): the NPC ID of every code name of m_vecNPCName sent to the player.
    // eax: the vector (or BSAssertFail's).
    virtual void SendNpcIDs(IGObj* pObj);                                   // 20
    // 21 (vf21 0x88B490; the code of CQuestBase::RegisterAtRefObj, 0x926B20).
    virtual int RegisterAtNPC(const char* pszCodeName);                     // 21

    // sub_88B230 (NPC in edx, quest in esi): the handler of the merchant's event 1; 0
    // (asserted) for another NPC.
    DWORD_PTR GetTalkHandler(IGObj* pNPC);
    // sub_88B260 (quest in edx, NPC in esi): the talk text nIndex of the merchant; NULL
    // (asserted) for another NPC.
    const char* GetTalkText(IGObj* pNPC, int nIndex);
    // sub_88C1A0 (player in eax, quest in ecx): the quest started (status 1, the handlers, the
    // contents, saved, logged 200).
    int StartQuest(IGObj* pPlayer);
    // sub_88C270 (quest in edi, player in esi): the handlers removed, logged 201, closed (status
    // 4; not saved).
    int CloseQuest(IGObj* pPlayer);
    // sub_88C300 (player in esi, quest pushed): the handlers removed, every quest item deleted,
    // status 4, saved, logged 202.
    int DropQuest(IGObj* pPlayer);
    // sub_88C430 (quest in edi, player in esi): the count of the quest item as the contents
    // (status 1 with quest data only).
    int UpdateContents(IGObj* pPlayer, DWORD dwArg);
    // sub_88C4A0 (quest ID in ecx, quest pushed): QuestScript::LoadRewardGroups into the
    // reward block of the quest.
    static int LoadReward(DWORD dwQuestID, CQSP_ALL_POTION_1* pQuest);
    // sub_88C980 (quest in eax, player pushed; C141): CQSP_ALL_POTION_2::ExchangeGroupItems
    // (sub_88E330) with reward group 5: every item of the group exchanges the units of its code
    // name (m_dw1C per unit, capped by 30 minus the ITEM_QSP_ALL_POTION_1_01 held) stack by stack
    // (MaxStack of the reward item's object) for the reward item. 1; 0 without the reward block
    // or group 5, an unknown object, no free slot or a failed give.
    int ExchangeGroupItems(IGObj* pPlayer);

public:
    CGObjChar*                  m_apNPC[QSP_POTION_NPC_COUNT];              // +030
    // +044 per merchant: the handlers of the events 18, 1 and 11, then free DWORDs.
    DWORD_PTR                       m_aadwHandler[QSP_POTION_NPC_COUNT][32];
    const char*                 m_aapszTalk[QSP_POTION_NPC_COUNT][6];       // +2C4
    std::vector<std::string>    m_vecNPCName;       // +33C the NPCs of slot 20
    sQuestReward*               m_pReward;          // +34C
};

C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_1, m_aadwHandler) == 0x44);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_1, m_aapszTalk) == 0x2C4);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_1, m_vecNPCName) == 0x33C);
C_ASSERT(FIELD_OFFSET(CQSP_ALL_POTION_1, m_pReward) == 0x34C);
C_ASSERT(sizeof(CQSP_ALL_POTION_1) == 0x350);

// The merchants of the quests QSP_ALL_POTION_* (0xC805D4, five code names; slot 17 of
// QSP_ALL_POTION_3 builds the same list on its stack).
extern const char* const g_apszQSPPotionNPC[QSP_POTION_NPC_COUNT];

// 0xD2EB78 (dynamic initializer sub_88B180, chunk 98).
extern CQSP_ALL_POTION_1 g_QSP_ALL_POTION_1;
