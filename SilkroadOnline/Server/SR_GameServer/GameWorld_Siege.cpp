#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorld_Siege.h"

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AgentMsg.h"
#include "SR_GameServer/AsyncJobMgr.h"          // AJ_POINT_RECORD
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr, CGameWorldLayer
#include "SR_GameServer/GameServerExtern.h"     // GetSingleton_CGameReferenceData
#include "SR_GameServer/GameWorldExtern.h"      // CReferenceData::PickFortressStruct
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_COSManager.h"   // m_pRide, GetCart
#include "SR_GameServer/RocTopManager.h"
#include "SR_GameServer/GObjRelationMgr.h"      // GameMsg_Alloc
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/SiegeFortressCommon.h"
#include <list>
#include <strsafe.h>
#include "ServerCommon/RefDataObj.h"            // RefObjCommon::pTeleport
#include "ServerCommon/ReferenceData.h"         // RefTeleportRow
#include "SR_GameServer/Game.h"                 // CGame::RemoveObject
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GItemMonsterCapsule.h"  // CReferenceData::FindSkillByCodeName
#include "SR_GameServer/GObjChar.h"             // m_SkillBlock

// GameWorldSiege.cpp: the members of CGameWorld_Siege (GameWorld.h) ported so far.

namespace
{

// 0xD0B3D8: the agent message of the structure info (slot 37).
CAgentMsg s_SiegeAgentMsg;

// The guild of the player is one of the war (the fortress's guild map; an inlined find).
BOOL IsWarGuild(CSiegeFortress* pFortress, CGObjPC* pPC)
{
    std::set<DWORD>& setGuild = pFortress->GetWarGuilds();
    return setGuild.find(pPC->GetGuildID()) != setGuild.end();
}

const AJ_POINT_RECORD* PickFortressStruct(WORD wValue, BYTE byMode, DWORD dwFortressID)
{
    return reinterpret_cast<const AJ_POINT_RECORD*>(GetSingleton_CGameReferenceData()->PickFortressStruct(wValue,
                                                                                                          byMode,
                                                                                                          dwFortressID));
}

}  // namespace

// GetTickCount_wrap_7 (0x600D70)
DWORD CGameWorld_Siege::ResetTimers()
{
    for (int i = 0; i < 6; ++i)
    {
        m_aTimer[i].bSet = 0;
        m_aTimer[i].dwTick = 0;
    }
    DWORD dwTick = GetTickCount();
    m_aTimer[0].bSet = 1;
    m_aTimer[0].dwTick = dwTick;
    return dwTick;
}

// CGameWorld_Siege::ctor (0x600C60): the timers cleared, no fortress, +84 1, +88 / +8C 0; the
// DWORD +80 is left as it is.
CGameWorld_Siege::CGameWorld_Siege()
{
    for (int i = 0; i < 6; ++i)
    {
        m_aTimer[i].bSet = 0;
        m_aTimer[i].dwTick = 0;
    }
    m_pFortress = NULL;
    m_dw84 = 1;
    m_dw88 = 0;
    m_dw8C = 0;
}

// ---------------------------------------------------------------------------------------------
// Chunk 50

// sub_600D20
CGameWorld_Siege::~CGameWorld_Siege()
{
}

// CGameWorld_Siege::vf10
INT_PTR CGameWorld_Siege::Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2)
{
    if (*pwWorldID != (WORD)m_pRef->ID)
        BSAssertFail();
    switch ((short)wKind)
    {
    case 0:
        return Slot11(pwWorldID, dwArg1, dwArg2);
    case 1:
        return Slot12(pwWorldID, dwArg1, dwArg2);
    case 2:
        return Slot55(pwWorldID, dwArg1, dwArg2);
    case 3:
        return Slot56(pwWorldID, dwArg1, dwArg2);
    case 4:
        return Slot57(pwWorldID, dwArg1, dwArg2);
    case 5:
        return Slot58(pwWorldID, dwArg1, dwArg2);
    default:
        return BSAssertFail();
    }
}

// CGameWorld_Siege::vf28
float CGameWorld_Siege::GetEntryUntouchableTime()
{
    return 11.0f;
}

// CGameWorld_Siege::vf32
int CGameWorld_Siege::Slot32()
{
    CSiegeFortress* pFortress = m_pFortress;
    if (!pFortress)
        return 0;
    return (int)pFortress->GetFortressID();
}

// CGameWorld_Siege::vf36
BOOL CGameWorld_Siege::GetReturnPoint(CGObjPC* pPC, WORD* pwWorld, WORD* pwRegion, Vector3* pPos)
{
    CSiegeFortress* pFortress = GetFortress();
    if (!pFortress)
    {
        BSAssertFail();
        return FALSE;
    }
    DWORD dwGuildID = pPC->GetGuildID();
    if (dwGuildID)
    {
        const AJ_POINT_RECORD* pPoint = NULL;
        BOOL bPoint = FALSE;
        if (pFortress->GetOwnerGuild() && pFortress->GetOwnerGuild()->GetID() == dwGuildID)
        {
            GOBJ_POSITION pos;
            WORD wWorldID = pPC->GetWorldID(&pos)->wGameWorldID;
            pPoint = PickFortressStruct(wWorldID, 2, 0);
            bPoint = TRUE;
        }
        else if (pFortress->IsAllianceGuild(pPC->GetGuildID()))
        {
            CReferenceData* pRef = GetSingleton_CGameReferenceData();
            GOBJ_POSITION pos;
            WORD wWorldID = pPC->GetWorldID(&pos)->wGameWorldID;
            pPoint = reinterpret_cast<const AJ_POINT_RECORD*>(
                pRef->PickFortressStruct(wWorldID, 1, 0));
            bPoint = TRUE;
        }
        if (bPoint)
        {
            if (!pPoint)
            {
                BSAssertFail();
                return FALSE;
            }
            pPoint->Get48(pPos, pwRegion, pwWorld);
            return TRUE;
        }
        if (pFortress->GetStructTeleportPos(pPC->GetGuildID(), pwWorld, pwRegion, pPos))
            return TRUE;
    }
    if (GetDefaultReturnPoint(pwWorld, pwRegion, pPos))
        return TRUE;
    BSAssertFail();
    LogPrintf(0x2000001, "Failed to GetTeleportFortressGatePos. Fortress ID : %d", Slot32());
    return FALSE;
}

// CGameWorld_Siege::vf37
int CGameWorld_Siege::Slot37()
{
    CSiegeFortress* pFortress = GetFortress();
    if (!pFortress)
        return 0;
    CGameWorldLayer* pLayer = m_vecLayer.at(1);
    // eax: the layer count left by the checked index (the callers ignore it).
    if (!pLayer || pLayer->GetUsers()->empty())
        return (int)m_vecLayer.size();
    s_SiegeAgentMsg.Reset();
    int nCount = 0;
    CMsg* pMsg = GameMsg_Alloc(0x385F);
    pFortress->WriteStructInfo(pMsg);
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj || !pObj->IsPC())
            continue;
        CGObjPC* pPC = static_cast<CGObjPC*>(pObj);
        if (pPC->GetClientContext())
        {
            s_SiegeAgentMsg.AddTargetClient(pPC->GetClientContext());
            ++nCount;
        }
        else
        {
            LogPrintf(0x2000001,
                "CGameWorldSiege::SendMsgSiegeStructAllInfoForSiegeUser() - Cant get client "
                "context from PC!!!");
        }
    }
    if (nCount > 0)
        s_SiegeAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    return (int)g_pBSNet->ReleaseMsg(pMsg);
}

// CGameWorld_Siege::vf38
void CGameWorld_Siege::Slot38(DWORD_PTR dwPC)
{
    CGObjPC* pPC = (CGObjPC*)dwPC;
    CSiegeFortress* pFortress = GetFortress();
    if (!pFortress)
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = pPC->AllocMsgForPeer(0x385F);
    pFortress->WriteStructInfo(pMsg);
    pPC->SendMsgToPeer(pMsg);
}

// CGameWorld_Siege::vf39 / vf40: the players of layer 1 in the war; *pnUsers the object count.
int CGameWorld_Siege::CountWarPlayers(int* pnUsers)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(1);
    CSiegeFortress* pFortress = NULL;
    if (!pLayer || !(pFortress = GetFortress()))
    {
        BSAssertFail();
        return -1;
    }
    int nCount = 0;
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj)
        {
            BSAssertFail();
            return -1;
        }
        if (pObj->IsPC() && IsWarGuild(pFortress, static_cast<CGObjPC*>(pObj)))
            ++nCount;
    }
    *pnUsers = (int)pUsers->size();
    return nCount;
}

int CGameWorld_Siege::Slot39()
{
    int nUsers;
    int nCount = CountWarPlayers(&nUsers);
    return nCount < 0 ? 0 : nCount;
}

int CGameWorld_Siege::Slot40()
{
    int nUsers;
    int nCount = CountWarPlayers(&nUsers);
    return nCount < 0 ? 0 : nUsers - nCount;
}

// CGameWorld_Siege::vf41
int CGameWorld_Siege::Slot41()
{
    return (int)m_dw84;
}

// CGameWorld_Siege::vf42
int CGameWorld_Siege::Slot42()
{
    return (int)m_dw88;
}

// CGameWorld_Siege::vf43
int CGameWorld_Siege::GetFortressGatePos(WORD* pwWorld, WORD* pwRegion, Vector3* pPos)
{
    CSiegeFortress* pFortress = GetFortress();
    if (pFortress)
    {
        DWORD dwPointID = pFortress->GetGatePointID();
        const AJ_POINT_RECORD* pPoint = (const AJ_POINT_RECORD*)DwordPtrMap_Find(
            (DwordPtrMap*)&GetSingleton_CGameReferenceData()->m_mapTeleport, dwPointID);
        if (pPoint)
        {
            pPoint->Get48(pPos, pwRegion, pwWorld);
            return 1;
        }
    }
    BSAssertFail();
    return 0;
}

// CGameWorld_Siege::vf44
int CGameWorld_Siege::Slot44()
{
    return Slot45() == 0;
}

// CGameWorld_Siege::vf55
int CGameWorld_Siege::Slot55(const WORD* /*pwWorldID*/, DWORD_PTR /*dwArg1*/, DWORD /*dwArg2*/)
{
    return Slot61(0);
}

// CGameWorld_Siege::vf56
int CGameWorld_Siege::Slot56(const WORD* /*pwWorldID*/, DWORD_PTR /*dwArg1*/, DWORD /*dwArg2*/)
{
    return Slot61(2);
}

// CGameWorld_Siege::vf57
int CGameWorld_Siege::Slot57(const WORD* /*pwWorldID*/, DWORD_PTR /*dwArg1*/, DWORD /*dwArg2*/)
{
    SetDword8C(180);
    DWORD dwTick = GetTickCount();
    m_aTimer[5].bSet = 1;
    m_aTimer[5].dwTick = dwTick;
    CMsg* pMsg = GameMsg_Alloc(0x385F);
    BYTE byKind = 10;
    DWORD dwFortressID = m_pFortress->GetFortressID();
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    return SendToInstance(1, pMsg);
}

// CGameWorld_Siege::vf58
int CGameWorld_Siege::Slot58(const WORD* /*pwWorldID*/, DWORD_PTR /*dwArg1*/, DWORD /*dwArg2*/)
{
    return Slot61(1);
}

// CGameWorld_Siege::vf59
CSiegeFortress* CGameWorld_Siege::SetFortress(CSiegeFortress* pFortress)
{
    m_pFortress = pFortress;
    return pFortress;
}

// CGameWorld_Siege::vf60
CSiegeFortress* CGameWorld_Siege::GetFortress()
{
    return m_pFortress;
}

// CGameWorld_Siege::vf61
int CGameWorld_Siege::Slot61(DWORD dwKind)
{
    if (dwKind == 0)
    {
        m_aTimer[1].dwTick = GetTickCount();
        m_aTimer[1].bSet = 1;
        return 1;
    }
    if (dwKind == 1)
    {
        DWORD dwTick = GetTickCount();
        m_aTimer[3].bSet = 1;
        m_aTimer[3].dwTick = dwTick;
        StartSiege();
        return 1;
    }
    if (dwKind == 2)
    {
        m_aTimer[2].dwTick = GetTickCount();
        m_aTimer[2].bSet = 1;
    }
    else
    {
        BSAssertFail();
    }
    return 1;
}

// CGameWorld_Siege::SetField_0x88
CGameWorld_Siege* CGameWorld_Siege::SetDword88(DWORD dwValue)
{
    m_dw88 = dwValue;
    return this;
}

// CGameWorld_Siege::SetField_0x8C
CGameWorld_Siege* CGameWorld_Siege::SetDword8C(DWORD dwValue)
{
    m_dw8C = dwValue;
    return this;
}

// sub_601400
int CGameWorld_Siege::StartSiege()
{
    CGameWorldLayer* pLayer = m_vecLayer.at(1);
    CSiegeFortress* pFortress = NULL;
    if (!pLayer || !(pFortress = GetFortress()))
    {
        BSAssertFail();
        return 0;
    }
    m_dw84 = 0;
    SetDword88(300);
    std::set<DWORD>& setGuild = pFortress->GetWarGuilds();
    for (std::set<DWORD>::iterator it = setGuild.begin(); it != setGuild.end(); ++it)
        GetSingleton_CGameWorldMgr()->SendFortressGuildInfo(0x10001, *it);
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj)
        {
            BSAssertFail();
            continue;
        }
        if (!pObj->IsPC())
            continue;
        CGObjPC* pPC = static_cast<CGObjPC*>(pObj);
        if (!IsWarGuild(pFortress, pPC))
        {
            pPC->SendFortressGuildInfo();
            pPC->SendFortressInfoB((DWORD)Slot32());
            continue;
        }
        DWORD dwWorldLayer = 0x10001;
        CReferenceData* pRef = GetSingleton_CGameReferenceData();
        const AJ_POINT_RECORD* pPoint = reinterpret_cast<const AJ_POINT_RECORD*>(
            pRef->PickFortressStruct(1, 1, (DWORD)Slot32()));
        if (!pPoint)
        {
            BSAssertFail();
            continue;
        }
        Vector3 vPos;
        WORD wRegion = 0;
        WORD wWorld = 1;
        pPoint->Get48(&vPos, &wRegion, &wWorld);
        pPC->MoveTo(&dwWorldLayer, wRegion, vPos.x, vPos.y, vPos.z, 2);
    }
    return 1;
}

// sub_601C90
int CGameWorld_Siege::GetDefaultReturnPoint(WORD* pwWorld, WORD* pwRegion, Vector3* pPos)
{
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    const AJ_POINT_RECORD* pPoint = reinterpret_cast<const AJ_POINT_RECORD*>(
        pRef->PickFortressStruct(1, 1, (DWORD)Slot32()));
    if (!pPoint)
        return 0;
    pPoint->Get48(pPos, pwRegion, pwWorld);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 109

// sub_601170. The gate point is taken once (slot 43); the region DWORD and the world start at 0.
void CGameWorld_Siege::UpdateWarPlayers(DWORD dwKind)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(1);
    if (!pLayer)
    {
        BSAssertFail();
        return;
    }
    WORD wWorld = 0;
    WORD wRegion = 0;
    Vector3 vPos;
    if (!GetFortressGatePos(&wWorld, &wRegion, &vPos))                      // slot 43
    {
        BSAssertFail();
        return;
    }
    CSiegeFortress* pFortress = GetFortress();                              // slot 60
    if (!pFortress)
    {
        BSAssertFail();
        return;
    }
    DWORD dwWorldLayer = GameWorld_MakeKey(wWorld, 1);
    std::set<DWORD>& setOwner = pFortress->GetOwnerGuilds();
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj)
        {
            BSAssertFail();
            continue;
        }
        if (!pObj->IsPC())
            continue;
        CGObjPC* pPC = static_cast<CGObjPC*>(pObj);
        if (dwKind == 2)
        {
            pFortress->EndRankBuff(pPC);                                    // sub_6204E0
            if (setOwner.find(pPC->GetGuildID()) == setOwner.end())
                pPC->MoveTo(&dwWorldLayer, wRegion, vPos.x, vPos.y, vPos.z, 2);
            continue;
        }
        if (!pFortress->GetOwnerGuild() ||
            pFortress->GetOwnerGuild()->GetID() != pPC->GetGuildID())        // sub_61D280
        {
            pPC->MoveTo(&dwWorldLayer, wRegion, vPos.x, vPos.y, vPos.z, 2); // slot 222
            continue;
        }
        if (dwKind == 0)
            pPC->SendFortressInfoB((DWORD)Slot32());                        // sub_4E0680
    }
    if (dwKind == 2)
    {
        pFortress->ClearGuildMaps();                                        // sub_61EE00
        pFortress->ClearBattleRecords();                                    // sub_628D50
    }
}

// CGameWorld_Siege::vf16. The remaining seconds are unsigned divisions of the tick
// differences; a set timer without the fortress asserts and ends the update.
void CGameWorld_Siege::Update()
{
    DWORD dwTick = GetTickCount();
    for (int i = 0; i < 6; ++i)
    {
        if (m_aTimer[i].bSet == 1)
        {
            if (!m_pFortress)
            {
                BSAssertFail();
                return;
            }
            switch (i)
            {
            case 0:
                if (dwTick - m_aTimer[0].dwTick >= 30000)
                {
                    m_aTimer[0].dwTick = dwTick;
                    m_pFortress->CheckItemForges();                         // sub_61E5C0
                }
                continue;
            case 1:
                if (dwTick - m_aTimer[1].dwTick >= 5000)
                {
                    UpdateWarPlayers(0);
                    m_aTimer[1].bSet = 0;
                    m_aTimer[1].dwTick = 0;
                }
                continue;
            case 2:
                UpdateWarPlayers(2);
                m_aTimer[2].bSet = 0;
                m_aTimer[2].dwTick = 0;
                m_aTimer[5].bSet = 0;
                m_aTimer[5].dwTick = 0;
                SetDword8C(0);
                continue;
            case 3:
                SetDword88((m_aTimer[3].dwTick - dwTick + 300000) / 1000);
                if (dwTick - m_aTimer[3].dwTick >= 300000)
                {
                    m_aTimer[3].bSet = 0;
                    m_aTimer[3].dwTick = 0;
                    m_dw84 = 1;
                    SetDword88(0);
                }
                continue;
            case 5:
                SetDword8C((m_aTimer[5].dwTick - dwTick + 180000) / 1000);
                if (dwTick - m_aTimer[5].dwTick >= 180000)
                {
                    m_aTimer[5].bSet = 0;
                    m_aTimer[5].dwTick = 0;
                    SetDword8C(0);
                }
                continue;
            default:
                break;
            }
        }
        if (i == 4 && dwTick - m_aTimer[4].dwTick >= 30000)
        {
            m_aTimer[4].dwTick = dwTick;
            Slot37();
        }
    }
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_RocFront (chunk 80)

// sub_5EE6B0 (shared with CGameWorld_RocTop::Slot10)
INT_PTR CGameWorld_RocFront::Slot10(const WORD* pwWorldID, WORD /*wKind*/, DWORD_PTR /*dwArg1*/,
                                DWORD /*dwArg2*/)
{
    if ((DWORD)*pwWorldID != (DWORD)m_pRef->ID)
    {
        BSAssertFail();
        return 0;
    }
    return (INT_PTR)m_pRef;
}

// CGameWorld_RocFront::vf13
CGameWorldLayer* CGameWorld_RocFront::CreateLayer(DWORD dwInstanceID, WORD wLayerID,
                                                  const DWORD* pdw14,
                                                  const sGameWorldCreateParam* pParam,
                                                  BYTE* pbyResult)
{
    CGameWorldLayer* pLayer =
        CGameWorld::CreateLayer(dwInstanceID, wLayerID, pdw14, pParam, pbyResult);
    if (!pLayer)
        return pLayer;
    pLayer->GetEventHandlers()->AddHandler(
        2, 19, new ROCFRONT_WORLD_EVENT_HANDLERS::OnUpdate_InitialSpawn, NULL);
    pLayer->GetEventHandlers()->AddHandler(
        2, 19, new ROCFRONT_WORLD_EVENT_HANDLERS::OnUpdate, NULL);
    return pLayer;
}

// CGameWorld_RocFront::vf14
BYTE CGameWorld_RocFront::OnObjectEnter(WORD wLayerID, CGObj* pObj)
{
    BYTE byResult = CGameWorld::OnObjectEnter(wLayerID, pObj);
    if (!pObj->GetEventHandlers())
    {
        BSAssertFail();
        return byResult;
    }
    pObj->IsMonster();
    if (pObj->IsPC())
        pObj->IsPC();
    return byResult;
}

// CGameWorld_RocFront::vf15
BYTE CGameWorld_RocFront::OnPCLeave(CGObjPC* pPC, WORD wLayerID)
{
    BYTE byResult = CGameWorld::OnPCLeave(pPC, wLayerID);
    pPC->IsPC();
    return byResult;
}

// ---------------------------------------------------------------------------------------------
// The Roc world event handlers (chunk 95)

namespace
{

// The layer data value of the object as a DWORD (the handlers read and write only the low
// DWORD of the __int64 values).
inline DWORD* GetRocData(CGObj* pObj, const char* pszName)
{
    return (DWORD*)pObj->GetWorldLayerData(pszName);
}

// The code name of the object equals pszName (CompareStringA, locale 0x400, NORM_IGNORECASE |
// NORM_IGNOREKANATYPE).
inline BOOL IsRocCodeName(CGObj* pObj, const char* pszName)
{
    const char* pszCodeName = pObj->GetCodeName();
    int nLen2 = lstrlenA(pszName);
    int nLen1 = lstrlenA(pszCodeName);
    return CompareStringA(0x400, 0x10001, pszCodeName, nLen1, pszName, nLen2) == CSTR_EQUAL;
}

// The teleport of the gate structure pszGate (asserted when its code name is not pszLink,
// Util_StrCmpNoCase); NULL without the structure reference or its teleport.
const RefTeleportRow* FindRocGateTeleport(const char* pszGate, const char* pszLink)
{
    const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(pszGate));
    if (!pRef || !pRef->pTeleport)
        return NULL;
    if (Util_StrCmpNoCase(pRef->pTeleport->CodeName128.c_str(), pszLink))
        BSAssertFail();
    return pRef->pTeleport;
}

// The inlined tail of ROCFRONT OnDead / ROCTOP OnRocDead: a structure INS_QUEST_TELEPORT
// (CManager_D6A9F8::CreateStruct for the world / layer of pVictim) enters that world at the
// place; it gets the teleport of the gate pszGate (target the gate point: kind 2, world / layer
// 1 / 1, the region and position of Get48) for the users of the instance world of pKiller (their
// IDs in the set, kind GOBJ_SPAWN_IN_SET). The capability is attached again after every
// inserted user. -1 on success (the caller goes on); 9999 without the structure, when it cannot
// enter (removed again) or an attach fails; 0 without the gate or its teleport.
int SpawnRocQuestTeleport(CGObj* pVictim, CGObj* pKiller, GOBJ_PLACE place,
                          const char* pszGate, const char* pszLink)
{
    std::string strName("INS_QUEST_TELEPORT");
    if (!g_pRocTopManager)
        BSAssertFail();
    GOBJ_POSITION pos;
    CGObjChar* pStruct =
        CManager_D6A9F8::CreateStruct(&strName, *(DWORD*)pVictim->GetWorldID(&pos));
    if (!pStruct)
        return 9999;
    if (!pStruct->EnterWorld(*(DWORD*)pVictim->GetWorldID(&pos), place, place, 0.0f, 1))
    {
        GetSingleton_CGame()->RemoveObject(pStruct);
        return 9999;
    }
    const RefTeleportRow* pTeleport = FindRocGateTeleport(pszGate, pszLink);
    if (!pTeleport)
        return 0;
    Vector3 vPos;
    WORD wRegionID = 0;
    WORD wGenWorld;
    reinterpret_cast<const AJ_POINT_RECORD*>(pTeleport)->Get48(&vPos, &wRegionID, &wGenWorld);
    GOBJ_SPAWN_INFO info;
    GAME_POINT aPoint[5];
    for (int i = 0; i < 5; ++i)
        aPoint[i].InitTarget();
    aPoint[0].dw00 = 2;
    aPoint[0].dw08 = MAKELONG(1, 1);
    aPoint[0].wRegionID = wRegionID;
    aPoint[0].x = vPos.x;
    aPoint[0].y = vPos.y;
    aPoint[0].z = vPos.z;
    info.vecPoint.push_back(aPoint[0]);
    info.x.nKind = GOBJ_SPAWN_IN_SET;
    GObjUserMap* pUsers = pKiller->GetInstanceWorldUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pUser = it->second;
        if (!pUser)
            continue;
        info.x.setID.insert((DWORD)pUser->GetID64());
        if (!pStruct->AttachCustomTeleportCapability((DWORD_PTR)&info))
            return 9999;
    }
    return -1;
}

// Every user of the map is moved (slot 222, mode 2) to world / layer 1 / 1 at the point.
void MoveRocUsers(GObjUserMap* pUsers, WORD wRegionID, const Vector3& vPos)
{
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pUser = it->second;
        if (!pUser)
            continue;
        DWORD dwWorld = MAKELONG(1, 1);
        pUser->MoveTo(&dwWorld, wRegionID, vPos.x, vPos.y, vPos.z, 2);
    }
}

// The place of the Tahomet Roc of the Roc front (region 0x64BD); cell, mesh object and the
// WORD after the region stay those of pObj.
GOBJ_PLACE RocFrontTahometPlace(CGObj* pObj)
{
    GOBJ_PLACE place = pObj->GetPlace();
    place.wRegionID = 25789;
    place.x = 1002.03f;
    place.y = -12.72f;
    place.z = 943.96997f;
    return place;
}

}  // namespace

namespace ROCFRONT_WORLD_EVENT_HANDLERS
{

// ROCFRONT_WORLD_EVENT_HANDLERS::OnUpdate_InitialSpawn::vf01: once per layer (Initialized 0) the
// Tahomet Roc is spawned with OnDead; the layer gets OnLeaveWorld (event 4) and
// OnPartyStatusChanged (kind 1, event 22); the Roc front data starts at step 0. 2 without a
// player, 0 when initialised or the monster did not spawn, 1 after the spawn.
// BUG(GS-3072): the WORD after the region of the spawn place is uninitialised stack in the
// binary (the player's place WORD here).
int OnUpdate_InitialSpawn::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj || !pObj->IsPC())
        return 2;
    DWORD* pdwInit = GetRocData(pObj, "RocWorld_Front_Initialized");
    DWORD* pdwNext = GetRocData(pObj, "RocWorld_Front_NextEventTime");
    DWORD* pdwElapsed = GetRocData(pObj, "RocWorld_Front_ElapsedTime");
    DWORD* pdwStep = GetRocData(pObj, "RocWorld_Front_Step");
    DWORD* pdwLast = GetRocData(pObj, "RocWorld_Front_LastTime");
    if (*pdwInit)
        return 0;
    GOBJ_PLACE place = RocFrontTahometPlace(pObj);
    std::string strName("MOB_RM_TAHOMET_ROC");
    if (!g_pRocTopManager)
        BSAssertFail();
    GOBJ_POSITION pos;
    CGObj* pMonster = CManager_D6A9F8::SpawnMonster(
        (const ROC_WORLD_KEY*)pObj->GetWorldID(&pos), strName, place);
    if (!pMonster)
        return 0;
    CEVENTHandler* pDead = new OnDead;
    pMonster->GetEventHandlers()->AddHandler(0, 2, pDead, NULL);
    CEVENTHandler* pParty = new OnPartyStatusChanged;
    OnLeaveWorld* pLeave = new OnLeaveWorld;
    pLeave->m_pPartyHandler = pParty;
    m_pHandlers->AddHandler(0, 4, pLeave, NULL);
    m_pHandlers->AddHandler(1, 22, pParty, NULL);
    *pdwInit = 1;
    *pdwNext = 0;
    *pdwElapsed = 0;
    *pdwStep = 0;
    *pdwLast = GetTickCount();
    pObj->SetWorldLayerData("RocWorld_Front_Initialized", (const __int64*)pdwInit);
    pObj->SetWorldLayerData("RocWorld_Front_NextEventTime", (const __int64*)pdwNext);
    pObj->SetWorldLayerData("RocWorld_Front_ElapsedTime", (const __int64*)pdwElapsed);
    pObj->SetWorldLayerData("RocWorld_Front_Step", (const __int64*)pdwStep);
    pObj->SetWorldLayerData("RocWorld_Front_LastTime", (const __int64*)pdwLast);
    return 1;
}

// ROCFRONT_WORLD_EVENT_HANDLERS::OnUpdate::vf01: the elapsed time grows by the ticks since the
// last update; at step 1, once it reaches the next event time, every user of the instance world
// goes to the gate point of STORE_ROC_FRONT_GATE (world 1; the gate is looked up per user). 2
// without an initialised world or for a step other than 0 / 1 (asserted), else 0.
int OnUpdate::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj || !*GetRocData(pObj, "RocWorld_Front_Initialized"))
        return 2;
    DWORD* pdwNext = GetRocData(pObj, "RocWorld_Front_NextEventTime");
    DWORD* pdwElapsed = GetRocData(pObj, "RocWorld_Front_ElapsedTime");
    DWORD* pdwStep = GetRocData(pObj, "RocWorld_Front_Step");
    DWORD* pdwLast = GetRocData(pObj, "RocWorld_Front_LastTime");
    *pdwElapsed += GetTickCount() - *pdwLast;
    *pdwLast = GetTickCount();
    if (!*pdwStep)
        return 0;
    if (*pdwStep != 1)
    {
        BSAssertFail();
        return 2;
    }
    if (*pdwElapsed < *pdwNext)
        return 0;
    GObjUserMap* pUsers = pObj->GetInstanceWorldUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pUser = it->second;
        if (!pUser)
            continue;
        const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string("STORE_ROC_FRONT_GATE"));
        if (!pRef || !pRef->pTeleport)
            return 0;
        if (Util_StrCmpNoCase(pRef->pTeleport->CodeName128.c_str(), "GATE_RC_ROC_FRONT_GATE"))
            BSAssertFail();
        if (!pRef->pTeleport)
        {
            BSAssertFail();
            return 0;
        }
        Vector3 vPos;
        WORD wRegionID = 0;
        WORD wGenWorld;
        reinterpret_cast<const AJ_POINT_RECORD*>(pRef->pTeleport)->Get48(&vPos, &wRegionID,
                                                                           &wGenWorld);
        DWORD dwWorld = MAKELONG(1, 1);
        pUser->MoveTo(&dwWorld, wRegionID, vPos.x, vPos.y, vPos.z, 2);
    }
    return 0;
}

// ROCFRONT_WORLD_EVENT_HANDLERS::OnPartyStatusChanged::vf01 (player, kind byte, JID): kind 1,
// or kind 3 for the player's own JID, sends the player home (UIIT_MSG_QUEST_INS_CONDITION,
// BanToDefaultWorld 5) and unlinks the handler. 0.
int OnPartyStatusChanged::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    BYTE byKind = 0;
    DWORD dwJID = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    pArg->Read(&byKind, 1);
    pArg->Read(&dwJID, 4);
    CGObj* pObj = (CGObj*)dwObj;
    if (byKind == 1 || (byKind == 3 && dwJID == pObj->GetJID()))
    {
        pObj->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_INS_CONDITION", 1, 0);
        pObj->BanToDefaultWorld(5);
        Unlink();
    }
    return 0;
}

// ROCFRONT_WORLD_EVENT_HANDLERS::OnDead::vf01 (victim, killer): when the Tahomet Roc dies by a
// killer, the teleport structure INS_QUEST_TELEPORT appears at the Tahomet place (the killer's
// cell) with the gate of STORE_ROC_FRONT_GATE for the users of the instance; the world goes to
// step 1 with the next event 60 s later and the handler unlinks itself. 1; 2 for another
// monster or without a killer; else SpawnRocQuestTeleport's 0 / 9999.
int OnDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!IsRocCodeName(pVictim, "MOB_RM_TAHOMET_ROC") || !pKiller)
        return 2;
    int nResult = SpawnRocQuestTeleport(pVictim, pKiller, RocFrontTahometPlace(pKiller),
                                        "STORE_ROC_FRONT_GATE", "GATE_RC_ROC_FRONT_GATE");
    if (nResult != -1)
        return nResult;
    DWORD* pdwNext = GetRocData(pKiller, "RocWorld_Front_NextEventTime");
    DWORD* pdwElapsed = GetRocData(pKiller, "RocWorld_Front_ElapsedTime");
    DWORD* pdwStep = GetRocData(pKiller, "RocWorld_Front_Step");
    *pdwNext = *pdwElapsed + 60000;
    *pdwStep = 1;
    Unlink();
    return 1;
}

// ROCFRONT_WORLD_EVENT_HANDLERS::OnLeaveWorld::vf01: the party handler is switched off; the
// handler unlinks itself. 2 when the world is past step 2, else 0.
int OnLeaveWorld::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    m_pHandlers->RemoveHandler(m_pPartyHandler, 1);
    CGObj* pObj = (CGObj*)dwObj;
    if (*GetRocData(pObj, "RocWorld_Front_Step") > 2)
    {
        Unlink();
        return 2;
    }
    Unlink();
    return 0;
}

}  // namespace ROCFRONT_WORLD_EVENT_HANDLERS

// ---------------------------------------------------------------------------------------------
// CGameWorld_RocTop

namespace
{

// off_ADE8C4: the delays of the remaining time messages (3 h .. 3 h 29 min).
const DWORD s_adwRocTopMessageDelay[6] =
{
    10800000, 11700000, 12000000, 12300000, 12420000, 12540000
};

// The layer data value of slot 13: only the low DWORD is set.
// BUG(GS-2471): the binary leaves the high DWORD as the stack had it; 0 here.
inline void SetRocTopData(CGameWorldLayer* pLayer, const char* pszName, DWORD dwValue)
{
    __int64 nValue = 0;
    *(DWORD*)&nValue = dwValue;
    pLayer->SetData(pszName, &nValue);
}

// The code name of the object equals pszName (CompareStringA, locale 0x400, NORM_IGNORECASE |
// NORM_IGNOREKANATYPE).
inline BOOL IsCodeName(CGObj* pObj, const char* pszName)
{
    const char* pszCodeName = pObj->GetCodeName();
    int nLen2 = lstrlenA(pszName);
    int nLen1 = lstrlenA(pszCodeName);
    return CompareStringA(0x400, 0x10001, pszCodeName, nLen1, pszName, nLen2) == CSTR_EQUAL;
}

// The user count of the layer to the log (slots 14 / 15).
inline void LogRocTopUserCount(CGameWorld* pWorld, WORD wLayerID)
{
    CGameWorldLayer* pLayer = pWorld->GetLayer(wLayerID);
    LogPrintf(0, "RocWorldInfo Layer : %d UserCount : %d ", wLayerID,
              (int)pLayer->GetUsers()->size());
}

}  // namespace

// CGameWorld_RocTop::ctor
CGameWorld_RocTop::CGameWorld_RocTop()
{
    m_dw3C = 1;
}

// sub_5FD060
CGameWorld_RocTop::~CGameWorld_RocTop()
{
}

// sub_5EE6B0 (shared slot 10)
INT_PTR CGameWorld_RocTop::Slot10(const WORD* pwWorldID, WORD /*wKind*/, DWORD_PTR /*dwArg1*/,
                                  DWORD /*dwArg2*/)
{
    if ((DWORD)*pwWorldID != (DWORD)m_pRef->ID)
    {
        BSAssertFail();
        return 0;
    }
    return (INT_PTR)m_pRef;
}

// CGameWorld_RocTop::vf13
CGameWorldLayer* CGameWorld_RocTop::CreateLayer(DWORD dwInstanceID, WORD wLayerID,
                                                const DWORD* pdw14,
                                                const sGameWorldCreateParam* pParam,
                                                BYTE* pbyResult)
{
    CGameWorldLayer* pLayer =
        CGameWorld::CreateLayer(dwInstanceID, wLayerID, pdw14, pParam, pbyResult);
    if (pLayer)
    {
        DWORD dwNow = GetTickCount();
        SetRocTopData(pLayer, "RocTop_Initialstage", 0);
        SetRocTopData(pLayer, "RocTop_ElapsedTime", 0);
        SetRocTopData(pLayer, "RocTop_LastTime", dwNow);
        SetRocTopData(pLayer, "RocTop_NextEventTime", 0);
        SetRocTopData(pLayer, "RocTop_pRocObject", 0);
        SetRocTopData(pLayer, "RocTop_Step", 0);
        SetRocTopData(pLayer, "RocTop_CrazyMessageStep", 0);
        SetRocTopData(pLayer, "RocTop_EscapeMessageStep", 0);
        SetRocTopData(pLayer, "RocTop_MOB_RM_SPIRITS", 1);
        SetRocTopData(pLayer, "RocTop_MOB_RM_SPIRITS_CLON", 1);
        SetRocTopData(pLayer, "RocTop_MOB_RM_SPIRITS_CLON2", 1);
        SetRocTopData(pLayer, "RocTop_MOB_RM_SPIRITS_CLON3", 1);
        pLayer->GetEventHandlers()->AddHandler(
            2, 19, new ROCTOP_WORLD_EVENT_HANDLERS::OnUpdate_InitialSpawn, NULL);
        pLayer->GetEventHandlers()->AddHandler(
            2, 19, new ROCTOP_WORLD_EVENT_HANDLERS::OnUpdate, NULL);
        SetRocTopData(pLayer, "RocTop_Initialstage", 1);
    }
    m_dwCloseTick = GetTickCount() + 600000;
    return pLayer;
}

// CGameWorld_RocTop::vf14: the handlers are added to the object's own handlers (slot 181).
BYTE CGameWorld_RocTop::OnObjectEnter(WORD wLayerID, CGObj* pObj)
{
    BYTE byResult = CGameWorld::OnObjectEnter(wLayerID, pObj);
    if (!pObj->GetEventHandlers())
    {
        BSAssertFail();
        return byResult;
    }
    if (pObj->IsMonster() == 1)
    {
        if (IsCodeName(pObj, "MOB_RM_ROC"))
        {
            CEVENTHandler* pHandler = new ROCTOP_WORLD_EVENT_HANDLERS::OnTimer_Second;
            pHandler->SetTimer(3600000, 0);
            pObj->GetEventHandlers()->AddHandler(1, 31, pHandler, NULL);
            pHandler = new ROCTOP_WORLD_EVENT_HANDLERS::OnTimer;
            pHandler->SetTimer(300000, 300000);
            pObj->GetEventHandlers()->AddHandler(1, 20, pHandler, NULL);
            pHandler = new ROCTOP_WORLD_EVENT_HANDLERS::OnTimer_Second_WorldClosed;
            pHandler->SetTimer(12600000, 0);
            pObj->GetEventHandlers()->AddHandler(1, 31, pHandler, NULL);
            pHandler = new ROCTOP_WORLD_EVENT_HANDLERS::OnRocDead;
            pObj->GetEventHandlers()->AddHandler(0, 2, pHandler, NULL);
            for (int i = 0; i < 6; ++i)
            {
                pHandler = new ROCTOP_WORLD_EVENT_HANDLERS::OnTimer_Second_SendMessageTimeRemaining;
                pHandler->SetTimer(s_adwRocTopMessageDelay[i], 0);
                pObj->GetEventHandlers()->AddHandler(1, 31, pHandler, NULL);
            }
            __int64* pnRoc = pObj->GetWorldLayerData("RocTop_pRocObject");
            *(DWORD_PTR*)pnRoc = (DWORD_PTR)pObj;
            pObj->SetWorldLayerData("RocTop_pRocObject", pnRoc);
        }
        else if (IsCodeName(pObj, "MOB_RM_TAHOMET_ROC")
                 || !Util_StrCmpNoCase(pObj->GetCodeName(), "MOB_RM_WINGTRIBEKNIGHT"))
        {
            pObj->GetEventHandlers()->AddHandler(
                0, 2, new ROCTOP_WORLD_EVENT_HANDLERS::OnSealStoneSpawnMonsterDead, NULL);
        }
        LogPrintf(0x3000000, "RocWorldLog MonsterAdvent MonsterCodename: [%s]",
                  pObj->GetCodeName());
    }
    if (pObj->IsPC() && pObj->IsPC() == 1)
        LogRocTopUserCount(this, wLayerID);
    return byResult;
}

// CGameWorld_RocTop::vf15
BYTE CGameWorld_RocTop::OnPCLeave(CGObjPC* pPC, WORD wLayerID)
{
    BYTE byResult = CGameWorld::OnPCLeave(pPC, wLayerID);
    if (pPC->IsPC() == 1)
        LogRocTopUserCount(this, wLayerID);
    return byResult;
}

// CGameWorld_RocTop::vf20: the upper half of eax is the binary's leftover, 0 here.
DWORD CGameWorld_RocTop::CheckEnter(CGObjPC* pPC, WORD wLayerID)
{
    if (m_pRef && !m_pRef->WorldCodeName128.compare("INS_ROC_TOP")
        && (pPC->m_COSManager.m_pRide || pPC->m_COSManager.GetCart()))
    {
        return 0x1C30;
    }
    return CGameWorld::CheckEnter(pPC, wLayerID);
}

// CGameWorld_RocTop::vf47
BYTE CGameWorld_RocTop::CheckWorldLayer(const WORD* pwWorldLayer)
{
    if (!GetLayer(pwWorldLayer[1]))
    {
        BSAssertFail();
        return 0;
    }
    if (!g_pRocTopManager)
        BSAssertFail();
    g_pRocTopManager->SetWorldKey(*(const DWORD*)pwWorldLayer);
    return 1;
}

// CGameWorld_RocTop::vf48
int CGameWorld_RocTop::IsCosRidingAllowed()
{
    if (!m_pRef)
        return 1;
    int nResult = m_pRef->WorldCodeName128.compare("INS_ROC_TOP");
    if (nResult)
        return 1;
    return nResult;
}

// CGameWorld_RocTop::vf16 (chunk 110): CGameWorld::Update; while the Roc top world is open
// (the manager's m_dw00 0) and the close time (m_dwCloseTick) has passed, it closes without
// closing the world (CloseWorld with the flag 0; the world of the first key copy, the layer of
// the second) and the shard manager gets UIIT_MSG_QUEST_ROC_DISAPPEAR. The manager is asserted
// before each use.
void CGameWorld_RocTop::Update()
{
    CGameWorld::Update();
    if (!g_pRocTopManager)
        BSAssertFail();
    if (g_pRocTopManager->m_dw00 || m_dwCloseTick > GetTickCount())
        return;
    CManager_D6A9F8* pMgr = g_pRocTopManager;
    if (!pMgr)
    {
        BSAssertFail();
        pMgr = g_pRocTopManager;
    }
    CManager_D6A9F8* pMgr2 = pMgr;
    if (!pMgr)
    {
        BSAssertFail();
        pMgr = g_pRocTopManager;
    }
    CManager_D6A9F8* pMgr1 = pMgr;
    if (!pMgr)
    {
        BSAssertFail();
        pMgr = g_pRocTopManager;
    }
    ROC_WORLD_KEY key1;
    ROC_WORLD_KEY key2;
    WORD wWorldID = pMgr1->GetWorldKey(&key1)->wWorldID;
    WORD wLayer = pMgr2->GetWorldKey(&key2)->wLayer;
    if (pMgr->CloseWorld(wWorldID, wLayer, 0) == 1)
    {
        std::string strNotice("UIIT_MSG_QUEST_ROC_DISAPPEAR");
        if (!g_pRocTopManager)
            BSAssertFail();
        RocTop_SendNotice(strNotice);
    }
}

// ---------------------------------------------------------------------------------------------
// ROCTOP_WORLD_EVENT_HANDLERS (chunks 94 / 95)

namespace
{

// The seal stones of the Roc top (OnUpdate_InitialSpawn): code name, region (a float in the
// binary's table, 26301 / 26045) and position.
struct ROC_SEALSTONE_SPAWN
{
    const char* pszCodeName;
    float       fRegion;
    float       x;
    float       y;
    float       z;
};

const ROC_SEALSTONE_SPAWN s_aRocSealStone[8] =
{
    { "MOB_RM_SEALSTONE",   26301.0f, 1031.79f,   17.9f,        165.58f   },
    { "MOB_RM_SEALSTONE_2", 26045.0f, 467.64999f, 8.04f,        1805.65f  },
    { "MOB_RM_SEALSTONE_3", 26045.0f, 171.00999f, -0.94999999f, 1311.78f  },
    { "MOB_RM_SEALSTONE_4", 26045.0f, 436.01999f, -4.3600001f,  779.71997f },
    { "MOB_RM_SEALSTONE_5", 26045.0f, 999.71002f, -4.0500002f,  550.84003f },
    { "MOB_RM_SEALSTONE_6", 26045.0f, 1586.4301f, -13.06f,      728.75f   },
    { "MOB_RM_SEALSTONE_7", 26045.0f, 1582.73f,   17.09f,       1795.8f   },
    { "MOB_RM_SEALSTONE_8", 26045.0f, 1858.34f,   26.25f,       1241.77f  }
};

// The minutes of the remaining time messages (the bytes 1E 0F 0A 05 03 01 on the stack of
// OnTimer_Second_SendMessageTimeRemaining).
const BYTE s_abyRocTopMinutesLeft[6] = { 30, 15, 10, 5, 3, 1 };

}  // namespace

namespace ROCTOP_WORLD_EVENT_HANDLERS
{

// ROCTOP_WORLD_EVENT_HANDLERS::OnTimer_Second_SendMessageTimeRemaining::vf01: on the Roc, the
// layer gets the remaining minutes of EscapeMessageStep (SendToLayer kind 1) and the step goes
// up (in place, no SetWorldLayerData). 2 without an object, else 4 (once).
// BUG(GS-3073): the step indexes a 6-byte stack array without a bound; a seventh message would
// send a byte of the stack beyond it (0 here).
int OnTimer_Second_SendMessageTimeRemaining::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (IsRocCodeName(pObj, "MOB_RM_ROC"))
    {
        DWORD* pdwStep = GetRocData(pObj, "RocTop_EscapeMessageStep");
        std::string strText("");
        if (!g_pRocTopManager)
            BSAssertFail();
        GOBJ_POSITION pos;
        BYTE byMinutes = *pdwStep < 6 ? s_abyRocTopMinutesLeft[*pdwStep] : 0;
        CManager_D6A9F8::SendToLayer(*(DWORD*)pObj->GetWorldID(&pos), 1, byMinutes, &strText);
        ++*pdwStep;
    }
    return 4;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnTimer_Second_WorldClosed::vf01: on the Roc, every user of the
// open Roc top layer (the manager's world key) goes to the gate point of STORE_RC_TAHOMET_GATE
// (GATE_RC_MOUNTAIN_GATE, world 1). 2 without the object, the world or the layer; 0 without the
// gate or its teleport; else 4 (once).
int OnTimer_Second_WorldClosed::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (!IsRocCodeName(pObj, "MOB_RM_ROC"))
        return 4;
    if (!g_pRocTopManager)
        BSAssertFail();
    CManager_D6A9F8* pMgr = g_pRocTopManager;
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    ROC_WORLD_KEY key;
    CGameWorld* pWorld = pWorldMgr->FindWorld(pMgr->GetWorldKey(&key)->wWorldID);
    if (!pWorld)
        return 2;
    if (!g_pRocTopManager)
        BSAssertFail();
    CGameWorldLayer* pLayer = pWorld->GetLayer(g_pRocTopManager->GetWorldKey(&key)->wLayer);
    if (!pLayer)
        return 2;
    const RefTeleportRow* pTeleport =
        FindRocGateTeleport("STORE_RC_TAHOMET_GATE", "GATE_RC_MOUNTAIN_GATE");
    if (!pTeleport)
        return 0;
    Vector3 vPos;
    WORD wRegionID = 0;
    WORD wGenWorld;
    reinterpret_cast<const AJ_POINT_RECORD*>(pTeleport)->Get48(&vPos, &wRegionID, &wGenWorld);
    MoveRocUsers(pLayer->GetUsers(), wRegionID, vPos);
    return 4;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnSoulDead::vf01 (victim, killer): logged; the layer data
// "RocTop_<spirit code name>" of the killer gets the elapsed time (in place). 2.
// BUG(GS-3074): for a victim that is none of the four spirits the index runs one past the name
// array and reads the zeroed format buffer behind it as a string: the value goes to "RocTop_".
int OnSoulDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!pVictim || !pKiller)
        return 2;
    const char* pszKiller = pKiller->GetCharName();
    LogPrintf(0x3000000, "RocWorldLog SoulDead MonsterCodeName : %s , AttackerID : %s",
              pVictim->GetCodeName(), pszKiller);
    std::string astrSpirit[4] =
    {
        "MOB_RM_SPIRITS", "MOB_RM_SPIRITS_CLON", "MOB_RM_SPIRITS_CLON2", "MOB_RM_SPIRITS_CLON3"
    };
    DWORD i = 0;
    for (;;)
    {
        if (IsRocCodeName(pVictim, astrSpirit[i].c_str()))
            break;
        if (++i >= 4)
            break;
    }
    DWORD* pdwElapsed = GetRocData(pKiller, "RocTop_ElapsedTime");
    char szName[255];
    memset(szName, 0, sizeof(szName));
    const char* pszSpirit = i < 4 ? astrSpirit[i].c_str() : "";
    if (FAILED(StringCchPrintfA(szName, 0xFF, "RocTop_%s", pszSpirit)))
        BSAssertFail();
    else
        *GetRocData(pKiller, szName) = *pdwElapsed;
    return 2;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnTimer_Second::vf01: on the Roc, the Roc object of the layer
// (RocTop_pRocObject) uses MSKILL_RM_ROC_ATTACK10 (a missing skill is asserted and used anyway).
// 2 without the object or a Roc object (asserted), else 4 (once).
int OnTimer_Second::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (IsRocCodeName(pObj, "MOB_RM_ROC"))
    {
        const RefSkill* pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(std::string("MSKILL_RM_ROC_ATTACK10"));
        if (!pSkill)
            BSAssertFail();
        CGObjChar* pRoc = (CGObjChar*)*(DWORD_PTR*)GetRocData(pObj, "RocTop_pRocObject");
        if (!pRoc)
        {
            BSAssertFail();
            return 2;
        }
        pRoc->m_SkillBlock.UseSkill(pSkill, 0, 0);
    }
    return 4;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnRocDead::vf01 (victim, killer): logged; when the Roc dies the
// teleport structure INS_QUEST_TELEPORT appears at the Roc's place with the gate of
// STORE_RC_TAHOMET_GATE for the users of the killer's instance; the killer's layer goes to step 5
// with the next event 30 min later. 4 (once); 2 without both objects or for another monster;
// else SpawnRocQuestTeleport's 0 / 9999.
int OnRocDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!pVictim || !pKiller)
        return 2;
    LogPrintf(0x3000000, "RocWorldLog RocDead AttackerID : %s", pKiller->GetCharName());
    if (!IsRocCodeName(pVictim, "MOB_RM_ROC"))
        return 2;
    int nResult = SpawnRocQuestTeleport(pVictim, pKiller, pVictim->GetPlace(),
                                        "STORE_RC_TAHOMET_GATE", "GATE_RC_MOUNTAIN_GATE");
    if (nResult != -1)
        return nResult;
    DWORD* pdwElapsed = GetRocData(pKiller, "RocTop_ElapsedTime");
    DWORD* pdwNext = GetRocData(pKiller, "RocTop_NextEventTime");
    DWORD* pdwStep = GetRocData(pKiller, "RocTop_Step");
    *pdwNext = *pdwElapsed + 1800000;
    *pdwStep = 5;
    return 4;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnUpdate_InitialSpawn::vf01: the eight seal stones are spawned
// in the world / layer of the object (cell, mesh object and the WORD after the region its own),
// each with OnSealStoneDead (a failed spawn is asserted); then RocTop_Initialstage is 1. 2
// without an object, else 4 (once).
int OnUpdate_InitialSpawn::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    DWORD* pdwStage = GetRocData(pObj, "RocTop_Initialstage");
    for (int i = 0; i < 8; ++i)
    {
        const ROC_SEALSTONE_SPAWN& stone = s_aRocSealStone[i];
        GOBJ_PLACE place = pObj->GetPlace();
        place.wRegionID = (WORD)(int)stone.fRegion;
        place.x = stone.x;
        place.y = stone.y;
        place.z = stone.z;
        std::string strName(stone.pszCodeName);
        if (!g_pRocTopManager)
            BSAssertFail();
        GOBJ_POSITION pos;
        CGObj* pStone = CManager_D6A9F8::SpawnMonster(
            (const ROC_WORLD_KEY*)pObj->GetWorldID(&pos), strName, place);
        if (pStone)
            pStone->GetEventHandlers()->AddHandler(0, 2, new OnSealStoneDead, NULL);
        else
            BSAssertFail();
    }
    *pdwStage = 1;
    pObj->SetWorldLayerData("RocTop_Initialstage", (const __int64*)pdwStage);
    return 4;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnSealStoneDead::vf01 (victim, killer): logged, then the handler
// unlinks itself. 2 without both objects, else 4.
int OnSealStoneDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!pVictim || !pKiller)
        return 2;
    const char* pszKiller = pKiller->GetCharName();
    LogPrintf(0x3000000, "RocWorldLog SealStoneDead SealStoneCodeName: %s AttackerID : %s",
              pVictim->GetCodeName(), pszKiller);
    Unlink();
    return 4;
}

}  // namespace ROCTOP_WORLD_EVENT_HANDLERS

// ---------------------------------------------------------------------------------------------
// Chunk 108

namespace
{

// The respawn points of the four spirits (OnTimer; region, x, y, z as floats on the stack).
const float s_afRocSpiritPoint[4][4] =
{
    { 26045.0f, 1339.62f, -0.52f, 1498.44f },
    { 26045.0f, 715.95f, -27.52f, 1101.13f },
    { 26045.0f, 714.96f, -23.86f, 1497.42f },
    { 26045.0f, 1338.3f, -16.68f, 1101.78f },
};

// The order of sub_600880 (std::list::sort with a predicate): the layer value, unsigned.
struct RocSpiritByValue
{
    bool operator()(const std::pair<int, DWORD>& a, const std::pair<int, DWORD>& b) const
    {
        return a.second < b.second;
    }
};

}  // namespace

namespace ROCTOP_WORLD_EVENT_HANDLERS
{

// ROCTOP_WORLD_EVENT_HANDLERS::OnTimer::vf01 (0x5FD840): on the Roc, the spirits whose layer
// value "RocTop_<code name>" is set (the time they died, OnSoulDead) are sorted by it; 3 minus
// the number of unset ones, the earliest first, are spawned again at their point (the object's
// place with the point's region and position; CManager_D6A9F8::SpawnMonster) with OnSoulDead and
// their value cleared. 0; 2 without an object, for another object, when a spawn fails ("Spirits
// Spawn Filaed !!") or the list runs out ("Spirits List is Worng !!"), both asserted.
int OnTimer::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    std::string astrSpirit[4] =
    {
        "MOB_RM_SPIRITS", "MOB_RM_SPIRITS_CLON", "MOB_RM_SPIRITS_CLON2", "MOB_RM_SPIRITS_CLON3"
    };
    if (!IsRocCodeName(pObj, "MOB_RM_ROC"))
        return 2;
    int nUnset = 0;
    std::list<std::pair<int, DWORD> > listSpirit;
    for (int i = 0; i < 4; ++i)
    {
        char szName[255];
        memset(szName, 0, sizeof(szName));
        StringCchPrintfA(szName, 0xFF, "RocTop_%s", astrSpirit[i].c_str());
        DWORD dwValue = *GetRocData(pObj, szName);
        if (dwValue)
            listSpirit.push_back(std::pair<int, DWORD>(i, dwValue));
        else
            ++nUnset;
    }
    listSpirit.sort(RocSpiritByValue());
    int nSpawn = 3 - nUnset;
    for (int k = 0; k < nSpawn; ++k)
    {
        if (listSpirit.empty())
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Spirits List is Worng !!");
            return 2;
        }
        int nIndex = listSpirit.front().first;
        GOBJ_PLACE place = pObj->GetPlace();
        place.wRegionID = (WORD)(int)s_afRocSpiritPoint[nIndex][0];
        place.x = s_afRocSpiritPoint[nIndex][1];
        place.y = s_afRocSpiritPoint[nIndex][2];
        place.z = s_afRocSpiritPoint[nIndex][3];
        const std::string& strSpirit = astrSpirit[nIndex];
        std::string strName(strSpirit, 0, std::string::npos);              // sub_402090
        if (!g_pRocTopManager)
            BSAssertFail();
        GOBJ_POSITION pos;
        CGObj* pSpirit = CManager_D6A9F8::SpawnMonster(
            (const ROC_WORLD_KEY*)pObj->GetWorldID(&pos), strName, place);
        if (!pSpirit)
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Spirits Spawn Filaed !!");
            return 2;
        }
        pSpirit->GetEventHandlers()->AddHandler(0, 2, new OnSoulDead, NULL);
        char szName[255];
        memset(szName, 0, sizeof(szName));
        StringCchPrintfA(szName, 0xFF, "RocTop_%s", strSpirit.c_str());
        DWORD* pdwValue = GetRocData(pObj, szName);
        *pdwValue = 0;
        pObj->SetWorldLayerData(szName, (const __int64*)pdwValue);
        listSpirit.pop_front();                                            // sub_600560
    }
    return 0;
}

// ROCTOP_WORLD_EVENT_HANDLERS::OnSealStoneSpawnMonsterDead::vf01 (0x5FE610; victim, killer):
// logged; when the victim is dead (HP 0 or less) the manager's seal stone monster counter goes
// down (DecrementCounter18; its NULL result asserted) and, once it is empty, the killer's layer
// gets UIIT_MSG_QUEST_ROC_BREAK_STONE (SendToLayer kind 2), the victim's layer step 1 with the
// next event 10 min after the elapsed time (logged): 4. Otherwise the handler unlinks itself:
// 2. 2 without both objects.
int OnSealStoneSpawnMonsterDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    if (!pVictim)
        return 2;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!pKiller)
        return 2;
    const char* pszKiller = pKiller->GetCharName();
    LogPrintf(0x3000000,
              "RocWorldLog SealStoneSpawnMonster SealStoneSpawnMonsterCodeName: %s AttackerID : %s",
              pVictim->GetCodeName(), pszKiller);
    if (pVictim->GetCurHP() <= 0)
    {
        if (!g_pRocTopManager)
            BSAssertFail();
        CManager_D6A9F8* pMgr = g_pRocTopManager->DecrementCounter18();
        if (!pMgr)
        {
            BSAssertFail();
            pMgr = g_pRocTopManager;
        }
        if (pMgr->IsCounter18Empty() == 1)
        {
            std::string strText("UIIT_MSG_QUEST_ROC_BREAK_STONE");
            GetSingleton_CRocTopManager();                                  // sub_5FCFC0
            GOBJ_POSITION pos;
            CManager_D6A9F8::SendToLayer(*(DWORD*)pKiller->GetWorldID(&pos), 2, 0, &strText);
            DWORD* pdwElapsed = GetRocData(pVictim, "RocTop_ElapsedTime");
            DWORD* pdwNext = GetRocData(pVictim, "RocTop_NextEventTime");
            DWORD* pdwStep = GetRocData(pVictim, "RocTop_Step");
            *pdwNext = *pdwElapsed + 600000;
            *pdwStep = 1;
            DWORD dwElapsed = *pdwElapsed;
            pszKiller = pKiller->GetCharName();
            LogPrintf(0x3000000,
                      "RocWorldLog SealStoneSpawnMonsterAllDead "
                      "LastSealStoneSpawnMonsterCodeName: %s AttackerID : %s ElasedTime : %d",
                      pVictim->GetCodeName(), pszKiller, dwElapsed);
            return 4;
        }
    }
    Unlink();
    return 2;
}

// The remaining minutes of the crazy messages (stack bytes 1E 0F 0A 05 03 01 00 of OnUpdate;
// indexed with the message step minus one).
static const BYTE s_abyRocTopCrazyMinutes[7] = { 30, 15, 10, 5, 3, 1, 0 };

// The next event delays of the crazy message steps 0 .. 7 (ms).
static const DWORD s_adwRocTopCrazyDelay[8] =
{
    1800000, 900000, 300000, 300000, 120000, 120000, 60000, 1800000
};

// ROCTOP_WORLD_EVENT_HANDLERS::OnUpdate::vf01 (0x5FEE10, chunk 110): {object of the layer}: once
// the layer is set up (RocTop_Initialstage) the elapsed time goes up by the ticks since
// RocTop_LastTime. After one hour, while the manager's counter +0x18 is above 0, every user is
// expelled to the mountain gate. Then by RocTop_Step:
// 1: at the event time the layer gets the script "roc_entrance" (kind 3, 42), the next event
//    is 42 s later, step 2, and the gate closes (CloseWorld flag 0) with the notice
//    UIIT_MSG_QUEST_ROC_DISAPPEAR.
// 2: at the event time MOB_RM_ROC appears at region 26045 (1028.9, -7.29, 1769.52) (the
//    object's place otherwise): step 3; a failed spawn is asserted.
// 3: at the event time the crazy message step: 0 waits 30 min; 1 .. 7 send the remaining
//    minutes (kind 0) and wait; from 8 on 0xFF is sent and the step counts up to 12 (step 4)
//    with 30 min waits.
// 5: at the event time the users are expelled (step 6).
// Steps 0, 4 and 6 do nothing; another step is asserted. Always 2.
int OnUpdate::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj || !*GetRocData(pObj, "RocTop_Initialstage"))
        return 2;
    DWORD* pdwElapsed = GetRocData(pObj, "RocTop_ElapsedTime");
    DWORD* pdwLast = GetRocData(pObj, "RocTop_LastTime");
    DWORD* pdwNext = GetRocData(pObj, "RocTop_NextEventTime");
    DWORD* pdwStep = GetRocData(pObj, "RocTop_Step");
    DWORD* pdwCrazy = GetRocData(pObj, "RocTop_CrazyMessageStep");
    GetRocData(pObj, "RocTop_EscapeMessageStep");
    *pdwElapsed += GetTickCount() - *pdwLast;
    *pdwLast = GetTickCount();
    GOBJ_POSITION pos;
    if (*pdwElapsed >= 3600000)
    {
        if (!g_pRocTopManager)
            BSAssertFail();
        if (!g_pRocTopManager->IsCounter18Empty())
        {
            GetSingleton_CRocTopManager();
            CManager_D6A9F8::ExpelUsersToMountainGate(
                (const ROC_WORLD_KEY*)pObj->GetWorldID(&pos));
        }
    }
    switch (*pdwStep)
    {
    case 0:
    case 4:
    case 6:
        return 2;
    case 1:
    {
        if (*pdwNext > *pdwElapsed)
            return 2;
        {
            std::string strScript("roc_entrance");
            GetSingleton_CRocTopManager();
            CManager_D6A9F8::SendToLayer(*(DWORD*)pObj->GetWorldID(&pos), 3, 0x2A, &strScript);
        }
        *pdwNext = *pdwElapsed + 42000;
        LogPrintf(0x3000000, "RocWorldLog RodWorldStep : %d", *pdwStep);
        *pdwStep = 2;
        ROC_WORLD_KEY key1;
        ROC_WORLD_KEY key2;
        WORD wWorldID = GetSingleton_CRocTopManager()->GetWorldKey(&key1)->wWorldID;
        WORD wLayer = GetSingleton_CRocTopManager()->GetWorldKey(&key2)->wLayer;
        if (GetSingleton_CRocTopManager()->CloseWorld(wWorldID, wLayer, 0) == 1)
        {
            std::string strNotice("UIIT_MSG_QUEST_ROC_DISAPPEAR");
            GetSingleton_CRocTopManager();
            RocTop_SendNotice(strNotice);
        }
        return 2;
    }
    case 2:
    {
        if (*pdwNext > *pdwElapsed)
            return 2;
        LogPrintf(0x3000000, "RocWorldLog RodWorldStep : %d", 2);
        GOBJ_PLACE place = pObj->GetPlace();
        place.x = 1028.9f;
        place.y = -7.29f;
        place.z = 1769.52f;
        place.wRegionID = 26045;
        GetSingleton_CRocTopManager();
        if (!CManager_D6A9F8::SpawnMonster((const ROC_WORLD_KEY*)pObj->GetWorldID(&pos),
                                           std::string("MOB_RM_ROC"), place))
        {
            BSAssertFail();
            return 2;
        }
        *pdwStep = 3;
        return 2;
    }
    case 3:
    {
        if (*pdwNext > *pdwElapsed)
            return 2;
        DWORD dwCrazy = *pdwCrazy;
        if (dwCrazy == 0)
        {
            *pdwNext = *pdwElapsed + s_adwRocTopCrazyDelay[0];
            *pdwCrazy = 1;
            return 2;
        }
        std::string strText("");
        GetSingleton_CRocTopManager();
        DWORD dwWorldLayer = *(DWORD*)pObj->GetWorldID(&pos);
        if (dwCrazy <= 7)
        {
            CManager_D6A9F8::SendToLayer(dwWorldLayer, 0, s_abyRocTopCrazyMinutes[dwCrazy - 1],
                                         &strText);
            *pdwNext = *pdwElapsed + s_adwRocTopCrazyDelay[dwCrazy];
            *pdwCrazy = dwCrazy + 1;
            return 2;
        }
        CManager_D6A9F8::SendToLayer(dwWorldLayer, 0, 0xFF, &strText);
        if (++*pdwCrazy == 12)
            *pdwStep = 4;
        else
            *pdwNext = *pdwElapsed + 1800000;
        LogPrintf(0x3000000, "RocWorldLog RodWorldStep : %d", *pdwStep);
        return 2;
    }
    case 5:
        if (*pdwElapsed < *pdwNext)
            return 2;
        LogPrintf(0x3000000, "RocWorldLog RodWorldStep : %d", 5);
        GetSingleton_CRocTopManager();
        CManager_D6A9F8::ExpelUsersToMountainGate((const ROC_WORLD_KEY*)pObj->GetWorldID(&pos));
        *pdwStep = 6;
        return 2;
    default:
        BSAssertFail();
        return 2;
    }
}

}  // namespace ROCTOP_WORLD_EVENT_HANDLERS
