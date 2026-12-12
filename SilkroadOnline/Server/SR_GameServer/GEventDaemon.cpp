#include "SR_GameServer/GEventDaemon.h"

#include <vector>

#include "BSLib/BSDebug.h"
#include "BSLib/DB/Database.h"
#include "ServerCommon/ShardDB.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/EventDaemon_Action.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/Game.h"                 // CGame::RemoveObject
#include "SR_GameServer/GameServerExtern.h"     // GetSingleton_CGame
#include "SR_GameServer/GObjFactory.h"          // GObjPool_New5_3
#include "SR_GameServer/GObjMob.h"              // g_pEventDaemonMgr
#include "SR_GameServer/Object/GObjPC_MsgHandler_SpecialCommand.h"     // ED_Job

namespace
{

// CDateTime::ctor_Components_wrap_6C1E30 of a packed local time (PackedDateTime.h).
CDateTime EventDaemon_PackedToDateTime(DWORD dwPacked)
{
    return CDateTime((dwPacked & 0x3F) + 2000, (dwPacked >> 6) & 0xF, (dwPacked >> 10) & 0x1F,
                     (dwPacked >> 15) & 0x1F, (dwPacked >> 20) & 0x3F, dwPacked >> 26);
}

}  // namespace

// Pool 0xD15588 (dynamic initializer sub_612C10; its SetName helper sub_613170 was not dumped,
// the name is the class name like the other game object pools).
CChunkAllocatorST<CGEventDaemon> CGEventDaemon::s_Pool(NULL, 0, 500, "CGEventDaemon");

// ---------------------------------------------------------------------------------------------
// CGEventDaemon

// sub_6118F0: the link's constructor clears its flag (and links only with ms_bAutoLink).
CGEventDaemon::CGEventDaemon()
{
    m_byLifeState = 0;
    m_by15D = 0;
    m_pJob = NULL;
    m_dwTick = 0;
    m_dwTickCount = 0;
    m_pLifeState = &m_byLifeState;
}

// sub_6119C0: the members only.
CGEventDaemon::~CGEventDaemon()
{
}

// CGEventDaemon::vf00 (0x611A70)
void CGEventDaemon::Reset()
{
    CGObj::Reset();
    m_pJob = NULL;
    m_dwTick = 0;
    m_dwTickCount = 0;
    m_Link.Link();
}

// CGEventDaemon::vf211 (0x611EB0): the elapsed time goes to the scheduler as a truncated
// 64-bit millisecond count (its low DWORD).
void CGEventDaemon::Update(float fElapsed)
{
    if (!m_dwTick)
        OnTick();
    m_Scheduler.Tick((DWORD)(__int64)(fElapsed * 1000.0));
}

// CGEventDaemon::vf212 (0x611C40): an action of an unknown type asserts, is logged and skipped;
// an action whose Init fails goes back to its pool (slot 4). FALSE when CGObj's fails, without a
// job or without ticks; then the actions made so far stay in the vector.
BOOL CGEventDaemon::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                               DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObj::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5) || !dwArg5)
        return 0;
    ED_Job* pJob = (ED_Job*)dwArg5;
    if (m_pJob)
        BSAssertFail();
    for (std::vector<ED_Action*>::iterator it = pJob->m_vecAction.begin();
         it != pJob->m_vecAction.end(); ++it)
    {
        ED_Action* pData = *it;
        CEventDaemon_Action* pAction;
        if (pData->m_nType == ED_ACTION_SPAWN_GOBJ)
        {
            pAction = CEDA_ObjSpawner::New();
        }
        else if (pData->m_nType == ED_ACTION_SHOW_MSG)
        {
            pAction = CEDA_MessageShower::New();
        }
        else
        {
            BSAssertFail();
            LogPrintf(0x2000000, "CGEventDaemon::Create() - unsupported action type[%d]",
                      pData->m_nType);
            continue;
        }
        if (pAction)
        {
            if (pAction->Init((DWORD_PTR)this, (DWORD_PTR)pData))
                m_vecAction.push_back(pAction);
            else
                pAction->Release();
        }
    }
    if (InitTickCount(pJob) <= 0)
        return 0;
    m_Scheduler.Register(1000 * pJob->m_dw28, this, &CGEventDaemon::OnTick);
    m_pJob = pJob;
    return 1;
}

// CGEventDaemon::vf213 (0x611890)
void CGEventDaemon::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGEventDaemon");
}

// CGEventDaemon::vf294 (0x611E90)
void CGEventDaemon::WriteToStream(CByteStream* pStream, int nMode)
{
    m_pRecord->Write(pStream, nMode);
    pStream->Write<WORD>(0x74);
}

// sub_611FB0
const char* CGEventDaemon::GetJobName()
{
    if (!m_pJob)
        return NULL;
    return m_pJob->m_strName.c_str();
}

// sub_611FD0
DWORD_PTR CGEventDaemon::GetFirst164()
{
    if (m_vecAction.begin() == m_vecAction.end())
        return 0;
    return (DWORD_PTR)*m_vecAction.begin();
}

// sub_611F10: the counter compare is signed.
void CGEventDaemon::OnTick()
{
    if ((int)++m_dwTick > (int)m_dwTickCount)
    {
        SetLifeState(3, 0xFF, 0.0f);
        return;
    }
    for (std::vector<CEventDaemon_Action*>::iterator it = m_vecAction.begin();
         it != m_vecAction.end(); ++it)
        (*it)->OnTick(m_dwTick, m_dwTickCount);
}

// sub_611DB0
int CGEventDaemon::InitTickCount(const ED_Job* pJob)
{
    m_dwTick = 0;
    if (pJob->m_by20)
    {
        m_dwTickCount = pJob->m_dw2C;
        return (int)pJob->m_dw2C;
    }
    CDateTime dtStart = EventDaemon_PackedToDateTime(pJob->m_dw24);
    CDateTime dtEnd = EventDaemon_PackedToDateTime(pJob->m_dw2C);
    int nSeconds = (dtEnd - dtStart).m_lSpan;           // sub_975530 (end in ecx, start in edx)
    int nPeriod = (int)pJob->m_dw28;
    if (nSeconds < 0 || nSeconds < nPeriod)
    {
        BSAssertFail();
        return 0;
    }
    int nCount = nSeconds / nPeriod;
    m_dwTickCount = nCount;
    return nCount;
}

// ---------------------------------------------------------------------------------------------
// Chunk 86

// sub_612240
void CGEventDaemon::KillByName(const std::string* pName)
{
    for (CClassLink<CGEventDaemon>* pLink = CClassLink<CGEventDaemon>::IterFirst(); pLink;
         pLink = CClassLink<CGEventDaemon>::IterNext())
    {
        CGEventDaemon* pDaemon =
            (CGEventDaemon*)((BYTE*)pLink - FIELD_OFFSET(CGEventDaemon, m_Link));
        const char* pszName = pName->c_str();
        const char* pszJob = pDaemon->GetJobName();
        int nName = lstrlenA(pszName);
        int nJob = lstrlenA(pszJob);
        if (CompareStringA(0x400, 0, pszJob, nJob, pszName, nName) == CSTR_EQUAL)
        {
            pDaemon->SetLifeState(3, 0xFF, 0.0f);
            return;
        }
    }
}

// sub_6121A0 (chunk 94): the same walk as KillByName (the daemon link at +0x14C).
CEventDaemon_Action* CGEventDaemon::FindFirstActionByName(const std::string* pName)
{
    for (CClassLink<CGEventDaemon>* pLink = CClassLink<CGEventDaemon>::IterFirst(); pLink;
         pLink = CClassLink<CGEventDaemon>::IterNext())
    {
        CGEventDaemon* pDaemon =
            (CGEventDaemon*)((BYTE*)pLink - FIELD_OFFSET(CGEventDaemon, m_Link));
        const char* pszName = pName->c_str();
        const char* pszJob = pDaemon->GetJobName();
        int nName = lstrlenA(pszName);
        int nJob = lstrlenA(pszJob);
        if (CompareStringA(0x400, 0, pszJob, nJob, pszName, nName) == CSTR_EQUAL)
            return (CEventDaemon_Action*)pDaemon->GetFirst164();
    }
    return NULL;
}

// CEventDaemonMgr::CheckEventJobValidity (0x612410)
BOOL CEventDaemonMgr::CheckEventJobValidity(ED_Job* pJob)
{
    if (m_mapDaemon.find(pJob->m_strName) != m_mapDaemon.end())
    {
        LogPrintf(0x2000000, "CEventDaemonMgr::CheckEventJobValidity() - Already Registered Job! [%s]",
                  pJob->m_strName.c_str());
        return FALSE;
    }
    DWORD dwKind = 0xFFFF;
    for (std::vector<ED_Action*>::iterator it = pJob->m_vecAction.begin();
         it != pJob->m_vecAction.end(); ++it)
    {
        ED_Action* pAction = *it;
        if (!pAction)
            BSAssertFail();
        DWORD dwActionKind = (DWORD)pAction->m_nType;
        if (dwKind != 0xFFFF)
        {
            if (dwKind == 1)
            {
                if (dwActionKind != 1)
                    return FALSE;
            }
            else if (dwActionKind == 1)
            {
                return FALSE;
            }
        }
        dwKind = dwActionKind;
    }
    return TRUE;
}

// CEventDaemonMgr::CheckEventJobValidity_wrap (0x6120B0)
BOOL CEventDaemonMgr::CheckEventJobValidityWrap(ED_Job* pJob, DWORD /*dwWorldLayer*/)
{
    return CheckEventJobValidity(pJob) != 0;
}

// CEventDaemonMgr::GenerateEventDaemon (0x612360)
CGObjChar* CEventDaemonMgr::GenerateEventDaemon(ED_Job* pJob, DWORD dwPlace)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x1D);
    CDBRecord* pRecord = pTable->CreateRecord();
    pRecord->InitData();
    CGObjChar* pDaemon = CGObjFactory::CreateNPC(dwPlace, pRecord, NULL, pJob, 1);
    if (!pDaemon)
    {
        BSAssertFail();
        LogPrintf(0x2000000, "CEventDaemonMgr::GenerateEventDaemon(): failed to create EventJob! [%s]",
                  pJob->m_strName.c_str());
        pTable->FreeRecord(pRecord);
        return NULL;
    }
    return pDaemon;
}

// ---------------------------------------------------------------------------------------------
// Chunk 108

// sub_611850 (GObjIDAllocator, TypeID 5-3): an event daemon from the pool (the pool's Alloc
// inlined), reset (slot 0) and marked in use (+0x140).
CGObj* GObjPool_New5_3()
{
    return GObjPool_New(CGEventDaemon::s_Pool);
}

// CGEventDaemon::vf214 (0x611AA0): the link goes; a daemon with a job unregisters the job's name
// at the manager (asserted), the tick counter is 0, every action is released (slot 4) and the
// vector emptied, the job deleted, the life state bytes 0, the scheduler's entries emptied;
// then CGObj's slot 214.
void CGEventDaemon::Release()
{
    m_Link.Unlink();                                                        // sub_612560
    if (m_pJob)
    {
        std::string strName(m_pJob->m_strName, 0, std::string::npos);    // sub_402090
        if (!g_pEventDaemonMgr)
            BSAssertFail();
        g_pEventDaemonMgr->UnregisterJob(strName);
    }
    m_dwTick = 0;
    for (std::vector<CEventDaemon_Action*>::iterator it = m_vecAction.begin();
         it != m_vecAction.end(); ++it)
    {
        (*it)->Release();
    }
    m_vecAction.erase(m_vecAction.begin(), m_vecAction.end());
    if (m_pJob)
    {
        delete m_pJob;
        m_pJob = NULL;
    }
    m_byLifeState = 0;
    m_by15D = 0;
    m_Scheduler.m_vecSchedules.erase(m_Scheduler.m_vecSchedules.begin(),
                                 m_Scheduler.m_vecSchedules.end());            // sub_4AC550
    CGObj::Release();
}

// sub_612020 (manager in eax; the destructor sub_611770): every daemon of the map leaves the
// game (Game_RemoveObject), then the map is emptied.
void CEventDaemonMgr::RemoveAllDaemons()
{
    for (DaemonMap::iterator it = m_mapDaemon.begin(); it != m_mapDaemon.end(); ++it)
        GetSingleton_CGame()->RemoveObject(GObj_Cast(it->second));         // sub_485E50
    m_mapDaemon.clear();
}

// sub_6120D0 (__stdcall manager, name by value; CGEventDaemon::Release): the job of the name
// leaves the map (find; nothing without it).
void CEventDaemonMgr::UnregisterJob(std::string strName)
{
    DaemonMap::iterator it = m_mapDaemon.find(strName);                    // sub_612BA0
    if (it != m_mapDaemon.end())
        m_mapDaemon.erase(it);                                              // sub_6128A0
}
