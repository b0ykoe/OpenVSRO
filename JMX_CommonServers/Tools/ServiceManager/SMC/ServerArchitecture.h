#pragma once

#include <windows.h>
#include "BSLib/StdextHash.h"
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <string>

#include "Tools/ServiceManager/Framework/ISMServerArchitecture.h"

class CMsg;

namespace ServerFramework
{
class CMassiveMsg;
}

// The description IDs of a security group (value of m_hmapGroupDesc).
typedef stdext::hash_set<DWORD> SMSecurityDescSet;

// The console's server architecture (the global g_ServerArchitecture at 0x4ED010, 0x1B0 bytes,
// D:\WORK2005\JMX_CommonServers\Tools\ServiceManager\SMC\ServerArchitecture.cpp). Built from the
// division manager's answers: the security data of the login (0xB001), the record lists of the
// architecture (0xB002), the body and cord states (0x2005), the user counts (0xB204).
//
// The non-virtual members are called on the global only; with /LTCG the original passes their
// first argument in ecx instead of this.
class CServerArchitecture : public ISMServerArchitecture
{
public:
    // 0x405680 (the dynamic initializer of the global; sets g_pServerArchitecture)
    CServerArchitecture();

    virtual CERT_MODULE* FindModuleByName(const char* pszName);                     // 0
    virtual CERT_MODULE* FindModuleByID(BYTE byModuleID);                           // 1
    virtual CERT_MACHINE* FindMachine(DWORD dwMachineID);                           // 2
    virtual SERVER_BODY* FindServerBody(WORD wBodyID);                              // 3
    virtual SM_SERVER_FACULTY* GetServerFaculty(WORD wBodyID);                      // 4
    virtual SERVER_CORD* FindServerCord(DWORD dwCordID);                            // 5
    virtual SM_DIVISION_STATUS* GetDivisionStatus(BYTE byDivisionID);               // 6
    virtual SM_SHARD_STATUS* GetShardStatus(WORD wShardID);                         // 7
    virtual SM_MACHINE_STATUS* GetMachineStatus(DWORD dwMachineID);                 // 8
    virtual CERT_SHARD* FindShard(WORD wShardID);                                   // 9
    virtual CERT_CONTENT* FindContent(BYTE byContentID);                            // 10
    virtual CertModuleList* GetModuleList();                                        // 11
    virtual CertContentList* GetContentList();                                      // 12
    virtual CertDivisionList* GetDivisionList();                                    // 13
    virtual CertFarmList* GetFarmList();                                            // 14
    virtual CertFarmContentList* GetFarmContentList();                              // 15
    virtual CertShardList* GetShardList();                                          // 16
    virtual CertMachineList* GetMachineList();                                      // 17
    virtual ServerBodyList* GetServerBodyList();                                    // 18
    virtual ServerCordList* GetServerCordList();                                    // 19
    virtual CertDataSettingList* GetSecurityDescList();                             // 20
    virtual CertDataGroupList* GetSecurityGroupList();                              // 21
    virtual CertDataGroupIPList* GetSecurityGroupAssignList();                      // 22
    virtual void UpdateRunningState();                                              // 23
    virtual void UpdateDivisionRunningState();                                      // 24
    virtual void UpdateShardRunningState();                                         // 25
    virtual void CountServerCords(const WORD* pwBodyID, DWORD* pnCords, DWORD* pnUp,
                                  DWORD* pnDown);                                   // 26
    virtual bool IsSecurityGroupAllowed(BYTE byGroupID, DWORD dwDescID);            // 27
    virtual bool HasPermission(const char* pszSecurityDesc);                        // 28
    virtual CERT_DATA_GROUP* FindSecurityGroup(BYTE byGroupID);                     // 29
    virtual CERT_DIVISION* GetCurrentDivision();                                    // 30
    virtual CertContentList* GetCurrentContentList();                               // 31
    virtual BYTE GetShardServiceType(WORD wShardID);                                // 32
    virtual void SetShardServiceType(WORD wShardID, BYTE byType);                   // 33
    virtual void CollectServerCords(WORD wBodyID, ServerCordList* pList);           // 34

    // 0x405910: the record lists of 0xB002 (each as (BYTE 1, record)..., BYTE 0), the lookup
    // maps and the runtime states, the current division (asserts without one) and the contents
    // of its first farm. True.
    bool Build(ServerFramework::CMassiveMsg* pMassive);
    // 0x406750: the security data of 0xB001 / 0x3306 (groups, descriptions, assignments, each as
    // BYTE 0, (BYTE 1, record)..., BYTE 2) and the description sets per group. True.
    bool ReadSecurityData(ServerFramework::CMassiveMsg* pMassive);
    // 0x406A60: frees every record and state (at exit).
    void Clear();
    // 0x407460: frees the security data.
    void ClearSecurityData();
    // 0x407B60: 0x2005 {BYTE flags; flags & 1: BYTE, (BYTE 1, WORD body, DWORD state)...,
    // BYTE 2; flags & 2: BYTE, (BYTE 1, DWORD cord, DWORD status)..., BYTE 2}.
    void OnServerStatus(ServerFramework::CMassiveMsg* pMassive);
    // 0x407C90: 0xB204 {BYTE division, DWORD users, DWORD daily, DWORD total, BYTE count,
    // (WORD shard, WORD users)...}. With the "Detail_Statistics" permission a line goes to
    // ConcurrentUser_[y-m-d].txt once a minute.
    void OnUserCount(CMsg* pMsg);
    // 0x408800: ID of the security description of that name (case-insensitive), 0 if none.
    DWORD FindSecurityDescID(const char* pszName);
    // 0x4088F0: the division of the login answer; forgets the current division and contents.
    void SetCurrentDivision(BYTE byDivisionID);

public:
    CertModuleList                              m_listModule;               // +4
    CertContentList                             m_listContent;              // +10
    CertDivisionList                            m_listDivision;             // +1C
    CertFarmList                                m_listFarm;                 // +28
    CertFarmContentList                         m_listFarmContent;          // +34
    CertShardList                               m_listShard;                // +40
    CertMachineList                             m_listMachine;              // +4C
    ServerBodyList                              m_listServerBody;           // +58
    ServerCordList                              m_listServerCord;           // +64
    CertDataSettingList                         m_listSecurityDesc;         // +70
    CertDataGroupList                           m_listSecurityGroup;        // +7C
    CertDataGroupIPList                         m_listSecurityGroupAssign;  // +88
    std::map<BYTE, CERT_MODULE*>                m_mapModule;                // +94
    std::map<std::string, CERT_MODULE*>         m_mapModuleByName;          // +A0 lower case
    std::map<DWORD, CERT_MACHINE*>              m_mapMachine;               // +AC
    std::map<WORD, SERVER_BODY*>                m_mapServerBody;            // +B8
    std::map<DWORD, SERVER_CORD*>               m_mapServerCord;            // +C4
    std::map<WORD, SM_SERVER_FACULTY*>          m_mapServerFaculty;         // +D0
    std::map<BYTE, SM_DIVISION_STATUS*>         m_mapDivisionStatus;        // +DC
    std::map<WORD, SM_SHARD_STATUS*>            m_mapShardStatus;           // +E8
    std::map<DWORD, SM_MACHINE_STATUS*>         m_mapMachineStatus;         // +F4
    std::map<BYTE, CERT_CONTENT*>               m_mapContent;               // +100
    std::map<WORD, CERT_SHARD*>                 m_mapShard;                 // +10C
    SMSecurityDescSet                           m_hsetUnused;               // +118 constructed and
                                                                            //      destroyed only
    stdext::hash_map<BYTE, SMSecurityDescSet*>  m_hmapGroupDesc;            // +140
    stdext::hash_map<BYTE, CERT_DATA_GROUP*>    m_hmapGroup;                // +168
    CERT_DIVISION*                              m_pCurrentDivision;         // +190
    CertContentList                             m_listCurrentContent;       // +194
    BYTE                                        m_byCurrentDivisionID;      // +1A0
    std::map<WORD, BYTE>                        m_mapShardServiceType;      // +1A4
};

C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_listModule) == 0x4);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_listSecurityGroupAssign) == 0x88);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_mapModule) == 0x94);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_mapShard) == 0x10C);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_hsetUnused) == 0x118);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_hmapGroupDesc) == 0x140);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_hmapGroup) == 0x168);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_pCurrentDivision) == 0x190);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_listCurrentContent) == 0x194);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_byCurrentDivisionID) == 0x1A0);
C_ASSERT(FIELD_OFFSET(CServerArchitecture, m_mapShardServiceType) == 0x1A4);
C_ASSERT(sizeof(CServerArchitecture) == 0x1B0);

// 0x4ED010 and the pointer the plugins get (dword_4ECFFC).
extern CServerArchitecture g_ServerArchitecture;
extern ISMServerArchitecture* g_pServerArchitecture;
