#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/GameServerExtern.h"        // g_pQuestManager
#include "SR_GameServer/Quest/QuestBase.h"
#include "BSLib/SingletonT.h"

class CGObj;
class CGObjChar;
class CGObjPC;
class CGItem;
struct RefQuest;

// QuestManager.cpp: Quest::CQuestManager (0x57FC50 .. 0x5813C0), the quest and event objects
// of the quest scripts by ID and the quest references by code name, the event raises of the
// game into them, and the handler the scripts register (Quest::CGameServer slot 33).

// Provided by GS162: the 4-byte member +04 of the quest manager (its constructor sub_869AE0
// binds the script state 0xD23718 and creates the quest script data 0xC826F4; no destructor).
struct CQuestScriptHost
{
    CQuestScriptHost();

    DWORD   m_dw00;
};

C_ASSERT(sizeof(CQuestScriptHost) == 4);

namespace Quest
{

// The handler the quest scripts register (+0x3C of the manager, slot 33 of Quest::CGameServer).
// The quest manager only jumps to its slots with the arguments of its callers (sub_5800D0 ..
// sub_580120); the class is the scripts' (not in this part).
class IQuestEventHandler
{
public:
    virtual int CheckEvent0(DWORD dwID, DWORD_PTR dwArg) = 0;                   // 0
    virtual BOOL GetObjEventIDs(CGObjChar* pObj, std::vector<DWORD>* pvecID) = 0; // 1
    virtual int CheckEvent2(DWORD dwID, CGObj* pObj) = 0;                   // 2
    virtual int CheckEvent3(DWORD dwID, int nEvent, DWORD_PTR dwArg) = 0;       // 3
    virtual BOOL GetKind53EventIDs(std::vector<DWORD>* pvecID) = 0;         // 4
    virtual int CheckQuest5(DWORD dwQuestID) = 0;                           // 5
};

// Quest::CQuestManager (vftable 0xAFD984, 1 slot, 0x40 bytes; the object 0xCE2610, made by
// the dynamic initializer 0x57FC50, destroyed by the atexit 0xAD2180; g_pQuestManager
// 0xD6A984 set and cleared by the singleton step).
class CQuestManager : public CSingletonT<CQuestManager>
{
public:
    typedef std::map<DWORD, CQuestBase*>            QuestMap;
    typedef std::map<std::string, const RefQuest*>  CodeNameMap;
    typedef std::map<DWORD, DWORD>                  ValueMap;

    // Inlined in the dynamic initializer 0x57FC50.
    CQuestManager();
    // 0x57FDD0 (slot 0 0x57FD10, the deleting destructor).
    virtual ~CQuestManager();                                               // 0

    CQuestScriptHost        m_ScriptHost;       // +04
    QuestMap                m_mapQuest;         // +08 the quests (IDs below 10000)
    CodeNameMap             m_mapCodeName;      // +14 the _RefQuest rows by CodeName
    ValueMap                m_mapValue;         // +20 a DWORD per key (slots 22 / 23)
    std::vector<DWORD>      m_vecValue;         // +2C a set of DWORDs (slots 24 / 25)
    IQuestEventHandler*     m_pEventHandler;    // +3C slot 33 (zero until set)

public:
    // Former free functions (R4b, CQuestManager placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CQuestManager.
    // sub_57FE70 (__stdcall): the _RefQuest rows by CodeName, then the quest scripts are set up
    // (sub_915470). Returns 1.
    BYTE Initialize();                                      // 0x57FE70
    // sub_57FFE0 (__stdcall; RegisterQuest): an event object goes to g_vecEventObject; a quest
    // into the map unless its ID is there (logged, the log's result returned), an automatic one
    // also to g_vecAutoQuest; slot 12 == 1 adds the ID to g_vecGlobalEventID.
    void RegisterQuest(DWORD dwQuestID, DWORD_PTR dwQuest);     // 0x57FFE0
    // sub_5800D0 / sub_580110 / sub_5800E0 / sub_5800F0 / sub_580120 / sub_580100 (manager in eax,
    // the arguments of the caller passed on): slots 0 .. 5 of the event handler +0x3C.
    int CheckEventSlot0(DWORD dwID, DWORD_PTR dwArg);           // 0x5800D0
    int CheckEventSlot2(DWORD dwID, CGObj* pObj);           // 0x5800E0
    int CheckEventSlot3(DWORD dwID, int nEvent, DWORD_PTR dwArg); // 0x5800F0
    int Sub580100(DWORD dwQuestID);                         // 0x580100
    BOOL GetObjEventIDs(CGObjChar* pObj, std::vector<DWORD>* pvecID); // 0x580110
    BOOL GetKind53EventIDs(std::vector<DWORD>* pvecID);     // 0x580120
    // sub_580130 (quest ID in eax, manager pushed): the minimum level of the quest (slot 8,
    // GetMinLevel), 0 without one.
    int GetQuestMinLevel(DWORD dwQuestID);                  // 0x580130
    // sub_580150 (manager in eax; key, value pushed): adds the value to the key's DWORD (+0x20); a
    // new key needs a positive value (else asserted). TRUE, the assert's result for a bad new key.
    int Sub580150(DWORD dwArg1, DWORD dwArg2);              // 0x580150
    // sub_5801E0 (manager in eax, key pushed): the key's DWORD, 0 without one.
    int Sub5801E0(DWORD dwArg1);                            // 0x5801E0
    // sub_580240 (manager in eax, flag in ebx, value pushed): flag 0 removes the value from the
    // vector +0x2C, a set flag asserts a present value and appends it.
    void Sub580240(DWORD dwArg2, DWORD dwArg1);             // 0x580240
    // sub_5802D0 (manager in ecx, value in edi): 0 when the value is in the vector, else 1.
    int Sub5802D0(DWORD dwArg1);                            // 0x5802D0
    // sub_580320 (manager in eax, ID pushed): the quest of the ID, NULL without one.
    CQuestBase* FindQuest(DWORD dwQuestID);                 // 0x580320
    // sub_580380 (__stdcall): the use of the item raises event 22 into the quests and the event
    // objects (slot 3 of the handler first, slot 1 of the object); TRUE when one took it.
    BOOL RaiseUseItemEvent(CGObjPC* pPC, CGItem* pItem);    // 0x580380
    // sub_5804B0 (manager in eax, quest ID in ecx, player in edi, kind in ebx; object, event, all
    // pushed): slot 2 of the quest / event object of the ID, or with nAll of every one. Returns
    // the log's or the quest's result (0 after raising every one).
    // GS59: sub_5804B0 (manager in eax, quest ID in ecx, player in edi, kind in ebx; player, 5, 0
    // pushed): the answer of an AQ_QuestDataManager (kinds 0 .. 2). Returns what it leaves in eax
    // (the log's or the last virtual call's result; the event raises pass it on).
    // 0x5804B0
    INT_PTR OnQuestDataJob(DWORD dwQuestID, CGObjPC* pPC, int nKind, CGObjPC* pPC2, int nFive,
                       int nZero);
    // loc_580620 (no function of its own in IDA): slot 0 of g_pQuestGameServer (UpdateTimers).
    // loc_580620: the quest scripts' pass (slot 0 of the object 0xC82578).
    static int Update();                                    // 0x580620
    // sub_580630 (__stdcall manager, quest ID, player): event 17 to the global handlers (kind 0;
    // result 3 stops), slot 3 of the quest, event 17 again (kind 2).
    int OnQuestAdded(DWORD dwQuestID, CGObjPC* pPC);        // 0x580630
    // sub_580900 (code name in ecx, manager pushed): the _RefQuest row of the code name, NULL
    // without one.
    const BYTE* FindQuestByCodeName(const char* pszCodeName); // 0x580900
    // sub_580A00 (__stdcall): the event object of the ID; asserted and NULL without one.
    static CQuestBase* __stdcall FindEventObject(DWORD dwEventID); // 0x580A00
    // sub_580A70 (event ID in eax, player pushed): slot 3 of the event object, 0 without one.
    static INT_PTR OnEventAdded(DWORD dwEventID, CGObjPC* pPC); // 0x580A70
    // sub_580A90 / sub_580AB0 (quest ID in eax, manager pushed): slot 10 / 11 of the quest, 0
    // without one.
    BYTE Sub580A90(DWORD dwQuestID);                        // 0x580A90
    // sub_580AB0 (argument in eax, manager pushed): CGObjPC::vf423.
    BYTE Sub580AB0(DWORD dwArg1);                           // 0x580AB0
    // sub_580AD0 (__stdcall; the server window's reset): the quest scripts are loaded again and
    // every listed quest hears it (slots 13 / 14). Returns the last log's result.
    int ResetScripts();                                     // 0x580AD0
    // Provided by GS59: sub_580900 (name in ecx, manager pushed): the quest of the code name (DWORD
    // +4 its ID), NULL without one.
    const BYTE* FindQuestByName(const char* pszName);       // rewrite helper
};

C_ASSERT(sizeof(std::map<DWORD, DWORD>) == 0x0C);
C_ASSERT(sizeof(std::vector<DWORD>) == 0x10);

}   // namespace Quest

// The quest manager object (0xCE2610).
extern Quest::CQuestManager g_QuestManager;

// The automatic quests (0xCE25DC), the event objects (0xCE25EC, IDs 10000 and up) and the event
// IDs every kill / pick is shared for (0xCE25FC, GObjChar.h) of the registered objects.
extern std::vector<CQuestBase*> g_vecAutoQuest;
extern std::vector<CQuestBase*> g_vecEventObject;
extern std::vector<DWORD> g_vecGlobalEventID;

// ---------------------------------------------------------------------------------------------
// The functions of the manager (the original register conventions in the comments). The names
// of the earlier parts are kept.

