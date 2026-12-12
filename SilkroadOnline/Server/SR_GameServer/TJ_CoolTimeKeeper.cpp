#include "SR_GameServer/TJ_CoolTimeKeeper.h"

#include "BSLib/BSDebug.h"
#include "ServerCommon/InstanceRecords.h"       // ITimedJobCommonData
#include "SR_GameServer/GObjPC.h"

// TJ_CoolTimeKeeper.cpp (0x6537E0 .. 0x653890): the slots of CTJ_CoolTimeKeeper; its
// constructor and destructor sit in TJ_PenaltyKeeper.obj's range (0x650310 / 0x650370).

// CTJ_CoolTimeKeeper::ctor (0x650310)
CTJ_CoolTimeKeeper::CTJ_CoolTimeKeeper()
{
}

// sub_650370 (the eh vector destructor of the pool): CTimedJob's destructor only.
CTJ_CoolTimeKeeper::~CTJ_CoolTimeKeeper()
{
}

CChunkAllocatorST<CTJ_CoolTimeKeeper> g_TJCoolTimeKeeperPool(NULL, 0, 500, "CTJ_CoolTimeKeeper");

// CTJ_CoolTimeKeeper::vf10
void CTJ_CoolTimeKeeper::ReturnToPool()
{
    Clear();
    g_TJCoolTimeKeeperPool.Free(this);
}

// CTJ_CoolTimeKeeper::vf12
INT_PTR CTJ_CoolTimeKeeper::Start()
{
    return GetCoolTimeBlock()->RestoreFromRecord((CInstanceTimedJob*)GetRecord());
}

// CTJ_CoolTimeKeeper::vf08
int CTJ_CoolTimeKeeper::Update(float /*fElapsed*/)
{
    return GetRecord()->GetTimeToKeep() != 0;
}

// CTJ_CoolTimeKeeper::vf15
PC_BLOCK_1F40* CTJ_CoolTimeKeeper::GetCoolTimeBlock()
{
    if (((CGObj*)m_pOwner)->IsPC())
        return &((CGObjPC*)m_pOwner)->m_Block1F40;
    BSAssertFail();
    return NULL;
}
