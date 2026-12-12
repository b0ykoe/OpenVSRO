#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE, IGObj

class CGObjChar;

class CGObjPC;

struct sShardInfo;

namespace Quest
{

// QuestGameServer.cpp: Quest::CGameServer, what the quest scripts call in the game server (the
// object 0xCE25C4, made by the dynamic initializer 0x57A9B0, which also sets
// g_pQuestGameServer): log, quest timers, monsters, objects and reference data by code name,
// the game time, string helpers, the item removal of the scripts and the quest manager. Its
// timers (sTimer, pooled) raise the quest data job of their quest when their interval passed.


class IQuestEventHandler;                // QuestManager.h

// Quest::sTimer (vftable 0xAFA75C, 1 slot, 0x14 bytes): one timer of a quest (AddTimer).
struct sTimer
{
    // Quest::sTimer::vf00 (0x57A980): back to the pool (nothing reset); logged and asserted
    // when it is there already.
    virtual void Release();                                                 // 0

    void ResetForPool()
    {
    }

    BYTE    m_bInUse;               // +04
    DWORD   m_dwQuestID;            // +08 the quest whose data job the timer raises
    DWORD   m_dwInterval;           // +0C milliseconds
    DWORD   m_dwLastTick;           // +10

    // "sTimer" (initializer 0x57C370, AllocItemBlock 0x57C970 - IDA's Quest::sTimer::ctor).
    static CChunkAllocatorST<sTimer> s_Pool;
};

C_ASSERT(FIELD_OFFSET(sTimer, m_dwQuestID) == 0x08);

C_ASSERT(FIELD_OFFSET(sTimer, m_dwLastTick) == 0x10);

C_ASSERT(sizeof(sTimer) == 0x14);

// The pool getter (sub_57A950, in use = 1) and release (sub_57A960, the pointer in esi; *pp =
// NULL).
sTimer* Timer_New();

void Timer_Delete(sTimer** pp);

// Quest::CGameServer (vftable 0xAFA76C, 51 slots, 0x18 bytes).
class CGameServer
{
public:
    typedef std::list<sTimer*> TimerList;

    // Inlined in the dynamic initializer 0x57A9B0: the list, then g_pQuestGameServer = this.
    // The atexit 0x57AA30 only destroys the list (no virtual destructor).
    CGameServer();

    // 0 (0x57ADF0): every timer whose interval passed raises the quest data job of its quest
    // (kind 0, the arguments 0, 2, 0) and starts again. TRUE.
    virtual int UpdateTimers();                                             // 0
    // 1 (0x57AC80): the text formatted into 1 KB and logged with the flags.
    virtual int Log(DWORD dwFlags, const char* pszFormat, ...);             // 1
    // 2 (0x57AD10): a timer of the quest with the interval, starting now.
    virtual void AddTimer(DWORD dwQuestID, DWORD dwInterval);               // 2
    // 3 (0x57AD80): every timer given back, the list emptied.
    virtual void ClearTimers();                                             // 3
    // 4 (j__rand 0x57AD70): rand().
    virtual int Rand();                                                     // 4
    // 5 (0x57AAA0): a monster of the reference object at the place (see there).
    virtual INT_PTR SpawnMonster(const DWORD* pdwWorldInstance, BYTE byKind, DWORD dwRefObjID,
                             DWORD dwTacticsID, GOBJ_PLACE place, DWORD dwAngle,
                             float fRadius, IGObj* pOwner, BYTE byFlags);   // 5
    // 6 (0x57AC70): CGame::FindObjectByID.
    virtual CGObjChar* FindObject(DWORD dwID);                              // 6
    // 7 (0x57AE90): the first NPC (slot 9) of the code name (case-insensitive), NULL without.
    virtual CGObjChar* FindNPCByCodeName(const char* pszCodeName);          // 7
    // 8 (0x57AF40): every such NPC into the vector (emptied first); their count.
    virtual int FindNPCsByCodeName(const char* pszCodeName,
                                   std::vector<CGObjChar*>* pvecNPC);       // 8
    // 9 (0x57B060): the ID of the reference object of the code name, 0 without one.
    virtual DWORD GetRefObjIDByCodeName(const char* pszCodeName);           // 9
    // 10 (GetTickCount 0x57B140): GetTickCount().
    virtual DWORD GetTick();                                                // 10
    // 11 (0x57B150): CompareStringA of the strings minus 2 (0 when equal).
    virtual int CompareText(const char* psz1, const char* psz2);            // 11
    // 12 (0x57B1A0): the ID of the quest of the code name, 0 without one.
    virtual DWORD GetQuestIDByCodeName(const char* pszCodeName);            // 12
    // 13 (0x57B1D0): the NameString of the quest reference, "NULL" without one.
    virtual const char* GetQuestName(DWORD dwQuestID);                      // 13
    // 14 (0x57B210): the level of the quest of the code name (BYTE +0x24), 0 without one.
    virtual int GetQuestLevelByCodeName(const char* pszCodeName);           // 14
    // 15 (0x57B180): 0 when the second string is in the first, else -1.
    virtual int FindText(const char* pszText, const char* pszPart);         // 15
    // 16 (0x57BA70) / 17 (0x57BA90): the hour / the day of the game time.
    virtual int GetGameHour();                                              // 16
    virtual int GetGameDay();                                               // 17
    // 18 (0x57B240): slot 47 + nMode (0 .. 3) with the arguments; 0 for another mode.
    virtual int DelItems(IGObj* pObj, const DWORD* pdwItem, int nItemCount, int* pnCount,
                         int nMode, int* pnOut1, int* pnOut2, BOOL bCheckOnly);  // 18
    // 19 .. 25 (0x57BAB0 ..): the quest manager's functions of part 59.
    // 19: CQuestManager::RegisterQuest (the quest ID, the quest object).
    virtual void RegisterQuest(DWORD dwQuestID, DWORD_PTR dwQuest);             // 19
    // 20 (0x57BAE0): TRUE when the places are at most the distance apart.
    virtual BOOL IsInRange(const GOBJ_PLACE* pPlace1, const GOBJ_PLACE* pPlace2,
                           DWORD dwDistance);                               // 20
    // 21 (0x57BB70): CQuestManager::GetQuestMinLevel.
    virtual int GetQuestMinLevel(DWORD dwQuestID);                          // 21
    virtual int QuestMgrSub580150(DWORD dwArg1, DWORD dwArg2);              // 22
    virtual int QuestMgrSub5801E0(DWORD dwArg1);                            // 23
    virtual void QuestMgrSub580240(DWORD dwArg1, DWORD dwArg2);             // 24
    virtual int QuestMgrSub5802D0(DWORD dwArg1);                            // 25

    // 26 (0x57BC30): every stack of the item removed from the player of the JID (slots 137 /
    // 140); 1 when all went (or there was none), 0 when a removal failed or without player.
    virtual int RemoveAllItems(DWORD dwJID, DWORD dwItem);                  // 26
    // 27 (0x57BCE0): the place (+0x7C) of the player of the JID; 1, 0 without one.
    virtual int GetPlaceByJID(DWORD dwJID, GOBJ_PLACE* pOut);               // 27
    // 28 (0x57BD40): CGame::FindPCByJID.
    virtual CGObjPC* FindPCByJID(DWORD dwJID);                              // 28
    // 29 (0x57C0A0): the player of the JID (+4 of the data) into the instance world of the
    // data (CGameWorldMgr::CreateInstanceWorld, the parameters from +4); TRUE on result 1.
    // Without the player it asserts and returns 0.
    virtual BOOL CreateInstanceWorld(const DWORD* pdwData);                 // 29
    // 30 (0x57C190): sub_5F75F0 of the game world manager with the key.
    virtual BYTE GameWorldMgrSub5F75F0(const WORD* pwKey);                  // 30
    // 31 (0x57C110): every player of the vector leaves its world (a NULL entry or another
    // object is asserted).
    virtual void LeaveWorld(std::vector<CGObjChar*>* pvecObj, DWORD dwArg2); // 31
    // 32 (0x57BFE0): an NPC of the code name at the place (a record of table 27, its RefObjID
    // from the reference object); NULL without the table, the reference or on failure.
    virtual CGObjChar* CreateNPCByCodeName(const std::string& strCodeName, DWORD dwPlace); // 32
    // 33 (0x57BD50): the event handler of the quest manager (+0x3C). Returns the manager.
    virtual INT_PTR SetQuestEventHandler(IQuestEventHandler* pHandler);         // 33
    // 34 (0x57BD70): an _LogChar of the object when it is a player, else a log line.
    virtual void LogChar(IGObj* pObj, BYTE byOperation, DWORD dw10, DWORD_PTR dw14,
                         const char* pszDesc);                              // 34
    // 35 (0x57BDE0) / 36 (0x57BE00): CFormulae::GetLevelBand / GetLevelGrade of the second
    // level minus the first.
    virtual int GetLevelBand(BYTE byB, BYTE byA);                           // 35
    virtual int GetLevelGrade(BYTE byB, BYTE byA);                          // 36
    // 37 (0x57BE20): CFormulae::GetExpLevelRate; 1.0 unless both are characters.
    virtual float GetExpLevelRate(CGObjChar* pReceiver, CGObjChar* pSource); // 37
    // 38 (0x57AA20): &g_fExpRatio.
    virtual float* GetExpRatio();                                           // 38
    // 39 (0x57C230): the shard information of the main process.
    virtual sShardInfo* GetShardInfo();                                     // 39
    // 40 (0x57BE70): a random value of 0 .. 0.999999 (two rand() kept at +10 / +14) below the
    // percentage; FALSE for a value under 0.000001.
    virtual BOOL CheckPercent(float fPercent);                              // 40
    // 41 (0x57BF00): TRUE when there is a reference object of the code name.
    virtual BOOL IsRefObjCodeName(const char* pszCodeName);                 // 41
    // 42 (0x57BFC0): CGame::SendNoticeToShard.
    virtual int SendNoticeToShard(const std::string& strText, BYTE byValue); // 42
    // 43 (0x57C1C0): the first DWORD of the AI entry of the reference object of the code name
    // (CGameAI::FindForRef); asserted and 0 without one.
    virtual DWORD GetAIOfCodeName(const std::string& strCodeName, BYTE byArg); // 43
    // 44 (0x57C250) / 45 (0x57C280): +8 of a random row of the reference data's lists of the
    // key (sub_6BC0E0 / sub_6BC3B0 with the kind), 0 without one.
    // The key of slot 44 is a std::string (a trap kind of the map +0x9C0).
    virtual DWORD GetRandomRow9C0(const std::string* pstrKey);              // 44
    virtual DWORD GetRandomRowByKind(int nKey, BYTE byKind);                // 45
    // 46 (0x57C2B0): the string +0x10 of such a row, empty without one.
    virtual std::string GetRandomRowNameByKind(int nKey, BYTE byKind);      // 46

    // 47 .. 50 (0x57B2B0 ..): the items of the IDs removed from the object (slots 137
    // InquireSameItem and 140 DelItem_EXT); a check pass first, the real pass unless
    // bCheckOnly. 1 on success, 0 when a removal fails. The modes:
    // 47 one item, the count from the stacks in turn (*pnOut1 = the count);
    virtual int DelItemsMode0(IGObj* pObj, const DWORD* pdwItem, int nItemCount, int* pnCount,
                              int nMode, int* pnOut1, int* pnOut2, BOOL bCheckOnly); // 47
    // 48 every stack of every item (*pnOut1 = what was removed);
    virtual int DelItemsMode1(IGObj* pObj, const DWORD* pdwItem, int nItemCount, int* pnCount,
                              int nMode, int* pnOut1, int* pnOut2, BOOL bCheckOnly); // 48
    // 49 the same, *pnOut2 = min(1, the smallest count), *pnOut1 = what lies above it;
    virtual int DelItemsMode2(IGObj* pObj, const DWORD* pdwItem, int nItemCount, int* pnCount,
                              int nMode, int* pnOut1, int* pnOut2, BOOL bCheckOnly); // 49
    // 50 the count from the items in turn, slot by slot.
    virtual int DelItemsMode3(IGObj* pObj, const DWORD* pdwItem, int nItemCount, int* pnCount,
                              int nMode, int* pnOut1, int* pnOut2, BOOL bCheckOnly); // 50

    TimerList   m_listTimer;        // +04
    // The two rand() values of slot 40 (0xCE25D4 / 0xCE25D8, between the object and
    // g_vecAutoQuest 0xCE25DC; nothing else uses them).
    int         m_nRand1;           // +10
    int         m_nRand2;           // +14
};

C_ASSERT(sizeof(std::list<sTimer*>) == 0x0C);

C_ASSERT(FIELD_OFFSET(CGameServer, m_nRand1) == 0x10);

C_ASSERT(sizeof(CGameServer) == 0x18);

}  // namespace Quest

// 0xCE25C4 and the pointer the quest scripts use (0xC82578; Quest::CQuestManager::Update calls slot 0).
extern Quest::CGameServer  g_QuestGameServer;

extern Quest::CGameServer* g_pQuestGameServer;
