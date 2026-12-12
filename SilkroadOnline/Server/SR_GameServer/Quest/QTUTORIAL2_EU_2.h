#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QTUTORIAL2_CH_2.h"

class IGObj;

// QTUTORIAL2_EU_2.h: the quest QTUTORIAL2_EU_2, the European tutorial step 2 (NPC_EU_ADVICE3 /
// NPC_EU_ACCESSORY; the CH_2 code with the EU texts).
//
// C134: derives from CQTUTORIAL2_CH_2 (no members; the folded slots 22 sub_87E0E0, 61
// sub_884A50, 62 sub_87DF40, 63 sub_87DEF0, 70 sub_87F5D0); its own copies 50 (0x884A90), 55
// (0x884780), 58 (0x8849D0) and 85 (0x884B70, calling CQTUTORIAL2_CH_2::TalkDialogMission
// sub_8850D0) are CQTUTORIAL2_CH_2's bodies with the texts below.
class CQTUTORIAL2_EU_2 : public CQTUTORIAL2_CH_2
{
public:
    explicit CQTUTORIAL2_EU_2(const char* pszCodeName)
        : CQTUTORIAL2_CH_2(pszCodeName)
    {
    }

    virtual INT_PTR OnEvent39(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem); // 50
    virtual int SetupConfig();                                              // 55
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85

    // The texts of the quest (QTUTORIAL2_EU_2.cpp).
    static const sQTutorial2Step2Text s_Text;
};

// The global object (0xD2C500; dynamic initializer sub_884710, template Q001).
extern CQTUTORIAL2_EU_2 g_QTUTORIAL2_EU_2;
