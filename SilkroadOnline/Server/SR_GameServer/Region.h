#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSLib/thread/ServiceObject.h"         // CBase, BS_DECLARE_RUNTIME_CLASS
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE
#include "SR_GameServer/MsgBlockTerrain.h"                // MsgBlockVector

class CMsg;
class CGObj;

struct RefRegionRow;

// Region.cpp: CRegion, the base of the regions of a world map (CRgnObject: a region of a dungeon
// with navigation cells, CRgnTerrain / CRgnProxyTerrain: terrain). A region keeps its objects in
// message blocks (MsgBlock.h) and links to the regions next to it. The wrappers of the region
// slots used by the earlier parts (CMap::FindRegion's void* regions) are at the end.

// ---------------------------------------------------------------------------------------------
// CRegion (vftable 0xAF8004, 18 slots, 0x2C bytes; runtime class 0xADE990 without a base)

class CRegion : public CBase
{
    BS_DECLARE_RUNTIME_CLASS(CRegion)                                           // 0 (0x537FF0)

public:
    // CRegion::ctor (0x537EE0, region ID in si)
    explicit CRegion(WORD wRegionID);
    // CRegion::dtor (0x537F80, deleting CRegion::vf01 0x537F60): the members.
    virtual ~CRegion() {}                                                       // 1

    // CRegion::vf02 (0x538000): the reference region; TRUE.
    virtual BOOL Initialize(const void* pRef, DWORD dwLayerCount);              // 2
    // CRegion::vf03 (0x538010): the DWORD +0xC is set.
    virtual BOOL CanEnter(CGObj* pObj, CRegion* pOldRegion);                    // 3
    // CRegion::vf04 (0x538080): the reference region is asserted; slots 15 and 16.
    virtual int Activate(const WORD* pwWorldLayer);                             // 4
    virtual void vf05() = 0;                                                    // 5
    // The block of the place, NULL without one.
    virtual CMsgBlock* FindBlock(GOBJ_PLACE place) = 0;                         // 6
    // The message to the players of the layer (0xFFFF: the layers from 1) in the blocks.
    virtual int SendToLayer(WORD wLayerID, CMsg* pMsg) = 0;                     // 7
    // 0x92F270 (an empty function): no blocks.
    virtual DWORD_PTR CollectBlocks(const DWORD* pdwWorldLayer, const GOBJ_PLACE* pPlace,
                                float fRadius, MsgBlockVector* pOut);           // 8
    // CRegion::vf09 (0x538020): the time of the region (+0x28) to the players of its layers
    // from 1 (0x3809); the result of the release.
    virtual LONG SetTime(const WORD* pwTime);                                   // 9
    // 0x537ED0: no NPCs, 0.
    virtual BOOL CreateNPCs(WORD wWorldLayer);                                  // 10
    virtual BOOL IsActive() = 0;                                                // 11
    // 0x537ED0: no blocks, NULL.
    virtual CMsgBlock* GetBlock(UINT nIndex);                                   // 12
    // 0x559000: NULL.
    virtual void* GetCellData(UINT nRow, UINT nColumn);                         // 13
    // Links the region next to this one.
    virtual int LinkRegion(CRegion* pRegion) = 0;                               // 14
    // Links the regions next to the blocks.
    virtual DWORD_PTR LinkNeighbours(const WORD* pwWorldLayer) = 0;                 // 15
    // Links the blocks to each other and to the terrain.
    virtual void BuildBlocks() = 0;                                             // 16
    // The difference lists of the blocks.
    virtual DWORD BuildBlockDiffs() = 0;                                        // 17

    // sub_5380B0: the player count of the layer (the WORD +2 of dwWorldLayer) in the block of
    // the place, 0 without a block.
    int GetLayerPCCountAt(DWORD dwWorldLayer, GOBJ_PLACE place);
    // sub_538100: the player count of the object's layer in the block of the place, 0 without
    // a block.
    int GetObjLayerPCCountAt(CGObj* pObj, GOBJ_PLACE place);

protected:
    // sub_538C10 (CRgnObject::vf10, CRgnTerrain::vf10): an NPC for each spawn entry of the
    // reference region (the record of instance table 27 with the entry's ID), entered into the
    // world at the position of its reference object; FALSE at the first failure (the failed
    // NPC is removed from the game).
    BOOL CreateRefNPCs(WORD wWorldLayer);

public:
    int                     m_nType;        // +04 -1; 0 terrain, 2 object (CRgnObject)
    WORD                    m_wRegionID;    // +08
    WORD                    m_w0A;          // +0A
    DWORD                   m_dw0C;         // +0C slot 3 (1 for CRgnObject)
    const RefRegionRow*     m_pRef;         // +10 the reference region
    DWORD                   m_dw14;         // +14
    std::vector<CRegion*>   m_vecLinked;    // +18 the regions next to this one (slot 14)
    WORD                    m_wTime;        // +28 slot 9
    WORD                    m_w2A;          // +2A

public:
    // Former free functions (R4b, CRegion placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. (The region ID helpers
    // of this pass are static members of RegionID, NavMesh_new\RegionID.h.)
    // sub_530180 (region in esi): TRUE when the DWORD +4 of the region is 0 or 1 (-1 asserted).
    BOOL IsState4ZeroOrOne() const;                         // 0x530180
    WORD GetBodyID() const;                                 // rewrite helper
    void SetOnline(BOOL bOnline);                           // rewrite helper
    // The region slots 7 (+0x1C: CRegion::SendToLayer, layer 1, the 0x3027 message), 8 (+0x20:
    // CRegion::CollectBlocks, the blocks around the place).
    void WriteTime(int nOne, CMsg* pMsg);                   // rewrite helper
};

C_ASSERT(FIELD_OFFSET(CRegion, m_nType) == 0x04);
C_ASSERT(FIELD_OFFSET(CRegion, m_pRef) == 0x10);
C_ASSERT(FIELD_OFFSET(CRegion, m_vecLinked) == 0x18);
C_ASSERT(FIELD_OFFSET(CRegion, m_wTime) == 0x28);
C_ASSERT(sizeof(CRegion) == 0x2C);
