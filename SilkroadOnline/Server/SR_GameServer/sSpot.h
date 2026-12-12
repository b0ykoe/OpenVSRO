#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE

class CByteStream;
class CMsg;

// sSpot (vftable 0xAFA704, 1 slot, 0x2C bytes): one spot.
struct sSpot
{
    // Inlined in the pool's block constructor (AllocItemBlock 0x57A270): the place is zeroed
    // except the WORD +0x12 (GOBJ_PLACE::w0A).
    sSpot()
    {
        m_Place.dw00 = 0;
        m_Place.dw04 = 0;
        m_Place.wRegionID = 0;
        m_Place.x = 0.0f;
        m_Place.y = 0.0f;
        m_Place.z = 0.0f;
    }

    // sSpot::vf00 (0x5796C0): back to the pool (nothing reset); logged and asserted when it is
    // there already.
    virtual void Release();                                                 // 0

    void ResetForPool()
    {
    }

    BYTE        m_bInUse;           // +04
    BYTE        m_byKind;           // +05 1 a position, 2 an object (0x82 with the flag); bit 1
                                    //     sends m_dwObjID
    GOBJ_PLACE  m_Place;            // +08
    DWORD       m_dwObjID;          // +20 the object of an object spot
    DWORD       m_dwQuestID;        // +24 (UnregisterSpotByQuest)
    BYTE        m_by28;             // +28
#ifdef _WIN64
    DWORD       m_dwID;             // see GetID
#endif

    // The ID of the spot the client gets: the address of the pooled spot. An address of an x64
    // server does not fit into the packet's DWORD: there New numbers the spots.
    DWORD GetID() const
    {
#ifdef _WIN64
        return m_dwID;
#else
        return (DWORD)(DWORD_PTR)this;
#endif
    }

    // sub_57A7C0: ID, kind, +28, region, the position as three ints, the object ID when bit 1 of
    // the kind is set.
    void WriteToMsg(CMsg* pMsg) const;
    // sub_57A860: the same into a stream.
    void WriteToStream(CByteStream* pStream) const;

    // "sSpot" (initializer 0x579BA0, AllocItemBlock 0x57A270).
    static CChunkAllocatorST<sSpot> s_Pool;
    // The pool getter (in use = 1) and release (*pp = NULL).
    static sSpot* New();                    // 0x579690
    static void Delete(sSpot** pp);         // 0x5796A0
};

C_ASSERT(FIELD_OFFSET(sSpot, m_byKind) == 0x05);

C_ASSERT(FIELD_OFFSET(sSpot, m_Place) == 0x08);

C_ASSERT(FIELD_OFFSET(sSpot, m_dwObjID) == 0x20);

C_ASSERT(FIELD_OFFSET(sSpot, m_dwQuestID) == 0x24);

C_ASSERT(FIELD_OFFSET(sSpot, m_by28) == 0x28);

C_ASSERT(sizeof(sSpot) == 0x2C);
