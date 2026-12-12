#pragma once
#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "BSLib/DB/Database.h"             // CDBRecordList
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"
#include "SR_GameServer/CompositeItemWork.h"
#include "SR_GameServer/CharParamKeeperEntry.h"
#include "SR_GameServer/TimedJob.h"

class CTimedJobManager;

// The parameter codes of CTJ_CharParamKeeper (the record's Data1 of a TIMED_JOB_CHAR_PARAM job).
const DWORD CHAR_PARAM_CODE_THP     = 0x00706874;   // 'thp'
const DWORD CHAR_PARAM_CODE_UREP    = 0x70657275;   // 'urep'
const DWORD CHAR_PARAM_CODE_URSP    = 0x70737275;   // 'ursp'
const DWORD CHAR_PARAM_CODE_URES    = 0x73657275;   // 'ures'

// ---------------------------------------------------------------------------------------------
// CTJ_CharParamKeeper (vftable 0xB051EC, 16 slots, 0x30 bytes; ctor 0x650660; pool 0xD15CF8): a
// timed parameter of a character. The record's Data1 is the parameter code (one of the four of
// the map), Data2 the value; while the job runs the parameter is set in the owner's
// CParamKeeper (+0x1EC) under the job ID, at TimeToKeep (an absolute time) it is removed.

class CTJ_CharParamKeeper : public CTimedJob
{
public:
    typedef std::map<DWORD, CHAR_PARAM_KEEPER_ENTRY> ParamMap;

    // CTJ_CharParamKeeper::ctor (0x650660): the four slots cleared, the map empty.
    CTJ_CharParamKeeper();
    // sub_650730 (the destructor body of the deleting slot 0 and of sub_65B7F0; chunk 110): the
    // map +0x24 (sub_6506E0), then ~CTimedJob.
    virtual ~CTJ_CharParamKeeper() {}

    // CTJ_CharParamKeeper::vf03 (0x654F30): a NULL manager, owner or record is logged
    // ("CTJ_CharParamKeeper::Create() Parameter has NULL Pointer") and asserted (0); else
    // CTimedJob's slot 3 (with 0), then the map (InitParams). 1, or 0 when the base fails.
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int nArg4);                                      // 3
    // CTJ_CharParamKeeper::vf08 (0x655110): before TimeToKeep (unsigned) the tick grows and the
    // job goes on; then slot 15 ends it (nonzero when slot 15 did not return 1).
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_CharParamKeeper::vf09 (0x6552B0): the four slots cleared, then CTimedJob's slot 9.
    virtual void Clear();                                                   // 9
    // CTJ_CharParamKeeper::vf10 (0x654EF0): slot 9, then back to g_TJCharParamKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_CharParamKeeper::vf11 (0x655160): TimeToKeep becomes now. Returns 1.
    virtual int Slot11();                                                   // 11
    // CTJ_CharParamKeeper::vf12 (0x654F90): the parameter of Data1 is set with the value of
    // Data2, 0x325F {owner game ID, job ID, Data1, Data2, seconds left} through the manager and
    // its event 125. TRUE, or FALSE for an unknown code.
    virtual INT_PTR Start();                                                   // 12
    // CTJ_CharParamKeeper::vf15 (0x655180): the parameter of Data1 is removed, 0x3261 {owner game
    // ID, job ID, Data1} and the manager's event 127. 1; 0 for an unknown code.
    virtual int OnExpired();                                                // 15

    // sub_6552D0 (keeper in esi; slot 3): the four codes 'thp' (parameter 0x3C), 'urep' (0x100),
    // 'ursp' and 'ures' (0x102), slots 0 .. 3, kind 0; a map without four entries asserts.
    void InitParams();                                                      // 0x6552D0
    // sub_6553C0 (keeper in eax, out in edi, code pushed): the entry of the code into *pEntry;
    // FALSE (asserted) for an unknown code.
    BOOL FindParam(CHAR_PARAM_KEEPER_ENTRY* pEntry, DWORD dwCode);         // 0x6553C0
    // sub_655430 (keeper in eax, parameter in edx, on in ecx; slot, kind, value pushed): when
    // the slot changes state the parameter is set (CParamKeeper::Set) or removed under the job
    // ID.
    void SetParam(WORD wParamID, BOOL bOn, DWORD dwIndex, int nKind, float fValue); // 0x655430
    // sub_655490 (__thiscall end time, now pushed): the seconds from now to the end
    // (CTimeSpan).
    static int GetSecondsLeft(int nEnd, int nNow);                          // 0x655490

public:
    DWORD       m_adwActive[4];     // +14 1 while the parameter of the slot is set
    ParamMap    m_mapParam;         // +24 by code
};

C_ASSERT(FIELD_OFFSET(CTJ_CharParamKeeper, m_adwActive) == 0x14);

C_ASSERT(FIELD_OFFSET(CTJ_CharParamKeeper, m_mapParam) == 0x24);

C_ASSERT(sizeof(CTJ_CharParamKeeper) == 0x30);

// The pool of the char param keepers (0xD15CF8). Provided by the chunk of its initializer.
extern CChunkAllocatorST<CTJ_CharParamKeeper> g_TJCharParamKeeperPool;
