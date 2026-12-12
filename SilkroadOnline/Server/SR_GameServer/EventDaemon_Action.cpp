#include "SR_GameServer/EventDaemon_Action.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "BSNet/NetEngineLog.h"                 // the CLAMP log
#include "Common/Framework/MassiveMsg.h"        // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "NavMesh_new/RegionManagerBody.h"      // IRegionManager
#include "ServerCommon/InstanceRecords.h"       // CInstanceItem
#include "ServerCommon/PoolObject.h"
#include "ServerCommon/RefDataObj.h"            // RefObjCommon, RefTypeID_Is
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"               // g_pShardDB
#include "SR_GameServer/CmdSrcNet.h"            // CCmdSource
#include "SR_GameServer/EDA_ShowMsg.h"          // EDA_SpawnGObj
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr::SpawnMonster
#include "SR_GameServer/GameExtern.h"           // DBTable_CreateBoundHelper
#include "SR_GameServer/GameServerExtern.h"     // GetSingleton_CGameWorldMgr, g_pGObjFactory
#include "SR_GameServer/GameWorldExtern.h"      // g_pRegionManager
#include "SR_GameServer/Game.h"                 // CGame::RemoveObject
#include "SR_GameServer/GEventDaemon.h"
#include "SR_GameServer/GItem.h"                // CGItem::DropToGround
#include "SR_GameServer/GItemMonsterCapsule.h"  // CReferenceData::FindSkillByCodeName
#include "SR_GameServer/GObjChar.h"             // DBTable_ReleaseRecord
#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/ZoeZoeRnd.h"            // CGCharSkillBlock::UseSkill
#include "BSLib/DB/Database.h"

// CEventDaemon_Action::vf01
BOOL CEventDaemon_Action::Init(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    m_dwParam1 = dwParam1;
    m_dwParam2 = dwParam2;
    return TRUE;
}

// CEventDaemon_Action::vf02
BOOL CEventDaemon_Action::Reset()
{
    m_dwParam1 = 0;
    m_dwParam2 = 0;
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// The action pools (dynamic initializers sub_60FEB0 / sub_610130; the SetName helpers of the pool
// constructors were not dumped, the names are the class names like the other pools).

CChunkAllocatorST<CEDA_MessageShower> CEDA_MessageShower::s_Pool(NULL, 0, 500,
                                                                 "CEDA_MessageShower");
CChunkAllocatorST<CEDA_ObjSpawner> CEDA_ObjSpawner::s_Pool(NULL, 0, 500, "CEDA_ObjSpawner");

// sub_60EC50
CEDA_MessageShower* CEDA_MessageShower::New()
{
    return PoolObject_Alloc<CEDA_MessageShower>();
}

// CEDA_MessageShower::vf04 (chunk 80): unlike PoolObject_Release no reset before the pool.
void CEDA_MessageShower::Release()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "CEDA_MessageShower");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    s_Pool.Free(this);
}

// sub_60ED80
CEDA_ObjSpawner* CEDA_ObjSpawner::New()
{
    return PoolObject_Alloc<CEDA_ObjSpawner>();
}

// ---------------------------------------------------------------------------------------------
// CEDA_ObjSpawner

// CEDA_ObjSpawner::vf04: the pool's Free asserts a NULL object.
void CEDA_ObjSpawner::Release()
{
    PoolObject_Release(this, "CEDA_ObjSpawner");
}

// CEDA_ObjSpawner::vf02
BOOL CEDA_ObjSpawner::Reset()
{
    m_dwParam1 = 0;
    m_dwParam2 = 0;
    m_nLevel = -1;
    return FALSE;
}

// CEDA_ObjSpawner::DecideMonsterToSpawn
const RefObjCommon* CEDA_ObjSpawner::DecideMonsterToSpawn(int nTick)
{
    EDA_SpawnGObj* pSpawn = GetSpawnData();
    if (pSpawn->m_dwMode == 1)
    {
        if (!pSpawn->m_byCount)
            BSAssertFail();
        unsigned int nCount = pSpawn->m_byCount;
        DWORD dwRefObjID;
        if (pSpawn->m_by20)
        {
            if (m_dwSpawnIndex >= nCount)
            {
                FinishPandora();
                return NULL;
            }
            if (pSpawn->m_dw270 == 1)
                dwRefObjID = pSpawn->m_adwRefObj[m_dwSpawnIndex];
            else
                dwRefObjID = pSpawn->m_adwRefObj[(nTick - 1) % (int)nCount];
        }
        else
        {
            dwRefObjID = pSpawn->m_adwRefObj[rand() % (int)nCount];
        }
        if (!dwRefObjID)
            return NULL;
        return GetSingleton_CGameReferenceData()
            ->FindRefObj((int)dwRefObjID);
    }

    int nMin = pSpawn->m_byCount;
    int nMax = pSpawn->m_by25;
    if (nMax < nMin)
        BSAssertFail();
    int nLevel;
    if (pSpawn->m_by20)
    {
        if (m_nLevel == -1)
        {
            m_nLevel = nMin;
        }
        else
        {
            if (m_nLevel < nMax)
                nMax = m_nLevel + 1;
            m_nLevel = nMax;
        }
        nLevel = m_nLevel;
    }
    else
    {
        int nRange = nMax - nMin;
        nLevel = nRange <= 0 ? nMin : nMin + rand() % nRange;
    }
    if (nLevel == -1)
    {
        BSAssertFail();
        return NULL;
    }
    const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->PickMonsterByLevel(nLevel);
    if (!pRef)
    {
        LogPrintf(0x2000000,
                  "CEDA_ObjSpawner::DecideMonsterToSpawn() - can't find monster [Level: %d]",
                  nLevel);
        return NULL;
    }
    return pRef;
}

// sub_60EF40: the float steps of the binary (each partial result is stored as a float).
BOOL CEDA_ObjSpawner::GetRandomPlace(const NavPlace* pFrom, NavPlace* pOut, float fRange)
{
    *pOut = *pFrom;
    float fThird = (float)(fRange / 3.0);
    float fBase;
    int nRoll = rand() % 101;
    if (nRoll < 50)
        fBase = fThird + fThird;
    else if (nRoll < 80)
        fBase = fThird;
    else
        fBase = 0.0f;
    float fRand = (float)((double)rand() / 32767.0);
    fRand = fRand * fThird;
    float fDist = fRand + fBase;
    float fAngle = (float)((double)rand() / 32767.0);
    fAngle = (float)(fAngle * 6.283185482025146 + 0.0);
    pOut->pos.x = (float)(cos((double)fAngle) * fDist + pOut->pos.x);
    pOut->pos.z = (float)(sin((double)fAngle) * fDist + pOut->pos.z);
    if (!g_pRegionManager->ResolveMove(0, 1, const_cast<NavPlace*>(pFrom), pOut, NULL, NULL))
        return TRUE;
    *pOut = *pFrom;
    return FALSE;
}

// sub_60F450: the box is not checked before its pointer is read.
void CEDA_ObjSpawner::RegisterPandora()
{
    CGObjMob* pBox = (CGObjMob*)GetSpawnData()->m_dw278;
    if (!pBox)
    {
        BSAssertFail();
        return;
    }
    CGEventDaemon* pDaemon = GetDaemon();
    if (!pDaemon)
    {
        BSAssertFail();
        return;
    }
    const char* pszName = pDaemon->GetJobName();
    if (pszName)
        pBox->m_strDaemonName.assign(pszName, strlen(pszName));
    pBox->RegisterPandoraDeadHandler();
}

// sub_60F4A0: slot 319 (TakeDamage) with no attacker and the max HP (slot 68).
void CEDA_ObjSpawner::FinishPandora()
{
    EDA_SpawnGObj* pSpawn = GetSpawnData();
    if (!pSpawn)
        BSAssertFail();
    if (pSpawn->m_dw270 != 1)
        return;
    CGObjMob* pBox = (CGObjMob*)pSpawn->m_dw278;
    if (!pBox)
        return;
    pBox->TakeDamage(0, pBox->GetMaxHP(), 0, 1, 0);
    pSpawn->m_dw278 = 0;
}

// sub_60F4F0: the per mille values are integer divisions; the damage goes to slot 194
// (ConsumeHpMp, kind 4) after the HP regeneration flag is cleared.
void CEDA_ObjSpawner::UpdatePandoraHP(int nTickCount, int nTick)
{
    EDA_SpawnGObj* pSpawn = GetSpawnData();
    if (!pSpawn)
        BSAssertFail();
    if (pSpawn->m_dw270 != 1)
        return;
    CGObjMob* pBox = (CGObjMob*)pSpawn->m_dw278;
    if (!pBox)
        return;
    if (!GObj_Cast(pBox)->m_pRecord)
    {
        CGEventDaemon* pDaemon = GetDaemon();
        GOBJ_POSITION pos1;
        GOBJ_POSITION pos2;
        const GOBJ_POSITION* pWorld = pDaemon->GetWorldID(&pos1);
        const GOBJ_POSITION* pLayer = pDaemon->GetWorldID(&pos2);
        LogPrintf(0x2000001, "Invalid Pandora (%d, %d) World(%d, %d)", nTick, nTickCount,
                  pWorld->wGameWorldID, pLayer->wRegionID);
        if (pSpawn->m_dw270 == 1)
            pSpawn->m_dw278 = 0;
        return;
    }
    int nLimit = 1000 - 1000 * nTick / nTickCount;
    int nCurrent = 1000 * pBox->GetCurHP() / pBox->GetMaxHP();
    if (nCurrent <= nLimit)
        return;
    int nDamage = (nCurrent - nLimit) * pBox->GetMaxHP() / 1000;
    if (pBox->m_byRegenHP)
        pBox->m_byRegenHP = 0;
    pBox->ConsumeHpMp((DWORD)nDamage, 0, 4);
}

// sub_60F620
void CEDA_ObjSpawner::CastPandoraSkill()
{
    const RefSkill* pSkill;
    {
        std::string strCodeName("MSKILL_EVENT_PANDORA_ATTACK01", 0x1D);
        pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(strCodeName);
    }
    if (!pSkill)
        return;
    EDA_SpawnGObj* pSpawn = GetSpawnData();
    if (!pSpawn)
    {
        BSAssertFail();
        return;
    }
    CGObjMob* pBox = (CGObjMob*)pSpawn->m_dw278;
    if (pBox)
        pBox->m_SkillBlock.UseSkill(pSkill, 0, 0);
}

// sub_60F070
void CEDA_ObjSpawner::SpawnMonsters(int nTick, int nTickCount)
{
    EDA_SpawnGObj* pSpawn = GetSpawnData();
    if (pSpawn->m_byKind)
        BSAssertFail();
    if (pSpawn->m_dw270 == 1)
    {
        if (!pSpawn->m_dw278)
            return;
        if (nTick == 1)
        {
            RegisterPandora();
            return;
        }
        if (nTick == nTickCount)
            FinishPandora();
        UpdatePandoraHP(nTickCount, nTick);
        if (pSpawn->m_by274 > 0)
            return;
    }

    const RefObjCommon* pRef = DecideMonsterToSpawn(nTick);
    if (!pRef || !RefTypeID_Is(pRef->TypeID, 1, 1, 2, 1))
        return;

    BYTE byCount = pSpawn->m_by19;
    if (byCount < 1)
        byCount = 1;
    else if (byCount >= 100)
        byCount = 100;
    pSpawn->m_by19 = byCount;

    // The places of the spawn description; w0A stays a stack leftover in the binary.
    GOBJ_PLACE genPlace;
    genPlace.dw00 = 0;
    genPlace.dw04 = 0;
    genPlace.wRegionID = pSpawn->m_Pos.wRegion;
    genPlace.w0A = 0;
    genPlace.pos.x = pSpawn->m_Pos.x;
    genPlace.pos.y = pSpawn->m_Pos.y;
    genPlace.pos.z = pSpawn->m_Pos.z;
    if (!g_pRegionManager->ResolveCell(&genPlace, NULL))
    {
        LogPrintf(0x2000000, "invalid monster gen position is designated! [%d, %f, %f, %f]",
                  genPlace.wRegionID, (double)genPlace.pos.x, (double)genPlace.pos.y,
                  (double)genPlace.pos.z);
        return;
    }
    GOBJ_PLACE movePlace;
    movePlace.dw00 = 0;
    movePlace.dw04 = 0;
    movePlace.wRegionID = 0;
    movePlace.w0A = 0;
    movePlace.pos.x = 0.0f;
    movePlace.pos.y = 0.0f;
    movePlace.pos.z = 0.0f;
    if (!pSpawn->m_byPosMode)
    {
        movePlace.dw00 = 0;
        movePlace.wRegionID = pSpawn->m_Pos2.wRegion;
        movePlace.pos.x = pSpawn->m_Pos2.x;
        movePlace.pos.y = pSpawn->m_Pos2.y;
        movePlace.pos.z = pSpawn->m_Pos2.z;
        if (!g_pRegionManager->ResolveCell(&movePlace, NULL))
        {
            LogPrintf(0x2000000,
                      "invalid monster move position is designated! [%d, %f, %f, %f]",
                      movePlace.wRegionID, (double)movePlace.pos.x, (double)movePlace.pos.y,
                      (double)movePlace.pos.z);
            return;
        }
    }

    GOBJ_PLACE spawnPlace;
    memset(&spawnPlace, 0, sizeof(spawnPlace));
    GOBJ_PLACE moveTarget;
    memset(&moveTarget, 0, sizeof(moveTarget));
    for (int i = 0; i < pSpawn->m_by19; ++i)
    {
        // BUG(GS-2333): the height step is overwritten by GetRandomPlace's copy of the place;
        // it has no effect.
        spawnPlace.pos.y = (float)(spawnPlace.pos.y + 15.0);
        float fAngle = (float)((double)rand() / 32767.0);
        fAngle = (float)(fAngle * 6.283185482025146 + 0.0);
        GetRandomPlace(&genPlace, &spawnPlace, 50.0f);
        CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos;
        DWORD dwWorld = *(DWORD*)GetDaemon()->GetWorldID(&pos);
        CGObjMob* pMob = (CGObjMob*)pWorldMgr->SpawnMonster(
            &spawnPlace, dwWorld, 0, (const BYTE*)pRef, 0, 0, fAngle,
            0.0f, pSpawn->m_by26C, 0, 0, 0.0f, 1);
        if (pSpawn->m_dw270 == 1)
        {
            if (!pMob)
                continue;
            CGEventDaemon* pDaemon = GetDaemon();
            if (pDaemon)
            {
                // STL_string_assign_ptr_len_wrap (0x60EC00): only a non-NULL name.
                const char* pszName = pDaemon->GetJobName();
                if (pszName)
                    pMob->m_strDaemonName.assign(pszName, strlen(pszName));
                pMob->RegisterSummonedMobDeadHandler();
                EDA_SpawnGObj* pData = GetSpawnData();
                if (pData)
                    ++pData->m_by274;
            }
            else
            {
                BSAssertFail();
            }
        }
        if (pMob && !pSpawn->m_byPosMode)
        {
            GetRandomPlace(&movePlace, &moveTarget, 50.0f);
            CCmdSource* pCmd = pMob->m_pCmdSource;
            if (pCmd)
                pCmd->OnEvent(22, (DWORD_PTR)&moveTarget, 0);
            else
                BSAssertFail();
        }
    }
    if (pSpawn->m_dw270 == 1)
    {
        ++m_dwSpawnIndex;
        CastPandoraSkill();
    }
}

// sub_60FC60: the record's columns through their setters (RefItemID without an update group).
int CEDA_ObjSpawner::SpawnItem(const ED_POS* pPos, const RefObjCommon* pRef, WORD wCount)
{
    if (!g_pShardDB)
        BSAssertFail();
    CInstanceItem* pRecord = (CInstanceItem*)g_pShardDB->GetTable(4)->CreateRecord();
    pRecord->InitData();
    const CDBTableInfo& info = CInstanceItem::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, pRef->ID, 0);
    DBRecord_SetColumn(pRecord, info, pRecord->OptLevel, 0, 3);
    DBRecord_SetColumn(pRecord, info, pRecord->Variance, 0, 4);
    DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);
    DBRecord_SetColumn(pRecord, info, pRecord->Data, (int)wCount, 2);
    if (!g_pGObjFactory)
        BSAssertFail();
    GOBJ_POSITION pos;
    CGItem* pItem = g_pGObjFactory->CreateItem(pRecord, *(DWORD*)GetDaemon()->GetWorldID(&pos),
                                               0, 0, 1);
    if (!pItem)
    {
        if (!g_pShardDB)
            BSAssertFail();
        g_pShardDB->GetTable(4)->FreeRecord(pRecord);       // sub_972210
        return 0;
    }
    if (!pItem->DropToGround(*(DWORD*)GetDaemon()->GetWorldID(&pos), 0, 0, pPos->wRegion,
                             pPos->x, pPos->y, pPos->z, 6))
    {
        GetSingleton_CGame()->RemoveObject(GObj_Cast(pItem));
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 108

// CEDA_MessageShower::vf03 (0x60EC90): the text (dwTick - 1) % count (signed) of the
// description goes to every player as 0x300C {0x0C0B, text}. Without texts: asserted, nothing.
void CEDA_MessageShower::OnTick(DWORD dwTick, DWORD dwTickCount)
{
    EDA_ShowMsg* pShow = (EDA_ShowMsg*)m_dwParam2;
    int nCount = (int)pShow->m_vecText.size();
    if (nCount <= 0)
    {
        BSAssertFail();
        return;
    }
    int nIndex = ((int)dwTick - 1) % nCount;
    const std::string& strText = pShow->m_vecText.at(nIndex);
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x300C);
    WORD wNotice = 0x0C0B;
    pMsg->WriteBytes(&wNotice, 2);
    *pMsg << strText.c_str();                                            // CMsg::WriteString
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);                                    // releases the packet
}

// CEDA_ObjSpawner::vf03 (0x60EDD0): by the kind of the spawn description; another kind is
// asserted.
void CEDA_ObjSpawner::OnTick(DWORD dwTick, DWORD dwTickCount)
{
    switch (GetSpawnData()->m_byKind)
    {
    case 0:
        SpawnMonsters((int)dwTick, (int)dwTickCount);                      // sub_60F070
        break;
    case 1:
        SpawnItems();                                                       // sub_60F710
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_60F710 (__stdcall action; OnTick kind 1). The count m_by19 is clamped to 1 .. 100 in the
// description first; an equipment item (TypeID item 3-1 with TID2 1) gets m_by280 as its plus
// (clamped to 1 .. 8, stored back) and the flags m_by284, another item the stack m_w282
// (clamped to 1 .. MaxStack, stored back; a MaxStack of 0 logs the CLAMP line 536 and takes 1).
// Nothing for a missing reference, a Bionic object or one that is no item.
void CEDA_ObjSpawner::SpawnItems()
{
    EDA_SpawnGObj* pSpawn = GetSpawnData();
    if (pSpawn->m_byKind != 1)
        BSAssertFail();
    if (!g_pGameReferenceData)
        BSAssertFail();
    const RefObjItem* pRef = reinterpret_cast<const RefObjItem*>(
        ((CReferenceData*)g_pGameReferenceData)->FindRefObj((int)pSpawn->m_dw27C));
    if (!pRef)
        return;
    WORD wTypeID = pRef->TypeID;
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0x0C)
        return;
    BYTE byCount = pSpawn->m_by19;
    if (byCount < 1)
        byCount = 1;
    else if (byCount >= 100)
        byCount = 100;
    pSpawn->m_by19 = byCount;
    wTypeID = pRef->TypeID;
    if (!(wTypeID & 2) && (wTypeID & 0x1C) == 0x0C && (wTypeID & 0x60) == 0x20)
    {
        BYTE byPlus = pSpawn->m_by280;
        if (byPlus < 1)
            byPlus = 1;
        else if (byPlus >= 8)
            byPlus = 8;
        pSpawn->m_by280 = byPlus;
        if (!byCount)
            return;
        for (int i = 0; i < (int)pSpawn->m_by19; ++i)
        {
            SpawnEquipItem(&pSpawn->m_Pos, (const RefObjCommon*)pRef, pSpawn->m_by280,
                           pSpawn->m_by284);
        }
        return;
    }
    WORD wMaxStack = (WORD)pRef->MaxStack;
    if (wMaxStack < 1)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     1.0, (double)(int)wMaxStack,
                     "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\"
                     "EventDaemon_Action.cpp",
                     536);
        pSpawn->m_w282 = 1;
    }
    WORD wStack = pSpawn->m_w282;
    if (wStack < 1)
        wStack = 1;
    else if (wStack >= (WORD)pRef->MaxStack)
        wStack = (WORD)pRef->MaxStack;
    pSpawn->m_w282 = wStack;
    if (!pSpawn->m_by19)
        return;
    for (int i = 0; i < (int)pSpawn->m_by19; ++i)
        SpawnItem(&pSpawn->m_Pos, (const RefObjCommon*)pRef, pSpawn->m_w282);
}

// sub_60F8A0 (plus in cl, reference in edx; action, position, flags pushed; sub_60F710): an
// equipment item of the reference (a new record of instance table 4: the plus, no variance and
// magic parameters, the durability the reference's lower bound truncated) dropped at the
// position in the daemon's world. Flag 1 rolls the variance (CInstanceItem::InitVariance), flag
// 2 adds MATTR_NOT_REPARABLE (level 1, its random value) as the only magic parameter. 1, or 0
// on failure (the record released, or the item removed when it does not drop).
int CEDA_ObjSpawner::SpawnEquipItem(const ED_POS* pPos, const RefObjCommon* pRef, BYTE byPlus,
                                    BYTE byFlags)
{
    if (!g_pShardDB)
        BSAssertFail();
    CInstanceItem* pRecord = (CInstanceItem*)g_pShardDB->GetTable(4)->CreateRecord();
    pRecord->InitData();
    const CDBTableInfo& info = CInstanceItem::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, pRef->ID, 0);
    DBRecord_SetColumn(pRecord, info, pRecord->OptLevel, byPlus, 3);
    DBRecord_SetColumn(pRecord, info, pRecord->Variance, 0, 4);
    DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);
    int nDur = (int)reinterpret_cast<const RefObjItem*>(pRef)->Dur.L;
    DBRecord_SetColumn(pRecord, info, pRecord->Data, nDur, 2);
    if (byFlags & 1)
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        pRecord->InitVariance();                                            // sub_6BEA80
    }
    if (byFlags & 2)
    {
        std::string strName("MATTR_NOT_REPARABLE", 0x13);
        if (!g_pGameReferenceData)
            BSAssertFail();
        RefMagicOptTables& magicOpt = ((CReferenceData*)g_pGameReferenceData)->m_MagicOpt;
        RefMagicOptGroupByName* pGroup = magicOpt.FindMagicOptByCodeName(strName);
        if (!pGroup)
        {
            g_pShardDB->GetTable(4)->FreeRecord(pRecord);
            return 0;
        }
        RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, 1);    // sub_492730
        if (!pLevel)
        {
            g_pShardDB->GetTable(4)->FreeRecord(pRecord);
            return 0;
        }
        DWORD dwValue = pLevel->pDesc->Random();
        __int64 nParam = (__int64)(((unsigned __int64)dwValue << 32) | pLevel->ID);
        DBRecord_SetColumn(pRecord, info, pRecord->MagParam[0], nParam, 5);
        DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 1, 5);
    }
    if (!g_pGObjFactory)
        BSAssertFail();
    GOBJ_POSITION pos;
    CGItem* pItem = g_pGObjFactory->CreateItem(pRecord, *(DWORD*)GetDaemon()->GetWorldID(&pos),
                                               0, 0, 1);
    if (!pItem)
    {
        if (!g_pShardDB)
            BSAssertFail();
        g_pShardDB->GetTable(4)->FreeRecord(pRecord);           // sub_972210
        return 0;
    }
    if (!pItem->DropToGround(*(DWORD*)GetDaemon()->GetWorldID(&pos), 0, 0, pPos->wRegion,
                             pPos->x, pPos->y, pPos->z, 6))
    {
        GetSingleton_CGame()->RemoveObject(GObj_Cast(pItem));
        return 0;
    }
    return 1;
}
