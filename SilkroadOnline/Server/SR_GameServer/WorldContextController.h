#pragma once

#include <winsock2.h>
#include <windows.h>

class CGObjChar;

struct RefGameWorld;

// WorldContextController.h: CWorldContextController (vftable 0xB01258, 14 slots), the base of
// the world context controllers (CBattleArena-, CDataDriven-, CDefault-, CFlag-, CInstance-,
// CSiegeWorldContextController), and the data driven controllers. A game object reaches the
// controller of its world through GameWorldContextEX +0x64 (CGameWorld slots 22 / 23).
//
// Slot 1 is the shared "return 0" (0x559C70), slot 2 the shared "return 1" (0x677A00), slots
// 3 .. 13 are pure in the base. Most controllers fill them with one folded body each that only
// calls the object's own default slot; those bodies are the static Forward* members here
// (their original file is BattleArenaContextController.cpp / InstanceWorldContextController.cpp
// by address).

class CWorldContextController
{
public:
    // sub_6049B0 (controller in eax; the constructors of the derived controllers): the
    // vftable only.
    CWorldContextController() {}
    // scalar deleting destructor 0x6049C0
    virtual ~CWorldContextController() {}                                   // 0

    // ReturnConst_0_6 (0x559C70): the kind of the controller (CDataDrivenWCC_NormalizeA 7).
    virtual int GetKind() { return 0; }                                     // 1
    // ReturnConst_1_4 (0x677A00): the set-up for the world; TRUE.
    virtual BOOL Init(WORD wWorldID) { return TRUE; }                       // 2
    // The checks and events of an object in the world (the CGObjChar / CGObjPC slots that ask
    // the controller: CallController3, the vf401 / vf403 callers, CheckAttackable, the job mode
    // entry, Despawn, TakeDamage, the vf415 / vf417 callers and the select).
    virtual int IsEnemy(CGObjChar* pChar, DWORD_PTR dwArg) = 0;                 // 3
    virtual int Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2) = 0;   // 4
    virtual int CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2, INT_PTR nArg3) = 0; // 5
    virtual int CanEnterJobMode(CGObjChar* pChar, DWORD dwKind, WORD* pwResult) = 0;   // 6
    virtual int IsFreeForJobMode(CGObjChar* pChar) = 0;                     // 7
    virtual int Slot08(CGObjChar* pChar, INT_PTR nValue) = 0;                   // 8
    virtual int Die(CGObjChar* pChar) = 0;                                  // 9
    virtual INT_PTR TakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                           INT_PTR nArg5) = 0;                                  // 10
    virtual INT_PTR Slot11(CGObjChar* pChar) = 0;                               // 11
    virtual int Slot12(CGObjChar* pChar) = 0;                               // 12
    virtual int SelectObject(CGObjChar* pChar, CGObjChar* pTarget) = 0;     // 13

    // The folded slot bodies (the controller is not used). The slots of CGObjPC (401, 403,
    // 415, 417, the job mode and the select) are called on the object as a player.
    static int ForwardIsEnemy(CGObjChar* pChar, DWORD_PTR dwArg);               // 0x604E00 slot 3
    static int ForwardSlot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2); // 0x605100 slot 4
    static int ForwardCheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                      INT_PTR nArg3);                           // 0x604E20 slot 5
    static int ForwardCanEnterJobMode(CGObjChar* pChar, DWORD dwKind,
                                      WORD* pwResult);                      // 0x605120 slot 6
    static int ForwardIsFreeForJobMode(CGObjChar* pChar);                   // 0x604E40 slot 7
    static int ForwardSlot08(CGObjChar* pChar, INT_PTR nValue);                 // 0x604E50 slot 8
    static int ForwardDie(CGObjChar* pChar);                                // 0x604FF0 slot 9
    static INT_PTR ForwardTakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2, int nArg3,
                                     int nArg4,
                                 INT_PTR nArg5);                                // 0x605140 slot 10
    static INT_PTR ForwardSlot11(CGObjChar* pChar);                             // 0x605010 slot 11
    static int ForwardSlot12(CGObjChar* pChar);                             // 0x605400 slot 12
    static int ForwardSelectObject(CGObjChar* pChar, CGObjChar* pTarget);   // 0x605310 slot 13
};

C_ASSERT(sizeof(CWorldContextController) == 4);

// The forwarding slots 3 .. 13 of a controller that keeps the objects' defaults.
#define WORLD_CONTEXT_CONTROLLER_FORWARD_SLOTS()                                            \
    virtual int IsEnemy(CGObjChar* pChar, DWORD_PTR dwArg)                                      \
    {                                                                                       \
        return ForwardIsEnemy(pChar, dwArg);                                                \
    }                                                                                       \
    virtual int Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2)                        \
    {                                                                                       \
        return ForwardSlot04(pChar, dwArg1, dwArg2);                                        \
    }                                                                                       \
    virtual int CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2, INT_PTR nArg3)  \
    {                                                                                       \
        return ForwardCheckAttackable(pChar, nArg1, nArg2, nArg3);                          \
    }                                                                                       \
    virtual int CanEnterJobMode(CGObjChar* pChar, DWORD dwKind, WORD* pwResult)             \
    {                                                                                       \
        return ForwardCanEnterJobMode(pChar, dwKind, pwResult);                             \
    }                                                                                       \
    virtual int IsFreeForJobMode(CGObjChar* pChar)                                          \
    {                                                                                       \
        return ForwardIsFreeForJobMode(pChar);                                              \
    }                                                                                       \
    virtual int Slot08(CGObjChar* pChar, INT_PTR nValue)                                        \
    {                                                                                       \
        return ForwardSlot08(pChar, nValue);                                                \
    }                                                                                       \
    virtual int Die(CGObjChar* pChar)                                                       \
    {                                                                                       \
        return ForwardDie(pChar);                                                           \
    }                                                                                       \
    virtual INT_PTR TakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2, int nArg3, int nArg4, \
                           INT_PTR nArg5)                                                   \
    {                                                                                       \
        return ForwardTakeDamage(pChar, nArg1, nArg2, nArg3, nArg4, nArg5);                 \
    }                                                                                       \
    virtual INT_PTR Slot11(CGObjChar* pChar)                                                    \
    {                                                                                       \
        return ForwardSlot11(pChar);                                                        \
    }                                                                                       \
    virtual int Slot12(CGObjChar* pChar)                                                    \
    {                                                                                       \
        return ForwardSlot12(pChar);                                                        \
    }                                                                                       \
    virtual int SelectObject(CGObjChar* pChar, CGObjChar* pTarget)                          \
    {                                                                                       \
        return ForwardSelectObject(pChar, pTarget);                                         \
    }

// ---------------------------------------------------------------------------------------------
// CDataDrivenWorldContextController (vftable 0xB01294, 15 slots; slots 1, 3 .. 13 pure): the
// controller of a world configured by its _RefGame_World row.

class CDataDrivenWorldContextController : public CWorldContextController
{
public:
    // CDataDrivenWorldContextController::ctor (0x6049F0, __stdcall object): the base, the
    // vftable; m_pWorldRef is left as it is.
    CDataDrivenWorldContextController();
    // sub_604A70 (scalar deleting 0x604A50): the vftable, then the base's (sub_6049E0, the
    // vftable store only).
    virtual ~CDataDrivenWorldContextController();                           // 0
    virtual int GetKind() = 0;                                              // 1
    // CDataDrivenWorldContextController::vf02 (0x604AC0, chunk 94): the world reference of
    // the ID (+4); TRUE when there is one.
    virtual BOOL Init(WORD wWorldID);                                       // 2

public:
    const RefGameWorld*     m_pWorldRef;        // +04 slot 2
};

C_ASSERT(sizeof(CDataDrivenWorldContextController) == 8);

// ---------------------------------------------------------------------------------------------
// CDataDrivenWCC_NormalizeA (vftable 0xB0133C, 14 slots, 0x14 bytes): the controller of the
// normal instance worlds (kind 7); the NOTEXIST_PARTY_RESTRICTION_* parameters of the world
// row's ConfigGroupCodeName128.

class CDataDrivenWCC_NormalizeA : public CDataDrivenWorldContextController
{
public:
    // CDataDrivenWCC_NormalizeA::ctor (0x604B10, __stdcall): the flags 0.
    CDataDrivenWCC_NormalizeA();
    // sub_604B90 (scalar deleting 0x604B70)
    virtual ~CDataDrivenWCC_NormalizeA();                                   // 0
    // CDataDrivenWCC_NormalizeA::vf01 (0x604B00): 7.
    virtual int GetKind();                                                  // 1
    // CDataDrivenWCC_NormalizeA::vf02 (0x604BE0): the base's Init, then the three "STRING"
    // parameters of the world row's group (default "OFF"); "ON" sets the flag. TRUE, or the
    // base's FALSE.
    virtual BOOL Init(WORD wWorldID);                                       // 2

    WORLD_CONTEXT_CONTROLLER_FORWARD_SLOTS()                                // 3 .. 13

public:
    BOOL    m_bNoPartyRestrictAttack;   // +08 NOTEXIST_PARTY_RESTRICTION_ATTACK "ON"
    BOOL    m_bNoPartyRestrictItem;     // +0C NOTEXIST_PARTY_RESTRICTION_ITEM "ON"
    BOOL    m_bNoPartyRestrictExp;      // +10 NOTEXIST_PARTY_RESTRICTION_EXP "ON"
};

C_ASSERT(sizeof(CDataDrivenWCC_NormalizeA) == 0x14);
