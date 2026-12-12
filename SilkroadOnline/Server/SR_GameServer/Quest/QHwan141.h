#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QHwan141.h (C133): the quests QNO_CH_HWAN_1_4_1 and QNO_EU_HWAN_1_4_1. The binary has the same
// code twice (one copy per .obj; vf41 group Q098) with the texts and the NPCs of the quest; both
// use the CH items ITEM_QNO_CH_HWAN_1_4_01 / _02 / _04 and MOB_TK_BONEGENERAL. The shape is
// QNO_EU_EASTEU_14_1's (a catch mission with a daily fetch item, several of its texts kept)
// plus a gather mission and a second NPC. The rewrite keeps the code once as the template
// CQHwan141<TQuest> (QHwan141.inl), instantiated by each quest's .cpp. TQuest supplies s_Text
// (below), the handler types CSetupHandler / CAbortHandler and QuestServer() (the handlers'
// copy of g_pEventGameServer).

// The texts of a HWAN_1_4_1 quest (the CH values in the comments).
struct sQHwan141Text
{
    const char* pszPreQuest;        // "QNO_CH_HWAN_1_4" (EU: "QNO_EU_HWAN_1_4")
    const char* pszFirstNPC;        // "NPC_CH_GENARAL_SW" (EU: "NPC_EU_HUNTER")
    const char* pszSecondNPC;       // "NPC_CH_SHAMAN" (EU: "NPC_EU_WITCH")
    const char* pszContents;        // "SN_CON_QNO_CH_HWAN_1_4_1"
    const char* pszFirstTitle;      // "SN_NPC_CH_GENARAL_SW_QS"
    const char* pszSecondTitle;     // "SN_NPC_CH_SHAMAN_QS"
    const char* apszTalk[15];       // [n]: "SN_TALK_QNO_CH_HWAN_1_4_1_<nn>" (1 .. 14)
    const char* pszNoSlot;          // vf01: "SN_TALK_QNO_EU_EASTEU_14_1_10" (EU: "..._11")
    const char* pszFetchHeld;       // vf01: "ITEM_QNO_CH_HWAN_1_4_10" (EU: "ITEM_QNO_EU_HWAN_1_4_10")
    BOOL        bOtherItemRings;    // vf01: FALSE; EU TRUE (BUG(GS-3871): the item test inverted)
};

template <class TQuest>
class CQHwan141 : public CBasicQuest
{
public:
    explicit CQHwan141(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (CH vf01 0x8F61C0 / EU 0x8FDA40; player, item): the fetch item _04 used.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (CH 0x8F5810 / EU 0x8FD090): the talk of both NPCs.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 41 (CH 0x8F5F80 / EU 0x8FD800, group Q098; event 29): the bone general caught.
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 41
    // 55 (CH 0x8F53E0 / EU 0x8FCC60): the configuration.
    virtual int SetupConfig();                                              // 55
    // 70 (sub_8F4770, one body for CQNO_CH_HWAN_1_3 and the 1_3_1 / 1_4_1 quests; C135: the
    // forwarder to CBasicQuest::UpdateHwanSpots in QHwan141.inl): the spots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70

protected:
    static const sQHwan141Text& Text()
    {
        return TQuest::s_Text;
    }
};
