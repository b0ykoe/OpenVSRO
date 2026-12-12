#include "CD3DApplication.h"
#include "CD3DSettingsDialog.h"
#include "CMsgHandler.h"
#include "DXUtil.h"                 // DXUtil_Timer, D3DUtil_SetDeviceCursor, D3DUtil_D3DFormatToString
#include "gfx/gfxmainframe/ArrayList.h"
#include <stdio.h>                  // _snprintf_s
#include <string.h>                 // strcpy_s, strcat_s, strncat_s

// The application object (the framework's g_pD3DApp; the window procedure and the device-confirm
// callback reach it through here).
static CD3DApplication* g_pD3DApp = NULL;   // 0x01111478

int   g_nBackBufferWidth   = 0;             // 0x00ED7CB8
int   g_nBackBufferHeight  = 0;             // 0x00ED7CBC
float g_fBackBufferWidth   = 0.0f;          // 0x00ED7CC0
float g_fBackBufferHeight  = 0.0f;          // 0x00ED7CC4
float g_fReferenceWidth    = 1600.0f;       // 0x00ED7CC8 the interface layout resolution
float g_fReferenceHeight   = 1200.0f;       // 0x00ED7CCC
float g_fScreenScaleX      = 1.0f;          // 0x00ED7CD0 back buffer / reference (CGame, device reset)
float g_fScreenScaleY      = 1.0f;          // 0x00ED7CD4


namespace
{
    const char kWindowClassName[] = "D3D Window";

    // Resource ids of the framework (resource.h of the SDK samples).
    const WORD IDI_MAIN_ICON       = 0x65;
    const WORD IDR_MAIN_ACCEL      = 0x71;
    const WORD IDR_MENU            = 0x8D;
    // WM_COMMAND ids of the framework menu.
    const WORD IDM_CHANGEDEVICE    = 40002;   // 0x9C42
    const WORD IDM_TOGGLEFULLSCREEN = 40003;  // 0x9C43
    const WORD IDM_TOGGLESTART     = 40004;   // 0x9C44
    const WORD IDM_SINGLESTEP      = 40005;   // 0x9C45
    const WORD IDM_EXIT            = 40006;   // 0x9C46

    // The fullscreen window style of AdjustWindowForChange.
    const DWORD kFullscreenStyle   = WS_POPUP | WS_CLIPCHILDREN | WS_VISIBLE;   // 0x92000000

    // The publication of the back-buffer size and the restore message, shared by
    // Initialize3DEnvironment and Reset3DEnvironment.
    void PublishBackBuffer(CD3DApplication* pApp)
    {
        IDirect3DSurface9* pBackBuffer = NULL;
        pApp->m_pd3dDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
        pBackBuffer->GetDesc(&pApp->m_d3dsdBackBuffer);
        pBackBuffer->Release();
    }

    // The device cursor and the fullscreen cursor clipping (Initialize3DEnvironment /
    // Reset3DEnvironment).
    void SetupCursor(CD3DApplication* pApp)
    {
        if (pApp->m_bShowCursorWhenFullscreen && !pApp->m_bWindowed)
        {
            HCURSOR hCursor = (HCURSOR)GetClassLongPtrA(pApp->m_hWnd, GCLP_HCURSOR);
            D3DUtil_SetDeviceCursor(pApp->m_pd3dDevice, hCursor, TRUE);
            pApp->m_pd3dDevice->ShowCursor(TRUE);
        }
        if (pApp->m_bClipCursorWhenFullscreen)
        {
            if (!pApp->m_bWindowed)
            {
                RECT rcWindow;
                GetWindowRect(pApp->m_hWnd, &rcWindow);
                ClipCursor(&rcWindow);
            }
            else
            {
                ClipCursor(NULL);
            }
        }
    }
}

// 0xBB0910
CD3DApplication::CD3DApplication()
{
    // m_d3dEnumeration: CD3DEnumeration ctor 0xBB2710.
    m_fTime = 0.0f;
    m_fElapsedTime = 0.0f;
    m_fFPS = 0.0f;
    g_pD3DApp = this;

    m_pD3D = NULL;
    m_pd3dDevice = NULL;
    m_hWnd = NULL;
    m_hWndFocus = NULL;
    m_hMenu = NULL;
    m_bWindowed = true;
    m_bActive = false;
    m_bDeviceLost = false;
    m_bMinimized = false;
    m_bMaximized = false;
    m_bIgnoreSizeChange = false;
    m_bDeviceObjectsInited = false;
    m_bDeviceObjectsRestored = false;
    m_dwCreateFlags = 0;

    m_bFrameMoving = true;
    m_bSingleStep = false;
    m_strDeviceStats[0] = '\0';
    m_strFrameStats[0] = '\0';

    m_strWindowTitle = "D3D9 Application";
    m_dwCreationWidth = 400;
    m_dwCreationHeight = 300;
    m_bShowCursorWhenFullscreen = false;
    m_bStartFullscreen = false;
    m_dwReserved348 = 0;

    Pause(true);   // pause until we're ready to render

    // When m_bClipCursorWhenFullscreen is true, the cursor is limited to the device window when the
    // app goes fullscreen (multimon: no mouse clicks on another monitor that would minimize it).
    m_bClipCursorWhenFullscreen = true;
    m_bManageDisplayMode = 0;
    // m_pSink is not written here (CGFXVideo3d's constructor clears it, InitializeDisplay sets it).
}

// 0xBADFD0 (scalar deleting 0xBAE070)
CD3DApplication::~CD3DApplication()
{
    // m_d3dEnumeration: CD3DEnumeration dtor 0xBB2C40.
}

// 0xBADFE0
HRESULT CD3DApplication::ConfirmDevice(D3DCAPS9*, DWORD, D3DFORMAT, D3DFORMAT)
{
    return S_OK;
}

// 0xBADFF0 .. 0xBAE060: the scene hooks (each `xor eax, eax / retn`).
HRESULT CD3DApplication::OneTimeSceneInit()         { return S_OK; }   // 0xBADFF0
HRESULT CD3DApplication::InitDeviceObjects()        { return S_OK; }   // 0xBAE000
HRESULT CD3DApplication::RestoreDeviceObjects()     { return S_OK; }   // 0xBAE010
HRESULT CD3DApplication::FrameMove()                { return S_OK; }   // 0xBAE020
HRESULT CD3DApplication::Render()                   { return S_OK; }   // 0xBAE030
HRESULT CD3DApplication::InvalidateDeviceObjects()  { return S_OK; }   // 0xBAE040
HRESULT CD3DApplication::DeleteDeviceObjects()      { return S_OK; }   // 0xBAE050
HRESULT CD3DApplication::FinalCleanup()             { return S_OK; }   // 0xBAE060

// 0xBB0090: static msg handler which passes messages to the application class.
LRESULT CALLBACK CD3DApplication::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return g_pD3DApp->MsgProc(hWnd, uMsg, wParam, lParam);
}

// 0xBB00A0: the enumeration's confirm callback (behaviour flags for the vertex-processing type).
BOOL CD3DApplication::ConfirmDeviceHelper(D3DCAPS9* pCaps, UINT dwVertexProcessingType,
                                          D3DFORMAT adapterFormat, D3DFORMAT backBufferFormat)
{
    DWORD dwBehavior;
    if (dwVertexProcessingType == SOFTWARE_VP)
        dwBehavior = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    else if (dwVertexProcessingType == MIXED_VP)
        dwBehavior = D3DCREATE_MIXED_VERTEXPROCESSING;
    else if (dwVertexProcessingType == HARDWARE_VP)
        dwBehavior = D3DCREATE_HARDWARE_VERTEXPROCESSING;
    else if (dwVertexProcessingType == PURE_HARDWARE_VP)
        dwBehavior = D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_PUREDEVICE;
    else
        dwBehavior = 0;   // TODO: throw exception (SDK comment)

    return SUCCEEDED(g_pD3DApp->ConfirmDevice(pCaps, dwBehavior, adapterFormat, backBufferFormat));
}

// 0xBB0110
HRESULT CD3DApplication::NotifyBackBufferResize(CMsgHandler* pSink, int nWidth, int nHeight)
{
    g_fBackBufferWidth = (float)nWidth;
    g_nBackBufferHeight = nHeight;
    g_nBackBufferWidth = nWidth;
    g_fBackBufferHeight = (float)nHeight;
    return (BYTE)pSink->HandleMessage(D3DAPPMSG_RESTORE_DEVICE_OBJECTS, nWidth, nHeight);
}

// 0xBB0150
HRESULT CD3DApplication::Reset3DEnvironment()
{
    // Unbind the textures (the original repeats SetTexture on stage 0 six times; the loop index is
    // not used).
    for (int i = 0; i < 6; ++i)
        m_pd3dDevice->SetTexture(0, NULL);

    // Release all vidmem objects
    if (m_bDeviceObjectsRestored)
    {
        m_bDeviceObjectsRestored = false;
        m_pSink->HandleMessage(D3DAPPMSG_INVALIDATE_DEVICE_OBJECTS, 0, 0);
    }

    // Reset the device
    HRESULT hr = m_pd3dDevice->Reset(&m_d3dpp);
    if (FAILED(hr))
    {
        switch (hr)
        {
        case D3DERR_DRIVERINTERNALERROR:
            MessageBoxA(NULL, "Reset Error D3DERR_DRIVERINTERNALERROR", "Error(Reset)", MB_OK);
            break;
        case E_OUTOFMEMORY:
            MessageBoxA(NULL, "Reset Error E_OUTOFMEMORY", "Error(Reset)", MB_OK);
            break;
        case D3DERR_OUTOFVIDEOMEMORY:
            MessageBoxA(NULL, "Reset Error D3DERR_OUTOFVIDEOMEMORY", "Error(Reset)", MB_OK);
            break;
        case D3DERR_DEVICELOST:
            MessageBoxA(NULL, "Reset Error D3DERR_DEVICELOST", "Error(Reset)", MB_OK);
            break;
        case D3DERR_INVALIDCALL:
            MessageBoxA(NULL, "Reset Error D3DERR_INVALIDCALL", "Error(Reset)", MB_OK);
            break;
        default:
            MessageBoxA(NULL, "Reset Error Default", "Error(Reset)", MB_OK);
            break;
        }
        return hr;
    }

    // Store render target surface desc
    PublishBackBuffer(this);

    // Set up the fullscreen cursor
    SetupCursor(this);

    // Initialize the app's device-dependent objects
    hr = NotifyBackBufferResize(m_pSink, m_d3dpp.BackBufferWidth, m_d3dpp.BackBufferHeight);
    if (FAILED(hr))
    {
        m_pSink->HandleMessage(D3DAPPMSG_INVALIDATE_DEVICE_OBJECTS, 0, 0);
        return hr;
    }
    m_bDeviceObjectsRestored = true;

    // If the app is paused, trigger the rendering of the current frame even though the app is paused.
    if (!m_bFrameMoving)
    {
        m_bSingleStep = true;
        DXUtil_Timer(TIMER_START);
        DXUtil_Timer(TIMER_STOP);
    }
    return S_OK;
}

// 0xBB03C0: prepare the window for a possible change between windowed and fullscreen mode.
HRESULT CD3DApplication::AdjustWindowForChange()
{
    if (m_bWindowed)
    {
        // Set windowed-mode style
        SetWindowLongA(m_hWnd, GWL_STYLE, m_dwWindowStyle);
        if (m_hMenu != NULL)
        {
            SetMenu(m_hWnd, m_hMenu);
            m_hMenu = NULL;
        }
    }
    else
    {
        // Set fullscreen-mode style
        SetWindowLongA(m_hWnd, GWL_STYLE, kFullscreenStyle);
        if (m_hMenu == NULL)
        {
            m_hMenu = GetMenu(m_hWnd);
            SetMenu(m_hWnd, NULL);
        }
    }
    return S_OK;
}

// 0xBB0450
void CD3DApplication::Pause(bool bPause)
{
    static DWORD dwAppPausedCount = 0;   // 0x0111147C

    dwAppPausedCount += (bPause ? +1 : -1);
    m_bActive = (dwAppPausedCount ? false : true);

    // Handle the first pause request (of many, nestable pause requests)
    if (bPause && (1 == dwAppPausedCount))
    {
        // Stop the scene from animating
        if (m_bFrameMoving)
            DXUtil_Timer(TIMER_STOP);
    }

    if (0 == dwAppPausedCount)
    {
        // Restart the timers
        if (m_bFrameMoving)
            DXUtil_Timer(TIMER_START);
    }
}

// 0xBB04B0
void CD3DApplication::Cleanup3DEnvironment()
{
    if (m_pd3dDevice != NULL)
    {
        if (m_bDeviceObjectsRestored)
        {
            m_bDeviceObjectsRestored = false;
            m_pSink->HandleMessage(D3DAPPMSG_INVALIDATE_DEVICE_OBJECTS, 0, 0);
        }
        if (m_bDeviceObjectsInited)
        {
            m_bDeviceObjectsInited = false;
            m_pSink->HandleMessage(D3DAPPMSG_DELETE_DEVICE_OBJECTS, 0, 0);
        }

        // The remaining reference count went to a stubbed-out debug print
        // ("<<<<< A D3D object has a reference %d>>>>>").
        m_pd3dDevice->Release();
        m_pd3dDevice = NULL;
    }
}

// 0xBB0550: displays error messages in a message box.
HRESULT CD3DApplication::DisplayErrorMsg(HRESULT hr, DWORD dwType)
{
    static bool s_bFatalErrorReported = false;   // 0x01111480
    char strMsg[512];

    // If a fatal error message has already been reported, the app is already shutting down, so don't
    // show more error messages.
    if (s_bFatalErrorReported)
        return hr;

    switch (hr)
    {
    case D3DAPPERR_NODIRECT3D:
        strcpy_s(strMsg, sizeof(strMsg), "Could not initialize Direct3D. You may\nthe installed DirectX DLLs.");
        break;
    case D3DAPPERR_NOCOMPATIBLEDEVICES:
        strcpy_s(strMsg, sizeof(strMsg), "Could not find any compatible Direct3D");
        break;
    case D3DAPPERR_NOWINDOWABLEDEVICES:
        strcpy_s(strMsg, sizeof(strMsg),
                 "This program cannot run in a desktop\n"
                 "window with the current display settings.\n"
                 "Please change your desktop settings to a\n"
                 "16- or 32-bit display mode and re-run this");
        break;
    case D3DAPPERR_NOHARDWAREDEVICE:
        strcpy_s(strMsg, sizeof(strMsg), "No hardware-accelerated Direct3D devices\nwere found.");
        break;
    case D3DAPPERR_HALNOTCOMPATIBLE:
        strcpy_s(strMsg, sizeof(strMsg),
                 "This program requires functionality that is\nnot available on your Direct3D hardware\naccelerator.");
        break;
    case D3DAPPERR_NOWINDOWEDHAL:
        strcpy_s(strMsg, sizeof(strMsg), "Your Direct3D hardware accelerator cannot\nrender into a window.");
        break;
    case D3DAPPERR_NODESKTOPHAL:
        strcpy_s(strMsg, sizeof(strMsg),
                 "Your Direct3D hardware accelerator cannot\n"
                 "render into a window with the current\n"
                 "desktop display settings.\n"
                 "Press F2 while the app is running to see a\n"
                 "list of available devices and modes.");
        break;
    case D3DAPPERR_NOHALTHISMODE:
        strcpy_s(strMsg, sizeof(strMsg),
                 "This program requires functionality that is\n"
                 "not available on your Direct3D hardware\n"
                 "accelerator with the current desktop display\n"
                 "settings.\n"
                 "Press F2 while the app is running to see a\n"
                 "list of available devices and modes.");
        break;
    case D3DAPPERR_MEDIANOTFOUND:
    case (HRESULT)0x80070002L:   // HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)
        strcpy_s(strMsg, sizeof(strMsg), "Could not load required media.");
        break;
    case D3DAPPERR_RESETFAILED:
        strcpy_s(strMsg, sizeof(strMsg), "Could not reset the Direct3D device.");
        break;
    case D3DAPPERR_NONZEROREFCOUNT:
        strcpy_s(strMsg, sizeof(strMsg),
                 "A D3D object has a non-zero reference\ncount (meaning things were not properly\ncleaned up).");
        break;
    case D3DAPPERR_NULLREFDEVICE:
        strcpy_s(strMsg, sizeof(strMsg),
                 "Warning: Nothing will be rendered.\n"
                 "The reference rendering device was selected, but your\n"
                 "computer only has a reduced-functionality reference device\n"
                 "installed.  Install the DirectX SDK to get the full\n"
                 "reference device.\n");
        break;
    case E_OUTOFMEMORY:
        strcpy_s(strMsg, sizeof(strMsg), "Not enough memory.");
        break;
    case D3DERR_OUTOFVIDEOMEMORY:
        strcpy_s(strMsg, sizeof(strMsg), "Not enough video memory.");
        break;
    case D3DERR_DRIVERINTERNALERROR:
        strcpy_s(strMsg, sizeof(strMsg), "A serious problem occured inside the display driver.");
        dwType = MSGERR_APPMUSTEXIT;
        break;
    default:
        strcpy_s(strMsg, sizeof(strMsg),
                 "Generic application error. Enable\ndebug output for detailed information.");
        break;
    }

    if (MSGERR_APPMUSTEXIT == dwType)
    {
        s_bFatalErrorReported = true;
        strcat_s(strMsg, sizeof(strMsg), "\n\nThis program will now exit.");
        MessageBoxA(NULL, strMsg, m_strWindowTitle, MB_ICONERROR | MB_OK);

        // Close the window, which shuts down the app
        if (m_hWnd)
            SendMessageA(m_hWnd, WM_CLOSE, 0, 0);
    }
    else
    {
        if (MSGWARN_SWITCHEDTOREF == dwType)
            strcat_s(strMsg, sizeof(strMsg),
                     "\n\nSwitching to the reference rasterizer,\n"
                     "a software device that implements the entire\n"
                     "Direct3D feature set, but runs very slowly.");
        MessageBoxA(NULL, strMsg, m_strWindowTitle, MB_ICONWARNING | MB_OK);
    }
    return hr;
}

// 0xBB0A30: the best windowed-mode device combo on the primary adapter's desktop format.
bool CD3DApplication::FindBestWindowedMode(bool bRequireHAL, bool bRequireREF)
{
    // Get display mode of primary adapter (which is assumed to be where the window will appear)
    D3DDISPLAYMODE primaryDesktopDisplayMode;
    m_pD3D->GetAdapterDisplayMode(0, &primaryDesktopDisplayMode);

    D3DAdapterInfo* pBestAdapterInfo = NULL;
    D3DDeviceInfo*  pBestDeviceInfo = NULL;
    D3DDeviceCombo* pBestDeviceCombo = NULL;

    CArrayList* pAdapterInfoList = m_d3dEnumeration.m_pAdapterInfoList;
    for (UINT iai = 0; iai < pAdapterInfoList->Count(); iai++)
    {
        D3DAdapterInfo* pAdapterInfo = (D3DAdapterInfo*)pAdapterInfoList->GetPtr(iai);
        for (UINT idi = 0; idi < pAdapterInfo->pDeviceInfoList->Count(); idi++)
        {
            D3DDeviceInfo* pDeviceInfo = (D3DDeviceInfo*)pAdapterInfo->pDeviceInfoList->GetPtr(idi);
            if (bRequireHAL && pDeviceInfo->DeviceType != D3DDEVTYPE_HAL)
                continue;
            if (bRequireREF && pDeviceInfo->DeviceType != D3DDEVTYPE_REF)
                continue;
            for (UINT idc = 0; idc < pDeviceInfo->pDeviceComboList->Count(); idc++)
            {
                D3DDeviceCombo* pDeviceCombo = (D3DDeviceCombo*)pDeviceInfo->pDeviceComboList->GetPtr(idc);
                bool bAdapterMatchesBB = (pDeviceCombo->BackBufferFormat == pDeviceCombo->AdapterFormat);
                if (!(BYTE)pDeviceCombo->IsWindowed)   // only the low byte is written
                    continue;
                if (pDeviceCombo->AdapterFormat != primaryDesktopDisplayMode.Format)
                    continue;
                // If we haven't found a compatible DeviceCombo yet, or if this set is better (because
                // it's a HAL, and/or because formats match better), save it
                if (pBestDeviceCombo == NULL ||
                    (pBestDeviceCombo->DeviceType != D3DDEVTYPE_HAL && pDeviceCombo->DeviceType == D3DDEVTYPE_HAL) ||
                    (pDeviceCombo->DeviceType == D3DDEVTYPE_HAL && bAdapterMatchesBB))
                {
                    pBestAdapterInfo = pAdapterInfo;
                    pBestDeviceInfo = pDeviceInfo;
                    pBestDeviceCombo = pDeviceCombo;
                    if (pDeviceCombo->DeviceType == D3DDEVTYPE_HAL && bAdapterMatchesBB)
                    {
                        // This windowed device combo looks great -- take it
                        goto EndWindowedDeviceComboSearch;
                    }
                    // Otherwise keep looking for a better windowed device combo
                }
            }
        }
    }
EndWindowedDeviceComboSearch:
    if (pBestDeviceCombo == NULL)
        return false;

    m_d3dSettings.pWindowed_AdapterInfo = pBestAdapterInfo;
    m_d3dSettings.pWindowed_DeviceInfo = pBestDeviceInfo;
    m_d3dSettings.pWindowed_DeviceCombo = pBestDeviceCombo;
    m_d3dSettings.IsWindowed = true;
    m_d3dSettings.Windowed_DisplayMode = primaryDesktopDisplayMode;
    m_d3dSettings.Windowed_Width = m_rcWindowClient.right - m_rcWindowClient.left;
    m_d3dSettings.Windowed_Height = m_rcWindowClient.bottom - m_rcWindowClient.top;
    if (m_d3dEnumeration.m_bUsesDepthBuffer)
        m_d3dSettings.Windowed_DepthStencilBufferFormat = *(D3DFORMAT*)pBestDeviceCombo->pDepthStencilFormatList->GetPtr(0);
    m_d3dSettings.Windowed_MultisampleType = *(D3DMULTISAMPLE_TYPE*)pBestDeviceCombo->pMultiSampleTypeList->GetPtr(0);
    m_d3dSettings.Windowed_MultisampleQuality = 0;
    m_d3dSettings.Windowed_VertexProcessingType = *(VERTEXPROCESSING_TYPE*)pBestDeviceCombo->pVertexProcessingTypeList->GetPtr(0);
    m_d3dSettings.Windowed_PresentInterval = *(UINT*)pBestDeviceCombo->pPresentIntervalList->GetPtr(0);
    return true;
}

// 0xBB0C10: the best fullscreen device combo and a display mode close to the adapter's desktop mode.
bool CD3DApplication::FindBestFullscreenMode(bool bRequireHAL, bool bRequireREF)
{
    // For fullscreen, default to first HAL DeviceCombo that supports the current desktop display mode,
    // or any display mode if HAL is not compatible with the desktop mode, or non-HAL if no HAL is
    // available
    D3DDISPLAYMODE adapterDesktopDisplayMode;
    D3DDISPLAYMODE bestAdapterDesktopDisplayMode;
    D3DDISPLAYMODE bestDisplayMode;
    bestAdapterDesktopDisplayMode.Width = 0;
    bestAdapterDesktopDisplayMode.Height = 0;
    bestAdapterDesktopDisplayMode.Format = D3DFMT_UNKNOWN;
    bestAdapterDesktopDisplayMode.RefreshRate = 0;

    D3DAdapterInfo* pBestAdapterInfo = NULL;
    D3DDeviceInfo*  pBestDeviceInfo = NULL;
    D3DDeviceCombo* pBestDeviceCombo = NULL;

    CArrayList* pAdapterInfoList = m_d3dEnumeration.m_pAdapterInfoList;
    for (UINT iai = 0; iai < pAdapterInfoList->Count(); iai++)
    {
        D3DAdapterInfo* pAdapterInfo = (D3DAdapterInfo*)pAdapterInfoList->GetPtr(iai);
        m_pD3D->GetAdapterDisplayMode(pAdapterInfo->AdapterOrdinal, &adapterDesktopDisplayMode);
        for (UINT idi = 0; idi < pAdapterInfo->pDeviceInfoList->Count(); idi++)
        {
            D3DDeviceInfo* pDeviceInfo = (D3DDeviceInfo*)pAdapterInfo->pDeviceInfoList->GetPtr(idi);
            if (bRequireHAL && pDeviceInfo->DeviceType != D3DDEVTYPE_HAL)
                continue;
            if (bRequireREF && pDeviceInfo->DeviceType != D3DDEVTYPE_REF)
                continue;
            for (UINT idc = 0; idc < pDeviceInfo->pDeviceComboList->Count(); idc++)
            {
                D3DDeviceCombo* pDeviceCombo = (D3DDeviceCombo*)pDeviceInfo->pDeviceComboList->GetPtr(idc);
                bool bAdapterMatchesBB = (pDeviceCombo->BackBufferFormat == pDeviceCombo->AdapterFormat);
                bool bAdapterMatchesDesktop = (pDeviceCombo->AdapterFormat == adapterDesktopDisplayMode.Format);
                if ((BYTE)pDeviceCombo->IsWindowed)   // only the low byte is written
                    continue;
                // If we haven't found a compatible set yet, or if this set is better (because it's a
                // HAL, and/or because formats match better), save it
                if (pBestDeviceCombo == NULL ||
                    (pBestDeviceCombo->DeviceType != D3DDEVTYPE_HAL && pDeviceInfo->DeviceType == D3DDEVTYPE_HAL) ||
                    (pDeviceCombo->DeviceType == D3DDEVTYPE_HAL &&
                     pBestDeviceCombo->AdapterFormat != adapterDesktopDisplayMode.Format && bAdapterMatchesDesktop) ||
                    (pDeviceCombo->DeviceType == D3DDEVTYPE_HAL && bAdapterMatchesDesktop && bAdapterMatchesBB))
                {
                    bestAdapterDesktopDisplayMode = adapterDesktopDisplayMode;
                    pBestAdapterInfo = pAdapterInfo;
                    pBestDeviceInfo = pDeviceInfo;
                    pBestDeviceCombo = pDeviceCombo;
                    if (pDeviceInfo->DeviceType == D3DDEVTYPE_HAL && bAdapterMatchesDesktop && bAdapterMatchesBB)
                    {
                        // This fullscreen device combo looks great -- take it
                        goto EndFullscreenDeviceComboSearch;
                    }
                    // Otherwise keep looking for a better fullscreen device combo
                }
            }
        }
    }
EndFullscreenDeviceComboSearch:
    if (pBestDeviceCombo == NULL)
        return false;

    // Need to find a display mode on the best adapter that uses pBestDeviceCombo->AdapterFormat and is
    // as close to bestAdapterDesktopDisplayMode's res as possible. The client's rule: the first mode
    // with the desktop width wins unless a later one also matches height and refresh rate exactly.
    bestDisplayMode.Width = 0;
    bestDisplayMode.Height = 0;
    bestDisplayMode.Format = D3DFMT_UNKNOWN;
    bestDisplayMode.RefreshRate = 0;
    for (UINT idm = 0; idm < pBestAdapterInfo->pDisplayModeList->Count(); idm++)
    {
        D3DDISPLAYMODE* pdm = (D3DDISPLAYMODE*)pBestAdapterInfo->pDisplayModeList->GetPtr(idm);
        if (pdm->Format != pBestDeviceCombo->AdapterFormat)
            continue;
        if (pdm->Width == bestAdapterDesktopDisplayMode.Width)
        {
            bestDisplayMode = *pdm;
            if (pdm->Height == bestAdapterDesktopDisplayMode.Height &&
                pdm->RefreshRate == bestAdapterDesktopDisplayMode.RefreshRate)
            {
                // Found a perfect match, so stop
                break;
            }
        }
        else if (bestDisplayMode.Width == 0)
        {
            // The best match so far
            bestDisplayMode = *pdm;
        }
    }

    m_d3dSettings.pFullscreen_AdapterInfo = pBestAdapterInfo;
    m_d3dSettings.pFullscreen_DeviceInfo = pBestDeviceInfo;
    m_d3dSettings.pFullscreen_DeviceCombo = pBestDeviceCombo;
    m_d3dSettings.IsWindowed = false;
    m_d3dSettings.Fullscreen_DisplayMode = bestDisplayMode;
    if (m_d3dEnumeration.m_bUsesDepthBuffer)
        m_d3dSettings.Fullscreen_DepthStencilBufferFormat = *(D3DFORMAT*)pBestDeviceCombo->pDepthStencilFormatList->GetPtr(0);
    m_d3dSettings.Fullscreen_MultisampleType = *(D3DMULTISAMPLE_TYPE*)pBestDeviceCombo->pMultiSampleTypeList->GetPtr(0);
    m_d3dSettings.Fullscreen_MultisampleQuality = 0;
    m_d3dSettings.Fullscreen_VertexProcessingType = *(VERTEXPROCESSING_TYPE*)pBestDeviceCombo->pVertexProcessingTypeList->GetPtr(0);
    m_d3dSettings.Fullscreen_PresentInterval = D3DPRESENT_INTERVAL_DEFAULT;
    return true;
}

// 0xBB0EF0
HRESULT CD3DApplication::ChooseInitialD3DSettings()
{
    bool bFoundFullscreen = FindBestFullscreenMode(false, false);
    bool bFoundWindowed = FindBestWindowedMode(false, false);

    if (m_bStartFullscreen && bFoundFullscreen)
        m_d3dSettings.IsWindowed = false;
    if (!bFoundWindowed && bFoundFullscreen)
        m_d3dSettings.IsWindowed = false;

    if (!bFoundFullscreen && !bFoundWindowed)
        return D3DAPPERR_NOCOMPATIBLEDEVICES;
    return S_OK;
}

// 0xBB0F40: reset the device if the client area size has changed.
HRESULT CD3DApplication::HandlePossibleSizeChange()
{
    HRESULT hr = S_OK;
    RECT rcClientOld = m_rcWindowClient;

    if (m_bIgnoreSizeChange)
        return S_OK;

    // Update window properties
    GetWindowRect(m_hWnd, &m_rcWindowBounds);
    GetClientRect(m_hWnd, &m_rcWindowClient);

    if (rcClientOld.right - rcClientOld.left != m_rcWindowClient.right - m_rcWindowClient.left ||
        rcClientOld.bottom - rcClientOld.top != m_rcWindowClient.bottom - m_rcWindowClient.top)
    {
        // A new window size will require a new backbuffer size, so the 3D structures must be changed
        // accordingly.
        Pause(true);

        m_d3dpp.BackBufferWidth = m_rcWindowClient.right - m_rcWindowClient.left;
        m_d3dpp.BackBufferHeight = m_rcWindowClient.bottom - m_rcWindowClient.top;

        if (m_pd3dDevice != NULL)
        {
            // Reset the 3D environment
            if (FAILED(hr = Reset3DEnvironment()))
            {
                if (hr != D3DERR_OUTOFVIDEOMEMORY)
                    hr = D3DAPPERR_RESETFAILED;
                DisplayErrorMsg(hr, MSGERR_APPMUSTEXIT);
            }
        }
        Pause(false);
    }
    return hr;
}

// 0xBB1070
void CD3DApplication::BuildPresentParamsFromSettings()
{
    m_d3dpp.Windowed = m_d3dSettings.IsWindowed;
    m_d3dpp.BackBufferCount = 1;
    m_d3dpp.MultiSampleType = m_d3dSettings.MultisampleType();
    m_d3dpp.MultiSampleQuality = m_d3dSettings.MultisampleQuality();
    m_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    m_d3dpp.EnableAutoDepthStencil = m_d3dEnumeration.m_bUsesDepthBuffer;
    m_d3dpp.hDeviceWindow = m_hWnd;
    m_d3dpp.Flags = 0;   // the SDK's D3DPRESENTFLAG_DISCARD_DEPTHSTENCIL is not set by the client
    if (m_d3dEnumeration.m_bUsesDepthBuffer)
        m_d3dpp.AutoDepthStencilFormat = m_d3dSettings.DepthStencilBufferFormat();

    if (m_bWindowed)
    {
        m_d3dpp.BackBufferWidth = m_rcWindowClient.right - m_rcWindowClient.left;
        m_d3dpp.BackBufferHeight = m_rcWindowClient.bottom - m_rcWindowClient.top;
        m_d3dpp.BackBufferFormat = m_d3dSettings.PDeviceCombo()->BackBufferFormat;
        m_d3dpp.FullScreen_RefreshRateInHz = 0;
    }
    else
    {
        m_d3dpp.BackBufferWidth = m_d3dSettings.DisplayMode().Width;
        m_d3dpp.BackBufferHeight = m_d3dSettings.DisplayMode().Height;
        m_d3dpp.BackBufferFormat = m_d3dSettings.PDeviceCombo()->BackBufferFormat;
        m_d3dpp.FullScreen_RefreshRateInHz = m_d3dSettings.Fullscreen_DisplayMode.RefreshRate;
    }
    m_d3dpp.PresentationInterval = m_d3dSettings.PresentInterval();
}

// 0xBB1200: draws the scene.
HRESULT CD3DApplication::Render3DEnvironment()
{
    HRESULT hr;

    if (m_bDeviceLost)
    {
        // Test the cooperative level to see if it's okay to render
        if (FAILED(hr = m_pd3dDevice->TestCooperativeLevel()))
        {
            // If the device was lost, do not render until we get it back
            if (D3DERR_DEVICELOST == hr)
                return S_OK;

            // Check if the device needs to be reset.
            if (D3DERR_DEVICENOTRESET == hr)
            {
                // If we are windowed, read the desktop mode and use the same format for the back
                // buffer
                if (m_bWindowed)
                {
                    D3DAdapterInfo* pAdapterInfo = m_d3dSettings.PAdapterInfo();
                    m_pD3D->GetAdapterDisplayMode(pAdapterInfo->AdapterOrdinal, &m_d3dSettings.Windowed_DisplayMode);
                    m_d3dpp.BackBufferFormat = m_d3dSettings.Windowed_DisplayMode.Format;
                }
                return Reset3DEnvironment();
            }
            return hr;
        }
        m_bDeviceLost = false;
    }

    // Get the app's time, in seconds. Skip rendering if no time elapsed
    FLOAT fAppTime = DXUtil_Timer(TIMER_GETAPPTIME);
    FLOAT fElapsedAppTime = DXUtil_Timer(TIMER_GETELAPSEDTIME);
    if ((0.0f == fElapsedAppTime) && m_bFrameMoving)
        return S_OK;

    // FrameMove (animate) the scene
    if (m_bFrameMoving || m_bSingleStep)
    {
        // Store the time for the app
        m_fTime = fAppTime;
        m_fElapsedTime = fElapsedAppTime;

        // Frame move the scene
        if (FAILED(hr = FrameMove()))
            return hr;

        m_bSingleStep = false;
    }

    // Render the scene as normal
    if (FAILED(hr = Render()))
        return hr;

    UpdateStats();

    // Show the frame on the primary surface.
    hr = m_pd3dDevice->Present(NULL, NULL, NULL, NULL);
    if (D3DERR_DEVICELOST == hr)
        m_bDeviceLost = true;

    return S_OK;
}

// 0xBB1340
void CD3DApplication::UpdateStats()
{
    // Keep track of the frame count
    static FLOAT fLastTime = 0.0f;   // 0x01111484
    static DWORD dwFrames = 0;       // 0x01111488
    FLOAT fTime = DXUtil_Timer(TIMER_GETABSOLUTETIME);
    ++dwFrames;

    // Update the scene stats once per second
    if (fTime - fLastTime > 1.0f)
    {
        m_fFPS = dwFrames / (fTime - fLastTime);
        fLastTime = fTime;
        dwFrames = 0;

        char strFmt[100];
        D3DFORMAT fmtAdapter = m_d3dSettings.DisplayMode().Format;
        if (fmtAdapter == m_d3dsdBackBuffer.Format)
        {
            lstrcpynA(strFmt, D3DUtil_D3DFormatToString(fmtAdapter, false), 100);
        }
        else
        {
            _snprintf_s(strFmt, 100, _TRUNCATE, "backbuf %s, adapter %s",
                        D3DUtil_D3DFormatToString(m_d3dsdBackBuffer.Format, false),
                        D3DUtil_D3DFormatToString(fmtAdapter, false));
        }
        strFmt[99] = '\0';

        char strDepthFmt[100];
        if (m_d3dEnumeration.m_bUsesDepthBuffer)
        {
            _snprintf_s(strDepthFmt, 100, _TRUNCATE, " (%s)",
                        D3DUtil_D3DFormatToString(m_d3dSettings.DepthStencilBufferFormat(), false));
            strDepthFmt[99] = '\0';
        }
        else
        {
            // No depth buffer, so no depth format
            strDepthFmt[0] = '\0';
        }

        const char* pstrMultiSample;
        switch (m_d3dSettings.MultisampleType())
        {
        case D3DMULTISAMPLE_NONMASKABLE: pstrMultiSample = " (Nonmaskable Multisample)"; break;
        case D3DMULTISAMPLE_2_SAMPLES:   pstrMultiSample = " (2x Multisample)"; break;
        case D3DMULTISAMPLE_3_SAMPLES:   pstrMultiSample = " (3x Multisample)"; break;
        case D3DMULTISAMPLE_4_SAMPLES:   pstrMultiSample = " (4x Multisample)"; break;
        case D3DMULTISAMPLE_5_SAMPLES:   pstrMultiSample = " (5x Multisample)"; break;
        case D3DMULTISAMPLE_6_SAMPLES:   pstrMultiSample = " (6x Multisample)"; break;
        case D3DMULTISAMPLE_7_SAMPLES:   pstrMultiSample = " (7x Multisample)"; break;
        case D3DMULTISAMPLE_8_SAMPLES:   pstrMultiSample = " (8x Multisample)"; break;
        case D3DMULTISAMPLE_9_SAMPLES:   pstrMultiSample = " (9x Multisample)"; break;
        case D3DMULTISAMPLE_10_SAMPLES:  pstrMultiSample = " (10x Multisample)"; break;
        case D3DMULTISAMPLE_11_SAMPLES:  pstrMultiSample = " (11x Multisample)"; break;
        case D3DMULTISAMPLE_12_SAMPLES:  pstrMultiSample = " (12x Multisample)"; break;
        case D3DMULTISAMPLE_13_SAMPLES:  pstrMultiSample = " (13x Multisample)"; break;
        case D3DMULTISAMPLE_14_SAMPLES:  pstrMultiSample = " (14x Multisample)"; break;
        case D3DMULTISAMPLE_15_SAMPLES:  pstrMultiSample = " (15x Multisample)"; break;
        case D3DMULTISAMPLE_16_SAMPLES:  pstrMultiSample = " (16x Multisample)"; break;
        default:                         pstrMultiSample = ""; break;
        }

        const int cchMaxFrameStats = sizeof(m_strFrameStats);
        _snprintf_s(m_strFrameStats, cchMaxFrameStats, _TRUNCATE, "%.02f fps (%dx%d), %s%s%s", m_fFPS,
                    m_d3dsdBackBuffer.Width, m_d3dsdBackBuffer.Height, strFmt, strDepthFmt, pstrMultiSample);
        m_strFrameStats[cchMaxFrameStats - 1] = '\0';
    }
}

// 0xBB15C0
HRESULT CD3DApplication::Initialize3DEnvironment()
{
    HRESULT hr;

    D3DAdapterInfo* pAdapterInfo = m_d3dSettings.PAdapterInfo();
    D3DDeviceInfo* pDeviceInfo = m_d3dSettings.PDeviceInfo();

    m_bWindowed = m_d3dSettings.IsWindowed;

    // Prepare window for possible windowed/fullscreen change
    AdjustWindowForChange();

    // Set up the presentation parameters
    BuildPresentParamsFromSettings();

    if (pDeviceInfo->Caps.PrimitiveMiscCaps & D3DPMISCCAPS_NULLREFERENCE)
    {
        // Warn user about null ref device that can't render anything
        DisplayErrorMsg(D3DAPPERR_NULLREFDEVICE, MSG_NONE);
    }

    // The client creates every hardware device with mixed vertex processing (the SDK maps HARDWARE_VP /
    // PURE_HARDWARE_VP to hardware processing), and always multithreaded.
    DWORD behaviorFlags;
    VERTEXPROCESSING_TYPE vertexProcessingType = m_d3dSettings.GetVertexProcessingType();
    if (vertexProcessingType == SOFTWARE_VP)
        behaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    else if (vertexProcessingType == MIXED_VP || vertexProcessingType == HARDWARE_VP ||
             vertexProcessingType == PURE_HARDWARE_VP)
        behaviorFlags = D3DCREATE_MIXED_VERTEXPROCESSING;
    else
        behaviorFlags = 0;   // TODO: throw exception (SDK comment)
    behaviorFlags |= D3DCREATE_MULTITHREADED;

    // Create the device
    hr = m_pD3D->CreateDevice(m_d3dSettings.AdapterOrdinal(), pDeviceInfo->DeviceType, m_hWndFocus,
                              behaviorFlags, &m_d3dpp, &m_pd3dDevice);
    g_pd3dDevice = m_pd3dDevice;

    if (SUCCEEDED(hr))
    {
        // Store device Caps
        m_pd3dDevice->GetDeviceCaps(&m_d3dCaps);
        m_dwCreateFlags = behaviorFlags;

        // Store device description
        if (pDeviceInfo->DeviceType == D3DDEVTYPE_REF)
            lstrcpyA(m_strDeviceStats, "REF");
        else if (pDeviceInfo->DeviceType == D3DDEVTYPE_HAL)
            lstrcpyA(m_strDeviceStats, "HAL");
        else if (pDeviceInfo->DeviceType == D3DDEVTYPE_SW)
            lstrcpyA(m_strDeviceStats, "SW");

        if ((behaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING) && (behaviorFlags & D3DCREATE_PUREDEVICE))
        {
            if (pDeviceInfo->DeviceType == D3DDEVTYPE_HAL)
                lstrcatA(m_strDeviceStats, " (pure hw vp)");
            else
                lstrcatA(m_strDeviceStats, " (simulated pure hw vp)");
        }
        else if (behaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING)
        {
            if (pDeviceInfo->DeviceType == D3DDEVTYPE_HAL)
                lstrcatA(m_strDeviceStats, " (hw vp)");
            else
                lstrcatA(m_strDeviceStats, " (simulated hw vp)");
        }
        else if (behaviorFlags & D3DCREATE_MIXED_VERTEXPROCESSING)
        {
            if (pDeviceInfo->DeviceType == D3DDEVTYPE_HAL)
                lstrcatA(m_strDeviceStats, " (mixed vp)");
            else
                lstrcatA(m_strDeviceStats, " (simulated mixed vp)");
        }
        else if (behaviorFlags & D3DCREATE_SOFTWARE_VERTEXPROCESSING)
        {
            lstrcatA(m_strDeviceStats, " (sw vp)");
        }

        if (pDeviceInfo->DeviceType == D3DDEVTYPE_HAL)
        {
            // Be sure not to overflow m_strDeviceStats when appending the adapter description, since it
            // can be long.
            lstrcatA(m_strDeviceStats, ": ");

            // Try to get a unique description from the D3DADAPTER_IDENTIFIER9
            char szDescription[512];
            DXUtil_ConvertAnsiStringToGenericCch(szDescription, pAdapterInfo->AdapterIdentifier.Description,
                                                 sizeof(szDescription));
            int maxAppendLen = (int)sizeof(m_strDeviceStats) - lstrlenA(m_strDeviceStats) - 1;
            strncat_s(m_strDeviceStats, sizeof(m_strDeviceStats), szDescription, maxAppendLen);
        }

        // Store render target surface desc
        PublishBackBuffer(this);

        // Set up the fullscreen cursor
        SetupCursor(this);

        // The client keeps a global copy of the caps.
        m_pd3dDevice->GetDeviceCaps(&g_d3dCaps);

        // Initialize the app's device-dependent objects
        m_pSink->HandleMessage(D3DAPPMSG_INIT_DEVICE_OBJECTS, 0, 0);
        m_bDeviceObjectsInited = true;
        hr = NotifyBackBufferResize(m_pSink, m_d3dpp.BackBufferWidth, m_d3dpp.BackBufferHeight);
        if (SUCCEEDED(hr))
        {
            m_bDeviceObjectsRestored = true;
            return S_OK;
        }

        // Cleanup before we try again
        m_pSink->HandleMessage(D3DAPPMSG_INVALIDATE_DEVICE_OBJECTS, 0, 0);
        Cleanup3DEnvironment();
    }

    // If that failed, fall back to the reference rasterizer
    if (hr != D3DAPPERR_MEDIANOTFOUND && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) &&
        pDeviceInfo->DeviceType == D3DDEVTYPE_HAL)
    {
        if (FindBestWindowedMode(false, true))
        {
            m_bWindowed = true;
            AdjustWindowForChange();
            // Make sure main window isn't topmost, so error message is visible
            SetWindowPos(m_hWnd, HWND_NOTOPMOST, m_rcWindowBounds.left, m_rcWindowBounds.top,
                         m_rcWindowBounds.right - m_rcWindowBounds.left,
                         m_rcWindowBounds.bottom - m_rcWindowBounds.top, SWP_SHOWWINDOW);

            // Let the user know we are switching from HAL to the reference rasterizer
            DisplayErrorMsg(hr, MSGWARN_SWITCHEDTOREF);

            return Initialize3DEnvironment();
        }
    }
    return hr;
}

// 0xBB1A30: called when user toggles between fullscreen mode and windowed mode.
HRESULT CD3DApplication::ToggleFullscreen()
{
    HRESULT hr;
    UINT AdapterOrdinalOld = m_d3dSettings.AdapterOrdinal();
    D3DDEVTYPE DevTypeOld = m_d3dSettings.DevType();

    Pause(true);
    m_bIgnoreSizeChange = true;

    // Toggle the windowed state
    m_bWindowed = !m_bWindowed;
    m_d3dSettings.IsWindowed = m_bWindowed;

    // Prepare window for windowed/fullscreen change
    AdjustWindowForChange();

    // If AdapterOrdinal and DevType are the same, we can just do a Reset(). If they've changed, we
    // need to do a complete device teardown/rebuild.
    if (m_d3dSettings.AdapterOrdinal() == AdapterOrdinalOld && m_d3dSettings.DevType() == DevTypeOld)
    {
        // Reset the 3D device
        BuildPresentParamsFromSettings();
        hr = Reset3DEnvironment();
    }
    else
    {
        Cleanup3DEnvironment();
        hr = Initialize3DEnvironment();
    }
    if (FAILED(hr))
    {
        if (hr != D3DERR_OUTOFVIDEOMEMORY)
            hr = D3DAPPERR_RESETFAILED;
        m_bIgnoreSizeChange = false;
        if (!m_bWindowed)
        {
            // Restore window type to windowed mode
            m_bWindowed = !m_bWindowed;
            m_d3dSettings.IsWindowed = m_bWindowed;
            AdjustWindowForChange();
            SetWindowPos(m_hWnd, HWND_NOTOPMOST, m_rcWindowBounds.left, m_rcWindowBounds.top,
                         m_rcWindowBounds.right - m_rcWindowBounds.left,
                         m_rcWindowBounds.bottom - m_rcWindowBounds.top, SWP_SHOWWINDOW);
        }
        return DisplayErrorMsg(hr, MSGERR_APPMUSTEXIT);
    }

    m_bIgnoreSizeChange = false;

    // When moving from fullscreen to windowed mode, it is important to adjust the window size after
    // resetting the device rather than beforehand to ensure that you get the window size you want.
    if (m_bWindowed)
    {
        SetWindowPos(m_hWnd, HWND_NOTOPMOST, m_rcWindowBounds.left, m_rcWindowBounds.top,
                     m_rcWindowBounds.right - m_rcWindowBounds.left,
                     m_rcWindowBounds.bottom - m_rcWindowBounds.top, SWP_SHOWWINDOW);
    }

    Pause(false);
    return S_OK;
}

// 0xBB1BF0: displays a dialog so the user can select a new adapter, device, or display mode, and then
// recreates the 3D environment if needed.
HRESULT CD3DApplication::UserSelectNewDevice()
{
    HRESULT hr;

    // Can't display dialogs in fullscreen mode
    if (m_bWindowed == false)
    {
        if (FAILED(ToggleFullscreen()))
        {
            DisplayErrorMsg(D3DAPPERR_RESETFAILED, MSGERR_APPMUSTEXIT);
            return E_FAIL;
        }
    }

    CD3DSettingsDialog settingsDialog(&m_d3dEnumeration, &m_d3dSettings);
    if (settingsDialog.ShowDialog(m_hWnd) != IDOK)
        return S_OK;
    settingsDialog.GetFinalSettings(&m_d3dSettings);

    m_bWindowed = m_d3dSettings.IsWindowed;

    // Release display objects, so a new device can be created
    Cleanup3DEnvironment();

    // Inform the display class of the change. It will internally re-create valid surfaces, a d3ddevice,
    // etc.
    if (FAILED(hr = Initialize3DEnvironment()))
    {
        if (hr != D3DERR_OUTOFVIDEOMEMORY)
            hr = D3DAPPERR_RESETFAILED;
        if (!m_bWindowed)
        {
            // Restore window type to windowed mode
            m_bWindowed = true;
            m_d3dSettings.IsWindowed = true;
            AdjustWindowForChange();
            SetWindowPos(m_hWnd, HWND_NOTOPMOST, m_rcWindowBounds.left, m_rcWindowBounds.top,
                         m_rcWindowBounds.right - m_rcWindowBounds.left,
                         m_rcWindowBounds.bottom - m_rcWindowBounds.top, SWP_SHOWWINDOW);
        }
        return DisplayErrorMsg(hr, MSGERR_APPMUSTEXIT);
    }

    // If the app is paused, trigger the rendering of the current frame even though the app is paused.
    if (!m_bFrameMoving)
    {
        m_bSingleStep = true;
        DXUtil_Timer(TIMER_START);
        DXUtil_Timer(TIMER_STOP);
    }
    return S_OK;
}

// 0xBB1D20: message-processing loop. Idle time is used to render the scene.
INT CD3DApplication::Run()
{
    // Load keyboard accelerators
    HACCEL hAccel = LoadAcceleratorsA(NULL, MAKEINTRESOURCEA(IDR_MAIN_ACCEL));

    // Now we're ready to recieve and process Windows messages.
    bool bGotMsg;
    MSG msg;
    msg.message = WM_NULL;
    PeekMessageA(&msg, NULL, 0U, 0U, PM_NOREMOVE);

    while (WM_QUIT != msg.message)
    {
        // Use PeekMessage() if the app is active, so we can use idle time to render the scene. Else,
        // use GetMessage() to avoid eating CPU time.
        if (m_bActive)
            bGotMsg = (PeekMessageA(&msg, NULL, 0U, 0U, PM_REMOVE) != 0);
        else
            bGotMsg = (GetMessageA(&msg, NULL, 0U, 0U) != 0);

        if (bGotMsg)
        {
            // Translate and dispatch the message
            if (hAccel == NULL || m_hWnd == NULL || 0 == TranslateAcceleratorA(m_hWnd, hAccel, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            }
        }
        else
        {
            if (m_bDeviceLost)
            {
                // Yield some CPU time to other processes
                Sleep(100);   // 100 milliseconds
            }
            // Render a frame during idle time (no messages are waiting)
            if (m_bActive)
            {
                if (FAILED(Render3DEnvironment()))
                    SendMessageA(m_hWnd, WM_CLOSE, 0, 0);
            }
        }
    }
    if (hAccel != NULL)
        DestroyAcceleratorTable(hAccel);

    return (INT)msg.wParam;
}

// 0xBB1E30
HRESULT CD3DApplication::Create(HINSTANCE hInstance)
{
    HRESULT hr;

    // Create the Direct3D object
    m_pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (m_pD3D == NULL)
        return DisplayErrorMsg(D3DAPPERR_NODIRECT3D, MSGERR_APPMUSTEXIT);

    // Build a list of Direct3D adapters, modes and devices. The ConfirmDevice() callback is used to
    // confirm that only devices that meet the app's requirements are considered.
    m_d3dEnumeration.m_pD3D = m_pD3D;
    m_d3dEnumeration.m_ConfirmDeviceCallback = ConfirmDeviceHelper;
    if (FAILED(hr = m_d3dEnumeration.Enumerate()))
        goto Failed;

    // Unless a substitute hWnd has been specified, create a window to render into
    if (m_hWnd == NULL)
    {
        // Register the windows class
        WNDCLASSA wndClass;
        wndClass.style = 0;
        wndClass.lpfnWndProc = WndProc;
        wndClass.cbClsExtra = 0;
        wndClass.cbWndExtra = 0;
        wndClass.hInstance = hInstance;
        wndClass.hIcon = LoadIconA(hInstance, MAKEINTRESOURCEA(IDI_MAIN_ICON));
        wndClass.hCursor = LoadCursorA(NULL, IDC_ARROW);
        wndClass.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        wndClass.lpszMenuName = NULL;
        wndClass.lpszClassName = kWindowClassName;
        RegisterClassA(&wndClass);

        // Set the window's initial style
        m_dwWindowStyle = WS_OVERLAPPEDWINDOW | WS_VISIBLE;

        // Set the window's initial width
        RECT rc;
        SetRect(&rc, 0, 0, m_dwCreationWidth, m_dwCreationHeight);
        AdjustWindowRect(&rc, m_dwWindowStyle, TRUE);

        // Create the render window
        m_hWnd = CreateWindowExA(0, kWindowClassName, m_strWindowTitle, m_dwWindowStyle,
                                 CW_USEDEFAULT, CW_USEDEFAULT, (rc.right - rc.left), (rc.bottom - rc.top), 0,
                                 LoadMenuA(hInstance, MAKEINTRESOURCEA(IDR_MENU)), hInstance, 0);
    }

    // The focus window can be a specified to be a different window than the device window. If not,
    // use the device window as the focus window.
    if (m_hWndFocus == NULL)
        m_hWndFocus = m_hWnd;

    // Save window properties
    m_dwWindowStyle = GetWindowLongA(m_hWnd, GWL_STYLE);
    GetWindowRect(m_hWnd, &m_rcWindowBounds);
    GetClientRect(m_hWnd, &m_rcWindowClient);

    if (FAILED(hr = ChooseInitialD3DSettings()))
        goto Failed;

    // Initialize the application timer
    DXUtil_Timer(TIMER_START);

    // Initialize the app's custom scene stuff
    if (FAILED(hr = OneTimeSceneInit()))
        goto Failed;

    // Initialize the 3D environment for the app
    if (FAILED(hr = Initialize3DEnvironment()))
        goto Failed;

    // The app is ready to go
    Pause(false);
    return S_OK;

Failed:
    if (m_pD3D)
    {
        m_pD3D->Release();
        m_pD3D = NULL;
    }
    return DisplayErrorMsg(hr, MSGERR_APPMUSTEXIT);
}

// 0xBB2030: message handling function.
LRESULT CD3DApplication::MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_PAINT:
        // Handle paint messages when the app is paused
        if (m_pd3dDevice && !m_bActive && m_bWindowed && m_bDeviceObjectsInited && m_bDeviceObjectsRestored)
        {
            Render();
            m_pd3dDevice->Present(NULL, NULL, NULL, NULL);
        }
        break;

    case WM_GETMINMAXINFO:
        ((MINMAXINFO*)lParam)->ptMinTrackSize.x = 100;
        ((MINMAXINFO*)lParam)->ptMinTrackSize.y = 100;
        break;

    case WM_ENTERSIZEMOVE:
    case WM_ENTERMENULOOP:
        // Halt frame movement while the app is sizing or moving, or the menu is open
        Pause(true);
        break;

    case WM_EXITMENULOOP:
        Pause(false);
        break;

    case WM_SIZE:
        // Pick up possible changes to window style due to maximize, etc.
        if (m_bWindowed && m_hWnd != NULL)
            m_dwWindowStyle = GetWindowLongA(m_hWnd, GWL_STYLE);

        if (SIZE_MINIMIZED == wParam)
        {
            if (m_bClipCursorWhenFullscreen && !m_bWindowed)
                ClipCursor(NULL);
            Pause(true);   // Pause while we're minimized
            m_bMinimized = true;
            m_bMaximized = false;
        }
        else if (SIZE_MAXIMIZED == wParam)
        {
            if (m_bMinimized)
                Pause(false);   // Unpause since we're no longer minimized
            m_bMinimized = false;
            m_bMaximized = true;
            HandlePossibleSizeChange();
        }
        else if (SIZE_RESTORED == wParam)
        {
            if (m_bMaximized)
            {
                m_bMaximized = false;
                HandlePossibleSizeChange();
            }
            else if (m_bMinimized)
            {
                Pause(false);   // Unpause since we're no longer minimized
                m_bMinimized = false;
                HandlePossibleSizeChange();
            }
            // else: the user is dragging the resize bars; the size change is handled on
            // WM_EXITSIZEMOVE.
        }
        break;

    case WM_EXITSIZEMOVE:
        Pause(false);
        HandlePossibleSizeChange();
        break;

    case WM_SETCURSOR:
        // Turn off Windows cursor in fullscreen mode
        if (m_bActive && !m_bWindowed)
        {
            SetCursor(NULL);
            if (m_bShowCursorWhenFullscreen)
                m_pd3dDevice->ShowCursor(TRUE);
            return TRUE;   // prevent Windows from setting cursor to window class cursor
        }
        break;

    case WM_MOUSEMOVE:
        if (m_bActive && m_pd3dDevice != NULL)
        {
            POINT ptCursor;
            GetCursorPos(&ptCursor);
            if (!m_bWindowed)
                ScreenToClient(m_hWnd, &ptCursor);
            m_pd3dDevice->SetCursorPosition(ptCursor.x, ptCursor.y, 0);
        }
        break;

    case WM_NCHITTEST:
        // Prevent the user from selecting the menu in fullscreen mode
        if (!m_bWindowed)
            return HTCLIENT;
        break;

    case WM_POWERBROADCAST:
        switch (wParam)
        {
        case PBT_APMQUERYSUSPEND:
            // At this point, the app should save any data for open network connections, files, etc.,
            // and prepare to go into a suspended mode.
            return TRUE;
        case PBT_APMRESUMESUSPEND:
            // At this point, the app should recover any data, network connections, files, etc., and
            // resume running from when the app was suspended.
            return TRUE;
        }
        break;

    case WM_SYSCOMMAND:
        // Prevent moving/sizing and power loss in fullscreen mode
        switch (wParam)
        {
        case SC_MOVE:
        case SC_SIZE:
        case SC_MAXIMIZE:
        case SC_KEYMENU:
        case SC_MONITORPOWER:
            if (!m_bWindowed)
                return 1;
            break;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDM_CHANGEDEVICE:
            // Prompt the user to select a new device or mode
            Pause(true);
            UserSelectNewDevice();
            Pause(false);
            return 0;

        case IDM_TOGGLEFULLSCREEN:
            // Toggle the fullscreen/window mode
            Pause(true);
            if (FAILED(ToggleFullscreen()))
                DisplayErrorMsg(D3DAPPERR_RESETFAILED, MSGERR_APPMUSTEXIT);
            Pause(false);
            return 0;

        case IDM_TOGGLESTART:
            // Toggle frame movement
            m_bFrameMoving = !m_bFrameMoving;
            DXUtil_Timer(m_bFrameMoving ? TIMER_START : TIMER_STOP);
            break;

        case IDM_SINGLESTEP:
            // Single-step frame movement
            if (false == m_bFrameMoving)
                DXUtil_Timer(TIMER_ADVANCE);
            else
                DXUtil_Timer(TIMER_STOP);
            m_bFrameMoving = false;
            m_bSingleStep = true;
            break;

        case IDM_EXIT:
            // Received key/menu command to exit app
            SendMessageA(hWnd, WM_CLOSE, 0, 0);
            return 0;
        }
        break;

    case WM_CLOSE:
        {
            Cleanup3DEnvironment();
            if (m_pD3D)
            {
                m_pD3D->Release();
                m_pD3D = NULL;
            }
            FinalCleanup();
            HMENU hMenu = GetMenu(hWnd);
            if (hMenu != NULL)
                DestroyMenu(hMenu);
            DestroyWindow(hWnd);
            PostQuitMessage(0);
            m_hWnd = NULL;
        }
        return 0;
    }

    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}
