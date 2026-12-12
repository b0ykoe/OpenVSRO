#include "SR_GameServer/ServerEvent_Middleman.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/DB/Database.h"                      // CDBTable::SelectAll
#include "BSLib/Util/DateTimeUtil.h"                // GM_GetLocalTimestamp
#include "BSLib/Util/TimeSpan.h"                    // CDateTime
#include "ServerCommon/ShardDB.h"                   // GetSingleton_CShardDB
#include "ServerCommon/TableKeeper.h"               // CDBObjectList_DetachAndClear
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"       // LogPrintf
#include "ServerCommon/InstanceRecords.h"           // CInstanceServerEventReward
#include "ServerCommon/PoolObject.h"
#include "ServerCommon/RefRecords.h"                // RefSkill
#include "ServerCommon/ReferenceData.h"             // RefServerEvent, RefServerEventReward*
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"                  // CReferenceData::FindObj
#include "SR_GameServer/GameServerExtern.h"            // CGame::FindPCByJID, GetSingleton_*
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorldExtern.h"             // GameWorld_FindRegion, g_pRegionManager
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/GObjChar.h"                    // CGObjChar::m_SkillBlock
#include "SR_GameServer/MapFind.h"                     // MapFindValue
#include "SR_GameServer/GObjPC.h"                      // AllocMsgForPeer, GetID64
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/MainProcess.h"                 // CMainProcess::SendToShardManager
#include "ServerCommon/RefDataObj.h"                   // RefObjCommon::CodeName128
#include "SR_GameServer/EventArg.h"                    // CGameWorldMgr::Broadcast
#include "SR_GameServer/Region.h"
#include "SR_GameServer/Transaction.h"                 // CLogBuilder::LogServerEvent
#include <strsafe.h>

// ServerEvent.cpp: the members of CServerEvent_Middleman (ServerEvent.h) ported so far.

namespace
{

// The reference data of the game server is laid out as CReferenceData.
inline CReferenceData* ServerEvent_GetRefData()
{
    return GetSingleton_CGameReferenceData();
}

// The exp / SP bonus of the server events stays within [0, 1].
inline void ServerEvent_ClampBonus()
{
    if (g_fServerEventExpBonus >= 0.0f)
    {
        if (g_fServerEventExpBonus >= 1.0f)
            g_fServerEventExpBonus = 1.0f;
    }
    else
    {
        g_fServerEventExpBonus = 0.0f;
    }
    if (g_fServerEventSPBonus < 0.0f)
        g_fServerEventSPBonus = 0.0f;
    else if (g_fServerEventSPBonus >= 1.0f)
        g_fServerEventSPBonus = 1.0f;
}

}

// ---------------------------------------------------------------------------------------------
// Chunk 87: the destructor and Clear

// 0xD6AA00: set by the constructor of the static object (sub_66F010), cleared by the destructor.

// sub_66F170
CServerEvent_Middleman::~CServerEvent_Middleman()
{
    Clear();
}

// sub_66F220. The maps are walked with checked iterators (sub_673A50 / sub_673AC0).
void CServerEvent_Middleman::Clear()
{
    for (EventDataMap::iterator it = m_mapEventData.begin(); it != m_mapEventData.end(); ++it)
    {
        if (it->second)
            it->second->Release();
        else
            BSAssertFail();
    }
    for (RemainRewardTimeMap::iterator it = m_mapRemainRewardTime.begin();
         it != m_mapRemainRewardTime.end(); ++it)
    {
        if (it->second)
            it->second->Release();
        else
            BSAssertFail();
    }
    m_mapEventData.clear();
    m_mapRemainRewardTime.clear();
    m_setFinished.clear();
}

// ---------------------------------------------------------------------------------------------
// Chunk 81: the detecting notifications (0x3CF1)

namespace
{

const WORD MSG_SERVER_EVENT_DETECTING   = 0x3CF1;

} // namespace

// sub_66F880
BOOL CServerEvent_Middleman::IsTargetFinished(DWORD dwTarget)
{
    return m_setFinished.find(dwTarget) != m_setFinished.end();
}

// sub_66EF20
int CServerEvent_Middleman::SetTargetFinished(DWORD dwTarget)
{
    if (IsTargetFinished(dwTarget))
        return 0;
    m_setFinished.insert(dwTarget);
    return 1;
}

// sub_66F8C0
void CServerEvent_Middleman::NotifyDetecting(DWORD dwTarget, DWORD dwValue)
{
    if (IsTargetFinished(dwTarget) == 1)
        return;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
    {
        BSAssertFail();
        return;
    }
    pMsg->SetOpcode(MSG_SERVER_EVENT_DETECTING);
    BYTE byType = 1;
    pMsg->WriteBytes(&dwTarget, 4);
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&dwValue, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_66F940
void CServerEvent_Middleman::NotifyDetectingCount(DWORD dwTarget, DWORD dwValue, DWORD dwCount)
{
    if (IsTargetFinished(dwTarget) == 1)
        return;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
    {
        BSAssertFail();
        return;
    }
    pMsg->SetOpcode(MSG_SERVER_EVENT_DETECTING);
    BYTE byType = 2;
    pMsg->WriteBytes(&dwTarget, 4);
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&dwValue, 4);
    pMsg->WriteBytes(&dwCount, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// LoadSyncData (chunk 96)
BOOL CServerEvent_Middleman::LoadSyncData()
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x35);
    if (!pTable)
    {
        BSAssertFail();
        return FALSE;
    }
    CDBRecordList listRecord;
    if (!pTable->SelectAll(1, &listRecord))
    {
        CDBObjectList_DetachAndClear(&listRecord, pTable);
        BSAssertFail();
        return FALSE;
    }
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        CInstanceServerEvent* pRecord = static_cast<CInstanceServerEvent*>(*it);
        if (!pRecord)
        {
            BSAssertFail();
            CDBObjectList_DetachAndClear(&listRecord, pTable);
            return FALSE;
        }
        const RefServerEvent* pRef = GetSingleton_CGameReferenceData()->FindServerEvent((DWORD)pRecord->ID);
        if (!pRef)
        {
            LogPrintf(0x2000001,
                      "Not found RefServerEvent[%d]. Check service and date value. progress "
                      "next data", pRecord->ID);
            pTable->FreeRecord(pRecord);
            *it = NULL;                         // not returned again by DetachAndClear
            continue;
        }
        TIMESTAMP_STRUCT tsNow;
        GM_GetLocalTimestamp(&tsNow);
        CDateTime dtNow((short)tsNow.year, tsNow.month, tsNow.day, tsNow.hour, tsNow.minute,
                        tsNow.second);
        const TIMESTAMP_STRUCT& tsBegin = pRef->tsBegin;
        CDateTime dtBegin((short)tsBegin.year, tsBegin.month, tsBegin.day, tsBegin.hour,
                          tsBegin.minute, tsBegin.second);
        if ((dtBegin - dtNow).m_lSpan <= 0 && pRef->b58 == 1
            && !SetEventData((DWORD)pRecord->ID, (DWORD)pRecord->ProgressCount,
                             (DWORD)pRecord->AchievementCondition))
        {
            LogPrintf(0x2000001, "LoadSyncData()!! Failed to UpdateServerEvent[%d]",
                      pRecord->ID);
            BSAssertFail();
            CDBObjectList_DetachAndClear(&listRecord, pTable);
            return FALSE;
        }
    }
    // The values are copied: the records go back to the table.
    CDBObjectList_DetachAndClear(&listRecord, pTable);
    return TRUE;
}

// sub_66FCE0 (chunk 96)
BOOL CServerEvent_Middleman::LoadRemainRewardTimes()
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x36);
    if (!pTable)
    {
        BSAssertFail();
        return FALSE;
    }
    CDBRecordList listRecord;
    if (!pTable->SelectAll(1, &listRecord))
    {
        CDBObjectList_DetachAndClear(&listRecord, pTable);
        BSAssertFail();
        return FALSE;
    }
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        CInstanceServerEventReward* pRecord = static_cast<CInstanceServerEventReward*>(*it);
        if (pRecord)
        {
            if (!GetSingleton_CGameReferenceData()
                     ->FindServerEventReward((DWORD)pRecord->RewardID))
            {
                LogPrintf(0x2000001,
                          "Not found RefServerEvent[%d]. Check service and date value. "
                          "progress next data", pRecord->RewardID);
                pTable->FreeRecord(pRecord);
                *it = NULL;                     // not returned again by DetachAndClear
                continue;
            }
            if (SetRemainRewardTime(pRecord))
                continue;
            LogPrintf(0x2000001, "Failed to InsertInstanceServerEventReward[%d]",
                      pRecord->RewardID);
        }
        BSAssertFail();
        CDBObjectList_DetachAndClear(&listRecord, pTable);
        return FALSE;
    }
    CDBObjectList_DetachAndClear(&listRecord, pTable);          // the values are copied
    return TRUE;
}

// sub_671500
ServerEventData* CServerEvent_Middleman::FindEventData(DWORD dwServerEventID)
{
    return MapFindValue(m_mapEventData, dwServerEventID);
}

// sub_671400
int CServerEvent_Middleman::SetEventData(DWORD dwServerEventID, DWORD dwValue0C,
                                         DWORD dwValue10)
{
    ServerEventData* pData = FindEventData(dwServerEventID);
    if (!pData)
    {
        pData = PoolObject_Alloc<ServerEventData>();
        if (!pData)
        {
            BSAssertFail();
            return 0;
        }
        pData->m_dwServerEventID = dwServerEventID;
        m_mapEventData.insert(EventDataMap::value_type(dwServerEventID, pData));
    }
    if (dwValue0C != (DWORD)-1)
        pData->m_dwValue0C = dwValue0C;
    if (dwValue10 != (DWORD)-1)
        pData->m_dwValue10 = dwValue10;
    return 1;
}

// sub_671480
int CServerEvent_Middleman::RemoveEventData(DWORD dwServerEventID)
{
    EventDataMap::iterator it = m_mapEventData.find(dwServerEventID);
    if (it != m_mapEventData.end())
    {
        ServerEventData* pData = it->second;
        if (!pData)
            return 0;
        pData->Release();
        m_mapEventData.erase(it);
    }
    return 1;
}

// sub_671620 (the shared map find)
RemainServerEventRewardTime* CServerEvent_Middleman::FindRemainRewardTime(DWORD dwRewardID)
{
    return MapFindValue(m_mapRemainRewardTime, dwRewardID);
}

// sub_671560
int CServerEvent_Middleman::SetRemainRewardTime(DWORD dwRewardID, DWORD dwServerEventID,
                                                DWORD dwRemainTime)
{
    RemainServerEventRewardTime* pTime = FindRemainRewardTime(dwRewardID);
    if (!pTime)
    {
        pTime = PoolObject_Alloc<RemainServerEventRewardTime>();
        if (!pTime)
        {
            BSAssertFail();
            return 0;
        }
        pTime->m_dwServerEventID = dwServerEventID;
        pTime->m_dwRewardID = dwRewardID;
        m_mapRemainRewardTime.insert(RemainRewardTimeMap::value_type(dwRewardID, pTime));
    }
    pTime->m_dwRemainTime = dwRemainTime;
    return 1;
}

// sub_6715D0
int CServerEvent_Middleman::SetRemainRewardTime(const CInstanceServerEventReward* pRecord)
{
    return SetRemainRewardTime(pRecord->RewardID, pRecord->ServerEventID,
                               pRecord->RemainRewardTime);
}

// sub_6715F0
int CServerEvent_Middleman::RemoveRemainRewardTime(DWORD dwRewardID)
{
    RemainServerEventRewardTime* pTime = FindRemainRewardTime(dwRewardID);
    if (!pTime)
        return 0;
    pTime->Release();
    m_mapRemainRewardTime.erase(dwRewardID);
    return 1;
}

// SendServerEventDataForEnterGame (0x66F4B0, middleman in eax, player pushed): 0x34F2 {2, 3,
// count, every state: event ID, two values}. Nothing without states; a failed allocation and a
// NULL state are logged with the low DWORD of the player's ID (slot 224) and asserted, the
// message of the NULL state is released first. eax is not used by the caller.
void CServerEvent_Middleman::SendServerEventDataForEnterGame(CGObjPC* pPC)
{
    if (!m_mapEventData.size())
        return;
    CMsg* pMsg = pPC->AllocMsgForPeer(0x34F2);
    if (!pMsg)
    {
        LogPrintf(0x2000001, "SendServerEventDataForEnterGame()!! Failed to alloc msg for peer!! "
                  "PC_ID[%d]", (DWORD)pPC->GetID64());
        BSAssertFail();
        return;
    }
    DWORD dwCount = (DWORD)m_mapEventData.size();
    BYTE byType = 2;
    BYTE bySubType = 3;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&bySubType, 1);
    pMsg->WriteBytes(&dwCount, 4);
    for (EventDataMap::iterator it = m_mapEventData.begin(); it != m_mapEventData.end(); ++it)
    {
        ServerEventData* pData = it->second;
        if (!pData)
        {
            LogPrintf(0x2000001, "SendServerEventDataForEnterGame()!! Abnormal ServerEventData "
                      "pointer!! PC_ID[%d]", (DWORD)pPC->GetID64());
            g_pBSNet->ReleaseMsg(pMsg);
            BSAssertFail();
            return;
        }
        pMsg->WriteBytes(&pData->m_dwServerEventID, 4);
        pMsg->WriteBytes(&pData->m_dwValue0C, 4);
        pMsg->WriteBytes(&pData->m_dwValue10, 4);
    }
    pPC->SendMsgToPeer(pMsg);
}

// SendServerEventRemainRewardTimeForEnterGame (0x66F640, middleman in eax, player pushed):
// 0x34F2 {7, count, every remaining time: the reward's ServerEventID, ID and Type, its dw18 and
// rates (only Type 1, ExpUPForPlayers), the remaining time}. A failed allocation is only
// asserted; a NULL entry, an unknown reward (both with the player's ID) and another Type are
// logged, the message released and asserted.
void CServerEvent_Middleman::SendServerEventRemainRewardTimeForEnterGame(CGObjPC* pPC)
{
    if (!m_mapRemainRewardTime.size())
        return;
    CMsg* pMsg = pPC->AllocMsgForPeer(0x34F2);
    if (!pMsg)
    {
        BSAssertFail();
        return;
    }
    DWORD dwCount = (DWORD)m_mapRemainRewardTime.size();
    BYTE byType = 7;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&dwCount, 4);
    for (RemainRewardTimeMap::iterator it = m_mapRemainRewardTime.begin();
         it != m_mapRemainRewardTime.end(); ++it)
    {
        RemainServerEventRewardTime* pTime = it->second;
        if (!pTime)
        {
            LogPrintf(0x2000001, "SendServerEventRemainRewardTimeForEnterGame()!! Abnormal "
                      "ServerEventReward pointer!! PC_ID[%d]", (DWORD)pPC->GetID64());
            g_pBSNet->ReleaseMsg(pMsg);
            BSAssertFail();
            return;
        }
        RefServerEventReward* pReward =
            ServerEvent_GetRefData()->FindServerEventReward(pTime->m_dwRewardID);
        if (!pReward)
        {
            LogPrintf(0x2000001, "SendServerEventRemainRewardTimeForEnterGame()!! Not found "
                      "RefReward[%d] ServerEventID[%d] PC_ID[%d]", pTime->m_dwRewardID,
                      pTime->m_dwServerEventID, (DWORD)pPC->GetID64());
            g_pBSNet->ReleaseMsg(pMsg);
            BSAssertFail();
            return;
        }
        pMsg->WriteBytes(&pReward->ServerEventID, 4);
        pMsg->WriteBytes(&pReward->ID, 4);
        pMsg->WriteBytes(&pReward->Type, 1);
        if (pReward->Type != RefServerEventReward::TYPE_EXP_UP_FOR_PLAYERS)
        {
            LogPrintf(0x2000001, "SendServerEventRemainRewardTimeForEnterGame()!! Not supported "
                      "RegisterRemainRewardTime[%d] RewardClass[%d]", pTime->m_dwRewardID,
                      pReward->Type);
            g_pBSNet->ReleaseMsg(pMsg);
            BSAssertFail();
            return;
        }
        RefServerEventReward_ExpUPForPlayers* pExp =
            static_cast<RefServerEventReward_ExpUPForPlayers*>(pReward);
        pMsg->WriteBytes(&pExp->dw18, 4);
        pMsg->WriteBytes(&pExp->fRate1, 4);
        pMsg->WriteBytes(&pExp->fRate2, 4);
        pMsg->WriteBytes(&pTime->m_dwRemainTime, 4);
    }
    pPC->SendMsgToPeer(pMsg);
}

// ProcessingNotifyMsg_UpdateRemainRewardTime (0x671230)
int CServerEvent_Middleman::OnUpdateRemainRewardTime(CMsg* pMsg)
{
    DWORD dwCount = 0;
    *pMsg >> dwCount;
    for (DWORD i = 0; i < dwCount; ++i)
    {
        DWORD dwServerEventID = 0;
        DWORD dwRewardID = 0;
        DWORD dwRemainTime = 0;
        *pMsg >> dwServerEventID;
        *pMsg >> dwRewardID;
        *pMsg >> dwRemainTime;
        if (!SetRemainRewardTime(dwRewardID, dwServerEventID, dwRemainTime))
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_UpdateRemainRewardTime()!! Not found "
                      "RemainRewardTime[%d]. ServerEventID[%d]", dwRewardID, dwServerEventID);
            BSAssertFail();
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 93: the shard manager's 0x34F2

namespace
{

// The game world manager is asserted before each broadcast.
inline void ServerEvent_Broadcast(CMsg* pMsg)
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
}

}  // namespace

// sub_66F3D0: the type is read as a BYTE (a missing byte leaves 0, which asserts).
int CServerEvent_Middleman::OnMsg34F2(CMsg* pMsg)
{
    BYTE byType = 0;
    *pMsg >> byType;
    int nResult;
    switch (byType)
    {
    case 1:
        nResult = OnCompletionAndReward(pMsg, byType);
        break;
    case 2:
        nResult = OnSyncData(pMsg, byType);
        break;
    case 3:
        nResult = OnSyncData2(pMsg, byType);
        break;
    case 4:
        nResult = OnRollbackReward(pMsg);
        break;
    case 5:
        nResult = OnEventDataChanged(pMsg, byType);
        break;
    case 6:
        nResult = OnEventDataDeleted(pMsg);
        break;
    case 7:
        nResult = RegisterRemainRewardTime();
        break;
    case 9:
        nResult = OnUpdateRemainRewardTime(pMsg);
        break;
    default:
        nResult = 0;
        break;
    }
    if (nResult)
        return 1;
    BSAssertFail();
    return 0;
}

// ProcessingNotifyMsg_CompletionAndReward: the log text is emptied and the 0xC00 buffer zeroed
// for every reward; the rewards are the equal range of the event ID.
int CServerEvent_Middleman::OnCompletionAndReward(CMsg* pMsg, BYTE byType)
{
    DWORD dwServerEventID = 0;
    BYTE byTarget = 0;
    *pMsg >> dwServerEventID;
    *pMsg >> byTarget;
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    if (!pOut)
    {
        BSAssertFail();
        return 0;
    }
    pOut->SetOpcode(pMsg->GetOpcode());
    pOut->WriteBytes(&byType, 1);
    pOut->WriteBytes(&dwServerEventID, 4);
    pOut->WriteBytes(&byTarget, 1);
    DWORD dwJID = 0;
    if (byTarget != 1)
    {
        if (byTarget != 2)
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_CompletionAndReward()!! Not supported "
                      "RewardTarget[%d] ServerEventID[%d]", byTarget, dwServerEventID);
            g_pBSNet->ReleaseMsg(pOut);
            BSAssertFail();
            return 0;
        }
        std::string strName;
        *pMsg >> dwJID;
        *pMsg >> strName;
        *pOut << strName;
    }
    BYTE byNotifyType = 0;
    *pMsg >> byNotifyType;
    pOut->WriteBytes(&byNotifyType, 1);
    if (byNotifyType)
    {
        DWORD dwValue0C = (DWORD)-1;
        DWORD dwValue10 = (DWORD)-1;
        if (byNotifyType == 1)
        {
            *pMsg >> dwValue0C;
            pOut->WriteBytes(&dwValue0C, 4);
        }
        else
        {
            if (byNotifyType != 3)
            {
                LogPrintf(0x2000001, "ProcessingNotifyMsg_CompletionAndReward()!! Not supported "
                          "ServerEventDataNotifyType[%d]. ServerEventID[%d]", byNotifyType,
                          dwServerEventID);
                g_pBSNet->ReleaseMsg(pOut);
                BSAssertFail();
                return 0;
            }
            *pMsg >> dwValue0C;
            *pMsg >> dwValue10;
            pOut->WriteBytes(&dwValue0C, 4);
            pOut->WriteBytes(&dwValue10, 4);
        }
        if (!SetEventData(dwServerEventID, dwValue0C, dwValue10))
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_CompletionAndReward()!! Failed to "
                      "UpdateServerEventData[%d]", dwServerEventID);
            BSAssertFail();
        }
    }

    std::string strLog;
    char szDesc[0xC00];
    CReferenceData* pRef = ServerEvent_GetRefData();
    typedef CReferenceData::RefServerEventRewardIdMap RewardIdMap;
    std::pair<RewardIdMap::iterator, RewardIdMap::iterator> range =
        pRef->m_mmapServerEventRewardID.equal_range(dwServerEventID);
    for (RewardIdMap::iterator it = range.first; it != range.second; ++it)
    {
        strLog.erase(strLog.begin(), strLog.end());
        memset(szDesc, 0, sizeof(szDesc));
        DWORD dwRewardID = it->second;
        RefServerEventReward* pReward = ServerEvent_GetRefData()->FindServerEventReward(dwRewardID);
        if (!pReward)
        {
            LogPrintf(0x2000001, "Not found reference reward. ServerEventID[%d], RewardID[%d]",
                      dwServerEventID, dwRewardID);
            BSAssertFail();
            continue;
        }
        if (pReward->b16 & 1)
        {
            pOut->WriteBytes(&dwRewardID, 4);
            pOut->WriteBytes(&pReward->Type, 1);
        }
        switch (pReward->Type)
        {
        case RefServerEventReward::TYPE_EXP_UP_FOR_PLAYERS:
        {
            RefServerEventReward_ExpUPForPlayers* pExp =
                static_cast<RefServerEventReward_ExpUPForPlayers*>(pReward);
            if (!FindRemainRewardTime(pReward->ID))
            {
                if (!ExpUpForPlayers(byTarget, pExp, dwServerEventID))
                {
                    LogPrintf(0x2000001, "Failed to ExpUPForPlayers!!. ServerEventID[%d], "
                              "RewardID[%d]", dwServerEventID, dwRewardID);
                    g_pBSNet->ReleaseMsg(pOut);
                    BSAssertFail();
                    return 0;
                }
                if (!SetRemainRewardTime(dwRewardID, dwServerEventID, pExp->dw18))
                {
                    RollbackExpUpForPlayers(pExp);
                    LogPrintf(0x2000001, "ProcessingNotifyMsg_CompletionAndReward()!! Failed to "
                              "UpdateRemainServerEventRewardTime[%d] ServerEventID[%d]",
                              dwRewardID, dwServerEventID);
                    g_pBSNet->ReleaseMsg(pOut);
                    BSAssertFail();
                    return 0;
                }
                if (!StringCchPrintfA(szDesc, 0xC00,
                                      "ExpUPForPlayers-ApplyTime[%d] ExpRatio[%0.2f] "
                                      "SExpRatio[%0.2f]",
                                      pExp->dw18, (double)pExp->fRate1, (double)pExp->fRate2))
                {
                    strLog = szDesc;
                }
            }
            if (pReward->b16 & 1)
            {
                pOut->WriteBytes(&pExp->dw18, 4);
                pOut->WriteBytes(&pExp->fRate1, 4);
                pOut->WriteBytes(&pExp->fRate2, 4);
            }
            break;
        }
        case RefServerEventReward::TYPE_PLAIN:
        {
            if (!EngageBuffForPlayer(byTarget, dwServerEventID, dwJID, pReward))
            {
                LogPrintf(0x2000001, "Failed to EngageSkill. ServerEventID[%d]. RewardID[%d]",
                          dwServerEventID, pReward->ID);
                g_pBSNet->ReleaseMsg(pOut);
                BSAssertFail();
                return 0;
            }
            if (pReward->b16 & 1)
                pOut->WriteBytes(&pReward->dw10, 4);
            CGObjPC* pPC = CGame::FindPCByJID(dwJID);
            if (pPC)
            {
                CReferenceData::RefSkillMap& skills = ServerEvent_GetRefData()->m_mapSkill;
                CReferenceData::RefSkillMap::iterator itSkill = skills.find(pReward->dw10);
                const RefSkill* pSkill = itSkill == skills.end() ? NULL : itSkill->second;
                if (pSkill)
                {
                    strLog.assign("EngageSkill[");
                    strLog.append(pSkill->Basic_Code.c_str());
                    strLog.append("]-CharName[");
                    strLog.append(pPC->GetCharName());
                    strLog.append("]");
                }
                else
                {
                    LogPrintf(0x2000001, "Not found Skill!! cannot write ServerEventRewardLog[%d] "
                              "SkillID[%d]", dwServerEventID, pReward->dw10);
                    BSAssertFail();
                }
            }
            break;
        }
        case RefServerEventReward::TYPE_SPAWN_MONSTER:
        {
            RefServerEventReward_SpawnMonster* pSpawn =
                static_cast<RefServerEventReward_SpawnMonster*>(pReward);
            if (!SpawnMonsters(dwServerEventID, pSpawn))
            {
                LogPrintf(0x2000001, "Failed to SpawnMonster!!. ServerEventID[%d], RewardID[%d]",
                          dwServerEventID, dwRewardID);
                g_pBSNet->ReleaseMsg(pOut);
                BSAssertFail();
                return 0;
            }
            if (pReward->b16 & 1)
                pOut->WriteBytes(&pReward->dw10, 4);
            CGameWorld* pWorld;
            {
                std::string strCodeName("INS_DEFAULT");
                pWorld = GetSingleton_CGameWorldMgr()->FindByCodeName(strCodeName);
            }
            if (!pWorld || !pWorld->GetWorldMap())
                break;
            const BYTE* pRegion = GameWorld_FindRegion(pWorld->GetWorldMap(), pSpawn->w18);
            if (!pRegion || ((const CRegion*)pRegion)->m_dw0C != 1)
                break;
            const RefObjCommonRow* pRefObj =
                ServerEvent_GetRefData()->FindRefObj((int)pReward->dw10);
            if (!pRefObj)
                break;
            WORD wRegion = pSpawn->w18;
            if (!StringCchPrintfA(szDesc, 0xC00,
                                  "SpawnMonster[%s]-RegionXZ[%d, %d] PositionXYZ[%0.2f, %0.2f, "
                                  "%0.2f]",
                                  pRefObj->CodeName128.c_str(), LOBYTE(wRegion),
                                  HIBYTE(wRegion), (double)pSpawn->vPos.x,
                                  (double)pSpawn->vPos.y, (double)pSpawn->vPos.z))
            {
                strLog = szDesc;
            }
            break;
        }
        default:
            LogPrintf(0x2000001, "ProcessingNotifyMsg_CompletionAndReward()!! Not support "
                      "RewardClass[%d] ServerEventID[%d] RewardID[%d]", pReward->Type,
                      dwServerEventID, dwRewardID);
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return 0;
        }
        if (strLog.size())
            GetSingleton_CLogBuilder()->LogServerEvent(dwServerEventID, strLog.c_str());
    }
    ServerEvent_Broadcast(pOut);
    return 1;
}

// ProcessingNotifyMsg_SyncData: the answer is allocated before the packet is read.
int CServerEvent_Middleman::OnSyncData(CMsg* pMsg, BYTE byType)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    if (!pOut)
    {
        BSAssertFail();
        return 0;
    }
    BYTE byNotifyType = 0;
    BYTE byBroadcast = 0;
    DWORD dwCount = 0;
    *pMsg >> byNotifyType;
    *pMsg >> byBroadcast;
    *pMsg >> dwCount;
    pOut->SetOpcode(pMsg->GetOpcode());
    pOut->WriteBytes(&byType, 1);
    pOut->WriteBytes(&byNotifyType, 1);
    pOut->WriteBytes(&dwCount, 4);
    for (DWORD n = dwCount; n; --n)
    {
        DWORD dwServerEventID = 0;
        DWORD dwValue0C = (DWORD)-1;
        DWORD dwValue10 = (DWORD)-1;
        *pMsg >> dwServerEventID;
        *pMsg >> dwValue0C;
        pOut->WriteBytes(&dwServerEventID, 4);
        pOut->WriteBytes(&dwValue0C, 4);
        if (byNotifyType == 3)
        {
            *pMsg >> dwValue10;
            pOut->WriteBytes(&dwValue10, 4);
        }
        if (!SetEventData(dwServerEventID, dwValue0C, dwValue10))
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_SyncData()!! Failed to "
                      "UpdateServerEventData[%d]", dwServerEventID);
            BSAssertFail();
        }
    }
    if (byBroadcast == 1)
        ServerEvent_Broadcast(pOut);
    else
        g_pBSNet->ReleaseMsg(pOut);             // the answer that is not broadcast
    return 1;
}

// ProcessingNotifyMsg_SyncData_2: the packet is read before the answer is allocated.
int CServerEvent_Middleman::OnSyncData2(CMsg* pMsg, BYTE byType)
{
    DWORD dwServerEventID = 0;
    BYTE byKind = 0;
    *pMsg >> dwServerEventID;
    *pMsg >> byKind;
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    if (!pOut)
    {
        BSAssertFail();
        return 0;
    }
    pOut->SetOpcode(pMsg->GetOpcode());
    pOut->WriteBytes(&byType, 1);
    pOut->WriteBytes(&dwServerEventID, 4);
    pOut->WriteBytes(&byKind, 1);
    DWORD dwValue10 = (DWORD)-1;
    if (byKind == 2)
    {
        *pMsg >> dwValue10;
        pOut->WriteBytes(&dwValue10, 4);
    }
    if (!SetEventData(dwServerEventID, (DWORD)-1, dwValue10))
    {
        LogPrintf(0x2000001, "ProcessingNotifyMsg_SyncData()!! Failed to "
                  "UpdateServerEventData[%d]", dwServerEventID);
        BSAssertFail();
    }
    ServerEvent_Broadcast(pOut);
    return 1;
}

// ProcessingNotifyMsg_RollbackReward: the reference data is asserted before each lookup; the
// broadcast takes the manager through GetSingleton_CGameWorldMgr.
int CServerEvent_Middleman::OnRollbackReward(CMsg* pMsg)
{
    DWORD dwServerEventID = 0;
    DWORD dwRewardID = 0;
    *pMsg >> dwServerEventID;
    *pMsg >> dwRewardID;
    RefServerEvent* pEvent = ServerEvent_GetRefData()->FindServerEvent(dwServerEventID);
    RefServerEventReward* pReward = ServerEvent_GetRefData()->FindServerEventReward(dwRewardID);
    if (pEvent && pReward)
    {
        if (pReward->Type == RefServerEventReward::TYPE_EXP_UP_FOR_PLAYERS)
        {
            RollbackExpUpForPlayers(static_cast<RefServerEventReward_ExpUPForPlayers*>(pReward));
            if (!RemoveRemainRewardTime(dwRewardID))
            {
                LogPrintf(0x2000001, "Failed to DeleteRemainServerEventRewardTime[%d] "
                          "ServerEventID[%d]", dwRewardID, dwServerEventID);
                BSAssertFail();
            }
            CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
            if (pOut)
            {
                pOut->SetOpcode(0x34F2);
                BYTE byType = 8;
                pOut->WriteBytes(&byType, 1);
                pOut->WriteBytes(&dwServerEventID, 4);
                pOut->WriteBytes(&dwRewardID, 4);
                GetSingleton_CGameWorldMgr()->Broadcast(pOut);
                return 1;
            }
        }
        else
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_RollbackReward()!! Not supported "
                      "RollbackRewardClass[%d]. ServerEvent[%d]", pReward->Type,
                      dwServerEventID);
        }
    }
    else
    {
        LogPrintf(0x2000001, "Abnormal Reference data( ServerEvent or Reward ). "
                  "ServerEventID[%d]. RewardID[%d]", dwServerEventID, dwRewardID);
    }
    BSAssertFail();
    return 0;
}

// sub_670E40: value 0C is set to 0, not left (-1).
int CServerEvent_Middleman::OnEventDataChanged(CMsg* pMsg, BYTE byType)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    if (!pOut)
    {
        BSAssertFail();
        return 0;
    }
    pOut->SetOpcode(pMsg->GetOpcode());
    pOut->WriteBytes(&byType, 1);
    DWORD dwServerEventID = 0;
    BYTE bySet = 0;
    *pMsg >> dwServerEventID;
    *pMsg >> bySet;
    pOut->WriteBytes(&dwServerEventID, 4);
    pOut->WriteBytes(&bySet, 1);
    if (bySet == 1)
    {
        DWORD dwValue10 = 0;
        *pMsg >> dwValue10;
        SetEventData(dwServerEventID, 0, dwValue10);
        pOut->WriteBytes(&dwValue10, 4);
    }
    ServerEvent_Broadcast(pOut);
    return 1;
}

// sub_670F70
int CServerEvent_Middleman::OnEventDataDeleted(CMsg* pMsg)
{
    DWORD dwServerEventID = 0;
    *pMsg >> dwServerEventID;
    if (!RemoveEventData(dwServerEventID))
    {
        LogPrintf(0x2000001, "Failed to DeleteServerEventData[%d]", dwServerEventID);
        BSAssertFail();
    }
    BYTE byFinished = 0;
    *pMsg >> byFinished;
    if (!byFinished)
    {
        DWORD dwTarget = 0;
        *pMsg >> dwTarget;
        SetTargetFinished(dwTarget);
    }
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    if (!pOut)
    {
        BSAssertFail();
        return 0;
    }
    pOut->SetOpcode(pMsg->GetOpcode());
    BYTE byType = 6;
    pOut->WriteBytes(&byType, 1);
    pOut->WriteBytes(&dwServerEventID, 4);
    ServerEvent_Broadcast(pOut);
    return 1;
}

// ProcessingNotifyMsg_RegisterRemainRewardTime (0x6710B0)
int CServerEvent_Middleman::RegisterRemainRewardTime()
{
    if (!m_mapRemainRewardTime.size())
        return 1;
    for (RemainRewardTimeMap::iterator it = m_mapRemainRewardTime.begin();
         it != m_mapRemainRewardTime.end(); ++it)
    {
        RemainServerEventRewardTime* pTime = it->second;
        if (!pTime)
        {
            BSAssertFail();
            return 0;
        }
        RefServerEvent* pEvent = ServerEvent_GetRefData()->FindServerEvent(pTime->m_dwServerEventID);
        if (!pEvent)
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_RegisterRemainRewardTime()!! Not found "
                      "RefServerEvent[%d]", pTime->m_dwServerEventID);
            BSAssertFail();
            return 0;
        }
        RefServerEventReward* pReward =
            ServerEvent_GetRefData()->FindServerEventReward(pTime->m_dwRewardID);
        if (!pReward)
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_RegisterRemainRewardTime()!! Not found "
                      "RefServerEventReward[%d]", pTime->m_dwRewardID);
            BSAssertFail();
            return 0;
        }
        if (pReward->Type == RefServerEventReward::TYPE_EXP_UP_FOR_PLAYERS)
        {
            // BUG(GS-1770): the reward is copied through the base-only constructor; the rates
            // ExpUpForPlayers adds are the uninitialised stack of the copy.
            RefServerEventReward_ExpUPForPlayers reward(*pReward);
            if (ExpUpForPlayers(pEvent->b50, &reward, pEvent->ID))
                continue;
            LogPrintf(0x2000001, "ProcessingNotifyMsg_RegisterRemainRewardTime()!! Failed to "
                      "ExpUPForPlayers!!. ServerEventID[%d], RewardID[%d]", pEvent->ID,
                      pReward->ID);
        }
        else
        {
            LogPrintf(0x2000001, "ProcessingNotifyMsg_RegisterRemainRewardTime()!! Not support "
                      "RewardClass[%d] ServerEventID[%d] RewardID[%d]", pReward->Type,
                      pEvent->ID, pReward->ID);
        }
        BSAssertFail();
    }
    return 1;
}

// sub_671680
int CServerEvent_Middleman::ExpUpForPlayers(BYTE byTarget,
                                            const RefServerEventReward_ExpUPForPlayers* pReward,
                                            DWORD dwServerEventID)
{
    if (byTarget != 1)
    {
        LogPrintf(0x2000001, "Not supported another reward target value. only supported "
                  "players!! SeverEventID[%d], RewardID[%d]", dwServerEventID, pReward->ID);
        BSAssertFail();
        return 0;
    }
    g_fServerEventExpBonus = pReward->fRate1 + g_fServerEventExpBonus;
    g_fServerEventSPBonus = pReward->fRate2 + g_fServerEventSPBonus;
    ServerEvent_ClampBonus();
    return 1;
}

// sub_671B50
void CServerEvent_Middleman::RollbackExpUpForPlayers(
    const RefServerEventReward_ExpUPForPlayers* pReward)
{
    g_fServerEventExpBonus = g_fServerEventExpBonus - pReward->fRate1;
    g_fServerEventSPBonus = g_fServerEventSPBonus - pReward->fRate2;
    ServerEvent_ClampBonus();
}

// sub_671740
int CServerEvent_Middleman::EngageBuffForPlayer(BYTE byTarget, DWORD dwServerEventID,
                                                DWORD dwJID, const RefServerEventReward* pReward)
{
    if (byTarget == 2)
    {
        if (!dwJID)
        {
            LogPrintf(0x2000001, "Abnormal user jid( zero ). ServerEventID[%d]. RewardID[%d]",
                      dwServerEventID, pReward->ID);
            BSAssertFail();
            return 0;
        }
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return 1;
        const CReferenceData::RefSkillMap& skills = ServerEvent_GetRefData()->m_mapSkill;
        CReferenceData::RefSkillMap::const_iterator itSkill = skills.find(pReward->dw10);
        const RefSkill* pSkill = itSkill == skills.end() ? NULL : itSkill->second;
        if (!pSkill)
        {
            LogPrintf(0x2000001, "Not found RefSkill[%d]. ServerEventID[%d]. RewardID[%d]",
                      pReward->dw10, dwServerEventID, pReward->ID);
            BSAssertFail();
            return 0;
        }
        // The skill block of the player (+0xA30) is tested for NULL; the log then reads the
        // 64-bit ID through the object.
        CGCharSkillBlock* pBlock = &((CGObjChar*)pPC)->m_SkillBlock;
        if (!pBlock)
        {
            __int64 nID = GObj_Cast(pPC)->GetID64();
            LogPrintf(0x2000001, "Why not exists skillManager[%d]!!. Failed to EngageBuffSkill[%d]",
                      nID, pSkill->ID);
            BSAssertFail();
            return 0;
        }
        if (pBlock->FindBuff(pSkill->ID, 0)
            || pBlock->UseSkill((const RefSkill*)pSkill, 0, 0))
        {
            return 1;
        }
        LogPrintf(0x2000001, "Failed to EngageBuffSkill! ServerEvent[%d], UserJID[%d], "
                  "RefSkill[%d]", dwServerEventID, dwJID, pReward->dw10);
        BSAssertFail();
        return 0;
    }
    if (byTarget < 2 || byTarget > 4)
    {
        LogPrintf(0x2000001, "Not supported reward target for ServerEvent[%d]. RewardID[%d]. "
                  "RewardClass[%d]", dwServerEventID, pReward->ID, pReward->Type);
        BSAssertFail();
        return 0;
    }
    LogPrintf(0x2000001, "Not supported reward target for ServerEvent[%d]. RewardID[%d]",
              dwServerEventID, pReward->ID);
    BSAssertFail();
    return 0;
}

// sub_671900
int CServerEvent_Middleman::SpawnMonsters(DWORD dwServerEventID,
                                          const RefServerEventReward_SpawnMonster* pReward)
{
    CGameWorld* pWorld;
    {
        std::string strCodeName("INS_DEFAULT");
        pWorld = GetSingleton_CGameWorldMgr()->FindByCodeName(strCodeName);
    }
    CWorldMap* pMap = pWorld ? pWorld->GetWorldMap() : NULL;
    if (!pMap)
    {
        BSAssertFail();
        return 0;
    }
    for (BYTE byCount = 0; byCount < pReward->b14; ++byCount)
    {
        const BYTE* pRegion = GameWorld_FindRegion(pMap, pReward->w18);
        if (!pRegion || !((const CRegion*)pRegion)->m_dw0C)
            return 1;
        GOBJ_PLACE place;
        place.wRegionID = pReward->w18;
        place.x = pReward->vPos.x;
        place.y = pReward->vPos.y;
        place.z = pReward->vPos.z;
        place.dw00 = 0;
        place.dw04 = 0;
        place.w0A = 0;          // the original leaves the stack's high WORD here
        g_pRegionManager->ResolveCell(&place, 0);
        if (!place.dw00)
        {
            LogPrintf(0x2000001, "Failed to resolve cell and height. ServerEventID[%d]. "
                      "RewardID[%d]. MonsterID[%d]", dwServerEventID, pReward->ID,
                      pReward->dw10);
            BSAssertFail();
            return 0;
        }
        const BYTE* pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(pReward->dw10);
        if (!pRefObj)
        {
            LogPrintf(0x2000001, "Not found Monster[%d]. ServerEventID[%d]", pReward->dw10,
                      pReward->ServerEventID);
            BSAssertFail();
            return 0;
        }
        // World 1, layer 1; no owner, the flags 3 (only their low byte is set).
        if (!GetSingleton_CGameWorldMgr()->SpawnMonster(&place, 0x00010001, 0, pRefObj, 0, 0,
                                                        0.0f, 0.0f, 3, 0, 0, 0.0f, 0))
        {
            LogPrintf(0x2000001, "Failed to SpawnMonster[%d]. ServerEventID[%d]", pReward->dw10,
                      pReward->ServerEventID);
            BSAssertFail();
            return 0;
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 111: the constructor and the pools

// sub_66F010 (the constructor of the static object 0xD161CC, built by its dynamic initializer):
// a second middleman asserts; g_pServerEventMiddleman is set before the members are built
// (sub_671BE0, sub_426FE0, sub_672000); here they are built first, which nobody can observe.
CServerEvent_Middleman::CServerEvent_Middleman()
{
}

// 0xD161CC
CServerEvent_Middleman g_ServerEventMiddleman;

// The pools (0xD16110 built by sub_6721D0, 0xD16170 by its twin; 500 objects per block,
// named after the class by sub_672CD0 / its twin).
CChunkAllocatorST<ServerEventData> ServerEventData::s_Pool(NULL, 0, 500, "ServerEventData");
CChunkAllocatorST<RemainServerEventRewardTime> RemainServerEventRewardTime::s_Pool(
    NULL, 0, 500, "RemainServerEventRewardTime");

// ServerEventData::vf00: a second release is logged and asserted; else the in-use byte is
// cleared, the three values become -1 (+10, +0C, +08 in this order) and the object goes back
// to its pool.
void ServerEventData::Release()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "ServerEventData");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    m_dwValue10 = (DWORD)-1;
    m_dwValue0C = (DWORD)-1;
    m_dwServerEventID = (DWORD)-1;
    s_Pool.Free(this);
}

// RemainServerEventRewardTime::vf00: as ServerEventData::Release.
void RemainServerEventRewardTime::Release()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "RemainServerEventRewardTime");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    m_dwRemainTime = (DWORD)-1;
    m_dwRewardID = (DWORD)-1;
    m_dwServerEventID = (DWORD)-1;
    s_Pool.Free(this);
}

// sub_66F200 (C111; the ledger matched it with SR_ShardManager's CServerEventMgr::LoadFromDB)
BOOL CServerEvent_Middleman::Initialize()
{
    if (!LoadSyncData())
        return FALSE;
    return LoadRemainRewardTimes() != 0;
}
