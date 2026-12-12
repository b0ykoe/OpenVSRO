#include "SR_GameServer/TJ_SkillKeeper.h"


#include "SR_GameServer/AsyncQuery.h"              // AQ_BrutalQuery
#include "SR_GameServer/GObjPC.h"

#include <strsafe.h>
#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/SkillData.h"           // Skill::sSkillActor, sSkillActorData
#include "SR_GameServer/skill/SkillGlobal.h"         // EngageSkill, SKILLPTR_*

namespace
{

// ---------------------------------------------------------------------------------------------
// CTJ_SkillKeeper (chunk 8)

inline ITimedJobCommonData* RecordOf(CTimedJob* pJob)
{
    return (ITimedJobCommonData*)pJob->m_pRecord;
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

// A new parameter block of the job's action (sub_5A9AE0 and the stores of vf12).
Skill::sSkillActorData* NewSkillParams(const RefSkill* pSkill)
{
    Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
    pParams->dwHPCost = 0;
    pParams->dwMPCost = 0;
    pParams->byHwanCost = 0;
    pParams->pSkill = pSkill;
    pParams->byResultFlags = 0;
    return pParams;
}

// The statement of the record every 300 seconds of the job (AQ_BrutalQuery::Post of slot 1).
void SaveEvery300(CTJ_SkillKeeper* pJob)
{
    if (pJob->m_f0C < 300.0)
        return;
    pJob->m_f0C = (float)(pJob->m_f0C - 300.0);
    std::string strQuery;
    pJob->BuildSaveQuery(&strQuery);
    AQ_BrutalQuery::Post(strQuery.c_str());
}

}  // namespace

// The pool of the skill keepers (LINKGAP pass; its dynamic initializer 0x657000 sits in the
// range of TJ_CharParamKeeper.cpp): no init function, 500 per block, the name from its SetName
// instance 0x658D50.
CChunkAllocatorST<CTJ_SkillKeeper> g_TJSkillKeeperPool(NULL, 0, 500,
    "CTJ_SkillKeeper");                                             // 0xD15A58, initializer 0x657000

// 0x6500C0
#pragma warning(push)
#pragma warning(disable: 4355)  // the member trigger keeps a pointer to its job
CTJ_SkillKeeper::CTJ_SkillKeeper()
    : m_Trigger(this)
{
    m_Trigger.m_pfnTrigger = &CTJ_SkillKeeper::OnTrigger;
    m_fTick = 0.0f;
    m_bActive = 1;
    m_bStopRequested = 0;
}
#pragma warning(pop)

// CTJ_SkillKeeper::vf01 (0x6514A0)
INT_PTR CTJ_SkillKeeper::BuildSaveQuery(std::string* pstrQuery)
{
    INT_PTR nResult = GetRecordID();
    if (!nResult)
        return nResult;
    if (m_bActive)
        return CTimedJob::BuildSaveQuery(pstrQuery);
    char szQuery[0xC00];
    szQuery[0] = 0;
    if (StringCchPrintfA(szQuery, 0xC00, "DELETE _TIMEDJOB WHERE ID = %d",
                         GetRecordID()))
    {
        BSAssertFail();
    }
    pstrQuery->assign(szQuery, strlen(szQuery));
    return (INT_PTR)pstrQuery;
}

// CTJ_SkillKeeper::vf08 (0x6511D0): the whole seconds of the tick (64-bit truncation) leave it;
// the stop of an ended job (m_bActive 0 without a stop request) ends the buff of the job's
// skill and reports event 111 to the peer.
int CTJ_SkillKeeper::Update(float fElapsed)
{
    ITimedJobCommonData* pRecord = RecordOf(this);
    m_f0C = fElapsed + m_f0C;
    m_fTick = fElapsed + m_fTick;
    if (m_fTick > 1.0)
    {
        DWORD dwSeconds = (DWORD)(__int64)m_fTick;
        if (pRecord->GetData2() == 1)
        {
            DWORD dwNow = (DWORD)time(NULL);
            if ((DWORD)pRecord->GetTimeToKeep() <= dwNow)
            {
                m_bActive = 0;
                m_f0C = 0.0f;
                m_fTick = 0.0f;
            }
            else
            {
                m_fTick = (float)(m_fTick - (double)dwSeconds);
                SaveEvery300(this);
            }
        }
        else if (pRecord->GetData2())
        {
            BSAssertFail();
        }
        else if ((DWORD)pRecord->GetTimeToKeep() <= dwSeconds)
        {
            pRecord->SetTimeToKeep(0);
            m_f0C = 0.0f;
            m_bActive = 0;
            m_fTick = 0.0f;
        }
        else
        {
            pRecord->SetTimeToKeep(pRecord->GetTimeToKeep() - dwSeconds);
            m_fTick = (float)(m_fTick - (double)dwSeconds);
            SaveEvery300(this);
        }
    }
    if (!m_bActive && !m_bStopRequested)
    {
        CGObjChar* pOwner = (CGObjChar*)m_pOwner;
        Skill::sSkillActor* pBuff =
            pOwner->m_SkillBlock.FindBuff((DWORD)pRecord->GetJobID(), 0);
        if (pBuff)
            pBuff->End(1);
        // Slot 5 (LogItem): the record goes in the item argument (the binary pushes m_pRecord).
        m_pPeer->LogItem(111, 0, 0, 0, RecordOf(this)->GetJobID(), NULL, (CGItem*)m_pRecord,
                         NULL);
    }
    return m_bActive;
}

// CTJ_SkillKeeper::vf09 (0x650D20)
void CTJ_SkillKeeper::Clear()
{
    CTimedJob::Clear();
    m_fTick = 0.0f;
    m_bStopRequested = 0;
}

// CTJ_SkillKeeper::vf10 (0x650CE0).
void __stdcall CTJ_SkillKeeper::ReturnToPool()
{
    Clear();
    g_TJSkillKeeperPool.Free(this);
}

// CTJ_SkillKeeper::vf12 (0x650E70): the target block's +0x18 is the duration in ms and +0x1C the
// job's trigger; the action (state 0x3000, kind 2) joins the owner's buffs, the cast is announced
// (0xB070 kind 1, 0xB071 kind 1) and gets a second parameter block (the first goes back to its
// pool) whose action ID (+0x0C, as the pool left it) goes out with 0x3206 {8 and the COS game ID
// / 0, action ID, duration}; then the overlaps are set and the skill is engaged.
INT_PTR CTJ_SkillKeeper::Start()
{
    ITimedJobCommonData* pRecord = RecordOf(this);
    m_fTick = 0.0f;
    BOOL bValid = pRecord->GetTimeToKeep() != 0;
    if (pRecord->GetData2() == 1)
        bValid = (DWORD)time(NULL) < (DWORD)pRecord->GetTimeToKeep();
    if (!bValid)
    {
        m_bActive = 0;
        return TRUE;
    }
    // A job ID that is no skill ends the job like an expired one (the original reads the skill
    // through NULL below).
    if (!FindRefSkill((DWORD)RecordOf(this)->GetJobID()))
    {
        m_bActive = 0;
        return TRUE;
    }
    Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
    Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
    Skill::sSkillActor* pAction = Skill::sSkillActor::New();
    Skill::sSkillPreEngageData* pBlock = (Skill::sSkillPreEngageData*)pTargets;
    pBlock->dwMainTargetID = 0;
    pBlock->dwTargetID = 0;
    pBlock->byFlag = 12;
    DWORD* pdwDuration = &pTargets->dwDuration;
    LONG nSeconds;
    if (pRecord->GetData2() == 1)
    {
        CDateTime dtNow((__time32_t)time(NULL));
        CDateTime dtEnd((__time32_t)pRecord->GetTimeToKeep());
        CTimeSpan span(dtEnd - dtNow);
        nSeconds = span.GetTotalSeconds();
    }
    else
    {
        nSeconds = pRecord->GetTimeToKeep();
    }
    *pdwDuration = 1000 * nSeconds;
    pBlock->dwSkillID = (DWORD)pRecord->GetJobID();
    pTargets->pTrigger = &m_Trigger;
    const RefSkill* pSkill = FindRefSkill((DWORD)RecordOf(this)->GetJobID());
    if (*pdwDuration > *pSkill->ParamValueAt(SKILLPTR_dura))
    {
        const char* pszCode = pSkill->Basic_Code.c_str();
        if (CompareStringA(LOCALE_USER_DEFAULT, 0, pszCode, lstrlenA(pszCode),
                           "SKILL_MALL_PRE_APRU_4W_01",
                           lstrlenA("SKILL_MALL_PRE_APRU_4W_01")) != CSTR_EQUAL)
        {
            *pdwDuration = *pSkill->ParamValueAt(SKILLPTR_dura);
        }
    }
    pAction->pTargetBlock = pTargets;
    pAction->pData = pParams;
    pParams->dwHPCost = 0;
    pParams->dwMPCost = 0;
    pParams->byHwanCost = 0;
    pParams->pSkill = pSkill;
    pParams->byResultFlags = 0;
    pAction->wCastState = 0x3000;
    pAction->dwStartTick = GetTickCount();
    pAction->dwStage = 2;
    CGObjChar* pOwner = (CGObjChar*)m_pOwner;
    CGCharSkillBlock& block = pOwner->m_SkillBlock;
    block.AddAction(pAction);
    block.SendCastStart(pAction->pData, pAction->wCastState,
                        pAction->pTargetBlock);
    block.SendResult(1, 0, pAction->pData->dwActionID, 0);
    Skill::sSkillActorData* pNewParams = NewSkillParams(pSkill);
    Skill::sSkillActorData::Delete(&pAction->pData);
    pAction->pData = pNewParams;
    block.SendBuffData(pNewParams, pSkill);
    CMsg* pMsg = m_pPeer->AllocMsg(0x3206);
    if (pMsg)
    {
        BYTE byKind;
        if (GObj_Cast(pOwner)->IsPet())
        {
            DWORD dwGameID = GObj_Cast(pOwner)->GetGameID();
            byKind = 8;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&dwGameID, 4);
        }
        else
        {
            byKind = 0;
            pMsg->WriteBytes(&byKind, 1);
        }
        pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
        pMsg->WriteBytes(pdwDuration, 4);
        m_pPeer->SendMsg(pMsg);
    }
    pAction->dwStartTick = GetTickCount();
    const RefSkill* pRow = pSkill;
    if (pRow->Action_Overlap)
        block.SetOverlapBits((DWORD)pRow->Action_Overlap, 0);
    const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
    if (pOvl2)
        block.SetOverlapBits(*pOvl2, 0);
    EngageSkill(pOwner, pAction);
    m_bActive = 1;
    return TRUE;
}

// sub_651480
int CTJ_SkillKeeper::OnTrigger(DWORD_PTR dwKind, DWORD_PTR dwArg)
{
    if (dwKind == 1)
    {
        m_bActive = 0;
        m_bStopRequested = 1;
    }
    return 0;
}

// sub_650D40
BOOL CTJ_SkillKeeper::CanEngage(DWORD dwSkillID, CGObjChar* pChar)
{
    Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
    Skill::sSkillPreEngageData* pBlock = (Skill::sSkillPreEngageData*)pTargets;
    pBlock->byFlag = 0;
    pBlock->dwMainTargetID = 0;
    pBlock->dwTargetID = 0;
    pBlock->dwSkillID = dwSkillID;
    // An unknown skill ID is refused like a skill without 'dura' (the original reads it through
    // NULL).
    const RefSkill* pSkill = FindRefSkill(dwSkillID);
    const DWORD* pDura = pSkill ? pSkill->ParamValueAt(SKILLPTR_dura) : NULL;
    WORD wError;
    if (pDura)
    {
        if (pTargets->dwDuration > *pDura)
        {
            BSAssertFail();
            pTargets->dwDuration = *pSkill->ParamValueAt(SKILLPTR_dura);
        }
        wError = CheckSkillPreEngageCondition_2(pChar, pTargets, 255, NULL);
    }
    else
    {
        BSAssertFail();
        wError = 0x3003;
    }
    Skill::sSkillPreEngageData::Delete(&pTargets);
    if (wError)
    {
        if (GObj_Cast(pChar)->IsCOS())
        {
            CGObjChar* pOwner = ((CGObjCOS*)pChar)->m_pOwner;
            if (pOwner)
            {
                CMsg* pMsg = pOwner->AllocMsgForPeer(0xB070);
                BYTE byKind = 2;
                pMsg->WriteBytes(&byKind, 1);
                pMsg->WriteBytes(&wError, 2);
                pOwner->SendMsgToPeer(pMsg);
                return wError == 0;
            }
        }
        else
        {
            pChar->m_SkillBlock.SendError(wError);
        }
    }
    return wError == 0;
}


