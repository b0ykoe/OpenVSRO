#pragma once

#include <windows.h>
#include "BSLib/StdextHash.h"
#include <map>
#include <set>
#include <string>
#include <vector>

#include "RefLevelExpOffset.h"
#include "RefMagicOptAssign.h"
#include "RefMagicOption.h"
#include "RefObjChar.h"
#include "RefObjItem.h"
#include "RefQuest.h"
#include "RefServerEventID.h"
#include "RefSiegeFortress.h"
#include "RefSkill.h"
#include "RefSkillMastery.h"

// The reference data of SR_UserData: the SR_GameRefData\*.txt files the pages turn IDs into names
// with. The original keeps them in an object without RTTI of 0xAC bytes, created on first use by
// GetRefDataMgr (global 0x100BF39C); its loaders come from the framework header
// d:\work2005\source\jmx_commonservers\tools\servicemanager\framework\SR_GameRefData.h.

// A map of ID to record that owns its records (12 bytes, a std::map). Its constructor deletes
// the records of the (empty) map, as the original's (0x1000A6D0, 0x1000AD50, 0x1000B1F0...); its
// destructor deletes them too (the original's is the map's and loses them).
template <class T>
class CRefDataMap : public std::map<DWORD, T*>
{
public:
    CRefDataMap()
    {
        DeleteAll();
    }

    ~CRefDataMap()
    {
        DeleteAll();
    }

    void DeleteAll()
    {
        for (typename std::map<DWORD, T*>::iterator it = this->begin(); it != this->end(); ++it)
        {
            if (it->second)
                delete it->second;
        }
        this->clear();
    }
};

class CRefDataMgr
{
public:
    // The option IDs allowed per race (built from MagicOptionAssign by MakeMagicOptionGroup).
    typedef std::map<BYTE, std::set<WORD> > MagicOptionGroupMap;
    // Text code (column 1 of the text tables) to text (column 8).
    typedef stdext::hash_map<std::string, std::string> TextMap;

    // 0x1000A580 (members 0x1000A5D0) and destructor 0x10003C30 (delete 0x10003B80): the members'.

    // 0x10028070: every reference file; false when one of them fails (the others are still
    // read).
    bool Load();
    // 0x100284C0: a text table (code in column 1, text in column 8) into m_mapText.
    bool LoadTextData(const char* pszFile);
    // 0x100282F0 (no reference): a text table of nColumns columns (code in column 0, text in
    // column 8) into m_mapText.
    bool LoadTextData(const char* pszFile, int nColumns);
    // 0x10028720: empties m_mapText.
    bool ReleaseTextData();
    // 0x10028770 (no reference): the option IDs of the race; false when it has none.
    bool GetMagicOptionGroup(BYTE byRace, std::set<WORD>& setOption);
    // 0x10028820: builds m_mapMagicOptionGroup from MagicOptionAssign.
    void MakeMagicOptionGroup();
    // 0x10028B50 (no reference): the items in service whose "cash item" test, TID2 and TID3
    // match.
    void GetItemList(std::vector<RefObjItem*>& vecItem, int nCashItem, WORD wTID2, WORD wTID3);
    // 0x10028C40: the text of the code, "" when it has none.
    const char* GetText(const char* pszCode);
    // 0x10028D60: the fortresses in service.
    void GetSiegeFortressList(std::vector<RefSiegeFortress*>& vecFortress);
    // 0x10011BE0 / 0x10015BA0 (ChildBindOptWindow.obj; the plain map lookups 0x10011C30 /
    // 0x10015C00 are unreferenced): the item / skill record of the ID, NULL when there is none.
    // The binding option page, their only caller, tests the manager for NULL first (the
    // original tests it inside).
    RefObjItem* FindItem(DWORD dwID);
    RefSkill* FindSkill(DWORD dwID);

public:
    CRefDataMap<RefObjItem>         m_mapItem;              // +0   ItemData.txt (index)
    CRefDataMap<RefObjChar>         m_mapChar;              // +C   CharacterData.txt (index)
    CRefDataMap<RefSkill>           m_mapSkill;             // +18  SkillData.txt (index)
    CRefDataMap<RefSkillMastery>    m_mapSkillMastery;      // +24  SkillMasteryData.txt
    CRefDataMap<RefQuest>           m_mapQuest;             // +30  QuestData.txt
    CRefDataMap<RefMagicOption>     m_mapMagicOption;       // +3C  MagicOption.txt
    CRefDataMap<RefMagicOptAssign>  m_mapMagicOptAssign;    // +48  MagicOptionAssign.txt
    CRefDataMap<RefLevelExpOffset>  m_mapLevelExpOffset;    // +54  LevelData.txt
    CRefDataMap<RefSiegeFortress>   m_mapSiegeFortress;     // +60  SiegeFortress.txt
    MagicOptionGroupMap             m_mapMagicOptionGroup;  // +6C
    CRefDataMap<RefServerEventID>   m_mapServerEventID;     // +78  RefServerEventID.txt
    TextMap                         m_mapText;              // +84  TextDataName, TextUISystem,
                                                            //      TextQuest
};

C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapChar) == 0xC);
C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapSkill) == 0x18);
C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapQuest) == 0x30);
C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapSiegeFortress) == 0x60);
C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapMagicOptionGroup) == 0x6C);
C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapServerEventID) == 0x78);
C_ASSERT(FIELD_OFFSET(CRefDataMgr, m_mapText) == 0x84);
C_ASSERT(sizeof(CRefDataMgr) == 0xAC);

// 0x100BF39C
extern CRefDataMgr* g_pRefDataMgr;

// 0x1000A4C0: the manager, created and loaded on the first call; NULL when a file failed (the
// next call tries again).
CRefDataMgr* GetRefDataMgr();

// The release CMainWindow::Shutdown (0x10001660) does in line: the texts emptied and the manager
// deleted.
inline void ReleaseRefDataMgr()
{
    if (g_pRefDataMgr)
    {
        g_pRefDataMgr->ReleaseTextData();
        if (g_pRefDataMgr)
            delete g_pRefDataMgr;
        g_pRefDataMgr = NULL;
    }
}
