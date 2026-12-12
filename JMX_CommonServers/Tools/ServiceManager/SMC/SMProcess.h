#pragma once

#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>

#include "BSLib/thread/ServiceObject.h"

class CMsg;

namespace ServerFramework
{
class CMassiveMsg;
}

class __single_inheritance CSMProcess;

// Handler of a message of the console's task: pMsg, or pMassive (pMsg NULL) for a completed
// massive message.
typedef void (CSMProcess::*PFN_SM_MSG_HANDLER)(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);
C_ASSERT(sizeof(PFN_SM_MSG_HANDLER) == 4);

enum
{
    // Protocol version of the login (0x7001); the division manager refuses other values. The
    // login dialog shows it.
    SMC_PROTOCOL_VERSION    = 24,
};

// Window messages the task posts to the frame window (CFrameWindow).
enum
{
    // wParam 0: lParam is a CMsg, 1: a CMassiveMsg; the frame window passes it to the
    // architecture or the plugins and releases it.
    WM_SM_DISPATCH          = 0x4F0,
    // The division manager identified itself (wParam 0) or the peer was not one (1).
    WM_SM_CONNECTED         = 0x4F1,
    // The session to the division manager closed.
    WM_SM_DISCONNECTED      = 0x4F2,
};

// The console's task (runtime class "CSMProcess" 0x495308, 0x40054 bytes, vftable 0x4954AC):
// created by the network engine for SMC_TASK_MAIN (CSMNet::Start) with the frame window as
// parameter. It logs in to the division manager, keeps the session alive and hands every other
// message to the frame window.
class CSMProcess : public CServiceObject
{
    BS_DECLARE_DYNCREATE(CSMProcess)                                            // 0

public:
    // 0x4233D0
    CSMProcess();
    // 0x424230 (deleting 0x423430)
    virtual ~CSMProcess();                                                      // 1

    // 0x423550: pParam is the frame window. Every opcode goes to OnUnhandledMsg but those
    // registered here. TRUE.
    virtual BOOL Initialize(void* pOwner, void* pParam);                       // 2
    // 0x4235F0: pops the task's messages and calls their handlers; releases each message
    // unless OnUnhandledMsg took it.
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);                      // 3
    // 0x423670: stops the timer. 1.
    virtual int SignalStop();                                                   // 4

    // 0x423690: WM_SM_DISPATCH to the frame window.
    virtual void OnUnhandledMsg(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 6
    // 0x4236E0: 0x1001 {DWORD session, DWORD role}, nothing else.
    virtual void OnSessionConnected(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 7
    // 0x4238A0: 0x1002.
    virtual void OnSessionClosed(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);  // 8
    // 0x423770: 0x1003, the security handshake finished: 0x2001 {"ServiceManager", 0} and
    // the timer.
    virtual void OnSessionHandshaked(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);  // 9
    // 0x423960: 0x2001 {string module, BYTE}: a GlobalManager gets the login 0x7001.
    virtual void OnMsg_2001(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 10
    // 0x423B80: 0x2007 (timer): 0x7204 and the keep-alive.
    virtual void OnTimer(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);      // 11
    // 0x423DE0: 0x600D, the parts of a massive message.
    virtual void OnMsg_600D(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 12
    // 0x423C80: login answer.
    virtual void OnMsg_B001(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 13
    // 0x423DA0: architecture.
    virtual void OnMsg_B002(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 14
    // 0x423EE0: answer of a request relayed to a body (0x7203): {BYTE 1, WORD opcode, data}
    // goes to the frame window as a message with that opcode; {BYTE 2, WORD body, WORD
    // opcode} as 0xB203 {2, body, opcode}.
    virtual void OnMsg_B203(CMsg* pMsg, ServerFramework::CMassiveMsg* pMassive);   // 15

    // fptc (0x423510): timer callback, 0x2007 into the task's queue (dwUser).
    static void CALLBACK OnTimerEvent(UINT uTimerID, UINT uMsg, DWORD_PTR dwUser, DWORD_PTR dw1,
                                      DWORD_PTR dw2);

    // 0x4236C0
    BOOL PostToWindow(UINT uMsg, WPARAM wParam);
    void RegisterHandler(WORD wOpcode, PFN_SM_MSG_HANDLER pfnHandler)
    {
        m_aHandler[wOpcode] = pfnHandler;
    }

public:
    // The table has room for opcodes 0..0xFFFE, like the servers' (0xFFFF reads m_hWnd).
    PFN_SM_MSG_HANDLER              m_aHandler[0xFFFF];     // +4C
    HWND                            m_hWnd;                 // +40048 the frame window
    MMRESULT                        m_uTimerID;             // +4004C
    ServerFramework::CMassiveMsg*   m_pMassive;             // +40050 being received
};

C_ASSERT(FIELD_OFFSET(CSMProcess, m_aHandler) == 0x4C);
C_ASSERT(FIELD_OFFSET(CSMProcess, m_hWnd) == 0x40048);
C_ASSERT(FIELD_OFFSET(CSMProcess, m_pMassive) == 0x40050);
C_ASSERT(sizeof(CSMProcess) == 0x40054);
