#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/skill/SkillGlobal.h"     // SKILLPTR_*

#include <stdlib.h>
#include <string.h>
#include <map>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/RefDataObj.h"            // RefObjChar
#include "ServerCommon/ReferenceData.h"         // RefTacticsRow, RefNestRow, RefObjCharExtraSkill
#include "SR_GameServer/AIStateManager.h"
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/GameExtern.h"              // GetSingleton_CGameAI
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GameWorldExtern.h"         // CGObj::GetPlace
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/GObjChar.h"

#include <windows.h>
#include <vector>
#include "EngineCommon/EngineMath.h"                // REGION_SIZE
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/AITactics_ExtRoutine.h"
#include "SR_GameServer/MsgBlockTerrain.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "NavMesh_new/RTNavEdge.h"               // CRTNavCell
#include "SR_GameServer/Region.h"                  // CRegion::GetCellData
#include "SR_GameServer/AIState.h"
#include "SR_GameServer/AISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN.h"
#include "SR_GameServer/AIState_BATTLE.h"
#include "SR_GameServer/AIState_PICKITEM.h"
#include <math.h>
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjCOS.h"
#include <strsafe.h>
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/GObjMoverByDest.h"
#include "SR_GameServer/GObjMoverByCmd.h"              // GOBJ_MOVE_INFO::Write
#include "SR_GameServer/RefBlock.h"
#include "SR_GameServer/GObjCOS_Pet.h"
#include "SR_GameServer/Region.h"
#include <list>
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/AISquad.h"

// ---------------------------------------------------------------------------------------------
// Provided by the skill part (RefSkill) and GS104 (the reference tactics).

// AITacticsTarget.cpp: the targets of AI::CTactics, its squad, the scans of the cells around
// the owner and the AI messages between the monsters.

// The AI states (0x53DB90 .. 0x53E980 constructors, 0x559C00 .. 0x55B090 slots).

// AITacticsMove.cpp: the move, turn and warp commands of AI::CTactics and the checks of the
// places it moves to (the free steps, the home and the pursuit range).

// AITacticsState.cpp: the state, timer and skill helpers of AI::CTactics and the small AI
// helpers of the states.

// ---------------------------------------------------------------------------------------------
// AI::CSquad

namespace
{

// The extra skills of the reference objects (CReferenceData +AB0, by RefObjID; the key is
// compared unsigned).
typedef std::map<DWORD, RefObjCharExtraSkill*> GameRefExtraSkillMap;

}  // namespace


// The bits of the monster types (0xC64060, index GetMonsterType) and of the monster classes
// (0xC64068, index GetMonsterClass) a skill's masks are tested with. They are one table in the
// original: a type above 1 reads the class bits.
const DWORD g_adwAISkillUserBit[11] = { 1, 2, 1, 2, 4, 8, 16, 32, 64, 128, 256 };

namespace
{

// The owner's command for the emotion / run mode (0x704F, one BYTE); a refused message is
// skipped and released (asserted).
void PushByteCmd(AI::CTactics* pTactics, WORD wOpcode, BYTE byValue, BOOL bAssert)
{
    CMsg* pMsg = pTactics->AllocCmdMsg(wOpcode);
    pMsg->WriteBytes(&byValue, 1);
    if (!pTactics->PushCmd(pMsg))
    {
        if (bAssert)
            BSAssertFail();
        pMsg->m_wReadPos = pMsg->m_wWritePos;
        pTactics->ReleaseCmdMsg(pMsg);
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The constructors. The destructors and their deleting forms (0x53DBF0, 0x53DC50 .. 0x53E9F0,
// CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN 0x53DCC0) only store the vtables: they are the implicit
// ones.

#define AI_STATE_CTOR(CLASS, ID)                                            \
    CLASS::CLASS(AI::CTactics* pTactics)                                    \
        : CAIState(pTactics)                                                \
    {                                                                       \
        m_wStateID = ID;                                                    \
    }

// ---------------------------------------------------------------------------------------------
// MoveInDungeon (LINKGAP pass 3): DungeonRegion_GetPoint is CRegion::GetCellData (slot 13, +0x34;
// row = block, column = point; the 12-byte item is the point), NavCell_GetID CRTNavCell::
// GetMember08 (slot 0), NavCell_GetBlockID CRTNavCell slot 5 (+0x14) with the place's +4 (the
// mesh object) pushed: CRTNavCellTri::GetPlaceCell reads its +0 (the block ID).

namespace
{

// The navigation check of a move from pCur to pNew (slot 12 of 0xCC387C) with the flag of a
// player or COS owner, as the callers compute it.
inline DWORD AI_ResolveMove(CGObjChar* pOwner, const GOBJ_PLACE* pCur, GOBJ_PLACE* pNew)
{
    int nPCorCOS = (pOwner->IsPC() || pOwner->IsCOS()) ? 1 : 0;
    return g_pRegionManager->ResolveMove(nPCorCOS, 1, (GOBJ_PLACE*)pCur, pNew, 0,
                                         NULL);
}

inline bool AI_IsBlocked(DWORD dwResult)
{
    return (dwResult & 0x10000000) || (dwResult & 1);
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the dungeon path


// The step length of MoveInDungeon: 5 .. 4294967296.
inline float DungeonStep_Clamp(float fLength)
{
    if (fLength < 5.0f)
        return 5.0f;
    if (fLength >= 4294967296.0f)
        return 4294967296.0f;
    return fLength;
}

// The two path logs of MoveInDungeon: the blocks, the places, the world, the reference object
// and the tactics (pdwFastest: the portal cell, only in the second format).
void DungeonPath_Log(AI::CTactics* pTactics, CRefDungeon* pRefDungeon, const char* pszFormat,
                     const char* pszLog, DWORD dwCurBlock, DWORD dwDestBlock,
                     const DWORD* pdwFastest, const GOBJ_PLACE* pPlace,
                     const GOBJ_PLACE* pDest)
{
    WORD wWorldID = 0;
    DWORD dwRefObjID = 0;
    DWORD dwTacticsID = 0;
    if (pTactics->m_pOwner)
    {
        GOBJ_POSITION pos;
        wWorldID = pTactics->m_pOwner->GetWorldID(&pos)->wGameWorldID;
    }
    if (pTactics->m_pRef)
    {
        dwRefObjID = pTactics->m_pRef->dw04;
        dwTacticsID = pTactics->m_pRef->TacticsID;
    }
    char szArg[0x400];
    DWORD dwBlocks = pRefDungeon->GetBlockCount();
    const BYTE* pbPlaceRegion = (const BYTE*)&pPlace->wRegionID;
    const BYTE* pbDestRegion = (const BYTE*)&pDest->wRegionID;
    if (pdwFastest)
    {
        StringCchPrintfA(szArg, 0x400, pszFormat, dwBlocks, dwCurBlock, dwDestBlock,
                         *pdwFastest, (DWORD)pPlace->wRegionID, (DWORD)pbPlaceRegion[0],
                         (DWORD)pbPlaceRegion[1], (double)pPlace->x, (double)pPlace->y,
                         (double)pPlace->z, (DWORD)pDest->wRegionID, (DWORD)pbDestRegion[0],
                         (DWORD)pbDestRegion[1], (double)pDest->x, (double)pDest->y,
                         (double)pDest->z, (DWORD)wWorldID, dwRefObjID, dwTacticsID);
    }
    else
    {
        StringCchPrintfA(szArg, 0x400, pszFormat, dwBlocks, dwCurBlock, dwDestBlock,
                         (DWORD)pPlace->wRegionID, (DWORD)pbPlaceRegion[0],
                         (DWORD)pbPlaceRegion[1], (double)pPlace->x, (double)pPlace->y,
                         (double)pPlace->z, (DWORD)pDest->wRegionID, (DWORD)pbDestRegion[0],
                         (DWORD)pbDestRegion[1], (double)pDest->x, (double)pDest->y,
                         (double)pDest->z, (DWORD)wWorldID, dwRefObjID, dwTacticsID);
    }
    LogPrintf(0x2000001, pszLog, szArg);
}

const char* const DUNGEON_PATH_FORMAT =
    "Total Block Size : %d, CurBlockID : %d, DestBlockID : %d, CurPosRegionID : %d, "
    "CurPosRegion X : %d, CurPosRegion Z : %d, CurPosX : %f, CurPosY : %f, CurPosZ : %f, "
    "DestPosRegionID : %d, DestPosRegion X : %d, DestPosRegion Z : %d, DestPosX : %f, "
    "DestPosY : %f, DestPosZ : %f, WorldID : %d, RefObjID : %d, TacticsID : %d";

const char* const DUNGEON_PORTAL_FORMAT =
    "Total Block Size : %d, CurBlockID : %d, DestBlockID : %d, FastestCurBlockCellID : %d, "
    "CurPosRegionID : %d, CurPosRegion X : %d, CurPosRegion Z : %d, CurPosX : %f, CurPosY : "
    "%f, CurPosZ : %f, DestPosRegionID : %d, DestPosRegion X : %d, DestPosRegion Z : %d, "
    "DestPosX : %f, DestPosY : %f, DestPosZ : %f, WorldID : %d, RefObjID : %d, TacticsID : %d";

}  // namespace

BYTE AI::CSquad::AddTactics(CTactics* pTactics, BYTE bForce)
{
    DWORD dwMax = pTactics->GetSquadMax();
    if (!bForce && m_mapMember.size() >= dwMax)
        return FALSE;
    if (m_mapMember.find(pTactics->GetID()) != m_mapMember.end())
        return FALSE;
    if (TakePlace(pTactics) == -1)
        return FALSE;
    m_mapMember.insert(std::map<DWORD, CTactics*>::value_type(pTactics->GetID(), pTactics));
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// AI::CSquadManager

AI::CSquad* AI::CSquadManager::JoinSquad(DWORD dwTargetID, CTactics* pTactics, BYTE bForce)
{
    if (!dwTargetID)
    {
        if (pTactics)
            return NULL;
        BSAssertFail();
        return NULL;
    }
    if (!pTactics)
    {
        BSAssertFail();
        return NULL;
    }

    std::map<DWORD, CSquad*>::iterator it = m_mapSquad.find(dwTargetID);
    if (it != m_mapSquad.end())
    {
        CSquad* pSquad = it->second;
        return pSquad->AddTactics(pTactics, bForce) ? pSquad : NULL;
    }

    CSquad* pSquad = m_SquadAlloc.Alloc();
    if (!pSquad)
    {
        BSAssertFail();
        return NULL;
    }
    if (pSquad->Init(dwTargetID, this) == 1 && pSquad->AddTactics(pTactics, bForce))
    {
        m_mapSquad.insert(std::map<DWORD, CSquad*>::value_type(dwTargetID, pSquad));
        return pSquad;
    }
    m_SquadAlloc.Free(pSquad);
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// CGameAI

BYTE CGameAI::ReserveDeleteTactics(DWORD dwTacticsID)
{
    if (m_mapTactics.find(dwTacticsID) == m_mapTactics.end())
    {
        BSAssertFail();
        LogPrintf(0x2000000, "Trying to delete tactics is already deleted!!!");
        return FALSE;
    }
    m_vecDeleteTactics.push_back(dwTacticsID);
    return TRUE;
}

int CGameAI::GetDirectionIndex(const Vector3* pvDir)
{
    // The angle between +X and the reversed vector (Y left out), in degrees (the factor is the
    // float 57.29578 as a double, 0xB45C38).
    Vector3 vBack;
    vBack.x = (float)(pvDir->x * -1.0);
    vBack.z = (float)(-1.0 * pvDir->z);
    vBack.y = 0.0f;
    Vector3 vAxis;
    vAxis.x = 1.0f;
    vAxis.y = 0.0f;
    vAxis.z = 0.0f;
    float fDegree = (float)(Vector3::Angle(&vAxis, &vBack) * (double)57.29578f);
    int nIndex = (int)(fDegree / 10.0);
    if (nIndex < 0 || nIndex >= 36)
        BSAssertFail();
    if (nIndex < 0)
        return 0;
    return nIndex >= 35 ? 35 : nIndex;
}

// ---------------------------------------------------------------------------------------------

float CGObj::GetPlaceDistance(CGObj* pTo)
{
    Vector3 vTo;
    vTo.x = pTo->GetPlace().x;
    vTo.y = pTo->GetPlace().y;
    vTo.z = pTo->GetPlace().z;
    Vector3 vFrom;
    vFrom.x = GetPlace().x;
    vFrom.y = GetPlace().y;
    vFrom.z = GetPlace().z;
    WORD wToRegion;
    WORD wFromRegion;
    const WORD* pToRegion = pTo->GetRegionID(&wToRegion);
    const WORD* pFromRegion = GetRegionID(&wFromRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pFromRegion, pToRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                  + vOffset.z * vOffset.z;
    return (float)sqrt((double)fSquare);
}

AI_STATE_CTOR(CAIState_SPAWN,       AI_STATE_SPAWN)

AI_STATE_CTOR(CAIState_IDLE,        AI_STATE_IDLE)

AI_STATE_CTOR(CAIState_WANDER,      AI_STATE_WANDER)

AI_STATE_CTOR(CAIState_BATTLE,      AI_STATE_BATTLE)

AI_STATE_CTOR(CAIState_FLEE,        AI_STATE_FLEE)

AI_STATE_CTOR(CAIState_HOMING,      AI_STATE_HOMING)        // +1C left as it is

AI_STATE_CTOR(CAIState_MOVING,      AI_STATE_MOVING)

AI_STATE_CTOR(CAIState_EMOTION,     AI_STATE_EMOTION)

AI_STATE_CTOR(CAIState_HOLDON,      AI_STATE_HOLDON)

AI_STATE_CTOR(CAIState_FOLLOW,      AI_STATE_FOLLOW)

AI_STATE_CTOR(CAIState_PENDING,     AI_STATE_PENDING)

AI_STATE_CTOR(CAIState_PICKITEM,    AI_STATE_PICKITEM)      // +1C left as it is

AI_STATE_CTOR(CAIState_AUTOCOMMAND, AI_STATE_AUTOCOMMAND)   // +1C / +20 left as they are

AI_STATE_CTOR(CAIState_DEAD,        AI_STATE_DEAD)          // +1C left as it is

// CAIState_WATCHOUT::ctor (0x53E4F0)
CAIState_WATCHOUT::CAIState_WATCHOUT(AI::CTactics* pTactics)
    : CAIState(pTactics)
{
    m_wStateID = AI_STATE_WATCHOUT;
    m_Place.Clear();
}

// CAIState_PATROL::ctor (0x53E5E0)
CAIState_PATROL::CAIState_PATROL(AI::CTactics* pTactics)
    : CAIState(pTactics)
{
    m_wStateID = AI_STATE_PATROL;
    m_aPlace[0].Clear();
    m_aPlace[1].Clear();
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics

AI::CTactics::CTactics()
{
    m_pSquad = NULL;
    m_dwSquadSlot = 0;
    m_dwB0 = 0;
    m_dwB4 = 0;
    m_dwB8 = 0;
    for (int i = 0; i < 10; ++i)
        m_adwSquadData[i] = 0;
    m_Place16C.Clear();
    m_SpawnPlace.Clear();
    m_Place19C.Clear();
    m_HomePlace.Clear();
    m_dwID = 0;
    m_pRef = NULL;
    m_pNest = NULL;
    m_pOwner = NULL;
    m_pMsg = NULL;
    m_fBCRadius = 0.0f;
    m_fHomeRange = 0.0f;
    m_fBattleRange = 0.0f;
    m_b148 = 0;
    m_dwPosCheckTime = 0;
    m_wPosCheckInterval = 0;
    m_b168 = 0;
    m_nTurnSign = 0;
    m_dw14C = 0;
    m_dwE4 = 0xFFFFFFFF;
    m_bStarted = 0;
    m_wMaxSkillRange = 0;
    m_pSavedSkill = NULL;

    m_pSkill = new CAISkill_Basic;
    m_pSkill->Reset();

    m_vecState.resize(AI_STATE_COUNT);
    m_vecSavedState.resize(AI_STATE_COUNT);
    // The sizes the states are allocated with (0x1C .. 0x50); PICKITEM is stored before
    // AUTOCOMMAND.
    m_vecState.at(AI_STATE_SPAWN) = new CAIState_SPAWN(this);
    m_vecState.at(AI_STATE_IDLE) = new CAIState_IDLE(this);
    m_vecState.at(AI_STATE_WANDER) = new CAIState_WANDER(this);
    m_vecState.at(AI_STATE_BATTLE) = new CAIState_BATTLE(this);
    m_vecState.at(AI_STATE_FLEE) = new CAIState_FLEE(this);
    m_vecState.at(AI_STATE_HOMING) = new CAIState_HOMING(this);
    m_vecState.at(AI_STATE_MOVING) = new CAIState_MOVING(this);
    m_vecState.at(AI_STATE_EMOTION) = new CAIState_EMOTION(this);
    m_vecState.at(AI_STATE_HOLDON) = new CAIState_HOLDON(this);
    m_vecState.at(AI_STATE_FOLLOW) = new CAIState_FOLLOW(this);
    m_vecState.at(AI_STATE_WATCHOUT) = new CAIState_WATCHOUT(this);
    m_vecState.at(AI_STATE_PATROL) = new CAIState_PATROL(this);
    m_vecState.at(AI_STATE_PICKITEM) = new CAIState_PICKITEM(this);
    m_vecState.at(AI_STATE_AUTOCOMMAND) = new CAIState_AUTOCOMMAND(this);
    m_vecState.at(AI_STATE_PENDING) = new CAIState_PENDING(this);
    m_vecState.at(AI_STATE_DEAD) = new CAIState_DEAD(this);

    m_pCurState = NULL;
    m_apfnHandler[0] = &CTactics::Handler_546330;
    m_apfnHandler[1] = &CTactics::Handler_546460;
    m_apfnHandler[2] = &CTactics::Handler_5464E0;
    m_apfnHandler[3] = &CTactics::Handler_546790;
    m_apfnHandler[4] = &CTactics::Handler_546A30;
    m_apfnHandler[6] = &CTactics::Handler_546CA0;
    m_apfnHandler[7] = &CTactics::Handler_546E60;
    m_apfnHandler[5] = &CTactics::Handler_547070;
}

AI::CTactics::~CTactics()
{
    CTactics::Reset();
    // The original builds a checked iterator of the states first (asserts begin <= end).
    for (BYTE i = 0; i < AI_STATE_COUNT; ++i)
    {
        CAIState* pState = m_vecState.at(i);
        if (pState)
            delete pState;
    }
    m_vecState.erase(m_vecState.begin(), m_vecState.end());
    m_vecSavedState.erase(m_vecSavedState.begin(), m_vecSavedState.end());
    if (m_pSkill)
    {
        delete m_pSkill;
        m_pSkill = NULL;
    }
    if (m_pSavedSkill)
    {
        delete m_pSavedSkill;
        m_pSavedSkill = NULL;
    }
}

CMsg* AI::CTactics::AllocCmdMsg(WORD wOpcode)
{
    CMsg* pMsg = GetSingleton_CGameAI()->AllocCmdMsg();
    *pMsg->m_pOpcode = wOpcode;
    return pMsg;
}

LONG AI::CTactics::ReleaseCmdMsg(CMsg* pMsg)
{
    return GetSingleton_CGameAI()->ReleaseCmdMsg(pMsg);
}

int AI::CTactics::OnEvent(int nEvent, DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (!m_pCurState)
    {
        BSAssertFail();
        return 1;
    }
    return m_pCurState->OnEvent(nEvent, dwParam1, dwParam2);
}

void AI::CTactics::Destroy()
{
    Reset();
    GetSingleton_CGameAI()->ReserveDeleteTactics(m_dwID);
}

DWORD AI::CTactics::Slot09()
{
    return GetID();
}

BYTE AI::CTactics::Init(CGObjChar* pOwner, RefTacticsRow* pRef, CNest* pNest,
                        const GOBJ_PLACE* pPlace, float fRadius)
{
    if (pOwner->IsPC() == 1 || !pRef)
    {
        BSAssertFail();
        GetSingleton_CGameAI()->ReserveDeleteTactics(m_dwID);
        return FALSE;
    }
    m_pRef = pRef;
    m_pOwner = pOwner;
    m_pNest = pNest;
    const GOBJ_PLACE* pHome = pNest ? &pNest->m_Place : pPlace;
    m_HomePlace = *pHome;
    float fHomeRadius;
    if (pOwner->IsSiegeObjectType4() == 1)
        fHomeRadius = 5.0f;
    else if (m_pNest)
        fHomeRadius = (float)(int)m_pNest->m_pRef->Radius;
    else if (fRadius > 0.0f)
        fHomeRadius = fRadius;
    else if ((int)m_pRef->dw84 <= 0)
        fHomeRadius = 200.0f;
    else
        fHomeRadius = (float)(int)m_pRef->dw84;
    m_fHomeRadius = fHomeRadius;
    m_TimeManager.Initialize();
    return TRUE;
}

INT_PTR AI::CTactics::Reset()
{
    // The result is the eax of the last step (ProcessCmds leaves 0).
    INT_PTR nResult = 0;
    CCmdSource::ProcessCmds();
    m_bStarted = 0;
    if (m_pMsg)
    {
        nResult = m_pMsg->Release();
        m_pMsg = NULL;
    }
    if (m_pSavedSkill)
    {
        if (!m_pSkill)
            BSAssertFail();
        if (m_pSkill)
        {
            delete m_pSkill;
            m_pSkill = NULL;
        }
        m_pSkill = m_pSavedSkill;
        m_pSavedSkill = NULL;
        nResult = (INT_PTR)m_pSkill;
    }
    if (m_pOwner)
    {
        ReleaseNest();
        GetSingleton_CAIStateManager()->RestoreStates(this, &m_vecState, &m_vecSavedState);
        m_pOwner = NULL;
        LeaveSquad();
        m_pRef = NULL;
        m_TimeManager.Reset();
        for (int i = 0; i < 10; ++i)
            m_adwSquadData[i] = 0;
        nResult = 0;
    }
    return nResult;
}

BYTE AI::CTactics::Update()
{
    if (!m_pOwner)
    {
        // The tactics ID (+28): the reference tactics is NULL whenever the owner is.
        LogPrintf(0x2000001, "Tactics[ %d ] Char null pointer ", m_dwID);
        return 1;
    }
    if (m_pOwner->IsNPCNPC() != 1 && m_bStarted)
    {
        if (m_pNest
            && (short)(m_pNest->m_Place.wRegionID ^ m_pOwner->GetPlace().wRegionID) < 0)
        {
            // The owner and the nest are no longer both in the field or both in a dungeon.
            ReleaseNest();
            return 1;
        }
        if (CheckPending() != 1 && !ProcessMsg())
            m_pCurState->Update();
    }
    return 1;
}

INT_PTR AI::CTactics::Start()
{
    if (!m_pRef)
        return BSAssertFail();
    SetupSkills();
    ResetSquad();
    GetSingleton_CAIStateManager()->InstallCustomStates(this, &m_vecState, &m_vecSavedState);
    if (m_pRef->dw14 && m_pOwner->IsMonster() == 1 && !(0.0f < m_pOwner->m_fRunSpeed))
    {
        // A monster that does not move: the battle range goes into the reference tactics.
        m_pRef->dw7C = (int)m_fBattleRange;
        if (m_pRef->b79 != 1)
            BSAssertFail();
    }
    if (m_pOwner->IsMonster() == 1)
    {
        if (m_pRef->b80 == 2 && m_pRef->b79 == 1)
            BSAssertFail();
        if (m_pRef->b18 == 0 && m_pRef->b89 == 1)
            BSAssertFail();
    }
    SetupActions();
    m_pCurState = NULL;
    m_dw14C = 0;
    m_pMsg = NULL;
    m_dwE4 = 0xFFFFFFFF;
    m_b168 = m_pRef->b18;
    if (m_b168 == 2)
        m_b168 = (BYTE)(rand() % 100 >= (int)m_pRef->dw1C);
    m_b148 = 0;
    m_nTurnSign = (rand() % 2 != 0) ? 1 : -1;
    m_dwPosCheckTime = g_dwAITick;
    m_wPosCheckInterval = (WORD)(rand() % 1000 + 1000);
    m_Place19C = m_pOwner->GetPlace();
    m_SpawnPlace = m_pOwner->GetPlace();
    m_bStarted = 1;
    m_TimeManager.SetTimer(300, 0, 0, g_dwAITick, 0);
    m_TimeManager.SetTimer(1500, 6, 0, g_dwAITick, 0);
    m_TimeManager.SetTimer(30, 7, 0, g_dwAITick, 0);
    DWORD dwNow = g_dwAITick;
    UINT nInterval;
    int nRandom;
    if ((m_pRef->dw90 & 4) || (m_pRef->dw90 & 0x80))
    {
        nRandom = abs(rand()) % 41;
        nInterval = 200;
    }
    else
    {
        nRandom = abs(rand()) % 491;
        nInterval = 1000;
    }
    m_TimeManager.SetTimer(nInterval, 1, nRandom + 10, dwNow, 0);
    return (INT_PTR)ChangeState(AI_STATE_SPAWN, 0, 0);
}

RefTacticsRow* AI::CTactics::InitSkills()
{
    return SetupSkills();
}

CGObjChar* AI::CTactics::SetupActions()
{
    RefTacticsRow* pRef = m_pRef;
    m_apfnAction[0] = &CTactics::Act_5472A0;
    m_apfnAction[1] = &CTactics::Act_5473C0;
    m_apfnAction[2] = &CTactics::Act_547570;
    m_apfnAction[3] = &CTactics::Act_547860;
    m_apfnAction[5] = &CTactics::Act_548090;
    m_apfnAction[6] = &CTactics::Act_548120;
    m_apfnAction[7] = &CTactics::Act_5483C0;
    m_apfnAction[8] = &CTactics::Act_5485B0;
    m_apfnAction[9] = &CTactics::Act_548950;
    m_apfnAction[10] = &CTactics::Act_5489B0;
    m_apfnAction[11] = &CTactics::Act_548BE0;
    m_apfnAction[12] = &CTactics::Act_5496C0;
    m_apfnAction[13] = &CTactics::Act_549AC0;
    m_apfnAction[14] = &CTactics::Act_54A440;
    m_apfnAction[15] = &CTactics::Act_54A570;
    if (pRef->dw14)
        m_apfnAction[4] = &CTactics::Act_5478F0;
    else
        m_apfnAction[4] = &CTactics::Act_None;
    if (pRef->dw90 & 4)
    {
        m_apfnAction[6] = &CTactics::Act_5481A0;
    }
    else if (pRef->dw90 & 0x80)
    {
        m_apfnAction[6] = &CTactics::Act_548270;
    }
    else if (pRef->TacticsID == 0x21 || pRef->TacticsID == 0x3F || pRef->TacticsID == 0x71)
    {
        m_apfnAction[4] = &CTactics::Act_547AD0;
        m_apfnAction[6] = &CTactics::Act_548340;
    }
    if (m_pOwner->GetPlace().wRegionID & 0x8000)
    {
        // In a dungeon.
        m_apfnAction[7] = &CTactics::Act_5484B0;
        m_apfnAction[11] = &CTactics::Act_549460;
        m_apfnAction[12] = &CTactics::Act_549970;
        m_apfnAction[15] = &CTactics::Act_None;
    }
    return m_pOwner;
}

DWORD AI::CTactics::SetID(DWORD dwID)
{
    m_dwID = dwID;
    return dwID;
}

void AI::CTactics::SetMsg(CAIMsg* pMsg)
{
    if (pMsg)
    {
        if (m_pMsg)
            m_pMsg->Release();
        m_pMsg = pMsg;
        ++pMsg->m_nRefCount;
    }
}

int AI::CTactics::CheckPositionTimer()
{
    DWORD dwNow = g_dwAITick;
    if (dwNow - m_dwPosCheckTime <= m_wPosCheckInterval)
        return -1;
    m_dwPosCheckTime = dwNow;
    return CheckPosition() == true ? 1 : 0;
}

RefTacticsRow* AI::CTactics::SetupSkills()
{
    if (m_pSavedSkill)
        BSAssertFail();

    // The summoning tactics run a summon skill; the basic skill waits in m_pSavedSkill.
    switch (m_pRef->TacticsID)
    {
    case 0x21:
    case 0x3F:
    case 229:
    case 26600:
    case 32900:
    case 33000:
    case 33100:
    case 33200:
    case 33300:
    case 33500:
        m_pSavedSkill = m_pSkill;
        m_pSkill = new CAISkill_Unique_Summon_A;
        break;
    case 0x71:
    case 0x9A:
    case 0xB9:
        m_pSavedSkill = m_pSkill;
        m_pSkill = new CAISkill_Unique_Summon_B;
        break;
    case 38670:
    case 38690:
        m_pSavedSkill = m_pSkill;
        m_pSkill = new CAISkill_Unique_Summon_C;
        break;
    }
    m_pSkill->Reset();

    CGObjChar* pOwner = m_pOwner;
    m_fHomeRange = 0.0f;
    CGCharSkillBlock* pSkillBlock = &pOwner->m_SkillBlock;
    WORD wParam = (WORD)(int)pOwner->m_Param.GetValue(33);
    m_fBattleRange = (float)((double)m_fBCRadius + (double)(int)wParam);

    const RefObjChar* pRefObj =
        (const RefObjChar*)((const CInstanceObj*)pOwner->m_pRecord)->m_pRefObj;
    for (int i = 0; i < 10; ++i)
    {
        const RefSkill* pSkill =
            pSkillBlock->FindUsableSkill((DWORD)pRefObj->DefaultSkill[i]);
        if (pSkill)
            AddSkill(pSkill);
    }

    GameRefExtraSkillMap& mapExtra = reinterpret_cast<GameRefExtraSkillMap&>(
        GetSingleton_CGameReferenceData()->m_mapObjCharExtraSkill);
    GameRefExtraSkillMap::iterator it = mapExtra.find((DWORD)pRefObj->ID);
    if (it != mapExtra.end())
    {
        const RefObjCharExtraSkill* pExtra = it->second;
        if (pExtra)
        {
            for (int i = 0; i < 20; ++i)
            {
                const RefSkill* pSkill =
                    pSkillBlock->FindUsableSkill((DWORD)pExtra->aSkillID[i]);
                if (pSkill)
                    AddSkill(pSkill);
            }
        }
    }

    m_fBCRadius = (float)(int)m_pOwner->GetBCRadius();
    m_fHomeRange = (float)((double)m_fBCRadius + (double)(int)m_pRef->dw14);
    return m_pRef;
}

void AI::CTactics::AddSkill(const RefSkill* pSkill)
{
    if (pSkill->ParamValueAt(0x4BC))
    {
        BYTE byType = m_pOwner->GetMonsterType();
        if (!(g_adwAISkillUserBit[byType] & *pSkill->ParamValueAt(0x4BC)))
            return;
    }
    if (pSkill->ParamValueAt(SKILLPTR_mscc))
    {
        BYTE byClass = m_pOwner->GetMonsterClass();
        if (!(g_adwAISkillUserBit[2 + byClass] & *pSkill->ParamValueAt(SKILLPTR_mscc)))
            return;
    }
    WORD wRange = (WORD)pSkill->Action_Range;
    if (m_wMaxSkillRange < wRange)
        m_wMaxSkillRange = wRange;
    if (m_pRef->dw14 && (float)(int)wRange > m_fBattleRange)
        m_fBattleRange = (float)(int)wRange;
    m_pSkill->AddSkill(pSkill, m_pRef->FindAISkill(pSkill->GetID()));
}

int AI::CTactics::ResetSquad()
{
    LeaveSquad();
    m_bAC = 0;
    for (int i = 0; i < 10; ++i)
        m_adwSquadData[i] = 0;
    m_pSquad = NULL;
    m_dwSquadSlot = 0;
    m_pSkill->m_dwTarget = 0;
    return 0;
}

AI::CAISkill* AI::CTactics::ClearSkillTarget()
{
    CAISkill* pSkill = m_pSkill;
    if (pSkill)
        pSkill->m_dwTarget = 0;
    return pSkill;
}

void AI::CTactics::SendSkillCmds()
{
    if (m_pSkill && m_pOwner)
        m_pSkill->SendSkillCmds(this);
}

void AI::CTactics::UseDeadSkill()
{
    if (m_pSkill && m_pOwner)
        m_pSkill->UseDeadSkill(m_pOwner);
}

BYTE AI::CTactics::ReleaseNest()
{
    BYTE byResult = 0;
    if (m_pNest)
        byResult = m_pNest->OnLeave(m_pOwner, Slot09());
    m_pNest = NULL;
    m_b148 = 0;
    return byResult;
}

int AI::CTactics::ProcessMsg()
{
    if (!m_pMsg)
        return 0;
    switch (m_pMsg->m_wType)
    {
    case 1:
        OnMsg1(m_pMsg);
        break;
    case 2:
        OnMsg2(m_pMsg);
        break;
    case 3:
        OnMsg3(m_pMsg);
        break;
    case 4:
        OnMsg4(m_pMsg);
        break;
    }
    m_pMsg->Release();
    m_pMsg = NULL;
    return 1;
}

CAIState* AI::CTactics::ChangeState(int nState, DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (nState < 0 || nState >= AI_STATE_COUNT)
        BSAssertFail();
    if (m_pCurState && m_pCurState->GetStateID() == AI_STATE_DEAD)
        return NULL;
    m_b148 = 0;
    if (m_pCurState)
        m_pCurState->Leave();
    m_pCurState = m_vecState.at(nState);
    if (m_pCurState->Enter(dwParam1, dwParam2) < 0)
    {
        m_pCurState = m_vecState.at(AI_STATE_IDLE);
        m_pCurState->Enter(dwParam1, dwParam2);
    }
    return m_pCurState;
}

// ---------------------------------------------------------------------------------------------
// The helpers

WORD CCmdSource::GetKind()
{
    return ((AI::CTactics*)this)->m_pCurState->GetStateID();
}

std::vector<void*> g_vecAICells;

// ---------------------------------------------------------------------------------------------
// The helpers

// sub_540B90 (object in esi, mask pushed): TRUE when the object is of a kind of the mask (1 a
// player, 2 a monster, 4 a COS, 8 an item, 0x10 a siege object of type 1, 4 or 3).
bool CGObj::IsObjKind(BYTE byMask)
{
    bool bResult = false;
    if (byMask & 1)
        bResult = IsPC() == 1;
    if ((byMask & 2) && IsMonster() == 1)
        bResult = true;
    if ((byMask & 4) && IsCOS() == 1)
        bResult = true;
    if ((byMask & 8) && IsItem() == 1)
        bResult = true;
    if ((byMask & 0x10)
        && (IsSiegeObjectType1() == 1 || IsSiegeObjectType4() == 1
            || IsSiegeObjectType3() == 1))
    {
        return true;
    }
    return bResult;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the targets and the squad

bool AI::CTactics::SetTarget(DWORD_PTR dwTargetID, BYTE bForce)
{
    if (!dwTargetID)
    {
        LeaveSquad();
        for (int i = 0; i < 10; ++i)
            m_adwSquadData[i] = 0;
        return true;
    }
    DWORD dwFlags = m_pRef->dw90;
    if ((dwFlags & 4) || (dwFlags & 0x80))
        bForce = 1;
    m_aTarget[0].dwID = (DWORD)dwTargetID;
    m_aTarget[0].dwTime = g_dwAITick;
    if (JoinTargetSquad(bForce))
    {
        for (int i = 0; i < 10; ++i)
            m_adwSquadData[i] = 0;
        return false;
    }
    return m_aTarget[0].dwID != 0;
}

DWORD AI::CTactics::GetSquadMax()
{
    return m_pOwner->m_WorldContext.m_pGameWorld->GetSquadMax();
}

BOOL AI::CTactics::JoinTargetSquad(BYTE bForce)
{
    if (!m_aTarget[0].dwID)
        return TRUE;
    LeaveSquad();
    m_pSquad = GetSingleton_CGameAI()->m_pSquadManager->JoinSquad(m_aTarget[0].dwID, this,
                                                                   bForce);
    return m_pSquad == NULL;
}

int AI::CTactics::LeaveSquad()
{
    CSquad* pSquad = m_pSquad;
    if (pSquad)
        pSquad->Leave(&pSquad, this);
    m_pSquad = NULL;
    m_dwSquadSlot = 0;
    return 0;
}

CGObjChar* AI::CTactics::FindValidTarget(DWORD dwID)
{
    if (!dwID)
        return NULL;
    CGObjChar* pChar = CGame::FindObjectByID(dwID);
    return IsValidTarget(pChar) ? pChar : NULL;
}

CGObjChar* AI::CTactics::CheckValidTarget(CGObjChar* pChar)
{
    if (!pChar)
        return NULL;
    return IsValidTarget(pChar) ? pChar : NULL;
}

CGObjChar* AI::CTactics::IsValidTarget(CGObjChar* pChar)
{
    if (!pChar || !pChar->IsChar() || pChar->GetLifeState() != 1 || !m_pOwner)
        return NULL;
    if (m_pOwner->IsCOS() || m_pOwner->IsCart())
        return pChar;
    BYTE byBodyMode = pChar->GetBodyMode();
    if ((byBodyMode < 2 || byBodyMode > 4)
        && ((byBodyMode != 6 && byBodyMode != 7) || (m_pRef->dw90 & 0x200)))
    {
        return pChar;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the commands

BOOL AI::CTactics::SendTurnCmd(const Vector3* pvDir)
{
    CMsg* pMsg = AllocCmdMsg(0x7023);
    float fRadian = (float)atan2((double)pvDir->z, (double)pvDir->x);
    float fDegree = (float)((double)fRadian * (double)57.29578f);
    DWORD dwAngle = (WORD)(int)(fDegree / 360.0 * 65535.0);
    pMsg->WriteBytes(&dwAngle, 2);
    return PushCmd(pMsg);
}

BOOL AI::CTactics::SendMoveCmd(const Vector3* pvDir, float fDist)
{
    // Only the type, the region and the destination are set (the rest is the stack's).
    GOBJ_MOVE_INFO move;
    move.byType = GOBJ_MOVE_BY_DEST;
    WORD wRegionID;
    m_pOwner->GetRegionID(&wRegionID);
    if (!g_pMap)
        BSAssertFail();
    GOBJ_POSITION pos;
    if (!CMap::FindRegion((DWORD*)m_pOwner->GetWorldID(&pos), wRegionID))
        BSAssertFail();
    float fX = pvDir->x * fDist;
    if (wRegionID & 0x8000)
    {
        // A dungeon: no region steps.
        float fY = pvDir->y * fDist;
        float fZ = fDist * pvDir->z;
        const GOBJ_PLACE& place = m_pOwner->GetPlace();
        move.wRegionID = wRegionID;
        float fDestX = place.x + fX;
        float fDestY = place.y + fY;
        float fDestZ = place.z + fZ;
        move.x = (int)fDestX;
        move.y = (int)fDestY;
        move.z = (int)fDestZ;
    }
    else
    {
        float fY = pvDir->y * fDist;
        float fZ = fDist * pvDir->z;
        GOBJ_PLACE dest = m_pOwner->GetPlace();
        Vector3 vPos;
        vPos.x = fX + dest.x;
        vPos.y = dest.y + fY;
        vPos.z = dest.z + fZ;
        RegionID::Normalize(&vPos, &dest.wRegionID);
        move.wRegionID = dest.wRegionID;
        move.x = (int)vPos.x;
        move.y = (int)vPos.y;
        move.z = (int)vPos.z;
    }
    CMsg* pMsg = AllocCmdMsg(0x7021);
    move.Write(pMsg, FALSE);
    return PushCmd(pMsg);
}

BYTE AI::CTactics::SendWarpCmd(GOBJ_PLACE place)
{
    if (m_pOwner->IsMoving() == 1)
        SendTurnCmd(&m_pOwner->m_vDir);
    if (!(m_pOwner->GetPlace().wRegionID & 0x8000) && (place.wRegionID & 0x8000))
        return (BYTE)LogPrintf(0x2000001, "Trying to warp to dungeon!!!");
    CMsg* pMsg = AllocCmdMsg(0x7022);
    // A command of this process: the place goes in with its pointers.
    pMsg->WriteBytes((const void*)&place, sizeof(place));
    return (BYTE)PushCmd(pMsg);
}

BOOL AI::CTactics::SendSkillCmd(DWORD dwSkillID, DWORD dwTarget)
{
    CMsg* pMsg = AllocCmdMsg(0x7070);
    BYTE byOne = 1;
    pMsg->WriteBytes(&dwSkillID, 4);
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&dwTarget, 4);
    return PushCmd(pMsg);
}

int AI::CTactics::UpdateRunMode(float fParam)
{
    BYTE byRunMode = 0;
    (this->*m_apfnAction[10])((DWORD_PTR)&fParam, (DWORD_PTR)&byRunMode);
    if (m_pOwner->m_Move.bySpeedMode != byRunMode)
    {
        BYTE byKind = (BYTE)((byRunMode == 1) + 2);
        CMsg* pMsg = AllocCmdMsg(0x704F);
        pMsg->WriteBytes(&byKind, 1);
        PushCmd(pMsg);
    }
    return 0;
}

int AI::CTactics::MoveTo(Vector3* pvDir, float fDist)
{
    CGObjChar* pOwner = m_pOwner;
    if (pOwner->m_fRunSpeed > 0.0f && (double)fDist > (double)0.01f)
    {
        m_Place19C = pOwner->GetPlace();
        if (!pOwner->IsMoving())
            m_SpawnPlace = m_Place19C;
        SendMoveCmd(pvDir, fDist);
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the free steps

int AI::CTactics::FindFreeStep(Vector3* pvDir, const GOBJ_PLACE* pPlace, const BYTE* pbTries)
{
    float fStep = (float)((double)m_pOwner->m_fSpeed * 300.0 / 1000.0);
    Vector3 vDir;
    vDir.x = pvDir->x;
    vDir.y = pvDir->y;
    vDir.z = pvDir->z;
    float fAngle = (float)atan2((double)pvDir->z, (double)pvDir->x);
    GOBJ_PLACE dest;
    dest.Clear();
    DWORD dwTries = 0;
    BOOL bTurned = FALSE;
    float fLength = fStep;
    for (;;)
    {
        dest.wRegionID = pPlace->wRegionID;
        float fX = vDir.x * fLength;
        float fY = vDir.y * fLength;
        float fZ = fLength * vDir.z;
        dest.x = pPlace->x + fX;
        dest.y = pPlace->y + fY;
        dest.z = pPlace->z + fZ;
        RegionID::Normalize(&dest.pos, &dest.wRegionID);
        DWORD dwResult = g_pRegionManager->ResolveMove(0, 1, (GOBJ_PLACE*)pPlace,
                                                       &dest, 0, NULL);
        if (!AI_IsBlocked(dwResult))
            break;
        ++dwTries;
        bTurned = TRUE;
        int nSign = m_nTurnSign;
        if (nSign != 1 && nSign != -1)
            BSAssertFail();
        // 30 degrees further to the side of the tactics.
        fAngle = (float)((double)m_nTurnSign * (double)0.5235988f + fAngle);
        float fCos = (float)cos(fAngle);
        float fSin = (float)sin(fAngle);
        vDir.x = fCos;
        vDir.y = 0.0f;
        vDir.z = fSin;
        if (fStep >= 5.0f)
        {
            fLength = fStep;
        }
        else
        {
            fStep = 5.0f;
            fLength = 5.0f;
        }
        if (dwTries > *pbTries)
        {
            pvDir->x = fCos;
            pvDir->y = 0.0f;
            pvDir->z = fSin;
            return 1;
        }
    }
    if (bTurned == TRUE)
    {
        pvDir->x = vDir.x;
        pvDir->y = vDir.y;
        pvDir->z = vDir.z;
    }
    return 0;
}

int AI::CTactics::CheckDetour(Vector3* pvDir, const GOBJ_PLACE* pPlace, float* pfDist)
{
    if (m_pOwner->IsMoving() == 1)
        return 2;
    return FindDetour(pvDir, pPlace, pfDist);
}

int AI::CTactics::FindDetour(Vector3* pvDir, const GOBJ_PLACE* pPlace, float* pfDist)
{
    float fDist = *pfDist;
    GOBJ_PLACE dest;
    dest.wRegionID = pPlace->wRegionID;
    dest.dw00 = 0;
    dest.dw04 = 0;
    float fX = pvDir->x * fDist;
    float fY = pvDir->y * fDist;
    float fZ = fDist * pvDir->z;
    dest.x = pPlace->x + fX;
    dest.y = pPlace->y + fY;
    dest.z = pPlace->z + fZ;
    RegionID::Normalize(&dest.pos, &dest.wRegionID);
    DWORD dwResult = g_pRegionManager->ResolveMove(0, 1, (GOBJ_PLACE*)pPlace, &dest,
                                                   0, NULL);
    if (!AI_IsBlocked(dwResult))
        return 0;

    float fRadius = *pfDist;
    if (fRadius >= 15.0f)
    {
        if (fRadius >= 20.0f)
            fRadius = 20.0f;
    }
    else
    {
        fRadius = 15.0f;
    }
    int nIndex = GetSingleton_CGameAI()->GetDirectionIndex(pvDir);
    dest = *pPlace;
    float fDirX;
    float fDirY;
    float fDirZ;
    for (int i = 1; ; )
    {
        dest.wRegionID = pPlace->wRegionID;
        const Vector3* pDir = &g_avAIDirection[(i + nIndex) % 36];
        fDirX = pDir->x;
        fDirY = pDir->y;
        fDirZ = pDir->z;
        float fStepX = fDirX * fRadius;
        float fStepY = fDirY * fRadius;
        float fStepZ = fRadius * fDirZ;
        dest.x = pPlace->x + fStepX;
        dest.y = pPlace->y + fStepY;
        dest.z = pPlace->z + fStepZ;
        RegionID::Normalize(&dest.pos, &dest.wRegionID);
        if (!AI_IsBlocked(AI_ResolveMove(m_pOwner, pPlace, &dest)))
            break;
        if (++i >= 36)
        {
            *pfDist = 20.0f;
            return 1;
        }
    }
    pvDir->x = fDirX;
    *pfDist = 20.0f;
    pvDir->y = fDirY;
    pvDir->z = fDirZ;
    return 0;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the scans

BYTE AI::CTactics::GetScanRange(DWORD* pdwRange, CGObjChar* pTarget)
{
    if (!pTarget)
    {
        *pdwRange = (DWORD)(__int64)m_fHomeRange;
        return 1;
    }
    float fRange = m_fHomeRange;
    int nOwnerLevel = m_pOwner->GetLevel();
    int nDiff = nOwnerLevel - pTarget->GetLevel();
    if (nDiff >= 4)
        fRange = (float)((double)fRange * (double)1.4f);
    else if (nDiff >= 1)
        fRange = (float)((double)fRange * (double)1.2f);
    else if (nDiff <= -7)
        fRange = (float)((double)fRange * (double)0.6f);
    else if (nDiff <= -4)
        fRange = (float)((double)fRange * (double)0.8f);
    *pdwRange = (DWORD)(__int64)fRange;
    return 1;
}

bool AI::CTactics::CollectNearMonsters(CGObjChar* pTarget)
{
    DWORD dwRange = 0;
    GetScanRange(&dwRange, pTarget);
    return CollectNearestMonsters(&dwRange, &m_vec80);
}

bool AI::CTactics::CollectNearestMonsters(const DWORD* pdwRange, std::vector<DWORD>* pvecID)
{
    if (!m_pOwner->m_pRegionLink)
        return false;
    if ((double)*pdwRange >= REGION_SIZE)
        BSAssertFail();

    CLineUpper<float, DWORD> lineUp;
    lineUp.Reset();
    float fRange = (float)(double)*pdwRange;
    pvecID->erase(pvecID->begin(), pvecID->end());
    g_vecAICells.erase(g_vecAICells.begin(), g_vecAICells.end());
    GOBJ_POSITION pos;
    CMap::CollectCells(&g_vecAICells, &m_pOwner->GetPlace(),
                     (const DWORD*)m_pOwner->GetWorldID(&pos), fRange);

    // The cell index is a WORD compared with the low WORD of the count.
    DWORD dwCells = (DWORD)g_vecAICells.size();
    if (dwCells)
    {
        WORD i = 0;
        do
        {
            CMsgBlock* pBlock = (CMsgBlock*)g_vecAICells.at(i);
            if (pBlock)
            {
                LayerObjMap::iterator it;
                DWORD dwCount;
                pBlock->GetObjLayerObjs(m_pOwner, &it, &dwCount);
                for (DWORD n = 0; n < dwCount; ++n, ++it)
                {
                    CGObj* pObj = it->second;
                    if (pObj == (CGObj*)m_pOwner || !pObj->IsObjKind(2))
                        continue;
                    const char* pszName = pObj->GetCodeName();
                    int nAutoLen = lstrlenA("MOB_AUTOMOB");
                    int nLen = lstrlenA(pszName);
                    if (CompareStringA(LOCALE_USER_DEFAULT, 0, pszName, nLen, "MOB_AUTOMOB",
                                       nAutoLen) == CSTR_EQUAL)
                    {
                        continue;
                    }
                    float fDist = m_pOwner->GetPlaceDistance(pObj);
                    if (fRange >= fDist)
                    {
                        lineUp.Push(pObj->m_dwGameID, fDist);
                        lineUp.SiftUp((DWORD)lineUp.m_nCount);
                    }
                }
            }
            ++i;
        }
        while (i < (WORD)dwCells);
    }

    for (DWORD n = 0; n < 10; ++n)
    {
        DWORD dwID = lineUp.Pop();
        if (!dwID)
            break;
        pvecID->push_back(dwID);
    }
    return pvecID->size() == 0;
}

bool AI::CTactics::ScanCells(DWORD dwFlags, BYTE byHandler, std::vector<DWORD_PTR>* pvecResult,
                             DWORD* pdwRange)
{
    pvecResult->resize(1);
    if (!m_pOwner->m_pRegionLink)
        return false;
    if ((double)*pdwRange >= REGION_SIZE)
        BSAssertFail();
    float fRange = (float)*pdwRange;
    g_vecAICells.erase(g_vecAICells.begin(), g_vecAICells.end());
    GOBJ_POSITION pos;
    CMap::CollectCells(&g_vecAICells, &m_pOwner->GetPlace(),
                     (const DWORD*)m_pOwner->GetWorldID(&pos), fRange);

    PFN_HANDLER pfnHandler = m_apfnHandler[byHandler];
    DWORD dwFound = 0;
    WORD wCells = (WORD)g_vecAICells.size();
    if (wCells)
    {
        WORD i = 0;
        do
        {
            CMsgBlock* pBlock = (CMsgBlock*)g_vecAICells.at(i);
            if (pBlock)
            {
                if (dwFlags & 1)
                {
                    LayerPCMap::iterator it;
                    DWORD dwCount;
                    pBlock->GetObjLayerPCs(m_pOwner, &it, &dwCount);
                    for (DWORD n = 0; n < dwCount; ++n, ++it)
                    {
                        CGObj* pObj = (CGObj*)it->second;
                        if (pObj != (CGObj*)m_pOwner)
                        {
                            (this->*pfnHandler)(dwFlags, (DWORD_PTR)pvecResult,
                                                (DWORD_PTR)pObj,
                                                (DWORD_PTR)pdwRange,
                                                (DWORD_PTR)&dwFound);
                        }
                    }
                }
                if (dwFlags & 0x1E)
                {
                    LayerObjMap::iterator it;
                    DWORD dwCount;
                    pBlock->GetObjLayerObjs(m_pOwner, &it, &dwCount);
                    for (DWORD n = 0; n < dwCount; ++n, ++it)
                    {
                        CGObj* pObj = it->second;
                        if (pObj != (CGObj*)m_pOwner)
                        {
                            (this->*pfnHandler)(dwFlags, (DWORD_PTR)pvecResult,
                                                (DWORD_PTR)pObj,
                                                (DWORD_PTR)pdwRange,
                                                (DWORD_PTR)&dwFound);
                        }
                    }
                }
            }
            ++i;
        }
        while (i < wCells);
    }
    return pvecResult->at(0) != 0;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the AI messages to the other monsters

DWORD_PTR AI::CTactics::CallForHelp()
{
    if (m_pRef->ab20[1] == 2)
        return (DWORD_PTR)m_pRef;
    CAIMsg* pMsg = GetSingleton_CGameAI()->AllocAIMsg(1);
    if (!pMsg)
        return 0;

    // The message read by OnMsg1.
    DWORD dwTargetID = m_aTarget[0].dwID;
    pMsg->Write<BYTE>(m_pRef->ab20[1]);
    pMsg->Write<DWORD>(m_pOwner->m_dwGameID);
    pMsg->Write<DWORD>(m_pRef->TacticsID);
    pMsg->Write<BYTE>(m_pOwner->GetLevel());
    pMsg->Write<DWORD>(dwTargetID);
    ++pMsg->m_nRefCount;

    float fRadius = 500.0f;
    if (m_pNest)
        fRadius = (float)(int)m_pNest->m_pRef->Radius;
    g_vecAICells.erase(g_vecAICells.begin(), g_vecAICells.end());
    GOBJ_POSITION pos;
    CMap::CollectCells(&g_vecAICells, &m_pOwner->GetPlace(),
                     (const DWORD*)m_pOwner->GetWorldID(&pos), fRadius);
    DWORD dwCells = (DWORD)g_vecAICells.size();
    for (DWORD i = 0; i < dwCells; ++i)
    {
        CMsgBlock* pBlock = (CMsgBlock*)g_vecAICells.at(i);
        if (!pBlock)
            continue;
        LayerObjMap::iterator it;
        DWORD dwCount = 0;
        pBlock->GetObjLayerObjs(m_pOwner, &it, &dwCount);
        for (DWORD n = 0; n < dwCount; ++n, ++it)
        {
            CGObjChar* pObj = (CGObjChar*)it->second;
            if (pObj->IsMonster() != 1)
                continue;
            CCmdSource* pSource = pObj->m_pCmdSource;
            if (pSource && pSource != this)
                ((CTactics*)pSource)->SetMsg(pMsg);
        }
    }
    pMsg->Release();

    PushByteCmd(this, 0x704F, 12, TRUE);
    return (DWORD_PTR)m_TimeManager.SetTimer(3000, 11, 0, g_dwAITick, 1);
}

LONG AI::CTactics::CallMonstersAround(CMsgBlock* pBlock)
{
    CAIMsg* pMsg = GetSingleton_CGameAI()->AllocAIMsg(4);
    if (!pMsg)
        return 0;
    pMsg->Write<DWORD>(m_pOwner->m_dwGameID);
    ++pMsg->m_nRefCount;

    CMsgBlock* pOwnBlock = (CMsgBlock*)m_pOwner->m_pRegionLink;
    DWORD dwCount = 0;
    LayerObjMap::iterator it;
    if (pOwnBlock)
    {
        pOwnBlock->GetObjLayerObjs(m_pOwner, &it, &dwCount);
        for (DWORD n = 0; n < dwCount; ++n, ++it)
        {
            CGObjChar* pObj = (CGObjChar*)it->second;
            if (pObj != m_pOwner && pObj->IsMonster() == 1)
            {
                CCmdSource* pSource = pObj->m_pCmdSource;
                if (pSource)
                    ((CTactics*)pSource)->SetMsg(pMsg);
            }
        }
    }
    pBlock->GetObjLayerObjs(m_pOwner, &it, &dwCount);
    for (DWORD n = 0; n < dwCount; ++n, ++it)
    {
        CGObjChar* pObj = (CGObjChar*)it->second;
        if (pObj->IsMonster() == 1)
        {
            CCmdSource* pSource = pObj->m_pCmdSource;
            if (pSource)
                ((CTactics*)pSource)->SetMsg(pMsg);
        }
    }
    return pMsg->Release();
}

int AI::CTactics::OnMsg1(CAIMsg* pMsg)
{
    if (m_pRef->ab20[2] == 2)
        return 0;
    BYTE bAnyTactics;
    DWORD dwSenderID;
    DWORD dwTacticsID;
    BYTE bForce;
    DWORD dwTargetID;
    pMsg->BeginRead();
    pMsg->Read(&bAnyTactics, 1);
    pMsg->Read(&dwSenderID, 4);
    pMsg->Read(&dwTacticsID, 4);
    pMsg->Read(&bForce, 1);
    pMsg->Read(&dwTargetID, 4);
    pMsg->EndRead();

    if (!bAnyTactics && dwTacticsID != m_pRef->TacticsID)
        return 0;
    if (!FindValidTarget(dwSenderID)
        || (bForce != 1 && m_pCurState->GetStateID() == AI_STATE_BATTLE))
    {
        return 0;
    }
    CGObjChar* pTarget = FindValidTarget(dwTargetID);
    if (!pTarget)
        return 0;
    if (!m_pOwner->IsEnemy((INT_PTR)pTarget, 1))
        return 0;
    double dHP = (double)m_pOwner->GetCurHP() * 100.0;
    float fHPPercent = (float)(dHP / (double)m_pOwner->GetMaxHP());
    if (fHPPercent < 80.0f)
        return 0;
    if (IsInPursuitRange(m_pOwner->GetPlaceDistance(pTarget)) != true)
        return 0;
    if (!(m_pOwner->GetPlace().wRegionID & 0x8000))
    {
        GOBJ_PLACE place = pTarget->GetPlace();
        int nPCorCOS = (m_pOwner->IsPC() || m_pOwner->IsCOS()) ? 1 : 0;
        DWORD dwResult = g_pRegionManager->ResolveMove(nPCorCOS, 1,
                                                       &m_pOwner->GetPlace(), &place, 0,
                                                       NULL);
        if (dwResult & 1)
            return 0;
    }
    if (SetTarget(dwTargetID, 1) != true)
        return 0;
    m_bAC = 1;
    ChangeState(AI_STATE_BATTLE, 0, 0);
    return 1;
}

int AI::CTactics::OnMsg2(CAIMsg* pMsg)
{
    DWORD dwTargetID = 0;
    DWORD dwDuration = 0;
    pMsg->BeginRead();
    pMsg->Read(&dwTargetID, 4);
    pMsg->Read(&dwDuration, 4);
    pMsg->EndRead();
    if (!CGame::FindObjectByID(dwTargetID))
        return 0;
    SetTarget(0, 0);
    if (SetTarget(dwTargetID, 1))
    {
        WORD wState = m_pCurState->GetStateID();
        ChangeState(AI_STATE_BATTLE, 0, 0);
        m_pCurState->m_dwDuration = dwDuration;
        m_pCurState->m_dwNextState = wState;
        return 1;
    }
    ChangeState(AI_STATE_IDLE, 0, 0);
    return 0;
}

int AI::CTactics::OnMsg3(CAIMsg* pMsg)
{
    DWORD dwTargetID;
    DWORD dwDuration;
    pMsg->BeginRead();
    pMsg->Read(&dwTargetID, 4);
    pMsg->Read(&dwDuration, 4);
    pMsg->EndRead();
    if (!CGame::FindObjectByID(dwTargetID))
        return 0;
    SetTarget(0, 0);
    if (SetTarget(dwTargetID, 1))
    {
        // The state left goes back to IDLE; the FLEE state gets the duration.
        m_pCurState->m_dwNextState = AI_STATE_IDLE;
        ChangeState(AI_STATE_FLEE, 0, 0);
        m_pCurState->m_dwDuration = dwDuration;
        return 1;
    }
    ChangeState(AI_STATE_IDLE, 0, 0);
    return 0;
}

int AI::CTactics::OnMsg4(CAIMsg* pMsg)
{
    DWORD dwSenderID;
    pMsg->BeginRead();
    pMsg->Read(&dwSenderID, 4);
    pMsg->EndRead();
    if (!CGame::FindObjectByID(dwSenderID))
        return 0;
    DWORD dwRange = 0;
    GetScanRange(&dwRange, NULL);
    CollectNearestMonsters(&dwRange, &m_vec80);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics: the place checks

bool AI::CTactics::IsAhead(const GOBJ_PLACE* pPlace)
{
    const GOBJ_PLACE& owner = m_pOwner->GetPlace();
    Vector3 vToPlace;
    RegionID::GetOffsetChecked(&vToPlace, &pPlace->pos, &owner.pos, &owner.wRegionID,
                            &pPlace->wRegionID);
    Vector3 vToLast;
    RegionID::GetOffsetChecked(&vToLast, &m_Place19C.pos, &owner.pos, &owner.wRegionID,
                            &m_Place19C.wRegionID);
    float fDot = vToLast.z * vToPlace.z + vToLast.x * vToPlace.x;
    return fDot > 0.0;
}

bool AI::CTactics::IsNear(const GOBJ_PLACE* pPlace)
{
    const GOBJ_PLACE& owner = m_pOwner->GetPlace();
    Vector3 vOffset;
    RegionID::GetOffsetChecked(&vOffset, &pPlace->pos, &owner.pos, &owner.wRegionID,
                            &pPlace->wRegionID);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                  + vOffset.z * vOffset.z;
    return (float)sqrt((double)fSquare) < 5.0;
}

// sub_541FD0 (__stdcall): the grade of a ratio: 0 below 0.2, 1 below 0.4, 2 below 0.6, 3
// below 0.8, else 4 (also for a NaN).
int AI_GetRatioGrade(float fRatio)
{
    if (fRatio < 0.2)
        return 0;
    if (fRatio < 0.4)
        return 1;
    if (fRatio < 0.6)
        return 2;
    return fRatio < 0.8 ? 3 : 4;
}

// ---------------------------------------------------------------------------------------------
// AI::CTactics

float AI::CTactics::Slot25()
{
    float fRange = m_fBattleRange;
    if (m_pCurState->GetStateID() != AI_STATE_BATTLE)
        return (float)(m_fBCRadius * 3.0);
    return fRange;
}

int AI::CTactics::SkillSlot06()
{
    return m_pSkill->Slot06(this);
}

int AI::CTactics::SkillSlot11()
{
    return m_pSkill->Slot11();
}

int AI::CTactics::SetTimer(int nID, UINT nInterval, UINT dwRandom, DWORD dwNow, BYTE bCurrent)
{
    return m_TimeManager.SetTimer(nInterval, nID, dwRandom, dwNow, bCurrent);
}

BYTE AI::CTactics::GetSkillRanges(DWORD* pdwRange, DWORD* pdwDefault)
{
    CAISkill* pSkill = m_pSkill;
    DWORD_PTR dwTarget = pSkill->m_dwTarget;
    DWORD dwDefault = pSkill->m_dw48;
    *pdwDefault = dwDefault;
    *pdwRange = dwDefault;
    if (dwTarget)
        *pdwRange = (DWORD)((const RefSkill*)dwTarget)->Action_ActionDuration;
    return 1;
}

int AI::CTactics::MoveInDungeon(GOBJ_PLACE* pDest, GOBJ_PLACE* pPlace)
{
    if (!(pPlace->wRegionID & 0x8000))
    {
        BSAssertFail();
        return 1;
    }
    if (!g_pMap)
        BSAssertFail();
    GOBJ_POSITION pos;
    void* pRegion = CMap::FindRegion((DWORD*)m_pOwner->GetWorldID(&pos), pPlace->wRegionID);
    if (!g_pAINavDataManager)
        BSAssertFail();
    CRefDungeon* pRefDungeon = g_pAINavDataManager->FindDungeon(pPlace->wRegionID);
    if (!pRegion)
    {
        BSAssertFail();
        DWORD dwWorldID = 0;
        if (m_pOwner)
            dwWorldID = m_pOwner->GetWorldID(&pos)->wGameWorldID;
        LogPrintf(0x2000001, "pRegion == NULL. WorldID : %d, RegionID : %d", dwWorldID,
                  (DWORD)pPlace->wRegionID);
        return 1;
    }
    if (!pRefDungeon)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "pRefDungeon == NULL. RegionID : %d", (DWORD)pPlace->wRegionID);
        return 1;
    }
    if (!(pPlace->wRegionID & 0x8000))
        BSAssertFail();
    DWORD dwCurBlock = ((CRTNavCell*)pPlace->dw00)->GetPlaceCell(
        (const NavPlace*)pPlace->dw04);
    if (!(pDest->wRegionID & 0x8000))
        BSAssertFail();
    DWORD dwDestBlock = ((CRTNavCell*)pDest->dw00)->GetPlaceCell(
        (const NavPlace*)pDest->dw04);
    DWORD dwCurCell = 0;
    DWORD dwDestCell = 0;
    if (pPlace->dw00)
        dwCurCell = ((CRTNavCell*)pPlace->dw00)->GetMember08();
    if (pDest->dw00)
        dwDestCell = ((CRTNavCell*)pDest->dw00)->GetMember08();

    if (dwCurBlock != dwDestBlock)
    {
        int nFastest = pRefDungeon->GetFastestCell(dwCurBlock, dwDestBlock);
        if (nFastest == -1)
        {
            DungeonPath_Log(this, pRefDungeon, DUNGEON_PATH_FORMAT,
                            "Abnormal value is dwFastestCurBlockCellID!! %s", dwCurBlock,
                            dwDestBlock, NULL, pPlace, pDest);
            return 1;
        }
        CRefBlock* pBlock = pRefDungeon->GetBlock(dwCurBlock);
        if (!pBlock)
        {
            BSAssertFail();
            LogPrintf(0x2000001, "pRefBlock == NULL. RegionID : %d, BlockID : %d",
                      (DWORD)pRefDungeon->GetRegionID(), dwCurBlock);
            return 1;
        }
        const REF_PORTAL* pPortal = pBlock->GetPortal((DWORD)nFastest);
        if (!pPortal)
        {
            DWORD dwFastest = (DWORD)nFastest;
            DungeonPath_Log(this, pRefDungeon, DUNGEON_PORTAL_FORMAT, "pPortalInfo == NULL %s",
                            dwCurBlock, dwDestBlock, &dwFastest, pPlace, pDest);
            return 1;
        }
        if (dwCurCell == pPortal->wCellID)
        {
            // In the portal cell: straight to the portal point.
            const Vector3* pPoint = (const Vector3*)((CRegion*)pRegion)->GetCellData(
                pPortal->wBlockID, pPortal->wPointID);
            if (!pPoint)
            {
                BSAssertFail();
                return 1;
            }
            pDest->x = pPoint->x;
            pDest->y = pPoint->y;
            pDest->z = pPoint->z;
            Vector3 vOffset;
            RegionID::GetOffsetXZ(&vOffset, &pPlace->pos, &pDest->pos, &pPlace->wRegionID,
                               &pDest->wRegionID);
            float fLength = vOffset.Length();
            vOffset.Normalize();
            fLength = DungeonStep_Clamp(fLength);
            MoveTo(&vOffset, fLength);
            m_pSkill->Slot09(1);
            return 0;
        }
        // Towards the portal cell inside the current block.
        dwDestBlock = dwCurBlock;
        dwDestCell = pPortal->wCellID;
    }

    CRefBlock* pBlock = pRefDungeon->GetBlock(dwCurBlock);
    if (!pBlock)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "pRefBlock == NULL. RegionID : %d, BlockID : %d",
                  (DWORD)pRefDungeon->GetRegionID(), dwCurBlock);
        return 1;
    }
    DWORD dwPoints = pBlock->GetPortalPoints(dwCurCell, dwDestCell);
    if (dwPoints != 0xFFFFFFFF)
    {
        const Vector3* pPoint =
            (const Vector3*)((CRegion*)pRegion)->GetCellData(dwDestBlock, dwPoints >> 16);
        if (pPoint)
        {
            pDest->x = pPoint->x;
            pDest->y = pPoint->y;
            pDest->z = pPoint->z;
            int nTwo = 2;
            GOBJ_PLACE dest = *pDest;
            int nPCorCOS = (m_pOwner->IsPC() || m_pOwner->IsCOS()) ? 1 : 0;
            DWORD dwResult = g_pRegionManager->ResolveMove(nPCorCOS, 1, pPlace,
                                                           &dest, &nTwo, NULL);
            bool bMove = true;
            if (dwResult & 1)
            {
                // The first point is blocked: the second one.
                pPoint = (const Vector3*)((CRegion*)pRegion)->GetCellData(dwDestBlock, (WORD)dwPoints);
                if (pPoint)
                {
                    pDest->x = pPoint->x;
                    pDest->y = pPoint->y;
                    pDest->z = pPoint->z;
                }
                else
                {
                    bMove = false;
                }
            }
            if (bMove)
            {
                Vector3 vOffset;
                RegionID::GetOffsetXZ(&vOffset, &pPlace->pos, &pDest->pos, &pPlace->wRegionID,
                                   &pDest->wRegionID);
                float fLength = vOffset.Length();
                fLength = DungeonStep_Clamp(fLength);
                vOffset.Normalize();
                m_pSkill->Slot09(1);
                MoveTo(&vOffset, fLength);
                return 0;
            }
        }
    }
    BSAssertFail();
    return 1;
}

BYTE AI::CTactics::CheckSkillWait()
{
    BYTE byFlags = m_pSkill->m_b4C;
    if (byFlags & 1)
    {
        if (m_TimeManager.CheckTimer(5, g_dwAITick) <= 0)
            return 0;
        m_TimeManager.SetTimer(0, 5, 0, g_dwAITick, 0);
        m_pSkill->m_b4C = (BYTE)(byFlags ^ 1);
    }
    return 1;
}

BYTE AI::CTactics::CheckPending()
{
    if ((*(const BYTE*)&m_pRef->dw90 & 0x84) || m_dw14C
        || m_pCurState->GetStateID() != AI_STATE_WANDER || CheckPositionTimer())
    {
        return 0;
    }
    ChangeState(AI_STATE_PENDING, 0, 0);
    m_pCurState->m_dwNextState = AI_STATE_WANDER;
    return 1;
}

bool AI::CTactics::CheckPosition()
{
    if (!m_pOwner)
        return false;
    if (!m_pOwner->m_pRegion)
        BSAssertFail();
    CGObjChar* pOwner = m_pOwner;
    if (!pOwner->m_pRegion)
        return true;
    return pOwner->m_pRegion->GetObjLayerPCCountAt(pOwner, pOwner->GetPlace()) != 0;
}

BYTE AI::CTactics::SetSkillBattleRange(CGObjChar* pTarget, const RefSkill* pSkill)
{
    if (!pSkill || !pTarget)
        return 0;
    int nTargetRadius = pTarget->GetBCRadius();
    WORD wSkillRange = (WORD)pSkill->Action_Range;
    m_fBattleRange = (float)((double)nTargetRadius
                             + ((double)m_fBCRadius + (double)(int)wSkillRange));
    return 1;
}

int AI::CTactics::GetHPGrade()
{
    float fRatio = 1.0f;
    int nMaxHP = m_pOwner->GetMaxHP();
    if (nMaxHP > 0)
        fRatio = (float)((double)m_pOwner->GetCurHP() / (double)nMaxHP);
    return AI_GetRatioGrade(fRatio);
}

// sub_6AB1D0 (RefTacticsRow, ServerCommon/ReferenceData.h; only the game server has it)
RefAISkill* RefTacticsRow::FindAISkill(DWORD dwSkillID)
{
    std::map<DWORD, RefAISkill*>::iterator it = mapAISkill.find(dwSkillID);
    if (it == mapAISkill.end())
        return NULL;
    return it->second;
}

#undef AI_STATE_CTOR
