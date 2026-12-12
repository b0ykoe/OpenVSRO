#pragma once

#include <windows.h>

#include "EngineCommon/EngineMath.h"

// RegionID.h: the region of a position, a position in a region and the place of an object on
// the navigation mesh. Shared code: no server headers. The names are ours (the binary has none).

// A region (0x02): the X index in the low byte, the Z index in the high byte; bit 15 marks a
// dungeon region (its positions are not split into 1920-unit cells, see REGION_SIZE).
struct RegionID
{
    WORD    wID;            // +0

    BYTE X() const          { return (BYTE)wID; }
    BYTE Z() const          { return (BYTE)(wID >> 8); }
    bool IsDungeon() const  { return (short)wID < 0; }

    // The region ID arithmetic of SR_GameServer (defined in RegionID.cpp; in the binary they are
    // linked in the GObjRelationMgr.cpp range; the regions are passed as WORD pointers, as the
    // binary does). Shared knowledge of the
    // region packing: no server types.
    // sub_430900 (dx in edi, dz in esi; each -1 .. 1, asserted): the neighbour index 0 .. 7 of the
    // step (row by row from -1 / -1, the centre left out), 8 for 0 / 0.
    static int GetNeighborIndex(int nDX, int nDZ);          // 0x430900
    // sub_430AD0 (out in eax, pFrom in edi, pTo in esi): the X / Z offset from pFrom in
    // *pFromRegion to pTo in *pToRegion (Y 0); REGION_FAR_DISTANCE three times when only one of
    // them is a dungeon.
    // 0x430AD0
    static void GetOffsetXZ(Vector3* pOut, const Vector3* pFrom, const Vector3* pTo,
                            const WORD* pFromRegion, const WORD* pToRegion);
    // sub_430BA0 (out in eax, pTo in ecx, pFrom in esi): the same with the Y offset.
    // 0x430BA0
    static void GetOffset(Vector3* pOut, const Vector3* pTo, const Vector3* pFrom,
                          const WORD* pFromRegion, const WORD* pToRegion);
    // sub_430C70 (pFromRegion in ebx, pToRegion in edi, out in esi): the X / Z index difference of
    // two field regions (pOut: two floats X, Z); REGION_FAR_DISTANCE twice when either is a dungeon.
    // 0x430C70
    static void GetIndexOffset(const WORD* pFromRegion, const WORD* pToRegion, float* pOut);
    // sub_430CE0 (edi, esi): TRUE for two dungeon regions and for field regions at most one index
    // apart on both axes; FALSE when only one is a dungeon.
    static BOOL IsNear(const WORD* pRegion1, const WORD* pRegion2); // 0x430CE0
    // sub_430D40 (out in eax, pTo in ecx, pFrom in esi): RegionID::GetOffset that asserts (and leaves
    // pOut as it is) when only one of the regions is a dungeon.
    // 0x430D40
    static void GetOffsetChecked(Vector3* pOut, const Vector3* pTo, const Vector3* pFrom,
                                 const WORD* pFromRegion, const WORD* pToRegion);
    // sub_430E10 (position in ecx, region in edx): moves a field position that left its region back
    // into 0 .. 1920 on X and Z, stepping the region indexes (dungeon regions stay as they are).
    static void Normalize(Vector3* pPos, WORD* pRegion);    // 0x430E10
};

C_ASSERT(sizeof(RegionID) == 0x02);

// A position in a region (0x10): the town points (0xADEC00), teleport and spot points.
struct RegionPos
{
    RegionID    region;     // +0
    WORD        w02;        // +2
    Vector3     pos;        // +4
};

C_ASSERT(sizeof(RegionPos) == 0x10);

// The place of an object on the navigation mesh (0x18): the cell, the mesh object and the
// position in its region. CRegionManagerBody / CRTNavMesh resolve and move it; SR_GameServer
// keeps it in every object (GOBJ_PLACE, +0x7C of CGObj).
//
// region / wRegionID and pos / x, y, z name the same memory: the older code reads the WORD and
// the three floats directly, the newer code takes the typed members.
struct NavPlace
{
    DWORD_PTR   dw00;           // +00 the navigation cell (0 when none)
    DWORD_PTR   dw04;           // +04 the mesh object of a field place (its +0xB0 the mesh)
    union
    {
        RegionID    region; // +08
        WORD        wRegionID;
    };
    WORD    w0A;            // +0A
    union
    {
        Vector3     pos;    // +0C
        struct
        {
            float   x;      // +0C
            float   y;      // +10
            float   z;      // +14
        };
    };

    // sub_99FFB0 (__thiscall; defined in NavMesh_new\RTNavMeshTerrain.cpp, its obj in the
    // binary): one step of the region when x or z left 0 .. 1920 (below 0: index - 1 and
    // + 1920; 1920 or more: index + 1 and - 1920; each axis once); TRUE when it stepped.
    BOOL StepRegion();
};

C_ASSERT(sizeof(NavPlace) == 0x18);
