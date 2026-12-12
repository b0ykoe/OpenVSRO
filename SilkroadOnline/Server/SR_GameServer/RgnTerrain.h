#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "SR_GameServer/MsgBlockTerrain.h"
#include "SR_GameServer/Region.h"

// RgnTerrain.cpp: CRgnTerrain, a field region of 1920 x 1920 split into 6 x 6 terrain blocks
// (CMsgBlockTerrain, 320 x 320 each; the block ID keeps the z cell in the low WORD and the x
// cell in the high WORD). The regions around it sit in m_vecLinked by direction (0 .. 7, the
// steps of g_aRegionNeighborStep); the blocks at the edge link to the blocks of those regions.

// 0xC64090: the x / z steps of the eight directions (row by row from -1 / -1, the centre left
// out; the order of RegionID::GetNeighborIndex).
extern const int g_aRegionNeighborStep[8][2];

// ---------------------------------------------------------------------------------------------
// CRgnTerrain (vftable 0xAF8144, 19 slots, 0x158C bytes; runtime class 0xADE954, base CRegion)

class CRgnTerrain : public CRegion
{
    BS_DECLARE_RUNTIME_CLASS(CRgnTerrain)                                       // 0 (0x53A840)

public:
    // CRgnTerrain::ctor (0x53A850, the WORD +8 in cx): the blocks, enabled, type 0, eight
    // empty direction slots (sub_53B0A0 resize, then cleared).
    explicit CRgnTerrain(WORD wServerIndex);
    // sub_53A930 (deleting CRgnTerrain::vf01 0x53A910): the blocks, then CRegion's.
    virtual ~CRgnTerrain() {}                                                   // 1

    // CRgnTerrain::vf02 (0x53A9A0): CRegion's, then the blocks with the layer count (slot 18);
    // TRUE.
    virtual BOOL Initialize(const void* pRef, DWORD dwLayerCount);              // 2
    // 0x66B100: an empty function.
    virtual void vf05() {}                                                      // 5
    // CRgnTerrain::vf06 (0x53AD30): the block of the place (x / 320, z / 320); a place outside
    // the region is asserted and still gives the computed address.
    virtual CMsgBlock* FindBlock(GOBJ_PLACE place);                             // 6
    // CRgnTerrain::vf07 (0x53ADD0): the message to the players of the layer in every block.
    virtual int SendToLayer(WORD wLayerID, CMsg* pMsg);                         // 7
    // CRgnTerrain::vf08 (0x53AE20): the blocks of the 3 x 3 points around the place (fRadius
    // clamped to 1 .. 310 apart) in this region or the regions next to it, each new row / column
    // once, into *pOut; 3.
    virtual DWORD_PTR CollectBlocks(const DWORD* pdwWorldLayer, const GOBJ_PLACE* pPlace,
                                float fRadius, MsgBlockVector* pOut);           // 8
    // sub_538C10 (CRegion::CreateRefNPCs)
    virtual BOOL CreateNPCs(WORD wWorldLayer);                                  // 10
    // 0x5ECFD0: TRUE.
    virtual BOOL IsActive() { return TRUE; }                                    // 11
    // CRgnTerrain::vf12 (0x53A820): the block of the ID (z cell low WORD, x cell high WORD),
    // not checked.
    virtual CMsgBlock* GetBlock(UINT nIndex);                                   // 12
    // CRgnTerrain::vf14 (0x53AAB0): a terrain region (type 0 or 1) next to this one goes into
    // the slot of its direction (a taken slot is asserted); the slot count.
    virtual int LinkRegion(CRegion* pRegion);                                   // 14
    // CRgnTerrain::vf15 (0x53AA20): the regions of the ten linked reference regions in the
    // world / layer ("LINK_REGION ERROR" for a missing one in world 1).
    virtual DWORD_PTR LinkNeighbours(const WORD* pwWorldLayer);                     // 15
    // CRgnTerrain::vf16 (0x53AB90): each block links to the blocks of the eight cells around
    // it (in the regions next to this one at the edge).
    virtual void BuildBlocks();                                                 // 16
    // CRgnTerrain::vf17 (0x53ACF0): the difference lists of every block.
    virtual DWORD BuildBlockDiffs();                                            // 17
    // CRgnTerrain::vf18 (0x53A9D0): each block with this region, its ID and the layer count;
    // the last result.
    virtual BOOL InitializeBlocks(DWORD dwLayerCount);                          // 18

protected:
    // sub_53ACB0 (region in edi, direction in esi; 0 .. 8 asserted): the region in the
    // direction, this region for 8.
    CRegion* GetNeighbourRegion(int nDir);
    // sub_53AC20 (z cell in eax, -1 .. 6 each): the block of the cell in this region or the
    // region next to it; NULL without an enabled terrain region there.
    CMsgBlock* GetNeighbourBlock(int nZ, int nX);

public:
    CMsgBlockTerrain        m_aBlock[6][6];     // +2C [z cell][x cell]
};

C_ASSERT(FIELD_OFFSET(CRgnTerrain, m_aBlock) == 0x2C);

C_ASSERT(sizeof(CRgnTerrain) == 0x158C);

// RgnObject.cpp: CRgnObject, the region of a dungeon (a region ID with bit 15). Its navigation
// data (from the object 0xCC387C) has cells; each cell is a message block (CMsgBlockObject), the
// blocks of neighbour cells see each other and the cells at the border link to the terrain
// blocks of world 1.

// The cell table +0x30 of an object region (set by a later part): rows of 12-byte items.
struct RGN_CELL_ROW
{
    DWORD   dwCount;        // +00
    BYTE*   pItems;         // +04 12 bytes each
};

struct RGN_CELL_TABLE
{
    DWORD                       dw00;       // +00
    std::vector<RGN_CELL_ROW*>  vecRow;     // +04
};

// ---------------------------------------------------------------------------------------------
// CRgnObject (vftable 0xAF805C, 18 slots, 0x44 bytes; runtime class 0xADE97C, base CRegion)

class CRgnObject : public CRegion
{
    BS_DECLARE_RUNTIME_CLASS(CRgnObject)                                        // 0 (0x5383C0)

public:
    // CRgnObject::ctor (0x5383D0, region ID in si): type 2, enabled.
    explicit CRgnObject(WORD wRegionID);
    // sub_538470 (deleting CRgnObject::vf01 0x538450): +0x30 cleared, then the members.
    virtual ~CRgnObject();                                                      // 1

    // CRgnObject::vf02 (0x5384E0): CRegion's, the navigation data of the region ID (bit 15
    // asserted) and a block for each of its cells with the layer count; FALSE on a failure.
    virtual BOOL Initialize(const void* pRef, DWORD dwLayerCount);              // 2
    // 0x66B100: an empty function.
    virtual void vf05() {}                                                      // 5
    // CRgnObject::vf06 (0x538A00): the block of the place's navigation cell, NULL without one.
    virtual CMsgBlock* FindBlock(GOBJ_PLACE place);                             // 6
    // CRgnObject::vf07 (0x538A90): the message to the players of the layer in every block.
    virtual int SendToLayer(WORD wLayerID, CMsg* pMsg);                         // 7
    // CRgnObject::vf08 (0x538B30): the block of the place and the linked blocks of object
    // regions into *pOut.
    virtual DWORD_PTR CollectBlocks(const DWORD* pdwWorldLayer, const GOBJ_PLACE* pPlace,
                                float fRadius, MsgBlockVector* pOut);           // 8
    // sub_538C10 (CRegion::CreateRefNPCs)
    virtual BOOL CreateNPCs(WORD wWorldLayer);                                  // 10
    // 0x5ECFD0: TRUE.
    virtual BOOL IsActive() { return TRUE; }                                    // 11
    // CRgnObject::vf12 (0x5382D0): the block of the index, NULL out of range.
    virtual CMsgBlock* GetBlock(UINT nIndex);                                   // 12
    // CRgnObject::vf13 (0x538BE0, sub_5381C0): item nColumn of row nRow of the cell table; a
    // missing table, row or item is asserted (NULL).
    virtual void* GetCellData(UINT nRow, UINT nColumn);                         // 13
    // CRgnObject::vf14 (0x538330): a new region joins the list; for a known one its type (2 or
    // more is asserted).
    virtual int LinkRegion(CRegion* pRegion);                                   // 14
    // CRgnObject::vf15 (0x5385C0): the regions of the linked cells of the world / layer (a
    // missing one is asserted in world 1).
    virtual DWORD_PTR LinkNeighbours(const WORD* pwWorldLayer);                     // 15
    // CRgnObject::vf16 (0x538670): the blocks of neighbour cells link; the linked cells link to
    // the terrain block of their place in world 1, layer 1.
    virtual void BuildBlocks();                                                 // 16
    // CRgnObject::vf17 (0x538990): the difference lists of every block.
    virtual DWORD BuildBlockDiffs();                                            // 17

public:
    void*                           m_pNav;         // +2C the navigation data of the region
    RGN_CELL_TABLE*                 m_pCellTable;   // +30
    std::vector<CMsgBlockObject>    m_vecBlock;     // +34 one per cell (sub_538EE0 resize)
};

C_ASSERT(FIELD_OFFSET(CRgnObject, m_pNav) == 0x2C);

C_ASSERT(FIELD_OFFSET(CRgnObject, m_vecBlock) == 0x34);

C_ASSERT(sizeof(CRgnObject) == 0x44);

// ---------------------------------------------------------------------------------------------
// The navigation data of an object region (m_pNav) is the IDungeon part (+0x14) of its dungeon
// mesh: slot 1 (+4) the cell count, slot 5 (+0x14) the neighbour cells, slot 8 (+0x20) the cell
// links to another region, slot 9 (+0x24) that link (+0 the region ID, +8 / +C / +10 the
// position; NULL without). LINKGAP pass 3: the NavRegion_* placeholders are these members.

// RgnProxyTerrain.cpp: CRgnProxyTerrain, the stand-in of a terrain region (type 1): no blocks,
// disabled (m_dw0C 0), only objects that allow it (CGObj slot 221) may enter. CWorldMap::
// CreateRegion builds one for type 1; CWorldMap::LoadRegions only asks for types 0 and 2.

// ---------------------------------------------------------------------------------------------
// CRgnProxyTerrain (vftable 0xAF80BC, 20 slots, 0x2C bytes; runtime class 0xADE968, base
// CRegion)

class CRgnProxyTerrain : public CRegion
{
    BS_DECLARE_RUNTIME_CLASS(CRgnProxyTerrain)                                  // 0 (0x53A700)

public:
    // CRgnProxyTerrain::ctor (0x53A710, the WORD +8 in si): disabled, type 1.
    explicit CRgnProxyTerrain(WORD wServerIndex);
    // sub_53A790 (deleting CRgnProxyTerrain::vf01 0x53A770): CRegion's.
    virtual ~CRgnProxyTerrain() {}                                              // 1

    // CRgnProxyTerrain::vf03 (0x53A7E0): CRegion's, then the object's slot 221.
    virtual BOOL CanEnter(CGObj* pObj, CRegion* pOldRegion);                    // 3
    // 0x9BF500 (an empty function, retn 4): eax stays what the caller loaded (0 here).
    virtual int Activate(const WORD* /*pwWorldLayer*/) { return 0; }            // 4
    // 0x66B100: an empty function.
    virtual void vf05() {}                                                      // 5
    // CRgnProxyTerrain::vf06 (0x53A810): no blocks.
    virtual CMsgBlock* FindBlock(GOBJ_PLACE /*place*/) { return NULL; }         // 6
    // 0x9371F0 (an empty function, retn 8): 0 here.
    virtual int SendToLayer(WORD /*wLayerID*/, CMsg* /*pMsg*/) { return 0; }    // 7
    // 0x559C70: 0.
    virtual BOOL IsActive() { return FALSE; }                                   // 11
    // 0x9BF500 (empty, retn 4): 0 here.
    virtual int LinkRegion(CRegion* /*pRegion*/) { return 0; }                  // 14
    // 0x9BF500 (empty, retn 4): 0 here.
    virtual DWORD_PTR LinkNeighbours(const WORD* /*pwWorldLayer*/) { return 0; }    // 15
    // 0x66B100: an empty function.
    virtual void BuildBlocks() {}                                               // 16
    // 0x66B100 (empty, retn): 0 here.
    virtual DWORD BuildBlockDiffs() { return 0; }                               // 17
    // 0x9BF500 (empty, retn 4): a slot of the proxy's own (one argument; no caller known).
    virtual void vf18(DWORD /*dwArg*/) {}                                       // 18
    // 0x66B100: a slot of the proxy's own (no argument; no caller known).
    virtual void vf19() {}                                                      // 19
};

C_ASSERT(sizeof(CRgnProxyTerrain) == 0x2C);
