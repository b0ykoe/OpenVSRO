#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/thread/SynchObject.h"
#include "BSNet/CClassLink.h"   // CClassLink<T>, CClassLinkTraits<T>: the per-class intrusive object list

class CMsg;
class CSockStream;
class CTask;
class IFile;
struct SECURITY_HANDSHAKE_PARAM;

// Events a session posts to its task's queue: a CMsg with the event as opcode, the session ID
// in CMsg::m_dwSessionID and the payload DWORD session ID, DWORD parameter.
enum
{
    SESSION_EVENT_CONNECTED     = 0x1001,   // parameter: socket role (0 accepted, 1 connected)
    SESSION_EVENT_CLOSED        = 0x1002,   // parameter: the socket's close state or the reason
    SESSION_EVENT_HANDSHAKED    = 0x1003,   // parameter: 6
    SESSION_EVENT_FILE_PROGRESS = 0x1004,   // parameter: bytes received so far
    SESSION_EVENT_FILE_DONE     = 0x1005,   // parameter: the IFile*
    SESSION_EVENT_FILE_FAILED   = 0x1006,   // parameter: 0
};

// Task IDs registered by the engine. Sessions only accept task IDs with one of the bits
// 0x11000000.
enum
{
    NETENGINE_TASK_LISTEN       = 0x10000001,   // proactor of the listener
    NETENGINE_TASK_IO           = 0x10000002,   // proactor of the session sockets
    NETENGINE_TASK_MAINTAINER   = 0x10000003,
    NETENGINE_TASK_DATAGRAM     = 0x10000005,   // peer process (g_dwNetDatagramTaskID)
    NETENGINE_TASK_MASK         = 0x11000000,
};

// A connection of the engine: binds a stream socket to an ID and to the task that receives its
// messages and events. Sessions come from the session table's pool and are reused.
class CSession
{
public:
    CSession();
    virtual ~CSession();                                                // 0

    static CSession* FromLink(CClassLink<CSession>* pLink)
    {
        return (CSession*)((BYTE*)pLink - FIELD_OFFSET(CSession, m_Link));
    }

    // Under the session lock: binds the socket, the ID and the task, links the session, posts
    // SESSION_EVENT_CONNECTED and attaches the socket to the I/O proactor (which starts
    // receiving). FALSE when the task is unknown or the socket could not be attached.
    BOOL Bind(CSockStream* pSock, DWORD dwID, DWORD dwTaskID);
    // Sets the socket's message task and remembers its ID; FALSE for unknown IDs.
    BOOL AttachTask(DWORD dwTaskID);
    // Unless the engine is shutting down: SESSION_EVENT_CLOSED, keep-alive bookkeeping, socket
    // back to its pool, transfer file closed, fields cleared.
    void CloseInternal(DWORD dwReason);
    // Clears the socket's message task (engine shutdown).
    void DisconnectSocketIfAny();
    void ResetIoFields();
    // Allocates the event message and pushes it to the session's task (if it has a job).
    void PostEvent(WORD wEvent, DWORD dwID, DWORD_PTR dwParam);
    // Under the session lock: FALSE when there is no usable socket, the socket is closing
    // (close state 6) or nothing was received for more than dwTimeout ms (-1: no limit).
    BOOL IsAlive(DWORD dwTimeout);
    BOOL StartHandshake(SECURITY_HANDSHAKE_PARAM* pParam);
    // 0x8008 when there is no open socket, otherwise CSockStream::SendMsg.
    int SendMsg(CMsg* pMsg);

    // file transfer (FileTransfer.cpp)
    BOOL BeginFileTransfer(int nFileType, std::string strPath, DWORD dwSize, DWORD dwOffset);
    BOOL SendFile(DWORD dwOffset, int nFileType, std::string strPath);
    BOOL OpenTransferFile(DWORD dwSize, int nFileType, std::string& strPath, DWORD dwOffset);
    int CloseTransferFile();
    DWORD GetTransferPercent();
    BOOL AddReceived(DWORD dwBytes);

public:
    CClassLink<CSession>    m_Link;             // +4
    // 1: no packet security, never reaped, kept by CleanupDisconnectedSessions
    // (ExcludeSessionFromCleanup).
    BOOL                    m_bTrusted;         // +14
    DWORD                   m_dwID;             // +18
    DWORD                   m_dwTaskID;         // +1C
    DWORD                   m_dwTransferred;    // +20  bytes of the file sent / received
    IFile*                  m_pFile;            // +24  file being transferred
    CSockStream*            m_pSocket;          // +28
    CCriticalSectionBS      m_cs;               // +2C
public:
    // ProactorMap_Find_wrap: the task registered under dwTaskID, NULL for IDs without the
    // NETENGINE_TASK_MASK bits.
    static CTask* FindTask(DWORD dwTaskID);
    // Session_PostEvent_wrap (0x4924e0): SESSION_EVENT_HANDSHAKED.
    void PostHandshakeEvent();
    // FileTransfer_AccumulateSent (0x492C40): adds dwBytes to the bytes sent; TRUE when the
    // whole file was sent.
    BOOL AddSent(DWORD dwBytes);
    // FileTransfer_Finish (0x492CE0): ends the transfer: nResult != 0 keeps the file registered
    // (context 0), closes it and posts SESSION_EVENT_FILE_DONE; otherwise closes it and posts
    // SESSION_EVENT_FILE_FAILED.
    void FinishTransfer(int nResult);
};

C_ASSERT(sizeof(CClassLink<CSession>) == 0x10);
C_ASSERT(FIELD_OFFSET(CSession, m_Link) == 4);
C_ASSERT(FIELD_OFFSET(CSession, m_bTrusted) == 0x14);
C_ASSERT(FIELD_OFFSET(CSession, m_dwID) == 0x18);
C_ASSERT(FIELD_OFFSET(CSession, m_pFile) == 0x24);
C_ASSERT(FIELD_OFFSET(CSession, m_pSocket) == 0x28);
C_ASSERT(FIELD_OFFSET(CSession, m_cs) == 0x2C);
C_ASSERT(sizeof(CSession) == 0x68);

// Creates every directory of the path's directory part. Always TRUE.
BOOL CreateDirectoryTreeForPath(const std::string& strPath);

