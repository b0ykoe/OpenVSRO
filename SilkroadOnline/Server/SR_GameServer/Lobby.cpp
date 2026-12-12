#include "SR_GameServer/Lobby.h"

#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "ServerFramework/OverlapJob.h"
#include "ServerFramework/ServerDataExtern.h"
#include "BSLib/Util/DateTimeUtil.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/MainProcess.h"

#include "SR_GameServer/GObjRelationMgr.h"
#include "BSLib/BSDebug.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/CmdSrcNet.h"

// Provided by GS34 / GS36 (CGObjPC): slot 292 (+0x490) writes the data the next server of the
// player needs (the buy-back list among it) for the mode of the entry. The original passes the
// mode in the low byte of a DWORD whose upper bytes are left from the lobby pointer.
// GObjPC_WriteMoveData: CGObjPC::WriteMoveState (slot 292).

// The character record of a player (+0x34).
CInstancePC* CGObjPC::GetPCRecord()
{
    return (CInstancePC*)m_pRecord;
}

// The 0x110 bytes of GAME_USER_INFO from +0x1C, read as one value (CMsg::Read_Bytes272).
struct GAME_USER_INFO_TAIL
{
    BYTE    ab[0x110];
};

// sub_436EE0
CByteStream* CByteStream::WriteStdString(const std::string& str)
{
    const char* psz = str.c_str();
    WORD wLength = (WORD)lstrlenA(psz);
    this->Write<WORD>(wLength);
    if (wLength)
        WriteBytes(psz, wLength);
    return this;
}


// sub_436F20
LobbyEntry::LobbyEntry()
{
    m_Info.Clear();
    m_fElapsed = 0.0f;
    m_dwRelayID = 0;
    m_pPC = NULL;
    m_pMsg = NULL;
    m_byMode = 0;
    m_nState = -1;
    m_dwPrepareTick = 0;
    m_dwLastTick = 0;
    m_dwPartyID = 0;
    m_dwPartyMatchingID = 0;
}

// sub_436FB0
LobbyEntry::~LobbyEntry()
{
    if (m_pPC)
    {
        GetSingleton_CGame()->RemoveObject((CGObj*)m_pPC);
        m_pPC = NULL;
    }
    if (m_pMsg)
    {
        g_pBSNet->ReleaseMsg(m_pMsg);
        m_pMsg = NULL;
    }
    DWORD dwNow = GetTickCount();
    m_fElapsed = 0.0f;
    m_dwLastTick = dwNow;
    m_byMode = 0;
}

// sub_437030
BOOL LobbyEntry::Create(CMsg* pMsg, const GAME_USER_INFO* pInfo, BYTE byMode)
{
    memcpy(&m_Info, pInfo, sizeof(GAME_USER_INFO));
    m_fElapsed = 0.0f;
    m_pMsg = pMsg;
    m_byMode = byMode;
    m_nState = 0;
    InterlockedIncrement(&pMsg->m_lRefCount);
    if (m_pMsg->m_lRefCount != 2)
        BSAssertFail();
    m_dwPrepareTick = GetTickCount();
    return TRUE;
}

// sub_4370A0
BOOL LobbyEntry::CreateForPC(CGObjPC* pPC, BYTE byMode)
{
    m_Info.dwJID = GObj_Cast(pPC)->GetJID();
    m_fElapsed = 0.0f;
    m_byMode = byMode;
    m_nState = 3;
    m_dwPrepareTick = GetTickCount();
    m_pPC = pPC;
    return TRUE;
}

// sub_4370E0
BOOL LobbyEntry::AddElapsed(float fElapsed)
{
    m_fElapsed = fElapsed + m_fElapsed;
    return m_fElapsed > 300.0f;
}

// sub_437110
BYTE LobbyEntry::GetEnterFlag()
{
    switch (m_byMode)
    {
    case 1:
        return 1;
    case 2:
        return (BYTE)((((CGObjChar*)m_pPC)->GetHP() != 0) + 2);
    case 3:
        return 4;
    case 4:
        BSAssertFail();
        return 0;
    default:
        return 0;
    }
}

// ---------------------------------------------------------------------------------------------

// sub_437250
CLobby::~CLobby()
{
    Clear();
}

// sub_4372C0
void CLobby::Clear()
{
    for (LobbyEntryMap::iterator it = m_mapEntry.begin(); it != m_mapEntry.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapEntry.clear();
}

// sub_437370
BOOL CLobby::Remove(DWORD dwJID)
{
    LobbyEntryMap::iterator it = m_mapEntry.find(dwJID);
    if (it == m_mapEntry.end())
        return FALSE;
    if (it->second)
    {
        delete it->second;
        it->second = NULL;
    }
    m_mapEntry.erase(it);
    return TRUE;
}

// sub_437410
WORD CLobby::CanEnter(DWORD dwJID)
{
    if (m_mapEntry.find(dwJID) != m_mapEntry.end())
    {
        LogPrintf(0x2000000, "Lobby Entry LOGIN Duplicated!!. [JID: %d]", dwJID);
        return 0x411;
    }
    if (GetSingleton_CCmdDispatcher()->Find(dwJID)
        || MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID))
    {
        LogPrintf(0x2000000, "On playing user is trying to enter lobby!!. [JID: %d]", dwJID);
        return 0x411;
    }
    return 0x401;
}

// sub_4374C0: on every error but the failed entry creation / insertion the JID's entry is
// removed (also the one already in the lobby when CanEnter refused the JID).
WORD CLobby::OnPrepareUser(CMsg* pMsg, BYTE byMode, DWORD dwRelayID, DWORD* pdwJID)
{
    GAME_USER_INFO info;
    info.Clear();
    info.Read(pMsg);
    GetSingleton_CMainProcess();
    // The cord to the agent server goes to +0C; +10 keeps the client ID of the packet, which the
    // session switch (CMainProcess, 0x402d7a) compares.
    info.dwAgentServerSession = CMainProcess::GetBodySession(info.w08);
    *pdwJID = info.dwJID;

    WORD wResult;
    if (!info.dwAgentServerSession)
    {
        LogPrintf(0x1000000,
                  "PrepareForUserLogin:: AgentServerSessionID doesn't exsist! [JID: %d]",
                  info.dwJID);
        wResult = 0x418;
    }
    else
    {
        wResult = CanEnter(info.dwJID);
        if (wResult != 0x401)
        {
            LogPrintf(0x1000000, "PrepareForUserLogin:: CanEnterLobby Failed!! [JID: %d]",
                      *pdwJID);
        }
        else
        {
            LobbyEntry* pEntry = new LobbyEntry;
            const char* pszError = NULL;
            if (!pEntry->Create(pMsg, &info, byMode))
                pszError = "PrepareForUserLogin:: LobbyEntry::Create Failed!! [JID: %d]";
            else if (!Enter(pEntry))
                pszError = "PrepareForUserLogin:: EnterLobby Failed! [JID: %d]";
            if (pszError)
            {
                LogPrintf(0x1000000, pszError, *pdwJID);
                wResult = 0x415;
                if (pEntry)
                {
                    delete pEntry;
                    return wResult;
                }
            }
            else
            {
                pEntry->m_dwRelayID = dwRelayID;
                if (LoadCharData(Find(*pdwJID)))
                    return 0x401;
                LogPrintf(0x1000000, "PrepareForUserLogin:: _LoadCharData Failed!!! [JID: %d]",
                          *pdwJID);
                wResult = 0x417;
            }
        }
    }
    Remove(info.dwJID);
    return wResult;
}

// sub_4376A0
BOOL CLobby::Enter(LobbyEntry* pEntry)
{
    DWORD dwJID = pEntry->m_Info.dwJID;
    if (m_mapEntry.find(dwJID) != m_mapEntry.end())
        return FALSE;
    m_mapEntry.insert(LobbyEntryMap::value_type(dwJID, pEntry));
    return TRUE;
}

// sub_437710
BOOL CLobby::LoadCharData(LobbyEntry* pEntry)
{
    if (!pEntry)
        return FALSE;
    AQ_CharDataLoader* pJob = AQ_CharDataLoader::Alloc();
    pJob->Init(pEntry->m_Info.dwJID, pEntry->m_Info.dw04, CHAR_DATA_LOAD_CHAR, 0);
    CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[0];
    if (!pTask)
        BSAssertFail();
    if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
        return TRUE;
    return FALSE;
}

// sub_437780
void CLobby::OnCharDataLoadingCompleted(AQ_CharDataLoader* pLoader, BOOL bSucceeded)
{
    if (!pLoader)
        return;
    LobbyEntry* pEntry = Find(pLoader->m_dwJID);
    if (!pEntry)
        return;

    DWORD dwJID = pEntry->m_Info.dwJID;
    DWORD dwRelayID = pEntry->m_dwRelayID;
    WORD wResult;
    if (pEntry->m_nState)
    {
        LogPrintf(0x1000000,
                  "CharDataLoadingCompleted:: It's not working by LOGIN sequence [JID: %d]",
                  dwJID);
        wResult = 0x40E;
    }
    else if (!bSucceeded)
    {
        LogPrintf(0x1000000,
                  "CharDataLoadingCompleted:: CharData loading failed![JID: %d, CharID: %d]",
                  dwJID, pLoader->m_dwCharID);
        wResult = 0x417;
    }
    else
    {
        PCData* pData = &pLoader->m_Data;
        wResult = 0x417;
        if (!pData->m_pRecord)
        {
            LogPrintf(0x1000000,
                      "CharDataLoadingCompleted:: Char Loading is succeeded but pointer is "
                      "NULL!! [JID: %d, CharID: %d]",
                      dwJID, pLoader->m_dwCharID);
        }
        else
        {
            CGObjPC* pPC = (CGObjPC*)CGObjFactory::CreateNPC(0x00010001, pData->m_pRecord,
                                                           pEntry->m_pMsg, pData, 0);
            if (!pPC)
            {
                LogPrintf(0x1000000,
                          "CharDataLoadingCompleted:: Create Char Instance failed!![JID: %d, "
                          "CharID: %d]",
                          dwJID, pLoader->m_dwCharID);
            }
            else
            {
                if (pEntry->m_byMode == 2 || pEntry->m_byMode == 3)
                {
                    CMsg* pMsg = pEntry->m_pMsg;
                    pEntry->m_dwPartyID = pMsg->ReadForwardOnly<DWORD>();
                    pEntry->m_dwPartyMatchingID = pMsg->ReadForwardOnly<DWORD>();
                }
                pEntry->m_pPC = pPC;
                pData->Clear();
                CCmdSrcNet* pSource = new CCmdSrcNet;
                if (!pSource->Init((CGObjChar*)pPC, &pEntry->m_Info))
                {
                    LogPrintf(0x1000000,
                              "CharDataLoadingCompleted:: Create PC CommandSource failed!!"
                              "[JID: %d, CharID: %d]",
                              dwJID, pLoader->m_dwCharID);
                    delete pSource;
                }
                else if (!pPC->SetCmdSource(pSource))
                {
                    LogPrintf(0x1000000,
                              "CharDataLoadingCompleted:: Char CommandSource Attach failed!"
                              "[JID: %d, CharID: %d]",
                              dwJID, pLoader->m_dwCharID);
                    delete pSource;
                }
                else
                {
                    pEntry->m_nState = 1;
                    pEntry->m_fElapsed = 0.0f;
                    wResult = 0x401;
                }
            }
        }
    }

    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(GS_MSG_PREPARE_USER_ACK);
    pReply->WriteBytes(&dwJID, 4);
    BYTE byResult;
    if (wResult == 0x401)
    {
        byResult = 1;
        pReply->WriteBytes(&byResult, 1);
    }
    else
    {
        byResult = 2;
        pReply->WriteBytes(&byResult, 1);
        pReply->WriteBytes(&wResult, 2);
    }
    GetSingleton_CMainProcess()->SendRelayReply(g_dwShardManagerSession, dwRelayID, pReply);
    if (wResult != 0x401)
        Remove(dwJID);
}

// sub_437A50
bool CLobby::RemoveStalePlayers(float fElapsed)
{
    LobbyEntryMap::iterator it = m_mapEntry.begin();
    while (it != m_mapEntry.end())
    {
        LobbyEntryMap::iterator itNext = it;
        ++itNext;
        LobbyEntry* pEntry = it->second;
        try
        {
            if (!pEntry)
            {
                m_mapEntry.erase(it);
                LogPrintf(0x2000000, "CLobby::_RemoveStalePlayers() NULL Lobby Entry Found!");
            }
            else if (pEntry->m_nState == 2 && pEntry->AddElapsed(fElapsed) == TRUE)
            {
                LogPrintf(0x1000000, "CLobby::StalePlayer clear! [JID: %d]",
                          pEntry->m_Info.dwJID);
                delete pEntry;
                m_mapEntry.erase(it);
            }
        }
        catch (...)
        {
            LogPrintf(0x1000000, "CLobby::_RemoveStalePlayers() Exception Catched!!!");
            m_mapEntry.erase(it);
        }
        it = itNext;
    }
    return false;
}

// sub_437BC0. CreateForPC always succeeds; on its (dead) failure path the original would also
// call the deleting destructor of a second base of the player (the register that holds a
// pointer that is NULL on every other path still holds the player there).
int CLobby::OnPCLeftWorld(CGObjPC* pPC)
{
    DWORD dwJID = GObj_Cast(pPC)->GetJID();
    BYTE byState = pPC->StateBlock()[0x11];
    int nResult = 0;
    BYTE byMode = 4;
    if (byState == 2)
        byMode = 2;
    else if (byState == 3)
        byMode = 3;

    LobbyEntry* pEntry = new LobbyEntry;
    LobbyEntry* pOwnEntry = pEntry;     // deleted below unless the lobby took it
    if (pEntry->CreateForPC(pPC, byMode))
    {
        TIMESTAMP_STRUCT tsNow;
        GM_GetLocalTimestamp(&tsNow);
        pPC->GetPCRecord()->SetColumn(&InstancePCData::LastLogout, tsNow);
        if (CanEnter(dwJID) == 0x401 && Enter(pEntry))
        {
            AQ_CharDataSaver* pJob = AQ_CharDataSaver::Alloc();
            pOwnEntry = NULL;
            if (!pJob->Init(pEntry->m_pPC, -1, 0))
            {
                pJob->ReturnToPool();
                GetSingleton_CLobby()->OnCharDataSaved(dwJID, TRUE);
                return 1;
            }
            CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
            nResult = GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask) ? 1 : 0;
            if (nResult)
                return nResult;
        }
    }

    if (pPC)
        GObj_Cast(pPC)->BackupData(-1, 0);
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(GS_MSG_LOGOUT_LOBBY_ACK);
    BYTE byResult = 4;
    pMsg->WriteBytes(&dwJID, 4);
    pMsg->WriteBytes(&byResult, 1);
    CMainProcess::SendToShardManager(pMsg);
    // BUG(GS-161): when CanEnter refused the JID because it has an entry already, Remove
    // deletes that entry and the new one is never deleted.
    if (!Remove(dwJID))
    {
        if (pOwnEntry)
            delete pOwnEntry;
    }
    return nResult;
}

// sub_437DE0
void CLobby::OnCharDataSaved(DWORD dwJID, BOOL bSucceeded)
{
    LobbyEntry* pEntry = Find(dwJID);
    if (!pEntry)
        return;
    int nState = pEntry->m_nState;
    if (nState == 2)
        return;
    if (nState != 3)
    {
        LogPrintf(0x2000000,
                  "CharDataSavingCompleted : Entry State is not "
                  "LOBBYUSER_STATE_WAITFOR_DATA_SAVING [%d]",
                  nState);
    }
    CGObjPC* pPC = pEntry->m_pPC;
    if (!pPC || pEntry->m_byMode == 4)
    {
        OnCharDataSavingCompleted(dwJID, bSucceeded);
        return;
    }
    CMsg* pMsg = pPC->AllocClientMsg(GS_MSG_RESET_CLIENT);
    pMsg->WriteBytes(&pPC->GetPCRecord()->LatestRegion, 2);
    pPC->SendClientMsg(pMsg);
}

// CharDataSavingCompleted (0x437E80)
void CLobby::OnCharDataSavingCompleted(DWORD dwJID, BOOL bSucceeded)
{
    LobbyEntry* pEntry = Detach(dwJID);
    if (!pEntry)
        return;
    CGObjPC* pPC = pEntry->m_pPC;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(GS_MSG_LOGOUT_LOBBY_ACK);
    if (bSucceeded && pPC)
    {
        BYTE byMode = pEntry->m_byMode;
        pMsg->WriteBytes(&dwJID, 4);
        pMsg->WriteBytes(&byMode, 1);
        if (byMode != 4)
            pPC->WriteMoveState(pMsg, byMode);
    }
    else
    {
        BYTE byResult = 4;
        pMsg->WriteBytes(&dwJID, 4);
        pMsg->WriteBytes(&byResult, 1);
    }
    CMainProcess::SendToShardManager(pMsg);
    try
    {
        delete pEntry;
    }
    catch (...)
    {
        GetSingleton_CCmdDispatcher()->Remove(dwJID);
        LogPrintf(0x2000000,
                  "CharDataSavingCompleted(): an exception occurred while removing lobby entry "
                  "[jid: %d]",
                  dwJID);
    }
}

// sub_437FC0: entries are not checked for NULL here.
void CLobby::OnAgentServerClosed(WORD wAgentServerID)
{
    LobbyEntryMap::iterator it = m_mapEntry.begin();
    while (it != m_mapEntry.end())
    {
        LobbyEntryMap::iterator itNext = it;
        ++itNext;
        LobbyEntry* pEntry = it->second;
        if (pEntry->m_nState != 3 && pEntry->m_Info.w08 == wAgentServerID)
        {
            delete pEntry;
            m_mapEntry.erase(it);
        }
        it = itNext;
    }
}

C_ASSERT(sizeof(GAME_USER_INFO_TAIL) == sizeof(GAME_USER_INFO) - 0x1C);

// sub_439190
void GAME_USER_INFO::Read(CMsg* pMsg)
{
    *pMsg >> dwJID;
    *pMsg >> dw04;
    *pMsg >> w08;
    *pMsg >> dwClientID;
    *pMsg >> by14;
    *pMsg >> bySecLevel;
    *pMsg >> by16;
    *pMsg >> *(GAME_USER_INFO_TAIL*)aExtra;
    *pMsg >> dw18;
}
