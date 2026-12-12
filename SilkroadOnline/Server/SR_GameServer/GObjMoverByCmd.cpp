#include "SR_GameServer/GObjMoverByCmd.h"

#include <math.h>
#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"

#include "SR_GameServer/GObjMoverByDest.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjPC.h"

// ---------------------------------------------------------------------------------------------
// CGObjMobile: construction, reset

namespace
{

// ---------------------------------------------------------------------------------------------
// The move in messages and streams


// The radians become degrees as a float, then 0 .. 360 degrees 0 .. 65535 (truncated).
WORD MoveInfo_PackAngle(float fAngle)
{
    float fDegree = (float)(fAngle * 57.295780181884766);
    return (WORD)(int)(fDegree / 360.0 * 65535.0);
}

// 0xB45C20 / 0xB45C18: pi and 2 pi as floats, used as doubles.
const double GOBJ_PI_F = 3.1415927410125732;

const double GOBJ_2PI_F = 6.283185482025146;

}  // namespace

// Record 0xADEBA4: name 0xAE8278, size 0x178, no factory, base CGObj (0xADEBB8).
BS_IMPLEMENT_RUNTIME_CLASS(CGObjMobile, NULL, NULL, &CGObj::classCGObj)

CGObjMobile::CGObjMobile()
{
    m_Move.z = 0;
    m_Move.y = 0;
    m_Move.x = 0;
    m_apMover[0] = NULL;
    m_apMover[1] = NULL;
    for (int i = 0; i < 2; ++i)
    {
        switch (i)
        {
        case 0:
            m_apMover[0] = new CGObjMoverByCmd;
            break;
        case 1:
            m_apMover[1] = new CGObjMoverByDest;
            break;
        default:
            BSAssertFail();
            break;
        }
        m_apMover[i]->SetOwner(this);
    }
}

CGObjMobile::~CGObjMobile()
{
    for (int i = 0; i < 2; ++i)
    {
        if (m_apMover[i])
        {
            delete m_apMover[i];
            m_apMover[i] = NULL;
        }
    }
}

void CGObjMobile::Reset()
{
    CGObj::Reset();
    m_Move.fAngle = 0.0f;
    m_fWalkSpeed = 0.0f;
    m_Move.byType = GOBJ_MOVE_BY_CMD;
    m_fRunSpeed = 0.0f;
    m_Move.bySpeedMode = 1;
    m_fSpeed = 0.0f;
    m_Move.byFlags = 0;
}

// ---------------------------------------------------------------------------------------------
// CGObjMobile: the CGObj slots

// The original returns what slot 300 leaves in eax for state 2 (see the build notes); the
// rewrite returns the state of CGObj::SetLifeState in both cases.
BYTE CGObjMobile::SetLifeState(BYTE byState, BYTE byArg2, float fTime)
{
    BYTE byResult = CGObj::SetLifeState(byState, byArg2, fTime);
    if (byState == 2)
        StopMove(GetMoveAngle(), 0);
    return byResult;
}

void CGObjMobile::Update(float fElapsed)
{
    CGObj::Update(fElapsed);
    if (m_Move.byType != GOBJ_MOVE_NONE)
    {
        Vector3 vStep;
        if (m_apMover[m_Move.byType]->GetStep(fElapsed, &vStep) == 1)
            MoveBy(&vStep);
    }
}

BOOL CGObjMobile::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                             DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    return CGObj::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5) != 0;
}

void CGObjMobile::Release()
{
    CGObj::Release();
}

void CGObjMobile::PostInitialize()
{
    const RefObjCommon* pRef = m_pRecord->m_pRefObj;
    m_fWalkSpeed = (float)(pRef ? pRef->Speed1 : 0);
    pRef = m_pRecord->m_pRefObj;
    m_fRunSpeed = (float)(pRef ? pRef->Speed2 : 0);
    float fRandom = (float)((double)rand() / 32767.0);
    SetDirection((float)(fRandom * 6.283185482025146 + 0.0));
    SetSpeedMode(1);
}

void CGObjMobile::SetDirection(float fAngle)
{
    float fCos = (float)cos(fAngle);
    float fSin = (float)sin(fAngle);
    m_vDir.x = fCos;
    m_vDir.y = 0.0f;
    m_vDir.z = fSin;
    if (m_Move.byType == GOBJ_MOVE_BY_CMD)
        m_Move.fAngle = fAngle;
}

int CGObjMobile::MoveToPlace(GOBJ_PLACE place, BYTE byReason)
{
    int nResult = CGObj::MoveToPlace(place, byReason);
    if (nResult != 2 && IsMoving() == 1)
        StopMove(GetMoveAngle(), 1);
    return nResult;
}

BYTE CGObjMobile::ReadMoveState(CMsg* pMsg)
{
    BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
    if (byValue == 3)
    {
        // A move whose type names no mover (0 / 1) is read but not taken over.
        GOBJ_MOVE_INFO move = m_Move;
        move.Read(pMsg, TRUE);
        if (move.byType >= 2)
        {
            BSAssertFail();
            return byValue;
        }
        m_Move = move;
        if (!m_apMover[m_Move.byType])
            BSAssertFail();
        m_apMover[m_Move.byType]->Refresh();
    }
    return byValue;
}

void CGObjMobile::WriteMoveState(CMsg* pMsg, BYTE byValue)
{
    if (byValue == 2 || byValue == 3)
        m_WorldContext.m_Context40.Write(pMsg);
    pMsg->Write<BYTE>(byValue);
    if (byValue == 3)
        m_Move.Write(pMsg, TRUE);
}

void CGObjMobile::WriteStateToStream(CByteStream* pStream, int nMode)
{
    CGObj::WriteStateToStream(pStream, nMode);
    m_Move.WriteToStream(pStream);
}

// ---------------------------------------------------------------------------------------------
// CGObjMobile: the move slots

void CGObjMobile::StopMove(float fAngle, int nArg2)
{
    if (m_Move.byType >= 2)
        BSAssertFail();
    m_apMover[GOBJ_MOVE_BY_DEST]->Stop(fAngle);
    m_apMover[GOBJ_MOVE_BY_CMD]->Stop(fAngle);
}

BOOL CGObjMobile::StartMove(const GOBJ_MOVE_INFO* pInfo)
{
    // The type of the new move picks the mover (the binary asserts the current one instead).
    if (pInfo->byType >= 2 || !m_apMover[pInfo->byType])
    {
        BSAssertFail();
        return 0;
    }
    if (GetLifeState() != 1)
        return 0;
    return m_apMover[pInfo->byType]->Start(pInfo);
}

void CGObjMobile::StopTurn(float fAngle)
{
    if (m_Move.byType >= 2)
        BSAssertFail();
    if (!m_apMover[m_Move.byType])
        BSAssertFail();
    m_apMover[m_Move.byType]->StopTurn(fAngle);
}

void CGObjMobile::SetSpeedMode(BYTE byMode)
{
    if (m_Move.byType >= 2)
        BSAssertFail();
    if (!m_apMover[m_Move.byType])
        BSAssertFail();
    m_apMover[m_Move.byType]->SetSpeedMode(byMode);
    SetCurrentSpeed(byMode);
}

BOOL CGObjMobile::IsMoving()
{
    if (m_Move.byType >= 2)
        BSAssertFail();
    if (!m_apMover[m_Move.byType])
        BSAssertFail();
    return m_apMover[m_Move.byType]->m_bMoving;
}

// The place is built on the stack field by field; its WORD +0x0A is not set.
int CGObjMobile::MoveBy(const Vector3* pStep)
{
    const GOBJ_PLACE& cur = GetPlace();
    GOBJ_PLACE place;
    place.dw00 = cur.dw00;
    place.dw04 = cur.dw04;
    place.wRegionID = cur.wRegionID;
    place.x = pStep->x + cur.x;
    place.y = cur.y + pStep->y;
    place.z = cur.z + pStep->z;
    return MoveToPlace(place, 0);
}

float CGObjMobile::GetMoveAngle()
{
    if (m_Move.byType >= 2)
        BSAssertFail();
    if (!m_apMover[m_Move.byType])
        BSAssertFail();
    return m_apMover[m_Move.byType]->GetAngle();
}

void CGObjMobile::SetCurrentSpeed(BYTE byMode)
{
    if (byMode == 0)
        m_fSpeed = m_fWalkSpeed;
    else if (byMode == 1)
        m_fSpeed = m_fRunSpeed;
    else
        BSAssertFail();
}

// sub_48B840 called for a player before the world entry (GameWorldExtern.h).
float CGObjPC::PrepareWorldEntry()
{
    return ((CGObjMobile*)GObj_Cast(this))->GetMoveAngle();
}

// sub_48BAD0
void GOBJ_MOVE_INFO::Write(CMsg* pMsg, BOOL bSpeedMode) const
{
    pMsg->Write<BYTE>(byType);
    if (bSpeedMode)
        pMsg->Write<BYTE>(bySpeedMode);
    if (byType == GOBJ_MOVE_NONE)
        BSAssertFail();
    if (byType == GOBJ_MOVE_BY_CMD)
    {
        WORD wAngle = MoveInfo_PackAngle(fAngle);
        pMsg->Write<BYTE>(byFlags);
        pMsg->Write<WORD>(wAngle);
        return;
    }
    pMsg->Write<WORD>(wRegionID);
    if (wRegionID & 0x8000)
    {
        pMsg->Write<int>(x);
        pMsg->Write<int>(y);
        pMsg->Write<int>(z);
    }
    else
    {
        pMsg->Write<WORD>((WORD)x);
        pMsg->Write<WORD>((WORD)y);
        pMsg->Write<WORD>((WORD)z);
    }
}

// sub_48BC20
void GOBJ_MOVE_INFO::Read(CMsg* pMsg, BOOL bSpeedMode)
{
    *pMsg >> byType;
    if (bSpeedMode)
        *pMsg >> bySpeedMode;
    if (byType == GOBJ_MOVE_NONE)
        BSAssertFail();
    if (byType == GOBJ_MOVE_BY_CMD)
    {
        *pMsg >> byFlags;
        WORD wAngle;
        *pMsg >> wAngle;
        fAngle = (float)((double)wAngle / 65535.0 * 360.0 * 0.01745329238474369);
        return;
    }
    *pMsg >> wRegionID;
    if (wRegionID & 0x8000)
    {
        *pMsg >> x;
        *pMsg >> y;
        *pMsg >> z;
    }
    else
    {
        z = 0;
        y = 0;
        x = 0;
        WORD wX, wY, wZ;
        *pMsg >> wX;
        *pMsg >> wY;
        *pMsg >> wZ;
        x = (short)wX;
        y = (short)wY;
        z = (short)wZ;
    }
}

// sub_48BE00
void GOBJ_MOVE_INFO::WriteToStream(CByteStream* pStream) const
{
    pStream->Write<BYTE>(byType);
    pStream->Write<BYTE>(bySpeedMode);
    if (byType == GOBJ_MOVE_NONE)
        BSAssertFail();
    if (byType == GOBJ_MOVE_BY_CMD)
    {
        WORD wAngle = MoveInfo_PackAngle(fAngle);
        pStream->Write<BYTE>(byFlags).Write<WORD>(wAngle);
        return;
    }
    pStream->Write<WORD>(wRegionID);
    if (wRegionID & 0x8000)
        pStream->Write<DWORD>(x).Write<DWORD>(y).Write<DWORD>(z);
    else
        pStream->Write<WORD>((WORD)x).Write<WORD>((WORD)y)
                .Write<WORD>((WORD)z);
}

// ---------------------------------------------------------------------------------------------
// CGObjMover

BOOL CGObjMover::SetOwner(CGObjMobile* pOwner)
{
    m_pOwner = pOwner;
    m_pMove = &pOwner->m_Move;
    return TRUE;
}

void CGObjMover::Refresh()
{
    SetSpeedMode(m_pMove->bySpeedMode);
}

void CGObjMover::CalcStep(Vector3* pStep, float fElapsed)
{
    float fLength = m_pOwner->m_fSpeed * fElapsed;
    fLength = (float)fabs(fLength);
    if (fLength > 160.0f)
        fLength = 160.0f;
    pStep->x = m_pOwner->m_vDir.x * fLength;
    pStep->y = 0.0f;
    pStep->z = fLength * m_pOwner->m_vDir.z;
    if ((float)fabs(pStep->x) < 0.01f)
        pStep->x = 0.0f;
    if ((float)fabs(pStep->z) < 0.01f)
        pStep->z = 0.0f;
    if (m_bMoving != 1)
        BSAssertFail();
}

// ---------------------------------------------------------------------------------------------
// CGObjMoverByCmd

void CGObjMoverByCmd::Refresh()
{
    SetSpeedMode(m_pMove->bySpeedMode);
    m_pOwner->SetDirection(m_pMove->fAngle);
}

BOOL CGObjMoverByCmd::GetStep(float fElapsed, Vector3* pStep)
{
    if (m_bMoving != 1)
        return FALSE;
    CalcStep(pStep, fElapsed);
    return TRUE;
}

BOOL CGObjMoverByCmd::Start(const GOBJ_MOVE_INFO* pInfo)
{
    GOBJ_MOVE_INFO* pMove = m_pMove;
    pMove->byType = pInfo->byType;
    if (pInfo->byType == GOBJ_MOVE_BY_CMD)
    {
        pMove->fAngle = pInfo->fAngle;
        pMove->byFlags = pInfo->byFlags;
    }
    else
    {
        pMove->wRegionID = pInfo->wRegionID;
        pMove->x = pInfo->x;
        pMove->y = pInfo->y;
        pMove->z = pInfo->z;
    }
    m_pOwner->SetDirection(m_pMove->fAngle);
    if (m_pMove->byFlags & 1)
        m_bMoving = 1;
    return TRUE;
}

void CGObjMoverByCmd::StopTurn(float fAngle)
{
    m_pOwner->SetDirection(fAngle);
    m_pMove->byFlags &= 0x0F;
}

void CGObjMoverByCmd::Stop(float fAngle)
{
    m_pMove->byFlags &= 0xF0;
    m_pOwner->SetDirection(fAngle);
    m_bMoving = 0;
}

float CGObjMoverByCmd::GetAngle()
{
    return m_pMove->fAngle;
}

BOOL CGObjMoverByCmd::IsTurning()
{
    return (m_pMove->byFlags & 0xF0) != 0;
}

void CGObjMoverByCmd::Turn(float fElapsed)
{
    if (!IsTurning())
        return;
    BYTE byFlags = m_pMove->byFlags;
    if (byFlags & 0x10)
    {
        m_pMove->fAngle = (float)(fElapsed * GOBJ_PI_F + m_pMove->fAngle);
        while (m_pMove->fAngle >= GOBJ_2PI_F)
            m_pMove->fAngle = (float)(m_pMove->fAngle - GOBJ_2PI_F);
    }
    else if (byFlags & 0x20)
    {
        m_pMove->fAngle = (float)(m_pMove->fAngle - fElapsed * GOBJ_PI_F);
        while (m_pMove->fAngle < 0.0f)
            m_pMove->fAngle = (float)(m_pMove->fAngle + GOBJ_2PI_F);
    }
    else
    {
        return;
    }
    m_pOwner->SetDirection(m_pMove->fAngle);
}
