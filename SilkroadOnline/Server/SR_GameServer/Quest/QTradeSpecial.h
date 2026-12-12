#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QTradeSpecial.h (C135): the special trade quests QNO_TRADE_CH_SPECIAL2_1, _WC_SPECIAL2_1,
// _TK_SPECIAL_1, _RM_SPECIAL_1 and _AM_SPECIAL_1. The binary has the same code five times (one
// copy per .obj) with the texts, NPCs, monster and level of the quest: the first NPC (the trade
// special NPC) gives the quest, the second NPC takes ITEM_<quest>_01 (a deliver mission that
// gives ITEM_<quest>_02), 20 kills of the quest's monster. The AM copy also stores the single
// NPC's talk menu title and its accept tests a free inventory slot first. The rewrite keeps the
// code once as the template CQTradeSpecial<TQuest> (QTradeSpecial.inl), instantiated by each
// quest's .cpp; TQuest supplies s_Text (below). The talk of the second NPC is one shared body
// (sub_8CC8D0, CQTradeSpecialBase::TalkSecondNPC).

// The texts of a special trade quest (the CH values in the comments).
struct sQTradeSpecialText
{
    const char* pszFirstNPC;        // "NPC_CH_SPECIAL2"
    const char* pszSecondNPC;       // "NPC_CH_KISAENG3"
    const char* pszMob;             // "MOB_CH_WHITETIGER"
    const char* pszFirstTitle;      // "SN_NPC_CH_SPECIAL2_QS"
    const char* pszSecondTitle;     // "SN_NPC_CH_KISAENG3_QS"
    int         nMinLevel;          // 20 (WC 30, TK 60, RM 70, AM 20)
    BOOL        bAM;                // AM: m_dwTalkMenuTitle and the free slot test of the accept
    const char* apszContents[2];    // "SN_CON_QNO_TRADE_CH_SPECIAL2_1_01" / "_02"
    const char* apszItem[2];        // "ITEM_QNO_TRADE_CH_SPECIAL2_1_01" / "_02"
    const char* apszTalk[14];       // [n]: "SN_TALK_QNO_TRADE_CH_SPECIAL2_1_<nn>" (1 .. 13)
};

// The s_Text of a special trade quest from its code name and values.
#define QTRADE_SPECIAL_TEXT(Class, Quest, FirstNPC, SecondNPC, Mob, Level, AM)              \
    const sQTradeSpecialText Class::s_Text =                                                \
    {                                                                                       \
        FirstNPC, SecondNPC, Mob, "SN_" FirstNPC "_QS", "SN_" SecondNPC "_QS", Level, AM,   \
        { "SN_CON_" Quest "_01", "SN_CON_" Quest "_02" },                                   \
        { "ITEM_" Quest "_01", "ITEM_" Quest "_02" },                                       \
        {                                                                                   \
            NULL,                                                                           \
            "SN_TALK_" Quest "_01", "SN_TALK_" Quest "_02", "SN_TALK_" Quest "_03",         \
            "SN_TALK_" Quest "_04", "SN_TALK_" Quest "_05", "SN_TALK_" Quest "_06",         \
            "SN_TALK_" Quest "_07", "SN_TALK_" Quest "_08", "SN_TALK_" Quest "_09",         \
            "SN_TALK_" Quest "_10", "SN_TALK_" Quest "_11", "SN_TALK_" Quest "_12",         \
            "SN_TALK_" Quest "_13"                                                          \
        }                                                                                   \
    };

// The part of the five quests with one body in the binary.
class CQTradeSpecialBase : public CBasicQuest
{
public:
    explicit CQTradeSpecialBase(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // sub_8CC8D0 (quest in esi; QNO_TRADE_TK_SPECIAL_1.cpp by address; called by slot 22 of the
    // five quests, template Q018): the talk of the second NPC (pNPC, event, kind, player).
    INT_PTR TalkSecondNPC(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);
};

template <class TQuest>
class CQTradeSpecial : public CQTradeSpecialBase
{
public:
    explicit CQTradeSpecial(const char* pszCodeName)
        : CQTradeSpecialBase(pszCodeName)
    {
    }

    // 55 (CH 0x8CB1D0 / WC 0x8CBDC0 / TK 0x8CCBA0 / RM 0x8CD790 / AM 0x8CE380): the configuration.
    virtual int SetupConfig();                                              // 55
    // 70 (CH 0x8CB500 / WC 0x8CC0F0 / TK 0x8CCED0 / RM 0x8CDAC0 / AM 0x8CE6B0): the spots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70
    // CH sub_8CB8A0 / WC sub_8CC490 / TK sub_8CD270 / RM sub_8CDE60 / AM sub_8CEA50 (player in
    // edi, quest in esi; called by slot 22): the talk of the first NPC (player, NPC, kind).
    INT_PTR TalkFirstNPC(IGObj* pPlayer, IGObj* pNPC, int nKind);

protected:
    static const sQTradeSpecialText& Text()
    {
        return TQuest::s_Text;
    }
};

// One special trade quest: the template, slot 22 (template Q018, QUEST_TRADE_ONEVENT01) and the
// texts.
#define QTRADE_SPECIAL_CLASS(Class)                                                         \
    class Class : public CQTradeSpecial<Class>                                              \
    {                                                                                       \
    public:                                                                                 \
        explicit Class(const char* pszCodeName)                                             \
            : CQTradeSpecial<Class>(pszCodeName)                                            \
        {                                                                                   \
        }                                                                                   \
        virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); /* 22 */ \
                                                                                            \
        static const sQTradeSpecialText s_Text;                                             \
    };
