#include "SR_GameServer/QuestScriptLua.h"

#include <stdio.h>
#include <stdlib.h>

#include <string.h>
#include <strsafe.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/thread/ScriptState.h"             // g_QuestScriptState
#include "ServerCommon/GameWorldCommon.h"         // sGameWorldCreateParam
#include "ServerCommon/RefRecords.h"              // RefGameWorld
#include "ServerCommon/ReferenceData.h"           // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/GameServerExtern.h"       // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"        // Quest::CGameServer
#include "SR_GameServer/Quest/BasicQuest.h"       // CBasicQuest, g_vecBasicQuest
#include "SR_GameServer/Quest/NormalEvent.h"      // CQuestScriptData, g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"  // sQuestMenuContext
#include "SR_GameServer/GameEventArg.h"           // CGameEventArg (COnDead)
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/EventHandlers.h"         // CEventHandlers::AddBeforeHandler (C129)
#include "SR_GameServer/GameExtern.h"            // CReferenceData::FindObjByCodeName (C129)

// 0xD6A9F0 (EventHandlers.cpp): the global event handlers (LuaEventRegister).
extern CEventHandlers* g_pGlobalEventHandlers;

// sub_871AE0 (C124; the name in edx, the object pushed).
CQuestBase::CQuestBase(const char* pszCodeName)
    : m_dwID(0), m_nAutoQuest(0), m_nMinLevel(1), m_byEvent(0), m_by2D(0), m_by2E(0),
      m_byGlobalEvent(0)
{
    m_strCodeName.assign(pszCodeName, strlen(pszCodeName));
}

// sub_869B60 (chunk 60; the same code as the event scripts' sub_930820 in NormalEvent.cpp).
// The find handle is closed on every path (the binary never closes it).
int QuestScript_LoadFiles()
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
        if (!g_QuestScriptState.DoFile(strPath.c_str()))
        {
            BSAssertFail();
            FindClose(hFind);
            return 0;
        }
        while (FindNextFileA(hFind, &findData))
        {
            strPath.assign("./Script/VIETNAM/", 0x11);
            strPath.append(findData.cFileName, strlen(findData.cFileName));
            if (!g_QuestScriptState.DoFile(strPath.c_str()))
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

// sub_86BA00
int LuaSetRealTime(lua_State* L)
{
    g_pQuestScriptData->m_Block.m_dwFlags |= 0x100000;
    return 0;
}

// sub_86CCB0
int LuaTerminateQuestMenu(lua_State* L)
{
    g_pQuestScriptData->m_Block.m_pPlayer->TerminateMenu();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// C124: the other quest script functions of 0x869D70 .. 0x86D7C0 (registered by sub_8706B0 under
// the names in their comments). The arguments are read with CScriptState::OptNumber (default 0.0)
// and OptString (NULL for nil) in the original's order; a number is converted with the
// truncating x87 store (fistp with chop: (int), or (__int64) where the original stores 64 bits).
// The return value is the number of results the function pushed (0 / 1, as the original).

namespace
{

double ArgNum(int nArg)
{
    return g_QuestScriptState.OptNumber(nArg, 0.0);
}

int ArgInt(int nArg)
{
    return (int)g_QuestScriptState.OptNumber(nArg, 0.0);
}

// The arguments the original stores with a 64-bit fistp (only the low DWORD is used).
DWORD ArgI64(int nArg)
{
    return (DWORD)(__int64)g_QuestScriptState.OptNumber(nArg, 0.0);
}

const char* ArgStr(int nArg)
{
    return g_QuestScriptState.OptString(nArg);
}

sQuestScriptBlock& Block()
{
    return g_pQuestScriptData->m_Block;
}

// The quest of the ID in g_vecBasicQuest (the search over the vector 0xD67510 the functions
// inline, slot 6 GetID). BUG(GS-3670): without a match the original goes on with whatever value
// its register held (a script argument, the player); the callers pass that value as pNotFound
// and use it as the quest.
CBasicQuest* FindQuestByID(DWORD dwID, CBasicQuest* pNotFound)
{
    // C141: the vector holds CQuestBase* (events too); the binary uses the match as a quest.
    for (std::vector<CQuestBase*>::iterator it = g_vecBasicQuest.begin();
         it != g_vecBasicQuest.end(); ++it)
    {
        if ((*it)->GetID() == dwID)
            return static_cast<CBasicQuest*>(*it);
    }
    return pNotFound;
}

// The NAME == key test of the string lists (CompareStringA, locale 0x400, flags 0).
bool IsKey(const char* pszName, const char* pszKey)
{
    int nKeyLen = lstrlenA(pszKey);
    return CompareStringA(0x400, 0, pszName, lstrlenA(pszName), pszKey, nKeyLen) == CSTR_EQUAL;
}

// A string pushed onto a name list of the block (assign(text, strlen), then push_back).
void PushName(std::vector<std::string>& vec, const char* psz)
{
    std::string str;
    str.assign(psz, strlen(psz));
    vec.push_back(str);
}

}  // namespace

// sub_869D70 "LuaSetAchievedPoint"
int LuaSetAchievedPoint(lua_State* L)
{
    int nPoint = ArgInt(1);
    const char* psz = ArgStr(2);
    Block().m_nAchievedPoint = nPoint;
    Block().m_pszAchievedPoint = psz;
    return 0;
}

// sub_869DC0 "LuaSetAchievedSkillPont"
int LuaSetAchievedSkillPont(lua_State* L)
{
    Block().m_nSkillPoint = ArgInt(1);
    return 0;
}

// sub_869E00 "LuaSetHwanLevel"
int LuaSetHwanLevel(lua_State* L)
{
    Block().m_nHwanLevel = ArgInt(1);
    return 0;
}

// sub_869E40 "LuaSetJobTypeStartCondition" (registered twice); the first argument is read only.
int LuaSetJobTypeStartCondition(lua_State* L)
{
    ArgNum(1);
    BYTE byJob = (BYTE)ArgInt(2);
    double dEqual = ArgNum(3);
    Block().m_byJob = byJob;
    Block().m_bJobEqual = (BYTE)(int)dEqual;
    return 0;
}

// sub_869EF0 "LuaSetRaceStartCodition"
int LuaSetRaceStartCodition(lua_State* L)
{
    DWORD dwFlags = ArgI64(1);
    double dCountry = ArgNum(2);
    Block().m_dwFlags |= dwFlags;
    Block().m_byCountry = (BYTE)(int)dCountry;
    return 0;
}

// sub_869F90 "LuaSetStartCodition" (flag count, flags..., party level, minimum level): the
// start of a quest's set-up. The first two arguments are read once for nothing.
int LuaSetStartCodition(lua_State* L)
{
    ArgNum(1);
    ArgNum(2);
    sQuestScriptBlock& block = g_pQuestScriptData->m_Block;
    block.m_dwFlags = 0;
    block.m_byJob = 0;
    block.m_bJobEqual = 0;
    block.m_nScriptFuncCount = 0;
    block.m_byAchievementLimit = 0;
    block.m_byCountry = 0;
    block.m_nAchievedPoint = 0;
    block.m_pszAchievedPoint = NULL;
    block.m_nHwanLevel = 0;
    block.m_nNPCHandlerCount = 0;
    memset(block.m_aapszMenu, 0, sizeof(block.m_aapszMenu));
    // The whole block is zeroed; the binary memsets over its string, the five name vectors and
    // the map as well (their buffers leak, the map loses its head node), here they are cleared.
    memset(&block, 0, FIELD_OFFSET(sQuestScriptBlock, m_str50));
    block.m_str50.clear();
    memset(&block.m_dwQuestID, 0, FIELD_OFFSET(sQuestScriptBlock, m_vec2F74) -
                                      FIELD_OFFSET(sQuestScriptBlock, m_dwQuestID));
    block.m_vec2F74.clear();
    block.m_vec2F84.clear();
    block.m_vec2F94.clear();
    block.m_vec2FA4.clear();
    block.m_vec2FB4.clear();
    block.m_map2FC4.clear();
    block.m_pPlayer = NULL;
    block.m_pObject = NULL;
    block.m_nKind = 0;
    block.m_dwHandlers = 0;
    int nEnd = ArgInt(1) + 2;
    for (int i = 2; i < nEnd; ++i)
        g_pQuestScriptData->m_Block.m_dwFlags |= ArgI64(i);
    int nPartyLevel = ArgInt(nEnd);
    double dMinLevel = ArgNum(nEnd + 1);
    g_pQuestScriptData->m_Block.m_dwPartyLevel = (DWORD)nPartyLevel;
    g_pQuestScriptData->m_Block.m_nMinLevel = (int)dMinLevel;
    return 0;
}

// sub_86A100 "LuaSetOtherStartCondition"
int LuaSetOtherStartCondition(lua_State* L)
{
    BYTE byOther = (BYTE)ArgInt(1);
    double dCountry = ArgNum(2);
    Block().m_byOtherStart = byOther;
    Block().m_byCountry = (BYTE)(int)dCountry;
    return 0;
}

// sub_86A180 "LuaSetAchievementLimit"
int LuaSetAchievementLimit(lua_State* L)
{
    Block().m_byAchievementLimit = (BYTE)ArgInt(1);
    return 0;
}

// sub_86A1C0 "LuaSetStartMethod" (method, NPC count, NPC code names...); argument 3 is read once
// before the loop reads it again.
int LuaSetStartMethod(lua_State* L)
{
    DWORD dwMethod = ArgI64(1);
    int nCount = ArgInt(2);
    ArgStr(3);
    Block().m_dwStartMethod = dwMethod;
    Block().m_nNPCHandlerCount = nCount;
    for (int i = 0; i < nCount; ++i)
        g_pQuestScriptData->m_Block.m_apszStartNPC[i] = ArgStr(i + 3);
    return 0;
}

// sub_86A280 "LuaInsertMissionOrCompleteNpc"
int LuaInsertMissionOrCompleteNpc(lua_State* L)
{
    PushName(Block().m_vec2F84, ArgStr(1));
    return 0;
}

// sub_86A340 "LuaInsertQuestNeedItem"
int LuaInsertQuestNeedItem(lua_State* L)
{
    PushName(Block().m_vec2F94, ArgStr(1));
    return 0;
}

// sub_86A400 "LuaInsertDependancyQuestsOneClear" (count, quest code names...)
int LuaInsertDependancyQuestsOneClear(lua_State* L)
{
    int nCount = ArgInt(1);
    for (int i = 0; i < nCount; ++i)
        PushName(Block().m_vec2FB4, ArgStr(i + 2));
    return 0;
}

// sub_86A500 "LuaInsertDependancyQuests" (count, quest code names...)
int LuaInsertDependancyQuests(lua_State* L)
{
    int nCount = ArgInt(1);
    for (int i = 0; i < nCount; ++i)
        PushName(Block().m_vec2FA4, ArgStr(i + 2));
    return 0;
}

// sub_86A600 "LuaSetMissionDataSize" (quest ID, mission count): the count goes into the quest
// (Set484) and the block. The ecx Set484 leaves is the count.
int LuaSetMissionDataSize(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    int nCount = (int)ArgNum(2);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, (CBasicQuest*)(INT_PTR)nCount); // GS-3670
    pQuest->Set484((DWORD)nCount);
    Block().m_nMissionCount = nCount;
    return 0;
}

// sub_86A6D0 "LuaGetQuestID": the block's quest ID (unsigned). 1 result.
int LuaGetQuestID(lua_State* L)
{
    g_QuestScriptState.PushNumber((double)Block().m_dwQuestID);
    return 1;
}

// sub_86A710 "LuaSetWorldConfig" (quest ID, value, world code name): +0x56C of the quest; with
// the world of the code name its ID goes into +0x570 and is pushed (0 results reported, as the
// original), else 0 is pushed and 1 returned.
int LuaSetWorldConfig(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    int nValue = (int)ArgNum(2);
    const char* pszWorld = ArgStr(3);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, (CBasicQuest*)(INT_PTR)nValue); // GS-3670
    pQuest->Set56C((BYTE)nValue);
    RefGameWorld* pWorld;
    {
        std::string strWorld;
        strWorld.assign(pszWorld, strlen(pszWorld));
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld)
    {
        g_QuestScriptState.PushNumber(0.0);
        return 1;
    }
    pQuest->Set570((WORD)pWorld->ID);
    g_QuestScriptState.PushNumber((double)(DWORD)pWorld->ID);
    return 0;
}

// sub_86A960 "LuaGetNameQuestID" (code name): the quest ID of the code name from the quest
// manager (Quest::CGameServer slot 12 via sub_927A20; the search of g_vecBasicQuest the original
// runs before is not used). 1 result.
int LuaGetNameQuestID(lua_State* L)
{
    const char* pszCodeName = ArgStr(1);
    for (std::vector<CQuestBase*>::iterator it = g_vecBasicQuest.begin();
         it != g_vecBasicQuest.end(); ++it)
    {
        if (IsKey((*it)->GetName(), pszCodeName))
            break;
    }
    // sub_927A20 (chunk 140): g_pEventGameServer->GetQuestIDByCodeName.
    DWORD dwID = g_pEventGameServer->GetQuestIDByCodeName(pszCodeName);
    g_QuestScriptState.PushNumber((double)dwID);
    return 1;
}

// sub_86AA20 "LuaSetMissionDifferentQuestData" (-, mission, kind, contents, quest ID, quest code
// name): mission kind 9.
int LuaSetMissionDifferentQuestData(lua_State* L)
{
    ArgNum(1);
    int m = ArgInt(2);
    int nKind = ArgInt(3);
    const char* pszContents = ArgStr(4);
    int nQuest = ArgInt(5);
    const char* pszQuest = ArgStr(6);
    sQuestScriptBlock& block = Block();
    block.m_abyMissionIndex[m] = (BYTE)m;
    block.m_anMissionKind[m] = nKind;
    block.m_anDifferentQuest[m] = nQuest;
    block.m_apszDifferentQuest[m] = pszQuest;
    block.m_apszContents[m] = pszContents;
    return 0;
}

// sub_86AB00 "LuaSetDeliverMissionData" (-, mission, kind, contents, NPC, item count,
// (count, item)..., talk count, talks...): mission kind 3.
int LuaSetDeliverMissionData(lua_State* L)
{
    ArgNum(1);
    int m = ArgInt(2);
    int nKind = ArgInt(3);
    const char* pszContents = ArgStr(4);
    const char* pszNPC = ArgStr(5);
    int nItems = (int)ArgNum(6);
    int nArg = 7;
    for (int i = 0; i < nItems; ++i)
    {
        g_pQuestScriptData->m_Block.m_aanDeliverCount[m][i] = ArgInt(nArg);
        ++nArg;
        g_pQuestScriptData->m_Block.m_aapszDeliverItem[m][i] = ArgStr(nArg);
        ++nArg;
    }
    int nTalks = ArgInt(nArg);
    ++nArg;
    for (int i = 0; i < nTalks; ++i)
        g_pQuestScriptData->m_Block.m_aapszTalk[m][i] = ArgStr(i + nArg);
    sQuestScriptBlock& block = Block();
    block.m_abyMissionIndex[m] = (BYTE)m;
    block.m_anMissionKind[m] = nKind;
    block.m_apszDeliverNPC[m] = pszNPC;
    block.m_apszContents[m] = pszContents;
    block.m_anDeliverCount[m] = nItems;
    return 0;
}

// sub_86ACB0 "LuaSetDeliverMissionData_EX": LuaSetDeliverMissionData's values, then the second
// item list (at most 10, asserted), the deliver talks (at most 8, asserted) and the pay values;
// the mission is marked extended.
int LuaSetDeliverMissionData_EX(lua_State* L)
{
    sQuestScriptBlock& block = Block();
    ArgNum(1);
    int m = ArgInt(2);
    block.m_abyMissionIndex[m] = (BYTE)m;
    block.m_anMissionKind[m] = ArgInt(3);
    block.m_apszContents[m] = ArgStr(4);
    block.m_apszDeliverNPC[m] = ArgStr(5);
    block.m_anDeliverCount[m] = ArgInt(6);
    int nArg = 7;
    for (int i = 0; block.m_anDeliverCount[m] > i; ++i)
    {
        block.m_aanDeliverCount[m][i] = ArgInt(nArg);
        ++nArg;
        block.m_aapszDeliverItem[m][i] = ArgStr(nArg);
        ++nArg;
    }
    block.m_anTalkCount[m] = ArgInt(nArg);
    ++nArg;
    for (int i = 0; block.m_anTalkCount[m] > i; ++i)
    {
        block.m_aapszTalk[m][i] = ArgStr(nArg);
        ++nArg;
    }
    BYTE byCount = (BYTE)(int)ArgNum(nArg);
    ++nArg;
    block.m_abyDeliver2Count[m] = byCount;
    if (byCount > 10)
    {
        BSAssertFail();         // the entries past ten are read but not stored
        block.m_abyDeliver2Count[m] = 10;
    }
    for (int i = 0; byCount > i; ++i)
    {
        int nItemCount = ArgInt(nArg);
        ++nArg;
        const char* pszItem = ArgStr(nArg);
        ++nArg;
        if (i < 10)
        {
            block.m_aanDeliver2Count[m][i] = nItemCount;
            block.m_aapszDeliver2Item[m][i] = pszItem;
        }
    }
    byCount = (BYTE)(int)ArgNum(nArg);
    ++nArg;
    block.m_abyDeliverTalkCount[m] = byCount;
    if (byCount > 8)
    {
        BSAssertFail();         // the talks past eight are read but not stored
        block.m_abyDeliverTalkCount[m] = 8;
    }
    for (int i = 0; byCount > i; ++i)
    {
        const char* pszTalk = ArgStr(nArg++);
        if (i < 8)
            block.m_aapszDeliverTalk[m][i] = pszTalk;
    }
    block.m_apszMission1CB4[m] = ArgStr(nArg);
    ++nArg;
    block.m_anMission1CD4[m] = ArgInt(nArg++);
    block.m_abyMission1CF4[m] = (BYTE)(int)ArgNum(nArg++);
    block.m_anMission1CFC[m] = ArgInt(nArg++);
    block.m_anGoldPerItem[m] = ArgInt(nArg++);
    block.m_anExpPerItem[m] = ArgInt(nArg);
    block.m_anSPExpPerItem[m] = ArgInt(nArg + 1);
    block.m_abyExtended[m] = 1;
    return 0;
}

// sub_86B090 "LuaInsertMissionNPC"
int LuaInsertMissionNPC(lua_State* L)
{
    PushName(Block().m_vec2F74, ArgStr(1));
    return 0;
}

// sub_86B150 "LuaGetQuestAchievementCount": the player's achievement count of the block's quest
// is asked for. BUG(GS-3671): the quest ID is pushed, not the count (the result is dropped).
int LuaGetQuestAchievementCount(lua_State* L)
{
    DWORD dwQuestID = Block().m_dwQuestID;
    Block().m_pPlayer->GetQuestAchievementCount(dwQuestID);
    g_QuestScriptState.PushNumber((double)dwQuestID);
    return 1;
}

// sub_86B1B0 "LuaSetLimitTimeStartCondition": flag 0x8 and the time limit.
int LuaSetLimitTimeStartCondition(lua_State* L)
{
    g_pQuestScriptData->m_Block.m_dwFlags |= 0x8;
    g_pQuestScriptData->m_Block.m_nTimeLimit = ArgInt(1);
    return 0;
}

// sub_86B200 "LuaSetDifferentString"
int LuaSetDifferentString(lua_State* L)
{
    Block().m_byDifferentString = (BYTE)ArgInt(1);
    return 0;
}

// sub_86B260 "LuaSetCollectionItemMissionData_EX" (-, mission, kind, contents, monster count,
// NPC, value, item need, item, (monster, drop ratio)..., pay kind, values..., counts...): mission
// kind 1, extended.
int LuaSetCollectionItemMissionData_EX(lua_State* L)
{
    sQuestScriptBlock& block = Block();
    ArgNum(1);
    BYTE m = (BYTE)(int)ArgNum(2);
    block.m_abyMissionIndex[m] = m;
    block.m_anMissionKind[m] = ArgInt(3);
    block.m_apszContents[m] = ArgStr(4);
    block.m_anMonsterCount[m] = ArgInt(5);
    block.m_apszMissionNPC[m] = ArgStr(6);
    block.m_anMission1EE4[m] = ArgInt(7);
    block.m_anItemNeed[m] = ArgInt(8);
    block.m_apszItemCodeName[m] = ArgStr(9);
    int nArg = 10;
    for (int i = 0; i < block.m_anMonsterCount[m]; ++i)
    {
        block.m_aapszDropMonster[m][i] = ArgStr(nArg);
        ++nArg;
        block.m_aafDropRatio[m][i] = (float)ArgNum(nArg);
        ++nArg;
    }
    double d = ArgNum(nArg);
    ++nArg;
    block.m_anMission1CD4[m] = (BYTE)(int)d;
    block.m_anPayKind[m] = ArgInt(nArg++);
    d = ArgNum(nArg++);
    block.m_anMission1780[m] = (BYTE)(int)d;
    block.m_anMonster880Count[m] = ArgInt(nArg);
    ++nArg;
    for (int i = 0; block.m_anMonster880Count[m] > i; ++i)
        block.m_aanMonster880[m][i] = ArgInt(nArg++);
    block.m_anGoldPerItem[m] = ArgInt(nArg);
    ++nArg;
    block.m_anExpPerItem[m] = ArgInt(nArg);
    block.m_anSPExpPerItem[m] = ArgInt(nArg + 1);
    block.m_abyExtended[m] = 1;
    return 0;
}

// sub_86B590 "LuaSetDependencyQuestCount" (count, counts...): at most 17 (asserted, cut to
// 17).
int LuaSetDependencyQuestCount(lua_State* L)
{
    sQuestScriptBlock& block = Block();
    int nCount = ArgInt(1);
    block.m_nDependencyCount = nCount;
    if (nCount > 17)
    {
        BSAssertFail();
        block.m_nDependencyCount = 17;
    }
    for (int i = 0; i < block.m_nDependencyCount; ++i)
        block.m_anDependency[i] = ArgInt(i + 2);
    return 0;
}

// sub_86B620 "LuaSetDayOrNight": flag 0x20000 and the time kind.
int LuaSetDayOrNight(lua_State* L)
{
    g_pQuestScriptData->m_Block.m_dwFlags |= 0x20000;
    g_pQuestScriptData->m_Block.m_nTimeKind = ArgInt(1);
    return 0;
}

// sub_86B670 "LuaStartDayLimit": flag 0x20000 (the day / night one, as the original) and the
// repeat count.
int LuaStartDayLimit(lua_State* L)
{
    g_pQuestScriptData->m_Block.m_dwFlags |= 0x20000;
    g_pQuestScriptData->m_Block.m_nRepeatMax = ArgInt(1);
    return 0;
}

// sub_86B6C0 "LuaGetStep": the first BYTE of the player's quest data of the block's quest.
int LuaGetStep(lua_State* L)
{
    sQuestScriptBlock& block = Block();
    const BYTE* pData = (const BYTE*)block.m_pPlayer->GetQuestData(block.m_dwQuestID);
    g_QuestScriptState.PushNumber((double)*pData);
    return 1;
}

// sub_86B710 "LuaSetMissionData_EX" (-, mission, kind, contents, monster count, monsters...,
// count, values..., three values): kind 2, extended.
int LuaSetMissionData_EX(lua_State* L)
{
    sQuestScriptBlock& block = Block();
    ArgNum(1);
    BYTE m = (BYTE)(int)ArgNum(2);
    block.m_abyMissionIndex[m] = m;
    block.m_anMission17C0[m] = m;
    block.m_anMissionKind[m] = ArgInt(3);
    block.m_apszContents[m] = ArgStr(4);
    int nCount = ArgInt(5);
    block.m_anMonsterCount[m] = nCount;
    int nArg = 6;
    if (nCount > 0)
    {
        do
        {
            block.m_aapszMonster[m][nArg - 6] = ArgStr(nArg);
            ++nArg;
        }
        while (block.m_anMonsterCount[m] > nArg - 6);
    }
    block.m_anMonster880Count[m] = ArgInt(nArg);
    ++nArg;
    for (int i = 0; block.m_anMonster880Count[m] > i; ++i)
        block.m_aanMonster880[m][i] = ArgInt(nArg++);
    block.m_anMission17A0[m] = ArgInt(nArg);
    ++nArg;
    block.m_anMission1780[m] = ArgInt(nArg);
    block.m_anMission1F90[m] = ArgInt(nArg + 1);
    block.m_abyExtended[m] = 1;
    return 0;
}

// sub_86B910 "LuaQuestGiveEventPoint_EXP_Gold" (exp, SP exp, gold): the player gets them; when
// anything was given its data is backed up (BackupData 0x80).
int LuaQuestGiveEventPoint_EXP_Gold(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    BYTE bGiven = 0;
    int nExp = ArgInt(1);
    int nSP = ArgInt(2);
    int nGold = ArgInt(3);
    if (nExp || nSP)
    {
        pPlayer->OffsetExpPoint((int)pPlayer->GetGameID(), (DWORD)nExp, nExp >> 31, nSP, nSP >> 31,
                                0);
        bGiven = 1;
    }
    if (nGold)
        pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
    else if (!bGiven)
        return 0;
    pPlayer->BackupData(0x80, 0);
    return 0;
}

// sub_86BA20 "LuaSetTalismanMissionData" (-, mission, kind, contents, NPC, theme, value): kind 13.
int LuaSetTalismanMissionData(lua_State* L)
{
    sQuestScriptBlock& block = Block();
    ArgNum(1);
    BYTE m = (BYTE)(int)ArgNum(2);
    block.m_abyMissionIndex[m] = m;
    block.m_anMissionKind[m] = ArgInt(3);
    block.m_apszContents[m] = ArgStr(4);
    block.m_apszMissionNPC[m] = ArgStr(5);
    block.m_apszTalismanTheme[m] = ArgStr(6);
    block.m_anMission1CD4[m] = ArgInt(7);
    return 0;
}

// sub_86BB20 "LuaSetDivideType"
int LuaSetDivideType(lua_State* L)
{
    Block().m_byDivideType = (BYTE)ArgInt(1);
    return 0;
}

// sub_86BB80 "LuaSetDialLogMissionData" (-, mission, kind, contents, talk count, talks...):
// kind 6.
int LuaSetDialLogMissionData(lua_State* L)
{
    ArgNum(1);
    int m = ArgInt(2);
    int nKind = ArgInt(3);
    const char* pszContents = ArgStr(4);
    int nTalks = ArgInt(5);
    for (int i = 0; i < nTalks; ++i)
        g_pQuestScriptData->m_Block.m_aapszTalk[m][i] = ArgStr(i + 6);
    sQuestScriptBlock& block = Block();
    block.m_abyMissionIndex[m] = (BYTE)m;
    block.m_anMissionKind[m] = nKind;
    block.m_apszContents[m] = pszContents;
    return 0;
}

// sub_86BC80 "LuaSetKillPlayerMissionData" (-, mission, kind, contents, -, NPC, value, flag
// count, flags..., set value, value, count, BYTEs...): kind 12.
int LuaSetKillPlayerMissionData(lua_State* L)
{
    ArgNum(1);
    BYTE m = (BYTE)(int)ArgNum(2);
    int nKind = ArgInt(3);
    const char* pszContents = ArgStr(4);
    ArgNum(5);
    const char* pszNPC = ArgStr(6);
    int nValue = ArgInt(7);
    int nFlags = ArgInt(8);
    DWORD dwFlags = 0;
    for (int i = 0; i < nFlags; ++i)
        dwFlags |= ArgI64(i + 9);
    g_pQuestScriptData->m_Block.m_adwKillPlayerFlags[m] = dwFlags;
    WORD wSet = (WORD)ArgInt(nFlags + 9);
    int n820 = ArgInt(nFlags + 10);
    int nCount = ArgInt(nFlags + 11);
    for (int i = 0; i < nCount; ++i)
    {
        double d = ArgNum(i + nFlags + 12);
        g_pQuestScriptData->m_Block.m_aabyKillPlayer[m][i] = (BYTE)(int)d;
    }
    sQuestScriptBlock& block = Block();
    block.m_anKillPlayerCount[m] = nCount;
    block.m_abyMissionIndex[m] = m;
    block.m_anMissionKind[m] = nKind;
    block.m_apszMissionNPC[m] = pszNPC;
    block.m_apszContents[m] = pszContents;
    block.m_anMission17A0[m] = nValue;
    block.m_anKillPlayer820[m] = n820;
    block.m_wKillPlayerSet = wSet;
    return 0;
}

// sub_86BF20 "LuaSetCollectionItemMissionData" (-, mission, kind, contents, monster count, NPC,
// -, item need, item, (monster, drop ratio)...): kind 1.
int LuaSetCollectionItemMissionData(lua_State* L)
{
    ArgNum(1);
    BYTE m = (BYTE)(int)ArgNum(2);
    int nKind = ArgInt(3);
    const char* pszContents = ArgStr(4);
    int nCount = ArgInt(5);
    const char* pszNPC = ArgStr(6);
    ArgNum(7);
    int nNeed = ArgInt(8);
    const char* pszItem = ArgStr(9);
    for (int i = 0, nArg = 11; i < nCount; ++i, nArg += 2)
    {
        g_pQuestScriptData->m_Block.m_aapszDropMonster[m][i] = ArgStr(nArg - 1);
        double d = ArgNum(nArg);
        g_pQuestScriptData->m_Block.m_aafDropRatio[m][i] = (float)d;
    }
    sQuestScriptBlock& block = Block();
    block.m_abyMissionIndex[m] = m;
    block.m_anMissionKind[m] = nKind;
    block.m_apszMissionNPC[m] = pszNPC;
    block.m_apszContents[m] = pszContents;
    block.m_anItemNeed[m] = nNeed;
    block.m_anMonsterCount[m] = nCount;
    block.m_apszItemCodeName[m] = pszItem;
    return 0;
}

// sub_86C0F0 "LuaSetMissionData" (-, mission, kind, contents, count, monster, four values):
// kind 2 with one monster.
int LuaSetMissionData(lua_State* L)
{
    ArgNum(1);
    BYTE m = (BYTE)(int)ArgNum(2);
    int nKind = ArgInt(3);
    const char* pszContents = ArgStr(4);
    int nCount = ArgInt(5);
    const char* pszMonster = ArgStr(6);
    int n1780 = ArgInt(7);
    int n880 = ArgInt(8);
    int n17A0 = ArgInt(9);
    double d17C0 = ArgNum(10);
    sQuestScriptBlock& block = Block();
    block.m_abyMissionIndex[m] = m;
    block.m_anMonsterCount[m] = nCount;
    block.m_anMissionKind[m] = nKind;
    block.m_apszContents[m] = pszContents;
    block.m_aapszMonster[m][0] = pszMonster;
    block.m_anMission1780[m] = n1780;
    block.m_aanMonster880[m][0] = n880;
    block.m_anMission17A0[m] = n17A0;
    block.m_anMission17C0[m] = (int)d17C0;
    return 0;
}

// sub_86C2A0 "LuaSetMissionCompleteNum"
int LuaSetMissionCompleteNum(lua_State* L)
{
    Block().m_nRewardIndexCount = ArgInt(1);
    return 0;
}

// sub_86C2E0 "LuaSetAchievedItem" (count, value, value, value, (value, item, value)...)
int LuaSetAchievedItem(lua_State* L)
{
    int nCount = ArgInt(1);
    int n11C = ArgInt(2);
    int n120 = ArgInt(3);
    double d118 = ArgNum(4);
    sQuestScriptBlock& block = Block();
    block.m_nAchievedItem11C = n11C;
    block.m_nAchievedItem120 = n120;
    block.m_nAchievedItemCount = nCount;
    block.m_nAchievedItem118 = (int)d118;
    int nArg = 5;
    for (int i = 0; i < nCount; ++i)
    {
        int nA = ArgInt(i + nArg);
        ++nArg;
        const char* pszItem = ArgStr(i + nArg);
        ++nArg;
        double dB = ArgNum(i + nArg);
        sQuestScriptBlock& blk = Block();
        blk.m_anAchievedItemA[i] = nA;
        blk.m_aAchievedItem[i].m_pszCodeName = pszItem;
        blk.m_anAchievedItemB[i] = (int)dB;
    }
    return 0;
}

// sub_86C430 "LuaQuestInsertNpc" (count, NPC code names...): the menu NPC index starts again.
int LuaQuestInsertNpc(lua_State* L)
{
    int nCount = ArgInt(1);
    sQuestScriptBlock& block = Block();
    block.m_nNPCCount = nCount;
    block.m_nMenuNPC = 0;
    for (int i = 0; i < nCount; ++i)
        g_pQuestScriptData->m_Block.m_apszNPC[i] = ArgStr(i + 2);
    return 0;
}

// sub_86C4B0 "InsertQuestMenuStringList" (-, count, (key, text)...): the texts of the next
// quest NPC by their BASIC_MENUSTRING_* keys; a matched key reads its text argument again.
// Past the fifth NPC the texts are not stored.
int InsertQuestMenuStringList(lua_State* L)
{
    struct MenuKey
    {
        const char* pszName;
        int         nSlot;
    };
    static const MenuKey s_aKey[] =
    {
        { "BASIC_MENUSTRING_GREETING",                  8 },
        { "BASIC_MENUSTRING_REQUEST_ACCEPT_QUEST",      0 },
        { "BASIC_MENUSTRING_AT_ACCEPT",                 1 },
        { "BASIC_MENUSTRING_AT_DENY",                   2 },
        { "BASIC_MENUSTRING_NOT_ACHIEVED",              3 },
        { "BASIC_MENUSTRING_INVENTORY_FULL",            6 },
        { "BASIC_MENUSTRING_ACHIEVED",                  4 },
        { "BASIC_MENUSTRING_ACHIEVED_NOW",              9 },
        { "BASIC_MENUSTRING_NOT_ACHIEVED2",             5 },
        { "BASIC_MENUSTRING_CONTENT_STRING",            7 },
        { "BASIC_MENUSTRING_ABORT_BY_LEVELUP",          10 },
        { "BASIC_MENUSTRING_COUNT_LIMIT",               11 },
        { "BASIC_MENUSTRING_TIME_LIMIT_AUTO_ABORT",     12 },
        { "BASIC_MENUSTRING_MIDDLE_ACHIEVED",           13 },
        { "BASIC_MENUSTRING_ACCEPT_AFTER_ONE_CLEAR",    14 },
        { "BASIC_MENUSTRING_NOT_PARTY",                 15 },
    };
    int nNPC = Block().m_nMenuNPC;
    ArgStr(1);
    int nCount = ArgInt(2);
    int nArg = 3;
    for (int i = 0; i < nCount; ++i)
    {
        const char* pszKey = ArgStr(i + nArg);
        ++nArg;
        for (int k = 0; k < (int)(sizeof(s_aKey) / sizeof(s_aKey[0])); ++k)
        {
            if (nNPC < 5 && IsKey(s_aKey[k].pszName, pszKey))
                g_pQuestScriptData->m_Block.m_aapszMenu[nNPC][s_aKey[k].nSlot] = ArgStr(i + nArg);
        }
    }
    ++g_pQuestScriptData->m_Block.m_nMenuNPC;
    return 0;
}

// sub_86C9B0 "LuaInsertQuest" (value, name, name): one entry of the quest list (ListB).
int LuaInsertQuest(lua_State* L)
{
    double dValue = ArgNum(1);
    int nCount = g_pQuestScriptData->m_ListB.m_nCount;
    g_pQuestScriptData->m_ListB.m_dw00 = (DWORD)(int)dValue;
    PushName(g_pQuestScriptData->m_ListB.m_vec18, ArgStr(2));
    PushName(g_pQuestScriptData->m_ListB.m_vecName, ArgStr(3));
    g_pQuestScriptData->m_ListB.m_nCount = nCount + 1;
    return 0;
}

// sub_86CB50 "LuaGetQuestCurPage": the page of the player's menu context (signed). 1 result.
int LuaGetQuestCurPage(lua_State* L)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(Block().m_pPlayer);
    g_QuestScriptState.PushNumber((double)(int)pContext->m_dwPage);
    return 1;
}

// sub_86CB90 "LuaSaveLocalQuestNow" (quest ID): IGObj::SaveQuestNow.
int LuaSaveLocalQuestNow(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    double dID = ArgNum(1);
    pPlayer->SaveQuestNow((DWORD)(int)dID);
    return 0;
}

// sub_86CBE0 "LuaSaveQuestNow" (quest ID): when the clear is saved (SaveClearQuestNow), the
// achievement count goes up, the quest is saved and closed (sub_928690: CloseQuest, slot 62).
int LuaSaveQuestNow(lua_State* L)
{
    double dID = ArgNum(1);
    int nID = (int)dID;
    IGObj* pPlayer = Block().m_pPlayer;
    // GS-3670: the original's fallback is an uninitialised local; NULL here.
    CBasicQuest* pQuest = FindQuestByID((DWORD)nID, NULL);
    if (pPlayer->SaveClearQuestNow((DWORD)nID))
    {
        pPlayer->AddQuestAchievementCount((DWORD)nID);
        pPlayer->SaveQuestNow((DWORD)nID);
        pQuest->CloseQuest(pPlayer);
    }
    return 0;
}

// sub_86CCD0 "LuaSendQuestEventMessage" (text)
int LuaSendQuestEventMessage(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    const char* pszText = ArgStr(1);
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
    return 0;
}

// sub_86CD10 "LuaQuestShowMenu" (page, quest ID, text, answer, -): a menu with one answer and the
// first NPC handler.
int LuaQuestShowMenu(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int nPage = ArgInt(1);
    DWORD dwQuestID = ArgI64(2);
    const char* pszText = ArgStr(3);
    const char* pszAnswer = ArgStr(4);
    ArgNum(5);
    QuestScript::GetMenuContext(pPlayer)->m_dwPage = (DWORD)nPage;
    pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText, (DWORD_PTR)&pszAnswer, 1,
                      g_pQuestScriptData->m_Block.m_adwNPCHandler[0], 0, 0);
    return 0;
}

// sub_86CE00 "LuaQuestShowMenuCommon" (page, quest ID, text, first answer, answer count, NPC
// handler): a menu with the quest's common answers (m_apszAnswer, sub_928680), at most five.
int LuaQuestShowMenuCommon(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int nPage = ArgInt(1);
    DWORD dwQuestID = ArgI64(2);
    const char* pszText = ArgStr(3);
    int nFirst = ArgInt(4);
    int nCount = ArgInt(5);
    double dHandler = ArgNum(6);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, (CBasicQuest*)pszText); // GS-3670
    QuestScript::GetMenuContext(pPlayer)->m_dwPage = (DWORD)nPage;
    const char* apszAnswer[5];
    if (nCount > 5)
        nCount = 5;
    for (int i = 0; i < nCount; ++i)
        apszAnswer[i] = pQuest->m_apszAnswer[i + nFirst];
    pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText, (DWORD_PTR)apszAnswer,
                      (DWORD)nCount, g_pQuestScriptData->m_Block.m_adwNPCHandler[(int)dHandler], 0,
                      0);
    return 0;
}

// sub_86CFB0 "LuaQuestShowRewardWindow" (page, quest ID, text, NPC handler)
int LuaQuestShowRewardWindow(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int nPage = ArgInt(1);
    DWORD dwQuestID = ArgI64(2);
    const char* pszText = ArgStr(3);
    int nHandler = ArgInt(4);
    QuestScript::GetMenuContext(pPlayer)->m_dwPage = (DWORD)nPage;
    pPlayer->ShowRewardWindow(dwQuestID, 4, (DWORD_PTR)pszText,
                              g_pQuestScriptData->m_Block.m_adwNPCHandler[nHandler]);
    return 0;
}

// sub_86D090 "LuaInsertQuestFunctionStringList" (count, (key, function name)...)
int LuaInsertQuestFunctionStringList(lua_State* L)
{
    static const char* const s_apszKey[] =
    {
        "CONVERSATION_SINGLE", "ABORTQUEST", "ENDQUEST", "RESTARTQUEST", "STARTQUEST",
        "UNIQUE_DEAD"
    };
    int nCount = ArgInt(1);
    g_pQuestScriptData->m_Block.m_nScriptFuncCount = nCount;
    int nArg = 2;
    for (int i = 0; i < nCount; ++i)
    {
        const char* pszKey = ArgStr(i + nArg);
        ++nArg;
        for (int k = 0; k < (int)(sizeof(s_apszKey) / sizeof(s_apszKey[0])); ++k)
        {
            if (IsKey(s_apszKey[k], pszKey))
                g_pQuestScriptData->m_Block.m_apszScriptFunc[k] = ArgStr(i + nArg);
        }
    }
    return 0;
}

// sub_86D290 "LuaGetJobState". 1 result.
int LuaGetJobState(lua_State* L)
{
    int nState = Block().m_pPlayer->GetJobState();
    g_QuestScriptState.PushNumber((double)nState);
    return 1;
}

// sub_86D2E0 "LuaCheckEntranceCondition" (quest ID): slot 93 (GetStartState, party 1) of the
// quest for the player (sub_928720). 1 result (unsigned).
int LuaCheckEntranceCondition(lua_State* L)
{
    double dID = ArgNum(1);
    IGObj* pPlayer = Block().m_pPlayer;
    CBasicQuest* pQuest = FindQuestByID((DWORD)(int)dID, (CBasicQuest*)pPlayer); // GS-3670
    DWORD dwState = (DWORD)pQuest->CallSlot93((DWORD_PTR)pPlayer);
    g_QuestScriptState.PushNumber((double)dwState);
    return 1;
}

// sub_86D3A0 "LuaSetInstanceWorldConfig" (seven values): the world request of the script data:
// the world / layer of the block's quest (+0x570) and the parameters (the player's JID first).
int LuaSetInstanceWorldConfig(lua_State* L)
{
    BYTE by4 = (BYTE)ArgInt(1);
    DWORD dw8 = ArgI64(2);
    BYTE byC = (BYTE)ArgInt(3);
    BYTE byD = (BYTE)ArgInt(4);
    DWORD dwDuration = ArgI64(5);
    DWORD dwEmpty = ArgI64(6);
    double d18 = ArgNum(7);
    IGObj* pPlayer = Block().m_pPlayer;
    CBasicQuest* pQuest = FindQuestByID(Block().m_dwQuestID,
                                        (CBasicQuest*)(DWORD_PTR)dwEmpty);  // GS-3670
    sGameWorldCreateParam param;
    BASIC_QUEST_570 v570;
    WORD wLayer = pQuest->Get570(&v570)->wSet;
    WORD wWorld = pQuest->Get570(&v570)->wValue;
    param.m_dw0 = pPlayer->GetJID();
    param.m_b4 = by4;
    param.m_dw8 = dw8;
    param.m_b12 = byC;
    param.m_b13 = byD;
    param.m_dwDuration = dwDuration;
    param.m_dwEmptyRemainTime = dwEmpty;
    param.m_b24 = (BYTE)(int)d18;
    g_pQuestScriptData->m_WorldReq.wWorldID = wWorld;
    g_pQuestScriptData->m_WorldReq.wLayer = wLayer;
    param.CopyTo(g_pQuestScriptData->m_WorldReq.Param);
    return 0;
}

// sub_86D6C0 "LuaGetMenuResponse" / "LuaGetQuestMenuResponse": the answer of the player's menu
// context (signed). 1 result.
int LuaGetMenuResponse(lua_State* L)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(Block().m_pPlayer);
    g_QuestScriptState.PushNumber((double)(int)pContext->m_dwResponse);
    return 1;
}

// sub_86D700 "LuaQuestSetDeleteHandler" (quest ID, kind): for "UNIQUE_DEAD" the player's
// handler of the quest (the volatile data +0x54) is unregistered.
int LuaQuestSetDeleteHandler(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    const char* pszKind = ArgStr(2);
    IGObj* pPlayer = Block().m_pPlayer;
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
    if (IsKey("UNIQUE_DEAD", pszKind))
        pPlayer->UnregisterEventHandler(pHandlers->m_dw54);
    return 0;
}

// sub_86D7C0 "LuaQuestSetStartHandler" (quest ID, kind, event, value): for "UNIQUE_DEAD" the
// player's handler of the event is registered into the volatile data +0x54.
int LuaQuestSetStartHandler(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    const char* pszKind = ArgStr(2);
    int nEvent = ArgInt(3);
    double dValue = ArgNum(4);
    IGObj* pPlayer = Block().m_pPlayer;
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
    if (IsKey("UNIQUE_DEAD", pszKind))
    {
        pHandlers->m_dw54 = (DWORD_PTR)pPlayer->RegisterEventHandler(
            (DWORD)nEvent, dwQuestID, (DWORD)(__int64)dValue);
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// C129: the quest script functions of 0x86D8F0 .. 0x86EF50 (declared in QuestBase.h).

// sub_86D8F0 "LuaGetCurRegionID" (a number, the kind): for "PLAYER" the region of the player's
// position (slot 61 into a local block; its first WORD). 1 result. Another kind pushes the
// uninitialised WORD of the binary's stack block (0 here).
int LuaGetCurRegionID(lua_State* L)
{
    ArgNum(1);
    const char* pszKind = ArgStr(2);
    WORD awPos[8] = { 0 };
    if (IsKey("PLAYER", pszKind))
        Block().m_pPlayer->GetPosInfo(awPos);
    g_QuestScriptState.PushNumber((double)awPos[0]);
    return 1;
}

// sub_86D990 "LuaCmpCodeName" (kind, code name): for "UNIQUE_MOB" CompareStringA (0x400, 0) of
// the event object's code name and the name, minus 2 (0: equal); else 0. 1 result.
int LuaCmpCodeName(lua_State* L)
{
    int nResult = 0;
    const char* pszKind = ArgStr(1);
    const char* pszName = ArgStr(2);
    if (IsKey(pszKind, "UNIQUE_MOB"))
    {
        const char* pszCode = Block().m_pObject->GetCodeName();
        int nNameLen = lstrlenA(pszName);
        nResult = CompareStringA(0x400, 0, pszCode, lstrlenA(pszCode), pszName, nNameLen) -
                  CSTR_EQUAL;
    }
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86DA50 "LuaQuestAddItem_EXT" (quest ID, kind, code name, count, the fifth .. eighth
// values): IGObj::AddItem_EXT of the player with them (the fifth as a BYTE; the eighth is read,
// not used; the quest search has no use). 1 when the result is 1, else 0. 1 result.
int LuaQuestAddItem_EXT(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int nResult = 1;
    DWORD dwResult = 0;
    int nID = ArgInt(1);
    int nKind = ArgInt(2);
    const char* pszCodeName = ArgStr(3);
    int nCount = ArgInt(4);
    BYTE by5 = (BYTE)ArgInt(5);
    int n6 = ArgInt(6);
    int n7 = ArgInt(7);
    ArgNum(8);
    FindQuestByID((DWORD)nID, NULL);
    // The binary passes the BYTE in a register whose upper bytes are a stack value.
    pPlayer->AddItem_EXT(nKind, pszCodeName, nCount, &dwResult, by5, n6, n7, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
        nResult = 0;
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86DC30 "LuaGoInstanceDungeonInQuest" (quest ID): the world request of the script data
// (LuaSetInstanceWorldConfig) sent (Quest::CGameServer::CreateInstanceWorld; the quest search
// has no use). 0 results.
int LuaGoInstanceDungeonInQuest(lua_State* L)
{
    double dID = ArgNum(1);
    FindQuestByID((DWORD)(__int64)dID, NULL);
    g_pEventGameServer->CreateInstanceWorld((const DWORD*)&g_pQuestScriptData->m_WorldReq);
    return 0;
}

// sub_86DCD0 "LuaPrepareQuestData" (quest ID, value): IGObj::PrepareQuestData (ID, 0, value).
// 1 result.
int LuaPrepareQuestData(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    int nValue = ArgInt(2);
    int nResult = Block().m_pPlayer->PrepareQuestData(dwQuestID, 0, (DWORD)nValue);
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86DD70 "LuaSaveCurPosAsLastTelPosition". 0 results.
int LuaSaveCurPosAsLastTelPosition(lua_State* L)
{
    Block().m_pPlayer->SaveCurPosAsLastTelPosition();
    return 0;
}

// sub_86DD90 "LuabSetPayQuest" (quest ID): with quest data the pay step 1 (saved), then slot 65
// of the quest (sub_9286B0: PayQuest (player, event object, 1)); 1 when it paid. 1 result.
int LuabSetPayQuest(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    IGObj* pObject = Block().m_pObject;
    int nResult = 0;
    DWORD dwQuestID = ArgI64(1);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, (CBasicQuest*)pObject);  // GS-3670
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, dwQuestID);
    if (pData)
    {
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(dwQuestID);
        if (pQuest->CallSlot65((DWORD_PTR)pObject, pPlayer))
            nResult = 1;
    }
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86DEB0 "LuaGObjAppearedInSight" (quest ID): the spots of the quest for the player and
// the event object (sub_928760, slot 70). 0 results.
int LuaGObjAppearedInSight(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    IGObj* pObject = Block().m_pObject;
    double dID = ArgNum(1);
    CBasicQuest* pQuest = FindQuestByID((DWORD)(__int64)dID, (CBasicQuest*)pObject);  // GS-3670
    pQuest->CallSlot70((DWORD_PTR)pObject, (DWORD_PTR)pPlayer);
    return 0;
}

// sub_86DF70 "LuaGetWorldID": the game world ID of the player (a WORD). 1 result.
int LuaGetWorldID(lua_State* L)
{
    GOBJ_POSITION pos;
    WORD wWorld = Block().m_pPlayer->GetWorldID(&pos)->wGameWorldID;
    g_QuestScriptState.PushNumber((double)wWorld);
    return 1;
}

// sub_86DFC0 "LuaGetInsDungeon": the quest data of the script data's quest ID (+0x758, not
// checked for NULL) gets, while +0A and +0C are both 0, the player object's address (high WORD
// at +0A, low WORD at +0C; GS-3790) and is saved. 0 results.
int LuaGetInsDungeon(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    DWORD dwQuestID = g_pQuestScriptData->m_dw758;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, dwQuestID);
    if (!pData->m_w0A && !pData->m_w0C)
    {
        // BUG(GS-3790): the pointer of the player object is stored in the saved quest data.
        DWORD_PTR dwPlayer = (DWORD_PTR)pPlayer;
        pData->m_w0A = (WORD)(dwPlayer >> 16);
        pData->m_w0C = (WORD)dwPlayer;
        pPlayer->SaveQuestNow(dwQuestID);
    }
    return 0;
}

// sub_86E010 "LuaGetTeleportState". 1 result.
int LuaGetTeleportState(lua_State* L)
{
    BYTE byState = Block().m_pPlayer->GetTeleportState();
    g_QuestScriptState.PushNumber((double)byState);
    return 1;
}

// sub_86E060 "LuaCheckQuestAchieveCondition" (quest ID): slot 59 (HasReward) of the quest for
// the player (sub_928780). 1 result.
int LuaCheckQuestAchieveCondition(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    double dID = ArgNum(1);
    CBasicQuest* pQuest = FindQuestByID((DWORD)(int)dID, (CBasicQuest*)pPlayer);  // GS-3670
    int nResult = pQuest->CallSlot59((DWORD_PTR)pPlayer);
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86E120 "LuaSetAbortQuest" (+C, m_bStarted, the mission mask, the reward key): the quest
// data of the script data's quest ID (+0x758, not checked) gets the four values (BYTEs, +C a
// WORD) and is saved; then slot 63 (DropQuest with 0; sub_928790) and, ready, the spots without
// an NPC and a counted start given back. 0 results.
int LuaSetAbortQuest(lua_State* L)
{
    int nW0C = ArgInt(1);
    int nStarted = ArgInt(2);
    int nMask = ArgInt(3);
    int nKey = ArgInt(4);
    IGObj* pPlayer = Block().m_pPlayer;
    DWORD dwQuestID = g_pQuestScriptData->m_dw758;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, dwQuestID);
    pData->m_byMissionMask = (BYTE)nMask;
    pData->m_byRewardKey = (BYTE)nKey;
    pData->m_w0C = (WORD)nW0C;
    pData->m_bStarted = (BYTE)nStarted;
    pPlayer->SaveQuestNow(dwQuestID);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, (CBasicQuest*)(INT_PTR)nKey);  // GS-3670
    pQuest->CallSlot63((DWORD_PTR)pPlayer);
    if (pQuest->Get300())
    {
        pQuest->CallSlot70(0, (DWORD_PTR)pPlayer);
        sQuestCondition* pCond = pQuest->Get308();
        if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
            ++pCond->m_nRepeatLeft;
    }
    return 0;
}

// sub_86E2A0 "LuaGetQuestStatus" (quest ID): the ID becomes the block's quest ID; the status.
// 1 result.
int LuaGetQuestStatus(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int nID = ArgInt(1);
    Block().m_dwQuestID = (DWORD)nID;
    BYTE byStatus = pPlayer->GetQuestStatus((DWORD)nID);
    g_QuestScriptState.PushNumber((double)byStatus);
    return 1;
}

// sub_86E310 "LuaQuestStart" (quest ID): slot 61 (StartQuest) of the quest for the player
// (sub_927A30). BUG(GS-3670): without the quest the player itself is used as the quest (its
// slot 61 runs with the player as the argument). 0 results.
int LuaQuestStart(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    double dID = ArgNum(1);
    CBasicQuest* pQuest = FindQuestByID((DWORD)(__int64)dID, (CBasicQuest*)pPlayer);
    pQuest->CallSlot61(pPlayer);
    return 0;
}

// sub_86E3E0 "LuaInQuireSameItem" (four values): IGObj::InquireSameItem with them and 1. 1
// result.
int LuaInQuireSameItem(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int n1 = ArgInt(1);
    const char* pszCodeName = ArgStr(2);
    int n3 = ArgInt(3);
    double d4 = ArgNum(4);
    int nResult = pPlayer->InquireSameItem((DWORD)n1, (DWORD_PTR)pszCodeName, (DWORD)n3,
                                           (DWORD)(int)d4, 1);
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86E4A0 "LuaEventRegister": a COnSetupQuest added to event 17 of the global handlers
// (sub_63E5A0 without a list). 0 results.
int LuaEventRegister(lua_State* L)
{
    g_pGlobalEventHandlers->AddBeforeHandler(17, new COnSetupQuest, NULL);
    return 0;
}

// sub_86E5F0 "LuaFixEventRegister" (quest ID, kind; C136): the quest data of the ID is asked
// (not read), then by the kind a new handler added to the player's handlers (slot 181; COnUpdate:
// the world layer handlers, slot 182) without a list: 1 COnEnterWorld (kind 0, event 3), 2
// COnInstanceInvitaionAnswered (1, 24), 3 COnUpdate (0, 19), 4 COnLeaveWorld (0, 4), 5
// COnEventZoneEntered (1, 25); another kind adds nothing. 0 results.
int LuaFixEventRegister(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    int nKind = ArgInt(2);
    IGObj* pPlayer = Block().m_pPlayer;
    pPlayer->GetQuestData(dwQuestID);
    switch (nKind)
    {
    case 1:
        pPlayer->GetEventHandlers()->AddHandler(0, 3, new COnEnterWorld, NULL);
        break;
    case 2:
        pPlayer->GetEventHandlers()->AddHandler(1, 24, new COnInstanceInvitaionAnswered, NULL);
        break;
    case 3:
        pPlayer->GetWorldLayerEventHandlers()->AddHandler(0, 19, new COnUpdate, NULL);
        break;
    case 4:
        pPlayer->GetEventHandlers()->AddHandler(0, 4, new COnLeaveWorld, NULL);
        break;
    case 5:
        pPlayer->GetEventHandlers()->AddHandler(1, 25, new COnEventZoneEntered, NULL);
        break;
    default:
        break;
    }
    return 0;
}

// sub_86EC70 "LuaQuestTimeSet" (quest ID, divisor): with m_bStarted 2 (the quest data is not
// checked) the time limit of the seconds left (m_byRemainTime / divisor, % divisor). 0 results.
int LuaQuestTimeSet(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    int nDivisor = ArgInt(2);
    IGObj* pPlayer = Block().m_pPlayer;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, dwQuestID);
    if (pData->m_bStarted == 2)
        pPlayer->UpdateQuestTimeLimit(dwQuestID, (DWORD)(pData->m_byRemainTime / nDivisor),
                                      (DWORD)(pData->m_byRemainTime % nDivisor), 0);
    return 0;
}

// sub_86ED20 "LuaIndeonUpdateInitializeData": the seven arguments are read, nothing else. 0
// results.
int LuaIndeonUpdateInitializeData(lua_State* L)
{
    ArgNum(1);
    for (int i = 2; i <= 7; ++i)
        ArgStr(i);
    return 0;
}

// sub_86EDA0 "LuaGetQuestStep" / "LuaGetElapsedTime" / "LuaGetNextSpawnObjTime" /
// "LuaGetNextEventTime" / "LuaGetLastTime" (name): the low DWORD of the player's world layer
// data of the name (fild: signed). 1 result.
int LuaGetQuestStep(lua_State* L)
{
    const char* pszName = ArgStr(1);
    const __int64* pValue = Block().m_pPlayer->GetWorldLayerData(pszName);
    g_QuestScriptState.PushNumber((double)*(const int*)pValue);
    return 1;
}

// sub_86EE00 "LuaGetTickCount": Quest::CGameServer slot 10 (unsigned). 1 result.
int LuaGetTickCount(lua_State* L)
{
    DWORD dwTick = g_pEventGameServer->GetTick();
    g_QuestScriptState.PushNumber((double)dwTick);
    return 1;
}

// sub_86EE50 "LuaSetEventNextTime" / "LuaSetNextSpawnObjTime" / "LuaSetLastTime" /
// "LuaSetElapsedTime" (value, name): the low DWORD of the world layer data of the name set
// (the 64-bit store's low half; the high DWORD is kept), then slot 151 with it. 0 results.
int LuaSetEventNextTime(lua_State* L)
{
    DWORD dwValue = ArgI64(1);
    const char* pszName = ArgStr(2);
    IGObj* pPlayer = Block().m_pPlayer;
    __int64* pValue = pPlayer->GetWorldLayerData(pszName);
    *(DWORD*)pValue = dwValue;
    pPlayer->SetWorldLayerData(pszName, pValue);
    return 0;
}

// sub_86EEE0 "LuaSetQuestStep" (value, name): as LuaSetEventNextTime with the value truncated
// to an int. 0 results.
int LuaSetQuestStep(lua_State* L)
{
    int nValue = ArgInt(1);
    const char* pszName = ArgStr(2);
    IGObj* pPlayer = Block().m_pPlayer;
    __int64* pValue = pPlayer->GetWorldLayerData(pszName);
    *(int*)pValue = nValue;
    pPlayer->SetWorldLayerData(pszName, pValue);
    return 0;
}

// sub_86EF50 "LuaMobSpawn" (code name, layer data name, kind, region, x, y, z): a monster of the
// code name (Quest::CGameServer slot 5: the player's game world, flag 1, the AI of slot 43 with
// the kind, the place {0, 0, region, position}, a random angle of 0 .. 2 pi as a WORD, a random
// radius of 90 .. 100, no owner, the kind as the last BYTE). A spawned monster gets a COnDead
// (kind 0, event 2), slot 125, and is stored in the low DWORD of the player's world layer data of
// the name (slot 151 after it; the high DWORD is kept). Pushes 1 when spawned, else 0. 1 result.
// The order of the original: the reference object, slot 150, slot 43, slot 5, the spawn.
int LuaMobSpawn(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    const char* pszCodeName = ArgStr(1);
    const char* pszName = ArgStr(2);
    BYTE byKind = (BYTE)ArgInt(3);
    WORD wRegionID = (WORD)ArgInt(4);
    Vector3 vPos;
    vPos.x = (float)ArgNum(5);
    vPos.y = (float)ArgNum(6);
    vPos.z = (float)ArgNum(7);
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    fUnit = (float)((double)rand() / 32767.0);
    float fRadius = (float)(fUnit * 10.0 + 90.0);
    std::string strCodeName(pszCodeName);
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(strCodeName.c_str()));
    if (!pRefObj)                               // an unknown code name: not spawned (0)
    {
        g_QuestScriptState.PushNumber(0.0);
        return 1;
    }
    __int64* pValue = pPlayer->GetWorldLayerData(pszName);
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(strCodeName, byKind);
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = wRegionID;
    place.w0A = 0;      // not set in the binary (stack value)
    place.x = vPos.x;
    place.y = vPos.y;
    place.z = vPos.z;
    DWORD dwAngle = (WORD)(int)fAngle;
    GOBJ_POSITION pos;
    const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
    IGObj* pMob = (IGObj*)g_pEventGameServer->SpawnMonster(
        pdwWorld, 1, (DWORD)((const RefObjCommon*)pRefObj)->ID, dwAI, place, dwAngle, fRadius, NULL,
            byKind);
    int nResult = 0;
    if (pMob)
    {
        COnDead* pDead = new COnDead;
        pMob->GetEventHandlers()->AddHandler(0, 2, pDead, NULL);
        pMob->SetChangeObjActiveState();
        *(DWORD_PTR*)pValue = (DWORD_PTR)pMob;
        pPlayer->SetWorldLayerData(pszName, pValue);
        nResult = 1;
    }
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// C126: the quest script functions of 0x86F450 .. 0x870530, the reset of the script data, the
// registration sub_8706B0, COnDead and the reward block constructor sub_869410.

// sub_869410 (__stdcall): the string and both maps constructed (sub_870D40 / sub_870DC0), the
// thirteen DWORDs zero, the string cleared, the three BYTEs zero, both maps emptied without
// freeing their values, the slot items (0x320 bytes), counts and kinds zero, +0x3DB zero.
sQuestReward::sQuestReward()
{
    memset(m_adw00, 0, sizeof(m_adw00));
    m_nGold = 0;
    m_nExp = 0;
    m_nSPExp = 0;
    m_dwSkillPoint = 0;
    m_n30 = 0;
    m_strQuestCodeName.clear();
    m_by50 = 0;
    m_byItemCount = 0;
    m_byType = 0;
    m_mapItem.clear();
    m_mapGroup.clear();
    memset(m_aadwSlotItem, 0, sizeof(m_aadwSlotItem));
    for (int i = 0; i < 10; ++i)
    {
        m_adw3B3[i] = 0;
        m_adw38B[i] = 0;
    }
    m_by3DB = 0;
}

// vf01 (0x869640). The text buffer is 260 bytes; StringCchPrintfA gets 0x100.
int COnDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObject = 0;
    DWORD_PTR dwPlayer = 0;
    pArg->Read(&dwObject, sizeof(dwObject));
    pArg->Read(&dwPlayer, sizeof(dwPlayer));
    char szText[260];
    StringCchPrintfA(szText, 0x100, "HandlerOnDead_%s()", g_pEventGameServer->GetQuestName(346));
    Block().m_pPlayer = (IGObj*)dwPlayer;
    Block().m_pObject = (IGObj*)dwObject;
    FindQuestByID(346, NULL);
    if (!g_QuestScriptState.DoString(szText))
        BSAssertFail();
    return 0;
}

// COnUpdate::vf01 (0x869740; C136). The player is read into an uninitialised local in the
// binary (0 here). The text buffer is 260 bytes; StringCchPrintfA gets 0x100.
int COnUpdate::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwPlayer = 0;
    pArg->Read(&dwPlayer, sizeof(dwPlayer));
    if (!dwPlayer)
        return 2;
    char szText[260];
    StringCchPrintfA(szText, 0x100, "HandlerOnUpdate_%s()", g_pEventGameServer->GetQuestName(346));
    Block().m_pPlayer = (IGObj*)dwPlayer;
    FindQuestByID(346, NULL);
    if (!g_QuestScriptState.DoString(szText))
        BSAssertFail();
    return 0;
}

// COnLeaveWorld::vf01 (0x869840; C136). The world layer value is not tested for NULL (as the
// binary); its low DWORD is compared.
int COnLeaveWorld::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwPlayer = 0;
    pArg->Read(&dwPlayer, sizeof(dwPlayer));
    IGObj* pPlayer = (IGObj*)dwPlayer;
    if (*(const DWORD*)pPlayer->GetWorldLayerData("QNO_CH_HWAN_1_1_Step") <= 4)
    {
        sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(346);
        if (pData)
        {
            pData->m_bStarted = 0;
            pPlayer->SaveQuestNow(346);
        }
    }
    Unlink();
    return 0;
}

// COnEnterWorld::vf01 (0x8698C0; C136). The binary asks the world twice, the first time into the
// player's local (its value is already copied); the slot 182 result is not used. The text
// buffer is 256 bytes; StringCchPrintfA gets 0x100.
int COnEnterWorld::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwPlayer = 0;
    pArg->Read(&dwPlayer, sizeof(dwPlayer));
    IGObj* pPlayer = (IGObj*)dwPlayer;
    GOBJ_POSITION pos;
    pPlayer->GetWorldID(&pos);
    const char* pszName = g_pEventGameServer->GetQuestName(346);
    WORD wWorld = pPlayer->GetWorldID(&pos)->wGameWorldID;
    char szText[256];
    StringCchPrintfA(szText, 0x100, "HandlerOnEnterWorld_%s(%d)", pszName, wWorld);
    Block().m_pPlayer = pPlayer;
    pPlayer->GetWorldLayerEventHandlers();
    Block().m_dwHandlers = (DWORD_PTR)m_pHandlers;
    g_QuestScriptState.DoString(szText);
    Unlink();
    return 0;
}

// COnInstanceInvitaionAnswered slot 1 (ReturnConst_0_4 0x537ED0, folded with other return-0
// slots outside Quest\; C136).
int COnInstanceInvitaionAnswered::Handle(CGameEventArg* /*pArg*/)
{
    return 0;
}

// COnSetupQuest::vf01 (0x8699A0; C129). The text buffer is 260 bytes; StringCchPrintfA gets
// 0x100. The binary reads the world ID into the object's local (its value is already copied).
int COnSetupQuest::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObject = 0;
    DWORD dwQuestID = 0;
    pArg->Read(&dwObject, sizeof(dwObject));
    pArg->Read(&dwQuestID, 4);
    if (dwQuestID != 346)
        return 2;
    const char* pszName = g_pEventGameServer->GetQuestName(346);
    IGObj* pObject = (IGObj*)dwObject;
    GOBJ_POSITION pos;
    WORD wWorld = pObject->GetWorldID(&pos)->wGameWorldID;
    char szText[260];
    StringCchPrintfA(szText, 0x100, "HandlerSetupQuest_%s(%d)", pszName, wWorld);
    FindQuestByID(346, NULL);
    Block().m_dwQuestID = 346;
    Block().m_pPlayer = pObject;
    if (!g_QuestScriptState.DoString(szText))
        BSAssertFail();
    return 0;
}

// sub_86F450 "LuaSetOrgUpdateTimeLimit" (quest ID, minutes, seconds): IGObj::UpdateQuestTimeLimit.
int LuaSetOrgUpdateTimeLimit(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    DWORD dwQuestID = ArgI64(1);
    int nMinutes = ArgInt(2);
    double dSeconds = ArgNum(3);
    pPlayer->UpdateQuestTimeLimit(dwQuestID, (DWORD)nMinutes, (DWORD)(int)dSeconds, 0);
    return 0;
}

// sub_86F500 "LuaForceComplete" (quest ID, status, kill mask, pay step): every user of the
// player's instance world with quest data gets the reward key 1, the status, the WORD +6 and
// the pay step, and is saved. The status is passed as a BYTE.
int LuaForceComplete(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    BYTE byStatus = (BYTE)ArgInt(2);
    int nMask = ArgInt(3);
    int nPayStep = ArgInt(4);
    GObjUserMap* pUsers = Block().m_pPlayer->GetInstanceWorldUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        IGObj* pUser = (IGObj*)it->second;
        if (!pUser)
            continue;
        sBasicQuestData* pData = (sBasicQuestData*)pUser->GetQuestData(dwQuestID);
        if (!pData)
            continue;
        pData->m_byRewardKey = 1;
        pUser->UpdateQuestStatus(dwQuestID, byStatus, 1, 1);
        pData->m_w06 = (WORD)nMask;
        pData->m_byPayStep = (BYTE)nPayStep;
        pUser->SaveQuestNow(dwQuestID);
    }
    return 0;
}

// sub_86F680 "LuaCloseInstanceDungeonInQuest" (no arguments; ported from the bytes, the
// function is not in the asm dumps): the world / region of the script's player (slot 5,
// GetWorldID into a 4-byte local) to slot 30 of the quest game server
// (GameWorldMgrSub5F75F0, the result ignored). 0 results.
int LuaCloseInstanceDungeonInQuest(lua_State* L)
{
    GOBJ_POSITION pos;
    g_pEventGameServer->GameWorldMgrSub5F75F0(
        (const WORD*)Block().m_pPlayer->GetWorldID(&pos));
    return 0;
}

// sub_86F6C0 "LuaQuestChk" (quest ID, boss name, text, -, value, value name, state name): the
// users of the player's instance world: one without an achievement whose status is not 6 / 4
// ends the check with 1; one with no achievement and status 6 / 4 leaves the world
// (LeaveWorldReq). When every user is dead (life state 2 / 3), the boss object of the world layer
// value of the boss name is killed (SetLifeState 3, 255, 0.0) unless it is dead already or the
// state value is 3 or more; then the value and the state 4 are stored and the text is sent.
// 1 result (0 / 1). Argument 4 is read and not used.
// BUG(GS-3731): without the boss object the original asserts and returns 2 results without
// pushing any.
int LuaQuestChk(lua_State* L)
{
    DWORD dwQuestID = (DWORD)ArgI64(1);
    const char* pszBoss = ArgStr(2);
    const char* pszText = ArgStr(3);
    ArgNum(4);
    DWORD dwValue = ArgI64(5);
    const char* pszValue = ArgStr(6);
    const char* pszState = ArgStr(7);
    IGObj* pPlayer = Block().m_pPlayer;
    GObjUserMap* pUsers = pPlayer->GetInstanceWorldUsers();
    BYTE bAllDead = 1;
    BYTE byResult = 0;
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        IGObj* pUser = (IGObj*)it->second;
        if (!pUser)
            continue;
        BYTE byStatus = pUser->GetQuestStatus(dwQuestID);
        WORD wCount = pUser->GetQuestAchievementCount(dwQuestID);
        if (pUser->GetLifeState() != 2 && pUser->GetLifeState() != 3)
            bAllDead = 0;
        if (wCount)
            continue;
        if (byStatus != 6 && byStatus != 4)
        {
            byResult = 1;
            break;
        }
        pUser->LeaveWorldReq();
    }
    if (bAllDead == 1)
    {
        IGObj* pBoss = (IGObj*)*(DWORD_PTR*)pPlayer->GetWorldLayerData(pszBoss);
        if (!pBoss)
        {
            BSAssertFail();
            return 2;
        }
        if (pBoss->GetLifeState() != 3 && *(DWORD*)pPlayer->GetWorldLayerData(pszState) < 3)
        {
            pBoss->SetLifeState(3, 255, 0.0f);
            __int64* pValue = pPlayer->GetWorldLayerData(pszValue);
            *(DWORD*)pValue = dwValue;
            pPlayer->SetWorldLayerData(pszValue, pValue);
            __int64* pState = pPlayer->GetWorldLayerData(pszState);
            *(DWORD*)pState = 4;
            pPlayer->SetWorldLayerData(pszState, pState);
            pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
        }
    }
    g_QuestScriptState.PushNumber((double)byResult);
    return 1;
}

// sub_86F9B0 "LuaSetUpdateQuestTimeLimit" (step): with quest data of the quest m_dw758 whose
// BYTE +0 is the step, in the quest's world (WORD +0x570): the time left (+4) as minutes /
// seconds (UpdateQuestTimeLimit). GS-3670: without the quest the original uses the step value
// as the quest; NULL here.
int LuaSetUpdateQuestTimeLimit(lua_State* L)
{
    int nStep = ArgInt(1);
    IGObj* pPlayer = Block().m_pPlayer;
    DWORD dwQuestID = g_pQuestScriptData->m_dw758;
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
    if (!pData)
        return 0;
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, NULL);
    if (pData->m_bStarted != nStep)
        return 0;
    GOBJ_POSITION pos;
    BASIC_QUEST_570 value;
    if (*(WORD*)pPlayer->GetWorldID(&pos) == pQuest->Get570(&value)->wValue)
        pPlayer->UpdateQuestTimeLimit(dwQuestID, pData->m_byRemainTime / 60,
                                      pData->m_byRemainTime % 60, 0);
    return 0;
}

// sub_86FAB0 "LuaLocalTimer": in the quest's world, the BYTEs +2 and +4 of the quest data of
// the quest m_dw758 count down (each saved). GS-3670: without the quest the original uses an
// uninitialised local; NULL here.
int LuaLocalTimer(lua_State* L)
{
    DWORD dwQuestID = g_pQuestScriptData->m_dw758;
    IGObj* pPlayer = Block().m_pPlayer;
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, NULL);
    if (!pData)
        return 0;
    GOBJ_POSITION pos;
    BASIC_QUEST_570 value;
    if (*(WORD*)pPlayer->GetWorldID(&pos) != pQuest->Get570(&value)->wValue)
        return 0;
    if (pData->m_byMissionMask)
    {
        --pData->m_byMissionMask;
        pPlayer->SaveQuestNow(dwQuestID);
    }
    if (pData->m_byRemainTime)
    {
        --pData->m_byRemainTime;
        pPlayer->SaveQuestNow(dwQuestID);
    }
    return 0;
}

// sub_86FBA0 "LuaSetPayStep" (quest ID, step): the pay step of the quest data (not checked for
// NULL).
int LuaSetPayStep(lua_State* L)
{
    int nQuestID = ArgInt(1);
    int nStep = ArgInt(2);
    IGObj* pPlayer = Block().m_pPlayer;
    ((sBasicQuestData*)pPlayer->GetQuestData((DWORD)nQuestID))->m_byPayStep = (BYTE)nStep;
    return 0;
}

// sub_86FC10 "LuaEnablePayQuestItem" (quest ID): the quest's slot 66 (CanPayQuest, through
// sub_9286A0) for the player. 1 result. GS-3670: without the quest the original uses the player
// as the quest.
int LuaEnablePayQuestItem(lua_State* L)
{
    double dID = ArgNum(1);
    IGObj* pPlayer = Block().m_pPlayer;
    CBasicQuest* pQuest = FindQuestByID((DWORD)(int)dID, (CBasicQuest*)pPlayer);
    int nResult = pQuest->CanPayQuest(pPlayer);
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86FCD0 "LuaDelItemEXT" (arguments 1 .. 5 of DelItem_EXT without the result pointer;
// the second as a BYTE).
int LuaDelItemEXT(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    int nArg1 = ArgInt(1);
    BYTE bySlot = (BYTE)ArgInt(2);
    int nCount = ArgInt(3);
    int nArg5 = ArgInt(4);
    double dArg6 = ArgNum(5);
    DWORD dwResult = 0;
    // The BYTE goes in a DWORD whose upper bytes are a stack value in the original.
    pPlayer->DelItem_EXT((DWORD)nArg1, bySlot, (DWORD)nCount, (DWORD_PTR)&dwResult,
                         (DWORD)nArg5, (DWORD)(int)dArg6);
    return 0;
}

// sub_86FDF0 "LuaPayQuest" (quest ID): the quest's slot 65 (PayQuest(player, object, 1),
// through sub_9286B0). 1 result. GS-3670: without the quest the original uses the object as the
// quest.
int LuaPayQuest(lua_State* L)
{
    double dID = ArgNum(1);
    IGObj* pPlayer = Block().m_pPlayer;
    IGObj* pObject = Block().m_pObject;
    CBasicQuest* pQuest = FindQuestByID((DWORD)(int)dID, (CBasicQuest*)pObject);
    int nResult = pQuest->PayQuest(pPlayer, pObject, 1);
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_86FEB0 "LuaSendAchieveMessage" (quest ID): the quest's +0x48C (Obj::GetField_0x48C). 1
// result. GS-3670: without the quest the original uses an uninitialised local; NULL here.
int LuaSendAchieveMessage(lua_State* L)
{
    double dID = ArgNum(1);
    CBasicQuest* pQuest = FindQuestByID((DWORD)(int)dID, NULL);
    DWORD dwValue = pQuest->Get48C();
    g_QuestScriptState.PushNumber((double)(int)dwValue);
    return 1;
}

// sub_86FF60 "LuaFindCharName" (count, names ...): 1 when the code name of the event's object
// is one of the names (Quest::CGameServer::CompareText). 1 result.
int LuaFindCharName(lua_State* L)
{
    IGObj* pObject = Block().m_pObject;
    int nResult = 0;
    int nEnd = ArgInt(1) + 2;
    for (int nArg = 2; nArg < nEnd; ++nArg)
    {
        const char* pszName = ArgStr(nArg);
        if (!g_pEventGameServer->CompareText(pObject->GetCodeName(), pszName))
        {
            nResult = 1;
            break;
        }
    }
    g_QuestScriptState.PushNumber((double)nResult);
    return 1;
}

// sub_870020 "LuaIndeonAllUserRelease" (quest ID, source, target, state name): the world layer
// value of the target gets the one of the source (DWORDs), the state 3; every user of the
// object's instance world with the quest in progress (1 / 7) gets the time limit 0.
int LuaIndeonAllUserRelease(lua_State* L)
{
    IGObj* pObject = Block().m_pObject;
    DWORD dwQuestID = ArgI64(1);
    const char* pszSource = ArgStr(2);
    const char* pszTarget = ArgStr(3);
    const char* pszState = ArgStr(4);
    __int64* pSource = pObject->GetWorldLayerData(pszSource);
    __int64* pTarget = pObject->GetWorldLayerData(pszTarget);
    *(DWORD*)pObject->GetWorldLayerData(pszState) = 3;
    *(DWORD*)pTarget = *(DWORD*)pSource;
    GObjUserMap* pUsers = pObject->GetInstanceWorldUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        IGObj* pUser = (IGObj*)it->second;
        if (pUser && (pUser->GetQuestStatus(dwQuestID) == 1 || pUser->GetQuestStatus(dwQuestID) == 7))
            pUser->UpdateQuestTimeLimit(dwQuestID, 0, 0, 0);
    }
    return 0;
}

// 0x870180 "LuaIndeonRelease" (IDA NoOp_14): the player's event handlers cleared
// (CEventHandlers::Clear).
int LuaIndeonRelease(lua_State* L)
{
    Block().m_pPlayer->GetEventHandlers()->Clear();
    return 0;
}

// sub_8701A0 "LuaIndeonInitializeData" (-, flag name, six value names): when the world layer
// value of the flag name is 0, the six values are set (0, 0, the tick, 0, 0, 0) and the flag
// becomes 1. Argument 1 is read and not used. The original writes only the low DWORDs of its
// 8-byte locals (the high DWORDs are stack values); 0 here.
int LuaIndeonInitializeData(lua_State* L)
{
    IGObj* pPlayer = Block().m_pPlayer;
    ArgNum(1);
    const char* pszFlag = ArgStr(2);
    const char* apszName[6];
    for (int i = 0; i < 6; ++i)
        apszName[i] = ArgStr(3 + i);
    DWORD* pFlag = (DWORD*)pPlayer->GetWorldLayerData(pszFlag);
    if (*pFlag)
        return 0;
    __int64 aValue[6] = { 0, 0, 0, 0, 0, 0 };
    aValue[2] = (__int64)g_pEventGameServer->GetTick();
    for (int i = 0; i < 6; ++i)
        pPlayer->SetWorldLayerData(apszName[i], &aValue[i]);
    *pFlag = 1;
    return 0;
}

// sub_870330 "LuaSetStep" (quest ID, step): the BYTE +0 of the quest data (not checked for
// NULL). BUG(GS-3730): both values are read from argument 1 (the index register is not
// advanced): the step stored is the low byte of the quest ID.
int LuaSetStep(lua_State* L)
{
    int nQuestID = ArgInt(1);
    int nStep = ArgInt(1);
    IGObj* pPlayer = Block().m_pPlayer;
    ((sBasicQuestData*)pPlayer->GetQuestData((DWORD)nQuestID))->m_bStarted = (BYTE)nStep;
    return 0;
}

// sub_8703A0 "LuaSetupCompleteProviso" (quest ID, exp): a new reward block with the exp is
// added to the quest (sub_9286E0). GS-3670: without the quest the original uses the exp value as
// the quest.
int LuaSetupCompleteProviso(lua_State* L)
{
    DWORD dwQuestID = ArgI64(1);
    double dExp = ArgNum(2);
    CBasicQuest* pQuest = FindQuestByID(dwQuestID, (CBasicQuest*)(INT_PTR)(int)dExp);
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = (int)dExp;
    pQuest->AddReward(pReward);
    return 0;
}

// sub_8704E0 "LuaSetQuestCurPage" (page): the page of the player's menu context.
int LuaSetQuestCurPage(lua_State* L)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(Block().m_pPlayer);
    pContext->m_dwPage = (DWORD)ArgInt(1);
    return 0;
}

// sub_870530 "LuaSetDisableQuest" (value): the block's +0xBC (the quest's +0x304).
int LuaSetDisableQuest(lua_State* L)
{
    Block().m_dwBC = ArgI64(1);
    return 0;
}

// sub_870590. The stores in the binary's order.
int QuestScriptData_Reset()
{
    CQuestScriptData* pData = g_pQuestScriptData;
    sQuestScriptBlock& block = pData->m_Block;
    pData->m_ListB.m_nCount = 0;
    block.m_dwFlags = 0;
    block.m_byJob = 0;
    block.m_bJobEqual = 0;
    memset(block.m_abA8, 0, sizeof(block.m_abA8));
    block.m_byOtherStart = 0;
    block.m_dwStartMethod = 0;
    block.m_nNPCHandlerCount = 0;
    memset(block.m_abF4, 0, 4);
    block.m_byCountry = 0;
    block.m_dwBC = 0;
    block.m_nTimeLimit = 0;
    memset(block.m_abyExtended, 0, sizeof(block.m_abyExtended));
    block.m_nDependencyCount = 0;
    memset(block.m_anDependency, 0, sizeof(block.m_anDependency));
    block.m_nTimeKind = 0;
    block.m_nRepeatMax = 0;
    memset(block.m_anMonster880Count, 0, sizeof(block.m_anMonster880Count));
    memset(block.m_anTalkCount, 0, sizeof(block.m_anTalkCount));
    memset(block.m_anMission1F90, 0, sizeof(block.m_anMission1F90));
    return 0;
}

namespace
{

struct sQuestScriptFunction
{
    lua_CFunction   fn;
    const char*     pszName;
};

// The registration order of sub_8706B0 (LuaSetJobTypeStartCondition and the menu response are
// registered twice, as in the binary).
const sQuestScriptFunction s_aQuestScriptFunction[] =
{
    { LuaSetStartCodition,                 "LuaSetStartCodition" },
    { LuaSetJobTypeStartCondition,         "LuaSetJobTypeStartCondition" },
    { LuaSetStartMethod,                   "LuaSetStartMethod" },
    { LuaInsertMissionOrCompleteNpc,       "LuaInsertMissionOrCompleteNpc" },
    { LuaSetMissionDataSize,               "LuaSetMissionDataSize" },
    { LuaSetMissionData,                   "LuaSetMissionData" },
    { LuaSetMissionCompleteNum,            "LuaSetMissionCompleteNum" },
    { LuaSetAchievedItem,                  "LuaSetAchievedItem" },
    { InsertQuestMenuStringList,           "InsertQuestMenuStringList" },
    { LuaInsertQuest,                      "LuaInsertQuest" },
    { LuaQuestShowMenu,                    "LuaQuestShowMenu" },
    { LuaQuestShowMenuCommon,              "LuaQuestShowMenuCommon" },
    { LuaInsertQuestNeedItem,              "LuaInsertQuestNeedItem" },
    { LuaGetQuestCurPage,                  "LuaGetQuestCurPage" },
    { LuaGetMenuResponse,                  "LuaGetMenuResponse" },
    { LuaSaveQuestNow,                     "LuaSaveQuestNow" },
    { LuaTerminateQuestMenu,               "LuaTerminateQuestMenu" },
    { LuaSendQuestEventMessage,            "LuaSendQuestEventMessage" },
    { LuaGetQuestStatus,                   "LuaGetQuestStatus" },
    { LuaInsertQuestFunctionStringList,    "LuaInsertQuestFunctionStringList" },
    { LuaInsertDependancyQuests,           "LuaInsertDependancyQuests" },
    { LuaSetMissionDifferentQuestData,     "LuaSetMissionDifferentQuestData" },
    { LuaInQuireSameItem,                  "LuaInQuireSameItem" },
    { LuaSetPayStep,                       "LuaSetPayStep" },
    { LuaSaveLocalQuestNow,                "LuaSaveLocalQuestNow" },
    { LuaEnablePayQuestItem,               "LuaEnablePayQuestItem" },
    { LuaSetStep,                          "LuaSetStep" },
    { LuaPayQuest,                         "LuaPayQuest" },
    { LuaDelItemEXT,                       "LuaDelItemEXT" },
    { LuaSendAchieveMessage,               "LuaSendAchieveMessage" },
    { LuaSetupCompleteProviso,             "LuaSetupCompleteProviso" },
    { LuaSetOtherStartCondition,           "LuaSetOtherStartCondition" },
    { LuaSetInstanceWorldConfig,           "LuaSetInstanceWorldConfig" },
    { LuaCheckEntranceCondition,           "LuaCheckEntranceCondition" },
    { LuaGetJobState,                      "LuaGetJobState" },
    { LuaGoInstanceDungeonInQuest,         "LuaGoInstanceDungeonInQuest" },
    { LuaGetWorldID,                       "LuaGetWorldID" },
    { LuaCheckQuestAchieveCondition,       "LuaCheckQuestAchieveCondition" },
    { LuaPrepareQuestData,                 "LuaPrepareQuestData" },
    { LuaSaveCurPosAsLastTelPosition,      "LuaSaveCurPosAsLastTelPosition" },
    { LuabSetPayQuest,                     "LuabSetPayQuest" },
    { LuaGObjAppearedInSight,              "LuaGObjAppearedInSight" },
    { LuaGetInsDungeon,                    "LuaGetInsDungeon" },
    { LuaGetTeleportState,                 "LuaGetTeleportState" },
    { LuaSetAbortQuest,                    "LuaSetAbortQuest" },
    { LuaSetUpdateQuestTimeLimit,          "LuaSetUpdateQuestTimeLimit" },
    { LuaLocalTimer,                       "LuaLocalTimer" },
    { LuaGetQuestID,                       "LuaGetQuestID" },
    { LuaEventRegister,                    "LuaEventRegister" },
    { LuaGetNameQuestID,                   "LuaGetNameQuestID" },
    { LuaQuestStart,                       "LuaQuestStart" },
    { LuaSetWorldConfig,                   "LuaSetWorldConfig" },
    { LuaFixEventRegister,                 "LuaFixEventRegister" },
    { LuaQuestTimeSet,                     "LuaQuestTimeSet" },
    { LuaIndeonInitializeData,             "LuaIndeonInitializeData" },
    { LuaIndeonAllUserRelease,             "LuaIndeonAllUserRelease" },
    { LuaFindCharName,                     "LuaFindCharName" },
    { LuaIndeonRelease,                    "LuaIndeonRelease" },
    { LuaIndeonUpdateInitializeData,       "LuaIndeonUpdateInitializeData" },
    { LuaGetQuestStep,                     "LuaGetQuestStep" },
    { LuaGetQuestStep,                     "LuaGetElapsedTime" },
    { LuaGetQuestStep,                     "LuaGetNextSpawnObjTime" },
    { LuaGetQuestStep,                     "LuaGetNextEventTime" },
    { LuaSetQuestStep,                     "LuaSetQuestStep" },
    { LuaMobSpawn,                         "LuaMobSpawn" },
    { LuaSetEventNextTime,                 "LuaSetEventNextTime" },
    { LuaSetOrgUpdateTimeLimit,            "LuaSetOrgUpdateTimeLimit" },
    { LuaSetEventNextTime,                 "LuaSetNextSpawnObjTime" },
    { LuaForceComplete,                    "LuaForceComplete" },
    { LuaCloseInstanceDungeonInQuest,      "LuaCloseInstanceDungeonInQuest" },
    { LuaQuestChk,                         "LuaQuestChk" },
    { LuaGetQuestStep,                     "LuaGetLastTime" },
    { LuaGetTickCount,                     "LuaGetTickCount" },
    { LuaSetEventNextTime,                 "LuaSetLastTime" },
    { LuaSetEventNextTime,                 "LuaSetElapsedTime" },
    { LuaSetAchievementLimit,              "LuaSetAchievementLimit" },
    { LuaQuestInsertNpc,                   "LuaQuestInsertNpc" },
    { LuaSetCollectionItemMissionData,     "LuaSetCollectionItemMissionData" },
    { LuaSetDialLogMissionData,            "LuaSetDialLogMissionData" },
    { LuaSetDeliverMissionData,            "LuaSetDeliverMissionData" },
    { LuaSetDeliverMissionData_EX,         "LuaSetDeliverMissionData_EX" },
    { LuaInsertMissionNPC,                 "LuaInsertMissionNPC" },
    { LuaSetLimitTimeStartCondition,       "LuaSetLimitTimeStartCondition" },
    { LuaGetQuestAchievementCount,         "LuaGetQuestAchievementCount" },
    { LuaSetDifferentString,               "LuaSetDifferentString" },
    { LuaSetCollectionItemMissionData_EX,  "LuaSetCollectionItemMissionData_EX" },
    { LuaSetDependencyQuestCount,          "LuaSetDependencyQuestCount" },
    { LuaSetDayOrNight,                    "LuaSetDayOrNight" },
    { LuaStartDayLimit,                    "LuaStartDayLimit" },
    { LuaGetStep,                          "LuaGetStep" },
    { LuaSetMissionData_EX,                "LuaSetMissionData_EX" },
    { LuaQuestGiveEventPoint_EXP_Gold,     "LuaQuestGiveEventPoint_EXP_Gold" },
    { LuaSetJobTypeStartCondition,         "LuaSetJobTypeStartCondition" },
    { LuaSetHwanLevel,                     "LuaSetHwanLevel" },
    { LuaSetKillPlayerMissionData,         "LuaSetKillPlayerMissionData" },
    { LuaSetAchievedPoint,                 "LuaSetAchievedPoint" },
    { LuaSetAchievedSkillPont,             "LuaSetAchievedSkillPont" },
    { LuaInsertDependancyQuestsOneClear,   "LuaInsertDependancyQuestsOneClear" },
    { LuaSetRaceStartCodition,             "LuaSetRaceStartCodition" },
    { LuaGetMenuResponse,                  "LuaGetQuestMenuResponse" },
    { LuaQuestAddItem_EXT,                 "LuaQuestAddItem_EXT" },
    { LuaGetCurRegionID,                   "LuaGetCurRegionID" },
    { LuaCmpCodeName,                      "LuaCmpCodeName" },
    { LuaQuestSetStartHandler,             "LuaQuestSetStartHandler" },
    { LuaQuestSetDeleteHandler,            "LuaQuestSetDeleteHandler" },
    { LuaSetQuestCurPage,                  "LuaSetQuestCurPage" },
    { LuaQuestShowRewardWindow,            "LuaQuestShowRewardWindow" },
    { LuaSetRealTime,                      "LuaSetRealTime" },
    { LuaSetTalismanMissionData,           "LuaSetTalismanMissionData" },
    { LuaSetDivideType,                    "LuaSetDivideType" },
    { LuaSetDisableQuest,                  "LuaSetDisableQuest" },
};

C_ASSERT(_countof(s_aQuestScriptFunction) == 111);

}  // namespace

// sub_8706B0
bool QuestScript_RegisterFunctions()
{
    bool bResult = false;
    for (size_t i = 0; i < _countof(s_aQuestScriptFunction); ++i)
    {
        bResult = g_QuestScriptState.Register(s_aQuestScriptFunction[i].fn,
                                              s_aQuestScriptFunction[i].pszName);
    }
    return bResult;
}

// ---------------------------------------------------------------------------------------------
// CQuestScriptHost (QuestManager.h; C140 porter, the engine link gap)

// sub_869AE0 (__stdcall, the object pushed; the quest manager's member +04 and the local of
// sub_916430): the quest scripts' state opened (CScriptState::Open, 0xD23718), the script
// functions registered (sub_8706B0), then the quest script data 0xC826F4 set to 0 and created
// anew (operator new 0x3804, sub_92CD90). m_dw00 is not written.
// BUG(GS-2030): the data of the previous host is not freed (as CEventScriptHost).
CQuestScriptHost::CQuestScriptHost()
{
    g_QuestScriptState.Open();
    QuestScript_RegisterFunctions();
    g_pQuestScriptData = NULL;
    g_pQuestScriptData = new CQuestScriptData;
}
