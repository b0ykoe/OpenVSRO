#include "SR_GameServer/Messenger.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"          // AQ_CharDataLoader
#include "SR_GameServer/GameServerExtern.h"    // CMainProcess::SendToShardManager
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/Transaction.h"         // Transaction_NewMsg7C00
#include "SR_GameServer/MessengerMgr.h"
#include "SR_GameServer/TrainingCamp.h"
#include <strsafe.h>
#include "ServerCommon/PoolObject.h"
#include "ServerCommon/ReferenceData.h"         // RefObj_PackTypeID
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AsyncQuery.h"              // AQ_BrutalQuery
#include "SR_GameServer/Game.h"                // CGame::FindPCByJID
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CMessengerMgr

namespace
{

// ---------------------------------------------------------------------------------------------
// Friend / Memo (the same code as SR_ShardManager's)


const unsigned int TABLE_FRIEND         = 0x14;

const WORD MSG_MESSENGER_NOTIFY         = 0x3B07;

const WORD MSG_MESSENGER_FRIEND_LIST    = 0x3305;

const WORD MSG_SM_MESSENGER             = 0x7B06;

const WORD SM_MESSENGER_FRIEND_REQUEST  = 0x7302;

const BYTE MESSENGER_NOTIFY_FRIEND_ADDED = 2;

const BYTE MESSENGER_NOTIFY_FRIEND_STATE = 4;

const BYTE MESSENGER_NOTIFY_MEMO_RECEIVED = 8;

const BYTE MESSENGER_NOTIFY_UNREAD_MEMOS = 9;

const unsigned int TABLE_MEMO           = 0x15;

const WORD MSG_MESSENGER_READ_MEMO_ACK  = 0xB308;

const WORD MSG_MESSENGER_DELETE_MEMO_ACK = 0xB30A;

// The most memos a messenger keeps.
const BYTE MESSENGER_MAX_MEMOS          = 20;

// The most friends a list carries.
const BYTE MESSENGER_MAX_FRIENDS        = 20;

// The character data load of the messenger (AQ_CharDataLoader target 3).
const int CHAR_DATA_LOAD_MESSENGER      = 3;

inline void Msg_WriteByte(CMsg* pMsg, BYTE byValue)
{
    pMsg->WriteBytes(&byValue, 1);
}

}  // namespace

// sub_5D6380
BYTE CMessenger::Load(CGObjPC* pPC)
{
    m_pPC = pPC;
    AQ_CharDataLoader* pJob = AQ_CharDataLoader::Alloc();              // sub_43D100
    DWORD dwCharID = (DWORD)m_pPC->GetID64();
    DWORD dwJID = m_pPC->GetJID();
    // sub_43D140 always returns 1.
    pJob->Init(dwJID, dwCharID, CHAR_DATA_LOAD_MESSENGER, 0);
    CMainProcess* pMain = GetSingleton_CMainProcess();
    CTask* pTask = pMain->m_apOverlapTask[0];
    if (pMain->PostJobToTask(pJob, pTask))
        return 1;
    BSAssertFail();
    return 0;
}

// sub_5D6400
void CMessenger::Clear()
{
    for (FriendMap::iterator it = m_mapFriend.begin(); it != m_mapFriend.end(); ++it)
    {
        Friend* pFriend = it->second;
        pFriend->ReleaseRecord();
        PoolObject_FreePtr(pFriend);                                    // Friend_FreePtr
    }
    m_mapFriend.clear();
    for (std::vector<Memo*>::iterator it = m_vecMemo.begin(); it != m_vecMemo.end(); ++it)
    {
        Memo* pMemo = *it;
        pMemo->ReleaseRecord();
        PoolObject_FreePtr(pMemo);                                      // sub_5DB130
    }
    m_vecMemo.clear();
    m_pPC = NULL;
}

// sub_5D6550
void CMessenger::ReadFriendList(CMsg* pMsg)
{
    BYTE byCount = 0;
    *pMsg >> byCount;
    if (byCount >= MESSENGER_MAX_FRIENDS)
        byCount = MESSENGER_MAX_FRIENDS;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_FRIEND);
    for (int i = byCount; i; --i)
    {
        Friend* pFriend = Friend::Alloc();
        CInstanceFriend* pRecord = static_cast<CInstanceFriend*>(pTable->CreateRecord());
        pFriend->m_pPC = NULL;
        pFriend->m_nState = 1;
        pFriend->m_pRecord = pRecord;
        pFriend->ReadFromMsg(pMsg);
        m_mapFriend.insert(FriendMap::value_type(pRecord->FriendCharID, pFriend));
    }
    SendFriendList();
}

// sub_5D6650
BYTE CMessenger::AddFriend(DWORD dwFriendCharID, const std::string& strName, int nRefObjID)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_FRIEND);
    if (!pTable)
    {
        BSAssertFail();
        return 2;
    }
    CInstanceFriend* pRecord = static_cast<CInstanceFriend*>(pTable->CreateRecord());
    pRecord->SetColumn(&InstanceFriendData::CharID, (int)m_pPC->GetID64());
    pRecord->SetColumn(&InstanceFriendData::FriendCharID, (int)dwFriendCharID);
    pRecord->SetColumn(&InstanceFriendData::FriendCharName, std::string(strName));  // sub_5DAF70
    pRecord->SetColumn(&InstanceFriendData::RefObjID, nRefObjID);
    BYTE byResult = AddFriendEntry(pRecord);
    if (byResult != 1)
        return byResult;
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MESSENGER_NOTIFY);
    Msg_WriteByte(pMsg, MESSENGER_NOTIFY_FRIEND_ADDED);
    pMsg->WriteBytes(&dwFriendCharID, 4);
    *pMsg << strName.c_str();
    pMsg->WriteBytes(&pRecord->RefObjID, 4);
    m_pPC->SendMsgToPeer(pMsg);
    return 1;
}

// sub_5D6830
Friend* CMessenger::FindFriend(DWORD dwFriendCharID)
{
    FriendMap::iterator it = m_mapFriend.find(dwFriendCharID);
    if (it == m_mapFriend.end())
        return NULL;
    return it->second;
}

// sub_5D6890
Friend* CMessenger::FindFriendByName(const char* pszName)
{
    for (FriendMap::iterator it = m_mapFriend.begin(); it != m_mapFriend.end(); ++it)
    {
        Friend* pFriend = it->second;
        if (pFriend->m_pRecord->FriendCharName.compare(pszName) == 0)
            return pFriend;
    }
    return NULL;
}

// sub_5D6970
BYTE CMessenger::AddFriendEntry(CInstanceFriend* pRecord)
{
    Friend* pFriend = Friend::Alloc();
    pFriend->m_pPC = NULL;
    pFriend->m_nState = 0;
    pFriend->m_pRecord = pRecord;
    m_mapFriend.insert(FriendMap::value_type(pRecord->FriendCharID, pFriend));
    return 1;
}

// sub_5D69B0
void CMessenger::SetFriendState(DWORD dwFriendCharID, BYTE byState)
{
    Friend* pFriend = FindFriend(dwFriendCharID);
    if (!pFriend)
        return;
    pFriend->m_nState = byState;
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MESSENGER_NOTIFY);
    Msg_WriteByte(pMsg, MESSENGER_NOTIFY_FRIEND_STATE);
    pMsg->WriteBytes(&dwFriendCharID, 4);
    pMsg->WriteBytes(&byState, 1);
    m_pPC->SendMsgToPeer(pMsg);
}

// sub_5D6A30 (chunk 86). The friend's record is released twice (ReleaseRecord, then the pool's
// reset); the second call finds it gone.
void CMessenger::RemoveFriend(DWORD dwFriendCharID)
{
    FriendMap::iterator it = m_mapFriend.find(dwFriendCharID);
    if (it == m_mapFriend.end())
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MESSENGER_NOTIFY);
    Msg_WriteByte(pMsg, 3);
    pMsg->WriteBytes(&dwFriendCharID, 4);
    m_pPC->SendMsgToPeer(pMsg);
    Friend* pFriend = it->second;
    pFriend->ReleaseRecord();
    PoolObject_FreePtr(pFriend);                                        // Friend_FreePtr
    m_mapFriend.erase(it);
}

// sub_5D6B10
void CMessenger::SendFriendList()
{
    if (!m_pPC)
        return;
    BYTE byCount = (BYTE)m_mapFriend.size();
    if (byCount > MESSENGER_MAX_FRIENDS)
        return;
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MESSENGER_FRIEND_LIST);
    pMsg->WriteBytes(&byCount, 1);
    for (FriendMap::iterator it = m_mapFriend.begin(); it != m_mapFriend.end(); ++it)
        it->second->WriteToMsg(pMsg);
    m_pPC->SendMsgToPeer(pMsg);
}

// sub_5D75C0
void CMessenger::SendShardRequest6(CGObjPC* pPC)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SM_MESSENGER);
    DWORD dwJID = pPC->GetJID();
    Msg_WriteByte(pMsg, 6);
    pMsg->WriteBytes(&dwJID, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5D7620
WORD CMessenger::RequestAddFriend(CGObjPC* pPC, const std::string& strName)
{
    if (!pPC || !strName.size() || strName.size() > 0x20)
        return 2;
    CMessenger* pMessenger = pPC->m_pMessenger;
    if (!pMessenger)
        return 0x6407;
    // Util_StrCompareLocale (0x426F30): CompareStringA(0x400, 0) - 2, 0 when equal.
    const char* pszOwn = GObj_Cast(pPC)->GetCharName();
    const char* pszName = strName.c_str();
    if (CompareStringA(0x400, 0, pszOwn, lstrlenA(pszOwn), pszName, lstrlenA(pszName)) == 2)
        return 3;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
        return 3;
    if (pMessenger->FindFriendByName(strName.c_str()))
        return 0x6409;
    if (pMessenger->m_mapFriend.size() >= 20)
        return 0x6408;
    if (!CMessenger::SendFriendRequest(pPC, strName.c_str()))
        return 0x640E;
    return 1;
}

// sub_5D7CC0
BYTE CMessenger::SendFriendRequest(CGObjPC* pPC, const char* pszName)
{
    GetSingleton_COverlappedJobMgr();
    CMsg* pMsg = Transaction_NewMsg7C00(pPC->GetJID(), SM_MESSENGER_FRIEND_REQUEST);
    const char* pszMyName = pPC->GetCharName();
    *pMsg << pszName;
    *pMsg << pszMyName;
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CMessenger: the memos (chunk 75)

// sub_5D6ED0
BYTE CMessenger::AddMemo(CInstanceMemo* pRecord, const DWORD* pdwNo)
{
    Memo* pMemo = Memo::Alloc();
    pMemo->Init(pdwNo, pRecord);
    m_vecMemo.push_back(pMemo);
    return 1;
}

// sub_5D6F00: the number is packed into the same DWORD for every record (all its bits are
// rewritten each time).
bool CMessenger::TakeMemos(CDBRecordList* pList)
{
    DWORD dwNo = 0;
    while (pList->size())
    {
        CInstanceMemo* pRecord = (CInstanceMemo*)pList->front();
        if (!pRecord)
            return false;
        RefObj_PackTypeID(dwNo, (const WORD*)&pRecord->Date);
        if (!AddMemo(pRecord, &dwNo))
            return false;
        pList->erase(pList->begin());
    }
    return true;
}

// sub_5D71C0
Memo* CMessenger::GetMemo(BYTE byIndex, BYTE bRemove)
{
    if (m_vecMemo.empty())
        return NULL;
    BYTE byCount = (BYTE)m_vecMemo.size();
    if (byCount > MESSENGER_MAX_MEMOS)
        BSAssertFail();
    if (byIndex >= byCount)
        return NULL;
    std::vector<Memo*>::iterator it = m_vecMemo.begin() + byIndex;
    Memo* pMemo = *it;
    if (bRemove == 1)
        m_vecMemo.erase(it);
    return pMemo;
}

// sub_5D7270
BYTE CMessenger::CountUnreadMemos() const
{
    BYTE byCount = 0;
    for (std::vector<Memo*>::const_iterator it = m_vecMemo.begin(); it != m_vecMemo.end(); ++it)
    {
        if (!(*it)->m_pRecord->Status)
            ++byCount;
    }
    return byCount;
}

// sub_5D6C50
void CMessenger::NotifyUnreadMemos()
{
    BYTE byCount = CountUnreadMemos();
    if (!byCount)
        return;
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MESSENGER_NOTIFY);
    if (!pMsg)
        return;
    Msg_WriteByte(pMsg, MESSENGER_NOTIFY_UNREAD_MEMOS);
    pMsg->WriteBytes(&byCount, 1);
    m_pPC->SendMsgToPeer(pMsg);
}

// sub_5D6F80
WORD CMessenger::MarkMemoRead(Memo* pMemo)
{
    if (!m_pPC)
        BSAssertFail();
    CInstanceMemo* pRecord = pMemo->m_pRecord;
    if (pRecord->Status)
        return 1;
    DBRecord_SetColumn(pRecord, CInstanceMemo::s_TableInfo, pRecord->Status, (BYTE)1, 2);
    std::string strQuery;
    if (pRecord->BuildUpdate(strQuery, 2))
    {
        AQ_BrutalQuery::Post(strQuery);
        return 1;
    }
    return 2;
}

// sub_5D70A0
WORD CMessenger::DeleteMemo(BYTE byIndex)
{
    // The statement is built before the memo leaves the list (a failure keeps it there).
    Memo* pMemo = GetMemo(byIndex, 0);
    if (!pMemo)
        return 0x6412;
    char szQuery[0xC00];
    if (StringCchPrintfA(szQuery, 0xC00, "{CALL _Memo_Delete (%I64d)}", pMemo->m_pRecord->ID64))
    {
        BSAssertFail();
        return 2;
    }
    GetMemo(byIndex, 1);
    std::string strQuery(szQuery);
    AQ_BrutalQuery::Post(strQuery);
    pMemo->ReleaseRecord();
    PoolObject_FreePtr(pMemo);
    return 1;
}

// sub_5D6CC0
BOOL CMessenger::ReceiveMemo(const __int64* pnID64, const std::string* pFromCharName,
                             int nRefObjID, const std::string* pMessage, const DWORD* pdwNo)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_MEMO);
    if (!pTable)
        return BSAssertFail();
    CInstanceMemo* pRecord = (CInstanceMemo*)pTable->CreateRecord();
    const CDBTableInfo& info = CInstanceMemo::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->ID64, *pnID64, 0);
    DBRecord_SetColumn(pRecord, info, pRecord->FromCharName, std::string(*pFromCharName), 1);
    DBRecord_SetColumn(pRecord, info, pRecord->Message, std::string(*pMessage), 1);
    DBRecord_SetColumn(pRecord, info, pRecord->Status, (BYTE)0, 2);
    DBRecord_SetColumn(pRecord, info, pRecord->RefObjID, nRefObjID, 1);
    if (!AddMemo(pRecord, pdwNo))
        pTable->FreeRecord(pRecord);
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MESSENGER_NOTIFY);
    Msg_WriteByte(pMsg, MESSENGER_NOTIFY_MEMO_RECEIVED);
    *pMsg << pFromCharName->c_str();
    pMsg->WriteBytes(&nRefObjID, 4);
    pMsg->WriteBytes(pdwNo, 4);
    return m_pPC->SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// CMessengerMgr (chunk 75)

// sub_5D74F0
CMessenger* CMessengerMgr::FindMessenger(DWORD dwJID, BYTE bRemove)
{
    MessengerMap::iterator it = m_mapMessenger.find(dwJID);
    if (it == m_mapMessenger.end())
        return NULL;
    CMessenger* pMessenger = it->second;
    if (bRemove == 1)
        m_mapMessenger.erase(it);
    return pMessenger;
}

// sub_5D7410
CMessenger* CMessengerMgr::Login(CGObjPC* pPC, WORD* pwResult)
{
    if (pPC->m_pMessenger)
        BSAssertFail();
    if (FindMessenger(pPC->GetJID(), 0))
    {
        LogPrintf(0x2000000, "Messenger LOGIN USER DUPLICATED!!! CharName[%s]",
                  GObj_Cast(pPC)->GetCharName());
        *pwResult = 0x6417;
        return NULL;
    }
    CMessenger* pMessenger = PoolObject_Alloc<CMessenger>();
    if (pMessenger->Load(pPC))
    {
        *pwResult = 1;
        m_mapMessenger.insert(MessengerMap::value_type(pPC->GetJID(), pMessenger));
        return pMessenger;
    }
    BSAssertFail();
    pMessenger->Clear();
    CMessenger::FreePtr(pMessenger);
    *pwResult = 2;
    return NULL;
}

// sub_5D79C0
WORD CMessengerMgr::ReadMemo(CGObjPC* pPC, BYTE byIndex)
{
    if (!pPC)
        return 2;
    if (byIndex >= MESSENGER_MAX_MEMOS)
        return 0x6411;
    CMessenger* pMessenger = pPC->m_pMessenger;
    if (!pMessenger)
        return 0x6407;
    Memo* pMemo = pMessenger->GetMemo(byIndex, 0);
    if (!pMemo)
        return 0x6412;
    WORD wResult = pMessenger->MarkMemoRead(pMemo);
    if (wResult != 1)
        return wResult;
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_MESSENGER_READ_MEMO_ACK);
    Msg_WriteByte(pMsg, 1);
    pMsg->WriteBytes(&byIndex, 1);
    *pMsg << pMemo->m_pRecord->Message;
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

// sub_5D7A90
WORD CMessengerMgr::DeleteMemo(CGObjPC* pPC, BYTE byIndex)
{
    if (!pPC)
        return 2;
    if (byIndex >= MESSENGER_MAX_MEMOS)
        return 0x6411;
    if (!pPC->m_pMessenger)
        return 0x6407;
    WORD wResult = pPC->m_pMessenger->DeleteMemo(byIndex);
    if (wResult != 1)
        return wResult;
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_MESSENGER_DELETE_MEMO_ACK);
    Msg_WriteByte(pMsg, 1);
    pMsg->WriteBytes(&byIndex, 1);
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the answers of trs_sm_messengerjob

namespace
{

const WORD MSG_MESSENGER_ADD_FRIEND_ACK  = 0xB304;
const WORD MSG_MESSENGER_SEND_MEMO_ACK   = 0xB309;
const WORD MSG_MESSENGER_GROUP_MEMO_ACK  = 0xB30C;

}  // namespace

// sub_5D8470. The count and the WORDs are read forward only or from the back, as CMsg::operator>>
// does; the name strings with CMsg::operator>>(std::string&).
BOOL CMessengerMgr::OnGroupMemoResult(CMsg* pMsg, trs_sm_messengerjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return BSAssertFail();
    CMessenger* pMessenger = pPC->m_pMessenger;
    if (!pMessenger || pMessenger != FindMessenger(pPC->GetJID(), 0))
        BSAssertFail();
    if (!pMessenger)
        return BSAssertFail();
    BYTE byCount;
    *pMsg >> byCount;
    CMsg* pAck = pPC->AllocMsgForPeer(MSG_MESSENGER_GROUP_MEMO_ACK);
    BYTE byResult = 1;
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&byCount, 1);
    if (byCount)
    {
        std::string strName;
        for (BYTE i = byCount; i; --i)
        {
            WORD wValue;
            *pMsg >> strName;
            *pMsg >> wValue;
            *pAck << strName.c_str();
            pAck->WriteBytes(&wValue, 2);
        }
    }
    return pPC->SendMsgToPeer(pAck);
}

// sub_5D82F0 (job in eax, manager in ecx, packet pushed; trs_sm_messengerjob::OnSuccess, was
// Manager_D6A998_OnJobResult): query type 2 (remove friend): the requester (asserted online;
// his messenger asserted to be the manager's) loses the friend m_dwParam1 and gets 0xB304 {1,
// the CharID}; 3 (memo): 0xB309 {1}; 7: OnGroupMemoResult. Another type, or no requester or
// messenger, asserts.
void CMessengerMgr::OnJobResult(trs_sm_messengerjob* pJob, CMsg* pMsg)
{
    switch (pJob->m_byQueryType)
    {
    case 2:
    {
        CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
        if (pPC)
        {
            CMessenger* pMessenger = pPC->m_pMessenger;
            if (!pMessenger || pMessenger != FindMessenger(pPC->GetJID(), 0))
                BSAssertFail();
            if (pMessenger)
            {
                pMessenger->RemoveFriend((DWORD)pJob->m_dwParam1);
                CMsg* pAck = pPC->AllocMsgForPeer(MSG_MESSENGER_ADD_FRIEND_ACK);
                BYTE byResult = 1;
                pAck->WriteBytes(&byResult, 1);
                pAck->WriteDword(pJob->m_dwParam1);
                pPC->SendMsgToPeer(pAck);
                return;
            }
        }
        BSAssertFail();
        return;
    }
    case 3:
    {
        CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
        if (!pPC)
        {
            BSAssertFail();
            return;
        }
        CMessenger* pMessenger = pPC->m_pMessenger;
        if (!pMessenger || pMessenger != FindMessenger(pPC->GetJID(), 0))
            BSAssertFail();
        if (!pMessenger)
        {
            BSAssertFail();
            return;
        }
        CMsg* pAck = pPC->AllocMsgForPeer(MSG_MESSENGER_SEND_MEMO_ACK);
        BYTE byResult = 1;
        pAck->WriteBytes(&byResult, 1);
        pPC->SendMsgToPeer(pAck);
        return;
    }
    case 7:
        OnGroupMemoResult(pMsg, pJob);
        return;
    default:
        BSAssertFail();
        return;
    }
}

// sub_5D6BC0 (messenger in eax, packet pushed; sub_5D7820): the memo count (BYTE), then every
// memo (Memo::WriteToMsg), through checked vector iterators.
void CMessenger::WriteMemoList(CMsg* pMsg)
{
    BYTE byCount = (BYTE)m_vecMemo.size();
    pMsg->WriteBytes(&byCount, 1);
    for (std::vector<Memo*>::iterator it = m_vecMemo.begin(); it != m_vecMemo.end(); ++it)
        (*it)->WriteToMsg(pMsg);
}

// sub_5D7820 (player in esi; the memo list request 0x730B, no caller ported yet): 2 (asserted)
// without a player, 0x6407 without a messenger; else 0xB30B {1, WriteMemoList} and 1.
WORD CMessengerMgr::SendMemoList(CGObjPC* pPC)
{
    if (!pPC)
    {
        BSAssertFail();
        return 2;
    }
    CMessenger* pMessenger = pPC->m_pMessenger;
    if (!pMessenger)
        return 0x6407;
    CMsg* pAck = pPC->AllocMsgForPeer(0xB30B);
    BYTE byResult = 1;
    pAck->WriteBytes(&byResult, 1);
    pMessenger->WriteMemoList(pAck);
    pPC->SendMsgToPeer(pAck);
    return 1;
}

// sub_5D7580 (__thiscall player, manager pushed; CGObjPC's logout, was
// GObjPC_MessengerSub5D7580): the messenger of the player's JID leaves the map, is cleared and
// goes back to its pool.
void CMessengerMgr::Logout(CGObjPC* pPC)
{
    CMessenger* pMessenger = FindMessenger(pPC->GetJID(), 1);
    if (!pMessenger)
        return;
    pMessenger->Clear();
    CMessenger::FreePtr(pMessenger);
}

// 0xD6A998

// Inlined in sub_5D72C0 (the dynamic initializer of 0xCF707C): the singleton step (an existing
// g_pMessengerMgr asserts), the vftable and the map (sub_5D8D10).
CMessengerMgr::CMessengerMgr()
{
}

// sub_5D73B0 (deleting destructor vf00): the vftable, the map (sub_5D7360), then
// g_pMessengerMgr 0.
CMessengerMgr::~CMessengerMgr()
{
    m_mapMessenger.clear();
}

// 0xCF707C
CMessengerMgr g_MessengerMgr;

// sub_5D8640
BOOL CMessengerMgr::SendFailB304(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return BSAssertFail();
    return pPC->SendError(MSG_MESSENGER_ADD_FRIEND_ACK, wError);
}

// sub_5D8670
BOOL CMessengerMgr::SendFailB309(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return FALSE;
    return pPC->SendError(MSG_MESSENGER_SEND_MEMO_ACK, wError);
}

// sub_5D86A0
BOOL CMessengerMgr::SendFailB30C(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return FALSE;
    return pPC->SendError(MSG_MESSENGER_GROUP_MEMO_ACK, wError);
}

// sub_5D82B0
void CMessengerMgr::OnTrsFailed(transaction* pJob, WORD wError)
{
    if (pJob->m_wOpcode != 0xBB06)
        BSAssertFail();
    trs_wait_response* pWait = static_cast<trs_wait_response*>(pJob);
    switch (pWait->m_byQueryType)
    {
    case 2:
        SendFailB304(pWait, wError);
        break;
    case 3:
        SendFailB309(pWait, wError);
        break;
    case 7:
        SendFailB30C(pWait, wError);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Chunk 86: the messenger requests of a player and the shard manager's messenger message

namespace
{

const WORD MSG_MESSENGER_B302_ACK           = 0xB302;
const WORD MESSENGER_ERROR_NO_MESSENGER     = 0x6407;
const WORD MESSENGER_ERROR_B302             = 0x640B;
const WORD MESSENGER_ERROR_TEXT_LENGTH      = 0x6410;
const size_t MESSENGER_MAX_TEXT             = 1000;

}  // namespace

// sub_5D7B30. The binary would write through the NULL result of a failed operator new.
BYTE CMessengerMgr::SendJob(CGObjPC* pPC, BYTE byQueryType, const void* pArg,
                            const char* pszText)
{
    trs_sm_messengerjob* pJob = new trs_sm_messengerjob(pPC->m_dwGameID);
    pJob->m_byQueryType = byQueryType;
    switch (byQueryType)
    {
    case 2:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam1 = (DWORD_PTR)pArg;
        break;
    case 3:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_strTo.assign((const char*)pArg, strlen((const char*)pArg));
        pJob->m_strText.assign(pszText, strlen(pszText));
        pJob->m_dwParam1 = pPC->GetRefObjID();
        break;
    case 7:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_strText.assign(pszText, strlen(pszText));
        pJob->m_vecName = *(const std::vector<std::string>*)pArg;      // sub_5D86D0
        pJob->m_dwParam1 = pPC->GetRefObjID();
        break;
    default:
        // The job stays allocated, as in the binary.
        BSAssertFail();
        return 0;
    }
    int nResult = GetSingleton_COverlappedJobMgr()->Start(pJob);
    if (nResult != 1)
    {
        pJob->OnFailure(2);
        delete pJob;
        return 0;
    }
    return (BYTE)nResult;
}

// sub_5D77D0
WORD CMessengerMgr::RequestRemoveFriend(CGObjPC* pPC, DWORD_PTR dwFriendCharID)
{
    if (!pPC || !dwFriendCharID)
        return 2;
    CMessenger* pMessenger = pPC->m_pMessenger;
    if (!pMessenger)
        return MESSENGER_ERROR_NO_MESSENGER;
    if (!pMessenger->FindFriend((DWORD)dwFriendCharID))
        return 3;
    return SendJob(pPC, 2, (const void*)dwFriendCharID, NULL) ? 1 : 2;
}

// sub_5D7890
WORD CMessengerMgr::RequestSendMemo(CGObjPC* pPC, const std::string* pTo,
                                    const std::string* pText)
{
    if (!pPC)
        return 2;
    if (!pTo->size())
        return 3;
    if (!pText->size() || pText->size() > MESSENGER_MAX_TEXT)
        return MESSENGER_ERROR_TEXT_LENGTH;
    return SendJob(pPC, 3, pTo->c_str(), pText->c_str()) ? 1 : 2;
}

// sub_5D7900
WORD CMessengerMgr::SendGuildMail(const std::vector<std::string>* pNames, CGObjPC* pPC,
                                  const std::string* pText)
{
    if (!pPC)
        return 2;
    if (pNames->empty())
        return 3;
    for (size_t i = 0; i < pNames->size(); ++i)
    {
        if (!pNames->at(i).size())
            return 3;
    }
    if (!pText->size() || pText->size() > MESSENGER_MAX_TEXT)
        return MESSENGER_ERROR_TEXT_LENGTH;
    return SendJob(pPC, 7, pNames, pText->c_str()) ? 1 : 2;
}

// sub_5D7D20
void CMessengerMgr::OnShardMsg(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 1:
    {
        DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        WORD wResult = 2;
        CMessenger* pMessenger = GetSingleton_CMessengerMgr()->Login(pPC, &wResult);
        if (pMessenger && wResult == 1)
        {
            if (pPC->m_pMessenger)
                BSAssertFail();
            pPC->m_pMessenger = pMessenger;
            CMessenger::SendShardRequest6(pPC);
            break;
        }
        // The 64-bit ID goes to the last %d (only its low half is printed).
        __int64 nID64 = pPC->GetID64();
        LogPrintf(0x2000001,
                  "%s Failed to Create Messenger!! error_code[%d]. JID : %d, CharID : %d",
                  pPC->GetCharName(), (int)wResult, dwJID, nID64);
        return;
    }
    case 2:
    {
        DWORD dwJID;
        DWORD dwFriendCharID;
        std::string strName;
        DWORD dwRefObjID;
        *pMsg >> dwJID;
        *pMsg >> dwFriendCharID;
        *pMsg >> strName;
        *pMsg >> dwRefObjID;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        CMessenger* pMessenger = pPC->m_pMessenger;
        if (!pMessenger || pMessenger != GetSingleton_CMessengerMgr()->FindMessenger(dwJID, 0))
            BSAssertFail();
        if (!pMessenger)
        {
            BSAssertFail();
            return;
        }
        pMessenger->AddFriend(dwFriendCharID, strName, (int)dwRefObjID);
        break;
    }
    case 3:
    {
        DWORD dwJID;
        DWORD dwFriendCharID;
        *pMsg >> dwJID;
        *pMsg >> dwFriendCharID;
        if (!CGame::FindPCByJID(dwJID))
            BSAssertFail();
        CMessenger* pMessenger = GetSingleton_CMessengerMgr()->FindMessenger(dwJID, 0);
        if (!pMessenger)
        {
            BSAssertFail();
            return;
        }
        pMessenger->RemoveFriend(dwFriendCharID);
        break;
    }
    case 4:
    {
        DWORD dwJID;
        DWORD dwFriendCharID;
        BYTE byState;
        *pMsg >> dwJID;
        *pMsg >> dwFriendCharID;
        *pMsg >> byState;
        CMessenger* pMessenger = GetSingleton_CMessengerMgr()->FindMessenger(dwJID, 0);
        if (!pMessenger)
            return;
        pMessenger->SetFriendState(dwFriendCharID, byState);
        break;
    }
    case 5:
    {
        DWORD dwJID;
        std::string strName;
        BYTE byValue;
        *pMsg >> dwJID;
        *pMsg >> strName;
        *pMsg >> byValue;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        CMsg* pAnswer = pPC->AllocMsgForPeer(MSG_MESSENGER_B302_ACK);
        BYTE byResult = 2;
        WORD wError = MESSENGER_ERROR_B302;
        pAnswer->WriteBytes(&byResult, 1);
        pAnswer->WriteBytes(&wError, 2);
        pAnswer->WriteBytes(&byValue, 1);
        *pAnswer << strName.c_str();
        pPC->SendMsgToPeer(pAnswer);
        break;
    }
    case 6:
    {
        DWORD dwJID;
        DWORD dwValue;
        std::string strName;
        *pMsg >> dwJID;
        *pMsg >> dwValue;
        *pMsg >> strName;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        CMsg* pNotify = pPC->AllocMsgForPeer(MSG_MESSENGER_NOTIFY);
        Msg_WriteByte(pNotify, 6);
        pNotify->WriteBytes(&dwValue, 4);
        *pNotify << strName.c_str();
        pPC->SendMsgToPeer(pNotify);
        break;
    }
    case 7:
    {
        DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        CMessenger* pMessenger = pPC->m_pMessenger;
        if (!pMessenger)
        {
            BSAssertFail();
            return;
        }
        pMessenger->ReadFriendList(pMsg);
        break;
    }
    case 8:
    {
        DWORD dwJID;
        __int64 nID64;
        std::string strFrom;
        int nRefObjID;
        std::string strText;
        DWORD dwNo = 0;
        *pMsg >> dwJID;
        *pMsg >> nID64;
        *pMsg >> strFrom;
        *pMsg >> nRefObjID;
        *pMsg >> strText;
        *pMsg >> dwNo;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        CMessenger* pMessenger = pPC->m_pMessenger;
        if (!pMessenger)
        {
            BSAssertFail();
            return;
        }
        pMessenger->ReceiveMemo(&nID64, &strFrom, nRefObjID, &strText, &dwNo);
        break;
    }
    default:
        break;
    }
    pMsg->SkipRemaining();
}

// ---------------------------------------------------------------------------------------------
// The pool of the messengers (LINKGAP pass; no init function, 500 per block, the name from its
// SetName instance 0x5D9960).
CChunkAllocatorST<CMessenger> CMessenger::s_Pool(NULL, 0, 500,
    "CMessenger");                                                  // 0xCF7020, initializer 0x5D9130
