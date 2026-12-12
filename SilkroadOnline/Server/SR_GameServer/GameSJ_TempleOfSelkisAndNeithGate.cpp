#include "SR_GameServer/GameSJ_TempleOfSelkisAndNeithGate.h"

#include "ServerCommon/ReferenceData.h"            // CReferenceData
#include "ServerCommon/RefRecords.h"               // RefGameWorld

#include <string.h>
#include <string>

#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/EventArg.h"            // CGameWorldMgr::FindByCodeName
#include "SR_GameServer/GameExtern.h"
#include "ServerFramework/ServerBody.h"           // g_pSelfBody
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameWorldMgr
#include "SR_GameServer/GameWorld.h"           // CGameWorld::SendToInstance
#include "SR_GameServer/GameWorldExtern.h"     // GetSingleton_CPublicInstanceWorldMgr
#include "SR_GameServer/GObj.h"                // CReferenceData::FindWorldRef
#include "SR_GameServer/PublicInstance.h"      // CPublicInstanceWorldMgr::UnbindWorldLayer
#include "SR_GameServer/Transaction.h"         // CLogBuilder::LogSchedule
#include "SR_GameServer/GObjRelationMgr.h"     // GameMsg_Alloc
#include "SR_GameServer/MainProcess.h"         // GetSingleton_CMainProcess (m_ShardInfo)
#include "SR_GameServer/SiegeFortressMgr.h"    // CSiegeFortressMgr::Broadcast
#include "BSLib/BSDebug.h"
#include "SR_GameServer/RocTopManager.h"
#include "SR_GameServer/BattleArenaInfoFlag.h" // CBattleArenaManager
#include "SR_GameServer/GameTime.h"            // g_fExpRatio
#include "SR_GameServer/GObjStruct.h"          // CGObjStruct::AttachTeleportByCodeName
#include "SR_GameServer/TriggeredActor.h"      // CFlagWorldManager
#include "NavMesh_new/RegionManagerBody.h"     // IRegionManager::ResolveCell
#include "SR_GameServer/DataDrivenGameWorld.h" // CDataDrivenGameWorld::AddLayerObject
#include "SR_GameServer/Game.h"                // GAME_GATE
#include "SR_GameServer/GObjChar.h"            // CGObjChar

namespace
{

const WORD MSG_TEMPLE_WORLD_NOTIFY  = 0x300C;

const WORD TEMPLE_WORLD_NOTIFY_KIND = 0x0C17;

inline DWORD ScheduleLogLevel()
{
    return GameSJ_ScheduleLogLevel();
}

inline void LogScheduleJob(const NewSchedule::IScheduleJob* pJob)
{
    GameSJ_LogSchedule(pJob);
}

}  // namespace

// The level of the schedule log lines (rewrite helper; inlined in the binary).
DWORD GameSJ_ScheduleLogLevel()
{
    return g_GameScheduleExecutor.m_dw14 != 1 ? 0 : 0x2000001;
}

// The _LogSchedule of a job (rewrite helper; inlined in the binary).
void GameSJ_LogSchedule(const NewSchedule::IScheduleJob* pJob)
{
    const char* pszState = "Start";
    if (pJob->m_Info.bBegin != 1)
        pszState = "End";
    DWORD dwServerID = g_pSelfBody ? g_pSelfBody->wID : (DWORD)-1;
    std::string strState(pszState, strlen(pszState));
    std::string strDefine(pJob->m_Info.strDefine, 0, std::string::npos);
    std::string strModule("SR_GameServer", 13);
    GetSingleton_CLogBuilder()->LogSchedule(strModule, dwServerID, strDefine,
                                            pJob->m_Info.dwScheduleID, strState);
}

// 0xD161F4 (dynamic initializer sub_674D70, atexit destructor sub_975750).
CGame_ScheduleExecutor g_GameScheduleExecutor;

// ---------------------------------------------------------------------------------------------
// The constructors of the game schedule jobs (chunk 95)

// IGame_ScheduleJob::ctor (0x674ED0): the base (sub_674AD0, the inline
// NewSchedule::IScheduleJob constructor), then the vftable.
IGame_ScheduleJob::IGame_ScheduleJob()
{
}

// CGameSJ_ChinsTomb::ctor
CGameSJ_ChinsTomb::CGameSJ_ChinsTomb()
{
    SetDefineName(std::string("SCHEDULE_DEF_CHINS_TOMB", 0x17));
}

// CGameSJ_TempleOfSelkisAndNeithGate::ctor
CGameSJ_TempleOfSelkisAndNeithGate::CGameSJ_TempleOfSelkisAndNeithGate()
{
    SetDefineName(std::string("SCHEDULE_DEF_EGYPT_TEMPLE_OF_SELKIS_AND_NEITH", 0x2D));
}

// CGameSJ_TempleOfAnubisAndIsisGate::ctor
CGameSJ_TempleOfAnubisAndIsisGate::CGameSJ_TempleOfAnubisAndIsisGate()
{
    SetDefineName(std::string("SCHEDULE_DEF_EGYPT_TEMPLE_OF_ANUBIS_AND_ISIS", 0x2C));
}

// CGameSJ_TempleOfHaroerisGate::ctor
CGameSJ_TempleOfHaroerisGate::CGameSJ_TempleOfHaroerisGate()
{
    SetDefineName(std::string("SCHEDULE_DEF_EGYPT_TEMPLE_HAROERIS_AND_SETH", 0x2B));
}

// CGameSJ_FlagWorldParticipation::ctor: m_by70 0 before the define, m_dw74 0 after it.
CGameSJ_FlagWorldParticipation::CGameSJ_FlagWorldParticipation()
{
    m_by70 = 0;
    SetDefineName(std::string("SCHEDULE_DEF_FLAG_WORLD_PARTICIPATION", 0x25));
    m_dw74 = 0;
}

// CGameSJ_FlagWorld::ctor (m_by70 is not initialised)
CGameSJ_FlagWorld::CGameSJ_FlagWorld()
{
    SetDefineName(std::string("SCHEDULE_DEF_FLAG_WORLD", 0x17));
}

// CGameSJ_SiegePeriod::ctor (the two times are not initialised)
CGameSJ_SiegePeriod::CGameSJ_SiegePeriod()
{
    SetDefineName(std::string("SCHEDULE_DEF_SIEGE_PERIOD", 0x19));
}

// ---------------------------------------------------------------------------------------------
// The constructors of chunk 111 (__stdcall in the binary: the base, the vftable, then the
// define through NewSchedule::IScheduleJob::SetDefineName, the game server's copy 0x674B40).
// No member is initialised.

// CGameSJ_SpecialGoodsSelling::ctor (m_dtSellBegin / m_bSelling are set by slot 1)
CGameSJ_SpecialGoodsSelling::CGameSJ_SpecialGoodsSelling()
{
    SetDefineName(std::string("SCHEDULE_DEF_SPECIAL_GOODS_SELL", 0x1F));
}

// CGameSJ_SiegeRequestPeriod::ctor (the two times are not initialised)
CGameSJ_SiegeRequestPeriod::CGameSJ_SiegeRequestPeriod()
{
    SetDefineName(std::string("SCHEDULE_DEF_SIEGE_REQUEST_PERIOD", 0x21));
}

// CGame_SiegeTaxPeriod::ctor
CGame_SiegeTaxPeriod::CGame_SiegeTaxPeriod()
{
    SetDefineName(std::string("SCHEDULE_DEF_SIEGE_TAX_PERIOD", 0x1D));
}

// CGmaeSJ_EUBusinessEventUpdate::ctor
CGmaeSJ_EUBusinessEventUpdate::CGmaeSJ_EUBusinessEventUpdate()
{
    SetDefineName(std::string("SCHEDULE_DEF_EVENT_EUBUSINESS", 0x1D));
}

// CGameSJ_BattleArenaScheduleParticipation::ctor (0x675B30): the base and the vftable only.
CGameSJ_BattleArenaScheduleParticipation::CGameSJ_BattleArenaScheduleParticipation()
{
}

// CGame_BattleArenaSchedule::ctor (0x675CE0): the base and the vftable only.
CGame_BattleArenaSchedule::CGame_BattleArenaSchedule()
{
}

// The concrete battle arena jobs: ctor (define) and slot 2 (operator new of the class size).
#define GAME_BATTLE_ARENA_JOB_BODY(Class, Define)                                              \
Class::Class()                                                                                 \
{                                                                                              \
    SetDefineName(std::string(Define, sizeof(Define) - 1));                                    \
}                                                                                              \
NewSchedule::IScheduleJob* Class::CreateInstance()                                             \
{                                                                                              \
    Class* pJob = new Class;                                                                   \
    m_pInstance = pJob;                                                                        \
    return pJob;                                                                               \
}

// 0x675A30 / 0x675AC0
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaRandomParticipation,
                           "SCHEDULE_DEF_BATTLE_ARENA_RANDOM_PARTICIPATION")
// 0x675D90 / 0x675E20
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaPartyParticipation,
                           "SCHEDULE_DEF_BATTLE_ARENA_PARTY_PARTICIPATION")
// 0x675F90 / 0x676020
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaGuildParticipation,
                           "SCHEDULE_DEF_BATTLE_ARENA_GUILD_PARTICIPATION")
// 0x676190 / 0x676220
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaJobParticipation,
                           "SCHEDULE_DEF_BATTLE_ARENA_JOB_PARTICIPATION")
// 0x675BE0 / 0x675C70
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaRandom, "SCHEDULE_DEF_BATTLE_ARENA_RANDOM")
// 0x675E90 / 0x675F20
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaParty, "SCHEDULE_DEF_BATTLE_ARENA_PARTY")
// 0x676090 / 0x676120
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaGuild, "SCHEDULE_DEF_BATTLE_ARENA_GUILD")
// 0x676290 / 0x676320
GAME_BATTLE_ARENA_JOB_BODY(CGame_BattleArenaJob, "SCHEDULE_DEF_BATTLE_ARENA_JOB")

#undef GAME_BATTLE_ARENA_JOB_BODY

// ---------------------------------------------------------------------------------------------
// The default jobs of the executor (sub_676490)

namespace
{

// One step of sub_676490: a new job of the class (NULL when new fails), registered at the
// executor (sub_975A80: 0 for a NULL job, else 1); a failed registration is logged.
template <class T>
void RegisterDefaultJob(CGame_ScheduleExecutor* pExecutor, const char* pszName)
{
    T* pJob = new T;
    if (!pExecutor->RegisterJob(pJob))
    {
        LogPrintf(0x2000001, "ScheduleExecutor : %s Default ScheduleJob Register Failed !!!",
                  pszName);
    }
}

}  // namespace

// sub_676490 (executor in esi; InitializeGame after CreateJobList): the prototypes of the
// twenty game schedule jobs, in the binary's order.
void CGame_ScheduleExecutor::RegisterDefaultJobs()
{
    RegisterDefaultJob<CGameSJ_SpecialGoodsSelling>(this, "CGameSJ_SpecialGoodsSelling");
    RegisterDefaultJob<CGameSJ_SiegeRequestPeriod>(this, "CGameSJ_SiegeRequestPeriod");
    RegisterDefaultJob<CGameSJ_SiegePeriod>(this, "CGameSJ_SiegePeriod");
    RegisterDefaultJob<CGame_SiegeTaxPeriod>(this, "CGame_SiegeTaxPeriod");
    RegisterDefaultJob<CGameSJ_Roc>(this, "CGameSJ_Roc");
    RegisterDefaultJob<CGameSJ_ChinsTomb>(this, "CGameSJ_ChinsTomb");
    RegisterDefaultJob<CGameSJ_TempleOfSelkisAndNeithGate>(this,
                                                           "CGameSJ_TempleOfSelkisAndNeithGate");
    RegisterDefaultJob<CGameSJ_TempleOfAnubisAndIsisGate>(this,
                                                          "CGameSJ_TempleOfAnubisAndIsisGate");
    RegisterDefaultJob<CGameSJ_TempleOfHaroerisGate>(this, "CGameSJ_TempleOfHaroerisGate");
    RegisterDefaultJob<CGameSJ_FlagWorldParticipation>(this, "CGameSJ_FlagWorldParticipation");
    RegisterDefaultJob<CGameSJ_FlagWorld>(this, "CGameSJ_FlagWorld");
    RegisterDefaultJob<CGame_BattleArenaRandomParticipation>(
        this, "CGame_BattleArenaRandomParticipation");
    RegisterDefaultJob<CGame_BattleArenaRandom>(this, "CGame_BattleArenaRandom");
    RegisterDefaultJob<CGame_BattleArenaPartyParticipation>(
        this, "CGame_BattleArenaPartyParticipation");
    RegisterDefaultJob<CGame_BattleArenaParty>(this, "CGame_BattleArenaParty");
    RegisterDefaultJob<CGame_BattleArenaGuildParticipation>(
        this, "CGame_BattleArenaGuildParticipation");
    RegisterDefaultJob<CGame_BattleArenaGuild>(this, "CGame_BattleArenaGuild");
    RegisterDefaultJob<CGame_BattleArenaJobParticipation>(this,
                                                          "CGame_BattleArenaJobParticipation");
    RegisterDefaultJob<CGame_BattleArenaJob>(this, "CGame_BattleArenaJob");
    RegisterDefaultJob<CGmaeSJ_EUBusinessEventUpdate>(this, "CGmaeSJ_EUBusinessEventUpdate");
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_ChinsTomb (chunk 60)

// CGameSJ_ChinsTomb::vf02
NewSchedule::IScheduleJob* CGameSJ_ChinsTomb::CreateInstance()
{
    CGameSJ_ChinsTomb* pJob = new CGameSJ_ChinsTomb;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_ChinsTomb::vf08. CMsg::Read returns the message in the rewrite; the binary's al of
// CGameSJ_ChinsTomb::vf05 (chunk 95). The order of the asserts and lookups is the binary's.
// Without the floor references or an instance the notice packet is released (as in the 0x3C92
// handler; the binary leaks it without an instance).
BOOL CGameSJ_ChinsTomb::OnBegin()
{
    CMsg* pNotice = g_pBSNet->AllocMsg(FALSE);
    pNotice->SetOpcode(0x300C);
    const BYTE* pFloor5 = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_QINSHI_FLOOR_5", 18)));
    const BYTE* pFloor6 = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_QINSHI_FLOOR_6", 0x12)));
    if (!pFloor5 || !pFloor6)
    {
        LogPrintf(0x2000000, "Can't open chin's tomb instance!! reference data is not exists!!");
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pNotice);
        return FALSE;
    }
    if (*(const WORD*)pFloor5 == 0xFFFF)
        BSAssertFail();
    DWORD dwKey5 = MAKELONG(*(const WORD*)pFloor5, m_w70);
    if (*(const WORD*)pFloor6 == 0xFFFF)
        BSAssertFail();
    DWORD dwKey6 = MAKELONG(*(const WORD*)pFloor6, m_w72);
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    CPublicInstance* pInst5 = g_pPublicInstanceWorldMgr->Find(&dwKey5);
    if (!pInst5)
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pNotice);
        return FALSE;
    }
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    if (pInst5 != g_pPublicInstanceWorldMgr->BindWorldLayer(LOWORD(dwKey5), HIWORD(dwKey5)))
        BSAssertFail();

    GOBJ_SPAWN_INFO info;
    GAME_POINT aPoint[5];
    for (int i = 0; i < 5; ++i)
        aPoint[i].InitTarget();
    info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;
    aPoint[0].dw00 = 2;
    aPoint[0].dw08 = MAKELONG(pInst5->m_w34, pInst5->m_w36);
    aPoint[0].wRegionID = 0x8003;
    aPoint[0].x = -1335.0f;
    aPoint[0].y = -42.0f;
    aPoint[0].z = 642.0f;
    info.vecPoint.push_back(aPoint[0]);

    CPublicInstance* pInst6 = NULL;
    if (!CGObjStruct::AttachTeleportByCodeName(1, std::string("STORE_TQ_SNAKEGATE"), info) ||
        (pInst6 = GetSingleton_CPublicInstanceWorldMgr()->Find(&dwKey6)) == NULL)
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pNotice);
        return FALSE;
    }
    if (pInst6 != GetSingleton_CPublicInstanceWorldMgr()->BindWorldLayer(LOWORD(dwKey6),
                                                                         HIWORD(dwKey6)))
        BSAssertFail();
    pInst5->LinkFloor6(pInst6);
    if (pInst5->m_pWorld)
        pInst5->m_pWorld->CheckWorldLayer((const WORD*)&dwKey5);
    if (pInst6->m_pWorld)
        pInst6->m_pWorld->CheckWorldLayer((const WORD*)&dwKey6);
    WORD wNotice = 0x0C10;
    pNotice->WriteBytes(&wNotice, 2);
    GetSingleton_CGameWorldMgr()->Broadcast(pNotice);
    LogPrintf(ScheduleLogLevel(), "Scheduleing :Chin's tomb gate is now opened!!");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_ChinsTomb::vf07 (chunk 95): the gate teleport detached and floor 5 unbound when its
// instance exists, floor 6 unbound when its instance exists; 0x300C {0x0C11} to every player.
// Without the floor references the notice packet is released. The binary returns 1 (0 on that
// path).
void CGameSJ_ChinsTomb::OnEnd(CDateTime& /*now*/)
{
    CMsg* pNotice = g_pBSNet->AllocMsg(FALSE);
    pNotice->SetOpcode(0x300C);
    const BYTE* pFloor5 = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_QINSHI_FLOOR_5", 18)));
    const BYTE* pFloor6 = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_QINSHI_FLOOR_6", 0x12)));
    if (!pFloor5 || !pFloor6)
    {
        LogPrintf(0x2000000, "Can't open chin's tomb instance!! reference data is not exists!!");
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pNotice);
        return;
    }
    WORD wWorld5 = *(const WORD*)pFloor5;
    if (wWorld5 == 0xFFFF)
        BSAssertFail();
    WORD wWorld6 = *(const WORD*)pFloor6;
    DWORD dwKey5 = MAKELONG(wWorld5, m_w70);
    if (wWorld6 >= 0xFFFF)
        BSAssertFail();
    DWORD dwKey6 = MAKELONG(wWorld6, m_w72);
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    if (g_pPublicInstanceWorldMgr->Find(&dwKey5))
    {
        CGObjStruct::DetachTeleportByCodeNameAlways(1, std::string("STORE_TQ_SNAKEGATE"));
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        g_pPublicInstanceWorldMgr->UnbindWorldLayer(wWorld5, m_w70);
    }
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    if (g_pPublicInstanceWorldMgr->Find(&dwKey6))
    {
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        g_pPublicInstanceWorldMgr->UnbindWorldLayer(wWorld6, m_w72);
    }
    WORD wNotice = 0x0C11;
    pNotice->WriteBytes(&wNotice, 2);
    GetSingleton_CGameWorldMgr()->Broadcast(pNotice);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : Chin's tomb gate is now closed!!");
    LogScheduleJob(this);
}

// CGameSJ_ChinsTomb::vf08. CMsg::Read returns the message in the rewrite; the binary's al of
// the second read is not kept (1 here).
BOOL CGameSJ_ChinsTomb::OnBeginMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x2000001, "ScheduleJob : Msg is NULL - Start(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    pMsg->Read(m_w70);
    pMsg->Read(m_w72);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_Roc (chunk 81; ctor and slot 7 chunk 110)

// CGameSJ_Roc::ctor (chunk 110). m_wLayer is not initialised.
CGameSJ_Roc::CGameSJ_Roc()
{
    SetDefineName(std::string("SCHEDULE_DEF_MEET_ROC", 0x15));
}

// CGameSJ_Roc::vf07 (chunk 110): the Roc top world closes (CManager_D6A9F8::Close with m_wLayer;
// g_pRocTopManager asserted), then the end log line and the schedule log. The binary returns 1.
void CGameSJ_Roc::OnEnd(CDateTime& /*now*/)
{
    if (!g_pRocTopManager)
        BSAssertFail();
    g_pRocTopManager->Close(m_wLayer);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_Roc is End !");
    LogScheduleJob(this);
}

// CGameSJ_Roc::vf02
NewSchedule::IScheduleJob* CGameSJ_Roc::CreateInstance()
{
    CGameSJ_Roc* pJob = new CGameSJ_Roc;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_Roc::vf05
BOOL CGameSJ_Roc::OnBegin()
{
    if (!g_pRocTopManager)
        BSAssertFail();
    g_pRocTopManager->Open(m_wLayer);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_Roc is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_Roc::vf08. CMsg::Read returns the message in the rewrite; the binary's al of the
// read is not kept (1 here).
BOOL CGameSJ_Roc::OnBeginMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x1000000, "ScheduleJob : Msg is NULL - Start(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    pMsg->Read(m_wLayer);
    return TRUE;
}

// CGameSJ_TempleOfHaroerisGate::vf02 (chunk 81; the other members are in
// GameSJ_TempleOfHaroerisGate.cpp)
NewSchedule::IScheduleJob* CGameSJ_TempleOfHaroerisGate::CreateInstance()
{
    CGameSJ_TempleOfHaroerisGate* pJob = new CGameSJ_TempleOfHaroerisGate;
    m_pInstance = pJob;
    return pJob;
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_TempleOfSelkisAndNeithGate (chunk 70; ctor and slot 9 chunk 95)

// CGameSJ_TempleOfSelkisAndNeithGate::vf01
BOOL CGameSJ_TempleOfSelkisAndNeithGate::SetScheduleInfo(const NewSchedule::sScheduleInfo& info)
{
    NewSchedule::IScheduleJob::SetScheduleInfo(info);
    m_by70 = 0;
    m_by71 = 0;
    m_by72 = 0;
    return TRUE;
}

// CGameSJ_TempleOfSelkisAndNeithGate::vf02
NewSchedule::IScheduleJob* CGameSJ_TempleOfSelkisAndNeithGate::CreateInstance()
{
    CGameSJ_TempleOfSelkisAndNeithGate* pJob = new CGameSJ_TempleOfSelkisAndNeithGate;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_TempleOfSelkisAndNeithGate::vf05
BOOL CGameSJ_TempleOfSelkisAndNeithGate::OnBegin()
{
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_TempleOfSelkisAndNeithGate is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_TempleOfSelkisAndNeithGate::vf07
void CGameSJ_TempleOfSelkisAndNeithGate::OnEnd(CDateTime& /*now*/)
{
    CloseGates();
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_TempleOfSelkisAndNeithGate is End !");
    LogScheduleJob(this);
}

// sub_67A700
void CGameSJ_TempleOfSelkisAndNeithGate::NotifyTempleWorld()
{
    CGameWorld* pWorld =
        GetSingleton_CGameWorldMgr()->FindByCodeName(std::string("INS_TEMPLE_DEFAULT", 18));
    if (!pWorld || !pWorld->GetRefRow())
        return;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_TEMPLE_WORLD_NOTIFY);
    WORD wKind = TEMPLE_WORLD_NOTIFY_KIND;
    pMsg->WriteBytes(&wKind, 2);
    pMsg->WriteBytes(&m_by71, 1);
    pMsg->WriteBytes(&m_by72, 1);
    pWorld->SendToInstance(1, pMsg);
}

// CGameSJ_TempleOfSelkisAndNeithGate::vf09 (chunk 96). The binary keeps no result.
void CGameSJ_TempleOfSelkisAndNeithGate::OnUpdateMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        LogPrintf(0x2000001, "ScheduleJob : Msg is NULL - Update(State) %s(Define)",
                  m_Info.strDefine.c_str());
        return;
    }
    pMsg->Read(m_by70);
    if (m_by70 == 1)
    {
        pMsg->Read(m_by71);
        pMsg->Read(m_by72);
        NotifyTempleWorld();
    }
    else if (m_by70 == 2)
    {
        pMsg->Read(m_Gate.dwWorldA);
        pMsg->Read(m_Gate.wLayerA);
        pMsg->Read(m_Gate.dwWorldB);
        pMsg->Read(m_Gate.wLayerB);
        pMsg->Read(m_by73);
        OpenGates();
    }
}

namespace
{

// The gate pair of one temple instance (rewrite helper; inlined twice in the binary): the enter
// gate leads from the template (layer 1) into the instance, the leave gate back.
BOOL TempleGate_ReadPair(GAME_GATE* pGates, GAME_POINT* pTargets, const BYTE* pWorldRef,
                         DWORD dwTemplateKey, DWORD dwInstanceKey)
{
    if (!pGates[0].point.ReadEnterGate(&pTargets[0], pWorldRef))
    {
        BSAssertFail();
        return FALSE;
    }
    pGates[0].point.dw00 = dwTemplateKey;
    pTargets[0].dw00 = 2;
    pTargets[0].dw08 = dwInstanceKey;
    pGates[0].info.vecPoint.push_back(pTargets[0]);
    if (!pGates[1].point.ReadLeaveGate(&pTargets[1], pWorldRef))
    {
        BSAssertFail();
        return FALSE;
    }
    pGates[1].point.dw00 = dwInstanceKey;
    pTargets[1].dw00 = 2;
    pTargets[1].dw08 = dwTemplateKey;
    pGates[1].info.vecPoint.push_back(pTargets[1]);
    return TRUE;
}

// The public instance of the key is bound and its world object gets the teleports of its two
// gates (rewrite helper; inlined twice). FALSE (asserted) without the instance. The world +0x2C
// of the instance is a CDataDrivenGameWorld here (AddLayerObject, slot 47 CheckWorldLayer).
BOOL TempleGate_OpenInstance(GAME_GATE* pGates, DWORD dwKey, DWORD dwTemplateKey,
                             BOOL bTeleports)
{
    CPublicInstance* pInstance = GetSingleton_CPublicInstanceWorldMgr()->Find(&dwKey);
    if (!pInstance)
    {
        BSAssertFail();
        return FALSE;
    }
    if (pInstance != GetSingleton_CPublicInstanceWorldMgr()->BindWorldLayer(LOWORD(dwKey),
                                                                              HIWORD(dwKey)))
        BSAssertFail();
    CDataDrivenGameWorld* pWorld =
        static_cast<CDataDrivenGameWorld*>(pInstance->m_pWorld);
    if (!pWorld)
        return TRUE;
    if (bTeleports)
    {
        for (int i = 0; i < 2; ++i)
        {
            // The place of a gate point starts at its +4.
            if (!g_pRegionManager->ResolveCell((NavPlace*)&pGates[i].point.dw04, NULL))
                continue;
            CGObjChar* pTeleport =
                GetSingleton_CGameWorldMgr()->CreateTeleport("INS_TEMPLE_TELEPORT", &pGates[i]);
            if (dwTemplateKey == pGates[i].point.dw00)
                pWorld->AddLayerObject(HIWORD(dwKey), pTeleport);
        }
    }
    if (pWorld->IsOnThisServer() == 1)
        pWorld->CheckWorldLayer((const WORD*)&dwKey);
    return TRUE;
}

}  // namespace

// sub_67A820 / sub_67B7E0 (chunk 96). The world keys are made before the gates are read (their
// 0xFFFF asserts come earlier than in the binary).
void TEMPLE_GATE_WORLDS::OpenGates(BYTE byGateKind, BYTE byNotifyKind,
                                   CGameSJ_TempleOfAnubisAndIsisGate* pStates, DWORD dwLogLevel) const
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_TEMPLE_WORLD_NOTIFY);
    WORD wKind = 0x0C18;
    pMsg->WriteBytes(&wKind, 2);
    // Every early return below releases the notice (the binary leaks it).
    CGameWorld* pTemplate =
        GetSingleton_CGameWorldMgr()->FindByCodeName(std::string("INS_TEMPLE_DEFAULT", 18));
    if (!pTemplate || !pTemplate->GetRefRow())
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    }
    DWORD dwTemplateWorld = pTemplate->GetID();
    GAME_GATE aGate[4];
    GAME_POINT aTarget[4];
    for (int i = 0; i < 4; ++i)
        aTarget[i].InitTarget();
    WORD wWorldA = (WORD)dwWorldA;
    WORD wWorldB = (WORD)dwWorldB;
    const BYTE* pRefA = GetSingleton_CGameReferenceData()->FindWorldRef(dwWorldA);
    const BYTE* pRefB = GetSingleton_CGameReferenceData()->FindWorldRef(dwWorldB);
    int nKind = -1;
    switch (byGateKind)
    {
    case 0:
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    case 1:
        nKind = GOBJ_SPAWN_TRADER_THIEF;
        break;
    case 2:
        nKind = GOBJ_SPAWN_HUNTER;
        break;
    case 3:
        nKind = GOBJ_SPAWN_NOT_IN_SET;
        break;
    }
    if (nKind != -1)
    {
        for (int i = 0; i < 4; ++i)
            aGate[i].info.x.nKind = nKind;
    }
    DWORD dwTemplateKey = GameWorld_MakeKey(dwTemplateWorld, 1);
    DWORD dwKeyA = GameWorld_MakeKey(wWorldA, wLayerA);
    DWORD dwKeyB = GameWorld_MakeKey(wWorldB, wLayerB);
    if (!TempleGate_ReadPair(&aGate[0], &aTarget[0], pRefA, dwTemplateKey, dwKeyA))
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    }
    if (!TempleGate_ReadPair(&aGate[2], &aTarget[2], pRefB, dwTemplateKey, dwKeyB))
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    }
    pMsg->WriteBytes(&byNotifyKind, 1);
    pMsg->WriteBytes(&byGateKind, 1);
    if (pStates)
        pStates->WriteGateStates(pMsg);
    if (!TempleGate_OpenInstance(&aGate[0], dwKeyA, dwTemplateKey, byGateKind != 0))
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    }
    if (!TempleGate_OpenInstance(&aGate[2], dwKeyB, dwTemplateKey, TRUE))
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    }
    LogPrintf(dwLogLevel, "[%s] And [%s] Temple gate is now Opened!!",
              reinterpret_cast<const RefGameWorld*>(pRefA)->WorldCodeName128.c_str(),
              reinterpret_cast<const RefGameWorld*>(pRefB)->WorldCodeName128.c_str());
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
}

// sub_67A820
void CGameSJ_TempleOfSelkisAndNeithGate::OpenGates()
{
    m_Gate.OpenGates(m_by73, 2, NULL, 0);
}

// sub_67AFB0
void CGameSJ_TempleOfSelkisAndNeithGate::CloseGates()
{
    for (int i = 0; i < 2; ++i)
    {
        WORD wWorld = m_awWorld[i];
        WORD wLayer = m_awLayer[i];
        GetSingleton_CGameReferenceData()->FindWorldRef(wWorld);
        GetSingleton_CPublicInstanceWorldMgr()->UnbindWorldLayer(wWorld, wLayer);
    }
    std::string strName("Selkis And Neith", 16);
    LogPrintf(ScheduleLogLevel(), "[%s] Temple gate is now closed!!", strName.c_str());
}

// 0x67B5B0
BOOL CGameSJ_TempleOfSelkisAndNeithGate::OnEndMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x2000001, "ScheduleJob : Msg is NULL - End(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    BYTE byUnused;
    pMsg->Read(byUnused);
    pMsg->Read(m_awWorld[0]);
    pMsg->Read(m_awLayer[0]);
    pMsg->Read(m_awWorld[1]);
    pMsg->Read(m_awLayer[1]);
    pMsg->Read(m_by71);
    pMsg->Read(m_by73);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_SiegeRequestPeriod (chunk 80; the constructor: chunk 111, above)

namespace
{

const WORD MSG_SIEGE_NOTIFY                 = 0x385F;

const BYTE SIEGE_NOTIFY_REQUEST_PERIOD_BEGIN = 0x33;

const BYTE SIEGE_NOTIFY_REQUEST_PERIOD_END   = 0x34;

}  // namespace

// CGameSJ_SiegeRequestPeriod::vf02
NewSchedule::IScheduleJob* CGameSJ_SiegeRequestPeriod::CreateInstance()
{
    CGameSJ_SiegeRequestPeriod* pJob = new CGameSJ_SiegeRequestPeriod;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_SiegeRequestPeriod::vf05
BOOL CGameSJ_SiegeRequestPeriod::OnBegin()
{
    GetSingleton_CMainProcess()->m_ShardInfo.bRequestPeriod = 1;
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    BYTE byKind = SIEGE_NOTIFY_REQUEST_PERIOD_BEGIN;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_SiegeRequestPeriod is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_SiegeRequestPeriod::vf07
void CGameSJ_SiegeRequestPeriod::OnEnd(CDateTime& /*now*/)
{
    sShardInfo& info = GetSingleton_CMainProcess()->m_ShardInfo;
    info.bRequestPeriod = 0;
    info.stPeriodBegin = m_stPeriodBegin;
    info.stPeriodEnd = m_stPeriodEnd;
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    BYTE byKind = SIEGE_NOTIFY_REQUEST_PERIOD_END;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_SiegeRequestPeriod is End !");
    LogScheduleJob(this);
}

// 0x6796A0 (slot 10, shared with CGameSJ_SiegePeriod)
BOOL CGameSJ_SiegeRequestPeriod::OnEndMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x2000001, "ScheduleJob : Msg is NULL - End(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    pMsg->Read(m_stPeriodBegin);
    pMsg->Read(m_stPeriodEnd);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CGame_ScheduleExecutor: the job dispatch (chunk 87)

// CGame_ScheduleExecutor::vf00
void CGame_ScheduleExecutor::Dispatch(NewSchedule::sScheduleInfo& info)
{
    switch (info.bBegin)
    {
    case 0:
        EndScheduleJob(info, NULL);
        break;
    case 1:
        BeginScheduleJob(info, NULL);
        break;
    case 2:
        UpdateScheduleJob(info, NULL);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_676CF0
BOOL CGame_ScheduleExecutor::BeginScheduleJob(NewSchedule::sScheduleInfo& info, CMsg* pMsg)
{
    NewSchedule::IScheduleJob* pPrototype = FindRegisteredJob(info.strDefine);
    if (!pPrototype)
    {
        LogPrintf(0x2000001, "ScheduleExecutor : Don't Exist ScheduleJob - %s",
                  info.strDefine.c_str());
        return FALSE;
    }
    IGame_ScheduleJob* pJob = static_cast<IGame_ScheduleJob*>(pPrototype->CreateInstance());
    if (!pJob)
    {
        LogPrintf(0x2000001, "ScheduleExecutor : Instance Schedule Job Allocation Failed - %s",
                  info.strDefine.c_str());
        return FALSE;
    }
    pJob->SetScheduleInfo(info);
    pJob->OnBeginMsg(pMsg, 0);
    if (AddJob(pJob, info) != 1)                                        // sub_975B10
    {
        LogPrintf(0x2000001, "ScheduleExecutor : Instance Schedule Job Insert FAiled - %s",
                  info.strDefine.c_str());
    }
    return TRUE;
}

// sub_676DB0
BOOL CGame_ScheduleExecutor::EndScheduleJob(NewSchedule::sScheduleInfo& info, CMsg* pMsg)
{
    IGame_ScheduleJob* pJob = static_cast<IGame_ScheduleJob*>(FindJob(info.dwScheduleID));
    if (!pJob)
    {
        LogPrintf(0x2000001,
                  "ScheduleExecutor : Find Failed In Schedule Exe - End(STATE) %s(DEFINE) "
                  "%d(SCHIDX)",
                  info.strDefine.c_str(), info.dwScheduleID);
        return FALSE;
    }
    pJob->OnEndMsg(pMsg, 0);
    EndJob(info.dwScheduleID, info);
    // BUG(GS-2931): the running copy deletes its own m_pInstance, which is NULL (the prototype
    // holds the copy), so the copy is never freed (SR_ShardManager's BUG(SM-145)).
    pJob->DeleteInstance();
    return TRUE;
}

// sub_676E30
BOOL CGame_ScheduleExecutor::UpdateScheduleJob(NewSchedule::sScheduleInfo& info, CMsg* pMsg)
{
    IGame_ScheduleJob* pJob = static_cast<IGame_ScheduleJob*>(FindJob(info.dwScheduleID));
    if (!pJob)
    {
        LogPrintf(0x2000001,
                  "ScheduleExecutor : Find Failed In Schedule Exe - Update(STATE) %s(DEFINE) "
                  "%d(SCHIDX)",
                  info.strDefine.c_str(), info.dwScheduleID);
        return FALSE;
    }
    pJob->OnUpdateMsg(pMsg, 0);
    return TRUE;
}

// sub_676AA0 (chunk 111)
int CGame_ScheduleExecutor::OnMsg34FE(CMsg* pMsg)
{
    NewSchedule::sScheduleInfo info;
    // The binary zeroes the whole info after the string constructors (VC8 strings survive it:
    // size and capacity 0, the inline buffer).
    memset(&info, 0, sizeof(info));
    if (pMsg)
    {
        pMsg->Read(info.dwGroupID);
        pMsg->Read(info.dwScheduleID);
        pMsg->Read(info.dwBegin);
        pMsg->Read(info.dwEnd);
        pMsg->Read(info.bBegin);
        *pMsg >> info.strDefine;
    }
    else
    {
        // BUG(GS-3410): without a packet the info is read raw (0x4C bytes) through
        // CMassiveMsg::Read (sub_956160) on a NULL object, which crashes. The only caller
        // passes the packet.
        ServerFramework::CMassiveMsg* pNoMsg = NULL;
        pNoMsg->Read((void*)&info, sizeof(info));
    }
    switch (info.bBegin)
    {
    case 0:
        return g_GameScheduleExecutor.EndScheduleJob(info, pMsg);
    case 1:
        return g_GameScheduleExecutor.BeginScheduleJob(info, pMsg);
    case 2:
        return g_GameScheduleExecutor.UpdateScheduleJob(info, pMsg);
    default:
        BSAssertFail();
        return 1;
    }
}

// ---------------------------------------------------------------------------------------------
// CGame_SiegeTaxPeriod (chunk 87; the constructor: chunk 111, above)

namespace
{

const BYTE SIEGE_NOTIFY_TAX_PERIOD_BEGIN    = 0x31;

const BYTE SIEGE_NOTIFY_TAX_PERIOD_END      = 0x32;

}  // namespace

// CGame_SiegeTaxPeriod::vf02
NewSchedule::IScheduleJob* CGame_SiegeTaxPeriod::CreateInstance()
{
    CGame_SiegeTaxPeriod* pJob = new CGame_SiegeTaxPeriod;
    m_pInstance = pJob;
    return pJob;
}

// CGame_SiegeTaxPeriod::vf05
BOOL CGame_SiegeTaxPeriod::OnBegin()
{
    GetSingleton_CMainProcess()->m_ShardInfo.bTaxPeriod = 1;
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    BYTE byKind = SIEGE_NOTIFY_TAX_PERIOD_BEGIN;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGame_SiegeTaxPeriod is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGame_SiegeTaxPeriod::vf07
void CGame_SiegeTaxPeriod::OnEnd(CDateTime& /*now*/)
{
    GetSingleton_CMainProcess()->m_ShardInfo.bTaxPeriod = 0;
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    BYTE byKind = SIEGE_NOTIFY_TAX_PERIOD_END;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGame_SiegeTaxPeriod is End !");
    LogScheduleJob(this);
}

// ---------------------------------------------------------------------------------------------
// The slot 2 of CGameSJ_TempleOfAnubisAndIsisGate and the flag world jobs (chunk 87; the
// constructors and the other slots come with chunk 95)

// CGameSJ_TempleOfAnubisAndIsisGate::vf02
NewSchedule::IScheduleJob* CGameSJ_TempleOfAnubisAndIsisGate::CreateInstance()
{
    CGameSJ_TempleOfAnubisAndIsisGate* pJob = new CGameSJ_TempleOfAnubisAndIsisGate;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_FlagWorldParticipation::vf02
NewSchedule::IScheduleJob* CGameSJ_FlagWorldParticipation::CreateInstance()
{
    CGameSJ_FlagWorldParticipation* pJob = new CGameSJ_FlagWorldParticipation;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_FlagWorldParticipation::vf08. CMsg::Read returns the message in the rewrite; the
// binary returns the last read's ax (1 here).
BOOL CGameSJ_FlagWorldParticipation::OnBeginMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_by70);
    pMsg->Read(m_dw74);
    return TRUE;
}

// CGameSJ_FlagWorldParticipation::vf10
BOOL CGameSJ_FlagWorldParticipation::OnEndMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_by70);
    return TRUE;
}

// CGameSJ_FlagWorld::vf02
NewSchedule::IScheduleJob* CGameSJ_FlagWorld::CreateInstance()
{
    CGameSJ_FlagWorld* pJob = new CGameSJ_FlagWorld;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_FlagWorld::vf08 (slots 8 and 10)
BOOL CGameSJ_FlagWorld::OnBeginMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x1000000, "ScheduleJob : Msg is NULL - Update(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    pMsg->Read(m_by70);
    return TRUE;
}

// 0x678FC0 (slot 10, the same code)
BOOL CGameSJ_FlagWorld::OnEndMsg(CMsg* pMsg, DWORD dwArg2)
{
    return OnBeginMsg(pMsg, dwArg2);
}

// ---------------------------------------------------------------------------------------------
// The flag world jobs: slots 5 / 7 / 9 (chunk 95)

// CGameSJ_FlagWorldParticipation::vf05
BOOL CGameSJ_FlagWorldParticipation::OnBegin()
{
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->BeginParticipation(m_dw74);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_FlagWorldParticipation is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_FlagWorldParticipation::vf07. The binary returns 1.
void CGameSJ_FlagWorldParticipation::OnEnd(CDateTime& /*now*/)
{
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->EndParticipation();
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_FlagWorldParticipation is End !");
    LogScheduleJob(this);
}

// CGameSJ_FlagWorld::vf05: 0x34B1 {13} to every game world.
BOOL CGameSJ_FlagWorld::OnBegin()
{
    if (!g_pFlagWorldManager)
        BSAssertFail();
    CFlagWorldManager::SendKindToWorlds(13);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_FlagWorld is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_FlagWorld::vf07. The binary returns 1.
void CGameSJ_FlagWorld::OnEnd(CDateTime& /*now*/)
{
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->FinishFlagWorld();
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_FlagWorld is End !");
    LogScheduleJob(this);
}

// CGameSJ_FlagWorld::vf09: m_by70 from the message; 14 sends 0x34B1 {14} to every game world.
// Without a message the log "ScheduleJob : Msg is NULL - Update(State) %s(Define)" (level
// 0x1000000). The binary returns the read's / the log's al.
void CGameSJ_FlagWorld::OnUpdateMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        LogPrintf(0x1000000, "ScheduleJob : Msg is NULL - Update(State) %s(Define)",
                  m_Info.strDefine.c_str());
        return;
    }
    pMsg->Read(m_by70);
    if (m_by70 == 14)
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        CFlagWorldManager::SendKindToWorlds(14);
    }
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_SiegePeriod (chunk 95; slots 7 / 9: chunk 109)

// CGameSJ_SiegePeriod::vf02
NewSchedule::IScheduleJob* CGameSJ_SiegePeriod::CreateInstance()
{
    CGameSJ_SiegePeriod* pJob = new CGameSJ_SiegePeriod;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_SiegePeriod::vf05: 0x385F {1} to every player of the game worlds; the fortress
// manager's m_dw3C 0 (both asserted).
BOOL CGameSJ_SiegePeriod::OnBegin()
{
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    BYTE byKind = 1;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)
    GetSingleton_CSiegeFortressMgr()->SetDword3C(0);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_SiegePeriod is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_SiegePeriod::vf07 (chunk 109): 0x385F {6} to every player of the game worlds, the
// fortress manager ends the siege (OnSiegeEnded with the end and the begin of the end message),
// the end log line and the schedule log. The binary returns 1.
void CGameSJ_SiegePeriod::OnEnd(CDateTime& /*now*/)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    BYTE byKind = 6;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)
    GetSingleton_CSiegeFortressMgr()->OnSiegeEnded(&m_stPeriodEnd, &m_stPeriodBegin); // sub_6355E0
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_SiegePeriod is End !");
    LogScheduleJob(this);
}

// CGameSJ_SiegePeriod::vf09 (chunk 109): the kind byte of the update message goes to every
// player (0x385F {kind}); kind 2 starts the siege (CSiegeFortressMgr::OnSiegeStarted). Without a
// message the log "ScheduleJob : Msg is NULL - Update(State) %s(Define)".
void CGameSJ_SiegePeriod::OnUpdateMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        LogPrintf(0x2000001, "ScheduleJob : Msg is NULL - Update(State) %s(Define)",
                  m_Info.strDefine.c_str());
        return;
    }
    BYTE byKind = 0;
    pMsg->Read(byKind);                                                 // sub_5217A0
    CMsg* pNotify = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    pNotify->WriteBytes(&byKind, 1);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pNotify);
    if (byKind == 2)
        GetSingleton_CSiegeFortressMgr()->OnSiegeStarted();             // sub_6354F0
}

// 0x6796A0 (slot 10, one folded body with CGameSJ_SiegeRequestPeriod::OnEndMsg)
BOOL CGameSJ_SiegePeriod::OnEndMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x2000001, "ScheduleJob : Msg is NULL - End(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    pMsg->Read(m_stPeriodBegin);
    pMsg->Read(m_stPeriodEnd);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_SpecialGoodsSelling (chunk 94; the constructor: chunk 111, above)

namespace
{

const WORD SPECIAL_GOODS_NOTICE         = 0x0C08;

const WORD SPECIAL_GOODS_SELL_STARTED   = 0x0C09;

const WORD SPECIAL_GOODS_SELL_FINISHED  = 0x0C0A;

const WORD EU_BUSINESS_EVENT_STARTED    = 0x0C0E;

const WORD EU_BUSINESS_EVENT_FINISHED   = 0x0C0F;

// The 0x300C notice {WORD kind} to every player of the game worlds (inlined in the binary).
void BroadcastWorldNotify(WORD wKind)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_TEMPLE_WORLD_NOTIFY);
    pMsg->WriteBytes(&wKind, 2);
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
}

}  // namespace

// CGameSJ_SpecialGoodsSelling::vf01. The binary reads the components in the order second,
// minute, hour, day, month, year.
BOOL CGameSJ_SpecialGoodsSelling::SetScheduleInfo(const NewSchedule::sScheduleInfo& info)
{
    IGame_ScheduleJob::SetScheduleInfo(info);
    CDateTime dtBegin((__time32_t)m_Info.dwBegin);
    int nSec = dtBegin.GetSecond();
    int nMin = dtBegin.GetMinute() + 30;
    int nHour = dtBegin.GetHour();
    int nDay = dtBegin.GetDay();
    int nMonth = dtBegin.GetMonth();
    int nYear = dtBegin.GetYear();
    m_dtSellBegin = CDateTime(nYear, nMonth, nDay, nHour, nMin, nSec);
    m_bSelling = FALSE;
    return TRUE;
}

// CGameSJ_SpecialGoodsSelling::vf02
NewSchedule::IScheduleJob* CGameSJ_SpecialGoodsSelling::CreateInstance()
{
    CGameSJ_SpecialGoodsSelling* pJob = new CGameSJ_SpecialGoodsSelling;
    m_pInstance = pJob;
    return pJob;
}

// CGameSJ_SpecialGoodsSelling::vf05
BOOL CGameSJ_SpecialGoodsSelling::OnBegin()
{
    BroadcastWorldNotify(SPECIAL_GOODS_NOTICE);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_SpecialGoodsSelling is Start !");
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_SpecialGoodsSelling::vf06
BOOL CGameSJ_SpecialGoodsSelling::OnTick(CDateTime& now)
{
    __time32_t tSellBegin = m_dtSellBegin.GetTime();
    if (now.GetTime() > tSellBegin && !m_bSelling)
    {
        m_bSelling = TRUE;
        GetSingleton_CMainProcess()->m_ShardInfo.b05 = 1;      // the special goods sale flag
        BroadcastWorldNotify(SPECIAL_GOODS_SELL_STARTED);
        LogPrintf(ScheduleLogLevel(), "Started Selling Special Goods");
    }
    return TRUE;
}

// CGameSJ_SpecialGoodsSelling::vf07
void CGameSJ_SpecialGoodsSelling::OnEnd(CDateTime& /*now*/)
{
    GetSingleton_CMainProcess()->m_ShardInfo.b05 = 0;
    LogPrintf(0x1000000, "Finished Selling Special Goods");
    BroadcastWorldNotify(SPECIAL_GOODS_SELL_FINISHED);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGameSJ_SpecialGoodsSelling is End !");
    LogScheduleJob(this);
}

// ---------------------------------------------------------------------------------------------
// CGameSJ_BattleArenaScheduleParticipation / CGame_BattleArenaSchedule (chunk 94; the
// constructors and the concrete jobs: chunk 111, above)

// CGameSJ_BattleArenaScheduleParticipation::vf05
BOOL CGameSJ_BattleArenaScheduleParticipation::OnBegin()
{
    GetSingleton_CBattleArenaManager()->BeginParticipation(m_dwValue, m_byKind, m_wValue);
    LogPrintf(ScheduleLogLevel(),
              "Scheduleing : CGameSJ_BattleArenaScheduleParticipation (%d) is Start !!",
              m_byKind);
    LogScheduleJob(this);
    return TRUE;
}

// CGameSJ_BattleArenaScheduleParticipation::vf07
void CGameSJ_BattleArenaScheduleParticipation::OnEnd(CDateTime& /*now*/)
{
    GetSingleton_CBattleArenaManager()->OnParticipationEnded(m_byKind);
    LogPrintf(ScheduleLogLevel(),
              "Scheduleing : CGameSJ_BattleArenaScheduleParticipation (%d) is End !!",
              m_byKind);
    LogScheduleJob(this);
}

// CGameSJ_BattleArenaScheduleParticipation::vf08. CMsg::Read returns the message in the
// rewrite; the binary returns the last read's ax (1 here).
BOOL CGameSJ_BattleArenaScheduleParticipation::OnBeginMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_byType);
    pMsg->Read(m_byKind);
    pMsg->Read(m_dwValue);
    pMsg->Read(m_wValue);
    return TRUE;
}

// CGameSJ_BattleArenaScheduleParticipation::vf09
void CGameSJ_BattleArenaScheduleParticipation::OnUpdateMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_byType);
    pMsg->Read(m_byKind);
    GetSingleton_CBattleArenaManager()->NotifyParticipate(m_byKind);
}

// 0x677B80 (slot 10 here, slot 8 of CGame_BattleArenaSchedule)
BOOL CGameSJ_BattleArenaScheduleParticipation::OnEndMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_byType);
    pMsg->Read(m_byKind);
    return TRUE;
}

// CGame_BattleArenaSchedule::vf05
BOOL CGame_BattleArenaSchedule::OnBegin()
{
    GetSingleton_CBattleArenaManager()->Notify5MinutesLeft(m_byKind);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGame_BattleArenaSchedule (%d) is Start !!",
              m_byKind);
    LogScheduleJob(this);
    return TRUE;
}

// CGame_BattleArenaSchedule::vf07
void CGame_BattleArenaSchedule::OnEnd(CDateTime& /*now*/)
{
    GetSingleton_CBattleArenaManager()->CloseArenas(m_byKind);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGame_BattleArenaSchedule (%d) is End !!",
              m_byKind);
    LogScheduleJob(this);
}

// 0x677B80 (the body of CGameSJ_BattleArenaScheduleParticipation::OnEndMsg; same layout)
BOOL CGame_BattleArenaSchedule::OnBeginMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_byType);
    pMsg->Read(m_byKind);
    return TRUE;
}

// CGame_BattleArenaSchedule::vf09: three separate ifs on the type in the binary.
void CGame_BattleArenaSchedule::OnUpdateMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    pMsg->Read(m_byType);
    pMsg->Read(m_byKind);
    if (m_byType == 14)
        GetSingleton_CBattleArenaManager()->Notify1MinuteLeft(m_byKind);
    if (m_byType == 9)
        GetSingleton_CBattleArenaManager()->FinishArenas(m_byKind);
    if (m_byType == 18)
        GetSingleton_CBattleArenaManager()->m_dw110 = 1;
}

// CGame_BattleArenaSchedule::vf10. CMsg::Read returns the message in the rewrite; the binary
// returns the last read's al (1 here).
BOOL CGame_BattleArenaSchedule::OnEndMsg(CMsg* pMsg, DWORD /*dwArg2*/)
{
    if (!pMsg)
    {
        return LogPrintf(0x1000000, "ScheduleJob : Msg is NULL - Update(State) %s(Define)",
                         m_Info.strDefine.c_str());
    }
    pMsg->Read(m_byType);
    pMsg->Read(m_byKind);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CGmaeSJ_EUBusinessEventUpdate (chunk 94; the constructor: chunk 111, above)

// CGmaeSJ_EUBusinessEventUpdate::vf02
NewSchedule::IScheduleJob* CGmaeSJ_EUBusinessEventUpdate::CreateInstance()
{
    CGmaeSJ_EUBusinessEventUpdate* pJob = new CGmaeSJ_EUBusinessEventUpdate;
    m_pInstance = pJob;
    return pJob;
}

// CGmaeSJ_EUBusinessEventUpdate::vf05. The ratio is the float constant 1.2 (flt_B45D90); the
// log gets it as a double (dbl_B45C00 = (double)1.2f).
BOOL CGmaeSJ_EUBusinessEventUpdate::OnBegin()
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_TEMPLE_WORLD_NOTIFY);
    g_fExpRatio = 1.2f;
    g_fExpRatio2 = 1.2f;
    WORD wKind = EU_BUSINESS_EVENT_STARTED;
    pMsg->WriteBytes(&wKind, 2);
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
    LogPrintf(ScheduleLogLevel(),
              "Scheduleing : CGmaeSJ_EUBusinessEventUpdate is Start !! CHANGE_EXP_RATIO (%f)",
              (double)1.2f);
    LogScheduleJob(this);
    return TRUE;
}

// CGmaeSJ_EUBusinessEventUpdate::vf07
void CGmaeSJ_EUBusinessEventUpdate::OnEnd(CDateTime& /*now*/)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_TEMPLE_WORLD_NOTIFY);
    g_fExpRatio = 1.0f;
    g_fExpRatio2 = 1.0f;
    WORD wKind = EU_BUSINESS_EVENT_FINISHED;
    pMsg->WriteBytes(&wKind, 2);
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
    LogPrintf(ScheduleLogLevel(), "Scheduleing : CGmaeSJ_EUBusinessEventUpdate is End !!");
    LogScheduleJob(this);
}
