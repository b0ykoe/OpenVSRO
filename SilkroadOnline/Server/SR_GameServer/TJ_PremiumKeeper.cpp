#include "SR_GameServer/TimedJob.h"
#include "SR_GameServer/TJ_PremiumKeeper.h"
#include "SR_GameServer/TimedJobManager.h"

#include <string.h>
#include <time.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/RefDataObj.h"            // RefObjItem::Params
#include "ServerCommon/ReferenceData.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AsyncQuery.h"          // AQ_BrutalQuery
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"     // CGObjPC::Disconnect
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/SkillData.h"           // Skill::sSkillActor, sSkillActorData
#include "SR_GameServer/SkillData.h"
#include "SR_GameServer/skill/SkillGlobal.h"         // EngageSkill, SKILLPTR_*

// CTJ_PremiumKeeper::ctor (0x650260, TJ_PenaltyKeeper.obj by the address)
CTJ_PremiumKeeper::CTJ_PremiumKeeper()
{
    m_f14 = 0.0f;
    m_f18 = 0.0f;
    m_dw20 = 0;
    m_f1C = 0.0f;
}

// sub_6502C0 (the eh vector destructor of the pool): CTimedJob's destructor only.
CTJ_PremiumKeeper::~CTJ_PremiumKeeper()
{
}

namespace
{

// The answer 0x3206 of sub_653560: {category, 2, result WORD, job ID}.
const WORD MSG_SERVICE_ENTRY_ACK = 0x3206;

void SendServiceEntryAck(CTimedJobManager* pPeer, CMsg* pMsg, BYTE byCategory, WORD wResult,
                         int nJobID)
{
    BYTE byTwo = 2;
    pMsg->WriteBytes(&byCategory, 1);
    pMsg->WriteBytes(&byTwo, 1);
    pMsg->WriteBytes(&wResult, 2);
    pMsg->WriteBytes(&nJobID, 4);
    pPeer->SendMsg(pMsg);
}

}  // namespace

// sub_653560: the record's slots 27 (job ID) then 26 (category) are read before the writes.
int CTJ_PremiumKeeper::OnServiceEntryReq(BYTE byValue)
{
    ITimedJobCommonData* pRecord = (ITimedJobCommonData*)m_pRecord;
    BYTE byCurrent = (BYTE)pRecord->GetData4();
    if (pRecord->GetData2() == 0)
    {
        m_f1C = 0.0f;
        m_dw20 = 0;
        CMsg* pMsg = m_pPeer->AllocMsg(MSG_SERVICE_ENTRY_ACK);
        if (!pMsg)
            return 0;
        int nJobID = pRecord->GetJobID();
        BYTE byCategory = pRecord->GetCategory();
        SendServiceEntryAck(m_pPeer, pMsg, byCategory, 0, nJobID);
        return 0;
    }

    if (byValue > 1 || byValue == byCurrent)
    {
        ((CGObjPC*)m_pOwner)->Disconnect(4);
        return 0;
    }

    WORD wResult;
    if (((CGObjPC*)m_pOwner)->GetTeleportState() == 1)
        wResult = 0x18FC;
    else if (byValue == 0 && Slot15())
        wResult = 0x18FB;
    else
    {
        m_dw20 = 1;
        return 1;
    }

    m_dw20 = 0;
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_SERVICE_ENTRY_ACK);
    if (!pMsg)
        return 0;
    int nJobID = pRecord->GetJobID();
    BYTE byCategory = pRecord->GetCategory();
    SendServiceEntryAck(m_pPeer, pMsg, byCategory, wResult, nJobID);
    return 0;
}

// sub_653510
BOOL CTJ_PremiumKeeper::IsBonusTime()
{
    return Slot15() && ((ITimedJobCommonData*)m_pRecord)->GetData2();
}

// ---------------------------------------------------------------------------------------------
// Chunk 64: the slots of CTJ_PremiumKeeper

namespace
{

// The ticket item parameters (CParamKeeper IDs) and the report of the ticket state.
const WORD PARAM_PREMIUM_100 = 0x100;
const WORD PARAM_PREMIUM_101 = 0x101;
const WORD PARAM_PREMIUM_102 = 0x102;
const WORD MSG_TICKET_STATE = 0x3206;
const DWORD SECONDS_PER_DAY = 86400;

// RefData_HashFindAt108 on the game server's reference data (asserted): the ticket item.
inline const RefObjItem* FindTicketItem(int nRefObjID)
{
    return reinterpret_cast<const RefObjItem*>(
        GetSingleton_CGameReferenceData()
            ->FindRefObj(nRefObjID));
}

inline CParamKeeper& OwnerParams(CTimedJob* pJob)
{
    return ((CGObjChar*)pJob->m_pOwner)->m_Param;
}

// 0x3206 {category, 1, JobID, the seconds left, Data2[, the Data4 byte]}.
void WriteTicketState(CMsg* pMsg, BYTE byCategory, int nJobID, int nRemain, int nData2)
{
    BYTE byOne = 1;
    pMsg->WriteBytes(&byCategory, 1);
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&nJobID, 4);
    pMsg->WriteBytes(&nRemain, 4);
    pMsg->WriteBytes(&nData2, 4);
}

// The report with the Data4 byte; the getters run Data4, Data2, JobID, category as in the
// binary.
void SendTicketStateFull(CTimedJob* pJob, int nRemain)
{
    CMsg* pMsg = pJob->m_pPeer->AllocMsg(MSG_TICKET_STATE);
    if (!pMsg)
        return;
    ITimedJobCommonData* pRecord = pJob->GetRecord();
    BYTE byData4 = (BYTE)pRecord->GetData4();
    int nData2 = pRecord->GetData2();
    int nJobID = pRecord->GetJobID();
    BYTE byCategory = pRecord->GetCategory();
    WriteTicketState(pMsg, byCategory, nJobID, nRemain, nData2);
    pMsg->WriteBytes(&byData4, 1);
    pJob->m_pPeer->SendMsg(pMsg);
}

// The save of the record (slot 1) through AQ_BrutalQuery.
void SaveTicket(CTimedJob* pJob)
{
    std::string strQuery;
    pJob->BuildSaveQuery(&strQuery);
    AQ_BrutalQuery::Post(strQuery.c_str());
}

// Data2 at the start of a new day: the low WORD moves up, the new low WORD is Params[2] / 1000
// (signed division, truncated to a WORD) or 0 on the last day.
inline int NextDayMinutes(ITimedJobCommonData* pRecord, const RefObjItem* pRef, BOOL bRefill)
{
    DWORD dwOld = (DWORD)(WORD)pRecord->GetData2() << 16;
    if (!bRefill)
        return (int)dwOld;
    return (int)(dwOld | (WORD)(pRef->Params[2].Param / 1000));
}

}  // namespace

CChunkAllocatorST<CTJ_PremiumKeeper> g_TJPremiumKeeperPool(NULL, 0, 500, "CTJ_PremiumKeeper");

// CTJ_PremiumKeeper::vf10
void CTJ_PremiumKeeper::ReturnToPool()
{
    Clear();
    g_TJPremiumKeeperPool.Free(this);
}

// CTJ_PremiumKeeper::vf12. The seconds behind are the ticket's time (days + 1 minus the seconds
// of the day) beyond the time since Data1 within Params[0] + 86400 * (Data3 + 1) seconds.
INT_PTR CTJ_PremiumKeeper::Start()
{
    ITimedJobCommonData* pRecord = GetRecord();
    const RefObjItem* pRef = FindTicketItem(pRecord->GetJobID());
    if (!pRecord->GetData4())
    {
        OwnerParams(this).Set(PARAM_PREMIUM_100, 0, pRecord->GetJobID(),
                              (float)pRef->Params[3].Param);
        OwnerParams(this).Set(PARAM_PREMIUM_102, 0, pRecord->GetJobID(),
                              (float)pRef->Params[4].Param);
    }
    OwnerParams(this).Set(PARAM_PREMIUM_101, 0, pRecord->GetJobID(),
                          (float)pRef->Params[1].Param);

    DWORD dwSeconds = 0;
    BYTE byDays;
    if (pRecord->GetData1())
    {
        byDays = (BYTE)pRecord->GetTimeToKeep();
        dwSeconds = (DWORD)pRecord->GetTimeToKeep() >> 8;
        int nSinceStart = _time32(NULL) - pRecord->GetData1();
        int nLeft = pRef->Params[0].Param + (int)SECONDS_PER_DAY * (pRecord->GetData3() + 1)
                    - nSinceStart;
        if (nLeft <= 0)
        {
            pRecord->SetTimeToKeep(0);
            pRecord->SetData2(0);
            return TRUE;
        }
        int nTicket = (int)SECONDS_PER_DAY * (byDays + 1) - (int)dwSeconds;
        if (nTicket >= nLeft && nTicket - nLeft > 0)
        {
            dwSeconds += nTicket - nLeft;
            DWORD dwDaysGone = dwSeconds / SECONDS_PER_DAY;
            if (dwDaysGone)
            {
                m_pPeer->LogItem(0x65, byDays, 0, dwDaysGone, 0, NULL, (CGItem*)pRecord, NULL);
                do
                {
                    if (byDays > 1)
                    {
                        pRecord->SetData2(NextDayMinutes(pRecord, pRef, TRUE));
                        --byDays;
                    }
                    else
                    {
                        pRecord->SetData2(NextDayMinutes(pRecord, pRef, FALSE));
                        byDays = 0;
                    }
                    dwSeconds -= SECONDS_PER_DAY;
                }
                while (--dwDaysGone);
            }
            pRecord->SetTimeToKeep((int)(byDays | (dwSeconds << 8)));
            SaveTicket(this);
        }
    }
    else
    {
        byDays = (BYTE)((DWORD)pRecord->GetTimeToKeep() / SECONDS_PER_DAY);
        pRecord->SetTimeToKeep(byDays);
        pRecord->SetData1(_time32(NULL));
        pRecord->SetData2((WORD)(pRef->Params[2].Param / 1000));
        m_pPeer->LogItem(0x64, 0, 0, byDays, 0, NULL, (CGItem*)pRecord, NULL);
    }

    // BUG(GS-2470): the removal needs m_pRecord to be NULL, which it never is here: a ticket
    // without minutes keeps the parameters 0x100 / 0x102 until the next Update.
    if (!pRecord->GetData2() && !m_pRecord)
    {
        OwnerParams(this).Remove(PARAM_PREMIUM_100, pRecord->GetJobID());
        OwnerParams(this).Remove(PARAM_PREMIUM_102, pRecord->GetJobID());
    }
    int nRemain = 0;
    if (byDays)
        nRemain = (int)(SECONDS_PER_DAY * byDays - dwSeconds);
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_TICKET_STATE);
    if (!pMsg)
        return TRUE;
    if (!nRemain && !pRecord->GetData2())
    {
        int nData2 = pRecord->GetData2();
        int nJobID = pRecord->GetJobID();
        BYTE byCategory = pRecord->GetCategory();
        WriteTicketState(pMsg, byCategory, nJobID, nRemain, nData2);
    }
    else
    {
        BYTE byData4 = (BYTE)pRecord->GetData4();
        int nData2 = pRecord->GetData2();
        int nJobID = pRecord->GetJobID();
        BYTE byCategory = pRecord->GetCategory();
        WriteTicketState(pMsg, byCategory, nJobID, nRemain, nData2);
        pMsg->WriteBytes(&byData4, 1);
    }
    m_pPeer->SendMsg(pMsg);
    return TRUE;
}

// CTJ_PremiumKeeper::vf08. The whole seconds of the ticks are taken through 64-bit
// truncation; m_f1C is compared with 20.0 for equality (fElapsed is 1.0 from the manager).
int CTJ_PremiumKeeper::Update(float fElapsed)
{
    ITimedJobCommonData* pRecord = GetRecord();
    const RefObjItem* pRef = FindTicketItem(pRecord->GetJobID());
    BYTE byDays = (BYTE)pRecord->GetTimeToKeep();
    DWORD dwSeconds = (DWORD)pRecord->GetTimeToKeep() >> 8;
    m_f14 += fElapsed;
    DWORD dwWhole = (DWORD)(__int64)m_f14;
    if (dwWhole)
    {
        dwSeconds += dwWhole;
        m_f14 = (float)(m_f14 - (double)dwWhole);
    }

    int nRemain = 0;
    if (dwSeconds >= SECONDS_PER_DAY)
    {
        m_pPeer->LogItem(0x65, byDays, 0, 1, 0, NULL, (CGItem*)pRecord, NULL);
        if (byDays > 1)
        {
            if (!pRecord->GetData4())
            {
                OwnerParams(this).Set(PARAM_PREMIUM_102, 0, pRecord->GetJobID(),
                                      (float)pRef->Params[4].Param);
                OwnerParams(this).Set(PARAM_PREMIUM_100, 0, pRecord->GetJobID(),
                                      (float)pRef->Params[3].Param);
            }
            pRecord->SetData2(NextDayMinutes(pRecord, pRef, TRUE));
            --byDays;
        }
        else
        {
            pRecord->GetData4();
            OwnerParams(this).Remove(PARAM_PREMIUM_101, pRecord->GetJobID());
            pRecord->SetData2(NextDayMinutes(pRecord, pRef, FALSE));
            byDays = 0;
        }
        dwSeconds -= SECONDS_PER_DAY;
        if (byDays)
            nRemain = (int)(SECONDS_PER_DAY * byDays - dwSeconds);
        pRecord->SetTimeToKeep((int)(byDays | (dwSeconds << 8)));
        if (nRemain || pRecord->GetData2())
        {
            SaveTicket(this);
            SendTicketStateFull(this, nRemain);
        }
    }

    DWORD dwDays = byDays;
    pRecord->SetTimeToKeep((int)(byDays | (dwSeconds << 8)));
    WORD wHigh = (WORD)((DWORD)pRecord->GetData2() >> 16);
    WORD wLow = (WORD)pRecord->GetData2();
    BYTE byBonus = (BYTE)pRecord->GetData4();
    if (Slot15() && !byBonus)
    {
        m_f18 += fElapsed;
        DWORD dwMinutes = (DWORD)(__int64)m_f18;
        if (dwMinutes)
        {
            if (wHigh)
            {
                wHigh = dwMinutes > wHigh ? 0 : (WORD)(wHigh - dwMinutes);
                pRecord->SetData2((int)(((DWORD)wHigh << 16) | wLow));
            }
            else if (wLow)
            {
                wLow = dwMinutes > wLow ? 0 : (WORD)(wLow - dwMinutes);
                pRecord->SetData2((int)(((DWORD)wHigh << 16) | wLow));
            }
            else
            {
                OwnerParams(this).Remove(PARAM_PREMIUM_100, pRecord->GetJobID());
                OwnerParams(this).Remove(PARAM_PREMIUM_102, pRecord->GetJobID());
            }
            m_f18 = (float)(m_f18 - (double)dwMinutes);
        }
    }

    m_f0C += fElapsed;
    if (m_f0C >= 600.0f)
    {
        if (byDays)
            nRemain = (int)(SECONDS_PER_DAY * dwDays - dwSeconds);
        if (nRemain || pRecord->GetData2())
        {
            SaveTicket(this);
            SendTicketStateFull(this, nRemain);
        }
        m_f0C = (float)(m_f0C - 600.0);
    }

    if (!byDays)
    {
        OwnerParams(this).Remove(PARAM_PREMIUM_101, pRecord->GetJobID());
        if (!wHigh && !wLow)
        {
            // The ticket is used up.
            m_pPeer->LogItem(0x66, 0, 0, 0, 0, NULL, (CGItem*)pRecord, NULL);
            if (!byBonus)
            {
                OwnerParams(this).Remove(PARAM_PREMIUM_100, pRecord->GetJobID());
                OwnerParams(this).Remove(PARAM_PREMIUM_102, pRecord->GetJobID());
            }
            nRemain = 0;
            CMsg* pMsg = m_pPeer->AllocMsg(MSG_TICKET_STATE);
            if (pMsg)
            {
                int nData2 = pRecord->GetData2();
                int nJobID = pRecord->GetJobID();
                BYTE byCategory = pRecord->GetCategory();
                WriteTicketState(pMsg, byCategory, nJobID, nRemain, nData2);
                m_pPeer->SendMsg(pMsg);
            }
            return 0;
        }
    }

    if (!byBonus)
    {
        if (m_dw20 != 1)
            return 1;
        if (pRecord->GetData2())
        {
            m_f1C = fElapsed + m_f1C;
        }
        else
        {
            m_dw20 = 0;
            m_f1C = 0.0f;
        }
        if (20.0f == m_f1C)
        {
            // The bonus goes on: the minutes stop counting down.
            pRecord->SetData4(1);
            m_f1C = 0.0f;
            m_dw20 = 0;
            m_pPeer->LogItem(0x68, 0, 0, 0, 0, NULL, (CGItem*)pRecord, NULL);
            OwnerParams(this).Remove(PARAM_PREMIUM_100, pRecord->GetJobID());
            OwnerParams(this).Remove(PARAM_PREMIUM_102, pRecord->GetJobID());
            if (byDays)
                nRemain = (int)(SECONDS_PER_DAY * dwDays - dwSeconds);
            SendTicketStateFull(this, nRemain);
        }
    }
    else if (byBonus == 1 && m_dw20 == 1)
    {
        // The bonus goes off at once.
        pRecord->SetData4(0);
        m_dw20 = 0;
        m_pPeer->LogItem(0x67, 0, 0, 0, 0, NULL, (CGItem*)pRecord, NULL);
        OwnerParams(this).Set(PARAM_PREMIUM_102, 0, pRecord->GetJobID(),
                              (float)pRef->Params[4].Param);
        OwnerParams(this).Set(PARAM_PREMIUM_100, 0, pRecord->GetJobID(),
                              (float)pRef->Params[3].Param);
        if (byDays)
            nRemain = (int)(SECONDS_PER_DAY * dwDays - dwSeconds);
        SendTicketStateFull(this, nRemain);
    }
    return 1;
}

// CTJ_PremiumKeeper::vf09 (tail jump into CTimedJob's slot 9)
void CTJ_PremiumKeeper::Clear()
{
    m_f14 = 0.0f;
    m_f18 = 0.0f;
    CTimedJob::Clear();
}

// CTJ_PremiumKeeper::vf15
BYTE CTJ_PremiumKeeper::Slot15()
{
    if (((CGObj*)m_pOwner)->IsPC())
        return ((CGObj*)m_pOwner)->m_pLifeState[0x0D];
    BSAssertFail();
    return 0;
}
