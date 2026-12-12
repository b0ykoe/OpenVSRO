#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QTutorial2Step5.h (C134): the tutorial step 5 quests QTUTORIAL2_CH_5 (and QTUTORIAL2_EU_5,
// chunk 136: the same slots 22 / 55 with its texts, slot 24 folded). The rewrite keeps the code
// once as the template CQTutorial2Step5<TQuest> (QTutorial2Step5.inl), instantiated by each
// quest's .cpp. TQuest supplies s_Text and GiveWeapon (the weapon of the equipped weapon type).
// EU_5's slot 22 calls its weapon function (sub_88A730) twice, around the next quest's ID
// lookup (C136, checked in the asm: BUG(GS-3930)); TQuest::GiveWeaponAgain is the second call
// (none for CH_5).

// The texts of a step 5 quest (the CH_5 values in the comments).
struct sQTutorial2Step5Text
{
    const char* pszPreQuest;        // "QTUTORIAL2_CH_4"
    const char* pszNextQuest;       // "QTUTORIAL2_CH_6"
    const char* pszNPC;             // "NPC_CH_SOLDIER_SO1" (also the NPC2 entry)
    const char* pszContents;        // "SN_CON_QTUTORIAL2_CH_5"
    const char* pszMonster;         // "MOB_CH_GYO_CLON"
    const char* pszTitle;           // "SN_NPC_CH_SOLDIER_SO1_QS"
    const char* apszTalk[9];        // [n]: "SN_TALK_QTUTORIAL2_CH_5_0<n>" (01 .. 08)
    const char* apszNextTalk[10];   // [n]: "SN_TALK_QTUTORIAL2_CH_6_0<n>" (01, 02, 07, 09)
    BYTE        byCountry;          // the start condition's country (CH 0, EU 1)
};

template <class TQuest>
class CQTutorial2Step5 : public CBasicQuest
{
public:
    explicit CQTutorial2Step5(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22: the talk; CBasicQuest::OnEvent01 without the script function: the accepted page
    // (status 4, page 3) gives the weapon of the equipped weapon type and starts the next step;
    // a paid quest shows the next step's "_01" page.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (sub_8818F0, folded with EU_5): CBasicQuest::OnEvent04 that counts only in body mode 1.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 24
    // 55: the configuration: the previous step, country, level 1, the soldier NPC, the kill
    // mission (1 monster), the talk texts, the reward from the tables (LoadReward).
    virtual int SetupConfig();                                              // 55

    // The weapon given again after the next quest's ID lookup: none here (CH_5); EU_5 hides it.
    static INT_PTR GiveWeaponAgain(IGObj* /*pPlayer*/)
    {
        return 0;
    }

protected:
    static const sQTutorial2Step5Text& Text()
    {
        return TQuest::s_Text;
    }
};
