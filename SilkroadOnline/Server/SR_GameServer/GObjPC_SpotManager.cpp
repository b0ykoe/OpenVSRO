#include "SR_GameServer/GObjPC_SpotManager.h"

#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/GObjPC.h"

// sub_5796F0
CGObjPC_SpotManager::CGObjPC_SpotManager()
{
}

// 0x579770
CGObjPC_SpotManager::~CGObjPC_SpotManager()
{
}

// sub_5797E0 (CGObjPC slots 133 / 134): with dwReplace the spots of the quest go first; the new
// spot (kind, +28, object ID, place) is announced (0x30D6). Returns the spot.
INT_PTR CGObjPC_SpotManager::RegisterSpot(DWORD dwQuestID, BYTE byKind, DWORD dwArg3, DWORD dwObjID,
                                      DWORD dwReplace, GOBJ_PLACE place)
{
    if (dwReplace)
        UnregisterSpotByQuest(dwQuestID);
    sSpot* pSpot = sSpot::New();
    pSpot->m_byKind = byKind;
    pSpot->m_Place = place;
    pSpot->m_dwObjID = dwObjID;
    pSpot->m_dwQuestID = dwQuestID;
    pSpot->m_by28 = (BYTE)dwArg3;
    m_listSpot.push_back(pSpot);

    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0x30D6);
    if (pMsg)
    {
        pSpot->WriteToMsg(pMsg);
        m_pOwner->SendMsgToPeer(pMsg);
    }
    return (INT_PTR)pSpot;
}

// sub_5798B0 (CGObjPC slot 135): the spot of the ID removed (0x30D7). TRUE when it was removed,
// FALSE without such a spot.
BOOL CGObjPC_SpotManager::UnregisterSpot(DWORD dwSpotID)
{
    SpotList& list = m_listSpot;
    for (SpotList::iterator it = list.begin(); it != list.end(); ++it)
    {
        sSpot* pSpot = *it;
        if (pSpot->GetID() != dwSpotID)
            continue;
        SendRemoved(pSpot);
        sSpot::Delete(&pSpot);
        list.erase(it);
        return TRUE;
    }
    return FALSE;
}

// sub_579950 (CGObjPC slot 136): every spot of the quest removed (0x30D7 each). TRUE.
BOOL CGObjPC_SpotManager::UnregisterSpotByQuest(DWORD dwQuestID)
{
    SpotList& list = m_listSpot;
    SpotList::iterator it = list.begin();
    while (it != list.end())
    {
        sSpot* pSpot = *it;
        if (pSpot->m_dwQuestID != dwQuestID)
        {
            ++it;
            continue;
        }
        SendRemoved(pSpot);
        sSpot::Delete(&pSpot);
        it = list.erase(it);
    }
    return TRUE;
}

// sub_579A60 (CGObjPC::vf294): the count (a BYTE) and every spot.
void CGObjPC_SpotManager::WriteToStream(CByteStream* pStream)
{
    pStream->Write<BYTE>((BYTE)m_listSpot.size());
    for (SpotList::iterator it = m_listSpot.begin(); it != m_listSpot.end(); ++it)
        (*it)->WriteToStream(pStream);
}

// sub_579AC0 (CGObjPC::vf214): every spot given back (no notice), the list emptied, the owner
// NULL.
void CGObjPC_SpotManager::Clear()
{
    for (SpotList::iterator it = m_listSpot.begin(); it != m_listSpot.end(); ++it)
    {
        sSpot* pSpot = *it;
        sSpot::Delete(&pSpot);
    }
    m_listSpot.clear();
    m_pOwner = NULL;
}

// The 0x30D7 notice of a removed spot, when the owner gets a message.
void CGObjPC_SpotManager::SendRemoved(sSpot* pSpot)
{
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0x30D7);
    if (pMsg)
    {
        DWORD dwID = pSpot->GetID();
        pMsg->WriteBytes(&dwID, 4);
        m_pOwner->SendMsgToPeer(pMsg);
    }
}
