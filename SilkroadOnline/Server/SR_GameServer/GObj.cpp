#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GObjPC.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery_Siege.h"
#include "SR_GameServer/AsyncJobMgr.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"

#include "SR_GameServer/GObjFactory.h"
#include <algorithm>
#include <string>
#include <vector>
#include <strsafe.h>
#include "BSLib/DB/Database.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/Region.h"
#ifndef OPENVSRO_NO_UI
#include "SR_GameServer/DisplayWindow.h"
#endif
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr, CGameWorldLayer
#include "SR_GameServer/SiegeFortressMgr.h"
#include "Common/Framework/MassiveMsg.h"        // g_pBSNet

// ---------------------------------------------------------------------------------------------
// The lookups of the game world (CGame, g_pGame) and of the object factory

namespace
{

inline BOOL TypeID_Is(WORD wTypeID, BOOL bBit1, int nTID1, int nTID2, int nTID3, int nTID4)
{
    if (((wTypeID & 2) != 0) != (bBit1 != FALSE))
        return FALSE;
    if (((wTypeID >> 2) & 7) != nTID1)
        return FALSE;
    if (nTID2 >= 0 && ((wTypeID >> 5) & 3) != nTID2)
        return FALSE;
    if (nTID3 >= 0 && ((wTypeID >> 7) & 0xF) != nTID3)
        return FALSE;
    if (nTID4 >= 0 && (wTypeID >> 11) != nTID4)
        return FALSE;
    return TRUE;
}

const char s_szGObjFile[] = "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObj.cpp";

// The texts of slot 231 on the display window: "MoveTo failed : tries to go to a strange
// region" (0xAE787C) and "MoveTo failed : collided" (0xAE78A8).
const char s_szMoveToBadRegion[] =
    "MoveTo\xBD\xC7\xC6\xD0 : \xC0\xCC\xBB\xF3\xC7\xD1 \xB8\xAE\xC0\xFC\xC0\xB8\xB7\xCE "
    "\xB0\xA5\xB7\xC1\xB0\xED \xC7\xD1\xB4\xD9";

const char s_szMoveToCollided[] = "MoveTo\xBD\xC7\xC6\xD0 : \xC3\xE6\xB5\xB9\xB3\xB5\xB4\xD9";

// sub_4840B0 (region in edi, buffer in esi): the region ID (+0x10 points to it, asserted).
WORD* GameRegion_GetID(void* pRegion, WORD* pwRegionID)
{
    if (!(const WORD*)((const CRegion*)pRegion)->m_pRef)
        BSAssertFail();
    *pwRegionID = *(const WORD*)((const CRegion*)pRegion)->m_pRef;
    return pwRegionID;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The TypeID tests (0x488DB0 .. 0x489440): bit 1, TypeID1 .. 4 (-1: any)

#define GOBJ_TYPEID_TEST(Name, bBit1, nTID1, nTID2, nTID3, nTID4)                           \
    BOOL Name(const WORD* pwTypeID)                                                         \
    {                                                                                       \
        return TypeID_Is(*pwTypeID, bBit1, nTID1, nTID2, nTID3, nTID4);                     \
    }

namespace
{

}  // namespace

// sub_489470 (record in esi): the ID of the reference object; a missing one is asserted and
// read anyway.
DWORD CInstanceObj::GetRefObjID()
{
    if (!m_pRefObj)
        BSAssertFail();
    return m_pRefObj->ID;
}

CGObjChar* CGame::FindObjectByID(DWORD dwID)
{
    return (CGObjChar*)GetSingleton_CGame()->FindObject(dwID);
}

CGObjPC* CGame::FindPCByJID(DWORD dwJID)
{
    return MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
}

CGObjPC* CGame::FindPCByCharID(DWORD dwCharID)
{
    return MapFindValue(GetSingleton_CGame()->m_mapPCByCharID, dwCharID);
}

CGObjChar* CGObjFactory::CreateNPC(DWORD dwPlace, CDBRecord* pRecord, CMsg* pMsg, void* pInitData,
                                   int nOne)
{
    CGObjFactory* pFactory = GetSingleton_CGObjFactory();
    return (CGObjChar*)pFactory->CreateItem(pRecord, dwPlace, (INT_PTR)pMsg,
                                              (INT_PTR)pInitData, nOne);
}

// ---------------------------------------------------------------------------------------------
// CGObj

const WORD* CGObj::GetTID(WORD* pwTypeID)
{
    const CInstanceObj* pRecord = (const CInstanceObj*)m_pRecord;
    if (!pRecord)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "CGObj::GetTID() GetDataPermanent Error");
        *pwTypeID = 0;
        return pwTypeID;
    }
    const RefObjCommon* pRefObj = pRecord->m_pRefObj;
    if (!pRefObj)
        BSAssertFail();
    *pwTypeID = pRefObj->TypeID;
    return pwTypeID;
}

void CGObj::SendToRegion(CGObjChar* pObj, CMsg* pMsg)
{
    void* pLink = pObj->m_pRegionLink;
    if (pLink)
    {
        GOBJ_POSITION pos;
        WORD wRegionID = pObj->GetPosition(&pos)->wRegionID;
        ((CMsgBlock*)pLink)->SendToLayer(wRegionID, pMsg);
    }
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
}

CGObj::CGObj()
    : m_dw0C(0), m_dw10(0), m_w14(0), m_f18(0.0f), m_f1C(0.0f), m_f20(0.0f)
{
    m_pLifeState = NULL;
}

CGObj::~CGObj()
{
}

// sub_4848E0 (slot 0)
void CGObj::Reset()
{
    m_dwGameID = 0;
    m_pRecord = NULL;
    m_WorldContext.Clear();
    m_pRegion = NULL;
    m_fLifeStateTime = 0.0f;
    m_vDir.x = 0.0f;
    m_vDir.y = 0.0f;
    m_vDir.z = 0.0f;
    m_pRegionLink = NULL;
    m_dw38 = 1;
    m_pEventHandlerList = NULL;
    m_setInteraction.clear();
    m_byInUse = 0;
    m_dwFortressID = 0;
    m_dwEventResult = 1;
}

// CGObj::vf212 (0x484B80): the game ID and the record; the world / layer DWORD last. A game ID
// whose local part does not fit 21 bits is logged and refused (it cannot happen: the test
// masks the ID with 21 bits first).
BOOL CGObj::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord, DWORD_PTR dwArg4,
                       DWORD_PTR dwArg5)
{
    if (!pRecord)
        BSAssertFail();
    if (!dwGameID)
        BSAssertFail();
    m_dwGameID = dwGameID;
    if ((double)(dwGameID & 0x1FFFFF) >= pow(2.0, 21))
    {
        LogPrintf(0x2000000, "GOBJID is Overflow!! [Max: %d]", (unsigned int)(__int64)pow(2.0, 21));
        if (!((double)(m_dwGameID & 0x1FFFFF) < pow(2.0, 21)) &&
            !BSAssertDialog(382, s_szGObjFile,
                            "m_GID._LocalID < ::pow((double)2, MAX_LOCALOBJID_BITS)"))
        {
            DebugBreak();
        }
        return FALSE;
    }
    if (m_pRecord)
        BSAssertFail();
    if (pRecord && m_pRecord)
        BSAssertFail();
    m_pRecord = pRecord;
    if (!InitFortressID())
        return FALSE;
    *(DWORD*)&m_WorldContext.m_wWorldID = dwWorldLayer;
    return TRUE;
}

// sub_486140
BOOL CGObj::InitFortressID()
{
    const RefObjCommon* pRef = m_pRecord->m_pRefObj;
    if (!pRef)
    {
        BSAssertFail();
        return FALSE;
    }
    if (IsNPCNPC() || IsStruct())
    {
        std::string strName(pRef->AssocFile[3], 0, std::string::npos);
        const char* pszName = strName.c_str();
        if (CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszName,
                           lstrlenA(pszName), "xxx", lstrlenA("xxx")) != CSTR_EQUAL)
        {
            m_dwFortressID =
                GetSingleton_CGameReferenceData()->FindFortressID(strName);
        }
    }
    return TRUE;
}

// CGObj::vf214 (0x484A80): leaves the world, gives the record back to its table (pets keep
// theirs), drops the event handler list, the context, the game ID and the handlers.
void CGObj::Release()
{
    if (!g_pGame || !g_pShardDB)
        return;
    LeaveWorld();
    if (m_pRecord && !IsPet())
    {
        CDBTable* pTable = m_pRecord->GetOwner();
        if (pTable)
            pTable->FreeRecord(m_pRecord);
        else
            LogPrintf(0x2000000, "Cant't find OwnerTable to delete(PermanentData is not NULL)!");
        m_pRecord = NULL;
    }
    if (m_pEventHandlerList)
    {
        CGObjEventHandler::Delete(&m_pEventHandlerList);
        m_pEventHandlerList = NULL;
    }
    m_WorldContext.Clear();
    DetachCustomTeleportCapability();
    if (m_dwGameID)
    {
        GetSingleton_CGObjFactory()->ReleaseGameID(m_dwGameID);
        m_dwGameID = 0;
    }
    m_EventHandlers.Clear();
    m_setInteraction.clear();
}

// CGObj::vf216 (0x484FD0): a copy of the item (a new record of its table) at the place (the
// item's own one when pdwPlace is NULL); the copy's record goes back to table 4 when the
// factory fails.
CGObj* CGObj::CloneItem(const DWORD* pdwPlace)
{
    if (!m_pRecord)
        BSAssertFail();
    if (IsItem() != 1)
        BSAssertFail();
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->GetTableInfo()->m_pTable)
        return NULL;
    CDBRecord* pClone = pRecord->GetTableInfo()->m_pTable->CreateRecord();
    pRecord->CopyTo(pClone);
    if (!pClone)
        return NULL;
    GOBJ_POSITION pos;
    if (!pdwPlace)
        pdwPlace = (const DWORD*)GetWorldID(&pos);
    CGObjChar* pObj = CGObjFactory::CreateNPC(*pdwPlace, pClone, NULL, NULL, 1);
    if (pObj)
    {
        GObj_Cast(pObj)->SetID64(0);
        pClone->ClearAllDirty();
        return GObj_Cast(pObj);
    }
    GetSingleton_CShardDB()->GetTable(4)->FreeRecord(pClone);
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// CGObj: the world

// CGObj::vf172 (0x485360)
BOOL CGObj::EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                       DWORD dwFlag)
{
    GOBJ_PLACE& cur = GetPlace();
    cur = place;
    if (!cur.dw00 && !g_pRegionManager->ResolveCell(&cur, 0))
    {
        LogPrintf(0x2000001,
                  "CGObj::EnterWorld Failed!!! at ResolveCellAndHeight() GAMEWORLDID[%d,%d], "
                  "Pos(%.3f,%.3f,%.3f)",
                  LOWORD(dwWorldRegion), HIWORD(dwWorldRegion), (double)place.x,
                  (double)place.y, (double)place.z);
        return FALSE;
    }
    SetDirection(f);
    SetSpawnLifeState();
    WORD wWorldID = LOWORD(dwWorldRegion);
    WORD wLayerID = HIWORD(dwWorldRegion);
    if (wWorldID < 1)
        BSAssertFail();
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    *(DWORD*)&m_WorldContext.m_wWorldID = dwWorldRegion;
    m_WorldContext.m_pGameWorld = pMgr->FindWorld(wWorldID);
    if (!m_WorldContext.m_pGameWorld)
    {
        LogPrintf(0x2000001, "CGObj::EnterWorld Failed!!! at GetWorld() GAMEWORLDID[%d,%d]",
                  wWorldID, wLayerID);
        if (!m_WorldContext.m_pGameWorld)
            BSAssertFail();
        return FALSE;
    }
    m_WorldContext.m_pLayer = m_WorldContext.m_pGameWorld->GetLayer(wLayerID);
    if (!m_WorldContext.m_pLayer)
    {
        LogPrintf(0x2000001, "CGObj::EnterWorld Failed!!! at GetWorldLayer() GAMEWORLDID[%d,%d]",
                  wWorldID, wLayerID);
        return FALSE;
    }
    m_WorldContext.m_pController =
        m_WorldContext.m_pGameWorld->GetWorldContextController();
    if (!m_WorldContext.m_pController)
    {
        LogPrintf(0x2000001,
                  "CGObj::EnterWorld Failed!!! at GetWorldContextController() "
                  "GAMEWORLDID[%d,%d]",
                  wWorldID, wLayerID);
        if (!m_WorldContext.m_pController)
            BSAssertFail();
        return FALSE;
    }
    if (!m_EventHandlers.IsEventBlocked(0, 3))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        m_EventHandlers.Fire(0, 3, &arg);
    }
    if (!MoveToPlace(place2, (BYTE)dwFlag))
    {
        LogPrintf(0x2000001,
                  "CGObj::EnterWorld Failed!!! at MoveTo() GAMEWORLDID[%d,%d] "
                  "Pos(%.3f,%.3f, %.3f) Reason(%d) Err(%d)",
                  wWorldID, wLayerID, (double)place2.x, (double)place2.y, (double)place2.z,
                  (BYTE)dwFlag, 0);
        return FALSE;
    }
    // The original tests kind 0 again before it fires kind 2.
    if (!m_EventHandlers.IsEventBlocked(0, 3))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        m_EventHandlers.Fire(2, 3, &arg);
    }
    BYTE byResult =
        GetSingleton_CGameWorldMgr()->EnterInstanceWorld(dwWorldRegion, this);
    if (byResult == 1)
        return TRUE;
    BSAssertFail();
    LogPrintf(0x2000001,
              "CGame::EnterWorld Instance GameWorld Enter Failed!!! GAMEWORLDID[%d,%d] error[%d]",
              wWorldID, wLayerID, byResult);
    return FALSE;
}

// CGObj::vf217 (0x485150): the leave events (0 before, 2 after the link is dropped); the region
// and its link are only dropped while the game is not closing.
void CGObj::LeaveWorld()
{
    if (!m_EventHandlers.IsEventBlocked(0, 4))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        m_EventHandlers.Fire(0, 4, &arg);
    }
    if (!g_pGame || g_pGame->m_bClosing == 1)
        return;
    if (!m_pRegionLink)
    {
        m_pRegion = NULL;
        return;
    }
    ChangeRegionLink(NULL, 0, 0);
    m_pRegion = NULL;
    m_pRegionLink = NULL;
    if (!m_EventHandlers.IsEventBlocked(2, 4))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        m_EventHandlers.Fire(2, 4, &arg);
    }
}

// CGObj::vf231 (0x485740): reason 7 places the object without the move check; otherwise the
// move is resolved first (refused: 0). 2 after a clean move, 1 after a collision.
int CGObj::MoveToPlace(GOBJ_PLACE place, BYTE byReason)
{
    DWORD dwResult = 0;
    GOBJ_PLACE& cur = GetPlace();
    if (byReason == 7)
    {
        ChangeRegionLink(NULL, 0, 0);
        if (!g_pRegionManager->ResolveCell(&place, 0))
            return 0;
        cur = place;
        m_pRegion = NULL;
        m_pRegionLink = NULL;
    }
    else
    {
        if (IsPC() || IsCOS())
            dwResult = g_pRegionManager->ResolveMove(1, m_dw38, &cur, &place, 0, this);
        else
            dwResult = g_pRegionManager->ResolveMove(0, m_dw38, &cur, &place, 0, this);
        if (dwResult & 0x10000000)
        {
            place = cur;
            AddDisplayEffect(s_szMoveToBadRegion);
            return 0;
        }
    }
    if (!UpdatePlace(place, byReason))
        return 0;
    if (!(dwResult & 1))
        return 2;
    AddDisplayEffect(s_szMoveToCollided);
    return 1;
}

// sub_4858E0: the place is taken when the link of the current region keeps it (or reason 3);
// otherwise the region of the place is entered: a region that refuses a player moves him with
// slot 222 instead (mode 3).
BOOL CGObj::UpdatePlace(GOBJ_PLACE place, BYTE byReason)
{
    CRegion* pRegion = NULL;
    if (!place.dw00)
        return FALSE;
    BOOL bEnterRegion = FALSE;
    BOOL bSetRegion = FALSE;
    GOBJ_PLACE& cur = GetPlace();
    if (m_pRegionLink)
    {
        if (cur.wRegionID != place.wRegionID)
        {
            if (byReason == 3)
                goto Commit;
            if (((CMsgBlock*)m_pRegionLink)->Contains(place))
                BSAssertFail();
        }
        if (byReason == 3)
            goto Commit;
        if (((CMsgBlock*)m_pRegionLink)->Contains(place))
            goto Commit;
    }
    bEnterRegion = TRUE;
    GetSingleton_CMap();
    pRegion = CMap::FindRegion((DWORD*)&m_WorldContext.m_wWorldID, place.wRegionID);
    if (!pRegion)
        return FALSE;
    if (pRegion == m_pRegion)
        goto Commit;
    if (m_pRegion && !CanChangeRegion((DWORD_PTR)m_pRegion, (DWORD_PTR)pRegion))
        return FALSE;
    if (!pRegion->CanEnter(this, (CRegion*)m_pRegion))
        return FALSE;
    if (pRegion->IsActive())
    {
        bSetRegion = TRUE;
        goto Commit;
    }
    if (!IsPC())
    {
        BSAssertFail();
        return FALSE;
    }
    {
        WORD wRegionID;
        GameRegion_GetID(pRegion, &wRegionID);
        GOBJ_POSITION pos;
        MoveTo((DWORD*)GetWorldID(&pos), wRegionID, place.x, place.y, place.z, 3);
        return TRUE;
    }

Commit:
    cur = place;
    if (bEnterRegion == 1)
    {
        if (!pRegion)
            BSAssertFail();
        if (bSetRegion == 1)
            SetRegion(pRegion);
        void* pLink = pRegion->FindBlock(cur);
        if (!pLink)
            BSAssertFail();
        ChangeRegionLink(pLink, bSetRegion, byReason ? byReason : 4);
    }
    return TRUE;
}

// CGObj::vf236 (0x485BB0): the old link is left, the new one entered (with the old link and
// the reason), then slot 299.
BOOL CGObj::ChangeRegionLink(void* pLink, DWORD dwArg2, BYTE byReason)
{
    if (m_pRegionLink)
        ((CMsgBlock*)m_pRegionLink)->RemoveObject(this, (CMsgBlock*)pLink);
    if (pLink)
        ((CMsgBlock*)pLink)->AddObject(this, (CMsgBlock*)m_pRegionLink, byReason);
    SetRegionLink(pLink, dwArg2);
    return TRUE;
}

// CGObj::vf183 (0x485B80)
WORD CGObj::LeaveWorldReq()
{
    return GetSingleton_CGameWorldMgr()->LeaveWorld(this);
}

// CGObj::vf150 (0x4850D0)
__int64* CGObj::GetWorldLayerData(const char* pszName)
{
    CGameWorldLayer* pLayer = m_WorldContext.m_pLayer;
    if (!pLayer)
        BSAssertFail();
    return pLayer->GetData(pszName);
}

// CGObj::vf151 (0x485100)
void CGObj::SetWorldLayerData(const char* pszName, const __int64* pValue)
{
    CGameWorldLayer* pLayer = m_WorldContext.m_pLayer;
    if (!pLayer)
        BSAssertFail();
    pLayer->SetData(pszName, pValue);
}

// CGObj::vf152 (0x485130)
GObjUserMap* CGObj::GetInstanceWorldUsers()
{
    CGameWorldLayer* pLayer = m_WorldContext.m_pLayer;
    if (!pLayer)
        BSAssertFail();
    return pLayer->GetUsers();
}

// CGObj::vf181 (0x485B60)
CEventHandlers* CGObj::GetEventHandlers()
{
    return &m_EventHandlers;
}

// CGObj::vf182 (0x485B70)
CEventHandlers* CGObj::GetWorldLayerEventHandlers()
{
    CGameWorldLayer* pLayer = m_WorldContext.m_pLayer;
    if (!pLayer)
        return NULL;
    return pLayer->GetEventHandlers();
}

// CGObj::vf297 (0x4860B0): slot 81 of every object of the layer.
void CGObj::RaiseEventToWorldUsers(int nEvent, int nArg2, void* pParam)
{
    GObjUserMap* pUsers = GetInstanceWorldUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (pObj)
            pObj->RaiseEvent2(nEvent, nArg2, pParam);
    }
}

// CGObj::vf61 (0x485EB0): region and position, packed (GOBJ_ENTRY_POINT).
INT_PTR CGObj::GetPosInfo(void* pOut)
{
    GOBJ_ENTRY_POINT* pPoint = (GOBJ_ENTRY_POINT*)pOut;
    const GOBJ_PLACE& cur = GetPlace();
    pPoint->wRegionID = cur.wRegionID;
    pPoint->vPos.x = cur.x;
    pPoint->vPos.y = cur.y;
    pPoint->vPos.z = cur.z;
    return (INT_PTR)pOut;
}

WORD* CGObj::GetRegionID(WORD* pwRegionID)
{
    *pwRegionID = GetPlace().wRegionID;
    return pwRegionID;
}

// The intrinsic of the original (__CIatan2 through __cintrindisp2) takes Z and X of the offset.
float CGObj::GetAngleTo(const Vector3* pPos, WORD wRegionID)
{
    const GOBJ_PLACE& cur = GetPlace();
    Vector3 vFrom;
    vFrom.x = cur.x;
    vFrom.y = cur.y;
    vFrom.z = cur.z;
    WORD wFromRegion;
    GetRegionID(&wFromRegion);
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &vFrom, pPos, &wFromRegion, &wRegionID);
    return (float)atan2((double)vOffset.z, (double)vOffset.x);
}

void CGObj::WritePositionAndID(CMsg* pMsg)
{
    WritePosition(pMsg);
    DWORD dwGameID = m_dwGameID;
    pMsg->WriteBytes(&dwGameID, 4);
}

// CGObj::vf293 (0x484FB0)
void CGObj::WriteStateToStream(CByteStream* pStream, int nMode)
{
    pStream->Write<DWORD>(m_dwGameID);
    WritePositionToStream(pStream);
}

// ---------------------------------------------------------------------------------------------
// CGObj: the life state (the block +0x30 belongs to the derived class)

// CGObj::vf124 (0x484A20): 0 resets the time, 2 adds fTime to it.
BYTE CGObj::SetLifeState(BYTE byState, BYTE byArg2, float fTime)
{
    if (!m_pLifeState)
        BSAssertFail();
    if (byState == 0)
        m_fLifeStateTime = 0.0f;
    else if (byState == 2)
        m_fLifeStateTime += fTime;
    if (m_pLifeState)
        *m_pLifeState = byState;
    return byState;
}

// CGObj::vf62 (0x485EE0)
BYTE CGObj::GetLifeState()
{
    return *m_pLifeState;
}

// CGObj::vf232 (0x485EF0)
BYTE CGObj::vf232()
{
    return m_pLifeState[1];
}

// CGObj::vf298 (0x484A60)
INT_PTR CGObj::vf298(BYTE byValue)
{
    if (m_pLifeState)
        m_pLifeState[1] = byValue;
    return (INT_PTR)m_pLifeState;
}

// CGObj::vf218 (0x484CF0)
BYTE CGObj::OnDecayed()
{
    return SetLifeState(3, 0xFF, 0.0f);
}

// CGObj::vf211 (0x484D10): in life state 2 the time runs; at the decay time of the reference
// object slot 218.
void CGObj::Update(float fElapsed)
{
    if (GetLifeState() == 2)
    {
        m_fLifeStateTime += fElapsed;
        if (m_pRecord->m_pRefObj->DecayTime <= m_fLifeStateTime)
            OnDecayed();
    }
}

// CGObj::vf04 (0x485CE0)
WORD CGObj::GetTypeID()
{
    WORD wTypeID;
    return *GetTID(&wTypeID);
}

// ---------------------------------------------------------------------------------------------
// CGObj: the available interactions (+0x130)

// CGObj::vf89 (0x484E40). The original returns the pointer the insert helper leaves in eax.
int CGObj::AddAvailableInteraction(DWORD dwArg1)
{
    int nResult = HasAvailableInteraction((BYTE)dwArg1);
    if (nResult)
        return nResult;
    m_setInteraction.insert((BYTE)dwArg1);
    return 0;
}

// CGObj::vf228 (0x484DF0)
BOOL CGObj::HasAvailableInteraction(BYTE byKind)
{
    return m_setInteraction.find(byKind) != m_setInteraction.end();
}

// CGObj::vf229 (0x484E80): a missing one is asserted.
void CGObj::RemoveAvailableInteraction(BYTE byKind)
{
    std::set<BYTE>::iterator it = m_setInteraction.find(byKind);
    if (it == m_setInteraction.end())
        BSAssertFail();
    else
        m_setInteraction.erase(it);
}

// CGObj::vf227 (0x484F70): sub_484EE0 (object in eax, message in edi: the count as a BYTE,
// then the kinds), then the spawn description with interaction 28.
void CGObj::WriteAvailableInteractions(DWORD_PTR dwArg1, CMsg* pMsg)
{
    BYTE byCount = (BYTE)m_setInteraction.size();
    pMsg->WriteBytes(&byCount, 1);
    for (std::set<BYTE>::const_iterator it = m_setInteraction.begin();
         it != m_setInteraction.end(); ++it)
    {
        pMsg->WriteBytes(&*it, 1);
    }
    if (HasAvailableInteraction(0x1C) == 1)
        m_SpawnInfo.Write(pMsg);
}

BOOL CGObj::HasAnyInteraction_8_28_9_30()
{
    return HasAvailableInteraction(8) == 1 || HasAvailableInteraction(0x1C) == 1 ||
           HasAvailableInteraction(9) == 1 || HasAvailableInteraction(0x1E) == 1;
}

// ---------------------------------------------------------------------------------------------
// CGObj: the event handler list (+0x144). Without a list slots 79 .. 83 return 0.

// CGObj::vf78 (0x485F00)
void* CGObj::RegisterEventHandler(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3)
{
    if (!m_pEventHandlerList)
    {
        m_pEventHandlerList = CGObjEventHandler::New();
        m_pEventHandlerList->SetOwner(this);
    }
    return m_pEventHandlerList->Register(dwArg1, dwArg2, dwArg3);
}

// CGObj::vf79 (0x485F40)
int CGObj::UnregisterEventHandler(DWORD_PTR dwArg1)
{
    if (!m_pEventHandlerList)
        return 0;
    return m_pEventHandlerList->Unregister(dwArg1);
}

// CGObj::vf80 (0x485F90)
INT_PTR CGObj::RaiseEvent(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4)
{
    m_dwEventResult = 1;
    if (!m_pEventHandlerList)
        return 0;
    return m_pEventHandlerList->RaiseEvent(dwArg1, dwArg2, dwArg3, dwArg4);
}

// CGObj::vf81 (0x485F60)
int CGObj::RaiseEvent2(int nEvent, int nArg2, void* pParam)
{
    m_dwEventResult = 1;
    if (!m_pEventHandlerList)
        return 0;
    return m_pEventHandlerList->RaiseEvent2(nEvent, nArg2, pParam);
}

// CGObj::vf83 (0x486080)
void* CGObj::RaiseEventSingle(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3)
{
    if (!m_pEventHandlerList)
        return NULL;
    return m_pEventHandlerList->RaiseEventSingle(dwArg1, dwArg2, dwArg3);
}

// CGObj::vf148 (0x485FD0): the text at the place of the object on the display window (only
// with the display updates on).
void CGObj::AddDisplayEffect(const char* pszFormat, ...)
{
#ifndef OPENVSRO_NO_UI
    if (!g_bDisplayWindowUpdate || !g_pDisplayWindowGame)
        return;
    char szText[0x104];
    va_list args;
    va_start(args, pszFormat);
    int nLength = _vsnprintf_s(szText, 0x104, 0x103, pszFormat, args);
    va_end(args);
    if (nLength < 0 || nLength > 0x103)
    {
        szText[0x103] = 0;
        BSAssertFail();
    }
    else if (nLength == 0x103)
    {
        szText[0x103] = 0;
    }
    if (!g_pDisplayWindowGame)
        BSAssertFail();
    // The formatted text goes through "%s" (the binary passes it as the format).
    g_pDisplayWindowGame->AddEffect(GetPlace(), "%s", szText);
#endif
}

RefTeleLink* CGObj::FindTeleportLink(DWORD dwTargetID)
{
    RefTeleportRow* pTeleport = m_pRecord->m_pRefObj->pTeleport;
    if (!pTeleport)
        return NULL;
    return pTeleport->FindLink(dwTargetID);
}

// The rate is the record's TaxRatio (+0x20; the record asserted).
WORD CGObj::GetFortressTaxRate(DWORD dwGuildID)
{
    if (!m_dwFortressID)
        return 0;
    WORD wRate = 0;
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(m_dwFortressID);
    if (pFortress)
    {
        if (!pFortress->GetRecord())
            BSAssertFail();
        wRate = (WORD)pFortress->GetRecord()->TaxRatio;
        if ((short)wRate > 0)
        {
            if (pFortress->GetOwnerGuild() &&
                dwGuildID == ((CGuildCommon*)pFortress->GetOwnerGuild())->GetID())
            {
                wRate = 0;
            }
            else if (pFortress->IsAllianceGuild(dwGuildID))
            {
                wRate = 0;
            }
        }
    }
    return wRate;
}

// ---------------------------------------------------------------------------------------------
// The fortress tax of an object (0x486330 / 0x486390)

void CGObj::AddFortressTax(__int64 nAmount)
{
    if (nAmount <= 0 || !m_dwFortressID)
        return;
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(m_dwFortressID);
    if (!pFortress)
        return;
    pFortress->AddTaxIncome(nAmount);
    pFortress->Save(0);
}

__int64 CGObj::GetFortressTax(DWORD dwGuildID, __int64 nAmount)
{
    short nRate = (short)GetFortressTaxRate(dwGuildID);
    return (__int64)((double)nRate / 100.0 * (double)nAmount);
}

// ---------------------------------------------------------------------------------------------
// The custom teleport capability (slots 77 / 296): the spawn description +0xDC

// CGObj::vf77 (0x4863C0): only structures and NPC NPCs take a (valid) description; it adds
// the available interaction 28 and calls slot 295.
int CGObj::AttachCustomTeleportCapability(DWORD_PTR dwArg1)
{
    if (!IsStruct() && !IsNPCNPC())
        return 0;
    if (!m_SpawnInfo.Assign((const GOBJ_SPAWN_INFO*)dwArg1))
        return 0;
    if (!HasAvailableInteraction(28))
        AddAvailableInteraction(28);
    OnCustomTeleportChanged();
    return 1;
}

// CGObj::vf296 (0x486430): drops a set description and the available interaction 28, then
// calls slot 295.
void CGObj::DetachCustomTeleportCapability()
{
    if (!m_SpawnInfo.bSet)
        return;
    m_SpawnInfo.Reset();
    std::set<BYTE>::iterator it = m_setInteraction.find(28);
    if (it != m_setInteraction.end())
        m_setInteraction.erase(it);
    OnCustomTeleportChanged();
}

// sub_4864B0
BOOL GAME_POINT::IsValid() const
{
    switch (dw00)
    {
    case 0:
        return TRUE;
    case 1:
        return dw04 != 0;
    case 2:
        return wRegionID != 0;
    default:
        return FALSE;
    }
}

// sub_4864E0
BOOL GAME_POINT::GetTarget(Vector3* pPos, WORD* pwRegionID, WORD* pwWorld, CGObj* pObj) const
{
    WORD wWorld;
    switch (dw00)
    {
    case 0:
        // The teleport point: the original calls sub_4E0130 (0x48655A), not the death point.
        ((CGObjChar*)pObj)->GetReturnPointA(pwRegionID, pPos, &wWorld);
        pwWorld[0] = wWorld;
        pwWorld[1] = 1;
        return TRUE;
    case 1:
        ((const AJ_POINT_RECORD*)dw04)->Get48(pPos, pwRegionID, &wWorld);
        pwWorld[0] = wWorld;
        pwWorld[1] = 1;
        return TRUE;
    case 2:
        *(DWORD*)pwWorld = (DWORD)dw08;
        *pwRegionID = wRegionID;
        pPos->x = x;
        pPos->y = y;
        pPos->z = z;
        return TRUE;
    default:
        BSAssertFail();
        return FALSE;
    }
}

BOOL GOBJ_SPAWN_X::IsValid() const
{
    if (pfnCheck || (unsigned int)nKind <= 8)
        return TRUE;
    BSAssertFail();
    return FALSE;
}

BOOL GOBJ_SPAWN_X::Check(CGObj* pObj) const
{
    if (pfnCheck)
        return pfnCheck(pOwner->strName.c_str(), pObj);
    if (!IsValid())
    {
        BSAssertFail();
        return FALSE;
    }
    // The trijob block of a player (+0x1FB4), tested against NULL as the original does.
    PC_TRIJOB_BLOCK* pTrijob = &static_cast<CGObjPC*>(pObj)->m_Trijob;
    if ((nKind == GOBJ_SPAWN_TRADER || nKind == GOBJ_SPAWN_HUNTER ||
         nKind == GOBJ_SPAWN_THIEF || nKind == GOBJ_SPAWN_TRADER_THIEF) && !pTrijob)
    {
        BSAssertFail();
        return FALSE;
    }
    switch (nKind)
    {
    case GOBJ_SPAWN_TRADER:
        return pTrijob->GetJobType() == 1;
    case GOBJ_SPAWN_HUNTER:
        return pTrijob->GetJobType() == 2;
    case GOBJ_SPAWN_THIEF:
        return pTrijob->GetJobType() == 3;
    case GOBJ_SPAWN_TRADER_THIEF:
        if (pTrijob->GetJobType() == 1 || pTrijob->GetJobType() == 3)
            return TRUE;
        return FALSE;
    case GOBJ_SPAWN_ID:
        return (DWORD)pObj->GetID64() == dwValue;
    case GOBJ_SPAWN_PARTY:
        return static_cast<CGObjPC*>(pObj)->GetPartyID() == dwValue;
    case GOBJ_SPAWN_GUILD:
        return ((CGObjPC*)pObj)->GetGuildID() == dwValue;
    default:
        {
            DWORD dwID = (DWORD)pObj->GetID64();
            if (setID.find(dwID) != setID.end())
                return nKind == GOBJ_SPAWN_IN_SET;
            return nKind != GOBJ_SPAWN_IN_SET;
        }
    }
}

BOOL GOBJ_SPAWN_X::SetValueFrom(CGObj* pObj)
{
    if (!pObj)
    {
        BSAssertFail();
        return FALSE;
    }
    switch (nKind)
    {
    case GOBJ_SPAWN_TRADER:
    case GOBJ_SPAWN_HUNTER:
    case GOBJ_SPAWN_THIEF:
    case GOBJ_SPAWN_TRADER_THIEF:
        dwValue = 0xFFFFFFFF;
        break;
    case GOBJ_SPAWN_ID:
        dwValue = (DWORD)pObj->GetID64();
        break;
    case GOBJ_SPAWN_PARTY:
        dwValue = static_cast<CGObjPC*>(pObj)->GetPartyID();
        break;
    case GOBJ_SPAWN_GUILD:
        dwValue = ((CGObjPC*)pObj)->GetGuildID();
        break;
    default:
        break;
    }
    return dwValue != 0;
}

int GOBJ_SPAWN_X::GetKind() const
{
    switch (nKind)
    {
    case 2: return 2;
    case 3: return 3;
    case 4: return 4;
    case 5: return 5;
    case 6: return 6;
    case 7: return 7;
    case 8: return 8;
    default: return 1;
    }
}

void GOBJ_SPAWN_INFO::Reset()
{
    strName.assign("Nonamed", 7);
    vecPoint.clear();
    x.nKind = -1;
    x.pfnCheck = NULL;
    x.setID.clear();
    x.dwValue = 0;
    bSet = FALSE;
}

BOOL GOBJ_SPAWN_INFO::IsValid() const
{
    if (!x.IsValid())
        return FALSE;
    int nCount = (int)vecPoint.size();
    if (nCount == 0)
        return FALSE;
    for (int i = 0; i < nCount; ++i)
    {
        if (!(&vecPoint.at(i))->IsValid())
            return FALSE;
    }
    return TRUE;
}

BOOL GOBJ_SPAWN_INFO::Assign(const GOBJ_SPAWN_INFO* pSource)
{
    if (!pSource->IsValid())
        return FALSE;
    strName.assign(pSource->strName, 0, std::string::npos);
    vecPoint = pSource->vecPoint;
    x = pSource->x;     // sub_486950: the owner is copied too
    bSet = TRUE;
    return TRUE;
}

BOOL GOBJ_SPAWN_INFO::Check(CGObj* pObj) const
{
    if (!bSet)
    {
        BSAssertFail();
        return FALSE;
    }
    return x.Check(pObj) != FALSE;
}

BOOL GOBJ_SPAWN_INFO::GetTarget(int nIndex, CGObj* pObj, WORD* pwWorld, WORD* pwRegionID,
                                Vector3* pPos) const
{
    if (!bSet)
    {
        BSAssertFail();
        return FALSE;
    }
    int nCount = (int)vecPoint.size();
    if (nIndex < 0 || nIndex >= nCount || !x.Check(pObj))
        return FALSE;
    (&vecPoint.at(nIndex))->GetTarget(pPos, pwRegionID, pwWorld, pObj);
    return TRUE;
}

// sub_486AC0
void GOBJ_SPAWN_INFO::Write(CMsg* pMsg) const
{
    BYTE byValue = (BYTE)vecPoint.size();
    pMsg->WriteBytes(&byValue, 1);
    for (unsigned int i = 0; i < vecPoint.size(); ++i)
    {
        switch (vecPoint.at(i).dw00)
        {
        case 0:
            byValue = 0;
            pMsg->WriteBytes(&byValue, 1);
            break;
        case 1:
            if (!vecPoint.at(i).dw04)
            {
                BSAssertFail();
                break;
            }
            byValue = 1;
            pMsg->WriteBytes(&byValue, 1);
            *pMsg << ((const AJ_POINT_RECORD*)vecPoint.at(i).dw04)->CodeName128;
            break;
        case 2:
            {
                byValue = 2;
                pMsg->WriteBytes(&byValue, 1);
                pMsg->WriteBytes(&vecPoint.at(i).wRegionID, 2);
                int nX = 0;
                int nY = 0;
                int nZ = 0;
                nX = (int)vecPoint.at(i).x;
                nY = (int)vecPoint.at(i).y;
                nZ = (int)vecPoint.at(i).z;
                pMsg->WriteBytes(&nX, 4);
                pMsg->WriteBytes(&nY, 4);
                pMsg->WriteBytes(&nZ, 4);
            }
            break;
        default:
            BSAssertFail();
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Distance, position and direction

BOOL CGObj::IsInRange(CGObj* pOther, float fRange)
{
    GOBJ_POSITION posObj;
    GOBJ_POSITION posOther;
    const GOBJ_POSITION* pPosObj = GetWorldID(&posObj);
    if (*(const DWORD*)pPosObj != *(const DWORD*)pOther->GetWorldID(&posOther))
        return FALSE;
    const GOBJ_PLACE& placeOther = pOther->GetPlace();
    const GOBJ_PLACE& placeObj = GetPlace();
    Vector3 vTo = { placeOther.x, placeOther.y, placeOther.z };
    Vector3 vFrom = { placeObj.x, placeObj.y, placeObj.z };
    WORD wOtherRegion;
    WORD wObjRegion;
    const WORD* pwOtherRegion = pOther->GetRegionID(&wOtherRegion);
    const WORD* pwObjRegion = GetRegionID(&wObjRegion);
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &vFrom, &vTo, pwObjRegion, pwOtherRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x +
                    vOffset.z * vOffset.z;
    if (fRange < (float)sqrt(fSquare))
        return FALSE;
    return TRUE;
}

// CGObj::vf195 (0x486EA0): a monster whose reference has bit 0 of SpecialFlag2 set.
int CGObj::IsChinsTombMonster()
{
    if (IsMonster() && (m_pRecord->m_pRefObj->SpecialFlag2 & 1))
        return 1;
    return 0;
}

// The radians become degrees as a float, then 0 .. 360 degrees 0 .. 65535 (truncated).
GOBJ_POS_ANGLE::GOBJ_POS_ANGLE(const Vector3* pPos, float fAngle)
{
    if (fAngle < 0.0f)
        fAngle = (float)(fAngle + 6.283185482025146);
    pos.x = pPos->x;
    pos.y = pPos->y;
    pos.z = pPos->z;
    float fDegree = (float)(fAngle * 57.295780181884766);
    wAngle = (WORD)(int)(fDegree / 360.0 * 65535.0);
}

float GameMath_Atan2(float fY, float fX)
{
    return (float)atan2((double)fY, (double)fX);
}

void CGObj::WritePosition(CMsg* pMsg)
{
    float fAngle = (float)atan2((double)m_vDir.z, (double)m_vDir.x);
    GOBJ_POS_ANGLE pos(&GetPlace().pos, fAngle);
    pMsg->WriteBytes(&GetPlace().wRegionID, 2);
    pMsg->WriteBytes(&pos, 0x0E);
}

void CGObj::WritePositionToStream(CByteStream* pStream)
{
    float fAngle = (float)atan2((double)m_vDir.z, (double)m_vDir.x);
    GOBJ_POS_ANGLE pos(&GetPlace().pos, fAngle);
    pStream->Write<WORD>(GetPlace().wRegionID).Write<GOBJ_POS_ANGLE>(pos);
}

// ---------------------------------------------------------------------------------------------
// Reference lookups

DWORD CReferenceData::FindFortressID(const std::string& strCodeName)
{
    const CReferenceData::RefSiegeFortressVector& vec =
        m_vecSiegeFortress;
    for (CReferenceData::RefSiegeFortressVector::const_iterator it = vec.begin();
         it != vec.end(); ++it)
    {
        const char* pszName = (*it)->CodeName128.c_str();
        const char* pszFind = strCodeName.c_str();
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszName,
                           lstrlenA(pszName), pszFind, lstrlenA(pszFind)) == CSTR_EQUAL)
        {
            return (*it)->FortressID;
        }
    }
    return 0;
}

RefTeleLink* RefTeleportRow::FindLink(DWORD dwTargetID)
{
    for (unsigned int i = 0; i < this->vecLink.size(); ++i)
    {
        if (this->vecLink.at(i)->pTargetTeleport->ID == dwTargetID)
            return this->vecLink.at(i);
    }
    return NULL;
}

GOBJ_TYPEID_TEST(TypeID_Is3_3_3_10, FALSE, 3, 3, 3, 10)    // sub_488DB0

GOBJ_TYPEID_TEST(TypeID_Is3_3_14_1, FALSE, 3, 3, 14, 1)    // sub_488E70

GOBJ_TYPEID_TEST(TypeID_Is4_1,      FALSE, 4, 1, -1, -1)   // sub_488F00

GOBJ_TYPEID_TEST(TypeID_Is3_1_6,    FALSE, 3, 1, 6, -1)    // sub_488FB0

GOBJ_TYPEID_TEST(TypeID_Is3_3_1_2,  FALSE, 3, 3, 1, 2)     // sub_489070

GOBJ_TYPEID_TEST(TypeID_Is3_3_1_1,  FALSE, 3, 3, 1, 1)     // sub_4890B0

GOBJ_TYPEID_TEST(TypeID_Is3_3_4,    FALSE, 3, 3, 4, -1)    // sub_4890F0

GOBJ_TYPEID_TEST(TypeID_Is3_3_3,    FALSE, 3, 3, 3, -1)    // sub_489120

GOBJ_TYPEID_TEST(TypeID_Is4_2,      FALSE, 4, 2, -1, -1)   // sub_489150

GOBJ_TYPEID_TEST(TypeID_Is1_2_5_6,  TRUE,  1, 2, 5, 6)     // sub_489170

GOBJ_TYPEID_TEST(TypeID_Is1_2_5_5,  TRUE,  1, 2, 5, 5)     // sub_4891B0

GOBJ_TYPEID_TEST(TypeID_Is1_2_3_1,  TRUE,  1, 2, 3, 1)     // sub_489310

GOBJ_TYPEID_TEST(TypeID_Is1_2_3_2,  TRUE,  1, 2, 3, 2)     // sub_489350

GOBJ_TYPEID_TEST(TypeID_Is1_2_1_3,  TRUE,  1, 2, 1, 3)     // sub_489390

GOBJ_TYPEID_TEST(TypeID_Is1_2_1_2,  TRUE,  1, 2, 1, 2)     // sub_4893D0

GOBJ_TYPEID_TEST(TypeID_Is1_2_1,    TRUE,  1, 2, 1, -1)    // sub_489410

GOBJ_TYPEID_TEST(TypeID_Is1_2_2,    TRUE,  1, 2, 2, -1)    // sub_489440

// The tests with a list of TypeID3 / TypeID4 values.
BOOL TypeID_Is3_1_13_124(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    if (!TypeID_Is(wTypeID, FALSE, 3, 1, 13, -1))
        return FALSE;
    WORD wTID4 = (WORD)(wTypeID >> 11);
    return wTID4 == 1 || wTID4 == 2 || wTID4 == 4;
}

BOOL TypeID_IsArmor(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    if (!TypeID_Is(wTypeID, FALSE, 3, 1, -1, -1))
        return FALSE;
    WORD wTID3 = (WORD)((wTypeID >> 7) & 0xF);
    return wTID3 == 2 || wTID3 == 3 || wTID3 == 1 || wTID3 == 10 || wTID3 == 11 || wTID3 == 9;
}

BOOL TypeID_IsShield(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    if (!TypeID_Is(wTypeID, FALSE, 3, 1, 4, -1))
        return FALSE;
    WORD wTID4 = (WORD)(wTypeID >> 11);
    return wTID4 == 1 || wTID4 == 2;
}

BOOL TypeID_Is3_1_7_123(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    if (!TypeID_Is(wTypeID, FALSE, 3, 1, 7, -1))
        return FALSE;
    WORD wTID4 = (WORD)(wTypeID >> 11);
    return wTID4 == 1 || wTID4 == 2 || wTID4 == 3;
}


// ---------------------------------------------------------------------------------------------
// CGObjIDAllocator

DWORD CGObjIDAllocator::Alloc()
{
    do
    {
        if (++m_dwLastID == 0)
            m_dwLastID = 1;
    }
    while (m_setID.find(m_dwLastID) != m_setID.end());
    m_setID.insert(m_dwLastID);
    return m_dwLastID;
}

// ---------------------------------------------------------------------------------------------
// CGObjFactory

CGObjFactory::CGObjFactory()
{
    m_anCount[GOBJ_COUNT_ITEM] = 0;
    m_anCount[GOBJ_COUNT_NPC] = 0;
    m_anCount[GOBJ_COUNT_PC] = 0;
    m_anCount[GOBJ_COUNT_STRUCT] = 0;
    m_anCount[GOBJ_COUNT_SKILLOBJ] = 0;
}

CGObjFactory::~CGObjFactory()
{
}

BOOL CGObjFactory::Create()
{
    m_IDAllocator.m_dwLastID = 0;
    return TRUE;
}

#undef GOBJ_TYPEID_TEST

