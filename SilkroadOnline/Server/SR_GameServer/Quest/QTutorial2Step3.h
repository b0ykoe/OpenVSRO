#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class CMissionBase;
class IGObj;
struct sQuestMission6;

// QTutorial2Step3.h (C130): the tutorial step 3 quests QTUTORIAL2_CH_3 and QTUTORIAL2_EU_3. The
// binary has the same code twice (one copy per .obj) with the texts of the quest; the slots 61,
// 62, 63 and 66 are folded (one body for both vftables). The rewrite keeps the code once as the
// template CQTutorial2Step3<TQuest> (QTutorial2Step3.inl), instantiated by each quest's .cpp.
// TQuest supplies s_Text (below) and GiveHelmet (the helmet of the race, gender and armour).

// The texts of a step 3 quest (the CH_3 values in the comments).
struct sQTutorial2Step3Text
{
    const char* pszCodeName;        // "QTUTORIAL2_CH_3"
    const char* pszPreQuest;        // "QTUTORIAL2_CH_2"
    const char* pszNextQuest;       // "QTUTORIAL2_CH_4"
    const char* pszNecklace;        // "ITEM_CH_NECKLACE_01_A"
    const char* pszContents;        // "SN_CON_QTUTORIAL2_CH_3"
    const char* pszFirstNPC;        // "NPC_CH_ACCESSORY"
    const char* pszSecondNPC;       // "NPC_CH_SOLDIER_SO1" (EU: "NPC_EU_ADVICE3")
    const char* pszFirstTitle;      // "SN_NPC_CH_ACCESSORY_QS"
    const char* pszSecondTitle;     // "SN_NPC_CH_SOLDIER_SO1_QS"
    const char* apszTalk[10];       // [n]: "SN_TALK_QTUTORIAL2_CH_3_0<n>" (the used ones)
    const char* apszNextTalk[11];   // [n]: "SN_TALK_QTUTORIAL2_CH_4_<n>" (the used ones)
    BYTE        byCountry;          // the start condition's country (CH 0, EU 1)
};

// The reward code the step 3 and step 4 quests share (C134: the binary has one copy per quest
// that differs only in the armour piece; QTUTORIAL2_CH_3.cpp).
namespace QTutorial2
{
// The armour piece of the quest (GiveHelmet / GiveShoulder: player, WORD result in *pdwResult).
typedef BOOL (*PFN_GIVE_ARMOR)(DWORD* pdwResult, IGObj* pPlayer);

// slot 67: the reward slot items (pay step 1 only), the armour piece, exp / SP, gold, the
// inventory expansion; logged 204. 1 without a reward, 0 when an item does not fit.
int GiveReward(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pNPC, PFN_GIVE_ARMOR pfnGiveArmor);

// sub_87F2C0 (slot 66): the reward slots can be given (test flag) and the inventory has a free
// slot per given item plus one (the armour piece).
int CanPayReward(CBasicQuest* pQuest, IGObj* pPlayer);
}  // namespace QTutorial2

template <class TQuest>
class CQTutorial2Step3 : public CBasicQuest
{
public:
    explicit CQTutorial2Step3(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22: the talk; CBasicQuest::OnEvent01 without the script function, with the necklace
    // given on the accept and the spots refreshed on most paths.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 52: event 12, the necklace picked up: the dialog mission of the second NPC is marked done
    // and the contents updated.
    virtual INT_PTR OnEvent12(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem); // 52
    // 55: the configuration (C130).
    virtual int SetupConfig();                                              // 55
    // 58: the event 12 handler, then CBasicQuest::ResumeQuest; with a reward the contents string.
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 61 (sub_87F4B0): the event 12 handler, then CBasicQuest::StartQuest.
    virtual int StartQuest(IGObj* pPlayer);                                 // 61
    // 62 (sub_87F3F0): the event 12 handler off, then CBasicQuest::CloseQuest.
    virtual int CloseQuest(IGObj* pPlayer);                                 // 62
    // 63 (sub_885A90): a ready quest unregisters the event 12 handler, then
    // CBasicQuest::DropQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
    // 66 (sub_87F2C0): the reward slots can be given (test flag) and the inventory has a free
    // slot per given item plus one (the helmet).
    virtual int CanPayQuest(IGObj* pPlayer);                                // 66
    // 67: the reward: the item slots, the helmet, exp / SP, gold, the inventory expansion;
    // logged 204.
    virtual int GiveReward(IGObj* pPlayer, IGObj* pNPC);                   // 67
    // 70 (sub_87F5D0, C125): CBasicQuest::UpdateTutorialSpots (QTUTORIAL2_CH_3.cpp).
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC)                   // 70
    {
        return UpdateTutorialSpots(pPlayer, pNPC);
    }
    // 85: the dialog missions (6) of the NPC (TalkDialogMission); a refused talk may start the
    // next step with 20 HP / MP potions.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85

    // (player in edi, mission in esi; quest, handler, NPC, kind pushed): the pages of a dialog
    // mission (6) of the NPC: kind 0 opens it (the talk pages of the mission, or the reward page
    // when the mission has none), kind 2 turns the pages (40), and page 10 marks the mission
    // done (TRUE). 0 otherwise.
    static int TalkDialogMission(IGObj* pPlayer, sQuestMission6* pMission, TQuest* pQuest,
                                 CMissionBase* pHandler, IGObj* pNPC, int nKind);

protected:
    static const sQTutorial2Step3Text& Text()
    {
        return TQuest::s_Text;
    }
};
