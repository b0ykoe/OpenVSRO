#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "BSNet/Session.h"                  // CClassLink
#include "SR_GameServer/GObj.h"
#include "BSNet/ScheduledCallbacker.h"
#include "BSLib/SingletonT.h"

class CByteStream;

class CEventDaemon_Action;

struct ED_Job;

// GEventDaemon.h: CGEventDaemon (vftable 0xB023C4, 300 slots; CBase at +4 with vftable 0xB02878,
// 0x190 bytes), the event daemon game object: a GM's event job (ED_Job) runs its actions
// (CEDA_ObjSpawner / CEDA_MessageShower) every m_dw28 seconds of the job until the tick count
// is reached, then the daemon ends (SetLifeState 3). Linked in CClassLink<CGEventDaemon>
// (0xC826DC .. 0xC826EC), pooled in s_Pool (0xD15588).
class CGEventDaemon : public CGObj
{
public:
    // sub_6118F0 (pool block constructor): the link (linked at once only with the class's
    // auto-link flag), no job, no ticks, the life state pointer (+0x30) to m_byLifeState.
    CGEventDaemon();
    // sub_6119C0 (vector deleting 0x613C40, through the CBase thunk 0x6147F0): the members
    // (the scheduler, the action vector, the link), then CGObj's.
    virtual ~CGEventDaemon();

    // CGEventDaemon::vf00 (0x611A70): CGObj::Reset, no job, no ticks, the link linked again.
    virtual void Reset();                                                   // 0
    // ReturnConst_0_6 (0x559C70)
    virtual int IsSkillObject() { return 0; }                               // 48
    // CGEventDaemon::vf211 (0x611EB0): the first tick before the first update, then the
    // scheduler runs fElapsed * 1000 milliseconds.
    virtual void Update(float fElapsed);                                    // 211
    // CGEventDaemon::vf212 (0x611C40): dwArg5 is the ED_Job.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // CGEventDaemon::vf213 (0x611890): back to s_Pool when taken (+0x140), else logged.
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    // CGEventDaemon::vf214 (0x611AA0): the link, the job (unregistered at the manager, then
    // deleted), the actions (released), the ticks and the scheduler entries go; CGObj's slot.
    virtual void Release();                                                 // 214
    virtual void SetID64(__int64 nID64) {}                                  // 223 0x9371F0
    // 224 0x52DB70 (xor eax, eax: the high DWORD is what edx holds; 0 here)
    virtual __int64 GetID64() { return 0; }
    // CGEventDaemon::vf294 (0x611E90): the record (slot 10), then the WORD 0x74.
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294

    // sub_611FB0 (daemon in eax; the CEDA_ObjSpawner spawns): the name of the daemon's job,
    // NULL without a job.
    const char* GetJobName();                                   // 0x611FB0
    // sub_611FD0 (daemon in eax; sub_6121A0 = FindFirstActionByName): the first action of the
    // daemon, 0 when it has none.
    DWORD_PTR GetFirst164();                                        // 0x611FD0

    // sub_611F10 (the scheduler's callback, period m_dw28 seconds of the job): a tick: every
    // action's slot 3 (tick, tick count) while the tick count is not exceeded, else the life
    // state 3 (slot 124: 3, 0xFF, 0.0).
    void OnTick();
    // sub_611DB0 (job +0x20 in eax, daemon in ebx; Initialize): the tick counter 0 and the tick
    // count: m_dw2C of the job with m_by20 set, else the seconds from the packed time m_dw24 to
    // the packed time m_dw2C divided by m_dw28 (a negative or too short span asserts and gives
    // 0, the count stays). eax: the count (or 0).
    int InitTickCount(const ED_Job* pJob);
    // sub_612240 (__stdcall name; CGObjMob::KillEventDaemon, the manager asserted by the
    // caller): the first daemon of the class link whose job name equals the name
    // (CompareStringA 0x400, flags 0) dies (slot 124: 3, 0xFF, 0.0). eax: slot 124's result or
    // the iterator (ignored).
    static void KillByName(const std::string* pName);
    // sub_6121A0 (__stdcall name; CGObjMob::FindEventDaemon, the manager asserted by the
    // caller): the first action (GetFirst164, the object spawner of a monster's daemon) of the
    // first daemon of the class link whose job name equals the name (CompareStringA 0x400,
    // flags 0); NULL without one. Formerly EventDaemon_FindByName (typed as the daemon).
    static CEventDaemon_Action* FindFirstActionByName(const std::string* pName);

    // 0xD15588 (dynamic initializer sub_612C10 with the constructor arguments, 500 per block).
    static CChunkAllocatorST<CGEventDaemon> s_Pool;

public:
    CClassLink<CGEventDaemon>           m_Link;         // +14C
    BYTE                                m_byLifeState;  // +15C (CGObj +0x30 points here)
    BYTE                                m_by15D;        // +15D
    ED_Job*                             m_pJob;         // +160 (deleted by ED_Job::dtor at the end)
    std::vector<CEventDaemon_Action*>   m_vecAction;    // +164 the actions of the job
    DWORD                               m_dwTick;       // +174 the ticks done
    DWORD                               m_dwTickCount;  // +178 the ticks to do
    CScheduledCallbacker<CGEventDaemon, DWORD> m_Scheduler;   // +17C
};

C_ASSERT(FIELD_OFFSET(CGEventDaemon, m_Link) == 0x14C);

C_ASSERT(FIELD_OFFSET(CGEventDaemon, m_byLifeState) == 0x15C);

C_ASSERT(FIELD_OFFSET(CGEventDaemon, m_pJob) == 0x160);

C_ASSERT(FIELD_OFFSET(CGEventDaemon, m_vecAction) == 0x164);

C_ASSERT(FIELD_OFFSET(CGEventDaemon, m_dwTick) == 0x174);

C_ASSERT(FIELD_OFFSET(CGEventDaemon, m_Scheduler) == 0x17C);

C_ASSERT(sizeof(CGEventDaemon) == 0x190);

// ---------------------------------------------------------------------------------------------
// CEventDaemonMgr (vftable 0xB02894, 1 slot, 0x10 bytes; the object 0xD6A9AC, its getter
// sub_4C27B0; formerly CManager_D6A9AC): the event daemons of the registered GM jobs by job
// name. The constructor sub_6116F0 / destructor sub_611770 (vf00 0x6117E0) are in
// EventDaemonMgr.cpp.

class CEventDaemonMgr : public CSingletonT<CEventDaemonMgr>
{
public:
    typedef std::map<std::string, CGEventDaemon*> DaemonMap;

    // sub_6116F0 (the dynamic initializer of the static object 0xD15574): asserted when the
    // singleton is set already; 0xD6A9AC = this, then the map.
    CEventDaemonMgr();
    // sub_611770: RemoveAllDaemons, the map, 0xD6A9AC = NULL.
    virtual ~CEventDaemonMgr();                                             // 0

    // CEventDaemonMgr::CheckEventJobValidity (0x612410, manager in eax, job pushed): a job name
    // already in the map is logged ("CEventDaemonMgr::CheckEventJobValidity() - Already
    // Registered Job! [%s]") and refused; otherwise every action (a NULL action is asserted and
    // read) must be of the same kind as to kind 1 (all kind 1 or none). TRUE when valid.
    BOOL CheckEventJobValidity(ED_Job* pJob);
    // CEventDaemonMgr::CheckEventJobValidity_wrap (0x6120B0; job in eax, manager and world /
    // layer pushed; the GM's event job command; formerly EventDaemonMgr_CheckEventJobValidity):
    // CheckEventJobValidity != 0. The world / layer is not used.
    BOOL CheckEventJobValidityWrap(ED_Job* pJob, DWORD dwWorldLayer);
    // CEventDaemonMgr::GenerateEventDaemon (0x612360; job in ebx, place pushed; no manager): a
    // new record of the shard's table 0x1D (slot 5 of the record) becomes the event daemon of
    // the job at the place (CGObjFactory::CreateNPC with the job as init data, 1). NULL:
    // asserted, "CEventDaemonMgr::GenerateEventDaemon(): failed to create EventJob! [%s]" and
    // the record goes back to its table.
    static CGObjChar* GenerateEventDaemon(ED_Job* pJob, DWORD dwPlace);
    // sub_6120D0 (__stdcall manager, name by value; CGEventDaemon::Release, the GM command;
    // formerly EventDaemonMgr_UnregisterJob): the job of the name leaves the map (find).
    void UnregisterJob(std::string strName);
    // sub_612020 (manager in eax; the destructor): every daemon of the map leaves the game
    // (Game_RemoveObject), then the map is emptied.
    void RemoveAllDaemons();

public:
    DaemonMap           m_mapDaemon;        // +04 by job name
};

C_ASSERT(sizeof(CEventDaemonMgr) == 0x10);

// The 8-byte member pointer of CGEventDaemon makes the entries 24 bytes, as in the original.
typedef CScheduledCallbacker<CGEventDaemon, DWORD> CGEventDaemonScheduler;
C_ASSERT(sizeof(CGEventDaemonScheduler::SCHEDULE) == 0x18);
