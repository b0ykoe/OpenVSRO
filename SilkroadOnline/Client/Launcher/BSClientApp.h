#pragma once

#include "Launcher/Agreement.h"
#include "Common/Framework/FileTransMgrFM.h"

class IFileManager;

// Worker that takes the module snapshots of other processes for CBSClientApp::FindModule
// (Toolhelp snapshots of another process are taken on their own thread, so a hanging one can be
// given up after 5 seconds).
struct SNAPSHOT_THREAD
{
    SNAPSHOT_THREAD()
    {
        hThread = NULL;
        bStop = 0;
        hRequest = INVALID_HANDLE_VALUE;
        hAck = INVALID_HANDLE_VALUE;
        hSnapshot = INVALID_HANDLE_VALUE;
        dwProcessID = 0;
    }

    HANDLE  hThread;        // +0   _beginthread result
    BYTE    bStop;          // +4   1 ends the worker at its next request
    HANDLE  hRequest;       // +8   "SnapShot_Req" (auto reset)
    HANDLE  hAck;           // +C   "SnapShot_Ack" (auto reset)
    HANDLE  hSnapshot;      // +10  module snapshot of dwProcessID (worker -> FindModule)
    DWORD   dwProcessID;    // +14
};

C_ASSERT(sizeof(SNAPSHOT_THREAD) == 0x18);

// The launcher's application object (theApp 0x4b8cc0, vftable 0x492b5c, message map
// 0x492b08). Loads GFXFileManager.dll and Media.pk2 only while it reads its configuration (and
// the agreement text), then runs CBSClientDlg as a modeless main window.
class CBSClientApp : public CWinApp
{
public:
    // 0x430d90. The destructor (0x430cf0, deleting 0x430e40) is the generated one; m_FileManager's
    // destructor unloads the DLL ("Ref != 0" box while Media.pk2 is still open).
    CBSClientApp();

    // 0x431060: Winsock 2.2, the snapshot events, Media.pk2 and the configuration (Taiwan:
    // agreement first), then creates and shows the main dialog. FALSE ends the launcher.
    virtual BOOL InitInstance();                                            // 20
    // 0x430cb0: shuts the network down, deletes the main window, releases Media.pk2 and
    // Winsock. CBSClientDlg also calls it directly.
    virtual int ExitInstance();                                             // 26

    // 0x430e60: loads <exe dir>\GFXFileManager.dll and opens <exe dir>\Media.pk2 as
    // m_pMediaPk2. FALSE (after a message box, except for an empty directory) on failure.
    BOOL LoadMediaPk2();
    // 0x430ad0: releases m_pMediaPk2 and unloads the DLL.
    void ReleaseMediaPk2();

    // 0x430b20: terminates every other process that has a module named Silkroad.exe (other
    // launchers), then ends the snapshot worker and closes its events. False when a module
    // query timed out (the worker is then terminated) or the last termination failed.
    bool KillOtherLaunchers();

protected:
    // 0x430920: 1 when process dwProcessID has a module with the file name pszModule (case
    // insensitive), 0 when not or when its modules cannot be listed, -1 when the worker gave
    // no snapshot within 5 seconds.
    char FindModule(DWORD dwProcessID, const char* pszModule);
    // 0x430a70: body of the snapshot worker (pArg is m_Snapshot).
    static void __cdecl SnapshotThreadProc(void* pArg);

    // GetMessageMap 0x430ac0, GetThisMessageMap 0x430910
    DECLARE_MESSAGE_MAP()

public:
    IFileManager*    m_pMediaPk2;        // +A4  0x4b8d64
    CAutoFileManager    m_FileManager;      // +A8
    SNAPSHOT_THREAD     m_Snapshot;         // +B4
    CAgreement          m_dlgAgreement;     // +CC
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientApp, m_pMediaPk2) == 0xA4);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientApp, m_Snapshot) == 0xB4);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientApp, m_dlgAgreement) == 0xCC);
// VC++ 2005 layout: C_ASSERT(sizeof(CBSClientApp) == 0x1A0);

// 0x4b8cc0
extern CBSClientApp theApp;

// 0x4b8e60: directory of the launcher exe without the trailing backslash.
extern char g_szLauncherDir[MAX_PATH];
// 0x4315c0: fills g_szLauncherDir (called by CBSClientDlg::OnInitDialog).
void InitLauncherDir();
