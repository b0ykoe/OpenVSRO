#pragma once

#include <windows.h>
#include <list>
#include <map>

#include "BSLib/ChunkAllocator.h"

class CGObjChar;

class CParam;

// GParamKeeper.cpp: the parameters of a character (CParamKeeper, a member of CGObjChar at
// +0x1EC). A parameter (CParam) has a value computed from its base value and up to four
// categories of modifiers (CParamElementCategory); every modifier is a value under a key (the
// source that set it). A parameter can be linked to other parameters: its value is then set as
// a modifier of the linked ones, under the source parameter as the key. The value is clamped to
// the minimum / maximum of its definition (g_aParamDef, 0xC64110).

// ---------------------------------------------------------------------------------------------
// The parameter definitions (0xC64110, 20 bytes each, ended by ID 0xFFFF). sub_4B3960 puts
// them into g_mapParamDef by ID; CParamKeeper::GetParam initializes a new parameter from them.

struct PARAM_DEF
{
    WORD    wID;            // +00
    int     nMin;           // +04
    int     nMax;           // +08
    int     nBase;          // +0C
    int     nNeutral;       // +10 a modifier with this value is not set (CParam::SetModifier)
};

C_ASSERT(sizeof(PARAM_DEF) == 0x14);

typedef std::map<WORD, const PARAM_DEF*> ParamDefMap;

// 0xC64110
extern const PARAM_DEF g_aParamDef[];

// 0xCD3110 (dynamic initializer sub_4B3F70, atexit sub_4B3FE0)
extern ParamDefMap g_mapParamDef;

// The modifier categories: how CParamElementCategory::Calc sums its modifiers and how
// CParam::Calc combines the four results.
enum
{
    PARAM_CATEGORY_BASE         = 0,    // the sum replaces the base value
    PARAM_CATEGORY_RATE         = 1,    // percent added to the base value
    PARAM_CATEGORY_MULTIPLY     = 2,    // product of (1 + value / 100)
    PARAM_CATEGORY_PERCENT      = 3,    // product of value / 100, starting at 100
    PARAM_CATEGORY_COUNT        = 4,
};

// ---------------------------------------------------------------------------------------------
// CParamElementCategory (vftable 0xAECEB8, 0x20 bytes): the modifiers of one category of a
// parameter. Pooled (s_Pool).

// A modifier: its key once more and its value (map node +0x10).
struct PARAM_ELEMENT
{
    DWORD_PTR dwKey;        // +00
    float   fValue;         // +04
};

typedef std::map<DWORD_PTR, PARAM_ELEMENT> ParamElementMap;

class CParamElementCategory
{
public:
    // sub_4B60A0 (pool block constructor of sub_4B5A10): the map only.
    CParamElementCategory()
    {
    }
    // sub_4B5120 (not virtual: the vftable has the one slot)
    ~CParamElementCategory()
    {
    }

    // CParamElementCategory::vf00 (0x4B2C80): back to the pool when in use, else logged.
    virtual void Release();                                                 // 0

    // sub_4B2C50 (__thiscall, ecx unused): a category from the pool, marked in use.
    static CParamElementCategory* Create();
    // sub_4B2C60 (pointer in esi): releases the category when it is in use and clears the
    // pointer.
    static void Destroy(CParamElementCategory** ppCategory);

    // sub_4B2D10 (kind in eax, category in esi): asserts an empty map.
    void Init(int nKind);
    // sub_4B2D60 (__stdcall): sets the modifier of the key.
    void Set(DWORD_PTR dwKey, float fValue);
    // sub_4B2E00 (category in edi): drops the modifier of the key; 0 when there is none, else
    // the kind + 1 (BYTE).
    BYTE Remove(DWORD_PTR dwKey);
    // sub_4B2E60 (category in esi): the sum of the modifiers by the kind, cached until the
    // next change.
    float Calc();
    // sub_4B30D0 (category in eax): the modifier of the key, 0 when there is none.
    float Get(DWORD_PTR dwKey);

public:
    bool            m_bInUse;       // +04
    int             m_nKind;        // +08 PARAM_CATEGORY_*
    ParamElementMap m_mapElement;   // +0C
    BYTE            m_bDirty;       // +18
    float           m_fValue;       // +1C

    // 0xCD3120 (dynamic initializer sub_4B4150, "CParamElementCategory", 500 per block; atexit
    // sub_4B4210).
    static CChunkAllocatorST<CParamElementCategory> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CParamElementCategory, m_bInUse) == 0x04);

C_ASSERT(FIELD_OFFSET(CParamElementCategory, m_nKind) == 0x08);

C_ASSERT(FIELD_OFFSET(CParamElementCategory, m_mapElement) == 0x0C);

C_ASSERT(FIELD_OFFSET(CParamElementCategory, m_bDirty) == 0x18);

C_ASSERT(FIELD_OFFSET(CParamElementCategory, m_fValue) == 0x1C);

C_ASSERT(sizeof(CParamElementCategory) == 0x20);

C_ASSERT(FIELD_OFFSET(CChunkAllocatorST<CParamElementCategory>, m_strName) == 0x40);

// ---------------------------------------------------------------------------------------------
// CParam (vftable 0xAECEC0, 0x3C bytes): one parameter. Pooled (s_Pool).

// A link of a parameter: the category the value goes to in the linked parameter (map node
// +0x10).
struct PARAM_LINK
{
    int     nKind;          // +00
    DWORD   dw04;           // +04 always 0
    CParam* pTarget;        // +08 the key once more
};

typedef std::map<CParam*, PARAM_LINK> ParamLinkMap;

class CParam
{
public:
    // sub_4B6100 (pool block constructor of sub_4B5D30): the map only; Init sets the rest.
    CParam()
    {
    }
    // sub_4B5170 (not virtual: the vftable has the one slot)
    ~CParam()
    {
    }

    // CParam::vf00 (0x4B2CE0): back to the pool when in use, else logged.
    virtual void Release();                                                 // 0

    // sub_4B2CB0 (__thiscall, ecx unused): a parameter from the pool, marked in use.
    static CParam* Create();
    // sub_4B2CC0 (pointer in esi): releases the parameter when it is in use and clears the
    // pointer.
    static void Destroy(CParam** ppParam);

    // sub_4B2F40 (parameter in eax, ID in dx): the definition, no categories.
    void Init(WORD wID, float fMin, float fMax, float fBase, float fNeutral);
    // sub_4B2F80 (__stdcall): the categories go back to the pool, the ID and the links are
    // cleared.
    void Reset();
    // sub_4B3000 (__thiscall): sets the modifier of the key in the category (created when
    // needed) and passes the new value to the links; nothing for the neutral value.
    void SetModifier(int nKind, DWORD_PTR dwKey, float fValue);
    // sub_4B3060 (parameter in eax): links pTarget (category nKind) once.
    void AddLink(CParam* pTarget, int nKind);
    // sub_4B3130 (parameter in ebx): the value goes to every linked parameter.
    void UpdateLinks();
    // sub_4B31A0 (__stdcall): drops the modifiers of the key from every category; nonzero when
    // one was dropped (then the links are updated when there are any).
    BYTE Remove(DWORD_PTR dwKey);
    // sub_4B3210 (parameter in ebx): recomputes the value when dirty and clamps it.
    void Calc();
    // sub_4B33A0 (parameter in eax): the value (recomputed when dirty).
    float GetValue()
    {
        if (m_bDirty)
            Calc();
        return m_fValue;
    }
    // sub_4B33C0 (parameter in eax, key in ecx): the modifier of the key in the base category,
    // 0 without one.
    float GetBaseModifier(DWORD_PTR dwKey);

public:
    bool                    m_bInUse;                           // +04
    CParamElementCategory*  m_apCategory[PARAM_CATEGORY_COUNT]; // +08
    WORD                    m_wID;                              // +18
    BYTE                    m_bDirty;                           // +1A
    float                   m_fValue;                           // +1C
    float                   m_fMin;                             // +20
    float                   m_fMax;                             // +24
    float                   m_fBase;                            // +28
    float                   m_fNeutral;                         // +2C
    ParamLinkMap            m_mapLink;                          // +30

    // 0xCD3180 (dynamic initializer sub_4B43D0, "CParam", 500 per block; atexit sub_4B4490).
    static CChunkAllocatorST<CParam> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CParam, m_apCategory) == 0x08);

C_ASSERT(FIELD_OFFSET(CParam, m_wID) == 0x18);

C_ASSERT(FIELD_OFFSET(CParam, m_bDirty) == 0x1A);

C_ASSERT(FIELD_OFFSET(CParam, m_fValue) == 0x1C);

C_ASSERT(FIELD_OFFSET(CParam, m_fNeutral) == 0x2C);

C_ASSERT(FIELD_OFFSET(CParam, m_mapLink) == 0x30);

C_ASSERT(sizeof(CParam) == 0x3C);

// sub_4B3740: CGObjChar::GetRefParam, declared in GObjExtern.h.


// ---------------------------------------------------------------------------------------------
// Provided by GS34 .. GS37 (CGObjChar): the calls of the keeper into its owner.

class CGItem;

class CGObjPC;

class CGStorage;

struct STORAGE_UPDATE;

// InventoryOp.cpp: the inventory operations of a storage update that lie before GParamKeeper.cpp
// (0x4B2450 .. 0x4B2AB0): moving inside a storage, a free slot for an item, the pick up and the
// drop of an item. The results are the error codes of the storage packets (1: done).

// ---------------------------------------------------------------------------------------------
// sub_4B80F0 .. sub_4B8670 (the CGStorage calls into the operations, GS28): GStorageOP.h.

// Provided by the CGItemExpendable part: slot 325 (+0x514) of the stack item (CGItem has 325
// slots; GItem.h).
// GItem_Slot325: CGItemExpendable::IsFullStack (slot 325, 0x4A0740; LINKGAP pass 3).
