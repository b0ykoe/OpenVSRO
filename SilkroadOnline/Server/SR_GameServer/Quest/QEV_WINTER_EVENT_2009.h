#pragma once
#include <winsock2.h>
#include <windows.h>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "SR_GameServer/Quest/NormalEvent.h"    // CNormalEvent (CEventAType, C136)
#include "SR_GameServer/Quest/BasicQuest.h"     // CBasicQuest (CQuestAType, C141)
#include "SR_GameServer/Quest/SummonScrollEvent.h"  // CSummonScrollEvent (CQEV_GUILD_SUPPORT, C140)

// ---------------------------------------------------------------------------------------------
// The data the quest scripts build for their quests.

// The reward item the scripts put into the item map of the quest (0x28 bytes; filled from a
// RefQuestRewardItemsRow: ItemObjID, dw2C, 1, str30).
struct sQuestRewardItem
{
    // sub_871BF0 (__stdcall): the string is constructed, then the DWORDs zeroed and the string
    // cleared.
    sQuestRewardItem();

    DWORD       m_dwItemObjID;      // +00
    DWORD       m_dw04;             // +04
    DWORD       m_dw08;             // +08 1 when filled
    std::string m_strRentCodeName;  // +0C
};

C_ASSERT(sizeof(sQuestRewardItem) == 0x28);

// The reward item of a reward group (0x44 bytes; filled from a RefQuestRewardItemsRow: str0C,
// dw28, dw2C, ItemObjID, str30).
struct sQuestRewardGroupItem
{
    // sub_871C60 (__stdcall): both strings constructed and cleared, then the DWORDs zeroed.
    sQuestRewardGroupItem();

    std::string m_str00;            // +00
    DWORD       m_dw1C;             // +1C
    DWORD       m_dw20;             // +20
    DWORD       m_dwItemObjID;      // +24
    std::string m_strRentCodeName;  // +28
};

C_ASSERT(sizeof(sQuestRewardGroupItem) == 0x44);

// The reward of a quest (0x3DC bytes, packed; new'd by the quest objects that keep one, e.g.
// CQNO_WC_SOLDIER_SO_1 +0x30, and by the quest script setup sub_8703A0). The constructor is
// sub_869410 (chunk 88), the destructor sub_871CF0 (chunk 120; it frees the items of both maps).
// The scalars come from the _RefQuestReward row of the quest (CQNO_WC_SOLDIER_SO_1::LoadReward).
#pragma pack(push, 1)
struct sQuestReward
{
    typedef std::map<DWORD, sQuestRewardItem*> ItemMap;
    typedef std::map<DWORD, std::vector<sQuestRewardGroupItem*>*> GroupMap;

    // sub_869410 (__stdcall, chunk 88): the string and both maps constructed, the 13 DWORDs
    // zeroed, the string cleared, the BYTEs zeroed, both maps emptied (without freeing), the
    // 0x320 bytes and both DWORD arrays zeroed, +0x3DB zero.
    sQuestReward();
    // sub_871CF0 (__stdcall, chunk 120).
    ~sQuestReward();

    DWORD       m_adw00[8];         // +000
    int         m_nGold;            // +020 dw08 of the row, at most 10000000 when given
    int         m_nExp;             // +024 dw0C
    int         m_nSPExp;           // +028 dw10
    DWORD       m_dwSkillPoint;     // +02C dw14
    int         m_n30;              // +030 n18
    std::string m_strQuestCodeName; // +034
    BYTE        m_by50;             // +050 b38
    BYTE        m_byItemCount;      // +051 b05
    BYTE        m_byType;           // +052 b04: 1 the player's choice (event 60)
    ItemMap     m_mapItem;          // +053
    GroupMap    m_mapGroup;         // +05F element type from the destructor sub_871CF0
    DWORD_PTR   m_aadwSlotItem[10][20]; // +06B the item code names of the 10 reward slots
    DWORD       m_adw38B[10];       // +38B the counts of the reward slots
    DWORD       m_adw3B3[10];       // +3B3 the slot kinds: 1 entry 0, 2 by the weapon type
    BYTE        m_by3DB;            // +3DB b39
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(sQuestReward, m_nGold) == 0x20);
C_ASSERT(FIELD_OFFSET(sQuestReward, m_strQuestCodeName) == 0x34);
C_ASSERT(FIELD_OFFSET(sQuestReward, m_mapItem) == 0x53);
C_ASSERT(FIELD_OFFSET(sQuestReward, m_aadwSlotItem) == 0x6B);
C_ASSERT(FIELD_OFFSET(sQuestReward, m_by3DB) == 0x3DB);
C_ASSERT(sizeof(sQuestReward) == 0x3DC);

// ---------------------------------------------------------------------------------------------
// C126: CGetHaveQuestID (vftable 0xB2AAB4, 6 slots; bases CHaveQuestBase / IHaveQuest per RTTI,
// not declared): the lookups of the quest / event IDs registered at reference objects. The one
// object is 0xC6769C, a .data object holding only the vftable (no constructor; sub_915470,
// chunk 140, hands it to a quest manager slot). The slots do not use this.
class IGObj;

class CGetHaveQuestID
{
public:
    // 0 (vf00 0x8723C0): the event ID is one of g_mapRefObjEventIDs (0xD24E84) at the reference
    // object of pObj's code name. FALSE without the object or its entry.
    virtual BOOL HasEventID(DWORD dwEventID, IGObj* pObj);
    // 1 (vf01 0x872540): every event ID of g_mapRefObjEventIDs at pObj's reference object pushed
    // to pOut. 1; 0 without the object or its entry.
    virtual int GetEventIDs(IGObj* pObj, std::vector<DWORD>* pOut);
    // 2 (vf02 0x8726B0): as slot 0 with g_mapRefObjQuestIDs (0xD25CF4).
    virtual BOOL HasQuestID(DWORD dwQuestID, IGObj* pObj);
    // 3 (vf03 0x872830): as slot 0 with g_mapRefObjItemQuestIDs (0xD26274); for event 21 the
    // third argument is the code name itself, else an object (its code name).
    virtual BOOL HasItemQuestID(DWORD dwQuestID, int nEvent, DWORD_PTR dwSource);
    // 4 (vf04 0x872A40): every quest ID of g_setQuestID7F4 (0xD267F4, the kill-player quests)
    // pushed to pOut; TRUE when pOut is not empty.
    virtual BOOL GetKillPlayerQuestIDs(std::vector<DWORD>* pOut);
    // 5 (vf05 0x872AE0): the quest ID is in g_setQuestIDD74 (0xD26D74, the reputation quests).
    virtual BOOL IsReputationQuest(DWORD dwQuestID);
};

C_ASSERT(sizeof(CGetHaveQuestID) == 4);

// 0xC6769C
extern CGetHaveQuestID g_GetHaveQuestID;

// ---------------------------------------------------------------------------------------------
// CEventAType (vftable 0xB2A854, 46 slots, 0x8E4 bytes; C136): the event object of an event
// script without a C++ class of its own (new'd by its creator, chunk 140). CNormalEvent with
// slot 21 (SetupConfig) = ReturnConst_1_3 (0x5ECFD0, mov eax, 1). Its other slots are
// CNormalEvent's.
class CEventAType : public CNormalEvent
{
public:
    // 0x872220 (__stdcall): CNormalEvent::ctor, then the vftable. The binary's CNormalEvent::ctor
    // takes the code name in edx (CQuestBase::ctor), which CEventAType::ctor does not set: the
    // creator's leftover edx (the caller passes it here).
    explicit CEventAType(const char* pszCodeName);

    // 21 (ReturnConst_1_3 0x5ECFD0): 1.
    virtual int SetupConfig()
    {
        return 1;
    }
};

// CQuestAType (vftable 0xB2A914, 103 slots, 0x574 bytes; C141): the quest object of a quest script
// without a C++ class of its own (new'd by QuestScripts_CreateQuest, sub_916330). CBasicQuest with
// slot 55 (SetupConfig) = ReturnConst_1_3 (0x5ECFD0, mov eax, 1); slot 20 the deleting
// destructor (0x872350, the compiler's).
class CQuestAType : public CBasicQuest
{
public:
    // 0x8722F0 (__stdcall): CBasicQuest::ctor, then the vftable. The code name is the creator's
    // edx (CBasicQuest::ctor takes it there; the caller passes it here).
    explicit CQuestAType(const char* pszCodeName);

    // 55 (ReturnConst_1_3 0x5ECFD0): 1.
    virtual int SetupConfig()
    {
        return 1;
    }
};

// ---------------------------------------------------------------------------------------------
// CQEV_GUILD_SUPPORT (vftable 0xB2AAD4, 34 slots; C140 porter): the summon event 11000, the guild
// support scroll ITEM_ETC_E060526_SUMMON_PARTY_SCROLL_A. A CSummonScrollEvent with slot 21 of its
// own (the other slots are the base's).
class CQEV_GUILD_SUPPORT : public CSummonScrollEvent
{
public:
    // sub_872B30 (the dynamic initializer of 0xD23720): CSummonScrollEvent's constructor, the
    // vftable.
    explicit CQEV_GUILD_SUPPORT(const char* pszCodeName)
        : CSummonScrollEvent(pszCodeName)
    {
    }

    // 21 (vf21 0x872BA0): the ID 11000, thirteen pay items with their ratios, the scroll as the
    // drop item registered (slot 25). TRUE when it was registered.
    virtual int SetupConfig();                                              // 21
};

// The global object (0xD23720; dynamic initializer sub_872B30).
extern CQEV_GUILD_SUPPORT g_QEV_GUILD_SUPPORT;
