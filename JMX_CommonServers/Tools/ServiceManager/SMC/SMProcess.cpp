#include "SMProcess.h"

#include <string>

#include "BSLib/thread/Task.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "BSNet/QueMT.h"
#include "BSNet/Session.h"
#include "Common/Framework/MassiveMsg.h"
#include "Tools/ServiceManager/Framework/SMCSetting.h"
#include "Tools/ServiceManager/Framework/SMLog.h"
#include "ServerArchitecture.h"
#include "SMNet.h"

using ServerFramework::CMassiveMsg;

extern sSMCSetting g_SMCSetting;

// 0x495308 (base: CServiceObject)
BS_IMPLEMENT_DYNCREATE(CSMProcess, &CServiceObject::classCServiceObject)

CSMProcess::CSMProcess()
{
}

CSMProcess::~CSMProcess()
{
}

// 0x423550
BOOL CSMProcess::Initialize(void* pOwner, void* pParam)
{
    m_pOwner = pOwner;
    m_pParam = pParam;
    m_hWnd = (HWND)pParam;
    for (int i = 0; i < 0xFFFF; ++i)
        m_aHandler[i] = &CSMProcess::OnUnhandledMsg;
    m_uTimerID = 0;
    m_pMassive = NULL;
    RegisterHandler(SESSION_EVENT_CONNECTED, &CSMProcess::OnSessionConnected);
    RegisterHandler(SESSION_EVENT_CLOSED, &CSMProcess::OnSessionClosed);
    RegisterHandler(SESSION_EVENT_HANDSHAKED, &CSMProcess::OnSessionHandshaked);
    RegisterHandler(0x2001, &CSMProcess::OnMsg_2001);
    RegisterHandler(0x2007, &CSMProcess::OnTimer);
    RegisterHandler(0x600D, &CSMProcess::OnMsg_600D);
    RegisterHandler(0xB001, &CSMProcess::OnMsg_B001);
    RegisterHandler(0xB002, &CSMProcess::OnMsg_B002);
    RegisterHandler(0xB203, &CSMProcess::OnMsg_B203);
    return TRUE;
}

// 0x4235F0
DWORD CSMProcess::Run(volatile LONG* pbStop, INT_PTR)
{
    while (!*pbStop)
    {
        CTask* pTask = (CTask*)m_pOwner;
        CMsg* pMsg = NULL;
        if (!pTask->m_pQueue->Pop(&pMsg, INFINITE, FALSE))
            break;
        if (!pMsg)
            continue;
        PFN_SM_MSG_HANDLER pfnHandler = m_aHandler[pMsg->GetOpcode()];
        (this->*pfnHandler)(pMsg, NULL);
        if (pfnHandler != &CSMProcess::OnUnhandledMsg)
            g_pBSNet->ReleaseMsg(pMsg);
    }
    return 0;
}

// 0x423670
int CSMProcess::SignalStop()
{
    timeKillEvent(m_uTimerID);
    return 1;
}

// 0x4236C0
BOOL CSMProcess::PostToWindow(UINT uMsg, WPARAM wParam)
{
    return PostMessageA(m_hWnd, uMsg, wParam, 0);
}

// fptc (0x423510)
void CALLBACK CSMProcess::OnTimerEvent(UINT, UINT, DWORD_PTR dwUser, DWORD_PTR, DWORD_PTR)
{
    CMsg* pMsg = g_pSMNet->AllocMsg(0x2007);
    CTask* pTask = (CTask*)dwUser;
    if (!pTask->m_pQueue->Push(pMsg))
        g_pSMNet->ReleaseMsg(pMsg);
}

// 0x423690
void CSMProcess::OnUnhandledMsg(CMsg* pMsg, CMassiveMsg* pMassive)
{
    if (pMsg)
        PostMessageA(m_hWnd, WM_SM_DISPATCH, 0, (LPARAM)pMsg);
    else
        PostMessageA(m_hWnd, WM_SM_DISPATCH, 1, (LPARAM)pMassive);
}

// 0x4236E0
void CSMProcess::OnSessionConnected(CMsg* pMsg, CMassiveMsg*)
{
    DWORD dwSessionID;
    DWORD dwRole;
    *pMsg >> dwSessionID;
    *pMsg >> dwRole;
}

// 0x4238A0
void CSMProcess::OnSessionClosed(CMsg* pMsg, CMassiveMsg*)
{
    DWORD dwSessionID;
    DWORD dwReason;
    *pMsg >> dwSessionID;
    *pMsg >> dwReason;
    PostToWindow(WM_SM_DISCONNECTED, 0);
    SMLog(SM_LOG_FATAL, "connection closed");
    g_pSMNet->SetConnected(0);
}

// 0x423770
void CSMProcess::OnSessionHandshaked(CMsg* pMsg, CMassiveMsg*)
{
    DWORD dwSessionID;
    DWORD dwParam;
    *pMsg >> dwSessionID;
    *pMsg >> dwParam;
    CMsg* pIdentity = g_pBSNet->AllocMsg(FALSE);
    pIdentity->SetOpcode(0x2001);
    BYTE byZero = 0;
    *pIdentity << "ServiceManager";
    pIdentity->WriteBytes(&byZero, 1);
    g_pBSNet->SendMsg(dwSessionID, pIdentity);
    g_pBSNet->ReleaseMsg(pIdentity);
    m_uTimerID = timeSetEvent(SMC_TIMER_PERIOD, 1000, OnTimerEvent, (DWORD_PTR)GetOwner(),
                              TIME_PERIODIC);
}

// 0x423960
void CSMProcess::OnMsg_2001(CMsg* pMsg, CMassiveMsg*)
{
    std::string strModule;
    BYTE byParam;
    *pMsg >> strModule;
    *pMsg >> byParam;
    if (CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | SORT_STRINGSORT, strModule.c_str(),
                       lstrlenA(strModule.c_str()), "GlobalManager",
                       lstrlenA("GlobalManager")) != CSTR_EQUAL)
    {
        g_pBSNet->DisconnectSession(pMsg->m_dwSessionID, 1);
        PostToWindow(WM_SM_CONNECTED, 1);
        return;
    }
    PostToWindow(WM_SM_CONNECTED, 0);
    CMsg* pLogin = g_pBSNet->AllocMsg(FALSE);
    pLogin->SetOpcode(0x7001);
    DWORD dwVersion = SMC_PROTOCOL_VERSION;
    *pLogin << g_SMCSetting.szUserID;
    *pLogin << g_SMCSetting.szPasswordMD5;
    *pLogin << g_SMCSetting.szSSNumber2MD5;
    pLogin->WriteBytes(&dwVersion, 4);
    g_pBSNet->SendMsg(pMsg->m_dwSessionID, pLogin);
    g_pBSNet->ReleaseMsg(pLogin);
    g_pSMNet->SetConnected(1);
}

// 0x423B80
void CSMProcess::OnTimer(CMsg*, CMassiveMsg*)
{
    CMsg* pUserCount = g_pBSNet->AllocMsg(FALSE);
    pUserCount->SetOpcode(0x7204);
    g_pBSNet->SendMsg(g_pSMNet->GetSessionID(), pUserCount);
    g_pBSNet->ReleaseMsg(pUserCount);
    if (!g_pSMNet->IsConnected() || !g_pSMNet->GetSessionID())
        return;
    if (GetTickCount() - g_pSMNet->GetLastSendTick() < SMC_KEEPALIVE_INTERVAL)
        return;
    CMsg* pKeepAlive = g_pBSNet->AllocMsg(FALSE);
    pKeepAlive->SetOpcode(0x2002);
    g_pBSNet->SendMsg(g_pSMNet->GetSessionID(), pKeepAlive);
    g_pBSNet->ReleaseMsg(pKeepAlive);
    g_pSMNet->UpdateLastSendTick();
}

// 0x423DE0: {BYTE 1, WORD parts, WORD opcode} starts a massive message, {BYTE 0, data} is a
// part of it.
void CSMProcess::OnMsg_600D(CMsg* pMsg, CMassiveMsg*)
{
    BYTE bHeader;
    *pMsg >> bHeader;
    if (bHeader)
    {
        WORD wPartCount;
        WORD wOpcode;
        *pMsg >> wPartCount;
        *pMsg >> wOpcode;
        // A massive message still incomplete is freed (the binary drops it).
        if (m_pMassive)
            m_pMassive->Free();
        m_pMassive = CMassiveMsg::Alloc(ServerFramework::MASSIVE_MODE_READ);
        m_pMassive->SetRecvHeader(wOpcode, wPartCount);
        return;
    }
    // A part without a header is ignored (the binary reads the NULL massive message).
    if (!m_pMassive || !m_pMassive->AddRecvPart(pMsg))
        return;
    m_pMassive->m_dw36 = pMsg->m_dwSessionID;
    PFN_SM_MSG_HANDLER pfnHandler = m_aHandler[m_pMassive->m_wOpcode];
    (this->*pfnHandler)(NULL, m_pMassive);
    if (pfnHandler != &CSMProcess::OnUnhandledMsg && m_pMassive->m_wOpcode == 0xB203)
        m_pMassive->Free();
    m_pMassive = NULL;
}

// 0x423C80: {BYTE 2, BYTE error} or {BYTE 1, BYTE security group, BYTE division, security
// data}.
void CSMProcess::OnMsg_B001(CMsg*, CMassiveMsg* pMassive)
{
    BYTE byResult;
    pMassive->Read(&byResult, 1);
    if (byResult == 2)
    {
        BYTE byError;
        pMassive->Read(&byError, 1);
        switch ((char)byError)
        {
        case 1:
            MessageBoxA(NULL, "cannot connect to division manager (wrong version)",
                        "fatal error", MB_ICONHAND);
            break;
        case 2:
            MessageBoxA(NULL, "cannot connect to division manager (invalid user info)",
                        "fatal error", MB_ICONHAND);
            break;
        case 3:
            MessageBoxA(NULL, "connot connect to division manager (server internal error)",
                        "fatal error", MB_ICONHAND);
            break;
        case 4:
            MessageBoxA(NULL, "connot connect to division manager (access denied)",
                        "fatal error", MB_ICONHAND);
            break;
        }
        PostMessageA(m_hWnd, WM_CLOSE, 0, 0);
        return;
    }
    BYTE byDivisionID;
    pMassive->Read(&g_SMCSetting.bySecurityGroup, 1);
    pMassive->Read(&byDivisionID, 1);
    g_ServerArchitecture.ReadSecurityData(pMassive);
    g_ServerArchitecture.SetCurrentDivision(byDivisionID);
    CMsg* pRequest = g_pBSNet->AllocMsg(FALSE);
    pRequest->SetOpcode(0x7002);
    g_pBSNet->SendMsg(pMassive->m_dw36, pRequest);
    g_pBSNet->ReleaseMsg(pRequest);
    g_SMCSetting.bLoggedIn = 1;
    pMassive->Free();
}

// 0x423DA0
void CSMProcess::OnMsg_B002(CMsg*, CMassiveMsg* pMassive)
{
    if (!g_ServerArchitecture.Build(pMassive))
        SMLog(SM_LOG_FATAL, "cannot build server architecture info");
    SMLog(SM_LOG_NOTIFY, "server manager login completed");
    pMassive->Free();
}

// The failure form of 0xB203 for the frame window: 0xB203 {2, body, opcode}.
static CMsg* NewRelayFailedMsg(WORD wBodyID, WORD wOpcode)
{
    SMLog(SM_LOG_FATAL, "shard startup server msg failed : server_id[%d] msg_id[0x%X]", wBodyID,
          wOpcode);
    CMsg* pFailed = g_pBSNet->AllocMsg(FALSE);
    pFailed->SetOpcode(0xB203);
    BYTE byResult = 2;
    pFailed->WriteBytes(&byResult, 1);
    pFailed->WriteBytes(&wBodyID, 2);
    pFailed->WriteBytes(&wOpcode, 2);
    return pFailed;
}

// 0x423EE0
void CSMProcess::OnMsg_B203(CMsg* pMsg, CMassiveMsg* pMassive)
{
    if (pMsg)
    {
        BYTE byResult;
        *pMsg >> byResult;
        if (byResult == 2)
        {
            WORD wBodyID;
            WORD wOpcode;
            *pMsg >> wBodyID;
            *pMsg >> wOpcode;
            PostMessageA(m_hWnd, WM_SM_DISPATCH, 0, (LPARAM)NewRelayFailedMsg(wBodyID, wOpcode));
            return;
        }
        WORD wOpcode;
        *pMsg >> wOpcode;
        pMsg->SetOpcode(wOpcode);
        // Run releases the message after this handler; the frame window releases it again.
        InterlockedIncrement(&pMsg->m_lRefCount);
        PostMessageA(m_hWnd, WM_SM_DISPATCH, 0, (LPARAM)pMsg);
        return;
    }
    if (!pMassive)
        return;
    BYTE byResult;
    pMassive->Read(&byResult, 1);
    if (byResult == 2)
    {
        WORD wBodyID;
        WORD wOpcode;
        pMassive->Read(&wBodyID, 2);
        pMassive->Read(&wOpcode, 2);
        PostMessageA(m_hWnd, WM_SM_DISPATCH, 0, (LPARAM)NewRelayFailedMsg(wBodyID, wOpcode));
        return;
    }
    WORD wOpcode;
    pMassive->Read(&wOpcode, 2);
    pMassive->SetOpcode(wOpcode);
    PostMessageA(m_hWnd, WM_SM_DISPATCH, 1, (LPARAM)pMassive);
}
