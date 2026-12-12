#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GItemCOSSummoner.h"

// The monster capsule (RTTI CGItemMonsterCapsule, vftable 0xAEA394, 325 slots, 0x190 bytes;
// TypeID 3-2-2, pool getter sub_493A10): using it puts the skill of the code name in the first
// parameter of the reference item on the owner.
class CGItemMonsterCapsule : public CGItemContainer
{
public:
    // CGItemMonsterCapsule::ctor (0x493AB0)
    CGItemMonsterCapsule() {}
    // sub_493B10 (deleting 0x495660 through the vector deleting destructor sub_494BE0)
    virtual ~CGItemMonsterCapsule() {}

    // sub_4A2EF0 (GItemStorage.cpp; shared with CGItemStorage and CGItemCOSSummoner).
    virtual void Reset();                                                   // 0
    // 0x493A50
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    // 0x493B70: CGItem's slot (CGItemContainer's is skipped).
    virtual void Release();                                                 // 214
    // 0x493B80: CGObj's slot (CGItemContainer's is skipped).
    virtual CGObj* CloneItem(const DWORD* pdwPlace);                        // 216
    // 0x493B60: CGItem's slot.
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294
    // 0x493B90
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR nArg3);              // 306
    // 0x493C30
    virtual void UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR nArg3); // 307

public:
    // 0xCCEF30 (CChunkAllocatorST ctor sub_493FF0, exit function sub_4940C0).
    static CChunkAllocatorST<CGItemMonsterCapsule> s_Pool;
};

C_ASSERT(sizeof(CGItemMonsterCapsule) == 0x190);

C_ASSERT(FIELD_OFFSET(CChunkAllocatorST<CGItemMonsterCapsule>, m_FreeQue) == 0x10);

class CReferenceData;

struct RefSkill;

