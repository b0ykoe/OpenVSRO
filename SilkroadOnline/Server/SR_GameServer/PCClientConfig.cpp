#include "SR_GameServer/PCClientConfig.h"

#include "SR_GameServer/InstanceItem.h"          // CMsgStream g_PCDataStream

#include "BSNet/Msg.h"
#include "ServerCommon/ShardDB.h"
#include "ServerFramework/ServerDataExtern.h"

#include "SR_GameServer/AsyncJobMgr.h"
#include <stdlib.h>
#include "SR_GameServer/GameServerExtern.h"

namespace
{

// The update group of the Data and SlotType columns (2), marked once more after the column
// setters by every writer of the original.
inline void ClientConfigRecord_MarkDirty(CInstanceClientConfig* pRecord)
{
    pRecord->m_qwDirty |= (unsigned __int64)1 << 2;
}

inline void ClientConfigRecord_SetData(CInstanceClientConfig* pRecord, int nData)
{
    pRecord->SetColumn(&InstanceClientConfigData::Data, nData);
    ClientConfigRecord_MarkDirty(pRecord);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// AJStateChanger

void AJ_POINT_RECORD::Get2C(Vector3* pPos, WORD* pwRegion, WORD* pwOut) const
{
    *pwRegion = pGenRegion ? pGenRegion->wRegionID : 0;
    pPos->x = (float)GenPos_X;
    pPos->y = (float)GenPos_Y;
    pPos->z = (float)GenPos_Z;
    *pwOut = GenAreaRadius;
}

void AJ_POINT_RECORD::Get48(Vector3* pPos, WORD* pwRegion, WORD* pwOut) const
{
    *pwRegion = pGenRegion ? pGenRegion->wRegionID : 0;
    pPos->x = (float)GenPos_X;
    pPos->y = (float)GenPos_Y;
    pPos->z = (float)GenPos_Z;
    *pwOut = GenWorldID;
}

CChunkAllocatorST<_QuickSlotData> _QuickSlotData::s_Pool;

void _QuickSlotData::Release()
{
    PoolObject_Release(this, "_QuickSlotData");
}

void CPCClientConfig::Load(ClientConfigRecordList* pList, DWORD dwCharID)
{
    if (pList->empty())
    {
        BSAssertFail();
        LogPrintf(0x2000001, "No Client Config Char is exists!! CharID[%d]", dwCharID);
    }
    for (ClientConfigRecordList::iterator it = pList->begin(); it != pList->end(); ++it)
    {
        CInstanceClientConfig* pRecord = *it;
        switch (pRecord->ConfigType)
        {
        case CLIENT_CONFIG_VALUE:
            m_dwValue = pRecord->Data;
            m_pValueRecord = pRecord;
            break;
        case CLIENT_CONFIG_QUICKSLOT:
            AddQuickSlot(pRecord);
            break;
        case 11:
        case 12:
        case 13:
        case 14:
            SetOption(pRecord, pRecord->ConfigType);
            break;
        default:
            LogPrintf(0x2000001, "Unhandled ConfigType was detected!!! (%d)",
                      pRecord->ConfigType);
            BSAssertFail();
            break;
        }
    }
    pList->clear();
}

void CPCClientConfig::AddQuickSlot(CInstanceClientConfig* pRecord)
{
    _QuickSlotData* pSlot = PoolObject_Alloc<_QuickSlotData>();
    if (!pSlot)
    {
        BSAssertFail();
        return;
    }
    pSlot->m_bySlotSeq = pRecord->SlotSeq;
    pSlot->m_bySlotType = pRecord->SlotType;
    pSlot->m_dwData = pRecord->Data;
    pSlot->m_pRecord = pRecord;
    m_vecQuickSlot.push_back(pSlot);
}

void CPCClientConfig::SetOption(CInstanceClientConfig* pRecord, int nType)
{
    switch (nType)
    {
    case 11:
    case 12:
    case 13:
        m_aOptionW[nType - 11].wValue = (WORD)pRecord->Data;
        m_aOptionW[nType - 11].pRecord = pRecord;
        break;
    case 14:
        m_OptionB.byValue = (BYTE)pRecord->Data;
        m_OptionB.pRecord = pRecord;
        break;
    }
}

void CPCClientConfig::ReleaseRecords()
{
    if (!g_pShardDB)
    {
        if (!m_vecQuickSlot.empty())
            BSAssertFail();
        for (int i = 0; i < 3; ++i)
        {
            if (m_aOptionW[i].pRecord)
                BSAssertFail();
        }
        if (m_OptionB.pRecord)
            BSAssertFail();
        if (m_pValueRecord)
            BSAssertFail();
        return;
    }

    std::vector<CDBTable*>& vecTables = g_pShardDB->GetInstanceTables();
    if (vecTables.size() <= SHARD_TABLE_CLIENT_CONFIG)
    {
        BSAssertFail();
        return;
    }
    CDBTable* pTable = vecTables[SHARD_TABLE_CLIENT_CONFIG];
    if (!pTable)
        return;

    for (size_t i = 0; i < m_vecQuickSlot.size(); ++i)
    {
        _QuickSlotData* pSlot = m_vecQuickSlot[i];
        pTable->FreeRecord(pSlot->m_pRecord);
        pSlot->m_pRecord = NULL;
        PoolObject_FreePtr(pSlot);
    }
    m_vecQuickSlot.erase(m_vecQuickSlot.begin(), m_vecQuickSlot.end());

    for (int i = 0; i < 3; ++i)
    {
        if (m_aOptionW[i].pRecord)
            pTable->FreeRecord(m_aOptionW[i].pRecord);
        m_aOptionW[i].wValue = 0;
        m_aOptionW[i].pRecord = NULL;
    }
    if (m_OptionB.pRecord)
        pTable->FreeRecord(m_OptionB.pRecord);
    m_OptionB.byValue = 0;
    m_OptionB.pRecord = NULL;
    if (m_pValueRecord)
        pTable->FreeRecord(m_pValueRecord);
    m_dwValue = 0;
    m_pValueRecord = NULL;
}

// sub_408330
void CPCClientConfig::AppendUpdate(SqlStatementList* pList, CInstanceClientConfig* pRecord)
{
    std::string strSql;
    strSql.erase(strSql.begin(), strSql.end());
    if (!pRecord)
        return;
    pRecord->BuildUpdate(strSql, -1);
    if (!strSql.empty())
        pList->push_back(strSql);
}

void CPCClientConfig::CollectUpdates(SqlStatementList* pList)
{
    AppendUpdate(pList, m_pValueRecord);
    for (size_t i = 0; i < m_vecQuickSlot.size(); ++i)
        AppendUpdate(pList, m_vecQuickSlot[i]->m_pRecord);
    for (int i = 0; i < 3; ++i)
        AppendUpdate(pList, m_aOptionW[i].pRecord);
    AppendUpdate(pList, m_OptionB.pRecord);
}

void CPCClientConfig::Serialize()
{
    CByteStream& stream = g_PCDataStream;
    stream.Write<BYTE>((BYTE)m_dwValue);
    BYTE byCount = 0;
    for (size_t i = 0; i < m_vecQuickSlot.size(); ++i)
    {
        const _QuickSlotData* pSlot = m_vecQuickSlot[i];
        if (pSlot->m_bySlotType || pSlot->m_dwData)
            ++byCount;
    }
    stream.Write<BYTE>(byCount);
    for (size_t i = 0; i < m_vecQuickSlot.size(); ++i)
    {
        const _QuickSlotData* pSlot = m_vecQuickSlot[i];
        if (pSlot->m_bySlotType || pSlot->m_dwData)
        {
            stream.Write<BYTE>(pSlot->m_bySlotSeq);
            stream.Write<BYTE>(pSlot->m_bySlotType);
            stream.Write<DWORD>(pSlot->m_dwData);
        }
    }
    for (int i = 0; i < 3; ++i)
        stream.Write<WORD>(m_aOptionW[i].wValue);
    stream.Write<BYTE>(m_OptionB.byValue);
}

void CPCClientConfig::SetQuickSlot(BYTE bySeq, BYTE bySlotType, DWORD dwData)
{
    CInstanceClientConfig* pRecord = m_vecQuickSlot[bySeq]->m_pRecord;
    if (pRecord->SlotSeq != bySeq)
        BSAssertFail();
    m_vecQuickSlot[bySeq]->m_bySlotType = bySlotType;
    m_vecQuickSlot[bySeq]->m_dwData = dwData;
    pRecord->SetColumn(&InstanceClientConfigData::SlotType, bySlotType);
    ClientConfigRecord_SetData(pRecord, (int)dwData);
}

void CPCClientConfig::ResetQuickSlots()
{
    for (size_t i = 0; i < m_vecQuickSlot.size(); ++i)
        SetQuickSlot((BYTE)i, 0, 0);
}

void CPCClientConfig::ResetOptions()
{
    // BUG(GS-020): only the copies are cleared; the records keep their Data and are saved as
    // they were.
    for (int i = 0; i < 3; ++i)
        m_aOptionW[i].wValue = 0;
    m_OptionB.byValue = 0;
    for (int i = 0; i < 3; ++i)
        ClientConfigRecord_MarkDirty(m_aOptionW[i].pRecord);
    ClientConfigRecord_MarkDirty(m_OptionB.pRecord);
}

void CPCClientConfig::Reset(CMsg* pMsg)
{
    BYTE byValue = 0;
    *pMsg >> byValue;
    m_dwValue = byValue;
    ClientConfigRecord_SetData(m_pValueRecord, byValue);
    ResetQuickSlots();
    ResetOptions();
}

void CPCClientConfig::OnSetQuickSlot(CMsg* pMsg)
{
    BYTE bySeq = 0;
    BYTE bySlotType = 0;
    DWORD dwData = 0;
    *pMsg >> bySeq >> bySlotType >> dwData;
    if (bySeq < m_vecQuickSlot.size())
    {
        SetQuickSlot(bySeq, bySlotType, dwData);
        return;
    }
    LogPrintf(0x2000001, "Invalid QuickSlot Seq Requested!! Num[%d] QuickSlotSize[%d]", bySeq,
              m_vecQuickSlot.size());
}

void CPCClientConfig::OnSetOptions(CMsg* pMsg)
{
    for (int i = 0; i < 3; ++i)
    {
        WORD wValue;
        *pMsg >> wValue;
        m_aOptionW[i].wValue = wValue;
        ClientConfigRecord_SetData(m_aOptionW[i].pRecord, wValue);
    }
    *pMsg >> m_OptionB.byValue;
    ClientConfigRecord_SetData(m_OptionB.pRecord, m_OptionB.byValue);
}
