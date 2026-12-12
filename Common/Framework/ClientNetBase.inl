// The bodies of CClientNetBase (ClientNetBase.h). The program's ClientNet.cpp includes this file
// once, after its own ClientNet.h / ClientNetData.h / ClientProcess.h, and instantiates the base
// with its types. Those headers supply:
//   g_pClientNetData      the program's CClientNetData* (TData)
//   g_ClientNetShared     the program's CLIENTNET_SHARED (TShared)
//   CClientProcess        the program's client task class (its runtime class is registered)
#pragma once

#include <string.h>

#include "BSLib/thread/Task.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "BSNet/Session.h"
#include "Common/Framework/ClientNetBase.h"
#include "Common/Framework/ClientProcessBase.h"

template <class TData, class TShared>
BYTE CClientNetBase<TData, TShared>::Start(DWORD dwStartMode, DWORD dwTaskParam, BYTE byLocale,
                                           const char* pszClientName, DWORD dwVersion,
                                           const GatewayAddrMap* pGateways, BYTE* pbyGatewayID,
                                           WORD wPort, const char* pszClientPath, DWORD,
                                           DWORD bUseMsgQueue)
{
    g_pClientNetData->m_bConnecting = 1;

    if (!g_pBSNet)
    {
        g_pBSNet = &m_NetEngine;

        BSNET_INIT_PARAM param;
        param.nSendFileType = 1;
        param.aSocket[1].dwSendMode = 1;
        param.aSocket[1].dwSessionParam = g_dwClientTaskID;
        param.dwFlags = 2;
        param.dwFileCacheLimit = 0;
        param.dw8C = 0x112;
        param.dw90 = 0x12A;
        param.aSocket[0].dwSendMode = 0;
        param.nRecvFileType = 0;
        if (!g_pBSNet->Initialize(param))
        {
            Shutdown();
            g_pClientNetData->m_bConnecting = 0;
            return CLIENTNET_START_INIT_FAILED;
        }
        if (!g_pBSNet->StartProactorWorkers(g_dwNetIoTaskID, 1, 0, 0, 0, NULL))
        {
            Shutdown();
            g_pClientNetData->m_bConnecting = 0;
            return CLIENTNET_START_IO_TASK_FAILED;
        }
        if (!g_pBSNet->RegisterProactor(g_dwClientTaskID, NULL,
                                        &CClientProcess::classCClientProcess,
                                        (void*)dwTaskParam))
        {
            Shutdown();
            g_pClientNetData->m_bConnecting = 0;
            return CLIENTNET_START_REGISTER_FAILED;
        }
        if (!g_pBSNet->StartProactorWorkers(g_dwClientTaskID, 1, 0, 0, 0, NULL))
        {
            Shutdown();
            g_pClientNetData->m_bConnecting = 0;
            return CLIENTNET_START_TASK_FAILED;
        }
    }

    g_pClientNetData->m_strClientName.assign(pszClientName, strlen(pszClientName));
    if (pszClientPath)
        g_ClientNetShared.strClientPath.assign(pszClientPath, strlen(pszClientPath));
    else
        g_ClientNetShared.strClientPath.erase();

    g_pClientNetData->m_byLocale = byLocale;
    g_pClientNetData->m_dwVersion = dwVersion;
    g_pClientNetData->m_dwStartMode = dwStartMode;
    g_pClientNetData->m_dwTaskParam = dwTaskParam;

    hostent* pHost = gethostbyname("localhost");
    if (!pHost)
    {
        g_pClientNetData->m_bConnecting = 0;
        return CLIENTNET_START_NO_LOCALHOST;
    }
    pHost = gethostbyname(pHost->h_name);
    if (!pHost)
    {
        g_pClientNetData->m_bConnecting = 0;
        return CLIENTNET_START_NO_LOCAL_HOST;
    }

    DWORD dwLocalIP;
    memcpy(&dwLocalIP, *pHost->h_addr_list, pHost->h_length);
    g_pClientNetData->m_dwLocalIP = dwLocalIP;
    g_pClientNetData->m_strLocalHostName.assign(pHost->h_name, strlen(pHost->h_name));

    String strHost;
    for (typename GatewayAddrMap::const_iterator it = pGateways->begin(); it != pGateways->end();
         ++it)
    {
        strHost.assign(it->second.second, 0, String::npos);
        *pbyGatewayID = it->second.first;
        if (!g_pBSNet->Connect(strHost.c_str(), wPort, NULL, g_dwClientTaskID, 0))
            continue;

        m_pClientTask = g_pBSNet->GetProactor(g_dwClientTaskID);
        g_pClientNetData->m_dwConnectTick = GetTickCount();
        g_pClientNetData->m_dwLastSendTick = GetTickCount();
        g_pClientNetData->m_bReconnecting = 0;
        g_pClientNetData->m_strServerHost.assign(strHost, 0, String::npos);
        g_pClientNetData->m_wServerPort = wPort;
        g_pClientNetData->m_bPatchNeeded = 0;
        if (!pszClientPath || !lstrlenA(pszClientPath))
            return CLIENTNET_START_OK_NO_ARG;

        g_pClientNetData->m_strClientPath.assign(pszClientPath, strlen(pszClientPath));
        g_ClientNetShared.dwDownloading = 0;
        g_ClientNetShared.dwFileCount = 0;
        g_ClientNetShared.byTotalPercent = 0;
        g_ClientNetShared.pCurrentFile = NULL;
        g_ClientNetShared.byFilePercent = 0;
        g_pClientNetData->m_bUseMsgQueue = bUseMsgQueue;
        return CLIENTNET_START_OK;
    }

    g_pClientNetData->m_bConnecting = 0;
    return CLIENTNET_START_NO_GATEWAY;
}

template <class TData, class TShared>
void CClientNetBase<TData, TShared>::Shutdown()
{
    if (g_pBSNet)
    {
        m_NetEngine.Shutdown();
        g_pBSNet = NULL;
    }
}

template <class TData, class TShared>
void CClientNetBase<TData, TShared>::RequestShardList()
{
    if (g_pClientNetData->m_dwServerType == CLIENT_SERVER_GATEWAY)
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(TRUE);
        pMsg->SetOpcode(GATEWAY_MSG_SHARD_LIST_REQ);
        g_pBSNet->SendMsg(g_pClientNetData->m_dwSessionID, pMsg);
        g_pBSNet->ReleaseMsg(pMsg);
        g_pClientNetData->m_dwLastSendTick = GetTickCount();
    }
}

template <class TData, class TShared>
void CClientNetBase<TData, TShared>::RequestShardListPing()
{
    if (g_pClientNetData->m_dwServerType == CLIENT_SERVER_GATEWAY)
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(TRUE);
        pMsg->SetOpcode(GATEWAY_MSG_SHARD_LIST_PING_REQ);
        g_pBSNet->SendMsg(g_pClientNetData->m_dwSessionID, pMsg);
        g_pBSNet->ReleaseMsg(pMsg);
        g_pClientNetData->m_dwLastSendTick = GetTickCount();
    }
}

template <class TData, class TShared>
BOOL CClientNetBase<TData, TShared>::Reconnect()
{
    g_pClientNetData->m_bReconnecting = 1;
    g_pClientNetData->m_strUserID.erase(g_pClientNetData->m_strUserID.begin(),
                                        g_pClientNetData->m_strUserID.end());
    g_pClientNetData->m_strPassword.erase(g_pClientNetData->m_strPassword.begin(),
                                          g_pClientNetData->m_strPassword.end());
    g_pClientNetData->m_strAgentHost.erase(g_pClientNetData->m_strAgentHost.begin(),
                                           g_pClientNetData->m_strAgentHost.end());
    g_pClientNetData->m_wAgentPort = 0;
    g_pClientNetData->m_dwServerType = 0;
    g_pBSNet->DisconnectSession(g_pClientNetData->m_dwSessionID, 1);
    g_pClientNetData->m_dwSessionID = 0;

    // Throws away whatever the client task did not handle yet.
    CMsg* pMsg = NULL;
    g_pClientNetData->m_RecvQueue.Stop();
    g_pClientNetData->m_RecvQueue.Pop(&pMsg, 0, TRUE);
    while (pMsg)
    {
        g_pBSNet->ReleaseMsg(pMsg);
        pMsg = NULL;
        g_pClientNetData->m_RecvQueue.Pop(&pMsg, 0, TRUE);
    }
    g_pClientNetData->m_RecvQueue.Start();

    return g_pBSNet->Connect(g_pClientNetData->m_strServerHost.c_str(),
                             g_pClientNetData->m_wServerPort, NULL, g_dwClientTaskID, 0) != 0;
}

template <class TData, class TShared>
bool CClientNetBase<TData, TShared>::OpenDatagram()
{
    if (!g_pBSNet->RegisterDatagramProactor(g_dwClientTaskID))
        return false;
    return g_pBSNet->OpenDatagramSocket(0) == 0;
}

template <class TData, class TShared>
bool CClientNetBase<TData, TShared>::PostConnectDownload()
{
    CMsg* pMsg = AllocMsg(CLIENT_MSG_CONNECT_DOWNLOAD, FALSE);
    m_pClientTask->m_pQueue->Push(pMsg);
    return true;
}

template <class TData, class TShared>
bool CClientNetBase<TData, TShared>::PostCancelDownload()
{
    if (!g_pBSNet)
        return false;
    CMsg* pMsg = AllocMsg(CLIENT_MSG_CANCEL_DOWNLOAD, FALSE);
    m_pClientTask->m_pQueue->Push(pMsg);
    return true;
}

template <class TData, class TShared>
CMsg* CClientNetBase<TData, TShared>::AllocMsg(WORD wOpcode, BOOL bEncrypted)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(bEncrypted);
    pMsg->SetOpcode(wOpcode);
    return pMsg;
}

template <class TData, class TShared>
LONG CClientNetBase<TData, TShared>::ReleaseMsg(CMsg* pMsg)
{
    return g_pBSNet->ReleaseMsg(pMsg);
}

template <class TData, class TShared>
int CClientNetBase<TData, TShared>::SendMsg(CMsg* pMsg)
{
    DWORD dwSessionID = g_pClientNetData->m_dwSessionID;
    if (!dwSessionID)
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return -1;
    }

    // The original calls an empty function when the send reports a result.
    int nResult = g_pBSNet->SendMsg(dwSessionID, pMsg);
    g_pBSNet->ReleaseMsg(pMsg);
    g_pClientNetData->m_dwLastSendTick = GetTickCount();
    return nResult;
}

template <class TData, class TShared>
CQueMT9x<CMsg*>* CClientNetBase<TData, TShared>::GetRecvQueue()
{
    return &g_pClientNetData->m_RecvQueue;
}

template <class TData, class TShared>
typename CClientNetBase<TData, TShared>::PatchFileList*
CClientNetBase<TData, TShared>::GetPatchFileList()
{
    return &g_pClientNetData->m_listPatchFiles;
}

template <class TData, class TShared>
typename CClientNetBase<TData, TShared>::FarmList* CClientNetBase<TData, TShared>::GetFarmList()
{
    return &g_pClientNetData->m_listFarms;
}

template <class TData, class TShared>
typename CClientNetBase<TData, TShared>::ShardList* CClientNetBase<TData, TShared>::GetShardList()
{
    return &g_pClientNetData->m_listShards;
}

template <class TData, class TShared>
TShared* CClientNetBase<TData, TShared>::GetShared()
{
    return &g_ClientNetShared;
}

template <class TData, class TShared>
WORD CClientNetBase<TData, TShared>::GetPeerPairValue(BYTE bySlot)
{
    BYTE bySelf = g_pClientNetData->m_bySelfSlot;
    PEER_PAIR_TABLE* pTable = g_pClientNetData->m_pPairTable;
    BYTE nMax = pTable->m_nMax;
    if (nMax < bySelf || nMax < bySlot)
        return 0xFFFF;
    return pTable->m_vecValues[bySelf + bySlot * (nMax + 1)];
}

template <class TData, class TShared>
CMsg* CClientNetBase<TData, TShared>::CreatePeerMsg(WORD wOpcode, BYTE bySlot)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(wOpcode);
    pMsg->WriteBytes(&g_pClientNetData->m_bySelfSlot, 1);

    WORD wValue = GetPeerPairValue(bySlot);
    pMsg->WriteBytes(&wValue, 2);
    return pMsg;
}

template <class TData, class TShared>
int CClientNetBase<TData, TShared>::SendToPeer(BYTE bySlot, CMsg* pMsg)
{
    int nResult;
    if (bySlot)
    {
        PEER_ENTRY* pEntry = g_pClientNetData->m_PeerTable.GetSlot(bySlot);
        if (!pEntry)
        {
            g_pBSNet->ReleaseMsg(pMsg);
            return CLIENTNET_ERR_NO_PEER;
        }
        nResult = g_pBSNet->SendDatagram((const sockaddr*)&pEntry->m_Addr, pMsg);
    }
    else
    {
        nResult = g_pBSNet->SendDatagram((const sockaddr*)&g_pClientNetData->m_ServerAddr, pMsg);
    }
    g_pBSNet->ReleaseMsg(pMsg);
    return nResult;
}

template <class TData, class TShared>
int CClientNetBase<TData, TShared>::SendPeerHello(BYTE bySlot)
{
    CMsg* pMsg = CreatePeerMsg(CLIENT_MSG_PEER_HELLO, bySlot);
    return SendToPeer(bySlot, pMsg);
}

template <class TData, class TShared>
void CClientNetBase<TData, TShared>::GetLocalAddress(DWORD* pdwIP, String* pstrHostName)
{
    *pdwIP = g_pClientNetData->m_dwLocalIP;
    pstrHostName->assign(g_pClientNetData->m_strLocalHostName, 0, String::npos);
}

template <class TData, class TShared>
LONG CClientNetBase<TData, TShared>::BroadcastToPeers(CMsg* pMsg)
{
    WORD wOpcode = pMsg->GetOpcode();
    BYTE nSlots = 0;
    PeerSlotVector::iterator it = g_pClientNetData->m_PeerTable.Begin(&nSlots);
    for (BYTE i = 0; i < nSlots; ++i, ++it)
    {
        if (*it && i != g_pClientNetData->m_bySelfSlot)
        {
            CMsg* pCopy = CreatePeerMsg(wOpcode, i);
            pCopy->WriteBytes(pMsg->m_pData + pMsg->m_wReadPos,
                              (WORD)(pMsg->m_wWritePos - pMsg->m_wReadPos));
            SendToPeer(i, pCopy);
        }
    }
    return ReleaseMsg(pMsg);
}

template <class TData, class TShared>
void CClientNetBase<TData, TShared>::HelloAllPeers()
{
    BYTE nSlots = 0;
    PeerSlotVector::iterator it = g_pClientNetData->m_PeerTable.Begin(&nSlots);
    for (BYTE i = 0; i < nSlots; ++i, ++it)
    {
        if (*it && i != g_pClientNetData->m_bySelfSlot)
            SendPeerHello(i);
    }
}

template <class TData, class TShared>
int CClientNetBase<TData, TShared>::GetFileTime(const char* pszPath, FILETIME* pftLastWrite)
{
    return GetPackFileTime(pszPath, &g_pClientNetData->m_FileTransMgr.m_Packer.m_FileManager,
                           pftLastWrite);
}

template <class TData, class TShared>
BOOL CClientNetBase<TData, TShared>::IsFileTime(const char* pszPath, DWORD dwLow, DWORD dwHigh)
{
    FILETIME ft;
    return GetPackFileTime(pszPath, &g_pClientNetData->m_FileTransMgr.m_Packer.m_FileManager,
                           &ft)
        && dwHigh == ft.dwHighDateTime && dwLow == ft.dwLowDateTime;
}

template <class TData, class TShared>
typename CClientNetBase<TData, TShared>::NoticeVector*
CClientNetBase<TData, TShared>::GetNotices()
{
    return &g_pClientNetData->m_vecNotices;
}

template <class TData, class TShared>
BOOL CClientNetBase<TData, TShared>::IsConnected()
{
    return g_pClientNetData->m_dwSessionID != 0;
}

template <class TData, class TShared>
void CClientNetBase<TData, TShared>::GetBlockInfo(String* pstrReason, String* pstrEndTime)
{
    pstrReason->assign(g_pClientNetData->m_strBlockReason, 0, String::npos);
    pstrEndTime->assign(g_pClientNetData->m_strBlockEndTime, 0, String::npos);
}

template <class TData, class TShared>
BYTE CClientNetBase<TData, TShared>::IsConnecting()
{
    return g_pClientNetData->m_bConnecting;
}
