#include "SR_GameServer/GObjStruct.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/FleaMarket.h"              // CGObj::SendToRegion
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"


// Pool 0xCD7D30 (ctor sub_52DEC0, exit function sub_52DF90, CQue_CGObjEventZone 0xAF7A14).
CChunkAllocatorST<CGObjEventZone> CGObjEventZone::s_Pool(NULL, 0, 500, "CGObjEventZone");

// sub_52DB80: the getter of the object factory (TypeID 4-2).
CGObj* GObjPool_New4_2()
{
    return GObjPool_New(CGObjEventZone::s_Pool);
}

CGObjEventZone::CGObjEventZone()
    : m_pZoneRef(NULL), m_nState(1)
{
}

CGObjEventZone::~CGObjEventZone()
{
    m_pZoneRef = NULL;
    m_nState = 1;
}

void CGObjEventZone::Reset()
{
    CGObjStruct::Reset();
    m_pZoneRef = NULL;
    m_nState = 1;
}

void CGObjEventZone::Release()
{
    CGObjStruct::Release();
    m_pZoneRef = NULL;
    m_nState = 1;
}

void CGObjEventZone::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjEventZone");
}

BOOL CGObjEventZone::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                                DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjStruct::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return 0;
    m_nState = 1;
    m_pZoneRef = (const DWORD*)dwArg5;
    if (dwArg5)
        return 1;
    BSAssertFail();
    return 0;
}

BOOL CGObjEventZone::EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2,
                                float f, DWORD dwFlag)
{
    if (CGObjStruct::EnterWorld(dwWorldRegion, place, place2, f, dwFlag))
        return 1;
    BSAssertFail();
    return 0;
}

int CGObjEventZone::GetEventZoneID()
{
    if (m_pZoneRef)
        return *m_pZoneRef;
    return 0;
}

void CGObjEventZone::WriteToStream(CByteStream* pStream, int nMode)
{
    CGObjStruct::WriteToStream(pStream, nMode);
    BYTE byState = (BYTE)m_nState;
    pStream->Write<DWORD>(*m_pZoneRef);
    pStream->Write<BYTE>(byState);
}

INT_PTR CGObjEventZone::SetZoneState(int nState)
{
    m_nState = nState;
    if (nState == 1)
        return CGObjStruct::vf298(0);
    if (nState == 2)
        return CGObjStruct::vf298(1);
    return BSAssertFail();
}

int CGObjEventZone::GetZoneState()
{
    return m_nState;
}

// Pool 0xCD7D90 (ctor sub_52F270, exit function sub_52F340, CQue_CGObjStruct 0xAF7F0C).
CChunkAllocatorST<CGObjStruct> CGObjStruct::s_Pool(NULL, 0, 500, "CGObjStruct");

// sub_52EB20: the getter of the object factory (TypeID 4-1).
CGObj* GObjPool_New4_1()
{
    return GObjPool_New(CGObjStruct::s_Pool);
}

// ---------------------------------------------------------------------------------------------
// CGObjStruct

CGObjStruct::CGObjStruct()
{
    m_byLifeState = 0;
    m_by15D = 0;
    m_pLifeState = &m_byLifeState;
    m_by15E = 0;
    m_by15F = 1;
    m_dw160 = 0;
    m_dw164 = 0;
    m_strName.clear();
}

CGObjStruct::~CGObjStruct()
{
}

// CGObjStruct::vf00 (0x52ED40)
void CGObjStruct::Reset()
{
    CGObj::Reset();
    m_setInteraction.clear();
    m_by15E = 0;
    m_by15F = 1;
    m_dw160 = 0;
    m_dw164 = 0;
    m_strName.clear();
}

// CGObjStruct::vf214 (0x52EDA0)
void CGObjStruct::Release()
{
    CGObj::Release();
    m_byLifeState = 0;
    m_by15D = 0;
    m_Link.Unlink();
    m_by15E = 0;
    m_dw160 = 0;
    m_dw164 = 0;
    m_by15F = 1;
    m_strName.clear();
}

// CGObjStruct::vf213 (0x52EB60)
void CGObjStruct::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjStruct");
}

BOOL CGObjStruct::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                             DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObj::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return 0;
    const std::set<BYTE>& setKind = m_pRecord->m_pRefObj->TeleportFlags;
    for (std::set<BYTE>::const_iterator it = setKind.begin(); it != setKind.end(); ++it)
    {
        if (!HasAvailableInteraction(*it))
            m_setInteraction.insert(*it);                               // sub_486FE0
    }
    m_Link.Link();
    return 1;
}

BOOL CGObjStruct::EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                             DWORD dwFlag)
{
    if (!CGObj::EnterWorld(dwWorldRegion, place, place2, f, dwFlag))
    {
        BSAssertFail();
        return 0;
    }
    if ((BYTE)dwFlag != 1)
        BSAssertFail();
    if (!RefTypeID_Is(m_pRecord->m_pRefObj->TypeID, 0, 4, 1, 2))
        m_WorldContext.m_fY = place.y;
    return 1;
}

void CGObjStruct::WriteToStream(CByteStream* pStream, int nMode)
{
    if (!m_pRecord)
    {
        BSAssertFail();
        if (!m_pRecord)
            return;
    }
    m_pRecord->Write(pStream, nMode);
    WriteStateToStream(pStream, nMode);                                 // slot 293
    BYTE byLife1 = m_pLifeState[1];
    pStream->Write<BYTE>(m_pLifeState[0]);
    pStream->Write<BYTE>(byLife1);
    if (m_by15F == 6)
    {
        DWORD dw164 = m_dw164;
        pStream->Write<BYTE>(m_by15E);
        pStream->Write<BYTE>(6);
        pStream->WriteStdString(m_strName);
        pStream->Write<DWORD>(dw164);
    }
    else
    {
        DWORD dw164 = m_dw164;
        DWORD dw160 = m_dw160;
        BYTE by15F = m_by15F;
        pStream->Write<BYTE>(m_by15E);
        pStream->Write<BYTE>(by15F);
        pStream->Write<DWORD>(dw160);
        pStream->Write<DWORD>(dw164);
    }
}

INT_PTR CGObjStruct::vf298(BYTE byValue)
{
    if (byValue == vf232())
        return (int)(((DWORD_PTR)m_pLifeState & ~(DWORD_PTR)0xFF) | byValue);
    SendStateChange(16, byValue);
    return CGObj::vf298(byValue);
}

void CGObjStruct::SendStateChange(BYTE byKind, BYTE byValue)
{
    CMsg* pMsg = GameMsg_Alloc(0x351E);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byValue, 1);
    SendToRegion((CGObjChar*)this, pMsg);
}

// ---------------------------------------------------------------------------------------------
// The slots 300 .. 304 (GS45)

void CGObjStruct::SetStructInfo(BYTE by15E, BYTE by15F, DWORD dw160, DWORD dw164,
                                const char* pszName)
{
    m_by15E = by15E;
    m_by15F = by15F;
    m_dw160 = dw160;
    m_dw164 = dw164;
    m_strName.assign(pszName, strlen(pszName));
}

BYTE CGObjStruct::GetByte15E()
{
    return m_by15E;
}

BYTE CGObjStruct::GetByte15F()
{
    return m_by15F;
}

DWORD CGObjStruct::GetDword160()
{
    return m_dw160;
}

DWORD CGObjStruct::GetDword164()
{
    return m_dw164;
}
