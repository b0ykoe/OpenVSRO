#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>

#include "SR_GameServer/sSpot.h"

class CByteStream;
class CGObjPC;

// GObjPC_SpotManager.cpp: the spots of a player (CGObjPC::m_SpotManager, +0x1DE8): places or
// objects a quest marks for the client (0x30D6 adds one, 0x30D7 removes one). The ID of a spot
// is the address of its pooled sSpot (sSpot.h).

// CGObjPC_SpotManager (vftable 0xAFA70C, 1 slot, 0x14 bytes).
class CGObjPC_SpotManager
{
public:
    typedef std::list<sSpot*> SpotList;

    // sub_5796F0: the list; the owner is set later (SetOwner).
    CGObjPC_SpotManager();
    // CGObjPC_SpotManager::dtor (0x579770; scalar deleting 0x579750): the list nodes freed, the
    // spots are not given back.
    virtual ~CGObjPC_SpotManager();                                         // 0

    // CGObjPC::SetField_0x10 (0x5797D0; CGObjPC::vf212): returns the manager.
    CGObjPC_SpotManager* SetOwner(CGObjPC* pOwner)
    {
        m_pOwner = pOwner;
        return this;
    }

    SpotList    m_listSpot;         // +04
    CGObjPC*    m_pOwner;           // +10 not set by the constructor; NULL after Clear

    // The spots of the quest scripts (CGObjPC slots 133 .. 136).
    INT_PTR RegisterSpot(DWORD dwQuestID, BYTE byKind, DWORD dwArg3, DWORD dwObjID,
                     DWORD dwReplace, GOBJ_PLACE place);                      // 0x5797E0
    BOOL UnregisterSpot(DWORD dwSpotID);                                    // 0x5798B0
    BOOL UnregisterSpotByQuest(DWORD dwQuestID);                            // 0x579950
    // The spot part of the mode 1 stream; CGObjPC::vf294.
    void WriteToStream(CByteStream* pStream);                               // 0x579A60
    // Every spot given back; CGObjPC::vf214.
    void Clear();                                                           // 0x579AC0

private:
    void SendRemoved(sSpot* pSpot);
};

C_ASSERT(sizeof(std::list<sSpot*>) == 0x0C);

C_ASSERT(FIELD_OFFSET(CGObjPC_SpotManager, m_listSpot) == 0x04);

C_ASSERT(FIELD_OFFSET(CGObjPC_SpotManager, m_pOwner) == 0x10);

C_ASSERT(sizeof(CGObjPC_SpotManager) == 0x14);
