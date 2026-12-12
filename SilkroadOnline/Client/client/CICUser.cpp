#include "CICUser.h"
#include "CCObjCharacter.h"               // the character model (m_pAnimation)
#include "AnimationSetNames.h"            // g_aAnimationSetNames (0x00EC6280)
#include "ScreenPrimitives.h"                  // DrawScreenFilledRect (0x842230)
#include "CTextStringManager.h"                 // g_TextStringManager (0x00EEDE90): the UI text table
#include "SGWndRuntimeClass.h"
#include <new>                                  // placement new
#include <d3d9.h>                               // IDirect3DDevice9 (the render device)
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include "MsgStreamBuffer.h"                    // CMsgStreamBuffer
#include "StringConvert.h"                      // MultiToWide, MultiToLWString
#include "CCObjAnimation.h"                     // m_pAnimation / m_pStallModel
#include "ICompoundObj.h"                       // the engine model (transform, afterimages)
#include "CCOSDataMgr.h"                        // the local character's pets (SetStallOpen)
#include "CNGFontCharManager.h"                 // SNGFontVertex (the screen-space vertex)
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the render-state cache and the D3D9 device
#include "Data/RefShopLookups.h"                // g_GlobalDataManager, SItemRecord
#include "Data/SObjectDefinition.h"             // GetEffectiveReferenceData()->byCountry
#include "Data/CCharacterData.h"               // SCharacterRecord (m_pCharRecord) : SObjectDefinition
#include "SGuildRecord.h"
#include "CFTPRuntimeTexture.h"
#include "CGuildManager.h"
#include "CCharacterDependentData.h"
#include "CICPlayer.h"                         // g_pLocalPlayer and the local character's members
#include "CIDecoSkill.h"
#include "SSkillEffectDef.h"
#include "CGame.h"                      // g_Game (its options / settings / pack files)
#include "Landscape/MapEngine/SWorld.h"
#include "CGFXVideo3d.h"                // g_pCamera (the video object)
#include "CGlobalObj.h"                        // g_GlobalObj (0x01112FB0): the render context
#include "ISNGDynVB.h"                 // g_pFontDynVB_EECD74: the screen-space vertex ring
#include "CNIFFreeBattlePvp.h"
#include "CNIFFreeBattlePvpSlot.h"
#include "CNInterfaceResource.h"                // g_NInterfaceResource: the interface windows by id
#include "CGInterface.h"
#include "TypeID.h"                             // STypeID: the shield / job-suit predicates
#include "WStringFromQuotedLine.h"              // the siege title text
#include "GlobalEffectManager.h"   // g_ppCommonIconTextures (0..2 job icons, 4 name flag, 5 monster marker, 6..11 siege marks), g_fortressIconTextures

// --- foreign globals (owned elsewhere; typed externs with their addresses) ---------------------------
// The runtime-class records (each class's slot 0 returns its record) and CICUser's class id.
// 0x00EF1BC0 (registered at 0xD76600): "CICUser", sizeof 0x82C, base CICharactor.
SGWndRuntimeClass g_CICUserRuntimeClass("CICUser", CICUser::CreateObject, CICUser::DestroyObject,
                                        &g_CICharactorRuntimeClass, sizeof(CICUser), 0);
extern SGWndRuntimeClass g_CICPlayerRuntimeClass;   // 0x00EF1B44  CICPlayer (the local character's class)

// The capture mode and the two siege filters of the game options menu (the local character and its
// GID are declared in CICPlayer.h).
extern BYTE  g_bCaptureMode;             // 0x00EEF5F4  only some characters are drawn while set
extern BYTE  g_bHideSiegeAllies;         // 0x00EEF5F6  no users of relation 201 / 203 are drawn
extern BYTE  g_bHideSiegeEnemies;        // 0x00EEF5F7  no users of relation 202 / 204 are drawn




// The text tables (unported): the name table.


// --- foreign functions (thiscall members modelled as typed pointers; the first parameter is ECX) ------

// --- statics of ICUser.cpp ------------------------------------------------------------------------------
int   CICUser::s_nRenderCount     = 0;   // 0x00EF1BBC
BYTE  CICUser::s_bySpawnHwanLevel = 0;   // 0x00EF1BB8
BYTE  CICUser::s_bySpawnNameFlags = 0;   // 0x00EF1BB9
BYTE  CICUser::s_byCooldownTenths = 0;   // 0x00EF1C00
float CICUser::s_fCooldownShrink  = 0;   // 0x00EF1C04

namespace
{
    const float  kModelHeightDefault    = 20.0f;          // the height blend starts here
    const WORD   kPendingStateMask      = CICUser::STATE_BIT_WEAPON_AURA | CICUser::STATE_BIT_SWORD_CHAIN
                                          | CICUser::STATE_BIT_8000;   // 0xA200 (inline 0x9C7B60)
    const BYTE   kNoTeam                = 0xFF;
    const BYTE   kVisibilityTranslucent = 4;
    const BYTE   kVisibilityStealthA    = 6;
    const BYTE   kVisibilityStealthB    = 7;
    const BYTE   kStanceStall           = 4;              // CICharactor::m_byStance of an open stall
    const int    kStateStand            = 3;
    const int    kStateStall            = 15;
    const int    kEquipSlotJobSuit      = 8;
    const int    kEquipSlotWeaponVisual = 6;
    const int    kCosStallAnimation     = 80;             // HasAnimation index of the pet stall pose
    const DWORD  kStallLabelColor       = 0xFFFEB5FF;
    const DWORD  kPlayerGuildLabelColor = 0xFFFEAD2E;
    const DWORD  kCooldownBarColor      = 0xFFFFEE1F;
    const DWORD  kHwanEffectPlain       = 0x80000000;     // the Hwan effect without a Hwan mode
    const DWORD  kEffectHostile         = 0x8000001E;
    const DWORD  kEffectGuildWar        = 0x80000028;
    const DWORD  kEffectWeaponAura      = 0x8000002A;     // + 1 while walking
    const DWORD  kEffectPvpCapeFirst    = 0x8000002C;     // + cape - 1
    const int    kWorldOptionHideLabels = 24;
    const int    kInterfaceEquipCooldown = 187;
    const double kLabelHeight           = 2.0;            // dbl_E1B898
    const double kLabelRideHeight       = 7.0;            // dbl_DA7C60
    const double kCooldownBarPerSecond  = 4.8f;           // dbl_DE2FA8
    const double kCooldownShrinkPerTenth = 0.48f;         // dbl_DE2FB0
    const double kCooldownBarLeft       = 24.0;           // dbl_D830A0
    const double kCooldownBarTop        = 10.0;           // dbl_E1B840
    const double kCooldownBarBottom     = 12.0;           // dbl_D89248
    const float  kIconSize              = 16.0f;          // dbl_E1B8E0
    const float  kIconStep              = 20.0f;          // dbl_E1B830
    const float  kSiegeIconSize         = 32.0f;          // dbl_D99A60
    const float  kSiegeIconRaise        = 44.0f;          // flt_DE3058
    const float  kSiegeIconRaiseGuild   = 64.0f;          // flt_DA0B68
    const float  kSiegeIconRaiseBars    = 16.0f;
    const float  kUnionEmblemOffset     = 36.0f;          // dbl_DE3048
    const float  kJobIconGap            = 4.0f;           // dbl_E1B860
    const D3DRENDERSTATETYPE    kRenderStateZEnable    = D3DRS_ZENABLE;
    const D3DRENDERSTATETYPE    kRenderStateAlphaTest  = D3DRS_ALPHATESTENABLE;
    const D3DRENDERSTATETYPE    kRenderStateAlphaRef   = D3DRS_ALPHAREF;
    const D3DRENDERSTATETYPE    kRenderStateAlphaFunc  = D3DRS_ALPHAFUNC;
    const D3DRENDERSTATETYPE    kRenderStateFog        = D3DRS_FOGENABLE;
    const DWORD  kIconAlphaRef          = 128;
    const UINT   kQuadBytes             = 4 * sizeof(SNGFontVertex);

    // Common icon textures.
    enum
    {
        ICON_JOB_FIRST      = 0,    // + object kind - 1
        ICON_NAME_FLAG      = 4,
        ICON_SIEGE_ALLY_1   = 6,    // relation 201 / 203, authority 1 / 2
        ICON_SIEGE_ALLY_2   = 7,
        ICON_SIEGE_FOE_1    = 8,    // relation 204 of a non-defending local guild
        ICON_SIEGE_FOE_2    = 9,
        ICON_SIEGE_ENEMY_1  = 10,   // relation 202 (/ 204 of a defending local guild)
        ICON_SIEGE_ENEMY_2  = 11,
    };
    // Guild relations of CCharacterDependentData::GetGuildRelationshipCode.
    enum
    {
        RELATION_201 = 201,
        RELATION_202 = 202,
        RELATION_203 = 203,
        RELATION_204 = 204,
    };
    // Model attachments (CCObjCharacter::SetSelectedAttachment).
    enum
    {
        ATTACHMENT_NONE        = -1,
        ATTACHMENT_SIEGE_ALLY  = 0,
        ATTACHMENT_SIEGE_OTHER = 3,
        ATTACHMENT_TEAM_0      = 3,
        ATTACHMENT_TEAM_1      = 4,
        ATTACHMENT_SIEGE_ENEMY = 4,
    };
    // The model's equipment parts for slot 59 of the compound object (the geometry key of a part, -1
    // when none): the shield / second weapon and the weapon.
    enum
    {
        PART_WEAPON  = 6,
        PART_SHIELD  = 7,
    };

    // The packed item type word (SObjectDefinition TypeID bits): bit 1 bionic, bits 2-4 TID1, 5-6 TID2,
    // 7-10 TID3, 11-15 TID4.
    bool IsEquipItem(WORD wType)
    {
        return !(wType & 0x0002) && (wType & 0x001C) == 0x000C && (wType & 0x0060) == 0x0020;
    }
    int GetTid3(WORD wType) { return (wType >> 7) & 0xF; }
    int GetTid4(WORD wType) { return wType >> 11; }

    // 0x9DB460 / 0x9DB4B0 / 0x9DB500: an accessory (TID3 5 or 12) of TID4 1 / 2 / 3.
    bool IsAccessoryOfKind(WORD wType, int nTid4)
    {
        return IsEquipItem(wType) && (GetTid3(wType) == 5 || GetTid3(wType) == 12) && GetTid4(wType) == nTid4;
    }



    // The renderer behind the render context (0xBBDA90 -> 0xBC1030).
    IObjRenderer* GetModelRenderer()
    {
        return g_GlobalObj.m_pRenderer;
    }


    // Append the quad to the screen vertex buffer and draw it as a fan (0x470060).
    void DrawIconQuad(const SNGFontVertex* pQuad)
    {
        int nBaseVertex;
        if (!g_pFontDynVB_EECD74->vtbl->AppendVertices(g_pFontDynVB_EECD74, pQuad, kQuadBytes, &nBaseVertex))
            return;
        IDirect3DVertexBuffer9* pVB = g_pFontDynVB_EECD74->vtbl->GetVertexBuffer(g_pFontDynVB_EECD74);
        g_RStateMgr.m_pDevice->SetStreamSource(0, pVB, 0, sizeof(SNGFontVertex));
        g_RStateMgr.DrawPrimitive(D3DPT_TRIANGLEFAN, nBaseVertex, 2);
    }

    // The texture coordinates of a full icon.
    void SetIconUV(SNGFontVertex* pQuad)
    {
        pQuad[0].u = 0.0f; pQuad[0].v = 0.0f;
        pQuad[1].u = 1.0f; pQuad[1].v = 0.0f;
        pQuad[2].u = 1.0f; pQuad[2].v = 1.0f;
        pQuad[3].u = 0.0f; pQuad[3].v = 1.0f;
    }

    // A square icon of fSize with its top-left corner at (fLeft, fTop).
    void PlaceIcon(SNGFontVertex* pQuad, float fLeft, float fTop, float fSize)
    {
        pQuad[0].x = fLeft;
        pQuad[3].x = fLeft;
        pQuad[1].x = fLeft + fSize;
        pQuad[2].x = fLeft + fSize;
        pQuad[0].y = fTop;
        pQuad[1].y = fTop;
        pQuad[2].y = fTop + fSize;
        pQuad[3].y = fTop + fSize;
    }

    // The local character's guild-war fortress flag (CICPlayer::QuerySiegeFortress, then the global
    // data flag of that fortress).
    bool IsLocalInSiegeFortress()
    {
        BYTE byFortress = g_pLocalPlayer->QuerySiegeFortress();
        return g_GlobalDataManager.IsFortressWarActive(byFortress) != 0;
    }

    bool IsPvpCapeWorn(BYTE byCape)
    {
        return byCape != CICUser::PVP_CAPE_NONE && byCape != 0;
    }
}

// --- lifecycle ---------------------------------------------------------------------------------------

// 0x9DBF50
CICUser::CICUser()
{
    // CICharactor base (0x9D2AD0); the four LWStrings are default-constructed.
    m_pAnimation = new CCObjCharacter(this);

    m_pStallModel       = NULL;
    m_dwStallItemId     = 0;
    m_dwUnknown2A4      = 0;
    m_byScrollMode      = 0;
    m_byInCombat        = 0;
    m_byJobType         = 0;
    m_byUnknown50E      = 0;
    m_pGuild            = NULL;
    m_byUnknown7B4      = 1;
    m_byJobLevel        = 1;

    // The model height blend starts finished at 20.
    m_blend22C.fDuration = 1.0f;
    m_blend22C.fRate     = 1.0f;
    m_blend22C.bDone     = 1;
    m_blend22C.vCurrent  = kModelHeightDefault;
    m_blend22C.vTarget   = kModelHeightDefault;
    m_blend22C.vStart    = kModelHeightDefault;
    m_blend22C.vDelta    = 0.0f;
    m_blend22C.fT        = 1.0f;

    m_byNameEffects        = 0;
    m_byAppliedNameEffects = 0;
    m_fUnknown218          = kModelHeightDefault;
    m_byEquipCooldownSeconds = 0;
    m_bySiegeAuthority     = 0;
    m_byEventTeam          = 0;
    m_bHwanMode            = 0;
    m_dwWeaponAuraEffect   = 0;
    m_dwPendingStateMask   = kPendingStateMask;
    m_byPvpCape            = PVP_CAPE_NONE;
    m_dwUnknown828         = 0;
}

// 0x9DC120; scalar deleting dtor 0x9DC380.
CICUser::~CICUser()
{
    SetRideGid(NULL);
    if (m_pStallModel)
    {
        delete m_pStallModel;   // scalar deleting destructor (slot 0, flags 1)
        m_pStallModel = NULL;
    }
    ReleaseGuildData();
    // The four strings, then ~CICharactor (0x9D2900).
}

// 0x9DC310
CICUser* CICUser::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CICUser));
    if (!pBlock)
        return NULL;
    return new (pBlock) CICUser();
}

// 0x9DACF0
void CICUser::DestroyObject(CICUser* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1.
    if (pObject)
    {
        pObject->~CICUser();
        MemCacheFree(pObject);
    }
}

// 0x9DC100 (slot 0)
void* CICUser::GetClassMetadataAddress()
{
    return &g_CICUserRuntimeClass;
}

// 0x9DC110 (slot 1)
int CICUser::GetClassMetadataValue()
{
    return (int)g_CICUserRuntimeClass.pParent;
}

// 0x9DB550 (slot 7)
void CICUser::OnCreate(void* /*pCreateParam*/)
{
}

// --- per frame -----------------------------------------------------------------------------------------

// 0x9DE6A0 (slot 9)
void CICUser::Update()
{
    // The ride of the spawn packet may spawn after its rider: mount it as soon as it exists.
    if (!GetRideObject() && m_dwUnknown2A4)
    {
        CICharactor* pRide = static_cast<CICharactor*>(GetGidObject(m_dwUnknown2A4));
        if (pRide)
        {
            ResetAnimation();
            m_movement.ApplyMovementPacket(&pRide->m_movement.serverPos.place);
            pRide->SetRiderGid(this);
            SetRideGid(pRide);
            RefreshModel();
            if (this == g_pLocalPlayer)
            {
                m_movement.SetActive(0);
                pRide->m_movement.SetActive(1);
            }
        }
    }

    if (m_pStallModel)
        m_pStallModel->SetAnimationBlendTime(1, 0.0f);

    // Without a PVP cape and the 0x828 override the effects follow every frame; otherwise only while
    // neither the hostile nor the guild-war bit is set.
    if ((!IsPvpCapeWorn(m_byPvpCape) && !m_dwUnknown828) || !(m_byNameEffects & (NAME_HOSTILE | NAME_GUILD_WAR)))
        UpdateNameEffects();

    CICharactor::Update();
}

// 0x9DD350 (slot 10)
void CICUser::Render()
{
    if (!ShouldDisplay())
        return;
    CICharactor::Render();
    if (!m_bVisible)
        return;
    ++s_nRenderCount;

    // The stall model stands where the user stands.
    if (m_pStallModel && !g_bCaptureMode)
    {
        ICompoundObj* pStall = m_pStallModel->m_pAnim;
        pStall->SetTransform(GetCompoundObj()->GetTransform());
        GetModelRenderer()->QueueRenderItem(m_pStallModel->m_pAnim, 0);
    }

    // The equipment cooldown bar under the name: 4.8 px per second, shrinking by 0.48 px per tenth.
    if (!m_byEquipCooldownSeconds)
        return;
    int nElapsedMs = (int)(GetTickCount() - m_dwEquipCooldownStart);
    if (nElapsedMs > 1000 * m_byEquipCooldownSeconds)
    {
        m_byEquipCooldownSeconds = 0;
        s_fCooldownShrink  = 0.0f;
        s_byCooldownTenths = 0;
        // The cape slot of the free-PVP window (the original looks the window up at every step).
        CNIFFreeBattlePvp* pWnd = static_cast<CNIFFreeBattlePvp*>(
            g_NInterfaceResource.GetInterface(kInterfaceEquipCooldown));
        if (pWnd && pWnd->m_pCapeButtons)
            pWnd->m_pCapeButtons->m_bCapeTakenOff = FALSE;
        return;
    }

    s_byCooldownTenths = (BYTE)(nElapsedMs / 100);
    s_fCooldownShrink  = (float)(s_byCooldownTenths * kCooldownShrinkPerTenth);
    if (g_World.IsOptionEnabled(kWorldOptionHideLabels))
        return;

    D3DXVECTOR3 vWorld = m_vWorldPos;
    double dHeight;
    if (m_bMovementFrozen && GetRideObject())
        dHeight = GetRideObject()->m_blend22C.vCurrent + kLabelRideHeight;
    else
        dHeight = m_blend22C.vCurrent + kLabelHeight;
    vWorld.y = (float)(dHeight + vWorld.y);
    D3DXVECTOR3 vScreen;
    g_pCamera->ProjectVertices(false, &vScreen, NULL, &vWorld, 1);   // video slot 33
    m_vLabelPos = vScreen;

    g_RStateMgr.SetRenderState(kRenderStateZEnable, 0);
    DWORD dwFog = 0;
    g_RStateMgr.GetRenderState(kRenderStateFog, &dwFog);
    if (dwFog)
        g_RStateMgr.SetRenderState(kRenderStateFog, 0);

    double dLeft = m_vLabelPos.x - kCooldownBarLeft;
    int nRight = (int)(m_byEquipCooldownSeconds * kCooldownBarPerSecond + dLeft - (int)s_fCooldownShrink);
    DrawScreenFilledRect((int)dLeft, (int)(m_vLabelPos.y + kCooldownBarTop), nRight,
                         (int)(m_vLabelPos.y + kCooldownBarBottom), kCooldownBarColor);

    if (dwFog)
        g_RStateMgr.SetRenderState(kRenderStateFog, 1);
    g_RStateMgr.SetRenderState(kRenderStateZEnable, 1);
}

// 0x9DEA30 (slot 15)
void CICUser::OnTransformChanged(int nKind, int nParam)
{
    if (nKind == TRANSFORM_STATUS)
    {
        // nParam is the screen position of the labels (CICharactor::DrawNameLabels). The icons are
        // alpha-tested textures.
        const D3DXVECTOR3* pScreen = reinterpret_cast<const D3DXVECTOR3*>(nParam);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetRenderState(kRenderStateAlphaTest, 1);
        g_RStateMgr.SetRenderState(kRenderStateAlphaFunc, D3DCMP_GREATEREQUAL);
        g_RStateMgr.SetRenderState(kRenderStateAlphaRef, kIconAlphaRef);
        DWORD dwFog = 0;
        g_RStateMgr.GetRenderState(kRenderStateFog, &dwFog);
        if (dwFog)
            g_RStateMgr.SetRenderState(kRenderStateFog, 0);

        // One quad over the name background, at the labels' depth, serves the name and siege icons.
        SNGFontVertex quad[4];
        m_nameFont.BuildBackgroundVertices(pScreen, quad);
        for (int i = 0; i < 4; ++i)
            quad[i].z = m_vLabelPos.z;
        SetIconUV(quad);
        DrawNameIcons(quad);
        if (m_pGuild)
        {
            DrawSiegeIcon(quad, pScreen);
            DrawGuildLabel(pScreen);
        }

        if (dwFog)
            g_RStateMgr.SetRenderState(kRenderStateFog, 1);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        g_RStateMgr.SetRenderState(kRenderStateAlphaTest, 0);
    }
    CICharactor::OnTransformChanged(nKind, nParam);
}

// Part of 0x9DEA30: the job icon right of the name, the name-flag icon left of it.
void CICUser::DrawNameIcons(SNGFontVertex* quad)
{
    float fRight = quad[1].x;   // right edge of the name background
    if (!g_Game.m_gameOptions.bShowOwnName)
        return;

    // A title stands left of the name, centred over it: the icons go left of the title.
    float fLeft = quad[0].x;
    if (!m_strTitle.empty())
        fLeft = (float)(fLeft - (m_titleFont.m_nTextWidth * 0.5 + 2.0));
    PlaceIcon(quad, fLeft - kIconStep, quad[0].y, kIconSize);

    BYTE byKind = GetObjectKind();
    if (byKind >= 1 && byKind <= 3)
        g_RStateMgr.SetTexture(0, g_ppCommonIconTextures[ICON_JOB_FIRST + byKind - 1]);
    if (GetObjectKind() != KIND_DEFAULT)
    {
        float fSavedLeft = quad[0].x;
        PlaceIcon(quad, fRight + kJobIconGap, quad[0].y, kIconSize);
        DrawIconQuad(quad);
        PlaceIcon(quad, fSavedLeft, quad[0].y, kIconSize);
    }
    if (HasNameFlag())
    {
        g_RStateMgr.SetTexture(0, g_ppCommonIconTextures[ICON_NAME_FLAG]);
        DrawIconQuad(quad);
        // The original moves the quad another 20 px left; nothing draws after it.
    }
}

// Part of 0x9DEA30: the siege authority icon over a user of a siege guild.
void CICUser::DrawSiegeIcon(SNGFontVertex* quad, const D3DXVECTOR3* pScreen)
{
    if (!IsLocalInSiegeFortress() || !g_Game.m_gameOptions.bShowSiegeIcons)
        return;
    int nRelation = g_charDependentData.GetGuildRelationshipCode(m_pGuild->dwGuildId);
    if (!m_pGuild->dwGuildId)
        return;

    bool bLocalDefends = g_charDependentData.IsSiegeGuild(g_charDependentData.m_guild.dwGuildId) != 0;
    int nIcon = -1;
    switch (nRelation)
    {
    case RELATION_201:
    case RELATION_203:
        if (m_bySiegeAuthority == SIEGE_COMMANDER)
            nIcon = ICON_SIEGE_ALLY_1;
        else if (m_bySiegeAuthority == SIEGE_SUBCOMMANDER)
            nIcon = ICON_SIEGE_ALLY_2;
        break;
    case RELATION_202:
    case RELATION_204:
        if (nRelation == RELATION_204 && !bLocalDefends)
        {
            if (m_bySiegeAuthority == SIEGE_COMMANDER)
                nIcon = ICON_SIEGE_FOE_1;
            else if (m_bySiegeAuthority == SIEGE_SUBCOMMANDER)
                nIcon = ICON_SIEGE_FOE_2;
        }
        else if (m_bySiegeAuthority == SIEGE_COMMANDER)
            nIcon = ICON_SIEGE_ENEMY_1;
        else if (m_bySiegeAuthority == SIEGE_SUBCOMMANDER)
            nIcon = ICON_SIEGE_ENEMY_2;
        break;
    default:
        break;
    }
    if (nIcon < 0)
        return;

    g_RStateMgr.SetTexture(0, g_ppCommonIconTextures[nIcon]);
    SetIconUV(quad);

    // Above the name, the guild label and the shown status bars.
    float fRaise = kSiegeIconRaise;
    if (g_Game.m_gameOptions.bShowGuildNames)
        fRaise = kSiegeIconRaiseGuild;
    if (IsExactKindOf(&g_CICPlayerRuntimeClass) && g_Game.m_gameOptions.bShowOwnBars && g_dwLocalPlayerGID == m_dwGID)
        fRaise = fRaise + kSiegeIconRaiseBars;
    if (g_charDependentData.HasPartyMemberNamed(m_strName)
        && g_Game.m_gameOptions.bShowPartyBars && g_dwLocalPlayerGID != m_dwGID)
        fRaise = fRaise + kSiegeIconRaiseBars;
    PlaceIcon(quad, pScreen->x - kIconSize, pScreen->y - fRaise, kSiegeIconSize);
    g_RStateMgr.SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    DrawIconQuad(quad);
}

// Part of 0x9DEA30: "[guild * grant(siege title)]" over the name, the two emblems left of it and the
// fortress icon right of it.
void CICUser::DrawGuildLabel(const D3DXVECTOR3* pScreen)
{
    if (GetObjectKind() != KIND_DEFAULT || !g_Game.m_gameOptions.bShowGuildNames)
        return;

    m_vLabelPos.y = (float)(m_vLabelPos.y - kIconStep);
    LWString strLabel;
    if (!m_strGrantName.empty())
    {
        LWString strGrant(L" * ");
        strGrant.append(m_strGrantName);
        strLabel.assign(L"[");
        strLabel.append(m_strGuildName);
        strLabel.append(strGrant);
        if ((IsLocalInSiegeFortress()
             || g_GlobalDataManager.FindFortressIdByGuildName(m_strGuildName))
            && !m_strSiegeTitle.empty())
        {
            LWString strTitle(L"(");
            strTitle.append(m_strSiegeTitle);
            strTitle.append(L")");
            strLabel.append(strTitle);
        }
    }
    else
    {
        strLabel.assign(L"[");
        strLabel.append(m_strGuildName);
        if ((IsLocalInSiegeFortress()
             || g_GlobalDataManager.FindFortressIdByGuildName(m_strGuildName))
            && !m_strSiegeTitle.empty())
        {
            LWString strTitle(L" * ");
            strTitle.append(L"(");
            strTitle.append(m_strSiegeTitle);
            strTitle.append(L")");
            strLabel.append(strTitle);
        }
    }
    strLabel.append(L"]");
    m_pGuild->pNameLabel->SetTextWithDefaultFont(&strLabel);
    m_pGuild->pNameLabel->RenderBackground(&m_vLabelPos, 255);

    SNGFontVertex quad[4];
    if (m_pGuild->pGuildEmblem)
    {
        m_pGuild->pNameLabel->BuildBackgroundVertices(pScreen, quad);
        SetIconUV(quad);
        PlaceIcon(quad, quad[0].x - kIconStep, quad[0].y, kIconSize);
        g_RStateMgr.SetTexture(0, m_pGuild->pGuildEmblem->GetTexture());
        DrawIconQuad(quad);
    }
    if (m_pGuild->pUnionEmblem)
    {
        m_pGuild->pNameLabel->BuildBackgroundVertices(pScreen, quad);
        SetIconUV(quad);
        PlaceIcon(quad, quad[0].x - kUnionEmblemOffset, quad[0].y, kIconSize);
        g_RStateMgr.SetTexture(0, m_pGuild->pUnionEmblem->GetTexture());
        DrawIconQuad(quad);
    }

    // The fortress the guild holds: its icon right of the label.
    DWORD dwFortressId = g_GlobalDataManager.FindFortressIdByGuildName(m_pGuild->strName);
    if (!dwFortressId)
        return;
    m_pGuild->pNameLabel->BuildBackgroundVertices(pScreen, quad);
    SetIconUV(quad);
    int nLabelWidth = m_pGuild->pNameLabel->m_nTextWidth + 5;
    PlaceIcon(quad, nLabelWidth + quad[0].x, quad[0].y, kIconSize);
    g_RStateMgr.SetTexture(0, g_fortressIconTextures[dwFortressId]);
    DrawIconQuad(quad);
}

// 0x9DB940 (slot 16)
void CICUser::RefreshModel()
{
    if (m_pAnimation->m_pAnim)
    {
        UpdateEquipmentColor();
        m_pAnimation->RefreshAnimation();
    }
}

// 0x9DAF10 (slot 19)
void CICUser::Despawn(int bImmediate)
{
    // An invisible / stealthed user disappears without the fade.
    BYTE byMode = m_byVisibilityMode;
    if (byMode == kVisibilityTranslucent || byMode == kVisibilityStealthA || byMode == kVisibilityStealthB)
        bImmediate = 1;
    RemoveNameMapping(m_strName);
    CIGIDObject::Despawn(bImmediate);
}

// 0x9DB140 (slot 20)
bool CICUser::IsVisible()
{
    return CICharactor::IsVisible() && ShouldDisplay();
}

// --- spawn ----------------------------------------------------------------------------------------------

// 0x9DBC30 (slot 22)
void CICUser::LoadReferenceData(CMsgStreamBuffer* pMsg)
{
    CICharactor::LoadReferenceData(pMsg);
    m_pAnimation->m_pResData = m_pCharRecord;
    pMsg->ReadBytes(&m_byBodyShape, 1);
    // The local character's reference block ends here.
    if (!IsExactKindOf(&g_CICPlayerRuntimeClass))
        pMsg->ReadBytes(&s_bySpawnHwanLevel, 1);
    if (!IsExactKindOf(&g_CICPlayerRuntimeClass))
        pMsg->ReadBytes(&m_byPvpCape, 1);
    if (!IsExactKindOf(&g_CICPlayerRuntimeClass))
        pMsg->ReadBytes(&s_bySpawnNameFlags, 1);
}

// 0x9DDC40 (slot 23)
void CICUser::ReadSpawnPosition(CMsgStreamBuffer* pMsg)
{
    CICharactor::ReadSpawnPosition(pMsg);
    BYTE bPlayer = IsKindOf(&g_CICPlayerRuntimeClass);

    LString strNarrow;
    *pMsg >> strNarrow;     // 0x4F7A70
    m_strName = MultiToLWString(strNarrow);
    if (bPlayer)
    {
        LString strJobAlias;
        *pMsg >> strJobAlias;     // 0x4F7A70
        LWString strJobAliasWide = MultiToLWString(strJobAlias);
        static_cast<CICPlayer*>(this)->SetJobAlias(strJobAliasWide);
    }

    BYTE abyJob[2];
    pMsg->ReadBytes(&abyJob[0], 1);
    pMsg->ReadBytes(&abyJob[1], 1);
    DWORD adwPlayerJob[3] = { 0, 0, 0 };
    if (bPlayer == 1)
    {
        pMsg->ReadBytes(&adwPlayerJob[0], 4);
        pMsg->ReadBytes(&adwPlayerJob[1], 4);
        pMsg->ReadBytes(&adwPlayerJob[2], 4);
    }
    SetJobType(abyJob[0]);
    SetJobLevel(abyJob[1]);
    if (bPlayer)
    {
        CICPlayer* pPlayer = static_cast<CICPlayer*>(this);
        pPlayer->SetJobData0(adwPlayerJob[0]);
        pPlayer->SetJobData1(adwPlayerJob[1]);
        pPlayer->SetJobData2(adwPlayerJob[2]);
    }

    pMsg->ReadBytes(&m_byPkState, 1);
    BYTE bRiding;
    pMsg->ReadBytes(&bRiding, 1);
    pMsg->ReadBytes(&m_byInCombat, 1);
    SetRideState(bRiding);
    if (m_bMovementFrozen == 1)
        pMsg->ReadBytes(&m_dwUnknown2A4, 4);   // GID of the ride (mounted by Update)

    if (!bPlayer)
    {
        pMsg->ReadBytes(&m_byScrollMode, 1);
        pMsg->ReadBytes(&m_byStance, 1);
        pMsg->ReadBytes(&m_byUnknown50E, 1);

        DWORD dwGuildId = 0;
        DWORD dwCrestRevision = 0;
        DWORD dwUnionId = 0;
        DWORD dwUnionCrestRevision = 0;
        LString strGuildNarrow;
        *pMsg >> strGuildNarrow;     // 0x4F7A70
        m_strGuildName = MultiToLWString(strGuildNarrow);

        if (GetObjectKind() == KIND_DEFAULT)
        {
            LString strGrantNarrow;
            pMsg->ReadBytes(&dwGuildId, 4);
            *pMsg >> strGrantNarrow;     // 0x4F7A70
            LWString strGrant = MultiToLWString(strGrantNarrow);
            pMsg->ReadBytes(&dwCrestRevision, 4);
            pMsg->ReadBytes(&dwUnionId, 4);
            pMsg->ReadBytes(&dwUnionCrestRevision, 4);
            BYTE byFriendly;
            pMsg->ReadBytes(&byFriendly, 1);
            // The guilds at war with the local one: listed while the flag is 0, removed with 1.
            if (dwGuildId && !byFriendly)
            {
                g_guildWarMap.insert(dwGuildId);
            }
            else if (byFriendly == 1)
            {
                LSet<DWORD>::Type::iterator it = g_guildWarMap.find(dwGuildId);
                if (it != g_guildWarMap.end())
                    g_guildWarMap.erase(it);
            }
            BYTE byAuthority;
            pMsg->ReadBytes(&byAuthority, 1);
            SetSiegeAuthority(byAuthority);
            if (!strGrantNarrow.empty())
                SetGrantName(strGrant);
        }
        if (!m_strGuildName.empty())
            SetGuildByName(&m_strGuildName, dwGuildId, dwCrestRevision, dwUnionId, dwUnionCrestRevision);

        if (m_byStance == kStanceStall)
        {
            DWORD dwStallItemId = 0;
            LString strStallNarrow;
            *pMsg >> strStallNarrow;     // 0x4F7A70
            pMsg->ReadBytes(&dwStallItemId, 4);
            MultiToWide(strStallNarrow.c_str(), &m_strStallName);
            m_strStallName = L"[" + m_strStallName;
            m_strStallName.append(L"]", 1);
            m_dwStallItemId = dwStallItemId;
        }
        pMsg->ReadBytes(&m_byEquipCooldownSeconds, 1);
        StartEquipCooldown(m_byEquipCooldownSeconds);
    }

    pMsg->ReadBytes(&m_byEventTeam, 1);
    UpdateNameColor();
}

// 0x9DADE0 (slot 24)
void CICUser::LoadReferenceModel(int nFlags)
{
    CIGIDObject::LoadReferenceModel(nFlags);
    static_cast<CCObjCharacter*>(m_pAnimation)->SetBodyShape(m_byBodyShape, 0);
}

// 0x9DE2F0 (slot 25)
void CICUser::ReadSpawnData(CMsgStreamBuffer* pMsg)
{
    LoadReferenceData(pMsg);

    // The equipment: a slot count (not used), the item count, then per item its id and, for an equip
    // item, the plus value.
    BYTE byCount;
    pMsg->ReadBytes(&byCount, 1);
    pMsg->ReadBytes(&byCount, 1);
    for (int nLeft = byCount; nLeft > 0; --nLeft)
    {
        DWORD dwItemId;
        pMsg->ReadBytes(&dwItemId, 4);
        // An unknown item id counts as no equipment (the original reads through the NULL record).
        const SItemRecord* pItem = g_GlobalDataManager.GetItemData(dwItemId);
        if (pItem && IsEquipItem(pItem->wTypeBits))
        {
            int nSlot = GetEquipSlotFromTypeId(pItem->wTypeBits);
            BYTE byPlus;
            pMsg->ReadBytes(&byPlus, 1);
            if (nSlot >= 0)
                SetEquipVisual(nSlot, dwItemId, byPlus);
        }
    }
    SetObjectKind(GetJobKindFromItem(GetEquipmentItem(kEquipSlotJobSuit)));

    // The avatar items: a slot count (not used), the item count, then per item its id and, for an
    // avatar part (TID3 13 / 14), the plus value.
    pMsg->ReadBytes(&byCount, 1);
    pMsg->ReadBytes(&byCount, 1);
    for (int nLeft = byCount; nLeft > 0; --nLeft)
    {
        DWORD dwItemId;
        pMsg->ReadBytes(&dwItemId, 4);
        const SItemRecord* pItem = g_GlobalDataManager.GetItemData(dwItemId);
        WORD wType = pItem ? pItem->wTypeBits : 0;          // an unknown item is no avatar part
        if (IsEquipItem(wType) && (GetTid3(wType) == 13 || GetTid3(wType) == 14))
        {
            BYTE byPlus;
            pMsg->ReadBytes(&byPlus, 1);
            ApplyItemVisualChange(dwItemId);
        }
    }

    // The transform: the object, then (for a monster record) the items it shows.
    LList<DWORD>::Type transformItems;
    BYTE bTransformed;
    DWORD dwTransformId = 0;
    pMsg->ReadBytes(&bTransformed, 1);
    if (bTransformed)
    {
        pMsg->ReadBytes(&dwTransformId, 4);
        // An unknown transform object is no transform (the original reads through NULL).
        const SObjectDefinition* pTransform = g_GlobalDataManager.FindObjectRecordById(dwTransformId);
        if (!pTransform)
            bTransformed = 0;
        WORD wType = pTransform ? pTransform->wTypeBits : 0;
        if ((wType & 0x0002) && (wType & 0x001C) == 0x0004 && (wType & 0x0060) == 0x0020)
        {
            BYTE byItemCount;
            pMsg->ReadBytes(&byItemCount, 1);
            pMsg->ReadBytes(&byItemCount, 1);
            for (int nLeft = byItemCount; nLeft > 0; --nLeft)
            {
                DWORD dwTransformItem;
                pMsg->ReadBytes(&dwTransformItem, 4);
                transformItems.push_back(dwTransformItem);
            }
        }
    }

    if (!IsExactKindOf(&g_CICPlayerRuntimeClass))
        ApplyHostileAndNameFlags(s_bySpawnNameFlags);
    ReadSpawnPosition(pMsg);
    LoadReferenceModel(0);
    UpdateModelHeight();
    if (m_byPvpCape >= 1 && m_byPvpCape <= PVP_CAPE_YELLOW)
        SetAttachedEffect(kEffectPvpCapeFirst + m_byPvpCape - 1);
    ApplySpawnPosition();
    RegisterNameMapping(m_strName);
    if (bTransformed)
        SetTransformObject(dwTransformId, &transformItems);
    RefreshModel();
}

// 0x9DBCC0 (slot 27)
void CICUser::ApplySpawnPosition()
{
    if (this == g_pLocalPlayer)
    {
        DWORD dwJobSuit = static_cast<CCObjCharacter*>(m_pAnimation)->GetEquipItemId(kEquipSlotJobSuit);
        if (dwJobSuit)
            m_byObjectKind = GetJobKindFromItem(dwJobSuit);
    }
    else
    {
        RefreshModel();
    }
    SetHwanMode(s_bySpawnHwanLevel);
    CICharactor::ApplySpawnPosition();
}

// --- combat ----------------------------------------------------------------------------------------------

// 0x9DE780 (slot 42)
bool CICUser::CanAttack(int bForce)
{
    CICUser* pLocal = g_pLocalPlayer;
    // In a team event only the other team.
    if (pLocal->m_byEventTeam != kNoTeam)
        return pLocal->m_byEventTeam != m_byEventTeam;
    if (CICharactor::CanAttack(bForce))
        return true;

    SGuildRecord* pGuild = m_pGuild;
    if (IsLocalInSiegeFortress() && pGuild)
    {
        switch (g_charDependentData.GetGuildRelationshipCode(pGuild->dwGuildId))
        {
        case RELATION_201:
        case RELATION_203:
            return false;
        case RELATION_202:
        case RELATION_204:
            return true;
        default:
            break;
        }
    }

    DWORD dwJobSuit = GetEquipmentItem(kEquipSlotJobSuit);
    DWORD dwLocalJobSuit = pLocal->GetEquipmentItem(kEquipSlotJobSuit);
    const SItemRecord* pJobSuit = NULL;
    const SItemRecord* pLocalJobSuit = NULL;
    if (dwJobSuit && dwLocalJobSuit)
    {
        pJobSuit = g_GlobalDataManager.GetItemData(dwJobSuit);
        pLocalJobSuit = g_GlobalDataManager.GetItemData(dwLocalJobSuit);
    }

    // Two PVP capes: another colour, or the yellow one of the local character.
    BYTE byCape = m_byPvpCape;
    BYTE byLocalCape = pLocal->m_byPvpCape;
    if (IsPvpCapeWorn(byCape) && IsPvpCapeWorn(byLocalCape))
        return byCape != byLocalCape || byLocalCape == PVP_CAPE_YELLOW;

    // Two job suits of the job tiers never fight here.
    if (pJobSuit && pLocalJobSuit && STypeID(pJobSuit->wTypeBits).IsJobSuit()
        && STypeID(pLocalJobSuit->wTypeBits).IsJobSuit())
        return false;
    if (bForce)
        return true;
    if (!pGuild)
        return false;

    // Guild members at war: not the own guild.
    BYTE byRelation = pLocal->GetCombatRelationFlags() & GetCombatRelationFlags();
    if ((byRelation & RELATION_GUILD_WAR) && byRelation < RELATION_JOB)
    {
        LWString strLocalGuild = g_charDependentData.m_guild.strName;
        if (!strLocalGuild.empty() && strLocalGuild == pGuild->strName)
            return false;
    }
    return g_charDependentData.IsHostileGuildName(pGuild->strName) != 0;
}

// 0x9DB010 (slot 51)
int CICUser::HandleEvent()
{
    return reinterpret_cast<int>(static_cast<CCObjCharacter*>(m_pAnimation)->GetEquippedItemData(kEquipSlotWeaponVisual));
}

// 0x9DB160 (slot 52)
void CICUser::ResetReferenceData()
{
    m_byJobType = 0;
    m_byJobLevel = 1;
    CICharactor::ResetReferenceData();
}

// 0x9DB9E0 (slot 53)
void CICUser::OnPendingStateEntered(DWORD dwStateBit)
{
    if (dwStateBit == STATE_BIT_WEAPON_AURA)
    {
        // The aura of visual 2 (running only) / 3 (walk or run).
        if (m_dwWeaponAuraEffect || !HasActionFlag(1))
            return;
        DWORD dwEffect;
        if (m_dwVisualId == 2)
        {
            if (m_movement.bRun != 1)
                return;
            dwEffect = kEffectWeaponAura;
        }
        else if (m_dwVisualId == 3)
        {
            dwEffect = kEffectWeaponAura + (m_movement.bRun != 1 ? 1 : 0);
        }
        else
        {
            return;
        }
        CIDecoSkill* pDeco = CIDecoSkill::CreateObject();
        pDeco->StartSkillActionById(0, this, dwEffect, 1, 0, 0);
        AddAttachedEntity(pDeco);
        m_dwWeaponAuraEffect = dwEffect;
    }
    else if (dwStateBit == STATE_BIT_SWORD_CHAIN)
    {
        // The sword afterimages of SKILL_CH_SWORD_CHAIN_A on the weapon and shield parts.
        if (!g_pCGInterface->m_bCameraFlag3CE)
            return;
        ICompoundObj* pModel = GetCompoundObj();
        int nShieldKey = pModel->FindResourceKeyByKind(PART_SHIELD);
        if (nShieldKey != -1)
        {
            const SSkillEffectDef* pDef =
                g_GlobalEffectManager.FindSkillEffectDef(ResolveNameToId(L"SKILL_CH_SWORD_CHAIN_A", NULL));
            if (pDef)
                pModel->StartFirstAfterimage(nShieldKey, pDef->afterimage.byKey,
                                             reinterpret_cast<DWORD>(pDef->afterimage.pTexture),
                                             pDef->afterimage.dwColor, pDef->afterimage.dwBlend, 0);
        }
        int nWeaponKey = pModel->FindResourceKeyByKind(PART_WEAPON);
        if (nWeaponKey != -1)
        {
            const SSkillEffectDef* pDef =
                g_GlobalEffectManager.FindSkillEffectDef(ResolveNameToId(L"SKILL_CH_SWORD_CHAIN_A", NULL));
            if (pDef)
                pModel->StartSecondAfterimage(nWeaponKey, pDef->afterimage.byKey,
                                              reinterpret_cast<DWORD>(pDef->afterimage.pTexture),
                                              pDef->afterimage.dwColor, pDef->afterimage.dwBlend, 0);
        }
    }
}

// 0x9DB180 (slot 54)
void CICUser::OnPendingStateLeft(DWORD dwStateBit)
{
    int nCurrentParam = m_pCurrentStateSlot ? m_pCurrentStateSlot->nParam : 0;
    ApplyActionFlagRule(3, 2, 0, NULL, 0, (int)(WORD)dwStateBit, nCurrentParam);
    if (dwStateBit == STATE_BIT_WEAPON_AURA)
    {
        if (m_dwWeaponAuraEffect)
        {
            RemoveAttachedEntitiesWithId(m_dwWeaponAuraEffect);
            m_dwWeaponAuraEffect = 0;
        }
    }
    else if (dwStateBit == STATE_BIT_SWORD_CHAIN)
    {
        GetCompoundObj()->ClearAllAfterimagePositions();
    }
}

// --- members ---------------------------------------------------------------------------------------------

// 0x9D4DE0
DWORD CICUser::GetGuildId()
{
    return m_pGuild ? m_pGuild->dwGuildId : 0;
}

// 0x9DAD50
bool CICUser::ShouldDisplay()
{
    if (IsExactKindOf(&g_CICPlayerRuntimeClass) || !m_pGuild)
        return true;
    int nRelation = g_charDependentData.GetGuildRelationshipCode(m_pGuild->dwGuildId);
    if (g_bHideSiegeAllies && (nRelation == RELATION_201 || nRelation == RELATION_203))
        return false;
    if (g_bHideSiegeEnemies && (nRelation == RELATION_202 || nRelation == RELATION_204))
        return false;
    return true;
}

// 0x9DADB0
void CICUser::SetNameFlag(BYTE bOn)
{
    if (HasNameFlag() == bOn)
        return;
    if (bOn)
        m_byNameEffects |= NAME_FLAG;
    else
        m_byNameEffects &= ~NAME_FLAG;
}

// 0x9DB560
void CICUser::SetHostileFlag(BYTE bOn)
{
    // Bit 2 (guild war) forces the update even without a change.
    if ((BYTE)HasHostileFlag() == bOn && !(m_byNameEffects & NAME_GUILD_WAR))
        return;
    if (bOn)
    {
        m_byNameEffects |= NAME_HOSTILE;
        if (!IsPvpCapeWorn(m_byPvpCape) && !m_dwUnknown828)
            SetAttachedEffect(kEffectHostile);
    }
    else
    {
        m_byNameEffects &= ~NAME_HOSTILE;
        if (!IsPvpCapeWorn(m_byPvpCape) && !m_dwUnknown828)
            ClearAttachedEffect();
    }
}

// 0x9DB970
void CICUser::ApplyHostileAndNameFlags(BYTE byFlags)
{
    SetHostileFlag((byFlags & 2) != 0);
    SetNameFlag(byFlags & 1);
}

// 0x9DAFE0
void CICUser::StartEquipCooldown(BYTE bySeconds)
{
    m_byEquipCooldownSeconds = bySeconds;
    m_dwEquipCooldownStart = GetTickCount();
}

// 0x9DB110
void CICUser::ReleaseGuildData()
{
    if (m_pGuild)
    {
        g_guildManager.ReleaseGuild(m_pGuild);
        m_pGuild = NULL;
    }
}

// 0x9DB840
void CICUser::UpdateEquipmentColor()
{
    if (!m_pAnimation || !m_pAnimation->m_pAnim || !g_pLocalPlayer)
        return;
    if (g_pLocalPlayer->m_byEventTeam != kNoTeam)
    {
        ApplyEventTeamAttachment();
        return;
    }
    if (IsLocalInSiegeFortress())
    {
        ApplySiegeAttachment();
        return;
    }
    if (static_cast<CCObjCharacter*>(m_pAnimation)->HasSelectedAttachment())
        static_cast<CCObjCharacter*>(m_pAnimation)->SetSelectedAttachment(ATTACHMENT_NONE);
}

// 0x9DAE50 (chunk of 0x9DB840)
void CICUser::ApplyEventTeamAttachment()
{
    if (m_byEventTeam == 0)
        static_cast<CCObjCharacter*>(m_pAnimation)->SetSelectedAttachment(ATTACHMENT_TEAM_0);
    else if (m_byEventTeam == 1)
        static_cast<CCObjCharacter*>(m_pAnimation)->SetSelectedAttachment(ATTACHMENT_TEAM_1);
}

// 0x9DB750 (chunk of 0x9DB840)
void CICUser::ApplySiegeAttachment()
{
    if (GetCurrentDisplayConfig()->current.byUnknown0F == 1 || !IsInEventOrSiege())
    {
        static_cast<CCObjCharacter*>(m_pAnimation)->SetSelectedAttachment(ATTACHMENT_NONE);
        return;
    }
    SGuildRecord* pGuild = GetGuild();
    if (!pGuild || !g_pLocalPlayer->GetGuildId())
    {
        static_cast<CCObjCharacter*>(m_pAnimation)->SetSelectedAttachment(ATTACHMENT_SIEGE_ALLY);
        return;
    }

    int nAttachment = ATTACHMENT_SIEGE_OTHER;
    int nRelation = g_charDependentData.GetGuildRelationshipCode(pGuild->dwGuildId);
    if (g_charDependentData.IsSiegeGuild(g_pLocalPlayer->GetGuildId()))
    {
        if (nRelation == RELATION_201)
            nAttachment = ATTACHMENT_SIEGE_ALLY;
    }
    else if (nRelation == RELATION_203)
    {
        nAttachment = ATTACHMENT_SIEGE_ALLY;
    }
    else if (nRelation == RELATION_204)
    {
        nAttachment = ATTACHMENT_SIEGE_ENEMY;
    }
    if (!g_charDependentData.GetSiegeGuildCount())
        nAttachment = ATTACHMENT_SIEGE_ALLY;
    static_cast<CCObjCharacter*>(m_pAnimation)->SetSelectedAttachment(nAttachment);
}

// 0x9DC3A0
void CICUser::SetStallName(const LWString* pName)
{
    m_strStallName.assign(*pName);
    m_strStallName = L"[" + m_strStallName;
    m_strStallName.append(L"]", 1);
}

// 0x9DC460
void CICUser::SetGuildByName(const LWString* pName, DWORD dwGuildId, DWORD dwCrestRevision, DWORD dwUnionId,
                             DWORD dwUnionCrestRevision)
{
    SGuildRecord* pOldGuild = m_pGuild;
    m_pGuild = NULL;
    m_pGuild = g_guildManager.AcquireGuild(pName, dwGuildId);
    g_guildManager.UpdateGuildEmblems(pName, dwGuildId, dwCrestRevision, dwUnionId,
                                     dwUnionCrestRevision);
    m_strGuildName.assign(*pName);
    // The label of the local character's guild (none without a record; the original does not
    // test it).
    if (m_pGuild && IsExactKindOf(&g_CICPlayerRuntimeClass))
        m_pGuild->pNameLabel->SetAllColorSlots(kPlayerGuildLabelColor);
    if (m_pGuild && pOldGuild != m_pGuild)
    {
        if (g_pLocalPlayer == this)
            g_pLocalPlayer->RefreshAllUserObjects(1);
        else
            RefreshModel();
    }
    if (pOldGuild)
        g_guildManager.ReleaseGuild(pOldGuild);
}

// 0x9DC520
void CICUser::SetGrantName(LWString /*strGrantName*/)
{
}

// 0x9DC590
void CICUser::SetSiegeAuthority(BYTE byAuthority)
{
    m_bySiegeAuthority = byAuthority;
    const wchar_t* pszKey;
    switch (byAuthority)
    {
    case 0:
        m_strSiegeTitle.assign(L"");
        return;
    case SIEGE_COMMANDER:      pszKey = L"UIIT_STT_FORT_GUILD_COMMANDER";      break;
    case SIEGE_SUBCOMMANDER:   pszKey = L"UIIT_STT_FORT_GUILD_SUBCOMMANDER";   break;
    case SIEGE_BATTLEMANAGER:  pszKey = L"UIIT_STT_FORT_GUILD_BATTLEMANAGER";  break;
    case SIEGE_PRODUCTMANAGER: pszKey = L"UIIT_STT_FORT_GUILD_PRODUCTMANAGER"; break;
    case SIEGE_TRAINERMANAGER: pszKey = L"UIIT_STT_FORT_GUILD_TRAINERMANAGER"; break;
    case SIEGE_ENGINEER:       pszKey = L"UIIT_STT_FORT_GUILD_ENGINEER";       break;
    default:
        return;
    }
    const LWString* pText = g_TextStringManager.GetText(pszKey);
    m_strSiegeTitle.assign(WStringFromQuotedLine(pText->c_str()));
}

// 0x9DD040
void CICUser::SetStallOpen(int bOpen)
{
    if (bOpen)
    {
        if (!m_pStallModel)
        {
            m_pStallModel = new CCObjAnimation();
            // The stall item's visual, else the stall of the race (0 Chinese, 1 European).
            SItemRecord* pItem = m_dwStallItemId ? g_GlobalDataManager.GetItemData(m_dwStallItemId) : NULL;
            if (pItem)
            {
                m_pStallModel->LoadAnimationByName(&pItem->strModelFile, 1);
            }
            else
            {
                LString strModel;
                BYTE byRace = GetEffectiveReferenceData()->byCountry;   // slot 36
                if (byRace == 0)
                    strModel = "res\\item\\china\\item\\cj_store.bsr";
                else if (byRace == 1)
                    strModel = "res\\item\\europe\\item\\euro_streetstall01.bsr";
                m_pStallModel->LoadAnimationByName(&strModel, 1);
            }
            m_pStallModel->PlayDefaultAnimation(0, 0, 0, 0, 1.0f, 1.0f);
        }
        TryEnterState(kStateStall, 0);
        SetLabelText(&m_strStallName, kStallLabelColor);

        // The local character's pets sit down with it.
        if (IsKindOf(&g_CICPlayerRuntimeClass))
        {
            CCOSDataMgr* pCosData = g_pLocalPlayer->GetCosDataMgr();
            if (pCosData)
            {
                for (CCOSDataMgr::CosMap::iterator it = pCosData->m_mapCos.begin(); it != pCosData->m_mapCos.end(); ++it)
                {
                    if (!it->second)
                        continue;
                    CICharactor* pCos = static_cast<CICharactor*>(GetGidObject(it->first));
                    if (pCos && pCos->m_pAnimation->HasAnimation(&g_aAnimationSetNames[ANIMSET_DEFAULT], kCosStallAnimation, 1))
                        pCos->TryEnterState(kStateStall, 0);
                }
            }
        }
    }
    else
    {
        delete m_pStallModel;   // scalar deleting destructor (slot 0, flags 1) when set
        m_pStallModel = NULL;
        TryEnterState(kStateStand, 0);
        static const LWString s_strEmpty(L"");   // 0x00EF1BE0 (guard 0x00EF1BFC)
        SetLabelText(&s_strEmpty, 0xFFFFFFFF);

        if (IsKindOf(&g_CICPlayerRuntimeClass))
        {
            CCOSDataMgr* pCosData = g_pLocalPlayer->GetCosDataMgr();
            if (pCosData)
            {
                for (CCOSDataMgr::CosMap::iterator it = pCosData->m_mapCos.begin(); it != pCosData->m_mapCos.end(); ++it)
                {
                    if (it->second && GetGidObject(it->first))
                        static_cast<CICharactor*>(GetGidObject(it->first))->TryEnterState(kStateStand, 0);
                }
            }
        }
    }
}

// 0x9DD620
void CICUser::SetHwanEffect(int bOn, int nParam, BYTE byLink)
{
    if (!bOn)
    {
        if (!byLink && !m_bHwanMode)
        {
            RemoveAttachedEntitiesWithId(kHwanEffectPlain);
            return;
        }
        if (m_byUnknown2C3 == 0)
            RemoveAttachedEntitiesWithId(ResolveNameToId(L"SYSTEM_CH_HWAN2MODE", NULL));
        else if (m_byUnknown2C3 == 1)
            RemoveAttachedEntitiesWithId(ResolveNameToId(L"SYSTEM_CH_HWAN2LINKMODE", NULL));
        return;
    }

    CIDecoSkill* pDeco = CIDecoSkill::CreateObject();
    pDeco->m_dwFlags |= 1;
    if (!byLink)
    {
        if (!m_bHwanMode)
            pDeco->StartSkillActionById(0, this, kHwanEffectPlain, nParam, 0, 0);
        else
            pDeco->StartSkillActionById(0, this, ResolveNameToId(L"SYSTEM_CH_HWAN2MODE", NULL), nParam, 0, 0);
    }
    else
    {
        // Link mode: every other party member gets the link-start effect carrying this user's GID.
        LVector<CIGIDObject*>::Type partyObjects;
        g_charDependentData.CollectPartyObjects(&partyObjects);
        DWORD dwOwnGID = m_dwGID;
        BYTE byZero = 0;
        for (BYTE byIndex = 0; byIndex < partyObjects.size(); ++byIndex)
        {
            CIGIDObject* pMember = partyObjects[byIndex];
            if (pMember->m_dwGID == dwOwnGID)
                continue;
            CMsgStreamBuffer params;
            params.BeginWrite();
            params.WriteBytes(&dwOwnGID, 4);
            params.WriteBytes(&byZero, 1);
            params.BeginRead();
            CIDecoSkill* pLinkDeco = CIDecoSkill::CreateObject();
            pLinkDeco->BeginSkillAction(0, pMember, ResolveNameToId(L"SYSTEM_CH_HWAN2LINK_START", NULL),
                                        &params, NULL);
        }
        pDeco->StartSkillActionById(0, this, ResolveNameToId(L"SYSTEM_CH_HWAN2LINKMODE", NULL), nParam, 0, 0);
    }
    AddAttachedEntity(pDeco);
}

// 0x9DD8A0
bool CICUser::IsGuildAtWar()
{
    if (!m_pGuild || !m_pGuild->dwGuildId)
        return false;
    return g_guildWarMap.find(m_pGuild->dwGuildId) != g_guildWarMap.end();
}

// 0x9DD8F0
BYTE CICUser::GetCombatRelationFlags()
{
    BYTE byFlags = 0;
    if (g_pLocalPlayer->QuerySiegeFortress() && IsLocalInSiegeFortress())
        byFlags = RELATION_SIEGE;
    if (IsPvpCapeWorn(m_byPvpCape))
        byFlags |= RELATION_PVP_CAPE;
    if (GetObjectKind() != KIND_DEFAULT)
        byFlags |= RELATION_JOB;
    if (IsGuildAtWar())
        byFlags |= RELATION_GUILD_WAR;
    return byFlags;
}

// 0x9DDB00
void CICUser::UpdateNameEffects()
{
    BYTE byEffects = m_byNameEffects;
    if (m_byAppliedNameEffects != byEffects)
    {
        m_byAppliedNameEffects = byEffects;
        if (byEffects & NAME_PVP_CAPE)
        {
            if (m_byPvpCape >= 1 && m_byPvpCape <= PVP_CAPE_YELLOW)
                SetAttachedEffect(kEffectPvpCapeFirst + m_byPvpCape - 1);
        }
        else if (byEffects & NAME_GUILD_WAR)
        {
            SetAttachedEffect(kEffectGuildWar);
        }
        else if (byEffects & NAME_HOSTILE)
        {
            SetAttachedEffect(kEffectHostile);
        }
        else if (!m_dwUnknown828)
        {
            ClearAttachedEffect();
        }
    }

    // The wanted bits for the next frame: a PVP cape outside a siege, else a guild at war.
    if (IsPvpCapeWorn(m_byPvpCape) && !IsLocalInSiegeFortress())
    {
        m_byNameEffects |= NAME_PVP_CAPE;
        return;
    }
    m_byNameEffects &= ~NAME_PVP_CAPE;
    if (!IsGuildAtWar())
    {
        m_byNameEffects &= ~NAME_GUILD_WAR;
        return;
    }
    if (GetObjectKind() == KIND_DEFAULT && !IsLocalInSiegeFortress())
        m_byNameEffects |= NAME_GUILD_WAR;
}

// --- the model forwarders -----------------------------------------------------------------------------

// 0x9DAF50
DWORD CICUser::GetEquipmentItem(int nSlot)
{
    return static_cast<CCObjCharacter*>(m_pAnimation)->GetEquipItemId(nSlot);
}

// 0x9DAF70
void CICUser::SetEquipVisual(int nSlot, DWORD dwItemId, BYTE byPlus)
{
    static_cast<CCObjCharacter*>(m_pAnimation)->SetEquipVisual(nSlot, dwItemId, byPlus, 0);
}

// 0x9DAF80
void CICUser::ApplyItemVisualChange(DWORD dwItemId)
{
    static_cast<CCObjCharacter*>(m_pAnimation)->AddItemVisuals(dwItemId);
}

// 0x9DAF90
void CICUser::RemoveItemVisuals(DWORD dwItemId)
{
    static_cast<CCObjCharacter*>(m_pAnimation)->RemoveItemVisuals(dwItemId);
}

// 0x9DAFA0
void CICUser::ResetEquipment()
{
    static_cast<CCObjCharacter*>(m_pAnimation)->ResetEquipment();
}

// --- module functions ------------------------------------------------------------------------------------

// 0x9DB5E0
int GetEquipSlotFromTypeId(WORD wTypeId)
{
    if (IsEquipItem(wTypeId))
    {
        // The armour classes (TID3 1, 2, 3, 9, 10, 11): the body part by TID4.
        int nTid3 = GetTid3(wTypeId);
        if (nTid3 == 2 || nTid3 == 3 || nTid3 == 1 || nTid3 == 10 || nTid3 == 11 || nTid3 == 9)
        {
            switch (GetTid4(wTypeId))
            {
            case 1: return 0;   // head
            case 2: return 2;   // shoulders
            case 3: return 1;   // chest
            case 4: return 4;   // legs
            case 5: return 3;   // hands
            case 6: return 5;   // feet
            default: break;
            }
        }
    }
    if (!(wTypeId & 0x0002) && (wTypeId & 0x001C) == 0x000C && (wTypeId & 0x0060) == 0x0020 && GetTid3(wTypeId) == 6)
        return 6;           // weapon
    if (STypeID(wTypeId).IsShield())
        return 7;
    if (IsEquipItem(wTypeId) && GetTid3(wTypeId) == 7)
        return 8;           // job suit
    if (IsAccessoryOfKind(wTypeId, 1))
        return 9;           // earring
    if (IsAccessoryOfKind(wTypeId, 2))
        return 10;          // necklace
    return IsAccessoryOfKind(wTypeId, 3) ? 11 : -1;   // ring
}

// 0x9DB8B0
BYTE CICUser::GetJobKindFromItem(DWORD dwItemId)
{
    if (!dwItemId)
        return KIND_DEFAULT;
    const SItemRecord* pItem = g_GlobalDataManager.GetItemData(dwItemId);
    if (!pItem)
        return KIND_DEFAULT;        // an unknown item (the original reads through NULL)
    WORD wType = pItem->wTypeBits;
    if (IsEquipItem(wType) && GetTid3(wType) == 7 && GetTid4(wType) == 3)
        return 3;
    if (STypeID(wType).IsTraderSuit())
        return 1;
    return STypeID(wType).IsThiefSuit() ? 2 : KIND_DEFAULT;
}

// 0x9DAE10
bool CICUser::IsInEventOrSiege()
{
    // The original takes the region id of the asking character and does not use it.
    if (!g_pLocalPlayer)
        return false;
    if (g_pLocalPlayer->m_byEventTeam != kNoTeam)
        return true;
    return IsLocalInSiegeFortress();
}

// 0x9DBD10
void CICUser::UpdateAllUserNameColors()
{
    typedef CClassLink<CICharactor> CharLink;
    for (CharLink* pLink = CharLink::IterFirst(); pLink; pLink = CharLink::IterNext())
    {
        CICharactor* pChar = CONTAINING_RECORD(pLink, CICharactor, m_charLink);
        if (pChar->IsKindOf(&g_CICUserRuntimeClass))
            pChar->UpdateNameColor();
    }
}

// 0x9DB020 / 0x9DB040
void CICUser::UpdateNameColorByName(const LWString& strName)
{
    CICharactor* pChar = static_cast<CICharactor*>(GetGidObjectByName(strName));
    if (pChar)
        pChar->UpdateNameColor();
}

// 0x9DCEB0
void CICUser::UpdateListedNameColors()
{
    LList<SPartyMember>::Type& members = g_charDependentData.m_party.listMembers;
    for (LList<SPartyMember>::Type::iterator it = members.begin(); it != members.end(); ++it)
    {
        CICharactor* pChar = static_cast<CICharactor*>(GetGidObjectByName(it->strName));
        if (pChar)
            pChar->UpdateNameColor();
    }
}

// 0x9DCF00
void CICUser::UpdateListedNameColorsAndReset()
{
    LList<SPartyMember>::Type& members = g_charDependentData.m_party.listMembers;
    for (LList<SPartyMember>::Type::iterator it = members.begin(); it != members.end(); ++it)
    {
        CICharactor* pChar = static_cast<CICharactor*>(GetGidObjectByName(it->strName));
        if (!pChar)
            continue;
        pChar->UpdateNameColor();
        if (!pChar->m_byPkState && !pChar->CanAttack(0))
            pChar->SetNameColor(0xFFFFFFFF);
    }
}
