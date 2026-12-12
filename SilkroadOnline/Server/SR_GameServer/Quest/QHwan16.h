#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QHwan16.h (C135): the quests QNO_CH_HWAN_1_6 and QNO_EU_HWAN_1_6. The binary has the same code
// twice (one copy per .obj) with the texts and NPCs of the quest: after QNO_<CH|EU>_HWAN_1_5
// (level and party level 95) the first NPC gives the quest and the second NPC takes
// ITEM_QNO_CH_HWAN_1_5_02 (both quests use the CH item; a deliver mission with two talk pages
// and the pay of the quest). Two differences: the setup puts the second NPC into
// m_vecMissionNPC (CH) or m_vecNPC2 (EU), and the inventory-full page of slot 103 uses the
// second NPC's handler m_adwNPCHandler01[1] (CH) or the mission's m_adw93[10] (EU; from the
// asm). The rewrite keeps the code once as the template CQHwan16<TQuest> (QHwan16.inl),
// instantiated by each quest's .cpp; TQuest supplies s_Text (below).
// C140 porter: CQNO_CH_HWAN_2_6 (vf55 0x905820; slot 103 sub_905AB0, folded with
// CQNO_EU_HWAN_2_6; slot 22 sub_8F8610) is the same code with level 100, the item
// ITEM_QNO_CH_HWAN_2_5_02, four first-list talk entries (m_adwC0[4] not set), the CH
// m_vecMissionNPC with the mission's handler m_adw93[10] on the inventory-full page, and the
// Hwan level update 2 (slot 197): the fields after bEU.

// The texts of a HWAN_1_6 quest (the CH values in the comments).
struct sQHwan16Text
{
    const char* pszPreQuest;        // "QNO_CH_HWAN_1_5"
    const char* pszFirstNPC;        // "NPC_CH_SHAMAN" (EU: "NPC_EU_WITCH")
    const char* pszSecondNPC;       // "NPC_CH_GENARAL" (EU: "NPC_EU_GENERAL")
    const char* pszFirstTitle;      // "SN_NPC_CH_SHAMAN_QS"
    const char* pszSecondTitle;     // "SN_NPC_CH_GENARAL_QS"
    const char* pszContents;        // "SN_CON_QNO_CH_HWAN_1_6"
    BOOL        bEU;                // EU: m_vecNPC2 (else m_vecMissionNPC)
    const char* apszTalk[11];       // [n]: "SN_TALK_QNO_CH_HWAN_1_6_<nn>" (1 .. 10)
    int         nLevel;             // 95 (HWAN_2_6: 100) the level and party level
    const char* pszItem;            // "ITEM_QNO_CH_HWAN_1_5_02" (both 1_6 quests)
    BOOL        bFifthTalk;         // m_adwC0[4] set (1_6) or not (2_6)
    BOOL        bMissionHandler;    // the inventory-full page with the mission's m_adw93[10]
                                    // (EU 1_6, CH 2_6) or m_adwNPCHandler01[1] (CH 1_6)
    DWORD       dwHwanLevel;        // the argument of slot 197 (UpdateHwanLevel): 1 (2_6: 2)
};

// The s_Text of a HWAN_1_6 quest (QHWAN16_TEXT_EX: with the HWAN_2_6 fields).
#define QHWAN16_TEXT(Class, Quest, PreQuest, FirstNPC, SecondNPC, EU)                       \
    QHWAN16_TEXT_EX(Class, Quest, PreQuest, FirstNPC, SecondNPC, EU, 95,                    \
                    "ITEM_QNO_CH_HWAN_1_5_02", TRUE, EU, 1)
#define QHWAN16_TEXT_EX(Class, Quest, PreQuest, FirstNPC, SecondNPC, EU, Level, Item,       \
                        FifthTalk, MissionHandler, HwanLevel)                             \
    const sQHwan16Text Class::s_Text =                                                      \
    {                                                                                       \
        PreQuest, FirstNPC, SecondNPC, "SN_" FirstNPC "_QS", "SN_" SecondNPC "_QS",         \
        "SN_CON_" Quest, EU,                                                                \
        {                                                                                   \
            NULL,                                                                           \
            "SN_TALK_" Quest "_01", "SN_TALK_" Quest "_02", "SN_TALK_" Quest "_03",         \
            "SN_TALK_" Quest "_04", "SN_TALK_" Quest "_05", "SN_TALK_" Quest "_06",         \
            "SN_TALK_" Quest "_07", "SN_TALK_" Quest "_08", "SN_TALK_" Quest "_09",         \
            "SN_TALK_" Quest "_10"                                                          \
        },                                                                                  \
        Level, Item, FifthTalk, MissionHandler, HwanLevel                                   \
    };

template <class TQuest>
class CQHwan16 : public CBasicQuest
{
public:
    explicit CQHwan16(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (CH sub_8F8610, folded with CQNO_CH_HWAN_2_6; EU sub_90B7C0, folded with
    // CQNO_EU_HWAN_2_6): QuestScript::DeliverTalkAt with the second NPC.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 55 (CH 0x8F8380 / EU 0x8FFA60): the configuration.
    virtual int SetupConfig();                                              // 55
    // 103 (CH 0x8F8700 / EU 0x8FFCF0): the deliver mission's talk (a copy of
    // CMissionDeliverItem::OnEvent01 with the pay of the quest).
    virtual int DeliverTalk(sQuestMission3* pMission, IGObj* pNPC, int nEvent, int nKind,
                            IGObj* pPlayer);                                // 103

protected:
    static const sQHwan16Text& Text()
    {
        return TQuest::s_Text;
    }
};
