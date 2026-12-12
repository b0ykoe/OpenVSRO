#include "SR_GameServer/CoolTime.h"

#include <string>
#include <string.h>
#include <time.h>
#include <strsafe.h>
#include <algorithm>
#include <list>
#include <map>
#include <stdlib.h>

#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery.h"              // AQ_BrutalQuery
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/TimedJobManager.h"
#include "BSLib/BSDebug.h"
#include "BSLib/DB/Database.h"             // CDBTable::FreeRecord
#include "ServerCommon/RefDataObj.h"            // RefObjItem::CoolTimeID
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/SkillData.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/Game.h"                // CGame::FindPCByJID
#include "SR_GameServer/AsyncJobMgr.h"         // AJ_POINT_RECORD::Get48
#include "SR_GameServer/GameAI.h"              // CGameAI::FindForRef
#include "SR_GameServer/CmdSrcNet.h"            // CCmdSource

// CoolTime.cpp: the cool times of a player (PC_BLOCK_1F40 / sCoolTimeInfo, TJ_PenaltyKeeper.h). The
// .obj 0x64B120 .. 0x6500A0 (files.tsv, cleanup pass); the file name is the one of the
// TJ_PenaltyKeeper.h comment (no __FILE__ anchor).

namespace
{

// The fields of the skill reference row the cool times read.
inline DWORD CoolSkill_GetID(const RefSkill* pSkill)
{
    return (DWORD)pSkill->ID;
}

inline BYTE CoolSkill_GetActivity(const RefSkill* pSkill)
{
    return pSkill->Basic_Activity;
}

inline DWORD CoolSkill_GetChainCode(const RefSkill* pSkill)
{
    return (DWORD)pSkill->Basic_ChainCode;
}

inline DWORD CoolSkill_GetActionDuration(const RefSkill* pSkill)
{
    return (DWORD)pSkill->Action_ActionDuration;
}

inline DWORD CoolSkill_GetReuseDelay(const RefSkill* pSkill)
{
    return (DWORD)pSkill->Action_ReuseDelay;
}

inline BYTE CoolSkill_GetCoolTimeGroup(const RefSkill* pSkill)
{
    return ((const BYTE*)&pSkill->Action_Overlap)[3];
}

inline DWORD CoolSkill_GetCastingTime(const RefSkill* pSkill)
{
    return (DWORD)pSkill->Action_CastingTime;
}

inline DWORD CoolSkill_GetCoolTime(const RefSkill* pSkill)
{
    return (DWORD)pSkill->Action_CoolTime;
}

// The DWORD +0x358 of the skill (meaning not known): a skill with it set and no reuse delay
// starts no cool time entry.
inline DWORD CoolSkill_GetDword358(const RefSkill* pSkill)
{
    return pSkill->ParamValueAt(0x358) != NULL;
}

// The record after its slot was cleared: written back while slots are left, else out of the set.
void CommitRecord(CInstanceTimedJob* pRecord, PC_BLOCK_1F40* pBlock, CInstanceTimedJob** ppRecord)
{
    if (pRecord->GetTimeToKeep())
    {
        std::string strQuery;
        pRecord->BuildUpdate(strQuery, -1);
        AQ_BrutalQuery::Post(strQuery.c_str());
    }
    else
    {
        pBlock->m_setRecord.erase(*ppRecord);
    }
}

// The entries of one cool time map in OnEnterWorld's packet.
void WriteCoolTimes(CMsg* pMsg, PC_BLOCK_1F40::CoolTimeMap& map)
{
    BYTE byCount = (BYTE)map.size();
    pMsg->WriteBytes(&byCount, 1);
    if (!byCount)
        return;
    for (PC_BLOCK_1F40::CoolTimeMap::iterator it = map.begin(); it != map.end(); ++it)
    {
        sCoolTimeInfo* pInfo = it->second;
        if (pInfo->pRecord)
        {
            DWORD dwKey = it->first;
            pMsg->WriteBytes(&dwKey, 4);
            pMsg->WriteBytes(&pInfo->dwDuration, 4);
        }
    }
}

// sub_404CA0 (asserts) + sub_46C1F0 on the skill map +0x888 of the reference data: NULL for an
// unknown ID.
const RefSkill* FindRefSkill(DWORD dwSkillID)
{
    const CReferenceData::RefSkillMap& skills =
        GetSingleton_CGameReferenceData()->m_mapSkill;
    CReferenceData::RefSkillMap::const_iterator it = skills.find(dwSkillID);
    return it == skills.end() ? NULL : it->second;
}

}  // namespace

// sub_64B7C0
void sCoolTimeInfo::ReleaseItemRecord(PC_BLOCK_1F40* pBlock)
{
    CInstanceTimedJob* pRec = pRecord;
    int nMask = pRec->GetTimeToKeep();
    switch (dwKind)
    {
    case 1:
        nMask ^= 1;
        pRecord->SetData1(0);
        pRecord->SetData2(0);
        pRecord->SetData3(0);
        pRecord->SetData4(0);
        pRecord->SetData5(0);
        break;
    case 2:
        nMask ^= 2;
        pRecord->SetData6(0);
        pRecord->SetData7(0);
        pRecord->SetData8(0);
        pRecord->SetSerial64(0);
        break;
    }
    pRecord->SetTimeToKeep(nMask);
    CommitRecord(pRecord, pBlock, &pRecord);
}

// sub_64B930
void sCoolTimeInfo::ReleaseSkillRecord(PC_BLOCK_1F40* pBlock)
{
    int nMask = pRecord->GetTimeToKeep();
    switch (dwKind)
    {
    case 1:
        nMask ^= 1;
        pRecord->SetData1(0);
        pRecord->SetData2(0);
        break;
    case 2:
        nMask ^= 2;
        pRecord->SetData3(0);
        pRecord->SetData4(0);
        break;
    case 4:
        nMask ^= 4;
        pRecord->SetData5(0);
        pRecord->SetData6(0);
        break;
    case 8:
        nMask ^= 8;
        pRecord->SetData7(0);
        pRecord->SetData8(0);
        break;
    case 0x10:
        nMask ^= 0x10;
        pRecord->SetSerial64(0);
        break;
    }
    pRecord->SetTimeToKeep(nMask);
    CommitRecord(pRecord, pBlock, &pRecord);
    pRecord = NULL;
}

// sub_64B5F0: the unsigned compares of the binary (the remaining time against 1000 * elapsed).
BOOL PC_BLOCK_1F40::RestoreItemCoolTime(DWORD dwRemain, CInstanceTimedJob* pRecord, DWORD dwKind,
                                        DWORD dwRefObjID, int nElapsed)
{
    const RefObjItem* pRef = reinterpret_cast<const RefObjItem*>(
        GetSingleton_CGameReferenceData()
            ->FindRefObj((int)dwRefObjID));
    if (!pRef || !dwRemain)
        return FALSE;
    DWORD dwLeft = dwRemain;
    if (nElapsed > 0)
    {
        DWORD dwElapsedMs = 1000 * nElapsed;
        if (dwRemain <= dwElapsedMs)
            return FALSE;
        dwLeft = dwRemain - dwElapsedMs;
    }
    if (dwLeft <= 3)
        return FALSE;
    sCoolTimeInfo* pInfo = g_CoolTimeInfoPool.Alloc();                 // sub_64CDD0
    BYTE byGroup = (BYTE)pRef->CoolTimeID;
    pInfo->dwKind = dwKind;
    pInfo->dwDuration = dwLeft;
    pInfo->dwStartTick = GetTickCount();
    pInfo->byGroup = byGroup;
    pInfo->pRecord = pRecord;
    m_mapItem[dwRefObjID] = pInfo;
    for (int nShift = 0; nShift < 32; nShift += 8)
    {
        BYTE byByte = (BYTE)((DWORD)pRef->CoolTimeID >> nShift);
        if (byByte)
            m_mapGroup[byByte] = pInfo;
    }
    return TRUE;
}

// sub_64B6E0
BOOL PC_BLOCK_1F40::RestoreSkillCoolTime(int nElapsed, CInstanceTimedJob* pRecord, DWORD dwKind,
                                         DWORD dwSkillID)
{
    const RefSkill* pSkill = FindRefSkill(dwSkillID);
    if (!pSkill)
        return FALSE;
    int nDelay = (int)CoolSkill_GetReuseDelay(pSkill);
    if (CoolSkill_GetActivity(pSkill) == 2)
    {
        int nAction = (int)CoolSkill_GetActionDuration(pSkill);
        if (nAction)
            nDelay -= nAction + (int)CoolSkill_GetCastingTime(pSkill);
    }
    if (nDelay <= 0)
        return FALSE;
    DWORD dwLeft = (DWORD)nDelay;
    if (nElapsed > 0)
    {
        DWORD dwElapsedMs = 1000 * nElapsed;
        if ((DWORD)nDelay <= dwElapsedMs)
            return FALSE;
        dwLeft = (DWORD)nDelay - dwElapsedMs;
    }
    if (dwLeft <= 3)
        return FALSE;
    BYTE byGroup = CoolSkill_GetCoolTimeGroup(pSkill);
    sCoolTimeInfo* pInfo = g_CoolTimeInfoPool.Alloc();                 // sub_64CDD0
    pInfo->dwKind = dwKind;
    pInfo->dwDuration = dwLeft;
    pInfo->dwStartTick = GetTickCount();
    pInfo->byGroup = byGroup;
    pInfo->pRecord = pRecord;
    m_mapSkill[dwSkillID] = pInfo;
    if (byGroup)
        m_mapGroup[byGroup] = pInfo;
    return TRUE;
}

// sub_64BC40: the elapsed seconds are now (_time32) less the start time of the slot. The last
// skill slot reads Serial64 twice (the low DWORD the start time, the high DWORD the skill ID).
int PC_BLOCK_1F40::RestoreFromRecord(CInstanceTimedJob* pRecord)
{
    DWORD dwSlots = (DWORD)pRecord->GetTimeToKeep();
    __time32_t tNow = 0;
    _time32(&tNow);
    BOOL bCleared = FALSE;
    if (pRecord->GetJobID() == 100)
    {
        if (dwSlots & 1)
        {
            int nElapsed = tNow - pRecord->GetData2();
            DWORD dwRemain = (DWORD)pRecord->GetData3();
            DWORD dwRefObjID = (DWORD)pRecord->GetData1();
            if (!RestoreItemCoolTime(dwRemain, pRecord, 1, dwRefObjID, nElapsed))
            {
                dwSlots ^= 1;
                pRecord->SetData1(0);
                pRecord->SetData2(0);
                pRecord->SetData3(0);
                pRecord->SetData4(0);
                pRecord->SetData5(0);
                bCleared = TRUE;
            }
        }
        if (dwSlots & 2)
        {
            int nElapsed = tNow - pRecord->GetData7();
            DWORD dwRemain = (DWORD)pRecord->GetData8();
            DWORD dwRefObjID = (DWORD)pRecord->GetData6();
            if (!RestoreItemCoolTime(dwRemain, pRecord, 2, dwRefObjID, nElapsed))
            {
                dwSlots ^= 2;
                pRecord->SetData6(0);
                pRecord->SetData7(0);
                pRecord->SetData8(0);
                pRecord->SetSerial64(0);
                bCleared = TRUE;
            }
        }
    }
    else if (pRecord->GetJobID() == 200)
    {
        if (dwSlots & 1)
        {
            int nElapsed = tNow - pRecord->GetData2();
            if (!RestoreSkillCoolTime(nElapsed, pRecord, 1, (DWORD)pRecord->GetData1()))
            {
                dwSlots ^= 1;
                pRecord->SetData1(0);
                pRecord->SetData2(0);
                bCleared = TRUE;
            }
        }
        if (dwSlots & 2)
        {
            int nElapsed = tNow - pRecord->GetData4();
            if (!RestoreSkillCoolTime(nElapsed, pRecord, 2, (DWORD)pRecord->GetData3()))
            {
                dwSlots ^= 2;
                pRecord->SetData3(0);
                pRecord->SetData4(0);
                bCleared = TRUE;
            }
        }
        if (dwSlots & 4)
        {
            int nElapsed = tNow - pRecord->GetData6();
            if (!RestoreSkillCoolTime(nElapsed, pRecord, 4, (DWORD)pRecord->GetData5()))
            {
                dwSlots ^= 4;
                pRecord->SetData5(0);
                pRecord->SetData6(0);
                bCleared = TRUE;
            }
        }
        if (dwSlots & 8)
        {
            int nElapsed = tNow - pRecord->GetData8();
            if (!RestoreSkillCoolTime(nElapsed, pRecord, 8, (DWORD)pRecord->GetData7()))
            {
                dwSlots ^= 8;
                pRecord->SetData7(0);
                pRecord->SetData8(0);
                bCleared = TRUE;
            }
        }
        if (dwSlots & 0x10)
        {
            int nElapsed = tNow - (int)pRecord->GetSerial64();
            DWORD dwSkillID = (DWORD)((unsigned __int64)pRecord->GetSerial64() >> 32);
            if (!RestoreSkillCoolTime(nElapsed, pRecord, 0x10, dwSkillID))
            {
                dwSlots ^= 0x10;
                pRecord->SetSerial64(0);
                bCleared = TRUE;
            }
        }
    }
    pRecord->SetTimeToKeep((int)dwSlots);
    if (pRecord->GetTimeToKeep())
    {
        if (bCleared)
        {
            std::string strQuery;
            pRecord->BuildUpdate(strQuery, -1);
            AQ_BrutalQuery::Post(strQuery.c_str());
        }
        m_setRecord.insert(pRecord);                                    // sub_64CF10
        return 1;
    }
    m_setRecord.erase(pRecord);                                         // sub_64CFF0
    return 0;
}

// sub_64C040: the group's slot is set to NULL through operator[] (only the byte that was found).
BOOL PC_BLOCK_1F40::IsCoolTimeOver(int nCoolTimeID, DWORD dwRefObjID)
{
    if (nCoolTimeID)
    {
        sCoolTimeInfo* pInfo = NULL;
        BYTE byGroup;
        int nShift = 0;
        for (;;)
        {
            byGroup = (BYTE)((DWORD)nCoolTimeID >> nShift);
            if (byGroup)
            {
                GroupMap::iterator it = m_mapGroup.find(byGroup);
                if (it != m_mapGroup.end())
                {
                    pInfo = it->second;
                    if (pInfo && pInfo->dwDuration)
                        break;
                }
            }
            nShift += 8;
            if (nShift >= 32)
                return TRUE;
        }
        if (pInfo->dwDuration <= GetTickCount() - pInfo->dwStartTick)
        {
            pInfo->dwDuration = 0;
            if (pInfo->pRecord)
                pInfo->ReleaseItemRecord(this);
            m_mapGroup[byGroup] = NULL;
            return TRUE;
        }
        return FALSE;
    }
    CoolTimeMap::iterator it = m_mapItem.find(dwRefObjID);
    if (it == m_mapItem.end())
        return TRUE;
    sCoolTimeInfo* pInfo = it->second;
    if (!pInfo->dwDuration)
        return TRUE;
    if (pInfo->dwDuration > GetTickCount() - pInfo->dwStartTick)
        return FALSE;
    if (pInfo->pRecord)
        pInfo->ReleaseItemRecord(this);
    pInfo->dwDuration = 0;
    return TRUE;
}

// sub_64C1A0
BOOL PC_BLOCK_1F40::IsSkillReady(const RefSkill* pSkill, int nFlag, BYTE bAnySkill)
{
    if ((!bAnySkill && !m_pOwner->m_SkillBlock.FindUsableSkill(CoolSkill_GetID(pSkill)))
        || !CoolSkill_GetReuseDelay(pSkill))
    {
        return TRUE;
    }
    if (GetTickCount() - m_dwCommonTick < m_dwCommonDelay
        || (nFlag && CoolSkill_GetActivity(pSkill) == 2 && CoolSkill_GetActionDuration(pSkill)
            && !CoolSkill_GetChainCode(pSkill) && GetTickCount() - m_dwChainTick < m_dwChainDelay))
    {
        return FALSE;
    }
    BYTE byGroup = CoolSkill_GetCoolTimeGroup(pSkill);
    if (byGroup)
    {
        GroupMap::iterator it = m_mapGroup.find(byGroup);
        if (it == m_mapGroup.end())
            return TRUE;
        sCoolTimeInfo* pInfo = it->second;
        if (!pInfo || !pInfo->dwDuration)
            return TRUE;
        if (pInfo->dwDuration <= GetTickCount() - pInfo->dwStartTick)
        {
            pInfo->dwDuration = 0;
            if (pInfo->pRecord)
                pInfo->ReleaseSkillRecord(this);
            m_mapGroup[byGroup] = NULL;
            return TRUE;
        }
        return FALSE;
    }
    CoolTimeMap::iterator it = m_mapSkill.find(CoolSkill_GetID(pSkill));
    if (it == m_mapSkill.end())
        return TRUE;
    sCoolTimeInfo* pInfo = it->second;
    if (!pInfo->dwDuration)
        return TRUE;
    if (pInfo->dwDuration > GetTickCount() - pInfo->dwStartTick)
        return FALSE;
    if (pInfo->pRecord)
        pInfo->ReleaseSkillRecord(this);
    pInfo->dwDuration = 0;
    return TRUE;
}

// sub_64B140
PC_BLOCK_1F40::PC_BLOCK_1F40()
    : m_pOwner(NULL)
{
    m_dwCommonTick = 0;
    m_dwCommonDelay = 0;
    m_dwChainTick = 0;
    m_dwChainDelay = 0;
}

// sub_64B2C0: the members in reverse order (nothing in the body).
PC_BLOCK_1F40::~PC_BLOCK_1F40()
{
}

// sub_64B340
void PC_BLOCK_1F40::Clear()
{
    m_pOwner = NULL;
    m_dwCommonTick = 0;
    m_dwCommonDelay = 0;
    m_dwChainTick = 0;
    m_dwChainDelay = 0;
    for (CoolTimeMap::iterator it = m_mapItem.begin(); it != m_mapItem.end(); ++it)
        g_CoolTimeInfoPool.Free(it->second);
    for (CoolTimeMap::iterator it = m_mapSkill.begin(); it != m_mapSkill.end(); ++it)
        g_CoolTimeInfoPool.Free(it->second);
    m_setRecord.clear();
    m_mapItem.clear();
    m_mapSkill.clear();
    m_mapGroup.clear();
}

// sub_64BAE0
void PC_BLOCK_1F40::OnEnterWorld()
{
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0x3077);
    // BUG(GS-2050): the count includes the entries that are skipped below.
    WriteCoolTimes(pMsg, m_mapItem);
    WriteCoolTimes(pMsg, m_mapSkill);
    m_pOwner->SendMsgToPeer(pMsg);
}

// sub_64CC40
PC_BLOCK_1F40* PC_BLOCK_1F40::ResetDelays()
{
    m_dwCommonTick = 0;
    m_dwCommonDelay = 0;
    m_dwChainTick = 0;
    m_dwChainDelay = 0;
    return this;
}

// GetTickCount_wrap_12 (0x64B120)
void sCoolTimeInfo::Set(DWORD dwNewKind, DWORD dwNewDuration, BYTE byNewGroup,
                        CInstanceTimedJob* pNewRecord)
{
    dwKind = dwNewKind;
    dwDuration = dwNewDuration;
    dwStartTick = GetTickCount();
    byGroup = byNewGroup;
    pRecord = pNewRecord;
}

// sub_64C320 (__thiscall block; RefObjID, CoolTimeID, duration, the serial as two DWORDs). The
// record loop is the one of StartSkillCoolTime with the JobID 100 records (TimeToKeep bits 1 /
// 2; a record whose mask is 3 is skipped); the group bytes are set before the mask.
void PC_BLOCK_1F40::StartItemCoolTime(DWORD dwRefObjID, int nCoolTimeID, int nCoolTime,
                                      __int64 nSerial)
{
    DWORD dwDuration = (DWORD)nCoolTime;
    if (!dwDuration)
        return;
    DWORD dwCoolTimeID = (DWORD)nCoolTimeID;
    int nSerialLow = (int)(DWORD)nSerial;
    int nSerialHigh = (int)(nSerial >> 32);
    sCoolTimeInfo* pInfo = NULL;
    CoolTimeMap::iterator itItem = m_mapItem.find(dwRefObjID);
    if (itItem != m_mapItem.end())
        pInfo = itItem->second;

    if (dwDuration < 300000)
    {
        if (!pInfo)
        {
            pInfo = g_CoolTimeInfoPool.Alloc();     // sub_64CDD0
            m_mapItem[dwRefObjID] = pInfo;
        }
        pInfo->Set(0, dwDuration, (BYTE)dwCoolTimeID, NULL);
        for (int nShift = 0; nShift < 32; nShift += 8)
        {
            BYTE byGroup = (BYTE)(dwCoolTimeID >> nShift);
            if (byGroup)
                m_mapGroup[byGroup] = pInfo;        // sub_64D1B0
        }
        return;
    }

    for (std::set<CInstanceTimedJob*>::iterator it = m_setRecord.begin(); it != m_setRecord.end();
         ++it)
    {
        CInstanceTimedJob* pRecord = *it;
        int nMask = pRecord->GetTimeToKeep();
        if (pRecord->GetJobID() != 100 || nMask == 3)
            continue;
        if (!pInfo)
        {
            pInfo = g_CoolTimeInfoPool.Alloc();
            m_mapItem[dwRefObjID] = pInfo;
        }
        __time32_t tNow = 0;
        DWORD dwKind;
        if (!(nMask & 1))
        {
            nMask |= 1;
            pRecord->SetData1((int)dwRefObjID);
            _time32(&tNow);
            pRecord->SetData2((int)tNow);
            pRecord->SetData3((int)dwDuration);
            pRecord->SetData4(nSerialHigh);
            pRecord->SetData5(nSerialLow);
            dwKind = 1;
        }
        else if (!(nMask & 2))
        {
            nMask |= 2;
            pRecord->SetData6((int)dwRefObjID);
            _time32(&tNow);
            pRecord->SetData7((int)tNow);
            pRecord->SetData8((int)dwDuration);
            pRecord->SetSerial64(nSerial);
            dwKind = 2;
        }
        else
        {
            // Both slots are used, but the mask has other bits set.
            BSAssertFail();
            continue;
        }
        pInfo->Set(dwKind, dwDuration, (BYTE)dwCoolTimeID, pRecord);
        for (int nShift = 0; nShift < 32; nShift += 8)
        {
            BYTE byGroup = (BYTE)(dwCoolTimeID >> nShift);
            if (byGroup)
                m_mapGroup[byGroup] = pInfo;
        }
        pRecord->SetTimeToKeep(nMask);
        std::string strQuery;
        pRecord->BuildUpdate(strQuery, -1);
        AQ_BrutalQuery::Post(strQuery.c_str());
        return;
    }

    // No record with a free slot: a new timed job (category 6, job ID 100) keeps the cool time.
    __time32_t tNow;
    _time32(&tNow);
    CGObjPC* pOwner = m_pOwner;
    if (pOwner->vf374())
    {
        ((CTimedJobManager*)pOwner->vf374())->AddJob(6, 100, 1, (int)dwRefObjID, (int)tNow,
                                                      (int)dwDuration, nSerialHigh, nSerialLow,
                                                      0, 0);
    }
}

// sub_64C700. The x87 code: the action time is an unsigned sum stored as float, the rest of the
// reuse delay a float, the scaled time a float (parameter * time / 100.0); both delays are
// truncated through 64-bit integers.
void PC_BLOCK_1F40::StartSkillCoolTime(const RefSkill* pSkill)
{
    if (!pSkill)
        return;

    DWORD dwDuration;
    DWORD dwChainDelay = 0;
    if (CoolSkill_GetActivity(pSkill) == 2 && CoolSkill_GetActionDuration(pSkill))
    {
        float fActionTime =
            (float)(DWORD)(CoolSkill_GetCastingTime(pSkill) + CoolSkill_GetActionDuration(pSkill));
        float fRemain = (float)((double)CoolSkill_GetReuseDelay(pSkill) - (double)fActionTime);
        float fScaled = (float)((double)m_pOwner->GetParam(140) * (double)fActionTime / 100.0);
        if (fRemain < 0.0f)
            fRemain = 0.0f;
        dwDuration = (DWORD)(__int64)((double)fScaled + (double)fRemain);
        dwChainDelay = (DWORD)(__int64)fScaled;
    }
    else
    {
        dwDuration = CoolSkill_GetReuseDelay(pSkill);
    }
    if (CoolSkill_GetCoolTime(pSkill))
    {
        m_dwCommonTick = GetTickCount();
        m_dwCommonDelay = CoolSkill_GetCoolTime(pSkill);
    }
    if (CoolSkill_GetActivity(pSkill) == 2 && CoolSkill_GetActionDuration(pSkill))
    {
        m_dwChainTick = GetTickCount();
        m_dwChainDelay = dwChainDelay;
    }
    if (!dwDuration && CoolSkill_GetDword358(pSkill))
        return;

    BYTE byGroup = CoolSkill_GetCoolTimeGroup(pSkill);
    DWORD dwSkillID = CoolSkill_GetID(pSkill);
    sCoolTimeInfo* pInfo = NULL;
    CoolTimeMap::iterator itSkill = m_mapSkill.find(dwSkillID);
    if (itSkill != m_mapSkill.end())
        pInfo = itSkill->second;

    if (dwDuration < 300000)
    {
        if (!pInfo)
        {
            pInfo = g_CoolTimeInfoPool.Alloc();     // sub_64CDD0
            m_mapSkill[dwSkillID] = pInfo;
        }
        pInfo->Set(0, dwDuration, byGroup, NULL);
        if (byGroup)
            m_mapGroup[byGroup] = pInfo;
        return;
    }

    for (std::set<CInstanceTimedJob*>::iterator it = m_setRecord.begin(); it != m_setRecord.end();
         ++it)
    {
        CInstanceTimedJob* pRecord = *it;
        int nMask = pRecord->GetTimeToKeep();
        if (pRecord->GetJobID() != 200 || nMask == 31)
            continue;
        if (!pInfo)
        {
            pInfo = g_CoolTimeInfoPool.Alloc();
            m_mapSkill[dwSkillID] = pInfo;
        }
        __time32_t tNow;
        DWORD dwKind;
        if (!(nMask & 1))
        {
            nMask |= 1;
            pRecord->SetData1((int)dwSkillID);
            _time32(&tNow);
            pRecord->SetData2((int)tNow);
            dwKind = 1;
        }
        else if (!(nMask & 2))
        {
            nMask |= 2;
            pRecord->SetData3((int)dwSkillID);
            _time32(&tNow);
            pRecord->SetData4((int)tNow);
            dwKind = 2;
        }
        else if (!(nMask & 4))
        {
            nMask |= 4;
            pRecord->SetData5((int)dwSkillID);
            _time32(&tNow);
            pRecord->SetData6((int)tNow);
            dwKind = 4;
        }
        else if (!(nMask & 8))
        {
            nMask |= 8;
            pRecord->SetData7((int)dwSkillID);
            _time32(&tNow);
            pRecord->SetData8((int)tNow);
            dwKind = 8;
        }
        else if (!(nMask & 0x10))
        {
            nMask |= 0x10;
            _time32(&tNow);
            pRecord->SetSerial64(((__int64)dwSkillID << 32) | (DWORD)tNow);
            dwKind = 0x10;
        }
        else
        {
            // The five slots are used, but the mask has other bits set.
            BSAssertFail();
            continue;
        }
        pInfo->Set(dwKind, dwDuration, byGroup, pRecord);
        pRecord->SetTimeToKeep(nMask);
        if (byGroup)
            m_mapGroup[byGroup] = pInfo;
        std::string strQuery;
        pRecord->BuildUpdate(strQuery, -1);
        AQ_BrutalQuery::Post(strQuery.c_str());
        return;
    }

    // No record with a free slot: a new timed job keeps the cool time.
    __time32_t tNow;
    _time32(&tNow);
    CGObjPC* pOwner = m_pOwner;
    if (pOwner->vf374())
    {
        ((CTimedJobManager*)pOwner->vf374())->AddJob(6, 200, 1, (int)dwSkillID, (int)tNow, 0, 0,
                                                      0, 0, 0);
    }
}

// ---------------------------------------------------------------------------------------------
// The pool of the cool time entries (LINKGAP pass; no init function, 500 per block, the name
// "CoolTimeInfo" from its SetName instance 0x64D360).
CChunkAllocatorST<sCoolTimeInfo> g_CoolTimeInfoPool(NULL, 0, 500,
    "CoolTimeInfo");                                                // 0xD159F8, initializer 0x64CC50
