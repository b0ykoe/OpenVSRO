#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/GObjCOS_Pet.h"

// GObjCOS_Mercenary.cpp: CGObjCOS_Mercenary, the mercenary of a player (TypeID 1-2-3-5).

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Mercenary (404 slots; runtime class 0xADEA70 "CGObjCOS_Mercenary", base
// CGObjCOS_Summoned): pool 0xCD38A0, getter GObjPool_New1_2_3_5 (sub_4D9650). Slot 403 is new:
// the guild bonuses of the owner as parameters of the mercenary.

class CGObjCOS_Mercenary : public CGObjCOS_Summoned
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Mercenary)        // CBase slot 0 (0x4D9640)
    GOBJCOS_DECLARE_POOL(CGObjCOS_Mercenary)            // 213 0x4D9690

public:
    // CGObjCOS_Mercenary::ctor (0x4D96F0)
    CGObjCOS_Mercenary();
    // sub_4D9750 (the deleting destructors sub_4DBF80 / CGObjCOS_Mercenary::vf01 0x4DD560)
    virtual ~CGObjCOS_Mercenary();

    // CGObjCOS_Mercenary::vf212 (0x4D97A0): CGObjCOS::Initialize with slot 403 (0) at the end.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212
    // j_j_j_CGObjNPC::vf214 (0x4D9DE0, the four summoned classes): CGObjCOS_Summoned::Release.
    virtual void Release();                                 // 214
    // CGObjCOS_Mercenary::vf294 (0x4D99F0)
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294
    virtual int DieDefault();                               // 306 GS45 (0x529ED0)
    virtual int DieInSiege();                               // 307 GS45 (0x52D080)
    virtual int IsEnemyDefault(DWORD_PTR dwArg1);               // 356 GS45 (0x529AA0)
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1);               // 357 GS45 (0x52CAC0)
    // CGObjCOS_Mercenary::vf368 (0x4D9BC0): the rent end of the record reached releases it.
    virtual void OnTick30s();                               // 368
    // CGObjCOS_Mercenary::vf403 (0x4D9850)
    virtual void ApplyOwnerGuildBonus(BOOL bRemoveWithout);  // 403
};

C_ASSERT(sizeof(CGObjCOS_Mercenary) == 0x1CE0);

// GObjCOS_Assaulter.cpp: CGObjCOS_Assaulter, an assaulter of a player (TypeID 1-2-3-8).

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Assaulter (403 slots; runtime class 0xADEAAC "CGObjCOS_Assaulter", base
// CGObjCOS_Summoned): pool 0xCD39C0, getter GObjPool_New1_2_3_8 (sub_4DA230).

class CGObjCOS_Assaulter : public CGObjCOS_Summoned
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Assaulter)        // CBase slot 0 (0x4DA220)
    GOBJCOS_DECLARE_POOL(CGObjCOS_Assaulter)            // 213 0x4DA270

public:
    // CGObjCOS_Assaulter::ctor (0x4DA2D0)
    CGObjCOS_Assaulter();
    // sub_4DA330 (the deleting destructors sub_4DC0A0 / CGObjCOS_Assaulter::vf01 0x4DD540)
    virtual ~CGObjCOS_Assaulter();

    virtual void Reset();                                   // 0 sub_4DA130
    virtual void Release();                                 // 214 0x4D9DE0
    // sub_4DA140: WriteToStreamWithOwner.
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294
    // sub_4DA380: DieAndNotifyOwner.
    virtual int DieDefault();                               // 306
    // CGObjCOS_Assaulter::vf356 (0x4DA3B0)
    virtual int IsEnemyDefault(DWORD_PTR dwArg1);               // 356
    virtual void OnTick30s() {}                             // 368 (nullsub 0x66B100)
};

C_ASSERT(sizeof(CGObjCOS_Assaulter) == 0x1CE0);

// GObjCOS_Captured.cpp: CGObjCOS_Captured, a captured monster of a player (TypeID 1-2-3-6).

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Captured (403 slots; runtime class 0xADEA84 "CGObjCOS_Captured", base
// CGObjCOS_Summoned): pool 0xCD3900, getter GObjPool_New1_2_3_6 (sub_4D9C90).

class CGObjCOS_Captured : public CGObjCOS_Summoned
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Captured)         // CBase slot 0 (0x4D9C80)
    GOBJCOS_DECLARE_POOL(CGObjCOS_Captured)             // 213 0x4D9CD0

public:
    // CGObjCOS_Captured::ctor (0x4D9D30)
    CGObjCOS_Captured();
    // sub_4D9D90 (the deleting destructors sub_4DBFE0 / CGObjCOS_Captured::vf01 0x4DD580)
    virtual ~CGObjCOS_Captured();

    // sub_4DA130 (also Follower / Assaulter): CGObjCOS_Summoned::Reset.
    virtual void Reset();                                   // 0
    virtual void Release();                                 // 214 0x4D9DE0
    // CGObjCOS_Captured::vf294 (0x4D9DF0)
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294
    virtual int DieDefault();                               // 306 GS45 (0x529EA0)
    virtual int DieInSiege();                               // 307 sub_5ECF60
    virtual int IsEnemyDefault(DWORD_PTR dwArg1) { return 1; }  // 356 (0x677A00)
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1) { return 1; }  // 357 (0x677A00)
    virtual void OnTick30s() {}                             // 368 (nullsub 0x66B100)
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3) { return 1; } // 394
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3) { return 1; } // 395
    // CGObjCOS_Captured::vf401 (0x4D9F60): as CGObjCOS_Summoned's with kind 3.
    virtual int FollowOwner();                              // 401
};

C_ASSERT(sizeof(CGObjCOS_Captured) == 0x1CE0);

// GObjCOS_Follower.cpp: CGObjCOS_Follower, a follower of a player (TypeID 1-2-3-7).

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Follower (403 slots; runtime class 0xADEA98 "CGObjCOS_Follower", base
// CGObjCOS_Summoned): pool 0xCD3960, getter GObjPool_New1_2_3_7 (sub_4D9FE0).

class CGObjCOS_Follower : public CGObjCOS_Summoned
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Follower)         // CBase slot 0 (0x4D9FD0)
    GOBJCOS_DECLARE_POOL(CGObjCOS_Follower)             // 213 0x4DA020

public:
    // CGObjCOS_Follower::ctor (0x4DA080)
    CGObjCOS_Follower();
    // sub_4DA0E0 (the deleting destructors sub_4DC040 / CGObjCOS_Follower::vf01 0x4DD570)
    virtual ~CGObjCOS_Follower();

    virtual void Reset();                                   // 0 sub_4DA130
    virtual void Release();                                 // 214 0x4D9DE0
    // sub_4DA140: WriteToStreamWithOwner.
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294
    // sub_4DA380: DieAndNotifyOwner.
    virtual int DieDefault();                               // 306
    virtual int IsEnemyDefault(DWORD_PTR dwArg1) { return 1; }  // 356 (0x677A00)
    virtual void OnTick30s() {}                             // 368 (nullsub 0x66B100)
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3) { return 0; } // 394
    // CGObjCOS_Follower::vf401 (0x4DA1A0): kind 3, then the body mode 2.
    virtual int FollowOwner();                              // 401
};

C_ASSERT(sizeof(CGObjCOS_Follower) == 0x1CE0);
