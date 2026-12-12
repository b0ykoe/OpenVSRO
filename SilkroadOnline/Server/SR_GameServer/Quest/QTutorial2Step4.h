#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QTutorial2Step3.h"   // QTutorial2::GiveReward / CanPayReward

class IGObj;

// QTutorial2Step4.h (C134): the tutorial step 4 quests QTUTORIAL2_CH_4 and QTUTORIAL2_EU_4. The
// binary has the same code twice (one copy per .obj) with the texts of the quest; slot 66 is
// folded (sub_87F2C0, the step 3 one) and slot 67 is the step 3 reward with the shoulder piece
// instead of the helmet. The rewrite keeps the code once as the template
// CQTutorial2Step4<TQuest> (QTutorial2Step4.inl), instantiated by each quest's .cpp. TQuest
// supplies s_Text (below) and GiveShoulder (the shoulder piece of the gender and armour).

// The texts of a step 4 quest (the CH_4 values in the comments).
struct sQTutorial2Step4Text
{
    const char* pszPreQuest;        // "QTUTORIAL2_CH_3"
    const char* pszNextQuest;       // "QTUTORIAL2_CH_5"
    const char* pszNPC;             // "NPC_CH_SOLDIER_SO1" (EU: "NPC_EU_ADVICE3")
    const char* pszNPC2;            // "NPC_CH_ACCESSORY" (EU: "NPC_EU_ADVICE3")
    const char* pszContents;        // "SN_CON_QTUTORIAL2_CH_4_1"
    const char* pszMonster;         // "MOB_CH_MANGNYANG" (EU: "MOB_EU_MOVOI_CLON")
    const char* pszTitle;           // "SN_NPC_CH_SOLDIER_SO1_QS"
    const char* apszTalk[11];       // [n]: "SN_TALK_QTUTORIAL2_CH_4_<n>" (01 .. 10)
    const char* apszNextTalk[3];    // [n]: "SN_TALK_QTUTORIAL2_CH_5_0<n>" (01, 02)
    BYTE        byCountry;          // the start condition's country (CH 0, EU 1)
};

template <class TQuest>
class CQTutorial2Step4 : public CBasicQuest
{
public:
    explicit CQTutorial2Step4(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22: the talk; CBasicQuest::OnEvent01 without the script function: the accept gives 20
    // HP / MP potions (2 free slots), the accepted page starts the next step, the paid page
    // shows the next step's talk, the reward needs an equipped armour.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 55: the configuration: the previous step, country, level 1, the soldier NPC, the kill
    // mission (20 monsters), the talk texts and the reward (800 exp, 20 HP / MP potions 02).
    virtual int SetupConfig();                                              // 55
    // 66 (sub_87F2C0): QTutorial2::CanPayReward.
    virtual int CanPayQuest(IGObj* pPlayer)                                 // 66
    {
        return QTutorial2::CanPayReward(this, pPlayer);
    }
    // 67: QTutorial2::GiveReward with the shoulder piece.
    virtual int GiveReward(IGObj* pPlayer, IGObj* pNPC)                    // 67
    {
        return QTutorial2::GiveReward(this, pPlayer, pNPC, &TQuest::GiveShoulder);
    }

protected:
    static const sQTutorial2Step4Text& Text()
    {
        return TQuest::s_Text;
    }
};
