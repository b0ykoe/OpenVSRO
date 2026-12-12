#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/Positioner.h"
#include "SR_GameServer/GObjPCTokenMap.h"

class CDBRecord;

class CGObjChar;

class CGObjCOS;

class CGObjPC;

class CMsg;

struct RefObjCommon;

class AQ_COSManipulator;

// ---------------------------------------------------------------------------------------------
// CGObjPC_COSManager (vftable 0xAF62A8, 1 slot: the deleting destructor 0x4F9C00; 0x70 bytes)

class CGObjPC_COSManager
{
public:
    typedef std::map<DWORD, CharData*>  CharDataMap;    // by the COS ID of the record
    typedef std::map<DWORD, COSData*>   COSDataMap;     // by the game ID of the COS
    typedef std::map<DWORD, CGObjCOS*>  MonsterMap;     // by slot 1 of the monster

    // sub_4F9B50 (__stdcall)
    CGObjPC_COSManager();
    // sub_4F9D10 (deleting destructor vf00 0x4F9C00): Release, then the members.
    virtual ~CGObjPC_COSManager();                                          // 0

    // sub_4F9DC0 (__stdcall; CGObjPC::vf212): the owner (asserted to be the first), no ride;
    // with character data the pet data and the positioner are emptied and the data of the
    // vehicles (TypeID 1-2-3-1), transports (1-2-3-2) and mercenaries (1-2-3-5) is taken into
    // +34 (the source is cleared). Always TRUE.
    BOOL Initialize(CGObjPC* pOwner, std::vector<CharData>* pvecData);
    // sub_4F9FA0 (__stdcall; CGObjPC::vf214, the destructor): no owner and no ride, the pet
    // data emptied, the loaded data released into its pool, the entries of +58 and +4C
    // destroyed (the COS stay; +64 is kept).
    void Release();
    // sub_4FA1F0 (__stdcall; sub_4DEF90): the COS leave the player. With byReason 4 the
    // vehicles of +58 are released (kind 1); the cart despawns while the owner is dead
    // (GetLifeState 2), otherwise every COS and monster leaves its owner.
    void RemoveAll(BYTE byReason);
    // sub_4FA430 (__stdcall; sub_4DF6B0): the COS of the loaded data are spawned (pets of +34
    // are logged and released), then the summoned pets of +40 next to their item; both maps
    // are emptied.
    void SpawnLoaded();

    // sub_4FA7F0 (entry in eax, manager in edi): the cart goes to +4C (asserted to be the only
    // one; a cart with trade goods marks the owner as a trader), the others to +58.
    void AddCOS(COSData* pData);
    // sub_4FA8B0 (__thiscall): the summon item gets the state (kind 1: 1, 4: 3, else 4); kind 8
    // clears state bits 0 and 1 of the record. Kinds 1 (delete) and 8 (store) post an
    // AQ_COSManipulator (FALSE when it cannot be posted, the entry stays), other kinds assert.
    // Then the COS leaves (OnCOSLeave with bKeepCOS) and the entry is destroyed; TRUE.
    // dwUnused is not read.
    BOOL ReleaseCOS(COSData* pData, BOOL bKeepCOS, BYTE byKind, DWORD_PTR dwUnused);
    // sub_4FAA60 (__stdcall; CGObjPC::vf330): an AQ_COSManipulator of kind 3 (load) for the
    // target and the subject; FALSE when it cannot be posted.
    BOOL PostLoadJob(DWORD dwTarget, DWORD_PTR dwSubject);
    // sub_4FAAB0 (__fastcall; CGObjPC::vf330, sub_511A60): the pet goes back into its item:
    // state bit 1 cleared (its dirty bit too), a job of kind 4, the COS leaves, the entry is
    // removed and destroyed, the job posted and logged (0xD4). FALSE when the job fails.
    BOOL StoreCOS(COSData* pData);
    // sub_4FAD20 (ID in eax, manager in ebx; sub_511BB0): the naming job (kind 9) of a COS
    // without a name. *pwError 3 without the COS, 5 for a named one.
    BOOL RequestRename(DWORD dwGameID, const std::string* pstrName, WORD* pwError);
    // sub_4FADC0 (__thiscall with the option in ecx; sub_511D10): the pet option of a gold pet
    // (byKind 1) or a silk pet (2) of +58, saved by an AQ_BrutalQuery. 1 when posted, 3 for a
    // wrong COS, 2 otherwise.
    static WORD SetPetOption(DWORD dwOption, CGObjPC_COSManager* pMgr, DWORD dwGameID,
                             BYTE byKind);
    // sub_4FAF60 (__stdcall; sub_4E73D0): the answer of an AQ_COSManipulator by its kind.
    WORD OnCOSJob(AQ_COSManipulator* pJob);
    // sub_4FB2C0 (__thiscall; sub_4FAF60): a new COS of the record next to the summon item;
    // FALSE on failure.
    BOOL SpawnNewCOS(CDBRecord* pRecord, DWORD_PTR dwItemID);
    // sub_4FB490 (__stdcall; sub_4FAF60): the pet of the loaded data next to its item; FALSE on
    // failure.
    BOOL SpawnLoadedPet(CharData* pData, DWORD dwItemID);
    // sub_4FB610 (__thiscall; sub_4FAF60): the new name of a COS (asserted without one): the
    // log (0xDA), 0x30C9 kind 5 to the owner and to the region.
    void OnRenamed(DWORD dwGameID, const std::string* pstrName);
    // sub_4FB8C0 (HGP in eax, manager in ecx; sub_4FAF60): slot 345 of the COS when its HGP
    // rises to 30 percent, then 0x30C9 kind 4 with the HGP to the owner.
    void OnHGPChanged(int nOldHGP, DWORD dwGameID);
    // sub_4FBAE0 (__stdcall): spawns the COS of the reference at the owner (the pets and
    // mercenaries 20 units away) with the character data, 0x30C8 to the owner (with the slot
    // of the item for the pets) and its timed jobs; NULL on failure.
    CGObjCOS* SpawnCOS(const RefObjCommon* pRef, CharData* pData, BYTE bySlot);
    // sub_4FBDD0 (entry in eax, manager in esi): the owner leaves a ridden COS; without
    // bKeepCOS the COS leaves its owner. Returns 1.
    BYTE OnCOSLeave(COSData* pData, BOOL bKeepCOS);
    // sub_4FBE20 (manager in edi; PC::RelaseCOS, sub_4EC750, sub_511E00): the entry of the ID
    // (+4C first) is removed and released (ReleaseCOS); FALSE without one.
    BOOL ReleaseCOSByID(DWORD_PTR dwGameID, BOOL bKeepCOS, BYTE byKind, DWORD_PTR dwUnused);
    // sub_4FBED0 (data in edi, manager in ecx; NoOp_4): the pet data goes to +40 (asserted and
    // FALSE when its ID is there already).
    BOOL AddPetData(CharData* pData);

    // sub_4FBF40 (manager in edi): the entry of the game ID (+58 first), NULL without one.
    COSData* FindData(DWORD dwGameID);
    // sub_4FBFD0 (manager in eax; CGObjPC::vf330 / vf375): the entry whose COS has the ID
    // (slot 224; +58 first), NULL without one.
    COSData* FindDataByCOSID(DWORD dwCOSID);
    // sub_4FC0C0 (manager in edi): the COS of the game ID (+4C first), NULL without one.
    CGObjCOS* FindCOS(DWORD dwGameID);
    // sub_4FC160 (vector in eax, __stdcall manager): the COS of +4C, +58 and the monsters
    // (non-NULL) appended; the size of the vector.
    static int CollectCOS(std::vector<CGObjCOS*>* pvecCOS, CGObjPC_COSManager* pMgr);
    // sub_4FC320 (manager in eax): the first silk pet of +58, NULL without one.
    CGObjCOS* FindSilkPet();
    // sub_4FC3A0 (manager in eax): the entry of +58 is removed (asserted and 0 without one).
    BYTE RemoveData(DWORD dwGameID);
    // sub_4FC400 (manager in edi; sub_511DE0): the command for the COS of the ID (+58 first);
    // 0x4406 without one (the message is skipped).
    WORD OnCOSCommand(DWORD dwGameID, CMsg* pMsg);
    // sub_4FC4D0 (ID in eax, manager in ecx; sub_4EC640): the owner mounts the COS. FALSE with
    // *pwError 3 (no ID), 7 (no COS), 2 (casting / +0xC0C), 5 (riding), 8 (no vehicle), 10
    // (cart while trading), 12 (body mode 6 / 7), 4 (too far), 9 (the move failed).
    BOOL Mount(DWORD dwGameID, WORD* pwError);
    // sub_4FC6D0 (error in ebx, manager in edi; sub_4EC750): the owner leaves the ride. FALSE
    // with *pwError 3 (no ride) or 5 (not riding); TRUE with 1.
    BOOL Dismount(WORD* pwError);
    // sub_4FC770 (manager in eax; CGObjPC::vf320): slot 320 of the COS of +58 and +4C
    // (asserted without one), of all or of the one with the game ID dwGameID.
    void BackupDB(INT_PTR nArg1, BYTE byArg2, DWORD dwGameID);
    // sub_4FC880 (manager in eax; sub_4E0B20, sub_4E2940, sub_523810): slot 402 of every COS
    // of +58 and +4C.
    void SendOwnerState(BYTE byMask);
    // sub_4FC960 (__stdcall; sub_4E4D90): a cart whose inventory grew with the owner's level
    // sends the new slots (0x30C9 kind 2).
    void RefreshCartInventory();
    // sub_4FCB00 (manager in eax; CGObjPC::vf420): the gold pet of +58 gets the experience of
    // the kill (the exp events, the bonus percentages and its parameter 0xBA).
    void ShareExpWithGoldPet(CGObjChar* pTarget, DWORD dwDamage, float fRate, int nExpBonus,
                             int nSpBonus, BYTE byFlags);
    // sub_4FCDA0 (__stdcall; CGObjPC::vf421): the gold pets of +58 get the gold experience of
    // the reference level of the lower of their level and the killed character's (doubled for
    // a state byte +0C of 2).
    void ShareGoldExp(CGObjChar* pKilled);
    // sub_4FCEF0 (reference in eax, manager in ecx; sub_4EB2C0, sub_4FAF60): 1 when the COS of
    // the reference may be summoned, else the error.
    WORD CanSummon(const RefObjCommon* pRef);
    // sub_4FD150 (manager in eax, size in edi): the first cart of +4C with inventory slots (the
    // size into *pnSize), NULL (and 0) without one.
    CGObjCOS* FindCartWithInventory(int* pnSize);
    // sub_4FD1D0 (manager in ebx, step in edi; CGObjPC::vf392): FALSE when the step takes the
    // owner away from a cart more than 1000 units off (*pbyReason 1) or from a monster more
    // than 300 units off (2).
    BOOL CanMoveBy(const Vector3* pStep, BYTE* pbyReason);
    // sub_4FD5E0 (manager in esi; CGObjPC::vf300): a moving ride stops.
    void StopRide(const float* pfAngle, const int* pnArg);
    // sub_4FD620 / sub_4FD6A0 (manager in eax; CGObjPC::vf186 / vf188): slot 186 / 188 of the
    // carts; TRUE when one gives 1.
    BOOL CartHasTradeItem();
    BOOL CartHas188();
    // sub_4FD720 (__thiscall; CGObjPC::vf187, sub_4FD1D0): TRUE when the first entry of +4C is
    // a cart.
    BOOL HasCart();
    // sub_4FD760 (manager in eax; CGObjPC::vf189): TRUE with a mercenary in +58.
    BOOL HasMercenary();
    // sub_4FD7E0 (manager in eax; CGObjPC::vf293, vf306, vf307): the game ID of the ride, 0
    // without one.
    DWORD GetRideID();
    // j_STL_tree_Xiter_56 (0x4FD7F0, __thiscall): the COS of the first entry of +4C, NULL
    // without one.
    CGObjCOS* GetCart();
    // The COS the owner rides (+30), NULL without one.
    CGObjCOS* GetRide() const
    {
        return m_pRide;
    }
    // sub_4FD820 (manager in eax; CGObjPC::vf303): the speed mode of the ride (asserted without
    // one).
    void SetRideSpeedMode(BYTE byMode);
    // sub_4FD840 (__stdcall; sub_520DE0): slot 198 (mode, 255, 0, 0) of every COS and monster.
    void SetBodyModeAll(BYTE byMode);
    // sub_4FD990 (monster in edi, __stdcall manager; CGObjPC::vf121): a new follower starts to
    // follow the owner; FALSE for a known one (and asserted for NULL).
    static BOOL AddMonster(CGObjCOS* pMonster, CGObjPC_COSManager* pMgr);
    // sub_4FDA20 (manager in eax; CGObjPC::vf122): the monster of the key, NULL without one.
    CGObjCOS* FindMonster(DWORD dwKey);
    // sub_4FDA80 (manager in eax; CGObjPC::vf123): the monster leaves its owner and the map;
    // FALSE without one.
    BOOL RemoveMonster(DWORD dwKey);
    // sub_4FDB00 (__stdcall): the living mercenaries of +58 are released (kind 1); log 0x53.
    WORD ReleaseMercenaries();
    // sub_4FDC70 (manager in eax; sub_4EA690): slot 403 (1) of the living mercenaries of +58.
    void ApplyMercenaryGuildBonus();

public:
    CPositioner     m_Positioner;       // +04
    CGObjPC*        m_pOwner;           // +2C
    CGObjCOS*       m_pRide;            // +30 the COS the owner rides
    CharDataMap     m_mapLoadedData;    // +34 sub_4FDDE0 / sub_4F9C20
    CharDataMap     m_mapPetData;       // +40
    COSDataMap      m_mapCart;          // +4C sub_4FE200 / sub_4F9C70
    COSDataMap      m_mapCOS;           // +58
    MonsterMap      m_mapMonster;       // +64 sub_4FE620 / sub_4F9CC0

    // 0xCD3AF8 ("COSManager::CharData", dynamic initializer around sub_4FEA40; the free list
    // is CQue_CharData)
    static CChunkAllocatorST<CharData> s_CharDataPool;
    // sub_4FB9D0 (sub_4FAF60): the remaining rent
    // seconds of the COS of the summon item to the owner (0xC0); asserted when the item or its
    // COS (another COS ID) is wrong.
    void SendRentTime(DWORD dwItemID, DWORD dwCOSID);
};

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_Positioner) == 0x04);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_pOwner) == 0x2C);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_pRide) == 0x30);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_mapLoadedData) == 0x34);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_mapPetData) == 0x40);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_mapCart) == 0x4C);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_mapCOS) == 0x58);

C_ASSERT(FIELD_OFFSET(CGObjPC_COSManager, m_mapMonster) == 0x64);

C_ASSERT(sizeof(CGObjPC_COSManager) == 0x70);

C_ASSERT(FIELD_OFFSET(CChunkAllocatorST<CharData>, m_FreeQue) == 0x0C);

C_ASSERT(FIELD_OFFSET(CChunkAllocatorST<CharData>, m_nInUse) == 0x38);

// sub_4FB890 (item ID in eax; sub_4FAF60): slot 325 of the summon item (asserted when it is
// gone or no container item).
void COSItem_SendState(DWORD dwItemID);

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_COSManager.cpp calls.

class CGameAI;

class CGameWorldMgr;

class CTimedJob;


// sub_655F10 / sub_656060: CTimedJobManager::Init / Start (TimedJob.h).
// GS121: j_STL_vector_Xran_12 (level in eax, reference data in ecx): the entry of the level
// (+0x1C: the gold experience of a gold pet).
class CReferenceData;

// GameRefData_GetLevelEntry: CReferenceData::GetLevelData (j_STL_vector_Xran_12 0x411130, asm 0x4FCE87; LINKGAP pass 3).

// GS3: sub_418100 (game ID in eax, CGame asserted; sub_60C5A0 of the game ID): the player
// becomes a trader of the game.
// Game_OnTraderCart: CGame::AddCaravan (0x418100; LINKGAP pass 3).

// GS36: sub_4EC640 CGObjPC::MountCOS / sub_4EC750 CGObjPC::DismountCOS (GObjPC_Calls.h).
