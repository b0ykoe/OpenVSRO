#include "SR_GameServer/RocTopManager.h"

#include <string>
#include <string.h>
#include <time.h>
#include <strsafe.h>
#include <algorithm>
#include <list>
#include <map>
#include <stdlib.h>

#include "SR_GameServer/CompositeItemWork.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/GObjPC.h"
#include "BSLib/BSDebug.h"
#include "BSLib/DB/Database.h"             // CDBTable::FreeRecord
#include "ServerCommon/RefDataObj.h"            // RefObjItem::CoolTimeID
#include "ServerCommon/ShardDB.h"               // g_pShardDB
#include "ServerCommon/ReferenceData.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/GameServerExtern.h"
#include "NavMesh_new/RegionManagerBody.h"      // IRegionManager::ResolveMove (slot 12)
#include "SR_GameServer/ZoeZoeRnd.h"
#include "BSNet/IBSNet.h"
#include "SR_GameServer/TriggeredActor.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/MainProcess.h"         // GetSingleton_CMainProcess (m_ShardInfo)
#include "SR_GameServer/GObjStruct.h"
#include "SR_GameServer/AsyncJobMgr.h"         // AJ_POINT_RECORD::Get48
#include "SR_GameServer/GameExtern.h"          // CReferenceData::FindObjByCodeName
#include "SR_GameServer/PublicInstance.h"      // CPublicInstanceWorldMgr
#include "SR_GameServer/EventArg.h"            // CGameWorldMgr::FindWorld, CGameWorldLayer
#include "SR_GameServer/GameAI.h"              // CGameAI::FindForRef
#include "SR_GameServer/GameWorld.h"           // CGameWorld::GetLayer
#include "SR_GameServer/GObjChar.h"            // DBTable_ReleaseRecord
#include "SR_GameServer/CmdSrcNet.h"            // CCmdSource
#include "SR_GameServer/GameWorldExtern.h"

// RocTopManager.cpp: the Roc top manager (CManager_D6A9F8, TJ_PenaltyKeeper.h) and the opening of
// the Roc top world (chunk 81). The .obj 0x649DA0 .. 0x64B120 (files.tsv, cleanup pass); the file
// name is ours (no __FILE__ anchor).

// 0xD6A9F8
CManager_D6A9F8* g_pRocTopManager = NULL;

// 0xD159D0 (dynamic initializer sub_649DA0, atexit destructor sub_649E30).
CManager_D6A9F8 g_RocTopManager;

// sub_649DA0
CManager_D6A9F8::CManager_D6A9F8()
{
    if (g_pRocTopManager)
        BSAssertFail();
    g_pRocTopManager = this;
    m_WorldKey.wWorldID = 1;
    m_WorldKey.wLayer = 1;
    m_dw00 = 1;
}

// sub_649E90. The reference is the game world row (its first DWORD is passed as the world).
void CManager_D6A9F8::Open(WORD wLayer)
{
    const BYTE* pWorldRef = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_ROC_TOP", 0x0B)));
    if (!pWorldRef)
    {
        LogPrintf(0x2000000, "Can't open RocTop instance!! reference data is not exists!!");
        BSAssertFail();
        return;
    }
    if (OpenWorld(*(const DWORD*)pWorldRef, wLayer))
        RocTop_SendNotice(std::string("UIIT_MSG_QUEST_ROC_APPEAR"));
}

// sub_64A110
BOOL CManager_D6A9F8::OpenWorld(DWORD dwWorldID, WORD wLayer)
{
    BOOL bResult = OpenGate(dwWorldID, wLayer);
    if (!bResult)
        return bResult;
    LogPrintf(0, "RocTop gate is now opened!!");
    LogPrintf(0, "RocWorld opened!");
    m_dw00 = 0;
    m_n18 = 8;
    return TRUE;
}

// sub_64A150. The teleport links are read through GetLink (the range and NULL checks of the
// inlined code); the code name is copied into a second string for the lookup.
BOOL CManager_D6A9F8::OpenGate(DWORD dwWorldID, WORD wLayer)
{
    if ((WORD)dwWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwKey = MAKELONG((WORD)dwWorldID, wLayer);
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    CPublicInstance* pInstance = g_pPublicInstanceWorldMgr->Find(&dwKey);
    if (!pInstance)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    if (pInstance != g_pPublicInstanceWorldMgr->BindWorldLayer(LOWORD(dwKey), HIWORD(dwKey)))
        BSAssertFail();

    std::string strGate("STORE_RC_TAHOMET_GATE", 0x15);
    const RefObjCommon* pRef = reinterpret_cast<const RefObjCommon*>(
        GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(strGate.c_str())));
    if (!pRef || !pRef->pTeleport)
        return FALSE;
    RefTeleportRow* pTeleport = pRef->pTeleport;
    int nCount = pTeleport->GetLinkCount();
    RefTeleLink* pLink = NULL;
    for (int i = 0; i < nCount; ++i)
    {
        RefTeleLink* pEntry = pRef->pTeleport->GetLink(i);
        if (!pEntry || !pEntry->pTargetTeleport)
            continue;
        const char* pszName = pEntry->pTargetTeleport->CodeName128.c_str();
        int nTargetLen = lstrlenA("GATE_RC_ROC_GATE");
        int nNameLen = lstrlenA(pszName);
        if (CompareStringA(0x400, 0x10001, pszName, nNameLen, "GATE_RC_ROC_GATE", nTargetLen) ==
            CSTR_EQUAL)
        {
            pLink = pEntry;
            break;
        }
    }
    if (!pLink || !pLink->pTargetTeleport)
    {
        BSAssertFail();
        return FALSE;
    }
    Vector3 vPos;
    WORD wRegionID = 0;
    WORD wGenWorld;
    reinterpret_cast<const AJ_POINT_RECORD*>(pLink->pTargetTeleport)->Get48(&vPos, &wRegionID,
                                                                            &wGenWorld);
    GOBJ_SPAWN_INFO info;
    GAME_POINT aPoint[5];
    for (int j = 0; j < 5; ++j)
        aPoint[j].InitTarget();
    info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;
    aPoint[0].dw00 = 2;
    if (dwWorldID >= 0xFFFF)
        BSAssertFail();
    aPoint[0].dw08 = MAKELONG((WORD)dwWorldID, wLayer);
    aPoint[0].wRegionID = wRegionID;
    aPoint[0].x = vPos.x;
    aPoint[0].y = vPos.y;
    aPoint[0].z = vPos.z;
    info.vecPoint.push_back(aPoint[0]);
    if (!CGObjStruct::AttachTeleportByCodeNameRef(1, strGate, &info))
        return FALSE;
    if (pInstance->m_pWorld)
        pInstance->m_pWorld->CheckWorldLayer((const WORD*)&dwKey);
    return TRUE;
}

// sub_649FD0 (chunk 110)
void CManager_D6A9F8::Close(WORD wLayer)
{
    const BYTE* pWorldRef = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_ROC_TOP", 0x0B)));
    if (!pWorldRef)
    {
        LogPrintf(0x2000000, "Can't open RocTop instance!! reference data is not exists!!");
        BSAssertFail();
        return;
    }
    if (CloseWorld(*(const DWORD*)pWorldRef, wLayer, 1))
        RocTop_SendNotice(std::string("UIIT_MSG_QUEST_ROC_DISAPPEAR"));
}

// sub_64A700 (chunk 110)
BOOL CManager_D6A9F8::CloseWorld(DWORD dwWorldID, WORD wLayer, int bCloseWorld)
{
    if (!CloseGate(dwWorldID, wLayer, bCloseWorld) || m_dw00 == 1)
        return FALSE;
    LogPrintf(0, "RocTop gate is now closed!!");
    m_dw00 = 1;
    return TRUE;
}

// sub_64A740 (chunk 110). The structure lookup uses the world key { 1, 0 }.
BOOL CManager_D6A9F8::CloseGate(DWORD dwWorldID, WORD wLayer, int bCloseWorld)
{
    if (dwWorldID >= 0xFFFF)
        BSAssertFail();
    DWORD dwKey = MAKELONG((WORD)dwWorldID, wLayer);
    if (!g_pPublicInstanceWorldMgr)
        BSAssertFail();
    if (!g_pPublicInstanceWorldMgr->Find(&dwKey))
        return FALSE;
    if (bCloseWorld == 1)
    {
        if (!g_pGameWorldMgr)
            BSAssertFail();
        g_pGameWorldMgr->Sub5F75F0((const WORD*)&dwKey);
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        g_pPublicInstanceWorldMgr->UnbindWorldLayer(LOWORD(dwKey), HIWORD(dwKey));
        LogPrintf(0, "RocWorld Closed!");
    }
    return CGObjStruct::DetachTeleportByCodeName(MAKELONG(1, 0),
                                                 std::string("STORE_RC_TAHOMET_GATE", 0x15));
}

// sub_64A600: the twin of sub_605B10 in this object file (the description by pointer).
int CGObjStruct::AttachTeleportByCodeNameRef(DWORD dwWorldID, const std::string& strCodeName,
                                             const GOBJ_SPAWN_INFO* pInfo)
{
    typedef CClassLink<CGObjStruct> StructLink;
    for (StructLink* pLink = StructLink::IterFirst(); pLink; pLink = StructLink::IterNext())
    {
        CGObjStruct* pStruct = (CGObjStruct*)((BYTE*)pLink - FIELD_OFFSET(CGObjStruct, m_Link));
        if (!pStruct->IsStruct())
            continue;
        GOBJ_POSITION pos;
        if (*(const DWORD*)pStruct->GetWorldID(&pos) != dwWorldID)
            continue;
        const char* pszName = strCodeName.c_str();
        const char* pszCodeName = pStruct->GetCodeName();
        int nNameLen = lstrlenA(pszName);
        int nCodeNameLen = lstrlenA(pszCodeName);
        if (CompareStringA(0x400, 0x10001, pszCodeName, nCodeNameLen, pszName, nNameLen) ==
            CSTR_EQUAL)
            return pStruct->AttachCustomTeleportCapability((DWORD_PTR)pInfo);
    }
    return 0;
}

// sub_64A890
BOOL CGObjStruct::DetachTeleportByCodeName(DWORD dwWorldID, const std::string& strCodeName)
{
    typedef CClassLink<CGObjStruct> StructLink;
    for (StructLink* pLink = StructLink::IterFirst(); pLink; pLink = StructLink::IterNext())
    {
        CGObjStruct* pStruct = (CGObjStruct*)((BYTE*)pLink - FIELD_OFFSET(CGObjStruct, m_Link));
        if (!pStruct->IsStruct())
            continue;
        GOBJ_POSITION pos;
        if (*(const DWORD*)pStruct->GetWorldID(&pos) != dwWorldID)
            continue;
        const char* pszName = strCodeName.c_str();
        const char* pszCodeName = pStruct->GetCodeName();
        int nNameLen = lstrlenA(pszName);
        int nCodeNameLen = lstrlenA(pszCodeName);
        if (CompareStringA(0x400, 0x10001, pszCodeName, nCodeNameLen, pszName, nNameLen) ==
            CSTR_EQUAL)
        {
            pStruct->DetachCustomTeleportCapability();
            return TRUE;
        }
    }
    return FALSE;
}

// CGameWorld_RocTop::SetField_0x1 (0x64A980)
DWORD CManager_D6A9F8::SetWorldKey(DWORD dwKey)
{
    *(DWORD*)&m_WorldKey = dwKey;
    return dwKey;
}

// sub_64A990
ROC_WORLD_KEY* CManager_D6A9F8::GetWorldKey(ROC_WORLD_KEY* pOut)
{
    *pOut = m_WorldKey;
    return pOut;
}

// sub_64ABA0
BOOL CManager_D6A9F8::IsCounter18Empty()
{
    return m_n18 <= 0;
}

// sub_64ABB0 (chunk 94)
CManager_D6A9F8* CManager_D6A9F8::DecrementCounter18()
{
    --m_n18;
    return this;
}

// sub_64A9A0
CGObj* CManager_D6A9F8::SpawnMonster(const ROC_WORLD_KEY* pKey, std::string strCodeName,
                                     GOBJ_PLACE place)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pKey->wWorldID);
    if (!pWorld)
        return NULL;
    if (!pWorld->GetLayer(pKey->wLayer))
        return NULL;
    const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(strCodeName.c_str()));
    if (!pRef)
        return NULL;
    BYTE byRarity = pRef->Rarity;
    void* pAI = GetSingleton_CGameAI()->FindForRef(pRef, byRarity);
    if (!pAI)
        return NULL;
    return (CGObj*)GetSingleton_CGameWorldMgr()->SpawnMonster(
        &place, *(const DWORD*)pKey, 0, (const BYTE*)pRef, 0, (INT_PTR)pAI, 0.0f, 0.0f,
        (BYTE)(byRarity & 0x0F), 0, 0, 0.0f, 1);
}

// sub_64ABC0
CGObjChar* CManager_D6A9F8::CreateStruct(const std::string* pCodeName, DWORD dwWorldLayer)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x1B);
    if (!pTable)
        return NULL;
    const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(*pCodeName);
    if (!pRef)
        return NULL;
    int nRefObjID = pRef->ID;
    CInstanceStruct* pRecord = static_cast<CInstanceStruct*>(((CDBTable*)pTable)->CreateRecord());
    pRecord->m_nRefObjID = nRefObjID;       // raw store, no setter
    if (!nRefObjID)
        BSAssertFail();
    CGObjChar* pObj = CGObjFactory::CreateNPC(dwWorldLayer, pRecord, NULL, NULL, 1);
    if (!pObj)
    {
        ((CDBTable*)pTable)->FreeRecord(pRecord);
        return NULL;
    }
    return pObj;
}

// sub_64AD00. The objects are walked with checked iterators (sub_487A50).
void CManager_D6A9F8::SendToLayer(DWORD dwWorldLayer, BYTE byKind, BYTE byValue,
                                  const std::string* pText)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(LOWORD(dwWorldLayer));
    if (!pWorld)
        return;
    CGameWorldLayer* pLayer = pWorld->GetLayer(HIWORD(dwWorldLayer));
    if (!pLayer)
        return;
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj)
            continue;
        CMsg* pMsg = pObj->AllocMsgForPeer(0x300C);
        WORD wKind;
        switch (byKind)
        {
        case 0:
            wKind = 0x0C14;
            pMsg->WriteBytes(&wKind, 2);
            pMsg->WriteBytes(&byValue, 1);
            pObj->SendMsgToPeer(pMsg);
            break;
        case 1:
            wKind = 0x0C15;
            pMsg->WriteBytes(&wKind, 2);
            pMsg->WriteBytes(&byValue, 1);
            pObj->SendMsgToPeer(pMsg);
            break;
        case 2:
            wKind = 0x0C16;
            pMsg->WriteBytes(&wKind, 2);
            *pMsg << *pText;
            pObj->SendMsgToPeer(pMsg);
            break;
        case 3:
            g_pBSNet->ReleaseMsg(pMsg);
            pObj->EnterScriptMode((DWORD_PTR)pText->c_str(), byValue);
            break;
        default:
            g_pBSNet->ReleaseMsg(pMsg);
            BSAssertFail();
            break;
        }
    }
}

// sub_64AC80
LONG RocTop_SendNotice(const std::string& strText)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
        return 0;
    pMsg->SetOpcode(0x7808);
    WORD wInner = 0x300C;
    WORD wKind = 0x0C16;
    pMsg->WriteBytes(&wInner, 2);
    pMsg->WriteBytes(&wKind, 2);
    *pMsg << strText;
    // CMainProcess::SendToShardManager gives the packet back to the pool when a shard manager
    // session exists; only without one is it released here (the original releases it again).
    if (g_dwShardManagerSession)
        return CMainProcess::SendToShardManager(pMsg);
    return g_pBSNet->ReleaseMsg(pMsg);
}

// sub_64AEE0 (chunk 95). The users are walked with checked iterators (sub_487A50).
void CManager_D6A9F8::ExpelUsersToMountainGate(const ROC_WORLD_KEY* pKey)
{
    std::string strGate("STORE_RC_TAHOMET_GATE", 0x15);
    const RefObjCommon* pRef = reinterpret_cast<const RefObjCommon*>(
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strGate));
    if (!pRef || !pRef->pTeleport)
        return;
    const char* pszName = pRef->pTeleport->CodeName128.c_str();
    int nLinkLen = lstrlenA("GATE_RC_MOUNTAIN_GATE");
    int nNameLen = lstrlenA(pszName);
    if (CompareStringA(0x400, 0x10001, pszName, nNameLen, "GATE_RC_MOUNTAIN_GATE", nLinkLen) !=
        CSTR_EQUAL)
        BSAssertFail();
    if (!pRef->pTeleport)
    {
        BSAssertFail();
        return;
    }
    Vector3 vPos;
    WORD wRegionID = 0;
    WORD wGenWorld;
    reinterpret_cast<const AJ_POINT_RECORD*>(pRef->pTeleport)->Get48(&vPos, &wRegionID,
                                                                       &wGenWorld);
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pKey->wWorldID);
    if (!pWorld)
        return;
    CGameWorldLayer* pLayer = pWorld->GetLayer(pKey->wLayer);
    if (!pLayer)
        return;
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pUser = it->second;
        if (!pUser)
            continue;
        GOBJ_POSITION pos;
        if (*(DWORD*)pUser->GetWorldID(&pos) != *(const DWORD*)pKey)
            continue;
        DWORD dwWorld = MAKELONG(1, 1);
        pUser->MoveTo(&dwWorld, wRegionID, vPos.x, vPos.y, vPos.z, 2);
    }
}
