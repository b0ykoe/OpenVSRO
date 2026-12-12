#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QHwan2x.h (C136): the quests QNO_CH_HWAN_2_3 / QNO_EU_HWAN_2_3 and QNO_CH_HWAN_2_4 /
// QNO_EU_HWAN_2_4. The binary has the same code per pair (one copy per .obj, diffed) with the
// pre-quest, the NPC and the texts of the quest; both quests of a pair use the CH items
// ITEM_QNO_CH_WHAN_2_3_* / _2_4_* and the CH fail text of CH_HWAN_2_3 (as the binary). The
// rewrite keeps the code once as the templates CQHwan23<TQuest> / CQHwan24<TQuest>
// (QHwan2x.inl), instantiated by each quest's .cpp; TQuest supplies s_Text (below).
//   CQHwan23: CH vf55 0x902C60, vf01 0x902F80, vf27 0x9032A0 (C135, QNO_CH_HWAN_2_3.cpp);
//             EU vf55 0x908990, vf01 0x908CB0, vf27 0x908FD0 (QNO_EU_HWAN_2_3.cpp).
//   CQHwan24: CH vf55 0x903410, vf01 0x903730, vf38 0x9038D0 (QNO_EU_HWAN_2_1.cpp);
//             EU vf55 0x909140, vf01 0x909460, vf38 0x909600 (QNO_EU_HWAN_2_5.cpp);
//             slot 37 sub_8C8770 (folded): QuestScript::ClearTimeBar.

// The texts of a HWAN_2_3 / 2_4 quest (the CH_HWAN_2_3 values in the comments).
struct sQHwan2xText
{
    const char* pszPreQuest;        // "QNO_CH_HWAN_2_2" (EU: "QNO_EU_HWAN_2_2")
    const char* pszNPC;             // "NPC_CH_SHAMAN" (EU: "NPC_EU_WITCH")
    const char* pszTitle;           // "SN_NPC_CH_SHAMAN_QS"
    const char* pszContents;        // "SN_CON_QNO_CH_HWAN_2_3"
    const char* apszTalk[11];       // [n]: "SN_TALK_QNO_CH_HWAN_2_3_<nn>" (1 .. 10)
};

// The s_Text of a HWAN_2_3 / 2_4 quest.
#define QHWAN2X_TEXT(Class, Quest, PreQuest, NPC)                                           \
    const sQHwan2xText Class::s_Text =                                                      \
    {                                                                                       \
        PreQuest, NPC, "SN_" NPC "_QS", "SN_CON_" Quest,                                    \
        {                                                                                   \
            NULL,                                                                           \
            "SN_TALK_" Quest "_01", "SN_TALK_" Quest "_02", "SN_TALK_" Quest "_03",         \
            "SN_TALK_" Quest "_04", "SN_TALK_" Quest "_05", "SN_TALK_" Quest "_06",         \
            "SN_TALK_" Quest "_07", "SN_TALK_" Quest "_08", "SN_TALK_" Quest "_09",         \
            "SN_TALK_" Quest "_10"                                                          \
        }                                                                                   \
    };

// HWAN_2_3: after QNO_<CH|EU>_HWAN_2_2, level 100, at the quest's NPC. 100
// ITEM_QNO_CH_WHAN_2_3_01 from the goats; the item used on a selected MOB_CH_YEOHA(_CLON) in
// range gives ITEM_QNO_CH_WHAN_2_3_02 (the change mission _01 -> _02).
template <class TQuest>
class CQHwan23 : public CBasicQuest
{
public:
    explicit CQHwan23(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (player, item): the item _01 used at the target.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 27 (event 9, player, item): the deleted _01 sends _07, then the base.
    virtual INT_PTR OnEvent09(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem); // 27
    // 55: the configuration.
    virtual int SetupConfig();                                              // 55

protected:
    static const sQHwan2xText& Text()
    {
        return TQuest::s_Text;
    }
};

// HWAN_2_4: after QNO_<CH|EU>_HWAN_2_3, level 100, at the quest's NPC (event 24 timer). 100
// ITEM_QNO_CH_WHAN_2_4_01 from MOB_KK_ISHADE(_CLON); the item used near the spot starts a
// ten-second time bar whose end gives ITEM_QNO_CH_WHAN_2_4_02 with 10 % (the change mission
// _01 -> _02).
template <class TQuest>
class CQHwan24 : public CBasicQuest
{
public:
    explicit CQHwan24(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (player, item): the item _01 used near the spot: the time bar.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 37 (sub_8C8770, folded): QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (event 24, the player first): the time bar counted down; at 0 the roll.
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 55: the configuration.
    virtual int SetupConfig();                                              // 55

protected:
    static const sQHwan2xText& Text()
    {
        return TQuest::s_Text;
    }
};
