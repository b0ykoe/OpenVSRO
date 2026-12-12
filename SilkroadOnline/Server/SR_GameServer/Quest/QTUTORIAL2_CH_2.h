#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class CMissionBase;
class IGObj;
struct sQuestMission6;

// The texts of a step 2 quest (C134; the CH_2 values in the comments).
struct sQTutorial2Step2Text
{
    const char* pszCodeName;        // "QTUTORIAL2_CH_2"
    const char* pszPreQuest;        // "QTUTORIAL2_CH_1"
    const char* pszNextQuest;       // "QTUTORIAL2_CH_3"
    const char* pszNecklace;        // "ITEM_CH_NECKLACE_01_A"
    const char* pszContents;        // "SN_CON_QTUTORIAL2_CH_2"
    const char* pszFirstNPC;        // "NPC_CH_SOLDIER_SO1" (EU: "NPC_EU_ADVICE3")
    const char* pszSecondNPC;       // "NPC_CH_ACCESSORY"
    const char* pszFirstTitle;      // "SN_NPC_CH_SOLDIER_SO1_QS"
    const char* pszSecondTitle;     // "SN_NPC_CH_ACCESSORY_QS"
    const char* apszTalk[10];       // [n]: "SN_TALK_QTUTORIAL2_CH_2_0<n>" (the used ones)
    const char* apszNextTalk[7];    // [n]: "SN_TALK_QTUTORIAL2_CH_3_0<n>" (01, 02, 06)
    BYTE        byCountry;          // the start condition's country (CH 0, EU 1)
};

// QTUTORIAL2_CH_2.h: the quest QTUTORIAL2_CH_2 (vftable 0xB2C4F4, 103 slots), a CBasicQuest
// with the overrides 22, 50, 55, 58, 61, 62, 63, 70 and 85 (no members of its own; the object
// 0xD2A430, dynamic initializer sub_87DC30, template Q001). The Chinese tutorial step 2 (after
// QTUTORIAL2_CH_1): NPC_CH_SOLDIER_SO1 gives the quest and 1000 gold; using the HP potion
// ITEM_ETC_HP_POTION_01 (event 39) completes the dialog mission of NPC_CH_ACCESSORY, whose
// talk takes one potion, pays the quest and may start QTUTORIAL2_CH_3 with its necklace.
//
// C125: the slots 22, 61, 62 and 63 are the same code as CQTUTORIAL2_EU_2's (identical code
// folding; 61 lies in QTUTORIAL2_EU_2.cpp's range and is defined there). C134: EU_2 derives
// from this class (no members) for the folded slots; the per-quest copies 50 / 55 / 58 / 85
// take their texts from a sQTutorial2Step2Text (the *Text members). Slot 70 is CBasicQuest::UpdateTutorialSpots (sub_87F5D0, shared with
// CH_3 / EU_2 / EU_3).
class CQTUTORIAL2_CH_2 : public CBasicQuest
{
public:
    explicit CQTUTORIAL2_CH_2(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (sub_87E0E0): the talk; CBasicQuest::OnEvent01's pages without the script function
    // (as CQTUTORIAL2_CH_3's), the accept gives 1000 gold.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 50 (vf50 0x87E000): event 39, the HP potion used: the dialog mission is marked done and
    // the contents updated; the spots of NPC_CH_ACCESSORY.
    virtual INT_PTR OnEvent39(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem); // 50
    // 55 (vf55 0x87DCA0): the configuration (after QTUTORIAL2_CH_1; level 1; the NPCs
    // NPC_CH_SOLDIER_SO1 / NPC_CH_ACCESSORY; one dialog mission; the talk texts), then the
    // reward (slot 95).
    virtual int SetupConfig();                                              // 55
    // 58 (vf58 0x87DF80): the event 39 handler, then CBasicQuest::ResumeQuest; with a reward
    // the contents string "SN_CON_QTUTORIAL2_CH_2".
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 61 (sub_884A50, QTUTORIAL2_EU_2.cpp): the event 39 handler, then CBasicQuest::StartQuest.
    virtual int StartQuest(IGObj* pPlayer);                                 // 61
    // 62 (sub_87DF40): the event 39 handler off, then CBasicQuest::CloseQuest.
    virtual int CloseQuest(IGObj* pPlayer);                                 // 62
    // 63 (sub_87DEF0): a ready quest unregisters the event 39 handler, then
    // CBasicQuest::DropQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
    // 70 (sub_87F5D0): CBasicQuest::UpdateTutorialSpots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC)                   // 70
    {
        return UpdateTutorialSpots(pPlayer, pNPC);
    }
    // 85 (vf85 0x87E6F0): the dialog missions (6) of the NPC (sub_8850D0); a mission paid at
    // once takes an HP potion; a refused talk may start QTUTORIAL2_CH_3 with its necklace.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85

    // sub_8850D0 (player in edi, mission in esi; quest, handler, NPC, kind pushed; C134,
    // QTUTORIAL2_EU_2.cpp, the slot 85 helper of CH_2 / EU_2): the pages of a dialog
    // mission of the NPC; TRUE when the mission was done on page 10 (as
    // CQTUTORIAL2_CH_3::TalkDialogMission).
    static int TalkDialogMission(IGObj* pPlayer, sQuestMission6* pMission, CQTUTORIAL2_CH_2* pQuest,
                                 CMissionBase* pHandler, IGObj* pNPC, int nKind);

    // The texts of the quest (QTUTORIAL2_CH_2.cpp).
    static const sQTutorial2Step2Text s_Text;

protected:
    // The bodies of the slots 55, 58, 50 and 85 with the texts of the quest (C134).
    int SetupConfigText(const sQTutorial2Step2Text& T);
    int ResumeQuestText(IGObj* pPlayer, const sQTutorial2Step2Text& T);
    INT_PTR OnEvent39Text(IGObj* pPlayer, IGObj* pItem, const sQTutorial2Step2Text& T);
    int OnMissionTalkText(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer,
                          const sQTutorial2Step2Text& T);
};

// The global object (0xD2A430; dynamic initializer sub_87DC30, template Q001).
extern CQTUTORIAL2_CH_2 g_QTUTORIAL2_CH_2;
