#include "SR_GameServer/Quest/QNO_RM_MEETROC_ECT_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem
#include "SR_GameServer/Quest/QMeetrocEct.inl"

// QNO_RM_MEETROC_ECT_3.cpp: the quest objects of this .obj.

// sub_90E6D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_MEETROC_ECT_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_MEETROC_ECT_3, g_QNO_RM_MEETROC_ECT_3, "QNO_RM_MEETROC_ECT_3")

// CQNO_RM_MEETROC_ECT_3::vf55 (0x90E740; template Q005, C136): SetupConfig.
QUEST_SETUP_GATHER_AT_NPC(CQNO_RM_MEETROC_ECT_3, "QNO_RM_MEETROC_ECT_3", "ITEM_QNO_RM_MEETROC_ECT_03", "NPC_RM_VILLAGECHIEF", "MOB_RM_ROC", 15)

// The deliver item of CQMeetrocEct<CQNO_RM_MEETROC_ECT_3> (C136).
const char* const CQNO_RM_MEETROC_ECT_3::s_pszItem = "ITEM_QNO_RM_MEETROC_ECT_03";
const int CQNO_RM_MEETROC_ECT_3::s_nItemCount = 15;

// CQNO_RM_MEETROC_ECT_3::vf22 (0x90E9C0, C136) and slot 63 (sub_9108B0): QMeetrocEct.inl.
template class CQMeetrocEct<CQNO_RM_MEETROC_ECT_3>;

// vf28 (0x90EE60; C136, from the asm: IDA lost the this; pObj NULL: nothing). The _03 count
// (InquireSameItem 2, -1) goes into the contents of QNO_RM_MEETROC_ECT_1 and _2 (mission 1, the
// SN_CON text, kind 1, flag 1). The binary returns void: eax is the last call's result here.
int CQNO_RM_MEETROC_ECT_3::OnEvent07(IGObj* pObj, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    if (!pObj)
        return 0;
    DWORD dwCount = (DWORD)QuestScript::InquireItem(pObj, s_pszItem, 2, (DWORD)-1);
    pObj->UpdateQuestContentsString(g_pEventGameServer->GetQuestIDByCodeName("QNO_RM_MEETROC_ECT_1"),
                                    1, (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_ECT_1", 1, dwCount,
                                    0, 0, 1, 0);
    return pObj->UpdateQuestContentsString(
        g_pEventGameServer->GetQuestIDByCodeName("QNO_RM_MEETROC_ECT_2"), 1,
        (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_ECT_2", 1, dwCount, 0, 0, 1, 0);
}
