#include "SR_GameServer/Quest/NormalEvent.h"

#include <stdlib.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"            // RefObjCommon
#include "ServerCommon/RefDataQuest.h"          // CReferenceData::FindEventReward
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObj
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext
#include "BSLib/thread/ScriptState.h"             // g_EventScriptState
#include <string>

#include <math.h>
#include "EngineCommon/EngineMath.h"                // RegionID::Normalize
#include "SR_GameServer/GObj.h"
#include <string.h>
#include "SR_GameServer/SiegeFortressMgr.h"
#include "NavMesh_new/RegionID.h"
#include "NavMesh_new/RegionManagerBody.h"         // IRegionManager (C130)
#include "SR_GameServer/GameWorldExtern.h"         // g_pRegionManager (C130)
#include "SR_GameServer/GObjPC_COSManager.h"
#include "SR_GameServer/MapFind.h"                 // MapFindValue (C130)
#include "SR_GameServer/QuestManager.h"            // g_vecEventObject (C130)

namespace
{

// 0x559C70 (ReturnConst_0_6, folded: xor eax, eax / ret): LuaHisilkroadUpdate and LuaChkRevItem.
int LuaReturnZero(lua_State* L)
{
    return 0;
}

struct sScriptFunction
{
    lua_CFunction   fn;
    const char*     pszName;
};

// The registration order of sub_933210.
const sScriptFunction s_aEventScriptFunction[] =
{
    { SetEventOne,                   "SetEventOne" },
    { SetEventTwo,                   "SetEventTwo" },
    { InsertPayItemCodeName,         "InsertPayItemCodeName" },
    { InsertPayItemRatio,            "InsertPayItemRatio" },
    { InsertMenuStringList,          "InsertMenuStringList" },
    { LuaInquirSameItem,             "LuaInquirSameItem" },
    { LuaShowMenu,                   "LuaShowMenu" },
    { LuaSetCurPage,                 "LuaSetCurPage" },
    { LuaFindEmptySlotNum,           "LuaFindEmptySlotNum" },
    { LuaAddItem_EXT,                "LuaAddItem_EXT" },
    { LuaDelItem_EXT,                "LuaDelItem_EXT" },
    { LuaDeleteObject,               "LuaDeleteObject" },
    { LuaGetEventID,                 "LuaGetEventID" },
    { LuaGetDropItemCount,           "LuaGetDropItemCount" },
    { LuaTerminateMenu,              "LuaTerminateMenu" },
    { LuaRanged_rand_f,              "LuaRanged_rand_f" },
    { LuaGetPayItemRatio,            "LuaGetPayItemRatio" },
    { LuaGetPayItemCount,            "LuaGetPayItemCount" },
    { LuaNpcHandlerNum,              "LuaNpcHandlerNum" },
    { LuaSpawnObject,                "LuaSpawnObject" },
    { LuaRangedRand,                 "LuaRangedRand" },
    { LuaRangedRandMinMax,           "LuaRangedRandMinMax" },
    { LuaSetEventMultiNpc,           "LuaSetEventMultiNpc" },
    { LuaNpcMethodCanAchieveEvent,   "LuaNpcMethodCanAchieveEvent" },
    { LuaCompareGold,                "LuaCompareGold" },
    { LuaOffGold,                    "LuaOffGold" },
    { LuaInsertNpc,                  "LuaInsertNpc" },
    { LuaInsertDropItem,             "LuaInsertDropItem" },
    { LuaGetPlayerLevel,             "LuaGetPlayerLevel" },
    { LuaGetCurPage,                 "LuaGetCurPage" },
    { LuaOtherEventFlag,             "LuaOtherEventFlag" },
    { LuaNpcSpownCount,              "LuaNpcSpownCount" },
    { LuaInsertEvent,                "LuaInsertEvent" },
    { LuaInsertFunctionStringList,   "LuaInsertFunctionStringList" },
    { LuabChkHiSilkEvent,            "LuabChkHiSilkEvent" },
    { LuaGetCountEmptyInventory,     "LuaGetCountEmptyInventory" },
    { LuaGetEventMenuResponse,       "LuaGetEventMenuResponse" },
    { LuaGetItemSize,                "LuaGetItemSize" },
    { LuaSetNpcTalkMenu,             "LuaSetNpcTalkMenu" },
    { LuaDeleteNpc,                  "LuaDeleteNpc" },
    { LuaSetEventTimer,              "LuaSetEventTimer" },
    { LuaReturnZero,                 "LuaHisilkroadUpdate" },
    { LuabChkHiSilkEvent,            "LuaChkCurTimeEventItem" },
    { LuaReturnZero,                 "LuaChkRevItem" },
    { LuaDisPlayEnableTalkMenuItem,  "LuaDisPlayEnableTalkMenuItem" },
    { LuabChkHiSilkEvent,            "LuabEnableTalkMenu" },
    { LuaGiveEventPoint_EXP_Gold,    "LuaGiveEventPoint_EXP_Gold" },
    { LuaEventInQuireSameItem,       "LuaEventInQuireSameItem" },
    { LuaShowEventRewardWindow,      "LuaShowEventRewardWindow" },
    { LuabSetPayEvent,               "LuabSetPayEvent" },
    { LuaEngageBuffSkill,            "LuaEngageBuffSkill" },
    { LuaIsActiveBuff,               "LuaIsActiveBuff" },
    { LuaRanged_rand_n,              "LuaRanged_rand_n" },
    { LuaShowMenuCommon,             "LuaShowMenuCommon" },
    { LuaGetPlayerGender,            "LuaGetPlayerGender" },
};

}  // namespace

CQuestScriptData* g_pQuestScriptData = NULL;    // 0xC826F4

CQuestScriptData* g_pEventScriptData = NULL;    // 0xC82780

// sub_92CD90. The members are constructed in order (the request, the zeroed position and
// values, the block, the two lists, the "Event" string, the vector); then everything from +0x30
// up to the lists is zero-filled.
CQuestScriptData::CQuestScriptData()
    : m_strKind("Event")
{
    m_Place.dw00 = 0;
    m_Place.dw04 = 0;
    m_Place.wRegionID = 0;
    m_Place.z = 0.0f;
    m_Place.y = 0.0f;
    m_Place.x = 0.0f;
    memset(&m_pszTalkMenuItem, 0, 0x778);
    // The plain members of the block are zeroed. The binary memsets the whole block (0x2FE0)
    // over its constructed string, vectors and map: the map's head node leaks and the map is
    // left without one.
    memset(&m_Block, 0, FIELD_OFFSET(sQuestScriptBlock, m_str50));
    memset(&m_Block.m_dwQuestID, 0, FIELD_OFFSET(sQuestScriptBlock, m_vec2F74) -
                                        FIELD_OFFSET(sQuestScriptBlock, m_dwQuestID));
    m_Block.m_pPlayer = NULL;
    m_Block.m_pObject = NULL;
    m_Block.m_nKind = 0;
    m_Block.m_dwHandlers = 0;
}

Quest::CGameServer* g_pEventGameServer = NULL;  // 0xC8277C

// 0xD6D580: the text of the unhandled event message.
char g_szQuestDebugText[0x400];

// ---------------------------------------------------------------------------------------------
// sEventRewardItem / sEventReward

// sub_92DB00
sEventRewardItem::sEventRewardItem()
{
    m_fRatio = 0.0f;
    m_dwRefItemID = 0;
    m_dwCount = 0;
    m_bSelected = 0;
    m_strRentCodeName.clear();
}

// sub_92DB70
sEventReward::sEventReward()
{
    Clear();
}

// sub_92DBD0
sEventReward::~sEventReward()
{
    // The binary frees the items only when the map is empty (never); here when it is not.
    if (!m_mapItem.empty())
    {
        for (ItemMap::iterator it = m_mapItem.begin(); it != m_mapItem.end(); ++it)
        {
            sEventRewardItem* pItem = it->second;
            if (pItem)
                delete pItem;
        }
    }
    m_mapItem.clear();
}

// sub_92DCC0
void sEventReward::Clear()
{
    m_nGold = 0;
    m_nExp = 0;
    m_nSPExp = 0;
    m_nSkillPoint = 0;
    m_byHwanLevel = 0;
    m_byInventoryExpand = 0;
    m_byItemCount = 0;
    m_byType = 0;
    m_mapItem.clear();
}

// ---------------------------------------------------------------------------------------------
// CEventScriptHost

// sub_9307A0
CEventScriptHost::CEventScriptHost()
{
    g_EventScriptState.Open();
    EventScript_RegisterFunctions();
    // BUG(GS-2030): the data of the previous event is not freed.
    g_pEventScriptData = NULL;
    g_pEventScriptData = new CQuestScriptData;
}

// ---------------------------------------------------------------------------------------------
// CNormalEvent

// vf02. The handlers are reached by tail jumps: their result is the result.
int CNormalEvent::RaiseEvent(DWORD dwArg1, DWORD dwEvent, DWORD dwKind, DWORD dwPlayer)
{
    IGObj* pObj = (IGObj*)(DWORD_PTR)dwArg1;
    IGObj* pPlayer = (IGObj*)(DWORD_PTR)dwPlayer;
    int nKind = (int)dwKind;
    switch (dwEvent)
    {
    case 1:
        return OnEvent01(pObj, 1, nKind, pPlayer);
    case 4:
        return OnEvent04(pObj, 4, nKind, pPlayer);
    case 6:
        return OnEvent06(pObj, 6, nKind, pPlayer);
    case 9:
        return OnEvent09(pObj, 9, nKind, pPlayer);
    case 11:
        return OnEvent11(pObj, 11, nKind, pPlayer);
    case 15:
        return OnEvent15(pObj, 15, nKind, pPlayer);
    case 20:
        return OnEvent20(pObj, 20, nKind, pPlayer);
    case 21:
        return OnEvent21(pObj, 21, nKind, pPlayer);
    case 28:
        return OnEvent28(pObj, 28, nKind, pPlayer);
    case 60:
        return OnEvent60(pObj, 60, nKind, pPlayer);
    default:
        BSAssertFail();
        StringCchPrintfA(g_szQuestDebugText, 0x400, "UNHANDLED QUEST EVENT!! EVENTID[%d]",
                         dwEvent);
        OutputDebugStringA(g_szQuestDebugText);
        // eax is what OutputDebugStringA left.
        return 0;
    }
}

// vf03: the player's volatile data of the event gets the handlers of the events 4, 9, 15, 21
// (DWORDs 0 .. 3) and 28 (DWORD 5). Returns the last handler.
int CNormalEvent::OnAccepted(CGObjPC* pPC)
{
    IGObj* pObj = pPC;
    DWORD* pData = (DWORD*)(DWORD_PTR)pObj->GetVolatileEventData(m_dwID);
    pData[0] = (DWORD)(DWORD_PTR)pObj->RegisterEventHandler(1, m_dwID, 4);
    pData[1] = (DWORD)(DWORD_PTR)pObj->RegisterEventHandler(1, m_dwID, 9);
    pData[2] = (DWORD)(DWORD_PTR)pObj->RegisterEventHandler(1, m_dwID, 15);
    pData[3] = (DWORD)(DWORD_PTR)pObj->RegisterEventHandler(1, m_dwID, 21);
    int nResult = (int)(DWORD_PTR)pObj->RegisterEventHandler(1, m_dwID, 28);
    pData[5] = (DWORD)nResult;
    return nResult;
}

// vf04: every NPC drops its three handlers, the NPC list is emptied. 0 (the original's eax is
// the end pointer of an empty list; IQuest slot 4 has no caller that reads it).
int CNormalEvent::Slot04()
{
    g_pEventGameServer->Log(0, "Quest Uninitialize: %s[%d]", m_strCodeName.c_str(), m_dwID);
    int nIndex = 0;
    for (std::vector<CGObjChar*>::iterator it = m_vecNPC.begin(); it != m_vecNPC.end();
         ++it, ++nIndex)
    {
        IGObj* pNPC = *it;
        pNPC->UnregisterEventHandler(m_aadwNPCHandler[nIndex][0]);
        pNPC->UnregisterEventHandler(m_aadwNPCHandler[nIndex][1]);
        pNPC->UnregisterEventHandler(m_aadwNPCHandler[nIndex][2]);
    }
    m_vecNPC.clear();
    return 0;
}

// vf16
int CNormalEvent::Slot16(DWORD dwValue, DWORD dwObj)
{
    int nIndex = FindNPCIndex(dwObj);
    m_aadwNPCHandler[nIndex][0] = dwValue;
    return nIndex * 32;
}

// vf17: the event set up after its script: the flags, the config of the derived event, the pay
// items checked, the NPCs, the cumulative ratios and the first drop item.
int CNormalEvent::Slot17()
{
    m_nDropItemCount = 1;
    m_byEvent = 1;
    m_nAutoQuest = 1;
    m_byGlobalEvent = 1;
    if (!SetupConfig())
    {
        BSAssertFail();
        g_pEventGameServer->Log(0x2000001, "Quest SetupConfig fail : %d", m_dwID);
        return 0;
    }
    if (!CheckPayItems())
        return 0;
    SetupNPCs();
    BuildCumulativeRatios();
    if (m_apszDropItem[0] && !CheckItemCodeName(m_apszDropItem[0]))
    {
        BSAssertFail();
        return 0;
    }
    return 1;
}

// vf25: for every drop item (the first code name) the player has, one pay item (picked by
// PickPayItemIndex; index 0 gives 10 of the first) is added and one drop item taken.
int CNormalEvent::GiveEventItems(IGObj* pObj)
{
    DWORD dwResult = 0;
    int nCount = pObj->InquireSameItem(0, (DWORD)(DWORD_PTR)m_apszDropItem[0], 2, (DWORD)-1, 1);
    if (nCount <= 0)
        return 1;
    int i = 0;
    for (;;)
    {
        BYTE byIndex = (BYTE)PickPayItemIndex(pObj);
        if (byIndex)
            pObj->AddItem_EXT(0, m_apszPayItem[byIndex], 1, &dwResult, 1, 0, 0, 0, 0, 1, 0, 0);
        else
            pObj->AddItem_EXT(0, m_apszPayItem[0], 10, &dwResult, 1, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return 0;
        BYTE bySlot = (BYTE)pObj->InquireSameItem(0, (DWORD)(DWORD_PTR)m_apszDropItem[0], 0, 0,
                                                  1);
        // The slot is written into the low byte of the argument slot that held the player: the
        // upper three bytes of the DWORD passed are the player pointer's.
        DWORD dwSlot = ((DWORD)(DWORD_PTR)pObj & 0xFFFFFF00) | bySlot;
        pObj->DelItem_EXT(0, dwSlot, 1, (DWORD)(DWORD_PTR)&dwResult, 0, 0);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x1000000,
                                    " don`t have EventItem! CharName[%s] QuestID[%d] code[%d]",
                                    pObj->GetCharName(), m_dwID, (WORD)dwResult);
            return 0;
        }
        if (++i >= nCount)
            return 1;
    }
}

// vf26: the reward of the event to the player: the items (every one, or the selected ones of
// the types 1 / 2), experience and SP experience (with the source's game ID), gold (at most
// 10,000,000, written back), inventory expansion, skill points, the Hwan level; then a backup
// and the log line 204.
int CNormalEvent::GiveReward(IGObj* pObj, IGObj* pSource)
{
    DWORD dwResult = 0;
    if (m_Reward.m_byType == 2)
        PickRandomReward();
    if (!HasRewardSlots(pObj))
        return 0;
    for (sEventReward::ItemMap::iterator it = m_Reward.m_mapItem.begin();
         it != m_Reward.m_mapItem.end(); ++it)
    {
        sEventRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        if ((BYTE)(m_Reward.m_byType - 1) > 1 || pItem->m_bSelected)
        {
            if (!g_pGameReferenceData)
                BSAssertFail();
            const RefObjCommon* pRef = (const RefObjCommon*)g_pGameReferenceData->FindObj(pItem->m_dwRefItemID);
            if (!pRef)
                return 0;
            const char* pszCodeName = pRef->CodeName128.c_str();
            const char* pszRent = pItem->m_strRentCodeName.c_str();
            if (!g_pGameReferenceData)
                BSAssertFail();
            if (g_pGameReferenceData->FindRentItem(pszRent))
            {
                pObj->AddItem_EXT(0, pszCodeName, pItem->m_dwCount, &dwResult, 1, 0, 0, 0, 0, 1,
                                  0, (int)(INT_PTR)pItem->m_strRentCodeName.c_str());
            }
            else
            {
                pObj->AddItem_EXT(0, pszCodeName, pItem->m_dwCount, &dwResult, 1, 0, 0, 0, 0, 1,
                                  0, 0);
            }
            if ((WORD)dwResult != 1)
                return 0;
        }
    }
    ClearRewardSelection();
    int nExp = m_Reward.m_nExp;
    if (nExp > 0 || m_Reward.m_nSPExp > 0)
    {
        int nSPExp = m_Reward.m_nSPExp;
        pObj->OffsetExpPoint((int)pSource->GetGameID(), (DWORD)nExp, nExp >> 31, nSPExp,
                             nSPExp >> 31, 0);
    }
    int nGold = m_Reward.m_nGold;
    if (nGold > 0)
    {
        if (nGold >= 10000000)
            nGold = 10000000;
        m_Reward.m_nGold = nGold;
        pObj->OffsetGold((__int64)nGold, 1, 1, 1);
    }
    if (m_Reward.m_byInventoryExpand)
        pObj->ExpandInventory2(m_Reward.m_byInventoryExpand);
    if (m_Reward.m_nSkillPoint > 0)
        pObj->OffsetSkillPoint(m_Reward.m_nSkillPoint, 1);
    if (m_Reward.m_byHwanLevel)
        pObj->UpdateHwanLevel(m_Reward.m_byHwanLevel);
    pObj->BackupData(128, 0);
    g_pEventGameServer->LogChar(pObj, 204, m_dwID, 0, 0);
    return 1;
}

// vf28: every NPC of the code name gets the handlers of the events 1, 11 and 60, the
// interaction 2, the talk menu title and the talk menu item. Returns the count of the search.
// (The original leaves the end pointer of the NPC list after the walk; the callers, the
// set-up of the event, do not read it.)
int CNormalEvent::SetupNPCs()
{
    if (!m_apszNPCCodeName[0])
        return 0;
    int nResult = g_pEventGameServer->FindNPCsByCodeName(m_apszNPCCodeName[0], &m_vecNPC);
    if (nResult <= 0)
        return nResult;
    DWORD* pHandler = m_aadwNPCHandler[0];
    for (std::vector<CGObjChar*>::iterator it = m_vecNPC.begin(); it != m_vecNPC.end(); ++it)
    {
        IGObj* pNPC = *it;
        if (pNPC)
        {
            pHandler[0] = (DWORD)(DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
            pHandler[1] = (DWORD)(DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
            pHandler[2] = (DWORD)(DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 60);
            pNPC->AddAvailableInteraction(2);
            pNPC->SetTalkMenuTitle(m_dwTalkMenuTitle);
            pNPC->RegisterTalkMenuItem(m_dwTalkMenuItem, pHandler[0], 0);
        }
        pHandler += 8;
    }
    return nResult;
}

// vf31: the reward of the event ID from the reference data (_RefEventReward and its items).
// 0 without the reward or its items, or for an item that is there already (logged).
int CNormalEvent::LoadReward(DWORD dwEventID)
{
    if (!g_pGameReferenceData)
        BSAssertFail();
    RefEventRewardRow* pRow =
        ((CReferenceData*)g_pGameReferenceData)->FindEventReward(dwEventID);
    if (!pRow)
        return 0;
    BOOL bNoRef = g_pGameReferenceData == NULL;
    m_Reward.m_nGold = (int)pRow->dw08;
    m_Reward.m_nExp = (int)pRow->dw0C;
    m_Reward.m_nSPExp = (int)pRow->dw10;
    m_Reward.m_byType = pRow->b04;
    m_Reward.m_nSkillPoint = (int)pRow->dw14;
    m_Reward.m_byHwanLevel = pRow->b18;
    m_Reward.m_byInventoryExpand = pRow->b19;
    m_Reward.m_byItemCount = pRow->b05;
    if (bNoRef)
        BSAssertFail();
    CReferenceData::RefEventRewardItemList* pList =
        g_pGameReferenceData->FindEventRewardItems(dwEventID);
    if (!pList)
        return 0;
    for (CReferenceData::RefEventRewardItemList::iterator it = pList->begin();
         it != pList->end(); ++it)
    {
        RefEventRewardItemsRow* pItemRow = it->second;
        DWORD dwRefItemID = pItemRow->ItemObjID;
        if (m_Reward.m_mapItem.find(dwRefItemID) != m_Reward.m_mapItem.end())
        {
            g_pEventGameServer->Log(0x2000001,
                                    "Overlapped Event Reward RefItemID : EventID(%d), "
                                    "RefItemID(%d)",
                                    dwEventID, dwRefItemID);
            return 0;
        }
        sEventRewardItem* pItem = new sEventRewardItem;
        pItem->m_dwRefItemID = pItemRow->ItemObjID;
        pItem->m_dwCount = pItemRow->dw08;
        pItem->m_fRatio = pItemRow->f0C;
        pItem->m_bSelected = 0;
        pItem->m_strRentCodeName.assign(pItemRow->str10, 0, std::string::npos);
        m_Reward.m_mapItem.insert(sEventReward::ItemMap::value_type(dwRefItemID, pItem));
    }
    return 1;
}

// vf32: one item selected by a random percentage over the summed ratios. 0 when none is
// reached or for a NULL item.
int CNormalEvent::PickRandomReward()
{
    float fRand = (float)((double)rand() / 32767.0);
    float fLimit = (float)(fRand * 100.0 + 0.0);
    float fSum = 0.0f;
    for (sEventReward::ItemMap::iterator it = m_Reward.m_mapItem.begin();
         it != m_Reward.m_mapItem.end(); ++it)
    {
        sEventRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        fSum = pItem->m_fRatio + fSum;
        if (fSum >= fLimit)
        {
            pItem->m_bSelected = 1;
            return 1;
        }
    }
    return 0;
}

// vf33: the player has an empty slot (slot 138's BYTE) for every item of type 0, for every
// selected item of the types 1 / 2. Other types: 0.
int CNormalEvent::HasRewardSlots(IGObj* pObj)
{
    BYTE abSlot[4];
    BYTE byType = m_Reward.m_byType;
    if (byType)
    {
        if ((BYTE)(byType - 1) <= 1)
        {
            BYTE bySelected = 0;
            for (sEventReward::ItemMap::iterator it = m_Reward.m_mapItem.begin();
                 it != m_Reward.m_mapItem.end(); ++it)
            {
                if (it->second->m_bSelected == 1)
                    ++bySelected;
            }
            if (pObj->FindEmptySlotNum(0, (DWORD)(DWORD_PTR)abSlot) >= bySelected)
                return 1;
        }
    }
    else
    {
        int nCount = (int)m_Reward.m_mapItem.size();
        if ((int)pObj->FindEmptySlotNum(0, (DWORD)(DWORD_PTR)abSlot) >= nCount)
            return 1;
    }
    return 0;
}

// vf35: no item selected. TRUE (the original leaves the address of the item map, non-zero).
int CNormalEvent::ClearRewardSelection()
{
    for (sEventReward::ItemMap::iterator it = m_Reward.m_mapItem.begin();
         it != m_Reward.m_mapItem.end(); ++it)
    {
        it->second->m_bSelected = 0;
    }
    return TRUE;
}

// vf36 (tail jumps)
int CNormalEvent::OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    if (m_nEvent01Mode == 1)
        return OnEvent29(pObj, nEvent, nKind, pPlayer);
    return OnEvent30(pObj, nEvent, nKind, pPlayer);
}

// vf37: unless the level grade of the object against the player is 4, the player gets the
// handler of event 6.
int CNormalEvent::OnEvent04(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    BYTE byPlayerLevel = pPlayer->GetLevel();
    BYTE byObjLevel = pObj->GetLevel();
    int nGrade = g_pEventGameServer->GetLevelGrade(byObjLevel, byPlayerLevel);
    if (nGrade != 4)
        return (int)(DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 6);
    return nGrade;
}

// vf38: a killed monster (asserted) drops a random drop item for the player by its ratio (8
// times for a party support monster).
int CNormalEvent::OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_apszDropItem[0])
        return 0;       // eax not set here (RaiseEvent's jump target)
    float fRate = 1.0f;
    if (!pObj->IsMonster())
        return BSAssertFail();
    if (pObj->IsPartySupportMonster() == 1)
        fRate = 8.0f;
    int nIndex = rand() % m_nDropItemCount;
    float fRatio = m_afDropRatio[nIndex] * fRate;
    if (!g_pEventGameServer->CheckPercent(fRatio))
        return 0;
    return pObj->ForceDropItem((DWORD)(DWORD_PTR)m_apszDropItem[nIndex], 1, pPlayer->GetGameID(),
                               0, 0, 0, 0, 0);
}

// vf45: the reward item of the kind (the RefItemID the player chose) is selected for type 1.
// Returns the item, or 0 when there is no such item (the original leaves the map's head node;
// RaiseEvent passes it to the quest manager's raise, whose callers do not read it).
int CNormalEvent::OnEvent60(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    sEventReward::ItemMap::iterator it = m_Reward.m_mapItem.find((DWORD)nKind);
    if (it == m_Reward.m_mapItem.end())
        return 0;
    sEventRewardItem* pItem = it->second;
    if (pItem && m_Reward.m_byType == 1)
        pItem->m_bSelected = 1;
    return (int)(INT_PTR)pItem;
}

// sub_92F6D0
int CNormalEvent::FindNPCIndex(DWORD dwNPC)
{
    int nIndex = 0;
    for (std::vector<CGObjChar*>::iterator it = m_vecNPC.begin(); it != m_vecNPC.end();
         ++it, ++nIndex)
    {
        if ((DWORD)(DWORD_PTR)*it == dwNPC)
            break;
    }
    return nIndex;
}

// sub_92F500
float* CNormalEvent::BuildCumulativeRatios()
{
    float* pLast = m_afCumRatio;
    m_afCumRatio[0] = m_afRatio[0];
    for (int i = 1; i < m_nRatioCount; ++i)
    {
        m_afCumRatio[i] = m_afRatio[i] + m_afCumRatio[i - 1];
        pLast = &m_afCumRatio[i];
    }
    return pLast;
}

// sub_92F540: a random percentage. Event 10001: the first of the 12 cumulative ratios above it
// (12 when none), plus 4 from index 8 on for a player of gender 0. Events 10006 / 10007 /
// 10011 / 10012: the first cumulative ratio above it (0 when none). Others: the first index
// where the summed ratios reach it (0 when none).
int CNormalEvent::PickPayItemIndex(IGObj* pPlayer)
{
    float fRand = (float)((double)rand() / 32767.0);
    float fLimit = (float)(fRand * 100.0 + 0.0);
    int i;
    switch (m_dwID)
    {
    case 10001:
        for (i = 0; i < 12; ++i)
        {
            if (m_afCumRatio[i] > fLimit)
                break;
        }
        if (i >= 8 && !pPlayer->GetGender())
            return i + 4;
        return i;
    case 10006:
    case 10007:
    case 10011:
    case 10012:
        for (i = 0; i < m_nRatioCount; ++i)
        {
            if (m_afCumRatio[i] > fLimit)
                return i;
        }
        return 0;
    default:
        {
            float fSum = 0.0f;
            for (i = 0; i < m_nRatioCount; ++i)
            {
                fSum = fSum + m_afRatio[i];
                if (fSum >= fLimit)
                    return i;
            }
            return 0;
        }
    }
}

// sub_92FD10
BOOL CNormalEvent::GiveRewardOk(IGObj* pSource, IGObj* pObj)
{
    return GiveReward(pObj, pSource) == 1;
}

// ---------------------------------------------------------------------------------------------

// sub_930750
CReferenceData::RefEventRewardItemList* CReferenceData::FindEventRewardItems(DWORD dwEventID)
{
    CReferenceData::RefEventRewardItemsMap& map =
        m_mapEventRewardItems;
    CReferenceData::RefEventRewardItemsMap::iterator it = map.find(dwEventID);
    if (it == map.end())
        return NULL;
    return it->second;
}

// sub_931BE0
int LuaTerminateMenu(lua_State* L)
{
    g_pEventScriptData->m_pPlayer->TerminateMenu();
    return 0;
}

// sub_9322A0
int LuaDeleteObject(lua_State* L)
{
    IGObj* pObj = g_pEventScriptData->m_pObject;
    pObj->SetLifeState(3, 255, 0.0f);
    pObj->UnregisterEventHandler(0);
    return 0;
}

// sub_9322E0
int LuaNpcSpownCount(lua_State* L)
{
    ++g_pEventScriptData->m_nNpcSpawnCount;
    return 0;
}

// sub_9330D0
CQuestScriptData* EventScriptData_ResetListCounts()
{
    CQuestScriptData* pData = g_pEventScriptData;
    pData->m_ListA.m_nCount = 0;
    pData->m_ListB.m_nCount = 0;
    return pData;
}

// sub_9330F0 (x87: the intermediate values are kept as floats where the original stores them).
void EventScript_RandomizeSpawnPos(Vector3* pPos, float fRange, WORD* pRegion, float fMinDist)
{
    if (fRange <= 0.000001f)
        return;
    if (!(1.0f < fRange))
        fRange = 1.0f;
    float fThird = (float)(fRange / 3.0);
    double dBase = fThird;
    int nRoll = rand() % 101;
    if (nRoll < 70)
        dBase = dBase + dBase;
    else if (nRoll >= 90)
        dBase = 0.0;
    float fDist = (float)dBase;
    float fRand = (float)((double)rand() / 32767.0);
    fRand = fRand * fThird;
    fDist = fRand + fDist;
    if (fMinDist > fDist)
        fDist = fMinDist;
    float fAngleRand = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fAngleRand * 6.283185482025146 + 0.0);
    pPos->x = (float)(cos((double)fAngle) * fDist + pPos->x);
    pPos->z = (float)(sin((double)fAngle) * fDist + pPos->z);
    RegionID::Normalize(pPos, pRegion);
}

// sub_933210
bool EventScript_RegisterFunctions()
{
    bool bResult = false;
    for (size_t i = 0; i < _countof(s_aEventScriptFunction); ++i)
    {
        bResult = g_EventScriptState.Register(s_aEventScriptFunction[i].fn,
                                              s_aEventScriptFunction[i].pszName);
    }
    return bResult;
}

// ---------------------------------------------------------------------------------------------
// Chunk 60

// sub_930820. The find handle is closed on every path (the binary never closes it).
int EventScript_LoadFiles()
{
    std::string strPath;
    strPath.assign("./Script/VIETNAM/", 0x11);
    strPath.append("*.sct", 5);
    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA(strPath.c_str(), &findData);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        strPath.assign("./Script/VIETNAM/", 0x11);
        strPath.append(findData.cFileName, strlen(findData.cFileName));
        if (!g_EventScriptState.DoFile(strPath.c_str()))
        {
            BSAssertFail();
            FindClose(hFind);
            return 0;
        }
        while (FindNextFileA(hFind, &findData))
        {
            strPath.assign("./Script/VIETNAM/", 0x11);
            strPath.append(findData.cFileName, strlen(findData.cFileName));
            if (!g_EventScriptState.DoFile(strPath.c_str()))
            {
                BSAssertFail();
                FindClose(hFind);
                return 0;
            }
        }
        FindClose(hFind);
    }
    return 1;
}

// vf27 (0x92E9A0): the same code as CBasicQuest::vf79 (0x926B20).
int CNormalEvent::CheckItemCodeName(const char* pszCodeName)
{
    return RegisterAtRefObj(pszCodeName);
}

// ---------------------------------------------------------------------------------------------
// QT2 templates Q019 / Q020 / Q021: the event script copies of the quest script functions
// LuaSetAchievedSkillPont, LuaGetQuestCurPage / LuaGetMenuResponse and LuaGetJobState
// (QuestBase.cpp). They read the event script data (g_pEventScriptData, its own player +0x770)
// and the event script state.

// sub_932260 "LuaOtherEventFlag" (template Q019): the number argument 1 (default 0.0, as int)
// into the event script data +0x7A0. 0 results.
int LuaOtherEventFlag(lua_State* L)
{
    g_pEventScriptData->m_nOtherEventFlag = (int)g_EventScriptState.OptNumber(1, 0.0);
    return 0;
}

// sub_930D50 "LuaGetCurPage" (template Q020): the page of the player's menu context (signed).
// 1 result.
int LuaGetCurPage(lua_State* L)
{
    sQuestMenuContext* pContext =
        (sQuestMenuContext*)(DWORD_PTR)g_pEventScriptData->m_pPlayer->GetMenuContext();
    g_EventScriptState.PushNumber((double)(int)pContext->m_dwPage);
    return 1;
}

// sub_931830 "LuaGetEventMenuResponse" (template Q020): the answer of the player's menu context
// (signed). 1 result.
int LuaGetEventMenuResponse(lua_State* L)
{
    sQuestMenuContext* pContext =
        (sQuestMenuContext*)(DWORD_PTR)g_pEventScriptData->m_pPlayer->GetMenuContext();
    g_EventScriptState.PushNumber((double)(int)pContext->m_dwResponse);
    return 1;
}

// sub_931130 "LuaGetPlayerLevel" (template Q021): the player's level (slot 73). 1 result.
int LuaGetPlayerLevel(lua_State* L)
{
    int nLevel = g_pEventScriptData->m_pPlayer->GetLevel();
    g_EventScriptState.PushNumber((double)nLevel);
    return 1;
}

// sub_931490 "LuaGetPlayerGender" (template Q021): the player's gender (slot 147). 1 result.
int LuaGetPlayerGender(lua_State* L)
{
    int nGender = g_pEventScriptData->m_pPlayer->GetGender();
    g_EventScriptState.PushNumber((double)nGender);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// C130: the rest of CNormalEvent (the constructor, the destructor, slots 18 / 30 / 40 and
// InsertScriptData) and the event script functions of 0x930A30 .. 0x933010.

Quest::CGameServer* g_pEventListGameServer = NULL;  // 0xC82784

namespace
{

// The event script functions read their arguments as the quest script functions do (OptNumber
// with 0.0, OptString), from the event scripts' state, in the original's order.
double EvNum(int nArg)
{
    return g_EventScriptState.OptNumber(nArg, 0.0);
}

int EvInt(int nArg)
{
    return (int)g_EventScriptState.OptNumber(nArg, 0.0);
}

const char* EvStr(int nArg)
{
    return g_EventScriptState.OptString(nArg);
}

CQuestScriptData& EvData()
{
    return *g_pEventScriptData;
}

// The event of the ID in g_vecEventObject (the search over the vector 0xCE25EC the functions
// inline, slot 6 GetID). BUG(GS-3670): without a match the original goes on with whatever value
// its register held (a script argument, the event object); the callers pass that value as
// pNotFound and mark the call.
CNormalEvent* FindEventByID(DWORD dwID, CNormalEvent* pNotFound)
{
    for (std::vector<CQuestBase*>::iterator it = g_vecEventObject.begin();
         it != g_vecEventObject.end(); ++it)
    {
        if ((*it)->GetID() == dwID)
            return static_cast<CNormalEvent*>(*it);
    }
    return pNotFound;
}

// The key test of the string lists (CompareStringA, locale 0x400, flags 0; the key first).
bool IsEventKey(const char* pszKey, const char* pszName)
{
    int nNameLen = lstrlenA(pszName);
    int nKeyLen = lstrlenA(pszKey);
    return CompareStringA(0x400, 0, pszKey, nKeyLen, pszName, nNameLen) == CSTR_EQUAL;
}

// A string pushed onto a name list (assign(text, strlen), then push_back).
void PushEventName(std::vector<std::string>& vec, const char* psz)
{
    std::string str;
    str.assign(psz, strlen(psz));
    vec.push_back(str);
}

// The menu of LuaShowMenu / LuaShowMenuCommon: the answers nFirst .. nFirst + nCount - 1 of
// the event (+0x878), slot 84 with the text and the first handler of the NPC of the index.
// At most five answers (the stack array of the binary).
int ShowEventMenu(IGObj* pPlayer, CNormalEvent* pEvent, DWORD dwID, DWORD dwText, int nFirst,
                  int nCount, double dHandlerIndex)
{
    DWORD adwAnswer[5];
    if (nCount > 5)
        nCount = 5;
    for (int i = 0; i < nCount; ++i)
        adwAnswer[i] = pEvent->GetValue878(i + nFirst);
    DWORD dwHandler = pEvent->GetNPCHandler((int)dHandlerIndex);
    return pPlayer->ShowMenu(dwID, 4, dwText, (DWORD)(DWORD_PTR)adwAnswer, (DWORD)nCount,
                             dwHandler, 0, 0);
}

}  // namespace

// 0x92DDD0
CNormalEvent::CNormalEvent(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_pszTalk = "SN_TALK_COMMON_OK";
    m_dwID = 0;
    m_w8E0 = 1;
    m_w8E2 = 1;
    m_afDropRatio[0] = 0.0f;
    m_nEvent01Mode = 0;
    m_nDropItemCount = 1;
    m_nPayItemCount = 0;
    m_nRatioCount = 0;
    m_nDropItemCount2 = 0;
    memset(m_apszDropItem, 0, sizeof(m_apszDropItem));
    g_EventScriptState.OpenLibState();
    m_Reward.Clear();
    m_dw8DC = 0;
}

// 0x92DF00. The members (m_vecNPC, m_Reward, m_vecPayItemCount) and the base follow.
CNormalEvent::~CNormalEvent()
{
    g_EventScriptState.Close();
}

// sub_92DFD0
int CNormalEvent::InsertScriptData(const char* pszScript)
{
    EventScript_LoadFiles();
    std::string strCall;
    strCall.assign(pszScript, strlen(pszScript));
    strCall.append("()", 2);
    if (!g_EventScriptState.DoString(strCall.c_str()))
    {
        if (g_pEventGameServer)
        {
            g_pEventGameServer->Log(0x2000001, "%s - Failed Run Script. Error:%s",
                                    "CNormalEvent::InsertScriptData",
                                    g_EventScriptState.CheckTopString());
        }
        else
        {
            BSMessageBox(NULL, g_EventScriptState.CheckTopString(),
                         "CNormalEvent::InsertScriptData", 0);
        }
        BSAssertFail();
        return 0;
    }
    CQuestScriptData& data = EvData();
    data.m_nNpcSpawnCount = 0;
    data.m_nOtherEventFlag = 0;
    m_nPayItemCount = data.m_nPayItemCount;
    for (int i = 0; i < m_nPayItemCount; ++i)
        m_apszPayItem[i] = data.m_apszPayItem[i];
    m_dwTalkMenuItem = (DWORD)(DWORD_PTR)data.m_pszTalkMenuItem;
    m_by2D = data.m_by768;
    m_byGlobalEvent = data.m_byGlobalEvent;
    m_nAutoQuest = data.m_nAutoQuest;
    m_dwID = data.m_dw758;
    m_nRatioCount = data.m_nRatioCount;
    int nDropCount = data.m_nDropItemCount;
    m_nDropItemCount2 = nDropCount;
    m_apszNPCCodeName[0] = data.m_apszNPC[0];
    m_nDropItemCount = nDropCount;
    for (int i = 0; i < m_nDropItemCount; ++i)
    {
        m_apszDropItem[i] = data.m_apszDropItem[i];
        m_afDropRatio[i] = data.m_afDropRatio[i];
    }
    m_nAutoQuest = data.m_nAutoQuest;
    m_aadwNPCHandler[0][0] = data.m_aadwNPCHandler[0][0];
    m_aadwNPCHandler[0][1] = data.m_aadwNPCHandler[0][1];
    // Every NPC: its code name and its 10 menu texts; the first NPC's texts go to +0x850 each
    // time.
    for (int n = 0; n < data.m_nNPCCount; ++n)
    {
        m_apszNPCCodeName[n] = data.m_apszNPC[n];
        for (int k = 0; k < 10; ++k)
        {
            m_apszMenu0[k] = data.m_aapszMenu[0][k];
            m_apszMenu[10 * n + k] = data.m_aapszMenu[n][k];
        }
    }
    for (int i = 0; i < m_nRatioCount; ++i)
    {
        m_afRatio[i] = data.m_afRatio[i];
        m_afCumRatio[i] = data.m_afCumRatio[i];
    }
    LoadReward(m_dwID);
    CQuestScriptData& data2 = EvData();
    for (int i = 0; i < 6; ++i)
    {
        if (data2.m_apszAnswer[i])
            m_adw878[i] = (DWORD)(DWORD_PTR)data2.m_apszAnswer[i];
    }
    m_nFunctionCount = data2.m_nFunctionCount;
    if (m_nFunctionCount <= 0)
    {
        m_nFunctionCount = 0;
    }
    else
    {
        for (int i = 0; i < 10; ++i)
            m_apszFunction[i] = data2.m_apszFunction[i];
    }
    return 1;
}

int CNormalEvent::CheckPayItems()
{
    for (int i = 0; i < m_nPayItemCount; ++i)
    {
        if (!g_pEventGameServer->IsRefObjCodeName(m_apszPayItem[i]))
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x2000001, "false codename[ ITEM] in Quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, m_apszPayItem[i]);
            return 0;
        }
        if (m_vecPayItemCount.size() != 0 && m_vecPayItemCount[i] == -1)
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x2000001,
                                    "Check each pay item count in Quest : %s[%d]. Item[%s] -> "
                                    "Count[%d]",
                                    m_strCodeName.c_str(), m_dwID, m_apszPayItem[i],
                                    m_vecPayItemCount[i]);
            return 0;
        }
    }
    return 1;
}

// vf18
int CNormalEvent::Slot18(const char* pszScript)
{
    m_nDropItemCount = 1;
    m_byEvent = 1;
    m_nAutoQuest = 1;
    m_byGlobalEvent = 1;
    m_nFunctionCount = 0;
    g_EventScriptState.OpenLibState();
    if (!InsertScriptData(pszScript))
        return 0;
    if (!CheckPayItems())
        return 0;
    SetupNPCs();
    BuildCumulativeRatios();
    if (m_nDropItemCount2 <= 0 || !m_apszDropItem[0] || CheckItemCodeName(m_apszDropItem[0]))
        return 1;
    BSAssertFail();
    return 0;
}

// vf30. The handler table of the event goes into the script data, with the player, the NPC,
// the kind and the NPC's index. With script functions the first (CONVERSATION_SINGLE) runs as
// "<function>(<kind>,\"<NPC name>\")" (1; 0 asserted when it fails). Else kind 0 shows the
// accept text with the two answers (page 10); kind 2 goes by the page: 0 / 3 end the talk, 2
// pays (the reward with m_dw8DC 1, else the pay items; a failure shows the inventory text,
// page 3), 10 with answer 5 shows the achieved text when the player has the drop item (page
// 2; the reward window with m_dw8DC 1) or the not-achieved text (page 0), answer 6 ends the
// talk, other answers assert. eax: the call results; another page: the page; another kind:
// the kind - 2 (the low byte in the binary).
int CNormalEvent::OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pContext = (sQuestMenuContext*)(DWORD_PTR)pPlayer->GetMenuContext();
    int nIndex = FindNPCIndex((DWORD)(DWORD_PTR)pObj);
    CQuestScriptData& data = EvData();
    data.m_aadwNPCHandler[0][0] = 0;
    for (int n = 0; n < 5; ++n)
    {
        data.m_aadwNPCHandler[n][0] = 0;
        data.m_aadwNPCHandler[n][0] = m_aadwNPCHandler[n][0];
    }
    data.m_pPlayer = pPlayer;
    data.m_pObject = pObj;
    data.m_dwEventKind = (DWORD)nKind;
    data.m_nNPCIndex = nIndex;
    if (m_nFunctionCount > 0)
    {
        char szCall[256];
        StringCchPrintfA(szCall, 0x100, "%s(%d,\"%s\")", m_apszFunction[0], nKind,
                         pObj->GetCharName());
        if (!g_EventScriptState.DoString(szCall))
        {
            BSAssertFail();
            return 0;
        }
        return 1;
    }
    DWORD dwHandler = m_aadwNPCHandler[nIndex][0];
    if (nKind == 0)
    {
        pContext->m_dwPage = 10;
        return pPlayer->ShowMenu(m_dwID, 4, (DWORD)(DWORD_PTR)m_psz864,
                                 (DWORD)(DWORD_PTR)&m_adw878[0], 2, dwHandler, 0, 0);
    }
    if (nKind != 2)
        return nKind - 2;
    switch (pContext->m_dwPage)
    {
    case 0:
    case 3:
        pPlayer->TerminateMenu();
        return 0;
    case 2:
        if (m_dw8DC == 1)
        {
            if (GiveReward(pPlayer, pObj))
            {
                pPlayer->TerminateMenu();
                return 0;
            }
            ClearRewardSelection();
        }
        else if (GiveEventItems(pPlayer))
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        pContext->m_dwPage = 3;
        return pPlayer->ShowMenu(m_dwID, 4, (DWORD)(DWORD_PTR)m_psz858,
                                 (DWORD)(DWORD_PTR)&m_adw878[1], 1, dwHandler, 0, 0);
    case 10:
        if (pContext->m_dwResponse == 5)
        {
            if (pPlayer->InquireSameItem(0, (DWORD)(DWORD_PTR)m_apszDropItem[0], 2, (DWORD)-1,
                                         1))
            {
                pContext->m_dwPage = 2;
                const char* pszOk = "SN_TALK_COMMON_OK";
                if (m_dw8DC == 1)
                    return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD)(DWORD_PTR)m_psz85C,
                                                     dwHandler);
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD)(DWORD_PTR)m_psz85C,
                                         (DWORD)(DWORD_PTR)&pszOk, 1, dwHandler, 0, 0);
            }
            pContext->m_dwPage = 0;
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD)(DWORD_PTR)m_psz854,
                                     (DWORD)(DWORD_PTR)&m_adw878[1], 1, dwHandler, 0, 0);
        }
        if (pContext->m_dwResponse == 6)
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        BSAssertFail();
        return 0;
    default:
        return (int)pContext->m_dwPage;
    }
}

// vf40. With at most one script function: slot 164 of the player argument with the talk menu
// item and 1 (its result); else "<GET_AVAILABLE_INTERACTION>()" runs (1; 0 asserted when it
// fails).
int CNormalEvent::OnEvent11(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    CQuestScriptData& data = EvData();
    data.m_pPlayer = pPlayer;
    data.m_pObject = pObj;
    if (m_nFunctionCount <= 1)
        return pPlayer->EnableTalkMenuItem(m_dwTalkMenuItem, 1);
    char szCall[256];
    StringCchPrintfA(szCall, 0x100, "%s()", m_apszFunction[1]);
    if (!g_EventScriptState.DoString(szCall))
    {
        BSAssertFail();
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The event script functions (the script names of the table above). The player is the event
// script data's +0x770, the object +0x774. 0 / 1: the number of results.

// sub_930A30 "SetEventOne" (event ID, talk menu item, global flag, auto (1.0: on), drop item
// count): the event block's head; the function and ratio counts zero.
int SetEventOne(lua_State* L)
{
    EvData().m_dw758 = (DWORD)(__int64)EvNum(1);
    EvData().m_pszTalkMenuItem = EvStr(2);
    EvData().m_byGlobalEvent = (BYTE)EvInt(3);
    EvData().m_nDropItemCount = EvInt(5);
    double dAuto = EvNum(4);
    CQuestScriptData& data = EvData();
    data.m_nAutoQuest = (dAuto == 1.0);
    data.m_nFunctionCount = 0;
    data.m_nRatioCount = 0;
    return 0;
}

// sub_930B70 "SetEventTwo" (count, texts): the menu answers (no bound).
int SetEventTwo(lua_State* L)
{
    int nCount = EvInt(1);
    for (int i = 0; i < nCount; ++i)
        EvData().m_apszAnswer[i] = EvStr(i + 2);
    return 0;
}

// sub_930BE0 "InsertPayItemCodeName" (count, code names).
int InsertPayItemCodeName(lua_State* L)
{
    int nCount = EvInt(1);
    EvData().m_nPayItemCount = nCount;
    for (int i = 0; i < nCount; ++i)
        EvData().m_apszPayItem[i] = EvStr(i + 2);
    return 0;
}

// sub_930C50 "LuaInsertNpc" (count, code names): the NPC list; the menu NPC back to 0.
int LuaInsertNpc(lua_State* L)
{
    int nCount = EvInt(1);
    CQuestScriptData& data = EvData();
    data.m_nNPCCount = nCount;
    data.m_nMenuNPC = 0;
    for (int i = 0; i < nCount; ++i)
        EvData().m_apszNPC[i] = EvStr(i + 2);
    return 0;
}

// sub_930CD0 "InsertPayItemRatio" (count, ratios as floats).
int InsertPayItemRatio(lua_State* L)
{
    int nCount = EvInt(1);
    EvData().m_nRatioCount = nCount;
    for (int i = 0; i < nCount; ++i)
        EvData().m_afRatio[i] = (float)EvNum(i + 2);
    return 0;
}

// sub_930D90 "LuabChkHiSilkEvent" / "LuaChkCurTimeEventItem" / "LuabEnableTalkMenu": 0.
int LuabChkHiSilkEvent(lua_State* L)
{
    g_EventScriptState.PushNumber(0.0);
    return 1;
}

// sub_930DC0 "LuaDisPlayEnableTalkMenuItem" (item, 1: on): slot 164 of the player.
int LuaDisPlayEnableTalkMenuItem(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    const char* pszItem = EvStr(1);
    bool bOn = EvInt(2) == 1;
    if (bOn)
        pPlayer->EnableTalkMenuItem((DWORD)(DWORD_PTR)pszItem, 1);
    else
        pPlayer->EnableTalkMenuItem((DWORD)(DWORD_PTR)pszItem, 0);
    return 0;
}

// sub_930E30 "LuaNpcHandlerNum": the NPC's index of the talk.
int LuaNpcHandlerNum(lua_State* L)
{
    g_EventScriptState.PushNumber((double)EvData().m_nNPCIndex);
    return 1;
}

// sub_930E60 "InsertMenuStringList" (NPC code name, count, count pairs of key and text): the
// menu texts of the next NPC by key. CompareStringA (0x400, 0); the text is read again per
// match.
int InsertMenuStringList(lua_State* L)
{
    static const char* const s_apszKey[5] =
    {
        "EVENT_MENUSTRING_GREETING",                // [0]
        "EVENT_MENUSTRING_REQUEST_ACCEPT_QUEST",    // [5]
        "EVENT_MENUSTRING_NOT_ACHIEVED",            // [1]
        "EVENT_MENUSTRING_INVENTORY_FULL",          // [2]
        "EVENT_MENUSTRING_ACHIEVED",                // [3]
    };
    static const int s_anSlot[5] = { 0, 5, 1, 2, 3 };
    int nNPC = EvData().m_nMenuNPC;
    EvData().m_apszNPC[nNPC] = EvStr(1);
    int nCount = EvInt(2);
    int nArg = 3;
    for (int i = 0; i < nCount; ++i)
    {
        const char* pszName = EvStr(i + nArg++);
        for (int k = 0; k < 5; ++k)
        {
            if (IsEventKey(s_apszKey[k], pszName))
                EvData().m_aapszMenu[nNPC][s_anSlot[k]] = EvStr(i + nArg);
        }
    }
    ++EvData().m_nMenuNPC;
    return 0;
}

// sub_931070 "LuaInquirSameItem" (kind, drop item index, count): slot 137 of the player with
// the drop item code name, -1 and 1 (unsigned).
int LuaInquirSameItem(lua_State* L)
{
    int nKind = EvInt(1);
    int nItem = EvInt(2);
    double dCount = EvNum(3);
    IGObj* pPlayer = EvData().m_pPlayer;
    DWORD dwResult = (DWORD)pPlayer->InquireSameItem(
        (DWORD)nKind, (DWORD)(DWORD_PTR)EvData().m_apszDropItem[nItem], (DWORD)(int)dCount,
        (DWORD)-1, 1);
    g_EventScriptState.PushNumber((double)dwResult);
    return 1;
}

// sub_931180 "LuaShowMenu" (menu text index, event ID, first answer, answer count, handler
// index): slot 84 with the event's menu text of the index.
int LuaShowMenu(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    int nMenu = EvInt(1);
    DWORD dwID = (DWORD)(__int64)EvNum(2);
    int nFirst = EvInt(3);
    int nCount = EvInt(4);
    double dHandler = EvNum(5);
    CNormalEvent* pEvent = FindEventByID(dwID, (CNormalEvent*)(DWORD_PTR)nMenu);   // GS-3670
    ShowEventMenu(pPlayer, pEvent, dwID, (DWORD)(DWORD_PTR)pEvent->m_apszMenu[nMenu], nFirst,
                  nCount, dHandler);
    return 0;
}

// sub_931300 "LuaShowMenuCommon" (unused, event ID, text, first answer, answer count, handler
// index): as LuaShowMenu with the given text.
int LuaShowMenuCommon(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    EvNum(1);
    DWORD dwID = (DWORD)(__int64)EvNum(2);
    const char* pszText = EvStr(3);
    int nFirst = EvInt(4);
    int nCount = EvInt(5);
    double dHandler = EvNum(6);
    CNormalEvent* pEvent = FindEventByID(dwID, (CNormalEvent*)pszText);   // GS-3670
    ShowEventMenu(pPlayer, pEvent, dwID, (DWORD)(DWORD_PTR)pszText, nFirst, nCount, dHandler);
    return 0;
}

// sub_9314E0 "LuaShowEventRewardWindow" (menu text index, event ID, handler index): slot 206
// of the player.
int LuaShowEventRewardWindow(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    int nMenu = EvInt(1);
    DWORD dwID = (DWORD)(__int64)EvNum(2);
    double dHandler = EvNum(3);
    CNormalEvent* pEvent = FindEventByID(dwID, (CNormalEvent*)(DWORD_PTR)nMenu);   // GS-3670
    DWORD dwHandler = pEvent->GetNPCHandler((int)dHandler);
    pPlayer->ShowRewardWindow(dwID, 4, (DWORD)(DWORD_PTR)pEvent->m_apszMenu[nMenu], dwHandler);
    return 0;
}

// sub_9315F0 "LuabSetPayEvent" (event ID): the event's reward to the player
// (GiveRewardOk with the object). 1 / 0.
int LuabSetPayEvent(lua_State* L)
{
    BOOL bResult = FALSE;
    IGObj* pPlayer = EvData().m_pPlayer;
    IGObj* pObject = EvData().m_pObject;
    double dID = EvNum(1);
    CNormalEvent* pEvent =
        FindEventByID((DWORD)(__int64)dID, (CNormalEvent*)pObject);   // GS-3670
    if (pEvent)
        bResult = pEvent->GiveRewardOk(pObject, pPlayer);
    g_EventScriptState.PushNumber((double)bResult);
    return 1;
}

// sub_9316E0 "LuaEngageBuffSkill" (two code names): slot 200 of the player. Returns 1 without
// pushing a result.
int LuaEngageBuffSkill(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    const char* psz1 = EvStr(1);
    const char* psz2 = EvStr(2);
    pPlayer->EngageBuffSkill((DWORD)(DWORD_PTR)psz1, (DWORD)(DWORD_PTR)psz2);
    return 1;
}

// sub_931730 "LuaIsActiveBuff" (code name): slot 204 of the player == 1.
int LuaIsActiveBuff(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    const char* psz = EvStr(1);
    BOOL bActive = pPlayer->IsActiveBuff((DWORD)(DWORD_PTR)psz) == 1;
    g_EventScriptState.PushNumber((double)bActive);
    return 1;
}

// sub_931790 "LuaRanged_rand_n" (min, max): (int)(random float 0 .. 1 * (max - min) + min).
int LuaRanged_rand_n(lua_State* L)
{
    int nMin = EvInt(1);
    int nMax = EvInt(2);
    float fUnit = (float)((double)rand() / 32767.0);
    int nValue = (int)(fUnit * (double)(nMax - nMin) + (double)nMin);
    g_EventScriptState.PushNumber((double)nValue);
    return 1;
}

// sub_931870 "LuaGetItemSize": 5.
int LuaGetItemSize(lua_State* L)
{
    g_EventScriptState.PushNumber(5.0);
    return 1;
}

// sub_9318A0 "LuaSetCurPage" (page, template Q054): the page of the player's menu context.
int LuaSetCurPage(lua_State* L)
{
    sQuestMenuContext* pContext =
        (sQuestMenuContext*)(DWORD_PTR)EvData().m_pPlayer->GetMenuContext();
    pContext->m_dwPage = (DWORD)EvInt(1);
    return 0;
}

// sub_9318F0 "LuaFindEmptySlotNum" (kind): slot 138 of the player; the WORD it wrote.
int LuaFindEmptySlotNum(lua_State* L)
{
    double dKind = EvNum(1);
    IGObj* pPlayer = EvData().m_pPlayer;
    DWORD dwSlot = 0;
    pPlayer->FindEmptySlotNum((DWORD)(int)dKind, (DWORD)(DWORD_PTR)&dwSlot);
    g_EventScriptState.PushNumber((double)(WORD)dwSlot);
    return 1;
}

// sub_931970 "LuaAddItem_EXT" (event ID, kind, count, the fourth .. sixth values, pay item
// number 1 ..): slot 139 of the player with the event's pay item; 1 when the result WORD is 1.
// The fourth value is a BYTE in a register with stack upper bytes in the binary (the plain
// BYTE here).
int LuaAddItem_EXT(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    int nResult = 1;
    DWORD dwResult = 0;
    int nID = EvInt(1);
    int nKind = EvInt(2);
    int nCount = EvInt(3);
    BYTE by4 = (BYTE)EvInt(4);
    int n5 = EvInt(5);
    int n6 = EvInt(6);
    int nItem = EvInt(7);
    CNormalEvent* pEvent = FindEventByID((DWORD)nID, (CNormalEvent*)(DWORD_PTR)nKind); // GS-3670
    const char* pszCodeName = pEvent->GetPayItem((BYTE)(nItem - 1));
    pPlayer->AddItem_EXT(nKind, pszCodeName, nCount, &dwResult, by4, n5, n6, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
        nResult = 0;
    g_EventScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_931B70 "LuaGetEventID" (template Q050): the talk kind (unsigned).
int LuaGetEventID(lua_State* L)
{
    g_EventScriptState.PushNumber((double)EvData().m_dwEventKind);
    return 1;
}

// sub_931BB0 "LuaGetDropItemCount" (template Q048).
int LuaGetDropItemCount(lua_State* L)
{
    g_EventScriptState.PushNumber((double)EvData().m_nDropItemCount);
    return 1;
}

// sub_931C00 "LuaRanged_rand_f" (min, max): random float 0 .. 1 * (max - min) + min (stored
// as a float).
int LuaRanged_rand_f(lua_State* L)
{
    int nMin = EvInt(1);
    int nMax = EvInt(2);
    float fUnit = (float)((double)rand() / 32767.0);
    float fValue = (float)(fUnit * (double)(nMax - nMin) + (double)nMin);
    g_EventScriptState.PushNumber((double)fValue);
    return 1;
}

// sub_931CA0 "LuaGetPayItemRatio" (index): the ratio of the event block.
int LuaGetPayItemRatio(lua_State* L)
{
    double dIndex = EvNum(1);
    g_EventScriptState.PushNumber((double)EvData().m_afRatio[(int)dIndex]);
    return 1;
}

// sub_931CF0 "LuaGetPayItemCount" (template Q048).
int LuaGetPayItemCount(lua_State* L)
{
    g_EventScriptState.PushNumber((double)EvData().m_nPayItemCount);
    return 1;
}

// sub_931D20 "LuaDelItem_EXT" (five values; the second as a BYTE): slot 140 of the player ==
// 1.
int LuaDelItem_EXT(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    int n1 = EvInt(1);
    BYTE by2 = (BYTE)EvInt(2);
    int n3 = EvInt(3);
    int n4 = EvInt(4);
    double d5 = EvNum(5);
    DWORD dwResult = 0;
    BOOL bResult = pPlayer->DelItem_EXT((DWORD)n1, by2, (DWORD)n3, (DWORD)(DWORD_PTR)&dwResult,
                                        (DWORD)n4, (DWORD)(int)d5) == 1;
    g_EventScriptState.PushNumber((double)bResult);
    return 1;
}

// sub_931E60 "LuaRangedRand": rand() % 101.
int LuaRangedRand(lua_State* L)
{
    int nValue = rand() % 101;
    g_EventScriptState.PushNumber((double)nValue);
    return 1;
}

// sub_931EA0 "LuaRangedRandMinMax" (min, max): min + abs(rand()) % (max - min + 1) (unsigned).
int LuaRangedRandMinMax(lua_State* L)
{
    int nMin = EvInt(1);
    int nMax = EvInt(2);
    DWORD dwValue = (DWORD)(nMin + abs(rand()) % (nMax - nMin + 1));
    g_EventScriptState.PushNumber((double)dwValue);
    return 1;
}

// sub_931F30 "LuaNpcMethodCanAchieveEvent" (event ID, NPC number 1 ..): the object (NPC) gets
// the handlers of the events 1 and 11 (into the script data's first two handlers and the
// event's), the interaction 2, the NPC's greeting as its talk menu title and the event's name
// as its talk menu item (both copied into a 300-byte stack buffer).
// BUG(GS-3811): both calls get the address of the stack buffer; an NPC that keeps the pointer
// (CGObjNPCNPC::SetTalkMenuTitle stores it) holds a dangling pointer after the return.
int LuaNpcMethodCanAchieveEvent(lua_State* L)
{
    IGObj* pNPC = EvData().m_pObject;
    int nID = EvInt(1);
    double dNPC = EvNum(2);
    CNormalEvent* pEvent = FindEventByID((DWORD)nID, (CNormalEvent*)(DWORD_PTR)(int)dNPC); // GS-3670
    CQuestScriptData& data = EvData();
    data.m_aadwNPCHandler[0][0] = (DWORD)(DWORD_PTR)pNPC->RegisterEventHandler(1, nID, 1);
    data.m_aadwNPCHandler[0][1] = (DWORD)(DWORD_PTR)pNPC->RegisterEventHandler(1, nID, 11);
    pEvent->SetHandlerValue(0, EvData().m_aadwNPCHandler[0][0])
        ->SetHandlerValue(1, data.m_aadwNPCHandler[0][1]);
    pNPC->AddAvailableInteraction(2);
    char szText[308];
    StringCchCopyA(szText, 300, pEvent->m_apszMenu[10 * (int)dNPC - 10]);
    pNPC->SetTalkMenuTitle((DWORD)(DWORD_PTR)szText);
    StringCchCopyA(szText, 300, pEvent->GetName());
    pNPC->RegisterTalkMenuItem((DWORD)(DWORD_PTR)szText, EvData().m_aadwNPCHandler[0][0], 0);
    return 0;
}

// sub_932110 "LuaInsertDropItem" (count, count pairs of code name and ratio): the drop items
// (their count comes from SetEventOne).
int LuaInsertDropItem(lua_State* L)
{
    int nCount = EvInt(1);
    for (int i = 0; i < nCount; ++i)
    {
        EvData().m_apszDropItem[i] = EvStr(2 * i + 2);
        EvData().m_afDropRatio[i] = (float)EvNum(2 * i + 3);
    }
    return 0;
}

// sub_9321A0 "LuaSetEventMultiNpc" (n, the arguments 2 .. n - 1 read and dropped, then the drop
// item, its ratio and two answers).
int LuaSetEventMultiNpc(lua_State* L)
{
    int n = EvInt(1);
    for (int i = 2; i < n; ++i)
        EvStr(i);
    EvData().m_apszDropItem[0] = EvStr(n + 2);
    EvData().m_afDropRatio[0] = (float)EvNum(n + 3);
    EvData().m_apszAnswer[0] = EvStr(n + 4);
    EvData().m_apszAnswer[1] = EvStr(n + 5);
    return 0;
}

// sub_9322F0 "LuaInsertEvent" (value, name, name; template Q052): one entry of ListA (the
// event list).
int LuaInsertEvent(lua_State* L)
{
    double dValue = EvNum(1);
    int nCount = EvData().m_ListA.m_nCount;
    EvData().m_ListA.m_dw00 = (DWORD)(int)dValue;
    PushEventName(EvData().m_ListA.m_vec18, EvStr(2));
    PushEventName(EvData().m_ListA.m_vecName, EvStr(3));
    EvData().m_ListA.m_nCount = nCount + 1;
    return 0;
}

// sub_932490 "LuaGetCountEmptyInventory" (unused, value): slot 199 of the player (0, a local,
// 13, the value).
int LuaGetCountEmptyInventory(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    EvNum(1);
    double d2 = EvNum(2);
    DWORD dwOut = 0;
    int nCount = pPlayer->CountEmptyInventory(0, (DWORD)(DWORD_PTR)&dwOut, 13, (DWORD)(int)d2);
    g_EventScriptState.PushNumber((double)nCount);
    return 1;
}

// sub_932520 "LuaCompareGold" (gold): slot 90 of the player.
int LuaCompareGold(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    double dGold = EvNum(1);
    int nResult = pPlayer->CompareGold((DWORD)(int)dGold);
    g_EventScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_932580 "LuaOffGold" (amount, three values): slot 91 of the player.
int LuaOffGold(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    int nAmount = EvInt(1);
    int n2 = EvInt(2);
    int n3 = EvInt(3);
    double d4 = EvNum(4);
    pPlayer->OffsetGold((__int64)nAmount, n2, n3, (int)d4);
    return 0;
}

// sub_932640 "LuaInsertFunctionStringList" (count, count pairs of key and function name): the
// script functions by key. CompareStringA (0x400, 0).
int LuaInsertFunctionStringList(lua_State* L)
{
    static const char* const s_apszKey[4] =
    {
        "CONVERSATION_SINGLE", "GET_AVAILABLE_INTERACTION", "EVENT_NPC_SPWAN", "EVENT_TIMER",
    };
    int nCount = EvInt(1);
    EvData().m_nFunctionCount = nCount;
    int nArg = 2;
    for (int i = 0; i < nCount; ++i)
    {
        const char* pszName = EvStr(i + nArg++);
        for (int k = 0; k < 4; ++k)
        {
            if (IsEventKey(s_apszKey[k], pszName))
                EvData().m_apszFunction[k] = EvStr(i + nArg);
        }
    }
    return 0;
}

// sub_9327D0 "LuaSetNpcTalkMenu" (event ID, item, unused, title): for an NPC (slot 9) as the
// script's player: the title "SN_TALK_QEV_EVENT_090121_D", the interaction 29, the handler of
// event 1, then the title and the talk menu item with that handler.
int LuaSetNpcTalkMenu(lua_State* L)
{
    IGObj* pNPC = EvData().m_pPlayer;
    DWORD dwID = (DWORD)(__int64)EvNum(1);
    const char* pszItem = EvStr(2);
    EvStr(3);
    const char* pszTitle = EvStr(4);
    if (pNPC->IsNPCNPC())
    {
        pNPC->SetTalkMenuTitle((DWORD)(DWORD_PTR)"SN_TALK_QEV_EVENT_090121_D");
        pNPC->AddAvailableInteraction(29);
        DWORD dwHandler = (DWORD)(DWORD_PTR)pNPC->RegisterEventHandler(1, dwID, 1);
        pNPC->SetTalkMenuTitle((DWORD)(DWORD_PTR)pszTitle);
        pNPC->RegisterTalkMenuItem((DWORD)(DWORD_PTR)pszItem, dwHandler, 0);
    }
    return 0;
}

// sub_9328C0 "LuaSetEventTimer" (event ID, interval): Quest::CGameServer slot 2 (AddTimer).
// The event search has no use.
int LuaSetEventTimer(lua_State* L)
{
    DWORD dwID = (DWORD)(__int64)EvNum(1);
    double dInterval = EvNum(2);
    FindEventByID(dwID, NULL);
    g_pEventGameServer->AddTimer(dwID, (DWORD)(__int64)dInterval);
    return 0;
}

// sub_9329A0 "LuaDeleteNpc" (event ID): the script's player (an NPC) gets a handler of event
// 1, dies (SetLifeState 3, 255, 0.0) and drops that handler.
int LuaDeleteNpc(lua_State* L)
{
    double dID = EvNum(1);
    IGObj* pNPC = EvData().m_pPlayer;
    void* pHandler = pNPC->RegisterEventHandler(1, (DWORD)(int)dID, 1);
    pNPC->SetLifeState(3, 255, 0.0f);
    pNPC->UnregisterEventHandler((DWORD)(DWORD_PTR)pHandler);
    return 0;
}

// sub_932A20 "LuaSpawnObject" (code name, -, use the script data's place, x, y, z, -, range,
// -, -, -, region, -, tactics ID, nest ID, -, -; the dropped arguments are read): two places
// (the given position and region, or both the script data's place +0x780), the second moved
// by EventScript_RandomizeSpawnPos (range, at least the range away); the first goes by value
// to an empty function. With a reference object of the code name's ID or a nest of the ID,
// or when both places get a cell (region manager slot 11), slot 12 (ResolveMove 0, 1) runs on
// them. Nothing is spawned. 0 (at once for a code name without reference object).
int LuaSpawnObject(lua_State* L)
{
    GOBJ_PLACE placeTo;
    placeTo.x = placeTo.y = placeTo.z = 0.0f;
    placeTo.dw00 = 0;
    placeTo.dw04 = 0;
    placeTo.wRegionID = 0;
    placeTo.w0A = 0;        // not set in the binary (stack value)
    GOBJ_PLACE placeFrom;
    placeFrom.x = placeFrom.y = placeFrom.z = 0.0f;
    placeFrom.dw00 = 0;
    placeFrom.dw04 = 0;
    placeFrom.wRegionID = 0;
    placeFrom.w0A = 0;      // not set in the binary (stack value)
    const char* pszCodeName = EvStr(1);
    EvNum(2);
    BYTE byUseData = (BYTE)EvInt(3);
    placeFrom.x = (float)EvNum(4);
    placeFrom.y = (float)EvNum(5);
    placeFrom.z = (float)EvNum(6);
    EvNum(7);
    float fRange = (float)EvNum(8);
    EvInt(9);
    EvNum(10);
    EvNum(11);
    WORD wRegionID = (WORD)EvInt(12);
    EvNum(13);
    int nTactics = EvInt(14);
    int nNest = EvInt(15);
    EvNum(16);
    EvInt(17);
    if (!byUseData)
    {
        placeTo.wRegionID = wRegionID;
        placeTo.x = placeFrom.x;
        placeFrom.wRegionID = wRegionID;
        placeTo.y = placeFrom.y;
        placeTo.z = placeFrom.z;
    }
    else
    {
        const GOBJ_PLACE& place = EvData().m_Place;
        placeTo = place;
        placeFrom = place;
    }
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(pszCodeName));
    if (!pRefObj)
        return 0;
    EventScript_RandomizeSpawnPos(&placeTo.pos, fRange, &placeTo.wRegionID, fRange);
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    RefObjCommonRow* pRow = pRef->FindRefObj(*(const int*)(pRefObj + 0x08));
    pRef = GetSingleton_CGameReferenceData();
    pRef->FindRefObj(*(const int*)(pRefObj + 0x08));
    pRef = GetSingleton_CGameReferenceData();
    RefNestRow* pNestRow = MapFindValue(pRef->m_mapNest, (DWORD)nNest);
    pRef = GetSingleton_CGameReferenceData();
    pRef->FindTactics((DWORD)nTactics);
    g_pRegionManager->ResolveCell(&placeFrom, NULL);
    g_pRegionManager->ResolveCell(&placeTo, NULL);
    if (pRow || pNestRow ||
        (g_pRegionManager->ResolveCell(&placeFrom, NULL) &&
         g_pRegionManager->ResolveCell(&placeTo, NULL)))
    {
        g_pRegionManager->ResolveMove(0, 1, &placeFrom, &placeTo, NULL, NULL);
    }
    return 0;
}

// sub_932EF0 "LuaGiveEventPoint_EXP_Gold" (experience, SP experience, gold): slot 92 of the
// player (its own game ID; both values as 64 bits), with SP experience above 0 the log 240
// (g_pEventListGameServer slot 34 with the SP experience and the remaining skill points),
// slot 91 for the gold (1, 1, 1), then a backup (128, 0) when anything was given.
int LuaGiveEventPoint_EXP_Gold(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    bool bGiven = false;
    int nExp = EvInt(1);
    int nSPExp = EvInt(2);
    int nGold = EvInt(3);
    if (nExp || nSPExp)
    {
        pPlayer->OffsetExpPoint((int)pPlayer->GetGameID(), (DWORD)nExp, nExp >> 31, nSPExp,
                                nSPExp >> 31, 0);
        bGiven = true;
        if (nSPExp > 0)
        {
            g_pEventListGameServer->LogChar(pPlayer, 240, (DWORD)nSPExp,
                                            (DWORD)pPlayer->GetRemainSkillPoint(), NULL);
        }
    }
    if (nGold)
    {
        pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
        pPlayer->BackupData(128, 0);
    }
    else if (bGiven)
    {
        pPlayer->BackupData(128, 0);
    }
    return 0;
}

// sub_933010 "LuaEventInQuireSameItem" (kind, code name, count, value; template Q053): slot 137
// of the player with 1.
int LuaEventInQuireSameItem(lua_State* L)
{
    IGObj* pPlayer = EvData().m_pPlayer;
    int n1 = EvInt(1);
    const char* pszCodeName = EvStr(2);
    int n3 = EvInt(3);
    double d4 = EvNum(4);
    int nResult = pPlayer->InquireSameItem((DWORD)n1, (DWORD)(DWORD_PTR)pszCodeName, (DWORD)n3,
                                           (DWORD)(int)d4, 1);
    g_EventScriptState.PushNumber((double)nResult);
    return 1;
}
