#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QTutorial2Step6.h (C133): the tutorial step 6 quests QTUTORIAL2_CH_6 and QTUTORIAL2_EU_6. The
// binary has the same code twice (one copy per quest, groups Q016 / Q058 .. Q061) with the
// texts, the NPC, the armour items and the weapon function of the quest; the slots 61, 62, 63
// and 66 are folded (one body for both vftables). The rewrite keeps the code once as the
// template CQTutorial2Step6<TQuest> (QTutorial2Step6.inl), instantiated by QTUTORIAL2_EU_6.cpp.
// TQuest supplies s_Text (below) and GiveWeapon (the weapon of the equipped weapon type).

// The texts of a step 6 quest (the CH_6 values in the comments).
struct sQTutorial2Step6Text
{
    const char* pszPreQuest;        // "QTUTORIAL2_CH_5"
    BYTE        byCountry;          // the start condition's country (CH 0, EU 1)
    const char* pszNPC;             // "NPC_CH_SOLDIER_SO1" (EU: "NPC_EU_ADVICE3")
    const char* pszContents;        // "SN_CON_QTUTORIAL2_CH_6_1"
    const char* apszMissionTalk[2]; // "SN_TALK_QTUTORIAL2_CH_3_04", "..._CH_6_09" (EU: _6_04, _6_10)
    const char* pszTitle;           // "SN_NPC_CH_SOLDIER_SO1_QS"
    const char* apszTalk[12];       // [n]: "SN_TALK_QTUTORIAL2_CH_6_<nn>" (1 .. 11)
    const char* pszTalkFail;        // m_pszTalkFail: CH "_11", EU "_07"
    BYTE        byClothes;          // GiveArmor: the armour type of the clothes (CH 1, EU 9)
    BYTE        byLight;            // GiveArmor: the light armour type (CH 2, EU 10)
    // GiveArmor: [gender 0 woman / 1 man][clothes / light / heavy][_AA_C / _FA_B].
    const char* apszArmor[2][3][2];
};

template <class TQuest>
class CQTutorial2Step6 : public CBasicQuest
{
public:
    explicit CQTutorial2Step6(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (CH 0x889730 / EU 0x88A970, group Q061): the talk; CBasicQuest::OnEvent01's pages
    // without the script function (as CQTUTORIAL2_CH_2's); the accept needs a free slot and an
    // equipped weapon and gives TQuest::GiveWeapon's weapon; the reward page needs armour worn.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 51 (CH 0x889690 / EU 0x88A690, group Q060): event 40, armour worn: the dialog mission is
    // marked done and the contents updated; the spots of the first NPC.
    virtual INT_PTR OnEvent40(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 51
    // 55 (CH 0x888F40 / EU 0x889E30): the configuration (level 1; one NPC; one dialog mission;
    // the talk texts), then its own reward (1100 exp).
    virtual int SetupConfig();                                              // 55
    // 58 (CH 0x8895D0 / EU 0x88A610, group Q059): the event 40 handler, then
    // CBasicQuest::ResumeQuest; with a reward the contents string.
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 61 (sub_889650, both quests): the event 40 handler, then CBasicQuest::StartQuest.
    virtual int StartQuest(IGObj* pPlayer);                                 // 61
    // 62 (sub_889590, both quests): the event 40 handler off, then CBasicQuest::CloseQuest.
    virtual int CloseQuest(IGObj* pPlayer);                                 // 62
    // 63 (sub_88A5C0, both quests): a ready quest unregisters the event 40 handler, then
    // CBasicQuest::DropQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
    // 66 (sub_88A490, both quests): QuestScript::CanPaySlotReward with the two armour items.
    virtual int CanPayQuest(IGObj* pPlayer);                                // 66
    // 67 (CH 0x8891D0 / EU 0x88A0D0, group Q016): QuestScript::GiveSlotReward with GiveArmor.
    virtual int GiveReward(IGObj* pPlayer, IGObj* pNPC);                   // 67

    // CH sub_8893E0 / EU sub_88A2E0 (result in edi, player in esi; group Q058): the armour pair
    // (_AA_C and _FA_B) of the player's gender (147: 1 man, 0 woman) and armour type (146:
    // byClothes, byLight, else heavy) given; another gender gives nothing. TRUE when the WORD
    // result is 1.
    static BOOL GiveArmor(DWORD* pdwResult, IGObj* pPlayer);

protected:
    static const sQTutorial2Step6Text& Text()
    {
        return TQuest::s_Text;
    }
};
