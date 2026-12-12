#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/AIState.h"
#include "SR_GameServer/AISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN.h"
#include "BSLib/SingletonT.h"

// AIStateManager.h: CAIStateManager, the custom states of the reference tactics. A table
// (0xC66BD8) names, per TacticsID, the custom state that replaces each of the 16 states (-1:
// none); the manager keeps one allocator per custom state ID (index ID - 16). Start of a tactics
// swaps its states for custom ones (InstallCustomStates), Reset gives them back
// (RestoreStates).

// One row of the custom state table (68 bytes; the table ends with TacticsID 0).
struct AI_CUSTOM_STATE_ROW
{
    DWORD           dwTacticsID;                    // +00
    int             anStateID[AI_STATE_COUNT];      // +04 by state ID; -1: none
};

C_ASSERT(sizeof(AI_CUSTOM_STATE_ROW) == 0x44);

// 0xC66BD8
extern const AI_CUSTOM_STATE_ROW g_aAICustomStateRow[];

typedef stdext::hash_map<DWORD, const AI_CUSTOM_STATE_ROW*> AICustomStateMap;

// 0xC82574: the rows by TacticsID (made by CAIStateManager::Initialize).
extern AICustomStateMap* g_pAICustomStateMap;

// ---------------------------------------------------------------------------------------------
// CAIStateAllocator (vftable 0xAF9A8C, 3 slots: the destructor and two pure slots)

class CAIStateAllocator
{
public:
    // CAIStateAllocator::scalar_deleting_dtor (0x55B100)
    virtual ~CAIStateAllocator() {}                                             // 0
    virtual CAIState* Alloc() = 0;                                              // 1
    virtual void Free(CAIState* pState) = 0;                                    // 2
};

// The allocator of one custom state kind: a chunk allocator named after the kind (500 per
// block), declared per kind as CAllocator_<kind> (the RTTI names the class so; there is no class
// template). CAllocator_CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN (vftable 0xAF9A9C, 0x60 bytes): ctor
// 0x55B120, dtor 0x55B180 (deleting vf00 0x55B230), vf01 0x55B1E0, vf02 0x55B1F0.
#define AI_STATE_ALLOCATOR(T)                                                               \
    class CAllocator_##T : public CAIStateAllocator                                         \
    {                                                                                       \
    public:                                                                                 \
        explicit CAllocator_##T(const char* pszName)                                        \
            : m_Pool(NULL, 0, 500, pszName)                                                 \
        {                                                                                   \
        }                                                                                   \
        virtual ~CAllocator_##T() {}                                  /* 0 */               \
                                                                                            \
        /* vf01: a state of the pool (sub_55B9A0, CChunkAllocatorST::Alloc). */             \
        virtual CAIState* Alloc()                                     /* 1 */               \
        {                                                                                   \
            return m_Pool.Alloc();                                                          \
        }                                                                                   \
        /* vf02: the state back to the pool (a NULL state is asserted). */                  \
        virtual void Free(CAIState* pState)                           /* 2 */               \
        {                                                                                   \
            m_Pool.Free(static_cast<T*>(pState));                                           \
        }                                                                                   \
                                                                                            \
    public:                                                                                 \
        CChunkAllocatorST<T>    m_Pool;         /* +04 */                                   \
    };

AI_STATE_ALLOCATOR(CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN)

C_ASSERT(sizeof(CAllocator_CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN) == 0x60);

// ---------------------------------------------------------------------------------------------
// CAIStateManager (vftable 0xAF9AB4, 0x14 bytes; the object 0xCE21F0, 0xD6A978 points to it)

class CAIStateManager : public CSingletonT<CAIStateManager>
{
public:
    // sub_55B250 (the dynamic initializer of the object): asserts that 0xD6A978 is free and
    // points it at the object.
    CAIStateManager();
    // CAIStateManager::dtor (0x55B300, deleting vf00 0x55B2E0): Release, then the vector;
    // 0xD6A978 becomes NULL.
    virtual ~CAIStateManager();                                                 // 0

    // sub_55B380 (__stdcall): the row map and the allocators (2 slots, the SHYTAN allocator in
    // slot 1); 1.
    int Initialize();
    // sub_55B420 (in a pushed DWORD): the row map, then the allocators are deleted.
    void Release();

    // sub_55B480 (manager in ebx; tactics, states, saved states pushed): every state the row
    // of the tactics names a custom state for is saved and replaced by one of the custom
    // state's allocator (bound to the tactics); 1.
    int InstallCustomStates(AI::CTactics* pTactics, AIStateVector* pStates,
                            AIStateVector* pSaved);
    // sub_55B5A0 (manager in ebx, tactics in eax; states, saved states pushed): the saved
    // states go back, the custom states to their allocators; 1.
    int RestoreStates(AI::CTactics* pTactics, AIStateVector* pStates, AIStateVector* pSaved);

    // sub_55B700 (__cdecl): the row map from the table.
    static void BuildCustomStateMap();
    // sub_55B7A0: the row map is emptied and deleted.
    static void ReleaseCustomStateMap();
    // sub_55B6A0 (TacticsID in eax): the row of the TacticsID, NULL without one.
    static const AI_CUSTOM_STATE_ROW* FindCustomStates(DWORD dwTacticsID);

public:
    std::vector<CAIStateAllocator*> m_vecAllocator;     // +04 by custom state ID - 16
};

C_ASSERT(sizeof(CAIStateManager) == 0x14);

// 0xCE21F0
extern CAIStateManager g_AIStateManager;

// 0xD6A978
#define g_pAIStateManager (CSingletonT<CAIStateManager>::ms_pInstance)

inline CAIStateManager* GetSingleton_CAIStateManager()
{
    if (!g_pAIStateManager)
        BSAssertFail();
    return g_pAIStateManager;
}
