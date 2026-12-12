#pragma once

// GlobalEffectManager.h: CGlobalEffectManager (RTTI .?AVCGlobalEffectManager@@, vftable 0xDE7B4C,
// 1 slot), size 0x40, source GlobalEffectManager.cpp (the path of its assert helper 0xA7B2F0). The
// one instance is the static object g_GlobalEffectManager (0x0110AF80). Its two containers use the
// client's two pools: the set allocates its 0x14-byte nodes from the unlocked pool
// (std::allocator_nonthread, 0x402AE0), the hash_map's list nodes (0x24: key + wide string) and
// bucket vector from the locked one (the client's std::allocator, 0x406700 / 0x40F7B0), its wide
// strings again from the unlocked one. Member names ours; the key types are only known to be 4
// bytes wide (DWORD here).
//
// The effect tables themselves are file-scope containers of GlobalEffectManager.cpp
// (0x0110AB30..0x0110ACB0); the member functions below fill, search and clear them (they do not
// use `this` except LoadSkillEffectTables, which sets m_bAniSet2).

#include <windows.h>
#include <d3dx9math.h>              // D3DXVECTOR3

#include <functional>
#include "BSLib/StdextHash.h"
#include <set>

#include "BSLib/PoolStl.h"          // LWString, std::allocator_nonthread

class CStringProcessW;
struct IDirect3DBaseTexture9;
struct IDirect3DTexture9;
struct SCharLodData;
struct SHitDigitTextures;
struct SHitMarkTextures;
struct SItemOptionVariantRecord;
struct SItemTypeNumberRecord;
struct SObjectDefinition;
struct SSkillEffectDef;

class CGlobalEffectManager
{
public:
    typedef std::set<DWORD, std::less<DWORD>, std::allocator_nonthread<DWORD> > IDSet;
    typedef stdext::hash_set<LWString> NameSet;

    // 0xA9F220: both containers, then m_bAniSet2 = 0 and m_dwNextEffectId = 0xC0000000.
    CGlobalEffectManager();
    // 0xA9EA70 (scalar deleting dtor 0xA9F2C0): the set is cleared first, then the members'
    // destructors run.
    virtual ~CGlobalEffectManager();                                            // 0

    // 0xA9EB60 (CGame::LoadGameData): textdata\skilleffect.txt of Media.pk2: the rows of each
    // "#section" (characterInfo, light, skillaniset / skillaniset2, skilleffectset, env) go to their
    // readers, then the tables are finalised and the hit-count textures loaded.
    void LoadSkillEffectTables();
    // 0xA9F2E0 (CGame::LoadGameData): resinfo\itemoption.txt (an option number per item code name,
    // passed on to the weapons / shields sharing that item's OrgObjCodeName) and
    // resinfo\itemtypenumber.txt (SItemTypeNumberRecord rows per type number).
    void LoadItemOptionAndTypeNumberTables();
    // 0xAA0270 (CGame::LoadGameData: resinfo\itemrare.txt, resinfo\itemoptionefp.txt):
    // SItemOptionVariantRecord rows per item code name, shared by the weapons / shields with that
    // item's OrgObjCodeName.
    void LoadItemOptionVariantTable(const char* pszPath);
    // 0xA95D30: the character effect record of dwRefObjId; on a miss the one of pFallback's
    // dwOrgObjID, then the default record. NULL when there is no default record.
    SCharLodData* FindCharLodData(DWORD dwRefObjId, const SObjectDefinition* pFallback);
    // 0xA76DD0 (CIDamageText::InitFloatingNumber): the shadow texture of the hit mark byKind
    // (CIDamageText::KIND_*: 1 critical, 2 blocking, 3 resist; g_pHitMarkTextures) and in *ppMark the mark.
    IDirect3DTexture9* GetHitMarkTextures(BYTE byKind, IDirect3DTexture9** ppMark);
    // 0xA76E00 (CIDamageText::InitFloatingNumber): the shadow texture of the damage digit byDigit
    // (g_paHitDigitTextures) and in *ppDigit the digit.
    IDirect3DTexture9* GetHitDigitTextures(BYTE byDigit, IDirect3DTexture9** ppDigit);
    // 0xA93900 (CCObjCharacter): the itemtypenumber.txt row of dwItemId's option number with the
    // highest level (byColumn2) not above dwLevel; NULL when the item has no option or no such row.
    SItemTypeNumberRecord* FindItemTypeNumberRecord(DWORD dwItemId, DWORD dwLevel);
    // 0xA93A80: the option variant rows of dwItemId (itemrare.txt / itemoptionefp.txt); NULL if none.
    LVector<SItemOptionVariantRecord>::Type* FindItemOptionVariants(DWORD dwItemId);
    // 0xA95DC0: the skill effect definition of nSkillId (a skill with a Basic_Original uses the
    // original's). A miss shows a line in the system message window when the local player has
    // account flag 0, and returns NULL.
    SSkillEffectDef* FindSkillEffectDef(int nSkillId);
    // 0xA95F10: the skill effect definition named strName; NULL if none.
    SSkillEffectDef* FindSkillEffectDefByName(const LWString& strName);

    // CGame::ShutdownGame 0x844180:
    // 0xA95A70 (index ClearGlobalModelRecords): the item option map and the type-number table.
    void ClearItemOptionTables();
    // 0xA95BB0 (index ClearGlobalAnimationRecords): the option variant tables.
    void ClearItemOptionVariantTables();
    // 0xA991C0 (index ClearGlobalVisualAssets): the tables of skilleffect.txt, then the hit-count
    // resources and the two skill name registries.
    void ClearSkillEffectTables();

public:
    IDSet       m_setID;        // +04
    bool        m_bAniSet2;     // +10 the last "#section" was skillaniset2 (skillaniset: false)
    DWORD       m_dwNextEffectId;   // +14 0xC0000000 (stored as the float -2.0f): the next id of a skill
                                    //     effect row whose name resolves to no id (ReadSkillEffectRecord)
    NameSet     m_setDisabledName;  // +18 skillaniset2 rows switched off (first column 0), by name
};

C_ASSERT(sizeof(CGlobalEffectManager::IDSet) == 0x0C);
C_ASSERT(sizeof(CGlobalEffectManager::NameSet) == 0x28);
C_ASSERT(sizeof(CGlobalEffectManager) == 0x40);

extern CGlobalEffectManager g_GlobalEffectManager;   // 0x0110AF80

// 0xA7B2F0 (index GlobalEffectManagerAssertFail): the assert of GlobalEffectManager.cpp ("LINE:%d
// <%s> <%s>": the skilleffect.txt line being read, pszExpression, the current effect name).
void GlobalEffectAssert(const char* pszExpression);

// 0xA7B330: "a,r,g,b" of the effect text as one ARGB value (the first number in the high byte).
DWORD ReadPackedEffectColor(CStringProcessW* pStr);
// 0xA7F5A0: "none" (*pvOut zeroed, FALSE) or "x,y,z" into *pvOut (TRUE).
BOOL ReadOptionalEffectVector(CStringProcessW* pStr, D3DXVECTOR3* pvOut);

// 0xA950A0: the id of a skill code name (*pbGroup = 0), of a skill line's code name (the first skill
// of the line; *pbGroup = 1), of a system effect name (SYSTEM_*) or of a skill effect name of
// skilleffect.txt; 0 when none. pbGroup may be NULL.
int ResolveNameToId(const wchar_t* pszName, int* pbGroup);
// (Rewrite accessor, no address): the skill ids by Basic_Code (0x0110AB28; NULL outside
// InitializeSkillNameRegistries .. DestroyGlobalNameHashMaps). CGlobalDataManager::ListSkillsMatching reads it.
LHashMap<LWString, DWORD>::Type* GetSkillIdByCodeNameMap();
// 0xA95240: ResolveNameToId, or a new id (from 0xC1000000 up) filed under pszName.
int RegisterSkillEffectName(const wchar_t* pszName, int* pbGroup);
// 0xA9C090: a new zeroed skill effect definition filed under pszName (asserts the name is new).
SSkillEffectDef* CreateSkillEffectRecord(const wchar_t* pszName);

// The texture blocks of LoadHitCountResources (0xA92F70).
extern IDirect3DBaseTexture9**  g_ppCommonIconTextures;     // 0x0110AB38 12 common icons (job, party, fortress marks)
extern SHitMarkTextures*        g_pHitMarkTextures;         // 0x0110AB3C
extern SHitDigitTextures*       g_paHitDigitTextures;       // 0x0110AB40 ten digits
// The flag icon of each siege fortress, by fortress id.
extern LMap<DWORD, IDirect3DBaseTexture9*>::Type g_fortressIconTextures;   // 0x0110AF70
