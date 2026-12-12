#include "NavMesh_new/RegionManagerBody.h"      // g_pRegionManager / IDungeon (winsock2.h before windows.h)
#include "Landscape/MapEngine/SWorld.h"
#include <math.h>                               // pow
#include <stdio.h>                              // sprintf_s
#include <stdlib.h>                             // free
#include <string.h>                             // memset, strlen
#include <new>                                  // operator new
#include "BSLib/BSDebug.h"                      // BSAssertDialog
#include "EngineCommon/EngineMath.h"            // Matrix44_RotationY (the shadow map's view)
#include "client/SSegmentHit.h"                 // the segment tests' result (IntersectVisibleWorld)
#include "GFXFileManager/JArchiveFm.h"          // CJArchiveFm, IFileManager::OpenArchive
#include "client/CRStateMgr.h"                  // g_RStateMgr (0x01112428): the render-state cache and the device
#include "client/CGlobalObj.h"                  // g_GlobalObj (0x01112FB0): the resource manager, the texture LOD
#include "client/ResourceMgr.h"                 // CResourceMgr (the device buffers of OnDeviceDeleted)
#include "client/CD3DApplication.h"             // g_pd3dDevice, g_d3dCaps, g_fBackBufferWidth / Height
#include "client/CGFXVideo3d.h"                 // g_pCamera (0x0110F7EC): the video object (its gamma ramp)
#include "client/CGFXMainFrame.h"               // g_pMainFrame (0x0110F7D0): the option notification
#include "client/CMsgHandler.h"
#include "client/CICharactor.h"                 // the CICharactor list (SetOption 14)
#include "client/CEntityManager.h"              // g_pEntityManager (the shadows' objects)
#include "client/IObjRenderer.h"          // the object renderer (the shadow map)
#include "client/ICompoundObj.h"
#include "Landscape/MapEngine/SDecalProjector.h"
#include <d3dx9tex.h>                           // D3DXLoadSurfaceFromSurface
#include "client/CCObjAnimation.h"              // CCObjAnimation::SetAnimationBlendTime
#include "client/CDungeonObj.h"                 // IDungeonObj (the placed dungeons' objects)
#include "client/CFrustum.h"                    // the view frustums (FindRegion)
#include "client/CCompoundObj.h"                // the objects' models (OnRegionShift)
#include "client/IResObject.h"                 // LoadObjectModel's resources
#include "client/IVBStatic.h"                  // the blocks' vertex buffers (CollectVisibleWorldBlocks)
#include "client/IIBStaticW.h"                 // the terrain index buffers (RenderTerrainPasses)
#include "client/DDJTexture.h"                  // LoadJmxDdjTextureFromFileSystem
#include "BSLib/Util/StringCheck.h"             // CStringLineReader, CStringProcess, STRING_SEPARATORS (the .ifo text files)
#include "Landscape/MapEngine/STile2DInfo.h"
#include "Landscape/MapEngine/SEnvironmentRecord.h"
#include "Landscape/MapEngine/SIfoHeader.h"
#include "Landscape/MapEngine/SBlockGridVertex.h"
#include "Landscape/MapEngine/STileTexCoordVertex.h"
#include "Landscape/MapEngine/SCellTexCoordVertex.h"
#include "Landscape/MapEngine/STerrainQuad.h"
#include "NavMesh_new/MapLoader.h"              // SDungeonEnterPos (UpdateWorld's dungeon blocks)
#include "gfx/gfxmainframe/FrameTime.h"         // g_dwElapsedTime / g_fElapsedTime
#include "client/SInterp.h"                     // SInterpFloat (the sun flare fade)
#include "client/IVisibleChecker.h"             // the renderer's point tester (DrawSunFlare)
#include "client/CEntityManager.h"              // g_pEntityManager (the characters of the scene)
#include "client/CIObject.h"
#include "client/CICUser.h"                     // CICUser::s_nRenderCount
#include "client/SNavCellView.h"                // a character's nav cell (DrawDungeonWorld)
#include "client/FogParameter.h"
#include "client/DebugDraw.h"                   // SetEmissiveMaterialColor (0xBBB6F0; the debug overlays)
#include "client/SRenderItem.h"                 // the object queues' items

// SWorld (Landscape\MapEngine\Map.cpp, MapCallBack.cpp). F1: the layout, the constructor / destructor
// and the slots the login path calls; F2: the caches' callbacks, the region coordinates, the region
// slots (0, 1, 13 .. 16), the environment textures and the visible-block collection. The per-frame
// update and the environment (F3), the terrain / scene draws (F4 / F5), the shadows (F6) and the
// queries (F7) follow (status: VSRO_Analysis work/port_briefs/SWorld_status.md).

// 0x01101950
SWorld g_World;

// --- Map.cpp statics -------------------------------------------------------------------------------
// 0x011015B0: the pass of the current Draw (Draw's argument).
static BYTE s_byDrawPass;
// 0x011015B8
WORD SWorld::s_awGridVertexRemap[17 * 17];
// 0x011017FC: the eased visibility of the sun flare (0.1 s; DrawSunFlare).
static SInterpFloat s_sunFlareFade;
// 0x01101820: the render statistics line of the debug overlay ("USER:..,PRIM:..,POLYS:..", written
// by CGame::RenderOverlay); the constructor empties it.
char g_szRenderStats[256];
// 0x01101938: the shift of the last field-region change (SetCurrentRegion: the old region's offset
// from the new one); the region / block visitors and the objects' models move by it.
static D3DXVECTOR3 s_vRegionShift;
// 0x01101920: SetRenderPhaseCallback (the interface render-state hook of CGame).
static IMAP::PFN_RENDER_PHASE s_pfnRenderPhaseCallback;
// 0x01101924
int SWorld::s_nTerrainTextureLod;
// 0x01101944: the normalized (-5, -1, 0); 0x01109510: the normalized (-1, -1, 0) (the constructor).
static D3DXVECTOR3 s_vDirection1944;
static D3DXVECTOR3 s_vDirection9510;
// 0x00EC54B0: the object view distance, 0.8 * the world's view distance, at most 2500 (SetOption 8).
static float s_fObjectViewDistance = 2500.0f;

// 0x01109658 / 0x011096A0 (SBlockGridVertex.h): filled by BuildGeodesicDirectionTable (0xA38270, the
// constructor).
float       g_afBlockGridCoord[17];
D3DXVECTOR3 g_avTerrainNormal[256];
// 0x0110969C: the directions in g_avTerrainNormal (BuildGeodesicDirectionTable).
static int  s_nTerrainNormalCount;

// 0x00EC5190: the tile capacity and the columns x rows of each atlas layout; the layer sizes are 0 until
// OnDeviceCreated (F6).
STileAtlasLayout SWorld::s_aTileAtlasLayout[kTileAtlasLayoutCount] =
{
    {  1, 1, 1 }, {  2, 1, 2 }, {  4, 2, 2 }, {  6, 2, 3 }, {  8, 2, 4 }, {  9, 3, 3 },
    { 10, 2, 5 }, { 12, 3, 4 }, { 15, 3, 5 }, { 16, 4, 4 }, { 20, 4, 5 }, { 24, 4, 6 },
    { 25, 5, 5 }, { 30, 5, 6 }, { 32, 4, 8 }, { 36, 6, 6 }, { 42, 6, 7 }, { 49, 7, 7 },
};
// 0x00EF1DE0: -1 for every count until OnDeviceCreated (F6) picks the layouts.
int SWorld::s_anTileAtlasLayoutByCount[SLOD::kMaxTiles + 1] =
{
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
};

// --- the direction table and the water bump texture (free functions of Map.cpp) ----------------------

namespace
{
    // One triangle of the subdivided octahedron (BuildGeodesicDirectionTable): indices into
    // g_avTerrainNormal.
    struct SGeodesicTriangle
    {
        WORD wA;    // +0x00
        WORD wB;    // +0x02
        WORD wC;    // +0x04
    };
    C_ASSERT(sizeof(SGeodesicTriangle) == 6);

    SGeodesicTriangle MakeGeodesicTriangle(WORD wA, WORD wB, WORD wC)
    {
        SGeodesicTriangle triangle = { wA, wB, wC };
        return triangle;
    }

    // 0xA37100: the index of the table's direction equal to *pDirection (dot 0.999 .. 1.001);
    // s_nTerrainNormalCount when there is none.
    int FindTerrainNormal(const D3DXVECTOR3* pDirection)
    {
        int nIndex = 0;
        for ( ; nIndex < s_nTerrainNormalCount; ++nIndex )
        {
            const D3DXVECTOR3& vNormal = g_avTerrainNormal[nIndex];
            float fDot = vNormal.y * pDirection->y + vNormal.x * pDirection->x + vNormal.z * pDirection->z;
            if ( fDot >= 0.9990000128746033 && fDot <= 1.001 )
                break;
        }
        return nIndex;
    }

    // The middle of directions wA and wB, normalized (the zero vector stays zero; inline in
    // BuildGeodesicDirectionTable).
    D3DXVECTOR3 GeodesicMidpoint(WORD wA, WORD wB)
    {
        D3DXVECTOR3 vMiddle = (g_avTerrainNormal[wB] + g_avTerrainNormal[wA]) * 0.5f;
        float fLength = sqrtf(vMiddle.x * vMiddle.x + vMiddle.y * vMiddle.y + vMiddle.z * vMiddle.z);
        float fScale = fLength > 0.0f ? 1.0f / fLength : 0.0f;
        return vMiddle * fScale;
    }
}

// 0xA38270 (the constructor): g_afBlockGridCoord[i] = i * 20, and g_avTerrainNormal = the directions of
// the upper half of an octahedron (up and the four sides) subdivided, each new middle direction added
// once, until 256 directions or 10 rounds.
static void BuildGeodesicDirectionTable()
{
    for ( int i = 0; i <= 16; ++i )
        g_afBlockGridCoord[i] = (float)i * 20.0f;

    g_avTerrainNormal[0] = D3DXVECTOR3( 0.0f, 1.0f,  0.0f);
    g_avTerrainNormal[1] = D3DXVECTOR3( 0.0f, 0.0f,  1.0f);
    g_avTerrainNormal[2] = D3DXVECTOR3( 1.0f, 0.0f,  0.0f);
    g_avTerrainNormal[3] = D3DXVECTOR3( 0.0f, 0.0f, -1.0f);
    g_avTerrainNormal[4] = D3DXVECTOR3(-1.0f, 0.0f,  0.0f);
    s_nTerrainNormalCount = 5;

    LVector<SGeodesicTriangle>::Type vecTriangles;
    vecTriangles.push_back(MakeGeodesicTriangle(0, 1, 2));
    vecTriangles.push_back(MakeGeodesicTriangle(0, 2, 3));
    vecTriangles.push_back(MakeGeodesicTriangle(0, 3, 4));
    vecTriangles.push_back(MakeGeodesicTriangle(0, 4, 1));

    // Each round splits the triangles of the last round in four at their edges' middles.
    int nRoundStart = 0;
    for ( int nRound = 0; ; )
    {
        const int nRoundEnd = (int)vecTriangles.size();
        for ( int nTriangle = nRoundStart; nTriangle < nRoundEnd; ++nTriangle )
        {
            const SGeodesicTriangle triangle = vecTriangles[nTriangle];
            D3DXVECTOR3 avMiddle[3] =
            {
                GeodesicMidpoint(triangle.wA, triangle.wB),
                GeodesicMidpoint(triangle.wB, triangle.wC),
                GeodesicMidpoint(triangle.wA, triangle.wC),
            };
            WORD awMiddle[3];
            for ( int nEdge = 0; nEdge < 3; ++nEdge )
            {
                int nIndex = FindTerrainNormal(&avMiddle[nEdge]);
                if ( s_nTerrainNormalCount >= 256 )
                    return;     // the table is full: the rest of the triangles are not split
                if ( nIndex >= s_nTerrainNormalCount )
                {
                    nIndex = s_nTerrainNormalCount++;
                    g_avTerrainNormal[nIndex] = avMiddle[nEdge];
                }
                awMiddle[nEdge] = (WORD)nIndex;
            }
            const WORD wAB = awMiddle[0];
            const WORD wBC = awMiddle[1];
            const WORD wCA = awMiddle[2];
            vecTriangles.push_back(MakeGeodesicTriangle(triangle.wA, wAB, wCA));
            vecTriangles.push_back(MakeGeodesicTriangle(triangle.wB, wAB, wBC));
            vecTriangles.push_back(MakeGeodesicTriangle(wAB, wBC, wCA));
            vecTriangles.push_back(MakeGeodesicTriangle(wBC, wCA, triangle.wC));
        }
        if ( s_nTerrainNormalCount >= 256 || ++nRound >= 10 )
            return;
        nRoundStart = nRoundEnd;
    }
}

// 0x9F2050 (SetOption 6; the caller pushes D3DFMT_V8U8, the body does not read it): the bump map of the
// water: skybox\waterbump3.ddj of the map pack made into a D3DFMT_V8U8 texture of its size, each texel
// half the difference of the left and right (u) and the upper and lower (v) neighbours' first byte, the
// edges wrapping. NULL when the file cannot be loaded or the texture made.
static IDirect3DTexture9* InitializeWaterBumpTexture(D3DFORMAT /*format*/)
{
    IDirect3DTexture9* pBumpTexture = NULL;
    IDirect3DTexture9* pSource;
    {
        LString strPath("skybox\\waterbump3.ddj", 21);
        pSource = LoadJmxDdjTextureFromFileSystem(g_pd3dDevice, g_World.m_pMapFM, strPath, TRUE);
    }
    if ( !pSource )
        return NULL;

    D3DSURFACE_DESC desc;
    pSource->GetLevelDesc(0, &desc);
    if ( g_RStateMgr.m_pDevice->CreateTexture(desc.Width, desc.Height, 1, 0, D3DFMT_V8U8, D3DPOOL_MANAGED,
                                              &pBumpTexture, NULL) < 0 )
    {
        pSource->Release();
        return NULL;
    }

    D3DLOCKED_RECT sourceRect;
    pSource->LockRect(0, &sourceRect, NULL, 0);
    D3DLOCKED_RECT bumpRect;
    pBumpTexture->LockRect(0, &bumpRect, NULL, 0);
    const BYTE* pSourceBits = static_cast<const BYTE*>(sourceRect.pBits);
    BYTE* pBumpRow = static_cast<BYTE*>(bumpRect.pBits);
    const UINT nWidth = desc.Width;
    const UINT nHeight = desc.Height;
    for ( UINT nY = 0; nY < nHeight; ++nY, pBumpRow += bumpRect.Pitch )
    {
        // The 32-bit source rows above, at and below nY (wrapping).
        const BYTE* pRow = pSourceBits + nY * sourceRect.Pitch;
        const BYTE* pAbove = nY == 0 ? pSourceBits + (nHeight - 1) * sourceRect.Pitch : pRow - sourceRect.Pitch;
        const BYTE* pBelow = nY == nHeight - 1 ? pSourceBits : pRow + sourceRect.Pitch;
        BYTE* pBump = pBumpRow;
        for ( UINT nX = 0; nX < nWidth; ++nX )
        {
            int nRight = nX == nWidth - 1 ? pRow[0] : pRow[4 * (nX + 1)];
            int nLeft = nX ? pRow[4 * (nX - 1)] : pRow[4 * (nWidth - 1)];
            int nUp = pAbove[4 * nX];
            int nDown = pBelow[4 * nX];
            *pBump++ = (BYTE)((nLeft - nRight) / 2);     // du
            *pBump++ = (BYTE)((nUp - nDown) / 2);        // dv
        }
    }
    pBumpTexture->UnlockRect(0);
    pSource->UnlockRect(0);
    pSource->Release();
    return pBumpTexture;
}

// --- foreign functions (unported) ------------------------------------------------------------------
namespace
{
    // The options SWorld itself acts on (SetOption); the others are only stored.
    enum
    {
        OPTION_GAMMA                = 0,    // 0 .. 4: the gamma ramp
        OPTION_GLOW                 = 1,    // the screen / glow render targets
        OPTION_SHADOW               = 2,    // 2: the shadow map textures
        OPTION_TERRAIN_DETAIL       = 3,
        OPTION_TERRAIN_DETAIL_SUB   = 4,    // cleared when OPTION_TERRAIN_DETAIL goes to 1
        OPTION_TERRAIN_TEXTURE_LOD  = 5,
        OPTION_WATER_REFLECTION     = 6,
        OPTION_VIEW_DISTANCE        = 8,    // 0 .. 4
        OPTION_TABLE_FOG            = 10,
        OPTION_GLOBAL_1A4           = 11,   // CGlobalObj +0x1A4
        OPTION_DETAIL_LEVEL         = 12,   // CGlobalObj::SetDetailLevel
        OPTION_SUN_FLARE            = 13,
        OPTION_GLOBAL_19C           = 14,   // CGlobalObj +0x19C, the characters' animations refreshed
        OPTION_WIREFRAME            = 18,
        OPTION_22                   = 22,   // the characters of the camera index are drawn (set 1 by the ctor)
        OPTION_MODEL_LOD            = 23,
        OPTION_FIXED_ENVIRONMENT    = 25,   // 1: UpdateEnvironment uses its built-in colours, not the record's
        OPTION_DAY_CYCLE            = 50,   // the time of day advances (UpdateWorld)
        OPTION_MULTITEXTURE         = 54,   // off with at most 2 simultaneous textures
        OPTION_ENVIRONMENT_BLEND    = 58,   // the environment colours ease towards the sampled ones (UpdateEnvironment)
        OPTION_STORE                = 60,   // while 0, SetOption acts without storing / notifying
    };

    // The message the main frame gets for a stored option (wParam option, lParam value).
    const int MSG_WORLD_OPTION = 0x809;
    // The file assert lines of Map.cpp.
    const char* const s_szMapFile = "D:\\vss-od\\Silkroad\\Client\\Landscape\\MapEngine\\Map.cpp";
    const char* const s_szMapCallBackFile = "D:\\vss-od\\Silkroad\\Client\\Landscape\\MapEngine\\MapCallBack.cpp";
    const char* const s_szDynamicShadowFile = "D:\\vss-od\\Silkroad\\Client\\Landscape\\MapEngine\\DynamicShadow.cpp";

    // The vertices of a block's 17x17 grid (the device buffers of OnDeviceCreated).
    const int kBlockGridVertexCount = 17 * 17;

    // OnDeviceCreated: grid step nStep (0 .. 96) of a region's 6x6 blocks as a coordinate of the region
    // texture: nStep / 96, squeezed to 1/1024 .. 1 - 1/1024.
    double RegionTextureCoordinate(int nStep)
    {
        return (double)nStep * 0.25 * 0.04166666666666666 * 0.998046875 + 0.0009765625;
    }

    // The terrain grid: a region is 6x6 blocks of 320 units.
    const int   kBlocksPerRegion = 6;
    const float kBlockSize       = 320.0f;

    // The sampler filters SWorld resets to linear (MIN, MAG, MIP, in this order) for the first
    // nSamplers samplers.
    void SetLinearSamplerFilters(DWORD nSamplers)
    {
        for ( DWORD dwSampler = 0; dwSampler < nSamplers; ++dwSampler )
        {
            g_RStateMgr.SetSamplerState(dwSampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_RStateMgr.SetSamplerState(dwSampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            g_RStateMgr.SetSamplerState(dwSampler, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        }
    }

    // Release a COM object and forget it.
    template <class T>
    void ReleaseAndClear(T*& pObject)
    {
        if ( pObject )
        {
            pObject->Release();
            pObject = NULL;
        }
    }

    // The close of an archive's file (inline in LoadEnvironmentAndObjectInfo): flush, close, no handle.
    void CloseArchiveFile(CJArchiveFm& ar)
    {
        if ( ar.m_hFile != INVALID_HANDLE_VALUE )
        {
            ar.Flush();
            ar.m_pFileManager->Close(ar.m_hFile);
        }
        ar.m_hFile = INVALID_HANDLE_VALUE;
    }

    // The whole open file of ar into a new terminated buffer (operator new, freed with free), the file
    // closed (inline in LoadEnvironmentAndObjectInfo). *pnSize: the file's size.
    char* ReadArchiveText(CJArchiveFm& ar, int* pnSize)
    {
        int nSize = (int)ar.m_pFileManager->GetFileSize(ar.m_hFile, NULL);
        char* pszText = static_cast<char*>(operator new(nSize + 1));
        pszText[nSize] = 0;
        ar.Read(pszText, nSize);
        CloseArchiveFile(ar);
        *pnSize = nSize;
        return pszText;
    }

    // tile2d.ifo's version without the texture column ("1000").
    const DWORD kTile2DVersionNoTexture = 0x31303030;

    // The CICharactor that owns a list link (container_of the m_charLink member).
    CICharactor* CharactorFromLink(CClassLink<CICharactor>* pLink)
    {
        return reinterpret_cast<CICharactor*>(reinterpret_cast<BYTE*>(pLink) - FIELD_OFFSET(CICharactor, m_charLink));
    }
}

// 0xA2F370
SWorld::SWorld()
    : m_regionCache(0), m_blockCache(2048), m_objectCache(256), m_dungeonCache(64), m_resourceCache(256)
{
    m_visibleSlots.nWidth = 0;
    m_visibleSlots.nHeight = 0;
    m_visibleSlots.pfHorizon = NULL;

    m_regionCache.m_pOwner = this;
    m_regionCache.m_pfnLoad = LoadRegionCache;
    m_regionCache.m_pfnRelease = ReleaseRegionCache;
    m_blockCache.m_pOwner = this;
    m_blockCache.m_pfnLoad = CreateBlockCache;
    m_blockCache.m_pfnRelease = ReleaseBlockCache;
    m_objectCache.m_pOwner = this;
    m_objectCache.m_pfnRelease = ReleaseMapObject;
    m_objectCache.m_pfnCreate = CreateMapObject;
    m_dungeonCache.m_pOwner = this;
    m_dungeonCache.m_pfnRelease = ReleaseMapDungeon;
    m_dungeonCache.m_pfnCreate = CreateMapDungeon;
    m_resourceCache.m_pOwner = this;
    m_resourceCache.m_pfnLoad = LoadObjectResource;
    m_resourceCache.m_pfnRelease = ReleaseObjectResource;

    m_vecModelNames.reserve(0x1000);

    m_pMapFM = NULL;
    m_pDataFM = NULL;
    m_nCurrentInterior = 0;
    m_b238C = 1;
    m_adwOption[OPTION_STORE] = 1;
    g_szRenderStats[0] = 0;
    m_pCameraDistanceIndex = NULL;
    m_timer.SetFrameRate(10);
    m_vFocusPosition = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
    m_b069 = 0;
    m_b273D = 0;
    m_b274E = 0;
    m_nMapWidth = 0;
    m_nMapHeight = 0;
    m_w238D = 0;
    m_dwTileAttributeMask = 0;
    m_nTextureLodGeneration = 0;
    m_nUpdateCount = 0;
    m_b238A = 1;
    m_bL8TextureSupported = 1;
    m_bFogEnabled = 1;
    m_dw26E5 = 1;
    m_nLoadedObjectModels = 0;
    m_bShowSlopeOverlay = 0;
    m_b261B = 0;
    m_pDungeon = NULL;
    m_pDungeonModel = NULL;
    m_dwResourceModelOption = 0;
    m_bResourceModelPrepare = 1;
    m_bTerrainEnabled = 1;
    m_pfnAcquireTexture = NULL;
    m_pfnReleaseTexture = NULL;
    D3DXMatrixTranslation(&m_matTerrainWorld, 0.0f, 0.0f, 0.0f);
    D3DXMatrixIdentity(&m_matTextureRotation);

    // Four 8 KB buffers (2048 block pointers each; the visible-block list at +0x2787 is a second
    // pointer to the one at +0x278B). operator new is malloc in this CRT; the destructor frees them
    // with free.
    m_ppSortedBlocks = static_cast<SBlockCache**>(operator new(2048 * sizeof(SBlockCache*)));
    m_apVisibleBlockBuffer[0] = static_cast<SBlockCache**>(operator new(2048 * sizeof(SBlockCache*)));
    m_apVisibleBlockBuffer[1] = static_cast<SBlockCache**>(operator new(2048 * sizeof(SBlockCache*)));
    m_ppReflectionBlocks = static_cast<SBlockCache**>(operator new(2048 * sizeof(SBlockCache*)));
    m_ppVisibleBlocks = m_apVisibleBlockBuffer[0];
    memset(m_ppSortedBlocks, 0, 2048 * sizeof(SBlockCache*));
    memset(m_apVisibleBlockBuffer[0], 0, 2048 * sizeof(SBlockCache*));
    memset(m_apVisibleBlockBuffer[1], 0, 2048 * sizeof(SBlockCache*));
    memset(m_ppReflectionBlocks, 0, 2048 * sizeof(SBlockCache*));

    m_nSortedBlocks = 0;
    m_nVisibleBlocks = 0;
    for ( int i = 0; i < kFrustumCount; ++i )
        m_apFrustum[i] = NULL;
    BuildGeodesicDirectionTable();

    m_pCloudTexture = NULL;
    memset(m_adw27E3, 0, sizeof(m_adw27E3));
    memset(m_apWaterTexture, 0, sizeof(m_apWaterTexture));
    memset(m_adw286B, 0, sizeof(m_adw286B));
    m_pWaterTexture2 = NULL;
    memset(m_adw28AB, 0, sizeof(m_adw28AB));
    m_pSkyGlowTexture = NULL;
    m_pWaterBumpTexture = NULL;
    m_pReflectionTexture = NULL;
    memset(m_apLensTexture, 0, sizeof(m_apLensTexture));
    memset(m_apMoonTexture, 0, sizeof(m_apMoonTexture));
    memset(m_apAttributeTexture, 0, sizeof(m_apAttributeTexture));
    memset(m_apTerrainTexture, 0, sizeof(m_apTerrainTexture));
    memset(&m_light, 0, sizeof(m_light));

    m_fViewDistance = 3500.0f;
    m_adwOption[OPTION_VIEW_DISTANCE] = 2;
    m_adwOption[9] = 2;
    m_adwOption[OPTION_TERRAIN_TEXTURE_LOD] = 2;
    m_adwOption[50] = 0;
    m_fSunFlareAlpha = 0.0f;
    memset(m_af6768, 0, sizeof(m_af6768));
    m_bDrawing = 0;
    m_adwOption[52] = 1;
    m_adwOption[53] = 1;
    m_vSunPosition = D3DXVECTOR3(0.0f, 1.0f, 0.0f);
    m_vLightDirection = D3DXVECTOR3(0.0f, 1.0f, 0.0f);
    m_fTimeOfDay = 0.5f;
    m_adwOption[OPTION_MULTITEXTURE] = 1;
    m_adwOption[OPTION_TABLE_FOG] = 1;
    m_adwOption[55] = 1;
    m_adwOption[56] = 1;
    m_adwOption[57] = 1;
    m_adwOption[58] = 1;
    m_adwOption[OPTION_TERRAIN_DETAIL] = 1;
    m_adwOption[OPTION_TERRAIN_DETAIL_SUB] = 0;
    m_adwOption[25] = 0;
    m_adwOption[59] = 0;
    m_adwOption[OPTION_WIREFRAME] = 0;
    m_adwOption[OPTION_WATER_REFLECTION] = 1;
    m_adwOption[OPTION_SHADOW] = 1;
    for ( int nOption = 19; nOption <= OPTION_MODEL_LOD; ++nOption )
        m_adwOption[nOption] = 1;
    m_pShadowSphereTexture = NULL;
    m_dwObjectContext = 1;
    m_wMoonPhase = 15;
    m_dwFogColor = 0;
    m_pShadowMapTexture = NULL;
    m_pfnBindControl = NULL;

    const D3DXVECTOR3 vZero(0.0f, 0.0f, 0.0f);
    m_vSunColor = vZero;
    m_vSkyTopColor = vZero;
    m_vLightDiffuse = vZero;
    m_vLightAmbient = vZero;
    m_vSunGlowColor = vZero;
    m_vTerrainColor = vZero;
    m_fSunGlowSize = 0.0f;
    m_fFogStart = 0.0f;
    m_fFogEnd = 0.0f;
    m_fSkyGradient = 1.0f;
    m_vFogColor = vZero;
    m_fStarIntensity = -1.0f;

    // The texture-coordinate scales (xy) 1, 0.5, 0.25, 2 and 4; the last three matrices stay 0.
    memset(m_amatTextureScale, 0, sizeof(m_amatTextureScale));
    static const float s_afTextureScale[5] = { 1.0f, 0.5f, 0.25f, 2.0f, 4.0f };
    for ( int i = 0; i < 5; ++i )
    {
        m_amatTextureScale[i]._11 = s_afTextureScale[i];
        m_amatTextureScale[i]._22 = s_afTextureScale[i];
    }

    // The drawing order of a block's 17x17 vertex grid: the top and bottom rows, the left and right
    // columns, then the inner vertices; s_awGridVertexRemap maps a vertex to its place in that order.
    LVector<WORD>::Type vecOrder;
    for ( WORD wColumn = 0; wColumn <= 16; ++wColumn )
        vecOrder.push_back(wColumn);
    for ( WORD wColumn = 0; wColumn <= 16; ++wColumn )
        vecOrder.push_back(272 + wColumn);
    for ( WORD wRow = 1; wRow < 16; ++wRow )
        vecOrder.push_back(17 * wRow);
    for ( WORD wRow = 1; wRow < 16; ++wRow )
        vecOrder.push_back(17 * wRow + 16);
    for ( WORD wRow = 1; wRow < 16; ++wRow )
        for ( WORD wColumn = 1; wColumn < 16; ++wColumn )
            vecOrder.push_back(17 * wRow + wColumn);
    for ( WORD wPlace = 0; wPlace < 17 * 17; ++wPlace )
        s_awGridVertexRemap[vecOrder[wPlace]] = wPlace;

    // The default gamma ramp: linear.
    for ( int i = 0; i < 256; ++i )
    {
        WORD wValue = (WORD)(int)((double)i / 255.0 * 65535.0);
        m_gammaRamp.red[i] = wValue;
        m_gammaRamp.green[i] = wValue;
        m_gammaRamp.blue[i] = wValue;
    }

    m_pSkyVertexDeclaration = NULL;
    m_pTerrainModulationDeclaration = NULL;
    m_pTerrainLightingDeclaration = NULL;

    s_sunFlareFade.Reset(0.0f, 0.1f);
    s_vDirection1944 = D3DXVECTOR3(-5.0f, -1.0f, 0.0f);
    D3DXVec3Normalize(&s_vDirection1944, &s_vDirection1944);
    s_vDirection9510 = D3DXVECTOR3(-1.0f, -1.0f, 0.0f);
    D3DXVec3Normalize(&s_vDirection9510, &s_vDirection9510);

    m_adwOption[OPTION_GLOW] = 1;
    m_byGlowBlurStep = 13;
    m_byGlowBrightness = 0x80;
    m_byGlowThreshold = 40;
    m_byGlowAlpha = 0xC6;
    m_byGlowBlendFactor = 0xC0;
    static const DWORD s_adwGlowBlurAlpha[5] = { 0x50000000, 0x46000000, 0x32000000, 0x28000000, 0x14000000 };
    for ( int i = 0; i < 10; ++i )
        m_adwGlowBlurAlpha[i / 5][i % 5] = s_adwGlowBlurAlpha[i % 5];
}

// 0xA30320: the scratch buffers; the members' destructors do the rest (the hash maps, vectors and
// lists, the atmosphere, the pools, the caches without their release callbacks, the clock).
SWorld::~SWorld()
{
    free(m_ppSortedBlocks); // operator new (malloc) in the constructor
    free(m_apVisibleBlockBuffer[0]);
    free(m_apVisibleBlockBuffer[1]);
    free(m_ppReflectionBlocks);
}

// slot 2 (0xA30260)
WORD* SWorld::GetCurrentRegion(WORD* pwRegionOut)
{
    *pwRegionOut = m_wCurrentRegion;
    return pwRegionOut;
}

// slot 3 (0x9F6690)
bool SWorld::SetCurrentInterior(int nInteriorIndex)
{
    m_nCurrentInterior = nInteriorIndex;
    return true;
}

namespace
{
    // The sun circles the origin at this distance (UpdateWorld).
    const float kSunDistance = 20000.0f;
    // A day of m_fTimeOfDay lasts 2000 seconds of frame time (OPTION_DAY_CYCLE).
    const float kDayPerSecond = 0.0005f;
    // The moon phases (m_wMoonPhase counts the days).
    const WORD  kMoonPhaseCount = 30;
    // The fade ranges of UpdateWorld: the near objects and the detail entries fade within 480 units
    // (the entries compare the squared distance, 480 * 480); the objects up to 480 short of the object
    // view distance.
    const float kNearFadeRange = 480.0f;
    // The nine nearest sorted blocks also fade their near objects and their detail entries.
    const int   kNearFadeBlocks = 9;

    // One map object of the frame (UpdateWorld): its fade by its distance from the eye (the model's
    // opacity while it changes), the model animated while the fade shows it, the generation stamped.
    void UpdateObjectFade(SIsBig* pObject, const D3DXVECTOR3& vEye, float fRange, DWORD dwGeneration)
    {
        D3DXVECTOR3 vDelta = vEye - pObject->vWorldPosition;
        float fDistance = (float)sqrt(vDelta.y * vDelta.y + vDelta.x * vDelta.x + vDelta.z * vDelta.z);
        if ( pObject->fade.UpdateRadiusAdjustedFade(fDistance, fRange) )
            pObject->pResource->SetPackedOpacity((BYTE)(int)pObject->fade.fAlpha);
        if ( pObject->fade.byState != SMapObjectFade::STATE_HIDDEN )
            pObject->pResource->Update((int)g_dwElapsedTime, 1, 0.0f);
        pObject->fade.dwGeneration = dwGeneration;
    }

    // The objects of a vector not yet updated in this generation (with a model; bSkipLarge: not the
    // large ones, their regions update them).
    void UpdateObjectFades(LVector<SIsBig*>::Type& vecObjects, const D3DXVECTOR3& vEye, float fRange,
                           DWORD dwGeneration, BOOL bSkipLarge)
    {
        for ( LVector<SIsBig*>::Type::iterator it = vecObjects.begin(); it != vecObjects.end(); ++it )
        {
            SIsBig* pObject = *it;
            if ( !pObject->pResource || pObject->fade.dwGeneration == dwGeneration )
                continue;
            if ( bSkipLarge && (pObject->record.byNameFlags & SMapObjectRecord::NAME_LARGE) )
                continue;
            UpdateObjectFade(pObject, vEye, fRange, dwGeneration);
        }
    }
}

// slot 4 (0xA2CF60; CGWorld every frame, the title screen): the decals' time, the camera, the time of
// day (the moon phase, the night flag of the global object, the sun and the light direction, the
// texture rotation), then by the current region: a field region collects its visible blocks around the
// camera's focus; a dungeon region shows the field around the current interior's entrance (the camera
// moved into the field, the field region entered for the collection, then left again) or, without
// one, releases the visible blocks. Then the environment and, in a new generation, the fades of the
// regions' large objects and of the sorted blocks' objects (the nine nearest: the near objects and the
// detail entries too). The original returns the last loop counter; callers drop it.
int SWorld::UpdateWorld(SGFXCamera* pCamera)
{
    // The decals' time runs out: the texture released, the decal back to the pool.
    for ( LList<SDecalObj2*>::Type::iterator it = m_listDecals.begin(); it != m_listDecals.end(); )
    {
        SDecalObj2* pDecal = *it;
        pDecal->nTimeLeft -= (int)g_dwElapsedTime;
        if ( pDecal->nTimeLeft > 0 )
        {
            ++it;
            continue;
        }
        m_pfnReleaseTexture(*pDecal->pstrTexture);
        m_decalObjectPool.Delete(pDecal);
        it = m_listDecals.erase(it);
    }

    pCamera->UpdateMatrices(TRUE);
    const D3DXVECTOR3& vDirection = pCamera->vDirection;
    if ( (float)sqrt(vDirection.y * vDirection.y + vDirection.x * vDirection.x + vDirection.z * vDirection.z) < 0.1f )
        pCamera->UpdateMatrices(TRUE);
    m_vFocusPosition = pCamera->vLookAt;

    // The time of day; a new day advances the moon.
    if ( m_adwOption[OPTION_DAY_CYCLE] )
        m_fTimeOfDay = g_fElapsedTime * kDayPerSecond + m_fTimeOfDay;
    if ( m_fTimeOfDay >= 1.0f )
    {
        ++m_wMoonPhase;
        m_fTimeOfDay = 0.0f;
        if ( (short)m_wMoonPhase >= (short)kMoonPhaseCount )
            m_wMoonPhase = 0;
    }
    m_fSolarTime = (m_fTimeOfDay < 0.25f) ? m_fTimeOfDay + 0.75f : m_fTimeOfDay - 0.25f;
    g_GlobalObj.SetOption1A8(m_fSolarTime > 0.5f ? 1 : 0);
    ++m_nUpdateCount;

    // The sun on its circle; deep in the night the light comes from the other side (the moon).
    float fSunAngle = (m_fTimeOfDay - 0.25f) * 6.2831855f;
    m_vSunPosition = D3DXVECTOR3((float)cos(fSunAngle) * kSunDistance, (float)sin(fSunAngle) * kSunDistance, 0.0f);
    if ( m_fSolarTime > 0.0f && m_fSolarTime > 0.525f && m_fSolarTime < 0.975f )
        m_vLightDirection = -m_vSunPosition;
    else
        m_vLightDirection = m_vSunPosition;
    D3DXVec3Normalize(&m_vLightDirection, &m_vLightDirection);     // 0x410CD0

    float fRotation = g_pMainFrame->m_FrameTimer.m_fTotalTime * 0.5f * 9.0f;
    float fCos = (float)cos(fRotation) * 0.04f;
    float fSin = (float)sin(fRotation);
    m_matTextureRotation._11 = fCos;
    m_matTextureRotation._12 = -0.04f * fSin;
    m_matTextureRotation._21 = fSin * 0.04f;
    m_matTextureRotation._22 = fCos;

    if ( (short)m_wCurrentRegion >= 0 )
    {
        m_camera2 = *pCamera;
        m_vEyePosition = m_camera2.vEye;
        CollectVisibleWorldBlocks(m_vFocusPosition.x, m_vFocusPosition.y, m_vFocusPosition.z);
        UpdateEnvironment();
    }
    else
    {
        m_camera = *pCamera;
        m_apFrustum[FRUSTUM_DUNGEON]->UpdateFromMatrices(&m_camera.matProj, &m_camera.matView, m_fViewDistance);
        IDungeon* pNav = static_cast<IDungeon*>(g_pRegionManager->GetRegionNav(m_wCurrentRegion));
        const SDungeonEnterPos* pEnterPos = pNav->GetBlockEnterPos(m_nCurrentInterior);
        if ( pEnterPos )
        {
            // The field outside the interior's entrance: the focus point carried from the block's
            // space into the entrance's field place.
            WORD wDungeonRegion = m_wCurrentRegion;
            m_camera2 = m_camera;
            Vector3 vFocus;
            Vector3 vLookAt = { m_camera2.vLookAt.x, m_camera2.vLookAt.y, m_camera2.vLookAt.z };
            Vector3::TransformCoord(&vFocus, &vLookAt, pNav->GetBlockInvWorld(m_nCurrentInterior));    // 0x410C30
            vLookAt = vFocus;
            Vector3::TransformCoord(&vFocus, &vLookAt, &pEnterPos->matWorld);
            m_camera2.vLookAt = D3DXVECTOR3(vFocus.x, vFocus.y, vFocus.z);
            m_camera2.UpdateMatrices(TRUE);
            SetCurrentRegion(pEnterPos->wRegionID);
            CollectVisibleWorldBlocks(m_camera2.vLookAt.x, m_camera2.vLookAt.y, m_camera2.vLookAt.z);
            UpdateEnvironment();
            SetCurrentRegion(wDungeonRegion);
        }
        else
        {
            for ( int i = 0; i < m_nVisibleBlocks; ++i )
            {
                if ( m_ppVisibleBlocks[i] )
                    m_blockCache.Release(m_ppVisibleBlocks[i]->dwKey);
            }
            m_vEyePosition = m_camera.vEye;
            m_nVisibleBlocks = 0;
            m_nSortedBlocks = 0;
            UpdateEnvironment();
        }
    }

    // A new generation: the fades and the animations of the objects around.
    DWORD dwGeneration = ++m_nTextureLodGeneration;
    typedef fast_set<DWORD>::SNode RegionNode;
    for ( RegionNode* pNode = s_setSortedRegions.First(); pNode != s_setSortedRegions.End();
          pNode = fast_set<DWORD>::Next(pNode) )
    {
        SRegionCache* pRegion = reinterpret_cast<SRegionCache*>(pNode->key);
        for ( LHashMap<DWORD, SIsBig*>::Type::iterator it = pRegion->mapLargeObjects.begin();
              it != pRegion->mapLargeObjects.end(); ++it )
        {
            SIsBig* pObject = it->second;
            if ( pObject->pResource && pObject->fade.dwGeneration != dwGeneration )
            {
                pObject->fade.dwGeneration = dwGeneration;
                pObject->pResource->Update((int)g_dwElapsedTime, 1, 0.0f);
            }
        }
    }

    int nBlock;
    for ( nBlock = m_nObjectBlocks - 1; nBlock >= 0; --nBlock )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[nBlock];
        if ( !pBlock->bHorizonTested )
            continue;
        SRegionCell* pCell = pBlock->pCell;
        if ( nBlock < kNearFadeBlocks )
        {
            UpdateObjectFades(pCell->vecNearObjects, m_vEyePosition, kNearFadeRange, dwGeneration, FALSE);
            for ( LVector<SBlockDetailEntry>::Type::iterator it = pBlock->vecDetail.begin();
                  it != pBlock->vecDetail.end(); ++it )
            {
                D3DXVECTOR3 vDelta = m_vEyePosition - it->vPosition;
                float fDistance2 = vDelta.y * vDelta.y + vDelta.x * vDelta.x + vDelta.z * vDelta.z;
                // The squared distance against the squared range (the fade's radius is not used).
                if ( it->fade.UpdateDistanceFade(fDistance2, kNearFadeRange * kNearFadeRange) )
                    it->dwAlpha = (BYTE)(int)it->fade.fAlpha;
                it->fade.dwGeneration = dwGeneration;
            }
        }
        UpdateObjectFades(pCell->vecObjects, m_vEyePosition, s_fObjectViewDistance - kNearFadeRange, dwGeneration, TRUE);
    }
    return nBlock;
}

namespace
{
    // The environment of one frame as UpdateEnvironment builds it (in the order of SWorld's members
    // +0x682F .. +0x68CB).
    struct SEnvironmentSample
    {
        D3DXVECTOR3 vSunColor;
        D3DXVECTOR3 vSkyTopColor;
        D3DXVECTOR3 vLightDiffuse;
        D3DXVECTOR3 vLightAmbient;
        D3DXVECTOR3 vSunGlowColor;
        D3DXVECTOR3 vTerrainColor;
        D3DXVECTOR3 vSkyHorizonColor;
        D3DXVECTOR3 vTerrainColor2;
        D3DXVECTOR3 vObjectColor;
        float       fSunGlowSize;
        float       fSkyGradient;
        D3DXVECTOR3 vFogColor;
        float       fFogStart;
        float       fFogEnd;
        float       fCloudAlpha;
        float       fStarIntensity;
    };

    D3DXVECTOR3 SampleColor(SCameraVecTrack& track, float fTime)
    {
        const float* pfValue = track.Evaluate(fTime);
        return D3DXVECTOR3(pfValue[0], pfValue[1], pfValue[2]);
    }

    float SampleScalar(SCameraScalarTrack& track, float fTime)
    {
        return *track.Evaluate(fTime);
    }

    float ClampFloat(float fValue, float fMin, float fMax)
    {
        if ( fValue < fMin )
            return fMin;
        if ( fValue > fMax )
            return fMax;
        return fValue;
    }

    void ClampColor(D3DXVECTOR3* pColor)
    {
        pColor->x = ClampFloat(pColor->x, 0.0f, 1.0f);
        pColor->y = ClampFloat(pColor->y, 0.0f, 1.0f);
        pColor->z = ClampFloat(pColor->z, 0.0f, 1.0f);
    }

    // 0x9F6C10 (index ConvertColorToAverageGray; free): every channel the mean of the three.
    void ConvertColorToAverageGray(D3DXVECTOR3* pColor)
    {
        float fGray = (pColor->x + pColor->y + pColor->z) / 3.0f;
        pColor->z = fGray;
        pColor->y = fGray;
        pColor->x = fGray;
    }

    // 0x9F6C40 (index AddAndClampColorChannels; free): fDelta added to every channel, each clamped to
    // 0 .. 1.
    void AddAndClampColorChannels(D3DXVECTOR3* pColor, float fDelta)
    {
        pColor->x = pColor->x + fDelta;
        pColor->y = pColor->y + fDelta;
        pColor->z = fDelta + pColor->z;
        ClampColor(pColor);
    }

    // The member moved the fraction fStep of the way to the sampled value.
    void EaseTowards(D3DXVECTOR3* pCurrent, const D3DXVECTOR3& vTarget, float fStep)
    {
        *pCurrent = (vTarget - *pCurrent) * fStep + *pCurrent;
    }
    void EaseTowards(float* pfCurrent, float fTarget, float fStep)
    {
        *pfCurrent = (fTarget - *pfCurrent) * fStep + *pfCurrent;
    }

    // A colour of the device light / material (alpha 0).
    D3DCOLORVALUE ToColorValue(const D3DXVECTOR3& vColor, float fScale)
    {
        D3DCOLORVALUE color = { vColor.x * fScale, vColor.y * fScale, vColor.z * fScale, 0.0f };
        return color;
    }

    void HalveColorValue(D3DCOLORVALUE* pColor)
    {
        pColor->r = pColor->r * 0.5f;
        pColor->g = pColor->g * 0.5f;
        pColor->b = pColor->b * 0.5f;
    }

    // The built-in environment of OPTION_FIXED_ENVIRONMENT (byte colours / 255).
    D3DXVECTOR3 ByteColor(int nRed, int nGreen, int nBlue)
    {
        return D3DXVECTOR3(nRed / 255.0f, nGreen / 255.0f, nBlue / 255.0f);
    }
}

// 0xA1BAF0: the light 0 reset to an empty directional light; the environment of the nearest sorted
// block (its record by the block's environment id; none: m_pEnvironment NULL and nothing more). Its
// tracks are sampled at m_fTimeOfDay (OPTION_FIXED_ENVIRONMENT: built-in colours instead; terrain
// detail 2 / 3: grey skies, darker light and terrain, no clouds / stars), then taken over at once (the
// first frame, or without OPTION_ENVIRONMENT_BLEND) or eased towards (half of the frame's seconds of
// the way), the colours clamped to 0 .. 1. The device light 0 (diffuse / ambient scaled, halved under
// water) is set and disabled, the material set, the stars told.
void SWorld::UpdateEnvironment()
{
    memset(&m_light, 0, sizeof(m_light));
    float fTime = m_fTimeOfDay;
    m_light.Type = D3DLIGHT_DIRECTIONAL;
    SBlockCache* pNearestBlock = m_ppSortedBlocks[0];
    if ( !pNearestBlock )
    {
        m_pEnvironment = NULL;
        return;
    }
    LHashMap<WORD, SEnvironmentRecord*>::Type::iterator itRecord =
        m_named67EA.m_map.find(pNearestBlock->mapData.wEnvironmentId);
    if ( itRecord == m_named67EA.m_map.end() )
    {
        m_pEnvironment = NULL;
        return;
    }
    m_pEnvironment = itRecord->second;
    SEnvironmentRecord* pRecord = m_pEnvironment;

    SEnvironmentSample sample;
    sample.vSunColor        = SampleColor(pRecord->trackSunColor, fTime);
    sample.vSkyTopColor     = SampleColor(pRecord->trackSkyTopColor, fTime);
    sample.vLightDiffuse    = SampleColor(pRecord->trackLightDiffuse, fTime);
    sample.vLightAmbient    = SampleColor(pRecord->trackLightAmbient, fTime);
    sample.vSunGlowColor    = SampleColor(pRecord->trackSunGlowColor, fTime);
    sample.vTerrainColor    = SampleColor(pRecord->trackTerrainColor, fTime);
    sample.vTerrainColor2   = SampleColor(pRecord->trackTerrainColor2, fTime);
    sample.vFogColor        = SampleColor(pRecord->trackFogColor, fTime);
    sample.vSkyHorizonColor = SampleColor(pRecord->trackSkyHorizonColor, fTime);
    sample.vObjectColor     = SampleColor(pRecord->trackObjectColor, fTime);
    sample.fSunGlowSize     = (SampleScalar(pRecord->trackSunGlowSize, fTime) + 1.0f) * 0.5f;
    sample.fSkyGradient     = SampleScalar(pRecord->trackSkyGradient, fTime);
    sample.fFogStart        = SampleScalar(pRecord->trackFogStart, fTime) * s_fObjectViewDistance;
    sample.fFogEnd          = SampleScalar(pRecord->trackFogEnd, fTime) * s_fObjectViewDistance;
    sample.fCloudAlpha      = (SampleScalar(pRecord->trackCloudAlpha, fTime) + 1.0f) * 0.5f;
    sample.fStarIntensity   = SampleScalar(pRecord->trackStarIntensity, fTime);
    sample.fSkyGradient     = 2.0f - (ClampFloat(sample.fSkyGradient, -1.0f, 1.0f) + 1.0f);

    if ( m_adwOption[OPTION_FIXED_ENVIRONMENT] == 1 )
    {
        sample.vSkyTopColor     = ByteColor(46, 75, 156);
        sample.vSkyHorizonColor = ByteColor(105, 76, 138);
        sample.vFogColor        = ByteColor(11, 9, 12);
        sample.vSunColor        = D3DXVECTOR3(1.0f, 1.0f, 1.0f);
        sample.vSunGlowColor    = ByteColor(104, 66, 115);
        sample.vLightDiffuse    = ByteColor(128, 49, 62);
        sample.vLightAmbient    = ByteColor(117, 101, 120);
        sample.vTerrainColor    = ByteColor(134, 139, 86);
        sample.vTerrainColor2   = ByteColor(1, 1, 1);
        sample.vObjectColor     = ByteColor(88, 151, 192);
        sample.fSunGlowSize     = 0.695f;
        sample.fSkyGradient     = 1.0f;
        sample.fFogStart        = -0.2f * s_fObjectViewDistance;
        sample.fFogEnd          = s_fObjectViewDistance;
        sample.fCloudAlpha      = 1.0f;
        sample.fStarIntensity   = -1.0f;
    }
    else if ( m_adwOption[OPTION_TERRAIN_DETAIL] == 2 || m_adwOption[OPTION_TERRAIN_DETAIL] == 3 )
    {
        ConvertColorToAverageGray(&sample.vSkyTopColor);
        ConvertColorToAverageGray(&sample.vFogColor);
        sample.fSkyGradient     = 1.0f;
        sample.vSunGlowColor    = sample.vSkyTopColor;
        sample.vSkyHorizonColor = sample.vFogColor;
        AddAndClampColorChannels(&sample.vLightDiffuse, -0.2f);
        AddAndClampColorChannels(&sample.vTerrainColor, -0.2f);
        sample.fFogStart        = sample.fFogStart * 0.5f;
        sample.fStarIntensity   = -1.0f;
        sample.fCloudAlpha      = 0.0f;
        sample.fSunGlowSize     = 0.0f;
    }

    if ( !m_adwOption[OPTION_ENVIRONMENT_BLEND] || m_b238C )
    {
        m_vSunColor        = sample.vSunColor;
        m_vSkyTopColor     = sample.vSkyTopColor;
        m_vLightDiffuse    = sample.vLightDiffuse;
        m_vLightAmbient    = sample.vLightAmbient;
        m_vSunGlowColor    = sample.vSunGlowColor;
        m_vTerrainColor    = sample.vTerrainColor;
        m_vSkyHorizonColor = sample.vSkyHorizonColor;
        m_vTerrainColor2   = sample.vTerrainColor2;
        m_vObjectColor     = sample.vObjectColor;
        m_fSunGlowSize     = sample.fSunGlowSize;
        m_fSkyGradient     = sample.fSkyGradient;
        m_vFogColor        = sample.vFogColor;
        m_fFogStart        = sample.fFogStart;
        m_fFogEnd          = sample.fFogEnd;
        m_fCloudAlpha      = sample.fCloudAlpha;
        m_fStarIntensity   = sample.fStarIntensity;
        m_b238C = 0;
    }
    else
    {
        float fStep = g_fElapsedTime * 0.5f;
        if ( fStep > 1.0f )
            fStep = 1.0f;
        EaseTowards(&m_vSunColor, sample.vSunColor, fStep);
        EaseTowards(&m_vSkyTopColor, sample.vSkyTopColor, fStep);
        EaseTowards(&m_vLightDiffuse, sample.vLightDiffuse, fStep);
        EaseTowards(&m_vLightAmbient, sample.vLightAmbient, fStep);
        EaseTowards(&m_vSunGlowColor, sample.vSunGlowColor, fStep);
        EaseTowards(&m_vTerrainColor, sample.vTerrainColor, fStep);
        EaseTowards(&m_vTerrainColor2, sample.vTerrainColor2, fStep);
        EaseTowards(&m_vFogColor, sample.vFogColor, fStep);
        EaseTowards(&m_vSkyHorizonColor, sample.vSkyHorizonColor, fStep);
        EaseTowards(&m_vObjectColor, sample.vObjectColor, fStep);
        EaseTowards(&m_fSunGlowSize, sample.fSunGlowSize, fStep);
        EaseTowards(&m_fSkyGradient, sample.fSkyGradient, fStep);
        EaseTowards(&m_fFogStart, sample.fFogStart, fStep);
        EaseTowards(&m_fFogEnd, sample.fFogEnd, fStep);
        EaseTowards(&m_fCloudAlpha, sample.fCloudAlpha, fStep);
        EaseTowards(&m_fStarIntensity, sample.fStarIntensity, fStep);
    }

    m_fCloudAlpha = ClampFloat(m_fCloudAlpha, 0.0f, 1.0f);
    ClampColor(&m_vSunColor);
    ClampColor(&m_vSkyTopColor);
    ClampColor(&m_vLightDiffuse);
    ClampColor(&m_vLightAmbient);
    ClampColor(&m_vSunGlowColor);
    ClampColor(&m_vTerrainColor);
    ClampColor(&m_vTerrainColor2);
    ClampColor(&m_vFogColor);
    ClampColor(&m_vSkyHorizonColor);
    ClampColor(&m_vObjectColor);
    m_vFogColorSqrt = D3DXVECTOR3((float)sqrt(m_vFogColor.x), (float)sqrt(m_vFogColor.y), (float)sqrt(m_vFogColor.z));

    // The device light 0: the sampled diffuse / ambient scaled (halved with the eye under water), white
    // specular, the fixed direction. (The original then switches on the type it has just set: the
    // point / spot cases, placing the light at the sun, are never taken.)
    m_fLightScale = m_adwOption[OPTION_GLOW] ? 0.8f : 0.6f;
    m_light.Diffuse = ToColorValue(m_vLightDiffuse, m_fLightScale);
    m_light.Specular.r = 1.0f;
    m_light.Specular.g = 1.0f;
    m_light.Specular.b = 1.0f;
    m_light.Ambient = ToColorValue(m_vLightAmbient, m_fLightScale);
    m_light.Range = 1000000.0f;
    if ( m_bEyeBelowWater )
    {
        HalveColorValue(&m_light.Diffuse);
        HalveColorValue(&m_light.Ambient);
    }
    m_light.Direction = s_vDirection1944;
    g_RStateMgr.m_pDevice->SetLight(0, &m_light);
    // The render-state cache's light enable, inlined: light 0 off.
    if ( g_RStateMgr.m_adwLightEnable[0] )
    {
        g_RStateMgr.m_adwLightEnable[0] = FALSE;
        g_RStateMgr.m_pDevice->LightEnable(0, FALSE);
    }

    D3DMATERIAL9 material;
    memset(&material, 0, sizeof(material));
    material.Diffuse = ToColorValue(m_vLightDiffuse, 1.0f);
    material.Ambient = ToColorValue(m_vLightAmbient, 1.0f);
    material.Specular.r = 1.0f;
    material.Specular.g = 1.0f;
    material.Specular.b = 1.0f;
    material.Emissive = ToColorValue(m_vSkyTopColor, 1.0f);
    g_RStateMgr.m_pDevice->SetMaterial(&material);
    m_atmosphere.SetStarIntensity(m_fStarIntensity);
}

// 0xA19160 (DrawOutdoorWorld 0xA24E30 / DrawWorldScene 0xA26F60, F5): lighting on, no blending, stage 0
// the texture modulated by the current colour (alpha the texture's), stage 1 off; the light 0 gets the
// environment's ambient (unscaled) and the fixed direction s_vDirection9510, is set on the device and
// handed to the object renderer as its directional light.
void SWorld::ApplyWorldLight()
{
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

    m_light.Ambient.r = m_vLightAmbient.x;
    m_light.Ambient.g = m_vLightAmbient.y;
    m_light.Ambient.b = m_vLightAmbient.z;
    m_light.Direction = s_vDirection9510;
    g_RStateMgr.m_pDevice->SetLight(0, &m_light);
    IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();   // 0xBBDA90
    pRenderer->SetDirectionalLight(&m_light);
}

// --- F4: the terrain and water draws -----------------------------------------------------------------

namespace
{
    // The options the terrain and water draws read.
    enum
    {
        OPTION_TERRAIN              = 19,   // the terrain passes
        OPTION_WATER_SURFACE        = 52,   // the water quads
        OPTION_TERRAIN_MODULATION   = 56,   // the region-texture pass
    };

    // A float render / sampler state value.
    DWORD FloatBits(float fValue)
    {
        DWORD dwBits;
        memcpy(&dwBits, &fValue, sizeof(dwBits));
        return dwBits;
    }

    // 0x9F6520 (inlined accessor, index GetNegativeHalfFloatBits): the mip LOD bias of the terrain
    // lighting pass, -0.5.
    DWORD GetTerrainMipLodBias()
    {
        return FloatBits(-0.5f);
    }

    // A colour channel as the original packs it: scaled, through a 64-bit integer, cut to a byte.
    BYTE ColorChannel(float fValue, double dScale)
    {
        return (BYTE)(__int64)(fValue * dScale);
    }
    D3DCOLOR ScaledColor(BYTE byAlpha, const D3DXVECTOR3& vColor, double dScale)
    {
        return D3DCOLOR_ARGB(byAlpha, ColorChannel(vColor.x, dScale), ColorChannel(vColor.y, dScale),
                             ColorChannel(vColor.z, dScale));
    }

    // 0x00EC55AC: the texture coordinates of a quad's corners (u, v) x 4 (shared with the sun / moon /
    // flare draws, F5).
    const float s_afQuadTexCoord[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };

    // A water quad vertex of the surface seen from above (D3DFVF_XYZ | D3DFVF_TEX3, 28-byte stride:
    // the third coordinate set is never sampled).
    struct SWaterVertex
    {
        D3DXVECTOR3 vPosition;
        float       fU0;
        float       fV0;
        float       fU1;
        float       fV1;
    };
    C_ASSERT(sizeof(SWaterVertex) == 28);

    // A position and one texture coordinate (D3DFVF_XYZ | D3DFVF_TEX1): the water seen from below,
    // the grid overlay's quads.
    struct STexturedVertex
    {
        D3DXVECTOR3 vPosition;
        float       fU;
        float       fV;
    };
    C_ASSERT(sizeof(STexturedVertex) == 20);

    // A block's grid: 17 x 17 vertices, 16 x 16 tile cells of 20 units.
    const int   kGridVertices = SBlockMapData::kVerticesPerSide;
    const int   kGridTiles    = SBlockMapData::kTilesPerSide;
    const float kGridTileSize = 20.0f;

    // The minimum height spread of a tile cell the slope overlay shows.
    const float kSteepCellSpread = 34.639999f;
}

// 0xA18740
void SWorld::BeginTerrainLighting()
{
    g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0xFF, m_vTerrainColor, 255.0));
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, FloatBits(0.0f));
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, GetTerrainMipLodBias());

    // The streams come from the vertex declaration: the FVF cache is cleared, then left unknown.
    g_RStateMgr.SetFVF(0);
    g_RStateMgr.m_dwFVF = CRStateMgr::kInvalidState;
    g_RStateMgr.m_pDevice->SetVertexDeclaration(m_pTerrainLightingDeclaration);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);

    // The light 0: the terrain colour as the ambient, the fixed direction.
    m_light.Ambient.r = m_vTerrainColor.x;
    m_light.Ambient.g = m_vTerrainColor.y;
    m_light.Ambient.b = m_vTerrainColor.z;
    m_light.Direction = s_vDirection1944;
    g_RStateMgr.m_pDevice->SetLight(0, &m_light);
}

// 0xA18B20
void SWorld::EndTerrainLighting()
{
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    g_RStateMgr.m_pDevice->SetStreamSource(1, NULL, 0, 0);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, GetTerrainMipLodBias());
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, FloatBits(0.0f));
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    g_RStateMgr.SetTexture(1, NULL);
}

// 0xA18D10
void SWorld::BeginTerrainModulation()
{
    g_RStateMgr.m_dwFVF = CRStateMgr::kInvalidState;
    g_RStateMgr.m_pDevice->SetVertexDeclaration(m_pTerrainModulationDeclaration);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0xFF, m_vTerrainColor2, 255.0));
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_ADD);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
}

// 0xA18F00
void SWorld::EndTerrainModulation()
{
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.m_pDevice->SetStreamSource(1, NULL, 0, 0);
    g_RStateMgr.m_pDevice->SetIndices(NULL);
    g_RStateMgr.m_pDevice->SetStreamSource(0, NULL, 0, 0);
    g_RStateMgr.SetTexture(0, NULL);
    g_RStateMgr.SetFVF(D3DFVF_XYZ);
}

// 0xA19020
void SWorld::BeginTerrainColorPass()
{
    g_RStateMgr.SetTexture(0, NULL);
    g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_RStateMgr.SetFVF(SBlockGridVertex::FVF);
    g_RStateMgr.m_pDevice->SetIndices(m_apIndexBuffer[3]->GetIndexBuffer());
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, m_dwFogColor);
}

// 0xA19120
void SWorld::EndTerrainColorPass()
{
    g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, TRUE);
    g_RStateMgr.m_pDevice->SetIndices(NULL);
    g_RStateMgr.m_pDevice->SetStreamSource(0, NULL, 0, 0);
}

// 0xA1FDB0
void SWorld::RenderTerrainPasses()
{
    if ( !m_adwOption[OPTION_TERRAIN] )
        return;

    if ( m_bTerrainEnabled )
    {
        // The lighting pass: per block its layer's index buffer and alpha atlas (stage 0), per tile
        // batch the tile texture (stage 1) at its texture scale, through the tile's atlas coordinates
        // (stream 1).
        BeginTerrainLighting();
        g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        IDirect3DTexture9* pBoundTileTexture = NULL;
        int nBoundTextureScale = -1;
        for ( int i = 0; i < m_nTerrainBlocks; ++i )
        {
            SBlockCache* pBlock = m_ppSortedBlocks[i];
            if ( !pBlock->bHorizonTested || (pBlock->mapData.byFlags & SBlockMapData::FLAG_NO_TERRAIN) )
                continue;
            m_matTerrainWorld._41 = pBlock->vPosition.x;
            m_matTerrainWorld._42 = pBlock->vPosition.y;
            m_matTerrainWorld._43 = pBlock->vPosition.z;
            g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
            g_RStateMgr.m_pDevice->SetStreamSource(0, pBlock->pVertexBuffer->GetVertexBuffer(), 0,
                                                   sizeof(SBlockGridVertex));
            BYTE byLayer = pBlock->byLayer;
            SLOD* pLayer = pBlock->apLayer[byLayer];
            g_RStateMgr.m_pDevice->SetIndices(pLayer->pIndexBuffer->GetIndexBuffer());
            g_RStateMgr.SetTexture(0, pLayer->pAlphaAtlas);
            for ( int nTile = 0; nTile < pLayer->nTiles; ++nTile )
            {
                const STerrainTileBatch& batch = pLayer->aTile[nTile];
                IDirect3DTexture9* pTileTexture = m_apTerrainTexture[batch.wTexture & STerrainTileBatch::TILE_MASK];
                if ( pBoundTileTexture != pTileTexture )
                {
                    pBoundTileTexture = pTileTexture;
                    g_RStateMgr.SetTexture(1, pTileTexture);
                }
                IVBStatic* pTexCoords = m_apTileTexCoordBuffer[byLayer][pLayer->byAtlasLayout][nTile];
                g_RStateMgr.m_pDevice->SetStreamSource(1, pTexCoords->GetVertexBuffer(), 0, sizeof(STileTexCoordVertex));
                int nTextureScale = batch.wTexture >> STerrainTileBatch::TEXTURE_SCALE_SHIFT;
                if ( nBoundTextureScale != nTextureScale )
                {
                    nBoundTextureScale = nTextureScale;
                    g_RStateMgr.m_pDevice->SetTransform(D3DTS_TEXTURE1, &m_amatTextureScale[nTextureScale]);
                }
                g_RStateMgr.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, kGridVertices * kGridVertices,
                                                 batch.wStartIndex, batch.wTriangleCount);
            }
        }
        g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        EndTerrainLighting();

        // The modulation pass: the region texture over the whole layer (option 56).
        if ( m_adwOption[OPTION_TERRAIN_MODULATION] )
        {
            BeginTerrainModulation();
            for ( int i = 0; i < m_nTerrainBlocks; ++i )
            {
                SBlockCache* pBlock = m_ppSortedBlocks[i];
                if ( !pBlock->bHorizonTested || (pBlock->mapData.byFlags & SBlockMapData::FLAG_NO_TERRAIN) )
                    continue;
                BYTE byLayer = pBlock->byLayer;
                g_RStateMgr.m_pDevice->SetIndices(m_apIndexBuffer[byLayer]->GetIndexBuffer());
                g_RStateMgr.m_pDevice->SetStreamSource(0, pBlock->pVertexBuffer->GetVertexBuffer(), 0,
                                                       sizeof(SBlockGridVertex));
                DWORD dwCellX = (pBlock->dwCellKey >> 8) & 0xFFF;
                DWORD dwCellZ = pBlock->dwCellKey >> 20;
                IVBStatic* pTexCoords = m_apCellTexCoordBuffer[dwCellZ][dwCellX];
                g_RStateMgr.m_pDevice->SetStreamSource(1, pTexCoords->GetVertexBuffer(), 0, sizeof(SCellTexCoordVertex));
                m_matTerrainWorld._41 = pBlock->vPosition.x;
                m_matTerrainWorld._42 = pBlock->vPosition.y;
                m_matTerrainWorld._43 = pBlock->vPosition.z;
                g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
                g_RStateMgr.SetTexture(0, pBlock->pRegion->texture.GetTexture());
                g_RStateMgr.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, kGridVertices * kGridVertices, 0,
                                                 m_anIndexTriangles[byLayer]);
            }
            EndTerrainModulation();
        }

        // The blocks beyond the terrain range: the coarsest grid in the fog colour.
        BeginTerrainColorPass();
        for ( int i = m_nTerrainBlocks; i < m_nSortedBlocks; ++i )
        {
            SBlockCache* pBlock = m_ppSortedBlocks[i];
            if ( !pBlock->bHorizonTested || (pBlock->mapData.byFlags & SBlockMapData::FLAG_NO_TERRAIN) )
                continue;
            m_matTerrainWorld._41 = pBlock->vPosition.x;
            m_matTerrainWorld._42 = pBlock->vPosition.y;
            m_matTerrainWorld._43 = pBlock->vPosition.z;
            g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
            g_RStateMgr.m_pDevice->SetStreamSource(0, pBlock->pVertexBuffer->GetVertexBuffer(), 0,
                                                   sizeof(SBlockGridVertex));
            g_RStateMgr.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, kGridVertices * kGridVertices, 0,
                                             m_anIndexTriangles[3]);
        }
        EndTerrainColorPass();
    }

    // The decals over the terrain: the world transform back to the identity, the texture modulated
    // by the decal's colour, blended, no depth test.
    D3DXMatrixIdentity(&m_matTerrainWorld);
    g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
    g_RStateMgr.SetFVF(SDecalVertex::FVF);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    for ( LList<SDecalObj2*>::Type::iterator itDecal = m_listDecals.begin(); itDecal != m_listDecals.end();
          ++itDecal )
    {
        SDecalObj2* pDecal = *itDecal;
        if ( pDecal->bLit )
        {
            pDecal->dwColor = (pDecal->dwColor & 0xFF000000)
                            | ((DWORD)ColorChannel(m_vLightAmbient.x, 255.0) << 16)
                            | ((DWORD)ColorChannel(m_vLightAmbient.y, 255.0) << 8)
                            | ColorChannel(m_vLightAmbient.z, 255.0);
        }
        // The alpha: falling over the last kFadeOutTime ms, rising over the first nFadeIn ms.
        DWORD dwAlpha = pDecal->dwColor >> 24;
        D3DCOLOR dwColor;
        if ( pDecal->nTimeLeft < SDecalObj2::kFadeOutTime )
        {
            dwColor = (pDecal->dwColor & 0xFFFFFF)
                    | (((DWORD)pDecal->nTimeLeft * dwAlpha / SDecalObj2::kFadeOutTime) << 24);
        }
        else
        {
            DWORD dwElapsed = (DWORD)(pDecal->nLifeTime - pDecal->nTimeLeft);
            if ( pDecal->nFadeIn && dwElapsed < pDecal->nFadeIn )
                dwColor = (pDecal->dwColor & 0xFFFFFF) | ((dwElapsed * dwAlpha / pDecal->nFadeIn) << 24);
            else
                dwColor = pDecal->dwColor;
        }
        g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, dwColor);
        g_RStateMgr.SetTexture(0, pDecal->pTexture);
        if ( pDecal->nTriangleCount )
        {
            g_RStateMgr.DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, pDecal->nVertexCount, pDecal->nTriangleCount,
                                               pDecal->awIndex, D3DFMT_INDEX16, pDecal->aVertex,
                                               sizeof(SDecalVertex));
        }
    }
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
}

// 0xA2DF70
void SWorld::DrawWaterSurfaces()
{
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

    if ( m_bWaterVisible )
    {
        g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
        DrawReflectionTexture(m_fWaterHeight);
        m_matTerrainWorld._41 = 0.0f;
        m_matTerrainWorld._42 = 0.0f;
        m_matTerrainWorld._43 = 0.0f;
        g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);

        // Stage 0 the water bump map perturbs stage 1, the reflection projected from the camera space
        // position.
        g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        g_RStateMgr.SetTexture(0, m_pWaterBumpTexture);
        g_RStateMgr.SetTexture(1, m_pReflectionTexture);
        g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        g_RStateMgr.SetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_RStateMgr.SetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_BUMPENVMAT00, FloatBits(m_matTextureRotation._11));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_BUMPENVMAT01, FloatBits(m_matTextureRotation._12));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_BUMPENVMAT10, FloatBits(m_matTextureRotation._21));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_BUMPENVMAT11, FloatBits(m_matTextureRotation._22));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_BUMPENVLSCALE, FloatBits(1.0f));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_BUMPENVLOFFSET, FloatBits(0.0f));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BUMPENVMAPLUMINANCE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION | 1);
        g_RStateMgr.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        g_RStateMgr.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        g_RStateMgr.SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        g_RStateMgr.SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        g_RStateMgr.SetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        g_RStateMgr.SetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        g_RStateMgr.SetRenderState(D3DRS_DITHERENABLE, TRUE);

        if ( m_adwOption[OPTION_WATER_SURFACE] )
        {
            // The camera-space projection of the reflection (its fourth column is left uninitialised
            // by the original; COUNT3 never reads it).
            D3DXMATRIX matProjection;
            memset(&matProjection, 0, sizeof(matProjection));
            matProjection._11 = 0.65f;
            matProjection._31 = 0.5f;
            matProjection._33 = 1.0f;
            const float kQuadSide = 320.0f;
            if ( !m_bEyeBelowWater )
            {
                matProjection._22 = 0.8f;
                matProjection._32 = -0.52f;
                g_RStateMgr.m_pDevice->SetTransform(D3DTS_TEXTURE1, &matProjection);
                g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0x8C, m_vObjectColor, 255.0));
                g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_CURRENT);
                g_RStateMgr.SetTextureStageState(3, D3DTSS_COLOROP, D3DTOP_DISABLE);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
                g_RStateMgr.SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX3);

                // The four corners: the quad's own coordinates, then the shared corner table.
                SWaterVertex aVertex[4];
                static const float s_afCornerU0[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
                static const float s_afCornerV0[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
                static const int s_anCornerTexCoord[4] = { 3, 0, 1, 2 };
                for ( int nCorner = 0; nCorner < 4; ++nCorner )
                {
                    aVertex[nCorner].fU0 = s_afCornerU0[nCorner];
                    aVertex[nCorner].fV0 = s_afCornerV0[nCorner];
                    aVertex[nCorner].fU1 = s_afQuadTexCoord[2 * s_anCornerTexCoord[nCorner]];
                    aVertex[nCorner].fV1 = s_afQuadTexCoord[2 * s_anCornerTexCoord[nCorner] + 1];
                }
                g_RStateMgr.SetTextureStageState(2, D3DTSS_TEXCOORDINDEX, 1);

                // Type 0: the reflection with the block's depth alpha (stage 2).
                for ( int i = 0; i < m_nObjectBlocks; ++i )
                {
                    SBlockCache* pBlock = m_ppSortedBlocks[i];
                    if ( pBlock->mapData.byWaterType != 0 || !pBlock->mapData.byWaterFlag )
                        continue;
                    float fHeight = pBlock->mapData.fWaterHeight;
                    float fX = pBlock->vPosition.x;
                    float fZ = pBlock->vPosition.z;
                    aVertex[0].vPosition = D3DXVECTOR3(fX, fHeight, fZ);
                    aVertex[1].vPosition = D3DXVECTOR3(fX, fHeight, fZ + kQuadSide);
                    aVertex[2].vPosition = D3DXVECTOR3(fX + kQuadSide, fHeight, fZ + kQuadSide);
                    aVertex[3].vPosition = D3DXVECTOR3(kQuadSide + fX, fHeight, fZ);
                    g_RStateMgr.SetTexture(2, pBlock->pAlphaTexture);
                    g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(SWaterVertex));
                }
                g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
                g_RStateMgr.SetTexture(2, NULL);
                g_RStateMgr.SetTextureStageState(2, D3DTSS_TEXCOORDINDEX, 2);

                // Type 1: the water texture blended over the reflection by a fixed alpha.
                g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, 0xC8000000);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDCURRENTALPHA);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TEXTURE);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX2);
                g_RStateMgr.SetTexture(1, m_pReflectionTexture);
                g_RStateMgr.SetTexture(0, m_pWaterTexture2);
                for ( int i = 0; i < m_nObjectBlocks; ++i )
                {
                    SBlockCache* pBlock = m_ppSortedBlocks[i];
                    if ( pBlock->mapData.byWaterType != 1 || !pBlock->mapData.byWaterFlag )
                        continue;
                    float fHeight = pBlock->mapData.fWaterHeight;
                    float fX = pBlock->vPosition.x;
                    float fZ = pBlock->vPosition.z;
                    aVertex[0].vPosition = D3DXVECTOR3(fX, fHeight, fZ);
                    aVertex[1].vPosition = D3DXVECTOR3(fX, fHeight, fZ + kQuadSide);
                    aVertex[2].vPosition = D3DXVECTOR3(fX + kQuadSide, fHeight, fZ + kQuadSide);
                    aVertex[3].vPosition = D3DXVECTOR3(fX + kQuadSide, fHeight, fZ);
                    g_RStateMgr.SetTexture(2, pBlock->pAlphaTexture);
                    g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(SWaterVertex));
                }
                g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            }
            else
            {
                // From below: one tinted quad per block with water (the stages of the reflection pass
                // stay bound).
                matProjection._22 = -0.8f;
                matProjection._32 = 0.52f;
                g_RStateMgr.m_pDevice->SetTransform(D3DTS_TEXTURE1, &matProjection);
                g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0xC8, m_vObjectColor, 128.0));
                g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
                g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
                STexturedVertex aVertex[4];
                aVertex[0].fU = 0.0f;
                aVertex[0].fV = 0.0f;
                aVertex[1].fU = 1.0f;
                aVertex[1].fV = 0.0f;
                aVertex[2].fU = 1.0f;
                aVertex[2].fV = 1.0f;
                aVertex[3].fU = 0.0f;
                aVertex[3].fV = 1.0f;
                for ( int i = 0; i < m_nObjectBlocks; ++i )
                {
                    SBlockCache* pBlock = m_ppSortedBlocks[i];
                    if ( pBlock->mapData.byWaterType == SBlockMapData::WATER_NONE || !pBlock->mapData.byWaterFlag )
                        continue;
                    float fHeight = pBlock->mapData.fWaterHeight;
                    float fX = pBlock->vPosition.x;
                    float fZ = pBlock->vPosition.z;
                    aVertex[0].vPosition = D3DXVECTOR3(fX, fHeight, fZ);
                    aVertex[1].vPosition = D3DXVECTOR3(fX, fHeight, fZ + kQuadSide);
                    aVertex[2].vPosition = D3DXVECTOR3(fX + kQuadSide, fHeight, fZ + kQuadSide);
                    aVertex[3].vPosition = D3DXVECTOR3(kQuadSide + fX, fHeight, fZ);
                    g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(STexturedVertex));
                }
            }
        }

        // The objects' fog range (off: far beyond the view).
        IObjRenderer* pRenderer;
        float fFogStart;
        float fFogEnd;
        if ( m_bFogEnabled )
        {
            g_RStateMgr.SetRenderState(D3DRS_FOGSTART, FloatBits(m_fFogStart));
            g_RStateMgr.SetRenderState(D3DRS_FOGEND, FloatBits(m_fFogEnd));
            pRenderer = g_GlobalObj.GetRenderer();   // 0xBBDA90
            fFogStart = m_fFogStart;
            fFogEnd = m_fFogEnd;
        }
        else
        {
            g_RStateMgr.SetRenderState(D3DRS_FOGSTART, FloatBits(10000.0f));
            g_RStateMgr.SetRenderState(D3DRS_FOGEND, FloatBits(10000.0f));
            pRenderer = g_GlobalObj.GetRenderer();
            fFogStart = 10000.0f;
            fFogEnd = 10000.0f;
        }
        pRenderer->SetFog(fFogStart, fFogEnd, 0.0f);
    }

    g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
    g_RStateMgr.SetRenderState(D3DRS_DITHERENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    m_matTerrainWorld._41 = 0.0f;
    m_matTerrainWorld._42 = 0.0f;
    m_matTerrainWorld._43 = 0.0f;
    g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
}

// 0xA1EBD0
void SWorld::RenderTerrainGridOverlay(bool bGrid, bool bTileAttributes, const int* pnSelectMin,
                                      const int* pnSelectMax)
{
    SetEmissiveMaterialColor(1.0f, 1.0f, 1.0f);
    g_RStateMgr.SetTexture(0, NULL);
    g_RStateMgr.SetTexture(1, NULL);
    g_RStateMgr.SetTexture(2, NULL);

    // The quad of a tile cell: the corners in the order of the cell's diagonal, the texture corners
    // fixed per place.
    STexturedVertex aQuad[4];
    aQuad[0].fU = 0.0f;
    aQuad[0].fV = 1.0f;
    aQuad[1].fU = 0.0f;
    aQuad[1].fV = 0.0f;
    aQuad[2].fU = 1.0f;
    aQuad[2].fV = 0.0f;
    aQuad[3].fU = 1.0f;
    aQuad[3].fV = 1.0f;
    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
    g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

    D3DXMATRIX matWorld;
    for ( int i = 0; i < 32 && i < m_nSortedBlocks; ++i )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[i];
        D3DXMatrixTranslation(&matWorld, pBlock->vPosition.x, pBlock->vPosition.y + 0.2f, pBlock->vPosition.z);
        g_pCamera->SetTransform(D3DTS_WORLD, &matWorld);
        const SMapVertex* pVertices = pBlock->mapData.aVertex;
        for ( int nRow = 0; nRow < kGridTiles; ++nRow )
        {
            float fZ0 = (float)nRow * kGridTileSize;
            float fZ1 = (float)(nRow + 1) * kGridTileSize;
            for ( int nColumn = 0; nColumn < kGridTiles; ++nColumn )
            {
                float fX0 = (float)nColumn * kGridTileSize;
                float fX1 = (float)(nColumn + 1) * kGridTileSize;
                D3DXVECTOR3 v00(fX0, pVertices[nRow * kGridVertices + nColumn].fHeight, fZ0);
                D3DXVECTOR3 v10(fX0, pVertices[(nRow + 1) * kGridVertices + nColumn].fHeight, fZ1);
                D3DXVECTOR3 v11(fX1, pVertices[(nRow + 1) * kGridVertices + nColumn + 1].fHeight, fZ1);
                D3DXVECTOR3 v01(fX1, pVertices[nRow * kGridVertices + nColumn + 1].fHeight, fZ0);
                if ( (nColumn & 1) == nRow % 2 )
                {
                    aQuad[0].vPosition = v00;
                    aQuad[1].vPosition = v10;
                    aQuad[2].vPosition = v11;
                    aQuad[3].vPosition = v01;
                }
                else
                {
                    aQuad[1].vPosition = v00;
                    aQuad[2].vPosition = v10;
                    aQuad[3].vPosition = v11;
                    aQuad[0].vPosition = v01;
                }

                // The tile's attribute byte meets the mask: attribute texture 0.
                if ( bTileAttributes
                     && (LOBYTE(pBlock->mapData.awTile[nRow * kGridTiles + nColumn]) & (BYTE)m_dwTileAttributeMask) )
                {
                    g_RStateMgr.SetTexture(0, m_apAttributeTexture[0]);
                    g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aQuad, sizeof(STexturedVertex));
                }
                // A steep cell: attribute texture 1.
                if ( m_bShowSlopeOverlay )
                {
                    float fMin = aQuad[0].vPosition.y;
                    float fMax = aQuad[0].vPosition.y;
                    for ( int nCorner = 1; nCorner < 4; ++nCorner )
                    {
                        if ( aQuad[nCorner].vPosition.y < fMin )
                            fMin = aQuad[nCorner].vPosition.y;
                        if ( aQuad[nCorner].vPosition.y > fMax )
                            fMax = aQuad[nCorner].vPosition.y;
                    }
                    if ( fMax - fMin >= kSteepCellSpread )
                    {
                        g_RStateMgr.SetTexture(0, m_apAttributeTexture[1]);
                        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aQuad, sizeof(STexturedVertex));
                    }
                }
                // The selected tile range (world tile coordinates): attribute texture 2 in yellow.
                if ( pnSelectMin && pnSelectMax )
                {
                    int nTileZ = nRow + kGridTiles * (int)(pBlock->dwKey >> 20);
                    int nTileX = nColumn + kGridTiles * (int)((pBlock->dwKey >> 8) & 0xFFF);
                    if ( pnSelectMin[0] <= nTileX && nTileX <= pnSelectMax[0]
                         && pnSelectMin[1] <= nTileZ && nTileZ <= pnSelectMax[1] )
                    {
                        SetEmissiveMaterialColor(1.0f, 1.0f, 0.0f);
                        g_RStateMgr.SetTexture(0, m_apAttributeTexture[2]);
                        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aQuad, sizeof(STexturedVertex));
                        SetEmissiveMaterialColor(1.0f, 1.0f, 1.0f);
                    }
                }
            }
        }
    }
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);

    // The grid lines: every vertex row and column of the 32 nearest blocks (the first row / column
    // red where it is a region border, else yellow).
    if ( bGrid )
    {
        SetEmissiveMaterialColor(1.0f, 1.0f, 1.0f);
        g_RStateMgr.SetFVF(D3DFVF_XYZ);
        g_RStateMgr.SetTexture(0, NULL);
        D3DXVECTOR3 avLine[kGridVertices];
        for ( int i = 0; i < 32 && i < m_nSortedBlocks; ++i )
        {
            SBlockCache* pBlock = m_ppSortedBlocks[i];
            D3DXMatrixTranslation(&matWorld, pBlock->vPosition.x, pBlock->vPosition.y + 0.2f,
                                  pBlock->vPosition.z);
            g_pCamera->SetTransform(D3DTS_WORLD, &matWorld);
            const SMapVertex* pVertices = pBlock->mapData.aVertex;
            DWORD dwBlockX = (pBlock->dwKey >> 8) & 0xFFF;
            DWORD dwBlockZ = pBlock->dwKey >> 20;
            for ( int nRow = 0; nRow < kGridTiles; ++nRow )
            {
                float fZ = (float)nRow * kGridTileSize;
                for ( int nColumn = 0; nColumn < kGridVertices; ++nColumn )
                    avLine[nColumn] = D3DXVECTOR3((float)nColumn * kGridTileSize,
                                                  pVertices[nRow * kGridVertices + nColumn].fHeight, fZ);
                if ( nRow == 0 )
                    SetEmissiveMaterialColor(1.0f, (dwBlockZ % 6) ? 1.0f : 0.0f, 0.0f);
                g_RStateMgr.DrawPrimitiveUP(D3DPT_LINESTRIP, kGridTiles, avLine, sizeof(D3DXVECTOR3));
                if ( nRow == 0 )
                    SetEmissiveMaterialColor(1.0f, 1.0f, 1.0f);
            }
            for ( int nColumn = 0; nColumn < kGridTiles; ++nColumn )
            {
                float fX = (float)nColumn * kGridTileSize;
                for ( int nRow = 0; nRow < kGridVertices; ++nRow )
                    avLine[nRow] = D3DXVECTOR3(fX, pVertices[nRow * kGridVertices + nColumn].fHeight,
                                               (float)nRow * kGridTileSize);
                if ( nColumn == 0 )
                    SetEmissiveMaterialColor(1.0f, (dwBlockX % 6) ? 1.0f : 0.0f, 0.0f);
                g_RStateMgr.DrawPrimitiveUP(D3DPT_LINESTRIP, kGridTiles, avLine, sizeof(D3DXVECTOR3));
                if ( nColumn == 0 )
                    SetEmissiveMaterialColor(1.0f, 1.0f, 1.0f);
            }
        }
    }

    // The world transform back to the identity (the render-state cache's copy too).
    D3DXMatrixIdentity(&matWorld);
    g_RStateMgr.m_pTransformCache->matWorld = matWorld;
    g_RStateMgr.m_pDevice->SetTransform(D3DTS_WORLD, &matWorld);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
}

// --- F5: the sky -------------------------------------------------------------------------------------

namespace
{
    // The options the sky and scene draws read.
    enum
    {
        OPTION_SKY  = 20,   // the sky dome, the clouds, the sun and the moon
    };

    const float kTwoPi = 6.2831855f;    // 0x00D81930 (a double holding the float 2 pi)

    // 0x00EC554C: the corners of the sun / moon quad, in the x = 0 plane.
    const D3DXVECTOR3 s_avSkyQuadCorner[4] =
    {
        D3DXVECTOR3(0.0f, -1.0f,  1.0f), D3DXVECTOR3(0.0f, 1.0f,  1.0f),
        D3DXVECTOR3(0.0f,  1.0f, -1.0f), D3DXVECTOR3(0.0f, -1.0f, -1.0f),
    };

    // The sun / moon quad (inlined in both draws): the corners turned by fRotation about the z axis,
    // scaled by fSize, around vCenter, with the quad texture coordinates.
    void BuildSkyQuad(STexturedVertex aVertex[4], float fRotation, float fSize, const D3DXVECTOR3& vCenter)
    {
        float fCos = (float)cos(fRotation);
        float fSin = (float)sin(fRotation);
        for ( int i = 0; i < 4; ++i )
        {
            const D3DXVECTOR3& vCorner = s_avSkyQuadCorner[i];
            aVertex[i].vPosition.x = (vCorner.x * fCos + vCorner.y * fSin) * fSize + vCenter.x;
            aVertex[i].vPosition.y = (vCorner.y * fCos - vCorner.x * fSin) * fSize + vCenter.y;
            aVertex[i].vPosition.z = vCorner.z * fSize + vCenter.z;
            aVertex[i].fU = s_afQuadTexCoord[2 * i];
            aVertex[i].fV = s_afQuadTexCoord[2 * i + 1];
        }
    }

    // A pre-transformed sprite vertex of the sun flare (D3DFVF_XYZRHW | D3DFVF_TEX1).
    struct SScreenVertex
    {
        D3DXVECTOR3 vPosition;  // x, y in pixels, z depth
        float       fRhw;
        float       fU;
        float       fV;
    };
    C_ASSERT(sizeof(SScreenVertex) == 24);

    // 0x00EC557C: the corners of a flare sprite (in screen x, y).
    const D3DXVECTOR3 s_avFlareCorner[4] =
    {
        D3DXVECTOR3(-1.0f, -1.0f, 0.0f), D3DXVECTOR3(1.0f, -1.0f, 0.0f),
        D3DXVECTOR3( 1.0f,  1.0f, 0.0f), D3DXVECTOR3(-1.0f, 1.0f, 0.0f),
    };

    // The sprites of the sun flare along the line from the sun (sprite 2, the glow) through the screen
    // centre: 0x00EC587C the lens texture (m_apLensTexture index), 0x00EC58A0 the half size in pixels
    // (0: not drawn).
    const int kFlareSprites = 30;
    const BYTE s_abFlareTexture[kFlareSprites] =
    {
        6, 5, 2, 6, 5, 6, 3, 6, 5, 6, 4, 5, 6, 4, 5, 6, 4, 5, 6, 4, 4, 5, 7, 4, 5, 6, 6, 5, 6, 4,
    };
    const float s_afFlareSize[kFlareSprites] =
    {
        30.0f, 40.0f, 150.0f, 30.0f, 40.0f, 50.0f, 300.0f, 40.0f, 30.0f, 50.0f,
         0.0f, 30.0f,  40.0f,  0.0f, 40.0f, 30.0f,   0.0f, 80.0f, 40.0f,  0.0f,
         0.0f, 30.0f, 120.0f,  0.0f, 40.0f, 30.0f,  30.0f, 80.0f, 40.0f,  0.0f,
    };
    const int   kFlareGlowSprite = 2;
    const float kFlareRhw        = 0.1f;

    // The alpha of flare sprite nSprite at full visibility: the glow 255, the first two 10, then 20,
    // fading by one per sprite from the tenth.
    int GetFlareSpriteAlpha(int nSprite)
    {
        if ( nSprite <= 1 )
            return 10;
        if ( nSprite == kFlareGlowSprite )
            return 255;
        if ( nSprite >= 10 )
            return 20 + 10 - nSprite;
        return 20;
    }

    // The lens textures drawn over the inverse source alpha (the others add).
    bool IsBlendedFlareTexture(BYTE byTexture)
    {
        return byTexture == 3 || byTexture == 7;
    }
}

// 0xA192D0
void SWorld::RenderSkyGeometry()
{
    if ( !IsOutdoorRegion() )
        return;
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTexture(0, NULL);
    m_atmosphere.RenderSky();
}

// 0xA19330
void SWorld::RenderCloudGeometry()
{
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTexture(0, m_pCloudTexture);
    m_atmosphere.RenderClouds((BYTE)(int)(m_fCloudAlpha * 255.0));
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

// 0xA207A0: the sun quad is lens texture 2 (sun\lens2.ddj) in the sun colour, 666.67 units around the
// sun, turned with the day.
void SWorld::DrawSun()
{
    if ( m_fTimeOfDay > 0.875 || 0.25f > m_fTimeOfDay )
    {
        m_bSunVisible = 0;
        return;
    }

    float fAngle = (float)((m_fTimeOfDay - 0.25) * kTwoPi);
    D3DXVECTOR3 vSun((float)(cos(fAngle) * 20000.0), (float)(sin(fAngle) * 20000.0), 0.0f);
    m_vSunPosition = vSun;

    D3DXVECTOR3 vScreen;
    D3DXVECTOR3 vNdc;
    g_pCamera->ProjectVertices(false, &vScreen, &vNdc, &vSun, 1);
    if ( vNdc.x < -1.1 || vNdc.x > 1.1 || vNdc.y < -1.1 || vNdc.y > 1.1 || vNdc.z > 1.0f )
    {
        m_bSunVisible = 0;
        return;
    }
    m_vSunScreenPosition = vScreen;

    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0xFF, m_vSunColor, 255.0));
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);

    STexturedVertex aVertex[4];
    BuildSkyQuad(aVertex, kTwoPi - fAngle, 666.66669f, vSun);
    g_RStateMgr.SetTexture(0, m_apLensTexture[1]);
    g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(STexturedVertex));
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

// 0xA20D60: the moon runs 1.2 times as fast as the sun around its own quarter-day point; its quad
// (1000 units) keeps the texture factor DrawWorldScene set (the sun colour) for its alpha.
void SWorld::DrawMoon()
{
    if ( (short)m_wMoonPhase >= 29 || (m_fTimeOfDay >= 0.5 && m_fTimeOfDay <= 0.75) )
        return;

    float fPhase = m_fTimeOfDay - 0.75f;
    if ( fPhase < 0.0f )
        fPhase = fPhase + 1.0f;
    float fAngle = (float)(((fPhase - 0.25) * 1.2000000476837158 + 0.25) * kTwoPi);
    D3DXVECTOR3 vMoon((float)(cos(fAngle) * 20000.0), (float)(sin(fAngle) * 20000.0), 0.0f);

    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);

    STexturedVertex aVertex[4];
    BuildSkyQuad(aVertex, kTwoPi - fAngle, 1000.0f, vMoon);
    g_RStateMgr.SetTexture(0, m_apMoonTexture[(short)m_wMoonPhase]);
    g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(STexturedVertex));
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

// 0xA21280: the flare source is the sun's direction at the view distance; the second projected point
// (the view direction, 20 units) gives the flare's screen axis. The visibility: the renderer's
// occlusion test of the source (0.3) and of four points around it (0.175 each), offset by a
// hundredth of the back-buffer width.
void SWorld::DrawSunFlare()
{
    D3DXVECTOR3 vSunDirection = m_vSunPosition;
    D3DXVec3Normalize(&vSunDirection, &vSunDirection);     // 0x410CD0 Vector3::Normalize
    D3DXVECTOR3 avPoint[2];
    avPoint[0] = vSunDirection * m_fViewDistance;

    SGFXCamera camera = *g_pCamera->GetCamera();
    D3DXVECTOR3 vView = camera.vLookAt - camera.vEye;
    float fViewLength = (float)sqrt(vView.x * vView.x + vView.y * vView.y + vView.z * vView.z);
    avPoint[1] = vView / fViewLength;
    if ( m_vSunPosition.y < 700.0f )
        return;
    avPoint[1] *= 20.0f;

    // Behind the camera: nothing.
    D3DXMATRIX matViewProjection;
    D3DXMatrixMultiply(&matViewProjection, &camera.matAux2, &camera.matProj);
    D3DXVECTOR4 vClip;
    D3DXVec3Transform(&vClip, &avPoint[0], &matViewProjection);
    if ( vClip.z < 0.0f )
        return;

    D3DXVECTOR3 avScreen[2];
    D3DXVECTOR3 avNdc[2];
    g_pCamera->ProjectVertices(true, avScreen, avNdc, avPoint, 2);
    if ( avNdc[0].x < -1.1 || avNdc[0].x > 1.1 || avNdc[0].y < -1.1 || avNdc[0].y > 1.1 )
        return;

    // The visibility of the source and of the four points around it.
    IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();   // 0xBBDA90
    IVisibleChecker* pChecker = pRenderer->GetVisibleChecker();
    D3DXVECTOR3 vTest = camera.vEye + avPoint[0];
    float fVisibility = 0.0f;
    if ( pChecker->IsPointVisible(&vTest) )
        fVisibility = (float)(fVisibility + 0.30000001192092896);
    vTest.z = (float)(g_fBackBufferWidth * 0.0009765625 * 10.0 + vTest.z);
    if ( pChecker->IsPointVisible(&vTest) )
        fVisibility = (float)(fVisibility + 0.17499999701976776);
    vTest.z = (float)(vTest.z - g_fBackBufferWidth * 0.0009765625 * 20.0);
    if ( pChecker->IsPointVisible(&vTest) )
        fVisibility = (float)(fVisibility + 0.17499999701976776);
    double dOffset = g_fBackBufferWidth * 0.0009765625 * 10.0;
    vTest.z = (float)(vTest.z + dOffset);
    vTest.x = (float)(dOffset + vTest.x);
    if ( pChecker->IsPointVisible(&vTest) )
        fVisibility = (float)(fVisibility + 0.17499999701976776);
    vTest.x = (float)(vTest.x - g_fBackBufferWidth * 0.0009765625 * 20.0);
    if ( pChecker->IsPointVisible(&vTest) )
        fVisibility = (float)(fVisibility + 0.17499999701976776);

    s_sunFlareFade.SetTarget(fVisibility);
    s_sunFlareFade.Step(g_fElapsedTime);
    m_fSunFlareAlpha = s_sunFlareFade.vCurrent;
    if ( m_fSunFlareAlpha <= 0.10000000149011612 )
        return;

    g_RStateMgr.SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);

    // 0x01109648 (a function static): the flare axis on the screen, eased halfway each frame towards
    // 2.2 times the projected view direction's offset from the source.
    static D3DXVECTOR3 s_vFlareAxis(0.0f, 0.0f, 0.0f);
    D3DXVECTOR3 vAxis = (avScreen[1] - avScreen[0]) * 2.2f;
    s_vFlareAxis += (vAxis - s_vFlareAxis) * 0.5f;

    for ( int nSprite = 0; nSprite < kFlareSprites; ++nSprite )
    {
        float fSize = s_afFlareSize[nSprite];
        if ( !(0.0f < fSize) )
            continue;

        float fT = (float)((double)(nSprite - 2) / 19.0);
        D3DXVECTOR3 vCenter = s_vFlareAxis * fT + avScreen[0];
        DWORD dwAlpha = (DWORD)(__int64)((double)GetFlareSpriteAlpha(nSprite) * m_fSunFlareAlpha);
        g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, (dwAlpha << 24) | 0x00FFFFFF);
        BYTE byTexture = s_abFlareTexture[nSprite];
        g_RStateMgr.SetTexture(0, m_apLensTexture[byTexture]);

        if ( nSprite == kFlareGlowSprite )
        {
            // The glow: a fan from the centre (the texture's middle) over the corners at twice the
            // size, closed on the first corner.
            SScreenVertex aVertex[6];
            aVertex[0].vPosition = vCenter;
            aVertex[0].fRhw = kFlareRhw;
            aVertex[0].fU = 0.5f;
            aVertex[0].fV = 0.5f;
            for ( int i = 0; i < 4; ++i )
            {
                aVertex[i + 1].vPosition = s_avFlareCorner[i] * 2.0f * fSize + vCenter;
                aVertex[i + 1].fRhw = kFlareRhw;
                aVertex[i + 1].fU = s_afQuadTexCoord[2 * i];
                aVertex[i + 1].fV = s_afQuadTexCoord[2 * i + 1];
            }
            aVertex[5] = aVertex[1];
            g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 4, aVertex, sizeof(SScreenVertex));
            g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        }
        else
        {
            SScreenVertex aVertex[4];
            for ( int i = 0; i < 4; ++i )
            {
                aVertex[i].vPosition = s_avFlareCorner[i] * fSize + vCenter;   // 0x45C560 Vector3::Multiply
                aVertex[i].fRhw = kFlareRhw;
                aVertex[i].fU = s_afQuadTexCoord[2 * i];
                aVertex[i].fV = s_afQuadTexCoord[2 * i + 1];
            }
            if ( IsBlendedFlareTexture(byTexture) )
                g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(SScreenVertex));
            if ( IsBlendedFlareTexture(byTexture) )
                g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        }
    }

    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

// --- F5: the scene -----------------------------------------------------------------------------------

namespace
{
    // The options the scene reads.
    enum
    {
        OPTION_MAP_OBJECTS      = 21,   // RenderVisibleObjects
        OPTION_REFLECTION_PASS  = 24,   // 1 while DrawReflectionTexture runs
        OPTION_HIDE_MAP_OBJECTS = 59,   // (0x0110488C = g_World + 0x2F3C) the visible map objects are not queued
    };

    // The phases of the render-phase callback (SetRenderPhaseCallback; CGame 0x84C700).
    enum
    {
        RENDER_PHASE_SCENE_BEGIN  = 0,  // DrawOutdoorWorld after the terrain and the map objects
        RENDER_PHASE_SCENE_END    = 1,  // DrawWorldScene at the end
        RENDER_PHASE_SCENE_DRAWN  = 2,  // DrawWorldScene after the field / dungeon
        RENDER_PHASE_MAP_OBJECTS  = 3,  // RenderVisibleObjects at the end
    };

    // The dungeon block drawn through the entrance (DrawDungeonWorld; RenderVisibleObjects skips the
    // placed dungeon of that name).
    // 0x01101928
    const std::string* s_pEntranceBlockName = NULL;

    // 0x9FB210 (112 bytes, free; index ApplyTerrainDefaultMaterial): the material of the object passes:
    // diffuse / ambient 0.58 grey, specular white, no emission, power 16.
    void ApplyObjectDefaultMaterial()
    {
        D3DMATERIAL9 material;
        memset(&material, 0, sizeof(material));
        material.Specular.r = 1.0f;
        material.Specular.g = 1.0f;
        material.Specular.b = 1.0f;
        material.Emissive.r = 0.0f;
        material.Emissive.g = 0.0f;
        material.Emissive.b = 0.0f;
        material.Diffuse.r = 0.57999998f;
        material.Diffuse.g = 0.57999998f;
        material.Diffuse.b = 0.57999998f;
        material.Ambient.r = 0.57999998f;
        material.Ambient.g = 0.57999998f;
        material.Ambient.b = 0.57999998f;
        material.Power = 16.0f;
        g_RStateMgr.m_pDevice->SetMaterial(&material);
    }

    // 0x9F6DE0 (91 bytes, free; index SubmitTerrainObjectToRenderer): a detail object of a block in its
    // alpha, brightness and place, drawn unlit by the renderer (slot 24).
    void SubmitDetailObject(SBlockDetailEntry* pEntry)
    {
        CCompoundObj* pModel = pEntry->pModel;
        pModel->SetPackedOpacity((BYTE)pEntry->dwAlpha);
        pModel->SetColorComponents(pEntry->fBrightness, pEntry->fBrightness, pEntry->fBrightness);
        pModel->SetTransform(pEntry->GetWorldMatrix());
        IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();   // 0xBBDA90
        pRenderer->RenderUnlitObject(pModel);
    }

    // The renderer's closing calls of an object pass (slots 3, 5, 6).
    void EndRendererPass()
    {
        IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->ResetAlphaTestState();
        pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->RenderQueue();
        pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->ResetQueue();
    }

    // A colour channel of the default object colour: scaled to 255 through a 32-bit integer, over 255
    // clamped (DrawOutdoorWorld).
    BYTE ClampedColorChannel(float fValue)
    {
        int nValue = (int)(fValue * 255.0);
        if ( nValue > 255 )
            return 0xFF;
        return (BYTE)nValue;
    }

    // The camera index is walked from the largest key down (Last / Prev: the farthest characters
    // first; the callers inline it).
    typedef fast_multi_map<DWORD, DWORD>::SNode CameraIndexNode;

    // The entity of a camera-index node (the entity manager's map; NULL when it is gone).
    CIObject* FindIndexedObject(const CameraIndexNode* pNode)
    {
        LMap<DWORD, CIEntity*>::Type& mapActive = g_pEntityManager->m_mapActive;
        LMap<DWORD, CIEntity*>::Type::iterator it = mapActive.find(pNode->value);     // 0x5154B0
        if ( it == mapActive.end() )
            return NULL;
        return static_cast<CIObject*>(it->second);
    }

    // The animated water texture of the moment (100 ms per frame, 30 frames).
    int GetWaterTextureFrame()
    {
        return (int)(GetTickCount() / 100 % 30);   // the original calls timeGetTime first and drops it
    }
}

// 0x01101930 / 0x011095D8: the object queues of the scene (0) and the reflection pass (1): the count in
// use and the items (grown by 1000).
static int s_anObjectQueueCount[2];
static LVector<SRenderItem>::Type s_avecObjectQueue[2];

// 0xA26F60
void SWorld::DrawWorldScene()
{
    g_RStateMgr.SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);

    // The sky around the eye: the world placed at the focus point, the camera moved to the origin with
    // a far plane of 5000000.
    D3DXVECTOR3 vLookAt = m_camera2.vLookAt;
    m_matTerrainWorld._41 = m_camera2.vLookAt.x;
    m_matTerrainWorld._42 = m_camera2.vLookAt.y;
    m_matTerrainWorld._43 = m_camera2.vLookAt.z;
    g_RStateMgr.m_pTransformCache->matWorld = m_matTerrainWorld;
    g_RStateMgr.m_pDevice->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
    m_camera2.fFar = 5000000.0f;
    m_camera2.vLookAt = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
    m_camera2.UpdateMatrices(!m_bReflectionPass);
    g_pCamera->ApplyCameraTransforms(&m_camera2);

    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    if ( m_adwOption[OPTION_SKY] )
        RenderSkyGeometry();
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0xFF, m_vSunColor, 255.0));
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    if ( m_adwOption[OPTION_TERRAIN_DETAIL] == 1 && m_adwOption[OPTION_SKY] && IsOutdoorRegion() )
    {
        DrawSun();
        DrawMoon();
    }

    // The material of the scene: only the terrain colour as the emission.
    D3DMATERIAL9 material;
    memset(&material, 0, sizeof(material));
    material.Emissive.r = m_vTerrainColor.x;
    material.Emissive.g = m_vTerrainColor.y;
    material.Emissive.b = m_vTerrainColor.z;
    g_RStateMgr.m_pDevice->SetMaterial(&material);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    if ( m_adwOption[OPTION_SKY] && IsOutdoorRegion() )
        RenderCloudGeometry();

    // The render-state cache's light enable, inlined: light 0 on.
    if ( g_RStateMgr.m_adwLightEnable[0] != TRUE )
    {
        g_RStateMgr.m_adwLightEnable[0] = TRUE;
        g_RStateMgr.m_pDevice->LightEnable(0, TRUE);
    }
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);
    m_matTerrainWorld._41 = 0.0f;
    m_matTerrainWorld._42 = 0.0f;
    m_matTerrainWorld._43 = 0.0f;
    g_RStateMgr.m_pTransformCache->matWorld = m_matTerrainWorld;
    g_RStateMgr.m_pDevice->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);

    // The fog of the frame.
    m_dwFogColor = ScaledColor(0xFF, m_vFogColor, 255.0);
    m_dwFogColorSqrt = ScaledColor(0xFF, m_vFogColorSqrt, 255.0);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_FOGCOLOR, m_dwFogColorSqrt);
    IObjRenderer* pRenderer;
    float fFogStart;
    float fFogEnd;
    float fFogDensity;
    if ( m_bFogEnabled )
    {
        if ( !m_bEyeBelowWater )
        {
            fFogStart = m_fFogStart;
            fFogEnd = m_fFogEnd;
        }
        else
        {
            // Under water the fog closes in.
            fFogStart = -200.0f;
            fFogEnd = (float)(m_fFogEnd / 10.0);
        }
        fFogDensity = 0.001f;
    }
    else
    {
        fFogStart = 10000.0f;
        fFogEnd = 10000.0f;
        fFogDensity = 0.0f;
    }
    g_RStateMgr.SetRenderState(D3DRS_FOGSTART, FloatBits(fFogStart));
    g_RStateMgr.SetRenderState(D3DRS_FOGEND, FloatBits(fFogEnd));
    pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->SetFog(fFogStart, fFogEnd, fFogDensity);
    g_RStateMgr.SetRenderState(D3DRS_FOGDENSITY, FloatBits(0.005f));
    g_RStateMgr.SetRenderState(D3DRS_RANGEFOGENABLE, FALSE);
    m_camera2.vLookAt = vLookAt;

    if ( (short)m_wCurrentRegion >= 0 )
    {
        pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->SetRenderOption(0);
        g_RStateMgr.SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
        g_RStateMgr.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
        DrawOutdoorWorld();
    }
    else
    {
        g_RStateMgr.SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
        g_RStateMgr.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
        pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->SetRenderOption(1);
        m_camera2.fFar = m_fViewDistance;
        m_camera2.UpdateMatrices(!m_bReflectionPass);
        g_pCamera->ApplyCameraTransforms(&m_camera2);
        ApplyWorldLight();
        DrawDungeonWorld();
    }

    if ( !m_bReflectionPass && s_pfnRenderPhaseCallback )
        s_pfnRenderPhaseCallback(RENDER_PHASE_SCENE_DRAWN);

    // The grid overlay of the editor views (Draw's pass argument), unlit in white.
    if ( s_byDrawPass && !m_bReflectionPass )
    {
        g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
        SetEmissiveMaterialColor(1.0f, 1.0f, 1.0f);
        RenderTerrainGridOverlay(s_byDrawPass != 0, false, NULL, NULL);
        g_RStateMgr.m_pDevice->SetMaterial(&material);
        g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);
    }

    g_RStateMgr.m_pDevice->SetLight(0, &m_light);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    if ( !m_bReflectionPass && s_pfnRenderPhaseCallback )
        s_pfnRenderPhaseCallback(RENDER_PHASE_SCENE_END);
}

// 0xA24E30
void SWorld::DrawOutdoorWorld()
{
    m_camera2.fFar = m_fViewDistance;
    m_camera2.UpdateMatrices(!m_bReflectionPass);
    g_pCamera->ApplyCameraTransforms(&m_camera2);
    g_GlobalObj.SetViewProjectionMatrices(&m_camera2.matView, &m_camera2.matProj);   // 0xBBDBD0
    ApplyObjectDefaultMaterial();
    RenderTerrainPasses();
    ApplyWorldLight();
    RenderVisibleObjects();

    g_RStateMgr.SetRenderState(D3DRS_FOGCOLOR, m_dwFogColor);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    if ( !m_bReflectionPass && s_pfnRenderPhaseCallback )
        s_pfnRenderPhaseCallback(RENDER_PHASE_SCENE_BEGIN);
    g_RStateMgr.SetTexture(0, NULL);
    g_RStateMgr.SetTexture(1, NULL);
    g_RStateMgr.SetTexture(2, NULL);

    g_GlobalObj.SetObjectLightColor(D3DCOLOR_ARGB(0xFF, ClampedColorChannel(m_vLightDiffuse.x),   // 0xBBDF80
                                                  ClampedColorChannel(m_vLightDiffuse.y),
                                                  ClampedColorChannel(m_vLightDiffuse.z)));
    IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->ApplyTextureTransform(0);
    EndRendererPass();

    ApplyObjectDefaultMaterial();
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, TRUE);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    DWORD dwLodBias = FloatBits(-0.5f);     // 0x9F6530 (index GetNegativeHalfFloatBitsAlternate)
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, dwLodBias);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, dwLodBias);
    CICUser::s_nRenderCount = 0;

    // The characters under the water line, farthest first.
    if ( m_pCameraDistanceIndex && m_adwOption[OPTION_22] )
    {
        for ( CameraIndexNode* pNode = m_pCameraDistanceIndex->Last();
              pNode != m_pCameraDistanceIndex->End(); pNode = fast_multi_map<DWORD, DWORD>::Prev(pNode) )
        {
            CIObject* pObject = FindIndexedObject(pNode);
            if ( pObject && (short)pObject->m_wRegionId >= 0 && m_fWaterHeight > pObject->m_vWorldPos.y )
                pObject->Render();
        }
        EndRendererPass();
    }

    DWORD dwTerrainLodBias = GetTerrainMipLodBias();
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, dwTerrainLodBias);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, dwTerrainLodBias);
    if ( !m_bReflectionPass && m_adwOption[OPTION_TERRAIN] )
    {
        if ( m_adwOption[OPTION_WATER_REFLECTION] && m_pWaterBumpTexture )
            DrawWaterSurfaces();
        else
            DrawPlainWaterSurfaces();
    }

    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);
    FlushGlobalObjectQueue(m_bReflectionPass);
    m_matTerrainWorld._41 = 0.0f;
    m_matTerrainWorld._42 = 0.0f;
    m_matTerrainWorld._43 = 0.0f;
    g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, dwLodBias);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, dwLodBias);
    g_RStateMgr.m_pDevice->SetLight(0, &m_light);
    if ( (short)m_wCurrentRegion >= 0 && g_pEntityManager )
        g_pEntityManager->RenderEntities();

    // The characters above the water line, farthest first.
    if ( m_pCameraDistanceIndex && m_adwOption[OPTION_22] )
    {
        for ( CameraIndexNode* pNode = m_pCameraDistanceIndex->Last();
              pNode != m_pCameraDistanceIndex->End(); pNode = fast_multi_map<DWORD, DWORD>::Prev(pNode) )
        {
            CIObject* pObject = FindIndexedObject(pNode);
            if ( pObject && (short)pObject->m_wRegionId >= 0 && m_fWaterHeight <= pObject->m_vWorldPos.y )
                pObject->Render();
        }
        EndRendererPass();
    }

    g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, dwTerrainLodBias);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, dwTerrainLodBias);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPMAPLODBIAS, FloatBits(0.0f));
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    EndRendererPass();
}

// 0xA255C0
void SWorld::DrawDungeonWorld()
{
    g_pCamera->ApplyCameraTransforms(&m_camera);
    g_GlobalObj.SetViewProjectionMatrices(&m_camera.matView, &m_camera.matProj);

    // The current block: its fog colour clears the screen, its ambient colour lights the models.
    CRTDunBlock* pBlock = m_pDungeon->GetBlock(m_nCurrentInterior);
    pBlock->LoadRuntimeObjects();
    FogParameter* pBlockFog = pBlock->GetFogParameters();
    g_pCamera->SetClearColor(pBlockFog->dwColor);
    D3DLIGHT9 light;
    memset(&light, 0, sizeof(light));     // the original leaves the position and the range unset
    light.Type = D3DLIGHT_DIRECTIONAL;
    D3DCOLOR dwAmbient = pBlock->GetAmbientColor();
    light.Ambient.r = (float)((double)((dwAmbient >> 16) & 0xFF) / 255.0);
    light.Ambient.g = (float)((double)((dwAmbient >> 8) & 0xFF) / 255.0);
    light.Ambient.b = (float)((double)(dwAmbient & 0xFF) / 255.0);
    light.Ambient.a = 0.0f;
    light.Direction = D3DXVECTOR3(0.0f, 0.0f, 1.0f);
    IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->SetDirectionalLight(&light);

    // The block at its nav-mesh place, then the blocks it shows.
    IDungeon* pNav = static_cast<IDungeon*>(g_pRegionManager->GetRegionNav(m_wCurrentRegion));
    pBlock->SetPosition(pNav->GetBlockPos(m_nCurrentInterior));
    pBlock->QueueRenderObjects();
    std::vector<DWORD>* pvecLinked = pNav->GetBlockList114(m_nCurrentInterior);
    for ( std::vector<DWORD>::iterator it = pvecLinked->begin(); it != pvecLinked->end(); ++it )
    {
        CRTDunBlock* pLinked = m_pDungeon->GetBlock(*it);
        pLinked->LoadRuntimeObjects();
        pLinked->QueueRenderObjects();
    }
    pBlock->Update(g_dwElapsedTime, m_apFrustum[FRUSTUM_DUNGEON]);
    for ( std::vector<DWORD>::iterator it = pvecLinked->begin(); it != pvecLinked->end(); ++it )
    {
        CRTDunBlock* pLinked = m_pDungeon->GetBlock(*it);
        pLinked->Update(g_dwElapsedTime, m_apFrustum[FRUSTUM_DUNGEON]);
    }

    // The world's dungeon model in the block's fog.
    FogParameter fog;
    fog.dwColor = pBlockFog->dwColor;
    fog.fNear = pBlockFog->fNear;
    fog.fFar = pBlockFog->fFar;
    fog.fDensity = pBlockFog->fDensity;
    if ( !m_pDungeonModel )
        m_pDungeonModel = static_cast<CCompoundObj*>(g_GlobalObj.GetResourceManager()->CreateCompoundFromResource(NULL, 0));
    m_pDungeonModel->SetEmptyTypeSource(&fog);
    pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->QueueRenderItem(m_pDungeonModel, 0);
    EndRendererPass();

    // The characters in the dungeon, farthest first, lit by the nearest light of their block.
    if ( m_pCameraDistanceIndex && m_adwOption[OPTION_22] )
    {
        for ( CameraIndexNode* pNode = m_pCameraDistanceIndex->Last();
              pNode != m_pCameraDistanceIndex->End(); pNode = fast_multi_map<DWORD, DWORD>::Prev(pNode) )
        {
            CIObject* pObject = FindIndexedObject(pNode);
            if ( !pObject || (short)pObject->m_wRegionId >= 0 || !m_pDungeon )
                continue;
            CCObjAnimation* pAnimation = pObject->m_pAnimation;
            if ( pAnimation && pAnimation->m_pAnim )
            {
                ICompoundObj* pModel = pAnimation->m_pAnim;
                SNavCellView* pCell = reinterpret_cast<SNavCellView*>(pObject->m_dwUnknown74);
                if ( pCell )
                {
                    int nInterior = pCell->vfptr->GetInteriorIndex(pCell, pObject->m_dwUnknown78);
                    CRTDunBlock* pObjectBlock = m_pDungeon->GetBlock(nInterior);
                    SLight* pNearest = pObjectBlock->FindNearestLight(&pObject->m_vLocalPos, NULL);
                    // The model keeps the light as its auxiliary value.
                    if ( pNearest )
                        pModel->SetAuxiliaryValue(reinterpret_cast<int>(pNearest->pLight));
                    else
                        pModel->SetAuxiliaryValue(reinterpret_cast<int>(m_pDungeon->GetLight()));
                }
            }
            pObject->Render();
        }
    }

    DrawPlainWaterSurfaces();

    // Through the block's entrance: the field outside, from the field camera.
    if ( pNav->GetBlockEnterPos(m_nCurrentInterior) )
    {
        s_pEntranceBlockName = pNav->GetBlockName(m_nCurrentInterior);
        g_pCamera->ApplyCameraTransforms(&m_camera2);
        DrawOutdoorWorld();
        EndRendererPass();
        g_pCamera->ApplyCameraTransforms(&m_camera);
        s_pEntranceBlockName = NULL;
    }

    if ( (short)m_wCurrentRegion < 0 && g_pEntityManager )
    {
        g_pEntityManager->RenderEntities();
        EndRendererPass();
    }
}

// 0xA1D4E0
void SWorld::QueueVisibleObjectByHeight(const D3DXVECTOR3* pPosition, CCompoundObj* pModel)
{
    if ( m_fWaterHeight > pPosition->y )
    {
        IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->QueueRenderItem(pModel, 0);
        return;
    }

    LVector<SRenderItem>::Type& vecQueue = s_avecObjectQueue[m_bReflectionPass];
    if ( s_anObjectQueueCount[m_bReflectionPass] >= (int)vecQueue.size() )
        vecQueue.resize(vecQueue.size() + 1000);   // 0xA16870
    int nItem = s_anObjectQueueCount[m_bReflectionPass]++;
    vecQueue[nItem].pModel = pModel;
    vecQueue[nItem].pWorldMatrix = NULL;
}

// 0xA185F0
void SWorld::FlushGlobalObjectQueue(BYTE byQueue)
{
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->ResetAlphaTestState();
    pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->RenderItems(s_anObjectQueueCount[byQueue], &s_avecObjectQueue[byQueue]);
    pRenderer = g_GlobalObj.GetRenderer();
    pRenderer->ResetQueue();
    s_anObjectQueueCount[byQueue] = 0;
}

// 0xA1E530
void SWorld::RenderVisibleObjects()
{
    DWORD dwGeneration = ++m_nTextureLodGeneration;
    if ( !m_adwOption[OPTION_MAP_OBJECTS] )
        return;

    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    D3DXVECTOR3 vView = m_camera2.vLookAt - m_camera2.vEye;
    D3DXVec3Normalize(&vView, &vView);      // 0x410CD0 Vector3::Normalize
    g_GlobalObj.SetViewDirection(vView);    // 0xBBDB50
    g_GlobalObj.SetObjectLightDirection(m_vLightDirection);   // 0xBBDAA0
    CFrustum* pFrustum = m_apFrustum[FRUSTUM_FIELD];

    // The large objects of the sorted regions.
    typedef fast_set<DWORD>::SNode RegionNode;
    for ( RegionNode* pNode = s_setSortedRegions.First(); pNode != s_setSortedRegions.End();
          pNode = fast_set<DWORD>::Next(pNode) )
    {
        SRegionCache* pRegion = reinterpret_cast<SRegionCache*>(pNode->key);
        for ( LHashMap<DWORD, SIsBig*>::Type::iterator it = pRegion->mapLargeObjects.begin();
              it != pRegion->mapLargeObjects.end(); ++it )
        {
            SIsBig* pObject = it->second;
            if ( !pObject->pResource || pObject->fade.dwGeneration == dwGeneration )
                continue;
            pObject->fade.dwGeneration = dwGeneration;
            if ( pFrustum->IntersectsOrientedBox(&pObject->worldBox) && !m_adwOption[OPTION_HIDE_MAP_OBJECTS] )
                QueueVisibleObjectByHeight(&pObject->vWorldPosition, pObject->pResource);
        }
    }

    // The object range's blocks, farthest first.
    for ( int nBlock = m_nObjectBlocks - 1; nBlock >= 0; --nBlock )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[nBlock];
        if ( !pBlock->bHorizonTested )
            continue;
        SRegionCell* pCell = pBlock->pCell;

        if ( nBlock < 9 )
        {
            // The near objects of the nine nearest blocks.
            for ( LVector<SIsBig*>::Type::iterator it = pCell->vecNearObjects.begin();
                  it != pCell->vecNearObjects.end(); ++it )
            {
                SIsBig* pObject = *it;
                if ( !pObject->pResource || pObject->fade.dwGeneration == dwGeneration )
                    continue;
                pObject->fade.dwGeneration = dwGeneration;
                if ( pFrustum->IntersectsOrientedBox(&pObject->worldBox) && pObject->fade.byState
                     && !m_adwOption[OPTION_HIDE_MAP_OBJECTS] )
                    QueueVisibleObjectByHeight(&pObject->vWorldPosition, pObject->pResource);
            }

            // Their detail objects (m_dw26E5), without depth writes unless opaque.
            if ( m_dw26E5 && !pBlock->vecDetail.empty() )
            {
                g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                for ( LVector<SBlockDetailEntry>::Type::iterator it = pBlock->vecDetail.begin();
                      it != pBlock->vecDetail.end(); ++it )
                {
                    if ( !it->fade.byState )
                        continue;
                    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, it->dwAlpha == 255);
                    SubmitDetailObject(&*it);
                }
                g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
            }
        }

        // The placed dungeons (not the one whose block the entrance shows), in the field fog.
        for ( LVector<SMapDungeon*>::Type::iterator it = pCell->vecDungeons.begin();
              it != pCell->vecDungeons.end(); ++it )
        {
            SMapDungeon* pDungeon = *it;
            if ( (pDungeon->record.byNameFlags & 1) || pDungeon->dwDrawGeneration == dwGeneration )
                continue;
            CRTDunBlock* pDungeonBlock = pDungeon->pBlock;
            if ( pDungeonBlock )
            {
                const LString* pName = pDungeonBlock->GetName();
                if ( !s_pEntranceBlockName || pName->size() != s_pEntranceBlockName->size()
                     || memcmp(pName->c_str(), s_pEntranceBlockName->c_str(), pName->size()) != 0 )
                {
                    Vector3 vPlace = { pDungeon->vWorldPosition.x, pDungeon->vWorldPosition.y, pDungeon->vWorldPosition.z };
                    pDungeonBlock->SetPosition(&vPlace);
                    pDungeonBlock->QueueRenderObjects();
                    // The fog the dungeon model keeps lives on: the renderer draws the model after the
                    // loop (the original hands it this loop's stack copy).
                    static FogParameter fog;
                    fog.dwColor = m_dwFogColor;
                    fog.fNear = m_fFogStart;
                    fog.fFar = m_fFogEnd;
                    fog.fDensity = 0.005f;
                    if ( !m_pDungeonModel )
                        m_pDungeonModel = static_cast<CCompoundObj*>(g_GlobalObj.GetResourceManager()->CreateCompoundFromResource(NULL, 0));
                    m_pDungeonModel->SetEmptyTypeSource(&fog);
                    IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
                    pRenderer->QueueRenderItem(m_pDungeonModel, 0);
                }
            }
            pDungeon->dwDrawGeneration = dwGeneration;
        }

        // The placed objects in the view frustum (dw33 set, fading in or shown).
        for ( LVector<SIsBig*>::Type::iterator it = pCell->vecObjects.begin(); it != pCell->vecObjects.end(); ++it )
        {
            SIsBig* pObject = *it;
            if ( !pObject->pResource || (pObject->record.byNameFlags & 1)
                 || pObject->fade.dwGeneration == dwGeneration )
                continue;
            bool bVisible = pFrustum->IntersectsOrientedBox(&pObject->worldBox);
            if ( pObject->dw33 && bVisible && pObject->fade.byState )
            {
                // (The original reads m_vecModelNames[record.dwNameIndex] through the checked subscript
                // here and drops the value.)
                if ( !m_adwOption[OPTION_HIDE_MAP_OBJECTS] )
                    QueueVisibleObjectByHeight(&pObject->vWorldPosition, pObject->pResource);
            }
            pObject->fade.dwGeneration = dwGeneration;
        }
    }

    if ( s_pfnRenderPhaseCallback )
        s_pfnRenderPhaseCallback(RENDER_PHASE_MAP_OBJECTS);
}

// 0xA220B0
void SWorld::DrawPlainWaterSurfaces()
{
    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_matTerrainWorld._41 = 0.0f;
    m_matTerrainWorld._42 = 0.0f;
    m_matTerrainWorld._43 = 0.0f;
    g_pCamera->SetTransform(D3DTS_WORLD, &m_matTerrainWorld);

    if ( m_adwOption[OPTION_WATER_SURFACE] )
    {
        // Stage 0 the vertex colour (type 0: the depth alpha), stage 1 the animated water texture in the
        // object colour, 180 alpha.
        int nFrame = GetWaterTextureFrame();
        g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ScaledColor(0xB4, m_vObjectColor, 255.0));
        g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX2);
        g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_CURRENT);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        g_RStateMgr.SetTexture(1, m_apWaterTexture[nFrame]);

        if ( (short)m_wCurrentRegion < 0 )
        {
            // In a dungeon: the portals of the current block and of its linked blocks, each in its
            // block's fog.
            g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
            g_RStateMgr.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

            IDungeon* pNav = static_cast<IDungeon*>(g_pRegionManager->GetRegionNav(m_wCurrentRegion));
            std::vector<DWORD> vecBlocks(*pNav->GetBlockList104(m_nCurrentInterior));   // 0xA105A0
            vecBlocks.push_back((DWORD)m_nCurrentInterior);
            for ( std::vector<DWORD>::iterator it = vecBlocks.begin(); it != vecBlocks.end(); ++it )
            {
                CRTDunBlock* pBlock = m_pDungeon->GetBlock(*it);
                LVector<D3DXVECTOR3>::Type& vecPortal = *pBlock->GetPortalVertices();
                if ( vecPortal.empty() )
                    continue;

                int nPortalFrame = GetWaterTextureFrame();
                // BUG(CL-1076): the portal id is taken as the portal's colour.
                DWORD dwPortalColor = (DWORD)pBlock->GetPortalId();
                g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, (dwPortalColor & 0x00FFFFFF) | 0xB4000000);
                g_RStateMgr.SetTexture(0, m_apWaterTexture[nPortalFrame]);
                FogParameter* pFog = pBlock->GetFogParameters();
                g_RStateMgr.SetRenderState(D3DRS_FOGCOLOR, pFog->dwColor);
                g_RStateMgr.SetRenderState(D3DRS_FOGSTART, FloatBits(pFog->fNear));
                g_RStateMgr.SetRenderState(D3DRS_FOGEND, FloatBits(pFog->fFar));
                g_RStateMgr.SetRenderState(D3DRS_FOGDENSITY, FloatBits(pFog->fDensity));
                IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
                pRenderer->SetFog(pFog->fNear, pFog->fFar, pFog->fDensity);

                // The four outline points (checked subscripts), the texture tiled every 200 units.
                STexturedVertex aVertex[4];
                for ( int i = 0; i < 4; ++i )
                    aVertex[i].vPosition = vecPortal[i];
                D3DXVECTOR3 vMin(1e38f, 1e38f, 1e38f);
                D3DXVECTOR3 vMax(-1e38f, -1e38f, -1e38f);
                for ( int i = 0; i < 4; ++i )
                {
                    D3DXVec3Minimize(&vMin, &vMin, &vecPortal[i]);   // 0x9F74C0
                    D3DXVec3Maximize(&vMax, &vMax, &vecPortal[i]);
                }
                float fSpanU = (float)((vMax.x - vMin.x) / 20.0 / 10.0 * 4.0);
                float fSpanV = (float)((vMax.z - vMin.z) / 20.0 / 10.0 * 4.0);
                aVertex[0].fU = 0.0f;   aVertex[0].fV = 0.0f;
                aVertex[1].fU = 0.0f;   aVertex[1].fV = fSpanV;
                aVertex[2].fU = fSpanU; aVertex[2].fV = fSpanV;
                aVertex[3].fU = fSpanU; aVertex[3].fV = 0.0f;
                g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(STexturedVertex));
            }
            g_RStateMgr.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
        }
        else
        {
            // In the field: the reflecting-water blocks (type 0) through their depth alpha.
            for ( int i = 0; i < m_nSortedBlocks; ++i )
            {
                SBlockCache* pBlock = m_ppSortedBlocks[i];
                if ( pBlock->mapData.byWaterType != 0 || !pBlock->mapData.byWaterFlag )
                    continue;
                g_RStateMgr.SetTexture(0, pBlock->pAlphaTexture);
                float fX = pBlock->vPosition.x;
                float fZ = pBlock->vPosition.z;
                float fHeight = pBlock->mapData.fWaterHeight;
                SWaterVertex aVertex[4];
                aVertex[0].vPosition = D3DXVECTOR3(fX, fHeight, fZ);
                aVertex[0].fU0 = 0.03125f; aVertex[0].fV0 = 0.96875f; aVertex[0].fU1 = 0.0f; aVertex[0].fV1 = 0.0f;
                aVertex[1].vPosition = D3DXVECTOR3(fX, fHeight, fZ + kBlockSize);
                aVertex[1].fU0 = 0.03125f; aVertex[1].fV0 = 0.03125f; aVertex[1].fU1 = 0.0f; aVertex[1].fV1 = 4.0f;
                aVertex[2].vPosition = D3DXVECTOR3(fX + kBlockSize, fHeight, fZ + kBlockSize);
                aVertex[2].fU0 = 0.96875f; aVertex[2].fV0 = 0.03125f; aVertex[2].fU1 = 4.0f; aVertex[2].fV1 = 4.0f;
                aVertex[3].vPosition = D3DXVECTOR3(fX + kBlockSize, fHeight, fZ);
                aVertex[3].fU0 = 0.96875f; aVertex[3].fV0 = 0.96875f; aVertex[3].fU1 = 4.0f; aVertex[3].fV1 = 0.0f;
                g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(SWaterVertex));
            }

            // The plain-water blocks (type 1): water201 in the texture factor's alpha.
            g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            g_RStateMgr.SetTexture(0, m_pWaterTexture2);
            g_RStateMgr.SetTexture(1, NULL);
            for ( int i = 0; i < m_nSortedBlocks; ++i )
            {
                SBlockCache* pBlock = m_ppSortedBlocks[i];
                if ( pBlock->mapData.byWaterType != 1 || !pBlock->mapData.byWaterFlag )
                    continue;
                float fX = pBlock->vPosition.x;
                float fZ = pBlock->vPosition.z;
                float fHeight = pBlock->mapData.fWaterHeight;
                STexturedVertex aVertex[4];
                aVertex[0].vPosition = D3DXVECTOR3(fX, fHeight, fZ);
                aVertex[0].fU = 0.0f; aVertex[0].fV = 0.0f;
                aVertex[1].vPosition = D3DXVECTOR3(fX, fHeight, fZ + kBlockSize);
                aVertex[1].fU = 0.0f; aVertex[1].fV = 4.0f;
                aVertex[2].vPosition = D3DXVECTOR3(fX + kBlockSize, fHeight, fZ + kBlockSize);
                aVertex[2].fU = 4.0f; aVertex[2].fV = 4.0f;
                aVertex[3].vPosition = D3DXVECTOR3(fX + kBlockSize, fHeight, fZ);
                aVertex[3].fU = 4.0f; aVertex[3].fV = 0.0f;
                g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertex, sizeof(STexturedVertex));
            }
        }
    }

    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

// 0xA2DC20 (DrawWaterSurfaces): the mirrored camera (pitch negated, the focus mirrored at the water)
// with the water plane as clip plane 0; from under the water the camera stays and the plane faces
// down. The field frustum is kept in frustum 3 meanwhile; particles are off.
void SWorld::DrawReflectionTexture(float fWaterHeight)
{
    IDirect3DSurface9* pReflectionSurface;
    m_pReflectionTexture->GetSurfaceLevel(0, &pReflectionSurface);
    IDirect3DDevice9* pDevice = g_RStateMgr.m_pDevice;
    IDirect3DSurface9* pOldTarget;
    pDevice->GetRenderTarget(0, &pOldTarget);
    IDirect3DSurface9* pOldDepth;
    pDevice->GetDepthStencilSurface(&pOldDepth);
    pDevice->SetRenderTarget(0, pReflectionSurface);
    pDevice->SetDepthStencilSurface(m_pReflectionDepth);
    m_bReflectionPass = 1;
    m_adwOption[OPTION_REFLECTION_PASS] = 1;
    BOOL bParticles = g_GlobalObj.IsParticleRenderEnabled();   // 0xBBDF90
    if ( bParticles )
        g_GlobalObj.SetParticleRenderEnabled(FALSE);           // 0xBBDAF0
    pDevice->Clear(0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);

    SGFXCamera savedCamera = m_camera2;     // 0x6D8000
    D3DXVECTOR3 vRight(1.0f, fWaterHeight, 0.0f);
    D3DXVECTOR3 vLeft(-1.0f, fWaterHeight, 0.0f);
    D3DXVECTOR3 vFront(0.0f, fWaterHeight, 1.0f);
    D3DXPLANE plane;
    if ( !m_bEyeBelowWater )
    {
        m_camera2.fPitch = -m_camera2.fPitch;
        m_camera2.vLookAt.y = fWaterHeight - m_camera2.vLookAt.y + fWaterHeight;
        D3DXPlaneFromPoints(&plane, &vRight, &vFront, &vLeft);   // 0x45E0D0 PlaneFromTriangle
    }
    else
    {
        D3DXPlaneFromPoints(&plane, &vLeft, &vFront, &vRight);
    }
    pDevice->SetClipPlane(0, plane);
    g_RStateMgr.SetRenderState(D3DRS_CLIPPLANEENABLE, 1);
    m_camera2.UpdateMatrices(!m_bReflectionPass);
    g_pCamera->ApplyCameraTransforms(&m_camera2);
    m_apFrustum[3]->Update(m_apFrustum[FRUSTUM_FIELD], FALSE);

    // The blocks sorted again for the mirrored camera into the second buffer.
    SBlockCache** ppSortedBlocks = m_ppSortedBlocks;
    int nSortedBlocks = m_nSortedBlocks;
    int nObjectBlocks = m_nObjectBlocks;
    m_ppSortedBlocks = m_ppReflectionBlocks;
    RebuildVisibleBlockOrder();
    DrawWorldScene();
    m_ppSortedBlocks = ppSortedBlocks;
    m_nSortedBlocks = nSortedBlocks;
    m_nObjectBlocks = nObjectBlocks;

    g_RStateMgr.SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
    m_apFrustum[FRUSTUM_FIELD]->Update(m_apFrustum[3], FALSE);
    m_camera2 = savedCamera;                // 0x80BEB0
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);
    pDevice->SetRenderTarget(0, pOldTarget);
    pDevice->SetDepthStencilSurface(pOldDepth);
    m_camera2.UpdateMatrices(!m_bReflectionPass);
    g_pCamera->ApplyCameraTransforms(&m_camera2);
    m_bReflectionPass = 0;
    m_adwOption[OPTION_REFLECTION_PASS] = 0;
    if ( bParticles )
        g_GlobalObj.SetParticleRenderEnabled(TRUE);
    pOldTarget->Release();
    pOldDepth->Release();
    pReflectionSurface->Release();
    g_GlobalObj.SetViewProjectionMatrices(&m_camera2.matView, &m_camera2.matProj);
}

// slot 5 (0xA2DA50): the frame's world: the sampler filters, the glow capture, the sky colours, the
// scene, the glow and the sun flare; the visible-slot table is cleared afterwards. The original returns the memset's
// result (the slot table, never NULL after OnDeviceRestored); callers only pass it on.
int SWorld::Draw(BYTE byPass)
{
    g_RStateMgr.SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, FALSE);
    if ( m_adwOption[OPTION_WIREFRAME] )
    {
        g_RStateMgr.m_pDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
        g_RStateMgr.SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
    }
    else
    {
        g_RStateMgr.SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    }
    m_bReflectionPass = 0;
    m_adwOption[24] = 0;   // 0xA2DAAB: [this+0x2EB0] = option 24 (the reflection pass), not 22 (the characters)
    m_bDrawing = 1;
    s_byDrawPass = byPass;
    SetLinearSamplerFilters(2);

    BeginGlowCapture();
    m_atmosphere.UpdateSkyColors(&m_vSkyHorizonColor, &m_vSkyTopColor, &m_vSunPosition, &m_vSunColor,
                                 &m_vSunGlowColor, m_fSkyGradient, m_fSunGlowSize, m_dwFogColor);
    DrawWorldScene();
    ApplyGlow();
    if ( !m_adwOption[OPTION_MODEL_LOD] && m_adwOption[OPTION_SUN_FLARE] && !m_bReflectionPass
         && m_adwOption[OPTION_TERRAIN_DETAIL] == 1 && (short)m_wCurrentRegion >= 0 )
    {
        DrawSunFlare();
    }
    g_RStateMgr.SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    g_RStateMgr.SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    memset(m_visibleSlots.pfHorizon, 0, sizeof(float) * m_visibleSlots.nWidth);
    m_bDrawing = 0;
    return TRUE;
}

// --- the glow (OPTION_GLOW; Draw) --------------------------------------------------------------------

namespace
{
    // A screen-space vertex with one texture coordinate (D3DFVF_XYZRHW | D3DFVF_TEX1): ApplyGlow's quads.
    struct SGlowVertex
    {
        enum { FVF = D3DFVF_XYZRHW | D3DFVF_TEX1 };

        float fX;       // +0x00 pixels
        float fY;       // +0x04
        float fZ;       // +0x08
        float fRhw;     // +0x0C
        float fU;       // +0x10
        float fV;       // +0x14
    };
    C_ASSERT(sizeof(SGlowVertex) == 24);

    void SetGlowVertex(SGlowVertex& vertex, float fX, float fY, float fRhw, float fU, float fV)
    {
        vertex.fX = fX;
        vertex.fY = fY;
        vertex.fZ = 0.0f;
        vertex.fRhw = fRhw;
        vertex.fU = fU;
        vertex.fV = fV;
    }

    // A grey D3DCOLOR (b, b, b) without alpha.
    DWORD GreyColor(BYTE byGrey)
    {
        return ((DWORD)byGrey << 16) | ((DWORD)byGrey << 8) | byGrey;
    }

    // ApplyGlow's draw of the quad (a fan of two triangles).
    void DrawGlowQuad(const SGlowVertex* pQuad)
    {
        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, pQuad, sizeof(SGlowVertex));
    }

    // ApplyGlow's blur: the quad drawn again for taps 1 and 2 of pdwTapAlpha, each moved by
    // +-(tap * byStep) / 5 along x (bVertical false) or y, with the tap's alpha over dwGrey.
    void DrawGlowBlurTaps(SGlowVertex* pQuad, const DWORD* pdwTapAlpha, BYTE byStep, DWORD dwGrey, bool bVertical)
    {
        for ( int nTap = 0; nTap < 2; ++nTap )
        {
            int nSteps = (nTap + 1) * byStep;
            float fOffset = (float)((double)nSteps / 10.0 + (double)nSteps / 10.0);
            g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, dwGrey | pdwTapAlpha[nTap + 1]);
            for ( int i = 0; i < 4; ++i )
                (bVertical ? pQuad[i].fY : pQuad[i].fX) += fOffset;
            DrawGlowQuad(pQuad);
            for ( int i = 0; i < 4; ++i )
                (bVertical ? pQuad[i].fY : pQuad[i].fX) -= fOffset + fOffset;
            DrawGlowQuad(pQuad);
            for ( int i = 0; i < 4; ++i )
                (bVertical ? pQuad[i].fY : pQuad[i].fX) += fOffset;
        }
    }
}

// 0x9FB180
void SWorld::BeginGlowCapture()
{
    if ( !m_adwOption[OPTION_GLOW] )
        return;
    if ( m_pScreenTexture )
    {
        g_RStateMgr.m_pDevice->GetRenderTarget(0, &m_pSavedRenderTarget);
        m_pScreenTexture->GetSurfaceLevel(0, &m_pScreenSurface);
        g_RStateMgr.m_pDevice->SetRenderTarget(0, m_pScreenSurface);
    }
    else
    {
        m_adwOption[OPTION_GLOW] = 0;
    }
}

// 0xA1D790
void SWorld::ApplyGlow()
{
    if ( !m_adwOption[OPTION_GLOW] )
        return;

    // The 512x512 quad (its second corner at x 512, the others at 511.5, as in the original).
    SGlowVertex aQuad[4];
    SetGlowVertex(aQuad[0], -0.5f, -0.5f, 0.1f, 0.0f, 0.0f);
    SetGlowVertex(aQuad[1], 512.0f, -0.5f, 0.1f, 1.0f, 0.0f);
    SetGlowVertex(aQuad[2], 511.5f, 511.5f, 0.1f, 1.0f, 1.0f);
    SetGlowVertex(aQuad[3], -0.5f, 511.5f, 0.1f, 0.0f, 1.0f);

    IDirect3DSurface9* pSavedDepth;
    g_RStateMgr.m_pDevice->GetDepthStencilSurface(&pSavedDepth);
    g_RStateMgr.m_pDevice->SetDepthStencilSurface(NULL);
    m_pScreenSurface->Release();

    // The frame into glow texture 1, modulated by the brightness grey.
    IDirect3DSurface9* pSurface;
    m_pGlowTexture1->GetSurfaceLevel(0, &pSurface);
    g_RStateMgr.m_pDevice->SetRenderTarget(0, pSurface);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetFVF(SGlowVertex::FVF);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, GreyColor(m_byGlowBrightness));
    g_RStateMgr.SetTexture(0, m_pScreenTexture);
    DrawGlowQuad(aQuad);
    pSurface->Release();

    // Glow texture 1 less the threshold, blurred across into glow texture 2 (added with the taps' alpha).
    m_pGlowTexture2->GetSurfaceLevel(0, &pSurface);
    g_RStateMgr.m_pDevice->SetRenderTarget(0, pSurface);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    g_RStateMgr.m_pDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
    g_RStateMgr.SetTexture(0, m_pGlowTexture1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SUBTRACT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    const DWORD dwThreshold = GreyColor(m_byGlowThreshold);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, dwThreshold | m_adwGlowBlurAlpha[0][0]);
    DrawGlowQuad(aQuad);
    DrawGlowBlurTaps(aQuad, m_adwGlowBlurAlpha[0], m_byGlowBlurStep, dwThreshold, false);
    pSurface->Release();

    // Glow texture 2 blurred down into glow texture 1.
    m_pGlowTexture1->GetSurfaceLevel(0, &pSurface);
    g_RStateMgr.m_pDevice->SetRenderTarget(0, pSurface);
    g_RStateMgr.m_pDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
    g_RStateMgr.SetTexture(0, m_pGlowTexture2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, m_adwGlowBlurAlpha[1][0]);
    DrawGlowQuad(aQuad);
    DrawGlowBlurTaps(aQuad, m_adwGlowBlurAlpha[1], m_byGlowBlurStep, 0, true);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

    // Back to the frame's render target and depth buffer.
    g_RStateMgr.m_pDevice->SetRenderTarget(0, m_pSavedRenderTarget);
    g_RStateMgr.m_pDevice->SetDepthStencilSurface(pSavedDepth);
    pSavedDepth->Release();
    pSurface->Release();
    m_pSavedRenderTarget->Release();
    g_RStateMgr.SetFVF(SGlowVertex::FVF);

    // The captured frame over the whole back buffer (the 0.1 rhw of the glow quad kept).
    SetGlowVertex(aQuad[0], -0.5f, -0.5f, 0.1f, 0.0f, 0.0f);
    SetGlowVertex(aQuad[1], g_fBackBufferWidth - 0.5f, -0.5f, 0.1f, 1.0f, 0.0f);
    SetGlowVertex(aQuad[2], g_fBackBufferWidth - 0.5f, g_fBackBufferHeight - 0.5f, 0.1f, 1.0f, 1.0f);
    SetGlowVertex(aQuad[3], -0.5f, g_fBackBufferHeight - 0.5f, 0.1f, 0.0f, 1.0f);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTexture(0, m_pScreenTexture);
    DrawGlowQuad(aQuad);

    // The glow over it: the glow's alpha against the frame's grey blend factor.
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, ((DWORD)m_byGlowAlpha << 24) | 0x808080);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_BLENDFACTOR, 0xFF000000 | GreyColor(m_byGlowBlendFactor));
    g_RStateMgr.SetTexture(0, m_pGlowTexture1);
    DrawGlowQuad(aQuad);

    // The usual states back.
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
}

// slot 6 (0x9F7020): the offset of the current region from wRegionId (slot 7).
bool SWorld::GetOffsetFromCurrentRegion(WORD wRegionId, D3DXVECTOR3* pOut)
{
    return GetRegionOffset(m_wCurrentRegion, wRegionId, pOut);
}

// slot 7 (0x9FC110; does not use the object): the offset of region wRegionId from region
// wOriginRegionId, 1920 per index step on X (low byte) and Z (high byte); (0, 0, 0) and false when
// either is a dungeon region.
bool SWorld::GetRegionOffset(WORD wRegionId, WORD wOriginRegionId, D3DXVECTOR3* pOut)
{
    if ( (short)wRegionId < 0 || (short)wOriginRegionId < 0 )
    {
        pOut->z = 0.0f;
        pOut->y = 0.0f;
        pOut->x = 0.0f;
        return false;
    }
    pOut->x = (float)((double)(LOBYTE(wRegionId) - LOBYTE(wOriginRegionId)) * 1920.0);
    pOut->z = (float)(1920.0 * (double)(HIBYTE(wRegionId) - HIBYTE(wOriginRegionId)));
    pOut->y = 0.0f;
    return true;
}

// slot 8 (0x9FB150): the field or the dungeon view frustum, by *pwRegionId (the current region when
// NULL).
CFrustum* SWorld::FindRegion(const WORD* pwRegionId)
{
    bool bField = pwRegionId ? (short)*pwRegionId >= 0 : (short)m_wCurrentRegion >= 0;
    return bField ? m_apFrustum[FRUSTUM_FIELD] : m_apFrustum[FRUSTUM_DUNGEON];
}

// slot 9 (0x9EF420)
void SWorld::SetFileManagers(IFileManager* pMapFM, IFileManager* pDataFM)
{
    m_pMapFM = pMapFM;
    m_pDataFM = pDataFM;
}

// slot 10 (0x9EF440)
void SWorld::SetTextureCacheCallbacks(PFN_ACQUIRE_TEXTURE pfnAcquire, PFN_RELEASE_TEXTURE pfnRelease)
{
    m_pfnAcquireTexture = pfnAcquire;
    m_pfnReleaseTexture = pfnRelease;
}

// slot 11 (0x9EF460)
void SWorld::SetControlBinder(PFN_BIND_CONTROL pfnBind)
{
    m_pfnBindControl = pfnBind;
}

// slot 12 (0x9F66A0; index SetExtendedContext): CGame's render-phase callback hands over its camera
// distance index in phase 2 (0x84C700).
void SWorld::SetCameraDistanceIndex(fast_multi_map<DWORD, DWORD>* pIndex)
{
    m_pCameraDistanceIndex = pIndex;
}

// slot 17 (0xA30280)
void SWorld::SetObjectContext(DWORD dwContext)
{
    m_dwObjectContext = dwContext;
}

// slot 18 (0xA30290)
DWORD SWorld::GetObjectContext()
{
    return m_dwObjectContext;
}

// slot 19 (0xA302A0)
float SWorld::GetTimeOfDay()
{
    return m_fTimeOfDay;
}

// slot 20 (0x9F6FB0): the second argument is not used.
void SWorld::SetTimeOfDay(float fDayFraction, int /*nUnused*/)
{
    m_fTimeOfDay = fDayFraction;
}

// slot 21 (0xA302B0)
void SWorld::SetMoonPhase(short nPhase)
{
    m_wMoonPhase = (WORD)nPhase;
}

// --- the shadows (DynamicShadow.cpp; slots 22 .. 26) ------------------------------------------------

// 0x00EF1EB0
SShadowBatchList SWorld::s_shadowBatches;

namespace
{
    // 0x01101580: the block of the last FindShadowNeighbourhood and the three towards its nearest
    // corner; 0x00EF1EAC: their count (always 4). No reader found.
    DWORD s_adwShadowNeighbourKeys[4];
    int   s_nShadowNeighbourKeys;
    // 0x00EF1DD8 / 0x00EF1DD4: the view and the view * projection of the shadow being drawn (the
    // gathers' texture coordinates; they point at the drawing function's locals or at a shadow slot).
    const D3DXMATRIX* s_pmatShadowView;
    const D3DXMATRIX* s_pmatShadowViewProj;
    // 0x00EF1DDC: the shadow slot's light distance (GatherShadowSlotTriangles); 0x00EF1FF4: its light
    // offset (no reader found).
    float       s_fShadowLightDistance;
    D3DXVECTOR3 s_vShadowLightOffset;
    // 0x00EF1DD0: the frustum of the shadow being drawn (no reader found); 0x01101590 / 0x01101594: the
    // frustums slots 22 / 23 put there (never written: NULL).
    CFrustum*   s_pShadowFrustum;
    CFrustum*   s_apProjectedShadowFrustum[2];
    // 0x0110192C: the shadow slots RenderObjectShadowTargets filled this frame.
    int         s_nShadowSlotsUsed;

    // The shadow slots' texture copy: the 96x96 shadow map's inside into the 32x32 texture (0x00EC584C).
    const RECT s_rcShadowTexture = { 1, 1, 30, 30 };
    // The objects farther than this get no shadow-map shadow (RenderObjectShadowTargets).
    const DWORD kShadowTargetMaxDistance = 3000;
    // CICharactor::OnEntityMessage: the engine model of the character.
    const DWORD MSG_QUERY_MODEL = 0x10000001;

    // The world transform (the render-state cache's copy too) moved to (fX, fY, fZ).
    void SetWorldTranslation(float fX, float fY, float fZ)
    {
        D3DXMATRIX matWorld;
        D3DXMatrixTranslation(&matWorld, fX, fY, fZ);
        g_RStateMgr.m_pTransformCache->matWorld = matWorld;
        g_RStateMgr.m_pDevice->SetTransform(D3DTS_WORLD, &matWorld);
    }

    // A terrain block key of block (nBlockX, nBlockZ) (12 bits each).
    DWORD MakeBlockKey(int nBlockX, int nBlockZ)
    {
        return ((DWORD)(nBlockX & 0xFFF) << 8) | ((DWORD)(nBlockZ & 0xFFF) << 20);
    }

    // Slots 22 / 23: the view from 1000 below *pPosition up to it (turned by fAngle about y), the
    // fSize x fSize orthographic projection; the gathers' matrices pointed at them.
    void BuildProjectedShadowView(const D3DXVECTOR3* pPosition, float fSize, float fAngle, D3DXMATRIX* pView,
                                  D3DXMATRIX* pViewProj)
    {
        D3DXVECTOR3 vEye(pPosition->x, pPosition->y - 1000.0f, pPosition->z);
        D3DXMATRIX matRotation;
        // 0x43CDA0 (Matrix44_RotationY): _13 = sin, _31 = -sin, the transpose of D3DXMatrixRotationY.
        Matrix44_RotationY(reinterpret_cast<Matrix44*>(&matRotation), fAngle);
        // (1, 0, 0) through the rotation: the view's up.
        D3DXVECTOR3 vUp(matRotation._11 + matRotation._41, matRotation._12 + matRotation._42,
                        matRotation._13 + matRotation._43);
        s_pmatShadowView = pView;
        s_pmatShadowViewProj = pViewProj;
        D3DXMatrixLookAtLH(pView, &vEye, pPosition, &vUp);
        D3DXMATRIX matProjection;
        D3DXMatrixOrthoLH(&matProjection, fSize, fSize, 1.0f, 10000.0f);
        D3DXMatrixMultiply(pViewProj, pView, &matProjection);
    }

    // Slots 22 / 23 and RenderShadowSlotDecal: every batch of SWorld::s_shadowBatches at its block, its
    // quads as fans; with pTransform the texture coordinates are first moved / flipped as it says (in
    // the batch).
    void DrawShadowBatches(const SDecalObj2* pTransform)
    {
        for ( int nBatch = 0; nBatch < SWorld::s_shadowBatches.nCount; ++nBatch )
        {
            SShadowTriangleBatch& batch = SWorld::s_shadowBatches.aBatch[nBatch];
            SetWorldTranslation(batch.vBlockPosition.x, batch.vBlockPosition.y, batch.vBlockPosition.z);
            const int nQuads = (int)batch.vecVertex.size() >> 2;
            for ( int nQuad = 0; nQuad < nQuads; ++nQuad )
            {
                SDecalVertex* pQuad = &batch.vecVertex[4 * nQuad];
                if ( pTransform )
                {
                    if ( pTransform->bUVTransform )
                    {
                        for ( int i = 0; i < 4; ++i )
                        {
                            pQuad[i].fU = pQuad[i].fU * pTransform->fUScale + pTransform->fUOffset;
                            pQuad[i].fV = pQuad[i].fV * pTransform->fVScale + pTransform->fVOffset;
                        }
                    }
                    if ( pTransform->bFlipU )
                    {
                        for ( int i = 0; i < 4; ++i )
                            pQuad[i].fU = 1.0f - pQuad[i].fU;
                    }
                }
                g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, pQuad, sizeof(SDecalVertex));
            }
        }
    }

    // A vertex of a gathered terrain quad (the colour and the texture coordinates are set by the
    // caller).
    SDecalVertex MakeShadowVertex(float fX, float fY, float fZ)
    {
        SDecalVertex vertex;
        vertex.vPosition = D3DXVECTOR3(fX, fY, fZ);
        vertex.dwColor = 0;     // the original leaves the stack's garbage (no stage reads the diffuse)
        vertex.fU = 0.0f;
        vertex.fV = 0.0f;
        return vertex;
    }

    // The gathers' quad of cell (nCellX, nCellZ) of pBlock in the block's frame: (x, z), (x, z + 1),
    // (x + 1, z + 1), (x + 1, z).
    void GetTerrainCellQuad(const SBlockCache* pBlock, int nCellX, int nCellZ, SDecalVertex* pQuad)
    {
        const SMapVertex* pVertex = pBlock->mapData.aVertex;
        const int nSide = SBlockMapData::kVerticesPerSide;
        const float fX0 = (float)((double)nCellX * 20.0);
        const float fX1 = (float)((double)(nCellX + 1) * 20.0);
        const float fZ0 = (float)((double)nCellZ * 20.0);
        const float fZ1 = (float)((double)(nCellZ + 1) * 20.0);
        pQuad[0] = MakeShadowVertex(fX0, pVertex[nCellZ * nSide + nCellX].fHeight, fZ0);
        pQuad[1] = MakeShadowVertex(fX0, pVertex[(nCellZ + 1) * nSide + nCellX].fHeight, fZ1);
        pQuad[2] = MakeShadowVertex(fX1, pVertex[(nCellZ + 1) * nSide + nCellX + 1].fHeight, fZ1);
        pQuad[3] = MakeShadowVertex(fX1, pVertex[nCellZ * nSide + nCellX + 1].fHeight, fZ0);
    }

    // The gathers' batch order of a quad: as it is on the cells of the checkerboard's parity, else
    // starting from its last corner (the other diagonal of the fan).
    void AppendShadowQuad(SShadowTriangleBatch* pBatch, const SDecalVertex* pQuad, int nCellX, int nCellZ)
    {
        if ( nCellX % 2 == nCellZ % 2 )
        {
            for ( int i = 0; i < 4; ++i )
                pBatch->vecVertex.push_back(pQuad[i]);
        }
        else
        {
            pBatch->vecVertex.push_back(pQuad[3]);
            for ( int i = 0; i < 3; ++i )
                pBatch->vecVertex.push_back(pQuad[i]);
        }
    }

    // The gathers' first cell: the terrain cell (in the world's 20-unit grid) of (fX, fZ) given the block
    // that holds it.
    void GetTerrainCell(const SBlockCache* pBlock, float fX, float fZ, int* pnCellX, int* pnCellZ)
    {
        float fRelativeX = fX - pBlock->vPosition.x;
        float fRelativeZ = fZ - pBlock->vPosition.z;
        *pnCellX = 16 * (int)((pBlock->dwKey >> 8) & 0xFFF) - (int)(fRelativeX / -20.0);
        *pnCellZ = 16 * (int)(pBlock->dwKey >> 20) - (int)(fRelativeZ / -20.0);
    }
}

// 0x9ECFD0
void ComputeRegionPositionDelta(const WORD* pwRegion, const D3DXVECTOR3* pPos, D3DXVECTOR3* pOut)
{
    g_World.GetOffsetFromCurrentRegion(*pwRegion, pOut);
    *pOut = *pPos - *pOut;
}

// 0x9EF640
BOOL SWorld::FindShadowNeighbourhood(DWORD* pdwKey, SBlockCacheHandle* pHandle, const D3DXVECTOR3* pPos)
{
    DWORD dwKey;
    *pdwKey = *PositionToBlockKey(&dwKey, pPos);
    if ( !pHandle->Acquire((*pdwKey >> 8) & 0xFFF, *pdwKey >> 20) )
        return FALSE;

    const int nBlockX = (int)(*pdwKey >> 8);   // the neighbours' keys keep 12 bits of x +- 1
    const int nBlockZ = (int)(*pdwKey >> 20);
    s_adwShadowNeighbourKeys[0] = *pdwKey;
    float fBlockX = pPos->x / 320.0f;
    float fBlockZ = pPos->z / 320.0f;
    float fFractionZ = fBlockZ - (float)floor(fBlockZ);
    float fFractionX = fBlockX - (float)floor(fBlockX);
    s_nShadowNeighbourKeys = 4;
    const int nStepX = fFractionX < 0.5f ? -1 : 1;
    const int nStepZ = fFractionZ >= 0.5f ? 1 : -1;
    s_adwShadowNeighbourKeys[1] = MakeBlockKey(nBlockX + nStepX, nBlockZ);
    s_adwShadowNeighbourKeys[2] = MakeBlockKey(nBlockX, nBlockZ + nStepZ);
    s_adwShadowNeighbourKeys[3] = MakeBlockKey(nBlockX + nStepX, nBlockZ + nStepZ);
    return TRUE;
}

// 0x9F0D40
void SWorld::GatherTerrainTriangles(D3DXVECTOR3 vCenter, float fRadius, SDecalObj2* pMesh)
{
    pMesh->nTriangleCount = 0;
    pMesh->nVertexCount = 0;
    DWORD dwKey;
    SBlockCacheHandle centerHandle = { 0, NULL };
    if ( FindShadowNeighbourhood(&dwKey, &centerHandle, &vCenter) )
    {
        int nCenterX, nCenterZ;
        GetTerrainCell(centerHandle.pBlock, vCenter.x, vCenter.z, &nCenterX, &nCenterZ);
        const int nRange = (int)(fRadius / 20.0 + 1.0);
        for ( int nZ = nCenterZ - nRange; nZ <= nCenterZ + nRange; ++nZ )
        {
            const int nCellZ = nZ % 16;
            for ( int nX = nCenterX - nRange; nX <= nCenterX + nRange; ++nX )
            {
                const int nCellX = nX % 16;
                DWORD dwCellKey = MakeBlockKey(nX / 16, nZ / 16);
                SBlockCacheHandle cellHandle = { 0, NULL };
                SBlockCache* pBlock = cellHandle.Acquire((dwCellKey >> 8) & 0xFFF, dwCellKey >> 20);
                // A cell that does not fit the mesh's 256 vertices / 768 indices is left out (the
                // original writes past them).
                if ( pBlock && pMesh->nVertexCount + 4 <= SDecalObj2::kMaxVertices
                     && 3 * (pMesh->nTriangleCount + 2) <= SDecalObj2::kMaxIndices )
                {
                    const UINT nFirst = pMesh->nVertexCount;
                    pMesh->nVertexCount += 4;
                    const UINT nTriangle = pMesh->nTriangleCount;
                    pMesh->nTriangleCount += 2;

                    SDecalVertex aQuad[4];
                    GetTerrainCellQuad(pBlock, nCellX, nCellZ, aQuad);
                    SDecalVertex* pVertex = &pMesh->aVertex[nFirst];
                    // Off the checkerboard's parity the corners move one place on: (x, z + 1) first.
                    const int anOrder[2][4] = { { 0, 1, 2, 3 }, { 3, 0, 1, 2 } };
                    const int* pnOrder = anOrder[nCellX % 2 == nCellZ % 2 ? 0 : 1];
                    for ( int i = 0; i < 4; ++i )
                    {
                        pVertex[pnOrder[i]].vPosition = aQuad[i].vPosition + pBlock->vPosition;
                    }
                    WORD* pwIndex = &pMesh->awIndex[3 * nTriangle];
                    pwIndex[0] = (WORD)nFirst;
                    pwIndex[1] = (WORD)(nFirst + 1);
                    pwIndex[2] = (WORD)(nFirst + 2);
                    pwIndex[3] = (WORD)nFirst;
                    pwIndex[4] = (WORD)(nFirst + 2);
                    pwIndex[5] = (WORD)(nFirst + 3);
                }
                cellHandle.Release();
            }
        }
    }
    centerHandle.Release();
}

// 0x9F2F80: the cells within (int)(fRadius / 20) (no extra cell).
void SWorld::GatherShadowSlotTriangles(float fX, float fY, float fZ, float fRadius)
{
    s_shadowBatches.nCount = 0;
    DWORD dwKey;
    SBlockCacheHandle centerHandle = { 0, NULL };
    D3DXVECTOR3 vCenter(fX, fY, fZ);
    if ( FindShadowNeighbourhood(&dwKey, &centerHandle, &vCenter) )
    {
        int nCenterX, nCenterZ;
        GetTerrainCell(centerHandle.pBlock, fX, fZ, &nCenterX, &nCenterZ);
        const int nRange = (int)(fRadius / 20.0);
        for ( int nZ = nCenterZ - nRange; nZ <= nCenterZ + nRange; ++nZ )
        {
            const int nCellZ = nZ % 16;
            for ( int nX = nCenterX - nRange; nX <= nCenterX + nRange; ++nX )
            {
                const int nCellX = nX % 16;
                DWORD dwCellKey = MakeBlockKey(nX / 16, nZ / 16);
                SBlockCacheHandle cellHandle = { 0, NULL };
                SBlockCache* pBlock = cellHandle.Acquire((dwCellKey >> 8) & 0xFFF, dwCellKey >> 20);
                // The cells of a block the batch list has no room for are left out.
                SShadowTriangleBatch* pBatch =
                    pBlock ? s_shadowBatches.FindOrAppend(dwCellKey, &pBlock->vPosition) : NULL;
                if ( pBatch )
                {
                    SDecalVertex aQuad[4];
                    GetTerrainCellQuad(pBlock, nCellX, nCellZ, aQuad);

                    // The corners from the light: the ones nearer than the light's distance count as
                    // before it; the alpha falls from 150 to 0 over 150 / 9 behind it.
                    D3DXVECTOR3 avRelative[4];
                    int nBeforeLight = 0;
                    for ( int i = 0; i < 4; ++i )
                    {
                        avRelative[i] = aQuad[i].vPosition + pBlock->vPosition - vCenter;
                        D3DXVECTOR3 vLight;
                        D3DXVec3TransformCoord(&vLight, &avRelative[i], s_pmatShadowView);
                        if ( s_fShadowLightDistance > vLight.z )
                            nBeforeLight |= 1 << i;
                        float fFade = (vLight.z - s_fShadowLightDistance - 12.0f) * 9.0f;
                        if ( fFade < 0.0f )
                            fFade = 0.0f;
                        else if ( fFade > 150.0f )
                            fFade = 150.0f;
                        aQuad[i].dwColor = (DWORD)(__int64)(150.0f - fFade) << 24;
                    }
                    if ( nBeforeLight != 15 )
                    {
                        for ( int i = 0; i < 4; ++i )
                        {
                            D3DXVECTOR3 vProjected;
                            D3DXVec3TransformCoord(&vProjected, &avRelative[i], s_pmatShadowViewProj);
                            aQuad[i].fU = vProjected.x * 0.5f + 0.5f;
                            aQuad[i].fV = 0.5f - vProjected.y * 0.5f;
                        }
                        AppendShadowQuad(pBatch, aQuad, nCellX, nCellZ);
                    }
                }
                cellHandle.Release();
            }
        }
    }
    centerHandle.Release();
}

// 0x9F3C10: the texture coordinates are the world corners through s_pmatShadowViewProj (no division by
// w: the projection is orthographic).
void SWorld::GatherProjectedTriangles(float fX, float fY, float fZ, float fSize, float /*fAngle*/)
{
    s_shadowBatches.nCount = 0;
    DWORD dwKey;
    SBlockCacheHandle centerHandle = { 0, NULL };
    D3DXVECTOR3 vCenter(fX, fY, fZ);
    if ( FindShadowNeighbourhood(&dwKey, &centerHandle, &vCenter) )
    {
        int nCenterX, nCenterZ;
        GetTerrainCell(centerHandle.pBlock, fX, fZ, &nCenterX, &nCenterZ);
        const int nRange = (int)(fSize / 20.0 + 1.0);
        const D3DXMATRIX& matViewProj = *s_pmatShadowViewProj;
        for ( int nZ = nCenterZ - nRange; nZ <= nCenterZ + nRange; ++nZ )
        {
            const int nCellZ = nZ % 16;
            for ( int nX = nCenterX - nRange; nX <= nCenterX + nRange; ++nX )
            {
                const int nCellX = nX % 16;
                DWORD dwCellKey = MakeBlockKey(nX / 16, nZ / 16);
                SBlockCacheHandle cellHandle = { 0, NULL };
                SBlockCache* pBlock = cellHandle.Acquire((dwCellKey >> 8) & 0xFFF, dwCellKey >> 20);
                // The cells of a block the batch list has no room for are left out.
                SShadowTriangleBatch* pBatch =
                    pBlock ? s_shadowBatches.FindOrAppend(dwCellKey, &pBlock->vPosition) : NULL;
                if ( pBatch )
                {
                    SDecalVertex aQuad[4];
                    GetTerrainCellQuad(pBlock, nCellX, nCellZ, aQuad);
                    for ( int i = 0; i < 4; ++i )
                    {
                        D3DXVECTOR3 vWorld = aQuad[i].vPosition + pBlock->vPosition;
                        float fProjectedX = matViewProj._11 * vWorld.x + vWorld.y * matViewProj._21
                                          + vWorld.z * matViewProj._31 + matViewProj._41;
                        float fProjectedY = matViewProj._22 * vWorld.y + vWorld.x * matViewProj._12
                                          + matViewProj._32 * vWorld.z + matViewProj._42;
                        aQuad[i].fU = fProjectedX * 0.5f + 0.5f;
                        aQuad[i].fV = fProjectedY * 0.5f + 0.5f;
                    }
                    AppendShadowQuad(pBatch, aQuad, nCellX, nCellZ);
                }
                cellHandle.Release();
            }
        }
    }
    centerHandle.Release();
}

// slot 22 (0x9F42D0; RenderObjectShadowDecals, the characters' and effects' shadows): pTexture on the
// terrain under *pPosition (fSize square, turned by fAngle) in dwColor; with bOnWater the square also on
// the plain water of the block (0.1 up); pTransform: the texture-coordinate transform of a decal.
void SWorld::RenderProjectedShadow(IDirect3DTexture9* pTexture, const D3DXVECTOR3* pPosition, float fSize,
                                   float fAngle, D3DCOLOR dwColor, BOOL bOnWater, const SDecalObj2* pTransform)
{
    ++m_nTextureLodGeneration;
    D3DXMATRIX matView;
    D3DXMATRIX matViewProj;
    s_pShadowFrustum = s_apProjectedShadowFrustum[0];
    BuildProjectedShadowView(pPosition, fSize, fAngle, &matView, &matViewProj);
    GatherProjectedTriangles(pPosition->x, pPosition->y, pPosition->z, fSize, fAngle);

    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, dwColor);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTexture(0, pTexture);
    g_RStateMgr.SetFVF(SDecalVertex::FVF);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    DrawShadowBatches(pTransform);
    s_pShadowFrustum = NULL;

    if ( bOnWater )
    {
        SBlockCacheHandle handle = { 0, NULL };
        DWORD dwKey;
        PositionToBlockKey(&dwKey, pPosition);
        SBlockCache* pBlock = handle.Acquire((dwKey >> 8) & 0xFFF, dwKey >> 20);
        if ( pBlock && pBlock->mapData.byWaterType == 1 && pBlock->mapData.byWaterFlag )
        {
            SetWorldTranslation(0.0f, 0.1f, 0.0f);
            const float fHalf = fSize * 0.5f;
            SDecalVertex aQuad[4];
            aQuad[0] = MakeShadowVertex(pPosition->x - fHalf, pPosition->y, pPosition->z - fHalf);
            aQuad[1] = MakeShadowVertex(pPosition->x - fHalf, pPosition->y, pPosition->z + fHalf);
            aQuad[2] = MakeShadowVertex(pPosition->x + fHalf, pPosition->y, pPosition->z + fHalf);
            aQuad[3] = MakeShadowVertex(pPosition->x + fHalf, pPosition->y, pPosition->z - fHalf);
            aQuad[1].fU = 1.0f;
            aQuad[2].fU = 1.0f;
            aQuad[2].fV = 1.0f;
            aQuad[3].fV = 1.0f;
            g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aQuad, sizeof(SDecalVertex));
        }
        handle.Release();
    }

    g_RStateMgr.SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
}

// slot 23 (0x9F4BB0): like slot 22 with a second texture: stage 0 the colour of pTexture, stage 1
// pTexture2's alpha times dwColor's (stage 1 reads the first coordinates). The last three arguments are
// not read.
void SWorld::RenderProjectedShadowWithTexture(IDirect3DTexture9* pTexture, IDirect3DTexture9* pTexture2,
                                              const D3DXVECTOR3* pPosition, float fSize, float fAngle,
                                              D3DCOLOR dwColor, DWORD /*dwUnused6*/, DWORD /*dwUnused7*/,
                                              DWORD /*dwUnused8*/)
{
    ++m_nTextureLodGeneration;
    D3DXMATRIX matView;
    D3DXMATRIX matViewProj;
    s_pShadowFrustum = s_apProjectedShadowFrustum[1];
    BuildProjectedShadowView(pPosition, fSize, fAngle, &matView, &matViewProj);
    GatherProjectedTriangles(pPosition->x, pPosition->y, pPosition->z, fSize, fAngle);

    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, dwColor);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetTexture(0, pTexture);
    g_RStateMgr.SetTexture(1, pTexture2);
    // The format says two coordinate sets but the vertices (24 bytes) have one; stage 1 reads set 0.
    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 0);
    DrawShadowBatches(NULL);
    s_pShadowFrustum = NULL;

    g_RStateMgr.SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
    g_RStateMgr.SetTexture(1, NULL);
}

// 0x9F35F0
void SWorld::RenderShadowSlotDecal(SShadowSlot* pSlot, const D3DXVECTOR3* /*pLightDirection*/)
{
    CIEntity* pEntity = g_pEntityManager->FindEntity(pSlot->dwObjectId);
    if ( !pEntity )
        return;
    ICompoundObj* pModel = reinterpret_cast<ICompoundObj*>(pEntity->OnEntityMessage(MSG_QUERY_MODEL, 0));
    if ( !pModel )
        return;

    ++m_nTextureLodGeneration;
    s_vShadowLightOffset = pSlot->vLightOffset;
    s_fShadowLightDistance = pSlot->fDistance;
    s_pmatShadowView = &pSlot->matView;
    s_pmatShadowViewProj = &pSlot->matViewProj;
    s_pShadowFrustum = pSlot->pFrustum;

    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_RStateMgr.SetFVF(SDecalVertex::FVF);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_RStateMgr.SetTexture(0, pSlot->pTexture);
    g_RStateMgr.SetTexture(1, NULL);
    g_RStateMgr.SetTexture(2, NULL);

    D3DXVECTOR3 vPosition;
    pModel->GetPosition(vPosition);
    GatherShadowSlotTriangles(vPosition.x, vPosition.y, vPosition.z, 100.0f);
    DrawShadowBatches(NULL);

    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
}

// slot 24 (0xA182F0; CGWorld with the objects near the camera by distance): OPTION_SHADOW 1: the round
// shadow (skybox\shadowsphere.ddj, slot 22) under each of the first 10 visible characters, its size their
// reference height + 5; OPTION_SHADOW 2: the shadow slots RenderObjectShadowTargets filled.
void SWorld::RenderObjectShadowDecals(const fast_multi_map<DWORD, DWORD>* pObjects)
{
    if ( m_adwOption[OPTION_SHADOW] == 1 )
    {
        g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        int nShadows = 0;
        for ( fast_multi_map<DWORD, DWORD>::SNode* pNode = pObjects->First(); pNode != pObjects->End();
              pNode = fast_multi_map<DWORD, DWORD>::Next(pNode) )
        {
            if ( nShadows >= kShadowSlotCount )
                break;
            CIEntity* pEntity = g_pEntityManager->FindEntity(pNode->value);
            if ( !pEntity || !pEntity->IsKindOf(&g_CICharactorRuntimeClass) )
                continue;
            CICharactor* pCharactor = static_cast<CICharactor*>(pEntity);
            if ( !pCharactor->IsVisible() )
                continue;
            ++nShadows;
            DWORD dwHeight = pCharactor->GetReferenceHeight();
            if ( dwHeight )
            {
                RenderProjectedShadow(m_pShadowSphereTexture, &pCharactor->m_vWorldPos, (float)(int)(dwHeight + 5),
                                      0.0f, 0xA8000000, FALSE, NULL);
            }
        }
        g_RStateMgr.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    }
    else if ( m_adwOption[OPTION_SHADOW] == 2 )
    {
        D3DXVECTOR3 vLightDirection(m_vLightDirection.x * 0.5f, m_vLightDirection.y, m_vLightDirection.z);
        D3DXVec3Normalize(&vLightDirection, &vLightDirection);     // 0x410CD0
        for ( int nSlot = 0; nSlot < s_nShadowSlotsUsed; ++nSlot )
            RenderShadowSlotDecal(&m_pShadowSlots[nSlot], &vLightDirection);
    }

    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

// slot 25 (0xA17AB0; CGWorld before the frame's draw): with OPTION_SHADOW 2 and the shadow map, the
// first 10 visible objects within 3000 each get a shadow slot: the light (the normalized (1, 1, 0) at
// the model's height) looking at a third of the model's height, the model drawn black into the 94x94
// inside of the shadow map and copied into the slot's 32x32 texture.
void SWorld::RenderObjectShadowTargets(const fast_multi_map<DWORD, DWORD>* pObjects)
{
    if ( !m_pShadowMapTexture )
        return;
    s_nShadowSlotsUsed = 0;
    if ( m_adwOption[OPTION_SHADOW] != 2 )
        return;

    IDirect3DSurface9* pSavedTarget;
    g_RStateMgr.m_pDevice->GetRenderTarget(0, &pSavedTarget);
    IDirect3DSurface9* pSavedDepth;
    g_RStateMgr.m_pDevice->GetDepthStencilSurface(&pSavedDepth);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
    D3DXVECTOR3 vLight(1.0f, 1.0f, 0.0f);
    D3DXVec3Normalize(&vLight, &vLight);                        // 0x410CD0
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, 0xFF000000);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_RStateMgr.SetTexture(0, NULL);
    IDirect3DSurface9* pShadowSurface = NULL;
    m_pShadowMapTexture->GetSurfaceLevel(0, &pShadowSurface);
    SetWorldTranslation(0.0f, 0.0f, 0.0f);

    // 0x01109638 (a function static, set on first use): the up of the light's view before its tilt.
    static const D3DXVECTOR3 s_vUp(0.0f, 1.0f, 0.0f);
    for ( fast_multi_map<DWORD, DWORD>::SNode* pNode = pObjects->First(); pNode != pObjects->End();
          pNode = fast_multi_map<DWORD, DWORD>::Next(pNode) )
    {
        if ( s_nShadowSlotsUsed >= kShadowSlotCount || pNode->key > kShadowTargetMaxDistance )
            break;
        const DWORD dwObjectId = pNode->value;
        CIGIDObject* pObject = static_cast<CIGIDObject*>(g_pEntityManager->FindEntity(dwObjectId));
        if ( !pObject || !pObject->IsVisible() || !pObject->m_pAnimation )
            continue;
        ICompoundObj* pModel = pObject->m_pAnimation->m_pAnim;
        if ( !pModel )
            continue;

        SShadowSlot& slot = m_pShadowSlots[s_nShadowSlotsUsed];
        g_RStateMgr.m_pDevice->SetRenderTarget(0, pShadowSurface);
        g_RStateMgr.m_pDevice->SetDepthStencilSurface(NULL);
        if ( g_RStateMgr.m_pDevice->BeginScene() < 0 )
            continue;
        g_RStateMgr.m_pDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
        slot.dwObjectId = dwObjectId;

        // The light at the model's height along vLight (half the height higher), looking at a third of
        // the height; the view tilted up by the light's elevation.
        const SCompoundBounds* pBounds = static_cast<const SCompoundBounds*>(pModel->GetBounds());
        const float fHeight = (float)(pBounds->max.y - pBounds->min.y + 10.0);
        D3DXVECTOR3 vDirection;
        D3DXVec3Normalize(&vDirection, &vLight);                // 0x4FA840
        D3DXVECTOR3 vEye = vDirection * fHeight;
        vEye.y = 0.5f * fHeight + vEye.y;
        D3DXVECTOR3 vAt(0.0f, fHeight / 3.0f, 0.0f);
        slot.vLightOffset = vEye - vAt;
        D3DXVECTOR3 vAcross(slot.vLightOffset.x, 0.0f, slot.vLightOffset.z);
        float fElevation = (float)acos(D3DXVec3Length(&vAcross) / D3DXVec3Length(&slot.vLightOffset));
        D3DXMATRIX matTilt;
        D3DXMatrixRotationX(&matTilt, fElevation);
        D3DXVECTOR3 vUp;
        D3DXVec3TransformCoord(&vUp, &s_vUp, &matTilt);
        D3DXVECTOR3 vToLight = vEye - vAt;
        slot.fDistance = D3DXVec3Length(&vToLight);
        D3DXMatrixLookAtLH(&slot.matView, &vEye, &vAt, &vUp);
        D3DXMATRIX matProjection;
        D3DXMatrixOrthoLH(&matProjection, fHeight, fHeight, 1.0f, 10000.0f);
        g_GlobalObj.SetViewProjectionMatrices(&slot.matView, &matProjection);
        D3DXMatrixMultiply(&slot.matViewProj, &slot.matView, &matProjection);
        slot.pFrustum->UpdateFromMatrices(&matProjection, &slot.matView, 100.0f);
        // Seen level instead when the light is more than 1 off the vertical: the view (only) again, at
        // the eye's height.
        vAt.y = vEye.y;
        D3DXVECTOR3 vLevel = vEye - vAt;
        float fLevelDistance = D3DXVec3Length(&vLevel);
        if ( fLevelDistance > 1.0f )
        {
            D3DXMatrixLookAtLH(&slot.matView, &vEye, &vAt, &vUp);
            slot.fDistance = fLevelDistance;
        }

        // The model alone into the inside of the shadow map, then into the slot's texture.
        D3DVIEWPORT9 viewport = { 1, 1, 94, 94, 0.0f, 1.0f };
        g_RStateMgr.m_pDevice->SetViewport(&viewport);
        g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        IObjRenderer* pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->ClearTexture();
        pRenderer = g_GlobalObj.GetRenderer();
        pRenderer->RenderObjectWithoutTranslation(pModel);
        g_RStateMgr.SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
        g_RStateMgr.m_pDevice->EndScene();

        IDirect3DSurface9* pMapSurface = NULL;
        IDirect3DSurface9* pSlotSurface = NULL;
        m_pShadowMapTexture->GetSurfaceLevel(0, &pMapSurface);
        slot.pTexture->GetSurfaceLevel(0, &pSlotSurface);
        D3DXLoadSurfaceFromSurface(pSlotSurface, NULL, &s_rcShadowTexture, pMapSurface, NULL, NULL,
                                   D3DX_FILTER_TRIANGLE | D3DX_FILTER_MIRROR | D3DX_FILTER_DITHER, 0);
        ReleaseAndClear(pMapSurface);
        ReleaseAndClear(pSlotSurface);
        ++s_nShadowSlotsUsed;
    }

    pShadowSurface->Release();
    g_RStateMgr.m_pDevice->SetRenderTarget(0, pSavedTarget);
    g_RStateMgr.m_pDevice->SetDepthStencilSurface(pSavedDepth);
    pSavedTarget->Release();
    pSavedDepth->Release();
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
}

// slot 26 (0x9F2C20; the skills' and effects' ground marks): a decal of the texture pstrTexture
// (through the texture cache) for nLifeTime ms: the terrain within the larger of fWidth / fHeight of
// *pPosition clipped to the fWidth x fHeight box turned by fAngle (50 up and down). The decal is on
// m_listDecals (UpdateWorld frees it when its time is up, RenderTerrainPasses draws it).
SDecalObj2* SWorld::CreateProjectedShadow(const LString* pstrTexture, int nLifeTime, const D3DXVECTOR3* pPosition,
                                          float fWidth, float fHeight, float fAngle, D3DCOLOR dwColor, DWORD dwParam)
{
    SDecalObj2* pDecal = m_decalObjectPool.New();
    m_listDecals.push_back(pDecal);
    pDecal->pTexture = m_pfnAcquireTexture(*pstrTexture);
    pDecal->pstrTexture = pstrTexture;
    pDecal->dw0030 = dwParam;
    pDecal->dwColor = dwColor;
    pDecal->fAngle = fAngle;
    pDecal->fWidth = fWidth;
    pDecal->fHeight = fHeight;
    pDecal->vPosition = *pPosition;
    pDecal->nLifeTime = nLifeTime;
    pDecal->nTimeLeft = nLifeTime;
    float fRadius = fHeight >= fWidth ? fHeight : fWidth;

    SDecalObj2 mesh;    // the terrain under it (a 7768-byte stack object, as in the original)
    GatherTerrainTriangles(*pPosition, fRadius, &mesh);
    D3DXVECTOR3 vAxisU((float)cos(fAngle), 0.0f, (float)sin(fAngle));
    D3DXVECTOR3 vAxis(0.0f, 1.0f, 0.0f);
    SDecalProjector projector;
    projector.Build(pPosition, &vAxis, &vAxisU, fWidth, fHeight, 50.0f, pDecal, &mesh);
    return pDecal;
}

// slot 27 (0xA302C0)
IDirect3DTexture9* SWorld::GetWaterWaveTexture(int nIndex)
{
    return m_apWaterWaveTexture[nIndex];
}

// slot 28 (0xA302D0)
IDirect3DTexture9* SWorld::GetRainTexture(int nIndex)
{
    return m_apRainTexture[nIndex];
}

// slot 29 (0xA302E0)
IDirect3DTexture9* SWorld::GetSnowTexture(int nIndex)
{
    return m_apSnowTexture[nIndex];
}

// --- F7: the world's segment tests ------------------------------------------------------------------


namespace
{
    // 0x00E1B85C: the "no hit yet" distance of the segment tests.
    const float kNoIntersection = 9.9999997e37f;
    // The nearest visible blocks the segment tests look at.
    const int   kIntersectBlockCount = 10;
    // 0x00EC5834: the two triangles of a quad (corners 0, 1, 2, 3 around it).
    const WORD  s_awQuadTriangle[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

    // The block's water quad: its 320x320 square at the water height, (x, z), (x, z + 320),
    // (x + 320, z + 320), (x + 320, z) (relative to the current region).
    void GetWaterQuad(const SBlockCache* pBlock, D3DXVECTOR3* pQuad)
    {
        const D3DXVECTOR3& vCorner = pBlock->vPosition;
        const float fSize = (float)SBlockCache::kBlockSize;
        const float fY = vCorner.y + pBlock->mapData.fWaterHeight;
        pQuad[0] = D3DXVECTOR3(vCorner.x + 0.0f,  fY, vCorner.z + 0.0f);
        pQuad[1] = D3DXVECTOR3(vCorner.x + 0.0f,  fY, vCorner.z + fSize);
        pQuad[2] = D3DXVECTOR3(vCorner.x + fSize, fY, vCorner.z + fSize);
        pQuad[3] = D3DXVECTOR3(vCorner.x + fSize, fY, vCorner.z + 0.0f);
    }

    // The quad of terrain cell (nCellX, nCellZ) of pBlock (relative to the current region): (x, z),
    // (x, z + 1), (x + 1, z + 1), (x + 1, z) at the heights of the grid.
    void GetWorldCellQuad(const SBlockCache* pBlock, int nCellX, int nCellZ, D3DXVECTOR3* pQuad)
    {
        const SMapVertex* pVertex = pBlock->mapData.aVertex;
        const int nSide = SBlockMapData::kVerticesPerSide;
        const D3DXVECTOR3& vCorner = pBlock->vPosition;
        const float fX0 = g_afBlockGridCoord[nCellX] + vCorner.x;
        const float fX1 = g_afBlockGridCoord[nCellX + 1] + vCorner.x;
        const float fZ0 = g_afBlockGridCoord[nCellZ] + vCorner.z;
        const float fZ1 = g_afBlockGridCoord[nCellZ + 1] + vCorner.z;
        pQuad[0] = D3DXVECTOR3(fX0, pVertex[nCellZ * nSide + nCellX].fHeight + vCorner.y, fZ0);
        pQuad[1] = D3DXVECTOR3(fX0, pVertex[(nCellZ + 1) * nSide + nCellX].fHeight + vCorner.y, fZ1);
        pQuad[2] = D3DXVECTOR3(fX1, pVertex[(nCellZ + 1) * nSide + nCellX + 1].fHeight + vCorner.y, fZ1);
        pQuad[3] = D3DXVECTOR3(fX1, pVertex[nCellZ * nSide + nCellX + 1].fHeight + vCorner.y, fZ0);
    }

    // Triangle nTriangle of the quad (s_awQuadTriangle) crossed by the segment pStart -> pEnd; *pvHit
    // the crossing. The bodies build the triangle inline: its corners, then NavTriangle::ComputePlane
    // (0x45C420; IntersectWorldSegment's water triangles through the corner setter 0x45C380), then
    // NavTriangle::IntersectSegment (0x45C750).
    bool IntersectQuadTriangle(const D3DXVECTOR3* pQuad, int nTriangle, const D3DXVECTOR3* pStart,
                               const D3DXVECTOR3* pEnd, D3DXVECTOR3* pvHit)
    {
        NavTriangle triangle;
        triangle.SetCorners(reinterpret_cast<const Vector3*>(&pQuad[s_awQuadTriangle[nTriangle][0]]),
                            reinterpret_cast<const Vector3*>(&pQuad[s_awQuadTriangle[nTriangle][1]]),
                            reinterpret_cast<const Vector3*>(&pQuad[s_awQuadTriangle[nTriangle][2]]));
        return triangle.IntersectSegment(reinterpret_cast<Vector3*>(pvHit), reinterpret_cast<const Vector3*>(pEnd),
                                         reinterpret_cast<const Vector3*>(pStart));
    }

    // The squared distance from *pFrom to *pTo (as IntersectVisibleWorld sums it: y, x, z).
    float DistanceSq(const D3DXVECTOR3* pFrom, const D3DXVECTOR3* pTo)
    {
        const D3DXVECTOR3 vDelta = *pTo - *pFrom;
        return vDelta.y * vDelta.y + vDelta.x * vDelta.x + vDelta.z * vDelta.z;
    }
}

// slot 30 (0xA142B0; the last argument is not read): the point of the visible world the segment
// pStart -> pEnd hits nearest to pStart, into *pHit. In a dungeon the current dungeon block's own test
// (CRTDunBlock slot 10). In the field, the nearest (at most 10) visible blocks whose horizon quads were
// drawn and whose box the segment crosses: their cell's map objects (each tested once per call: the
// segment taken into the model's frame, CCompoundObj::TestGeometryIntersection), their plain water
// (type 1) and their 16x16 terrain cells, two triangles each. False when nothing is hit.
bool SWorld::IntersectVisibleWorld(const D3DXVECTOR3* pStart, const D3DXVECTOR3* pEnd, D3DXVECTOR3* pHit,
                                   int /*nUnused*/)
{
    if ( (short)m_wCurrentRegion < 0 )
    {
        CRTDunBlock* pBlock = m_pDungeon->GetBlock(m_nCurrentInterior);
        pBlock->LoadRuntimeObjects();
        SSegmentHit hit;                        // 0xBBDF60
        if ( !pBlock->IntersectSegment(pStart, pEnd, &hit) )
            return false;
        *pHit = hit.point;
        return true;
    }

    ++m_dwIntersectStamp;
    float fBestDistanceSq = kNoIntersection;
    for ( int nBlock = 0; nBlock < m_nSortedBlocks && nBlock < kIntersectBlockCount; ++nBlock )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[nBlock];
        if ( !pBlock->bHorizonTested || !reinterpret_cast<const SCompoundBounds*>(pBlock->GetWorldAabb())->IntersectsSegment(pStart, pEnd) )
            continue;

        // The map objects of the block's cell (the cell's other blocks share them: the stamp).
        LVector<SIsBig*>::Type& vecObjects = pBlock->pCell->vecObjects;
        for ( LVector<SIsBig*>::Type::iterator it = vecObjects.begin(); it != vecObjects.end(); ++it )
        {
            SIsBig* pObject = *it;
            if ( !pObject->pResource || pObject->dwIntersectStamp == m_dwIntersectStamp )
                continue;
            pObject->dwIntersectStamp = m_dwIntersectStamp;
            const D3DXVECTOR3 vPosition = pObject->vWorldPosition;

            // The model's rotation (its transform without the translation) and its inverse
            // (MatrixInverseAffine 0x43CB10).
            D3DXMATRIX matRotation = *static_cast<const D3DXMATRIX*>(pObject->pResource->GetTransform());
            matRotation._41 = 0.0f;
            matRotation._42 = 0.0f;
            matRotation._43 = 0.0f;
            D3DXMATRIX matInverse;
            D3DXMatrixInverse(&matInverse, NULL, &matRotation);
            const D3DXVECTOR3 vStartOffset = *pStart - vPosition;
            const D3DXVECTOR3 vEndOffset = *pEnd - vPosition;
            D3DXVECTOR3 vLocalStart;
            D3DXVECTOR3 vLocalEnd;
            D3DXVec3TransformCoord(&vLocalStart, &vStartOffset, &matInverse);     // 0x410C30
            D3DXVec3TransformCoord(&vLocalEnd, &vEndOffset, &matInverse);
            SSegmentHit localHit;                                                 // 0xBBDF60
            // The slot's neutral int arguments are the two vectors and the hit.
            if ( !pObject->pResource->TestGeometryIntersection(reinterpret_cast<int>(&vLocalStart),
                                                               reinterpret_cast<int>(&vLocalEnd),
                                                               reinterpret_cast<int>(&localHit)) )
                continue;
            D3DXVECTOR3 vHit;
            D3DXVec3TransformCoord(&vHit, &localHit.point, &matRotation);
            vHit += vPosition;
            const float fDistanceSq = DistanceSq(pStart, &vHit);
            if ( fDistanceSq < fBestDistanceSq )
            {
                fBestDistanceSq = fDistanceSq;
                *pHit = vHit;
            }
        }

        D3DXVECTOR3 aQuad[4];
        D3DXVECTOR3 vHit;
        if ( pBlock->mapData.byWaterType == 1 && pBlock->mapData.byWaterFlag )
        {
            GetWaterQuad(pBlock, aQuad);
            for ( int nTriangle = 0; nTriangle < 2; ++nTriangle )
            {
                if ( !IntersectQuadTriangle(aQuad, nTriangle, pStart, pEnd, &vHit) )
                    continue;
                const float fDistanceSq = DistanceSq(pStart, &vHit);
                if ( fDistanceSq < fBestDistanceSq )
                {
                    fBestDistanceSq = fDistanceSq;
                    *pHit = vHit;
                }
            }
        }

        for ( int nCellZ = 0; nCellZ < SBlockMapData::kTilesPerSide; ++nCellZ )
        {
            for ( int nCellX = 0; nCellX < SBlockMapData::kTilesPerSide; ++nCellX )
            {
                GetWorldCellQuad(pBlock, nCellX, nCellZ, aQuad);
                for ( int nTriangle = 0; nTriangle < 2; ++nTriangle )
                {
                    if ( !IntersectQuadTriangle(aQuad, nTriangle, pStart, pEnd, &vHit) )
                        continue;
                    const float fDistanceSq = DistanceSq(pStart, &vHit);
                    if ( fDistanceSq < fBestDistanceSq )
                    {
                        fBestDistanceSq = fDistanceSq;
                        *pHit = vHit;
                    }
                }
            }
        }
    }
    return fBestDistanceSq < kNoIntersection;
}

// slot 31 (0xA23490): the water height of the cached block under *pPosition (clamped to the map);
// fDefault when the block is not in the cache or has no water.
float SWorld::GetCachedWaterHeightOrDefault(const D3DXVECTOR3* pPosition, float fDefault)
{
    DWORD dwKey;
    PositionToClampedBlockKey(&dwKey, pPosition);     // the inlined wrapper 0x9F6900
    SBlockCacheHandle handle = { 0, NULL };
    float fHeight = fDefault;
    if ( dwKey != 0xFFFFFFFF )
    {
        SBlockCache* pBlock = handle.Acquire((dwKey >> 8) & 0xFFF, dwKey >> 20);
        if ( pBlock && pBlock->mapData.byWaterType != SBlockMapData::WATER_NONE && pBlock->mapData.byWaterFlag )
            fHeight = pBlock->mapData.fWaterHeight;
    }
    handle.Release();
    return fHeight;
}

// slot 32 (0xA302F0)
float SWorld::GetWaterHeight()
{
    return m_fWaterHeight;
}

// slot 33 (0xA30300)
void* SWorld::GetEnvironmentColorData()
{
    return &m_vLightAmbient;
}

// slot 34 (0xA01310): the world hit by the ray from vOrigin along vDirection (normalised, 1000 units)
// nearest to vOrigin: *pwRegionId its region and *pPosition the hit relative to that region. The
// nearest (at most 10) visible blocks, unconditionally: their plain water (type 1) and their 16x16
// terrain cells, two triangles each; then the navigation mesh (the region manager's FindNearestHit
// around *pPlace), which replaces the result when it hits nearer. FALSE when nothing is hit.
BOOL SWorld::IntersectWorldSegment(const NavPlace* pPlace, D3DXVECTOR3 vOrigin, D3DXVECTOR3 vDirection,
                                   WORD* pwRegionId, D3DXVECTOR3* pPosition)
{
    D3DXVec3Normalize(&vDirection, &vDirection);       // 0x410CD0
    vDirection *= 1000.0f;
    const D3DXVECTOR3 vEnd = vOrigin + vDirection;
    float fBestDistance = kNoIntersection;

    for ( int nBlock = 0; nBlock < m_nSortedBlocks && nBlock < kIntersectBlockCount; ++nBlock )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[nBlock];
        if ( !pBlock )
            continue;

        D3DXVECTOR3 aQuad[4];
        D3DXVECTOR3 vHit;
        const bool bWater = pBlock->mapData.byWaterType == 1 && pBlock->mapData.byWaterFlag;
        const int nQuads = 1 + SBlockMapData::kTilesPerSide * SBlockMapData::kTilesPerSide;
        // Quad 0 is the water (when the block has plain water), then the terrain cells row by row.
        for ( int nQuad = bWater ? 0 : 1; nQuad < nQuads; ++nQuad )
        {
            if ( nQuad == 0 )
                GetWaterQuad(pBlock, aQuad);
            else
                GetWorldCellQuad(pBlock, (nQuad - 1) % SBlockMapData::kTilesPerSide,
                                 (nQuad - 1) / SBlockMapData::kTilesPerSide, aQuad);
            for ( int nTriangle = 0; nTriangle < 2; ++nTriangle )
            {
                if ( !IntersectQuadTriangle(aQuad, nTriangle, &vOrigin, &vEnd, &vHit) )
                    continue;
                const float fDistance = sqrtf(DistanceSq(&vOrigin, &vHit));
                if ( !(fBestDistance > fDistance) )
                    continue;
                fBestDistance = fDistance;
                *pwRegionId = pBlock->pRegion->wRegionId;
                // The offset goes through the region-shift global (0x01101938), as in the original.
                GetOffsetFromCurrentRegion(*pwRegionId, &s_vRegionShift);
                *pPosition = vHit + s_vRegionShift;
            }
        }
    }

    // The navigation mesh: its hit (nearer than fBestDistance, which it updates) wins.
    NavPlace hit;
    hit.dw00 = 0;
    hit.dw04 = 0;
    hit.wRegionID = 0;
    hit.pos.x = 0.0f;
    hit.pos.y = 0.0f;
    hit.pos.z = 0.0f;
    if ( g_pRegionManager->FindNearestHit(pPlace, reinterpret_cast<const Vector3*>(&vOrigin),
                                          reinterpret_cast<const Vector3*>(&vEnd), &hit, &fBestDistance) )
    {
        *pwRegionId = hit.wRegionID;
        *pPosition = D3DXVECTOR3(hit.pos.x, hit.pos.y, hit.pos.z);
    }
    return fBestDistance < kNoIntersection;
}

// 0x9EF400 (index NextStrictPowerOfTwo): the power of two above the highest set bit of nValue (a power
// of two doubles; 0 gives 1).
static int NextStrictPowerOfTwo(int nValue)
{
    int nBit = 31;
    while ( nBit >= 0 && !((1 << nBit) & nValue) )
        --nBit;
    return 1 << (nBit + 1);
}

// slot 35 (0x9EFC60; CGame on the device-created message): the ten shadow slots with their frustums,
// the atlas layout of every tile count, the three vertex declarations (the terrain lighting and
// modulation passes, the sky), the sky's static buffers, the grid's index buffer of every terrain layer,
// the texture coordinates of every tile cell of every atlas layout and layer, and the region-texture
// coordinates of the 6x6 block cells. The original's buffers are filled in DynamicShadow.cpp (the
// asserts' file).
int SWorld::OnDeviceCreated()
{
    CResourceMgr* pResourceMgr = g_GlobalObj.GetResourceManager();

    m_pShadowSlots = new SShadowSlot[kShadowSlotCount];
    for ( int nSlot = 0; nSlot < kShadowSlotCount; ++nSlot )
        m_pShadowSlots[nSlot].pFrustum = static_cast<CFrustum*>(pResourceMgr->CreateFrustum());

    // The smallest layout with room for each tile count.
    for ( int nCount = 0; nCount <= SLOD::kMaxTiles; ++nCount )
    {
        int nLayout = 0;
        while ( s_aTileAtlasLayout[nLayout].nCapacity < nCount )
            ++nLayout;
        s_anTileAtlasLayoutByCount[nCount] = nLayout;
    }

    // The lighting pass: the block's positions and normals, the tile cell's atlas and tile coordinates.
    const D3DVERTEXELEMENT9 aLightingElements[] =
    {
        { 0, 0,  D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL,   0 },
        { 1, 0,  D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        { 1, 8,  D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
        D3DDECL_END()
    };
    g_RStateMgr.m_pDevice->CreateVertexDeclaration(aLightingElements, &m_pTerrainLightingDeclaration);
    // The modulation pass: the positions and the block's region-texture coordinates.
    const D3DVERTEXELEMENT9 aModulationElements[] =
    {
        { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 1, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };
    g_RStateMgr.m_pDevice->CreateVertexDeclaration(aModulationElements, &m_pTerrainModulationDeclaration);
    // The sky dome (SAtmosphere::RenderSky): the positions and the colours from a second stream.
    const D3DVERTEXELEMENT9 aSkyElements[] =
    {
        { 0, 0, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 1, 0, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR,    0 },
        D3DDECL_END()
    };
    g_RStateMgr.m_pDevice->CreateVertexDeclaration(aSkyElements, &m_pSkyVertexDeclaration);

    m_atmosphere.CreateGfxBuffers();

    // The grid's triangles of each terrain layer (a vertex every 1 << layer): two per cell, the diagonal
    // flipping from cell to cell like a checkerboard.
    for ( int nLayer = 0; nLayer < 4; ++nLayer )
    {
        const int nStep = 1 << nLayer;
        UINT nIndexCount = 6 * (16 / nStep) * (16 / nStep);
        IIBStaticW* pIndexBuffer = static_cast<IIBStaticW*>(pResourceMgr->CreateStaticIndexBuffer(&nIndexCount));
        m_apIndexBuffer[nLayer] = pIndexBuffer;
        m_anIndexTriangles[nLayer] = pIndexBuffer->GetCapacity() / 3;
        if ( !pIndexBuffer->Lock(0) )
            continue;
        for ( int nRow = 0; nRow < 16; nRow += nStep )
        {
            const int nRowParity = nRow / nStep % 2;
            for ( int nColumn = 0; nColumn < 16; nColumn += nStep )
            {
                WORD wTopLeft     = s_awGridVertexRemap[nRow * 17 + nColumn];
                WORD wTopRight    = s_awGridVertexRemap[nRow * 17 + nColumn + nStep];
                WORD wBottomLeft  = s_awGridVertexRemap[(nRow + nStep) * 17 + nColumn];
                WORD wBottomRight = s_awGridVertexRemap[(nRow + nStep) * 17 + nColumn + nStep];
                WORD awTriangles[6];
                if ( nColumn / nStep % 2 == nRowParity )
                {
                    awTriangles[0] = wTopLeft;  awTriangles[1] = wBottomLeft;  awTriangles[2] = wBottomRight;
                    awTriangles[3] = wTopLeft;  awTriangles[4] = wBottomRight; awTriangles[5] = wTopRight;
                }
                else
                {
                    awTriangles[0] = wTopLeft;    awTriangles[1] = wBottomLeft;  awTriangles[2] = wTopRight;
                    awTriangles[3] = wBottomLeft; awTriangles[4] = wBottomRight; awTriangles[5] = wTopRight;
                }
                pIndexBuffer->AppendLockedIndices(awTriangles, sizeof(awTriangles));
            }
        }
        pIndexBuffer->Unlock();
    }

    // Each atlas layout: per layer the atlas size (cells of (16 >> layer) + 1 texels; a power of two
    // unless the device takes other sizes) and per tile cell the texture coordinates of the 17x17 grid:
    // the cell's atlas texels half a texel inside its border, and the tile texture 4 times across.
    for ( int nLayout = 0; nLayout < kTileAtlasLayoutCount; ++nLayout )
    {
        STileAtlasLayout& layout = s_aTileAtlasLayout[nLayout];
        const float fColumns = (float)layout.nColumns;
        const float fRows = (float)layout.nRows;
        for ( int nLayer = 0; nLayer < STileAtlasLayout::kLayerCount; ++nLayer )
        {
            const int nCellTexels = 16 / (1 << nLayer) + 1;
            STileAtlasLayout::SLayerSize& size = layout.aLayer[nLayer];
            size.nWidth = layout.nColumns * nCellTexels;
            size.nHeight = layout.nRows * nCellTexels;
            if ( !(g_d3dCaps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL) )
            {
                size.nWidth = NextStrictPowerOfTwo(size.nWidth);
                size.nHeight = NextStrictPowerOfTwo(size.nHeight);
            }

            const float fCellsWidth = (float)nCellTexels * fColumns;     // the texels the cells span
            const float fCellsHeight = (float)nCellTexels * fRows;
            const float fHalfTexelU = 0.5f / (float)size.nWidth;
            const float fHalfTexelV = 0.5f / (float)size.nHeight;
            // One of the 16 grid steps of a cell, without the two half texels at its border.
            const float fStepU = (fCellsWidth / size.nWidth / fColumns - fHalfTexelU - fHalfTexelU) * 0.0625f;
            const float fStepV = (fCellsHeight / size.nHeight / fRows - fHalfTexelV - fHalfTexelV) * 0.0625f;

            for ( int nCellRow = 0; nCellRow < layout.nRows; ++nCellRow )
            {
                for ( int nCellColumn = 0; nCellColumn < layout.nColumns; ++nCellColumn )
                {
                    const int nTile = nCellRow * layout.nColumns + nCellColumn;
                    if ( nTile >= SLOD::kMaxTiles
                         && !BSAssertDialog(317, s_szDynamicShadowFile, "ity*lnx + itx < MAX_TILE_ASSSUM") )
                    {
                        __debugbreak();
                    }
                    IVBStatic* pTexCoords = static_cast<IVBStatic*>(pResourceMgr->CreateStaticVertexBuffer(
                                                STileTexCoordVertex::FVF, sizeof(STileTexCoordVertex),
                                                kBlockGridVertexCount));
                    m_apTileTexCoordBuffer[nLayer][nLayout][nTile] = pTexCoords;
                    IDirect3DVertexBuffer9* pBuffer = pTexCoords->GetVertexBuffer();
                    STileTexCoordVertex* pVertices;
                    pBuffer->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_NOSYSLOCK);

                    // The cell's corner in the atlas.
                    const float fCellU = fCellsWidth / size.nWidth * (float)nCellColumn / fColumns;
                    const float fCellV = fCellsHeight / size.nHeight * (float)nCellRow / fRows;
                    for ( int nRow = 0; nRow < 17; ++nRow )
                    {
                        for ( int nColumn = 0; nColumn < 17; ++nColumn )
                        {
                            STileTexCoordVertex& vertex = pVertices[s_awGridVertexRemap[nRow * 17 + nColumn]];
                            vertex.fTileU = (float)nColumn * 0.25f;
                            vertex.fTileV = (float)nRow * 0.25f;
                            vertex.fAtlasU = (float)nColumn * fStepU + fHalfTexelU + fCellU;
                            vertex.fAtlasV = fCellV + ((float)nRow * fStepV + fHalfTexelV);
                        }
                    }
                    pBuffer->Unlock();
                }
            }
        }
    }

    // The blocks' coordinates in the region texture (6x6 blocks of 16 grid steps, 96 across), squeezed
    // by 1/1024 at both ends.
    for ( int nCellZ = 0; nCellZ < 6; ++nCellZ )
    {
        for ( int nCellX = 0; nCellX < 6; ++nCellX )
        {
            IVBStatic* pTexCoords = static_cast<IVBStatic*>(pResourceMgr->CreateStaticVertexBuffer(
                                        SCellTexCoordVertex::FVF, sizeof(SCellTexCoordVertex), kBlockGridVertexCount));
            m_apCellTexCoordBuffer[nCellZ][nCellX] = pTexCoords;
            IDirect3DVertexBuffer9* pBuffer = pTexCoords->GetVertexBuffer();
            SCellTexCoordVertex* pVertices;
            pBuffer->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_NOSYSLOCK);
            for ( int nRow = 0; nRow < 17; ++nRow )
            {
                const float fV = (float)RegionTextureCoordinate(nCellZ * 16 + nRow);
                for ( int nColumn = 0; nColumn < 17; ++nColumn )
                {
                    SCellTexCoordVertex& vertex = pVertices[s_awGridVertexRemap[nRow * 17 + nColumn]];
                    vertex.fU = (float)RegionTextureCoordinate(nCellX * 16 + nColumn);
                    vertex.fV = fV;
                }
            }
            pBuffer->Unlock();
        }
    }
    return 0;
}

// slot 36 (0x9EF470; CGame on the device-deleted message 0x803): give the shadow frustums and the
// static index / vertex buffers back to the resource manager, release the atmosphere's device objects,
// the water bump texture and the shadow textures, free the shadow slots and release the three device
// objects at +0x6730.
int SWorld::OnDeviceDeleted()
{
    for ( int nSlot = 0; nSlot < kShadowSlotCount; ++nSlot )
        g_GlobalObj.GetResourceManager()->DestroyFrustum(m_pShadowSlots[nSlot].pFrustum);
    for ( int i = 0; i < 4; ++i )
        g_GlobalObj.GetResourceManager()->DestroyStaticIndexBuffer(m_apIndexBuffer[i]);
    for ( int nRow = 0; nRow < 6; ++nRow )
        for ( int nColumn = 0; nColumn < 6; ++nColumn )
            g_GlobalObj.GetResourceManager()->DestroyStaticVertexBuffer(m_apCellTexCoordBuffer[nRow][nColumn]);
    for ( int nLevel = 0; nLevel < 4; ++nLevel )
        for ( int nRow = 0; nRow < 18; ++nRow )
            for ( int nColumn = 0; nColumn < 49; ++nColumn )
                g_GlobalObj.GetResourceManager()->DestroyStaticVertexBuffer(m_apTileTexCoordBuffer[nLevel][nRow][nColumn]);

    m_atmosphere.ReleaseGfxBuffers();
    ReleaseAndClear(m_pWaterBumpTexture);
    for ( int nSlot = 0; nSlot < kShadowSlotCount; ++nSlot )
        ReleaseAndClear(m_pShadowSlots[nSlot].pTexture);
    delete[] m_pShadowSlots;    // OnDeviceCreated's new SShadowSlot[10]; the pointer is not cleared

    ReleaseAndClear(m_pTerrainLightingDeclaration);
    ReleaseAndClear(m_pTerrainModulationDeclaration);
    ReleaseAndClear(m_pSkyVertexDeclaration);
    return 0;
}

// slot 37 (0x9F0AF0; CGame on the device-restored message 0x802): the render-state cache forgets the
// device states, the visible-slot table is sized to the back buffer, the multitexture option is
// switched off for at most two simultaneous textures, the D3DFMT_L8 support is probed, and the device
// options are applied again from their stored values.
int SWorld::OnDeviceRestored()
{
    g_RStateMgr.ResetCachedStates();
    m_visibleSlots.Reset((int)g_fBackBufferWidth, (int)g_fBackBufferHeight);
    // (A stripped trace "aaa=====..." follows in the original.)
    if ( g_d3dCaps.MaxSimultaneousTextures <= 2 )
        m_adwOption[OPTION_MULTITEXTURE] = 0;

    IDirect3DTexture9* pProbe = CreateDirect3DTexture(g_pd3dDevice, 17, 17, 1, D3DFMT_L8, D3DPOOL_MANAGED);
    if ( pProbe )
    {
        m_bL8TextureSupported = 1;
        pProbe->Release();
    }
    else
    {
        m_bL8TextureSupported = 0;
    }

    SetOption(OPTION_TABLE_FOG, m_adwOption[OPTION_TABLE_FOG]);
    SetOption(OPTION_SHADOW, m_adwOption[OPTION_SHADOW]);
    SetOption(OPTION_WATER_REFLECTION, m_adwOption[OPTION_WATER_REFLECTION]);
    SetOption(OPTION_GLOW, m_adwOption[OPTION_GLOW]);
    SetOption(OPTION_GAMMA, m_adwOption[OPTION_GAMMA]);
    return 0;
}

// slot 38 (0x9F0BF0; CGame on the device-invalidated message 0x801): the device options' resources
// are released without changing the stored values, and the first six samplers filter linearly.
int SWorld::OnDeviceInvalidated()
{
    m_adwOption[OPTION_STORE] = 0;
    SetOption(OPTION_SHADOW, 0);
    SetOption(OPTION_WATER_REFLECTION, 0);
    SetOption(OPTION_GLOW, 0);
    m_adwOption[OPTION_STORE] = 1;
    SetLinearSamplerFilters(6);
    return 0;
}

// slot 39 (0xA0D6E0; CGame::LoadGameData): mapinfo.mfo of the map pack: the environment textures, the
// 12-byte header (not checked), 12 bytes of map info, the environment and object info (slot 13), then
// the 8 KB region table.
BOOL SWorld::LoadMapInfo()
{
    char szHeader[12] = { 'J', 'M', 'X', 'V' };
    CJArchiveFm ar;
    if ( !m_pMapFM->OpenArchive(&ar, "mapinfo.mfo", GENERIC_READ, 0)
         && !BSAssertDialog(6847, s_szMapFile, "m_pFMMap->CreateFile(ar,\"mapinfo.mfo\",GENERIC_READ)") )
    {
        __debugbreak();
    }
    LoadEnvironmentTextures();
    ar.Read(szHeader, sizeof(szHeader));
    ar.Read(reinterpret_cast<char*>(&m_nMapWidth), 12);      // m_nMapWidth .. m_abMapInfo206E
    LoadEnvironmentAndObjectInfo();
    ar.Read(reinterpret_cast<char*>(m_abRegionMap), sizeof(m_abRegionMap));
    return TRUE;
}

// slot 40 (0x9F7040; CGame::LoadGameData passes the interface render-state hook 0x84C700).
void SWorld::SetRenderPhaseCallback(PFN_RENDER_PHASE pfnCallback)
{
    s_pfnRenderPhaseCallback = pfnCallback;
}

// slot 41 (0xA19430; CGWorld::GetRegionLightFactor for field regions): the light of the terrain cell
// (20 x 20) at *pPos of the loaded region wRegionId (light map byte / 384); 1 when the region is not
// loaded.
float SWorld::GetRegionLightFactor(WORD wRegionId, const Vector3* pPos)
{
    SRegionCache* pRegion = m_regionCache.FindActive(wRegionId);
    if ( !pRegion )
        return 1.0f;
    int nCell = (int)(pPos->x / 20.0) - 96 * (int)(pPos->z / -20.0);
    return (float)((double)pRegion->abLightMap[nCell] / 384.0);
}

// slot 42 (0xA30310)
SEnvironmentRecord* SWorld::GetCurrentEnvironment()
{
    return m_pEnvironment;
}

// slot 43 (0xA194A0): apply world option nOption (CGame::ApplyDisplaySettings, the title screen, the
// characters); while m_adwOption[OPTION_STORE] is set the value is also stored and the main frame is
// told (message 0x809). OPTION_TABLE_FOG returns early: it is stored but not told.
int SWorld::SetOption(UINT nOption, int nValue)
{
    switch ( nOption )
    {
    case OPTION_GAMMA:
        {
            // Level 0 .. 4: the gamma exponent and the input scale.
            float fExponent = 1.0f;
            float fScale = 1.0f;
            switch ( nValue )
            {
            case 0: fExponent = 1.4f; fScale = 0.8f; break;
            case 1: fExponent = 1.2f; fScale = 0.9f; break;
            case 2: fExponent = 1.0f; fScale = 1.0f; break;
            case 3: fExponent = 0.8f; fScale = 1.2f; break;
            case 4: fExponent = 0.6f; fScale = 1.4f; break;
            default: break;
            }
            for ( int i = 0; i < 256; ++i )
            {
                float fLevel = (float)((double)i / 255.0 * fScale);
                fLevel = pow(fLevel, fExponent);
                int nValue16 = (int)(fLevel * 65535.0);
                WORD wValue = (WORD)(nValue16 < 0 ? 0 : (nValue16 > 0xFFFF ? 0xFFFF : nValue16));
                m_gammaRamp.red[i] = wValue;
                m_gammaRamp.green[i] = wValue;
                m_gammaRamp.blue[i] = wValue;
            }
            if ( g_pCamera )
            {
                HDC hDC = GetDC(NULL);
                if ( g_pCamera->m_bWindowed )
                    SetDeviceGammaRamp(hDC, g_pCamera->m_gammaRamp);
                else
                    SetDeviceGammaRamp(hDC, &m_gammaRamp);
                ReleaseDC(NULL, hDC);
            }
        }
        break;

    case OPTION_GLOW:
        if ( g_pCamera )
        {
            if ( nValue )
            {
                if ( !m_pScreenTexture )
                    g_RStateMgr.m_pDevice->CreateTexture((UINT)g_fBackBufferWidth, (UINT)g_fBackBufferHeight, 1,
                                                         D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
                                                         &m_pScreenTexture, NULL);
                if ( !m_pGlowTexture1 )
                    g_RStateMgr.m_pDevice->CreateTexture(512, 512, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
                                                         D3DPOOL_DEFAULT, &m_pGlowTexture1, NULL);
                if ( !m_pGlowTexture2 )
                    g_RStateMgr.m_pDevice->CreateTexture(512, 512, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
                                                         D3DPOOL_DEFAULT, &m_pGlowTexture2, NULL);
            }
            else
            {
                ReleaseAndClear(m_pScreenTexture);
                ReleaseAndClear(m_pGlowTexture1);
                ReleaseAndClear(m_pGlowTexture2);
            }
        }
        break;

    case OPTION_SHADOW:
        if ( g_pCamera )
        {
            if ( nValue == 2 )
            {
                if ( !m_pShadowMapTexture )
                    g_RStateMgr.m_pDevice->CreateTexture(96, 96, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
                                                         D3DPOOL_DEFAULT, &m_pShadowMapTexture, NULL);
                // Every shadow slot gets a cleared 32x32 texture.
                for ( int nSlot = 0; nSlot < kShadowSlotCount; ++nSlot )
                {
                    SShadowSlot& slot = m_pShadowSlots[nSlot];
                    if ( !slot.pTexture )
                        g_RStateMgr.m_pDevice->CreateTexture(32, 32, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                                             &slot.pTexture, NULL);
                    D3DLOCKED_RECT lockedRect;
                    if ( slot.pTexture && slot.pTexture->LockRect(0, &lockedRect, NULL, 0) == D3D_OK )
                    {
                        BYTE* pRow = static_cast<BYTE*>(lockedRect.pBits);
                        for ( int nRow = 0; nRow < 32; ++nRow, pRow += lockedRect.Pitch )
                            memset(pRow, 0, 32 * sizeof(DWORD));
                        slot.pTexture->UnlockRect(0);
                    }
                }
            }
            else
            {
                ReleaseAndClear(m_pShadowMapTexture);
                for ( int nSlot = 0; nSlot < kShadowSlotCount; ++nSlot )
                    ReleaseAndClear(m_pShadowSlots[nSlot].pTexture);
            }
        }
        break;

    case OPTION_TERRAIN_DETAIL:
        if ( nValue == 1 )
            m_adwOption[OPTION_TERRAIN_DETAIL_SUB] = 0;
        if ( (int)m_adwOption[OPTION_TERRAIN_DETAIL] == nValue )
            break;
        // a changed terrain detail also sets the terrain texture LOD
    case OPTION_TERRAIN_TEXTURE_LOD:
        {
            s_nTerrainTextureLod = 2 - nValue;
            if ( s_nTerrainTextureLod < 0 )
                s_nTerrainTextureLod = 0;
            for ( UINT i = 0; i < m_vecTile2DInfo.size(); ++i )
            {
                if ( m_apTerrainTexture[i] )
                    m_apTerrainTexture[i]->SetLOD(s_nTerrainTextureLod);
            }
            g_GlobalObj.SetTextureLOD(s_nTerrainTextureLod < 2 ? 0 : 1);   // thunk 0xBBDC00
        }
        break;

    case 4:
    case 7:
    case 9:
    case OPTION_SUN_FLARE:
        break;

    case OPTION_WATER_REFLECTION:
        if ( g_pCamera )
        {
            if ( nValue )
            {
                if ( !m_pWaterBumpTexture )
                    m_pWaterBumpTexture = InitializeWaterBumpTexture(D3DFMT_V8U8);
                if ( !m_pReflectionTexture )
                    g_RStateMgr.m_pDevice->CreateTexture(512, 512, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
                                                         D3DPOOL_DEFAULT, &m_pReflectionTexture, NULL);
                if ( !m_pReflectionDepth )
                    g_RStateMgr.m_pDevice->CreateDepthStencilSurface(512, 512, D3DFMT_D16, m_multiSampleType, 1,
                                                                     FALSE, &m_pReflectionDepth, NULL);
            }
            else
            {
                ReleaseAndClear(m_pWaterBumpTexture);
                ReleaseAndClear(m_pReflectionTexture);
                ReleaseAndClear(m_pReflectionDepth);
            }
        }
        break;

    case OPTION_VIEW_DISTANCE:
        switch ( nValue )
        {
        case 0: m_fViewDistance = 1500.0f; m_blockCache.m_nMaxRetained = 800;  break;
        case 1: m_fViewDistance = 2500.0f; m_blockCache.m_nMaxRetained = 1000; break;
        case 2: m_fViewDistance = 3500.0f; m_blockCache.m_nMaxRetained = 1200; break;
        case 3: m_fViewDistance = 4500.0f; m_blockCache.m_nMaxRetained = 1500; break;
        case 4: m_fViewDistance = 5500.0f; m_blockCache.m_nMaxRetained = 2048; break;
        default: break;
        }
        s_fObjectViewDistance = (float)(m_fViewDistance * 0.800000011920929);
        if ( s_fObjectViewDistance >= 2500.0f )
            s_fObjectViewDistance = 2500.0f;
        break;

    case OPTION_TABLE_FOG:
        if ( g_pCamera )
        {
            // Table fog needs D3DPRASTERCAPS_FOGTABLE and W or Z fog.
            BOOL bSupported = (g_d3dCaps.RasterCaps & D3DPRASTERCAPS_FOGTABLE)
                              && (g_d3dCaps.RasterCaps & (D3DPRASTERCAPS_WFOG | D3DPRASTERCAPS_ZFOG));
            m_adwOption[OPTION_TABLE_FOG] = nValue ? bSupported : FALSE;
        }
        else
        {
            m_adwOption[OPTION_TABLE_FOG] = nValue;
        }
        return 1;

    case OPTION_GLOBAL_1A4:
        g_GlobalObj.SetOption1A4(nValue);       // thunk 0xBBDAD0
        break;

    case OPTION_DETAIL_LEVEL:
        g_GlobalObj.SetDetailLevel(nValue);     // thunk 0xBBDAB0
        break;

    case OPTION_GLOBAL_19C:
        {
            g_GlobalObj.SetOption19C(nValue);   // thunk 0xBBDB10
            // The characters whose animation is stopped get it running again (blend time 0).
            for ( CClassLink<CICharactor>* pLink = CClassLink<CICharactor>::IterFirst(); pLink;
                  pLink = CClassLink<CICharactor>::IterNext() )
            {
                CICharactor* pCharactor = CharactorFromLink(pLink);
                if ( pCharactor->m_bAnimationStopped )
                    pCharactor->m_pAnimation->SetAnimationBlendTime(1, 0.0f);
            }
            ++m_nTextureLodGeneration;
            // (The original then visits the values of the block and the resource caches with empty
            // callbacks, 0xA152B0 / 0xA158E0: no effect.)
        }
        break;

    default:
        break;
    }

    if ( m_adwOption[OPTION_STORE] )
    {
        m_adwOption[nOption] = nValue;
        CMsgHandler* pHandler = g_pMainFrame;   // the main frame's CMsgHandler sub-object (+0x20)
        pHandler->HandleMessage(MSG_WORLD_OPTION, nOption, nValue);
    }
    return 1;
}

// slot 44 (0x9F7050): the stored value of option nOption.
int SWorld::IsOptionEnabled(int nOption)
{
    return m_adwOption[nOption];
}

// slot 45 (0xA284D0; CGlobalDataManager::CreateRegisteredWorldObjects, force_addobject.txt): file the
// object pszCodeName at *pPos (angle fAngle) under dwKey (-1 for 0) in the environment group of region
// wRegionId (made, disabled, when missing); the code name is looked up case-insensitively in the name
// table and appended when new.
void SWorld::RegisterWorldObject(const char* pszCodeName, WORD wRegionId, const Vector3* pPos, float fAngle,
                                 DWORD dwKey)
{
    if ( !dwKey )
        dwKey = (DWORD)-1;

    SEnvironmentGroup* pGroup;
    LHashMap<DWORD, SEnvironmentGroup*>::Type::iterator itGroup = m_mapEnvironmentGroups.find(wRegionId);
    if ( itGroup == m_mapEnvironmentGroups.end() )
    {
        pGroup = new SEnvironmentGroup;   // operator new(13)
        m_mapEnvironmentGroups[wRegionId] = pGroup;
    }
    else
    {
        pGroup = itGroup->second;
    }

    SEnvironmentObjectEntry entry;
    memset(&entry, 0, sizeof(entry));
    entry.record.fYaw = fAngle;
    entry.record.vPosition = D3DXVECTOR3(pPos->x, pPos->y, pPos->z);
    entry.record.wRegionId = wRegionId;
    entry.dwKey = dwKey;
    // The 320-unit cell of the position (bits 10..12 x, 13..15 z of the object id; the region loader
    // numbers the objects of a cell in the low 10 bits).
    int nCellZ = (int)((double)(int)pPos->z / 320.0) & 7;
    int nCellX = (int)((double)(int)pPos->x / 320.0) & 7;
    entry.record.wObjectId = (WORD)((nCellZ * 8 + nCellX) << 10);

    int nNameIndex = 0;
    LVector<SModelNameEntry>::Type::iterator itName = m_vecModelNames.begin();
    for ( ; itName != m_vecModelNames.end(); ++itName, ++nNameIndex )
    {
        const char* pszName = itName->strName.c_str();
        if ( CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | SORT_STRINGSORT, pszCodeName,
                            lstrlenA(pszCodeName), pszName, lstrlenA(pszName)) == CSTR_EQUAL )
            break;
    }
    if ( itName == m_vecModelNames.end() )
    {
        SModelNameEntry newName;
        newName.strName.assign(pszCodeName, strlen(pszCodeName));
        newName.dwFlags = 0;
        m_vecModelNames.push_back(newName);
        nNameIndex = (int)m_vecModelNames.size() - 1;
    }

    entry.record.dwNameIndex = nNameIndex;
    pGroup->listObjects.push_back(entry);
}

// slot 46 (0xA28820): enabling, the environment group of region dwKey (made when missing) is enabled;
// disabling, dwKey is taken as an object key (region << 16 | object id): it is kept across
// RebuildObjectCacheAssociations (m_mapPersistentObjects) and a nameless object is made for it in the
// object cache, as RebuildObjectCacheAssociations makes them. (Disabling never clears a group's flag.)
void SWorld::SetEnvironmentGroupEnabled(BOOL bEnable, DWORD dwKey)
{
    if ( !bEnable )
    {
        m_mapPersistentObjects[dwKey] = 0;
        SMapObjectSource source = { (DWORD)-1, NULL };
        SIsBig* pObject = m_objectCache.AcquireNew(dwKey, source);
        pObject->record.wRegionId = HIWORD(dwKey);
        pObject->record.wObjectId = LOWORD(dwKey);
        return;
    }

    LHashMap<DWORD, SEnvironmentGroup*>::Type::iterator itGroup = m_mapEnvironmentGroups.find(dwKey);
    if ( itGroup == m_mapEnvironmentGroups.end() )
    {
        SEnvironmentGroup* pGroup = new SEnvironmentGroup;   // operator new(13)
        m_mapEnvironmentGroups[dwKey] = pGroup;
        pGroup->bEnabled = 1;
    }
    else
    {
        itGroup->second->bEnabled = 1;
    }
}

// --- the cache callbacks (MapCallBack.cpp) ----------------------------------------------------------

// 0xA361B0 (m_regionCache): region wRegionId: its place, the handle of its height file "<z>\<x>.m",
// and the objects of its object file "<z>\<x>.o2" (per cell: a word not used, then the dungeons, the
// objects and the near objects, each a count and 30-byte placement records; a record flagged
// FLAG_SKIP drops its slot), then the objects RegisterWorldObject placed in the region (numbered per
// cell from 0x3FF down).
BOOL SWorld::LoadRegionCache(void* pOwner, const WORD& wRegionId, SRegionCache** ppRegion)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    SRegionCache* pRegion = pWorld->m_regionCachePool.Alloc();
    *ppRegion = pRegion;
    pRegion->bObjectsPrepared = 0;
    pRegion->wRegionId = wRegionId;
    pRegion->vPosition.x = (float)((double)LOBYTE(wRegionId) * kBlockSize * kBlocksPerRegion);
    pRegion->vPosition.y = 0.0f;
    pRegion->vPosition.z = (float)((double)HIBYTE(wRegionId) * kBlockSize * kBlocksPerRegion);
    pWorld->GetRegionOffset(wRegionId, pWorld->m_wCurrentRegion, &pRegion->vOffset);

    char szPath[0x200];
    sprintf_s(szPath, sizeof(szPath), "%d\\%d.m", HIBYTE(wRegionId), LOBYTE(wRegionId));
    pRegion->hHeightFile = pWorld->m_pMapFM->Open(szPath, GENERIC_READ, 0);
    pRegion->bEnvironmentGroupEnabled = 0;

    CJArchiveFm ar;
    sprintf_s(szPath, sizeof(szPath), "%d\\%d.o2", HIBYTE(wRegionId), LOBYTE(wRegionId));
    if ( !pWorld->m_pMapFM->OpenArchive(&ar, szPath, GENERIC_READ, 0)
         && !BSAssertDialog(108, s_szMapCallBackFile, "m_pFMMap->CreateFile(ar,chFileName,GENERIC_READ)") )
    {
        __debugbreak();
    }
    char szHeader[12] = { 'J', 'M', 'X', 'V' };   // not checked
    ar.Read(szHeader, sizeof(szHeader));

    for ( int nCellZ = 0; nCellZ < SRegionCache::kCellsPerSide; ++nCellZ )
    {
        for ( int nCellX = 0; nCellX < SRegionCache::kCellsPerSide; ++nCellX )
        {
            SRegionCell& cell = pRegion->aCell[nCellZ * SRegionCache::kCellsPerSide + nCellX];
            SMapObjectRecord record;
            SMapObjectSource source = { 0, &record };
            WORD wUnused;
            ar.ReadValue(wUnused);

            WORD nDungeons;
            ar.ReadValue(nDungeons);
            if ( nDungeons )
                cell.vecDungeons.resize(nDungeons, NULL);
            for ( UINT i = 0; i < nDungeons; ++i )
            {
                ar.Read(reinterpret_cast<char*>(&record), sizeof(record));
                source.dwNameIndex = record.dwNameIndex;
                cell.vecDungeons[i] = pWorld->m_dungeonCache.AcquireNew(record.GetCacheKey(), source);
            }

            WORD nObjects;
            ar.ReadValue(nObjects);
            if ( nObjects )
                cell.vecObjects.resize(nObjects, NULL);
            UINT nStored = 0;
            for ( UINT i = 0; i < nObjects; ++i )
            {
                ar.Read(reinterpret_cast<char*>(&record), sizeof(record));
                if ( record.byFlags & SMapObjectRecord::FLAG_SKIP )
                {
                    cell.vecObjects.resize(cell.vecObjects.size() - 1, NULL);
                    continue;
                }
                DWORD dwKey = record.GetCacheKey();
                source.dwNameIndex = record.dwNameIndex;
                SIsBig* pObject = pWorld->m_objectCache.AcquireNew(dwKey, source);
                if ( pObject->record.byNameFlags & SMapObjectRecord::NAME_LARGE )
                    pRegion->mapLargeObjects[dwKey] = pObject;
                cell.vecObjects[nStored++] = pObject;
            }

            WORD nNearObjects;
            ar.ReadValue(nNearObjects);
            if ( nNearObjects )
                cell.vecNearObjects.resize(nNearObjects, NULL);
            nStored = 0;
            for ( UINT i = 0; i < nNearObjects; ++i )
            {
                ar.Read(reinterpret_cast<char*>(&record), sizeof(record));
                if ( record.byFlags & SMapObjectRecord::FLAG_SKIP )
                {
                    cell.vecNearObjects.resize(cell.vecNearObjects.size() - 1, NULL);
                    continue;
                }
                source.dwNameIndex = record.dwNameIndex;
                cell.vecNearObjects[nStored++] = pWorld->m_objectCache.AcquireNew(record.GetCacheKey(), source);
            }
        }
    }

    // The objects RegisterWorldObject placed in the region.
    LHashMap<DWORD, SEnvironmentGroup*>::Type::iterator itGroup = pWorld->m_mapEnvironmentGroups.find(wRegionId);
    if ( itGroup != pWorld->m_mapEnvironmentGroups.end() )
    {
        SEnvironmentGroup* pGroup = itGroup->second;
        int anSerial[SRegionCache::kCellCount];
        for ( int nCell = 0; nCell < SRegionCache::kCellCount; ++nCell )
            anSerial[nCell] = -1;
        for ( LList<SEnvironmentObjectEntry>::Type::iterator it = pGroup->listObjects.begin();
              it != pGroup->listObjects.end(); ++it )
        {
            SMapObjectRecord record = it->record;
            int nCell = ((record.wObjectId >> 10) & 7) + SRegionCache::kCellsPerSide * (record.wObjectId >> 13);
            record.wObjectId = (WORD)((record.wObjectId & ~0x3FF) | (anSerial[nCell] & 0x3FF));
            --anSerial[nCell];
            SMapObjectSource source = { record.dwNameIndex, &record };
            SIsBig* pObject = pWorld->m_objectCache.AcquireNew(record.GetCacheKey(), source);
            pObject->dwPlacementKey = it->dwKey;
            pRegion->aCell[nCell].vecObjects.push_back(pObject);
        }
        if ( pGroup->bEnabled )
            pRegion->bEnvironmentGroupEnabled = 1;
    }
    return TRUE;
}

// 0xA36BB0 (m_regionCache): the height file closed, every object of the cells released (an object with
// a placement key is unbound first), the lists and the large-object map emptied, the texture reset and
// the region given back to the pool.
void SWorld::ReleaseRegionCache(void* pOwner, SRegionCache* pRegion)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    if ( pRegion->hHeightFile != INVALID_HANDLE_VALUE )
        pWorld->m_pMapFM->Close(pRegion->hHeightFile);

    for ( int nCell = 0; nCell < SRegionCache::kCellCount; ++nCell )
    {
        SRegionCell& cell = pRegion->aCell[nCell];
        for ( UINT i = 0; i < cell.vecDungeons.size(); ++i )
            pWorld->m_dungeonCache.Release(cell.vecDungeons[i]->record.GetCacheKey());
        for ( UINT i = 0; i < cell.vecObjects.size(); ++i )
        {
            SIsBig* pObject = cell.vecObjects[i];
            if ( pObject->dwPlacementKey && pObject->dwPlacementKey != (DWORD)-1 && pWorld->m_pfnBindControl )
                pWorld->m_pfnBindControl(1, pObject->dwPlacementKey, &pObject->pResource);
            pWorld->m_objectCache.Release(pObject->record.GetCacheKey());
        }
        for ( UINT i = 0; i < cell.vecNearObjects.size(); ++i )
            pWorld->m_objectCache.Release(cell.vecNearObjects[i]->record.GetCacheKey());
        cell.vecDungeons.clear();
        cell.vecObjects.clear();
        cell.vecNearObjects.clear();
    }
    pRegion->mapLargeObjects.clear();
    pRegion->texture.ResetTexture();
    pWorld->m_regionCachePool.Free(pRegion);
}

// 0xA35C50 (m_blockCache): block x << 8 | z << 20 of a region the map has (m_abRegionMap): placed in
// its region (a reference of the region), its 2575 bytes read from the region's height file, its
// bounds (the water raises the top), its height planes fitted. FALSE for a region the map lacks.
BOOL SWorld::CreateBlockCache(void* pOwner, const DWORD& dwBlockKey, SBlockCache** ppBlock)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    DWORD dwKey = dwBlockKey;
    UINT nBlockX = (dwKey >> 8) & 0xFFF;
    UINT nBlockZ = dwKey >> 20;
    UINT nCellX = nBlockX % kBlocksPerRegion;
    UINT nCellZ = nBlockZ % kBlocksPerRegion;
    WORD wRegionId = MAKEWORD(nBlockX / kBlocksPerRegion, nBlockZ / kBlocksPerRegion);
    if ( !pWorld->IsRegionPresent(wRegionId) )
        return FALSE;

    SBlockCache* pBlock = pWorld->m_blockCachePool.Alloc();
    *ppBlock = pBlock;
    pBlock->dwKey = dwKey;
    pBlock->dwCellKey = (pBlock->dwCellKey & 0xFF) | (nCellX << 8) | (nCellZ << 20);
    pWorld->GetRegionOffset(wRegionId, pWorld->m_wCurrentRegion, &pBlock->vPosition);
    pBlock->vPosition.x = (float)((double)nCellX * kBlockSize + pBlock->vPosition.x);
    pBlock->vPosition.z = (float)((double)kBlockSize * nCellZ + pBlock->vPosition.z);
    pBlock->wRegionId = wRegionId;

    SRegionCache* pRegion = pWorld->m_regionCache.Acquire(wRegionId);
    UINT nCell = nCellX + kBlocksPerRegion * nCellZ;
    pBlock->pCell = &pRegion->aCell[nCell];
    pBlock->pRegion = pRegion;
    pBlock->pCell->byPrepared = 0;
    // The height file: a 12-byte header, then the blocks cell by cell.
    pWorld->m_pMapFM->Seek(pRegion->hHeightFile, (LONG)(sizeof(SBlockMapData) * nCell + 12), FILE_BEGIN);
    DWORD dwRead;
    pWorld->m_pMapFM->Read(pRegion->hHeightFile, &pBlock->mapData, sizeof(SBlockMapData), &dwRead);
    if ( pRegion->bEnvironmentGroupEnabled )
    {
        pBlock->mapData.byWaterType = SBlockMapData::WATER_NONE;
        pBlock->mapData.byWaterFlag = 0;
    }

    pBlock->vLocalMin = D3DXVECTOR3(0.0f, pBlock->mapData.fHeightMin, 0.0f);
    pBlock->vLocalMax = D3DXVECTOR3(kBlockSize, pBlock->mapData.fHeightMax, kBlockSize);
    BYTE byWaterFlag = pBlock->mapData.byWaterFlag;
    if ( byWaterFlag != 0xFF && byWaterFlag && pBlock->mapData.fWaterHeight >= pBlock->vLocalMax.y )
        pBlock->vLocalMax.y = pBlock->mapData.fWaterHeight;
    pBlock->vWorldMin = pBlock->vPosition + pBlock->vLocalMin;
    pBlock->vWorldMax = pBlock->vPosition + pBlock->vLocalMax;
    pBlock->pAlphaTexture = NULL;
    pBlock->bAlphaBuilt = 0;
    pBlock->FitTerrainHeightPlanes();
    return TRUE;
}

// 0xA35390 (m_blockCache): the alpha texture, the four terrain layers and the vertex buffer released,
// the region's reference dropped and the block given back to the pool.
void SWorld::ReleaseBlockCache(void* pOwner, SBlockCache* pBlock)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    if ( pBlock->pAlphaTexture )
        pBlock->pAlphaTexture->Release();   // the pointer is not cleared
    for ( int nLayer = 0; nLayer < SBlockCache::kLayerCount; ++nLayer )
        pBlock->ReleaseTerrainLayer(nLayer);
    g_GlobalObj.GetResourceManager()->DestroyStaticVertexBuffer(pBlock->pVertexBuffer);
    pWorld->m_regionCache.Release(pBlock->wRegionId);
    pWorld->m_blockCachePool.Free(pBlock);
}

// 0xA33530 (m_objectCache): an object from the pool; a named one links its name entry and copies the
// placement record (the entry's flags written into the record first).
BOOL SWorld::CreateMapObject(void* pOwner, const SMapObjectSource& source, SIsBig** ppObject)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    SIsBig* pObject = pWorld->m_largeObjectPool.Alloc();
    *ppObject = pObject;
    if ( source.dwNameIndex & SMapObjectRecord::NO_NAME )
    {
        pObject->pName = NULL;
        return TRUE;
    }
    SModelNameEntry& name = pWorld->m_vecModelNames[source.dwNameIndex];
    pObject->pName = &name;
    if ( source.pRecord )
    {
        source.pRecord->byNameFlags = (BYTE)name.dwFlags;
        pObject->record = *source.pRecord;
    }
    return TRUE;
}

// 0xA31CD0 (m_objectCache): the object's model back to the resource manager, the object to the pool.
void SWorld::ReleaseMapObject(void* pOwner, SIsBig* pObject)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    if ( pObject->pResource )
    {
        g_GlobalObj.GetResourceManager()->DestroyCompoundObject(pObject->pResource);
        pObject->pResource = NULL;
        --pWorld->m_nLoadedObjectModels;
    }
    pWorld->m_largeObjectPool.Free(pObject);
}

// 0xA335B0 (m_dungeonCache): a new placed dungeon linked to its name entry, the placement record copied
// (the entry's flags written into the record first). No check of the name index here.
BOOL SWorld::CreateMapDungeon(void* pOwner, const SMapObjectSource& source, SMapDungeon** ppDungeon)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    SMapDungeon* pDungeon = new SMapDungeon;   // operator new(0xDF)
    *ppDungeon = pDungeon;
    pDungeon->ClearLinks();
    SModelNameEntry& name = pWorld->m_vecModelNames[source.dwNameIndex];
    pDungeon->pName = &name;
    if ( source.pRecord )
    {
        source.pRecord->byNameFlags = (BYTE)name.dwFlags;
        pDungeon->record = *source.pRecord;
    }
    return TRUE;
}

// 0xA306C0 (m_dungeonCache): the dungeon object deleted, the placement freed.
void SWorld::ReleaseMapDungeon(void* /*pOwner*/, SMapDungeon* pDungeon)
{
    if ( pDungeon->pDungeonObj )
        delete pDungeon->pDungeonObj;   // its scalar deleting destructor (slot 0)
    delete pDungeon;                    // free (operator new is malloc in this CRT)
}

// 0xA306F0 (m_resourceCache): the model of the name (LoadObjectModel with the world's options).
BOOL SWorld::LoadObjectResource(void* pOwner, const LString& strName, CCompoundObj** ppResource)
{
    SWorld* pWorld = static_cast<SWorld*>(pOwner);
    *ppResource = pWorld->LoadObjectModel(strName, pWorld->m_dwResourceModelOption, pWorld->m_bResourceModelPrepare);
    return TRUE;
}

// 0x9FE760 (index LoadResourceByExtension; the original never reads this): by the name's last letter,
// a compound ('d') or a resource ('r') made into a compound of its packed type, its general info
// applied, the resource added with dwOption and, with bPrepare, its geometry and animation refreshed.
// Another letter asserts; a failed acquire returns the (NULL) result after a stripped trace
// "LoadResource(%s) Fail".
CCompoundObj* SWorld::LoadObjectModel(const LString& strName, DWORD dwOption, DWORD bPrepare)
{
    void* pModel = NULL;
    LString* pName = const_cast<LString*>(&strName);   // the resource manager takes the key untyped
    switch ( strName[strName.size() - 1] )
    {
    case 'D':
    case 'd':
        g_GlobalObj.GetResourceManager()->AcquireCompoundObject(pName, 0, &pModel);
        return static_cast<CCompoundObj*>(pModel);

    case 'R':
    case 'r':
    {
        void* pAcquired = NULL;
        if ( !g_GlobalObj.GetResourceManager()->AcquireResourceObject(pName, 0, &pAcquired) )
            return NULL;
        IResObject* pResource = static_cast<IResObject*>(pAcquired);
        CCompoundObj* pCompound = static_cast<CCompoundObj*>(
            g_GlobalObj.GetResourceManager()->CreateCompoundByType(pResource->GetPackedType()));
        if ( !pCompound->ApplyGeneralInfo(pResource->GetGeneralInfo()) && !BSAssertDialog(6017, s_szMapFile, "0") )
            __debugbreak();
        if ( !pCompound->DispatchResourceOperation(pResource, dwOption, 0) && !BSAssertDialog(6021, s_szMapFile, "0") )
            __debugbreak();
        if ( bPrepare )
            pCompound->RefreshGeometryAndAnimation();
        return pCompound;
    }

    default:
        if ( !BSAssertDialog(6043, s_szMapFile, "(%s)", strName.c_str()) )
            __debugbreak();
        return NULL;
    }
}

// 0xA30720 (m_resourceCache): the model back to the resource manager.
void SWorld::ReleaseObjectResource(void* /*pOwner*/, CCompoundObj* pResource)
{
    g_GlobalObj.GetResourceManager()->DestroyCompoundObject(pResource);
}

// --- the region shift (SetCurrentRegion's cache visitors) ------------------------------------------

// 0x9FB0B0: the region's offset from the current region moves by the shift.
void SWorld::ShiftRegion(SRegionCache* pRegion)
{
    pRegion->vOffset += s_vRegionShift;
}

// 0xA14070: the block, its bounds, its cell's objects and its detail entries move by the shift; the
// models of the cell's objects (not the large ones, the region keeps those) are told once per change.
void SWorld::ShiftBlock(SBlockCache* pBlock)
{
    pBlock->vPosition += s_vRegionShift;
    pBlock->vWorldMin = pBlock->vPosition + pBlock->vLocalMin;
    pBlock->vWorldMax = pBlock->vPosition + pBlock->vLocalMax;
    pBlock->UpdateObjectBounds(SRegionCell::PREPARED_DUNGEONS | SRegionCell::PREPARED_OBJECTS
                               | SRegionCell::PREPARED_NEAR_OBJECTS);
    for ( LVector<SBlockDetailEntry>::Type::iterator it = pBlock->vecDetail.begin(); it != pBlock->vecDetail.end(); ++it )
        it->vPosition += s_vRegionShift;

    SRegionCell* pCell = pBlock->pCell;
    for ( LVector<SIsBig*>::Type::iterator it = pCell->vecNearObjects.begin(); it != pCell->vecNearObjects.end(); ++it )
    {
        SIsBig* pObject = *it;
        if ( pObject->fade.dwGeneration != g_World.m_nTextureLodGeneration )
        {
            pObject->fade.dwGeneration = g_World.m_nTextureLodGeneration;
            if ( pObject->pResource )
                pObject->pResource->OnRegionShift(&s_vRegionShift);
        }
    }
    for ( LVector<SIsBig*>::Type::iterator it = pCell->vecObjects.begin(); it != pCell->vecObjects.end(); ++it )
    {
        SIsBig* pObject = *it;
        if ( !(pObject->record.byNameFlags & SMapObjectRecord::NAME_LARGE)
             && pObject->fade.dwGeneration != g_World.m_nTextureLodGeneration )
        {
            pObject->fade.dwGeneration = g_World.m_nTextureLodGeneration;
            if ( pObject->pResource )
                pObject->pResource->OnRegionShift(&s_vRegionShift);
        }
    }
}

// --- the region / block coordinates ----------------------------------------------------------------

// 0x9F6830
DWORD* SWorld::PositionToClampedBlockKey(DWORD* pdwKey, const D3DXVECTOR3* pPosition)
{
    int nX = (int)((double)LOBYTE(m_wCurrentRegion) * 1920.0 + pPosition->x);
    double dZ = 1920.0 * (double)HIBYTE(m_wCurrentRegion) + pPosition->z;
    int nBlockX = nX / 320;
    if ( nBlockX <= 0 )
        nBlockX = 0;
    int nBlockZ = (int)dZ / 320;
    if ( nBlockZ <= 0 )
        nBlockZ = 0;
    if ( nBlockX >= kBlocksPerRegion * m_nMapWidth - 1 )
        nBlockX = kBlocksPerRegion * m_nMapWidth - 1;
    if ( nBlockZ >= kBlocksPerRegion * m_nMapHeight - 1 )
        nBlockZ = kBlocksPerRegion * m_nMapHeight - 1;
    *pdwKey = ((nBlockZ << 12) | (nBlockX & 0xFFF)) << 8;
    return pdwKey;
}

// 0x9F6980: convert both absolute terrain coordinates to full-width integers before division.
DWORD* SWorld::PositionToBlockKey(DWORD* pdwKey, const D3DXVECTOR3* pPosition)
{
    int nBlockX = (int)(1920.0 * (double)LOBYTE(m_wCurrentRegion) + pPosition->x) / 320;
    int nBlockZ = (int)((double)HIBYTE(m_wCurrentRegion) * 1920.0 + pPosition->z) / 320;
    *pdwKey = ((nBlockX & 0xFFF) | (nBlockZ << 12)) << 8;
    return pdwKey;
}

// 0x9F6A10: a coordinate under 0.1 counts to the previous region (also 0 .. 0.1).
WORD SWorld::PositionToRegionId(const D3DXVECTOR3* pPosition)
{
    int nOffsetX = (int)pPosition->x / 1920;
    int nOffsetZ = (int)pPosition->z / 1920;
    if ( pPosition->x < 0.1f )
        --nOffsetX;
    if ( pPosition->z < 0.1f )
        --nOffsetZ;
    int nRegionX = LOBYTE(m_wCurrentRegion) + nOffsetX;
    int nRegionZ = HIBYTE(m_wCurrentRegion) + nOffsetZ;
    if ( nRegionX < 0 || nRegionX >= m_nMapWidth || nRegionZ < 0 || nRegionZ >= m_nMapHeight )
        return 0xFFFF;
    return (WORD)(nRegionX + (nRegionZ << 8));
}

// --- the region slots ------------------------------------------------------------------------------

// slot 0 (0xA2ACD0; the loading of a teleport / the login): enter wRegionId (slot 1), then load what is
// around *pPosition while the loading screen runs: in a dungeon the current block placed and every
// block linked to it prepared; in the field the 31x31 blocks around the position's block: the terrain,
// the dungeons and the objects within 15 blocks, the near objects within 7, the regions' objects.
bool SWorld::PrepareRegionArea(WORD wRegionId, const D3DXVECTOR3* pPosition)
{
    m_pEnvironment = NULL;
    SetCurrentRegion(wRegionId);

    if ( wRegionId & 0x8000 )
    {
        CRTDunBlock* pBlock = m_pDungeon->GetBlock(m_nCurrentInterior);
        IDungeon* pNav = static_cast<IDungeon*>(g_pRegionManager->GetRegionNav(m_wCurrentRegion));
        pBlock->SetPosition(pNav->GetBlockPos(m_nCurrentInterior));
        std::vector<DWORD>* pLinked = pNav->GetBlockList114(m_nCurrentInterior);
        int nCount = (int)pLinked->size();
        int nProgress = 0;
        for ( std::vector<DWORD>::iterator it = pLinked->begin(); it != pLinked->end(); ++it, nProgress += 1000 )
        {
            CRTDunBlock* pLinkedBlock = m_pDungeon->GetBlock(*it);
            pLinkedBlock->LoadRuntimeObjects();
            g_pMainFrame->RequestFrameUpdate(nProgress / nCount, FALSE);
        }
    }
    else
    {
        DWORD dwCenterKey;
        PositionToBlockKey(&dwCenterKey, pPosition);
        // (The original sums the references of the block and the region caches here and drops the
        // sums.)
        const int kRadius = 15;
        int nCenterX = (dwCenterKey >> 8) & 0xFFF;
        int nCenterZ = dwCenterKey >> 20;
        int nDone = 0;
        for ( int nDeltaZ = -kRadius; nDeltaZ <= kRadius; ++nDeltaZ )
        {
            for ( int nDeltaX = -kRadius; nDeltaX <= kRadius; ++nDeltaX )
            {
                int nBlockX = nCenterX + nDeltaX;
                int nBlockZ = nCenterZ + nDeltaZ;
                if ( nBlockX < 0 || nBlockX >= kBlocksPerRegion * m_nMapWidth
                     || nBlockZ < 0 || nBlockZ >= kBlocksPerRegion * m_nMapHeight )
                    continue;

                DWORD dwKey = (nBlockX | (nBlockZ << 12)) << 8;
                SBlockCache* pBlock = m_blockCache.Acquire(dwKey);
                if ( pBlock )
                {
                    float fDistance = (float)sqrt((double)(nDeltaZ * nDeltaZ + nDeltaX * nDeltaX));
                    if ( fDistance < 15.0 )
                    {
                        pBlock->pRegion->LoadTerrainTexture(m_dwObjectContext);
                        pBlock->PrepareDungeons();
                        pBlock->PrepareObjects();
                        pBlock->BuildTerrainLayer(0);
                        if ( !pBlock->bAlphaBuilt )
                            pBlock->BuildAlphaTexture();
                    }
                    if ( fDistance < 7.0 )
                        pBlock->PrepareNearObjects();
                    pBlock->pRegion->PrepareRegionObjects();
                    m_blockCache.Release(pBlock->dwKey);
                }
                // 961 = 31 * 31 blocks.
                g_pMainFrame->RequestFrameUpdate(1000 * nDone / 961, FALSE);
                ++nDone;
            }
        }
    }

    g_pMainFrame->RequestFrameUpdate(1000, TRUE);
    g_RStateMgr.SetTexture(0, NULL);
    g_RStateMgr.SetTexture(1, NULL);
    return true;
}

// slot 1 (0xA178B0): enter wRegionId. A dungeon region acquires its dungeon object from the resource
// manager (the old one released, the interior reset); a field region shifts everything loaded by the
// old region's offset from the new one (the regions, the blocks, the decals) and counts the change.
bool SWorld::SetCurrentRegion(WORD wRegionId)
{
    if ( m_wCurrentRegion == wRegionId )
        return true;

    if ( wRegionId & 0x8000 )
    {
        m_wCurrentRegion = wRegionId;
        if ( m_pDungeon )
        {
            g_GlobalObj.GetResourceManager()->DestroyDungeonObject(m_pDungeon);
            m_pDungeon = NULL;
            m_nCurrentInterior = 0;
        }
        const std::string* pDofName = static_cast<const std::string*>(g_pRegionManager->GetDungeonInfo(m_wCurrentRegion));
        LString strDofName(pDofName->c_str());
        void* pDungeon = NULL;
        g_GlobalObj.GetResourceManager()->AcquireDungeonObject(&strDofName, 0, &pDungeon);
        m_pDungeon = static_cast<IDungeonObj*>(pDungeon);
        return true;
    }

    Vector3 vShift;
    g_pRegionManager->GetRegionOffset(wRegionId, m_wFieldRegion, &vShift);
    s_vRegionShift = D3DXVECTOR3(vShift.x, vShift.y, vShift.z);
    ++m_nTextureLodGeneration;
    m_wFieldRegion = wRegionId;
    m_wCurrentRegion = wRegionId;
    m_regionCache.VisitValues(ShiftRegion);
    m_blockCache.VisitValues(ShiftBlock);
    for ( LList<SDecalObj2*>::Type::iterator it = m_listDecals.begin(); it != m_listDecals.end(); ++it )
    {
        SDecalObj2* pDecal = *it;
        for ( DWORD nVertex = 0; nVertex < pDecal->nVertexCount; ++nVertex )
            pDecal->aVertex[nVertex].vPosition += s_vRegionShift;
    }
    return true;
}

// slot 13 (0xA291A0, 6955 bytes; LoadMapInfo, after the map size is read): the view frustums and the
// visibility sets' arenas made, the region table and the caches cleared, then the info files of the map
// pack: environment.ifo (the environment records by id, then the group table naming each record's
// group), object.ifo (the object names), objext.ifo and objectstring.ifo (both optional) and tile2d.ifo
// (the 2D tiles, their textures and objects); then the terrain texture LOD applied again. The text files
// are 12-byte headers and lines: the first line is the count the asserts check. Returns 0 (the original
// returns what is left in eax).
int SWorld::LoadEnvironmentAndObjectInfo()
{
    for ( int i = 0; i < kFrustumCount; ++i )
        m_apFrustum[i] = static_cast<CFrustum*>(g_GlobalObj.GetResourceManager()->CreateFrustum());
    s_setVisibleCells.Create(10000);
    s_mapBlocksByDistance.Create(10000);
    s_setSortedRegions.Create(1000);
    s_setTerrainLayerKeys.Create(1024);

    m_b069 = 0;
    memset(m_abRegionMap, 0, sizeof(m_abRegionMap));
    m_vMapMin.x = 0.0f;
    m_vMapMin.z = 0.0f;
    m_vMapMax.x = (float)((double)m_nMapWidth * 1920.0 + 0.0);
    m_vMapMax.z = (float)(1920.0 * (double)m_nMapHeight + 0.0);
    ClearObjectCaches();
    m_vecModelNames.clear();

    CJArchiveFm ar;
    m_pMapFM->ResetDirectory();
    m_wCurrentRegion = 0;
    m_wFieldRegion = m_wCurrentRegion;

    CStringLineReader reader(TRUE, TRUE);
    LString strToken;
    STRING_SEPARATORS separators;
    separators.Add('"', 0);

    // --- environment.ifo: the header, the records, the group table ---
    if ( !m_pMapFM->OpenArchive(&ar, "environment.ifo", GENERIC_READ, 0)
         && !BSAssertDialog(842, s_szMapFile, "m_pFMMap->CreateFile(ar,\"environment.ifo\",GENERIC_READ)") )
    {
        __debugbreak();
    }
    SIfoHeader header;
    ar.ReadValue(header);
    WORD nRecords;
    ar.ReadValue(nRecords);
    ar.ReadString(m_named67EA.m_strName);
    for ( int nRecord = nRecords; nRecord; --nRecord )
    {
        SEnvironmentRecord* pRecord = new SEnvironmentRecord;
        WORD wId;
        ar.ReadValue(wId);
        m_named67EA.m_map[wId] = pRecord;
        pRecord->Serialize(ar, header.GetVersion());
    }

    // The group table: a name and three DWORDs (not used), then per group its entry count, its name and
    // three DWORDs, and per entry a DWORD, its name, the record id and two DWORDs; the record listed by an
    // entry takes the group's name.
    DWORD dwUnused;
    int nGroups;
    ar.ReadValue(nGroups);
    LString strTableName;
    ar.ReadString(strTableName).ReadValue(dwUnused).ReadValue(dwUnused).ReadValue(dwUnused);
    for ( int nGroup = 0; nGroup < nGroups; ++nGroup )
    {
        int nEntries;
        ar.ReadValue(nEntries);
        LString strGroup;
        ar.ReadString(strGroup).ReadValue(dwUnused).ReadValue(dwUnused).ReadValue(dwUnused);
        for ( int nEntry = 0; nEntry < nEntries; ++nEntry )
        {
            ar.ReadValue(dwUnused);
            LString strEntry;
            DWORD dwId;
            ar.ReadString(strEntry).ReadValue(dwId).ReadValue(dwUnused).ReadValue(dwUnused);
            LHashMap<WORD, SEnvironmentRecord*>::Type::iterator it = m_named67EA.m_map.find((WORD)dwId);
            if ( it == m_named67EA.m_map.end()
                 && !BSAssertDialog(896, s_szMapFile, "it != m_cEnvironmentList.end()") )
            {
                __debugbreak();
            }
            it->second->strGroup = strGroup;
        }
    }
    CloseArchiveFile(ar);

    // --- object.ifo: per line an index, the flags (hex) and the quoted name (lowercased) ---
    if ( !m_pMapFM->OpenArchive(&ar, "object.ifo", GENERIC_READ, 0)
         && !BSAssertDialog(907, s_szMapFile, "m_pFMMap->CreateFile(ar,\"object.ifo\",GENERIC_READ)") )
    {
        __debugbreak();
    }
    int nSize;
    char* pszText = ReadArchiveText(ar, &nSize);
    reader.Attach(pszText + sizeof(SIfoHeader), nSize - (int)sizeof(SIfoHeader));
    int nObjects = reader.NextNonEmptyLine()->ReadInt(NULL, true);
    for ( CStringProcess* pLine = reader.NextNonEmptyLine(); pLine; pLine = reader.NextNonEmptyLine() )
    {
        pLine->ReadInt(NULL, true);
        DWORD dwFlags = 0;
        sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwFlags);
        pLine->SkipTo('"', true);
        pLine->ReadToken(&strToken, &separators, true, false);
        SModelNameEntry entry;
        entry.dwFlags = dwFlags;
        entry.strName = strToken;
        // _strlwr_s on the string's own buffer, as the original does.
        _strlwr_s(const_cast<char*>(entry.strName.c_str()), entry.strName.size() + 1);
        m_vecModelNames.push_back(entry);
    }
    if ( nObjects != (int)m_vecModelNames.size()
         && !BSAssertDialog(935, s_szMapFile, "lnObjSize == m_sObjectInfo.size()") )
    {
        __debugbreak();
    }
    free(pszText);      // operator new is malloc in this CRT

    // --- objext.ifo (optional): per line the placement key (hex) and two quoted strings ---
    if ( m_pMapFM->OpenArchive(&ar, "objext.ifo", GENERIC_READ, 0) )
    {
        pszText = ReadArchiveText(ar, &nSize);
        reader.Attach(pszText + sizeof(SIfoHeader), nSize - (int)sizeof(SIfoHeader));
        nObjects = reader.NextNonEmptyLine()->ReadInt(NULL, true);
        for ( CStringProcess* pLine = reader.NextNonEmptyLine(); pLine; pLine = reader.NextNonEmptyLine() )
        {
            DWORD dwKey = 0;
            sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwKey);
            SObjExtInfo info;
            pLine->SkipTo('"', true);
            pLine->ReadToken(&strToken, &separators, true, false);
            info.strName = strToken;
            pLine->SkipTo('"', true);       // the first string's closing quote
            pLine->SkipTo('"', true);       // the second string's opening quote
            pLine->ReadToken(&strToken, &separators, true, false);
            info.strBlockName = strToken;
            SObjExtInfo& entry = m_mapObjExtInfo[dwKey];
            entry.strName = info.strName;
            entry.strBlockName = info.strBlockName;
        }
        if ( nObjects != (int)m_mapObjExtInfo.size()
             && !BSAssertDialog(969, s_szMapFile, "lnObjSize == m_sObjExtInfo.size()") )
        {
            __debugbreak();
        }
        free(pszText);
    }

    // --- objectstring.ifo (optional): per line "%x %x %d %d %x %x %x %x" and a quoted string ---
    if ( m_pMapFM->OpenArchive(&ar, "objectstring.ifo", GENERIC_READ, 0) )
    {
        pszText = ReadArchiveText(ar, &nSize);
        reader.Attach(pszText + sizeof(SIfoHeader), nSize - (int)sizeof(SIfoHeader));
        nObjects = reader.NextNonEmptyLine()->ReadInt(NULL, true);
        for ( CStringProcess* pLine = reader.NextNonEmptyLine(); pLine; pLine = reader.NextNonEmptyLine() )
        {
            DWORD dwKey = 0;
            SObjectString record;
            int nRegionX;
            int nRegionZ;
            sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x %x %d %d %x %x %x %x", &dwKey, &record.dwValue1C,
                     &nRegionX, &nRegionZ, &record.dwValue22, &record.dwValue26, &record.dwValue2A,
                     &record.fValue2E);
            record.wRegionId = (WORD)((BYTE)nRegionX | ((BYTE)nRegionZ << 8));
            pLine->SkipTo('"', true);
            pLine->ReadToken(&strToken, &separators, true, false);
            record.strText = strToken;
            pLine->SkipTo('"', true);       // the closing quote
            pLine->SkipTo('"', true);       // (a next quote: none on the game's lines)
            SObjectString& entry = m_named2644.m_map[dwKey];
            entry.strText = record.strText;
            entry.dwValue1C = record.dwValue1C;
            entry.wRegionId = record.wRegionId;
            entry.dwValue22 = record.dwValue22;
            entry.dwValue26 = record.dwValue26;
            entry.dwValue2A = record.dwValue2A;
            entry.fValue2E = record.fValue2E;
        }
        if ( nObjects != (int)m_named2644.m_map.size()
             && !BSAssertDialog(1007, s_szMapFile, "lnObjSize == m_sObjString.size()") )
        {
            __debugbreak();
        }
        free(pszText);
    }

    // --- tile2d.ifo: per line an index, the id (hex), the texture (not in the "1000" format) and the
    // name (quoted), then "{name index, value}" pairs: the objects whose model file exists ---
    m_pMapFM->OpenArchive(&ar, "tile2d.ifo", GENERIC_READ, 0);     // not checked
    pszText = ReadArchiveText(ar, &nSize);
    SIfoHeader tileHeader;
    memcpy(&tileHeader, pszText, sizeof(tileHeader));
    reader.Attach(pszText + sizeof(SIfoHeader), nSize - (int)sizeof(SIfoHeader));
    nObjects = reader.NextNonEmptyLine()->ReadInt(NULL, true);
    m_mapTileTextureRefs.clear();
    m_mapTile2DTextures.clear();
    for ( CStringProcess* pLine = reader.NextNonEmptyLine(); pLine; pLine = reader.NextNonEmptyLine() )
    {
        pLine->ReadInt(NULL, true);
        DWORD dwId = 0;
        STile2DInfo* pInfo = new STile2DInfo;
        if ( tileHeader.GetVersion() == kTile2DVersionNoTexture )
        {
            m_b274E = 1;
            pLine->ReadInt(NULL, true);
            sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwId);
        }
        else
        {
            sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwId);
            pLine->SkipTo('"', true);
            pLine->ReadToken(&strToken, &separators, true, false);
            pLine->SkipTo('"', true);
            pInfo->strTexture = strToken;
        }
        pLine->SkipTo('"', true);
        pLine->ReadToken(&strToken, &separators, true, false);
        pInfo->dwId = dwId;
        pInfo->strName = strToken;
        _strlwr_s(const_cast<char*>(pInfo->strName.c_str()), pInfo->strName.size() + 1);
        if ( pLine->SkipTo('{', true) )
        {
            do
            {
                STile2DObject object;
                object.wNameIndex = (WORD)pLine->ReadInt(NULL, true);
                if ( !pLine->SkipTo(',', true)
                     && !BSAssertDialog(1065, s_szMapFile, "pStr->SearchContinue(',')") )
                {
                    __debugbreak();
                }
                object.wValue = (WORD)pLine->ReadInt(NULL, true);
                if ( !pLine->SkipTo('}', true)
                     && !BSAssertDialog(1067, s_szMapFile, "pStr->SearchContinue('}')") )
                {
                    __debugbreak();
                }
                // (A name index past the table fails the checked subscript, as in the original.)
                if ( !m_pDataFM->Access(m_vecModelNames[object.wNameIndex].strName.c_str(), 0) )
                {
                    object.pModel = m_resourceCache.Acquire(m_vecModelNames[object.wNameIndex].strName);
                    pInfo->vecObjects.push_back(object);
                }
            } while ( pLine->SkipTo('{', true) );
        }
        m_vecTile2DInfo.push_back(pInfo);
        if ( !pInfo->strTexture.empty()
             && m_mapTile2DTextures.find(pInfo->strTexture) == m_mapTile2DTextures.end() )
        {
            m_mapTile2DTextures[pInfo->strTexture] = 0;
        }
        // (The original also builds "tile2d\\" + the name in a local string here and does not use it.)
    }
    if ( nObjects != (int)m_vecTile2DInfo.size()
         && !BSAssertDialog(1103, s_szMapFile, "lnObjSize == m_s2DTileInfo.size()") )
    {
        __debugbreak();
    }
    free(pszText);

    SetOption(OPTION_TERRAIN_TEXTURE_LOD, m_adwOption[OPTION_TERRAIN_TEXTURE_LOD]);
    return 0;
}

// slot 14 (0xA26A30; before a map is loaded again): the tile2d models given back, the environment
// textures released, the caches rebuilt (slot 15), the persistent objects released, the object names,
// the tile2d entries and the environment records deleted, the model cache cleared, the view frustums
// deleted (the pointers are kept: LoadEnvironmentAndObjectInfo makes new ones) and the decals given
// back with their texture names.
void SWorld::ResetWorldCaches()
{
    for ( UINT i = 0; i < m_vecTile2DInfo.size(); ++i )
    {
        STile2DInfo* pInfo = m_vecTile2DInfo[i];
        for ( UINT j = 0; j < pInfo->vecObjects.size(); ++j )
            m_resourceCache.Release(m_vecModelNames[pInfo->vecObjects[j].wNameIndex].strName);
    }
    ReleaseEnvironmentTextures();
    RebuildObjectCacheAssociations();
    for ( LHashMap<DWORD, DWORD>::Type::iterator it = m_mapPersistentObjects.begin(); it != m_mapPersistentObjects.end(); ++it )
        m_objectCache.ReleaseNow(it->first);

    m_vecModelNames.clear();
    for ( LVector<STile2DInfo*>::Type::iterator it = m_vecTile2DInfo.begin(); it != m_vecTile2DInfo.end(); ++it )
    {
        if ( *it )
            delete *it;     // free (operator new is malloc in this CRT)
    }
    m_vecTile2DInfo.clear();

    // The records by id 0 .. size - 1: a missing id is added (NULL) by the lookup, which also grows
    // the bound of the loop, as in the original.
    for ( UINT nId = 0; nId < m_named67EA.m_map.size(); ++nId )
    {
        SEnvironmentRecord*& pRecord = m_named67EA.m_map[(WORD)nId];
        if ( pRecord )
            delete pRecord;
    }
    m_named67EA.m_map.clear();
    m_resourceCache.Clear();

    for ( int i = 0; i < kFrustumCount; ++i )
    {
        if ( m_apFrustum[i] )
            delete m_apFrustum[i];
    }

    for ( LList<SDecalObj2*>::Type::iterator it = m_listDecals.begin(); it != m_listDecals.end(); ++it )
    {
        SDecalObj2* pDecal = *it;
        m_pfnReleaseTexture(*pDecal->pstrTexture);
        m_decalObjectPool.Delete(pDecal);
    }
    m_listDecals.clear();
}

// slot 15 (0xA1B550): the persistent objects released, every cache unloaded (slot 16), the retired
// models released, then the persistent objects made again (nameless; their key's region and id set).
void SWorld::RebuildObjectCacheAssociations()
{
    for ( LHashMap<DWORD, DWORD>::Type::iterator it = m_mapPersistentObjects.begin(); it != m_mapPersistentObjects.end(); ++it )
        m_objectCache.Release(it->first);
    UnloadWorldCaches();
    m_resourceCache.EvictRetired();
    // (A stripped trace "m_sCObj.size() != 0" follows in the original when models are still cached.)
    for ( LHashMap<DWORD, DWORD>::Type::iterator it = m_mapPersistentObjects.begin(); it != m_mapPersistentObjects.end(); ++it )
    {
        SMapObjectSource source = { (DWORD)-1, NULL };
        SIsBig* pObject = m_objectCache.AcquireNew(it->first, source);
        pObject->record.wRegionId = HIWORD(it->first);
        pObject->record.wObjectId = LOWORD(it->first);
    }
}

// slot 16 (0xA1B390): the visible blocks released, every retired region / block / object / dungeon
// released (the caches must be empty then: Map.cpp asserts), the caches cleared, the dungeon object and
// its model released.
void SWorld::UnloadWorldCaches()
{
    for ( int i = 0; i < m_nVisibleBlocks; ++i )
        m_blockCache.ReleaseNow(m_ppVisibleBlocks[i]->dwKey);
    m_nSortedBlocks = 0;
    m_nVisibleBlocks = 0;

    m_blockCache.EvictRetired();
    m_regionCache.EvictRetired();
    m_dungeonCache.EvictRetired();
    m_objectCache.EvictRetired();
    if ( m_blockCache.size() && !BSAssertDialog(557, s_szMapFile, "m_BlockCache.size()==0") )
        __debugbreak();
    if ( m_regionCache.size() && !BSAssertDialog(558, s_szMapFile, "m_RegionCache.size()==0") )
        __debugbreak();
    if ( m_dungeonCache.size() && !BSAssertDialog(559, s_szMapFile, "m_Dungeon.size()==0") )
        __debugbreak();
    if ( m_objectCache.size() && !BSAssertDialog(560, s_szMapFile, "m_Object.size()==0") )
        __debugbreak();
    if ( m_mapTileTextureRefs.size() && !BSAssertDialog(561, s_szMapFile, "m_s2DTileCache.size()==0") )
        __debugbreak();
    m_blockCache.Clear();
    m_regionCache.Clear();
    m_dungeonCache.Clear();
    m_objectCache.Clear();

    if ( m_pDungeon )
    {
        g_GlobalObj.GetResourceManager()->DestroyDungeonObject(m_pDungeon);
        m_pDungeon = NULL;
    }
    if ( m_pDungeonModel )
    {
        g_GlobalObj.GetResourceManager()->DestroyCompoundObject(m_pDungeonModel);
        m_pDungeonModel = NULL;
    }
}

// 0xA1B360
void SWorld::ClearObjectCaches()
{
    m_regionCache.Clear();
    m_blockCache.Clear();
    m_objectCache.Clear();
    m_resourceCache.Clear();
}

// --- the visible blocks ----------------------------------------------------------------------------

// 0xEC54BC / 0xEC54E0 / 0xEC5504 / 0xEC5528 (the vftable and zeros in .data; the at-exit destructors
// 0xD7D180 / 0xD7D1C0 / 0xD7D160 / 0xD7D1A0)
fast_set<DWORD>                     SWorld::s_setVisibleCells;
fast_multi_map<DWORD, SBlockCache*> SWorld::s_mapBlocksByDistance;
fast_set<DWORD>                     SWorld::s_setSortedRegions;
fast_set<WORD>                      SWorld::s_setTerrainLayerKeys;

// 0x0110951C: the view pyramid of the last CollectVisibleWorldBlocks: the eye, then the far corners
// (left top, right top, right bottom, left bottom); read by the F5 code.
static D3DXVECTOR3 s_avViewPyramid[5];

// 0xA40FE0 (1859 bytes, free; index RasterizeExpandedTriangleKeys): the cells (z | x << 16) of the
// triangle (in block units; y ignored) widened by 2 away from its centroid, added to pSet: the corners
// sorted by z, the rows from the top corner to the middle one and on to the bottom one between the long
// edge and the short edges (the x steps per row are the edges' x spans over their row counts).
static void RasterizeExpandedTriangleKeys(float fX1, float /*fY1*/, float fZ1, float fX2, float /*fY2*/,
                                          float fZ2, float fX3, float /*fY3*/, float fZ3, fast_set<DWORD>* pSet)
{
    // The corners pushed 2 cells out along their direction from the centroid (in x, z).
    D3DXVECTOR3 vCentroid((fX1 + fX2 + fX3) / 3.0f, 0.0f, (fZ1 + fZ2 + fZ3) / 3.0f);
    D3DXVECTOR3 avCorner[3] =
    {
        D3DXVECTOR3(fX1, 0.0f, fZ1), D3DXVECTOR3(fX2, 0.0f, fZ2), D3DXVECTOR3(fX3, 0.0f, fZ3),
    };
    for ( int i = 0; i < 3; ++i )
    {
        D3DXVECTOR3 vOut = avCorner[i] - vCentroid;
        D3DXVec3Normalize(&vOut, &vOut);     // 0x410CD0 Vector3::Normalize
        avCorner[i].x = vOut.x * 2.0f + avCorner[i].x;
        avCorner[i].z = vOut.z * 2.0f + avCorner[i].z;
    }

    // The corners by z (the original's comparison order, which settles ties).
    const D3DXVECTOR3& vA = avCorner[0];
    const D3DXVECTOR3& vB = avCorner[1];
    const D3DXVECTOR3& vC = avCorner[2];
    const D3DXVECTOR3* pTop;
    const D3DXVECTOR3* pMiddle;
    const D3DXVECTOR3* pBottom;
    if ( vB.z > vA.z && vC.z > vA.z )
    {
        pTop = &vA;
        pMiddle = (vB.z >= vC.z) ? &vC : &vB;
        pBottom = (vB.z >= vC.z) ? &vB : &vC;
    }
    else if ( vB.z > vA.z || vC.z <= vB.z )
    {
        pTop = &vC;
        pMiddle = (vB.z > vA.z) ? &vA : &vB;
        pBottom = (vB.z > vA.z) ? &vB : &vA;
    }
    else
    {
        pTop = &vB;
        pMiddle = (vC.z > vA.z) ? &vA : &vC;
        pBottom = (vC.z > vA.z) ? &vC : &vA;
    }

    // The x step per row of the long edge (top - bottom) and of the two short edges.
    int nRows = (int)(pBottom->z - pTop->z + 1.0);
    float fLongStep = nRows > 0 ? (float)((pBottom->x - pTop->x) / (double)nRows) : 0.0f;
    nRows = (int)(pMiddle->z - pTop->z + 1.0);
    float fUpperStep = nRows > 0 ? (float)((pMiddle->x - pTop->x) / (double)nRows) : 0.0f;
    nRows = (int)(pBottom->z - pMiddle->z + 1.0);
    float fLowerStep = nRows > 0 ? (float)((pBottom->x - pMiddle->x) / (double)nRows) : 0.0f;

    // The long edge is on the left when the top corner is not left of the middle one.
    bool bLongLeft = !(pTop->x >= pMiddle->x);
    float fLongX = pTop->x;
    float fShortX = pTop->x;
    for ( int nZ = (int)pTop->z; (double)nZ <= pMiddle->z; ++nZ )
    {
        int nFrom = bLongLeft ? (int)fLongX : (int)fShortX;
        int nTo = bLongLeft ? (int)fShortX : (int)fLongX;
        for ( int nX = nFrom; nX <= nTo; ++nX )
        {
            DWORD dwKey = (DWORD)nZ | ((DWORD)nX << 16);
            pSet->InsertKey(dwKey);     // 0x9FEB90
        }
        fLongX = fLongStep + fLongX;
        fShortX = fUpperStep + fShortX;
    }
    fLongX = fLongX - fLongStep;
    fShortX = pMiddle->x;
    for ( int nZ = (int)pMiddle->z; (double)nZ <= pBottom->z; ++nZ )
    {
        int nFrom = bLongLeft ? (int)fLongX : (int)fShortX;
        int nTo = bLongLeft ? (int)fShortX : (int)fLongX;
        for ( int nX = nFrom; nX <= nTo; ++nX )
        {
            DWORD dwKey = (DWORD)nZ | ((DWORD)nX << 16);
            pSet->InsertKey(dwKey);
        }
        fLongX = fLongStep + fLongX;
        fShortX = fLowerStep + fShortX;
    }
}

namespace
{
    const int kGridSide = SBlockMapData::kVerticesPerSide;     // 17
    // m_fWaterHeight without water (-9.9999997e37).
    const float kNoWaterHeight = -1e38f;

    // The block of a visibility cell (z | x << 16) and back.
    DWORD CellToBlockKey(DWORD dwCell)
    {
        return (dwCell << 20) | ((dwCell >> 8) & 0xFFF00);
    }
    DWORD BlockKeyToCell(DWORD dwBlockKey)
    {
        return (dwBlockKey >> 20) | ((dwBlockKey & 0xFFF00) << 8);
    }

    // The number of the distance-sorted blocks within fRange (the count up to the node the search for
    // the squared block range reaches, clamped).
    int CountBlocksWithin(float fRange)
    {
        int nRange = (int)((__int64)(fRange / 320.0f));
        DWORD dwRange2 = (DWORD)(nRange * nRange);
        int nCount = SWorld::s_mapBlocksByDistance.GetNodeOrdinal(
                         SWorld::s_mapBlocksByDistance.FindInsertionPosition(dwRange2)) + 1;
        if ( nCount < 0 )
            return 0;
        if ( nCount > (int)SWorld::s_mapBlocksByDistance.GetCount() )
            return (int)SWorld::s_mapBlocksByDistance.GetCount();
        return nCount;
    }

    // One edge of a block's vertex grid stitched to the neighbour's layer (CollectVisibleWorldBlocks):
    // every nStep-th edge vertex (nFirst, nFirst + nStride, ...: 17 along the edge) takes the height of
    // the map; with bSameLayer clear the odd ones take the mean of the two around them (the neighbour
    // is one layer coarser).
    void StitchEdge(SBlockGridVertex* pVertices, const SBlockMapData& mapData, int nFirst, int nStride,
                    int nStep, BOOL bSameLayer)
    {
        for ( int i = 0; i < kGridSide; i += nStep )
        {
            int nVertex = nFirst + i * nStride;
            float fHeight;
            if ( !bSameLayer && (i / nStep) % 2 )
                fHeight = (mapData.aVertex[nVertex + nStep * nStride].fHeight
                           + mapData.aVertex[nVertex - nStep * nStride].fHeight) * 0.5f;
            else
                fHeight = mapData.aVertex[nVertex].fHeight;
            pVertices[SWorld::s_awGridVertexRemap[nVertex]].vPosition.y = fHeight;
        }
    }

    // A point in block units of the map (the region's place added): x / 320 + 6 * region x, ...
    D3DXVECTOR3 ToMapBlockUnits(const D3DXVECTOR3& v, float fRegionX, float fRegionZ)
    {
        return D3DXVECTOR3(fRegionX + v.x / 320.0f, v.y / 320.0f, fRegionZ + v.z / 320.0f);
    }

    // The far corner of the view pyramid in the direction (fX, fY, fZ) of the camera space.
    D3DXVECTOR3 ViewPyramidCorner(float fX, float fY, float fZ, float fScale, const D3DXMATRIX& matInvView)
    {
        D3DXVECTOR3 vDirection(fX, fY, fZ);
        D3DXVec3Normalize(&vDirection, &vDirection);
        vDirection *= fScale;
        D3DXVECTOR4 vWorld;
        D3DXVec3Transform(&vWorld, &vDirection, &matInvView);
        return D3DXVECTOR3(vWorld.x, vWorld.y, vWorld.z);
    }
}

// 0xA2B030
void SWorld::PrepareVisibleBlocks()
{
    s_setSortedRegions.Clear();
    m_nTerrainBlocks = CountBlocksWithin(m_fFogEnd + 1280.0f);
    m_nObjectBlocks = CountBlocksWithin(s_fObjectViewDistance + 320.0f);

    m_nSortedBlocks = 0;
    typedef fast_multi_map<DWORD, SBlockCache*>::SNode BlockNode;
    for ( BlockNode* pNode = s_mapBlocksByDistance.First(); pNode != s_mapBlocksByDistance.End();
          pNode = fast_multi_map<DWORD, SBlockCache*>::Next(pNode) )
    {
        SBlockCache* pBlock = pNode->value;
        m_ppSortedBlocks[m_nSortedBlocks++] = pBlock;
        s_setSortedRegions.InsertKey(reinterpret_cast<DWORD>(pBlock->pRegion));
    }

    typedef fast_set<DWORD>::SNode RegionNode;
    for ( RegionNode* pNode = s_setSortedRegions.First(); pNode != s_setSortedRegions.End();
          pNode = fast_set<DWORD>::Next(pNode) )
        reinterpret_cast<SRegionCache*>(pNode->key)->LoadTerrainTexture(m_dwObjectContext);

    for ( int i = 0; i < m_nTerrainBlocks; ++i )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[i];
        if ( !pBlock->apLayer[pBlock->byLayer] )
            pBlock->BuildTerrainLayer(pBlock->byLayer);
    }
    for ( int i = 0; i < 10 && i < m_nSortedBlocks; ++i )
        m_ppSortedBlocks[i]->PrepareNearObjects();
    for ( int i = 0; i < m_nObjectBlocks && i < m_nSortedBlocks; ++i )
    {
        SBlockCache* pBlock = m_ppSortedBlocks[i];
        pBlock->PrepareDungeons();
        pBlock->PrepareObjects();
        if ( !pBlock->bAlphaBuilt )
            pBlock->BuildAlphaTexture();
    }

    for ( RegionNode* pNode = s_setSortedRegions.First(); pNode != s_setSortedRegions.End();
          pNode = fast_set<DWORD>::Next(pNode) )
        reinterpret_cast<SRegionCache*>(pNode->key)->PrepareRegionObjects();
}

// 0xA2CE90
void SWorld::RebuildVisibleBlockOrder()
{
    CFrustum* pFrustum = m_apFrustum[FRUSTUM_FIELD];
    pFrustum->UpdateFromMatrices(&m_camera2.matProj, &m_camera2.matView, m_fViewDistance);
    s_mapBlocksByDistance.Clear();
    for ( int i = 0; i < m_nVisibleBlocks; ++i )
    {
        SBlockCache* pBlock = m_ppVisibleBlocks[i];
        if ( !pFrustum->IntersectsAxisAlignedBox(pBlock->GetWorldAabb()) )
            continue;
        int nDeltaZ = m_nCameraBlockZ - (int)(pBlock->dwKey >> 20);
        int nDeltaX = m_nCameraBlockX - (int)((pBlock->dwKey >> 8) & 0xFFF);
        s_mapBlocksByDistance.InsertKey((DWORD)(nDeltaX * nDeltaX + nDeltaZ * nDeltaZ))->value = pBlock;
    }
    PrepareVisibleBlocks();
}

// 0xA2B370
void SWorld::CollectVisibleWorldBlocks(float fX, float fY, float fZ)
{
    CFrustum* pFrustum = m_apFrustum[FRUSTUM_FIELD];
    if ( !pFrustum )
        return;

    m_bWaterVisible = FALSE;
    s_setVisibleCells.Clear();
    s_mapBlocksByDistance.Clear();
    // The visible blocks of the last frame stay referenced until the end; the new ones go to the
    // other buffer.
    SBlockCache** ppPrevVisible = m_ppVisibleBlocks;
    int nPrevVisible = m_nVisibleBlocks;
    m_ppVisibleBlocks = (ppPrevVisible == m_apVisibleBlockBuffer[0]) ? m_apVisibleBlockBuffer[1]
                                                                     : m_apVisibleBlockBuffer[0];
    m_nVisibleBlocks = 0;

    // The eye's cell is always visible.
    D3DXVECTOR3 vEyePosition(fX, fY, fZ);
    DWORD dwEyeKey;
    PositionToBlockKey(&dwEyeKey, &vEyePosition);
    SBlockCache* pEyeBlock = m_blockCache.Acquire(dwEyeKey);
    if ( pEyeBlock )
    {
        m_wCameraRegion = pEyeBlock->pRegion->wRegionId;
        s_setVisibleCells.InsertKey(BlockKeyToCell(pEyeBlock->dwKey));
        m_blockCache.Release(pEyeBlock->dwKey);
    }

    pFrustum->UpdateFromMatrices(&m_camera2.matProj, &m_camera2.matView, m_fViewDistance);

    // The view pyramid: the eye and the four far corners, at the view distance over the half field of
    // view.
    const D3DXVECTOR3& vEye = m_camera2.vEye;
    float fHalfFov = m_camera2.fFovDegrees * 0.5f * 0.017453292f;
    float fAspect = g_fBackBufferWidth / g_fBackBufferHeight;
    float fCos = (float)cos(fHalfFov);
    float fFarScale = m_fViewDistance / fCos / fCos;
    D3DXMATRIX matHalfFov;
    D3DXMatrixRotationY(&matHalfFov, fHalfFov);
    D3DXVECTOR4 vRotated;
    D3DXVECTOR3 vForward(0.0f, 0.0f, 1.0f);
    D3DXVec3Transform(&vRotated, &vForward, &matHalfFov);
    float fSin = vRotated.x;
    float fForward = vRotated.z;
    D3DXMATRIX matInvView;
    D3DXMatrixInverse(&matInvView, NULL, &m_camera2.matView);
    D3DXVECTOR3 vCornerLT = ViewPyramidCorner(-fSin * fAspect, fSin, fForward, fFarScale, matInvView);
    D3DXVECTOR3 vCornerRT = ViewPyramidCorner(fSin * fAspect, fSin, fForward, fFarScale, matInvView);
    D3DXVECTOR3 vCornerRB = ViewPyramidCorner(fSin * fAspect, -fSin, fForward, fFarScale, matInvView);
    D3DXVECTOR3 vCornerLB = ViewPyramidCorner(-fSin * fAspect, -fSin, fForward, fFarScale, matInvView);
    s_avViewPyramid[0] = vEye;
    s_avViewPyramid[1] = vCornerLT;
    s_avViewPyramid[2] = vCornerRT;
    s_avViewPyramid[3] = vCornerRB;
    s_avViewPyramid[4] = vCornerLB;

    D3DXVECTOR3 vEyeGround(vEye.x, 0.0f, vEye.z);
    DWORD dwCameraKey;
    PositionToClampedBlockKey(&dwCameraKey, &vEyeGround);
    m_nCameraBlockZ = (int)(dwCameraKey >> 20);
    m_nCameraBlockX = (int)((dwCameraKey >> 8) & 0xFFF);

    // The cells under the four faces of the pyramid (in block units of the map).
    float fRegionX = (float)(kBlocksPerRegion * LOBYTE(m_wCurrentRegion));
    float fRegionZ = (float)(kBlocksPerRegion * HIBYTE(m_wCurrentRegion));
    D3DXVECTOR3 vE = ToMapBlockUnits(vEyeGround, fRegionX, fRegionZ);
    D3DXVECTOR3 vLT = ToMapBlockUnits(vCornerLT, fRegionX, fRegionZ);
    D3DXVECTOR3 vRT = ToMapBlockUnits(vCornerRT, fRegionX, fRegionZ);
    D3DXVECTOR3 vRB = ToMapBlockUnits(vCornerRB, fRegionX, fRegionZ);
    D3DXVECTOR3 vLB = ToMapBlockUnits(vCornerLB, fRegionX, fRegionZ);
    RasterizeExpandedTriangleKeys(vE.x, vE.y, vE.z, vLT.x, vLT.y, vLT.z, vRT.x, vRT.y, vRT.z, &s_setVisibleCells);
    RasterizeExpandedTriangleKeys(vE.x, vE.y, vE.z, vRT.x, vRT.y, vRT.z, vRB.x, vRB.y, vRB.z, &s_setVisibleCells);
    RasterizeExpandedTriangleKeys(vE.x, vE.y, vE.z, vRB.x, vRB.y, vRB.z, vLB.x, vLB.y, vLB.z, &s_setVisibleCells);
    RasterizeExpandedTriangleKeys(vE.x, vE.y, vE.z, vLT.x, vLT.y, vLT.z, vLB.x, vLB.y, vLB.z, &s_setVisibleCells);

    float fViewportWidth = g_fBackBufferWidth;
    float fViewportHeight = g_fBackBufferHeight;
    D3DXMATRIX matViewProj;
    D3DXMATRIX matWorldViewProj;
    D3DXMatrixMultiply(&matViewProj, &m_camera2.matAux1, &m_camera2.matView);
    D3DXMatrixMultiply(&matWorldViewProj, &matViewProj, &m_camera2.matProj);

    // The blocks of the cells: acquired into the new buffer, their layer by distance (option 23: the
    // terrain LOD; the finer layers released), the ones in the frustum sorted by distance.
    typedef fast_set<DWORD>::SNode CellNode;
    for ( CellNode* pNode = s_setVisibleCells.First(); pNode != s_setVisibleCells.End(); pNode = fast_set<DWORD>::Next(pNode) )
    {
        DWORD dwKey = CellToBlockKey(pNode->key);
        SBlockCache* pBlock = m_blockCache.Acquire(dwKey);
        if ( !pBlock )
            continue;
        m_ppVisibleBlocks[m_nVisibleBlocks++] = pBlock;
        int nDeltaX = m_nCameraBlockX - (int)((dwKey >> 8) & 0xFFF);
        int nDeltaZ = m_nCameraBlockZ - (int)(dwKey >> 20);
        int nDistance2 = nDeltaX * nDeltaX + nDeltaZ * nDeltaZ;
        if ( m_adwOption[OPTION_MODEL_LOD] && nDistance2 > 16 )
            pBlock->byLayer = (nDistance2 > 39) ? ((nDistance2 > 81) ? 3 : 2) : 1;
        else
            pBlock->byLayer = 0;
        for ( int nLayer = 0; nLayer < pBlock->byLayer; ++nLayer )
        {
            if ( pBlock->apLayer[nLayer] )
                pBlock->ReleaseTerrainLayer(nLayer);
        }
        if ( pFrustum->IntersectsAxisAlignedBox(pBlock->GetWorldAabb()) )
            s_mapBlocksByDistance.InsertKey((DWORD)nDistance2)->value = pBlock;
    }

    // Nearest first: the horizon quads, then the edges stitched to the neighbours' layers.
    typedef fast_multi_map<DWORD, SBlockCache*>::SNode BlockNode;
    for ( BlockNode* pNode = s_mapBlocksByDistance.First(); pNode != s_mapBlocksByDistance.End();
          pNode = fast_multi_map<DWORD, SBlockCache*>::Next(pNode) )
    {
        SBlockCache* pBlock = pNode->value;
        const STerrainHeightPlane& plane = pBlock->heightPlane;
        STerrainQuad quad;
        pBlock->heightPlane.BuildSlopedTerrainQuad(&quad, pBlock->vWorldMin.x, pBlock->vWorldMin.z,
                                                   pBlock->vWorldMax.x, pBlock->vWorldMax.z,
                                                   STerrainHeightPlane::QUAD_BELOW);
        D3DXVECTOR4 avBottom[4];
        for ( int i = 0; i < 4; ++i )
            D3DXVec3Transform(&avBottom[i], &quad.avCorner[i], &matWorldViewProj);
        if ( pNode->key > 9 )
        {
            // Beyond 3 blocks: the top quad of the plane and its sides are tested (the results are not
            // used, as in the original).
            float fTop = plane.fHeightBase + plane.fMaxDeviation;
            float fDropX = plane.fSlopeX * 320.0f;
            float fDropZ = 320.0f * plane.fSlopeZ;
            D3DXVECTOR3 avTop[4] =
            {
                D3DXVECTOR3(pBlock->vWorldMin.x, fTop, pBlock->vWorldMin.z),
                D3DXVECTOR3(pBlock->vWorldMax.x, fTop - fDropX, pBlock->vWorldMin.z),
                D3DXVECTOR3(pBlock->vWorldMax.x, fTop - fDropX - fDropZ, pBlock->vWorldMax.z),
                D3DXVECTOR3(pBlock->vWorldMin.x, fTop - fDropZ, pBlock->vWorldMax.z),
            };
            D3DXVECTOR4 avTopProjected[4];
            for ( int i = 0; i < 4; ++i )
                D3DXVec3Transform(&avTopProjected[i], &avTop[i], &matWorldViewProj);
            for ( int i = 0; i < 4; ++i )
                m_visibleSlots.TestClippedHorizonSegment(avTopProjected[i], avTopProjected[(i + 1) % 4],
                                                         fViewportWidth, fViewportHeight);
            for ( int i = 0; i < 4; ++i )
                m_visibleSlots.TestClippedHorizonSegment(avTopProjected[i], avBottom[i], fViewportWidth,
                                                         fViewportHeight);
        }
        for ( int i = 0; i < 4; ++i )
            m_visibleSlots.AccumulateClippedHorizonSegment(avBottom[i], avBottom[(i + 1) % 4], fViewportWidth,
                                                           fViewportHeight);
        pBlock->bHorizonTested = 1;

        // The four neighbours (x - 1, z + 1, x + 1, z - 1; at the map's edge the block itself) that are
        // cached: a side whose stitch layer changes, or a block whose layer went down, is stitched again.
        DWORD dwKey = pBlock->dwKey;
        DWORD dwBlockX = (dwKey >> 8) & 0xFFF;
        DWORD dwBlockZ = dwKey >> 20;
        DWORD adwNeighbour[4] = { dwKey, dwKey, dwKey, dwKey };
        if ( dwBlockX )
            adwNeighbour[0] = (dwKey & ~0xFFF00) | ((dwBlockX - 1) << 8);
        if ( dwBlockZ < 0x300 )
            adwNeighbour[1] = (dwKey & 0xFFFFF) | ((dwBlockZ + 1) << 20);
        if ( dwBlockX < 0x600 )
            adwNeighbour[2] = (dwKey & ~0xFFF00) | (((dwBlockX + 1) & 0xFFF) << 8);
        if ( dwBlockZ )
            adwNeighbour[3] = (dwKey & 0xFFFFF) | ((dwBlockZ - 1) << 20);
        BYTE byStitchMask = 0;
        for ( int nSide = 0; nSide < 4; ++nSide )
        {
            SBlockCache* pNeighbour = m_blockCache.AcquireCached(adwNeighbour[nSide]);
            if ( !pNeighbour )
                continue;
            BYTE byLayer = pBlock->byLayer;
            BYTE byEdgeLayer = (pNeighbour->byLayer <= byLayer) ? byLayer : (BYTE)(byLayer + 1);
            if ( pBlock->abEdgeLayer[nSide] != byEdgeLayer )
            {
                pBlock->abEdgeLayer[nSide] = byEdgeLayer;
                byStitchMask |= 1 << nSide;
            }
            else if ( byLayer < pBlock->byPrevLayer )
            {
                byStitchMask |= 1 << nSide;
            }
            m_blockCache.Release(adwNeighbour[nSide]);
        }
        pBlock->byPrevLayer = pBlock->byLayer;
        if ( !byStitchMask || !m_bTerrainEnabled )
            continue;

        IDirect3DVertexBuffer9* pVertexBuffer = pBlock->pVertexBuffer->GetVertexBuffer();
        SBlockGridVertex* pVertices;
        // The whole buffer is locked: the edges written reach the whole 289-vertex grid (the
        // original locks the first 1536 bytes, 64 vertices).
        pVertexBuffer->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_NOSYSLOCK);
        int nStep = 1 << pBlock->byLayer;
        const SBlockMapData& mapData = pBlock->mapData;
        if ( byStitchMask & 1 )     // x - 1: column 0
            StitchEdge(pVertices, mapData, 0, kGridSide, nStep, pBlock->abEdgeLayer[0] == pBlock->byLayer);
        if ( byStitchMask & 2 )     // z + 1: row 16
            StitchEdge(pVertices, mapData, (kGridSide - 1) * kGridSide, 1, nStep,
                       pBlock->abEdgeLayer[1] == pBlock->byLayer);
        if ( byStitchMask & 4 )     // x + 1: column 16
            StitchEdge(pVertices, mapData, kGridSide - 1, kGridSide, nStep, pBlock->abEdgeLayer[2] == pBlock->byLayer);
        if ( byStitchMask & 8 )     // z - 1: row 0
            StitchEdge(pVertices, mapData, 0, 1, nStep, pBlock->abEdgeLayer[3] == pBlock->byLayer);
        pVertexBuffer->Unlock();
    }

    PrepareVisibleBlocks();

    // The water: the height of the nearest object-range block with water; with the reflection on, the
    // eye under it (+0.5) in a camera block with water.
    m_fWaterHeight = kNoWaterHeight;
    m_bEyeBelowWater = FALSE;
    for ( int i = 0; i < m_nObjectBlocks; ++i )
    {
        const SBlockMapData& mapData = m_ppSortedBlocks[i]->mapData;
        if ( mapData.byWaterType != SBlockMapData::WATER_NONE && mapData.byWaterFlag )
        {
            m_fWaterHeight = mapData.fWaterHeight;
            break;
        }
    }
    m_dw26B3 = 0;
    if ( m_adwOption[OPTION_WATER_REFLECTION] && m_fWaterHeight > kNoWaterHeight )
    {
        m_bWaterVisible = TRUE;
        if ( vEye.y - 0.5f < m_fWaterHeight )
        {
            DWORD dwKey = ((m_nCameraBlockX & 0xFFF) | (m_nCameraBlockZ << 12)) << 8;
            SBlockCache* pCameraBlock = m_blockCache.Acquire(dwKey);
            if ( pCameraBlock )
            {
                if ( pCameraBlock->mapData.byWaterType != SBlockMapData::WATER_NONE && pCameraBlock->mapData.byWaterFlag )
                    m_bEyeBelowWater = TRUE;
                m_blockCache.Release(dwKey);
            }
        }
    }

    for ( int i = 0; i < nPrevVisible; ++i )
    {
        if ( ppPrevVisible[i] )
            m_blockCache.Release(ppPrevVisible[i]->dwKey);
    }
}

// --- the environment textures ----------------------------------------------------------------------

namespace
{
    // A DDJ texture of the map pack by its formatted path (NULL when it cannot be loaded).
    IDirect3DTexture9* LoadMapPackTexture(IFileManager* pMapFM, LString& strPath, const char* pszPath)
    {
        strPath.assign(pszPath, strlen(pszPath));
        return LoadJmxDdjTextureFromFileSystem(g_pd3dDevice, pMapFM, strPath, TRUE);
    }

    template <int N>
    void ReleaseTextures(IDirect3DTexture9* (&apTexture)[N])
    {
        for ( int i = 0; i < N; ++i )
            ReleaseAndClear(apTexture[i]);
    }
}

// 0xA0D1B0
void SWorld::LoadEnvironmentTextures()
{
    ReleaseEnvironmentTextures();
    char szPath[MAX_PATH];
    LString strPath;

    sprintf_s(szPath, sizeof(szPath), "skybox\\glow.ddj");
    m_pSkyGlowTexture = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    for ( int i = 0; i < 8; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "sun\\lens%d.ddj", i + 1);
        m_apLensTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    for ( int i = 0; i < 30; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "sun\\moon%02d.ddj", i + 1);
        m_apMoonTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    for ( int i = 0; i < 3; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "weather\\attrib%02d.ddj", i + 1);
        m_apAttributeTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    sprintf_s(szPath, sizeof(szPath), "skybox\\cloud%d.ddj", 1);
    m_pCloudTexture = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    for ( int i = 0; i < 30; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "water\\water%d%02d.ddj", 1, i + 1);
        m_apWaterTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    sprintf_s(szPath, sizeof(szPath), "water\\water%d%02d.ddj", 2, 1);
    m_pWaterTexture2 = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    for ( int i = 0; i < 3; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "water\\wave%d.ddj", i + 1);
        m_apWaterWaveTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    for ( int i = 0; i < 3; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "weather\\rain%d.ddj", i + 1);
        m_apRainTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    for ( int i = 0; i < 2; ++i )
    {
        sprintf_s(szPath, sizeof(szPath), "weather\\snow%d.ddj", i + 1);
        m_apSnowTexture[i] = LoadMapPackTexture(m_pMapFM, strPath, szPath);
    }
    sprintf_s(szPath, sizeof(szPath), "skybox\\shadowsphere.ddj");
    m_pShadowSphereTexture = LoadMapPackTexture(m_pMapFM, strPath, szPath);
}

// 0x9F66B0
void SWorld::ReleaseEnvironmentTextures()
{
    ReleaseAndClear(m_pSkyGlowTexture);
    ReleaseTextures(m_apWaterWaveTexture);
    ReleaseTextures(m_apLensTexture);
    ReleaseTextures(m_apMoonTexture);
    ReleaseTextures(m_apAttributeTexture);
    ReleaseAndClear(m_pCloudTexture);
    ReleaseTextures(m_apWaterTexture);
    ReleaseAndClear(m_pWaterTexture2);
    ReleaseTextures(m_apRainTexture);
    ReleaseTextures(m_apSnowTexture);
    ReleaseAndClear(m_pShadowSphereTexture);
}
