#include "SR_GameServer/DisplayWindow.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/GdiUtil.h"
#include "ServerFramework/ServerConfig.h"       // Cfg_ReadNextToken (0x951E50)
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/ReferenceData.h"         // RefNestRow
#include "SR_GameServer/AIHive.h"
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"              // g_pDisplayWindowGame, GetSingleton_CGameAI
#include "SR_GameServer/GameServerExtern.h"        // CGame::FindObjectByID, GetSingleton_CMap
#include "SR_GameServer/GameWorldExtern.h"         // CGObj::GetPlace
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/Region.h"

#include "ServerCommon/PoolObject.h"
#include "SR_GameServer/Game.h"

using ServerFramework::CServerChildWindowBase;

using ServerFramework::PFN_WINDOW_HANDLER;

namespace ServerFramework
{

// ---------------------------------------------------------------------------------------------
// Provided by GS198 (the framework helpers of the game server without a copy in the other
// servers)

// sub_952480 (DC in ecx, x in ebx): an ellipse filled with clrFill, outlined with clrLine.
BOOL Gdi_DrawEllipseFillOutline(HDC hDC, int x, int y, int cx, int cy, COLORREF clrFill,
                                COLORREF clrLine);

// Gdi_DrawRectFillOutlineXYWH: Gdi_DrawRectFillOutlineXY (sub_9523B0, GdiUtil.h; LINKGAP pass 3).

}  // namespace ServerFramework

namespace
{

// The size of a region in world units: REGION_SIZE of EngineCommon/EngineMath.h (1920.0; the
// copy that was here made the name ambiguous).

// The names of the states of a character (0xC63F80 .. 0xC64058), by their values. The tables
// keep the sizes of the binary (the rest is NULL).
const char* const s_apszLifeState[4] =
{
    "LIFESTATE_EMBRYO", "LIFESTATE_ALIVE", "LIFESTATE_DEAD", "LIFESTATE_GONE"
};

const char* const s_apszMotionState[21] =
{
    "MOTIONSTATE_STAND", "MOTIONSTATE_SKILL", "MOTIONSTATE_WALK", "MOTIONSTATE_RUN",
    "MOTIONSTATE_SIT", "MOTIONSTATE_JUMP", "MOTIONSTATE_SWIM", "MOTIONSTATE_RIDE",
    "MOTIONSTATE_KNOCKDOWN", "MOTIONSTATE_STUN", "MOTIONSTATE_FROZEN", "MOTIONSTATE_HIT",
    "MOTIONSTATE_REQ_HELP", "MOTIONSTATE_PAO", "MOTIONSTATE_COUNTERATTACK",
    "MOTIONSTATE_SKILL_ACTIONOFF", "MOTIONSTATE_SKILL_KNOCKBACK",
    "MOTIONSTATE_SKILL_PROTECTIONWALL", "MOTIONSTATE_CHANGEMOTION", NULL, NULL
};

const char* const s_apszInteractMode[10] =
{
    "INTERACTMODE_NONE", "INTERACTMODE_HANDSHAKING", "INTERACTMODE_P2P",
    "INTERACTMODE_MARKET_OWNER", "INTERACTMODE_P2N_TALK", "INTERACTMODE_P2N_DEAL",
    "OBJ_INTERACTMODE_OPNMKT_DEAL", NULL, NULL, NULL
};

const char* const s_apszGroupMode[5] =
{
    "GROUPMODE_SOLO", "GROUPMODE_PARTY_SETUP", "GROUPMODE_PARTY", "GROUPMODE_SOLOPARTY_SETUP",
    "GROUPMODE_SOLOPARTY"
};

const char* const s_apszBodyMode[8] =
{
    "BODYMODE_NORMAL", "BODYMODE_HWAN", "BODYMODE_INVINCIBLE", "BODYMODE_INVISIBLE",
    "BODYMODE_BERSERKER", NULL, NULL, NULL
};

const char* const s_apszMsgProcState[3] =
{
    "MSG_PROCSTATE_NORMAL", "MSG_PROCSTATE_BLOCKED", "MSG_PROCSTATE_OVERLAPPED"
};

const char* const s_apszPvPState[3] =
{
    "PvPSTATE_NEUTRAL", "PvPSTATE_ASSAULTER", "PvPSTATE_MURDERER"
};

const char* const s_apszBattleState[2] =
{
    "BATTLESTATE_IN_PEACE", "BATTLESTATE_IN_BATTLE"
};

// The ini values of the character drawer, in the order of m_abCharDrawOption.
const char* const s_apszCharDrawOption[8] =
{
    "CharDrawOption_Player", "CharDrawOption_Monster", "CharDrawOption_NPC",
    "CharDrawOption_COS", "CharDrawOption_DrawCharName", "CharDrawOption_DrawGID",
    "CharDrawOption_DrawNavigation", "CharDrawOption_DrawState"
};

// The texts of the character menu (IDs 10000 + index; a separator after COS).
const char* const s_apszCharMenu[8] =
{
    "Player", "Monster", "NPC", "COS", "CharName", "GID", "Navigation", "CharState"
};

// The drawers made by the constructor, in their list order.
struct DISPLAY_DRAWER_DEF
{
    const char*                 pszName;
    BYTE                        bEnable;
    DISPLAY_DRAWER::PFN_DRAW    pfnDraw;
    BYTE                        byLevelCount;
};

// The reference region of a terrain region; asserted (the binary reads it through inlined
// accessors that assert it each time).
inline const WORD* TerrainRef(const CRegion* pRegion)
{
    if (!pRegion->m_pRef)
        BSAssertFail();
    return (const WORD*)pRegion->m_pRef;
}

// The line of a character text is appended (asserted when it does not fit).
inline void AppendText(char* pszText, const char* pszAppend)
{
    if (StringCchCatA(pszText, 0x400, pszAppend) != S_OK)
        BSAssertFail();
}

}  // namespace

// ---------------------------------------------------------------------------------------------


// sub_5640D0 (CGameAI in eax, iterator in edi): the hives of game world 1: the begin of its hive
// map in *pIt and the hive count; 0 (the iterator untouched) without them.
DWORD CGameAI::GetWorld1Hives(CGameAI::HiveMap::iterator* pIt)
{
    CGameAI::WorldHiveMap::iterator it = m_mapWorldHive.find(1);
    if (it == m_mapWorldHive.end())
        return 0;
    CGameAI::HiveMap* pMap = it->second;
    *pIt = pMap->begin();
    return (DWORD)pMap->size();
}

CChunkAllocatorST<sDisplayEffect> sDisplayEffect::s_Pool(NULL, 0, 500, "sDisplayEffect");

void sDisplayEffect::Release()
{
    PoolObject_Release(this, "sDisplayEffect");
}

// sub_564140
sDisplayEffect* sDisplayEffect::New()
{
    return PoolObject_Alloc<sDisplayEffect>();
}

// sub_564150
void sDisplayEffect::Delete(sDisplayEffect** ppEffect)
{
    PoolObject_FreePtr(*ppEffect);
}

// ---------------------------------------------------------------------------------------------
// CDisplayWindow

CDisplayWindow::CDisplayWindow()
{
    static const DISPLAY_DRAWER_DEF s_aDrawer[5] =
    {
        { "Terrain",    1, &CDisplayWindow::DrawTerrain,    2 },
        { "Character",  0, &CDisplayWindow::DrawCharacters, 2 },
        { "Item",       0, &CDisplayWindow::DrawItem,       2 },
        { "MainStatus", 1, &CDisplayWindow::DrawMainStatus, 2 },
        { "DrawAI",     0, &CDisplayWindow::DrawAI,         5 },
    };

    m_strTitle.assign("GameServerDisplay", 17);
    m_fScrollX = 0.0f;
    m_fScrollY = 0.0f;
    m_hMemDC = NULL;
    m_hDC94 = NULL;
    m_hBitmap = NULL;
    m_nZoomStep = 0;
    m_bWorldRectBuilt = 0;
    m_dwDrawInterval = 100;
    m_dwLastDraw = 0;
    m_dwLastUpdate = 0;
    m_dwUpdateElapsed = 0;

    for (int i = 0; i < 5; ++i)
    {
        DISPLAY_DRAWER* pDrawer = new DISPLAY_DRAWER;
        if (StringCchCopyA(pDrawer->szName, 64, s_aDrawer[i].pszName) != S_OK)
            BSAssertFail();
        pDrawer->bEnable = s_aDrawer[i].bEnable;
        pDrawer->pfnDraw = s_aDrawer[i].pfnDraw;
        pDrawer->byLevel = 0;
        pDrawer->byLevelCount = s_aDrawer[i].byLevelCount;
        m_mapDrawer.insert(DrawerMap::value_type(std::string(s_aDrawer[i].pszName), pDrawer));
        m_listDrawer.push_back(pDrawer);
    }

    // DrawOption_<name> and DrawOption_<name>_DetailLevel, in the order of the map.
    for (DrawerMap::iterator it = m_mapDrawer.begin(); it != m_mapDrawer.end(); ++it)
    {
        DISPLAY_DRAWER* pDrawer = it->second;
        char szName[260];
        if (StringCchCopyA(szName, 260, "DrawOption_") != S_OK)
            BSAssertFail();
        if (StringCchCatA(szName, 260, it->first.c_str()) != S_OK)
            BSAssertFail();
        const char* pszValue = GameConfig_GetValue(szName);
        if (pszValue)
            pDrawer->bEnable = atol(pszValue) == 1;

        if (StringCchCopyA(szName, 260, "DrawOption_") != S_OK)
            BSAssertFail();
        if (StringCchCatA(szName, 260, it->first.c_str()) != S_OK)
            BSAssertFail();
        if (StringCchCatA(szName, 260, "_DetailLevel") != S_OK)
            BSAssertFail();
        pszValue = GameConfig_GetValue(szName);
        if (pszValue)
        {
            pDrawer->byLevel = (BYTE)atol(pszValue);
            if (pDrawer->byLevelCount - 1 < pDrawer->byLevel)
                pDrawer->byLevel = pDrawer->byLevelCount - 1;
        }
    }

    const char* pszInterval = GameConfig_GetValue("DrawInterval");
    if (pszInterval)
        m_dwDrawInterval = atol(pszInterval);

    m_abCharDrawOption[0] = 1;
    m_abCharDrawOption[1] = 1;
    m_abCharDrawOption[2] = 1;
    m_abCharDrawOption[3] = 1;
    m_abCharDrawOption[4] = 1;
    m_abCharDrawOption[5] = 0;
    m_abCharDrawOption[6] = 0;
    m_abCharDrawOption[7] = 1;
    // Each value goes to its own option (the binary writes it to the next free slot, so a
    // missing key moves the values after it one option forward).
    for (int i = 0; i < 8; ++i)
    {
        const char* pszValue = GameConfig_GetValue(s_apszCharDrawOption[i]);
        if (pszValue)
            m_abCharDrawOption[i] = atol(pszValue) == 1;
    }
    m_ab1D4[0] = 0;
    m_ab1D4[1] = 0;
    m_ab1D4[2] = 0;
}

CDisplayWindow::~CDisplayWindow()
{
}

bool CDisplayWindow::Destroy()
{
    CSingleLockBS lock(&m_cs, TRUE);
    if (m_hMemDC)
    {
        DeleteDC(m_hMemDC);
        m_hMemDC = NULL;
    }
    if (m_hDC94)
    {
        DeleteDC(m_hDC94);
        m_hDC94 = NULL;
    }
    if (m_hBitmap)
    {
        DeleteObject(m_hBitmap);
        m_hBitmap = NULL;
    }
    for (std::list<DISPLAY_DRAWER*>::iterator it = m_listDrawer.begin();
         it != m_listDrawer.end(); ++it)
    {
        delete *it;
    }
    m_listDrawer.clear();
    m_mapDrawer.clear();
    m_listCommand.clear();
    m_mapCommand.clear();
    // The effects go back to their pool (the binary drops them).
    for (std::list<sDisplayEffect*>::iterator it = m_listEffect.begin();
         it != m_listEffect.end(); ++it)
    {
        sDisplayEffect* pEffect = *it;
        sDisplayEffect::Delete(&pEffect);
    }
    m_listEffect.clear();
    // The release of the lock leaves 0 in eax.
    return false;
}

BYTE CDisplayWindow::Create(HINSTANCE hInstance, HWND hParent)
{
    RECT rc;
    SetRect(&rc, 0, 0, 100, 100);
    if (!RegisterWindowClass(hInstance, "GameServerDisplayWindow")
        || !CreateWin32Window(WS_EX_CLIENTEDGE, "GameServerDisplayWindow", NULL, WS_CHILD,
                              hParent, hInstance, rc, NULL))
    {
        return FALSE;
    }

    InsertMsgHandler(WM_PAINT, &CDisplayWindow::OnPaint);
    InsertMsgHandler(WM_SIZE, &CDisplayWindow::OnSize);
    InsertMsgHandler(WM_ERASEBKGND, &CDisplayWindow::OnReturn1);
    // The wheel goes to the focus window: the handler is a global one.
    ServerFramework::WindowHandlerMap_Insert(
        this, WM_MOUSEWHEEL, static_cast<PFN_WINDOW_HANDLER>(&CDisplayWindow::OnMouseWheel));
    // The WM_KEYDOWN handler that answers 0 is the window's own. The binary registers it as a
    // global one, so the message loop dispatches no WM_KEYDOWN to any window of the process.
    InsertMsgHandler(WM_KEYDOWN, &CDisplayWindow::OnReturn0);
    InsertMsgHandler(WM_LBUTTONDOWN, &CDisplayWindow::OnLButtonDown);
    InsertMsgHandler(WM_LBUTTONUP, &CDisplayWindow::OnLButtonUp);
    InsertMsgHandler(WM_MOUSEMOVE, &CDisplayWindow::OnMouseMove);
    InsertMsgHandler(WM_RBUTTONDOWN, &CDisplayWindow::OnRButtonDown);
    InsertMsgHandler(WM_RBUTTONUP, &CDisplayWindow::OnReturn0);
    CWindowBase::Update();

    HDC hDC = GetDC(m_hWnd);
    m_hDC94 = CreateCompatibleDC(hDC);
    m_hMemDC = CreateCompatibleDC(hDC);
    int cy = GetSystemMetrics(SM_CYSCREEN);
    int cx = GetSystemMetrics(SM_CXSCREEN);
    m_hBitmap = CreateCompatibleBitmap(hDC, cx, cy);
    // The font size is read before the DC is released (the binary reads it afterwards).
    int nHeight = MulDiv(9, GetDeviceCaps(hDC, LOGPIXELSY), 72);
    ReleaseDC(m_hWnd, hDC);
    m_nWidth = rc.right - rc.left;
    m_nHeight = rc.bottom - rc.top;
    HFONT hFont = CreateFontA(-nHeight, 0, 0, 0, 0, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0,
                              "arial");
    m_CommandLine.Create(hInstance, m_hWnd);
    m_CommandLine.SetFont(hFont);
    return TRUE;
}

LRESULT CDisplayWindow::OnPaint(WPARAM wParam, LPARAM lParam)
{
    CSingleLockBS lock(&m_cs, TRUE);
    PAINTSTRUCT ps;
    BeginPaint(m_hWnd, &ps);
    BitBlt(ps.hdc, 0, 0, m_nWidth, m_nHeight, m_hMemDC, 0, 0, SRCCOPY);
    EndPaint(m_hWnd, &ps);
    return 0;
}

LRESULT CDisplayWindow::OnSize(WPARAM wParam, LPARAM lParam)
{
    RECT rc;
    GetClientRect(&rc);
    m_nWidth = rc.right - rc.left;
    m_nHeight = rc.bottom - rc.top - 16;
    MoveWindow(m_CommandLine.m_hWnd, 0, rc.bottom - 16, rc.right - rc.left, 16, TRUE);
    return 0;
}

LRESULT CDisplayWindow::OnMouseWheel(WPARAM wParam, LPARAM lParam)
{
    if (!IsWindowVisible(m_hWnd))
        return 0;
    CSingleLockBS lock(&m_cs, TRUE);

    // The world position at the centre of the map stays there.
    float fCenterX = (float)((double)m_nWidth * 0.5 / m_fScale + m_fScrollX);
    float fCenterZ = (float)(0.5 * (double)m_nHeight / m_fScale + m_fScrollY);
    double dRegionX = (double)(BYTE)(int)(fCenterX / REGION_SIZE) * REGION_SIZE;
    double dRegionZ = REGION_SIZE * (double)(BYTE)(int)(fCenterZ / REGION_SIZE);
    float fOffsetZ = (float)(fCenterZ - dRegionZ);
    if ((short)HIWORD(wParam) > 0)
        --m_nZoomStep;
    if ((int)wParam < 0)
        ++m_nZoomStep;
    if (m_nZoomStep < -10)
        m_nZoomStep = -10;
    else if (m_nZoomStep >= 30)
        m_nZoomStep = 30;
    UpdateScale();
    float fOffsetX = (float)(fCenterX - dRegionX);
    m_fScrollX = (float)(fOffsetX + dRegionX - (double)m_nWidth * 0.5 / m_fScale);
    m_fScrollY = (float)(fOffsetZ + dRegionZ - 0.5 * (double)m_nHeight / m_fScale);
    return 0;
}

LRESULT CDisplayWindow::OnLButtonDown(WPARAM wParam, LPARAM lParam)
{
    SetCapture(m_hWnd);
    m_nMouseX = (short)LOWORD(lParam);
    m_nMouseY = (short)HIWORD(lParam);

    // What is left of a walk over the regions: only the asserts of the reference accessors.
    std::vector<DWORD> vecRegion;
    WORD awWorldLayer[2] = { 1, 1 };
    GetSingleton_CMap();
    CMap::GetServerRegionsOfWorld(1, &vecRegion);
    for (std::vector<DWORD>::iterator it = vecRegion.begin(); it != vecRegion.end(); ++it)
    {
        GetSingleton_CMap();
        CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)awWorldLayer, (WORD)*it);
        if (pRegion->IsState4ZeroOrOne())
        {
            TerrainRef(pRegion);
            TerrainRef(pRegion);
            TerrainRef(pRegion);
            TerrainRef(pRegion);
        }
    }
    return 0;
}

LRESULT CDisplayWindow::OnLButtonUp(WPARAM wParam, LPARAM lParam)
{
    ReleaseCapture();
    return 0;
}

LRESULT CDisplayWindow::OnMouseMove(WPARAM wParam, LPARAM lParam)
{
    if (wParam & MK_LBUTTON)
    {
        double dScale = m_fZoom * 200.0 / REGION_SIZE;
        int nDX = m_nMouseX - (short)LOWORD(lParam);
        int nDY = (short)HIWORD(lParam) - m_nMouseY;
        m_nMouseX = (short)LOWORD(lParam);
        m_nMouseY = (short)HIWORD(lParam);
        float fScale = (float)dScale;
        m_fScale = fScale;
        m_fScrollX = (float)((double)nDX / fScale + m_fScrollX);
        m_fScrollY = (float)((double)nDY / fScale + m_fScrollY);
    }
    return 0;
}

LRESULT CDisplayWindow::OnRButtonDown(WPARAM wParam, LPARAM lParam)
{
    HMENU hMenu = CreatePopupMenu();
    HMENU hDrawerMenu = CreatePopupMenu();
    HMENU hCharMenu = CreatePopupMenu();
    std::list<HMENU> listLevelMenu;
    char szItem[268];

    AppendMenuA(hMenu, MF_STRING, 1, "Reset Scroll");
    AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);

    // Drawer: IDs 15 + index.
    UINT uID = 15;
    std::list<DISPLAY_DRAWER*>::iterator it;
    for (it = m_listDrawer.begin(); it != m_listDrawer.end(); ++it)
    {
        DISPLAY_DRAWER* pDrawer = *it;
        AppendMenuA(hDrawerMenu, MF_STRING, uID, pDrawer->szName);
        CheckMenuItem(hDrawerMenu, uID, pDrawer->bEnable ? MF_CHECKED : MF_UNCHECKED);
        ++uID;
    }
    AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hDrawerMenu, "Drawer");
    AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);

    // DrawLevel_<name>: IDs 100 + 50 * index + level.
    UINT uBase = 100;
    for (it = m_listDrawer.begin(); it != m_listDrawer.end(); ++it)
    {
        DISPLAY_DRAWER* pDrawer = *it;
        HMENU hLevelMenu = CreatePopupMenu();
        if (pDrawer->byLevelCount)
        {
            UINT uLevelID = uBase;
            int nLevel = 0;
            do
            {
                if (StringCchPrintfA(szItem, 0x104, "level %d", nLevel) != S_OK)
                    BSAssertFail();
                AppendMenuA(hLevelMenu, MF_STRING, uLevelID, szItem);
                CheckMenuItem(hLevelMenu, uLevelID,
                              nLevel != pDrawer->byLevel ? MF_UNCHECKED : MF_CHECKED);
                ++uLevelID;
                ++nLevel;
            }
            while (nLevel < pDrawer->byLevelCount);
        }
        if (StringCchPrintfA(szItem, 0x104, "DrawLevel_%s", pDrawer->szName) != S_OK)
            BSAssertFail();
        AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hLevelMenu, szItem);
        uBase += 50;
        listLevelMenu.push_back(hLevelMenu);
    }
    AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);

    // CharDrawOption: IDs 10000 + option.
    for (int i = 0; i < 8; ++i)
    {
        if (i == 4)
            AppendMenuA(hCharMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuA(hCharMenu, MF_STRING, 10000 + i, s_apszCharMenu[i]);
        CheckMenuItem(hCharMenu, 10000 + i, m_abCharDrawOption[i] ? MF_CHECKED : MF_UNCHECKED);
    }
    AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hCharMenu, "CharDrawOption");

    POINT pt;
    GetCursorPos(&pt);
    int nCmd = TrackPopupMenu(hMenu, TPM_RETURNCMD, pt.x, pt.y, 0, m_hWnd, NULL);
    if (nCmd >= 15)
    {
        if (nCmd >= 100)
        {
            if (nCmd >= 10000)
            {
                m_abCharDrawOption[nCmd - 10000] = m_abCharDrawOption[nCmd - 10000] == 0;
            }
            else
            {
                int nLevel = (nCmd - 100) % 50;
                DISPLAY_DRAWER* pDrawer = GetDrawer((nCmd - 100) / 50);
                if (pDrawer)
                    pDrawer->byLevel = (BYTE)nLevel;
            }
        }
        else
        {
            DISPLAY_DRAWER* pDrawer = GetDrawer(nCmd - 15);
            if (pDrawer)
                pDrawer->bEnable = pDrawer->bEnable == 0;
        }
    }
    else if (nCmd)
    {
        m_fScrollX = 0.0f;
        m_fScrollY = 0.0f;
    }

    for (std::list<HMENU>::iterator itMenu = listLevelMenu.begin();
         itMenu != listLevelMenu.end(); ++itMenu)
    {
        DestroyMenu(*itMenu);
    }
    DestroyMenu(hCharMenu);
    DestroyMenu(hDrawerMenu);
    DestroyMenu(hMenu);
    return 0;
}

DISPLAY_DRAWER* CDisplayWindow::GetDrawer(int nIndex)
{
    std::list<DISPLAY_DRAWER*>::iterator it = m_listDrawer.begin();
    for (int i = 0; it != m_listDrawer.end() && i < nIndex; ++i)
        ++it;
    if (it == m_listDrawer.end())
        return NULL;
    return *it;
}

void CDisplayWindow::UpdateScale()
{
    double dZoom;
    if (m_nZoomStep)
    {
        if (m_nZoomStep >= 0)
            dZoom = (double)(m_nZoomStep + 1);
        else
            dZoom = 1.0 / (double)(1 - m_nZoomStep);
    }
    else
    {
        dZoom = 1.0;
    }
    m_fZoom = (float)dZoom;

    if (!m_bWorldRectBuilt)
    {
        std::vector<DWORD> vecRegion;
        SetRect(&m_rcWorld, 0, 0, 0, 0);
        GetSingleton_CMap();
        CMap::GetServerRegionsOfWorld(1, &vecRegion);
        for (std::vector<DWORD>::iterator it = vecRegion.begin(); it != vecRegion.end(); ++it)
        {
            DWORD dwWorldLayer = 0x10001;
            GetSingleton_CMap();
            CRegion* pRegion = (CRegion*)CMap::FindRegion(&dwWorldLayer, (WORD)*it);
            if (pRegion && pRegion->IsState4ZeroOrOne())
            {
                WORD wRegionID = *TerrainRef(pRegion);
                RECT rc;
                SetRect(&rc, (int)(REGION_SIZE * (double)LOBYTE(wRegionID)),
                        (int)((double)HIBYTE(wRegionID) * REGION_SIZE),
                        (int)((double)(LOBYTE(wRegionID) + 1) * REGION_SIZE),
                        (int)((double)(HIBYTE(wRegionID) + 1) * REGION_SIZE));
                RECT rcUnion;
                UnionRect(&rcUnion, &m_rcWorld, &rc);
                m_rcWorld = rcUnion;
            }
        }
        m_bWorldRectBuilt = 1;
    }

    double dPixels = m_fZoom * 200.0;
    m_fRegionPixels = (float)dPixels;
    m_fScale = (float)(dPixels / REGION_SIZE);
}

int CDisplayWindow::WorldToScreen(POINT* pPoint, float fX, float fZ)
{
    float fDZ = (float)(fZ - (double)m_rcWorld.top);
    fDZ = fDZ * m_fScale;
    float fY = (float)((double)m_nHeight - fDZ - 1.0);
    float fDX = (float)(fX - (double)m_rcWorld.left);
    fDX = fDX * m_fScale;
    pPoint->x = (int)fDX;
    pPoint->y = (int)fY;
    return pPoint->y;
}

void CDisplayWindow::DrawFrame()
{
    HWND hParent = GetParent(m_hWnd);
    if (GetForegroundWindow() != hParent)
        return;
    m_dwUpdateElapsed = GetTickCount() - m_dwLastUpdate;
    m_dwLastUpdate = GetTickCount();
    if (GetTickCount() - m_dwLastDraw < m_dwDrawInterval || m_nWidth <= 0 || m_nHeight <= 0)
        return;

    CSingleLockBS lock(&m_cs, TRUE);
    ExecuteCommands();
    ServerFramework::CGdiScopedArialFont font(m_hMemDC, 9);
    SelectObject(m_hMemDC, m_hBitmap);
    ServerFramework::Gdi_DrawRectFillOutlineXY(m_hMemDC, 0, 0, m_nWidth, m_nHeight, 0, 0);
    UpdateScale();
    for (std::list<DISPLAY_DRAWER*>::iterator it = m_listDrawer.begin();
         it != m_listDrawer.end(); ++it)
    {
        DISPLAY_DRAWER* pDrawer = *it;
        if (pDrawer->bEnable)
            CallDrawer(pDrawer);
    }
    DrawEffects(GetTickCount() - m_dwLastDraw);
    m_dwLastDraw = GetTickCount();
    Redraw(RDW_INVALIDATE);
}

void CDisplayWindow::ExecuteCommands()
{
    if (!m_listCommand.size())
        return;
    std::string strCommand;
    for (std::list<std::string>::iterator it = m_listCommand.begin();
         it != m_listCommand.end(); ++it)
    {
        const char* pszCommand = it->c_str();
        strCommand.assign(pszCommand, strlen(pszCommand));
        if (strCommand.size() <= 64)
            ExecuteCommand(const_cast<char*>(strCommand.c_str()));
    }
    m_listCommand.clear();
}

void CDisplayWindow::ExecuteCommand(char* pszText)
{
    char szToken[260];
    szToken[0] = 0;
    memset(szToken + 1, 0, sizeof(szToken) - 1);
    char* pszRest = Cfg_ReadNextToken(pszText, szToken, sizeof(szToken));
    if (!pszRest)
        return;

    CommandMap::iterator it = m_mapCommand.find(std::string(szToken, strlen(szToken)));
    if (it == m_mapCommand.end())
    {
        LogPrintf(0x1000000, "unknown command : %s", szToken);
        return;
    }

    std::vector<std::string> vecArgs;
    char* pszContext = NULL;
    for (char* pszWord = strtok_s(pszRest, " ", &pszContext); pszWord;
         pszWord = strtok_s(NULL, " ", &pszContext))
    {
        vecArgs.push_back(std::string(pszWord, strlen(pszWord)));
    }
    (this->*it->second.pfnCommand)(&vecArgs);
}

void CDisplayWindow::DrawMainStatus(DISPLAY_DRAWER* pDrawer)
{
    SetTextColor(m_hMemDC, 0xFFFFFF);
    SetBkMode(m_hMemDC, TRANSPARENT);
    ServerFramework::Gdi_TextOutf(m_hMemDC, 0, 0, 0, "Interval %dms, Last %dms, fZoom = %.2f",
                                  m_dwDrawInterval, m_dwUpdateElapsed, (double)m_fZoom);
}

void CDisplayWindow::DrawTerrain(DISPLAY_DRAWER* pDrawer)
{
    std::vector<DWORD> vecRegion;
    GetSingleton_CMap();
    CMap::GetServerRegionsOfWorld(1, &vecRegion);
    for (std::vector<DWORD>::iterator it = vecRegion.begin(); it != vecRegion.end(); ++it)
    {
        WORD awWorldLayer[2] = { 1, 1 };
        GetSingleton_CMap();
        CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)awWorldLayer, (WORD)*it);
        if (!pRegion->IsState4ZeroOrOne())
            continue;

        // The corners of the region on the map.
        WORD wRegionID = *TerrainRef(pRegion);
        float fZ = (float)((double)HIBYTE(wRegionID) * REGION_SIZE - m_fScrollY);
        float fX = (float)(REGION_SIZE * (double)LOBYTE(wRegionID) - m_fScrollX);
        POINT ptMin;
        WorldToScreen(&ptMin, fX, fZ);
        wRegionID = *TerrainRef(pRegion);
        fZ = (float)((double)(HIBYTE(wRegionID) + 1) * REGION_SIZE - m_fScrollY);
        fX = (float)(REGION_SIZE * (double)(LOBYTE(wRegionID) + 1) - m_fScrollX);
        POINT ptMax;
        WorldToScreen(&ptMax, fX, fZ);

        float fWidth = (float)(ptMax.x - ptMin.x);
        float fHeight = (float)(ptMin.y - ptMax.y);
        if (ptMin.x > m_nWidth)
            continue;
        float fLeft = (float)ptMin.x;
        if (!(fLeft + fWidth >= 0.0))
            continue;
        float fBottom = (float)ptMin.y;
        double dTop = fBottom - fHeight;
        if (!((double)m_nHeight >= dTop) || ptMin.y < 0)
            continue;
        int nTop = (int)dTop;
        int nWidth = (int)fWidth;
        if (nWidth + ptMin.x < 0 || nTop > m_nHeight)
            continue;
        int nHeight = (int)fHeight;
        if (nHeight + nTop < 0)
            continue;

        if (pDrawer->byLevel >= 1 && m_fRegionPixels > 100.0 && pRegion->IsActive())
        {
            // The 6 x 6 blocks of an active region (the block lookup of each is unused).
            float fCellW = (float)((fWidth + 1.0) / 6.0);
            float fCellH = (float)((fHeight + 1.0) / 6.0);
            int nColumn = 0;
            do
            {
                int x0 = (int)((double)nColumn * fCellW + fLeft);
                ++nColumn;
                int nRow = 0;
                do
                {
                    pRegion->GetBlock(MAKELONG(nRow, nColumn - 1));
                    int y0 = (int)((double)nRow * fCellH + fBottom - fHeight);
                    int x1 = nColumn >= 6 ? ptMax.x : (int)((double)nColumn * fCellW + fLeft);
                    ++nRow;
                    int y1 = nRow >= 6 ? ptMin.y : (int)(fCellH * (double)nRow + fBottom - fHeight);
                    if (x0 <= m_nWidth && x1 >= 0 && y0 <= m_nHeight && y1 >= 0)
                    {
                        ServerFramework::Gdi_DrawRectOutline(m_hMemDC, 1, x0, y0, x1 - x0, y1 - y0,
                                                             0xC8C8C8, PS_SOLID);
                    }
                }
                while (nRow < 6);
            }
            while (nColumn < 6);
        }
        COLORREF clr = pRegion->IsActive() ? 0xFFFF : 0x808080;
        ServerFramework::Gdi_DrawRectOutline(m_hMemDC, 1, ptMin.x, nTop, nWidth, nHeight, clr,
                                             PS_SOLID);

        if (m_fRegionPixels <= 80.0)
        {
            SetBkMode(m_hMemDC, TRANSPARENT);
            SetTextColor(m_hMemDC, 0xFFFF);
            ServerFramework::Gdi_TextOutf(m_hMemDC, (int)(fWidth * 0.5 + fLeft), nTop,
                                          TA_CENTER | TA_TOP, "%d", *TerrainRef(pRegion));
        }
        else
        {
            SetBkMode(m_hMemDC, OPAQUE);
            // +2 of the reference region: a region of this server.
            if (((const RefRegionRow*)pRegion->m_pRef)->IsBattleField)
                SetBkColor(m_hMemDC, 0xFFFF);
            else
                SetBkColor(m_hMemDC, 0xFF8080);
            SetTextColor(m_hMemDC, 0);
            WORD wID = *TerrainRef(pRegion);
            WORD wY = *TerrainRef(pRegion);
            WORD wX = *TerrainRef(pRegion);
            ServerFramework::Gdi_TextOutf(m_hMemDC, ptMin.x, nTop, TA_BOTTOM, "%d,%d (%d)",
                                          LOBYTE(wX), HIBYTE(wY), wID);
        }
    }
}

void CDisplayWindow::DrawCharacters(DISPLAY_DRAWER* pDrawer)
{
    typedef CClassLink<CGObjChar> CharLink;
    for (CharLink* pLink = CharLink::IterFirst(); pLink; pLink = CharLink::IterNext())
    {
        CGObjChar* pChar = (CGObjChar*)((BYTE*)pLink - FIELD_OFFSET(CGObjChar, m_Link));
        if (!m_abCharDrawOption[0] && pChar->IsPC())
            continue;
        if (!m_abCharDrawOption[1] && pChar->IsMonster())
            continue;
        if (!m_abCharDrawOption[2] && pChar->IsNPCNPC())
            continue;
        if (!m_abCharDrawOption[3] && pChar->IsCOS())
            continue;

        GOBJ_PLACE& place = pChar->GetPlace();
        float fZ = (float)((double)HIBYTE(place.wRegionID) * REGION_SIZE + place.z - m_fScrollY);
        float fX = (float)(REGION_SIZE * (double)LOBYTE(place.wRegionID) + place.x - m_fScrollX);
        POINT pt;
        WorldToScreen(&pt, fX, fZ);
        if (pt.x > m_nWidth || pt.x + 1 < 0 || pt.y > m_nHeight || pt.y + 1 < 0)
            continue;

        SetBkMode(m_hMemDC, TRANSPARENT);
        COLORREF clr;
        if (pChar->IsPC())
            clr = 0xFF0000;
        else if (pChar->IsMonster())
            clr = 0xFF;
        else if (pChar->IsNPCNPC())
            clr = 0xFF00;
        else
            clr = pChar->IsCOS() ? 0xFFFF00 : 0x323232;
        ServerFramework::Gdi_DrawEllipseFillOutline(m_hMemDC, (int)((double)pt.x - 2.5),
                                                    (int)((double)pt.y - 2.5), 5, 5, 0xFFFFFF,
                                                    clr);
        if (pDrawer->byLevel < 1)
            continue;

        SetBkMode(m_hMemDC, TRANSPARENT);
        SetTextColor(m_hMemDC, 0xFFFFFF);
        int nLine = 0;
        if (m_abCharDrawOption[5])
        {
            const char* pszName = m_abCharDrawOption[4] ? pChar->GetCharName() : "";
            ServerFramework::Gdi_TextOutColoredf(m_hMemDC, pt.x, pt.y, 0, "^5%s(^8%08X^5)",
                                                 pszName, pChar->m_dwGameID);
            nLine = 12;
        }
        else if (m_abCharDrawOption[4])
        {
            ServerFramework::Gdi_TextOutColoredf(m_hMemDC, pt.x, pt.y, 0, "^5%s",
                                                 pChar->GetCharName());
            nLine = 12;
        }

        if (m_abCharDrawOption[6])
        {
            float x = place.x;
            float y = place.y;
            float z = place.z;
            WORD wRegionID;
            pChar->GetRegionID(&wRegionID);
            if (StringCchPrintfA(m_szText, 0x400, "^5(^6%d^5)%.2f,%.2f,%.2f", wRegionID,
                                 (double)x, (double)y, (double)z) != S_OK)
            {
                BSAssertFail();
            }
            if (pChar->IsMoving())
            {
                const GOBJ_MOVE_INFO& move = pChar->m_Move;
                float fParam24 = pChar->GetParam(0x18);
                int nColor = move.bySpeedMode != 1 ? 5 : 8;
                float fParam23 = pChar->GetParam(0x17);
                if (StringCchPrintfA(m_szText2, 0x400, " ^%d%.2f,^%d%.2f", nColor,
                                     (double)fParam23, nColor, (double)fParam24) != S_OK)
                {
                    BSAssertFail();
                }
                AppendText(m_szText, m_szText2);
                if (move.byType == GOBJ_MOVE_BY_CMD)
                {
                    AppendText(m_szText, "^1 TYPE^5FC^1:");
                    if (move.byFlags & 0x01)
                        AppendText(m_szText, "^5GO_FORWARD^5:");
                    else if (move.byFlags & 0x02)
                        AppendText(m_szText, "^2GO_BACKWARD^5:");
                    if (move.byFlags & 0x10)
                        AppendText(m_szText, "^6TURN_LEFT");
                    else if (move.byFlags & 0x20)
                        AppendText(m_szText, "^7TURN_RIGHT");
                }
                else if (move.byType == GOBJ_MOVE_BY_DEST)
                {
                    float fDestX = (float)move.x;
                    float fDestY = (float)move.y;
                    float fDestZ = (float)move.z;
                    if (StringCchPrintfA(m_szText2, 0x400,
                                         "^1 TYPE^5MD^1:^7(^6%d^7)%.2f,%.2f,%.2f",
                                         move.wRegionID, (double)fDestX, (double)fDestY,
                                         (double)fDestZ) != S_OK)
                    {
                        BSAssertFail();
                    }
                    AppendText(m_szText, m_szText2);
                }
            }
            ServerFramework::Gdi_TextOutColoredf(m_hMemDC, pt.x, pt.y + nLine, 0, m_szText);
            nLine += 12;
        }

        if (m_abCharDrawOption[7])
        {
            const char* pszMotion = s_apszMotionState[pChar->GetMotionState()];
            const char* pszLife = s_apszLifeState[pChar->GetLifeState()];
            int nMaxMP = pChar->GetMaxMP();
            int nCurMP = pChar->GetCurMP();
            int nMaxHP = pChar->GetMaxHP();
            int nCurHP = pChar->GetCurHP();
            int nColor = pChar->GetLifeState() != 1 ? 2 : 5;
            if (StringCchPrintfA(m_szText, 0x400, "^%d%d/%d,%d/%d^5,%s,%s", nColor, nCurHP,
                                 nMaxHP, nCurMP, nMaxMP, pszLife, pszMotion) != S_OK)
            {
                BSAssertFail();
            }
            if (pChar->IsPC())
            {
                // The state block of the player (+0x30).
                const BYTE* pState = pChar->m_pLifeState;
                const char* pszBattle = s_apszBattleState[pState[0x0D]];
                const char* pszPvP = s_apszPvPState[pState[0x0C]];
                const char* pszMsgProc = s_apszMsgProcState[pState[0x04]];
                const char* pszGroup = s_apszGroupMode[pState[0x07]];
                const char* pszInteract = s_apszInteractMode[pState[0x06]];
                const char* pszBody = s_apszBodyMode[pChar->GetBodyMode()];
                if (StringCchPrintfA(m_szText2, 0x400, "%s,%s,%s,%s,%s,%s", pszBody, pszInteract,
                                     pszGroup, pszMsgProc, pszPvP, pszBattle) != S_OK)
                {
                    BSAssertFail();
                }
                AppendText(m_szText, m_szText2);
            }
            ServerFramework::Gdi_TextOutColoredf(m_hMemDC, pt.x, pt.y + nLine, 0, m_szText);
        }
    }
}

void CDisplayWindow::DrawAI(DISPLAY_DRAWER* pDrawer)
{
    // The nests of the hives of world 1: their radius in green.
    CGameAI::HiveMap::iterator itHive;
    DWORD dwHives = GetSingleton_CGameAI()->GetWorld1Hives(&itHive);
    for (DWORD i = 0; i < dwHives; ++i, ++itHive)
    {
        AI::CAIHive* pHive = itHive->second;
        DWORD dwNests = (DWORD)pHive->m_mapNest.size();
        std::vector<AI::CNest*>::iterator itNest = pHive->m_vecNest.begin();
        for (DWORD j = 0; j < dwNests; ++j, ++itNest)
        {
            AI::CNest* pNest = *itNest;
            GOBJ_PLACE place = pNest->m_Place;
            float fZ = (float)((double)HIBYTE(place.wRegionID) * REGION_SIZE + place.z
                               - m_fScrollY);
            float fX = (float)(REGION_SIZE * (double)LOBYTE(place.wRegionID) + place.x
                               - m_fScrollX);
            POINT pt;
            WorldToScreen(&pt, fX, fZ);
            int nRadius = (int)((double)(int)pNest->m_pRef->Radius * m_fScale);
            int x = pt.x - nRadius;
            int y = pt.y - nRadius;
            if (x <= m_nWidth && 2 * nRadius + x >= 0 && y <= m_nHeight
                && 2 * nRadius + y >= 0)
            {
                ServerFramework::Gdi_DrawEllipseOutline(m_hMemDC, x, y, 2 * nRadius,
                                                        2 * nRadius, 0xFF00);
            }
        }
    }

    // The tactics: the range of the detail level around the owner, its destination and the
    // nearest monsters.
    CGameAI* pAI = GetSingleton_CGameAI();
    std::map<DWORD, AI::CTactics*>::iterator itTactics = pAI->m_mapTactics.begin();
    DWORD dwTactics = (DWORD)pAI->m_mapTactics.size();
    for (DWORD k = 0; k < dwTactics; ++k, ++itTactics)
    {
        AI::CTactics* pTactics = itTactics->second;
        CGObjChar* pOwner = pTactics->m_pOwner;
        if (!pOwner)
            continue;
        GOBJ_PLACE place = pOwner->GetPlace();
        float fZ = (float)((double)HIBYTE(place.wRegionID) * REGION_SIZE + place.z - m_fScrollY);
        float fX = (float)(REGION_SIZE * (double)LOBYTE(place.wRegionID) + place.x - m_fScrollX);
        POINT pt;
        WorldToScreen(&pt, fX, fZ);
        if (pt.x > m_nWidth || pt.x + 1 < 0 || pt.y > m_nHeight || pt.y + 1 < 0)
            continue;

        float fRange;
        if (pDrawer->byLevel == 1)
            fRange = pTactics->m_fHomeRange;
        else if (pDrawer->byLevel == 2)
            fRange = pTactics->m_fBattleRange;
        else
            fRange = pTactics->m_fBCRadius;
        float fRadius = fRange * m_fScale;
        COLORREF clr = 0xFF;
        if (pOwner->IsMonster() == 1)
        {
            BYTE byClass = pTactics->m_pOwner->GetMonsterClass();
            if (byClass)
                clr = byClass != 1 ? 0x9B9B9B : 0xFFFF;
        }
        ServerFramework::Gdi_DrawEllipseOutline(m_hMemDC, (int)((double)pt.x - fRadius),
                                                (int)((double)pt.y - fRadius),
                                                (int)(fRadius + fRadius),
                                                (int)(fRadius + fRadius), clr);

        if (pTactics->m_pOwner->IsMoving() == 1)
        {
            const GOBJ_MOVE_INFO& move = pTactics->m_pOwner->m_Move;
            WORD wDestRegion = move.wRegionID;
            float fDestX = (float)move.x;
            float fDestZ = (float)move.z;
            float fZDest = (float)((double)HIBYTE(wDestRegion) * REGION_SIZE + fDestZ
                                   - m_fScrollY);
            float fXDest = (float)(REGION_SIZE * (double)LOBYTE(wDestRegion) + fDestX
                                   - m_fScrollX);
            POINT ptDest;
            WorldToScreen(&ptDest, fXDest, fZDest);
            ServerFramework::Gdi_DrawLine(m_hMemDC, 1, pt.x, pt.y, ptDest.x, ptDest.y, 0xFF,
                                          PS_DOT);
            ServerFramework::Gdi_DrawEllipseFillOutline(m_hMemDC, ptDest.x - 1, ptDest.y - 1, 2,
                                                        2, 0xFFFFFF, 0xFFFFFF);
        }

        std::vector<DWORD>& vecNear = pTactics->m_vec80;
        DWORD dwNear = (DWORD)vecNear.size();
        // Each line goes to its own monster (the binary never moves its iterator and draws every
        // line to the first one). A DWORD counter (the original's BYTE never ends the loop past
        // 255 monsters).
        for (DWORD dwI = 0; dwI < dwNear; ++dwI)
        {
            CGObjChar* pNear = CGame::FindObjectByID(vecNear[dwI]);
            if (!pNear)
                continue;
            GOBJ_PLACE placeNear = pNear->GetPlace();
            float fZNear = (float)((double)HIBYTE(placeNear.wRegionID) * REGION_SIZE
                                   + placeNear.z - m_fScrollY);
            float fXNear = (float)(REGION_SIZE * (double)LOBYTE(placeNear.wRegionID)
                                   + placeNear.x - m_fScrollX);
            POINT ptNear;
            WorldToScreen(&ptNear, fXNear, fZNear);
            ServerFramework::Gdi_DrawLine(m_hMemDC, 1, pt.x, pt.y, ptNear.x, ptNear.y, 0x667878,
                                          PS_DOT);
        }
    }
}

void CDisplayWindow::DrawEffects(DWORD dwElapsed)
{
    float fStep = (float)((double)dwElapsed / 3000.0);
    std::list<sDisplayEffect*>::iterator it = m_listEffect.begin();
    while (it != m_listEffect.end())
    {
        sDisplayEffect* pEffect = *it;
        if (pEffect->m_fRise > 1.0f)
        {
            sDisplayEffect::Delete(&pEffect);
            it = m_listEffect.erase(it);
            continue;
        }
        ++it;
        const GOBJ_PLACE& place = pEffect->m_Place;
        float fZ = (float)((double)HIBYTE(place.wRegionID) * REGION_SIZE + place.z - m_fScrollY);
        float fX = (float)(REGION_SIZE * (double)LOBYTE(place.wRegionID) + place.x - m_fScrollX);
        POINT pt;
        WorldToScreen(&pt, fX, fZ);
        int y = (int)((double)pt.y - pEffect->m_fRise * 30.0);
        pEffect->m_fRise = (float)(pEffect->m_fRise + fStep);
        if (pt.x <= m_nWidth && pt.x + 1 >= 0 && y <= m_nHeight && y + 1 >= 0)
        {
            // The text goes through "%s" (the binary passes it as the format).
            ServerFramework::Gdi_TextOutColoredf(m_hMemDC, pt.x, y, TA_CENTER | TA_TOP, "%s",
                                                 pEffect->m_strText.c_str());
        }
    }
}

// sub_568090
void CDisplayWindow::AddEffect(const GOBJ_PLACE& place, const char* pszFormat, ...)
{
    char szText[0x104];
    va_list args;
    va_start(args, pszFormat);
    int nLength = _vsnprintf_s(szText, 0x104, 0x103, pszFormat, args);
    va_end(args);
    if ((unsigned int)nLength >= 0x104)
    {
        szText[0x103] = 0;
        BSAssertFail();
    }
    else if (nLength == 0x103)
    {
        szText[0x103] = 0;
    }
    sDisplayEffect* pEffect = sDisplayEffect::New();
    pEffect->m_strText.assign(szText, strlen(szText));
    pEffect->m_Place = place;
    pEffect->m_fRise = 0.0f;
    m_listEffect.push_back(pEffect);
}

// ---------------------------------------------------------------------------------------------
// The free functions of the other parts

ServerFramework::CServerChildWindowBase* DisplayWindow_New()
{
    return new CDisplayWindow;
}
