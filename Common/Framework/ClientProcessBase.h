#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/thread/ServiceObject.h"
#include "Common/Framework/ClientNetDataBase.h"
#include "Common/Framework/PeerTable.h"

class CMsg;

namespace ServerFramework
{
class CMassiveMsg;
}

// Opcodes the client task handles or sends (engine events 0x1xxx, its own messages 0x2Fxx).
enum
{
    CLIENT_MSG_SESSION_CREATED      = 0x1001,
    CLIENT_MSG_SESSION_CLOSED       = 0x1002,
    CLIENT_MSG_SESSION_READY        = 0x1003,
    CLIENT_MSG_FILE_PROGRESS        = 0x1004,
    CLIENT_MSG_FILE_DONE            = 0x1005,
    CLIENT_MSG_FILE_FAILED          = 0x1006,
    CLIENT_MSG_IDENTITY             = 0x2001,   // both directions
    CLIENT_MSG_KEEP_ALIVE           = 0x2002,
    CLIENT_MSG_PEER_JOINED          = 0x200E,
    CLIENT_MSG_PEER_LEFT            = 0x200F,
    CLIENT_MSG_PEER_SETUP           = 0x2012,
    CLIENT_MSG_PEER_HELLO           = 0x2013,   // also sent by CClientNetBase::SendPeerHello
    CLIENT_MSG_CONNECT_DOWNLOAD     = 0x2F01,   // CClientNetBase::PostConnectDownload
    CLIENT_MSG_CANCEL_DOWNLOAD      = 0x2F02,   // CClientNetBase::PostCancelDownload
    CLIENT_MSG_TIMER                = 0x2F03,   // posted by the multimedia timer
    CLIENT_MSG_MASSIVE              = 0x600D,
    CLIENT_MSG_PEER_SETUP_ACK       = 0x6011,   // datagram to the server
    CLIENT_MSG_6902                 = 0x6902,
    GATEWAY_MSG_PATCH_REQ           = 0x6100,
    AGENT_MSG_LOGIN_REQ             = 0x6103,
    GATEWAY_MSG_NOTICE_REQ          = 0x6104,
    CLIENT_MSG_FILE_ACK             = 0xA004,
    GATEWAY_MSG_PATCH_ACK           = 0xA100,   // massive
    GATEWAY_MSG_SHARD_LIST_ACK      = 0xA101,
    GATEWAY_MSG_LOGIN_ACK           = 0xA102,
    AGENT_MSG_LOGIN_ACK             = 0xA103,
    GATEWAY_MSG_NOTICE_ACK          = 0xA104,   // massive
};

// Notifications to the owner window (CClientNetDataBase::m_bUseMsgQueue: queued as messages of
// opcode (notification - WM_USER) with the DWORDs wParam and lParam instead).
enum
{
    CLIENT_WM_UNHANDLED             = 0x13F0,   // wParam 0: lParam is the CMsg, 1: the
                                                // CMassiveMsg; the receiver releases it
    CLIENT_WM_PATCH_RESULT          = 0x13F1,   // wParam 1 up to date, 2 patch needed
                                                // (lParam new version), 3..5 errors
    CLIENT_WM_SHARD_LIST            = 0x13F2,
    CLIENT_WM_LOGIN_RESULT          = 0x13F3,   // wParam / lParam result codes
    CLIENT_WM_NOTICES               = 0x13F4,
    CLIENT_WM_DOWNLOAD_START        = 0x13F5,
    CLIENT_WM_DOWNLOAD_PROGRESS     = 0x13F6,   // lParam &g_ClientNetShared
    CLIENT_WM_FILE_RECEIVED         = 0x13F7,   // lParam the CLIENT_PATCH_FILE
    CLIENT_WM_DOWNLOAD_DONE         = 0x13F8,   // lParam new version
    CLIENT_WM_DOWNLOAD_ERROR        = 0x13F9,   // wParam 2 nothing to download, 3 transfer
                                                // failed, 4 session lost, 5 no connection
    CLIENT_WM_DOWNLOAD_CANCELED     = 0x13FA,
    CLIENT_WM_DISCONNECTED          = 0x13FB,
    CLIENT_WM_6902                  = 0x13FC,
    CLIENT_WM_PEER_SETUP            = 0x13FE,
    CLIENT_WM_PEER_CHANGED          = 0x13FF,   // wParam slot, lParam the peer's address
                                                // (joined) or the reason (left)
};

// The message handler of the client task (g_dwClientTaskID): answers of the gateway, agent and
// download servers, the engine's session and file transfer events and the task's own messages.
// It keeps the program's CClientNetData (TData) up to date and tells the owner window
// (CClientNetBase::Start's dwTaskParam) about the results.
//
// TDerived is the program's CClientProcess (declared __single_inheritance before it derives
// from this base, so that a handler pointer is 4 bytes). The base declares the vftable slots
// 2, 3 and 6..25, which every program has in this order; the program declares GetRuntimeClass
// (0), the destructor (1), SignalStop (4) and its own handlers from slot 26 on, among them the
// peer handlers OnMsg_2012 / 200E / 200F / 2013, whose bodies are OnPeerSetup / OnPeerJoined /
// OnPeerLeft / OnPeerHello here. TDerived also supplies:
//   void RegisterOwnHandlers();            its entries of m_aHandler (Initialize)
//   void ReadLoginGrantTail(CMsg* pMsg);   the rest of an accepted 0xA102
//   WPARAM ReadLoginError1(CMsg* pMsg);    the rest of the 0xA102 error 1 (the wParam)
// The bodies are in ClientProcessBase.inl, which the program's ClientProcess.cpp includes and
// instantiates.
template <class TDerived, class TData>
class CClientProcessBase : public CServiceObject
{
public:
    typedef typename TData::String String;

    // Message handler: packets come as pMsg (pMassive NULL), reassembled 0x600D messages as
    // pMassive.
    typedef void (TDerived::*PFN_HANDLER)(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);

    // pParam is the owner window. Fills the handler table and starts the 1.666 s multimedia
    // timer that posts CLIENT_MSG_TIMER to the task.
    virtual BOOL Initialize(void* pOwner, void* pParam);                       // 2
    // Dispatches the task's messages until the queue fails or the stop flag is set.
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);                      // 3

    // Calls the handler of the opcode; a message whose opcode has neither 0x1000 nor 0x2000 set
    // is a peer datagram and must carry the pair value of (sender slot, own slot). The message
    // is released afterwards unless the unhandled handler took it.
    virtual void Dispatch(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);  // 6
    // Hands the message to the owner window (window message or queue).
    virtual void OnUnhandledMsg(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 7

    // Session events of the engine.
    virtual void OnMsg_1001(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 8
    virtual void OnMsg_1002(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 9
    virtual void OnMsg_1003(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 10
    // File transfer events of the engine.
    virtual void OnMsg_1004(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 11
    virtual void OnMsg_1005(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 12
    virtual void OnMsg_1006(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 13
    // The server says which module it is; logs in or starts the download.
    virtual void OnMsg_2001(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 14
    virtual void OnMsg_A100(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 15
    virtual void OnMsg_A101(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 16
    virtual void OnMsg_A102(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 17
    virtual void OnMsg_A103(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 18
    virtual void OnMsg_A004(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 19
    virtual void OnMsg_600D(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 20
    virtual void OnMsg_A104(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 21
    virtual void OnMsg_6902(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 22
    // The task's own messages.
    virtual void OnMsg_2F01(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 23
    virtual void OnMsg_2F02(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 24
    virtual void OnMsg_2F03(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 25

    // Multimedia timer callback; dwUser is the task.
    static void CALLBACK OnTimerEvent(UINT uTimerID, UINT uMsg, DWORD_PTR dwUser,
                                      DWORD_PTR dw1, DWORD_PTR dw2);

    // The patch information of 0xA100 (download server, new version, files).
    static void ReadPatchFileList(ServerFramework::CMassiveMsg* pMassive);
    // "<date> <time>" in the user's long date and time formats.
    static String FormatDateTime(const SYSTEMTIME* pDate);

protected:
    CClientProcessBase() {}
    ~CClientProcessBase() {}

    void Notify(UINT uMsg, WPARAM wParam, LPARAM lParam);
    // 0x6104 {locale} to the gateway (asks for the notices).
    void SendNoticeRequest();

    // The bodies of the program's peer handler slots (0x2012 / 0x200E / 0x200F / 0x2013).
    void OnPeerSetup(CMsg* pMsg);
    void OnPeerJoined(CMsg* pMsg);
    void OnPeerLeft(CMsg* pMsg);
    void OnPeerHello(CMsg* pMsg);

    // Pair value the peer in slot byFrom puts into its datagrams to slot byTo (see
    // CClientNetBase::CreatePeerMsg); 0xFFFF when a slot is out of the table.
    static WORD GetPeerPairValue(BYTE byFrom, BYTE byTo);
    // A table for the slots 0..nMax with a random value for every pair of different slots,
    // 0xFFFF on the diagonal.
    static void InitPeerPairTable(PEER_PAIR_TABLE* pTable, BYTE nMax);
    // The values between the own slot and the server (slot 0) and the other peers.
    static void ReadPeerPairValues(PEER_PAIR_TABLE* pTable, CMsg* pMsg, BYTE bySelf);
    // A peer of 0x200E {WORD, DWORD, string, DWORD, DWORD IP, WORD port}.
    static void ReadPeerEntry(CMsg* pMsg, PEER_ENTRY* pPeer);
    // {WORD length, characters}.
    static void ReadMassiveString(ServerFramework::CMassiveMsg* pMassive, String* pstr);

public:
    HWND                    m_hWnd;                 // +4C  the owner window (pParam)
    UINT                    m_uTimerID;             // +50
    BOOL                    m_bIdentified;          // +54  0x2001 received on this session
    ServerFramework::CMassiveMsg* m_pMassive;       // +58  0x600D being reassembled
    // Room for 0xFFFF opcodes only: Dispatch takes opcode 0xFFFF as unhandled (the original reads
    // behind the object).
    PFN_HANDLER             m_aHandler[0xFFFF];     // +5C
};
