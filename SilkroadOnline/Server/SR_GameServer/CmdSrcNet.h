#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/StdextHash.h"
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSLib/Que.h"
#include "ServerCommon/GMLevelManager.h"
#include "SR_GameServer/GameSingleton.h"
#include "BSLib/SingletonT.h"

class CMsg;
class CGObjChar;

// The command sources of the game objects: the packets for a character are queued at its
// source and handled in the game world pass. CCmdSrcNet is the source of a player (the packets
// of its client, found by JID through CCmdDispatcher); AI::CTactics (the monsters) derives from
// CCmdSource too.

// The base (0x24 bytes). Slots 3, 5, 6, 8 .. 10 are pure here.
class CCmdSource
{
public:
    // sub_40A960
    CCmdSource()
    {
        m_pOwner = NULL;
    }
    // sub_40A9E0 (deleting destructor vf00 0x40a9c0): asserts when commands are still queued.
    virtual ~CCmdSource();                                                  // 0

    // vf01 (0x40b720): queues the command; FALSE when the queue is full.
    virtual BOOL PushCmd(CMsg* pMsg);                                       // 1
    // vf02 (0x40a940)
    virtual void SetOwner(CGObjChar* pOwner)                                // 2
    {
        m_pOwner = pOwner;
    }
    // One stack argument (both kinds: nullsub_4 0x9BF500, retn 4).
    virtual void Slot03(DWORD dwArg) = 0;                                   // 3
    // vf04 (0x40aa50): every queued command to the owner (slot 358), then released (slot 6).
    virtual void ProcessCmds();                                             // 4
    // A message for a command of the source / its release.
    virtual CMsg* AllocCmdMsg(WORD wOpcode) = 0;                            // 5
    virtual LONG ReleaseCmdMsg(CMsg* pMsg) = 0;                             // 6
    // An event for the source with two DWORD parameters whose meaning depends on the event
    // (pointers for some: 0x10 the ended automatic command and its result, 0x11 the pickup
    // pushed; numbers for others: 0x0F (0, 0), 4 (-1, 0), 0x1C a DWORD of a packet). The base
    // and CCmdSrcNet answer 0 (ReturnConst_0 0x4A66C0, retn 0Ch); AI::CTactics::vf07 (0x53FDD0)
    // passes it on to slot 5 of its AI state (CAIState::vf05 0x558BB0 switches on the event);
    // some callers test the result (0x4D2200 cmp 1, 0x5830B0 test).
    virtual int OnEvent(int nEvent, DWORD_PTR dwParam1, DWORD dwParam2)         // 7
    {
        return 0;
    }
    // Gives the source up (CCmdSrcNet deletes itself, AI::CTactics reserves its deletion).
    virtual void Destroy() = 0;                                             // 8
    // An ID of the source (AI::CTactics::vf09 0x53D840: the tactics ID; CCmdSrcNet: 0,
    // ReturnConst_0_6 0x559C70).
    virtual DWORD Slot09() = 0;                                             // 9
    virtual BOOL Register() = 0;                                            // 10
    // vf11 (0x40a950): the base only handles what is queued (the result of slot 4 is left in
    // eax: 0, the last failed pop).
    virtual BOOL Unregister()                                               // 11
    {
        ProcessCmds();
        return FALSE;
    }

public:
    CGObjChar*      m_pOwner;               // +04
    CQue<CMsg*>      m_CmdQue;               // +08 (sub_40AAD0 / sub_40AF80, CQue_CMsg)

public:
    // Former free functions (R4b, CCmdSource placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // AITacticsState.cpp: sub_540100 (tactics in eax): the ID of the current AI state of the
    // command source (an AI::CTactics).
    WORD GetKind();                                         // 0x540100
    DWORD GetAIFlags();                                     // rewrite helper
};

C_ASSERT(sizeof(CQue<CMsg*>) == 0x1C);
C_ASSERT(sizeof(CCmdSource) == 0x24);

// The login data of a player as the lobby holds it (LobbyEntry + 0x0C .. 0x138, GS8), copied
// into its command source (0x12C bytes). Only the members the code of this part touches have
// names.
#pragma pack(push, 1)
struct GAME_USER_EXTRA
{
    BYTE    bSet;                           // +00
    DWORD   adwValue[4];                    // +01
};

struct GAME_USER_INFO
{
    // Inlined in CCmdSrcNet's constructor and destructor.
    void Clear()
    {
        dw04 = 0;
        dwJID = 0;
        w08 = 0;
        dwClientID = 0;
        dwAgentServerSession = 0;
        bySecLevel = 0;
        by14 = 0;
        by16 = 0;
        dw18 = 0;
    }

    DWORD           dwJID;                  // +00
    DWORD           dw04;                   // +04
    WORD            w08;                    // +08
    BYTE            ab0A[2];                // +0A
    DWORD           dwAgentServerSession;   // +0C the cord to the client's agent server (set by the lobby)
    DWORD           dwClientID;             // +10 the client's session on that agent (from the packet)
    BYTE            by14;                   // +14
    BYTE            bySecLevel;             // +15 looked up by CGMLevelManager
    BYTE            by16;                   // +16
    BYTE            ab17[1];                // +17
    DWORD           dw18;                   // +18
    GAME_USER_EXTRA aExtra[2];              // +1C kinds 3 and 4
    BYTE            ab3E[0x12C - 0x3E];     // +3E
    void Read(CMsg* pMsg);  // 0x439190
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(GAME_USER_INFO, dwAgentServerSession) == 0x0C);
C_ASSERT(FIELD_OFFSET(GAME_USER_INFO, dwClientID) == 0x10);
C_ASSERT(FIELD_OFFSET(GAME_USER_INFO, bySecLevel) == 0x15);
C_ASSERT(FIELD_OFFSET(GAME_USER_INFO, aExtra) == 0x1C);
C_ASSERT(sizeof(GAME_USER_INFO) == 0x12C);

// The command source of a player (0x154 bytes, made by the lobby, sub_437780).
class CCmdSrcNet : public CCmdSource
{
public:
    // CCmdSrcNet::ctor (0x40b3b0)
    CCmdSrcNet();
    // sub_40B470 (vf00 0x40b450): handles what is queued and unregisters the JID.
    virtual ~CCmdSrcNet();                                                  // 0

    // nullsub_4 (0x9BF500)
    virtual void Slot03(DWORD /*dwArg*/) {}                                 // 3

    // vf05 (0x40b750): a message of the network engine with the opcode.
    virtual CMsg* AllocCmdMsg(WORD wOpcode);                                // 5
    // vf06 (0x40b770)
    virtual LONG ReleaseCmdMsg(CMsg* pMsg);                                 // 6
    // vf08 (0x40b510): deletes the source.
    virtual void Destroy();                                                 // 8
    // ReturnConst_0_6 (0x559C70)
    virtual DWORD Slot09()                                                  // 9
    {
        return 0;
    }
    // vf10 (0x40b6c0): the source of the JID at the dispatcher (FALSE when the JID has one).
    virtual BOOL Register();                                                // 10
    // vf11 (0x40b6f0): TRUE when the dispatcher had a source for the JID.
    virtual BOOL Unregister();                                              // 11

    // sub_40B680: the owner (asserts unless it is a player) and the login data; TRUE.
    BOOL Init(CGObjChar* pOwner, const GAME_USER_INFO* pInfo);
    // sub_40B7F0 / sub_40B840 / sub_40B870: the extra values of kind 3 or 4 (only kinds above
    // 4 assert).
    void SetExtra(BYTE byKind, const DWORD* pValue);
    void ClearExtra(BYTE byKind);
    BOOL GetExtra(BYTE byKind, DWORD* pValue);
    // sub_40B790 (CGObjPC::vf335) / sub_40B7C0 (CGObjPC::vf397): the GM checks of the security
    // level.
    BOOL IsGMByLevel();
    BOOL HasGMPermission(WORD wCommand);

public:
    DWORD           m_dwCreateTick;         // +24
    GAME_USER_INFO  m_Info;                 // +28
};

C_ASSERT(FIELD_OFFSET(CCmdSrcNet, m_Info) == 0x28);
C_ASSERT(sizeof(CCmdSrcNet) == 0x154);

class CCmdDispatcher;

// 0xD6A8E0
#define g_pCmdDispatcher (CSingletonT<CCmdDispatcher>::ms_pInstance)

typedef stdext::hash_map<DWORD, CCmdSrcNet*> CmdSrcNetMap;

// The command sources of the players by JID (a member of CGame, 0x2C bytes).
class CCmdDispatcher : public CSingletonT<CCmdDispatcher>
{
public:
    // CCmdDispatcher::ctor (0x409bd0) / sub_409C70 (vf00 0x409c50)
    CCmdDispatcher() {}
    virtual ~CCmdDispatcher() {}                                            // 0

    // sub_409CD0 (sub_414260): a client packet with the JID as its last DWORD goes to the
    // queue of the player's source (one more reference); the rest of the packet is skipped
    // when there is none or its queue is full.
    void Dispatch(CMsg* pMsg);

    // sub_409E20: the source of the JID, NULL when there is none.
    CCmdSrcNet* Find(DWORD dwJID);
    // sub_40B360: FALSE when the JID already has a source.
    BOOL Add(DWORD dwJID, CCmdSrcNet* pSource);
    // sub_40BAF0: the source taken out, NULL when there was none.
    CCmdSrcNet* Remove(DWORD dwJID);

public:
    CmdSrcNetMap    m_mapSource;            // +04
};

C_ASSERT(sizeof(CmdSrcNetMap) == 0x28);
C_ASSERT(sizeof(CCmdDispatcher) == 0x2C);

// sub_40BAD0
inline CCmdDispatcher* GetSingleton_CCmdDispatcher()
{
    return GameSingleton_Get(g_pCmdDispatcher);
}

// The opcode lists of the four filter kinds (0x18 bytes each, the static map 0xCC3F60 by kind
// filled by the dynamic initializer 0x40b520): kind 1 lets everything pass but the listed
// opcodes, kinds 0, 2 and 3 only the listed ones.
struct COpcodeFilter
{
    typedef BOOL (COpcodeFilter::*PFN_CHECK)(WORD wOpcode);

    // Inlined in 0x40b520: +0 is not initialised.
    explicit COpcodeFilter(PFN_CHECK pfnCheck) : m_pfnCheck(pfnCheck) {}

    // sub_40AFE0: adds the opcode unless it is listed.
    void Add(WORD wOpcode);
    // sub_40B030: FALSE for a listed opcode.
    BOOL IsNotListed(WORD wOpcode);
    // sub_40B090: TRUE for a listed opcode.
    BOOL IsListed(WORD wOpcode);

    DWORD               m_dw00;             // +00
    std::vector<WORD>   m_vecOpcode;        // +04
    PFN_CHECK           m_pfnCheck;         // +14

    // Former free functions (R4b, COpcodeFilter placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no COpcodeFilter.
    // sub_40B200: FALSE when the kind has a filter.
    BOOL Register(BYTE byKind);                             // 0x40B200
    // sub_40B260: the filter of kind 2 (asserts when there is none and uses the end anyway).
    static COpcodeFilter* GetKind2();                       // 0x40B260
};

C_ASSERT(sizeof(COpcodeFilter::PFN_CHECK) == 4);
C_ASSERT(sizeof(COpcodeFilter) == 0x18);

typedef stdext::hash_map<BYTE, COpcodeFilter*> OpcodeFilterMap;

// 0xCC3F60 (dynamic initializer 0x40b0f0, atexit 0x40b140 deletes the filters).
class COpcodeFilterMap : public OpcodeFilterMap
{
public:
    ~COpcodeFilterMap();
};

extern COpcodeFilterMap g_mapOpcodeFilter;

// ---------------------------------------------------------------------------------------------
// The GM levels (ServerCommon\GMLevelManager.h; g_pGMLevelManager 0xD6AA1C)

// sub_40BB50 (InitializeGame)
inline CGMLevelManager* GetSingleton_CGMLevelManager()
{
    return GameSingleton_Get(g_pGMLevelManager);
}

// ---------------------------------------------------------------------------------------------
// Provided by GS34 / GS36.

// CGObjChar slot 358 (+0x598): a command of the character's source.
// GObjChar_OnCmd: CGObjChar::OnCmd (slot 358).
