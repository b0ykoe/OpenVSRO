#include "SR_GameServer/Quest/QEVENT_GUIDE.h"

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QEVENT_GUIDE.cpp: the quest object QEVENT_GUIDE (0x88AFB0 .. 0x88B0C0; C137).

// sub_88B000 (the dynamic initializer): CQuestBase::ctor with "QEVENT_GUIDE", then the vftable.
CQEVENT_GUIDE g_QEVENT_GUIDE("QEVENT_GUIDE");

// vf03 (0x88B0A0).
INT_PTR CQEVENT_GUIDE::OnAccepted(CGObjPC* pPC)
{
    IGObj* pObj = pPC;
    return pObj->UpdateQuestStatus(m_dwID, 5, 1, 1);
}

// vf17 (0x88B070).
int CQEVENT_GUIDE::Slot17()
{
    m_dwID = g_pEventGameServer->GetQuestIDByCodeName(m_strCodeName.c_str());
    return m_dwID != 0;
}
