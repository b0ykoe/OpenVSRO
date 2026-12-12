#include "ServerCommon/TableKeeper.h"

void CDBObjectList_DetachAndClear(CDBRecordList* pList, CDBTable* pTable)
{
    for (CDBRecordList::iterator it = pList->begin(); it != pList->end(); ++it)
        pTable->FreeRecord(*it);
    pList->clear();
}

CTableKeeper::CTableKeeper()
    : m_pSession(NULL)
{
}

CTableKeeper::~CTableKeeper()
{
    DeleteAllTables();
}

BOOL CTableKeeper::Init(CDBSessionMgr* pSession, UINT_PTR nCount)
{
    if (!pSession)
        BSAssertFail();
    m_pSession = pSession;
    m_vecTables.resize(nCount);
    for (std::vector<CDBTable*>::iterator it = m_vecTables.begin(); it != m_vecTables.end(); ++it)
        *it = NULL;
    return TRUE;
}

BOOL CTableKeeper::LoadAllTables(RefTableVector& vecEntries)
{
    vecEntries.resize(m_vecTables.size());
    for (RefTableVector::iterator it = vecEntries.begin(); it != vecEntries.end(); ++it)
        *it = NULL;

    for (unsigned int i = 0; i < m_vecTables.size(); ++i)
    {
        if (!m_vecTables[i])
            continue;
        // 0x82912c: each table's load is inside a catch(...) of its own (0x8291e3): the
        // exception text names the table, then the function fails like a failed read.
        try
        {
            RefTableEntry* pEntry = new RefTableEntry;
            pEntry->m_pTable = m_vecTables.at(i);
            vecEntries.at(i) = pEntry;
            if (!m_vecTables.at(i)->SelectAll(0, &vecEntries.at(i)->m_listRows))
            {
                BSMessageBoxPrintf("DBTable Loading Failed: %s",
                                   TableKeeper_GetTableName(m_vecTables.at(i)));
                return FALSE;
            }
        }
        catch (...)
        {
            BSMessageBoxPrintf("DBTable Loading Failed: %s(exception catched)",
                               TableKeeper_GetTableName(m_vecTables.at(i)));
            return FALSE;
        }
    }
    return TRUE;
}

void CTableKeeper::DeleteAllTables()
{
    for (unsigned int i = 0; i < m_vecTables.size(); ++i)
    {
        if (m_vecTables[i])
        {
            delete m_vecTables.at(i);
            m_vecTables.at(i) = NULL;
        }
    }
    m_vecTables.clear();
}

void RefTableEntry::Delete()
{
    if (m_listRows.size())
    {
        CDBObjectList_DetachAndClear(&m_listRows, m_pTable);
        if (m_listRows.size())
            BSAssertFail();
    }
    delete this;
}

void RefTableVector_DeleteAll(CReferenceData* pData)
{
    RefTableVector& vecEntries = *pData->m_pTables;
    for (unsigned int i = 0; i < vecEntries.size(); ++i)
    {
        if (vecEntries.at(i))
        {
            RefTableEntry* pEntry = vecEntries.at(i);
            if (pEntry)
                pEntry->Delete();
        }
    }
    vecEntries.clear();
    pData->m_pTables = NULL;
}
