#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

#include "BSLib/ChunkAllocator.h"
#include "BSNet/Session.h"                  // CClassLink
#include "SR_GameServer/GObj.h"

class CByteStream;

class CGObjStruct;

// GObjStruct.cpp: CGObjStruct, the structure objects of the world (TypeID 4-1; the event zones,
// CGObjEventZone, derive from it).

// The structures are linked in CClassLink<CGObjStruct> (0xC82608 .. 0xC8261C) from slot 212 on;
// its Unlink (sub_52F1E0) asserts that the list has a head.
// The specialisation precedes the CClassLink<> member, so every Unlink instantiation sees it.
template <>
struct CClassLinkTraits<CGObjStruct>
{
    enum { bAssertHead = 1 };
};

// ---------------------------------------------------------------------------------------------
// CGObjStruct (vftable 0xAF7A2C, 306 slots; CBase at +4 with vftable 0xAF7EF8, CGObj's
// GetRuntimeClass and the deleting destructor 0x52FEF0; 0x184 bytes). Pool s_Pool (0xCD7D90,
// 500 per block, "CGObjStruct"; ctor sub_52F270, exit sub_52F340, CQue_CGObjStruct 0xAF7F0C).

class CGObjStruct : public CGObj
{
public:
    // sub_52EBC0
    CGObjStruct();
    // sub_52EC90 (vector deleting sub_52F980)
    virtual ~CGObjStruct();

    virtual void Reset();                                   // 0 (0x52ED40)
    // 172 (0x52EF10): CGObj's (a failure and a flag other than 1 are asserted); a structure
    // that is not of TypeID 4-1-2-2 keeps the y of the place at +0x8C.
    virtual BOOL EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                            DWORD dwFlag);
    // 212 (0x52EDF0): CGObj's; the teleport flags of the reference object become available
    // interactions; linked.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);
    virtual void FreeToPool(CGObj** ppObj);                 // 213 (0x52EB60)
    virtual void Release();                                 // 214 (0x52EDA0)
    virtual void SetID64(__int64 nID64) {}                  // 223 0x9371F0
    // ReturnConst_0_3 (0x52DB70, folded with the siege classes and CGEventDaemon): xor eax, eax
    // (the high DWORD is what edx holds; 0 here).
    virtual __int64 GetID64() { return 0; }                 // 224
    // 294 (0x52F000): the record, the state, the life state bytes and the structure info.
    virtual void WriteToStream(CByteStream* pStream, int nMode);
    // 298 (0x52F0E0): a changed value is sent (slot 305, kind 16), then CGObj's (its result);
    // an unchanged value returns slot 232's eax (the high bytes of the life state pointer and
    // the value).
    virtual INT_PTR vf298(BYTE byValue);

    // The slots of CGObjStruct
    // CGObjStruct::vf300 (0x52DAE0): the four values and the name.
    virtual void SetStructInfo(BYTE by15E, BYTE by15F, DWORD dw160, DWORD dw164,
                               const char* pszName);       // 300
    virtual BYTE GetByte15E();                              // 301 (0x52DB30)
    virtual BYTE GetByte15F();                              // 302 (0x52DB40)
    virtual DWORD GetDword160();                            // 303 (0x52DB50)
    virtual DWORD GetDword164();                            // 304 (0x52DB60)
    // 305 (0x52F120): 0x351E (the game ID, the two bytes) to the region.
    virtual void SendStateChange(BYTE byKind, BYTE byValue);

    static CChunkAllocatorST<CGObjStruct> s_Pool;           // 0xCD7D90

public:
    CClassLink<CGObjStruct> m_Link;         // +14C
    BYTE                m_byLifeState;      // +15C (CGObj +0x30 points here)
    BYTE                m_by15D;            // +15D
    BYTE                m_by15E;            // +15E slot 300
    BYTE                m_by15F;            // +15F 1 after the reset; 6: the name is sent
    DWORD               m_dw160;            // +160
    DWORD               m_dw164;            // +164
    std::string         m_strName;          // +168

public:
    // Former free functions (R4b, CGObjStruct placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGObjStruct.
    // sub_64A890 (__stdcall; sub_64A740, the closing of the Roc world): the first structure of the
    // class link (slot 17 IsStruct) whose world ID (slot 5, as a DWORD) is dwWorldID and whose code
    // name (slot 58) equals strCodeName (case-insensitive) loses its custom teleport (slot 296).
    // TRUE when one was found.
    // 0x64A890
    static BOOL DetachTeleportByCodeName(DWORD dwWorldID, const std::string& strCodeName);
    // sub_605B10 (__stdcall, the description by value; PublicInstance.cpp, chunk 60; the gate of
    // Chin's tomb): the same search; the structure found gets the custom teleport of the
    // description (slot 77) and its result is returned. 1 when no structure matches. The copy
    // of the description is destroyed on both paths.
    static int AttachTeleportByCodeName(DWORD dwWorldID, const std::string& strCodeName,
                                        GOBJ_SPAWN_INFO info);
    // sub_64A600 (__stdcall; TJ_PenaltyKeeper.cpp, CManager_D6A9F8::OpenGate): the same search
    // with the description by pointer; slot 77's result for the structure found, 0 when no
    // structure matches.
    static int AttachTeleportByCodeNameRef(DWORD dwWorldID, const std::string& strCodeName,
                                           const GOBJ_SPAWN_INFO* pInfo);    // 0x64A600
    // sub_605C60 (__stdcall; PublicInstance.cpp, chunk 60): a second copy of
    // DetachTeleportByCodeName in another object file that returns 1 whether a structure was
    // found or not.
    static BOOL DetachTeleportByCodeNameAlways(DWORD dwWorldID, const std::string& strCodeName);
};

C_ASSERT(FIELD_OFFSET(CGObjStruct, m_Link) == 0x14C);

C_ASSERT(FIELD_OFFSET(CGObjStruct, m_byLifeState) == 0x15C);

C_ASSERT(FIELD_OFFSET(CGObjStruct, m_by15E) == 0x15E);

C_ASSERT(FIELD_OFFSET(CGObjStruct, m_strName) == 0x168);

C_ASSERT(sizeof(CGObjStruct) == 0x184);

// GObjEventZone.cpp: CGObjEventZone, an event zone of the world (TypeID 4-2; the object factory
// takes it from GObjPool_New4_2).

// ---------------------------------------------------------------------------------------------
// CGObjEventZone (vftable 0xAF7534, 308 slots; CBase at +4 with vftable 0xAF7A08, CGObj's
// GetRuntimeClass and the deleting destructor 0x52EB10; 0x18C bytes): the zone reference of the
// spawn (+0x184, its DWORD +0 the zone ID) and the state (+0x188: 1 closed, 2 open). Pool
// s_Pool (0xCD7D30, 500 per block, "CGObjEventZone"; ctor sub_52DEC0, exit sub_52DF90).

class CGObjEventZone : public CGObjStruct
{
public:
    // CGObjEventZone::ctor (0x52DC20)
    CGObjEventZone();
    // sub_52DC90
    virtual ~CGObjEventZone();

    virtual void Reset();                                   // 0 (0x52DD00)
    // 172 (0x52DD90): CGObjStruct's; a failure is asserted.
    virtual BOOL EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                            DWORD dwFlag);
    // 212 (0x52DD40): dwArg5 is the zone reference (asserted when NULL).
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);
    virtual void FreeToPool(CGObj** ppObj);                 // 213 (0x52DBC0)
    virtual void Release();                                 // 214 (0x52DD20)
    virtual int GetEventZoneID();                           // 233 (0x52DEB0)
    // 294 (0x52DE20): CGObjStruct's, the zone ID and the state.
    virtual void WriteToStream(CByteStream* pStream, int nMode);
    // 306 (0x52DE60): 1 / 2 is slot 298 with 0 / 1 (another state is asserted); the result of
    // slot 298 or of the assert.
    virtual INT_PTR SetZoneState(int nState);
    virtual int GetZoneState();                             // 307 (0x52DEA0)

    static CChunkAllocatorST<CGObjEventZone> s_Pool;        // 0xCD7D30

public:
    const DWORD*        m_pZoneRef;         // +184 the zone reference (+0 the ID)
    int                 m_nState;           // +188 1 after the reset
};

C_ASSERT(FIELD_OFFSET(CGObjEventZone, m_pZoneRef) == 0x184);

C_ASSERT(sizeof(CGObjEventZone) == 0x18C);
