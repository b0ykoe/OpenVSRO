#include "SR_GameServer/PublicInstance.h"

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjStruct.h"

// PublicInstance.cpp (0x605640 .. 0x6082E0): the public instances and the structure helpers of
// the gate of Chin's tomb.

// 0xD6A9A8 (set by the CSingletonT constructor, cleared by sub_606B90).

// ---------------------------------------------------------------------------------------------
// The structures of a world by code name

namespace
{

typedef CClassLink<CGObjStruct> StructLink;

// The search of sub_605B10 / sub_605C60 (and of CGObjStruct::DetachTeleportByCodeName): the
// first linked structure (slot 17) of the world (slot 5, as a DWORD) whose code name (slot 58)
// equals strCodeName (CompareStringA 0x400 / 0x10001), NULL without one.
CGObjStruct* FindStructByCodeName(DWORD dwWorldID, const std::string& strCodeName)
{
    for (StructLink* pLink = StructLink::IterFirst(); pLink; pLink = StructLink::IterNext())
    {
        CGObjStruct* pStruct = (CGObjStruct*)((BYTE*)pLink - FIELD_OFFSET(CGObjStruct, m_Link));
        if (!pStruct->IsStruct())
            continue;
        GOBJ_POSITION pos;
        if (*(const DWORD*)pStruct->GetWorldID(&pos) != dwWorldID)
            continue;
        const char* pszName = strCodeName.c_str();
        const char* pszCodeName = pStruct->GetCodeName();
        int nNameLen = lstrlenA(pszName);
        int nCodeNameLen = lstrlenA(pszCodeName);
        if (CompareStringA(0x400, 0x10001, pszCodeName, nCodeNameLen, pszName, nNameLen) ==
            CSTR_EQUAL)
            return pStruct;
    }
    return NULL;
}

}  // namespace

// sub_605B10
int CGObjStruct::AttachTeleportByCodeName(DWORD dwWorldID, const std::string& strCodeName,
                                          GOBJ_SPAWN_INFO info)
{
    CGObjStruct* pStruct = FindStructByCodeName(dwWorldID, strCodeName);
    if (!pStruct)
        return 1;
    return pStruct->AttachCustomTeleportCapability((DWORD_PTR)&info);
}

// sub_605C60
BOOL CGObjStruct::DetachTeleportByCodeNameAlways(DWORD dwWorldID, const std::string& strCodeName)
{
    CGObjStruct* pStruct = FindStructByCodeName(dwWorldID, strCodeName);
    if (pStruct)
        pStruct->DetachCustomTeleportCapability();
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CPublicInstance

// sub_605640 (chunk 94)
CPublicInstance::CPublicInstance()
    : m_pWorld(NULL),
      m_pLayer(NULL),
      m_w34(1),
      m_w36(1)
{
}

// 0x605730 (chunk 94): the members only (the map's sub_6056E0, then the string).
CPublicInstance::~CPublicInstance()
{
}

// sub_6057B0: the key string is built twice (the find, then the pair of the insert).
BOOL CPublicInstance::LinkFloor6(CPublicInstance* pTo)
{
    if (m_mapLink.find(std::string("Chins_Floor6")) != m_mapLink.end())
        return BSAssertFail();
    m_mapLink.insert(LinkMap::value_type(std::string("Chins_Floor6"), pTo));
    return FALSE;
}

// sub_6059B0
CPublicInstance* CPublicInstance::FindLinked(std::string strName)
{
    if (strName == "this")
        return this;
    LinkMap::iterator it = m_mapLink.find(strName);
    if (it == m_mapLink.end())
        return NULL;
    return it->second;
}

// ---------------------------------------------------------------------------------------------
// CPublicInstanceWorldMgr

// 0xD1543C: sub_606A40 is its dynamic initializer.
CPublicInstanceWorldMgr g_PublicInstanceWorldMgr;

// sub_606A40: the maps are built after 0xD6A9A8 is set; nothing reads them in between.
CPublicInstanceWorldMgr::CPublicInstanceWorldMgr()
{
}

// sub_606B90 (chunk 94): the binary clears 0xD6A9A8 after the maps; nothing runs in between.
CPublicInstanceWorldMgr::~CPublicInstanceWorldMgr()
{
}

// sub_606C80 (chunk 94)
CPublicInstance* CPublicInstanceWorldMgr::Create(const DWORD* pdwKey)
{
    if (Find(pdwKey))
        Remove(pdwKey);
    CPublicInstance* pInstance = new CPublicInstance;
    if (!pInstance)
        BSAssertFail();
    *(DWORD*)&pInstance->m_w34 = *pdwKey;
    m_mapInstance.insert(InstanceMap::value_type(*pdwKey, pInstance));
    return pInstance;
}

// sub_606C10
CPublicInstance* CPublicInstanceWorldMgr::Find(const DWORD* pdwKey)
{
    InstanceMap::iterator it = m_mapInstance.find(*pdwKey);
    if (it == m_mapInstance.end())
        return NULL;
    if (!it->second)
        BSAssertFail();
    return it->second;
}

// sub_606D30: find (STL_tree_LowerBound_3), then the erase of that iterator.
void CPublicInstanceWorldMgr::Remove(const DWORD* pdwKey)
{
    CPublicInstance* pInstance = Find(pdwKey);
    if (!pInstance)
        return;
    m_mapInstance.erase(m_mapInstance.find(*pdwKey));
    delete pInstance;
}

// sub_606D80
CPublicInstance* CPublicInstanceWorldMgr::BindWorldLayer(WORD wWorldID, WORD wLayerID)
{
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwKey = MAKELONG(wWorldID, wLayerID);
    CPublicInstance* pInstance = Find(&dwKey);
    if (pInstance && m_mapBoundLayer.find(wWorldID) == m_mapBoundLayer.end())
    {
        m_mapBoundLayer.insert(BoundLayerMap::value_type(wWorldID, wLayerID));
        return pInstance;
    }
    BSAssertFail();
    return NULL;
}

// sub_606E70
BOOL CPublicInstanceWorldMgr::GetBoundLayer(WORD wWorldID, WORD* pwLayer)
{
    BoundLayerMap::iterator it = m_mapBoundLayer.find(wWorldID);
    if (it == m_mapBoundLayer.end())
    {
        BSAssertFail();
        return FALSE;
    }
    *pwLayer = it->second;
    return TRUE;
}

// sub_606E30: the out WORD starts at 0.
BOOL CPublicInstanceWorldMgr::CheckBoundLayer(WORD wWorldID, WORD wLayerID)
{
    WORD wLayer = 0;
    BOOL bResult = GetBoundLayer(wWorldID, &wLayer);
    if (bResult == TRUE && wLayer == wLayerID)
        return bResult;
    BSAssertFail();
    return FALSE;
}

// sub_606EE0: the erase is the template's erase(key) (sub_6074B0).
int CPublicInstanceWorldMgr::UnbindWorldLayer(WORD wWorldID, WORD wLayerID)
{
    if (CheckBoundLayer(wWorldID, wLayerID) == TRUE)
        return (int)m_mapBoundLayer.erase(wWorldID);
    return BSAssertFail();
}
