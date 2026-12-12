#include "SR_GameServer/GObjFactory.h"

#include <algorithm>
#include <string>
#include <vector>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "BSLib/DB/Database.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObj.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"

extern int g_bGObjCountEnabled; // GameConfig.cpp: the object counts of the dump are kept

namespace
{

}  // namespace

void CGObjFactory::CountRelease(CGObj* pObj)
{
    if (!g_bGObjCountEnabled || !pObj || !pObj->m_pRecord || pObj->IsSkillObject() == 1)
        return;
    int* pnCount = FindCounter(pObj);
    if (pnCount)
        --*pnCount;
}

void CGObjFactory::CountCreate(CGObj* pObj)
{
    if (!g_bGObjCountEnabled || !pObj)
        return;
    int* pnCount = FindCounter(pObj);
    if (pnCount)
        ++*pnCount;
}

// sub_4898D0 (factory in ebx, object in esi) / sub_489960: the counter of the kind of the object
// (item, NPC, player, structure, skill object by TypeID1 5); any other kind asserts. The
// release does not count an object without a record or one whose slot 48 returns 1.
int* CGObjFactory::FindCounter(CGObj* pObj)
{
    if (pObj->IsItem())
        return &m_anCount[GOBJ_COUNT_ITEM];
    if (pObj->IsNPC())
        return &m_anCount[GOBJ_COUNT_NPC];
    if (pObj->IsPC())
        return &m_anCount[GOBJ_COUNT_PC];
    if (pObj->IsStruct())
        return &m_anCount[GOBJ_COUNT_STRUCT];
    WORD wTypeID;
    if ((*pObj->GetTID(&wTypeID) & 0x1C) == 0x14)
        return &m_anCount[GOBJ_COUNT_SKILLOBJ];
    BSAssertFail();
    return NULL;
}

// The selection of sub_489DE0 by TypeID1, TypeID2, TypeID3 and TypeID4.
CGObj* __stdcall CGObjFactory::NewObject(WORD wTypeID)
{
    CGObj* pObj = NULL;
    int nTID2 = (wTypeID >> 5) & 3;
    switch ((wTypeID >> 2) & 7)
    {
    case 1:
        if (nTID2 == 1)
        {
            pObj = GObjPool_NewPC();
            break;
        }
        if (nTID2 != 2)
            break;
        switch ((wTypeID >> 7) & 0xF)
        {
        case 1:
            pObj = GObjPool_New1_2_1();
            break;
        case 2:
            pObj = GObjPool_New1_2_2();
            break;
        case 3:
            switch (wTypeID >> 11)
            {
            case 2: pObj = GObjPool_New1_2_3_2(); break;
            case 3: pObj = GObjPool_New1_2_3_3(); break;
            case 4: pObj = GObjPool_New1_2_3_4(); break;
            case 5: pObj = GObjPool_New1_2_3_5(); break;
            case 6: pObj = GObjPool_New1_2_3_6(); break;
            case 7: pObj = GObjPool_New1_2_3_7(); break;
            case 8: pObj = GObjPool_New1_2_3_8(); break;
            default: pObj = GObjPool_New1_2_3(); break;
            }
            break;
        case 4:
            pObj = GObjPool_New1_2_4();
            break;
        case 5:
            pObj = GObjPool_New1_2_5();
            break;
        default:
            break;
        }
        break;
    case 3:
        switch (nTID2)
        {
        case 1:
            pObj = GObjPool_New3_1();
            break;
        case 2:
            switch ((wTypeID >> 7) & 0xF)
            {
            case 1: pObj = GObjPool_New3_2_1(); break;
            case 2: pObj = GObjPool_New3_2_2(); break;
            case 3: pObj = GObjPool_New3_2_3(); break;
            default: break;
            }
            break;
        case 3:
            pObj = GObjPool_New3_3();
            break;
        default:
            break;
        }
        break;
    case 4:
        if (nTID2 == 1)
            pObj = GObjPool_New4_1();
        else if (nTID2 == 2)
            pObj = GObjPool_New4_2();
        break;
    case 5:
        if (nTID2 == 2)
            pObj = GObjPool_New5_2();
        else if (nTID2 == 3)
            pObj = GObjPool_New5_3();
        break;
    case 2:
        break;
    default:
        // An unknown TypeID1 asserts twice.
        BSAssertFail();
        BSAssertFail();
        return NULL;
    }
    if (!pObj)
        BSAssertFail();
    return pObj;
}

// sub_489730 (record in ecx): the object of the record, initialized (slot 212) with a new game
// ID; with nAddToGame 1 it is added to the game. NULL without a record, for an unknown
// reference object (logged), an unknown TypeID or a failed Initialize (the object goes back
// through slot 213 without its record; the game ID stays taken).
CGItem* CGObjFactory::CreateItem(void* pSource, DWORD dwPosition, INT_PTR nZero, INT_PTR nZero2,
                                 int nOne)
{
    CInstanceObj* pRecord = (CInstanceObj*)pSource;
    if (!pRecord)
    {
        BSAssertFail();
        return NULL;
    }
    if (!pRecord->m_pRefObj)
        pRecord->ResolveRefObj();
    if (!pRecord->m_pRefObj)
    {
        try
        {
            // The ID of the item record's row (the binary reads it from the missing reference
            // object, NULL + 8).
            LogPrintf(0x2000001, "someone about to create unknown object [reference id: %d]",
                      ((CInstanceItem*)pRecord)->RefItemID);
        }
        catch (...)
        {
        }
        return NULL;
    }
    CGObj* pObj = CGObjFactory::NewObject(pRecord->m_pRefObj->TypeID);
    if (!pObj)
        return NULL;
    DWORD dwGameID = m_IDAllocator.Alloc();
    if (!pObj->Initialize(dwPosition, dwGameID, pRecord, (DWORD)nZero, (DWORD)nZero2))
    {
        pObj->m_pRecord = NULL;
        pObj->FreeToPool(&pObj);
        return NULL;
    }
    if (nOne == 1)
        GetSingleton_CGame()->AddObject(pObj, dwGameID);
    if (!pObj->m_pRecord)
        BSAssertFail();
    CountCreate(pObj);
    if (pObj->IsItem() && !pObj->IsExpendables() && !pObj->IsEquip() &&
        !pObj->IsContainerItem())
    {
        BSAssertFail();
    }
    return (CGItem*)pObj;
}

// sub_489FC0 (factory in ebx): counted down, then back through slot 213; the game ID of the
// object, 0 without one.
DWORD CGObjFactory::Release(CGObj* pObj)
{
    if (!pObj)
        return 0;
    DWORD dwGameID = pObj->m_dwGameID;
    CountRelease(pObj);
    pObj->FreeToPool(&pObj);
    return dwGameID;
}

// sub_489A10 (__stdcall; CGameServer::vf15): with g_bGObjCountEnabled set, the object counts against the
// record usage of their instance tables (a mismatch is logged as an error), then the usage of
// every other instance table.
void CGObjFactory::Dump()
{
    if (!g_bGObjCountEnabled)
        return;

    std::string strUnused;
    std::string strName;
    std::vector<int> vecShown;
    char szText[0x400];

    LogPrintf(0, "=============== GObj Related =================");
    for (int i = 0; i < GOBJ_COUNT_KINDS; ++i)
    {
        int nTable;
        switch (i)
        {
        case 0:
            nTable = 4;
            strName.assign("Item", 4);
            break;
        case 1:
            nTable = 7;
            strName.assign("NPC(NPC + MOB + COS)", 0x14);
            break;
        case 2:
            nTable = 1;
            strName.assign("PC", 2);
            break;
        case 3:
            nTable = 27;
            strName.assign("Struct", 6);
            break;
        case 4:
            nTable = 28;
            strName.assign("SkillObj", 8);
            break;
        default:
            BSAssertFail();
            continue;
        }
        std::vector<CDBTable*>& vecTables = GetSingleton_CShardDB()->GetInstanceTables();
        CDBTable* pTable;
        if ((unsigned int)nTable < vecTables.size())
        {
            pTable = vecTables.at(nTable);
        }
        else
        {
            BSAssertFail();
            pTable = NULL;
        }
        DWORD dwUsed;
        DWORD dwTotal;
        pTable->GetRecordUsage(&dwUsed, &dwTotal);
        StringCchPrintfA(szText, 0x400, "%s >> GObj Count:%d, Record Usage: %d / %d",
                         strName.c_str(), m_anCount[i], dwUsed, dwTotal);
        LogPrintf((DWORD)m_anCount[i] != dwUsed ? 0x2000000 : 0, szText);
        vecShown.push_back(nTable);
    }

    LogPrintf(0, "=============== Raw Records =================");
    for (int nTable = 0; nTable < 57; ++nTable)
    {
        if (std::find(vecShown.begin(), vecShown.end(), nTable) != vecShown.end())
            continue;
        std::vector<CDBTable*>& vecTables = GetSingleton_CShardDB()->GetInstanceTables();
        if ((unsigned int)nTable >= vecTables.size())
        {
            BSAssertFail();
            continue;
        }
        CDBTable* pTable = vecTables.at(nTable);
        if (!pTable)
            continue;
        DWORD dwUsed;
        DWORD dwTotal;
        pTable->GetRecordUsage(&dwUsed, &dwTotal);
        StringCchPrintfA(szText, 0x400, "%s >> Record Usage: %d / %d",
                         pTable->m_pInfo->m_strTable.c_str(), dwUsed, dwTotal);
        LogPrintf(0, szText);
    }
    LogPrintf(0, "=============================================");
}
