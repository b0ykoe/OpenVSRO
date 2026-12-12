#include "SR_ShardManager/PartyManager.h"

#include <algorithm>

#include "BSLib/Util/TimeSpan.h"
#include "BSNet/NetEngine.h"


namespace
{

void SendAndRelease(DWORD_PTR dwSessionID, CMsg* pMsg)
{
    g_pNetEngine->SendMsg(dwSessionID, pMsg);
    g_pNetEngine->ReleaseMsg(pMsg);
}

// 0x3864 subtype 17 (result of a party matching join) to one user.
void SendMatchJoinResult(DWORD dwSessionID, DWORD dwJID, BYTE byKind, WORD wCode)
{
    CMsg* pMsg = CPartyManager::MakeNotify3864(17);
    if (!pMsg)
        BSAssertFail();
    *pMsg << dwJID << byKind << wCode;
    SendAndRelease(dwSessionID, pMsg);
}

}

// ---------------------------------------------------------------------------------------------
// helpers

BOOL CParty::IsCompatibleType(BYTE byType, BYTE byOther)
{
    switch (byType)
    {
    case 1:
    case 3:
        return byOther == 3 || byOther == 1;
    case 2:
        return byOther == 2;
    case 4:
        return byOther == 4;
    default:
        return FALSE;
    }
}

// ---------------------------------------------------------------------------------------------
// Party

CParty::CParty()
{
    m_byType = 0;
    m_dwMasterJID = 0;
    m_dwID = 0;
    m_vecMember.reserve(8);
}

CParty::~CParty()
{
    Clear();
}

void CParty::Clear()
{
    m_byType = 0;
    m_dwMasterJID = 0;
    m_dwID = 0;
    for (DWORD i = 0; i < m_vecMember.size(); ++i)
        m_vecMember[i]->GetPartyMemberInfo().Clear();
    m_vecMember.clear();
}

BOOL CParty::HasMember(CUser* pUser)
{
    return std::find(m_vecMember.begin(), m_vecMember.end(), pUser) != m_vecMember.end();
}

BOOL CParty::IsFull()
{
    if (m_byType & 1)
        return m_vecMember.size() == 8;
    return m_vecMember.size() == 4;
}

WORD CParty::InitWithTwoMembers(CUser* pMaster, DWORD dwID, CUser* pInvitee, BYTE byType)
{
    m_dwID = dwID;
    m_dwMasterJID = pMaster->GetJID();
    m_byType = byType;
    WORD wResult = AddMember(pMaster);
    if (wResult == 1)
        wResult = AddMember(pInvitee);
    return wResult;
}

WORD CParty::AddMember(CUser* pUser)
{
    if (HasMember(pUser) == 1)
        return PARTY_ERR_ALREADY_MEMBER;
    if (IsFull())
        return (m_byType & 1) ? PARTY_ERR_FULL_8 : PARTY_ERR_FULL_4;
    m_vecMember.push_back(pUser);
    pUser->GetPartyMemberInfo().m_dwPartyID = m_dwID;
    return 1;
}

int CParty::RemoveMemberAndNotify(CUser* pUser)
{
    if (m_vecMember.size() <= 2)
        BSAssertFail();
    pUser->GetPartyMemberInfo().Clear();

    std::vector<CUser*>::iterator it = std::find(m_vecMember.begin(), m_vecMember.end(), pUser);
    if (it == m_vecMember.end())
        return (int)m_vecMember.size();

    DWORD dwEntryID = pUser->GetMatchEntryID();
    m_vecMember.erase(it);
    CUser* pMaster = m_vecMember.front();
    m_dwMasterJID = pMaster->GetJID();
    if (dwEntryID)
    {
        PartyRegData* pEntry = GetSingleton_CPartyManager()->FindMatchEntry(dwEntryID);
        if (!pEntry)
            BSAssertFail();
        pEntry->m_dwMasterJID = pMaster->GetJID();
        pMaster->SetMatchEntryID(dwEntryID);
        pUser->SetMatchEntryID(0);
        CMsg* pMsg = CPartyManager::MakeNotify3864(18);
        *pMsg << m_dwID << pEntry->m_dwMasterJID << dwEntryID;
        SendAndRelease(pMaster->GetSessionID(), pMsg);
    }
    return (int)m_vecMember.size();
}

void CParty::WriteToMsg(CMsg* pMsg)
{
    *pMsg << m_dwID << m_dwMasterJID << m_byType << (BYTE)m_vecMember.size();
    for (DWORD i = 0; i < m_vecMember.size(); ++i)
    {
        CUser* pMember = m_vecMember.at(i);
        if (pMember)
            pMember->GetPartyMemberInfo().Write(pMsg, 0xFF);
    }
}

CUser* CParty::FindMemberByJID(DWORD dwJID)
{
    for (DWORD i = 0; i < m_vecMember.size(); ++i)
    {
        CUser* pMember = m_vecMember.at(i);
        if (!pMember)
            BSAssertFail();
        if (pMember->GetJID() == dwJID)
            return pMember;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// PartyRegData

void PartyRegData::Reset()
{
    m_pParty = NULL;
    m_dwMasterJID = 0;
    m_dwRegTime = 0;
    m_bJoinPending = 0;
    m_strTitle.clear();
    m_byMaxLevel = 0;
    m_byMinLevel = 0;
    m_byPurpose = 0;
    m_byPartyType = 0;
    m_dwPartyID = 0;
    m_dwID = 0;
}

BOOL PartyRegData::WriteToMsg(CMsg* pMsg)
{
    if (!this)
        BSAssertFail();
    CUser* pMaster = GetSingleton_CClientManager()->FindUserByJID(m_dwMasterJID);
    if (!pMaster)
        return FALSE;
    *pMsg << m_dwID << m_dwRegTime;

    const char* pszName;
    if (m_byPurpose == 2 || m_byPurpose == 3)
    {
        if (m_pParty)
        {
            CUser* pPartyMaster = m_pParty->FindMemberByJID(m_pParty->m_dwMasterJID);
            if (!pPartyMaster)
                return FALSE;
            const std::string& strName = pPartyMaster->GetPartyMemberInfo().m_strName;
            if (strName.empty())
                BSAssertFail();
            pszName = strName.c_str();
        }
        else
        {
            const std::string& strName = pMaster->GetMatchName();
            if (strName.empty())
                BSAssertFail();
            pszName = strName.c_str();
        }
    }
    else
    {
        pszName = pMaster->GetCharName();
    }
    *pMsg << pszName;

    BYTE byCount = m_pParty ? (BYTE)m_pParty->m_vecMember.size() : 1;
    *pMsg << pMaster->GetCountry() << byCount << m_byPartyType << m_byPurpose << m_byMinLevel
          << m_byMaxLevel << m_strTitle.c_str();
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CPartyManager

CPartyManager::CPartyManager()
{
    m_dwPartyIDCounter = 0;
}

CPartyManager::~CPartyManager()
{
    m_hashParty.clear();
}

// 0x89A558: the static instance (dynamic initializer 0x7790B0 = the inlined constructor 0x44E560,
// atexit 0x77C150). It was missing: g_pPartyManager stayed NULL.
CPartyManager g_PartyManager;

PartyRegData* CPartyManager::FindMatchEntry(DWORD dwEntryID)
{
    PartyMatchMap::iterator it = m_mapMatchEntry.find(dwEntryID);
    if (it == m_mapMatchEntry.end())
        return NULL;
    return it->second;
}

void CPartyManager::SendToShardAndFree(CMsg* pMsg, DWORD dwParam)
{
    if (!g_pMainProcess)
        BSAssertFail();
    g_pMainProcess->BroadcastToGameServers(pMsg, dwParam);     // releases the message
}

void CPartyManager::SendPartyInfo(CMsg* pMsg, CParty* pParty)
{
    DWORD dwJID;
    *pMsg >> dwJID;
    CUser* pMember = pParty->FindMemberByJID(dwJID);
    if (!pMember)
        return;
    sPartyMemberInfo* pInfo = &pMember->GetPartyMemberInfo();
    BYTE byMask = pInfo->Read(pMsg);
    CMsg* pNotify = MakeNotify3864(6);
    *pNotify << pParty->m_dwID << dwJID;
    pInfo->Write(pNotify, byMask);
    SendToShardAndFree(pNotify, 0);
}

CMsg* CPartyManager::MakeNotify3864(BYTE bySubType)
{
    CMsg* pMsg = g_pNetEngine->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_PARTY_NOTIFY);
    *pMsg << bySubType;
    return pMsg;
}

CMsg* CPartyManager::MakeReplyB866(DWORD dwRequestID)
{
    CMsg* pMsg = g_pNetEngine->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_PARTY_ACK);
    *pMsg << dwRequestID;
    return pMsg;
}

void CPartyManager::OnPartyNotifyRelay(CMsg* pMsg)
{
    std::string strFirst;
    std::string strSecond;
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    if (FindParty(dwPartyID))
    {
        *pMsg >> strFirst >> strSecond;
        CMsg* pNotify = MakeNotify3864(7);
        *pNotify << dwPartyID << strFirst.c_str() << strSecond.c_str();
        SendToShardAndFree(pNotify, 0);
    }
}

CParty* CPartyManager::CreateParty(CUser* pMaster, CUser* pInvitee, BYTE byType, WORD* pwResult)
{
    if (m_dwPartyIDCounter++ == 0xFFFFFFFF)
        m_dwPartyIDCounter = 1;
    DWORD dwID = m_dwPartyIDCounter;
    if (!dwID)
    {
        *pwResult = 2;
        return NULL;
    }
    if (m_hashParty.find(dwID) != m_hashParty.end())
    {
        *pwResult = 2;
        return NULL;
    }
    CParty* pParty = m_PartyPool.Alloc();
    if (!pParty)
    {
        *pwResult = 2;
        return NULL;
    }
    WORD wResult = pParty->InitWithTwoMembers(pMaster, dwID, pInvitee, byType);
    *pwResult = wResult;
    if (wResult != 1)
    {
        pParty->Clear();
        m_PartyPool.Free(pParty);
        return NULL;
    }
    *pwResult = 1;
    m_hashParty.insert(PartyHash::value_type(dwID, pParty));
    return pParty;
}

CParty* CPartyManager::FindParty(DWORD dwPartyID)
{
    PartyHash::iterator it = m_hashParty.find(dwPartyID);
    if (it == m_hashParty.end())
        return NULL;
    return it->second;
}

void CPartyManager::DisbandParty(DWORD dwPartyID)
{
    WORD wReason = PARTY_ERR_DISBANDED;
    PartyHash::iterator it = m_hashParty.find(dwPartyID);
    if (it == m_hashParty.end())
        return;
    CParty* pParty = it->second;
    CMsg* pNotify = MakeNotify3864(1);
    *pNotify << pParty->m_dwID << wReason;
    SendToShardAndFree(pNotify, 0);

    CUser* pMaster = GetSingleton_CClientManager()->FindUserByJID(pParty->m_dwMasterJID);
    if (pMaster && pMaster->GetMatchEntryID())
    {
        RemoveMatchEntry(pMaster, pMaster->GetMatchEntryID());
        RebuildMatchListCache();
    }
    pParty->Clear();
    m_PartyPool.Free(pParty);
    m_hashParty.erase(it);
}

void CPartyManager::OnPartyRequest(CMsg* pMsg)
{
    BYTE bySubType;
    *pMsg >> bySubType;
    switch (bySubType)
    {
    case 0:
        OnCreateParty(pMsg);
        break;
    case 2:
        OnJoinParty(pMsg);
        break;
    case 10:
        OnRegisterPartyMatch(pMsg);
        break;
    case 11:
        OnModifyPartyMatch(pMsg);
        break;
    case 12:
        OnDeletePartyMatch(pMsg);
        break;
    case 13:
        OnPartyMatchList(pMsg);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void CPartyManager::OnCreateParty(CMsg* pMsg)
{
    DWORD dwSessionID = pMsg->m_dwSessionID;
    CParty* pParty = NULL;
    DWORD dwResult = 2;
    DWORD dwRequestID = 0;
    BYTE byMatchType;
    *pMsg >> dwRequestID >> byMatchType;
    CMsg* pReply = MakeReplyB866(dwRequestID);

    sPartyMemberInfo infoMaster;
    sPartyMemberInfo infoInvitee;
    infoMaster.Read(pMsg);
    infoInvitee.Read(pMsg);
    CUser* pMaster = GetSingleton_CClientManager()->FindUserByJID(infoMaster.m_dwID);
    CUser* pInvitee = GetSingleton_CClientManager()->FindUserByJID(infoInvitee.m_dwID);
    if (!pMaster || !pInvitee)
    {
        dwResult = PARTY_ERR_NO_USER;
    }
    else if (pMaster->GetPartyMemberInfo().m_dwPartyID)
    {
        dwResult = PARTY_ERR_ALREADY_IN_PARTY;
    }
    else if (pInvitee->GetPartyMemberInfo().m_dwPartyID)
    {
        dwResult = PARTY_ERR_TARGET_IN_PARTY;
    }
    else if (!CParty::IsCompatibleType(infoMaster.m_bPartyType, infoInvitee.m_bPartyType))
    {
        dwResult = PARTY_ERR_TYPE;
    }
    else if (pMaster->GetMatchEntryID() &&
             FindMatchEntry(pMaster->GetMatchEntryID())->m_byPartyType != byMatchType)
    {
        dwResult = PARTY_ERR_MATCH_TYPE;
    }
    else
    {
        PartyMemberInfo_Copy(&pMaster->GetPartyMemberInfo(), &infoMaster);
        PartyMemberInfo_Copy(&pInvitee->GetPartyMemberInfo(), &infoInvitee);
        WORD wResult = (WORD)dwResult;
        pParty = CreateParty(pMaster, pInvitee, byMatchType, &wResult);
        dwResult = wResult;
        if (wResult != 1)
        {
            if (pParty)
                BSAssertFail();
        }
        else
        {
            if (!pParty)
                BSAssertFail();
            if (pMaster->GetMatchEntryID())
            {
                PartyRegData* pEntry = FindMatchEntry(pMaster->GetMatchEntryID());
                if (!pEntry)
                    BSAssertFail();
                pEntry->m_pParty = pParty;
                pEntry->m_dwPartyID = pParty->m_dwID;
                RebuildMatchListCache();
            }
            *pReply << (BYTE)1 << pParty->m_dwID;
            SendAndRelease(dwSessionID, pReply);
            CMsg* pNotify = MakeNotify3864(8);
            pParty->WriteToMsg(pNotify);
            SendToShardAndFree(pNotify, dwSessionID);
            return;
        }
    }

    pMsg->SkipRemaining();
    if (pParty)
    {
        pParty->Clear();
        m_PartyPool.Free(pParty);
    }
    *pReply << (BYTE)2 << (WORD)dwResult;
    SendAndRelease(dwSessionID, pReply);
}

void CPartyManager::OnJoinParty(CMsg* pMsg)
{
    DWORD dwSessionID = pMsg->m_dwSessionID;
    sPartyMemberInfo info;
    DWORD dwResult;
    DWORD dwPartyID;
    *pMsg >> dwResult >> dwPartyID;     // the request ID, then the result code in the same slot
    CMsg* pReply = MakeReplyB866(dwResult);

    CParty* pParty = FindParty(dwPartyID);
    if (!pParty)
    {
        dwResult = PARTY_ERR_NO_PARTY;
    }
    else
    {
        info.Read(pMsg);
        CUser* pMaster = pParty->FindMemberByJID(pParty->m_dwMasterJID);
        CUser* pUser = NULL;
        if (!pMaster)
        {
            dwResult = PARTY_ERR_NO_PARTY;
        }
        else if (!CParty::IsCompatibleType(pMaster->GetPartyMemberInfo().m_bPartyType,
                                         info.m_bPartyType))
        {
            dwResult = PARTY_ERR_TYPE;
        }
        else if (!(pUser = GetSingleton_CClientManager()->FindUserByJID(info.m_dwID)))
        {
            dwResult = PARTY_ERR_NO_USER;
        }
        else if (pUser->GetMatchEntryID())
        {
            dwResult = PARTY_ERR_HAS_MATCH_ENTRY;
        }
        else
        {
            dwResult = pParty->AddMember(pUser);
            if ((WORD)dwResult == 1)
            {
                info.m_dwPartyID = pParty->m_dwID;
                PartyMemberInfo_Copy(&pUser->GetPartyMemberInfo(), &info);
                pMaster = pParty->FindMemberByJID(pParty->m_dwMasterJID);
                if (!pMaster)
                    BSAssertFail();
                if (pMaster->GetMatchEntryID())
                    RebuildMatchListCache();
                *pReply << (BYTE)1;
                SendAndRelease(dwSessionID, pReply);
                CMsg* pNotify = MakeNotify3864(2);
                *pNotify << dwPartyID;
                info.Write(pNotify, 0xFF);
                SendToShardAndFree(pNotify, 0);
                return;
            }
        }
    }

    pMsg->SkipRemaining();
    *pReply << (BYTE)2 << (WORD)dwResult;
    SendAndRelease(dwSessionID, pReply);
}

void CPartyManager::OnPartyNotify(CMsg* pMsg)
{
    BYTE bySubType;
    *pMsg >> bySubType;
    switch (bySubType)
    {
    case 3:
        OnLeaveParty(pMsg);
        break;
    case 6:
        OnPartyInfoRequest(pMsg);
        break;
    case 7:
        OnPartyNotifyRelay(pMsg);
        break;
    default:
        BSAssertFail();
        break;
    }
    pMsg->SkipRemaining();
}

void CPartyManager::OnPartyInfoRequest(CMsg* pMsg)
{
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    CParty* pParty = FindParty(dwPartyID);
    if (pParty)
        SendPartyInfo(pMsg, pParty);
    pMsg->SkipRemaining();
}

void CPartyManager::OnLeaveParty(CMsg* pMsg)
{
    DWORD dwPartyID, dwJID;
    BYTE byReason;
    *pMsg >> dwPartyID >> dwJID >> byReason;
    RemoveMember(dwPartyID, dwJID, byReason);
}

void CPartyManager::RemoveMember(DWORD dwPartyID, DWORD dwJID, BYTE byReason)
{
    CParty* pParty = FindParty(dwPartyID);
    if (!pParty)
        return;
    CUser* pMember = pParty->FindMemberByJID(dwJID);
    if (!pMember)
        return;
    if (pParty->m_vecMember.size() == 2)
    {
        DisbandParty(dwPartyID);
        return;
    }
    CMsg* pNotify = MakeNotify3864(3);
    *pNotify << pParty->m_dwID << dwJID << byReason;
    SendToShardAndFree(pNotify, 0);
    pParty->RemoveMemberAndNotify(pMember);
    RebuildMatchListCache();
}

WORD CPartyManager::OnPartyMatchJoinRequest(DWORD dwRequesterJID, DWORD dwOpcode, CMsg* pMsg)
{
    CUser* pRequester = GetSingleton_CClientManager()->FindUserByJID(dwRequesterJID);
    if (!pRequester)
        return 2;
    trs_party_job* pJob = trs_party_job_Alloc();
    WORD wResult;

    if ((WORD)dwOpcode == MSG_PARTY_MATCH_JOIN_REQ)
    {
        if (pRequester->GetPartyMemberInfo().m_dwPartyID)
        {
            wResult = PARTY_ERR_TARGET_IN_PARTY;
            goto release;
        }
        if (pRequester->GetMatchEntryID())
        {
            wResult = PARTY_ERR_HAS_MATCH_ENTRY;
            goto release;
        }
        sPartyInfo* pInfo = &pJob->m_Info;
        pInfo->Reset();
        PartyMatchJoinRequest_ReadFromMsg(pMsg, pInfo);
        PartyRegData* pEntry = FindMatchEntry(pInfo->m_dwPartyID);
        if (!pEntry)
        {
            wResult = PARTY_ERR_NO_MATCH_ENTRY;
            goto release;
        }
        CParty* pParty = pEntry->m_pParty;
        if (pParty)
        {
            if (pParty->IsFull())
            {
                wResult = (pParty->m_byType & 1) ? PARTY_ERR_FULL_8 : PARTY_ERR_FULL_4;
                goto release;
            }
            CUser* pMaster = pParty->FindMemberByJID(pParty->m_dwMasterJID);
            if (!pMaster)
            {
                wResult = PARTY_ERR_NO_MATCH_ENTRY;
                goto release;
            }
            if (!CParty::IsCompatibleType(pMaster->GetPartyMemberInfo().m_bPartyType,
                                        pInfo->m_bSetting))
            {
                wResult = PARTY_ERR_TYPE;
                goto release;
            }
        }
        if (!PartyMatch_IsJoinAllowed(pInfo->m_bSetting, pEntry->m_byPurpose))
        {
            wResult = PARTY_ERR_TYPE;
            goto release;
        }
        BYTE byLevel = pInfo->m_Member.m_bLevel;
        if (pEntry->m_byMinLevel > byLevel || pEntry->m_byMaxLevel < byLevel)
        {
            wResult = PARTY_ERR_LEVEL;
            goto release;
        }
        if (pEntry->m_bJoinPending)
        {
            wResult = PARTY_ERR_JOIN_PENDING;
            goto release;
        }
        CUser* pEntryMaster = GetSingleton_CClientManager()->FindUserByJID(pEntry->m_dwMasterJID);
        if (!pEntryMaster)
        {
            wResult = PARTY_ERR_NO_MASTER;
            goto release;
        }
        pEntry->m_bJoinPending = 1;
        pJob->Init(dwRequesterJID, (WORD)dwOpcode, pEntry->m_dwMasterJID, 15.0f, 0, 0);
        pJob->m_dwTargetSessionID = pEntryMaster->GetSessionID();
    }
    else if ((WORD)dwOpcode == MSG_PARTY_MATCH_INVITE_REQ)
    {
        DWORD dwWorldLayer;
        float fTimeout;
        *pMsg >> dwWorldLayer >> fTimeout;
        CParty* pParty =
            GetSingleton_CPartyManager()->FindParty(pRequester->GetPartyMemberInfo().m_dwPartyID);
        if (!pParty)
        {
            wResult = PARTY_ERR_NO_PARTY;
            goto release;
        }
        if (dwRequesterJID != pParty->m_dwMasterJID)
        {
            wResult = PARTY_ERR_NO_MASTER;
            goto release;
        }
        pJob->Init(dwRequesterJID, (WORD)dwOpcode, 0, fTimeout, 0, 0);
        pJob->m_Summon.m_dwWorldLayer = dwWorldLayer;
        std::vector<CUser*> vecMember(pParty->m_vecMember);
        for (DWORD i = 0; i < vecMember.size(); ++i)
        {
            CUser* pMember = vecMember[i];
            if (!pMember)
            {
                wResult = PARTY_ERR_NO_USER;
                goto release;
            }
            if (dwRequesterJID != pMember->GetJID())
                pJob->AddParticipantJID(pMember->GetJID());
        }
    }
    else
    {
        BSAssertFail();
        wResult = 2;
        goto release;
    }

    if (GetSingleton_COverlappedJobMgr()->StartJob(pJob, pRequester, pMsg))
        return 1;
    pJob->Release();
    return 2;

release:
    pJob->Release();
    return wResult;
}

void CPartyManager::OnPartyMatchJoinAnswer(trs_party_job* pJob, BYTE byAnswer)
{
    if (byAnswer != 1)
    {
        if (byAnswer != 0 && byAnswer != 2)
        {
            BSAssertFail();
            return;
        }
        CUser* pRequester = GetSingleton_CClientManager()->FindUserByJID(pJob->m_dwRequesterJID);
        if (pRequester)
        {
            SendMatchJoinResult(pRequester->GetSessionID(), pRequester->GetJID(), 1, byAnswer);
            PartyRegData* pEntry = FindMatchEntry(pJob->m_Info.m_dwPartyID);
            if (pEntry)
                pEntry->m_bJoinPending = 0;
        }
        return;
    }

    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(pJob->m_dwRequesterJID);
    CUser* pMaster = GetSingleton_CClientManager()->FindUserByJID(pJob->m_dwTargetJID);
    if (!pUser && pMaster)
    {
        SendMatchJoinResult(pMaster->GetSessionID(), pMaster->GetJID(), 2, PARTY_ERR_NO_USER);
        return;
    }
    if (!pMaster)
    {
        // With both users gone there is nobody to tell (the original reads the NULL requester).
        if (pUser)
            SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 2, PARTY_ERR_NO_USER);
        return;
    }

    // BUG(SM-242): the failures below leave the entry's join-pending flag set.
    PartyRegData* pEntry = FindMatchEntry(pJob->m_Info.m_dwPartyID);
    if (!pEntry)
    {
        SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 2, PARTY_ERR_NO_MATCH_ENTRY);
        SendMatchJoinResult(pMaster->GetSessionID(), pMaster->GetJID(), 2,
                            PARTY_ERR_NO_MATCH_ENTRY);
        return;
    }

    if (pMaster->GetPartyMemberInfo().m_dwPartyID)
    {
        CParty* pParty = FindParty(pMaster->GetPartyMemberInfo().m_dwPartyID);
        if (!pParty)
        {
            SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 2, PARTY_ERR_NO_PARTY);
            SendMatchJoinResult(pMaster->GetSessionID(), pMaster->GetJID(), 2,
                                PARTY_ERR_NO_PARTY);
            return;
        }
        WORD wResult = pParty->AddMember(pUser);
        if (wResult != 1)
        {
            SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 2, wResult);
            SendMatchJoinResult(pMaster->GetSessionID(), pMaster->GetJID(), 2, wResult);
            return;
        }
        pJob->m_Info.m_Member.m_dwPartyID = pParty->m_dwID;
        PartyMemberInfo_Copy(&pUser->GetPartyMemberInfo(), &pJob->m_Info.m_Member);
        pEntry->m_bJoinPending = 0;
        SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 1, byAnswer);
        SendMatchJoinResult(pMaster->GetSessionID(), pMaster->GetJID(), 1, byAnswer);
        CMsg* pNotify = MakeNotify3864(16);
        *pNotify << pParty->m_dwID;
        pJob->m_Info.m_Member.Write(pNotify, 0xFF);
        SendToShardAndFree(pNotify, 0);
        RebuildMatchListCache();
        return;
    }

    PartyMemberInfo_Copy(&pUser->GetPartyMemberInfo(), &pJob->m_Info.m_Member);
    PartyMemberInfo_Copy(&pMaster->GetPartyMemberInfo(), &pJob->m_Master);
    WORD wResult = 1;
    CParty* pParty = CreateParty(pMaster, pUser, pEntry->m_byPartyType, &wResult);
    if (wResult != 1)
    {
        SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 2, wResult);
        SendMatchJoinResult(pMaster->GetSessionID(), pMaster->GetJID(), 2, wResult);
        return;
    }
    pEntry->m_pParty = pParty;
    pEntry->m_dwPartyID = pParty->m_dwID;
    pEntry->m_bJoinPending = 0;
    SendMatchJoinResult(pUser->GetSessionID(), pUser->GetJID(), 1, byAnswer);
    // BUG(SM-241): the master's notice carries the requester's JID, not the master's.
    SendMatchJoinResult(pMaster->GetSessionID(), pUser->GetJID(), 1, byAnswer);
    CMsg* pNotify = MakeNotify3864(15);
    pParty->WriteToMsg(pNotify);
    SendToShardAndFree(pNotify, 0);
    RebuildMatchListCache();
}

// ---------------------------------------------------------------------------------------------
// Party matching board

namespace
{

// Error reply of the board requests: the rest of the request is dropped, then 2 and the code.
void SendMatchError(CMsg* pMsg, CMsg* pReply, DWORD dwSessionID, WORD wCode)
{
    pMsg->SkipRemaining();
    *pReply << (BYTE)2 << wCode;
    SendAndRelease(dwSessionID, pReply);
}

void SendMatchOk(CMsg* pReply, DWORD dwSessionID, DWORD dwEntryID)
{
    *pReply << (BYTE)1 << dwEntryID;
    SendAndRelease(dwSessionID, pReply);
}

// The inlined pool free of the board: the entry is reset first.
void FreeMatchEntry(CChunkAllocatorST<PartyRegData>& pool, PartyRegData* pEntry)
{
    pEntry->Reset();
    pool.Free(pEntry);
}

}

BYTE PartyMatchJoinRequest_ReadFromMsg(CMsg* pMsg, sPartyInfo* pInfo)
{
    *pMsg >> pInfo->m_dwPartyID >> pInfo->m_dw04 >> pInfo->m_dw08 >> pInfo->m_bSetting;
    return pInfo->m_Member.Read(pMsg);
}

void CPartyManager::ExpireMatchEntries()
{
    BOOL bExpired = FALSE;
    CDateTime dtNow(_time32(NULL));
    PartyMatchMap::iterator it = m_mapMatchEntry.begin();
    while (it != m_mapMatchEntry.end())
    {
        PartyRegData* pEntry = it->second;
        if (!pEntry)
            BSAssertFail();
        if (pEntry->m_bJoinPending ||
            (dtNow - CDateTime((__time32_t)pEntry->m_dwRegTime)).GetTotalMinutes() <= 60)
        {
            ++it;
            continue;
        }
        bExpired = TRUE;
        CUser* pMaster = GetSingleton_CClientManager()->FindUserByJID(pEntry->m_dwMasterJID);
        if (!pMaster)
        {
            BSAssertFail();
            ++it;
            continue;
        }
        PartyMatchMap::iterator itNext = it;
        ++itNext;
        CMsg* pNotify = g_pNetEngine->AllocMsg(FALSE);
        pNotify->SetOpcode(MSG_PARTY_MATCH_EXPIRED);
        *pNotify << pMaster->GetJID();
        SendAndRelease(pMaster->GetSessionID(), pNotify);
        if (RemoveMatchEntry(pMaster, pEntry->m_dwID) == 1)
            it = itNext;
        else
            ++it;
    }
    if (bExpired)
        RebuildMatchListCache();
}

void CPartyManager::OnRegisterPartyMatch(CMsg* pMsg)
{
    DWORD dwSessionID = pMsg->m_dwSessionID;
    DWORD dwRequestID, dwJID;
    *pMsg >> dwRequestID >> dwJID;
    PartyRegData settings;
    DWORD dwEntryID = 0;
    CMsg* pReply = MakeReplyB866(dwRequestID);
    if (!pReply)
        BSAssertFail();

    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
    {
        SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_USER);
        return;
    }
    if (pUser->GetMatchEntryID())
    {
        SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_ENTRY_EXISTS);
        return;
    }
    settings.ReadFromMsg(pMsg);

    WORD wResult;
    DWORD dwPartyID = pUser->GetPartyMemberInfo().m_dwPartyID;
    if (dwPartyID)
    {
        // A party ID without party answers 0x2C0D (the original reads through NULL).
        CParty* pParty = FindParty(dwPartyID);
        if (!pParty)
        {
            SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_PARTY);
            return;
        }
        if (pParty->m_byType != settings.m_byPartyType)
        {
            SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_MATCH_TYPE);
            return;
        }
        wResult = RegisterMatchEntryForParty(&dwEntryID, pUser, &settings);
    }
    else
    {
        std::string strName;
        *pMsg >> strName;
        wResult = AddMatchEntry(&dwEntryID, &settings, pUser, strName);
    }
    if (wResult != 1)
    {
        SendMatchError(pMsg, pReply, dwSessionID, wResult);
        return;
    }
    SendMatchOk(pReply, dwSessionID, dwEntryID);
    RebuildMatchListCache();
}

void CPartyManager::OnModifyPartyMatch(CMsg* pMsg)
{
    DWORD dwSessionID = pMsg->m_dwSessionID;
    DWORD dwRequestID, dwJID;
    *pMsg >> dwRequestID >> dwJID;
    PartyRegData settings;
    CMsg* pReply = MakeReplyB866(dwRequestID);
    if (!pReply)
        BSAssertFail();

    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
    {
        SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_USER);
        return;
    }
    if (!pUser->GetMatchEntryID())
    {
        SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_MATCH_ENTRY);
        return;
    }
    settings.ReadFromMsg(pMsg);
    WORD wResult = ModifyMatchEntry(&settings, pUser);
    if (wResult != 1)
    {
        SendMatchError(pMsg, pReply, dwSessionID, wResult);
        return;
    }
    SendMatchOk(pReply, dwSessionID, pUser->GetMatchEntryID());
    RebuildMatchListCache();
}

void CPartyManager::OnDeletePartyMatch(CMsg* pMsg)
{
    DWORD dwSessionID = pMsg->m_dwSessionID;
    DWORD dwRequestID, dwJID, dwEntryID;
    *pMsg >> dwRequestID >> dwJID >> dwEntryID;
    CMsg* pReply = MakeReplyB866(dwRequestID);
    if (!pReply)
        BSAssertFail();

    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
    {
        SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_USER);
        return;
    }
    WORD wResult = RemoveMatchEntry(pUser, dwEntryID);
    if (wResult != 1)
    {
        SendMatchError(pMsg, pReply, dwSessionID, wResult);
        return;
    }
    SendMatchOk(pReply, dwSessionID, dwEntryID);
    RebuildMatchListCache();
}

void CPartyManager::OnPartyMatchList(CMsg* pMsg)
{
    DWORD dwSessionID = pMsg->m_dwSessionID;
    BYTE byPage = 0;
    PartyRegData* pOwnEntry = NULL;
    DWORD dwRequestID, dwJID;
    *pMsg >> dwRequestID >> dwJID >> byPage;
    CMsg* pReply = MakeReplyB866(dwRequestID);
    if (!pReply)
        BSAssertFail();

    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
    {
        SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_USER);
        return;
    }

    // The entry of the user, or the one of its party's master, goes in front of the page.
    DWORD dwEntryID = pUser->GetMatchEntryID();
    if (!dwEntryID && pUser->GetPartyMemberInfo().m_dwPartyID)
    {
        // A party ID without party answers 0x2C0D (the original reads through NULL).
        CParty* pParty = FindParty(pUser->GetPartyMemberInfo().m_dwPartyID);
        if (!pParty)
        {
            SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_PARTY);
            return;
        }
        CUser* pMaster = GetSingleton_CClientManager()->FindUserByJID(pParty->m_dwMasterJID);
        if (!pMaster)
            BSAssertFail();
        dwEntryID = pMaster->GetMatchEntryID();
    }
    if (dwEntryID)
    {
        PartyMatchMap::iterator it = m_mapMatchEntry.find(dwEntryID);
        if (it == m_mapMatchEntry.end())
        {
            SendMatchError(pMsg, pReply, dwSessionID, PARTY_ERR_NO_PARTY);
            return;
        }
        pOwnEntry = it->second;
        if (!pOwnEntry)
            BSAssertFail();
    }

    DWORD dwPages = (DWORD)m_vecMatchListCache.size();
    if (!dwPages)
    {
        *pReply << (BYTE)1 << (BYTE)0 << (BYTE)0 << (BYTE)0;
    }
    else
    {
        if (dwPages >= 0xFF)
            BSAssertFail();
        if (dwPages <= byPage)
            byPage = 0;
        CMsg* pPage = m_vecMatchListCache.at(byPage);
        if (pPage->m_nCapacity >= MSG_HEADER_SIZE)
            pPage->m_wReadPos = MSG_HEADER_SIZE;
        BYTE byCount = (BYTE)pPage->GetOpcode();
        if (pOwnEntry)
        {
            ++byCount;
            *pReply << (BYTE)1 << (BYTE)dwPages << byPage << byCount;
            pOwnEntry->WriteToMsg(pReply);
        }
        else
        {
            *pReply << (BYTE)1 << (BYTE)dwPages << byPage << byCount;
        }
        pReply->CopyPayloadFrom(pPage, 1);
    }
    SendAndRelease(dwSessionID, pReply);
}

WORD CPartyManager::RegisterMatchEntryForParty(DWORD* pdwEntryID, CUser* pUser,
                                               const PartyRegData* pSettings)
{
    if (!pUser)
        BSAssertFail();
    DWORD dwPartyID = pUser->GetPartyMemberInfo().m_dwPartyID;
    if (!dwPartyID)
        return PARTY_ERR_NO_PARTY;
    CParty* pParty = GetSingleton_CPartyManager()->FindParty(dwPartyID);
    if (!pParty)
        return PARTY_ERR_NO_PARTY;
    if (pParty->m_dwMasterJID != pUser->GetJID())
        return PARTY_ERR_NOT_ENTRY_MASTER;
    if (pParty->IsFull())
        return PARTY_ERR_MATCH_PARTY_FULL;
    *pdwEntryID = NextMatchSerial();
    if (m_mapMatchEntry.find(*pdwEntryID) != m_mapMatchEntry.end())
        return PARTY_ERR_ENTRY_EXISTS;

    PartyRegData* pEntry = m_MatchEntryPool.Alloc();
    if (!pEntry)
        BSAssertFail();
    pEntry->m_byPartyType = pParty->m_byType;
    pEntry->m_byPurpose = pSettings->m_byPurpose;
    pEntry->m_byMinLevel = pSettings->m_byMinLevel;
    pEntry->m_byMaxLevel = pSettings->m_byMaxLevel;
    pEntry->m_strTitle.assign(pSettings->m_strTitle, 0, std::string::npos);
    pEntry->m_dwPartyID = pUser->GetPartyMemberInfo().m_dwPartyID;
    pEntry->m_dwID = *pdwEntryID;
    pEntry->m_dwMasterJID = pUser->GetJID();
    pEntry->m_pParty = pParty;
    _time32((__time32_t*)&pEntry->m_dwRegTime);
    pEntry->m_bJoinPending = 0;
    pUser->SetMatchEntryID(*pdwEntryID);
    m_mapMatchEntry.insert(PartyMatchMap::value_type(*pdwEntryID, pEntry));
    return 1;
}

WORD CPartyManager::AddMatchEntry(DWORD* pdwEntryID, const PartyRegData* pSettings,
                                  CUser* pUser, const std::string& strName)
{
    if (!pUser)
        BSAssertFail();
    *pdwEntryID = NextMatchSerial();
    if (m_mapMatchEntry.find(*pdwEntryID) != m_mapMatchEntry.end())
        return PARTY_ERR_ENTRY_EXISTS;

    PartyRegData* pEntry = m_MatchEntryPool.Alloc();
    if (!pEntry)
        BSAssertFail();
    pEntry->m_byPartyType = pSettings->m_byPartyType;
    pEntry->m_byPurpose = pSettings->m_byPurpose;
    pEntry->m_byMinLevel = pSettings->m_byMinLevel;
    pEntry->m_byMaxLevel = pSettings->m_byMaxLevel;
    pEntry->m_strTitle.assign(pSettings->m_strTitle, 0, std::string::npos);
    pEntry->m_dwPartyID = 0;
    pEntry->m_dwID = *pdwEntryID;
    pEntry->m_dwMasterJID = pUser->GetJID();
    pEntry->m_pParty = NULL;
    _time32((__time32_t*)&pEntry->m_dwRegTime);
    pEntry->m_bJoinPending = 0;
    pUser->SetMatchEntryID(*pdwEntryID);
    pUser->SetMatchName(strName);
    m_mapMatchEntry.insert(PartyMatchMap::value_type(*pdwEntryID, pEntry));
    return 1;
}

WORD CPartyManager::ModifyMatchEntry(const PartyRegData* pSettings, CUser* pUser)
{
    if (!pUser)
        BSAssertFail();
    PartyMatchMap::iterator it = m_mapMatchEntry.find(pSettings->m_dwID);
    if (it == m_mapMatchEntry.end())
        return PARTY_ERR_NO_MATCH_ENTRY;
    PartyRegData* pEntry = it->second;
    if (!pEntry)
        BSAssertFail();
    if (pEntry->m_dwMasterJID != pUser->GetJID())
        return PARTY_ERR_NOT_ENTRY_MASTER;
    if (pEntry->m_byPartyType != pSettings->m_byPartyType)
        return 5;
    pEntry->m_byPurpose = pSettings->m_byPurpose;
    pEntry->m_byMinLevel = pSettings->m_byMinLevel;
    pEntry->m_byMaxLevel = pSettings->m_byMaxLevel;
    pEntry->m_strTitle.assign(pSettings->m_strTitle, 0, std::string::npos);
    _time32((__time32_t*)&pEntry->m_dwRegTime);
    return 1;
}

WORD CPartyManager::RemoveMatchEntry(CUser* pUser, DWORD dwEntryID)
{
    PartyMatchMap::iterator it = m_mapMatchEntry.find(dwEntryID);
    if (it == m_mapMatchEntry.end())
        return PARTY_ERR_NO_MATCH_ENTRY;
    PartyRegData* pEntry = it->second;
    if (pUser->GetJID() != pEntry->m_dwMasterJID)
        return PARTY_ERR_NOT_ENTRY_MASTER;
    if (pEntry->m_pParty && pEntry->m_pParty->m_dwID != pUser->GetPartyMemberInfo().m_dwPartyID)
        return PARTY_ERR_NO_PARTY;
    pUser->SetMatchEntryID(0);
    FreeMatchEntry(m_MatchEntryPool, pEntry);
    m_mapMatchEntry.erase(it);
    return 1;
}

void CPartyManager::OnCharLogout(CUser* pUser, DWORD dwEntryID)
{
    if (!dwEntryID)
        return;
    PartyMatchMap::iterator it = m_mapMatchEntry.find(dwEntryID);
    if (it == m_mapMatchEntry.end())
        return;
    PartyRegData* pEntry = it->second;
    if (pUser->GetJID() != pEntry->m_dwMasterJID)
        return;
    pUser->SetMatchEntryID(0);
    FreeMatchEntry(m_MatchEntryPool, pEntry);
    m_mapMatchEntry.erase(it);
    RebuildMatchListCache();
}

void CPartyManager::RebuildMatchListCache()
{
    for (DWORD i = 0; i < m_vecMatchListCache.size(); ++i)
        g_pNetEngine->ReleaseMsg(m_vecMatchListCache[i]);
    m_vecMatchListCache.clear();

    DWORD dwLeft = (DWORD)m_mapMatchEntry.size();
    if (!dwLeft)
        return;
    BYTE byCount = 0;
    CMsg* pPage = NULL;
    PartyMatchMap::iterator it = m_mapMatchEntry.begin();
    while (it != m_mapMatchEntry.end())
    {
        // A page is allocated only when none is open (the original allocates one whenever the
        // page is empty and drops the empty page of a failed entry without release).
        if (!pPage)
        {
            pPage = g_pNetEngine->AllocMsg(FALSE);
            if (!pPage)
                BSAssertFail();
        }
        PartyRegData* pEntry = it->second;
        if (!pEntry)
            BSAssertFail();
        PartyMatchMap::iterator itNext = it;
        ++itNext;
        // BUG(SM-271): an entry that fails after writing its ID and time stays in the page.
        if (pEntry->WriteToMsg(pPage) == TRUE)
        {
            ++byCount;
        }
        else
        {
            // The master keeps the entry ID (CUser +0x24C).
            FreeMatchEntry(m_MatchEntryPool, pEntry);
            m_mapMatchEntry.erase(it);
        }
        --dwLeft;
        it = itNext;
        if (byCount == 23 || !dwLeft)
        {
            pPage->SetOpcode(byCount);
            m_vecMatchListCache.push_back(pPage);
            pPage = NULL;
            byCount = 0;
        }
    }
}
