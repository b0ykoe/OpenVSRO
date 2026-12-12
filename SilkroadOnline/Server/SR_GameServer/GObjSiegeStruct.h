#pragma once

#include <winsock2.h>
#include <windows.h>
#include <sqltypes.h>
#include <string>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObjSiegeBase.h"

class CByteStream;
class CInstanceSiegeFortressStruct;

// GObjSiegeStruct.cpp: the structures of a fortress (CGObjSiegeStruct, TypeID 1-2-5: gates,
// towers, the command post ...; record CInstanceSiegeFortressStruct), the pooled data block of a
// new structure (SiegeFortressStruct) and the shared slot 346 of the siege classes.

// ---------------------------------------------------------------------------------------------
// SiegeFortressStruct (vftable 0xAF04F0, 0x30 bytes): the values of a structure to add
// (Initialize_20 and CGItemExpendable's structure request fill it, AQ_Siege
// QUERY_SIEGE_STRUCT_ADD is its subject). The columns follow _SiegeFortressStruct.

struct SiegeFortressStruct
{
    // Inlined in the AllocItemBlock of the pool (0x4D07D0): m_bInUse and MakeDate are not set.
    SiegeFortressStruct()
    {
        dwFortressID = 0;
        dwOwnerGuildID = 0;
        dwRefEventStructID = 0;
        dwRefObjID = 0;
        nHP = 0;
        wState = 0;
    }

    // SiegeFortressStruct::vf00 (0x4CEDA0): back to the pool; a block that is not taken is
    // logged and asserted.
    virtual void Release();                                                 // 0

    // Nothing is reset when the block goes back (sub_4D01C0 only frees it).
    void ResetForPool() {}

    BYTE                m_bInUse;           // +04
    BYTE                m_pad05[3];         // +05
    DWORD               dwFortressID;       // +08
    DWORD               dwOwnerGuildID;     // +0C
    DWORD               dwRefEventStructID; // +10
    DWORD               dwRefObjID;         // +14
    int                 nHP;                // +18
    TIMESTAMP_STRUCT    MakeDate;           // +1C
    WORD                wState;             // +2C
    WORD                m_pad2E;            // +2E

    // 0xCD3660 (ctor sub_4CFFE0, exit function sub_4D00A0): no init function, 500 per block,
    // "SiegeFortressStruct" (sub_4D0510).
    static CChunkAllocatorST<SiegeFortressStruct> s_Pool;

    // Former free functions (R4b, SiegeFortressStruct placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no SiegeFortressStruct.
    // sub_4CED70 (Initialize_20, sub_49EB10, sub_634350, sub_634FD0): a block of the pool
    // (sub_4D0160), taken.
    static SiegeFortressStruct* Alloc();                    // 0x4CED70
    // sub_4CED80 (pointer in esi; Initialize_20, Initialize_23, sub_6232C0, sub_626180): a taken
    // block goes back to the pool (sub_4D01C0); the pointer is cleared either way.
    static void Free(SiegeFortressStruct*& pStruct);        // 0x4CED80
};

C_ASSERT(FIELD_OFFSET(SiegeFortressStruct, m_bInUse) == 0x04);
C_ASSERT(FIELD_OFFSET(SiegeFortressStruct, dwRefEventStructID) == 0x10);
C_ASSERT(FIELD_OFFSET(SiegeFortressStruct, MakeDate) == 0x1C);
C_ASSERT(FIELD_OFFSET(SiegeFortressStruct, wState) == 0x2C);
C_ASSERT(sizeof(SiegeFortressStruct) == 0x30);

// ---------------------------------------------------------------------------------------------
// CGObjSiegeStruct (vftable 0xAF04FC, 411 slots; CBase at +4 with vftable 0xAF0B6C): runtime
// class 0xADEB2C ("CGObjSiegeStruct", 0x1CE8 bytes, no factory, base CGObjNPC). The record
// (+0x34) is a CInstanceSiegeFortressStruct. Slots 306, 307, 317 (0x52AA80, shared with
// CGObjSiegeObject), 318, 357 and 395 are of the GS45 part; CBase slot 1 (0x4D17E0) is the
// compiler's deleting destructor.

class CGObjSiegeStruct : public CGObjNPC
{
    BS_DECLARE_RUNTIME_CLASS(CGObjSiegeStruct)          // CBase slot 0 (0x4CEDD0)

public:
    // CGObjSiegeStruct::ctor (0x4CEE80)
    CGObjSiegeStruct();
    // sub_4CEEF0 (deleting 0x4D0DF0 through the CBase thunk 0x4D17E0)
    virtual ~CGObjSiegeStruct();

    // CGObjSiegeStruct::vf54 / vf55 (0x4CECD0 / 0x4CECF0): bits 6 / 7 of the reference flags
    // (no item test).
    virtual int CanRepair();                                                // 54
    virtual int CanRevive();                                                // 55
    // CGObjSiegeStruct::vf212 (0x4CEF60)
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // CGObjSiegeStruct::vf213 (0x4CEE20): back to s_Pool.
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    virtual void SetID64(__int64 nID64) {}                                  // 223 0x9371F0
    // 224 0x52DB70 (xor eax, eax: the high DWORD is what edx holds; 0 here)
    virtual __int64 GetID64() { return 0; }
    // CGObjSiegeStruct::vf294 (0x4CF540)
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294
    virtual int DieDefault();                                               // 306 GS45 (0x52A0A0)
    virtual int DieInSiege();                                               // 307 GS45 (0x52D2B0)
    // CGObjSiegeStruct::vf313 (0x4CFB60): a HP change of 500 or more is saved.
    virtual BYTE SendVitalChange();                                         // 313
    // 317 GS45 (0x52AA80)
    virtual INT_PTR TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                      INT_PTR nArg5);
    // 318 GS45 (0x52D920)
    virtual int TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    // sub_4CEFE0 (CGObjNPC::LoadSiegeRefParams)
    virtual void LoadRefParams(DWORD dwArg1);                               // 346
    virtual int IsEnemyDefault(DWORD_PTR dwArg1) { return 1; }                  // 356 (0x677A00)
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1);                           // 357 GS45 (0x52CD50)
    virtual void RegenerateHPMP() {}                                    // 362 (nullsub 0x66B100)
    // CGObjSiegeStruct::vf370 (0x4CFFD0): the relations are reset (not released).
    virtual void ReleaseRelations();                                        // 370
    // 394 (0x529760, mov eax, 1)
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3) { return 1; }
    // 395 GS45 (0x52C500)
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3);

    // CGObjSiegeStruct::vf400 .. vf403, vf405, vf406 (0x4CED10 .. 0x4CED60): the columns of the
    // record (not tested for NULL).
    virtual DWORD GetFortressID();                                          // 400 FortressID
    virtual DWORD GetOwnerGuildID();                                        // 401 OwnerGuildID
    virtual DWORD GetRefEventStructID();                                    // 402 RefEventStructID
    virtual DWORD GetRecordRefObjID();                                      // 403 RefObjID
    // CGObjSiegeStruct::vf404 (0x4CF860): the State bits; TRUE when the state was sent.
    virtual BOOL SetState(WORD wState, BOOL bForce);                        // 404
    virtual WORD GetState();                                                // 405 State
    virtual TIMESTAMP_STRUCT* GetMakeDate();                                // 406 MakeDate
    // CGObjSiegeStruct::vf407 (0x4CFFB0): Except_3 of the reference object (asserted without one,
    // 0).
    virtual int GetRefExcept3();                                            // 407
    // CGObjSiegeStruct::vf408 (0x4CFC40): the DELETE statement of the structure; FALSE
    // (asserted) when it does not fit.
    virtual BOOL BuildDeleteQuery(std::string* pstrQuery);                  // 408
    // sub_4CFCE0 (CGObjSiegeObject's slot 407, one body): the UPDATE statement of the record.
    virtual int BuildUpdateQuery(std::string* pstrQuery);                   // 409
    // CGObjSiegeStruct::vf410 (0x4CF9A0): the state message (0x385F) to the game world layer.
    virtual void SendState();                                               // 410

    CInstanceSiegeFortressStruct* GetStructRecord()
    {
        return (CInstanceSiegeFortressStruct*)m_pRecord;
    }

public:
    int                 m_nSavedHP;         // +1CD8 HP when it was saved last (slots 212 / 313)
    DWORD               m_dw1CDC;           // +1CDC not initialised
    __int64             m_nPendingGold;     // +1CE0 sub_4CFD00 takes it from a character

    // 0xCD36C0 (ctor sub_4D0260, exit function sub_4D0330): no init function, 500 per block,
    // "CGObjSiegeStruct" (sub_4D0690). The pointer to member of a class with two bases is 8
    // bytes.
    static CChunkAllocatorST<CGObjSiegeStruct> s_Pool;

public:
    // Former free functions (R4b, CGObjSiegeStruct placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_4CFD00 (character in ecx, structure in esi; sub_6232C0): the pending gold of the structure
    // is taken from the character (slot 91, reason 0x28) and cleared; FALSE when there is none or no
    // character.
    BOOL TakePendingGold(CGObj* pChar);                     // 0x4CFD00
    // sub_4CFD50 (structure in esi; sub_634950): the repair of the structure for at most nGold: the
    // HP to add into *pnHP and the cost (the repair cost of the reference object per HP, at least 1,
    // at most 100000000 in all); 0 with *pwError 0x2830 (no gold / not enough) or 0x2831 (full HP).
    DWORD CalcRepair(__int64 nGold, int* pnHP, WORD* pwError); // 0x4CFD50
};

C_ASSERT(FIELD_OFFSET(CGObjSiegeStruct, m_nSavedHP) == 0x1CD8);
C_ASSERT(FIELD_OFFSET(CGObjSiegeStruct, m_nPendingGold) == 0x1CE0);
C_ASSERT(sizeof(CGObjSiegeStruct) == 0x1CE8);

