#include "SR_GameServer/Quest/MissionBase.h"

#include <string.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"               // RefObjCommon
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"                    // IGObj
#include "SR_GameServer/Quest/BasicQuest.h"        // sQuestMissionHead, sBasicQuestData
#include "SR_GameServer/Quest/QuestBase.h"         // g_mapRefObjEventIDs

#include <strsafe.h>                               // after the CRT headers (C4995 gets)

// MissionBase.cpp: the CMissionBase bodies of the .obj 0x934DA0 .. 0x9354E0 (chunk 124m). The
// constructor sub_934DD0, the destructor sub_934E00 and slot 3 nullsub_8 are inline in the
// header; the event slots' base body 0x91BB70 too (its address lies in BasicQuest.cpp's range:
// identical code folding).

// 0xD6CD80 (IDA: OutputString): the 1 KB text of slot 1's "UNHANDLED QUEST EVENT" message (not
// RaiseEvent's 0xD6D580).
char g_szMissionDebugText[0x400];

// vf01 (0x934E10). The event IDs and their slots; the rest is asserted and logged.
int CMissionBase::OnEvent(MISSION_EVENT_ARGS)
{
    switch (nEvent)
    {
    case 1:  return OnEvent01(pMission, pObj, 1, nKind, pOther);
    case 4:  return OnEvent04(pMission, pObj, 4, nKind, pOther);
    case 5:  return OnEvent05(pMission, pObj, 5, nKind, pOther);
    case 6:  return OnEvent06(pMission, pObj, 6, nKind, pOther);
    case 7:  return OnEvent07(pMission, pObj, 7, nKind, pOther);
    case 8:  return OnEvent08(pMission, pObj, 8, nKind, pOther);
    case 9:  return OnEvent09(pMission, pObj, 9, nKind, pOther);
    case 10: return OnEvent10(pMission, pObj, 10, nKind, pOther);
    case 11: return OnEvent11(pMission, pObj, 11, nKind, pOther);
    case 14: return OnEvent14(pMission, pObj, 14, nKind, pOther);
    case 15: return OnEvent15(pMission, pObj, 15, nKind, pOther);
    case 17: return OnEvent17(pMission, pObj, 17, nKind, pOther);
    case 20: return OnEvent20(pMission, pObj, 20, nKind, pOther);
    case 21: return OnEvent21(pMission, pObj, 21, nKind, pOther);
    case 53: return OnEvent53(pMission, pObj, 53, nKind, pOther);
    case 61: return OnEvent61(pMission, pObj, 61, nKind, pOther);
    default:
        BSAssertFail();
        StringCchPrintfA(g_szMissionDebugText, sizeof(g_szMissionDebugText),
                         "UNHANDLED QUEST EVENT!! EVENTID[%d]", nEvent);
        OutputDebugStringA(g_szMissionDebugText);
        return 0;
    }
}

// The event quests registered at the reference object of the monster's code name (the part
// slots 20 and 21 share). NULL (asserted) without reference object or registered events.
static const std::vector<DWORD>* FindMobEventIDs(IGObj* pMonster)
{
    const char* pszCodeName = pMonster->GetCodeName();
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (!pRef)
    {
        BSAssertFail();
        return NULL;
    }
    const DWORD* pdwRefObjID = (const DWORD*)&pRef->ID;
    if (!*pdwRefObjID)
    {
        BSAssertFail();
        return NULL;
    }
    RefObjQuestIDMap::iterator it = g_mapRefObjEventIDs.find(*pdwRefObjID);
    if (it == g_mapRefObjEventIDs.end())
    {
        BSAssertFail();
        return NULL;
    }
    return it->second;
}

// vf20 (0x935130).
int CMissionBase::CheckMobEvents(sQuestMissionHead* pMission, IGObj* pPlayer, IGObj* pMonster)
{
    const std::vector<DWORD>* pvecID = FindMobEventIDs(pMonster);
    if (!pvecID)
        return 0;
    for (size_t i = 0; i < pvecID->size(); ++i)
    {
        DWORD dwID = (*pvecID)[i];
        if (pPlayer->GetQuestStatus(dwID) == 8)
        {
            sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(dwID);
            pData->m_by08 = (pData->m_by08 == 2) ? 3 : 0;
            pPlayer->SaveQuestNow(dwID);
        }
        if (pMission->m_dw04 != dwID && pPlayer->GetQuestStatus(dwID) == 7)
            return 0;
        if (pMission->m_dw04 == dwID && pPlayer->GetQuestStatus(dwID) == 7)
            return 1;
    }
    return 1;
}

// vf21 (0x935340). pMission is not read.
int CMissionBase::CheckMobEventsPaid(sQuestMissionHead* pMission, IGObj* pPlayer,
                                     IGObj* pMonster)
{
    const std::vector<DWORD>* pvecID = FindMobEventIDs(pMonster);
    if (!pvecID)
        return 0;
    for (size_t i = 0; i < pvecID->size(); ++i)
    {
        DWORD dwID = (*pvecID)[i];
        if (pPlayer->GetQuestStatus(dwID) == 8 &&
            ((sBasicQuestData*)pPlayer->GetQuestData(dwID))->m_by08 == 3)
        {
            return 0;
        }
    }
    return 1;
}
