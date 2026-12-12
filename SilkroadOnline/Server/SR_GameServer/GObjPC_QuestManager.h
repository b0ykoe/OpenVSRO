#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"

class CByteStream;
class CGObjPC;
class CInstanceQuest;
class CMsg;
struct RefQuest;
namespace Quest { class CQuestManager; }

// GObjPC_QuestManager.cpp: the quest manager of a player (CGObjPC::m_QuestManager, +0x1D98) and
// its pooled records: sQuestManagerData (one quest of the player with its _CHARQUEST record),
// sQuestContents (one contents string of a quest), sEventData (the volatile data of an event)
// and sEventResult (the result infos of the events), with their pools.

struct sQuestContents;

// The containers of the packed records, instantiated here with the default packing (a class
// template is laid out with the packing in effect where it is first instantiated).
C_ASSERT(sizeof(std::map<BYTE, sQuestContents*>) == 0x0C);
C_ASSERT(sizeof(std::vector<DWORD>) == 0x10);
C_ASSERT(sizeof(std::string) == 0x1C);

#pragma pack(push, 1)

// sQuestContents (vftable 1 slot, 0x33 bytes, packed).
struct sQuestContents
{
    // sub_56EF50 (the pool's block constructor).
    sQuestContents();

    // sQuestContents::vf00 (0x56F200): back to the pool (nothing reset); logged and asserted
    // when it is there already.
    virtual void Release();                                                 // 0

    void ResetForPool()
    {
    }

    BYTE        m_bInUse;           // +04
    std::string m_strText;          // +05
    DWORD       m_dwState;          // +21 1 once set (UpdateContentsString)
    BYTE        m_by25;             // +25
    DWORD       m_dw26;             // +26
    DWORD       m_dw2A;             // +2A
    DWORD       m_dw2E;             // +2E
    BYTE        m_by32;             // +32 1 from the constructor

    // "sQuestContents" (initializer 0x572FE0, AllocItemBlock 0x575890).
    static CChunkAllocatorST<sQuestContents> s_Pool;
    // The pool getter (in use = 1) and release (*pp = NULL).
    static sQuestContents* New();           // 0x56F1D0
    static void Delete(sQuestContents** pp); // 0x56F1E0
};

C_ASSERT(FIELD_OFFSET(sQuestContents, m_strText) == 0x05);
C_ASSERT(FIELD_OFFSET(sQuestContents, m_dwState) == 0x21);
C_ASSERT(FIELD_OFFSET(sQuestContents, m_by32) == 0x32);
C_ASSERT(sizeof(sQuestContents) == 0x33);

// sQuestManagerData (vftable 1 slot, 0x9D bytes, packed): the head is PC_QUEST_DATA_HEAD
// (GObjPC_Requests.h).
struct sQuestManagerData
{
    typedef std::map<BYTE, sQuestContents*> ContentsMap;

    // sub_56EFB0 (the pool's block constructor): the containers, +99 = 0, then Reset.
    sQuestManagerData();

    // sQuestManagerData::vf00 (0x56F130): Reset, back to the pool; logged and asserted when it
    // is there already.
    virtual void Release();                                                 // 0

    // sub_56F030 (this in esi): the head and the block +21 zero, the contents map emptied (the
    // contents are not released here), the NPC IDs cleared, the time limit -1.
    void Reset();
    void ResetForPool()
    {
        Reset();
    }

    // The quest ID of the reference row.
    DWORD GetQuestID() const;
    BOOL HasNpcIDs() const
    {
        return !m_vecNpcID.empty();
    }
    // The contents whose state is set (written once, then the state is cleared).
    BYTE CountChangedContents() const;
    // sub_578140 (stream in eax; data, mask pushed) / sub_5785E0 (__stdcall data, message,
    // mask): the mask, then the parts it selects (1 asserts, 4 time limit, 8 status, 0x10 the
    // changed contents (their state cleared), 0x40 the NPC IDs (cleared)). The callers drop
    // what is left in eax.
    void WriteToStream(CByteStream* pStream, BYTE byMask);
    void WriteToMsg(CMsg* pMsg, BYTE byMask);

    BYTE            m_bInUse;           // +04
    CGObjPC*        m_pOwner;           // +05
    const RefQuest* m_pQuestRef;        // +09 the quest of the reference data
    CInstanceQuest* m_pRecord;          // +0D the _CHARQUEST record
    __int64         m_nQuestData1;      // +11
    __int64         m_nQuestData2;      // +19
    BYTE            m_ab21[0x17 * sizeof(void*)]; // +21 sBasicQuestHandlers
    ContentsMap     m_mapContents;      // +7D contents index -> contents
    std::vector<DWORD> m_vecNpcID;      // +89 (UpdateNpcID)
    DWORD           m_dwTimeLimit;      // +99 -1: none (UpdateTimeLimit)

    // "sQuestManagerData" (initializer 0x572AE0, AllocItemBlock 0x575340).
    static CChunkAllocatorST<sQuestManagerData> s_Pool;
    // The pool getter (in use = 1) and release (*pp = NULL).
    static sQuestManagerData* New();        // 0x56F0F0
    static void Delete(sQuestManagerData** pp); // 0x56F100
};

C_ASSERT(FIELD_OFFSET(sQuestManagerData, m_pRecord) == 0x0D);
C_ASSERT(FIELD_OFFSET(sQuestManagerData, m_nQuestData1) == 0x11);
C_ASSERT(FIELD_OFFSET(sQuestManagerData, m_mapContents) == 0x7D);
C_ASSERT(FIELD_OFFSET(sQuestManagerData, m_vecNpcID) == 0x89);
C_ASSERT(FIELD_OFFSET(sQuestManagerData, m_dwTimeLimit) == 0x99);
C_ASSERT(sizeof(sQuestManagerData) == 0x9D);

// sEventData (vftable 1 slot, 0x41 bytes, packed): the volatile data of an event of the player.
struct sEventData
{
    // sEventData::vf00 (0x56F1A0): back to the pool (nothing reset).
    virtual void Release();                                                 // 0

    void ResetForPool()
    {
    }

    BYTE        m_bInUse;           // +04
    // +05 the event handlers, zeroed when made (AddAutoQuests)
    BYTE        m_abData[0x0F * sizeof(void*)];

    // "sEventData" (initializer 0x572D60, AllocItemBlock 0x5755E0).
    static CChunkAllocatorST<sEventData> s_Pool;
    // The pool getter (in use = 1) and release (*pp = NULL).
    static sEventData* New();               // 0x56F170
    static void Delete(sEventData** pp);    // 0x56F180
};

C_ASSERT(sizeof(sEventData) == 0x41);

// sEventResult (vftable 1 slot, 7 bytes, packed): the result info of an event
// (CGObjPC_QuestManager::SetEventResultInfo / GetEventResultInfo).
struct sEventResult
{
    // Inlined in the pool's block constructor (AllocItemBlock 0x575BB0): +05 and +06 zero.
    sEventResult()
        : m_byKind(0), m_byResult(0)
    {
    }

    // sEventResult::vf00 (0x56F260): back to the pool (nothing reset).
    virtual void Release();                                                 // 0

    void ResetForPool()
    {
    }

    BYTE        m_bInUse;           // +04
    BYTE        m_byKind;           // +05 compared by GetEventResultInfo
    BYTE        m_byResult;         // +06 its answer

    // "sEventResult" (initializer 0x573260, AllocItemBlock 0x575BB0).
    static CChunkAllocatorST<sEventResult> s_Pool;
    // The pool getter (in use = 1) and release (*pp = NULL).
    static sEventResult* New();             // 0x56F230
    static void Delete(sEventResult** pp);  // 0x56F240
};

C_ASSERT(FIELD_OFFSET(sEventResult, m_byResult) == 0x06);
C_ASSERT(sizeof(sEventResult) == 0x07);

#pragma pack(pop)

// CGObjPC_QuestManager (vftable 1 slot, 0x50 bytes).
class CGObjPC_QuestManager
{
public:
    typedef std::map<DWORD, sQuestManagerData*> QuestMap;
    typedef std::list<sQuestManagerData*>       QuestList;
    typedef std::map<DWORD, sEventData*>        EventDataMap;
    typedef std::map<DWORD, sEventResult*>      EventResultMap;
    typedef std::map<std::string, DWORD>        NpcBlockMap;
    typedef std::map<DWORD, DWORD>              InsDungeonMap;

    // sub_56F290 (__stdcall; CGObjPC::ctor): the containers (the owner +28 is not set).
    CGObjPC_QuestManager();
    // CGObjPC_QuestManager::dtor (0x56F440; vf00 0x56F330 the deleting one).
    virtual ~CGObjPC_QuestManager();                                        // 0

    // sub_56F770 (__stdcall; WriteToStream): the automatic quests the player has not got and
    // whose level he has are added (prepared, status 1, saved, announced); the events he has no
    // data for get their data. 0 (asserted) when a quest cannot be prepared.
    BOOL AddAutoQuests();

    QuestMap        m_mapQuest;         // +04 quest ID -> data
    QuestList       m_listQuest;        // +10 the same data in load order
    EventDataMap    m_mapEventData;     // +1C event ID -> volatile data
    CGObjPC*        m_pOwner;           // +28 (Init; NULL in Clear)
    NpcBlockMap     m_mapNpcBlock;      // +2C the NPC interaction blocks (name -> value)
    EventResultMap  m_mapEventResult;   // +38
    InsDungeonMap   m_mapInsDungeon;    // +44 the instance dungeon infos

public:
    // The quests of the player from the list (PCData +0x84); CGObjPC::vf212.
    BOOL Init(CGObjPC* pOwner, void* pQuestList);           // 0x56F4F0
    // Every quest let go; CGObjPC::vf214.
    void Clear();                                           // 0x56F9A0
    // The UPDATE queries of the quest records into the list; CGObjPC::vf320.
    void CollectUpdateQueries(std::list<std::string>* pList); // 0x56FDF0
    // The quest part of the mode 1 stream; CGObjPC::vf294.
    void WriteToStream(CByteStream* pStream);               // 0x570010
    int Sub572340();                                        // 0x572340

    // The quest data / volatile event data of an ID, NULL without one.
    BYTE* FindQuestData(DWORD_PTR dwQuestID);                   // 0x56FF50
    BYTE* FindVolatileEventData(DWORD dwID);                // 0x56FFB0

    // The quest updates (CGObjPC slots 111, 113, 112, 114, 103).
    BOOL UpdateContentsString(DWORD dwQuestID, DWORD dwIndex, DWORD_PTR dwText, DWORD dwArg4,
                              DWORD dwArg5, DWORD dwArg6, DWORD dwArg7, DWORD dwArg8,
                              DWORD dwArg9);                // 0x5703B0
    BOOL UpdateTimeLimit(DWORD dwQuestID, DWORD dwHours, DWORD dwMonth, DWORD dwNoSend); // 0x570650
    BOOL UpdateStartDataAll(DWORD dwArg1);                  // 0x5707E0
    BOOL UpdateNpcID(DWORD dwArg1, DWORD dwArg2);           // 0x570960
    BOOL UpdateQuestStatus(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4); // 0x5709C0
    BYTE GetQuestStatus(DWORD dwQuestID);                   // 0x570C90

    // The quest records (new quests, achievement counts, end dates, saving).
    int PrepareQuestData(DWORD dwQuestID);                  // 0x570CB0
    int PrepareClosedQuestData(DWORD dwQuestID);            // 0x570F10
    int SaveClearQuestNow(DWORD dwQuestID);                 // 0x571170
    WORD GetAchievementCount(DWORD dwQuestID);              // 0x5713D0
    void* GetQuestEndDate(DWORD_PTR dwQuestID, void* pOut);     // 0x5713F0
    WORD GetAchievementCountByName(DWORD_PTR dwName);           // 0x571450
    BYTE GetRecvQuestCount();                               // 0x5714B0
    BOOL AddAchievementCount(DWORD dwQuestID);              // 0x571520
    BOOL SetAchievementCount(DWORD dwQuestID, BYTE byCount); // 0x571590
    BOOL SaveQuestNow(DWORD dwQuestID);                     // 0x571600

    // The accepted / completed quest ID vectors of the owner.
    void FillQuestIDVectors();                              // 0x5716E0
    void AddAcceptedQuestID(DWORD dwQuestID);               // 0x571770
    void RemoveAcceptedQuestID(DWORD dwQuestID);            // 0x5717F0
    void AddCompletedQuestID(DWORD dwQuestID);              // 0x571880
    void RemoveCompletedQuestID(DWORD dwQuestID);           // 0x5718F0

    // The quest requests of the player (0xB0DB / 0xB0D8 have no callers in the binary).
    int RequestB0DB(DWORD dwQuestID);                       // 0x571970
    int RequestB0D8(DWORD dwQuestID);                       // 0x571A80
    INT_PTR Sub571B80(DWORD dwQuestID);                         // 0x571B80

    // The NPC interaction blocks of the quests (CGObjPC slots 165 .. 168).
    void ResetQuestBlock();                                 // 0x571F10
    BYTE RegisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2);   // 0x571FB0
    BYTE UnregisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2); // 0x572080
    int IsInteractionAble(DWORD_PTR dwArg1);                    // 0x572100

    // The instance dungeon and event result infos (CGObjPC slots 126 .. 129).
    BOOL SetInsDungeonInfo(DWORD dwArg1, DWORD dwArg2);     // 0x572150
    int GetInsDungeonInfo(DWORD dwArg1);                    // 0x5721D0
    BOOL SetEventResultInfo(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 0x572230
    BYTE GetEventResultInfo(DWORD dwArg1, DWORD dwArg2);    // 0x5722D0

private:
    // Rewrite helpers: code the original inlines into the members above.
    BOOL IsActiveQuest(DWORD dwQuestID);
    BOOL SendQuestUpdate(sQuestManagerData* pData, BYTE byKind, BYTE byMask);
    void SendQuestNotice(sQuestManagerData* pData, BYTE byKind);
    int AddNewQuest(DWORD dwQuestID, BYTE byOp, short nCount, BYTE byStatus);
    INT_PTR RaiseQuestEvent(DWORD dwQuestID, int nEvent);
    int SendAnswer(CMsg* pMsg, BYTE by1, BYTE by2);
    INT_PTR AnswerAndRaise(DWORD dwQuestID, WORD wOpcode, BOOL (*pfnAllowed)(BYTE byStatus),
                       int nEvent);
};

C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_mapQuest) == 0x04);
C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_listQuest) == 0x10);
C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_mapEventData) == 0x1C);
C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_pOwner) == 0x28);
C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_mapNpcBlock) == 0x2C);
C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_mapEventResult) == 0x38);
C_ASSERT(FIELD_OFFSET(CGObjPC_QuestManager, m_mapInsDungeon) == 0x44);
C_ASSERT(sizeof(CGObjPC_QuestManager) == 0x50);

