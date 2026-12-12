#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/ChunkAllocator.h"
#include "EngineCommon/EngineMath.h"             // Vector3
#include "ServerCommon/ReferenceData.h"         // RefTeleportRow
#include "SR_GameServer/AsyncJob.h"

class CGObjChar;

// CAsyncJobMgr (vftable 0xadf22c, 0x14 bytes): the jobs of one character.
class CAsyncJobMgr
{
public:
    // sub_406440
    CAsyncJobMgr();
    // CAsyncJobMgr::dtor (0x4064d0, deleting vf00 0x4064b0)
    virtual ~CAsyncJobMgr();                                    // 0

    // sub_406540: releases every job.
    void Clear();
    // GetTickCount_wrap (0x4065c0)
    void ResetTick()                            { m_dwLastTick = GetTickCount(); }
    // sub_4065D0: runs every job for the time since the last pass; finished jobs are released.
    void Update();
    // sub_4066A0: the first job restarts the clock.
    void AddJob(AsyncJob* pJob);
    // sub_4066C0: releases the first unlocked job of the type that matches (nValue, nParam);
    // true when one was found.
    bool RemoveJob(BYTE byType, int nValue, int nParam);
    // sub_406750: the first job of the type, NULL when there is none.
    AsyncJob* FindJob(BYTE byType);

public:
    DWORD                   m_dwLastTick;   // +04
    std::list<AsyncJob*>   m_listJob;      // +08
};

C_ASSERT(sizeof(CAsyncJobMgr) == 0x14);

// The kinds of AJStateChanger (m_byType). Kinds 7, 8, 9 and 13 assert.
enum
{
    AJ_STATE_SLOT124        = 0,
    AJ_STATE_SLOT343        = 1,
    AJ_STATE_PC_BYTE6       = 2,
    AJ_STATE_PC_BYTE7       = 3,
    AJ_STATE_SLOT198        = 4,
    AJ_STATE_SLOT342        = 5,
    AJ_STATE_PC_CLEAR_FLAGS = 6,
    AJ_STATE_PC_JOB      = 10,
    AJ_STATE_TELEPORT       = 11,
    AJ_STATE_PC_BYTE11      = 12,
    AJ_STATE_PC_BYTE13         = 14,
};

// The teleport targets of AJ_STATE_TELEPORT (m_nTarget).
enum
{
    AJ_TARGET_TOWN          = 0,    // the character goes back to town
    AJ_TARGET_RECORD_48     = 1,    // m_pTarget: a record with the WORD at +0x48
    AJ_TARGET_RETURN_A      = 2,
    AJ_TARGET_RETURN_B      = 3,
    AJ_TARGET_HOME          = 4,    // the place of +0x84
    AJ_TARGET_POINT         = 5,    // m_pTarget: an AJ_TELEPORT_POINT the job owns
    AJ_TARGET_SLOT183       = 6,
    AJ_TARGET_RECORD_2C     = 7,    // m_pTarget: a record with the WORD at +0x2C
};

// m_pTarget of AJ_TARGET_POINT (freed by Clear).
struct AJ_TELEPORT_POINT
{
    DWORD   dwWorldRegion;          // +00
    WORD    wRegionID;              // +04
    WORD    w06;                    // +06
    Vector3 vPos;                   // +08
};

// The reference records of AJ_TARGET_RECORD_* (also the teleport map +0xB8 of the reference
// data): the rows of _RefTeleport, with the two ways to read a place from one.
struct AJ_POINT_RECORD : public RefTeleportRow
{
    // sub_4076F0 / sub_407760: region (0 without one), position and the WORD GenAreaRadius /
    // GenWorldID of the row.
    void Get2C(Vector3* pPos, WORD* pwRegion, WORD* pwOut) const; // 0x4076F0
    void Get48(Vector3* pPos, WORD* pwRegion, WORD* pwOut) const; // 0x407760
};

// AJStateChanger (vftable 0xadf210, 0x1C bytes): after m_fTimer seconds applies the state
// change m_byType with m_byValue to the owner; AJ_STATE_TELEPORT moves it.
struct AJStateChanger : public AsyncJob
{
public:
    virtual void Init(CGObjChar* pOwner);                       // 0 (0x405ee0)
    virtual void Clear();                                       // 1 (0x406410)
    virtual int Update(float fElapsed);                         // 2 (0x405f70)
    virtual void ReturnToPool();                                // 3 (0x405f30)
    virtual BOOL IsMatch(int nType, int nValue);                // 4 (0x4063e0)
    virtual BYTE GetType()                      { return m_byType; }    // 5 (0x405f00)

public:
    CGObjChar*  m_pOwner;           // +08
    BYTE        m_byType;           // +0C
    BYTE        m_byValue;          // +0D
    BYTE        ab0E[2];            // +0E
    float       m_fTimer;           // +10
    int         m_nTarget;          // +14 AJ_TARGET_*
    void*       m_pTarget;          // +18

public:
    // Former free functions (R4b, AJStateChanger placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no AJStateChanger.
    // sub_405F10: a state changer from the pool, initialised for the owner.
    static AJStateChanger* New(CGObjChar* pOwner);          // 0x405F10
};

C_ASSERT(FIELD_OFFSET(AJStateChanger, m_pOwner) == 0x08);
C_ASSERT(FIELD_OFFSET(AJStateChanger, m_fTimer) == 0x10);
C_ASSERT(sizeof(AJStateChanger) == 0x1C);

// The pool of the state changers (static object 0xCC3EA0: dynamic initializer sub_406850, exit
// destructor sub_406910; CQue_AJStateChanger is its free list).
extern CChunkAllocatorST<AJStateChanger> g_AJStateChangerPool;

