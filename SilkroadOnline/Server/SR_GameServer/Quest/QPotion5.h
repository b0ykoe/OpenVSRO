#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QPotion5.h (C134): the quests QNO_CH_POTION_5 and QNO_CH_EUROPE_3. The binary has the same
// code twice (one copy per .obj; groups Q064 .. Q066 and the two slots 22, which differ only in
// the texts and the first page): a repeatable quest (m_bRepeatable) of one NPC after
// QNO_CH_LOTTERY_1 without an achievement of QNO_CH_LOTTERY_2 (level 25, party level 35), three
// gather missions (100 items each; drop ratio 50 / 50 / 100). Once the quest was achieved the
// NPC gives the three items _04 .. _06 once a game day (the WORD m_w06 of the quest data). The
// rewrite keeps the code once as the template CQPotion5<TQuest> (QPotion5.inl), instantiated by
// each quest's .cpp; TQuest supplies s_Text (below).

// The texts and code names of a POTION_5 quest (the CH_POTION_5 values in the comments).
struct sQPotion5Text
{
    const char* pszNPC;             // "NPC_CH_POTION" (EUROPE_3: "NPC_CH_EUROPE")
    const char* apszContents[3];    // "SN_CON_QNO_CH_POTION_5_01" .. "_03"
    const char* apszMonster[3];     // "MOB_WC_HYEONGCHEON", "MOB_OA_ONG", "MOB_OA_REDSCORPION_CLON"
    const char* apszItem[3];        // the gathered items "ITEM_QNO_CH_POTION_5_01" .. "_03"
    const char* apszGift[3];        // the daily items "ITEM_QNO_CH_POTION_5_04" .. "_06"
    const char* pszTitle;           // "SN_NPC_CH_POTION_QS"
    const char* pszAccept;          // "_04" (EUROPE_3 "_02"; also m_pszTalkAccept)
    const char* pszComplete;        // "_11" (EUROPE_3 "_09"; m_pszChatComplete)
    const char* pszFirst;           // "_01": the offer before the first achievement
    const char* pszFirstAnswer;     // "_02" (page 10); NULL: the offer is page 1 (EUROPE_3)
    const char* pszIntro;           // "_03": page 10 -> 1 (EUROPE_3: NULL, no page 10)
    const char* pszNoAccept;        // "_05" (EUROPE_3 "_03"): page 1 without the answer 5
    const char* pszNoReward;        // "_06" (EUROPE_3 "_04"): running without the reward
    const char* pszCannotPay;       // "_07" (EUROPE_3 "_03"): CanPayQuest failed
    const char* pszReward;          // "_08" (EUROPE_3 "_06"): the reward window (running)
    const char* pszReward2;         // "_07" (EUROPE_3 "_05"): the reward window (status 2)
    const char* pszSameDay;         // "_10" (EUROPE_3 "_08"): the items were given today
    const char* pszGiven;           // "_09" (EUROPE_3 "_07"): the daily items given
    const char* pszNoSlot;          // "_07" (EUROPE_3 "_05"): the daily items do not fit
    BOOL        bPageBeforeReward2; // TRUE (CH_POTION_5): page 3 is stored before the status 2
                                    // reward window, FALSE (EUROPE_3) after it
};

template <class TQuest>
class CQPotion5 : public CBasicQuest
{
public:
    explicit CQPotion5(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (CH vf22 0x890C60 / EU 0x891A80): the talk of the NPC.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 55 (CH 0x890930 / EU 0x891750, group Q064): the configuration.
    virtual int SetupConfig();                                              // 55
    // 103 (CH 0x891190 / EU 0x891F50, group Q065; retn 4, this is not read): the three daily
    // items fit (AddItem_EXT test runs) and three slots are free.
    virtual BOOL CanGiveDailyItems(IGObj* pPlayer);                         // 103
    // 104 (CH 0x891260 / EU 0x892020, group Q066; retn 4, this is not read): the three daily
    // items given; FALSE at the first failure.
    virtual BOOL GiveDailyItems(IGObj* pPlayer);                            // 104

protected:
    static const sQPotion5Text& Text()
    {
        return TQuest::s_Text;
    }
};
