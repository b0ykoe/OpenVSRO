#pragma once

#include <winsock2.h>
#include <windows.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataQuest.h"          // CReferenceData::FindQuestReward
#include "ServerCommon/ReferenceData.h"         // RefQuestReward, RefQuestRewardItemsRow
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"               // GOBJ_PARTY_INFO
#include "SR_GameServer/GObjPC.h"                 // GAMEWORLD_CREATE_REQUEST, CGObjPC
#include "SR_GameServer/QuestGameServer.h"    // Quest::CGameServer::LogChar
#include "SR_GameServer/Quest/BasicQuest.h"     // CBasicQuest (UpdateKindContents, GiveSlotReward)
#include "SR_GameServer/Quest/MissionBase.h"    // CMissionBase::OnEvent (TombKill)
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward

// QuestScriptUtil.h: shapes the C++ quest objects of the quest scripts repeat (CQNO_WC_SOLDIER_SO_1,
// CQNO_WC_PRIEST3_1, CQSP_ALL_POTION_*). Each quest .obj of the binary has its own copy of these
// bodies (no shared function); they are inline helpers here, not functions of the binary.

// The menu context of a player (IGObj::GetMenuContext; packed, the DWORDs at +1 / +5).
#pragma pack(push, 1)
struct sQuestMenuContext
{
    BYTE    m_by00;                 // +0
    DWORD   m_dwPage;               // +1 the page of the talk the quest shows
    DWORD   m_dwResponse;           // +5 the answer of the player (5: accept / next)
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(sQuestMenuContext, m_dwResponse) == 5);

// The volatile quest data of a player (IGObj::GetVolatileQuestData) the quests keep their player
// event handlers in (IGObj::RegisterEventHandler(1, quest ID, event)); a quest uses the entries of
// the events it waits for.
struct sQuestPlayerHandlers
{
    DWORD_PTR m_dwEvent04;            // +00 event 4 (a monster killed)
    DWORD_PTR m_dwEvent09;            // +04 event 9 (an item picked up)
    DWORD_PTR m_dwEvent14;            // +08 event 14 (the second timer)
    DWORD_PTR m_dwEvent15;            // +0C event 15 (an item used)
    DWORD_PTR m_dwEvent21;            // +10 event 21 (the contents refreshed)
};

C_ASSERT(sizeof(sQuestPlayerHandlers) == 0x14);

namespace QuestScript
{

// The quest data of the player (IGObj::GetQuestData), NULL without one.
template <typename T>
inline T* GetQuestData(IGObj* pObj, DWORD dwQuestID)
{
    return (T*)pObj->GetQuestData(dwQuestID);
}

inline sQuestPlayerHandlers* GetPlayerHandlers(IGObj* pObj, DWORD dwQuestID)
{
    return (sQuestPlayerHandlers*)pObj->GetVolatileQuestData(dwQuestID);
}

inline sQuestMenuContext* GetMenuContext(IGObj* pObj)
{
    return (sQuestMenuContext*)pObj->GetMenuContext();
}

// IGObj::ShowMenu with the text and its answers (kind 4; the handler of the NPC's event 1).
inline int ShowMenu(IGObj* pObj, DWORD dwQuestID, const char* pszText, const char** ppszAnswer,
                    int nAnswerCount, DWORD_PTR dwHandler)
{
    return pObj->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                          (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// IGObj::InquireSameItem of the code name: nMode 0 the slot of a stack, 1 the count of that
// stack, 2 the count of every stack; dwArg4 0 or -1 (the scripts pass both).
inline int InquireItem(IGObj* pObj, const char* pszCodeName, DWORD dwMode, DWORD dwArg4)
{
    return pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, dwMode, dwArg4, 1);
}

// IGObj::DelItem_EXT of the slot (the last argument as the caller passes it); the WORD result.
inline WORD DeleteItem(IGObj* pObj, int nSlot, int nCount, DWORD dwArg6)
{
    DWORD dwResult = 0;
    pObj->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult, 0, dwArg6);
    return (WORD)dwResult;
}

// The quest is in progress (status 1, 7 or 8).
inline BOOL IsInProgress(IGObj* pObj, DWORD dwQuestID)
{
    return pObj->GetQuestStatus(dwQuestID) == 1 || pObj->GetQuestStatus(dwQuestID) == 7 ||
           pObj->GetQuestStatus(dwQuestID) == 8;
}

// The NPC ID of every code name sent to the player (IGObj::UpdateQuestNpcID). The hash map
// lookup of CReferenceData::FindObjByCodeName is inlined in the binary; a missing code name
// (or a NULL object) asserts and ends the loop.
inline void SendNpcIDs(IGObj* pObj, DWORD dwQuestID, const std::vector<std::string>& vecName)
{
    for (std::vector<std::string>::const_iterator it = vecName.begin(); it != vecName.end(); ++it)
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        const BYTE* pRefObj = g_pGameReferenceData->FindObjByCodeName(*it);
        if (!pRefObj)
        {
            BSAssertFail();
            return;
        }
        // the object's ID
        pObj->UpdateQuestNpcID(dwQuestID, (DWORD)((const RefObjCommon*)pRefObj)->ID);
    }
}

// The reward block filled from the _RefQuestReward row (the head of every LoadReward).
inline void CopyQuestReward(sQuestReward* pReward, const RefQuestReward* pRow)
{
    pReward->m_nGold = (int)pRow->dw08;
    pReward->m_nExp = (int)pRow->dw0C;
    pReward->m_nSPExp = (int)pRow->dw10;
    pReward->m_by3DB = pRow->b39;
    pReward->m_byType = pRow->b04;
    pReward->m_byItemCount = pRow->b05;
    pReward->m_dwSkillPoint = pRow->dw14;
    pReward->m_n30 = pRow->n18;
    pReward->m_strQuestCodeName.assign(pRow->QuestCodeName, 0, std::string::npos);
    pReward->m_by50 = pRow->b38;
}

// A reward group item from a _RefQuestRewardItems row.
inline sQuestRewardGroupItem* NewRewardGroupItem(const RefQuestRewardItemsRow* pRow)
{
    sQuestRewardGroupItem* pItem = new sQuestRewardGroupItem;
    pItem->m_str00.assign(pRow->str0C, 0, std::string::npos);
    pItem->m_dw1C = pRow->dw28;
    pItem->m_dw20 = pRow->dw2C;
    pItem->m_dwItemObjID = pRow->ItemObjID;
    pItem->m_strRentCodeName.assign(pRow->str30, 0, std::string::npos);
    return pItem;
}

// The reward block from _RefQuestReward and every row of _RefQuestRewardItems into the groups 1
// .. 5 of the block (the reward loaders of the CQSP_ALL_POTION_* quests, 0x88C4A0 / 0x88FD70).
// The group of a key is looked up with find (0x5A2090, named STL_tree_LowerBound_3 in the
// database); a missing group is made new. A row whose name (str0C) and dw28 an item of the group
// already has is skipped. Group 0 is skipped; a group above 5 ends the load with 0
// (the reward block stays as filled so far). The row (TRUE) or 0 without a _RefQuestReward row.
inline int LoadRewardGroups(DWORD dwQuestID, sQuestReward* pReward)
{
    if (!g_pGameReferenceData)
        BSAssertFail();
    RefQuestReward* pRow = ((CReferenceData*)g_pGameReferenceData)->FindQuestReward(dwQuestID);
    if (!pRow)
        return 0;
    CopyQuestReward(pReward, pRow);
    if (!g_pGameReferenceData)
        BSAssertFail();
    CReferenceData::RefQuestRewardItemGroupMap* pGroups =
        ((CReferenceData*)g_pGameReferenceData)->FindQuestRewardItems(dwQuestID);
    if (!pGroups)
        return 1;
    typedef std::vector<sQuestRewardGroupItem*> GroupVector;
    for (CReferenceData::RefQuestRewardItemGroupMap::iterator itGroup = pGroups->begin();
         itGroup != pGroups->end(); ++itGroup)
    {
        BYTE byGroup = itGroup->first;
        CReferenceData::RefQuestRewardItemList* pList = itGroup->second;
        if (!byGroup)
            continue;
        if (byGroup > 5)
            return 0;
        sQuestReward::GroupMap::iterator it = pReward->m_mapGroup.find(byGroup);
        if (it == pReward->m_mapGroup.end())
        {
            GroupVector* pVec = new GroupVector;
            for (CReferenceData::RefQuestRewardItemList::iterator itRow = pList->begin();
                 itRow != pList->end(); ++itRow)
            {
                pVec->push_back(NewRewardGroupItem(itRow->second));
            }
            pReward->m_mapGroup.insert(sQuestReward::GroupMap::value_type(byGroup, pVec));
            continue;
        }
        GroupVector* pVec = it->second;
        for (CReferenceData::RefQuestRewardItemList::iterator itRow = pList->begin();
             itRow != pList->end(); ++itRow)
        {
            const RefQuestRewardItemsRow* pItemRow = itRow->second;
            BOOL bFound = FALSE;
            for (GroupVector::iterator itItem = pVec->begin(); itItem != pVec->end(); ++itItem)
            {
                if ((*itItem)->m_str00 == pItemRow->str0C && (*itItem)->m_dw1C == pItemRow->dw28)
                {
                    bFound = TRUE;
                    break;
                }
            }
            if (!bFound)
                pVec->push_back(NewRewardGroupItem(pItemRow));
        }
    }
    return 1;
}

// Every stack of the item code name deleted from the player (the drop of the CQSP_ALL_POTION_*
// quests): TRUE; FALSE (asserted) when a deletion fails.
inline BOOL DeleteAllItems(IGObj* pObj, const char* pszCodeName)
{
    for (int nTotal = InquireItem(pObj, pszCodeName, 2, (DWORD)-1); nTotal > 0; )
    {
        int nCount = InquireItem(pObj, pszCodeName, 1, (DWORD)-1);
        if (!nCount)
            break;
        int nSlot = InquireItem(pObj, pszCodeName, 0, (DWORD)-1);
        if (DeleteItem(pObj, nSlot, nCount, 0) != 1)
        {
            BSAssertFail();
            return FALSE;
        }
        nTotal -= nCount;
    }
    return TRUE;
}

// sub_8C8620 (C127): the slot 3 (OnAccepted) of CQNO_EU_EASTEU_1, CQNO_CA_WAREHOUSE_1 / 3,
// CQNO_EU_EASTEU_19, CQNO_EU_IVY_2 and CQNO_TQ_ORNAMENT_3 (one body in the binary, identical
// code folding; each class's slot 3 forwards here): a running quest (1 / 7 / 8) clears the
// data +4 (the time bar), saves and resumes (slot 58). eax: the third status read when not
// running, 0 without quest data, else slot 58's.
inline int ResumeWithoutTimeBar(CBasicQuest* pQuest, IGObj* pPlayer)
{
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 1 && pPlayer->GetQuestStatus(pQuest->m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
        if (byStatus != 8)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    pData->m_byRemainTime = 0;
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    return pQuest->ResumeQuest(pPlayer);
}

// Every stack of the item deleted from the player by the stack counts (slot 103 of
// CQNO_EU_EASTEU_1 / CQNO_CA_WAREHOUSE_1 / 3, group Q037; one copy per quest in the binary,
// C127): while InquireSameItem 1 gives a count, the slot of a stack (0) loses that count
// (DelItem_EXT). TRUE when no stack is left, FALSE when a deletion fails.
inline BOOL DeleteStacksByCount(IGObj* pObj, const char* pszCodeName)
{
    int nCount = InquireItem(pObj, pszCodeName, 1, (DWORD)-1);
    while (nCount)
    {
        int nSlot = InquireItem(pObj, pszCodeName, 0, (DWORD)-1);
        if (DeleteItem(pObj, nSlot, nCount, 0) != 1)
            return FALSE;
        nCount = InquireItem(pObj, pszCodeName, 1, (DWORD)-1);
    }
    return TRUE;
}

// The contents strings of the quest's missions of one kind (the handler loop of the kill quests
// CQNO_RM_MEETROC_6, CQNO_RM_FLYSHIP1_3, ...: m_vecMissionHandler gives the count, m_vecMission.at
// the mission; inlined in each slot): UpdateQuestContentsString(quest, argument 2, the mission's
// contents, 1, its bit of wMask done, 0, 0, argument 8, dwArg9). Argument 2 is the mission's
// m_by08 (bByIndex: the loop index); argument 8 is nArg8, or for -1 "the bit not done". The
// binary passes the BYTE values in registers whose high bytes hold other values (the callee
// reads the low byte); the rewrite passes the plain values.
inline void UpdateKindContents(IGObj* pPlayer, CBasicQuest* pQuest, DWORD dwKind, WORD wMask,
                               BOOL bByIndex, int nArg8, DWORD dwArg9)
{
    for (size_t i = 0; i < pQuest->m_vecMissionHandler.size(); ++i)
    {
        sQuestMissionHead* pMission = pQuest->m_vecMission.at(i);
        if (pMission->m_dw09 != dwKind)
            continue;
        BOOL bDone = (wMask & (1 << pMission->m_by08)) != 0;
        DWORD dwArg8 = nArg8 < 0 ? (DWORD)!bDone : (DWORD)nArg8;
        pPlayer->UpdateQuestContentsString(pQuest->m_dwID, bByIndex ? (DWORD)i : pMission->m_by08,
                                           pMission->m_dw0D, 1, (DWORD)bDone, 0, 0, dwArg8, dwArg9);
    }
}

// The reward of the tutorial quests with reward slots (slot 67 of CQTUTORIAL2_CH_3 / CH_6 and the
// copies of group Q016: one body each in the binary, only the extra items differ): without a
// reward 1. The slot items are given only in the pay step 1 (a WORD result other than 1 ends with
// 0); kind 1 gives entry 0 of the slot, kind 2 the entry of the equipped weapon type. Then the
// extra items (pfnGiveExtra; FALSE ends with 0), the pay steps 2 (exp / SP with the NPC's game
// ID), 3 (gold, at most 10000000), 4 (the inventory expansion) and 8, the backup and log 204.
typedef BOOL (*PFN_GIVE_EXTRA_ITEMS)(DWORD* pdwResult, IGObj* pPlayer);

inline int GiveSlotReward(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pNPC,
                          PFN_GIVE_EXTRA_ITEMS pfnGiveExtra)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(pQuest->m_dwID);
    DWORD dwResult = 0;
    sQuestReward* pReward = pQuest->GetReward(pPlayer);
    if (!pReward)
        return 1;
    for (int nSlot = 0; nSlot < 10; ++nSlot)
    {
        int nCount = (int)pReward->m_adw38B[nSlot];
        if (nCount <= 0 || pData->m_byPayStep != 1)
            continue;
        DWORD dwKind = pReward->m_adw3B3[nSlot];
        if (dwKind == 1)
        {
            pPlayer->AddItem_EXT(0, (const char*)pReward->m_aadwSlotItem[nSlot][0], nCount,
                                 &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        }
        else if (dwKind == 2)
        {
            BYTE abWeapon[4];
            int nIndex = 0;
            pPlayer->GetEquipedWeaponType((DWORD_PTR)abWeapon, (DWORD_PTR)&nIndex);
            pPlayer->AddItem_EXT(0, (const char*)pReward->m_aadwSlotItem[nSlot][nIndex],
                                 nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        }
        else
        {
            continue;
        }
        if ((WORD)dwResult != 1)
            return 0;
    }
    if (!pfnGiveExtra(&dwResult, pPlayer))
        return 0;
    pData->m_byPayStep = 2;
    if (pReward->m_nExp > 0 || pReward->m_nSPExp > 0)
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)pReward->m_nExp, pReward->m_nExp >> 31,
                                pReward->m_nSPExp, pReward->m_nSPExp >> 31, 0);
    pData->m_byPayStep = 3;
    int nGold = pReward->m_nGold;
    if (nGold > 0)
    {
        if (nGold >= 10000000)
            nGold = 10000000;
        pReward->m_nGold = nGold;
        pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
    }
    pData->m_byPayStep = 4;
    if (pReward->m_by3DB)
        pPlayer->ExpandInventory2(pReward->m_by3DB);
    pData->m_byPayStep = 8;
    pPlayer->BackupData(128, 0);
    g_pEventGameServer->LogChar(pPlayer, 204, pQuest->m_dwID, 0, 0);
    return 1;
}

// The pay check of the same quests (slot 66): the dry run of the slot items (AddItem_EXT with the
// test flag 1; every slot with a count counts one stack, a failing one ends with 0), then the
// free slots against the stacks plus nExtraItems (the extra items of slot 67).
inline int CanPaySlotReward(CBasicQuest* pQuest, IGObj* pPlayer, int nExtraItems)
{
    pPlayer->GetQuestData(pQuest->m_dwID);
    DWORD dwResult = 0;
    int nStacks = 0;
    sQuestReward* pReward = pQuest->GetReward(pPlayer);
    if (!pReward)
        return 0;
    for (int nSlot = 0; nSlot < 10; ++nSlot)
    {
        int nCount = (int)pReward->m_adw38B[nSlot];
        if (nCount <= 0)
            continue;
        DWORD dwKind = pReward->m_adw3B3[nSlot];
        if (dwKind == 1)
        {
            pPlayer->AddItem_EXT(0, (const char*)pReward->m_aadwSlotItem[nSlot][0], nCount,
                                 &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
        }
        else if (dwKind == 2)
        {
            BYTE abWeapon[4];
            int nIndex = 0;
            pPlayer->GetEquipedWeaponType((DWORD_PTR)abWeapon, (DWORD_PTR)&nIndex);
            pPlayer->AddItem_EXT(0, (const char*)pReward->m_aadwSlotItem[nSlot][nIndex],
                                 nCount, &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
        }
        else
        {
            ++nStacks;
            continue;
        }
        if ((WORD)dwResult != 1)
            return 0;
        ++nStacks;
    }
    return pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) >= nStacks + nExtraItems;
}

// The instance world of a party quest created (slot 103 of the instance quests
// CQNO_RM_OLDWOMAN_6, CQNO_EU_IVY_3 (group Q042), CQNO_TQ_STONEBOARD_4, ...; one copy per quest
// in the binary, C127): the request for the quest's world (m_570, world / layer) with the
// leader's JID and the fixed parameters (kind 6, 0, 2, 1, dwDuration ms, 60000 ms empty time,
// 26). The leader must be able to start the quest (GetStartState 0; 5 sends pszFullText) and be
// in a party, else 0. Every member of the party found by JID that can start the quest and has
// done it before or holds pszItem, and is in the leader's game world, is marked started
// (m_bStarted, saved), added to the request and to the quest's value list of the party
// (AddListValue with the party DWORD +0x0D). bDataFirst (OLDWOMAN_6 / STONEBOARD_4): the
// member's quest data is asked first and a member without one is skipped; else it is asked
// after the world test and a member without one is added unmarked. Then
// Quest::CGameServer::CreateInstanceWorld (its result is not read): 1. pszItem2 (C127,
// CQNO_TQ_STONEBOARD_4): a member without an earlier run needs both items.
//
// C128 (CQNO_TQ_BAEKRYOUNG_17::vf103): pWorld (default NULL: m_570) gives the world / layer of
// the request; bSaveTelPos marks each added member with SaveCurPosAsLastTelPosition (slot 153)
// after AddListValue.
//
// C131 (CQNO_TQ_ORNAMENT_4::vf103 0x8DA980): bSameRegion also needs the member in the leader's
// region (the places of slot 86, leader first, both asked before the world IDs; the region IDs
// compared with & 0x7FFF).
//
// C132 (CQNO_TQ_GENERALORDER_4::vf103 0x8D5920, OLDWOMAN_6's copy otherwise): pszItem NULL
// drops the earlier-run / item test of the members.
inline BOOL CreatePartyInstance(CBasicQuest* pQuest, IGObj* pLeader, DWORD dwDuration,
                                const char* pszFullText, const char* pszItem, BOOL bDataFirst,
                                const char* pszItem2 = NULL,
                                const sQuestWorldLayer* pWorld = NULL, BOOL bSaveTelPos = FALSE,
                                BOOL bSameRegion = FALSE)
{
    GAMEWORLD_CREATE_REQUEST request;
    request.wWorldID = pWorld ? pWorld->wWorldID : pQuest->m_570.wValue;
    request.wLayer = pWorld ? pWorld->wLayer : pQuest->m_570.wSet;
    request.Param.m_dw0 = pLeader->GetJID();
    request.Param.m_b4 = 6;
    request.Param.m_dw8 = 0;
    request.Param.m_b12 = 2;
    request.Param.m_b13 = 1;
    request.Param.m_dwDuration = dwDuration;
    request.Param.m_dwEmptyRemainTime = 60000;
    request.Param.m_b24 = 26;
    int nState = pQuest->GetStartState(pLeader, 1);
    if (nState)
    {
        if (nState == 5)
            pLeader->SendQuestEventMessage((DWORD_PTR)pszFullText, 1, 0);
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (!pLeader->GetPartyInfo((DWORD_PTR)&info))
        return 0;
    DWORD dwParty = *(const DWORD*)info.ab0D;
    for (std::vector<DWORD>::iterator it = info.vecMemberJID.begin();
         it != info.vecMemberJID.end(); ++it)
    {
        IGObj* pMember = g_pEventGameServer->FindPCByJID(*it);
        if (!pMember)
            continue;
        sBasicQuestData* pData = NULL;
        if (bDataFirst)
        {
            pData = GetQuestData<sBasicQuestData>(pMember, pQuest->m_dwID);
            if (!pData)
                continue;
        }
        int nMember = pQuest->GetStartState(pMember, 1);
        if (nMember == 5)
        {
            pMember->SendQuestEventMessage((DWORD_PTR)pszFullText, 1, 0);
            continue;
        }
        if (nMember)
            continue;
        if (pszItem && !pMember->GetQuestAchievementCount(pQuest->m_dwID) &&
            (!InquireItem(pMember, pszItem, 2, (DWORD)-1) ||
             (pszItem2 && !InquireItem(pMember, pszItem2, 2, (DWORD)-1))))
            continue;
        GOBJ_PLACE placeLeader;
        GOBJ_PLACE placeMember;
        if (bSameRegion)
        {
            // w0A is a stack value in the binary (0 here).
            placeLeader.dw00 = 0;
            placeLeader.dw04 = 0;
            placeLeader.wRegionID = 0;
            placeLeader.w0A = 0;
            placeLeader.x = placeLeader.y = placeLeader.z = 0.0f;
            placeMember = placeLeader;
            pQuest->GetObjPlace(pLeader, &placeLeader);
            pQuest->GetObjPlace(pMember, &placeMember);
        }
        GOBJ_POSITION posMember;
        GOBJ_POSITION posLeader;
        WORD wMemberWorld = pMember->GetWorldID(&posMember)->wGameWorldID;
        if (pLeader->GetWorldID(&posLeader)->wGameWorldID != wMemberWorld)
            continue;
        if (bSameRegion && ((placeLeader.wRegionID ^ placeMember.wRegionID) & 0x7FFF) != 0)
            continue;
        if (!bDataFirst)
            pData = GetQuestData<sBasicQuestData>(pMember, pQuest->m_dwID);
        if (pData)
        {
            pData->m_bStarted = 1;
            pMember->SaveQuestNow(pQuest->m_dwID);
        }
        request.Param.m_vecParam.push_back(*it);
        pQuest->AddListValue(dwParty, *it);
        if (bSaveTelPos)
            pMember->SaveCurPosAsLastTelPosition();
    }
    g_pEventGameServer->CreateInstanceWorld((const DWORD*)&request);
    return 1;
}

// The pay page (3) of the talk of the item quests (slot 22 of CQNO_EU_EASTEU_1 (inline there),
// CQNO_CA_WAREHOUSE_3, ...; one copy per quest in the binary, C127): without quest data the log
// "don`t have QuestData"; else pay step 1, saved, slot 65
// (pNPC, 1): a failure logs "fail pay quest", a success takes the quest items (the class's own
// slot 103, TakeQuestItems; a failure logs "fail Delete quest item"). TRUE when slot 65 paid.
template <class TQuest>
inline BOOL PayAndTakeItems(TQuest* pQuest, IGObj* pPlayer, IGObj* pNPC)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
    {
        g_pEventGameServer->Log(0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                pQuest->m_strCodeName.c_str(), pQuest->m_dwID, pPlayer->GetCharName());
        return FALSE;
    }
    pData->m_byPayStep = 1;
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    if (!pQuest->PayQuest(pPlayer, pNPC, 1))
    {
        g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                pQuest->m_strCodeName.c_str(), pQuest->m_dwID, pPlayer->GetCharName());
        return FALSE;
    }
    if (!pQuest->TakeQuestItems(pPlayer))
        g_pEventGameServer->Log(0x2000000, "fail Delete quest item : %s[%d] -> %s",
                                pQuest->m_strCodeName.c_str(), pQuest->m_dwID, pPlayer->GetCharName());
    return TRUE;
}

// Event 14 of the catch quests (slot 32, group Q075: CQNO_EU_EASTEU_11_1 / 17_1; one copy per
// quest in the binary, C127; CQNO_EU_EASTEU_5's also resets the time limit): the BYTE +2 (the
// fetch countdown) and the catch seconds (+4) counted down. At 0 pszEnd, the COS deleted (a
// missing one logs "don`t have Catch Mob"), m_w0A 5, the status 1 (1, 1) and
// slot 69; at 10 / 5 seconds psz10 / psz5. Every 10 seconds the time limit is resent. The binary
// returns a char: 0 without quest data or catch time, else SaveQuestNow's low byte.
// bClearTimeLimit (CQNO_TQ_FINDTHIEF_2, the CQNO_EU_EASTEU_5 shape): at 0 the time limit is
// reset (0, 0) before the status. byResendEvery (C131, CQNO_TQ_BAEKRYOUNG_4 vf32 0x8E0640: the
// CQNO_EU_EASTEU_5 shape with 5): the time limit is resent every byResendEvery seconds.
inline int CatchTimerTick(CBasicQuest* pQuest, IGObj* pPlayer, const char* pszEnd,
                          const char* psz10, const char* psz5, BOOL bClearTimeLimit = FALSE,
                          BYTE byResendEvery = 10)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    if (pData->m_byMissionMask)
    {
        --pData->m_byMissionMask;
        pPlayer->SaveQuestNow(pQuest->m_dwID);
    }
    if (!pData->m_byRemainTime)
        return 0;
    BYTE byLeft = --pData->m_byRemainTime;
    if (!byLeft)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszEnd, 1, 0);
        if (!pPlayer->SearchHaveCatchMob(pQuest->m_pCatchMonster->m_dwRefObjID))
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), pQuest->m_dwID,
                                    pPlayer->GetCharName());
        }
        pPlayer->DeleteCatchCOS(pQuest->m_pCatchMonster->m_dwRefObjID);
        pData->m_w0A = 5;
        if (bClearTimeLimit)
            pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, 0, 0);
        pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
        pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else if (byLeft == 10)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)psz10, 1, 0);
    }
    else if (byLeft == 5)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)psz5, 1, 0);
    }
    BYTE byTime = pData->m_byRemainTime;
    if (!(byTime % byResendEvery))
        pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, byTime / 60, byTime % 60, 0);
    return (BYTE)pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// Event 25 of the catch quests (slot 39, group Q038: CQNO_EU_EASTEU_11_1 / 17_1; C127): the
// COS gone. pOther a PC (the catch handed in): with the COS it is deleted, m_w0A 5, the time
// 0, saved, the time limit 0, the status 1 and slot 69; pszPC sent with (0, 1). pOther the COS
// pszCOS (it died): deleted, pszLost, m_w0A 5 (the time is not cleared), slot 69, the time
// limit 0, the status 1, saved. eax: the failing check's result or the last call's.
// bClearTimeOnLost (CQNO_TQ_FINDTHIEF_2): the lost COS also clears the time (after m_w0A).
inline int CatchOnEvent25(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pOther, const char* pszCOS,
                          const char* pszPC, const char* pszLost, BOOL bClearTimeOnLost = FALSE)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    if (pOther->IsPC())
    {
        int nResult = pPlayer->SearchHaveCatchMob(pQuest->m_pCatchMonster->m_dwRefObjID);
        if (nResult != 1)
            return nResult;
        pPlayer->DeleteCatchCOS(pQuest->m_pCatchMonster->m_dwRefObjID);
        pData->m_w0A = 5;
        pData->m_byRemainTime = 0;
        pPlayer->SaveQuestNow(pQuest->m_dwID);
        pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, 0, 0);
        pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
        pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
        return pPlayer->SendQuestEventMessage((DWORD_PTR)pszPC, 0, 1);
    }
    int nResult = pOther->IsCOS();
    if (!nResult)
        return nResult;
    nResult = g_pEventGameServer->CompareText(pOther->GetCodeName(), pszCOS);
    if (nResult)
        return nResult;
    pPlayer->DeleteCatchCOS(pQuest->m_pCatchMonster->m_dwRefObjID);
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszLost, 1, 0);
    pData->m_w0A = 5;
    if (bClearTimeOnLost)
        pData->m_byRemainTime = 0;
    pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, 0, 0);
    pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
    return pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// sub_8BA940 (C127; slot 42 of CQNO_EU_EASTEU_14_1 / CQNO_EU_IVY_1 / CQNO_CA_GORIA_6 /
// CQNO_EU_GENERAL_1, one body by identical code folding; the slots forward here): event 30
// of a running quest (1 / 7 / 8) while the timed step runs (m_w0A 10): the time left resent
// (UpdateQuestTimeLimit). eax: the third status read, the quest data, or the call's result.
inline INT_PTR ResendCatchTime(CBasicQuest* pQuest, IGObj* pPlayer)
{
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 1 && pPlayer->GetQuestStatus(pQuest->m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
        if (byStatus != 8)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData || pData->m_w0A != 10)
        return (INT_PTR)pData;
    return pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, pData->m_byRemainTime / 60,
                                         pData->m_byRemainTime % 60, 0);
}

// Event 25 of the timed item quests (slot 39, group Q041: CQNO_EU_EASTEU_14_1 / CQNO_EU_IVY_1;
// one copy per quest, C127): pOther a PC and the player holds pszItem: every stack of it removed
// (QuestScript_RemoveItems), m_w0A 5, the time 0, the time limit 0, the status 1 (1, 1), saved,
// slot 69, pszText. eax: the failing check's result, else the message's.
// C132: CQNO_EU_GENERAL_1 (vf39 0x8B7D50) is the same; CQNO_CA_GORIA_6 (vf39 0x8C1330) stores
// m_w0A 0 and m_byRemainTime 5 instead (wStep / byTime; BUG(GS-3850)).
inline int HandInTimedItem(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pOther, const char* pszItem,
                           const char* pszText, WORD wStep = 5, BYTE byTime = 0)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    int nResult = pOther->IsPC();
    if (!nResult)
        return nResult;
    nResult = InquireItem(pPlayer, pszItem, 2, (DWORD)-1);
    if (!nResult)
        return nResult;
    QuestScript_RemoveItems((DWORD_PTR)pszItem, pPlayer);
    pData->m_w0A = wStep;
    pData->m_byRemainTime = byTime;
    pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, 0, 0);
    pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    return pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// Event 29 of the timed item quests (slot 41: CQNO_EU_EASTEU_14_1 (group Q077 with
// CQNO_CA_GORIA_6), CQNO_EU_IVY_1; one copy per quest, C127): pOther the killed monster. Quest
// data, the status 7 or 1, pOther pszMob; without a free slot pszNoSlot, with the timer
// running pszRunning. The chance: rand() % 101 below 50 less 3 per level the catch monster
// (m_pCatchMonster) is above the player. A hit gives one pszItem (a WORD result other than 1:
// BSAssertFail and its eax), bySeconds and m_w0A 10, the time limit, slot 69, the monster's
// REH_OnTrapped (the third event argument, then 0, 0: the stack slot the asm reads; the
// decompiler shows the fourth) and pszHit (NULL: none); a miss pszMiss. Then saved. eax: the
// failing check's result, the message's, or SaveQuestNow's. C132: CQNO_EU_GENERAL_1 (vf41
// 0x8B8520) has no running test (pszRunning NULL).
inline int TryTimedItemDrop(CBasicQuest* pQuest, IGObj* pPlayer, int nKind, IGObj* pOther,
                            const char* pszMob, const char* pszItem, BYTE bySeconds,
                            const char* pszNoSlot, const char* pszRunning, const char* pszMiss,
                            const char* pszHit)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
        if (byStatus != 1)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    int nResult = g_pEventGameServer->CompareText(pOther->GetCodeName(), pszMob);
    if (nResult)
        return nResult;
    DWORD dwSlots;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
        return pPlayer->SendQuestEventMessage((DWORD_PTR)pszNoSlot, 1, 0);
    if (pszRunning && pData->m_byRemainTime)
        return pPlayer->SendQuestEventMessage((DWORD_PTR)pszRunning, 1, 0);
    int nRoll = rand() % 101;
    int nLevelDiff = (int)pQuest->m_pCatchMonster->m_byLevel - (int)pPlayer->GetLevel();
    if (nLevelDiff < 0)
        nLevelDiff = 0;
    if (nRoll < 50 - 3 * nLevelDiff)
    {
        DWORD dwResult = 0;
        pPlayer->AddItem_EXT(0, pszItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return BSAssertFail();
        pData->m_byRemainTime = bySeconds;
        pData->m_w0A = 10;
        pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, bySeconds, 0);
        pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
        pOther->REH_OnTrapped((DWORD)nKind, 0, 0);
        if (pszHit)
            pPlayer->SendQuestEventMessage((DWORD_PTR)pszHit, 1, 0);
    }
    else
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszMiss, 1, 0);
    }
    return pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// sub_8E15E0 (C127; slot 23 of CQNO_TQ_BAEKRYOUNG_4 / CQNO_TQ_FINDTHIEF_2, one body by
// identical code folding; the slots forward here): a player with quest data has it saved,
// then CBasicQuest::OnEvent05; its result.
inline INT_PTR SaveThenEvent05(CBasicQuest* pQuest, IGObj* pObj, int nEvent, int nKind,
                               IGObj* pPlayer)
{
    if (pPlayer->GetQuestData(pQuest->m_dwID))
        pPlayer->SaveQuestNow(pQuest->m_dwID);
    return pQuest->CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
}

// sub_8B5F90 (C131; slot 23 of CQNO_EU_EASTEU_21, CQNO_TQ_ORNAMENT_4, CQNO_EU_IVY_3,
// CQNO_TQ_BAEKRYOUNG_17, CQNO_CA_GORIA_7, CQNO_TQ_GENERALORDER_4: one body by identical code
// folding, QNO_EU_EASTEU_21.cpp by address; the slots forward here): event 5 (the player in the
// fourth argument): with quest data the game day in m_by09, saved; then CBasicQuest::OnEvent05
// and its result.
inline INT_PTR StampDayThenEvent05(CBasicQuest* pQuest, IGObj* pObj, int nEvent, int nKind,
                               IGObj* pPlayer)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (pData)
    {
        pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(pQuest->m_dwID);
    }
    return pQuest->CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
}

// sub_8E3FB0 (C127 CQNO_RM_OLDWOMAN_6::OnEvent26, QNO_TQ_BAEKRYOUNG_10.cpp by address; slot 43
// of the instance quests by identical code folding, C131 moved here so the slots forward):
// event 26 (a DWORD value in the fourth argument) kept in the quest data when m_w0A and m_w0C
// are both 0: the high WORD in m_w0A, the low WORD in m_w0C, then saved. The quest data is not
// checked for NULL. eax: the save result, else the quest data.
inline INT_PTR KeepEvent26Value(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pOther)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(pQuest->m_dwID);
    if (pData->m_w0A || pData->m_w0C)
        return (INT_PTR)pData;
    DWORD_PTR dwValue = (DWORD_PTR)pOther;
    pData->m_w0A = HIWORD(dwValue);
    pData->m_w0C = LOWORD(dwValue);
    return pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// sub_902360 (C128; slot 104 of CQNO_CH_HWAN_1_1 / 1_5 / 2_1 / 2_5, CQNO_EU_HWAN_1_1 / 1_5, one
// body by identical code folding; the slots forward here): a player with quest data, the quest
// running, not teleporting and in the default world (1) starts the instance (the quest's slot
// 103, its result not read). Always 0.
// C133: group Q086 (CQNO_TQ_BAEKRYOUNG_13 vf106 0x8E6BB0) is the same with the quest's slot 105
// (that class names it CreateInstance); sub_8EBDB0 (slot 104 of CQNO_TQ_BAEKRYOUNG_14 / 16, one
// body by identical code folding) has no world test (bWorldTest FALSE).
template <class TQuest>
inline int RaiseInstance(TQuest* pQuest, IGObj* pPlayer, BOOL bWorldTest = TRUE)
{
    if (!pPlayer->GetQuestData(pQuest->m_dwID) || !IsInProgress(pPlayer, pQuest->m_dwID) ||
        pPlayer->GetTeleportState())
        return 0;
    GOBJ_POSITION pos;
    if (!bWorldTest || pPlayer->GetWorldID(&pos)->wGameWorldID == 1)
        pQuest->CreateInstance(pPlayer);
    return 0;
}

// Group Q081 (C128; slot 104 of CQNO_TQ_BAEKRYOUNG_17 / CQNO_TQ_GENERALORDER_4, one copy per
// quest): as RaiseInstance, then in a shared party (slot 94; else pszNoParty) only the party
// leader (the party DWORD +0x0D against the JID; else pszNotLeader) starts the instance (slot
// 103). Always 0.
template <class TQuest>
inline int LeaderRaiseInstance(TQuest* pQuest, IGObj* pPlayer, const char* pszNotLeader,
                               const char* pszNoParty)
{
    if (!pPlayer->GetQuestData(pQuest->m_dwID) || !IsInProgress(pPlayer, pQuest->m_dwID) ||
        pPlayer->GetTeleportState())
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1)
        return 0;
    if (!pQuest->IsInSharedParty(pPlayer))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszNoParty, 1, 0);
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info))
    {
        if (*(const DWORD*)info.ab0D != pPlayer->GetJID())
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)pszNotLeader, 1, 0);
            return 0;
        }
        pQuest->CreateInstance(pPlayer);
    }
    return 0;
}

// Group Q026 (C128; slot 103 of CQNO_CH_HWAN_1_1 / 2_1, CQNO_EU_HWAN_1_1 / 2_1, one copy per
// quest): the request for the quest's world (m_570) with the player's JID and the fixed
// parameters (kind 6, 0, 2, 1, dwDuration ms, 60000 ms empty time, 26). A player whose start
// state is 5 or whose job state (slot 71) is not 4 gets pszText: 0 (a start state other than
// 5 does not stop it). Else Quest::CGameServer::CreateInstanceWorld (its result not read): 1.
// The binary returns a char.
// Group Q029 (C132; CQNO_CH_HWAN_1_5 vf103 0x8F8010 / EU_HWAN_1_5 / CH_HWAN_2_5 / EU_HWAN_2_5):
// the same without the job state (bJobTest FALSE: slot 71 is not asked).
inline BOOL CreateJobInstance(CBasicQuest* pQuest, IGObj* pPlayer, DWORD dwDuration,
                              const char* pszText, BOOL bJobTest = TRUE)
{
    GAMEWORLD_CREATE_REQUEST request;
    request.wWorldID = pQuest->m_570.wValue;
    request.wLayer = pQuest->m_570.wSet;
    request.Param.m_dw0 = pPlayer->GetJID();
    request.Param.m_b4 = 6;
    request.Param.m_dw8 = 0;
    request.Param.m_b12 = 2;
    request.Param.m_b13 = 1;
    request.Param.m_dwDuration = dwDuration;
    request.Param.m_dwEmptyRemainTime = 60000;
    request.Param.m_b24 = 26;
    int nState = pQuest->GetStartState(pPlayer, 1);
    BYTE byJob = bJobTest ? pPlayer->GetJobState() : 4;
    if (nState == 5 || byJob != 4)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
        return 0;
    }
    g_pEventGameServer->CreateInstanceWorld((const DWORD*)&request);
    return 1;
}

// Group Q104 (C128; slot 22 of CQNO_CH_HWAN_2_1 / CQNO_EU_HWAN_2_1, one copy per quest; from the
// asm): the talk of the single NPC (handler 0). Kind 0: status 4 the progress page 1; running
// with a reward the reward window at once (page 3; no pay step, no CanPayQuest), else the
// "cannot" text with the answer pszCannotAnswer (page 0); status 2 the reward window. Kind 1:
// the spots. Kind 2, status 4: page 1 accepts (the answer 5) with a free slot (else the fail
// text): nCount x pszItem given (a failed AddItem_EXT is logged and ends), the quest started
// and the accept text; page 2 closes. Kind 2 otherwise: page 0 (page 2 after) with the answer 5
// closes, marks the teleport position and enters the instance (the quest's slot 104), page 2
// only closes the menu (no spots), page 3 pays (slot 65 with 1); then the menu is closed, the
// COMMON_END text after a pay (m_dw48C) and the spots. The binary returns void: eax is the last
// call's result here (the status / kind / page values the binary leaves otherwise).
// Group Q088 (C132; CQNO_CH_HWAN_1_1 vf22 0x8F27E0 / CQNO_EU_HWAN_1_1 vf22 0x8FA490) is the same
// shape without the item: pszItem NULL skips the free slot test and the AddItem_EXT of the
// accept (the "cannot" text is the literal _04 there, the same string as m_pszTalkCannot).
// Group Q028 (C132; CQNO_CH_HWAN_1_5 vf22 0x8F7A00 / EU_HWAN_1_5 / CH_HWAN_2_5 / EU_HWAN_2_5):
// the same with pszCannotText (a literal other than m_pszTalkCannot; NULL: m_pszTalkCannot)
// and pszPayItem (removed after a successful pay; NULL: none).
template <class TQuest>
inline INT_PTR HwanItemTalk(TQuest* pQuest, IGObj* pNPC, int nKind, IGObj* pPlayer,
                        const char* pszItem, int nCount, const char* pszCannotAnswer,
                        const char* pszCannotText = NULL, const char* pszPayItem = NULL)
{
    if (!pQuest->m_bReady)
        return 0;
    DWORD dwID = pQuest->m_dwID;
    sQuestMenuContext* pMenu = GetMenuContext(pPlayer);
    pPlayer->GetQuestData(dwID);
    DWORD_PTR dwHandler = pQuest->m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkProgress, &pQuest->m_apszAnswer[1], 2,
                            dwHandler);
        }
        if (IsInProgress(pPlayer, dwID))
        {
            if (pQuest->HasReward(pPlayer))
            {
                pMenu->m_dwPage = 3;
                return pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward,
                                                 dwHandler);
            }
            pMenu->m_dwPage = 0;
            const char* pszAnswer = pszCannotAnswer;
            return ShowMenu(pPlayer, dwID, pszCannotText ? pszCannotText : pQuest->m_pszTalkCannot,
                            &pszAnswer, 1, dwHandler);
        }
        BYTE byStatus = pPlayer->GetQuestStatus(dwID);
        if (byStatus != 2)
            return byStatus;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward,
                                         dwHandler);
    }
    if (nKind == 1)
        return pQuest->UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return nKind - 2;
    if (pPlayer->GetQuestStatus(dwID) == 4)
    {
        if (pMenu->m_dwPage != 1)
        {
            if (pMenu->m_dwPage != 2)
                return (int)pMenu->m_dwPage - 2;
            pPlayer->TerminateMenu();
            return pQuest->UpdateSpots(pPlayer, pNPC);
        }
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkNoReward, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        if (pszItem)
        {
            DWORD dwResult = 0; // the free slot count, then the AddItem_EXT result
            if (!(BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkFail, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            pPlayer->AddItem_EXT(0, pszItem, nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
                return g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]",
                                               pPlayer->GetJID());
        }
        int nResult = pPlayer->PrepareQuestData(dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        pQuest->StartQuest(pPlayer);
        return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkAccept, &pQuest->m_apszAnswer[0], 1,
                        dwHandler);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
    {
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        pPlayer->TerminateMenu();
        if (dwResponse == 5)
        {
            pPlayer->SaveCurPosAsLastTelPosition();
            pQuest->EnterInstance(pPlayer);
        }
        break;
    }
    case 2:
        pPlayer->TerminateMenu();
        return 0;   // the binary's eax: TerminateMenu's (void)
    case 3:
    {
        sBasicQuestData* pPayData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
            break;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(dwID);
        if (pQuest->PayQuest(pPlayer, pNPC, 1))
        {
            if (pszPayItem)
                QuestScript_RemoveItems((DWORD_PTR)pszPayItem, pPlayer);
            bPaid = TRUE;
        }
        else
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
        }
        break;
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && pQuest->m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return pQuest->UpdateSpots(pPlayer, pNPC);
}


// Template Q035 (C130; sub_8859D0 CQTUTORIAL2_EU_3::GiveHelmet, partners sub_880E00
// CQTUTORIAL2_CH_4 / sub_887110 CQTUTORIAL2_EU_4, chunk 134; player in esi, result in edi): the
// armour piece of the player's gender (147: 1 man, 0 woman; another gives nothing) and armour
// type (146: byClothes clothes, byLight light, else heavy; the EU pieces 9 / 10, the CH ones of
// CQTUTORIAL2_CH_4 1 / 2) is given (AddItem_EXT kind 0, 1 piece, flag 1). apszItem: man
// clothes / light / heavy, woman clothes / light / heavy. TRUE when the WORD result is 1.
inline BOOL GiveArmorPiece(DWORD* pdwResult, IGObj* pPlayer, const char* const* apszItem,
                           BYTE byClothes = 9, BYTE byLight = 10)
{
    BYTE byArmor = pPlayer->GetCurArmorType(0);
    int nBase = -1;
    if (pPlayer->GetGender())
    {
        if (pPlayer->GetGender() == 1)
            nBase = 0;
    }
    else
    {
        nBase = 3;
    }
    if (nBase >= 0)
    {
        int nIndex = byArmor == byClothes ? 0 : (byArmor == byLight ? 1 : 2);
        pPlayer->AddItem_EXT(0, apszItem[nBase + nIndex], 1, pdwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    }
    return (WORD)*pdwResult == 1;
}

// sub_8C8770 (C131; slot 37 of CQNO_CA_WAREHOUSE_1 / 3, CQNO_EU_EASTEU_1 / 19, CQNO_EU_IVY_2,
// CQNO_RM_OLDWOMAN_5, CQNO_CH_HWAN_2_4, CQNO_EU_HWAN_2_4: one body by identical code folding,
// QNO_CA_WAREHOUSE_1.cpp by address; the slots forward here): event 23: the time bar (+4)
// cleared and saved. A missing quest data asserts (the store then goes to address 4).
// SaveQuestNow's result.
inline int ClearTimeBar(CBasicQuest* pQuest, IGObj* pPlayer)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        BSAssertFail();
    pData->m_byRemainTime = 0;
    return pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// Event 24 of the time bar item quests (slot 38, group Q073: CQNO_EU_EASTEU_1 (inline there,
// C127), CQNO_TQ_ORNAMENT_3, C131 CQNO_CA_WAREHOUSE_1; one copy per quest): the time bar (+4)
// counted down and saved; at 0 rand() % 101 at most nChance gives one pszItem (a WORD result 1:
// slot 69 with the item code name in its fifth, unread argument), else pszMiss. The binary
// returns a BYTE in al over the quest data pointer: eax is (pData & ~0xFF) | the low byte of the
// last call's result. nChance -1 (C131 CQNO_EU_EASTEU_19): no roll, the item always;
// bAtLeast (C131 CQNO_EU_IVY_2, the CQNO_CA_WAREHOUSE_3 test): the item when the roll is at
// least nChance.
inline int TimeBarItemRoll(CBasicQuest* pQuest, IGObj* pPlayer, int nChance, const char* pszItem,
                           const char* pszMiss, BOOL bAtLeast = FALSE)
{
    DWORD dwResult = 0;
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    DWORD dwHigh = (DWORD_PTR)pData & ~0xFFu;
    BYTE byLeft = pData->m_byRemainTime;
    if (!byLeft)
        return (int)dwHigh;
    pData->m_byRemainTime = byLeft - 1;
    BYTE byLow = (BYTE)pPlayer->SaveQuestNow(pQuest->m_dwID);
    if (pData->m_byRemainTime)
        return (int)(dwHigh | byLow);
    BOOL bHit = TRUE;
    if (nChance >= 0)
    {
        int nRoll = rand() % 101;
        bHit = bAtLeast ? nRoll >= nChance : nRoll <= nChance;
    }
    if (bHit)
    {
        byLow = (BYTE)pPlayer->AddItem_EXT(0, pszItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult == 1)
            byLow = (BYTE)pQuest->CheckComplete(pPlayer, 0, 0, NULL, (INT_PTR)pszItem);
    }
    else
    {
        byLow = (BYTE)pPlayer->SendQuestEventMessage((DWORD_PTR)pszMiss, 1, 0);
    }
    return (int)(dwHigh | byLow);
}

// A place with the members the catch quests zero (w0A is a stack value in the binary; 0 here).
inline void ClearPlace(GOBJ_PLACE* pPlace)
{
    pPlace->dw00 = 0;
    pPlace->dw04 = 0;
    pPlace->wRegionID = 0;
    pPlace->w0A = 0;
    pPlace->x = 0.0f;
    pPlace->y = 0.0f;
    pPlace->z = 0.0f;
}

// Slot 1 (CheckRaise) of the catch quests with a fetch countdown (C131: CQNO_EU_EASTEU_17_1
// vf01 0x8B1C30, CQNO_TQ_BAEKRYOUNG_4 vf01 0x8E1030; one copy per quest in the binary, only
// the texts, the seconds and the "too far" message flags differ; CQNO_EU_EASTEU_11_1's has the
// volatile data test instead of the countdown): the item pszItem used, with quest data and the
// reference monster pszMob (missing: assert, 0). A held COS sends pszHeld, a running countdown
// (m_byMissionMask) pszBusy, no selected target UIIT_SKILL_USE_FAIL_NONESELECTETARGET, a target
// beyond 300 UIIT_MSG_QUEST_ERR_TOO_FAR_FROM_CATCH_MONSTER (dwFarArg2, dwFarArg3), one that
// is not pszMob pszNotCatchable (all 0). Status 7 or 1: the chance of TryTimedItemDrop; a hit
// traps the target, spawns the catch COS (m_pCatchMonster) at the trap place and gives
// bySeconds (m_w0A 10, saved, the time limit, slot 69); a miss sends pszMissed. Then
// SendQuestCatchMobResult (1 hit / 2 miss): 1. A failing trap / spawn returns 0.
inline int CatchRaiseOnce(CBasicQuest* pQuest, DWORD_PTR dwPlayer, DWORD_PTR dwItem,
                          const char* pszItem,
                          const char* pszMob, const char* pszHeld, const char* pszBusy,
                          const char* pszNotCatchable, const char* pszMissed, BYTE bySeconds,
                          DWORD dwFarArg2, DWORD dwFarArg3)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(pszItem, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    {
        std::string strMob(pszMob);
        if (!g_pGameReferenceData)
            BSAssertFail();
        if (!g_pGameReferenceData->FindObjByCodeName(strMob))
        {
            BSAssertFail();
            return 0;
        }
    }
    if (pPlayer->SearchHaveCatchMob(pQuest->m_pCatchMonster->m_dwRefObjID) == 1)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszHeld, 1, 0);
        return 0;
    }
    if (pData->m_byMissionMask)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszBusy, 1, 0);
        return 0;
    }
    IGObj* pTarget = (IGObj*)pPlayer->GetCurSelectedObj();
    if (!pTarget)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_SKILL_USE_FAIL_NONESELECTETARGET", 1, 0);
        return 0;
    }
    // The places with the members the binary zeroes (w0A is a stack value there; 0 here).
    GOBJ_PLACE placePlayer; memset(&placePlayer, 0, sizeof(placePlayer));  // BUILD: not an aggregate (base NavPlace)
    GOBJ_PLACE placeTarget; memset(&placeTarget, 0, sizeof(placeTarget));  // BUILD: not an aggregate (base NavPlace)
    pQuest->GetObjPlace(pPlayer, &placePlayer);
    pQuest->GetObjPlace(pTarget, &placeTarget);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 300))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_ERR_TOO_FAR_FROM_CATCH_MONSTER",
                                       dwFarArg2, dwFarArg3);
        return 0;
    }
    if (!pPlayer->IsCatchMob((DWORD_PTR)pszMob))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszNotCatchable, 1, 0);
        return 0;
    }
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 7 && pPlayer->GetQuestStatus(pQuest->m_dwID) != 1)
        return 0;
    int nRoll = rand() % 101;
    int nLevelDiff = (int)pQuest->m_pCatchMonster->m_byLevel - (int)pPlayer->GetLevel();
    BOOL bHit = nLevelDiff < 0 ? nRoll < 50 - 3 * nLevelDiff : nRoll < 50;
    BYTE byResult;
    if (bHit)
    {
        GOBJ_PLACE place; memset(&place, 0, sizeof(place));  // BUILD: not an aggregate (base NavPlace)
        DWORD dwAngle = 0;
        byResult = 1;
        IGObj* pTrapped = (IGObj*)pPlayer->GetCurSelectedObj();
        if (!pTrapped)
            return 0;
        if (pTrapped->REH_OnTrapped(0, (DWORD_PTR)&place, (DWORD_PTR)&dwAngle) != 1)
            return 0;
        sQuestCatchMonster* pCatch = pQuest->m_pCatchMonster;
        GOBJ_POSITION pos;
        const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
        INT_PTR nCOS =
            g_pEventGameServer->SpawnMonster(pdwWorld, 2, pCatch->m_dwRefObjID, pCatch->m_dwAI,
                                                    place, 0, 0.0f, pPlayer, 0);
        if (!nCOS)
            return 0;
        if (!pPlayer->SpawnCatchCOSForCatchQuest((DWORD)nCOS, pQuest->m_pCatchMonster->m_byArg))
            return 0;
        pData->m_byRemainTime = bySeconds;
        pData->m_w0A = 10;
        pPlayer->SaveQuestNow(pQuest->m_dwID);
        pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, bySeconds / 60, bySeconds % 60, 0);
        pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszMissed, 1, 0);
        byResult = 2;
    }
    // The binary passes the BYTE in a DWORD slot whose upper bytes are stack values.
    pPlayer->SendQuestCatchMobResult(pQuest->m_dwID, byResult);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The tomb instance quests (C127 CQNO_TQ_STONEBOARD_4, C131 CQNO_TQ_ORNAMENT_4 and, for the
// talk, CQNO_EU_EASTEU_21: one copy per
// quest in the binary, only the texts / items and the accept page differ; diffed with
// C131_tmp\C131_diff.py). The accept gives the key item and the use item; a counted kill in
// the instance swaps them for the done item, which the pay takes.
struct sTombQuestTexts
{
    const char* pszKeyItem;         // _01: given at the accept, needed for the instance
    const char* pszDoneItem;        // _02: given by the kill, taken by the pay
    const char* pszUseItem;         // STONEBOARD_4 _03 / ORNAMENT_4 _04: opens the instance
    const char* pszOnceADay;        // _11: the give-again page (once a game day)
    const char* pszOnceADayAnswer;  // _17: its answer (page 20)
    const char* pszGiveAgain;       // _18: page 20's next page (10)
    // The accept answer with page 30 (STONEBOARD_4 "_03"); NULL (ORNAMENT_4): the answer
    // m_apszAnswer[0], the page stays 2.
    const char* pszAcceptAnswer;
    // Page 30's text (STONEBOARD_4 "_04", then page 2); NULL: no page 30.
    const char* pszPage30;
    // C131 CQNO_EU_EASTEU_21 (vf22 0x8B53D0, the same talk otherwise): the accept gives no
    // items; with mission kind 2 (GetMissionKinds) GiveMissionItems must not return 2.
    BOOL bMissionAccept;
    // C131 CQNO_EU_EASTEU_21: the pay deletes the key item one at a time (DelItem_EXT of one,
    // while the WORD result is 1 and a stack is left) instead of removing the done item.
    BOOL bPayDeletesKey;
};

// Slot 24 (event 4; group Q083: STONEBOARD_4 vf24 0x8DEA40, ORNAMENT_4 vf24 0x8DA060). As
// CQNO_RM_OLDWOMAN_6::OnEvent04: a counted kill marks the missions (100), completes the quest
// and updates the result of mission kind 4; while the player holds the key item it and the
// use item are removed and the done item given (a failed AddItem_EXT is logged with the JID).
// eax: 0 without quest data or party, else the handler vector (the loop's end test).
inline INT_PTR TombKill(CBasicQuest* pQuest, IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob,
                    const sTombQuestTexts& t)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    pPlayer->SetEventResultInfo(pQuest->m_dwID, 0, 0);
    if (!pQuest->CheckParty(pPlayer))
        return 0;
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = pQuest->m_vecMissionHandler.begin();
         it != pQuest->m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (pQuest->m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        sQuestMissionHead* pMission = pQuest->m_vecMission.at(nMission);
        if (!(*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pMob))
            continue;
        pData->m_byMissionMask = 100;
        pPlayer->SaveQuestNow(pQuest->m_dwID);
        pQuest->CheckComplete(pPlayer, 0, 1, NULL, 0);
        pQuest->UpdateMissionResult(pPlayer, 4, pMission->m_by08, 1);
        if (InquireItem(pPlayer, t.pszKeyItem, 2, (DWORD)-1))
        {
            DWORD dwResult = 0;
            QuestScript_RemoveItems((DWORD_PTR)t.pszKeyItem, pPlayer);
            QuestScript_RemoveItems((DWORD_PTR)t.pszUseItem, pPlayer);
            pPlayer->AddItem_EXT(0, t.pszDoneItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
                g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]",
                                        pPlayer->GetJID());
        }
    }
    return (INT_PTR)&pQuest->m_vecMissionHandler;
}

// Slot 22 (the talk of the quest's NPC, handler 0; STONEBOARD_4 vf22 0x8DEC80, ORNAMENT_4
// vf22 0x8DA2A0). Kind 0: status 4 the progress page 1 in a valid party (slot 90), else the
// party text (page 2); in progress without a reward: holding the key item the "cannot" text,
// else once a game day (the BYTE m_by09 against the WORD of the day) the page 20; with a
// reward the reward window (page 3) or the fail text; status 2 the reward window. Kind 2:
// status 4 page 1 accepts with two free slots (the key and the use item given, the accept
// page (t.pszAcceptAnswer), the game day); else by page. eax: the call results; the paths the
// binary leaves without a call return 0. C131 CQNO_EU_EASTEU_21 (bMissionAccept /
// bPayDeletesKey): the void slot's paths return 0 or the last call's result here.
inline INT_PTR TombTalk(CBasicQuest* pQuest, IGObj* pNPC, int nKind, IGObj* pPlayer,
                    const sTombQuestTexts& t)
{
    if (!pQuest->m_bReady)
        return 0;
    DWORD dwID = pQuest->m_dwID;
    sQuestMenuContext* pMenu = GetMenuContext(pPlayer);
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
    DWORD_PTR dwHandler = pQuest->m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(dwID) == 4)
        {
            if (pQuest->CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 1;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkProgress, &pQuest->m_apszAnswer[1],
                                2, dwHandler);
            }
            pMenu->m_dwPage = 2;
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkParty, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        }
        if (IsInProgress(pPlayer, dwID))
        {
            if (!pQuest->HasReward(pPlayer))
            {
                if (InquireItem(pPlayer, t.pszKeyItem, 2, (DWORD)-1))
                {
                    pMenu->m_dwPage = 0;
                    return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkCannot,
                                    &pQuest->m_apszAnswer[0], 1, dwHandler);
                }
                WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
                if (pData->m_by09 == wDay)
                {
                    pMenu->m_dwPage = 0;
                    return ShowMenu(pPlayer, dwID, t.pszOnceADay, &pQuest->m_apszAnswer[0], 1,
                                    dwHandler);
                }
                pMenu->m_dwPage = 20;
                const char* pszAnswer = t.pszOnceADayAnswer;
                ShowMenu(pPlayer, dwID, t.pszOnceADay, &pszAnswer, 1, dwHandler);
                pData->m_by09 = (BYTE)wDay;
                return pPlayer->SaveQuestNow(dwID);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(dwID);
            if (pQuest->CanPayQuest(pPlayer))
            {
                int nResult = pPlayer->ShowRewardWindow(dwID, 4,
                                                        (DWORD_PTR)pQuest->m_pszTalkReward,
                                                        dwHandler);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            pMenu->m_dwPage = 0;
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkFail, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        }
        if (pPlayer->GetQuestStatus(dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward,
                                         dwHandler);
    }
    if (nKind == 1)
        return pQuest->UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(dwID) == 4)
    {
        if (pMenu->m_dwPage != 1)
        {
            if (pMenu->m_dwPage != 2)
                return 0;
            pPlayer->TerminateMenu();
            return pQuest->UpdateSpots(pPlayer, pNPC);
        }
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkNoReward, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        if (t.bMissionAccept)
        {
            BYTE byKinds = pQuest->GetMissionKinds(pPlayer);
            if ((byKinds & 2) &&
                pQuest->GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
                return 0;
        }
        else
        {
            DWORD dwSlots = 0;
            if ((BYTE)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots) < 2)
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkFail, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            DWORD dwResult = 0;
            pPlayer->AddItem_EXT(0, t.pszKeyItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult == 1)
                pPlayer->AddItem_EXT(0, t.pszUseItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
                return g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]",
                                               pPlayer->GetJID());
        }
        if (pPlayer->PrepareQuestData(dwID, 0, 0) != 1)
            return 0;
        pQuest->StartQuest(pPlayer);
        if (t.pszAcceptAnswer)
        {
            pMenu->m_dwPage = 30;
            const char* pszAnswer = t.pszAcceptAnswer;
            ShowMenu(pPlayer, dwID, pQuest->m_pszTalkAccept, &pszAnswer, 1, dwHandler);
        }
        else
        {
            ShowMenu(pPlayer, dwID, pQuest->m_pszTalkAccept, &pQuest->m_apszAnswer[0], 1,
                     dwHandler);
        }
        sBasicQuestData* pNew = GetQuestData<sBasicQuestData>(pPlayer, dwID);
        if (!pNew)
            return 0;
        pNew->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
        return pPlayer->SaveQuestNow(dwID);
    }
    BOOL bPaid = FALSE;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 30 && t.pszPage30)
    {
        pMenu->m_dwPage = 2;
        return ShowMenu(pPlayer, dwID, t.pszPage30, &pQuest->m_apszAnswer[0], 1, dwHandler);
    }
    switch (dwPage)
    {
    case 0:
        pPlayer->TerminateMenu();
        pQuest->UpdateSpots(pPlayer, pNPC);
        break;
    case 2:
        pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(dwID);
        pPlayer->SendQuestEventMessage((DWORD_PTR)pQuest->m_pszChatDeliver, 1, 0);
        pPlayer->TerminateMenu();
        pQuest->UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
    {
        sBasicQuestData* pPayData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
            break;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(dwID);
        if (!pQuest->PayQuest(pPlayer, pNPC, 1))
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
            break;
        }
        if (t.bPayDeletesKey)
        {
            if (InquireItem(pPlayer, t.pszKeyItem, 1, (DWORD)-1))
            {
                WORD wResult;
                do
                {
                    int nSlot = InquireItem(pPlayer, t.pszKeyItem, 0, (DWORD)-1);
                    wResult = DeleteItem(pPlayer, nSlot, 1, 0);
                } while (wResult == 1 && InquireItem(pPlayer, t.pszKeyItem, 1, (DWORD)-1));
            }
        }
        else
        {
            QuestScript_RemoveItems((DWORD_PTR)t.pszDoneItem, pPlayer);
        }
        bPaid = TRUE;
        break;
    }
    case 10:
        if (pQuest->GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8) == 2)
        {
            pMenu->m_dwPage = 0;
        }
        else
        {
            pPlayer->TerminateMenu();
            pQuest->UpdateSpots(pPlayer, pNPC);
        }
        break;
    case 20:
        pMenu->m_dwPage = 10;
        return ShowMenu(pPlayer, dwID, t.pszGiveAgain, &pQuest->m_apszAnswer[0], 1, dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && pQuest->m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return pQuest->UpdateSpots(pPlayer, pNPC);
}

// Slot 29 (event 8; group Q084: STONEBOARD_4 vf29 0x8DFAE0, ORNAMENT_4 vf29 0x8DAFE0; the shape
// of group Q069 with three items, removed in the order given). The quest data is not checked
// for NULL. eax: slot 63's result when the quest is not ready, else the condition block (read
// by the repeat test).
inline INT_PTR TombDropReset(CBasicQuest* pQuest, IGObj* pPlayer, const char* pszItemA,
                         const char* pszItemB, const char* pszItemC)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    pData->m_w0C = 0;
    pData->m_bStarted = 0;
    pData->m_byMissionMask = 0xFF;
    pData->m_byRewardKey = 0;
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    INT_PTR nResult = pQuest->DropQuest(pPlayer, 1);
    if (!pQuest->m_bReady)
        return nResult;
    pQuest->UpdateSpots(pPlayer, NULL);
    QuestScript_RemoveItems((DWORD_PTR)pszItemA, pPlayer);
    QuestScript_RemoveItems((DWORD_PTR)pszItemB, pPlayer);
    QuestScript_RemoveItems((DWORD_PTR)pszItemC, pPlayer);
    sQuestCondition* pCond = pQuest->m_pCondition;
    if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
        ++pCond->m_nRepeatLeft;
    return (INT_PTR)pCond;
}

// sub_8FA980 (C131 rest; slot 29 of CQNO_TQ_BAEKRYOUNG_6 / 10 / 13 / 15, CQNO_CH_HWAN_1_1 and
// CQNO_EU_HWAN_1_1: one body by identical code folding, QNO_EU_HWAN_1_1.cpp by address; the
// slots forward here) and group Q069 (CQNO_CA_THIEF_2 vf29 0x8C59A0, CQNO_RM_OLDWOMAN_6 vf29
// 0x8A42F0: the same body with one item removed after the spots; pszItem NULL: none). Event 8:
// the dialog count, the started flag and the reward key cleared, the mission mask 0xFF, saved,
// slot 63 (1); a ready quest updates the spots (no NPC) and gives back a repeat. The quest data
// is not checked for NULL. eax: slot 63's result when the quest is not ready, else the
// condition block (read by the repeat test).
inline INT_PTR ResetDialogQuest(CBasicQuest* pQuest, IGObj* pPlayer, const char* pszItem)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    pData->m_w0C = 0;
    pData->m_bStarted = 0;
    pData->m_byMissionMask = 0xFF;
    pData->m_byRewardKey = 0;
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    INT_PTR nResult = pQuest->DropQuest(pPlayer, 1);
    if (!pQuest->m_bReady)
        return nResult;
    pQuest->UpdateSpots(pPlayer, NULL);
    if (pszItem)
        QuestScript_RemoveItems((DWORD_PTR)pszItem, pPlayer);
    sQuestCondition* pCond = pQuest->m_pCondition;
    if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
        ++pCond->m_nRepeatLeft;
    return (INT_PTR)pCond;
}

// Slot 22 of the dialog chain quests (C131 rest: CQNO_CA_THIEF_2 vf22 0x8C5480 and
// CQNO_TQ_BAEKRYOUNG_6 vf22 0x8E2740, two copies of one shape): the talk of the first NPC (handler
// 0) after slot 85 (the dialog missions of the other NPCs; a 0 there ends the talk). Kind 0,
// status 4: the repeat text (count used up), the party text (m_by2E, slot 90), else page 1 with
// the progress text (or the counted accept text, condition +1D and an achievement); running:
// with a reward and the proof (pszProofItem held, or without an item the dialog count m_w0C at
// wDoneCount) the pay step 1, saved, the reward window (page 3) or the fail text (page 0); with
// a reward but no proof page 2, without one page 0, both the "cannot" text; status 2 the reward
// window. Kind 1: the spots. Kind 2, status 4: page 1 accepts (answer 5) or shows the no-reward
// text, page 2 closes and updates the spots. Otherwise pages 0 / 2 close and update the spots,
// page 3 pays (the pay step 1 first; the proof item removed when there is one); then the menu
// closed, COMMON_END after a pay (m_dw48C) and the spots. The binary returns void: eax is the
// last call's result here (0 otherwise).
inline INT_PTR DialogChainTalk(CBasicQuest* pQuest, IGObj* pNPC, int nEvent, int nKind,
                               IGObj* pPlayer,
                           const char* pszProofItem, WORD wDoneCount)
{
    if (!pQuest->m_bReady)
        return 0;
    DWORD dwID = pQuest->m_dwID;
    sQuestMenuContext* pMenu = GetMenuContext(pPlayer);
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
    if (!pQuest->OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return 0;
    DWORD_PTR dwHandler = pQuest->m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(dwID) == 4)
        {
            sQuestCondition* pCond = pQuest->m_pCondition;
            if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
            {
                pMenu->m_dwPage = 2;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkRepeat, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            }
            if (pQuest->m_by2E == 1 && !pQuest->CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 2;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkParty, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            }
            pMenu->m_dwPage = 1;
            if (pQuest->m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(dwID))
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkStarted, &pQuest->m_apszAnswer[1], 2,
                                dwHandler);
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkProgress, &pQuest->m_apszAnswer[1], 2,
                            dwHandler);
        }
        if (IsInProgress(pPlayer, dwID))
        {
            if (!pQuest->HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
            }
            else if (pszProofItem ? InquireItem(pPlayer, pszProofItem, 2, (DWORD)-1) != 0
                                  : pData->m_w0C == wDoneCount)
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(dwID);
                if (pQuest->CanPayQuest(pPlayer))
                {
                    int nResult = pPlayer->ShowRewardWindow(
                        dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward, dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkFail, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            }
            else
            {
                pMenu->m_dwPage = 2;
            }
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkCannot, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        }
        if (pPlayer->GetQuestStatus(dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward,
                                         dwHandler);
    }
    if (nKind == 1)
        return pQuest->UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(dwID) == 4)
    {
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkNoReward, &pQuest->m_apszAnswer[0], 1,
                                dwHandler);
            if (pPlayer->PrepareQuestData(dwID, 0, 0) != 1)
                return 0;
            pQuest->StartQuest(pPlayer);
            return ShowMenu(pPlayer, dwID, pQuest->m_pszTalkAccept, &pQuest->m_apszAnswer[0], 1,
                            dwHandler);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return pQuest->UpdateSpots(pPlayer, pNPC);
    }
    BOOL bPaid = FALSE;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 0 || dwPage == 2)
    {
        // The asm reads the NPC through an sp offset IDA shows as the third argument (its sp
        // delta is off by 8 there); the real slot is the first argument.
        pPlayer->TerminateMenu();
        pQuest->UpdateSpots(pPlayer, pNPC);
    }
    else if (dwPage == 3)
    {
        sBasicQuestData* pPayData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
        }
        else
        {
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(dwID);
            if (pQuest->PayQuest(pPlayer, pNPC, 1))
            {
                if (pszProofItem)
                    QuestScript_RemoveItems((DWORD_PTR)pszProofItem, pPlayer);
                bPaid = TRUE;
            }
            else
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
            }
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && pQuest->m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return pQuest->UpdateSpots(pPlayer, pNPC);
}

// Slot 41 of CQNO_CH_HWAN_2_1 (vf41 0x9024D0, C128) and CQNO_EU_HWAN_2_1 (vf41 0x9081E0, C132):
// one shape, two copies (C132 moved the C128 body here). Event 29 (the player, the killed
// monster in the fourth argument): with quest data and the status 7 or 1, for apszMob[i] the
// object kept in the world layer data apszLayer[i] (its low DWORD) gets ActivateAI(0) and a
// TTimer (the quest's OnTimer_Second: kind 1, event 31, once after 10000 ms). eax: AddHandler's
// 0, else the last value the binary computed (the quest data, the status, the compare or the
// layer data).
template <class TTimer>
inline INT_PTR WakeLayerSoldier(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pMob,
                            const char* const* apszMob, const char* const* apszLayer)
{
    INT_PTR nResult = pPlayer->GetQuestData(pQuest->m_dwID);
    if (!nResult)
        return 0;
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
        if (byStatus != 1)
            return byStatus;
    }
    int i = 0;
    for (;;)
    {
        nResult = g_pEventGameServer->CompareText(pMob->GetCodeName(), apszMob[i]);
        if (!nResult)
            break;
        if (++i >= 2)
            return nResult;
    }
    __int64* pLayerData = pPlayer->GetWorldLayerData(apszLayer[i]);
    IGObj* pSoldier = (IGObj*)*(const DWORD_PTR*)pLayerData;
    if (!pSoldier)
        return (INT_PTR)pLayerData;
    pSoldier->ActivateAI(0);
    TTimer* pTimer = new TTimer;
    pTimer->SetTimer(10000, 0);
    return pSoldier->GetEventHandlers()->AddHandler(1, 31, pTimer, NULL);
}

// sub_908350 (C132; slot 42 of CQNO_CH_HWAN_1_1 / 2_1 and CQNO_EU_HWAN_1_1 / 2_1: one body by
// identical code folding, QNO_EU_HWAN_2_1.cpp by address; the slots forward here): event 30 of
// a running quest (1 / 7 / 8) whose instance runs (the started BYTE 2) while the player is in
// the instance world (GetWorldID against m_570): the time left resent (UpdateQuestTimeLimit,
// m_byRemainTime as minutes / seconds). eax (a WORD in the binary): the third status read, 0,
// the quest data, the world WORD (the high bytes there are the stack address GetWorldID
// returns; dropped here) or the call's result.
inline INT_PTR ResendInstanceTime(CBasicQuest* pQuest, IGObj* pPlayer)
{
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 1 && pPlayer->GetQuestStatus(pQuest->m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
        if (byStatus != 8)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData || pData->m_bStarted != 2)
        return (INT_PTR)pData;
    GOBJ_POSITION pos;
    WORD wWorld = pPlayer->GetWorldID(&pos)->wGameWorldID;
    if (wWorld != pQuest->m_570.wValue)
        return wWorld;
    return pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, pData->m_byRemainTime / 60,
                                         pData->m_byRemainTime % 60, 0);
}

// sub_90B300 (C132; slot 32 of CQNO_CH_HWAN_1_1, CQNO_EU_HWAN_2_1 and CQNO_EU_HWAN_2_5: one body
// by identical code folding, QNO_EU_HWAN_2_5.cpp by address; the slots forward here): event 14
// in the quest's instance world (GetWorldID against m_570; no NULL test of the player, unlike
// CQNO_CH_HWAN_2_1's vf32): a set mission mask and the seconds left are each counted down by one
// and saved. eax (a char in the binary): 0 without quest data; the world WORD on another world
// (the high bytes are the stack address GetWorldID returns; dropped here); else the low byte the
// seconds BYTE over the last result, or the second save's result.
//
// sub_9055D0 (C132; slot 32 of CQNO_CH_HWAN_1_5 / 2_5 and CQNO_EU_HWAN_1_5, folded, in
// QNO_EU_HWAN_2_1.cpp by address) is the same with pszTick: the seconds left 0, 10 or 5 after
// the count send it (the binary's text is byte_AE07FC, the empty string). C133: CQNO_EU_HWAN_1_1's
// own vf32 (0x8FAA00) sends it at 0 and 10 only (bTick5 FALSE).
inline int CountDownInWorld(CBasicQuest* pQuest, IGObj* pPlayer, const char* pszTick = NULL,
                            BOOL bTick5 = TRUE)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    GOBJ_POSITION pos;
    int nResult = pPlayer->GetWorldID(&pos)->wGameWorldID;
    if ((WORD)nResult != pQuest->m_570.wValue)
        return nResult;
    if (pData->m_byMissionMask)
    {
        --pData->m_byMissionMask;
        nResult = pPlayer->SaveQuestNow(pQuest->m_dwID);
    }
    BYTE byTime = pData->m_byRemainTime;
    nResult = (nResult & ~0xFF) | byTime;
    if (byTime)
    {
        BYTE byLeft = byTime - 1;
        pData->m_byRemainTime = byLeft;
        if (pszTick && (!byLeft || byLeft == 10 || (bTick5 && byLeft == 5)))
            pPlayer->SendQuestEventMessage((DWORD_PTR)pszTick, 1, 0);
        nResult = pPlayer->SaveQuestNow(pQuest->m_dwID);
    }
    return nResult;
}

// Group Q079 (C132; slot 32 of CQNO_EU_GENERAL_1 vf32 0x8B7C40 and CQNO_CA_GORIA_6 vf32
// 0x8C1220, one copy per quest; CQNO_EU_EASTEU_14_1's vf32 without the time limit reset): event
// 14 of the timed item quests: with quest data and seconds left, one second off; at 0 pszItem
// removed, the status 1 (1, 1), the time limit 0, pszOver, m_w0A 5 and slot 69; at 10 / 5 the
// warnings psz10 / psz5. Every tenth second the time limit resent; then saved. The binary
// returns a char: 0 without quest data or time left, else SaveQuestNow's low byte.
inline int TimedItemTick(CBasicQuest* pQuest, IGObj* pPlayer, const char* pszItem,
                         const char* pszOver, const char* psz10, const char* psz5)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData || !pData->m_byRemainTime)
        return 0;
    BYTE byLeft = --pData->m_byRemainTime;
    if (!byLeft)
    {
        QuestScript_RemoveItems((DWORD_PTR)pszItem, pPlayer);
        pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
        pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, 0, 0);
        pPlayer->SendQuestEventMessage((DWORD_PTR)pszOver, 1, 0);
        pData->m_w0A = 5;
        pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else if (byLeft == 10)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)psz10, 1, 0);
    }
    else if (byLeft == 5)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)psz5, 1, 0);
    }
    BYTE byTime = pData->m_byRemainTime;
    if (!(byTime % 10))
        pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, byTime / 60, byTime % 60, 0);
    return (BYTE)pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// sub_8F7E70 (C132; slot 24 of CQNO_CH_HWAN_1_5 / 2_5 and CQNO_EU_HWAN_1_5 / 2_5: one body by
// identical code folding, QNO_EU_HWAN_1_1.cpp by address; the slots forward here): event 4 of
// the Hwan instance quests: with quest data the result info cleared, then the kill missions
// (kind 2) while the player's body mode (slot 64) is 1: a counted kill marks the missions (100),
// saved, slot 69 (no mission test) and the result of mission kind 4. eax: 0 without quest data,
// the body mode when it is not 1, else the handler vector (the loop's end test).
inline INT_PTR HwanKillMissions(CBasicQuest* pQuest, IGObj* pPlayer, int nEvent, int nKind,
                                IGObj* pMob)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    pPlayer->SetEventResultInfo(pQuest->m_dwID, 0, 0);
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = pQuest->m_vecMissionHandler.begin();
         it != pQuest->m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (pQuest->m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        sQuestMissionHead* pMission = pQuest->m_vecMission.at(nMission);
        BYTE byMode = pPlayer->GetBodyMode();
        if (byMode != 1)
            return byMode;  // eax: the BYTE (the high bytes are the callee's)
        if (!(*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pMob))
            continue;
        pData->m_byMissionMask = 100;
        pPlayer->SaveQuestNow(pQuest->m_dwID);
        pQuest->CheckComplete(pPlayer, 0, 1, NULL, 0);
        pQuest->UpdateMissionResult(pPlayer, 4, pMission->m_by08, 1);
    }
    return (INT_PTR)&pQuest->m_vecMissionHandler;
}


// sub_8E6440 (C133; slot 22 of CQNO_TQ_BAEKRYOUNG_13 and, by identical code folding, of
// CQNO_RM_SLAVE2_2 / CQNO_TQ_BAEKRYOUNG_5 / CQNO_WC_POTION_3 / 4 / CQNO_WC_SMITH_3; the slots
// forward here): the talk of the first NPC of m_pNPCList goes to the quest's slot 103
// (OnFirstNPCTalk), the one of the second NPC to slot 104 (OnSecondNPCTalk). eax: the slot's,
// or the second CompareText's result.
template <class TQuest>
inline INT_PTR TwoNPCTalk(TQuest* pQuest, IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    const char* pszCode = pNPC->GetCodeName();
    if (!g_pEventGameServer->CompareText(pszCode, pQuest->m_pNPCList->m_apszNPC[0]))
        return pQuest->OnFirstNPCTalk(pNPC, nEvent, nKind, pPlayer);
    int nResult = g_pEventGameServer->CompareText(pszCode, pQuest->m_pNPCList->m_apszNPC[1]);
    if (!nResult)
        return pQuest->OnSecondNPCTalk(pNPC, nEvent, nKind, pPlayer);
    return nResult;
}

// Group Q044 (C133; slot 103 of CQNO_TQ_BAEKRYOUNG_10 / 15 / 16, slot 105 of
// CQNO_TQ_BAEKRYOUNG_13; one copy per quest): CreateJobInstance's request for the quest's world
// (m_570; kind 6, 0, 2, 1, dwDuration ms, 60000 ms empty time, 26) without a test: the start
// state (slot 93 with 1) is asked and not read, Quest::CGameServer::CreateInstanceWorld (its
// result not read). The binary returns the char 1.
inline BOOL CreateInstanceUnchecked(CBasicQuest* pQuest, IGObj* pPlayer, DWORD dwDuration)
{
    GAMEWORLD_CREATE_REQUEST request;
    request.wWorldID = pQuest->m_570.wValue;
    request.wLayer = pQuest->m_570.wSet;
    request.Param.m_dw0 = pPlayer->GetJID();
    request.Param.m_b4 = 6;
    request.Param.m_dw8 = 0;
    request.Param.m_b12 = 2;
    request.Param.m_b13 = 1;
    request.Param.m_dwDuration = dwDuration;
    request.Param.m_dwEmptyRemainTime = 60000;
    request.Param.m_b24 = 26;
    pQuest->GetStartState(pPlayer, 1);
    g_pEventGameServer->CreateInstanceWorld((const DWORD*)&request);
    return 1;
}

// The talk of the instance catch quests CQNO_TQ_BAEKRYOUNG_14 (vf22 0x8E8890) and
// CQNO_TQ_BAEKRYOUNG_16 (vf22 0x8EBE30; 1.000, only pszNoReward differs; one copy per quest,
// C133, checked in the asm): one NPC (handler 0). Kind 0: running with a reward the pay step 1
// and the reward window (page 3), without one pszNoReward (page 44); status 2 the reward window
// (page 3). Kind 1: the spots. Kind 2 (not status 4): page 3 pays (slot 65 with 1; a failure or
// missing quest data is logged), page 44 raises event 8 (the quest reset, slot 29), another
// page asserts; then the menu is closed, COMMON_END after a pay (m_dw48C) and the spots. The
// binary returns void: eax is the last call's here (0 where it ends on a test).
inline INT_PTR InstanceRewardTalk(CBasicQuest* pQuest, IGObj* pNPC, int nKind, IGObj* pPlayer,
                              const char* pszNoReward)
{
    if (!pQuest->m_bReady)
        return 0;
    DWORD dwID = pQuest->m_dwID;
    sQuestMenuContext* pMenu = GetMenuContext(pPlayer);
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
    DWORD_PTR dwHandler = pQuest->m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(dwID) == 4)
            return 0;
        if (IsInProgress(pPlayer, dwID))
        {
            if (!pQuest->HasReward(pPlayer))
            {
                pMenu->m_dwPage = 44;
                return ShowMenu(pPlayer, dwID, pszNoReward, &pQuest->m_apszAnswer[0], 1, dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(dwID);
            int nResult = pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(dwID, 4, (DWORD_PTR)pQuest->m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return pQuest->UpdateSpots(pPlayer, pNPC);
    if (nKind != 2 || pPlayer->GetQuestStatus(dwID) == 4)
        return 0;
    DWORD dwPage = pMenu->m_dwPage;
    BOOL bPaid = FALSE;
    if (dwPage == 3)
    {
        sBasicQuestData* pPay = GetQuestData<sBasicQuestData>(pPlayer, dwID);
        if (pPay)
        {
            pPay->m_byPayStep = 1;
            pPlayer->SaveQuestNow(dwID);
            if (pQuest->PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
        }
        else
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), dwID, pPlayer->GetCharName());
        }
    }
    else if (dwPage == 44)
    {
        pPlayer->RaiseEvent(dwID, 8, 0, 0);
    }
    else
    {
        BSAssertFail();
    }
    pPlayer->TerminateMenu();
    if (bPaid && pQuest->m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return pQuest->UpdateSpots(pPlayer, pNPC);
}

// The quest data reset of a quest (no NULL test, as the binary): the dialog count, started,
// the mission mask 0xFF, the reward key.
inline void ResetInstanceData(IGObj* pPlayer, DWORD dwQuestID)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, dwQuestID);
    pData->m_w0C = 0;
    pData->m_bStarted = 0;
    pData->m_byMissionMask = 0xFF;
    pData->m_byRewardKey = 0;
}

// Event 8 of CQNO_TQ_BAEKRYOUNG_14 (vf29 0x8E8B80) and CQNO_TQ_BAEKRYOUNG_16 (vf29 0x8EC120;
// only the previous quest differs; one copy per quest, C133): the quest data reset and saved,
// the quest dropped (slot 63 with 1); ready: the spots and one repeat given back (below
// m_nRepeatMax). Then the previous quest pszPrevQuest is reset too: its data, its achievement
// count 0, saved, and its event 8 raised. eax: that RaiseEvent's.
inline INT_PTR ResetInstancePair(CBasicQuest* pQuest, IGObj* pPlayer, const char* pszPrevQuest)
{
    ResetInstanceData(pPlayer, pQuest->m_dwID);
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    pQuest->DropQuest(pPlayer, 1);
    if (pQuest->m_bReady)
    {
        pQuest->UpdateSpots(pPlayer, NULL);
        sQuestCondition* pCond = pQuest->m_pCondition;
        if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
            ++pCond->m_nRepeatLeft;
    }
    DWORD dwPrev = g_pEventGameServer->GetQuestIDByCodeName(pszPrevQuest);
    ResetInstanceData(pPlayer, dwPrev);
    pPlayer->SetQuestAchievementCount(dwPrev, 0);
    pPlayer->SaveQuestNow(dwPrev);
    return pPlayer->RaiseEvent(dwPrev, 8, 0, 0);
}

// Event 5 of CQNO_TQ_BAEKRYOUNG_14 (vf23 0x8E8C80) and CQNO_TQ_BAEKRYOUNG_16 (vf23 0x8EC220,
// 0.957; one copy per quest, C133): a dropped quest (6) never started starts again (slot 61),
// saved, CBasicQuest::OnEvent05; BAEKRYOUNG_16 starts it again then (bStartAgain); then the
// instance (slot 104). The quest data is not tested for NULL. eax: slot 104's.
template <class TQuest>
inline int RestartThenEvent05(TQuest* pQuest, IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer,
                              BOOL bStartAgain)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
    if (!pData->m_bStarted && byStatus == 6)
        pQuest->StartQuest(pPlayer);
    pPlayer->SaveQuestNow(pQuest->m_dwID);
    pQuest->CBasicQuest::OnEvent05(pObj, nEvent, nKind, pPlayer);
    if (bStartAgain)
        pQuest->StartQuest(pPlayer);
    return pQuest->EnterInstance(pPlayer);
}

// sub_8EC2B0 (C133; slot 32 of CQNO_TQ_BAEKRYOUNG_14 / 16, one body by identical code folding,
// QNO_TQ_BAEKRYOUNG_16.cpp by address; the slots forward here): event 14 in the quest's world
// (m_570): the fetch countdown (+2) and the catch seconds (+4) counted down; at 0 the COS is
// deleted (a missing one logs "don`t have Catch Mob"), the status 1 (1, 1) and
// slot 69. The binary returns a char: 0 without quest data; in another world the world ID word
// (the high word is the quest data's); the catch time 0: the byte 0; else SaveQuestNow's low
// byte.
inline int InstanceCatchTick(CBasicQuest* pQuest, IGObj* pPlayer)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    GOBJ_POSITION pos;
    WORD wWorld = pPlayer->GetWorldID(&pos)->wGameWorldID;
    if (wWorld != pQuest->m_570.wValue)
        return (int)(((DWORD_PTR)pData & 0xFFFF0000u) | wWorld);
    if (pData->m_byMissionMask)
    {
        --pData->m_byMissionMask;
        pPlayer->SaveQuestNow(pQuest->m_dwID);
    }
    if (!pData->m_byRemainTime)
        return 0;   // eax: the byte 0 (the high bytes are the callee's)
    if (!--pData->m_byRemainTime)
    {
        if (!pPlayer->SearchHaveCatchMob(pQuest->m_pCatchMonster->m_dwRefObjID))
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    pQuest->m_strCodeName.c_str(), pQuest->m_dwID,
                                    pPlayer->GetCharName());
        }
        pPlayer->DeleteCatchCOS(pQuest->m_pCatchMonster->m_dwRefObjID);
        pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
        pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    return (BYTE)pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// sub_8EC3E0 (C133; slot 39 of CQNO_TQ_BAEKRYOUNG_14 / 16, one body by identical code folding):
// event 25, the COS pszCOS gone (pOther a COS of that code name): deleted, the catch time 0,
// slot 69, the time limit 0, the status 1 (1, 1), saved. The folded body compares
// "NPC_CH_QT_FLAMEMASTER_COS" for both quests (BUG(GS-3852): BAEKRYOUNG_16's COS is
// NPC_CH_QT_MOONSHADOW_COS). eax: the failing check's result, else SaveQuestNow's.
inline int InstanceCatchLost(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pOther, const char* pszCOS)
{
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, pQuest->m_dwID);
    if (!pData)
        return 0;
    int nResult = pOther->IsCOS();
    if (!nResult)
        return nResult;
    nResult = g_pEventGameServer->CompareText(pOther->GetCodeName(), pszCOS);
    if (nResult)
        return nResult;
    pPlayer->DeleteCatchCOS(pQuest->m_pCatchMonster->m_dwRefObjID);
    pData->m_byRemainTime = 0;
    pQuest->CheckComplete(pPlayer, 0, 0, NULL, 0);
    pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, 0, 0, 0);
    pPlayer->UpdateQuestStatus(pQuest->m_dwID, 1, 1, 1);
    return pPlayer->SaveQuestNow(pQuest->m_dwID);
}

// sub_8EC4C0 (C133; slot 42 of CQNO_TQ_BAEKRYOUNG_14 / 16, one body by identical code folding;
// from the asm): event 30 of a running quest (1 / 7 / 8) with the started byte 2 in the quest's
// world: a player who has no catch COS (else an assert) gets one: the catch monster spawned at
// the player's place (kind 2, angle 0, radius 5, the player as owner) and made the player's
// COS (m_byArg), then the time left resent. The binary returns a short: the value it tested
// last, 0 for a failed spawn, else UpdateQuestTimeLimit's.
inline INT_PTR InstanceCatchRespawn(CBasicQuest* pQuest, IGObj* pPlayer)
{
    DWORD dwID = pQuest->m_dwID;
    if (pPlayer->GetQuestStatus(dwID) != 1 && pPlayer->GetQuestStatus(dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(dwID);
        if (byStatus != 8)
            return byStatus;
    }
    sBasicQuestData* pData = GetQuestData<sBasicQuestData>(pPlayer, dwID);
    if (!pData || pData->m_bStarted != 2)
        return (INT_PTR)pData;
    GOBJ_POSITION pos;
    WORD wWorld = pPlayer->GetWorldID(&pos)->wGameWorldID;
    if (wWorld != pQuest->m_570.wValue)
        return wWorld;
    if (pPlayer->SearchHaveCatchMob(pQuest->m_pCatchMonster->m_dwRefObjID) == 1)
    {
        BSAssertFail();
        return 0;
    }
    GOBJ_PLACE place;
    ClearPlace(&place);
    pQuest->GetObjPlace(pPlayer, &place);
    GOBJ_POSITION posSpawn;
    const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&posSpawn);
    INT_PTR nCOS =
        g_pEventGameServer->SpawnMonster(pdwWorld, 2, pQuest->m_pCatchMonster->m_dwRefObjID,
                                                pQuest->m_pCatchMonster->m_dwAI, place, 0, 5.0f,
                                                pPlayer, 0);
    if (!nCOS)
        return 0;
    if (!pPlayer->SpawnCatchCOSForCatchQuest((DWORD)nCOS, pQuest->m_pCatchMonster->m_byArg))
        return 0;
    return pPlayer->UpdateQuestTimeLimit(dwID, pData->m_byRemainTime / 60,
                                         pData->m_byRemainTime % 60, 0);
}

/// sub_8B73B0 (C135; slot 24 of CQNO_EU_FERRY2_1 and CQNO_EU_GENERAL_2, one body by identical
// code folding, QNO_EU_GENERAL_1.cpp by address; the slots forward here): event 4: the result
// info of the quest cleared (slot 128 with 0, 0); with the party condition (slot 90) the first
// gather mission (kind 1; vector::at checks) whose handler counts the event checks the
// completion (slot 69 with 0, 1); the loop goes on to the end without calling the others. eax:
// CheckParty's 0, else the handler vector (the loop's end test).
inline INT_PTR PartyGatherMissions(CBasicQuest* pQuest, IGObj* pPlayer, int nEvent, int nKind,
                               IGObj* pMob)
{
    BOOL bCounted = FALSE;
    pPlayer->SetEventResultInfo(pQuest->m_dwID, 0, 0);
    int nResult = pQuest->CheckParty(pPlayer);
    if (!nResult)
        return nResult;
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = pQuest->m_vecMissionHandler.begin();
         it != pQuest->m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (pQuest->m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_GATHER_FROM_MONSTER ||
            bCounted)
            continue;
        if ((*it)->OnEvent(pQuest->m_vecMission.at(nMission), pPlayer, nEvent, nKind, pMob))
        {
            pQuest->CheckComplete(pPlayer, 0, 1, NULL, 0);
            bCounted = TRUE;
        }
    }
    return (INT_PTR)&pQuest->m_vecMissionHandler;
}

// CH sub_8F8610 (C135; slot 22 of CQNO_CH_HWAN_1_6 and, by identical code folding, of
// CQNO_CH_HWAN_2_6; QNO_EU_HWAN_1_1.cpp by address) / EU sub_90B7C0 (CQNO_EU_HWAN_1_6 and
// CQNO_EU_HWAN_2_6; QNO_EU_HWAN_2_5.cpp by address), the same code with the NPC pszNPC
// (NPC_CH_GENARAL / NPC_EU_GENERAL): the menu context and the quest data are asked (not read);
// at pszNPC the first deliver mission (3) of m_vecMission goes to the quest's slot 103
// (DeliverTalk); without one, or at another NPC, CBasicQuest's slot 22. Not ready: eax is not
// set (0 here). The binary returns void: eax is the slot's result.
template <class TQuest>
inline INT_PTR DeliverTalkAt(TQuest* pQuest, const char* pszNPC, IGObj* pNPC, int nEvent, int nKind,
                         IGObj* pPlayer)
{
    if (!pQuest->m_bReady)
        return 0;   // eax not set
    pPlayer->GetMenuContext();
    pPlayer->GetQuestData(pQuest->m_dwID);
    if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), pszNPC))
    {
        for (std::vector<sQuestMissionHead*>::iterator it = pQuest->m_vecMission.begin();
             it != pQuest->m_vecMission.end(); ++it)
        {
            if ((*it)->m_dw09 == QUEST_MISSION_DELIVER_ITEM)
                return pQuest->DeliverTalk((sQuestMission3*)*it, pNPC, nEvent, nKind, pPlayer);
        }
    }
    return pQuest->CBasicQuest::OnEvent01(pNPC, nEvent, nKind, pPlayer);
}

// sub_8A5CA0 (C137; slot 22 of CQNO_KT_ACCESSORY_2, CQNO_KT_ACCESSORY_3 and CQNO_KT_SMITH_3, one
// body by identical code folding; QNO_KT_ACCESSORY_2.cpp): the talk of a quest with one NPC
// from the quest's texts, without script, mission talks or a party test.
INT_PTR PlainTalk(CBasicQuest* pQuest, IGObj* pNPC, int nKind, IGObj* pPlayer);
}  // namespace QuestScript
