#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/GObj.h"

class CGObjMobile;

struct GOBJ_MOVE_INFO
{
    BYTE    byType;         // +00 GOBJ_MOVE_*
    BYTE    bySpeedMode;    // +01 0 walk, 1 run (CGObjMobile slot 303)
    WORD    wRegionID;      // +02 the region of the destination (bit 15: dungeon)
    int     x;              // +04 the destination (whole units)
    int     y;              // +08
    int     z;              // +0C
    float   fAngle;         // +10 type 0: the direction in radians
    BYTE    byFlags;        // +14 type 0: bit 0 moving, 0x10 / 0x20 turning left / right
    BYTE    m_pad15[3];     // +15

    // sub_48BAD0 (slot 292, CGObjChar::vf377 and the skill / COS parts): type, the speed mode
    // when bSpeedMode, then for type 0 the flags and the angle (0 .. 360 degrees as 0 .. 65535),
    // else the region and the destination (DWORDs in a dungeon region, else WORDs).
    void Write(CMsg* pMsg, BOOL bSpeedMode) const;                          // 0x48BAD0
    // sub_48BC20 (slot 291, CGObjChar::vf377, sub_4D2200): the mirror of Write (the WORD
    // coordinates sign extended).
    void Read(CMsg* pMsg, BOOL bSpeedMode);                                 // 0x48BC20
    // sub_48BE00 (slot 293): type, speed mode, then as Write.
    void WriteToStream(CByteStream* pStream) const;                         // 0x48BE00
};

C_ASSERT(sizeof(GOBJ_MOVE_INFO) == 0x18);

// ---------------------------------------------------------------------------------------------
// CGObjMover (vftable 0xAE87C4, 0x10 bytes): the base of the movers. Slots 3 .. 10 are pure.

class CGObjMover
{
public:
    // sub_48BF70 (mover in eax): no owner, no move, not moving.
    CGObjMover()
    {
        m_pOwner = NULL;
        m_pMove = NULL;
        m_bMoving = 0;
    }
    // 0x48BFB0 (scalar deleting 0x48BF90)
    virtual ~CGObjMover() {}                                                // 0

    // CGObjMover::vf01 (0x48BFC0): the owner and its move (+0x154); TRUE.
    virtual BOOL SetOwner(CGObjMobile* pOwner);                             // 1
    // CGObjMover::vf02 (0x48BF60): the speed mode of the move is written back to the move.
    virtual void Refresh();                                                 // 2
    // The step of fElapsed seconds into pStep; TRUE while moving.
    virtual BOOL GetStep(float fElapsed, Vector3* pStep) = 0;                 // 3
    // A new move from a message; TRUE when it was taken.
    virtual BOOL Start(const GOBJ_MOVE_INFO* pInfo) = 0;                    // 4
    virtual void StopTurn(float fAngle) = 0;                                // 5
    virtual void Stop(float fAngle) = 0;                                    // 6
    virtual float GetAngle() = 0;                                           // 7
    virtual BOOL IsTurning() = 0;                                           // 8
    virtual BOOL HasArrived() = 0;                                          // 9
    virtual void Turn(float fElapsed) = 0;                                  // 10

    // sub_48BFE0 (mover in eax, mode in dl)
    void SetSpeedMode(BYTE byMode)
    {
        m_pMove->bySpeedMode = byMode;
    }

protected:
    // sub_48BFF0 (out in ecx, mover in edx, fElapsed pushed): the step along the direction of
    // the owner at its current speed, at most 160; X / Z below 0.01 become 0. Asserts when the
    // mover is not moving.
    void CalcStep(Vector3* pStep, float fElapsed);

public:
    CGObjMobile*        m_pOwner;           // +04
    GOBJ_MOVE_INFO*     m_pMove;            // +08 the move of the owner (+0x154)
    BOOL                m_bMoving;          // +0C 1 while moving (CGObjMobile slot 304)
};

C_ASSERT(sizeof(CGObjMover) == 0x10);

// ---------------------------------------------------------------------------------------------
// CGObjMoverByCmd (vftable 0xAE8764, 0x10 bytes): move type 0, a direction given by the client.

class CGObjMoverByCmd : public CGObjMover
{
public:
    // CGObjMoverByCmd::ctor (0x48B0B0, __stdcall)
    CGObjMoverByCmd() {}
    // sub_48B110 (deleting vf00 0x48B180)
    virtual ~CGObjMoverByCmd() {}                                           // 0

    // vf02 (0x48C0B0): Refresh, then the owner faces the angle of the move.
    virtual void Refresh();                                                 // 2
    // vf03 (0x48C1B0)
    virtual BOOL GetStep(float fElapsed, Vector3* pStep);                     // 3
    // vf04 (0x48C140): the move copied, the owner faces its angle; moving when flag bit 0.
    virtual BOOL Start(const GOBJ_MOVE_INFO* pInfo);                        // 4
    // vf05 (0x48C0E0): the owner faces the angle, the turn flags cleared.
    virtual void StopTurn(float fAngle);                                    // 5
    // vf06 (0x48C110): the move flags cleared, the owner faces the angle, not moving.
    virtual void Stop(float fAngle);                                        // 6
    // vf07 (0x48B160): the angle of the move.
    virtual float GetAngle();                                               // 7
    // vf08 (0x48B170): one of the turn flags (0xF0) is set.
    virtual BOOL IsTurning();                                               // 8
    virtual BOOL HasArrived() { return 0; }                                 // 9 (0x559C70)
    // vf10 (0x48C1E0): turns by pi per second (0x10 one way, 0x20 the other), 0 .. 2 pi.
    virtual void Turn(float fElapsed);                                      // 10
};

C_ASSERT(sizeof(CGObjMoverByCmd) == 0x10);

class CByteStream;

class CMsg;

// GObjMobile.cpp: CGObjMobile, the base of the objects that move (CGObjChar and its classes),
// and the readers / writers of its move. CGObjPC::PrepareWorldEntry (GameWorldExtern.h) is
// GetMoveAngle and is defined here too.

// ---------------------------------------------------------------------------------------------
// CGObjMobile (vftable 0xAE828C, 306 slots; CBase at +4 with vftable 0xAE8758): runtime class
// 0xADEBA4 ("CGObjMobile", size 0x178, no factory, base CGObj). Slots 213, 223, 224 and 294 stay
// pure. The movers are created by the constructor: by command at +0x14C, by destination at
// +0x150.

class CGObjMobile : public CGObj
{
    BS_DECLARE_RUNTIME_CLASS(CGObjMobile)               // CBase slot 0 (0x48B270)

public:
    // CGObjMobile::ctor (0x48B280, __stdcall)
    CGObjMobile();
    // sub_48B3C0 (CBase slot 1, the deleting destructor 0x48B3A0 / thunk 0x48BF30): the movers
    // are deleted.
    virtual ~CGObjMobile();

    // sub_48B450 (slot 0): CGObj::Reset, then the move (type 0, run) and the speeds.
    virtual void Reset();                                   // 0
    // CGObjMobile::vf124 (0x48B9D0): state 2 stops the move.
    virtual BYTE SetLifeState(BYTE byState, BYTE byArg2, float fTime); // 124
    // CGObjMobile::vf211 (0x48B8C0): CGObj::Update, then the step of the active mover.
    virtual void Update(float fElapsed);                    // 211
    // CGObjMobile::vf212 (0x48B4A0)
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212
    // CGObjMobile::vf214 (0x48B490)
    virtual void Release();                                 // 214
    // CGObjMobile::vf215 (0x48B4D0): the speeds of the reference object, a random direction,
    // run.
    virtual void PostInitialize();                          // 215
    // CGObjMobile::vf230 (0x48BA10): the direction, and the angle of a move by command.
    virtual void SetDirection(float fAngle);                // 230
    // CGObjMobile::vf231 (0x48B660): CGObj::MoveToPlace; a moving object stops (unless 2).
    virtual int MoveToPlace(GOBJ_PLACE place, BYTE byReason); // 231
    // CGObjMobile::vf291 (0x48B5D0): a byte from the message; 3 reads the move (with the speed
    // mode) and refreshes its mover.
    virtual BYTE ReadMoveState(CMsg* pMsg);                 // 291
    // CGObjMobile::vf292 (0x48B570): 2 / 3 write the position (+0xB4), then the byte; 3 the
    // move with the speed mode.
    virtual void WriteMoveState(CMsg* pMsg, BYTE byValue);  // 292
    // CGObjMobile::vf293 (0x48B630): CGObj::vf293, then the move.
    virtual void WriteStateToStream(CByteStream* pStream, int nMode); // 293

    // CGObjMobile::vf300 (0x48B730): both movers stop (by destination first) facing the angle;
    // the second argument is not used.
    virtual void StopMove(float fAngle, int nArg2);         // 300
    // CGObjMobile::vf301 (0x48B6E0): a new move for the mover of its type; 0 when the object is
    // not alive (slot 62 not 1).
    virtual BOOL StartMove(const GOBJ_MOVE_INFO* pInfo);    // 301
    // CGObjMobile::vf302 (0x48B770): the active mover stops turning.
    virtual void StopTurn(float fAngle);                    // 302
    // CGObjMobile::vf303 (0x48B7C0): the speed mode of the move and the current speed.
    virtual void SetSpeedMode(BYTE byMode);                 // 303
    // CGObjMobile::vf304 (0x48B880): the active mover moves.
    virtual BOOL IsMoving();                                // 304
    // CGObjMobile::vf305 (0x48B920): MoveToPlace (reason 0) to the position plus the step.
    virtual int MoveBy(const Vector3* pStep);                 // 305

    // sub_48B840 (object in esi): the angle of the active mover (asserted).
    float GetMoveAngle();
    // sub_48B810 (object in eax, mode in cl; CGObjChar::vf314): the current speed is the walk
    // (0) or the run (1) speed; another mode asserts.
    void SetCurrentSpeed(BYTE byMode);

public:
    CGObjMover*         m_apMover[2];       // +14C by command, by destination
    GOBJ_MOVE_INFO      m_Move;             // +154 the type picks the mover
    float               m_fWalkSpeed;       // +16C Speed1 of the reference object
    float               m_fRunSpeed;        // +170 Speed2 of the reference object
    float               m_fSpeed;           // +174 the current speed
};

C_ASSERT(FIELD_OFFSET(CGObjMobile, m_apMover) == 0x14C);

C_ASSERT(FIELD_OFFSET(CGObjMobile, m_Move) == 0x154);

C_ASSERT(FIELD_OFFSET(CGObjMobile, m_fWalkSpeed) == 0x16C);

C_ASSERT(FIELD_OFFSET(CGObjMobile, m_fSpeed) == 0x174);

C_ASSERT(sizeof(CGObjMobile) == 0x178);

// ---------------------------------------------------------------------------------------------
// The move in messages and streams

// GObjMover.cpp: the movement of a mobile object (CGObjMobile +0x154) and the two movers that
// drive it: by command (direction and turning, CGObjMoverByCmd) and by destination
// (CGObjMoverByDest). CGObjMobile owns one of each (+0x14C); the move type picks the active one.

// The move of a mobile object (CGObjMobile +0x154, 0x18 bytes). Messages carry it as: type, the
// speed mode (when asked for), then for type 0 the flags and the angle, else the destination.
enum
{
    GOBJ_MOVE_BY_CMD    = 0,    // a direction, the flags say moving / turning
    GOBJ_MOVE_BY_DEST   = 1,    // a destination in a region
    GOBJ_MOVE_NONE      = 0xFF  // asserted where a mover is needed
};
