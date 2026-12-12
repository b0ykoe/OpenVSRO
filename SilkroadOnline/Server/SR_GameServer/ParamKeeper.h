#pragma once
#include <windows.h>
#include <list>
#include <map>

class CGObjChar;

class CParam;

// The parameters whose removal notifies the owner (slot 314) unless the key is 6.
enum
{
    PARAM_ID_17 = 0x17,
    PARAM_ID_18 = 0x18,
    PARAM_ID_MAX = 0x200,
};

// ---------------------------------------------------------------------------------------------
// CParamKeeper (0x814 bytes, CGObjChar +0x1EC): the parameters of a character by ID and in the
// order they were made.

typedef std::list<CParam*> ParamList;

class CParamKeeper
{
public:
    // sub_4B33E0 (__stdcall): the list, then the table is cleared.
    CParamKeeper();
    // sub_4A6640 (__stdcall; CGObjChar::dtor): Reset, then the list.
    ~CParamKeeper()
    {
        Reset();
    }

    // sub_4B3450 (keeper in eax, owner in ecx; CGObjChar::vf212): TRUE.
    BYTE Init(CGObjChar* pOwner)
    {
        m_bDirty = 0;
        m_pOwner = pOwner;
        return TRUE;
    }
    // sub_4B3460 (__stdcall; CGObjChar::vf214): every parameter goes back to the pool.
    void Reset();
    // sub_4B3510 (ID in edi, keeper in esi): sets the modifier of the parameter.
    void Set(WORD wID, int nKind, DWORD_PTR dwKey, float fValue);
    // sub_4B3540 (IDs in bx / di, keeper in esi; CGObjPC::vf346): links the second parameter to
    // the first.
    void Link(WORD wID, WORD wTargetID, int nKind);
    // sub_4B3570 (keeper in edi): drops the modifiers of the key from the parameter (asserted
    // below 0x200 and present) and notifies the owner.
    void Remove(WORD wID, DWORD_PTR dwKey);
    // sub_4B3600 (__stdcall): drops the modifiers of the key from every parameter.
    void RemoveFromAll(DWORD_PTR dwKey);
    // sub_4B3660 (__stdcall): the same, then notifies the owner once.
    void RemoveFromAllAndNotify(DWORD_PTR dwKey);
    // sub_4B3740 (ID in ax, keeper in edi): the value of the parameter (made when needed).
    float GetValue(WORD wID);
    // sub_4B3780 (__stdcall): recomputes every parameter when dirty; NULL entries are logged
    // and dropped.
    void Update();
    // sub_4B3830 (ID in ax, keeper in ecx): the base modifier of the key, 0 without the
    // parameter.
    float GetBaseModifier(WORD wID, DWORD_PTR dwKey);
    // sub_4B3850 (keeper in eax): makes the parameter of the ID from its definition when it is
    // not there yet; asserts an unknown ID or a failed allocation.
    void GetParam(WORD wID);

public:
    CGObjChar*  m_pOwner;                   // +000
    CParam*     m_apParam[PARAM_ID_MAX];    // +004
    ParamList   m_listParam;                // +804
    BYTE        m_bDirty;                   // +810
};

C_ASSERT(FIELD_OFFSET(CParamKeeper, m_apParam) == 0x004);

C_ASSERT(FIELD_OFFSET(CParamKeeper, m_listParam) == 0x804);

C_ASSERT(FIELD_OFFSET(CParamKeeper, m_bDirty) == 0x810);

C_ASSERT(sizeof(CParamKeeper) == 0x814);
