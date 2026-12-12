#pragma once
#include <winsock2.h>
#include <windows.h>
#include <map>
#include <utility>
#include <vector>
#include "BSLib/StdextHash.h"
#include "SR_GameServer/ServiceCondition.h"
#include "ServerCommon/ShopApp.h"               // CShopAppGroup, CShopApp
#include "BSLib/SingletonT.h"

class CGObjPC;
struct RefShopGroup;

// ---------------------------------------------------------------------------------------------
// CShopAppFactory (vftable 0xB02A08, 3 slots, 0x10 bytes): the shop groups of the game (one per
// _RefShopGroup row with an NPC, made by CGObjNPCNPC::InitShop) by the WORD group ID. The game
// server derives CGShopFactory (vftable 0xB02A40; the CSingletonT<CGShopFactory> step of its
// constructor sets g_pShopFactory 0xD6A9E4, GameExtern.h), whose slot 1 makes CGShopAppGroup
// objects (the static object 0xD15604). Chunk 79 declared the class (former item mall
// placeholder CSilkmall of g_pSilkmall with SILKMALL_VIEW).

class CShopAppFactory
{
public:
    typedef std::map<DWORD, CShopAppGroup*> ShopAppGroupMap;

    // sub_6169A0 (inlined in the dynamic initializer of the static CGShopFactory): the
    // vftable and the map.
    CShopAppFactory();
    // sub_616A00 (deleting slot 0 0x616B70, shared body): the vftable, ReleaseGroups, then the
    // map.
    virtual ~CShopAppFactory();                             // 0
    // CShopAppFactory::vf01 (0x616A60): a new CShopAppGroup (operator new 0x30, sub_616800),
    // NULL when operator new fails.
    virtual CShopAppGroup* CreateShopAppGroup();                            // 1
    // CShopAppFactory::vf02 (0x616AC0, both classes): every group is deleted (its deleting
    // slot 1), then the map is emptied.
    virtual void ReleaseGroups();                                           // 2

    // sub_411B30 (factory in ebx; InitializeGame "Silkmall is successfully initialized"): a
    // group per _RefShopGroup row of the reference data (+0x170) whose RefNPCID is 0; the
    // build stops (after an assert) at the first group that cannot be made.
    void Build();                                                           // 0x411B30
    // sub_411BC0 (factory in eax): asserts when the group ID is there (and goes on); a new
    // group (slot 1) built from the row and its shops loaded, then it joins the map (an
    // existing ID keeps its group). NULL when slot 1 fails.
    CShopAppGroup* AddGroup(const RefShopGroup* pRef);                      // 0x411BC0
    // 0x411C60 (factory in ecx, ID in eax; the map find whose code CGameWorldMgr::FindWorld
    // shares): the group of the ID, NULL without one.
    CShopAppGroup* FindGroup(WORD wGroupID)
    {
        ShopAppGroupMap::iterator it = m_mapGroup.find(wGroupID);
        if (it == m_mapGroup.end())
            return NULL;
        return it->second;
    }
    // sub_619C10 (__thiscall, RefObjID pushed): the group whose NPC has the RefObjID
    // (CGShopAppGroup::GetNPCRefObjID), NULL without one or for 0.
    CShopAppGroup* FindGroupByNPC(DWORD dwRefObjID);                        // 0x619C10
    // sub_523740 (group ID in ax, factory in ecx, index pushed; GObjPC_StorageManipulator.cpp):
    // the shop application of the group and the index, NULL without either.
    CShopApp* FindShopApp(WORD wGroupID, BYTE byIndex);                     // 0x523740

public:
    ShopAppGroupMap     m_mapGroup;     // +04 by the _RefShopGroup ID
};

C_ASSERT(sizeof(CShopAppFactory) == 0x10);

// CGShopFactory (vftable 0xB02A40; slot 0 0x619B90, slot 2 the base's).
class CGShopFactory : public CShopAppFactory,
                      public CSingletonT<CGShopFactory>
{
public:
    // sub_619B10 (the dynamic initializer of the static object 0xD15604): the base, then
    // g_pShopFactory (asserted NULL before).
    CGShopFactory();
    // sub_619BB0 (deleting slot 0 0x619B90): g_pShopFactory = NULL (the CSingletonT step),
    // then the base (sub_616A00).
    virtual ~CGShopFactory();                                               // 0
    // CGShopFactory::vf01 (0x616D10): a new CGShopAppGroup (operator new 0x34), NULL when
    // operator new fails.
    virtual CShopAppGroup* CreateShopAppGroup();                            // 1
};

// VC++ 2005 layout: C_ASSERT(sizeof(CGShopFactory) == 0x14);   // the CSingletonT base at +11

// SCNothing (vftable 0xB02A50): no condition.
struct SCNothing : public SCGShopFiber
{
public:
    // Slot 0 is the shared "return 1" (ReturnConst_1_4, 0x677A00).
    virtual BOOL IsValid(const SC_CONDITION_HEAD* /*pCond*/) { return TRUE; } // 0
    // SCNothing::vf01 (0x61BA30): 2 (mov ax, 2; the upper bits of eax are not set).
    virtual WORD Check(const SC_CONDITION_HEAD* pCond, CGObjPC** ppPC);     // 1
};

// SCUserLevelLimit (vftable 0xB02A5C, code 'USLV'): the level of the player between the
// parameters [0] and [1].
struct SCUserLevelLimit : public SCGShopFiber
{
public:
    // SCUserLevelLimit::vf00 (0x61BA40): Param[0] <= Param[1] (signed); asserted otherwise.
    virtual BOOL IsValid(const SC_CONDITION_HEAD* pCond);                   // 0
    // SCUserLevelLimit::vf01 (0x61BA70): the player pointer, the player and the row are
    // asserted (and used); 1 when the level (slot 73) lies in [Param[0], Param[1]], else 2.
    virtual WORD Check(const SC_CONDITION_HEAD* pCond, CGObjPC** ppPC);     // 1
};

// SCGuildLevelLimit (vftable 0xB02A68, code 'GDLV'): the level of the player's guild between
// the parameters [0] and [1].
struct SCGuildLevelLimit : public SCGShopFiber
{
public:
    // SCGuildLevelLimit::vf00 (0x61BAD0): Param[0] <= Param[1] <= 5 (signed); else asserted, 0.
    virtual BOOL IsValid(const SC_CONDITION_HEAD* pCond);                   // 0
    // SCGuildLevelLimit::vf01 (0x61BB00): like SCUserLevelLimit with the level of the guild
    // (Guild_GetLevel 0x5D0E80); 2 without a guild.
    virtual WORD Check(const SC_CONDITION_HEAD* pCond, CGObjPC** ppPC);     // 1
};

// sub_61B9F0 (set in eax, ID pushed; CGShop::SellItem): the ID is in the special item set
// (RefObjItem_GetSpecialItemIDSet, the quest / event items).
BOOL SpecialItemSet_Contains(const stdext::hash_set<int>& setID, int nID);
