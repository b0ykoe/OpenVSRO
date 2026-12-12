#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QHwan131.h (C133): the quests QNO_CH_HWAN_1_3_1 and QNO_EU_HWAN_1_3_1. The binary has the same
// code twice (one copy per .obj, groups Q092 .. Q095) with the texts and the second NPC of the
// quest (0.996 the same); both use the CH bell / proof items, MOB_QT_CH_TOMBSTONE_01, the tomb
// at region 23980 and NPC_CH_PRIEST as the first NPC. The rewrite keeps the code once as the
// template CQHwan131<TQuest> (QHwan131.inl), instantiated by each quest's .cpp; TQuest supplies
// s_Text (below).

// The texts of a HWAN_1_3_1 quest (the CH values in the comments).
struct sQHwan131Text
{
    const char* pszPreQuest;        // "QNO_CH_HWAN_1_3" (EU: "QNO_EU_HWAN_1_3")
    const char* pszSecondNPC;       // "NPC_CH_SHAMAN" (EU: "NPC_EU_WITCH")
    const char* pszContents;        // "SN_CON_QNO_CH_HWAN_1_3_1"
    const char* pszSecondTitle;     // "SN_NPC_CH_SHAMAN_QS" (EU: "SN_NPC_EU_WITCH_QS")
    const char* apszTalk[13];       // [n]: "SN_TALK_QNO_CH_HWAN_1_3_1_<nn>" (1 .. 12)
};

template <class TQuest>
class CQHwan131 : public CBasicQuest
{
public:
    explicit CQHwan131(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (CH vf01 0x8F41D0 / EU 0x8FBFA0, group Q094; player, item): the bell rung at the tomb.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (CH 0x8F3C60 / EU 0x8FBA30, group Q093): the talk of the priest and the second NPC.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (CH 0x8F4640 / EU 0x8FC370, group Q095): the tombstone killed.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 55 (CH 0x8F39A0 / EU 0x8FB770, group Q092): the configuration.
    virtual int SetupConfig();                                              // 55
    // 70 (sub_8F4770, one body for CQNO_CH_HWAN_1_3 and both 1_3_1 quests; C135: the forwarder to
    // CBasicQuest::UpdateHwanSpots in QHwan131.inl): the spots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70

protected:
    static const sQHwan131Text& Text()
    {
        return TQuest::s_Text;
    }
};
