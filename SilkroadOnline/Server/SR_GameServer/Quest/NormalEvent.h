#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "SR_GameServer/Quest/QuestBase.h"
#include "SR_GameServer/GObjPC.h"

class CGObjChar;

class CReferenceData;

class IGObj;

struct RefEventRewardItemsRow;

namespace Quest { class CGameServer; }

// NormalEvent.h: CNormalEvent (vftable 0xB3F29C, 46 slots, 0x8E4 bytes), the event object of the
// event scripts (base of CEventAType and the CQEV_* events; static objects such as 0xD23CB0).
// Its script (chunk 74) fills the pay items, the drop items, the NPCs and the reward; the event
// raises of the quest manager reach the handler slots 36 .. 45 through RaiseEvent.

// The reward item of an event (0x2C bytes, new'd by LoadReward from the _RefEventRewardItems row
// of the item).
struct sEventRewardItem
{
    // sub_92DB00 (__stdcall): the string, the float, the DWORDs, then the string cleared.
    sEventRewardItem();
    // The destructor (sub_92DD60, the string only; eax 0) is the compiler's.

    DWORD       m_dwRefItemID;      // +00 ItemObjID
    DWORD       m_dwCount;          // +04 the row's dw08
    DWORD       m_bSelected;        // +08 chosen for the player (PickRandomReward / event 60)
    float       m_fRatio;           // +0C the row's f0C, percent
    std::string m_strRentCodeName;  // +10
};

C_ASSERT(FIELD_OFFSET(sEventRewardItem, m_strRentCodeName) == 0x10);

C_ASSERT(sizeof(sEventRewardItem) == 0x2C);

// The reward of an event (0x20 bytes at +0x4C0, from the _RefEventReward row of the event).
struct sEventReward
{
    typedef std::map<DWORD, sEventRewardItem*> ItemMap;

    // sub_92DB70 (__stdcall): the map, then Clear.
    sEventReward();
    // sub_92DBD0 (__stdcall): the items freed, the map emptied (see the bug there).
    ~sEventReward();
    // sub_92DCC0 (object in eax): the values zero, the map emptied (without freeing the items).
    void Clear();

    int         m_nGold;            // +00 dw08
    int         m_nExp;             // +04 dw0C
    int         m_nSPExp;           // +08 dw10
    int         m_nSkillPoint;      // +0C dw14
    BYTE        m_byHwanLevel;      // +10 b18
    BYTE        m_byInventoryExpand;// +11 b19
    BYTE        m_byItemCount;      // +12 b05
    BYTE        m_byType;           // +13 b04: 0 every item, 1 the player's choice (event 60),
                                    //          2 one random item
    ItemMap     m_mapItem;          // +14 by ItemObjID
};

C_ASSERT(FIELD_OFFSET(sEventReward, m_byType) == 0x13);

C_ASSERT(FIELD_OFFSET(sEventReward, m_mapItem) == 0x14);

C_ASSERT(sizeof(sEventReward) == 0x20);

// The 4-byte member +0x30 of an event (twin of the quest manager's CQuestScriptHost). Its
// constructor only touches globals; the original never writes the member itself.
struct CEventScriptHost
{
    // sub_9307A0 (object pushed, ret 4; eax = the object): the event script state opened, the
    // script functions registered (sub_933210), then the event script data 0xC82780 set to 0 and
    // made again (operator new 0x3804, CQuestScriptData ctor; NULL when new fails).
    // BUG(GS-2030): every event constructor makes a new data object; the previous one leaks.
    CEventScriptHost();

    DWORD   m_dw00;
};

C_ASSERT(sizeof(CEventScriptHost) == 4);

class CNormalEvent : public CQuestBase
{
public:
    // CNormalEvent::ctor (0x92DDD0, C130; the name in edx, the object pushed): the members, then
    // a new Lua state for the event scripts (g_EventScriptState.OpenLibState) and the reward
    // cleared.
    explicit CNormalEvent(const char* pszCodeName);
    // CNormalEvent::dtor (0x92DF00, C130): g_EventScriptState.Close(), then the members; slot 20
    // is the scalar deleting destructor (CNormalEvent::vf20 0x92DEE0).
    virtual ~CNormalEvent();                                                // 20

    // 2 (vf02 0x92E800)
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x92F460)
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x92E700)
    virtual int Slot04();
    // 16 (vf16 0x92E970): the first handler of the NPC dwObj (its index in m_vecNPC).
    // Returns the index * 32.
    virtual int Slot16(DWORD dwValue, DWORD dwObj);
    // 17 (vf17 0x92E380)
    virtual int Slot17();
    // 18 (vf18 0x92E540, C130): the event set up from its script function pszScript (run by
    // InsertScriptData): the flags, the script data copied, the pay items checked, the NPCs,
    // the cumulative ratios and the first drop item.
    virtual int Slot18(const char* pszScript);

    // 21: pure here; the set-up of the derived event (CEventAType: return 1).
    virtual int SetupConfig() = 0;                                          // 21
    // 22 (0x529760, mov eax, 1 / ret 0xC), 23 (0x677A00, ret 4), 24 (0x9856E0, ret 8).
    virtual int Slot22(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3)
    {
        return 1;
    }
    virtual int Slot23(DWORD dwArg1)
    {
        return 1;
    }
    virtual int Slot24(DWORD dwArg1, DWORD dwArg2)
    {
        return 1;
    }
    // 25 (vf25 0x92F130)
    virtual int GiveEventItems(IGObj* pObj);
    // 26 (vf26 0x92EE90)
    virtual int GiveReward(IGObj* pObj, IGObj* pSource);
    // 27 (vf27 0x92E9A0; the code of 0x926B20, CQuestBase::RegisterAtRefObj): the event is
    // registered at the reference object of the drop item code name.
    virtual int CheckItemCodeName(const char* pszCodeName);
    // 28 (vf28 0x92F740)
    virtual int SetupNPCs();
    // 29 (nullsub_6 0x92F270, ret 0x10): eax is not set; 0 here.
    virtual INT_PTR OnEvent29(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
    {
        return 0;
    }
    // 30 (vf30 0x92EB60, C130): the talk of the event NPC (event 1 with m_nEvent01Mode 0).
    virtual INT_PTR OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);
    // 31 (vf31 0x92F880)
    virtual int LoadReward(DWORD dwEventID);
    // 32 (vf32 0x92FB20)
    virtual int PickRandomReward();
    // 33 (vf33 0x92FBE0)
    virtual int HasRewardSlots(IGObj* pObj);
    // 34 (sub_929540, chunk 97; folded with CBasicQuest slot 100, does not use the object): the
    // items of the code name taken from the player.
    virtual int TakeItems(IGObj* pObj, const char* pszCodeName, int nCount);
    // 35 (vf35 0x92FCB0)
    virtual int ClearRewardSelection();
    // 36 .. 45: the handlers of the events 1, 4, 6, 9, 11, 15, 21, 20, 28 and 60 (RaiseEvent's
    // arguments). The ones without a body here are nullsub_6 (eax not set; 0 here).
    virtual INT_PTR OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 36 vf36
    virtual INT_PTR OnEvent04(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 37 vf37
    virtual INT_PTR OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 38 vf38
    virtual INT_PTR OnEvent09(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 39
    {
        return 0;
    }
    // 40 (vf40 0x92F280, C130): the talk menu item of the event enabled for the object (or
    // the script function GET_AVAILABLE_INTERACTION run).
    virtual int OnEvent11(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 40 vf40
    virtual INT_PTR OnEvent15(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 41
    {
        return 0;
    }
    virtual int OnEvent21(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 42
    {
        return 0;
    }
    virtual int OnEvent20(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 43
    {
        return 0;
    }
    virtual int OnEvent28(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 44
    {
        return 0;
    }
    virtual INT_PTR OnEvent60(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 45 vf45

    // sub_92E360 (index in eax, event in ecx): the first handler of the NPC of the index.
    DWORD_PTR GetNPCHandler(int nIndex)
    {
        return m_aadwNPCHandler[nIndex][0];
    }
    // sub_92E370 (event in eax, index in edx, value in ecx): DWORD nIndex of the handler table
    // (4-byte steps, unlike GetNPCHandler). Returns the event.
    CNormalEvent* SetHandlerValue(int nIndex, DWORD_PTR dwValue)
    {
        (&m_aadwNPCHandler[0][0])[nIndex] = dwValue;
        return this;
    }
    // sub_92F720 (event in eax, index in ecx): +0x878 DWORD of the index.
    DWORD_PTR GetValue878(int nIndex)
    {
        return m_adw878[nIndex];
    }
    // sub_92F730 (event in eax, index in ecx): the pay item code name of the index.
    const char* GetPayItem(int nIndex)
    {
        return m_apszPayItem[nIndex];
    }
    // sub_92F6D0 (event in edx, NPC in ebx): the index of the NPC in m_vecNPC, its size when it
    // is not there.
    int FindNPCIndex(DWORD_PTR dwNPC);
    // sub_92F500 (event in edx): the cumulative ratios of the pay items. Returns the address of
    // the last one written.
    float* BuildCumulativeRatios();
    // sub_92F540 (event in edi, player in ebx): a random pay item index by the event's rule.
    int PickPayItemIndex(IGObj* pPlayer);
    // sub_92FD10 (event in ecx, source in edx, player pushed): GiveReward == 1.
    BOOL GiveRewardOk(IGObj* pSource, IGObj* pObj);
    // sub_92DFD0 (event in ecx, name in edx): the script function "<name>()" run in the event
    // scripts' state (the script files loaded first), then the event script data copied into
    // the event. 1; 0 (logged or a message box, asserted) when the script fails.
    int InsertScriptData(const char* pszScript);
    // The pay item check of slots 17 / 18 (the same code in both): every pay item code name
    // must name a reference object and have a count (when counts were given). 1, else 0
    // (asserted and logged).
    int CheckPayItems();

    CEventScriptHost m_ScriptHost;          // +030
    const char*     m_apszMenu[100];        // +034 the menu texts of the NPCs, 10 per NPC
                                            //      (InsertScriptData: [10 * n + k] is the
                                            //      script data's m_aapszMenu[n][k])
    const char*     m_apszFunction[10];     // +1C4 the script functions (as the script data's)
    int             m_nFunctionCount;       // +1EC
    DWORD_PTR       m_dwTalkMenuItem;       // +1F0
    const char*     m_apszNPCCodeName[5];   // +1F4 [0]: the NPCs SetupNPCs uses
    BYTE            m_ab208[0x14];          // +208
    DWORD_PTR       m_aadwNPCHandler[5][8]; // +21C per NPC: the handlers of the events 1, 11
                                            //       and 60, then free DWORDs
    const char*     m_pszTalk;              // +2BC "SN_TALK_COMMON_OK"
    int             m_nPayItemCount;        // +2C0
    std::vector<int> m_vecPayItemCount;     // +2C4 -1: an item without a count
    int             m_nRatioCount;          // +2D4
    int             m_nDropItemCount2;      // +2D8 the script's drop item count (slot 18
                                            //      checks the first drop item only with it)
    int             m_nDropItemCount;       // +2DC 1
    float           m_afCumRatio[100];      // +2E0
    float           m_afDropRatio[20];      // +470
    sEventReward    m_Reward;               // +4C0
    float           m_afRatio[100];         // +4E0
    const char*     m_apszPayItem[100];     // +670
    const char*     m_apszDropItem[20];     // +800
    union
    {
        const char* m_apszMenu0[10];        // +850 the menu texts of the first NPC
                                            //      (InsertScriptData)
        struct
        {
            DWORD_PTR   m_dwTalkMenuTitle;  // +850 [0] EVENT_MENUSTRING_GREETING
            const char* m_psz854;           // +854 [1] EVENT_MENUSTRING_NOT_ACHIEVED
            const char* m_psz858;           // +858 [2] EVENT_MENUSTRING_INVENTORY_FULL
            const char* m_psz85C;           // +85C [3] EVENT_MENUSTRING_ACHIEVED
            DWORD       m_dw860;            // +860 [4]
            const char* m_psz864;           // +864 [5] EVENT_MENUSTRING_REQUEST_ACCEPT_QUEST
            DWORD       m_adw868[4];        // +868 [6 .. 9]
        };
    };
    DWORD_PTR       m_adw878[20];           // +878 [0 .. 5]: the menu answers (SetEventTwo;
                                            //      the texts as DWORDs, ShowMenu gets &[0])
    std::vector<CGObjChar*> m_vecNPC;       // +8C8
    int             m_nEvent01Mode;         // +8D8 1: event 1 goes to slot 29, else slot 30
    DWORD           m_dw8DC;                // +8DC 1: the reward of the reference data
                                            //      (GiveReward), else the pay items
    WORD            m_w8E0;                 // +8E0 1
    WORD            m_w8E2;                 // +8E2 1
};

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_apszFunction) == 0x1C4);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_nFunctionCount) == 0x1EC);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_apszNPCCodeName) == 0x1F4);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_psz864) == 0x864);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_aadwNPCHandler) == 0x21C);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_pszTalk) == 0x2BC);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_vecPayItemCount) == 0x2C4);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_nDropItemCount) == 0x2DC);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_afDropRatio) == 0x470);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_Reward) == 0x4C0);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_afRatio) == 0x4E0);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_apszPayItem) == 0x670);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_apszDropItem) == 0x800);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_adw878) == 0x878);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_vecNPC) == 0x8C8);

C_ASSERT(FIELD_OFFSET(CNormalEvent, m_nEvent01Mode) == 0x8D8);

C_ASSERT(sizeof(CNormalEvent) == 0x8E4);

// 0xC8277C: the quest game server the event scripts use (a copy of g_pQuestGameServer, set by
// sub_915470).
extern Quest::CGameServer* g_pEventGameServer;

// 0xC82784: the quest game server sub_916430 (the event list, a later chunk) stores; the log of
// LuaGiveEventPoint_EXP_Gold goes through it (C130).
extern Quest::CGameServer* g_pEventListGameServer;

// sub_930820 (__cdecl; chunk 60): every "./Script/VIETNAM/*.sct" file is run in the event
// scripts' state 0xD67548 (CScriptState::DoFile); a file that fails asserts and returns 0. 1
// otherwise. The same code as QuestScript_LoadFiles (sub_869B60).
int EventScript_LoadFiles();

// 0xD6D580: the 1 KB text of RaiseEvent's "UNHANDLED QUEST EVENT" message.
extern char g_szQuestDebugText[0x400];


class IGObj;

// QuestScriptData.h: CQuestScriptData (0x3804 bytes), the data the script functions of the quest
// and event scripts fill and read while a script runs. Two objects exist: 0xC826F4 for the quest
// scripts (made by the quest manager's script host, sub_869AE0) and 0xC82780 for the event
// scripts (made again by every CNormalEvent constructor, sub_9307A0). Members nobody reads yet
// keep neutral names; their users come with chunks 42 / 74.

// A list of names of the script data (0x28 bytes). The two lists are separate types in the
// binary (one compiler constructor / destructor each: sub_92D170 / sub_92D1D0 for +0x3788 and
// sub_92D270 / sub_92D2D0 for +0x37B0); the constructor zeroes the vectors only.
template <int TAG>
struct sQuestScriptListT
{
    DWORD                       m_dw00;     // +00 not set by the constructor
    int                         m_nCount;   // +04 the names the script listed
    std::vector<std::string>    m_vecName;  // +08
    std::vector<std::string>    m_vec18;    // +18
};

typedef sQuestScriptListT<0> sQuestScriptListA;   // +0x3788

typedef sQuestScriptListT<1> sQuestScriptListB;   // +0x37B0 the quest list ("QUEST_LIST()")

C_ASSERT(FIELD_OFFSET(sQuestScriptListA, m_vecName) == 0x08);

C_ASSERT(sizeof(sQuestScriptListA) == 0x28);

// An achieved item of LuaSetAchievedItem (0x50 bytes; only the code name is written).
struct sQuestScriptAchievedItem
{
    const char*                 m_pszCodeName;      // +00
    BYTE                        m_ab04[0x4C];       // +04 not written
};

// The block +0x7A8 of the script data (0x2FE0 bytes). Its constructor (sub_92CEC0) and destructor
// (sub_92CFA0) are the compiler's: the string, the five vectors and the map.
struct sQuestScriptBlock
{
    DWORD_PTR                   m_adwNPCHandler[8]; // +0000 the quest's NPC handlers (C63x)
    // C124: the members between +0x20 and +0x2F74 are the ones the quest script functions
    // (QuestBase.cpp, "Lua...") write and CBasicQuest::BuildMissions (sub_929660) copies
    // into the quest. The per-mission arrays are indexed by the script's mission index (0 .. 7).
    // "LuaInsertQuestFunctionStringList": CONVERSATION_SINGLE, ABORTQUEST, ENDQUEST,
    // RESTARTQUEST, STARTQUEST, UNIQUE_DEAD (QUEST_SCRIPT_*); the quest copies all ten.
    const char*                 m_apszScriptFunc[10]; // +0020
    int                         m_nScriptFuncCount; // +0048
    int                         m_nMissionCount;    // +004C "LuaSetMissionDataSize"
    std::string                 m_str50;            // +0050
    DWORD                       m_dwQuestID;        // +006C the quest the script runs for
    BYTE                        m_ab70[0x08];       // +0070
    int                         m_nMinLevel;        // +0078 LuaSetStartCodition (last argument)
    BYTE                        m_ab7C;             // +007C
    BYTE                        m_byAchievementLimit; // +007D -> quest +0x2D
    BYTE                        m_byDivideType;     // +007E -> quest +0x2E
    BYTE                        m_ab7F;             // +007F
    int                         m_nAchievedItemCount; // +0080 LuaSetAchievedItem
    const char*                 m_apszNPC[5];       // +0084 LuaQuestInsertNpc -> quest +0x30
    int                         m_nNPCCount;        // +0098
    int                         m_nMenuNPC;         // +009C the NPC InsertQuestMenuStringList fills
    DWORD                       m_dwFlags;          // +00A0 the flags of the quest being set up
    int                         m_nRepeatMax;       // +00A4 LuaStartDayLimit -> condition +0C
    BYTE                        m_abA8[0x08];       // +00A8
    int                         m_nTimeLimit;       // +00B0 LuaSetLimitTimeStartCondition
    BYTE                        m_byOtherStart;     // +00B4 LuaSetOtherStartCondition
    BYTE                        m_byDifferentString; // +00B5 LuaSetDifferentString
    BYTE                        m_abB6[2];          // +00B6
    BYTE                        m_byJob;            // +00B8 LuaSetJobTypeStartCondition
    BYTE                        m_bJobEqual;        // +00B9
    BYTE                        m_abBA[2];          // +00BA
    DWORD                       m_dwBC;             // +00BC -> quest +0x304 (no setter in C124)
    BYTE                        m_abC0[4];          // +00C0
    DWORD                       m_dwPartyLevel;     // +00C4 LuaSetStartCodition
    BYTE                        m_byCountry;        // +00C8 LuaSetRaceStartCodition
    BYTE                        m_abC9[3];          // +00C9
    DWORD                       m_dwStartMethod;    // +00CC LuaSetStartMethod -> NPC list +00
    int                         m_nNPCHandlerCount; // +00D0 the entries of m_adwNPCHandler (the
                                                    //       start NPCs of LuaSetStartMethod)
    const char*                 m_apszStartNPC[8];  // +00D4
    BYTE                        m_abF4[0x24];       // +00F4
    int                         m_nAchievedItem118; // +0118 LuaSetAchievedItem argument 4
    int                         m_nAchievedItem11C; // +011C argument 2
    int                         m_nAchievedItem120; // +0120 argument 3
    int                         m_nAchievedPoint;   // +0124 LuaSetAchievedPoint
    const char*                 m_pszAchievedPoint; // +0128
    int                         m_nHwanLevel;       // +012C LuaSetHwanLevel
    int                         m_nSkillPoint;      // +0130 LuaSetAchievedSkillPont
    sQuestScriptAchievedItem    m_aAchievedItem[10]; // +0134
    int                         m_anAchievedItemB[10]; // +0454
    int                         m_anAchievedItemA[10]; // +047C
    BYTE                        m_ab4A4;            // +04A4
    BYTE                        m_abyMissionIndex[8]; // +04A5 the mission's index (the head +08)
    BYTE                        m_ab4AD[3];         // +04AD
    int                         m_anMissionKind[8]; // +04B0 QUEST_MISSION_*
    const char*                 m_apszContents[8];  // +04D0 the head +0D
    const char*                 m_apszDeliverNPC[8]; // +04F0 kind 3 +15
    int                         m_anDeliverCount[8]; // +0510 kind 3 +19
    int                         m_aanDeliverCount[8][10]; // +0530 kind 3 +1A
    const char*                 m_aapszDeliverItem[8][10]; // +0670 kind 3 +42
    BYTE                        m_aabyKillPlayer[8][10]; // +07B0 kind 12 +1E
    int                         m_anKillPlayerCount[8]; // +0800 kind 12 +1D (a BYTE)
    int                         m_anKillPlayer820[8]; // +0820 kind 12 +19 (a BYTE)
    DWORD                       m_adwKillPlayerFlags[8]; // +0840 kind 12 +15
    int                         m_anMonsterCount[8]; // +0860
    int                         m_aanMonster880[8][60]; // +0880 kinds 1 / 2 (BYTEs +111 / +10D)
    const char*                 m_aapszMonster[8][60]; // +1000 kind 2 +19
    int                         m_anMission1780[8]; // +1780 kind 1 +10D / kind 2 +109
    int                         m_anMission17A0[8]; // +17A0 kind 2 +149 / kind 12 +31
    int                         m_anMission17C0[8]; // +17C0 kind 2 +14D (a BYTE)
    int                         m_nRewardIndexCount; // +17E0 LuaSetMissionCompleteNum (a BYTE)
    // The 16 menu strings of the quest NPCs (InsertQuestMenuStringList: REQUEST_ACCEPT_QUEST,
    // AT_ACCEPT, AT_DENY, NOT_ACHIEVED, ACHIEVED, NOT_ACHIEVED2, INVENTORY_FULL,
    // CONTENT_STRING, GREETING, ACHIEVED_NOW, ABORT_BY_LEVELUP, COUNT_LIMIT,
    // TIME_LIMIT_AUTO_ABORT, MIDDLE_ACHIEVED, ACCEPT_AFTER_ONE_CLEAR, NOT_PARTY).
    const char*                 m_aapszMenu[5][16]; // +17E4
    BYTE                        m_abyDeliver2Count[8]; // +1924 kind 3 +6A
    int                         m_aanDeliver2Count[8][10]; // +192C kind 3 +6B
    const char*                 m_aapszDeliver2Item[8][10]; // +1A6C kind 3 +93
    BYTE                        m_abyDeliverTalkCount[8]; // +1BAC kind 3 +BF
    const char*                 m_aapszDeliverTalk[8][8]; // +1BB4 kind 3 +E8
    const char*                 m_apszMission1CB4[8]; // +1CB4 kind 3 +108
    int                         m_anMission1CD4[8]; // +1CD4 kind 1 +249 / 3 +10C / 13 +1D
    BYTE                        m_abyMission1CF4[8]; // +1CF4 kind 3 +110
    int                         m_anMission1CFC[8]; // +1CFC kind 3 +111
    int                         m_anGoldPerItem[8]; // +1D1C kinds 1 / 3
    int                         m_anExpPerItem[8];  // +1D3C
    int                         m_anSPExpPerItem[8]; // +1D5C
    int                         m_anTalkCount[8];   // +1D7C kind 3 (the strings below)
    BYTE                        m_abyExtended[8];   // +1D9C 1: an _EX mission function set it
    const char*                 m_aapszTalk[8][10]; // +1DA4 kinds 3 / 6
    int                         m_anMission1EE4[8]; // +1EE4 (LuaSetCollectionItemMissionData_EX)
    int                         m_anMonster880Count[8]; // +1F04
    int                         m_anPayKind[8];     // +1F24 kind 1 +24D (a BYTE)
    int                         m_nDependencyCount; // +1F44 LuaSetDependencyQuestCount
    int                         m_anDependency[17]; // +1F48 -> quest +0x418 (BYTEs)
    int                         m_nTimeKind;        // +1F8C LuaSetDayOrNight -> condition +08
    int                         m_anMission1F90[8]; // +1F90 kind 2 +14E
    const char*                 m_apszMissionNPC[8]; // +1FB0 kinds 1 / 13 +15
    float                       m_aafDropRatio[8][60]; // +1FD0 kind 1 +14D
    const char*                 m_aapszDropMonster[8][60]; // +2750 kind 1 +1D
    int                         m_anItemNeed[8];    // +2ED0 kind 1 +23D
    const char*                 m_apszItemCodeName[8]; // +2EF0 kind 1 +241
    int                         m_anDifferentQuest[8]; // +2F10 kind 9 +15
    const char*                 m_apszDifferentQuest[8]; // +2F30 kind 9 +19
    const char*                 m_apszTalismanTheme[8]; // +2F50 kind 13 +19
    WORD                        m_wKillPlayerSet;   // +2F70 kind 12 (the set +25)
    BYTE                        m_ab2F72[2];        // +2F72
    // The name lists of the script ("LuaInsert...": pushed, the quest copies them, see
    // BuildMissions).
    std::vector<std::string>    m_vec2F74;          // +2F74 LuaInsertMissionNPC
    std::vector<std::string>    m_vec2F84;          // +2F84 LuaInsertMissionOrCompleteNpc
    std::vector<std::string>    m_vec2F94;          // +2F94 LuaInsertQuestNeedItem
    std::vector<std::string>    m_vec2FA4;          // +2FA4 LuaInsertDependancyQuests
    std::vector<std::string>    m_vec2FB4;          // +2FB4 ..OneClear
    std::map<DWORD, DWORD>      m_map2FC4;          // +2FC4 4-byte key and value (sub_92D3C0)
    IGObj*                      m_pPlayer;          // +2FD0 the player the quest script runs for
    IGObj*                      m_pObject;          // +2FD4 the other object of the event (C63x)
    int                         m_nKind;            // +2FD8 the kind of the event
    DWORD_PTR                   m_dwHandlers;       // +2FDC the CEventHandlers* of the running
                                                    //       COnEnterWorld (C136; was m_ab2FDC[4])
};

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_str50) == 0x50);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_dwFlags) == 0xA0);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_nNPCHandlerCount) == 0xD0);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_aAchievedItem) == 0x134);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_abyMissionIndex) == 0x4A5);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_aanMonster880) == 0x880);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_aapszMenu) == 0x17E4);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_aapszTalk) == 0x1DA4);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_anDependency) == 0x1F48);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_aafDropRatio) == 0x1FD0);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_wKillPlayerSet) == 0x2F70);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_vec2F74) == 0x2F74);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_map2FC4) == 0x2FC4);

C_ASSERT(FIELD_OFFSET(sQuestScriptBlock, m_pPlayer) == 0x2FD0);

C_ASSERT(sizeof(sQuestScriptBlock) == 0x2FE0);

class CQuestScriptData
{
public:
    // sub_92CD90 (__stdcall)
    CQuestScriptData();

    GAMEWORLD_CREATE_REQUEST    m_WorldReq;         // +0000
    // C130: +0x30 .. +0x7A8 is the event block the event script functions fill (SetEventOne,
    // InsertPayItemCodeName, ...) and CNormalEvent::InsertScriptData copies into the event.
    const char*                 m_pszTalkMenuItem;  // +0030 SetEventOne -> event +1F0
    const char*                 m_apszNPC[5];       // +0034 LuaInsertNpc / InsertMenuStringList
    const char*                 m_apszPayItem[100]; // +0048 InsertPayItemCodeName
    const char*                 m_apszDropItem[20]; // +01D8 LuaInsertDropItem
    const char*                 m_aapszMenu[5][10]; // +0228 InsertMenuStringList, per NPC
    DWORD                       m_dw2F0;            // +02F0
    const char*                 m_apszAnswer[6];    // +02F4 SetEventTwo -> event +878
    const char*                 m_apszFunction[10]; // +030C LuaInsertFunctionStringList: 0
                                                    //       CONVERSATION_SINGLE, 1
                                                    //       GET_AVAILABLE_INTERACTION, 2
                                                    //       EVENT_NPC_SPWAN, 3 EVENT_TIMER
    int                         m_nFunctionCount;   // +0334
    DWORD_PTR                   m_aadwNPCHandler[5][8]; // +0338 the NPC handlers (per NPC)
    int                         m_nPayItemCount;    // +03D8
    int                         m_nRatioCount;      // +03DC InsertPayItemRatio
    int                         m_nDropItemCount;   // +03E0 SetEventOne
    DWORD                       m_dw3E4;            // +03E4
    float                       m_afCumRatio[100];  // +03E8
    float                       m_afDropRatio[20];  // +0578
    float                       m_afRatio[100];     // +05C8 InsertPayItemRatio
    // +0758 (C126: split of m_ab030, offsets kept): the quest ID LuaLocalTimer /
    // LuaSetUpdateQuestTimeLimit work on; the event ID of SetEventOne.
    DWORD                       m_dw758;            // +0758
    BYTE                        m_byGlobalEvent;    // +075C SetEventOne -> event +2F
    BYTE                        m_ab75D[3];         // +075D
    int                         m_nAutoQuest;       // +0760 SetEventOne -> event +24
    DWORD                       m_dw764;            // +0764
    BYTE                        m_by768;            // +0768 -> event +2D
    BYTE                        m_ab769[7];         // +0769
    IGObj*                      m_pPlayer;          // +0770 the player of the event script
    IGObj*                      m_pObject;          // +0774 the object of the event (NPC)
    DWORD                       m_dwEventKind;      // +0778 the talk kind (LuaGetEventID)
    int                         m_nNPCIndex;        // +077C the NPC's index (LuaNpcHandlerNum)
    GOBJ_PLACE                  m_Place;            // +0780 the place LuaSpawnObject may use
                                                    //       (C130: was m_dw780 .. m_vPos)
    int                         m_nNPCCount;        // +0798 LuaInsertNpc
    int                         m_nMenuNPC;         // +079C the NPC InsertMenuStringList fills
    int                         m_nOtherEventFlag;  // +07A0 "LuaOtherEventFlag"
    int                         m_nNpcSpawnCount;   // +07A4 "LuaNpcSpownCount"
    sQuestScriptBlock           m_Block;            // +07A8
    sQuestScriptListA           m_ListA;            // +3788
    sQuestScriptListB           m_ListB;            // +37B0
    std::string                 m_strKind;          // +37D8 "Event"
    std::vector<DWORD>          m_vec37F4;          // +37F4 element type not known yet
};

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_apszPayItem) == 0x48);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_aapszMenu) == 0x228);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_apszFunction) == 0x30C);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_aadwNPCHandler) == 0x338);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_afDropRatio) == 0x578);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_dw758) == 0x758);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_by768) == 0x768);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_nNPCIndex) == 0x77C);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_nMenuNPC) == 0x79C);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_pPlayer) == 0x770);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_Place) == 0x780);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_nNpcSpawnCount) == 0x7A4);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_Block) == 0x7A8);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_ListA) == 0x3788);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_ListB) == 0x37B0);

C_ASSERT(FIELD_OFFSET(CQuestScriptData, m_strKind) == 0x37D8);

C_ASSERT(sizeof(CQuestScriptData) == 0x3804);

// 0xC826F4: the quest scripts' data. 0xC82780: the event scripts' data.
extern CQuestScriptData* g_pQuestScriptData;

extern CQuestScriptData* g_pEventScriptData;

// ---------------------------------------------------------------------------------------------
// EventScriptLua.h: the script functions the event scripts call (registered by sub_933210 into
// the event script state 0xD67548 under their script names) and their helpers. They work on the
// event script data g_pEventScriptData (QuestScriptData.h). The other functions of the table
// come with chunk 74.

struct lua_State;
class CQuestScriptData;

// "LuaTerminateMenu" (sub_931BE0): the player's slot 85 (TerminateMenu). 0 (no results).
int LuaTerminateMenu(lua_State* L);
// "LuaDeleteObject" (sub_9322A0): the object of the event dies (SetLifeState 3, 255, 0.0) and
// drops its event handlers (slot 79 with 0). 0 (no results).
int LuaDeleteObject(lua_State* L);
// "LuaNpcSpownCount" (sub_9322E0): the NPC spawn count of the event script data goes up. 0.
int LuaNpcSpownCount(lua_State* L);

// sub_9330D0 (__cdecl; sub_916430, sub_916710): the counts of both name lists of the event
// script data zero. Returns the data.
CQuestScriptData* EventScriptData_ResetListCounts();

// sub_9330F0 (position in esi; LuaSpawnObject sub_932A20): the position moved by a random
// distance in a random direction (x / z) and normalized into its region. Nothing happens for a
// range up to 0.000001. The range is at least 1.0; the distance is 0 .. a third of it on top of
// a base of two thirds (rand() % 101 below 70), one third (below 90) or nothing, and at least
// fMinDist.
void EventScript_RandomizeSpawnPos(Vector3* pPos, float fRange, WORD* pRegion, float fMinDist);

// The other script functions of the table (C130, NormalEvent.cpp; named by their script names;
// sub_930D90 is registered as LuabChkHiSilkEvent, LuaChkCurTimeEventItem and LuabEnableTalkMenu).
int SetEventOne(lua_State* L);  // 0x930A30
int SetEventTwo(lua_State* L);  // 0x930B70
int InsertPayItemCodeName(lua_State* L);  // 0x930BE0
int InsertPayItemRatio(lua_State* L);  // 0x930CD0
int InsertMenuStringList(lua_State* L);  // 0x930E60
int LuaInquirSameItem(lua_State* L);  // 0x931070
int LuaShowMenu(lua_State* L);  // 0x931180
int LuaSetCurPage(lua_State* L);  // 0x9318A0
int LuaFindEmptySlotNum(lua_State* L);  // 0x9318F0
int LuaAddItem_EXT(lua_State* L);  // 0x931970
int LuaDelItem_EXT(lua_State* L);  // 0x931D20
int LuaGetEventID(lua_State* L);  // 0x931B70
int LuaGetDropItemCount(lua_State* L);  // 0x931BB0
int LuaRanged_rand_f(lua_State* L);  // 0x931C00
int LuaGetPayItemRatio(lua_State* L);  // 0x931CA0
int LuaGetPayItemCount(lua_State* L);  // 0x931CF0
int LuaNpcHandlerNum(lua_State* L);  // 0x930E30
int LuaSpawnObject(lua_State* L);  // 0x932A20
int LuaRangedRand(lua_State* L);  // 0x931E60
int LuaRangedRandMinMax(lua_State* L);  // 0x931EA0
int LuaSetEventMultiNpc(lua_State* L);  // 0x9321A0
int LuaNpcMethodCanAchieveEvent(lua_State* L);  // 0x931F30
int LuaCompareGold(lua_State* L);  // 0x932520
int LuaOffGold(lua_State* L);  // 0x932580
int LuaInsertNpc(lua_State* L);  // 0x930C50
int LuaInsertDropItem(lua_State* L);  // 0x932110
int LuaGetPlayerLevel(lua_State* L);  // 0x931130
int LuaGetCurPage(lua_State* L);  // 0x930D50
int LuaOtherEventFlag(lua_State* L);  // 0x932260
int LuaInsertEvent(lua_State* L);  // 0x9322F0
int LuaInsertFunctionStringList(lua_State* L);  // 0x932640
int LuabChkHiSilkEvent(lua_State* L);  // 0x930D90
int LuaGetCountEmptyInventory(lua_State* L);  // 0x932490
int LuaGetEventMenuResponse(lua_State* L);  // 0x931830
int LuaGetItemSize(lua_State* L);  // 0x931870
int LuaSetNpcTalkMenu(lua_State* L);  // 0x9327D0
int LuaDeleteNpc(lua_State* L);  // 0x9329A0
int LuaSetEventTimer(lua_State* L);  // 0x9328C0
int LuaDisPlayEnableTalkMenuItem(lua_State* L);  // 0x930DC0
int LuaGiveEventPoint_EXP_Gold(lua_State* L);  // 0x932EF0
int LuaEventInQuireSameItem(lua_State* L);  // 0x933010
int LuaShowEventRewardWindow(lua_State* L);  // 0x9314E0
int LuabSetPayEvent(lua_State* L);  // 0x9315F0
int LuaEngageBuffSkill(lua_State* L);  // 0x9316E0
int LuaIsActiveBuff(lua_State* L);  // 0x931730
int LuaRanged_rand_n(lua_State* L);  // 0x931790
int LuaShowMenuCommon(lua_State* L);  // 0x931300
int LuaGetPlayerGender(lua_State* L);  // 0x931490

// sub_933210 (__cdecl; the event script host sub_9307A0): the 55 script functions registered
// into the event script state 0xD67548 in the original's order. Returns the last Register
// result (1).
bool EventScript_RegisterFunctions();
