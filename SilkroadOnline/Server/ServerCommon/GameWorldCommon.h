#pragma once

#include <windows.h>

#include "EngineCommon/EngineMath.h"             // Vector3
#include "NavMesh_new/RegionID.h"                // NavPlace

#include <vector>

class CMsg;
class CCharInstanceGameWorldData;

// The parameters of a game world layer (instance) the shard manager opens: read from the
// request of a game server (0x7C14) or of a schedule job, kept by the layer. The game server
// builds the same block for its trs_sm_gameworldjob.

// ---------------------------------------------------------------------------------------------
// sGameWorldCreateParam (44 bytes): ctor 0x41ada0, dtor 0x4170a0 (SR_GameServer: ctor
// sub_471410, dtor sub_46ED60)

struct sGameWorldCreateParam
{
    sGameWorldCreateParam();

    // sGameWorldCreateParam::CopyAssign (0x65ba00): the fields, then the vector when the source
    // has one. BUG(SM-102): an empty source vector leaves the old one in place.
    void CopyTo(sGameWorldCreateParam& dst) const;
    // sGameWorldCreateParam::ReadFromMsg (0x65d620) / WriteToMsg (0x65b120).
    void ReadFromMsg(CMsg* pMsg);
    void WriteToMsg(CMsg* pMsg) const;

    DWORD               m_dw0;                  // +0
    BYTE                m_b4;                   // +4   1
    DWORD               m_dw8;                  // +8
    BYTE                m_b12;                  // +C
    BYTE                m_b13;                  // +D
    DWORD               m_dwDuration;           // +10  ms until the layer closes
    DWORD               m_dwEmptyRemainTime;    // +14  ms an empty layer stays open
    BYTE                m_b24;                  // +18  not sent
    std::vector<DWORD>  m_vecParam;             // +1C
};

C_ASSERT(FIELD_OFFSET(sGameWorldCreateParam, m_vecParam) == 0x1C);
C_ASSERT(sizeof(sGameWorldCreateParam) == 0x2C);

// ---------------------------------------------------------------------------------------------
// GameWorldContext (0x24 bytes): the game world position of a user (SR_ShardManager, CUser) or of
// a game object (SR_GameServer, the base of its GameWorldContextEX). The game server's copies:
// scalar deleting destructor 0x488c00, Read 0x487e50, Write 0x487ef0.

struct GameWorldContext
{
public:
    // Inlined in the GameWorldContextEX constructors: world and layer 1, the rest 0.
    GameWorldContext();
    virtual ~GameWorldContext() {}                                      // 0

    // GameWorldContext::vf01 (0x42daa0): world and layer (one DWORD), region, position.
    virtual void Write(CMsg* pMsg) const;                               // 1
    // GameWorldContext::vf02 (0x42da00): the mirror of Write.
    virtual void Read(CMsg* pMsg);                                      // 2

    // GameWorldContext_SetFromCharPos (0x4292e0, SR_ShardManager only, ShardManager
    // ClientManagerWorld1.cpp): world, layer, region and position of the character's
    // _CharInstanceWorldData record, the layer's create time packed.
    void SetFromCharPos(const CCharInstanceGameWorldData* pPos);

public:
    WORD    m_wWorldID;         // +04
    WORD    m_wLayerID;         // +06
    // +08 .. +1F: the navigation place of the object (NavPlace; SR_GameServer reads it as the
    // GOBJ_PLACE +0x7C of CGObj). The named fields and m_Place name the same memory.
    union
    {
        struct
        {
            DWORD_PTR m_dw08;           // +08
            DWORD_PTR m_dw0C;           // +0C
            WORD    m_wRegionID;        // +10
            WORD    m_w12;              // +12
            union
            {
                Vector3 m_vPos;         // +14 (m_fX, m_fY, m_fZ name the same memory)
                struct
                {
                    float   m_fX;       // +14
                    float   m_fY;       // +18
                    float   m_fZ;       // +1C
                };
            };
        };
        NavPlace    m_Place;            // +08
    };
    DWORD   m_dwCreateTime;     // +20 packed create time of the layer
};

C_ASSERT(FIELD_OFFSET(GameWorldContext, m_wRegionID) == 0x10);
C_ASSERT(FIELD_OFFSET(GameWorldContext, m_Place) == 0x08);
C_ASSERT(FIELD_OFFSET(GameWorldContext, m_dwCreateTime) == 0x20);
C_ASSERT(sizeof(GameWorldContext) == 0x24);
