#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObjSiegeBase.h"

class CByteStream;
class CInstanceSiegeFortressObject;

// GObjSiegeObject.cpp: the siege objects of a fortress (CGObjSiegeObject, TypeID 1-2-4: the
// guards and the other objects a guild places; record CInstanceSiegeFortressObject) and the
// pooled data block of a new siege object (SiegeFortressObject).

// ---------------------------------------------------------------------------------------------
// SiegeFortressObject (vftable 0xAF0414, 0x34 bytes): the values of a siege object to add
// (Initialize_13 fills it, AQ_Siege QUERY_SIEGE_OBJECT_ADD is its subject). The columns follow
// _SiegeFortressObject.

struct SiegeFortressObject
{
    // Inlined in the AllocItemBlock of the pool (0x4CDC70): m_bInUse is not set.
    SiegeFortressObject()
    {
        dwFortressID = 0;
        dwID = 0;
        dwOwnerGuildID = 0;
        dwRefObjID = 0;
        nHP = 0;
        wRegion = 0;
        fPosX = 0.0f;
        fPosY = 0.0f;
        fPosZ = 0.0f;
        fDirection = 0.0f;
        byOwnerLevel = 0;
    }

    // SiegeFortressObject::vf00 (0x4CCD60): back to the pool; a block that is not taken is
    // logged and asserted.
    virtual void Release();                                                 // 0

    // Nothing is reset when the block goes back (sub_4CD660 only frees it).
    void ResetForPool() {}

    BYTE                m_bInUse;           // +04
    BYTE                m_pad05[3];         // +05
    DWORD               dwFortressID;       // +08
    DWORD               dwID;               // +0C
    DWORD               dwOwnerGuildID;     // +10
    DWORD               dwRefObjID;         // +14
    int                 nHP;                // +18
    WORD                wRegion;            // +1C
    WORD                m_pad1E;            // +1E
    float               fPosX;              // +20
    float               fPosY;              // +24
    float               fPosZ;              // +28
    float               fDirection;         // +2C
    BYTE                byOwnerLevel;       // +30
    BYTE                m_pad31[3];         // +31

    // 0xCD35A0 (ctor sub_4CD480, exit function sub_4CD540): no init function, 500 per block,
    // "SiegeFortressObject" (sub_4CD9B0).
    static CChunkAllocatorST<SiegeFortressObject> s_Pool;

    // Former free functions (R4b, SiegeFortressObject placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no SiegeFortressObject.
    // sub_4CCD30 (Initialize_13): a block of the pool (sub_4CD600), taken.
    static SiegeFortressObject* Alloc();                    // 0x4CCD30
    // sub_4CCD40 (pointer in esi; Initialize_13, sub_6232C0, sub_626180): a taken block goes back to
    // the pool (sub_4CD660); the pointer is cleared either way.
    static void Free(SiegeFortressObject*& pObject);        // 0x4CCD40
};

C_ASSERT(FIELD_OFFSET(SiegeFortressObject, m_bInUse) == 0x04);
C_ASSERT(FIELD_OFFSET(SiegeFortressObject, dwRefObjID) == 0x14);
C_ASSERT(FIELD_OFFSET(SiegeFortressObject, wRegion) == 0x1C);
C_ASSERT(FIELD_OFFSET(SiegeFortressObject, fDirection) == 0x2C);
C_ASSERT(FIELD_OFFSET(SiegeFortressObject, byOwnerLevel) == 0x30);
C_ASSERT(sizeof(SiegeFortressObject) == 0x34);

// ---------------------------------------------------------------------------------------------
// CGObjSiegeObject (vftable 0xAEFDA4, 408 slots; CBase at +4 with vftable 0xAF0408): runtime
// class 0xADEB40 ("CGObjSiegeObject", 0x1CE0 bytes, no factory, base CGObjNPC). The record (+0x34)
// is a CInstanceSiegeFortressObject. Slots 306 / 307 (one body 0x52D260), 317 (0x52AA80, shared
// with CGObjSiegeStruct), 318, 357 and 395 are of the GS45 part (bodies there).

class CGObjSiegeObject : public CGObjNPC
{
    BS_DECLARE_RUNTIME_CLASS(CGObjSiegeObject)          // CBase slot 0 (0x4CCD90)

public:
    // CGObjSiegeObject::ctor (0x4CCE40)
    CGObjSiegeObject();
    // sub_4CCEB0 (deleting 0x4CE2A0 through the CBase thunk 0x4CEC90)
    virtual ~CGObjSiegeObject();

    // CGObjSiegeObject::vf211 (0x4CD320): the remain time of the objects of types 2 / 3; at 0
    // the fortress removes the object.
    virtual void Update(float fElapsed);                                    // 211
    // CGObjSiegeObject::vf212 (0x4CCF20)
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // CGObjSiegeObject::vf213 (0x4CCDE0): back to s_Pool.
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    virtual void SetID64(__int64 nID64) {}                                  // 223 0x9371F0
    // 224 0x52DB70 (xor eax, eax: the high DWORD is what edx holds; 0 here)
    virtual __int64 GetID64() { return 0; }
    // CGObjSiegeObject::vf294 (0x4CCFC0)
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294
    virtual int DieDefault();                                               // 306 GS45 (0x52D260)
    virtual int DieInSiege();                                               // 307 GS45 (0x52D260)
    // CGObjSiegeObject::vf313 (0x4CD290): a HP change of more than 100 is saved.
    virtual BYTE SendVitalChange();                                         // 313
    // 317 GS45 (0x52AA80)
    virtual INT_PTR TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                      INT_PTR nArg5);
    // 318 GS45 (0x52D8B0)
    virtual int TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    // sub_4CEFE0 (CGObjNPC::LoadSiegeRefParams)
    virtual void LoadRefParams(DWORD dwArg1);                               // 346
    virtual int IsEnemyDefault(DWORD_PTR dwArg1) { return 1; }                  // 356 (0x677A00)
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1);                           // 357 GS45 (0x52CAF0)
    virtual void RegenerateHPMP() {}                                    // 362 (nullsub 0x66B100)
    // 394 (0x529760, mov eax, 1)
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3) { return 1; }
    // 395 GS45 (0x52C6A0)
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3);

    // CGObjSiegeObject::vf400 .. vf405 (0x4CCCA0 .. 0x4CCD20): the columns of the record (0 without
    // one).
    virtual DWORD GetSiegeObjectID();                                       // 400 ID
    virtual DWORD GetFortressID();                                          // 401 FortressID
    virtual DWORD GetOwnerGuildID();                                        // 402 OwnerGuildID
    virtual void SetRecordHP(int nHP);                                      // 403 HP (group 2)
    virtual int GetRecordHP();                                              // 404 HP
    virtual BYTE GetOwnerLevel();                                           // 405 OwnerLevel
    // CGObjSiegeObject::vf406 (0x4CD3F0): the DELETE statement of the object; FALSE (asserted)
    // when it does not fit.
    virtual BOOL BuildDeleteQuery(std::string* pstrQuery);                  // 406
    // sub_4CFCE0 (slots 407 / CGObjSiegeStruct 409, one body): the UPDATE statement of the record.
    virtual int BuildUpdateQuery(std::string* pstrQuery);                   // 407

    CInstanceSiegeFortressObject* GetObjectRecord()
    {
        return (CInstanceSiegeFortressObject*)m_pRecord;
    }

public:
    int                 m_nRemainTime;      // +1CD8 ms; 120000 (type 2) / 1200000 (type 3)
    DWORD               m_dw1CDC;           // +1CDC not initialised

    // 0xCD3600 (ctor sub_4CD700, exit function sub_4CD7D0): no init function, 500 per block,
    // "CGObjSiegeObject" (sub_4CDB30). The pointer to member of a class with two bases is 8
    // bytes.
    static CChunkAllocatorST<CGObjSiegeObject> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CGObjSiegeObject, m_nRemainTime) == 0x1CD8);
C_ASSERT(sizeof(CGObjSiegeObject) == 0x1CE0);
