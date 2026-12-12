#include "SR_GameServer/SiegeFortressCommon.h"
#include "NavMesh_new/RegionManagerBody.h"

#include "ServerFramework/ServerBody.h"           // g_pSelfBody
#include "ServerCommon/ByteStream.h"

#include <math.h>
#include <stdlib.h>
#include <map>
#include <string>
#include <string.h>
#include <strsafe.h>
#include "ServerCommon/RefDataObj.h"            // RefObjItem
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr

#include "BSLib/Util/TimeSpan.h"
#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery.h"                   // GS_FormatTimestamp
#include "SR_GameServer/AsyncQuery_Siege.h"             // AQ_Siege
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"          // CGObjPC::GetGuildID
#include "SR_GameServer/Game.h"                // CGame::GetGameServerIDByIndex
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CGuildManager
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameWorldMgr
#include "SR_GameServer/GObj.h"                // GObj_Cast
#include "SR_GameServer/GObjPC.h"              // AllocMsgForPeer / SendMsgToPeer
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/GObjSiegeObject.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/InstanceItem.h"

#include "SR_GameServer/GObjNPCNPC.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/RefDataTeleport.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/ServiceCondition.h"
#include "SR_GameServer/ShopAppFactory.h"     // SCNothing, SCUserLevelLimit, SCGuildLevelLimit
#include "SR_GameServer/GameWorldExtern.h"     // g_pRegionManager
#include "NavMesh_new/RegionManagerBody.h"      // IRegionManager
#include "ServerCommon/PoolObject.h"             // PoolObject_Alloc
#include "ServerCommon/ShardDB.h"                // g_pShardDB
#include "ServerCommon/TableKeeper.h"            // CDBObjectList_DetachAndClear
#include "SR_GameServer/AsyncJobMgr.h"           // AJ_POINT_RECORD
#include "SR_GameServer/SiegeFortressMgr.h"      // CSiegeFortressMgr::Broadcast
#include "SR_GameServer/GameAI.h"                // CGameAI::FindForRef
#include "SR_GameServer/GameTime.h"              // CharData
#include "SR_GameServer/Party.h"                 // CParty::m_listMember (sub_61F3C0)
#include "SR_GameServer/ZoeZoeRnd.h"             // CGCharSkillBlock::UseSkill (sub_61F580)
#include "NavMesh_new/RegionID.h"                // RegionID::GetOffsetXZ (sub_61F3C0)
#include "SR_GameServer/BoxOffice.h"             // CWicket::EnterInstance (sub_6232C0)
#include <stdio.h>                               // sprintf_s
#include "BSLib/Util/DateTimeUtil.h"

namespace
{

// The record of the fortress (+0x04; the callers assert it before each read).
inline CInstanceSiegeFortress* AssertedRecord(CInstanceSiegeFortress* pRecord)
{
    if (!pRecord)
        BSAssertFail();
    return pRecord;
}

// sub_6BED10 / sub_6BEDB0: upper_bound of the key, one node back (checked decrement), then the
// rows of that node. The ends 0 and ~0 that LoadByItemOptLevelTables inserts keep the node
// valid, so the end branch is not reached with a loaded table.
BOOL RefData_FindItemOptLevelRows(CReferenceData::RefItemOptLevelMap& map, BYTE byOptLevel,
                                  DWORD dwRefItemID,
                                  CReferenceData::RefItemOptLevelVector& vecRow)
{
    unsigned __int64 qwKey = ((unsigned __int64)dwRefItemID << 32) | byOptLevel;
    CReferenceData::RefItemOptLevelMap::iterator it = map.upper_bound(qwKey);
    // BUG(GS-1610): a key without rows takes the rows of the nearest lower key, which can be
    // another option level or another item.
    --it;
    if (it == map.end())
    {
        BSAssertFail();
        return FALSE;
    }
    vecRow = it->second;
    return TRUE;
}

}  // namespace

// sub_61CBA0
const char* CSiegeFortress::GetGuildIntroduction()
{
    if (!m_pRecord)
        return NULL;
    return m_pRecord->Introduction.c_str();
}

// sub_61E000
BOOL CSiegeFortress::WriteStructRemainTimes(CMsg* pMsg)
{
    // The components of now are taken once (the _localtime32_s getters of the date-time).
    CDateTime dtCurrent = CDateTime::GetCurrent();
    WORD wYear = (WORD)dtCurrent.GetYear();
    WORD wMonth = (WORD)dtCurrent.GetMonth();
    WORD wDay = (WORD)dtCurrent.GetDay();
    WORD wHour = (WORD)dtCurrent.GetHour();
    WORD wMinute = (WORD)dtCurrent.GetMinute();
    WORD wSecond = (WORD)dtCurrent.GetSecond();

    // The low byte of the map's size (+0x2C).
    BYTE byCount = (BYTE)m_mapStruct.size();
    pMsg->WriteBytes(&byCount, 1);

    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        CGObjSiegeStruct* pStruct = it->second;
        if (!pStruct)
            continue;
        DWORD dwValue = pStruct->GetRefEventStructID();
        pMsg->WriteBytes(&dwValue, 4);

        const TIMESTAMP_STRUCT* pMade = pStruct->GetMakeDate();
        CDateTime dtMade(pMade->year, pMade->month, pMade->day, pMade->hour, pMade->minute,
                         pMade->second);
        CDateTime dtNow((short)wYear, wMonth, wDay, wHour, wMinute, wSecond);
        int nMinutes = (dtNow - dtMade).GetTotalMinutes();
        int nRemain = pStruct->GetRefExcept3() - nMinutes;
        dwValue = nRemain <= 0 ? 0 : (DWORD)nRemain;
        pMsg->WriteBytes(&dwValue, 4);
    }
    return TRUE;
}

// sub_62A270
SiegeFortressRequest* CSiegeFortressCommon::FindRequest(DWORD dwGuildID)
{
    RequestMap::iterator it = m_mapRequest.find(dwGuildID);
    if (it == m_mapRequest.end())
        return NULL;
    return it->second;
}

// sub_61D300
BOOL CSiegeFortress::IsAllianceGuild(DWORD dwGuildID)
{
    DWORD dwAllianceID = GetOwnerAllianceID();
    if (!dwAllianceID)
        return FALSE;
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
        return FALSE;
    return pGuild->GetAllianceIDChecked() == dwAllianceID;
}

// sub_61D350: the player is asserted, the record is asserted before each read (and once more
// on the TempGuildID path).
BOOL CSiegeFortress::CheckGuildMember(CGObjPC* pPC, WORD* pwError)
{
    if (!pPC)
        BSAssertFail();
    DWORD dwGuildID;
    if (AssertedRecord(m_pRecord)->TempGuildID)
        dwGuildID = (DWORD)AssertedRecord(m_pRecord)->TempGuildID;
    else
        dwGuildID = (DWORD)AssertedRecord(m_pRecord)->GuildID;
    if (pPC->GetGuildID() != dwGuildID)
    {
        *pwError = 0x7C07;
        return FALSE;
    }
    if (GObj_Cast(pPC)->GetJobState() != 4)
    {
        *pwError = 0x7C06;
        return FALSE;
    }
    return TRUE;
}

// sub_61D3D0: the MaxAdmission is read as an unsigned WORD, the slot results as unsigned. The
// guild check reads the record's GuildID only (not TempGuildID). eax on the refusals: 0.
int CSiegeFortress::CheckAdmission(CGObjPC* pPC, WORD* pwError)
{
    if (!pPC)
        BSAssertFail();
    if (GObj_Cast(pPC)->GetJobState() != 4)
    {
        *pwError = 0x1C1A;
        return 0;
    }
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        return 1;
    WORD wWorldID = m_w10;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG(wWorldID, 1);
    DWORD dwGuildID = pPC->GetGuildID();
    if (!dwGuildID)
    {
        *pwError = 0x1C1C;
        return 0;
    }
    if ((!AssertedRecord(m_pRecord)->GuildID || GetGuildID() != dwGuildID) &&
        !FindRequest(dwGuildID))
    {
        *pwError = 0x1C1C;
        return 0;
    }
    const RefSiegeFortress* pRef = GetRef();
    BOOL bFull;
    if ((GetOwnerGuild() && dwGuildID == GetOwnerGuild()->GetID()) || IsAllianceGuild(dwGuildID))
    {
        bFull = (DWORD)((WORD)pRef->MaxAdmission >> 1) <= (DWORD)CallWorldSlot40();
    }
    else
    {
        if (!GetSingleton_CGameWorldMgr()->GetSiegeWorldSlot41(dwWorldLayer))
        {
            *pwError = 0x1C1E;
            return 0;
        }
        DWORD dwMax = (WORD)pRef->MaxAdmission;
        if (GetGuildID())
            dwMax >>= 1;
        bFull = dwMax <= (DWORD)CallWorldSlot39();
    }
    if (bFull)
    {
        *pwError = 0x1C1B;
        return 0;
    }
    return 1;
}

// sub_61D540. The stream asserts and throws when it is full (CByteStream::Write).
void CSiegeFortress::WriteGuildInfo(CMsgStream* pStream, DWORD dwGuildID, DWORD* pdwOut)
{
    std::string strGuildName;
    DWORD dwOwnerID;
    if (AssertedRecord(m_pRecord)->TempGuildID)
        dwOwnerID = (DWORD)AssertedRecord(m_pRecord)->TempGuildID;
    else
        dwOwnerID = (DWORD)AssertedRecord(m_pRecord)->GuildID;
    CGuild* pGuild = NULL;
    if (dwOwnerID)
    {
        pGuild = GetSingleton_CGuildManager()->FindGuild(dwOwnerID);
        if (pGuild)                                                     // else an empty name
            pGuild->GetName(strGuildName);                              // sub_5D0E60
    }
    pStream->Write<DWORD>((DWORD)AssertedRecord(m_pRecord)->FortressID);
    pStream->WriteString(strGuildName.c_str());
    pStream->Write<DWORD>(dwOwnerID);
    if (pGuild)
    {
        std::string strMaster;
        if (pGuild->m_pMasterRecord)
            strMaster.assign(pGuild->m_pMasterRecord->CharName, 0, std::string::npos);
        const char* pszIntroduction = m_pRecord ? m_pRecord->Introduction.c_str() : NULL;
        pStream->WriteString(strMaster.c_str());
        pStream->WriteString(pszIntroduction);
        pStream->Write<DWORD>((DWORD)pGuild->m_pRecord->CurCrestRev);
        CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(
            pGuild->GetAllianceIDChecked());
        if (pAlliance)
        {
            DWORD dwCrestRev = (DWORD)pAlliance->GetCurCrestRevChecked();
            pStream->Write<DWORD>(pGuild->GetAllianceIDChecked());
            pStream->Write<DWORD>(dwCrestRev);
        }
        else
        {
            pStream->Write<DWORD>(0);
            pStream->Write<DWORD>(0);
        }
    }
    else
    {
        pStream->WriteString(NULL);
        pStream->WriteString(NULL);
        pStream->Write<DWORD>(0);
        pStream->Write<DWORD>(0);
        pStream->Write<DWORD>(0);
    }

    WORD wWorldID = m_w10;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG(wWorldID, 1);
    if (GetSingleton_CGameWorldMgr()->GetSiegeWorldSlot41(dwWorldLayer))
    {
        pStream->Write<BYTE>(0);
    }
    else
    {
        DWORD dwValue = GetSingleton_CGameWorldMgr()->GetSiegeWorldSlot42(dwWorldLayer);
        pStream->Write<BYTE>(1);
        pStream->Write<DWORD>(dwValue);
    }
    if (GetSingleton_CGameWorldMgr()->Sub5F89E0(dwWorldLayer))
    {
        pStream->Write<BYTE>(0);
    }
    else
    {
        DWORD dwValue = GetSingleton_CGameWorldMgr()->GetSiegeWorldSlot45(dwWorldLayer);
        pStream->Write<BYTE>(1);
        pStream->Write<DWORD>(dwValue);
    }

    if (!dwGuildID)
        return;
    if ((DWORD)AssertedRecord(m_pRecord)->GuildID == dwGuildID ||
        (DWORD)AssertedRecord(m_pRecord)->TempGuildID == dwGuildID)
    {
        *pdwOut = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    }
    else if (FindRequest(dwGuildID))
    {
        *pdwOut = GetFortressID();
    }
}

namespace
{

// The body of sub_61DC20 / sub_61DE10 (the record asserted before each read). The seconds are
// those from now to the FinishDate (sub_975530 with the finish date first), sign-extended.
void SiegeFortress_WriteItemForgeInfo(SiegeFortressItemForge* pForge, CMsg* pMsg)
{
    if (!pForge)
    {
        BYTE byNone = 0;
        pMsg->WriteBytes(&byNone, 1);
        return;
    }
    __int64 nRemain = 0;
    if (!pForge->m_pRecord)
        BSAssertFail();
    if (!pForge->GetRecord()->Finished)
    {
        CDateTime dtCurrent = CDateTime::GetCurrent();
        short nYear = (short)dtCurrent.GetYear();
        WORD wMonth = (WORD)dtCurrent.GetMonth();
        WORD wDay = (WORD)dtCurrent.GetDay();
        WORD wHour = (WORD)dtCurrent.GetHour();
        WORD wMinute = (WORD)dtCurrent.GetMinute();
        WORD wSecond = (WORD)dtCurrent.GetSecond();
        if (!pForge->m_pRecord)
            BSAssertFail();
        const TIMESTAMP_STRUCT& tsFinish = pForge->GetRecord()->FinishDate;
        CDateTime dtNow(nYear, wMonth, wDay, wHour, wMinute, wSecond);
        CDateTime dtFinish(tsFinish.year, tsFinish.month, tsFinish.day, tsFinish.hour,
                           tsFinish.minute, tsFinish.second);
        nRemain = (__int64)(dtFinish - dtNow).GetTotalSeconds();
    }
    if (!pForge->m_pRecord)
        BSAssertFail();
    BYTE byFinished = pForge->GetRecord()->Finished;
    if (!pForge->m_pRecord)
        BSAssertFail();
    DWORD dwAmount = (WORD)pForge->GetRecord()->Amount;
    if (!pForge->m_pRecord)
        BSAssertFail();
    DWORD dwItemRefID = (DWORD)pForge->GetRecord()->ItemRefID;
    BYTE byFound = 1;
    pMsg->WriteBytes(&byFound, 1);
    pMsg->WriteBytes(&dwItemRefID, 4);
    pMsg->WriteBytes(&dwAmount, 2);
    pMsg->WriteBytes(&byFinished, 1);
    pMsg->WriteBytes(&nRemain, 8);
}

}  // namespace

// sub_61DC20
void CSiegeFortress::WriteItemForgeInfo0(CMsg* pMsg)
{
    SiegeFortress_WriteItemForgeInfo(FindItemForge(FALSE), pMsg);
}

// sub_61DE10: the twin of sub_61DC20 for the other kind.
void CSiegeFortress::WriteItemForgeInfo1(CMsg* pMsg)
{
    SiegeFortress_WriteItemForgeInfo(FindItemForge(TRUE), pMsg);
}

// sub_61D980
void CSiegeFortress::WriteHasOpenRequest(CMsg* pMsg)
{
    BYTE byResult = 0;
    if (m_mapRequest.size())
    {
        for (RequestMap::iterator it = m_mapRequest.begin(); it != m_mapRequest.end(); ++it)
        {
            CInstanceSiegeFortressRequest* pRecord = it->second->GetRecord();
            if (!pRecord)
                BSAssertFail();
            if (!pRecord->RequestType)
            {
                byResult = 1;
                break;
            }
        }
    }
    pMsg->WriteBytes(&byResult, 1);
}

// sub_61DA40: the record is asserted before each read (Tax, TaxRatio, FortressID).
void CSiegeFortress::WriteTaxInfo(CMsg* pMsg)
{
    __int64 nTax = AssertedRecord(m_pRecord)->Tax;
    DWORD dwTaxRatio = (WORD)AssertedRecord(m_pRecord)->TaxRatio;
    DWORD dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    pMsg->WriteBytes(&dwFortressID, 4);
    pMsg->WriteBytes(&dwTaxRatio, 2);
    pMsg->WriteBytes(&nTax, 8);
}

// sub_61E5A0
BOOL CSiegeFortress::IsOnThisServer()
{
    return g_pSelfBody->wID == CGame::GetGameServerIDByIndex((BYTE)m_dwServerIndex);
}

// sub_61D0F0
BOOL CSiegeFortress::SendToFortressWorld(CMsg* pMsg)
{
    WORD wWorldID = m_w10;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG(wWorldID, 1);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    return g_pGameWorldMgr->SendToWorldLayer(dwWorldLayer, pMsg);
}

// sub_61E970: the record is asserted before the TaxRatio test and before the FortressID read.
void CSiegeFortress::SetTaxRatio(WORD wTaxRatio)
{
    if (!IsOnThisServer())
        AssertedRecord(m_pRecord)->SetColumn(&InstanceSiegeFortressData::TaxRatio,
                                             (short)wTaxRatio);
    CMsg* pMsg = GameMsg_Alloc(0x385F);
    DWORD dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    BYTE byKind = 7;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    pMsg->WriteBytes(&wTaxRatio, 2);
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);
}

// sub_61FA00. A job that cannot be initialised or posted goes back to its pool (slot 3).
int CSiegeFortress::PostQuery7()
{
    AQ_Siege* pJob = AQ_Siege::Alloc();     // sub_456E80
    if (pJob)
    {
        if (pJob->Init(this, NULL, QUERY_SIEGE_7, (DWORD)AssertedRecord(m_pRecord)->FortressID, 0,
                       0))
        {
            CMainProcess* pMain = GetSingleton_CMainProcess();
            if (pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
                return 1;
        }
        else
        {
            pJob->ReturnToPool();
        }
    }
    BSAssertFail();
    return 0;
}

// sub_62A740
CSiegeFortressCommon* CSiegeFortressCommon::SetDword0C()
{
    m_dw0C = 1;
    return this;
}

// sub_62A750
CGObjSiegeStruct* CSiegeFortressCommon::FindStructType1()
{
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        CGObjSiegeStruct* pStruct = it->second;
        if (pStruct->IsSiegeStructType1())
            return pStruct;
    }
    return NULL;
}

// sub_6BED10
BOOL CReferenceData::FindItemOptLevelRows128(BYTE byOptLevel, DWORD dwRefItemID,
                                             RefItemOptLevelVector& vecRow)
{
    return RefData_FindItemOptLevelRows(m_mapItemOptLevel128, byOptLevel, dwRefItemID, vecRow);
}

// sub_6BEDB0
BOOL CReferenceData::FindItemOptLevelRows134(BYTE byOptLevel, DWORD dwRefItemID,
                                             RefItemOptLevelVector& vecRow)
{
    return RefData_FindItemOptLevelRows(m_mapItemOptLevel134, byOptLevel, dwRefItemID, vecRow);
}

// 0x620F30
RefSiegeFortressBattleRank* CReferenceData::GetSiegeFortressBattleRank(BYTE byRank)
{
    if (byRank == 0)
        return NULL;
    return m_vecSiegeFortressBattleRank.at(byRank - 1);
}

// sub_620FE0
RefSiegeDungeonData* CReferenceData::FindSiegeDungeon(DWORD dwFortressID)
{
    RefSiegeDungeonMap::iterator it = m_mapSiegeDungeon.find(dwFortressID);
    if (it == m_mapSiegeDungeon.end())
        return NULL;
    return it->second;
}

// sub_6279D0
RefSiegeBlessBuffData* CReferenceData::FindSiegeBlessBuff(DWORD dwBlessID)
{
    RefSiegeBlessBuffMap::iterator it = m_mapSiegeBlessBuff.find(dwBlessID);
    if (it == m_mapSiegeBlessBuff.end())
        return NULL;
    return it->second;
}

// sub_627780
bool CReferenceData::HasSiegeFortressRewards(int nFortressID)
{
    if (!m_mmapSiegeFortressRewards.size())
        return false;
    return m_mmapSiegeFortressRewards.find(nFortressID) != m_mmapSiegeFortressRewards.end();
}

// ---------------------------------------------------------------------------------------------
// Record getters and column setters (chunk 44)

// sub_61C9D0
BYTE SiegeFortressRequest::GetRequestType()
{
    if (!m_pRecord)
        BSAssertFail();
    return GetRecord()->RequestType;
}

// sub_61CA30
BYTE SiegeFortressItemForge::GetFinished()
{
    if (!m_pRecord)
        BSAssertFail();
    return GetRecord()->Finished;
}

// sub_61CA50
TIMESTAMP_STRUCT* SiegeFortressItemForge::GetFinishDate()
{
    if (!m_pRecord)
        BSAssertFail();
    return &GetRecord()->FinishDate;
}

// sub_627B80
DWORD CSiegeFortressCommon::GetFortressID()
{
    return (DWORD)AssertedRecord(m_pRecord)->FortressID;
}

// sub_61C9F0
DWORD CSiegeFortressCommon::GetGuildID()
{
    return (DWORD)AssertedRecord(m_pRecord)->GuildID;
}

// sub_61CA10
WORD CSiegeFortressCommon::GetTaxRatio()
{
    return (WORD)AssertedRecord(m_pRecord)->TaxRatio;
}

// sub_61CB00
BYTE CSiegeFortressCommon::GetNPCHired()
{
    return AssertedRecord(m_pRecord)->NPCHired;
}

// sub_61CB20
void CSiegeFortressCommon::UpdateTaxRatio(short nTaxRatio)
{
    AssertedRecord(m_pRecord)->SetColumn(&InstanceSiegeFortressData::TaxRatio, nTaxRatio);
}

// sub_61CB60
void CSiegeFortressCommon::UpdateGuildID(DWORD dwGuildID)
{
    AssertedRecord(m_pRecord)->SetColumn(&InstanceSiegeFortressData::GuildID, (int)dwGuildID);
}

// sub_6211E0
void CSiegeFortressCommon::UpdateTempGuildID(DWORD dwTempGuildID)
{
    AssertedRecord(m_pRecord)->SetColumn(&InstanceSiegeFortressData::TempGuildID,
                                         (int)dwTempGuildID);
}

// sub_623240
void CSiegeFortressCommon::UpdateNPCHired(BYTE byNPCHired)
{
    AssertedRecord(m_pRecord)->SetColumn(&InstanceSiegeFortressData::NPCHired, byNPCHired);
}

// sub_6277E0
void CInstanceSiegeFortressStruct::SetMakeDateColumn(TIMESTAMP_STRUCT tsMakeDate)
{
    SetColumn(&CInstanceSiegeFortressStruct::MakeDate, tsMakeDate);
}

// sub_627890
void CInstanceSiegeFortressStruct::SetRefObjIDColumn(int nRefObjID)
{
    SetColumn(&CInstanceSiegeFortressStruct::RefObjID, nRefObjID);
}

// sub_6278D0
void CInstanceSiegeFortressStruct::SetOwnerGuildIDColumn(int nOwnerGuildID)
{
    SetColumn(&CInstanceSiegeFortressStruct::OwnerGuildID, nOwnerGuildID);
}

// sub_627930
void CInstanceSiegeFortressObject::SetOwnerLevelColumn(BYTE byOwnerLevel)
{
    SetColumn(&CInstanceSiegeFortressObject::OwnerLevel, byOwnerLevel);
}

// sub_627950
void CInstanceSiegeFortressObject::SetRefObjIDColumn(int nRefObjID)
{
    SetColumn(&CInstanceSiegeFortressObject::RefObjID, nRefObjID);
}

// sub_627970
void CInstanceSiegeFortressObject::SetIDColumn(int nID)
{
    SetColumn(&CInstanceSiegeFortressObject::ID, nID);
}

// sub_6279B0
void CInstanceSiegeFortressObject::SetFortressIDColumn(int nFortressID)
{
    SetColumn(&CInstanceSiegeFortressObject::FortressID, nFortressID);
}

// ---------------------------------------------------------------------------------------------
// CSiegeFortress (chunk 44)

// sub_61D280: the record is asserted before each read.
CGuild* CSiegeFortress::GetOwnerGuild()
{
    DWORD dwGuildID;
    if (AssertedRecord(m_pRecord)->TempGuildID)
        dwGuildID = (DWORD)AssertedRecord(m_pRecord)->TempGuildID;
    else
        dwGuildID = (DWORD)AssertedRecord(m_pRecord)->GuildID;
    if (!dwGuildID)
        return NULL;
    return GetSingleton_CGuildManager()->FindGuild(dwGuildID);
}

// sub_61D2E0
DWORD CSiegeFortress::GetOwnerAllianceID()
{
    CGuild* pGuild = GetOwnerGuild();
    if (!pGuild)
        return 0;
    return pGuild->GetAllianceIDChecked();
}

// sub_61E1D0 / sub_61E280
BOOL CSiegeFortress::BuildFinishedCall(const char* pszFormat, std::string* pstrQuery)
{
    if (!m_pRecord)
    {
        BSAssertFail();
        if (!m_pRecord)
            BSAssertFail();
    }
    char szQuery[0xC00];
    if (FAILED(StringCchPrintfA(szQuery, 0xC00, pszFormat, m_pRecord->FortressID)))
    {
        BSAssertFail();
        return 0;
    }
    pstrQuery->assign(szQuery, strlen(szQuery));
    return 1;
}

// sub_61E1D0
BOOL CSiegeFortress::BuildFinished(std::string* pstrQuery)
{
    return BuildFinishedCall("{?=CALL _SiegeFortressFinished(%d)}", pstrQuery);
}

// sub_61E280
BOOL CSiegeFortress::BuildTempFinished(std::string* pstrQuery)
{
    return BuildFinishedCall("{?=CALL _SiegeFortressTempFinished(%d)}", pstrQuery);
}

// The world / layer key of the fortress's game world (layer 1); 0xFFFF is asserted and used.
static DWORD SiegeFortress_WorldLayer(WORD wWorldID)
{
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    return MAKELONG(wWorldID, 1);
}

// sub_61D140
BOOL CSiegeFortress::CallWorldSlot33(DWORD dwArg1, DWORD_PTR dwArg2)
{
    DWORD dwKey = SiegeFortress_WorldLayer(m_w10);
    return GetSingleton_CGameWorldMgr()->Sub5F8700(dwKey, dwArg1, dwArg2);
}

// sub_61D190
BOOL CSiegeFortress::CallWorldSlot34(DWORD dwArg1, DWORD_PTR dwArg2)
{
    DWORD dwKey = SiegeFortress_WorldLayer(m_w10);
    return GetSingleton_CGameWorldMgr()->Sub5F8740(dwKey, dwArg1, dwArg2);
}

// sub_61D1E0
int CSiegeFortress::CallWorldSlot39()
{
    WORD wWorldID = m_w10;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    return GetSingleton_CGameWorldMgr()->Sub5F8810(wWorldID);
}

// sub_61D230
int CSiegeFortress::CallWorldSlot40()
{
    WORD wWorldID = m_w10;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    return GetSingleton_CGameWorldMgr()->Sub5F8850(wWorldID);
}

// sub_61F230
INT_PTR CSiegeFortress::CallWorldSlot10Kind4()
{
    DWORD dwWorldID = m_w10;
    return GetSingleton_CGameWorldMgr()->Sub5F7400(dwWorldID, 4, 0);
}

// sub_61F920
void CSiegeFortress::GiveExpToOwnerGuild(__int64 nMultiplier)
{
    DWORD dwKey = SiegeFortress_WorldLayer(m_w10);
    DWORD dwGuildID = (DWORD)AssertedRecord(m_pRecord)->GuildID;
    GetSingleton_CGameWorldMgr()->GiveExpToGuildMembers(dwKey, dwGuildID, nMultiplier);
}

// sub_61F990
void CSiegeFortress::GiveExpToOwnerAlliance(__int64 nMultiplier)
{
    DWORD dwKey = SiegeFortress_WorldLayer(m_w10);
    CGuild* pGuild = GetOwnerGuild();
    if (!pGuild)
        return;
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
    pMgr->GiveExpToAllianceMembers(dwKey, dwAllianceID, nMultiplier);
}

// sub_6201A0 (flag 0: the tax since the last save above 10000; flag 1: the tax collect).
void CSiegeFortress::Save(BYTE byFlag)
{
    if (byFlag == 0)
    {
        __int64 nDiff = AssertedRecord(m_pRecord)->Tax - m_nTaxIncome;
        if (nDiff >= 0 && nDiff > 10000)
        {
            // BUG(GS-2075): the saved amount moves on even when the statement was not posted.
            if (!PostTaxAccumulate())
                LogPrintf(0x2000001, "Failed Update Accumulated Tax[ACCUMUlATE_TAX]");
            m_nTaxIncome = AssertedRecord(m_pRecord)->Tax;
        }
    }
    else if (byFlag == 1)
    {
        if (!PostTaxAccumulate())
            LogPrintf(0x2000000, "Failed Update Accumulated Tax[COLLECT_TAX]");
        m_nTaxIncome = AssertedRecord(m_pRecord)->Tax;
    }
    else
    {
        BSAssertFail();
    }
}

// The common tail of the posts: AQ_Siege::Init, then the overlap task 1. The posts that log
// (pszInitLog) give the job back without an assert; the others (bAsserting) assert after
// giving it back. PostModifyIntroduction logs a failed Init and asserts a failed post first.
int CSiegeFortress::InitAndPostJob(AQ_Siege* pJob, CGObjPC* pPC, int nKind, DWORD dwFortressID,
                                   __int64 nValue, const char* pszInitLog, BOOL bAsserting)
{
    // A job the pool could not give fails like in the posts that check it (the original's
    // Initialize .. Initialize_5 call Init through NULL).
    if (!pJob)
    {
        BSAssertFail();
        return 0;
    }
    if (!pJob->Init(this, pPC, nKind, dwFortressID, nValue, 0))
    {
        if (pszInitLog)
            LogPrintf(0x2000000, pszInitLog);
        pJob->ReturnToPool();
        if (!pszInitLog)
            BSAssertFail();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        if (bAsserting && pszInitLog)
            BSAssertFail();
        if (bAsserting && !pszInitLog)
            BSAssertFail();
        return 0;
    }
    return 1;
}

// sub_61CA70
void SiegeFortressBattleRecord::SetRank(BYTE byRank)
{
    if (!GetRecord())
        BSAssertFail();
    TIMESTAMP_STRUCT now;
    GM_GetLocalTimestamp(&now);
    CInstanceSiegeFortressBattleRecord* pRecord = GetRecord();
    const CDBTableInfo& info = CInstanceSiegeFortressBattleRecord::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->CurRank, byRank, 3);
    DBRecord_SetColumn(pRecord, info, GetRecord()->RankUpDate, now, 3);     // sub_621160
}

// Initialize (0x621220)
int CSiegeFortress::PostTaxRatio(CGObjPC* pPC, short nTaxRatio)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    return InitAndPostJob(pJob, pPC, QUERY_SIEGE_TAX_RATIO,
                          (DWORD)AssertedRecord(m_pRecord)->FortressID, (__int64)nTaxRatio,
                          "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_TAX_RATIO",
                          FALSE);
}

// Initialize_2 (0x6212B0)
int CSiegeFortress::PostTaxAccumulate()
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    __int64 nTax = AssertedRecord(m_pRecord)->Tax;
    return InitAndPostJob(pJob, NULL, QUERY_SIEGE_TAX_ACCUMULATE,
                          (DWORD)AssertedRecord(m_pRecord)->FortressID, nTax,
                          "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_TAX_ACCUMULATE",
                          FALSE);
}

// Initialize_3 (0x621350)
int CSiegeFortress::PostTaxCollect(CGObjPC* pPC, __int64 nOffsetTax)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!InitAndPostJob(pJob, pPC, QUERY_SIEGE_TAX_COLLECT,
                        (DWORD)AssertedRecord(m_pRecord)->FortressID, nOffsetTax,
                        "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_TAX_COLLECT",
                        FALSE))
        return 0;
    LogPrintf(0x2000001,
              "Before QUERY_SIEGE_TAX_COLLECT, UpdateTaxCollect:: CurrentTax = %I64d, "
              "OffsetTax = %I64d",
              AssertedRecord(m_pRecord)->Tax, nOffsetTax);
    return 1;
}

// Initialize_4 (0x621420)
int CSiegeFortress::PostHiredNPC(CGObjPC* pPC, BYTE byHired)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    return InitAndPostJob(pJob, pPC, QUERY_SIEGE_HIRED_NPC,
                          (DWORD)AssertedRecord(m_pRecord)->FortressID, (__int64)byHired,
                          "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_HIRED_NPC",
                          FALSE);
}

// Initialize_5 (0x6214B0)
int CSiegeFortress::PostTemporalOwner(DWORD dwTempGuildID)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!InitAndPostJob(pJob, NULL, QUERY_SIEGE_TEMPORAL_OWNER,
                        (DWORD)AssertedRecord(m_pRecord)->FortressID, (__int64)dwTempGuildID,
                        "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_TEMPORAL_OWNER",
                        FALSE))
        return 0;
    UpdateTempGuildID(dwTempGuildID);
    return 1;
}

// Initialize_6 (0x621550)
int CSiegeFortress::PostModifyIntroduction(CGObjPC* pPC, const std::string* pText)
{
    if (!pText->compare(m_str))
        return 1;
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob)
    {
        BSAssertFail();
        return 0;
    }
    // BUG(GS-2074): m_str takes the text before the statement is posted; after a failure the
    // same text is answered with 1 and never saved.
    m_str.assign(*pText, 0, std::string::npos);
    return InitAndPostJob(pJob, pPC, QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION,
                          (DWORD)AssertedRecord(m_pRecord)->FortressID, 0,
                          "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION",
                          TRUE);
}

// sub_621640
int CSiegeFortress::PostQuery6(CGObjPC* pPC, DWORD dwValue)
{
    if (!pPC)
    {
        BSAssertFail();
        return 0;
    }
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob)
    {
        BSAssertFail();
        return 0;
    }
    return InitAndPostJob(pJob, pPC, QUERY_SIEGE_6, (DWORD)AssertedRecord(m_pRecord)->FortressID,
                          (__int64)dwValue, NULL, TRUE);
}

// sub_6216D0
int CSiegeFortress::PostQuery8(CGObjPC* pPC)
{
    if (!pPC)
    {
        BSAssertFail();
        return 0;
    }
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob)
    {
        BSAssertFail();
        return 0;
    }
    return InitAndPostJob(pJob, pPC, QUERY_SIEGE_8, (DWORD)AssertedRecord(m_pRecord)->FortressID, 0,
                          NULL, TRUE);
}

// sub_621750
BYTE CSiegeFortress::PostQuery9()
{
    if (!m_pRecord)
    {
        BSAssertFail();
        return 0;
    }
    if (m_pRecord->CreatedDungeonCount)
        m_pRecord->SetColumn(&InstanceSiegeFortressData::CreatedDungeonCount, (BYTE)0);
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob)
    {
        BSAssertFail();
        return 0;
    }
    return (BYTE)InitAndPostJob(pJob, NULL, QUERY_SIEGE_9,
                                (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, NULL, TRUE);
}

// ---------------------------------------------------------------------------------------------
// AQ_Siege (chunk 44)

// sub_61CF10 (the job of QUERY_SIEGE_ITEM_FORGE_COLLECT, its item forge as the subject).
BOOL AQ_Siege::InsertCollectForgedItemToInventory()
{
    SiegeFortressItemForge* pForge = (SiegeFortressItemForge*)m_pSubject;
    CGObjPC* pPC = GetPlayer();
    if (!pPC)
        return 1;
    if (!pForge->m_pRecord)
        BSAssertFail();
    int nItemRefID = pForge->GetRecord()->ItemRefID;
    const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindRefObj(nItemRefID);
    if (!pRef)
    {
        BSAssertFail();
        DWORD dwFortressID = m_dwFortressID;
        if (!pForge->m_pRecord)
            BSAssertFail();
        LogPrintf(0x2000001,
                  "Failed to InsertCollectForgedItemToInventory, RefItemID : %d, FortressID : %d",
                  pForge->GetRecord()->ItemRefID, dwFortressID);
        return 0;
    }
    int nData;
    WORD wTypeID = pRef->TypeID;
    if ((wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0x0C && (wTypeID & 0x60) == 0x60)
    {
        if (!pRef->IsWithinMaxStack(m_wValue))
            return 0;
        nData = m_wValue;
    }
    else
    {
        int nMin;
        pRef->GetDurabilityRange(nMin, nData);
    }
    // 0x61CFFD: the binary tests &pPC->m_Inventory for NULL (never true). Its branch passes
    // the 64-bit ID as two arguments (BUG(GS-4120): RefItemID prints the high half of the ID,
    // FortressID the item ID).
    if (!&pPC->m_Inventory)
    {
        BSAssertFail();
        DWORD dwFortressID = m_dwFortressID;
        if (!pForge->m_pRecord)
            BSAssertFail();
        LogPrintf(0x2000001,
                  "Failed to InsertCollectForgedItemToInventory, ObjDBID : %d, RefItemID : %d, "
                  "FortressID : %d",
                  pPC->GetID64(), pForge->GetRecord()->ItemRefID, dwFortressID);
        return 0;
    }
    BYTE bySlot = m_byOut4;
    if (!pForge->m_pRecord)
        BSAssertFail();
    GOBJ_POSITION pos;
    DWORD dwWorldPos = *(DWORD*)GObj_Cast(pPC)->GetWorldID(&pos);
    if (!pPC->m_Inventory.InsertItemWithCreatedItemInDataBase(dwWorldPos, m_nOut2, m_nOut3,
                                                              pForge->GetRecord()->ItemRefID,
                                                              bySlot, nData))
    {
        LogPrintf(0x2000001,
                  "CSiegeFortress succeeded but AsyncQueryCompleted() error occurred "
                  "[AQ_Siege_Type: %d]",
                  15);
        pPC->Disconnect(4);
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Statements, rewards and helpers of the fortress (chunk 45)

namespace
{

// The statement buffer of the builders (0xC00 characters).
enum { SIEGE_QUERY_SIZE = 0xC00 };

// The start of most sub record builders: a missing record is asserted twice (then read anyway).
template <class TRecord>
inline void SiegeSubRecord_AssertTwice(const TRecord* pRecord)
{
    if (!pRecord)
    {
        BSAssertFail();
        if (!pRecord)
            BSAssertFail();
    }
}

// The end of the builders: the text goes into the query; 0 (asserted) when it did not fit.
BOOL SiegeQuery_Finish(HRESULT hr, const char* pszQuery, std::string* pstrQuery)
{
    if (hr)
    {
        BSAssertFail();
        return 0;
    }
    pstrQuery->assign(pszQuery, strlen(pszQuery));
    return 1;
}

// The DELETE statements of the sub records (FortressID and a second key column): the second key
// is read first, the record asserted once more, then the FortressID is read.
template <class TRecord, class TData>
BOOL SiegeSubRecord_BuildDelete(const TRecord* pRecord, int TData::* pKey,
                                const char* pszFormat, std::string* pstrQuery)
{
    SiegeSubRecord_AssertTwice(pRecord);
    int nKey = pRecord->*pKey;
    if (!pRecord)
        BSAssertFail();
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE, pszFormat, pRecord->FortressID, nKey);
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

}  // namespace

// The guild introduction (the client's text) goes into the SQL text with its quotes doubled (the
// original puts it in as it is).
static std::string EscapeSqlQuotes(const std::string& str)
{
    std::string strOut;
    for (std::string::size_type i = 0; i < str.size(); ++i)
    {
        if (str[i] == '\'')
            strOut += '\'';
        strOut += str[i];
    }
    return strOut;
}

// DB_Update_SiegeFortress_2 (0x61E330). The getters assert the record again; the order of the
// getter and slot 224 calls is the binary's.
BOOL CSiegeFortress::BuildQuery(int nKind, __int64 nValue, CGObjPC* pPC, std::string* pstrQuery)
{
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr;
    DWORD dwFortressID;
    DWORD dwCharID;

    if (!m_pRecord)
        BSAssertFail();
    switch (nKind)
    {
    case QUERY_SIEGE_TAX_RATIO:
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "{?=CALL _UpdateSiegeFortressTaxRatio(%d,%d)}", GetFortressID(),
                              (int)(short)nValue);
        break;
    case QUERY_SIEGE_TAX_ACCUMULATE:
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "UPDATE _SiegeFortress SET Tax = %I64d WHERE FortressID = %d",
                              nValue, GetFortressID());
        break;
    case QUERY_SIEGE_TAX_COLLECT:
        dwCharID = pPC->GetCharID();
        dwFortressID = GetFortressID();
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "{?=CALL _SiegeFortressTaxCollect(%d,%d,%I64d)}", dwFortressID,
                              dwCharID, nValue);
        break;
    case QUERY_SIEGE_HIRED_NPC:
        dwFortressID = GetFortressID();
        dwCharID = pPC->GetCharID();
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "{?=CALL _SiegeFortressHireNPC(%d,%d,%d,%d,%d)}", dwCharID,
                              dwFortressID, (int)(BYTE)nValue, 30000, 3000);
        break;
    case QUERY_SIEGE_TEMPORAL_OWNER:
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "UPDATE _SiegeFortress SET TempGuildID = %d WHERE FortressID = %d",
                              (DWORD)nValue, GetFortressID());
        break;
    case QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION:
    {
        DWORD dwGuildID = GetGuildID();
        dwFortressID = GetFortressID();
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "UPDATE _SiegeFortress SET Introduction = '%s' WHERE FortressID = "
                              "%d AND GuildID = %d",
                              EscapeSqlQuotes(m_str).c_str(), dwFortressID, dwGuildID);
        break;
    }
    case QUERY_SIEGE_6:
        dwCharID = pPC->GetCharID();
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "{?=CALL _SiegeFortressEngageBlessBuff(%d,%d,%d)}", GetFortressID(),
                              (DWORD)nValue, dwCharID);
        break;
    case QUERY_SIEGE_7:
    {
        // Without a record the count is 0xFF (GetFortressID asserts it again).
        BYTE byCount = m_pRecord ? m_pRecord->CreatedDungeonCount : 0xFF;
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "UPDATE _SiegeFortress SET CreatedDungeonCount = %d, "
                              "CreatedDungeonTime = GETDATE() WHERE FortressID = %d",
                              (int)byCount, GetFortressID());
        break;
    }
    case QUERY_SIEGE_8:
        dwCharID = pPC->GetCharID();
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "{?=CALL _SiegeFortressEntryDungeon(%d,%d)}", GetFortressID(),
                              dwCharID);
        break;
    case QUERY_SIEGE_9:
        hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                              "UPDATE _SiegeFortress SET CreatedDungeonCount = 0 WHERE "
                              "FortressID = %d",
                              GetFortressID());
        break;
    default:
        BSAssertFail();
        return 0;
    }
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

// sub_626BD0. The record and the singletons are asserted where the binary reads them.
void CSiegeFortress::GiveRewards(CGuild* pGuild)
{
    if (!pGuild)
    {
        if (!m_pRecord)
            BSAssertFail();
        int nOwnerGuildID = m_pRecord->GuildID;
        if (!m_pRecord)
            BSAssertFail();
        LogPrintf(0x2000001,
                  "Failed to add reward. Guild == NULL. SiegeFortress[%d], OwnerGuildID[%d]",
                  m_pRecord->FortressID, nOwnerGuildID);
        BSAssertFail();
        return;
    }

    int nFortressID = AssertedRecord(m_pRecord)->FortressID;
    CReferenceData* pRefData =
        GetSingleton_CGameReferenceData();
    if (!pRefData->HasSiegeFortressRewards(nFortressID))
        return;
    CGuildManager* pGuildMgr = GetSingleton_CGuildManager();
    CAlliance* pAlliance = pGuildMgr->FindAlliance(pGuild->GetAllianceIDChecked());
    BYTE bAllianceExp = 0;
    DWORD dwResult = 1;     // AddItem_EXT's result (its low WORD is tested)

    nFortressID = AssertedRecord(m_pRecord)->FortressID;
    pRefData = GetSingleton_CGameReferenceData();
    typedef CReferenceData::RefSiegeFortressRewardsMap RewardMap;
    std::pair<RewardMap::iterator, RewardMap::iterator> range =
        pRefData->m_mmapSiegeFortressRewards.equal_range(nFortressID);
    for (RewardMap::iterator it = range.first; it != range.second; ++it)
    {
        const RefSiegeFortressRewardsData* pReward = it->second;
        if (!pReward)
        {
            BSAssertFail();
            return;
        }
        if (pReward->RewardTypeID == 1)
        {
            // An item for the guild master, when the master is online.
            CInstanceGuildMember* pMaster = pGuild->m_pMasterRecord;
            if (!pMaster)
            {
                BSAssertFail();
                LogPrintf(0x2000001, "Failed to add reward. Why not exist GuildMaster?? : %d",
                          pGuild->GetID());
                return;
            }
            CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(pMaster->CharName.c_str());
            if (!pPC)
                continue;
            const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj(pReward->RewardValue);
            if (!pRef)
            {
                LogPrintf(0x2000001,
                          "Not found siege fortress reward. RewardTypeID : %d, RewardValue : %d",
                          pReward->RewardTypeID, pReward->RewardValue);
                BSAssertFail();
                return;
            }
            pPC->AddItem_EXT(0, pRef->CodeName128.c_str(), pReward->RewardCount, &dwResult, 6, 0,
                             0, 0, 0, 1, 0, 0);
            BYTE byFortressLogOp;
            BYTE byCharLogOp;
            if ((WORD)dwResult == 1)
            {
                byFortressLogOp = 0x17;
                byCharLogOp = 0xEB;
            }
            else
            {
                CMsg* pMsg = pPC->AllocMsgForPeer(0x385F);
                if (!pMsg)
                {
                    BSAssertFail();
                    return;
                }
                BYTE abData[2] = { 0x14, 0 };
                pMsg->WriteBytes(&abData[0], 1);
                pMsg->WriteBytes(&abData[1], 1);
                pPC->SendMsgToPeer(pMsg);
                byFortressLogOp = 0x18;
                byCharLogOp = 0xEC;
            }
            CLogBuilder* pLog = GetSingleton_CLogBuilder();
            DWORD dwCharID = pPC->GetCharID();
            pLog->LogSiegeFortress(GetFortressID(), pRef->CodeName128.c_str(), byFortressLogOp,
                                   dwCharID, (DWORD)pRef->ID, 0);
            pLog = GetSingleton_CLogBuilder();
            pLog->LogChar(pRef->CodeName128.c_str(), pPC, byCharLogOp, GetFortressID(),
                          (DWORD)pRef->ID);
        }
        else if (pReward->RewardTypeID == 5)
        {
            // Experience for the alliance of the guild, else for the guild.
            unsigned __int64 nMultiplier = (DWORD)pReward->RewardValue;
            if (pAlliance)
            {
                GiveExpToOwnerAlliance((__int64)nMultiplier);
                bAllianceExp = 1;
            }
            else
            {
                GiveExpToOwnerGuild((__int64)nMultiplier);
            }
            if (!m_pRecord)
                BSAssertFail();
            CLogBuilder* pLog = GetSingleton_CLogBuilder();
            pLog->LogSiegeFortress((DWORD)m_pRecord->FortressID, NULL, 0x0B, 0,
                                   (DWORD)pReward->RewardValue, 0);
        }
        else
        {
            if (!m_pRecord)
                BSAssertFail();
            // The binary's text has no %d for the RewardValue, which it prints as the FortressID.
            LogPrintf(0x2000001,
                      "What are you doing now?? It's unknown RewardTypeID : %d, RewardValue : %d. "
                      "FortressID[%d]",
                      pReward->RewardTypeID, pReward->RewardValue, m_pRecord->FortressID);
            BSAssertFail();
            return;
        }
    }

    // 0x385F {0x13} to the alliance (when it got the experience) or the guild in the world.
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
    {
        BSAssertFail();
        return;
    }
    pMsg->SetOpcode(0x385F);
    BYTE byKind = 0x13;
    pMsg->WriteBytes(&byKind, 1);
    if (pAlliance && bAllianceExp)
        CallWorldSlot33(GetOwnerAllianceID(), (DWORD_PTR)pMsg);
    else
        CallWorldSlot34((DWORD)AssertedRecord(m_pRecord)->GuildID, (DWORD_PTR)pMsg);
}

// sub_627CD0. The fortress of the record is not checked for NULL.
BOOL SiegeFortressRequest::BuildAdd(std::string* pstrQuery, DWORD dwCharID)
{
    CInstanceSiegeFortressRequest* pRecord = GetRecord();
    SiegeSubRecord_AssertTwice(pRecord);
    int nFortressID = pRecord->FortressID;
    CSiegeFortress* pFortress = GetSingleton_CSiegeFortressMgr()->FindFortress((DWORD)nFortressID);
    int nFee = 0;
    if (!pRecord)
        BSAssertFail();
    if (!pRecord->RequestType)
        nFee = pFortress->GetRef()->RequestFee;
    if (!pRecord)
        BSAssertFail();
    BYTE byType = pRecord->RequestType;
    if (!pRecord)
        BSAssertFail();
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                                  "{?=CALL _SiegeFortressRequestSiege(%d,%d,%d,%d)}", dwCharID,
                                  pRecord->FortressID, (int)byType, nFee);
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

// DB_Delete_SiegeFortressRequest (0x627DE0)
BOOL SiegeFortressRequest::BuildRemove(std::string* pstrQuery)
{
    return SiegeSubRecord_BuildDelete(GetRecord(), &InstanceSiegeFortressRequestData::GuildID,
                                      "DELETE _SiegeFortressRequest WHERE FortressID = %d AND "
                                      "GuildID = %d",
                                      pstrQuery);
}

// sub_627FF0 (sub record in edi, count in si; sub_6232C0)
BOOL SiegeFortressItemForge::TakeAmount(WORD wCount)
{
    if (!m_pRecord)
        BSAssertFail();
    CInstanceSiegeFortressItemForge* pRecord = GetRecord();
    WORD wAmount = (WORD)pRecord->Amount;
    if (wAmount < wCount)
        return 0;
    pRecord->SetColumn(&InstanceSiegeFortressItemForgeData::Amount, (short)(wAmount - wCount));
    return 1;
}

// DB_Insert_SiegeFortressItemForge (0x628040)
BOOL SiegeFortressItemForge::BuildAdd(std::string* pstrQuery)
{
    const CInstanceSiegeFortressItemForge* pRecord = GetRecord();
    if (!pRecord)
        BSAssertFail();
    std::string strStart;
    if (!pRecord)
        BSAssertFail();
    GS_FormatTimestamp(&strStart, &pRecord->StartDate);
    if (!pRecord)
        BSAssertFail();
    // The query holds the finish date until the statement replaces it.
    GS_FormatTimestamp(pstrQuery, &pRecord->FinishDate);
    const char* pszFinish = pstrQuery->c_str();
    if (!pRecord)
        BSAssertFail();
    BYTE byFinished = pRecord->Finished;
    if (!pRecord)
        BSAssertFail();
    WORD wAmount = (WORD)pRecord->Amount;
    if (!pRecord)
        BSAssertFail();
    int nItemRefID = pRecord->ItemRefID;
    if (!pRecord)
        BSAssertFail();
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                                  "INSERT INTO _SiegeFortressItemForge VALUES (%d, %d, %d, %d, "
                                  "'%s', '%s')",
                                  pRecord->FortressID, nItemRefID, (int)wAmount, (int)byFinished,
                                  strStart.c_str(), pszFinish);
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

// DB_Delete_SiegeFortressItemForge (0x628230)
BOOL SiegeFortressItemForge::BuildRemove(std::string* pstrQuery)
{
    return SiegeSubRecord_BuildDelete(GetRecord(),
                                      &InstanceSiegeFortressItemForgeData::ItemRefID,
                                      "DELETE _SiegeFortressItemForge WHERE FortressID = %d AND "
                                      "ItemRefID = %d",
                                      pstrQuery);
}

// sub_6282F0
BOOL SiegeFortressItemForge::BuildCollect(std::string* pstrQuery, DWORD dwCharID, WORD wValue)
{
    const CInstanceSiegeFortressItemForge* pRecord = GetRecord();
    SiegeSubRecord_AssertTwice(pRecord);
    int nItemRefID = pRecord->ItemRefID;
    if (!pRecord)
        BSAssertFail();
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                                  "{CALL _SiegeFortressCollectForgedItem (?, ?, ?, ?, %d, %d, %d, "
                                  "%d) }",
                                  dwCharID, pRecord->FortressID, nItemRefID, (int)wValue);
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

// DB_Insert_SiegeFortressBattleRecord (0x628470)
BOOL SiegeFortressBattleRecord::BuildAdd(std::string* pstrQuery)
{
    const CInstanceSiegeFortressBattleRecord* pRecord = GetRecord();
    if (!pRecord)
        BSAssertFail();
    std::string strRankUp;
    if (!pRecord)
        BSAssertFail();
    GS_FormatTimestamp(&strRankUp, &pRecord->RankUpDate);
    if (!pRecord)
        BSAssertFail();
    BYTE byCurRank = pRecord->CurRank;
    if (!pRecord)
        BSAssertFail();
    int nKilledCount = pRecord->KilledCount;
    if (!pRecord)
        BSAssertFail();
    int nKillCount = pRecord->KillCount;
    if (!pRecord)
        BSAssertFail();
    int nCharID = pRecord->CharID;
    if (!pRecord)
        BSAssertFail();
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                                  "INSERT INTO _SiegeFortressBattleRecord VALUES "
                                  "(%d,%d,%d,%d,'%s',%d)",
                                  pRecord->FortressID, nCharID, nKillCount, nKilledCount,
                                  strRankUp.c_str(), (int)byCurRank);
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

// DB_Delete_SiegeFortressBattleRecord (0x628640)
BOOL SiegeFortressBattleRecord::BuildRemove(std::string* pstrQuery)
{
    return SiegeSubRecord_BuildDelete(GetRecord(),
                                      &InstanceSiegeFortressBattleRecordData::CharID,
                                      "DELETE _SiegeFortressBattleRecord WHERE FortressID = %d "
                                      "AND CharID = %d",
                                      pstrQuery);
}

// sub_628700. eax: CDBRecord::BuildUpdate's result.
BOOL SiegeFortressSubRecord::BuildUpdate(std::string* pstrQuery)
{
    if (!m_pRecord)
        BSAssertFail();
    return m_pRecord->BuildUpdate(*pstrQuery, -1);
}

// DB_Insert_SiegeFortressStoneState (0x6287D0)
BOOL SiegeFortressStoneState::BuildAdd(std::string* pstrQuery)
{
    const CInstanceSiegeFortressStoneState* pRecord = GetRecord();
    SiegeSubRecord_AssertTwice(pRecord);
    int nAccumulateDamage = pRecord->AccumulateDamage;
    if (!pRecord)
        BSAssertFail();
    int nGuildID = pRecord->GuildID;
    if (!pRecord)
        BSAssertFail();
    char szQuery[SIEGE_QUERY_SIZE];
    HRESULT hr = StringCchPrintfA(szQuery, SIEGE_QUERY_SIZE,
                                  "INSERT INTO _SiegeFortressStoneState VALUES (%d,%d,%d)",
                                  pRecord->FortressID, nGuildID, nAccumulateDamage);
    return SiegeQuery_Finish(hr, szQuery, pstrQuery);
}

// DB_Delete_SiegeFortressStoneState (0x628890)
BOOL SiegeFortressStoneState::BuildRemove(std::string* pstrQuery)
{
    return SiegeSubRecord_BuildDelete(GetRecord(),
                                      &InstanceSiegeFortressStoneStateData::GuildID,
                                      "DELETE _SiegeFortressStoneState WHERE FortressID = %d AND "
                                      "GuildID = %d",
                                      pstrQuery);
}

// sub_62A550: the sum is clamped at 0.
void CSiegeFortressCommon::AddTaxIncome(__int64 nAmount)
{
    CInstanceSiegeFortress* pRecord = AssertedRecord(m_pRecord);
    __int64 nTax = nAmount + pRecord->Tax;
    if (nTax < 0)
        nTax = 0;
    pRecord->SetColumn(&InstanceSiegeFortressData::Tax, nTax);
}

// sub_62A5B0: the first stone state with the highest damage (unsigned compare) wins.
DWORD CSiegeFortressCommon::GetTopDamageGuildID()
{
    DWORD dwMaxDamage = 0;
    DWORD dwGuildID = 0;
    for (StoneStateList::iterator it = m_listStoneState.begin(); it != m_listStoneState.end();
         ++it)
    {
        const CInstanceSiegeFortressStoneState* pRecord = (*it)->GetRecord();
        if (!pRecord)
            BSAssertFail();
        if ((DWORD)pRecord->AccumulateDamage > dwMaxDamage)
        {
            if (!pRecord)
                BSAssertFail();
            dwMaxDamage = (DWORD)pRecord->AccumulateDamage;
            if (!pRecord)
                BSAssertFail();
            dwGuildID = (DWORD)pRecord->GuildID;
        }
    }
    return dwGuildID;
}

// sub_62A6B0
BYTE CSiegeFortressCommon::CountType2StructsStateBit0Clear()
{
    BYTE byCount = 0;
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        CGObjSiegeStruct* pStruct = it->second;
        if (pStruct->IsSiegeStructType2() && !(pStruct->GetState() & 1))
            ++byCount;
    }
    return byCount;
}

// ---------------------------------------------------------------------------------------------
// Chunk 50

// sub_61DAC0
SiegeFortressItemForge* CSiegeFortressCommon::FindItemForge(BOOL bTypeMatch)
{
    if (m_listItemForge.size() > 2)
        BSAssertFail();
    for (ItemForgeList::iterator it = m_listItemForge.begin(); it != m_listItemForge.end(); ++it)
    {
        SiegeFortressItemForge* pForge = *it;
        if (!pForge->m_pRecord)
            BSAssertFail();
        int nItemRefID = pForge->GetRecord()->ItemRefID;
        const RefObjCommonRow* pRef = GetSingleton_CGameReferenceData()->FindRefObj(nItemRefID);
        // An unknown item is skipped (the original reads its TypeID through NULL).
        if (!pRef)
        {
            BSAssertFail();
            continue;
        }
        WORD wTypeID = pRef->TypeID;
        BOOL bMatch = (wTypeID & 2) == 0
                   && (wTypeID & 0x1C) == 0x0C
                   && (wTypeID & 0x60) == 0x60
                   && (wTypeID & 0x780) == 0x180
                   && (wTypeID & 0xF800) == 0x1000;
        if (bMatch == bTypeMatch)
            return pForge;
    }
    return NULL;
}

// sub_62A2D0
SiegeFortressBattleRecord* CSiegeFortressCommon::FindBattleRecord(DWORD dwCharID)
{
    BattleRecordMap::iterator it = m_mapBattleRecord.find(dwCharID);
    if (it == m_mapBattleRecord.end())
        return NULL;
    return it->second;
}

// sub_627F50
BOOL SiegeFortressItemForge::CheckFinished()
{
    if (!m_pRecord)
        BSAssertFail();
    CInstanceSiegeFortressItemForge* pRecord = GetRecord();
    if (pRecord->Finished)
        return FALSE;
    const TIMESTAMP_STRUCT& ts = pRecord->FinishDate;
    CDateTime dtFinish(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
    CDateTime dtNow = CDateTime::GetCurrent();
    if (!(dtNow >= dtFinish))
        return FALSE;
    if (!m_pRecord)
        BSAssertFail();
    if (GetRecord()->Finished != 1)
        GetRecord()->SetColumn(&InstanceSiegeFortressItemForgeData::Finished, (BYTE)1);
    return TRUE;
}

// sub_61EE00
void CSiegeFortress::ClearGuildMaps()
{
    m_setOwnerGuild.clear();
    m_setWarGuild.clear();
}

// sub_61FA80
BYTE CSiegeFortress::SendKind25ToShardManager()
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
        return 0;
    pMsg->SetOpcode(0x385F);
    BYTE byKind = 25;
    DWORD dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    return (BYTE)CMainProcess::SendToShardManager(pMsg);
}

// sub_61FAF0
BOOL CSiegeFortress::GetStructTeleportPos(DWORD dwGuildID, WORD* pwWorld, WORD* pwRegion,
                                          Vector3* pPos)
{
    CGObjSiegeStruct* pStruct = NULL;
    StructMap::iterator it;
    for (it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        pStruct = it->second;
        if (pStruct->IsSiegeStructType5() && pStruct->GetOwnerGuildID() == dwGuildID)
            break;
    }
    if (it == m_mapStruct.end())
        return FALSE;
    *pwWorld = m_w10;
    *pwRegion = pStruct->m_WorldContext.m_wRegionID;
    *pPos = pStruct->m_WorldContext.m_vPos;
    // The upper WORD of +0A is a stale stack value in the binary; 0 here.
    NavPlace place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = *pwRegion;
    place.w0A = 0;
    place.pos = pStruct->m_WorldContext.m_vPos;
    if (!g_pRegionManager->ResolveCell(&place, NULL))
        return FALSE;
    NavPlace dest = place;
    float fRandom = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fRandom * 6.283185482025146 + 0.0);
    dest.x = (float)(cos(fAngle) * 250.0 + dest.x);
    dest.z = (float)(sin(fAngle) * 250.0 + dest.z);
    g_pRegionManager->ResolveMove(0, 1, &place, &dest, NULL, NULL);
    *pwRegion = dest.wRegionID;
    *pPos = dest.pos;
    return TRUE;
}

// sub_61FCE0
void CSiegeFortress::WriteStructInfo(CMsg* pMsg)
{
    BYTE byCount = (BYTE)m_mapStruct.size();
    BYTE byKind = 15;
    DWORD dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    pMsg->WriteBytes(&byCount, 1);
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        CGObjSiegeStruct* pStruct = it->second;
        if (!pStruct)
            continue;
        DWORD dwState = pStruct->GetState();
        DWORD dwHP = (DWORD)pStruct->GetCurHP();
        DWORD dwRefObjID = pStruct->GetRecordRefObjID();
        DWORD dwStructID = pStruct->GetRefEventStructID();
        pMsg->WriteBytes(&dwStructID, 4);
        pMsg->WriteBytes(&dwRefObjID, 4);
        pMsg->WriteBytes(&dwHP, 4);
        pMsg->WriteBytes(&dwState, 2);
        BYTE byHasName = 0;
        if (pStruct->IsSiegeStructType5())
        {
            CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pStruct->GetOwnerGuildID());
            if (pGuild)
            {
                std::string strName;
                pGuild->GetName(strName);
                byHasName = 1;
                pMsg->WriteBytes(&byHasName, 1);
                *pMsg << strName.c_str();
                continue;
            }
        }
        pMsg->WriteBytes(&byHasName, 1);
    }
}

// Initialize_9 (0x621A70)
int CSiegeFortress::PostItemForgeUpdate(SiegeFortressItemForge* pForge)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pForge, NULL, QUERY_SIEGE_ITEM_FORGE_UPDATE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000,
                  "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_ITEM_FORGE_UPDATE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the request and item forge queries

namespace
{

// The tail of Initialize_7 / 8 / 11 / 12: Init (logged on failure) and the post to the overlap
// task 1; the job goes back to its pool on failure. 1 on success.
int SiegeFortress_PostQuery(AQ_Siege* pJob, void* pSubject, CGObjPC* pPC, int nKind,
                            DWORD dwFortressID, __int64 nValue, WORD wValue,
                            const char* pszInitLog)
{
    if (!pJob->Init(pSubject, pPC, nKind, dwFortressID, nValue, wValue))
    {
        LogPrintf(0x2000000, pszInitLog);
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

}  // namespace

// Initialize_7 (0x621820)
int CSiegeFortress::PostRequestAdd(DWORD dwGuildID, CGObjPC* pPC, BYTE byRequestType)
{
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pTable = g_pShardDB->GetTable(0x28);
    CInstanceSiegeFortressRequest* pRecord =
        static_cast<CInstanceSiegeFortressRequest*>(pTable->CreateRecord());
    if (!pRecord)
    {
        BSAssertFail();
        return 0;
    }
    pRecord->SetColumn(&InstanceSiegeFortressRequestData::FortressID,
                       AssertedRecord(m_pRecord)->FortressID);
    pRecord->SetColumn(&InstanceSiegeFortressRequestData::GuildID, (int)dwGuildID);
    pRecord->SetColumn(&InstanceSiegeFortressRequestData::RequestType, byRequestType);
    SiegeFortressRequest* pRequest = SiegeFortressRequest::New();           // sub_627C00
    if (pRequest && pRequest->SetRecord(pRecord))
    {
        AQ_Siege* pJob = AQ_Siege::Alloc();                                 // sub_456E80
        if (pJob->Init(pRequest, pPC, QUERY_SIEGE_REQUEST_ADD,
                       (DWORD)AssertedRecord(m_pRecord)->FortressID, (__int64)byRequestType, 0))
        {
            CMainProcess* pMain = GetSingleton_CMainProcess();
            if (pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
                return 1;
        }
        else
        {
            LogPrintf(0x2000000,
                      "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_REQUEST_ADD");
            pJob->ReturnToPool();
        }
    }
    else
    {
        BSAssertFail();
    }
    CDBTable* pOwner = pRecord->GetOwner();
    if (pOwner)
        pOwner->FreeRecord(pRecord);
    else
        BSAssertFail();
    return 0;
}

// Initialize_8 (0x6219D0)
int CSiegeFortress::PostRequestRemove(DWORD dwGuildID, CGObjPC* pPC)
{
    SiegeFortressRequest* pRequest = FindRequest(dwGuildID);
    if (!pRequest)
        return 0;
    AQ_Siege* pJob = AQ_Siege::Alloc();
    return SiegeFortress_PostQuery(
        pJob, pRequest, pPC, QUERY_SIEGE_REQUEST_REMOVE,
        (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0,
        "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_REQUEST_REMOVE");
}

// Initialize_11 (0x621D40)
int CSiegeFortress::PostItemForgeRemove(CGObjPC* pPC, int nItemRefID)
{
    SiegeFortressItemForge* pForge = NULL;
    for (ItemForgeList::iterator it = m_listItemForge.begin();; ++it)
    {
        if (it == m_listItemForge.end())
            return 0;
        pForge = *it;
        if (!pForge->GetRecord())
            BSAssertFail();
        if (pForge->GetRecord()->ItemRefID == nItemRefID)
            break;
    }
    AQ_Siege* pJob = AQ_Siege::Alloc();
    return SiegeFortress_PostQuery(
        pJob, pForge, pPC, QUERY_SIEGE_ITEM_FORGE_REMOVE,
        (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0,
        "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_ITEM_FORGE_REMOVE");
}

// Initialize_12 (0x621E30)
int CSiegeFortress::PostItemForgeCollect(CGObjPC* pPC, SiegeFortressItemForge* pForge,
                                         WORD wValue)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    return SiegeFortress_PostQuery(
        pJob, pForge, pPC, QUERY_SIEGE_ITEM_FORGE_COLLECT,
        (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, wValue,
        "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_ITEM_FORGE_COLLECT");
}

// sub_61E5C0: the current time is read first and not used.
int CSiegeFortress::CheckItemForges()
{
    CDateTime::GetCurrent();
    SiegeFortressItemForge* pForge = FindItemForge(FALSE);
    if (pForge && pForge->CheckFinished())
        PostItemForgeUpdate(pForge);
    pForge = FindItemForge(TRUE);
    if (!pForge)
        return 0;
    if (!pForge->CheckFinished())
        return 0;
    return PostItemForgeUpdate(pForge);
}

// sub_6204E0
void CSiegeFortress::EndRankBuff(CGObjPC* pPC)
{
    SiegeFortressBattleRecord* pRecord = FindBattleRecord((DWORD)pPC->GetID64());
    if (!pRecord)
        return;
    if (!pRecord->m_pRecord)
        BSAssertFail();
    BYTE byRank = pRecord->GetRecord()->CurRank;
    CReferenceData* pRefData =
        GetSingleton_CGameReferenceData();
    if (!byRank)
        return;
    RefSiegeFortressBattleRank* pRank = pRefData->GetSiegeFortressBattleRank(byRank);
    if (pRank)
        pPC->m_SkillBlock.EndBuff((DWORD)pRank->BindedSkillID);
}

// ---------------------------------------------------------------------------------------------
// Chunk 53

// sub_62A390 (chunk 94)
CGObjSiegeObject* CSiegeFortressCommon::FindObject(DWORD dwObjectID)
{
    ObjectMap::iterator it = m_mapObject.find(dwObjectID);
    if (it == m_mapObject.end())
        return NULL;
    return it->second;
}

// sub_62A3F0
CGObj* CSiegeFortressCommon::FindStruct(DWORD dwSpotID)
{
    StructMap::iterator it = m_mapStruct.find(dwSpotID);
    if (it == m_mapStruct.end())
        return NULL;
    return (CGObj*)it->second;
}

// sub_62A520
const RefSiegeFortress* CSiegeFortressCommon::GetRef()
{
    CInstanceSiegeFortress* pRecord = m_pRecord;
    if (!pRecord)
        return NULL;
    int nFortressID = pRecord->FortressID;
    return GetSingleton_CGameReferenceData()->FindSiegeFortress(nFortressID);
}

// sub_620310
int CSiegeFortressCommon::TestNPCHired(BYTE byMask)
{
    return byMask & AssertedRecord(m_pRecord)->NPCHired;
}

// sub_620330: a request is asserted only when it has no record; a NULL request is skipped.
BOOL CSiegeFortressCommon::IsSiegeGuild(DWORD dwGuildID)
{
    for (RequestMap::iterator it = m_mapRequest.begin(); it != m_mapRequest.end(); ++it)
    {
        SiegeFortressRequest* pRequest = it->second;
        if (!pRequest)
            continue;
        if (!pRequest->GetRecord())
            BSAssertFail();
        if ((DWORD)pRequest->GetRecord()->GuildID == dwGuildID)
            return TRUE;
    }
    return (DWORD)AssertedRecord(m_pRecord)->GuildID == dwGuildID;
}

// sub_620270: a NULL structure is skipped.
BOOL CSiegeFortress::HasType5StructOfGuild(DWORD dwGuildID)
{
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        CGObjSiegeStruct* pStruct = it->second;
        if (pStruct && pStruct->IsSiegeStructType5() && pStruct->GetOwnerGuildID() == dwGuildID)
            return TRUE;
    }
    return FALSE;
}

// sub_6203E0
BYTE CSiegeFortress::CountBarricades()
{
    BYTE byCount = 0;
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        if (it->second->IsSiegeStructType6())
            ++byCount;
    }
    return byCount;
}

// sub_620450
BYTE CSiegeFortress::CountGuards()
{
    BYTE byCount = 0;
    for (ObjectMap::iterator it = m_mapObject.begin(); it != m_mapObject.end(); ++it)
    {
        CGObjSiegeObject* pObject = it->second;
        if (pObject->IsSiegeObjectType1() || pObject->IsSiegeObjectType4())
            ++byCount;
    }
    return byCount;
}

// Initialize_13 (0x621ED0): the job from the pool is not checked (unlike InitAndPostJob).
int CSiegeFortress::SpawnGuard(const Vector3* pPos, CGObjPC* pPC, DWORD dwGuildID,
                               DWORD dwRefObjID, DWORD dwMaxHP, WORD wRegion, float fAngle,
                               BYTE byLevel)
{
    SiegeFortressObject* pObject = SiegeFortressObject::Alloc();
    if (!pObject)
        BSAssertFail();
    pObject->dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    pObject->dwOwnerGuildID = dwGuildID;
    pObject->dwRefObjID = dwRefObjID;
    pObject->nHP = (int)dwMaxHP;
    pObject->wRegion = wRegion;
    pObject->fPosX = pPos->x;
    pObject->fPosY = pPos->y;
    pObject->fPosZ = pPos->z;
    pObject->fDirection = fAngle;
    pObject->byOwnerLevel = byLevel;
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pObject, pPC, QUERY_SIEGE_OBJECT_ADD,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000001, "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_OBJECT_ADD");
        pJob->ReturnToPool();
        SiegeFortressObject::Free(pObject);
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        SiegeFortressObject::Free(pObject);
        return 0;
    }
    return 1;
}

// Initialize_17 (0x622380): the job from the pool is not checked (unlike InitAndPostJob); the
// record is asserted before each count is read.
int CSiegeFortress::PostBattleRecordUpdate(SiegeFortressBattleRecord* pBattle, BYTE bForce)
{
    if (!bForce)
    {
        CInstanceSiegeFortressBattleRecord* pRecord = pBattle->GetRecord();
        if (!pRecord)
            BSAssertFail();
        if ((DWORD)pRecord->KillCount % 10 != 1)
        {
            if (!pRecord)
                BSAssertFail();
            if ((DWORD)pBattle->GetRecord()->KilledCount % 10 != 1)
                return 1;
        }
    }
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pBattle, NULL, QUERY_SIEGE_BATTLE_RECORD_UPDATE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000,
                  "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_BATTLE_RECOED_UPDATE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// Initialize_20 (0x6226B0)
int CSiegeFortress::BuildStruct(CGObjPC* pPC, DWORD dwGuildID, DWORD dwSpotID, DWORD dwRefObjID,
                                DWORD dwMaxHP)
{
    SiegeFortressStruct* pStruct = SiegeFortressStruct::Alloc();
    if (!pStruct)
        BSAssertFail();
    pStruct->dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    pStruct->dwOwnerGuildID = dwGuildID;
    pStruct->dwRefEventStructID = dwSpotID;
    pStruct->dwRefObjID = dwRefObjID;
    pStruct->nHP = (int)dwMaxHP;
    pStruct->wState = 0;
    GM_GetLocalTimestamp(&pStruct->MakeDate);
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pStruct, pPC, QUERY_SIEGE_STRUCT_ADD,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000, "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_STRUCT_ADD");
        pJob->ReturnToPool();
        SiegeFortressStruct::Free(pStruct);
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        SiegeFortressStruct::Free(pStruct);
        return 0;
    }
    return 1;
}

// Initialize_23 (0x6228F0): the value goes to the job as the zero-extended BYTE.
int CSiegeFortress::AddRequest(CGObjPC* pPC, SiegeFortressStruct* pRequest, BYTE byValue)
{
    if (!pRequest)
        BSAssertFail();
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pRequest, pPC, QUERY_SIEGE_STRUCT_UPGRADE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, (__int64)byValue, 0))
    {
        LogPrintf(0x2000000,
                  "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_STRUCT_UPGRADE");
        pJob->ReturnToPool();
        SiegeFortressStruct::Free(pRequest);
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        SiegeFortressStruct::Free(pRequest);
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 58: the sub record pools, the constructor / destructor, the loaders, the stone states
// and the structure statements.

CChunkAllocatorST<SiegeFortressRequest> SiegeFortressRequest::s_Pool(NULL, 0, 500,
                                                                     "SiegeFortressRequest");
CChunkAllocatorST<SiegeFortressItemForge> SiegeFortressItemForge::s_Pool(NULL, 0, 500,
                                                                         "SiegeFortressItemForge");
CChunkAllocatorST<SiegeFortressBattleRecord> SiegeFortressBattleRecord::s_Pool(
    NULL, 0, 500, "SiegeFortressBattleRecord");
// The name of this pool is not read from the binary (sub_62B0B0's SetName helper was not
// dumped); the other three are the class names.
CChunkAllocatorST<SiegeFortressStoneState> SiegeFortressStoneState::s_Pool(
    NULL, 0, 500, "SiegeFortressStoneState");

// sub_627C00
SiegeFortressRequest* SiegeFortressRequest::New()
{
    return PoolObject_Alloc<SiegeFortressRequest>();
}

// sub_627EA0
SiegeFortressItemForge* SiegeFortressItemForge::New()
{
    return PoolObject_Alloc<SiegeFortressItemForge>();
}

// sub_6283C0
SiegeFortressBattleRecord* SiegeFortressBattleRecord::New()
{
    return PoolObject_Alloc<SiegeFortressBattleRecord>();
}

// sub_628720
SiegeFortressStoneState* SiegeFortressStoneState::New()
{
    return PoolObject_Alloc<SiegeFortressStoneState>();
}

// ---------------------------------------------------------------------------------------------
// Chunk 109: the release of the sub records

// The body of sub_627C80 / sub_627F20 / sub_628440 / sub_6287A0. The pool table is read
// without the singleton's assert.
void SiegeFortressSubRecord::ReleaseRecord(unsigned int nTable)
{
    if (!m_pRecord)
        return;
    if (g_pShardDB)
        g_pShardDB->GetTable(nTable)->FreeRecord(m_pRecord);
    m_pRecord = NULL;
}

// sub_627C80
void SiegeFortressRequest::ResetForPool()
{
    ReleaseRecord(0x28);
}

// SiegeFortressRequest::vf00
void SiegeFortressRequest::Release()
{
    PoolObject_Release(this, "SiegeFortressRequest");
}

// sub_627C10
void SiegeFortressRequest::FreePtr(SiegeFortressRequest*& pRequest)
{
    PoolObject_FreePtr(pRequest);
}

// sub_627F20
void SiegeFortressItemForge::ResetForPool()
{
    ReleaseRecord(0x27);
}

// SiegeFortressItemForge::vf00
void SiegeFortressItemForge::Release()
{
    PoolObject_Release(this, "SiegeFortressItemForge");
}

// sub_627EB0
void SiegeFortressItemForge::FreePtr(SiegeFortressItemForge*& pForge)
{
    PoolObject_FreePtr(pForge);
}

// sub_628440
void SiegeFortressBattleRecord::ResetForPool()
{
    ReleaseRecord(0x29);
}

// SiegeFortressBattleRecord::vf00
void SiegeFortressBattleRecord::Release()
{
    PoolObject_Release(this, "SiegeFortressBattleRecord");
}

// sub_6283D0
void SiegeFortressBattleRecord::FreePtr(SiegeFortressBattleRecord*& pBattle)
{
    PoolObject_FreePtr(pBattle);
}

// sub_6287A0
void SiegeFortressStoneState::ResetForPool()
{
    ReleaseRecord(0x2B);
}

// SiegeFortressStoneState::vf00
void SiegeFortressStoneState::Release()
{
    PoolObject_Release(this, "SiegeFortressStoneState");
}

// sub_628730
void SiegeFortressStoneState::FreePtr(SiegeFortressStoneState*& pStoneState)
{
    PoolObject_FreePtr(pStoneState);
}

// sub_627CB0
BOOL SiegeFortressSubRecord::SetRecord(CDBRecord* pRecord)
{
    if (!pRecord)
        BSAssertFail();
    m_pRecord = pRecord;
    return 1;
}

// sub_628950
CSiegeFortressCommon::CSiegeFortressCommon()
{
    m_pRecord = NULL;
    m_dw08 = 0;
    m_dw0C = 1;
    m_w10 = 0;
}

// CSiegeFortressCommon::dtor. The pool table is read without the singleton's assert.
CSiegeFortressCommon::~CSiegeFortressCommon()
{
    CSiegeFortressCommon::Clear();
    if (m_pRecord)
    {
        if (g_pShardDB)
            g_pShardDB->GetTable(0x25)->FreeRecord(m_pRecord);
        m_pRecord = NULL;
    }
}

// CSiegeFortressCommon::vf01. CreatedDungeonTime counts as unset when its year, month or day
// is 0.
int CSiegeFortressCommon::SetRecord(CInstanceSiegeFortress* pRecord)
{
    if (m_pRecord || !pRecord)
    {
        BSAssertFail();
        return 0;
    }
    m_pRecord = pRecord;
    TIMESTAMP_STRUCT& tsCreated = pRecord->CreatedDungeonTime;
    if (!tsCreated.year || !tsCreated.month || !tsCreated.day)
        GM_GetLocalTimestamp(&tsCreated);
    return 1;
}

// sub_628C10
void CSiegeFortressCommon::AssertList48Empty()
{
    if (m_list48.size())
        BSAssertFail();
}

// sub_628E80
void CSiegeFortressCommon::AssertList54Empty()
{
    if (m_list54.size())
        BSAssertFail();
}

// ---------------------------------------------------------------------------------------------
// Chunk 109: Load, Clear and the sub record containers

// CSiegeFortressCommon::vf02. LoadStructs runs before LoadBattleRecords (the binary's order).
BOOL CSiegeFortressCommon::Load()
{
    if (!LoadObjects() || !LoadItemForges() || !LoadRequests() || !LoadStructs() ||
        !LoadBattleRecords() || !LoadStoneStates())
        return FALSE;
    LogPrintf(0x2000001, "At initialize Server, Loading Siege data :: CurrentTax = %I64d",
              GetTax());
    return TRUE;
}

// CSiegeFortressCommon::vf03. The pool table is read without the singleton's assert.
void CSiegeFortressCommon::Clear()
{
    if (!g_pShardDB)
        return;
    AssertList48Empty();
    ClearItemForges();
    ClearRequests();
    AssertList54Empty();
    ClearBattleRecords();
    ClearStoneStates();
}

// sub_628C20: the list keeps its (freed) pointers until it is emptied.
void CSiegeFortressCommon::ClearItemForges()
{
    for (ItemForgeList::iterator it = m_listItemForge.begin(); it != m_listItemForge.end(); ++it)
    {
        SiegeFortressItemForge* pForge = *it;
        SiegeFortressItemForge::FreePtr(pForge);
    }
    m_listItemForge.clear();
}

// sub_628CA0
void CSiegeFortressCommon::ClearRequests()
{
    for (RequestMap::iterator it = m_mapRequest.begin(); it != m_mapRequest.end(); ++it)
    {
        SiegeFortressRequest* pRequest = it->second;
        SiegeFortressRequest::FreePtr(pRequest);
    }
    m_mapRequest.clear();
}

// sub_628D50
void CSiegeFortressCommon::ClearBattleRecords()
{
    for (BattleRecordMap::iterator it = m_mapBattleRecord.begin(); it != m_mapBattleRecord.end();
         ++it)
    {
        SiegeFortressBattleRecord* pBattle = it->second;
        SiegeFortressBattleRecord::FreePtr(pBattle);
    }
    m_mapBattleRecord.clear();
}

// sub_628E00
void CSiegeFortressCommon::ClearStoneStates()
{
    for (StoneStateList::iterator it = m_listStoneState.begin(); it != m_listStoneState.end();
         ++it)
    {
        SiegeFortressStoneState* pStoneState = *it;
        SiegeFortressStoneState::FreePtr(pStoneState);
    }
    m_listStoneState.clear();
}

// sub_62A220
void CSiegeFortressCommon::RemoveItemForge(SiegeFortressItemForge* pForge)
{
    for (ItemForgeList::iterator it = m_listItemForge.begin(); it != m_listItemForge.end(); ++it)
    {
        if (*it == pForge)
        {
            m_listItemForge.erase(it);
            SiegeFortressItemForge::FreePtr(pForge);
            return;
        }
    }
}

namespace
{

// The selection of the loaders (their common head): the records of instance table nTable with
// the FortressID of the record into *pList. The table pointer is checked once more after
// CTableKeeper::GetTable (which asserts itself when the vector is too short).
BOOL SiegeFortress_SelectSubRecords(CInstanceSiegeFortress* pRecord, unsigned int nTable,
                                    CDBRecordList* pList)
{
    char szWhere[0xC00];
    if (StringCchPrintfA(szWhere, 0xC00, "WHERE FortressID = %d",
                         AssertedRecord(pRecord)->FortressID) != S_OK)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pTable = g_pShardDB->GetTable(nTable);
    if (!pTable)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!pTable->SelectWhere(szWhere, 6, pList, 0))
    {
        BSAssertFail();
        CDBObjectList_DetachAndClear(pList, pTable);
        return FALSE;
    }
    return TRUE;
}

} // namespace

// sub_628EE0
BOOL CSiegeFortressCommon::LoadObjects()
{
    CDBRecordList listRecord;
    if (!SiegeFortress_SelectSubRecords(m_pRecord, 0x26, &listRecord))
        return FALSE;
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
        m_list48.push_back(static_cast<CInstanceSiegeFortressObject*>(*it));
    return TRUE;
}

// sub_629A40 (chunk 94; between the loaders by address)
BOOL CSiegeFortressCommon::LoadStructs()
{
    CDBRecordList listRecord;
    if (!SiegeFortress_SelectSubRecords(m_pRecord, 0x2A, &listRecord))
        return FALSE;
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
        m_list54.push_back(static_cast<CInstanceSiegeFortressStruct*>(*it));
    return TRUE;
}

// sub_629C60 (chunk 96). One place serves every record: only its cell (+0) is cleared per
// record, the DWORD +4 stays what ResolveCell left. The WORD +0A is a stale stack value in the
// binary; 0 here. The spot entries of the map +0xD0 are read by offset like the structure jobs
// of SiegeFortressMgr.cpp: the code name (std::string +0x08) and the event zone (+0xDC: region
// WORD +0x0C, position +0x10, angle +0x1C).
int CSiegeFortressCommon::SpawnObjects()
{
    WORD wWorldID = m_w10;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG(wWorldID, 1);
    GOBJ_PLACE place;
    place.pos.x = 0.0f;
    place.pos.y = 0.0f;
    place.pos.z = 0.0f;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = 0;
    place.w0A = 0;

    while (!m_list48.empty())
    {
        CInstanceSiegeFortressObject* pRecord = m_list48.front();
        if (pRecord)
        {
            const RefObjChar* pRef = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindRefObj(pRecord->RefObjID);
            if (!pRef)
            {
                BSAssertFail();
                return 0;
            }
            place.dw00 = 0;
            place.wRegionID = (WORD)pRecord->Region;
            place.pos.x = pRecord->PosX;
            place.pos.y = pRecord->PosY;
            place.pos.z = pRecord->PosZ;
            if (!g_pRegionManager->ResolveCell(&place, NULL))
            {
                m_list48.erase(m_list48.begin());
                continue;
            }
            void* pAI = GetSingleton_CGameAI()->FindForRef(pRef, 0);
            if (!pAI)
            {
                BSAssertFail();
                return 0;
            }
            CharData data;
            data.m_pRecord = pRecord;
            CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
            float fExcept = (float)(DWORD)pRef->Except[0].Value;
            CGObjSiegeObject* pObj = (CGObjSiegeObject*)pWorldMgr->SpawnMonster(
                &place, dwWorldLayer, 0, (const BYTE*)pRef, 0, (INT_PTR)pAI, pRecord->Direction,
                0.0f, 0, (INT_PTR)&data, 0, fExcept, 1);
            if (!pObj)
            {
                BSAssertFail();
                pRecord->GetOwner()->FreeRecord(pRecord);
                return 0;
            }
            m_mapObject.insert(ObjectMap::value_type((DWORD)pRecord->ID, pObj));
        }
        m_list48.pop_front();
    }

    while (!m_list54.empty())
    {
        CInstanceSiegeFortressStruct* pRecord = m_list54.front();
        if (pRecord)
        {
            const RefObjChar* pRef = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindRefObj(pRecord->RefObjID);
            if (!pRef)
            {
                BSAssertFail();
                return 0;
            }
            const BYTE* pSpot = GetSingleton_CGameReferenceData()->Find0D0((DWORD)pRecord->RefEventStructID);
            if (!pSpot)
            {
                BSAssertFail();
                return 0;
            }
            const SNavCallBack* pZone =
        (const SNavCallBack*)((const RefTeleportLinkedEvent*)pSpot)->dwDC;
            place.dw00 = 0;
            place.wRegionID = pZone->m_wRegionID;
            place.pos = *(const Vector3*)&pZone->m_fX;
            if (!g_pRegionManager->ResolveCell(&place, NULL))
            {
                LogPrintf(0x2000000,
                          "invalid Register Siege Struct gen position is designated! [%s] : "
                          "[%d, %f, %f, %f]",
                          ((const RefTeleportLinkedEvent*)pSpot)->CodeName128.c_str(),
                              place.wRegionID,
                          (double)place.pos.x, (double)place.pos.y, (double)place.pos.z);
                m_list54.erase(m_list54.begin());
                continue;
            }
            void* pAI = GetSingleton_CGameAI()->FindForRef(pRef, 0);
            if (!pAI)
            {
                BSAssertFail();
                return 0;
            }
            CharData data;
            data.m_pRecord = pRecord;
            CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
            float fExcept = (float)(DWORD)pRef->Except[0].Value;
            CGObjSiegeStruct* pStruct = (CGObjSiegeStruct*)pWorldMgr->SpawnMonster(
                &place, dwWorldLayer, 0, (const BYTE*)pRef, 0, (INT_PTR)pAI,
                pZone->m_fRadius, 0.0f, 0, (INT_PTR)&data, 0, fExcept, 1);
            if (!pStruct)
            {
                BSAssertFail();
                pRecord->GetOwner()->FreeRecord(pRecord);
                return 0;
            }
            m_mapStruct.insert(StructMap::value_type((DWORD)pRecord->RefEventStructID, pStruct));
        }
        m_list54.erase(m_list54.begin());
    }

    if (!SetDword0C()->CountType2StructsStateBit0Clear())
        m_dw0C = 0;
    return 1;
}

// sub_629100: the result of SetRecord is not tested; a NULL forge is asserted, then used.
BOOL CSiegeFortressCommon::LoadItemForges()
{
    CDBRecordList listRecord;
    if (!SiegeFortress_SelectSubRecords(m_pRecord, 0x27, &listRecord))
        return FALSE;
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        SiegeFortressItemForge* pForge = SiegeFortressItemForge::New();
        if (!pForge)
            BSAssertFail();
        pForge->SetRecord(*it);
        m_listItemForge.push_back(pForge);
    }
    return TRUE;
}

// sub_629340. The New result is not tested.
BOOL CSiegeFortressCommon::LoadRequests()
{
    CDBRecordList listRecord;
    if (!SiegeFortress_SelectSubRecords(m_pRecord, 0x28, &listRecord))
        return FALSE;
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        SiegeFortressRequest* pRequest = SiegeFortressRequest::New();
        if (!pRequest->SetRecord(*it))
        {
            BSAssertFail();
            return FALSE;
        }
        if (!pRequest->GetRecord())
            BSAssertFail();
        DWORD dwGuildID = (DWORD)pRequest->GetRecord()->GuildID;
        // A second row of the same guild is not inserted: its sub record and record are freed.
        if (!m_mapRequest.insert(RequestMap::value_type(dwGuildID, pRequest)).second)
            SiegeFortressRequest::FreePtr(pRequest);
    }
    return TRUE;
}

// sub_629590. The New result is not tested.
BOOL CSiegeFortressCommon::LoadBattleRecords()
{
    CDBRecordList listRecord;
    if (!SiegeFortress_SelectSubRecords(m_pRecord, 0x29, &listRecord))
        return FALSE;
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        SiegeFortressBattleRecord* pBattle = SiegeFortressBattleRecord::New();
        if (!pBattle->SetRecord(*it))
        {
            BSAssertFail();
            return FALSE;
        }
        if (!pBattle->GetRecord())
            BSAssertFail();
        DWORD dwCharID = (DWORD)pBattle->GetRecord()->CharID;
        // As LoadRequests for a second row of the same character.
        if (!m_mapBattleRecord.insert(BattleRecordMap::value_type(dwCharID, pBattle)).second)
            SiegeFortressBattleRecord::FreePtr(pBattle);
    }
    return TRUE;
}

// sub_6297E0. The New result is not tested.
BOOL CSiegeFortressCommon::LoadStoneStates()
{
    CDBRecordList listRecord;
    if (!SiegeFortress_SelectSubRecords(m_pRecord, 0x2B, &listRecord))
        return FALSE;
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        SiegeFortressStoneState* pStoneState = SiegeFortressStoneState::New();
        if (!pStoneState->SetRecord(*it))
        {
            BSAssertFail();
            return FALSE;
        }
        m_listStoneState.push_back(pStoneState);
    }
    return TRUE;
}

// sub_62A330
SiegeFortressStoneState* CSiegeFortressCommon::FindStoneState(DWORD dwGuildID)
{
    for (StoneStateList::iterator it = m_listStoneState.begin(); it != m_listStoneState.end();
         ++it)
    {
        SiegeFortressStoneState* pStoneState = *it;
        if (!pStoneState->GetRecord())
            BSAssertFail();
        if ((DWORD)pStoneState->GetRecord()->GuildID == dwGuildID)
            return pStoneState;
    }
    return NULL;
}

// sub_62A640: the record is asserted before the GuildID read and once more before the damage.
int CSiegeFortressCommon::GetStoneStateDamage(DWORD dwGuildID)
{
    for (StoneStateList::iterator it = m_listStoneState.begin(); it != m_listStoneState.end();
         ++it)
    {
        SiegeFortressStoneState* pStoneState = *it;
        if (!pStoneState->GetRecord())
            BSAssertFail();
        CInstanceSiegeFortressStoneState* pRecord = pStoneState->GetRecord();
        if ((DWORD)pRecord->GuildID == dwGuildID)
        {
            if (!pRecord)
                BSAssertFail();
            return pRecord->AccumulateDamage;
        }
    }
    return 0;
}

// CSiegeFortress::vf01. The world reference is read by its offsets (as GObjPC.cpp does): the
// world ID (DWORD +0), the create parameters (+0x26 .. +0x30) and the parameter block (+0x34).
int CSiegeFortress::SetRecord(CInstanceSiegeFortress* pRecord)
{
    if (!pRecord)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "NULL == Instance siege fortress. Failed to create siege fortress");
        return 0;
    }
    if (!CSiegeFortressCommon::SetRecord(pRecord))
        return 0;
    DWORD dwFortressID = (DWORD)AssertedRecord(m_pRecord)->FortressID;
    CReferenceData* pRefData =
        GetSingleton_CGameReferenceData();
    RefSiegeDungeonData* pDungeon = pRefData->FindSiegeDungeon(dwFortressID);
    if (!pDungeon)
    {
        BSAssertFail();
        return 0;
    }
    const BYTE* pWorldRef = GetSingleton_CGameReferenceData()->FindWorldRef((DWORD)pDungeon->WorldID);
    int nRegion = 0;
    Vector3 vGate;
    const BYTE* pConfig = (const BYTE*)&((const RefGameWorld*)pWorldRef)->ConfigGroupCodeName128;
    CReferenceData* pParams = GetSingleton_CGameReferenceData();
    if (!pWorldRef || !pParams->GetParamInt("ENTER_GATE_TARGAET_REGION", pConfig, &nRegion) ||
        !pParams->GetParamFloat("ENTER_GATE_TARGAET_X", pConfig, &vGate.x) ||
        !pParams->GetParamFloat("ENTER_GATE_TARGAET_Y", pConfig, &vGate.y) ||
        !pParams->GetParamFloat("ENTER_GATE_TARGAET_Z", pConfig, &vGate.z))
    {
        BSAssertFail();
        return 0;
    }

    sGameWorldCreateParam param;
    param.m_dw0 = 0;
    param.m_b4 = ((const RefGameWorld*)pWorldRef)->WorldEntryType;
    param.m_dw8 = GetFortressID();
    param.m_b12 = ((const RefGameWorld*)pWorldRef)->WorldEntranceType;
    param.m_b13 = ((const RefGameWorld*)pWorldRef)->WorldLeaveType;
    param.m_dwDuration = (DWORD)((const RefGameWorld*)pWorldRef)->WorldDurationTime;
    param.m_dwEmptyRemainTime = (DWORD)((const RefGameWorld*)pWorldRef)->WorldEmptyRemainTime;
    param.m_b24 = 0;
    m_Dungeon.m_w00 = (WORD)nRegion;
    m_Dungeon.m_vPos = vGate;
    m_Dungeon.m_dw04 = GameWorld_MakeKey(*(const DWORD*)pWorldRef, 0xFFFF);
    param.CopyTo(m_Dungeon.m_Param);
    m_Dungeon.m_by40 = 0;

    const RefSiegeFortress* pRef = GetRef();
    if (!pRef)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "NULL == pRefFortress");
        return 0;
    }
    // The teleports of the reference data (map +0xB8), walked with a counter against the size.
    DwordPtrMap* pTeleports =
        (DwordPtrMap*)&GetSingleton_CGameReferenceData()->m_mapTeleport;
    size_t nCount = pTeleports->size();
    if (nCount)
    {
        size_t nIndex = 0;
        for (DwordPtrMap::iterator it = pTeleports->begin();;)
        {
            const AJ_POINT_RECORD* pPoint = (const AJ_POINT_RECORD*)it->second;
            if (!_stricmp(pPoint->CodeName128.c_str(), pRef->LinkedTeleportCodeName.c_str()))
            {
                m_dw78 = pPoint->ID;
                return 1;
            }
            ++nIndex;
            ++it;
            if (nIndex >= nCount)
                break;
        }
    }
    LogPrintf(0x1000000, "Can't find Linked Village Teleport (%s)",
              pRef->LinkedTeleportCodeName.c_str());
    return 0;
}

// Initialize_18 (0x622460). The job from the pool is not checked (unlike InitAndPostJob). The
// columns are set through the setters (FortressID and GuildID: key columns, no dirty bit).
int CSiegeFortress::PostStoneStateAdd(int nDamage, CGObjPC* pPC)
{
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pTable = g_pShardDB->GetTable(0x2B);
    CInstanceSiegeFortressStoneState* pRecord =
        static_cast<CInstanceSiegeFortressStoneState*>(pTable->CreateRecord());
    if (!pRecord)
    {
        BSAssertFail();
        return 0;
    }
    pRecord->SetColumn(&InstanceSiegeFortressStoneStateData::FortressID,
                       AssertedRecord(m_pRecord)->FortressID);
    pRecord->SetColumn(&InstanceSiegeFortressStoneStateData::GuildID, (int)pPC->GetGuildID());
    pRecord->SetColumn(&InstanceSiegeFortressStoneStateData::AccumulateDamage, nDamage);

    SiegeFortressStoneState* pStoneState = SiegeFortressStoneState::New();
    if (pStoneState && pStoneState->SetRecord(pRecord))
    {
        AQ_Siege* pJob = AQ_Siege::Alloc();
        if (pJob->Init(pStoneState, NULL, QUERY_SIEGE_STONE_STATE_ADD,
                       (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
        {
            CMainProcess* pMain = GetSingleton_CMainProcess();
            if (pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
            {
                m_listStoneState.push_back(pStoneState);
                return 1;
            }
        }
        else
        {
            LogPrintf(0x2000000,
                      "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_STONE_STATE_ADD");
            pJob->ReturnToPool();
        }
        pStoneState->m_pRecord = NULL;          // the record goes back to the table below
        SiegeFortressStoneState::FreePtr(pStoneState);
    }
    else
    {
        BSAssertFail();
    }
    CDBTable* pOwner = pRecord->m_pOwner;
    if (pOwner)
        pOwner->FreeRecord(pRecord);
    else
        BSAssertFail();
    return 0;
}

// Initialize_19 (0x622620)
int CSiegeFortress::PostStoneStateUpdate(SiegeFortressStoneState* pStoneState)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pStoneState, NULL, QUERY_SIEGE_STONE_STATE_UPDATE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000,
                  "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_STONE_STATE_UPDATE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// Initialize_14 (0x621FD0, chunk 94)
int CSiegeFortress::PostObjectRemove(DWORD dwObjectID, CGObjPC* pPC)
{
    CGObjSiegeObject* pObject = FindObject(dwObjectID);
    if (!pObject)
    {
        LogPrintf(0x2000001, "CSiegeFortress::RemoveSiegeObject pGObjFortressObject is NULL! (%d)",
                  dwObjectID);
        return 0;
    }
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pObject, pPC, QUERY_SIEGE_OBJECT_REMOVE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000, "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_OBJECT_REMOVE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// Initialize_15 (0x622090, chunk 94)
int CSiegeFortress::PostObjectUpdate(CGObjSiegeObject* pObject)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pObject, NULL, QUERY_SIEGE_OBJECT_UPDATE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000, "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_OBJECT_UPDATE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// Initialize_21 (0x6227A0)
int CSiegeFortress::PostStructRemove(DWORD dwSpotID, CGObjPC* pPC)
{
    CGObj* pStruct = FindStruct(dwSpotID);
    if (!pStruct)
    {
        BSAssertFail();
        return 0;
    }
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pStruct, pPC, QUERY_SIEGE_STRUCT_REMOVE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, 0, 0))
    {
        LogPrintf(0x2000000, "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_STRUCT_REMOVE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// Initialize_22 (0x622850)
int CSiegeFortress::PostStructUpdate(CGObjPC* pPC, CGObjSiegeStruct* pStruct, BYTE byValue)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();
    if (!pJob->Init(pStruct, pPC, QUERY_SIEGE_STRUCT_UPDATE,
                    (DWORD)AssertedRecord(m_pRecord)->FortressID, (__int64)byValue, 0))
    {
        LogPrintf(0x2000000, "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_STRUCT_UPDATE");
        pJob->ReturnToPool();
        return 0;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (!pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
    {
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 66: the guild requests, the owner change and the siege end (0x61E620 .. 0x6229A0)

namespace
{

const WORD MSG_SIEGE_NOTIFY             = 0x385F;

const BYTE SIEGE_NOTIFY_OWNER_GUILD     = 8;

const BYTE SIEGE_NOTIFY_GUILD_REQUEST   = 12;

const BYTE SIEGE_NOTIFY_GUILD_LIST      = 16;

}  // namespace

// sub_61E620. The table vector is checked for more than 0x28 entries (else an assert and a
// NULL table); the column setters assert when the table info is not ready.
void CSiegeFortress::AddGuildRequest(DWORD dwGuildID, BYTE byRequestType)
{
    if (!IsOnThisServer())
    {
        if (!g_pShardDB)
            BSAssertFail();
        CDBTable* pTable = g_pShardDB->GetTable(0x28);
        CInstanceSiegeFortressRequest* pRecord =
            static_cast<CInstanceSiegeFortressRequest*>(pTable->CreateRecord());
        if (!pRecord)
            BSAssertFail();
        pRecord->SetColumn(&InstanceSiegeFortressRequestData::FortressID,
                           AssertedRecord(m_pRecord)->FortressID);
        pRecord->SetColumn(&InstanceSiegeFortressRequestData::GuildID, (int)dwGuildID);
        pRecord->SetColumn(&InstanceSiegeFortressRequestData::RequestType, byRequestType);
        SiegeFortressRequest* pRequest = SiegeFortressRequest::New();       // sub_627C00
        if (!pRequest)
            BSAssertFail();
        if (!pRequest->SetRecord(pRecord))
        {
            BSAssertFail();
            return;
        }
        m_mapRequest.insert(RequestMap::value_type(dwGuildID, pRequest));
    }
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
        BSAssertFail();
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    DWORD dwFortressID = AssertedRecord(m_pRecord)->FortressID;
    BYTE byKind = SIEGE_NOTIFY_GUILD_REQUEST;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    pMsg->WriteBytes(&byRequestType, 1);
    pGuild->BroadcastToLocalMember(pMsg, 0);
}

// sub_61EA30. The Introduction is the record's string (NULL without a record).
void CSiegeFortress::OnOwnerGuildChanged(DWORD dwGuildID)
{
    if (!IsOnThisServer())
        AssertedRecord(m_pRecord)->SetColumn(&InstanceSiegeFortressData::GuildID, (int)dwGuildID);
    std::string strName;
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
        return;
    pGuild->GetName(strName);                                           // sub_5D0E60
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    DWORD dwFortressID = AssertedRecord(m_pRecord)->FortressID;
    BYTE byKind = SIEGE_NOTIFY_OWNER_GUILD;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    *pMsg << strName.c_str();
    CInstanceGuildMember* pMaster = pGuild->m_pMasterRecord;
    if (!pMaster)
    {
        LogPrintf(0x2000001, "%d guild master pointer NULL", pGuild->GetID());
        BSAssertFail();
        return;
    }
    const char* pszIntroduction = m_pRecord ? m_pRecord->Introduction.c_str() : NULL;
    *pMsg << pMaster->CharName.c_str();
    *pMsg << pszIntroduction;
    DWORD dwCrestRev = (DWORD)pGuild->m_pRecord->CurCrestRev;
    pMsg->WriteBytes(&dwGuildID, 4);
    pMsg->WriteBytes(&dwCrestRev, 4);
    CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(
        pGuild->GetAllianceIDChecked());
    if (pAlliance)
    {
        DWORD dwAllianceCrestRev = (DWORD)pAlliance->GetCurCrestRevChecked();
        DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
        pMsg->WriteBytes(&dwAllianceID, 4);
        pMsg->WriteBytes(&dwAllianceCrestRev, 4);
    }
    else
    {
        DWORD dwZero1 = 0;
        DWORD dwZero2 = 0;
        pMsg->WriteBytes(&dwZero2, 4);
        pMsg->WriteBytes(&dwZero1, 4);
    }
    GetSingleton_CSiegeFortressMgr()->Broadcast(pMsg);                  // NoOp_11 (0x62ED40)

    CMsg* pList = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    DWORD dwFortressID2 = AssertedRecord(m_pRecord)->FortressID;
    BYTE byListKind = SIEGE_NOTIFY_GUILD_LIST;
    BYTE byCount = (BYTE)m_setOwnerGuild.size();
    pList->WriteBytes(&byListKind, 1);
    pList->WriteBytes(&dwFortressID2, 4);
    pList->WriteBytes(&byCount, 1);
    for (std::set<DWORD>::iterator it = m_setOwnerGuild.begin(); it != m_setOwnerGuild.end();
         ++it)
        pList->WriteBytes(&*it, 4);
    SendToFortressWorld(pList);
}

// sub_620570
int CSiegeFortress::UpdateAllStructs()
{
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end(); ++it)
    {
        CGObjSiegeStruct* pStruct = it->second;
        if (!pStruct)
        {
            LogPrintf(0x2000001, "Abnormal SiegeStruct Information!! FortressID : %d",
                      AssertedRecord(m_pRecord)->FortressID);
            return 0;
        }
        if ((DWORD)pStruct->m_nSavedHP > (DWORD)pStruct->GetCurHP() &&
            !PostStructUpdate(NULL, pStruct, 0))
        {
            DWORD dwFortressID = AssertedRecord(m_pRecord)->FortressID;
            LogPrintf(0x2000001,
                      "Failed to Update all siege struct!!! FortressID : %d, Struct ObjID : %d",
                      dwFortressID, pStruct->GetRefObjID());
            return 0;
        }
    }
    return 1;
}

// Initialize_24
int CSiegeFortress::PostSiegeFinished(BOOL bFinal)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();                                 // sub_456E80
    BOOL bInit;
    if (!bFinal)
    {
        DWORD dwGuildID = AssertedRecord(m_pRecord)->GuildID;
        bInit = pJob->Init(this, NULL, QUERY_SIEGE_TEMP_FINISHED,
                           (DWORD)AssertedRecord(m_pRecord)->FortressID, dwGuildID, 0);
        if (!bInit)
        {
            LogPrintf(0x2000000,
                      "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_TEMP_FINISHED");
        }
    }
    else
    {
        DWORD dwTempGuildID = AssertedRecord(m_pRecord)->TempGuildID;
        if ((!dwTempGuildID || dwTempGuildID == (DWORD)AssertedRecord(m_pRecord)->GuildID) &&
            !UpdateAllStructs())
        {
            LogPrintf(0x2000001, "Failed to Update All Siege Struct!!! FortressID : %d",
                      AssertedRecord(m_pRecord)->FortressID);
            pJob->ReturnToPool();
            return 0;
        }
        DWORD dwGuildID = AssertedRecord(m_pRecord)->GuildID;
        bInit = pJob->Init(this, NULL, QUERY_SIEGE_FINISHED,
                           (DWORD)AssertedRecord(m_pRecord)->FortressID, dwGuildID, 0);
        if (!bInit)
        {
            LogPrintf(0x2000000,
                      "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_FINISHED");
        }
    }
    if (bInit)
    {
        CMainProcess* pMain = GetSingleton_CMainProcess();
        if (pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
            return 1;
    }
    else
    {
        pJob->ReturnToPool();
    }
    return 0;
}

// sub_61F1E0
void CSiegeFortress::ApplySiegeFinished()
{
    WORD wWorld = m_w10;
    GetSingleton_CGameWorldMgr()->Sub5F7400(wWorld, 3, 0);
    if (!PostSiegeFinished(TRUE))
        LogPrintf(0x2000000, "Failed Siege End[ApplySiegeFinished]");
}

// ---------------------------------------------------------------------------------------------
// Chunk 86: the fortress parts of a stream

// sub_61FF80
void CSiegeFortress::WriteGuildListToStream(CByteStream* pStream)
{
    DWORD dwFortressID = AssertedRecord(m_pRecord)->FortressID;
    pStream->Write<BYTE>(16);
    pStream->Write<DWORD>(dwFortressID);
    pStream->Write<BYTE>((BYTE)m_setOwnerGuild.size());
    for (std::set<DWORD>::iterator it = m_setOwnerGuild.begin(); it != m_setOwnerGuild.end();
         ++it)
        pStream->Write<DWORD>(*it);
}

// sub_620090
int CSiegeFortress::WriteOwnerStateToStream(CGObjPC* pPC, CByteStream* pStream)
{
    if (!pPC)
        return 0;
    if (!GetOwnerGuild())
        return 0;
    if (!pPC->GetGuildID())
        return 0;
    DWORD dwOwnerID = GetOwnerGuild()->GetID();
    if (dwOwnerID != pPC->GetGuildID())
        return 0;
    BYTE byNPCHired = GetNPCHired();
    DWORD dwFortressID = GetFortressID();
    pStream->Write<BYTE>(18);
    pStream->Write<DWORD>(dwFortressID);
    pStream->Write<BYTE>(byNPCHired);
    return 1;
}

// sub_620110
int CSiegeFortress::WriteBattleRecordToStream(CGObjPC* pPC, CByteStream* pStream)
{
    SiegeFortressBattleRecord* pBattle = FindBattleRecord((DWORD)pPC->GetID64());
    if (!pBattle)
        return 0;
    if (!pBattle->GetRecord())
        BSAssertFail();
    CInstanceSiegeFortressBattleRecord* pRecord = pBattle->GetRecord();
    int nKilledCount = pRecord->KilledCount;
    if (!pRecord)
        BSAssertFail();
    int nKillCount = pBattle->GetRecord()->KillCount;
    DWORD dwFortressID = AssertedRecord(m_pRecord)->FortressID;
    pStream->Write<BYTE>(17);
    pStream->Write<DWORD>(dwFortressID);
    pStream->Write<int>(nKillCount);
    pStream->Write<int>(nKilledCount);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 108

// sub_61CAE0 (fortress in esi; sub_6232C0, sub_62A4xx): Tax of the record (asserted, then read).
__int64 CSiegeFortressCommon::GetTax()
{
    return AssertedRecord(m_pRecord)->Tax;
}

// sub_61EE70 (__stdcall fortress, flag). The owner is the record's GuildID for bFinal, else its
// TempGuildID. Without an owner every requesting guild is a war guild. With one (the guild
// manager asserted; an unknown owner guild asserts and stops) a requesting guild that is the
// owner or in the owner's alliance joins the owner side, any other the war guilds (an unknown
// requesting guild asserts and is skipped). Then with a GuildID in the record: bFinal adds the
// owner to the owner side; else the GuildID goes to the owner side when it equals TempGuildID,
// to the war guilds otherwise. The request records are asserted (and read).
void CSiegeFortress::BuildWarGuilds(BOOL bFinal)
{
    ClearGuildMaps();                                                       // sub_61EE00
    DWORD dwOwnerID = bFinal ? (DWORD)AssertedRecord(m_pRecord)->GuildID
                             : (DWORD)AssertedRecord(m_pRecord)->TempGuildID;
    if (!dwOwnerID)
    {
        for (RequestMap::iterator it = m_mapRequest.begin(); it != m_mapRequest.end(); ++it)
        {
            CInstanceSiegeFortressRequest* pRecord = it->second->GetRecord();
            if (!pRecord)
                BSAssertFail();
            m_setWarGuild.insert((DWORD)pRecord->GuildID);                 // sub_48F310
        }
        return;
    }
    if (!g_pGuildManager)
        BSAssertFail();
    CGuild* pOwner = g_pGuildManager->FindGuild(dwOwnerID);                 // sub_411600
    if (!pOwner)
    {
        BSAssertFail();
        return;
    }
    for (RequestMap::iterator it = m_mapRequest.begin(); it != m_mapRequest.end(); ++it)
    {
        SiegeFortressRequest* pRequest = it->second;
        CInstanceSiegeFortressRequest* pRecord = pRequest->GetRecord();
        if (!pRecord)
            BSAssertFail();
        DWORD dwGuildID = (DWORD)pRecord->GuildID;
        if (!g_pGuildManager)
            BSAssertFail();
        CGuild* pGuild = g_pGuildManager->FindGuild(dwGuildID);
        if (!pGuild)
        {
            BSAssertFail();
            continue;
        }
        if (!pRequest->GetRecord())
            BSAssertFail();
        if (pOwner->GetID() == (DWORD)pRequest->GetRecord()->GuildID)    // sub_5E4390
        {
            m_setOwnerGuild.insert((DWORD)pRequest->GetRecord()->GuildID);
        }
        else if (pOwner->GetAllianceIDChecked()
                 && pGuild->GetAllianceIDChecked() == pOwner->GetAllianceIDChecked())
        {
            m_setOwnerGuild.insert((DWORD)pRequest->GetRecord()->GuildID); // sub_61C9F0
        }
        else
        {
            m_setWarGuild.insert((DWORD)pRequest->GetRecord()->GuildID);
        }
    }
    if (!AssertedRecord(m_pRecord)->GuildID)
        return;
    if (bFinal)
    {
        m_setOwnerGuild.insert(dwOwnerID);
        return;
    }
    DWORD dwGuildID = (DWORD)AssertedRecord(m_pRecord)->GuildID;
    if (dwGuildID == (DWORD)AssertedRecord(m_pRecord)->TempGuildID)
        m_setOwnerGuild.insert((DWORD)AssertedRecord(m_pRecord)->GuildID);
    else
        m_setWarGuild.insert((DWORD)AssertedRecord(m_pRecord)->GuildID);
}

// sub_61F130 (fortress in esi; CSiegeFortressMgr::OnGameWorldsCreated): the guild sets of the
// final state; with a heart structure (type 1) and a temporal owner: a dead heart (HP 0) or one
// whose State has bit 0 posts QUERY_SIEGE_TEMP_FINISHED (a failure is logged). Then slot 10 of
// the fortress world with kind 2 (the game world manager asserted), +0x0C 1, and +0x0C back to
// 0 when no type 2 structure has its State bit 0 clear. al: that count.
BYTE CSiegeFortress::OnSiegeServerReady()
{
    BuildWarGuilds(TRUE);
    CGObjSiegeStruct* pHeart = FindStructType1();                          // sub_62A750
    if (pHeart)
    {
        if (AssertedRecord(m_pRecord)->TempGuildID
            && (!pHeart->GetCurHP() || (pHeart->GetState() & 1))
            && !PostSiegeFinished(FALSE))
        {
            LogPrintf(0x2000000, "Failed Siege Fortress Heart Broken[ApplySiegeFinished]");
        }
    }
    DWORD dwWorld = m_w10;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Sub5F7400(dwWorld, 2, 0);
    BYTE byCount = SetDword0C()->CountType2StructsStateBit0Clear();
    if (!byCount)
        m_dw0C = 0;
    return byCount;
}

// ---------------------------------------------------------------------------------------------
// Chunk 109: the heart break, the request removal, the forge / battle record adds and the
// battle ranks

namespace
{

const BYTE SIEGE_NOTIFY_REQUEST_REMOVED = 13;

const BYTE SIEGE_NOTIFY_BATTLE_RANK     = 14;

// The tail of Initialize_10 / Initialize_16: the job (not checked for NULL) with
// the sub record as its subject; Init (logged on failure) and the post to the overlap task 1.
// TRUE when posted; the job is back in its pool otherwise.
BOOL SiegeFortress_PostSubRecordAdd(void* pSubject, CGObjPC* pPC, int nKind, DWORD dwFortressID,
                                    __int64 nValue, const char* pszInitLog)
{
    AQ_Siege* pJob = AQ_Siege::Alloc();                                     // sub_456E80
    if (pJob->Init(pSubject, pPC, nKind, dwFortressID, nValue, 0))
    {
        CMainProcess* pMain = GetSingleton_CMainProcess();
        if (pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
            return TRUE;
    }
    else
    {
        LogPrintf(0x2000000, pszInitLog);
        pJob->ReturnToPool();
    }
    return FALSE;
}

// The end of a failed add: the record back to its owner table (asserted without one).
void SiegeFortress_FreeNewRecord(CDBRecord* pRecord)
{
    CDBTable* pOwner = pRecord->GetOwner();
    if (pOwner)
        pOwner->FreeRecord(pRecord);
    else
        BSAssertFail();
}

}  // namespace

// sub_61F260
void CSiegeFortress::OnHeartBroken()
{
    if (!PostTemporalOwner(GetTopDamageGuildID()))                          // Initialize_5
        return;
    BuildWarGuilds(FALSE);                                                  // sub_61EE70
    if (!PostSiegeFinished(FALSE))                                          // Initialize_24
        LogPrintf(0x2000000, "Failed Siege Fortress Heart Broken[ApplySiegeFinished]");
    DWORD dwWorld = m_w10;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Sub5F7400(dwWorld, 5, 0);
}

// sub_61E7E0. Only the first request of the guild is removed.
void CSiegeFortress::RemoveGuildRequest(DWORD dwGuildID, BYTE byRequestType)
{
    for (RequestMap::iterator it = m_mapRequest.begin(); it != m_mapRequest.end(); ++it)
    {
        SiegeFortressRequest* pRequest = it->second;
        if (!pRequest->GetRecord())
            BSAssertFail();
        if ((DWORD)pRequest->GetRecord()->GuildID == dwGuildID)
        {
            SiegeFortressRequest::FreePtr(pRequest);                        // sub_627C10
            m_mapRequest.erase(it);
            break;
        }
    }
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
    DWORD dwFortressID = AssertedRecord(m_pRecord)->FortressID;
    BYTE byKind = SIEGE_NOTIFY_REQUEST_REMOVED;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    pMsg->WriteBytes(&byRequestType, 1);
    pGuild->BroadcastToLocalMember(pMsg, 0);
}

// Initialize_10 (0x621B00). The table vector is checked for more than 0x27 entries (else an
// assert and a NULL table). The StartDate / FinishDate setters (sub_6231D0 / sub_623160) are
// of group 1 (no dirty bit).
int CSiegeFortress::PostItemForgeAdd(const TIMESTAMP_STRUCT* pFinishDate, CGObjPC* pPC,
                                     DWORD dwItemRefID, WORD wAmount,
                                     const TIMESTAMP_STRUCT* pStartDate, DWORD dwGold, DWORD dwGP)
{
    if (!g_pShardDB)
        BSAssertFail();
    CInstanceSiegeFortressItemForge* pRecord = static_cast<CInstanceSiegeFortressItemForge*>(
        g_pShardDB->GetTable(0x27)->CreateRecord());
    if (!pRecord)
    {
        BSAssertFail();
        return 0;
    }
    const CDBTableInfo& info = CInstanceSiegeFortressItemForge::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->FortressID, AssertedRecord(m_pRecord)->FortressID,
                       0);
    DBRecord_SetColumn(pRecord, info, pRecord->ItemRefID, (int)dwItemRefID, 0);
    DBRecord_SetColumn(pRecord, info, pRecord->Amount, (short)wAmount, 2);
    DBRecord_SetColumn(pRecord, info, pRecord->StartDate, *pStartDate, 1);
    DBRecord_SetColumn(pRecord, info, pRecord->Finished, (BYTE)0, 3);
    DBRecord_SetColumn(pRecord, info, pRecord->FinishDate, *pFinishDate, 1);
    SiegeFortressItemForge* pForge = SiegeFortressItemForge::New();         // sub_627EA0
    if (pForge && pForge->SetRecord(pRecord))
    {
        __int64 nValue = ((__int64)dwGP << 32) | dwGold;
        if (SiegeFortress_PostSubRecordAdd(
                pForge, pPC, QUERY_SIEGE_ITEM_FORGE_ADD,
                (DWORD)AssertedRecord(m_pRecord)->FortressID, nValue,
                "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_ITEM_FORGE_ADD"))
            return 1;
    }
    else
    {
        BSAssertFail();
    }
    if (pForge)                                 // the block back to its pool, the record below
    {
        pForge->m_pRecord = NULL;
        PoolObject_FreePtr(pForge);
    }
    SiegeFortress_FreeNewRecord(pRecord);
    return 0;
}

// Initialize_16 (0x622120). The table vector is checked for more than 0x29 entries.
int CSiegeFortress::PostBattleRecordAdd(CGObjPC* pPC, int nKillCount, int nKilledCount)
{
    if (!g_pShardDB)
        BSAssertFail();
    CInstanceSiegeFortressBattleRecord* pRecord = static_cast<CInstanceSiegeFortressBattleRecord*>(
        g_pShardDB->GetTable(0x29)->CreateRecord());
    if (!pRecord)
    {
        BSAssertFail();
        return 0;
    }
    TIMESTAMP_STRUCT tsNow;
    GM_GetLocalTimestamp(&tsNow);
    const CDBTableInfo& info = CInstanceSiegeFortressBattleRecord::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->FortressID, AssertedRecord(m_pRecord)->FortressID,
                       0);
    DBRecord_SetColumn(pRecord, info, pRecord->CharID, (int)pPC->GetID64(), 0);   // slot 224
    DBRecord_SetColumn(pRecord, info, pRecord->KillCount, nKillCount, 2);
    DBRecord_SetColumn(pRecord, info, pRecord->KilledCount, nKilledCount, 2);
    DBRecord_SetColumn(pRecord, info, pRecord->CurRank, (BYTE)0, 3);
    DBRecord_SetColumn(pRecord, info, pRecord->RankUpDate, tsNow, 3);      // sub_621160
    SiegeFortressBattleRecord* pBattle = SiegeFortressBattleRecord::New(); // sub_6283C0
    if (pBattle && pBattle->SetRecord(pRecord))
    {
        if (SiegeFortress_PostSubRecordAdd(
                pBattle, NULL, QUERY_SIEGE_BATTLE_RECORD_ADD,
                (DWORD)AssertedRecord(m_pRecord)->FortressID, 0,
                "Initialize(): Failed To Initialize AQ_Siege::QUERY_SIEGE_BATTLE_RECORD_ADD"))
        {
            if (!pBattle->GetRecord())
                BSAssertFail();
            DWORD dwCharID = (DWORD)pBattle->GetRecord()->CharID;          // sub_61C9F0
            m_mapBattleRecord.insert(BattleRecordMap::value_type(dwCharID, pBattle));
            return 1;
        }
    }
    else
    {
        BSAssertFail();
    }
    if (pBattle)                                // the block back to its pool, the record below
    {
        pBattle->m_pRecord = NULL;
        SiegeFortressBattleRecord::FreePtr(pBattle);
    }
    SiegeFortress_FreeNewRecord(pRecord);
    return 0;
}

// sub_61F580. The next rank row comes from g_pGameReferenceData (asserted), the current one
// from GetSingleton_CGameReferenceData; both rows are checked vector accesses. ReqPKCount is
// compared unsigned.
int CSiegeFortress::AddBattleKill(CGObjPC* pPC)
{
    SiegeFortressBattleRecord* pBattle = FindBattleRecord((DWORD)pPC->GetID64());
    if (!pBattle)
        return PostBattleRecordAdd(pPC, 1, 0);
    CInstanceSiegeFortressBattleRecord* pRecord = pBattle->GetRecord();
    if (!pRecord)
        BSAssertFail();
    DBRecord_SetColumn(pRecord, CInstanceSiegeFortressBattleRecord::s_TableInfo,
                       pRecord->KillCount, pRecord->KillCount + 1, 2);
    if (!pBattle->GetRecord())
        BSAssertFail();
    BYTE byRank = pBattle->GetRecord()->CurRank;
    if (byRank >= 6)
        return PostBattleRecordUpdate(pBattle, 0);                          // Initialize_17
    CReferenceData* pRefData =
        GetSingleton_CGameReferenceData();
    BYTE byNextRank = byRank + 1;
    RefSiegeFortressBattleRank* pNext = pRefData->GetSiegeFortressBattleRank(byNextRank);
    if (!pNext)
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "Abnormal RefSeigeFortressBattleRank!! NextBattleRank : %d, PC_DB_ID : %d",
                  byRank + 1, (DWORD)pPC->GetID64());
        return 0;
    }
    if (!pBattle->GetRecord())
        BSAssertFail();
    if ((DWORD)pNext->ReqPKCount > (DWORD)pBattle->GetRecord()->KillCount)
        return 1;
    if (byRank)
    {
        RefSiegeFortressBattleRank* pCur = GetSingleton_CGameReferenceData()->GetSiegeFortressBattleRank(byRank);
        if (!pCur)
        {
            BSAssertFail();
            LogPrintf(0x2000001,
                      "Abnormal RefSeigeFortressBattleRank!! CurBattleRank : %d, PC_DB_ID : %d",
                      byRank, (DWORD)pPC->GetID64());
            return 0;
        }
        pPC->m_SkillBlock.EndBuff((DWORD)pCur->BindedSkillID);              // sub_59F0C0
    }
    // sub_46C1F0: find in the skill map +0x888, NULL for an unknown ID.
    const CReferenceData::RefSkillMap& skills =
        GetSingleton_CGameReferenceData()->m_mapSkill;
    CReferenceData::RefSkillMap::const_iterator itSkill = skills.find(pNext->BindedSkillID);
    const RefSkill* pSkill =
        itSkill == skills.end() ? NULL : itSkill->second;
    if (!pSkill)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Can't engage buff skill of new rank!! Not exist RefSkill : %d",
                  pNext->BindedSkillID);
        return 0;
    }
    if (!pPC->m_SkillBlock.UseSkill(pSkill, 0, 0))                          // sub_59B8D0
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "Failed to engage buff skill of Next Battle Rank!! Skill ID :  %d, Next "
                  "Battle Rank : %d",
                  pNext->BindedSkillID, byRank + 1);
        return 0;
    }
    pBattle->SetRank(byNextRank);                                           // sub_61CA70
    BYTE byKind = SIEGE_NOTIFY_BATTLE_RANK;
    if (byRank + 1 == 6)
    {
        std::string strName(pPC->GetCharName());                            // slot 59
        CMsg* pMsg = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
        BYTE byResult = 0;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byResult, 1);
        *pMsg << strName.c_str();
        pMsg->WriteBytes(&byNextRank, 1);
        if (pPC->GetAllianceID())                                           // sub_4EA630
            CallWorldSlot33(pPC->GetAllianceID(), (DWORD_PTR)pMsg);
        else
            CallWorldSlot34(pPC->GetGuildID(), (DWORD_PTR)pMsg);
    }
    else
    {
        CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_NOTIFY);
        BYTE byResult = 1;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&byNextRank, 1);
        pPC->SendMsgToPeer(pMsg);
    }
    return PostBattleRecordUpdate(pBattle, 1);
}

// sub_61F380
int CSiegeFortress::OnBattleKill(CGObjPC* pKiller)
{
    if (!pKiller)
    {
        BSAssertFail();
        return 0;
    }
    if (AddBattleKill(pKiller) != 1)
        return 0;
    pKiller->SendFortressInfoC((DWORD)AssertedRecord(m_pRecord)->FortressID); // sub_4E0750
    return 1;
}

// sub_61F3C0. A member with the killer's JID (slot 2) is skipped; the distance is the X / Z
// offset from the killer to the member.
int CSiegeFortress::CreditPartyKills(CGObjPC* pKiller)
{
    if (!pKiller)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Can't apply battle rank!! Killer is NULL!!");
        return 0;
    }
    CParty* pParty = pKiller->m_pParty;
    if (!pParty)
        return 1;
    for (PartyMemberList::iterator it = pParty->m_listMember.begin();
         it != pParty->m_listMember.end(); ++it)
    {
        sPartyMember* pMember = *it;
        if (!pMember)
        {
            BSAssertFail();
            return 0;
        }
        DWORD dwJID = pMember->m_Info.m_dwID;
        if (pKiller->GetJID() == dwJID)
            continue;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);                           // sub_485DC0
        if (!pPC || pPC->GetLifeState() != 1)
            continue;
        GOBJ_POSITION posMember;
        GOBJ_POSITION posKiller;
        DWORD dwWorld = *(DWORD*)pPC->GetWorldID(&posMember);
        if (*(DWORD*)pKiller->GetWorldID(&posKiller) != dwWorld)
            continue;
        Vector3 vMember = GObj_Cast(pPC)->GetPlace().pos;
        Vector3 vKiller = GObj_Cast(pKiller)->GetPlace().pos;
        WORD wMemberRegion;
        WORD wKillerRegion;
        const WORD* pMemberRegion = GObj_Cast(pPC)->GetRegionID(&wMemberRegion);
        const WORD* pKillerRegion = GObj_Cast(pKiller)->GetRegionID(&wKillerRegion);
        Vector3 vOffset;
        RegionID::GetOffsetXZ(&vOffset, &vKiller, &vMember, pKillerRegion, pMemberRegion);
        if (vOffset.Length() <= 1000.0 && AddBattleKill(pPC) == 1)
            pPC->SendFortressInfoC(GetFortressID());
    }
    return 1;
}

// sub_61F2D0
int CSiegeFortress::OnBattleDeath(CGObjPC* pVictim, CGObjPC* pKiller)
{
    SiegeFortressBattleRecord* pBattle = FindBattleRecord((DWORD)pVictim->GetID64());
    if (pBattle)
    {
        CInstanceSiegeFortressBattleRecord* pRecord = pBattle->GetRecord();
        if (!pRecord)
            BSAssertFail();
        DBRecord_SetColumn(pRecord, CInstanceSiegeFortressBattleRecord::s_TableInfo,
                           pRecord->KilledCount, pRecord->KilledCount + 1, 2);
        PostBattleRecordUpdate(pBattle, 0);
    }
    else
    {
        PostBattleRecordAdd(pVictim, 0, 1);
    }
    pVictim->SendFortressInfoC((DWORD)AssertedRecord(m_pRecord)->FortressID);
    OnBattleKill(pKiller);
    return CreditPartyKills(pKiller);
}

// ---------------------------------------------------------------------------------------------
// Chunk 109: the answers of the AQ_Siege jobs (sub_623280, sub_626180, sub_6232C0)

namespace
{

const WORD MSG_SIEGE_ANSWER = 0xB05E;

// The answer {kind, result, WORD value} of a siege job to the player (the packet is not checked
// for NULL, as in the binary where it is not).
void SiegeQuery_SendResult(CGObjPC* pPC, BYTE byKind, BYTE byResult, WORD wValue)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&wValue, 2);
    pPC->SendMsgToPeer(pMsg);
}

// The same for the answers that check the packet for NULL.
void SiegeQuery_SendResultChecked(CGObjPC* pPC, BYTE byKind, BYTE byResult, WORD wValue)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
    if (!pMsg)
        return;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&wValue, 2);
    pPC->SendMsgToPeer(pMsg);
}

// The failure answer {kind, 2, WORD 2} to the player of the job; nothing without one.
void SiegeQuery_SendFailure(AQ_Siege* pJob, BYTE byKind)
{
    CGObjPC* pPC = pJob->GetPlayer();                                       // sub_457A10
    if (pPC)
        SiegeQuery_SendResult(pPC, byKind, 2, 2);
}

// The forge answers name the second forge kind for items of the TypeID 3-3-3-2 (TypeID_Is3_3_3
// and bits 11 .. 15 equal to 2); the item reference is not checked for NULL.
BYTE SiegeQuery_ForgeKind(const RefObjCommonRow* pRef, BYTE byKind, BYTE byTypeKind)
{
    WORD wTypeID = pRef->TypeID;
    if (TypeID_Is3_3_3(&wTypeID) && (wTypeID & 0xF800) == 0x1000)
        return byTypeKind;
    return byKind;
}

const RefObjCommonRow* SiegeQuery_FindItemRef(DWORD dwRefItemID)
{
    return GetSingleton_CGameReferenceData()->FindRefObj(
        (int)dwRefItemID);
}

// The CharID of the player (slot 224), 0 without one.
DWORD SiegeQuery_CharID(CGObjPC* pPC)
{
    return pPC ? (DWORD)pPC->GetID64() : 0;
}

// The getters of the sub records the answers use (the folded record getters sub_627B80 /
// sub_61C9F0 / sub_61CA10 / sub_61C9D0: the record asserted, then read).
template <class TSub>
inline DWORD SiegeSub_GetFortressID(TSub* pSub)
{
    if (!pSub->m_pRecord)
        BSAssertFail();
    return (DWORD)pSub->GetRecord()->FortressID;
}

// The folded record getters at +0x1C / +0x20 (sub_61C9F0 / sub_61CA10 / sub_61C9D0) on the sub
// records: the request's GuildID, the forge's ItemRefID and Amount, the battle record's CharID.
DWORD SiegeRequest_GetGuildID(SiegeFortressRequest* pRequest)
{
    if (!pRequest->m_pRecord)
        BSAssertFail();
    return (DWORD)pRequest->GetRecord()->GuildID;
}

DWORD SiegeForge_GetItemRefID(SiegeFortressItemForge* pForge)
{
    if (!pForge->m_pRecord)
        BSAssertFail();
    return (DWORD)pForge->GetRecord()->ItemRefID;
}

WORD SiegeForge_GetAmount(SiegeFortressItemForge* pForge)
{
    if (!pForge->m_pRecord)
        BSAssertFail();
    return (WORD)pForge->GetRecord()->Amount;
}

DWORD SiegeBattle_GetCharID(SiegeFortressBattleRecord* pBattle)
{
    if (!pBattle->m_pRecord)
        BSAssertFail();
    return (DWORD)pBattle->GetRecord()->CharID;
}

// The shard message 0x385F of an answer (CMsg from the network layer).
CMsg* SiegeQuery_AllocShardMsg()
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SIEGE_NOTIFY);
    return pMsg;
}

// REQUEST_ADD / REQUEST_REMOVE: {kind, FortressID, GuildID, RequestType} to the shard manager
// (12 / 13; the packet is not checked).
void SiegeQuery_SendRequestToShard(SiegeFortressRequest* pRequest, BYTE byKind,
                                   DWORD dwFortressID)
{
    CMsg* pMsg = SiegeQuery_AllocShardMsg();
    BYTE byType = pRequest->GetRequestType();                               // sub_61C9D0
    DWORD dwGuildID = SiegeRequest_GetGuildID(pRequest);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwFortressID, 4);
    pMsg->WriteBytes(&dwGuildID, 4);
    pMsg->WriteBytes(&byType, 1);
    CMainProcess::SendToShardManager(pMsg);
}

}  // namespace

// sub_623280
void CSiegeFortress::OnQueryDone(AQ_Siege* pJob, BOOL bSuccess)
{
    if (!pJob)
        BSAssertFail();
    if (bSuccess == 1)
        OnQuerySucceeded(pJob);
    else
        OnQueryFailed(pJob);
}

// sub_626180. The "Failed, ret" logs print the procedure's return value (m_nResult).
void CSiegeFortress::OnQueryFailed(AQ_Siege* pJob)
{
    switch (pJob->m_nKind)
    {
    case QUERY_SIEGE_TAX_RATIO:
        SiegeQuery_SendFailure(pJob, 1);
        return;
    case QUERY_SIEGE_TAX_ACCUMULATE:
        LogPrintf(0x2000001,
                  "SIEGE_FORTRESS_TAX_ACCUMULATE: FAILED TO UPDATE TAX ACCUMULAT: FortressID: %d",
                  GetFortressID());
        return;
    case QUERY_SIEGE_TAX_COLLECT:
        LogPrintf(0x1000000, "AQ_Siege::QUERY_SIEGE_TAX_COLLECT Failed, ret: %d", pJob->m_nResult);
        SiegeQuery_SendFailure(pJob, 2);
        return;
    case QUERY_SIEGE_HIRED_NPC:
        LogPrintf(0x1000000, "AQ_Siege::QUERY_SIEGE_HIRED_NPC Failed, ret: %d", pJob->m_nResult);
        SiegeQuery_SendFailure(pJob, 4);
        return;
    case QUERY_SIEGE_TEMPORAL_OWNER:
        LogPrintf(0x2000000,
                  "AQ_Siege::QUERY_SIEGE_TEMPORAL_OWNER Failed! FortressID: %d, "
                  "TemporalOwnerGuildID: %d",
                  GetFortressID(), (DWORD)pJob->m_nValue);
        UpdateTempGuildID(0);
        return;
    case QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION:
        m_str.clear();
        SiegeQuery_SendFailure(pJob, 26);
        BSAssertFail();
        return;
    case QUERY_SIEGE_6:
        SiegeQuery_SendFailure(pJob, 28);
        BSAssertFail();
        return;
    case QUERY_SIEGE_7:
        LogPrintf(0x2000001, "AQ_Siege[%d] Failed. FortressID[%d]", 7, GetFortressID());
        BSAssertFail();
        return;
    case QUERY_SIEGE_8:
        SiegeQuery_SendFailure(pJob, 31);
        BSAssertFail();
        return;
    case QUERY_SIEGE_9:
        SiegeQuery_SendFailure(pJob, 29);
        BSAssertFail();
        return;
    case QUERY_SIEGE_REQUEST_ADD:
    {
        SiegeFortressRequest* pRequest = (SiegeFortressRequest*)pJob->m_pSubject;
        if (!pRequest)
            BSAssertFail();
        SiegeFortressRequest::FreePtr(pRequest);
        LogPrintf(0x1000000, "AQ_Siege::QUERY_SIEGE_REQUEST_ADD Failed, ret: %d",
                  pJob->m_nResult);
        SiegeQuery_SendFailure(pJob, 7);
        return;
    }
    case QUERY_SIEGE_REQUEST_REMOVE:
        SiegeQuery_SendFailure(pJob, 8);
        return;
    case QUERY_SIEGE_ITEM_FORGE_ADD:
    {
        SiegeFortressItemForge* pForge = (SiegeFortressItemForge*)pJob->m_pSubject;
        if (!pForge)
            BSAssertFail();
        SiegeFortressItemForge::FreePtr(pForge);
        SiegeQuery_SendFailure(pJob, 14);
        return;
    }
    case QUERY_SIEGE_ITEM_FORGE_REMOVE:
        SiegeQuery_SendFailure(pJob, 15);
        return;
    case QUERY_SIEGE_ITEM_FORGE_UPDATE:
        LogPrintf(0x2000000,
                  "SIEGE_FORTRESS_ITEM_FORGE: FAILED TO UPDATE ITEM FORGE STATE: FortressID: %d",
                  GetFortressID());
        return;
    case QUERY_SIEGE_ITEM_FORGE_COLLECT:
    {
        SiegeFortressItemForge* pForge = (SiegeFortressItemForge*)pJob->m_pSubject;
        if (!pForge)
            BSAssertFail();
        BYTE byKind = 16;
        if (!pForge->m_pRecord)
            BSAssertFail();
        const RefObjCommonRow* pRef =
            SiegeQuery_FindItemRef((DWORD)pForge->GetRecord()->ItemRefID); // sub_61C9F0
        if (pRef)
            byKind = SiegeQuery_ForgeKind(pRef, 16, 20);
        LogPrintf(0x1000000, "AQ_Siege::QUERY_SIEGE_ITEM_FORGE_COLLECT Failed, ret: %d",
                  pJob->m_nResult);
        SiegeQuery_SendFailure(pJob, byKind);
        return;
    }
    case QUERY_SIEGE_OBJECT_ADD:
    {
        SiegeFortressObject* pObject = (SiegeFortressObject*)pJob->m_pSubject;
        if (!pObject)
            BSAssertFail();
        SiegeFortressObject::Free(pObject);                                 // sub_4CCD40
        return;
    }
    case QUERY_SIEGE_OBJECT_REMOVE:
        SiegeQuery_SendFailure(pJob, 22);
        return;
    case QUERY_SIEGE_STRUCT_ADD:
    {
        SiegeFortressStruct* pStruct = (SiegeFortressStruct*)pJob->m_pSubject;
        if (!pStruct)
            BSAssertFail();
        SiegeFortressStruct::Free(pStruct);                                 // sub_4CED80
        LogPrintf(0x1000000, "AQ_Siege::QUERY_SIEGE_STRUCT_ADD Failed, ret: %d",
                  pJob->m_nResult);
        SiegeQuery_SendFailure(pJob, 10);
        return;
    }
    case QUERY_SIEGE_STRUCT_UPDATE:
        if (pJob->m_nValue == 21)
            SiegeQuery_SendFailure(pJob, 21);
        else if (pJob->m_nValue == 12)
            SiegeQuery_SendFailure(pJob, 12);
        return;
    case QUERY_SIEGE_STRUCT_REMOVE:
        SiegeQuery_SendFailure(pJob, 23);
        return;
    case QUERY_SIEGE_STRUCT_UPGRADE:
    {
        SiegeFortressStruct* pStruct = (SiegeFortressStruct*)pJob->m_pSubject;
        if (!pStruct)
            BSAssertFail();
        SiegeFortressStruct::Free(pStruct);
        SiegeQuery_SendFailure(pJob, 11);
        return;
    }
    case QUERY_SIEGE_BATTLE_RECORD_ADD:
    {
        // A battle record missing from the map is asserted and not erased.
        SiegeFortressBattleRecord* pBattle = (SiegeFortressBattleRecord*)pJob->m_pSubject;
        if (!pBattle)
            BSAssertFail();
        if (!pBattle->m_pRecord)
            BSAssertFail();
        BattleRecordMap::iterator it = m_mapBattleRecord.find(
            (DWORD)pBattle->GetRecord()->CharID);                           // sub_61C9F0
        if (it == m_mapBattleRecord.end())
            BSAssertFail();
        else
            m_mapBattleRecord.erase(it);
        SiegeFortressBattleRecord::FreePtr(pBattle);
        return;
    }
    case QUERY_SIEGE_STONE_STATE_ADD:
    {
        SiegeFortressStoneState* pStoneState = (SiegeFortressStoneState*)pJob->m_pSubject;
        if (!pStoneState)
            BSAssertFail();
        for (StoneStateList::iterator it = m_listStoneState.begin();
             it != m_listStoneState.end(); ++it)
        {
            if (*it == pStoneState)
            {
                m_listStoneState.erase(it);
                break;
            }
        }
        SiegeFortressStoneState::FreePtr(pStoneState);
        return;
    }
    case QUERY_SIEGE_OBJECT_UPDATE:
    case QUERY_SIEGE_24:
    case QUERY_SIEGE_BATTLE_RECORD_UPDATE:
    case QUERY_SIEGE_27:
    case QUERY_SIEGE_STONE_STATE_UPDATE:
    case QUERY_SIEGE_TEMP_FINISHED:
    case QUERY_SIEGE_FINISHED:
        return;
    default:
        BSAssertFail();
        return;
    }
}

namespace
{

// The spawn of OBJECT_ADD / STRUCT_ADD / STRUCT_UPGRADE (CGameWorldMgr::SpawnMonster with no AI,
// the angle, the character data of the new record and Except_0 of the reference as a float).
void* SiegeQuery_Spawn(GOBJ_PLACE* pPlace, DWORD dwWorldLayer, const RefObjChar* pRef,
                       float fAngle, CharData* pData)
{
    float fExcept = (float)(DWORD)pRef->Except[0].Value;
    return GetSingleton_CGameWorldMgr()->SpawnMonster(pPlace, dwWorldLayer, 0,
                                                       (const BYTE*)pRef, 0, 0, fAngle, 0.0f, 0,
                                                       (INT_PTR)pData, 0, fExcept, 1);
}

// The structure record of STRUCT_ADD / STRUCT_UPGRADE (table 0x2A): FortressID (group 2),
// OwnerGuildID, RefEventStructID, RefObjID, HP (group 3), State, MakeDate.
void SiegeQuery_FillStructRecord(CInstanceSiegeFortressStruct* pRecord, DWORD dwFortressID,
                                 const SiegeFortressStruct* pBlock)
{
    const CDBTableInfo& info = CInstanceSiegeFortressStruct::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->FortressID, (int)dwFortressID, 2); // sub_627900
    pRecord->SetOwnerGuildIDColumn((int)pBlock->dwOwnerGuildID);                  // sub_6278D0
    DBRecord_SetColumn(pRecord, info, pRecord->RefEventStructID,
                       (int)pBlock->dwRefEventStructID, 0);                       // sub_6278B0
    pRecord->SetRefObjIDColumn((int)pBlock->dwRefObjID);                          // sub_627890
    DBRecord_SetColumn(pRecord, info, pRecord->HP, pBlock->nHP, 3);               // 0x627860
    pRecord->SetStateColumn((short)pBlock->wState);                               // sub_4D17F0
    pRecord->SetMakeDateColumn(pBlock->MakeDate);                                 // sub_6277E0
}

}  // namespace

// The structure part of STRUCT_ADD / STRUCT_UPGRADE (inlined twice in sub_6232C0): the reference
// object and the spot of the block (asserted without one), the place of the spot's event zone
// (pszPosLog when it has no cell), the record and the structure; the structure joins m_mapStruct
// by its RefEventStructID. The block goes back to its pool on every failure (and the record to
// its table when the spawn fails). NULL on failure.
CGObjSiegeStruct* CSiegeFortress::SpawnQueryStruct(SiegeFortressStruct*& pBlock,
                                                   DWORD dwWorldLayer, const char* pszPosLog,
                                                   CharData* pData)
{
    const RefObjChar* pRef = (const RefObjChar*)SiegeQuery_FindItemRef(pBlock->dwRefObjID);
    const BYTE* pSpot = NULL;
    if (pRef)
        pSpot = GetSingleton_CGameReferenceData()->Find0D0(pBlock->dwRefEventStructID);      // sub_425CD0
    if (!pRef || !pSpot)
    {
        BSAssertFail();
        SiegeFortressStruct::Free(pBlock);
        return NULL;
    }
    // The event zone of the spot entry (+0xDC; region WORD +0x0C, position +0x10, angle +0x1C),
    // read by offset like CSiegeFortressCommon::SpawnObjects.
    const SNavCallBack* pZone =
        (const SNavCallBack*)((const RefTeleportLinkedEvent*)pSpot)->dwDC;
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.w0A = 0;
    place.wRegionID = pZone->m_wRegionID;
    place.pos = *(const Vector3*)&pZone->m_fX;
    if (!g_pRegionManager->ResolveCell(&place, NULL))
    {
        LogPrintf(0x2000000, pszPosLog, place.wRegionID, (double)place.pos.x,
                  (double)place.pos.y, (double)place.pos.z);
        SiegeFortressStruct::Free(pBlock);
        return NULL;
    }
    CInstanceSiegeFortressStruct* pRecord = static_cast<CInstanceSiegeFortressStruct*>(
        GetSingleton_CShardDB()->GetTable(0x2A)->CreateRecord());
    if (!pRecord)
    {
        BSAssertFail();
        SiegeFortressStruct::Free(pBlock);
        return NULL;
    }
    SiegeQuery_FillStructRecord(pRecord, GetFortressID(), pBlock);
    pData->m_pRecord = pRecord;
    CGObjSiegeStruct* pStruct = (CGObjSiegeStruct*)SiegeQuery_Spawn(
        &place, dwWorldLayer, pRef, pZone->m_fRadius, pData);
    if (!pStruct)
    {
        BSAssertFail();
        SiegeFortressStruct::Free(pBlock);
        pRecord->GetOwner()->FreeRecord(pRecord);
        return NULL;
    }
    m_mapStruct.insert(StructMap::value_type(pBlock->dwRefEventStructID, pStruct));
    return pStruct;
}

// sub_6232C0. The packets to the player (0xB05E) are not checked for NULL unless noted; the
// structure answers notify the fortress world (CGameWorldMgr::Sub5F8890, slot 37).
void CSiegeFortress::OnQuerySucceeded(AQ_Siege* pJob)
{
    if (!pJob)
        BSAssertFail();
    switch (pJob->m_nKind)
    {
    case QUERY_SIEGE_TAX_RATIO:
    {
        DWORD dwRatio = (WORD)pJob->m_nValue;
        WORD wBefore = GetTaxRatio();
        UpdateTaxRatio((short)dwRatio);
        CGObjPC* pPC = pJob->GetPlayer();
        DWORD dwCharID = 0;
        if (pPC)
        {
            SiegeQuery_SendResult(pPC, 1, 1, (WORD)dwRatio);
            dwCharID = (DWORD)pPC->GetID64();
        }
        CMsg* pMsg = SiegeQuery_AllocShardMsg();
        DWORD dwFortressID = GetFortressID();
        BYTE byKind = 7;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwFortressID, 4);
        pMsg->WriteBytes(&dwRatio, 2);
        CMainProcess::SendToShardManager(pMsg);
        char szBuffer[0x400];
        sprintf_s(szBuffer, 0x400, "Before Tax:[%d], After Tax:[%d]", (int)(short)wBefore,
                  (int)(short)dwRatio);
        GetSingleton_CLogBuilder()->LogCharByID(szBuffer, dwCharID, 0xE7, 0, 0);
        return;
    }
    case QUERY_SIEGE_TAX_COLLECT:
    {
        __int64 nAmount = pJob->m_nValue;
        AddTaxIncome(-nAmount);
        Save(1);
        LogPrintf(0x2000001, "After QUERY_SIEGE_TAX_COLLECT :: CurrentTax = %I64d", GetTax());
        CGObjPC* pPC = pJob->GetPlayer();
        DWORD dwCharID = 0;
        if (pPC)
        {
            pPC->OffsetGold(nAmount, 0x10, 1, 0);                           // slot 91
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byKind = 2;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&nAmount, 8);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
        }
        char szBuffer[0x400];
        sprintf_s(szBuffer, 0x400, "%I64d", nAmount);
        GetSingleton_CLogBuilder()->LogCharByID(szBuffer, dwCharID, 0xE8, 0, 0);
        return;
    }
    case QUERY_SIEGE_HIRED_NPC:
    {
        BYTE byHired = (BYTE)pJob->m_nValue;
        BYTE byOld = GetNPCHired();
        UpdateNPCHired(byHired);
        if (GetSingleton_CGuildManager()->SendGatheredSPChange(2, GetGuildID(), pJob->m_dwJID,
                                                               -3000) != 1)
            break;
        CGObjPC* pPC = pJob->GetPlayer();
        DWORD dwCharID = 0;
        if (pPC)
        {
            pPC->OffsetGold(-30000, 0x12, 1, 0);
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byKind = 4;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&byHired, 1);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
            CMsg* pNotify = GameMsg_Alloc(MSG_SIEGE_NOTIFY);
            BYTE byNPCHired = GetNPCHired();
            DWORD dwFortressID = GetFortressID();
            BYTE byNotify = 18;
            pNotify->WriteBytes(&byNotify, 1);
            pNotify->WriteBytes(&dwFortressID, 4);
            pNotify->WriteBytes(&byNPCHired, 1);
            CallWorldSlot34(pPC->GetGuildID(), (DWORD_PTR)pNotify);  // sub_61D190
        }
        GetSingleton_CLogBuilder()->LogCharByID(NULL, dwCharID, 0xE9, (DWORD)(byOld ^ byHired), 0);
        return;
    }
    case QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION:
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        if (!pMsg)
            return;
        pMsg->SetOpcode(MSG_SIEGE_NOTIFY);
        DWORD dwCharID = pJob->m_dwCharID;
        DWORD dwFortressID = GetFortressID();
        BYTE byKind = 26;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwFortressID, 4);
        pMsg->WriteBytes(&dwCharID, 4);
        *pMsg << m_str.c_str();
        CMainProcess::SendToShardManager(pMsg);
        return;
    }
    case QUERY_SIEGE_6:
    {
        // The bless buff of the fortress: the GP of the guild, then the gold and the buff.
        CGObjPC* pPC = pJob->GetPlayer();
        if (!pPC)
            break;
        DWORD dwBlessID = (DWORD)pJob->m_nValue;
        RefSiegeBlessBuffData* pBless = GetSingleton_CGameReferenceData()->FindSiegeBlessBuff(dwBlessID);
        if (!pBless)
        {
            SiegeQuery_SendResultChecked(pPC, 28, 2, 0x2840);
            LogPrintf(0x2000001,
                      "QUERY_SIEGE_ENGAGE_BLESS_BUFF_SUCCEEDED. Not found RefBless[%d]", dwBlessID);
            break;
        }
        // sub_46C1F0: find in the skill map +0x888, NULL for an unknown ID.
        const CReferenceData::RefSkillMap& skills =
            GetSingleton_CGameReferenceData()->m_mapSkill;
        CReferenceData::RefSkillMap::const_iterator itSkill = skills.find(pBless->RefBlessBuffID);
        const RefSkill* pSkill =
            itSkill == skills.end() ? NULL : itSkill->second;
        if (!pPC->m_Block1F40.IsSkillReady(pSkill, 0, 1))                   // sub_64C1A0
        {
            SiegeQuery_SendResultChecked(pPC, 28, 2, 0x284A);
            return;
        }
        if (!pPC->m_SkillBlock.CanApplyBuff(pSkill, pPC))                   // sub_59D870
        {
            pPC->SendError(0xB070, 0x300C);
            return;
        }
        WORD wResult = GetSingleton_CGuildManager()->SendGatheredSPChange(
            0, pPC->GetGuildID(), pJob->m_dwJID, -pBless->NeedGP);
        if (wResult != 1)
        {
            SiegeQuery_SendResultChecked(pPC, 28, 2, 0x2841);
            LogPrintf(0x2000001,
                      "QUERY_SIEGE_ENGAGE_BLESS_BUFF_SUCCEEDED. Failed to consume GP. "
                      "ErrorCode[%d], BlessID[%d], GuildID[%d], CharID[%d]",
                      (DWORD)wResult, dwBlessID, GetGuildID(), pJob->m_dwCharID);
            break;
        }
        pPC->OffsetGold(-pBless->NeedGold, 0x2E, 1, 0);
        if (!pPC->m_SkillBlock.UseSkill(pSkill, 0, 0))                      // sub_59B8D0
        {
            CGuild::SendShardGuildJob45(pPC->GetGuildID(), (DWORD)pBless->NeedGP); // sub_5C7A20
            pPC->OffsetGold(pBless->NeedGold, 0x2F, 1, 0);
            SiegeQuery_SendResultChecked(pPC, 28, 2, 0x2841);
            return;
        }
        pPC->m_Block1F40.StartSkillCoolTime(pSkill);                        // sub_64C700
        CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
        if (pMsg)
        {
            BYTE byKind = 28;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pPC->SendMsgToPeer(pMsg);
        }
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwCharID, 0xF1, dwBlessID, 0);
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), NULL, 10, pJob->m_dwCharID,
                                                     dwBlessID, 0);
        return;
    }
    case QUERY_SIEGE_7:
        if (!m_pRecord)
            break;
        GM_GetLocalTimestamp(&m_pRecord->CreatedDungeonTime);
        return;
    case QUERY_SIEGE_8:
    {
        // The entry into the siege dungeon: the costs of the dungeon row, then the wicket of the
        // open dungeon (m_Dungeon.m_dw04) lets the player in.
        CGObjPC* pPC = pJob->GetPlayer();
        if (!pPC)
            break;
        CGuild* pGuild = pPC->m_pGuildMember;
        if (!pGuild)
        {
            SiegeQuery_SendResultChecked(pPC, 31, 2, 0x280B);
            return;
        }
        RefSiegeDungeonData* pDungeon = GetSingleton_CGameReferenceData()->FindSiegeDungeon(GetFortressID());
        if (!pDungeon)
        {
            SiegeQuery_SendResultChecked(pPC, 31, 2, 0x2842);
            return;
        }
        if (pDungeon->EntryGold > pPC->GetPCRecord()->RemainGold)
        {
            SiegeQuery_SendResultChecked(pPC, 31, 2, 0x280F);
            return;
        }
        if (pDungeon->EntryGP > pGuild->m_pRecord->GatheredSP)
        {
            SiegeQuery_SendResultChecked(pPC, 31, 2, 0x280E);
            return;
        }
        DWORD dwWorldKey = m_Dungeon.m_dw04;
        CWicket* pWicket = (CWicket*)GetSingleton_CGameWorldMgr()->Sub5F8F90(&dwWorldKey);
        if (!pWicket)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            if (pMsg)
            {
                BYTE byKind = 31;
                BYTE byResult = 2;
                WORD wError = 2;
                pMsg->WriteBytes(&byKind, 1);
                pMsg->WriteBytes(&byResult, 1);
                pMsg->WriteBytes(&wError, 2);
                pPC->SendMsgToPeer(pMsg);
            }
            break;
        }
        if (pDungeon->EntryGP &&
            GetSingleton_CGuildManager()->SendGatheredSPChange(
                7, pPC->GetGuildID(), pJob->m_dwJID, -pDungeon->EntryGP) != 1)
        {
            SiegeQuery_SendResultChecked(pPC, 31, 2, 0x2846);
            return;
        }
        if (pDungeon->EntryGold)
            pPC->OffsetGold(-pDungeon->EntryGold, 0x30, 1, 0);
        pPC->SaveCurPosAsLastTelPosition();                                 // slot 153
        if (pWicket->EnterInstance(pPC, 1))                                 // slot 9
        {
            ++m_Dungeon.m_by41;
            GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), NULL, 14,
                                                         pJob->m_dwCharID, 0, 0);
            return;
        }
        if (pDungeon->EntryGP)
            CGuild::SendShardGuildJob45(pPC->GetGuildID(), (DWORD)pDungeon->EntryGP);
        if (pDungeon->EntryGold)
            pPC->OffsetGold(pDungeon->EntryGold, 0x31, 1, 0);
        CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
        if (!pMsg)
            break;
        BYTE byKind = 31;
        BYTE byResult = 2;
        WORD wError = 0x2846;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&wError, 2);
        pPC->SendMsgToPeer(pMsg);
        break;
    }
    case QUERY_SIEGE_REQUEST_ADD:
    {
        SiegeFortressRequest* pRequest = (SiegeFortressRequest*)pJob->m_pSubject;
        if (!pRequest)
            BSAssertFail();
        m_mapRequest.insert(RequestMap::value_type(
            SiegeRequest_GetGuildID(pRequest), pRequest));                // sub_620680
        DWORD dwCharID = 0;
        std::string strGuildName;
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            if (!(BYTE)pJob->m_nValue)
                pPC->OffsetGold(-(__int64)(DWORD)GetRef()->RequestFee, 5, 1, 0);
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byType = pRequest->GetRequestType();
            DWORD dwFortressID = GetFortressID();
            BYTE byKind = 7;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&dwFortressID, 4);
            pMsg->WriteBytes(&byType, 1);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
            pPC->GetGuildName(&strGuildName);                               // slot 94
        }
        SiegeQuery_SendRequestToShard(pRequest, 12, GetFortressID());
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strGuildName.c_str(), 9,
                                                     dwCharID, pRequest->GetRequestType(), 0);
        return;
    }
    case QUERY_SIEGE_REQUEST_REMOVE:
    {
        SiegeFortressRequest* pRequest = (SiegeFortressRequest*)pJob->m_pSubject;
        if (!pRequest)
            BSAssertFail();
        DWORD dwCharID = 0;
        std::string strGuildName;
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byType = pRequest->GetRequestType();
            DWORD dwFortressID = GetFortressID();
            BYTE byKind = 8;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&dwFortressID, 4);
            pMsg->WriteBytes(&byType, 1);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
            pPC->GetGuildName(&strGuildName);
        }
        SiegeQuery_SendRequestToShard(pRequest, 13, GetFortressID());
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strGuildName.c_str(), 16,
                                                     dwCharID, pRequest->GetRequestType(), 0);
        RequestMap::iterator it = m_mapRequest.find(SiegeRequest_GetGuildID(pRequest));
        if (it != m_mapRequest.end())
            m_mapRequest.erase(it);
        SiegeFortressRequest::FreePtr(pRequest);
        return;
    }
    case QUERY_SIEGE_ITEM_FORGE_ADD:
    {
        // The value: the gold (low DWORD) and the GP (high DWORD) of the forge.
        SiegeFortressItemForge* pForge = (SiegeFortressItemForge*)pJob->m_pSubject;
        if (!pForge)
            BSAssertFail();
        m_listItemForge.push_back(pForge);                                  // sub_627010
        DWORD dwGold = (DWORD)pJob->m_nValue;
        int nGP = (int)(pJob->m_nValue >> 32);
        if (GetSingleton_CGuildManager()->SendGatheredSPChange(4, GetGuildID(), pJob->m_dwJID,
                                                               -nGP) != 1)
            break;
        CGObjPC* pPC = pJob->GetPlayer();
        if (!pPC)
            return;
        pPC->OffsetGold(-(__int64)dwGold, 0x12, 1, 0);
        const RefObjCommonRow* pRef = SiegeQuery_FindItemRef(SiegeForge_GetItemRefID(pForge));
        BYTE byKind = SiegeQuery_ForgeKind(pRef, 14, 18);
        if (!pForge->m_pRecord)
            BSAssertFail();
        TIMESTAMP_STRUCT tsStart = pForge->GetRecord()->StartDate;
        const TIMESTAMP_STRUCT* pFinish = pForge->GetFinishDate();          // sub_61CA50
        CDateTime dtStart(tsStart.year, tsStart.month, tsStart.day, tsStart.hour,
                          tsStart.minute, tsStart.second);
        CDateTime dtFinish(pFinish->year, pFinish->month, pFinish->day, pFinish->hour,
                           pFinish->minute, pFinish->second);
        __int64 nSeconds = (dtFinish - dtStart).GetTotalSeconds();          // sub_975530
        CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
        DWORD dwAmount = (WORD)SiegeForge_GetAmount(pForge);
        DWORD dwItemRefID = SiegeForge_GetItemRefID(pForge);
        DWORD dwFortressID = SiegeSub_GetFortressID(pForge);
        BYTE byResult = 1;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&dwFortressID, 4);
        pMsg->WriteBytes(&dwItemRefID, 4);
        pMsg->WriteBytes(&dwAmount, 2);
        pMsg->WriteBytes(&nSeconds, 8);
        pPC->SendMsgToPeer(pMsg);
        DWORD dwCharID = (DWORD)pPC->GetID64();
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), pRef->CodeName128.c_str(),
                                                     17, dwCharID,
                                                     (WORD)SiegeForge_GetAmount(pForge), 0);
        return;
    }
    case QUERY_SIEGE_ITEM_FORGE_REMOVE:
    {
        SiegeFortressItemForge* pForge = (SiegeFortressItemForge*)pJob->m_pSubject;
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            const RefObjCommonRow* pRef = SiegeQuery_FindItemRef(SiegeForge_GetItemRefID(pForge));
            BYTE byKind = SiegeQuery_ForgeKind(pRef, 15, 19);
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            DWORD dwItemRefID = SiegeForge_GetItemRefID(pForge);
            DWORD dwFortressID = SiegeSub_GetFortressID(pForge);
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&dwFortressID, 4);
            pMsg->WriteBytes(&dwItemRefID, 4);
            pPC->SendMsgToPeer(pMsg);
            DWORD dwCharID = (DWORD)pPC->GetID64();
            GetSingleton_CLogBuilder()->LogSiegeFortress(
                GetFortressID(), pRef->CodeName128.c_str(), 18, dwCharID, 0, 0);
        }
        RemoveItemForge(pForge);                                            // sub_62A220
        return;
    }
    case QUERY_SIEGE_ITEM_FORGE_COLLECT:
    {
        SiegeFortressItemForge* pForge = (SiegeFortressItemForge*)pJob->m_pSubject;
        if (!pJob->InsertCollectForgedItemToInventory())                    // sub_61CF10
            return;
        DWORD dwCount = pJob->m_wValue;
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            const RefObjCommonRow* pRef = SiegeQuery_FindItemRef(SiegeForge_GetItemRefID(pForge));
            if (pRef)
            {
                BYTE byKind = SiegeQuery_ForgeKind(pRef, 16, 20);
                CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
                DWORD dwItemRefID = SiegeForge_GetItemRefID(pForge);
                DWORD dwFortressID = SiegeSub_GetFortressID(pForge);
                BYTE byResult = 1;
                pMsg->WriteBytes(&byKind, 1);
                pMsg->WriteBytes(&byResult, 1);
                pMsg->WriteBytes(&dwFortressID, 4);
                pMsg->WriteBytes(&dwItemRefID, 4);
                pMsg->WriteBytes(&dwCount, 2);
                pPC->SendMsgToPeer(pMsg);
                DWORD dwCharID = (DWORD)pPC->GetID64();
                GetSingleton_CLogBuilder()->LogSiegeFortress(
                    GetFortressID(), pRef->CodeName128.c_str(), 19, dwCharID, (WORD)dwCount, 0);
            }
        }
        pForge->TakeAmount((WORD)dwCount);                                  // sub_627FF0
        if (!SiegeForge_GetAmount(pForge))
            RemoveItemForge(pForge);
        return;
    }
    case QUERY_SIEGE_OBJECT_ADD:
    {
        // The guard / barricade of the block; the new ID is the procedure's return value.
        SiegeFortressObject* pBlock = (SiegeFortressObject*)pJob->m_pSubject;
        if (!pBlock)
            BSAssertFail();
        DWORD dwWorldLayer = GameWorld_MakeKey(m_w10, 1);                   // sub_426DC0
        const RefObjChar* pRef = (const RefObjChar*)SiegeQuery_FindItemRef(pBlock->dwRefObjID);
        if (!pRef)
        {
            BSAssertFail();
            SiegeFortressObject::Free(pBlock);
            return;
        }
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.w0A = 0;
        place.wRegionID = pBlock->wRegion;
        place.pos.x = pBlock->fPosX;
        place.pos.y = pBlock->fPosY;
        place.pos.z = pBlock->fPosZ;
        if (!g_pRegionManager->ResolveCell(&place, NULL))
        {
            LogPrintf(0x2000000,
                      "invalid Add Siege Object gen position is designated! [%d, %f, %f, %f]",
                      place.wRegionID, (double)place.pos.x, (double)place.pos.y,
                      (double)place.pos.z);
            SiegeFortressObject::Free(pBlock);
            return;
        }
        CInstanceSiegeFortressObject* pRecord = static_cast<CInstanceSiegeFortressObject*>(
            GetSingleton_CShardDB()->GetTable(0x26)->CreateRecord());
        if (!pRecord)
        {
            BSAssertFail();
            SiegeFortressObject::Free(pBlock);
            return;
        }
        DWORD dwID = (DWORD)pJob->m_nResult;
        pRecord->SetFortressIDColumn((int)pBlock->dwFortressID);            // sub_6279B0
        DBRecord_SetColumn(pRecord, CInstanceSiegeFortressObject::s_TableInfo,
                           pRecord->OwnerGuildID, (int)pBlock->dwOwnerGuildID, 0); // sub_627990
        pRecord->SetIDColumn((int)dwID);                                    // sub_627970
        pRecord->SetRefObjIDColumn((int)pBlock->dwRefObjID);                // sub_627950
        pRecord->SetHPColumn(pBlock->nHP);                                  // sub_4CECA0
        pRecord->SetOwnerLevelColumn(pBlock->byOwnerLevel);                 // sub_627930
        CharData data;
        data.m_pRecord = pRecord;
        CGObjSiegeObject* pObj = (CGObjSiegeObject*)SiegeQuery_Spawn(
            &place, dwWorldLayer, pRef, pBlock->fDirection, &data);
        if (!pObj)
        {
            BSAssertFail();
            SiegeFortressObject::Free(pBlock);
            pRecord->GetOwner()->FreeRecord(pRecord);
            return;
        }
        m_mapObject.insert(ObjectMap::value_type(dwID, pObj));              // sub_534D20
        SiegeFortressObject::Free(pBlock);
        DWORD dwCharID = SiegeQuery_CharID(pJob->GetPlayer());
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), pObj->GetCodeName(), 20,
                                                     dwCharID, 0, 0);
        return;
    }
    case QUERY_SIEGE_OBJECT_REMOVE:
    {
        CGObjSiegeObject* pObj = (CGObjSiegeObject*)pJob->m_pSubject;
        if (!pObj)
            BSAssertFail();
        if (!pObj->GetSiegeObjectID())                                      // slot 400
            return;
        ObjectMap::iterator it = m_mapObject.find(pObj->GetSiegeObjectID());
        if (it != m_mapObject.end())
        {
            it->second->SetLifeState(3, 0xFF, 0.0f);                        // slot 124
            m_mapObject.erase(it);
        }
        std::string strName("unknown");
        if (pObj->m_pRecord)
            strName.assign(pObj->GetCodeName());                            // slot 58
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byKind = 22;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pPC->SendMsgToPeer(pMsg);
            DWORD dwCharID = (DWORD)pPC->GetID64();
            GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strName.c_str(), 22,
                                                         dwCharID, 0, 0);
        }
        else
        {
            GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strName.c_str(), 21,
                                                         0, 0, 0);
        }
        return;
    }
    case QUERY_SIEGE_STRUCT_ADD:
    {
        SiegeFortressStruct* pBlock = (SiegeFortressStruct*)pJob->m_pSubject;
        if (!pBlock)
            BSAssertFail();
        DWORD dwWorldLayer = GameWorld_MakeKey(m_w10, 1);
        CharData data;
        CGObjSiegeStruct* pStruct = SpawnQueryStruct(
            pBlock, dwWorldLayer,
            "invalid Add Siege Struct gen position is designated! [%d, %f, %f, %f]", &data);
        if (!pStruct)
            return;
        DWORD dwCharID = 0;
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byKind = 10;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&pBlock->dwFortressID, 4);
            pMsg->WriteBytes(&pBlock->dwRefEventStructID, 4);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
        }
        SiegeFortressStruct::Free(pBlock);
        GetSingleton_CGameWorldMgr()->Sub5F8890(dwWorldLayer);
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), pStruct->GetCodeName(), 5,
                                                     dwCharID, 0, 0);
        return;
    }
    case QUERY_SIEGE_STRUCT_UPDATE:
    {
        // The value: 21 a state change, 12 a repair (the pending gold is taken).
        CGObjSiegeStruct* pStruct = (CGObjSiegeStruct*)pJob->m_pSubject;
        if (!pStruct)
            BSAssertFail();
        if (!pStruct->IsSiegeStruct())                                      // slot 248
        {
            LogPrintf(0x2000001, "...Not SiegeStruct Pointer");
            return;
        }
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byResult = 1;
            if (pJob->m_nValue == 21)
            {
                DWORD dwState = pStruct->GetState();                        // slot 405
                DWORD dwSpotID = pStruct->GetRefEventStructID();            // slot 402
                DWORD dwFortressID = pStruct->GetFortressID();              // slot 400
                BYTE byKind = 21;
                pMsg->WriteBytes(&byKind, 1);
                pMsg->WriteBytes(&byResult, 1);
                pMsg->WriteBytes(&dwFortressID, 4);
                pMsg->WriteBytes(&dwSpotID, 4);
                pMsg->WriteBytes(&dwState, 2);
            }
            else if (pJob->m_nValue == 12)
            {
                int nHP = pStruct->GetCurHP();                              // slot 66
                DWORD dwSpotID = pStruct->GetRefEventStructID();
                DWORD dwFortressID = pStruct->GetFortressID();
                BYTE byKind = 12;
                pMsg->WriteBytes(&byKind, 1);
                pMsg->WriteBytes(&byResult, 1);
                pMsg->WriteBytes(&dwFortressID, 4);
                pMsg->WriteBytes(&dwSpotID, 4);
                pMsg->WriteBytes(&nHP, 4);
                pStruct->TakePendingGold(pPC);                              // sub_4CFD00
                DWORD dwCharID = (DWORD)pPC->GetID64();
                GetSingleton_CLogBuilder()->LogSiegeFortress(
                    GetFortressID(), pStruct->GetCodeName(), 7, dwCharID, 0, 0);
            }
            else
            {
                // BUG(GS-3372): another value is asserted and the empty packet is sent anyway.
                BSAssertFail();
            }
            pPC->SendMsgToPeer(pMsg);
        }
        if (pStruct->GetState() & 1)
        {
            if (pStruct->IsSiegeStructType2())                              // slot 250
            {
                if (!CountType2StructsStateBit0Clear())                     // sub_62A6B0
                {
                    m_dw0C = 0;
                    CallWorldSlot10Kind4();                                 // sub_61F230
                }
            }
            else if (pStruct->IsSiegeStructType1())                         // slot 249
            {
                OnHeartBroken();                                            // sub_61F260
            }
            GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), pStruct->GetCodeName(),
                                                         8, 0, 0, 0);
        }
        return;
    }
    case QUERY_SIEGE_STRUCT_REMOVE:
    {
        CGObjSiegeStruct* pStruct = (CGObjSiegeStruct*)pJob->m_pSubject;
        if (!pStruct)
            BSAssertFail();
        DWORD dwValue = 0;
        StructMap::iterator it = m_mapStruct.find(pStruct->GetRefEventStructID());
        if (it != m_mapStruct.end())
        {
            CGObjSiegeStruct* pOld = it->second;
            if (pOld->IsSiegeStruct())
                dwValue = pOld->GetRefEventStructID();
            pOld->SetLifeState(3, 0xFF, 0.0f);
            m_mapStruct.erase(it);
        }
        DWORD dwCharID = 0;
        CGObjPC* pPC = pJob->GetPlayer();
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byKind = 23;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&dwValue, 4);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
        }
        GetSingleton_CGameWorldMgr()->Sub5F8890(GameWorld_MakeKey(m_w10, 0));
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), pStruct->GetCodeName(), 8,
                                                     dwCharID, 0, 0);
        return;
    }
    case QUERY_SIEGE_STRUCT_UPGRADE:
    {
        // The old structure of the spot is paid for (the GP Except_1 and the gold Except_0 of
        // its reference) and removed, then the upgrade is built like STRUCT_ADD.
        SiegeFortressStruct* pBlock = (SiegeFortressStruct*)pJob->m_pSubject;
        if (!pBlock)
            BSAssertFail();
        BYTE byValue = (BYTE)pJob->m_nValue;
        CGObjPC* pPC = pJob->GetPlayer();
        StructMap::iterator it = m_mapStruct.find(pBlock->dwRefEventStructID);
        if (it != m_mapStruct.end())
        {
            CGObjSiegeStruct* pOld = it->second;
            const RefObjChar* pOldRef = (const RefObjChar*)pOld->m_pRecord->m_pRefObj;
            if (pOldRef)
            {
                if (GetSingleton_CGuildManager()->SendGatheredSPChange(
                        1, GetGuildID(), pJob->m_dwJID, -pOldRef->Except[1].Value) != 1)
                {
                    BSAssertFail();
                    return;
                }
                if (pPC)
                    pPC->OffsetGold(-(__int64)(DWORD)pOldRef->Except[0].Value, 0x29, 1, 0);
            }
            pOld->SetLifeState(3, 0xFF, 0.0f);
            m_mapStruct.erase(it);
        }
        DWORD dwWorldLayer = GameWorld_MakeKey(m_w10, 1);
        CharData data;
        CGObjSiegeStruct* pStruct = SpawnQueryStruct(
            pBlock, dwWorldLayer,
            "invalid Upgrade Siege Struct gen position is designated! [%d, %f, %f, %f]", &data);
        if (!pStruct)
            return;
        DWORD dwCharID = 0;
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_SIEGE_ANSWER);
            BYTE byKind = 11;
            BYTE byResult = 1;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&byResult, 1);
            pMsg->WriteBytes(&pBlock->dwFortressID, 4);
            pMsg->WriteBytes(&pBlock->dwRefEventStructID, 4);
            pMsg->WriteBytes(&byValue, 1);
            pPC->SendMsgToPeer(pMsg);
            dwCharID = (DWORD)pPC->GetID64();
        }
        SiegeFortressStruct::Free(pBlock);
        GetSingleton_CGameWorldMgr()->Sub5F8890(dwWorldLayer);
        BYTE byOperation = 6;
        if ((pStruct->IsSiegeStructType5() && pStruct->GetLevel() == 1) ||   // slots 253, 73
            (pStruct->IsSiegeStructType4() && pStruct->GetLevel() == 1))     // slot 252
            byOperation = 5;
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), pStruct->GetCodeName(),
                                                     byOperation, dwCharID, 0, 0);
        return;
    }
    case QUERY_SIEGE_24:
    {
        // The removal of a battle record; one missing from the map is asserted and not erased.
        SiegeFortressBattleRecord* pBattle = (SiegeFortressBattleRecord*)pJob->m_pSubject;
        if (!pBattle)
            BSAssertFail();
        BattleRecordMap::iterator it =
            m_mapBattleRecord.find(SiegeBattle_GetCharID(pBattle));          // CharID
        if (it == m_mapBattleRecord.end())
            BSAssertFail();
        else
            m_mapBattleRecord.erase(it);                                    // sub_627040
        SiegeFortressBattleRecord::FreePtr(pBattle);                        // sub_6283D0
        return;
    }
    case QUERY_SIEGE_27:
    {
        // The removal of a stone state.
        SiegeFortressStoneState* pStoneState = (SiegeFortressStoneState*)pJob->m_pSubject;
        if (!pStoneState)
            BSAssertFail();
        for (StoneStateList::iterator it = m_listStoneState.begin();
             it != m_listStoneState.end(); ++it)
        {
            if (*it == pStoneState)
            {
                m_listStoneState.erase(it);                                 // sub_627300
                break;
            }
        }
        SiegeFortressStoneState::FreePtr(pStoneState);                      // sub_628730
        return;
    }
    case QUERY_SIEGE_TEMP_FINISHED:
    case QUERY_SIEGE_FINISHED:
        OnSiegeFinishQueryDone(pJob);
        return;
    case QUERY_SIEGE_TAX_ACCUMULATE:
    case QUERY_SIEGE_TEMPORAL_OWNER:
    case QUERY_SIEGE_9:
    case QUERY_SIEGE_ITEM_FORGE_UPDATE:
    case QUERY_SIEGE_OBJECT_UPDATE:
    case QUERY_SIEGE_BATTLE_RECORD_ADD:
    case QUERY_SIEGE_BATTLE_RECORD_UPDATE:
    case QUERY_SIEGE_STONE_STATE_ADD:
    case QUERY_SIEGE_STONE_STATE_UPDATE:
        return;
    default:
        break;
    }
    BSAssertFail();
}

// The kinds 29 / 30 of sub_6232C0 (one block there): every siege object and structure dies
// (slot 124 with 3) and leaves its map, the records are loaded again (LoadObjects /
// LoadStructs) and spawned (SpawnObjects), the stone states go back to their pool. FINISHED: a
// temporal owner other than the owner loses the item forges; the temporal owner becomes the
// owner (NPCHired 0, GuildID, TempGuildID 0), logged with 2 (another guild) or 1; without a
// temporal owner the owner is logged with 1. Then 0x385F {8, FortressID, 2, GuildID, the value}
// to the shard manager and the rewards of the guild found. TEMP_FINISHED: the temporal owner is
// logged with 4, NPCHired 0, {8, FortressID, 1, TempGuildID, the value}, the introduction is
// reset (PostModifyIntroduction with "") and QUERY_SIEGE_9 posted. Both notify the fortress
// world (slot 37).
void CSiegeFortress::OnSiegeFinishQueryDone(AQ_Siege* pJob)
{
    for (ObjectMap::iterator it = m_mapObject.begin(); it != m_mapObject.end();)
    {
        CGObjSiegeObject* pObj = it->second;
        ObjectMap::iterator itErase = it++;
        pObj->SetLifeState(3, 0xFF, 0.0f);
        m_mapObject.erase(itErase);
    }
    m_mapObject.clear();
    LoadObjects();                                                          // sub_628EE0
    for (StructMap::iterator it = m_mapStruct.begin(); it != m_mapStruct.end();)
    {
        CGObjSiegeStruct* pStruct = it->second;
        StructMap::iterator itErase = it++;
        pStruct->SetLifeState(3, 0xFF, 0.0f);
        m_mapStruct.erase(itErase);
    }
    m_mapStruct.clear();
    LoadStructs();                                                          // sub_629A40
    SpawnObjects();                                                         // sub_629C60
    ClearStoneStates();                                                     // sub_628E00
    DWORD dwValue = (DWORD)pJob->m_nValue;
    std::string strName;
    CMsg* pMsg = SiegeQuery_AllocShardMsg();
    CGuildManager* pGuildMgr;
    BYTE byKind = 8;
    if (pJob->m_nKind == QUERY_SIEGE_FINISHED)
    {
        CGuild* pGuild;
        if (GetTempGuildID())
        {
            BYTE byResult = 1;
            if ((DWORD)GetGuildID() != GetTempGuildID())
            {
                ClearItemForges();                                          // sub_628C20
                byResult = 2;
            }
            pGuildMgr = GetSingleton_CGuildManager();
            pGuild = pGuildMgr->FindGuild(GetTempGuildID());                // sub_411600
            if (pGuild)
                pGuild->GetName(strName);
            GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strName.c_str(), 3, 0,
                                                         byResult, 0);
            UpdateNPCHired(0);
            UpdateGuildID(GetTempGuildID());
            UpdateTempGuildID(0);
        }
        else
        {
            pGuildMgr = GetSingleton_CGuildManager();
            pGuild = pGuildMgr->FindGuild(GetGuildID());
            if (pGuild)
                pGuild->GetName(strName);
            GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strName.c_str(), 3, 0,
                                                         1, 0);
        }
        DWORD dwGuildID = GetGuildID();
        BYTE byResult = 2;
        DWORD dwFortressID = GetFortressID();
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwFortressID, 4);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&dwGuildID, 4);
        pMsg->WriteBytes(&dwValue, 4);
        if (pGuild)
            GiveRewards(pGuild);                                            // sub_626BD0
    }
    else
    {
        pGuildMgr = GetSingleton_CGuildManager();
        CGuild* pGuild = pGuildMgr->FindGuild(GetTempGuildID());
        if (pGuild)
            pGuild->GetName(strName);
        GetSingleton_CLogBuilder()->LogSiegeFortress(GetFortressID(), strName.c_str(), 4, 0, 1,
                                                     0);
        UpdateNPCHired(0);
        DWORD dwTempGuildID = GetTempGuildID();
        BYTE byResult = 1;
        DWORD dwFortressID = GetFortressID();
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwFortressID, 4);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&dwTempGuildID, 4);
        pMsg->WriteBytes(&dwValue, 4);
        std::string strEmpty("");
        PostModifyIntroduction(NULL, &strEmpty);                            // Initialize_6
        PostQuery9();                                                       // sub_621750
    }
    CMainProcess::SendToShardManager(pMsg);
    GetSingleton_CGameWorldMgr()->Sub5F8890(GameWorld_MakeKey(m_w10, 1));
}
