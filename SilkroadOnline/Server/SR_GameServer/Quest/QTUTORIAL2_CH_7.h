#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QTUTORIAL2_CH_7.h: the quest QTUTORIAL2_CH_7, a CBasicQuest with the overrides 22, 55 and 70
// (no members of its own). The Chinese tutorial end: NPC_CH_GENARAL only shows the progress
// page; the dialog mission at NPC_CH_SOLDIER_SO1 (the CH_1 texts) completes it, reward 0 exp.
//
// C134: slots 22 (sub_882650) and 70 (sub_888620) are folded with QTUTORIAL2_EU_7 (chunk 137);
// the rewrite keeps them in the base CQTutorial2Step7 (no members; EU_7 derives from it when its
// SetupConfig is ported). CH_7's own slot 55 is 0x8823F0.
class CQTutorial2Step7 : public CBasicQuest
{
public:
    explicit CQTutorial2Step7(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (sub_882650; pNPC, event, the answer kind, player): no mission talk, no script; kind 0
    // shows the progress page, the other kinds close the menu and refresh the spots.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 70 (sub_888620): a ready quest only removes its spots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70
};

class CQTUTORIAL2_CH_7 : public CQTutorial2Step7
{
public:
    explicit CQTUTORIAL2_CH_7(const char* pszCodeName)
        : CQTutorial2Step7(pszCodeName)
    {
    }

    // 55 (0x8823F0): the configuration.
    virtual int SetupConfig();                                              // 55
};

// The global object (0xD2BA10; dynamic initializer sub_882380, template Q001).
extern CQTUTORIAL2_CH_7 g_QTUTORIAL2_CH_7;
