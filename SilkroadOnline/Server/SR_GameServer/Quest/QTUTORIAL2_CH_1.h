#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class CMissionBase;
class IGObj;
struct sQuestMission6;

// QTUTORIAL2_CH_1.h: the quest QTUTORIAL2_CH_1 (vftable 0xB2C354, 103 slots), a CBasicQuest
// with the overrides 22, 49, 55, 58, 61, 62, 63, 70 and 85 (no members of its own; the object
// 0xD29EB8, dynamic initializer sub_87C520, template Q001). The Chinese tutorial step 1, only
// for the Chinese characters (a reference object with another country gets
// "SN_TALK_QTUTORIAL2_CH_0_01" and no marks): NPC_CH_GENARAL gives the quest; event 38 with an
// object of type 1.2.2 completes the dialog mission of NPC_CH_SOLDIER_SO1, whose talk pays the
// quest (300 exp) and may start QTUTORIAL2_CH_2 with 1000 gold.
//
// C125: the slots 61, 62 and 63 are the same code as CQTUTORIAL2_EU_1's (identical code
// folding; their addresses lie in QTUTORIAL2_EU_1.cpp's range and they are defined there).
class CQTUTORIAL2_CH_1 : public CBasicQuest
{
public:
    explicit CQTUTORIAL2_CH_1(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (vf22 0x87CCA0): the talk; the country check, then CBasicQuest::OnEvent01's pages
    // without the script function (as CQTUTORIAL2_CH_2's; the accept gives the mission items).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 49 (vf49 0x87CC00): event 38 (the object's ID in pOther): an object of type 1.2.2 marks
    // the dialog mission done and updates the contents.
    virtual INT_PTR OnEvent38(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 49
    // 55 (vf55 0x87C590): the configuration (level 1; the NPCs NPC_CH_GENARAL /
    // NPC_CH_SOLDIER_SO1; one dialog mission; the talk texts) and the reward of 300 exp built
    // here (no LoadReward).
    virtual int SetupConfig();                                              // 55
    // 58 (vf58 0x87C7E0): the event 38 handler, then CBasicQuest::ResumeQuest; with a reward
    // the contents string "SN_CON_QTUTORIAL2_CH_1".
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 61 (sub_882BD0, QTUTORIAL2_EU_1.cpp): the event 38 handler, then CBasicQuest::StartQuest.
    virtual int StartQuest(IGObj* pPlayer);                                 // 61
    // 62 (sub_882B10, QTUTORIAL2_EU_1.cpp): the event 38 handler off, then
    // CBasicQuest::CloseQuest.
    virtual int CloseQuest(IGObj* pPlayer);                                 // 62
    // 63 (sub_882AC0, QTUTORIAL2_EU_1.cpp): a ready quest unregisters the event 38 handler,
    // then CBasicQuest::DropQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
    // 70 (vf70 0x87C860): no marks for another country, else CBasicQuest::UpdateTutorialSpots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70
    // 85 (vf85 0x87D480): the dialog missions (6) of the NPC (sub_87D910); a refused talk may
    // start QTUTORIAL2_CH_2 with 1000 gold.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85

    // sub_87D910 (player in edi, mission in esi; handler, NPC, kind pushed; C134, this .obj):
    // the pages of a dialog mission of the NPC; TRUE when the mission was done.
    static int TalkDialogMission(IGObj* pPlayer, sQuestMission6* pMission, CMissionBase* pHandler,
                                 IGObj* pNPC, int nKind);

protected:
    // The texts of the next tutorial step vf85 starts (CQTUTORIAL2_CH_1 / CQTUTORIAL2_EU_1).
    struct sTutorialTalk
    {
        const char* pszQuest;       // this quest's code name (its achievement count)
        const char* pszNextQuest;   // the next step (status 4: not taken yet)
        const char* pszPaidTalk;    // the menu after the paid dialog mission
        const char* pszNextTalk;    // the menu after the next step was given
    };

    // The bodies CQTUTORIAL2_EU_1 shares with its own texts (C127; the binary has one copy per
    // class): group Q055 (slot 58), group Q056 (slot 49) and the vf85 shape.
    int ResumeTutorial(IGObj* pPlayer, const char* pszContents);
    INT_PTR OnTutorialObject(IGObj* pPlayer, IGObj* pOther, const char* pszContents);
    int TalkTutorialMissions(IGObj* pNPC, int nKind, IGObj* pPlayer, const sTutorialTalk& talk);
};

// The global object (0xD29EB8; dynamic initializer sub_87C520, template Q001).
extern CQTUTORIAL2_CH_1 g_QTUTORIAL2_CH_1;
