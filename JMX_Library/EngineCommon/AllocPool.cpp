#include "EngineCommon/AllocPool.h"

#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"

// An item starts with two pointers, the header of an instance (CInstPool::Item) has a mark between
// them.
enum
{
    POOL_ITEM_HEADER = 2 * sizeof(DWORD_PTR),
    POOL_INST_HEADER = 3 * sizeof(DWORD_PTR)
};

#ifdef SRO_CLIENT
static const char s_szIMemoryFile[] = "d:\\vss-od\\jmx_library\\enginecommon\\IMemory.h";
// The client breaks with "int 3" after every refused assert.
#define IMEMORY_DEBUGBREAK() __debugbreak()
#else
static const char s_szIMemoryFile[] = "d:\\work2005\\source\\jmx_library\\enginecommon\\IMemory.h";
#define IMEMORY_DEBUGBREAK() DebugBreak()
#endif

// The assert lines of the two IMemory.h versions.
#ifdef SRO_CLIENT
enum
{
    LINE_TYPENAME = 246, LINE_GUARD = 365, LINE_FREED = 469, LINE_WRONGPOOL = 479,
    LINE_NOTINPOOL = 484, LINE_INST_FREED = 811, LINE_INST_WRONGPOOL = 821,
    LINE_INST_NOTINPOOL = 826
};
#else
enum
{
    LINE_TYPENAME = 244, LINE_GUARD = 357, LINE_FREED = 451, LINE_WRONGPOOL = 461,
    LINE_NOTINPOOL = 466, LINE_INST_FREED = 783, LINE_INST_WRONGPOOL = 793,
    LINE_INST_NOTINPOOL = 798
};
#endif

// The guard bytes behind an object in debug mode (0xADD840, client 0xE15F60).
static const BYTE s_abGuard[16] =
{
    0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE,
    0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE
};

// The assert texts are CP949 (Korean), kept byte for byte (the same in both binaries).
// "Memory overwritten(%s:0x%08X)"
static const char s_szGuardBroken[] =
    "\xB8\xDE\xB8\xF0\xB8\xAE\xB8\xA6 \xB9\xB6\xB0\xBA\xB4\xD9(%s:0x%08X)";
// "Pointer already freed.(%s:0x%08X)\n%s"
static const char s_szAlreadyFreed[] =
    "\xC0\xCC\xB9\xCC \xC7\xD8\xC1\xA6\xB5\xC8 \xC6\xF7\xC0\xCE\xC5\xCD \xC0\xCC\xB4\xD9."
    "(%s:0x%08X)\n%s";
// "Memory overwritten(%s:<flag>.. != <pm>..) near(<arg>.. != <near>..) Header(..) \n%s"
static const char s_szWrongPool[] =
    "\xB8\xDE\xB8\xF0\xB8\xAE \xB9\xB6\xB0\xBA\xB4\xD9(%s:<flag>0x%08X != <pm>0x%08X) "
    "\xB1\xD9\xBB\xE7(<arg>0x%08X != <near>0x%08X) Header(0x%08X) \n%s";
// "Pointer not found in this pool(%s:<flag>.. != <pm>..) near(..) Header(..) \n%s"
static const char s_szNotInPool[] =
    "\xC7\xF6\xC0\xE7 \xC7\xAE\xBF\xA1\xBC\xAD \xC3\xA3\xC0\xBB\xBC\xF6 \xBE\xF8\xB4\xC2 "
    "\xC6\xF7\xC0\xCE\xC5\xCD(%s:<flag>0x%08X != <pm>0x%08X) "
    "\xB1\xD9\xBB\xE7(<arg>0x%08X != <near>0x%08X) Header(0x%08X) \n%s";

#ifdef SRO_CLIENT
// 0x43BE40. As the server's, plus the 16-byte stride; nFlag is not read.
CAllocPool::CAllocPool(unsigned __int64 qwTypeName, int nObjSize, int nGrow, int nFlag,
                       BOOL bAlign16)
#else
// sub_9B26E0. The type name is stored with its most significant byte first ("NVM001" for
// 0x4E564D3030310000), then a terminator at +30.
CAllocPool::CAllocPool(unsigned __int64 qwTypeName, int nObjSize, int nGrow)
#endif
{
    m_dw04 = 0;
    m_dw08 = 0;
    m_nAlloc = 0;
    m_dw10 = 0;
    m_nObjSize = 0;
    m_nStride = 0;
    m_nGrow = 0;
    m_nObjOffset = 0;
    m_nObjSize2 = 0;
    m_pLastBlock = NULL;
    m_pFirstBlock = NULL;
    m_nBlock = 0;
    m_pFreeTail = NULL;
    m_pFreeHead = NULL;
    m_nFree = 0;
    for (int i = 0; i < 8; ++i)
        m_chTypeName[i] = (char)(BYTE)(qwTypeName >> (56 - 8 * i));
    m_chTypeName[8] = 0;
    if (!m_chTypeName[0] && !BSAssertDialog(LINE_TYPENAME, s_szIMemoryFile, "m_chTypeName[0]"))
        IMEMORY_DEBUGBREAK();
#ifdef SRO_CLIENT
    m_bDebug = FALSE;
    m_nAlloc = 0;
    m_nObjSize = nObjSize;
    m_nStride = nObjSize + POOL_ITEM_HEADER;
    if (bAlign16)
        m_nStride = (nObjSize + 23) & 0xFFFFFFF0;
    m_nObjSize2 = nObjSize;
    m_nObjOffset = 0;
    m_nGrow = nGrow;
#else
    m_nObjSize = nObjSize;
    m_nObjSize2 = nObjSize;
    m_bDebug = FALSE;
    m_nAlloc = 0;
    m_nStride = nObjSize + POOL_ITEM_HEADER;
    m_nObjOffset = 0;
    m_nGrow = nGrow;
#endif
}

// The destructor of CAllocPool and the end of every typed pool's (0x9ACAA0, 0x9ACB70 ...;
// scalar deleting destructor 0x9B26B0; client 0x43BE00 / 0x43BE10): FreeAll.
CAllocPool::~CAllocPool()
{
#ifdef SRO_CLIENT
    FreeAll(TRUE);
#else
    FreeAll();
#endif
}

void* CAllocPool::Alloc()
{
    DWORD_PTR* pItem = m_pFreeHead;
    if (pItem)
    {
        DWORD_PTR dwNext = pItem[0];
        m_pFreeHead = (DWORD_PTR*)dwNext;
        if (!dwNext)
            m_pFreeTail = (DWORD_PTR*)dwNext;
        --m_nFree;
    }
    else
    {
        Grow();
        pItem = m_pFreeHead;
        if (pItem)
        {
            DWORD_PTR dwNext = pItem[0];
            m_pFreeHead = (DWORD_PTR*)dwNext;
            if (!dwNext)
                m_pFreeTail = (DWORD_PTR*)dwNext;
            --m_nFree;
        }
    }
    ++m_nAlloc;
    pItem[1] = (DWORD_PTR)this;
    pItem[0] = 0;
    void* pObj = pItem + 2;
    if (m_bDebug)
        CheckGuard(pObj);
    return pObj;
}

void CAllocPool::Grow()
{
    int nCount = m_nGrow;
    if (nCount == -1)
    {
        if (m_nBlock)
            nCount = m_nBlock > 10 ? 100 : 50;
        else
            nCount = 1;
    }
    DWORD_PTR dwBlock = (DWORD_PTR)malloc(nCount * m_nStride + 48);
    DWORD_PTR* pBlock = (DWORD_PTR*)dwBlock;
    pBlock[1] = nCount;
    pBlock[2] = dwBlock - (dwBlock & ~(DWORD_PTR)15) + 8;
    ++m_nBlock;
    pBlock[0] = 0;
    if (m_pFirstBlock)
        *m_pLastBlock = dwBlock;
    else
        m_pFirstBlock = pBlock;
    m_pLastBlock = pBlock;

    DWORD_PTR* pItem = (DWORD_PTR*)(pBlock[2] + dwBlock + 16);
    for (; nCount > 0; --nCount)
    {
        pItem[1] = 0;
        if (m_bDebug)
            memset((BYTE*)pItem + m_nObjSize + POOL_ITEM_HEADER, 0xCE, 16);
        ++m_nFree;
        pItem[0] = 0;
        if (m_pFreeHead)
            *m_pFreeTail = (DWORD_PTR)pItem;
        else
            m_pFreeHead = pItem;
        m_pFreeTail = pItem;
        pItem = (DWORD_PTR*)((BYTE*)pItem + m_nStride);
    }
}

void CAllocPool::CheckGuard(void* pObj)
{
    if (m_bDebug && memcmp((BYTE*)pObj + m_nObjSize, s_abGuard, 16)
        && !BSAssertDialog(LINE_GUARD, s_szIMemoryFile, s_szGuardBroken, m_chTypeName, pObj))
    {
        IMEMORY_DEBUGBREAK();
    }
}

BYTE* CAllocPool::FindItem(const BYTE* pAddr, DWORD_PTR** ppBlock)
{
    DWORD_PTR* pNext = m_pFirstBlock;
    *ppBlock = NULL;
    if (!pNext)
        return 0;
    DWORD_PTR* pBlock;
    DWORD_PTR nCount;
    for (;;)
    {
        pBlock = pNext;
        bool bAbove = (DWORD_PTR)pBlock <= (DWORD_PTR)pAddr;
        pNext = (DWORD_PTR*)pBlock[0];
        nCount = (DWORD)pBlock[1];
        if (bAbove && (DWORD_PTR)pAddr < (DWORD_PTR)pBlock + nCount * m_nStride + 48)
            break;
        if (!pNext)
            return 0;
    }
    *ppBlock = pBlock;
    DWORD_PTR dwItem = (DWORD_PTR)pBlock + pBlock[2] + 16;
    if ((int)nCount <= 0)
        return 0;
    for (int i = 0;;)
    {
        BYTE* pObj = (BYTE*)(m_nObjOffset + dwItem + POOL_ITEM_HEADER);
        if (dwItem <= (DWORD_PTR)pAddr && (DWORD_PTR)pAddr < m_nStride + dwItem)
            return pObj;
        ++i;
        dwItem += m_nStride;
        if (i >= (int)nCount)
            return 0;
    }
}

// The dumps of the client pass 16 bytes per line (the server's dump has the 16 built in).
#ifdef SRO_CLIENT
#define IMEMORY_DUMP(out, cch, header, data, count) \
    DumpMemory(out, cch, header, data, count, 16)
#else
#define IMEMORY_DUMP(out, cch, header, data, count) DumpMemory(out, cch, header, data, count)
#endif

void CAllocPool::CheckFree(void* pObj)
{
    DWORD_PTR* pItem = (DWORD_PTR*)pObj - 2;
    CAllocPool* pOwner = (CAllocPool*)pItem[1];
    if (pOwner != this)
    {
        char szDump[200];
        if (pOwner)
        {
            DWORD_PTR* pBlock;
            BYTE* pNear = FindItem((const BYTE*)pItem, &pBlock);
            if (pNear)
            {
                IMEMORY_DUMP(szDump, 200, "original memory dump\n", pNear, m_nObjSize);
                if (!BSAssertDialog(LINE_WRONGPOOL, s_szIMemoryFile, s_szWrongPool, m_chTypeName,
                                    pItem[1], this, pObj, pNear, pBlock, szDump))
                {
                    __debugbreak();
                }
            }
            else
            {
                IMEMORY_DUMP(szDump, 200, "arg buff memory dump\n", (const BYTE*)pObj,
                             m_nObjSize);
                if (!BSAssertDialog(LINE_NOTINPOOL, s_szIMemoryFile, s_szNotInPool, m_chTypeName,
                                    pItem[1], this, pObj, 0, pBlock, szDump))
                {
                    __debugbreak();
                }
            }
        }
        else
        {
            IMEMORY_DUMP(szDump, 200, "memory dump\n", (const BYTE*)pObj, m_nObjSize);
            if (!BSAssertDialog(LINE_FREED, s_szIMemoryFile, s_szAlreadyFreed, m_chTypeName, pObj,
                                szDump))
            {
                IMEMORY_DEBUGBREAK();
            }
        }
    }
    if (m_bDebug)
        CheckGuard(pObj);
}

// The texts of CInstPool<..>::Free (0xB43138 / 0xB43190, client 0xE160B0 / 0xE16108): as above
// without the "<flag>" part.
// "Memory overwritten(%s:<pm>..) near(<arg>.. != <near>..) Header(..) \n%s"
static const char s_szInstWrongPool[] =
    "\xB8\xDE\xB8\xF0\xB8\xAE \xB9\xB6\xB0\xBA\xB4\xD9(%s:<pm>0x%08X) "
    "\xB1\xD9\xBB\xE7(<arg>0x%08X != <near>0x%08X) Header(0x%08X) \n%s";
// "Pointer not found in this pool(%s:<pm>..) near(..) Header(..) \n%s"
static const char s_szInstNotInPool[] =
    "\xC7\xF6\xC0\xE7 \xC7\xAE\xBF\xA1\xBC\xAD \xC3\xA3\xC0\xBB\xBC\xF6 \xBE\xF8\xB4\xC2 "
    "\xC6\xF7\xC0\xCE\xC5\xCD(%s:<pm>0x%08X) "
    "\xB1\xD9\xBB\xE7(<arg>0x%08X != <near>0x%08X) Header(0x%08X) \n%s";

// Inline in CInstPool<..>::Free (0x98E9A0; client 0x4163C0). The item (12-byte header) is
// searched in the blocks. The client does not break after a refused assert here.
void CAllocPool::ReportBadInstanceFree(void* pObj, int nObjSize)
{
    BYTE* pItem = (BYTE*)pObj - POOL_INST_HEADER;
    char szDump[200];
    BOOL bOk;
    if (pItem[sizeof(void*)] == 0)
    {
        IMEMORY_DUMP(szDump, 200, "memory dump\n", (const BYTE*)pObj, nObjSize);
        bOk = BSAssertDialog(LINE_INST_FREED, s_szIMemoryFile, s_szAlreadyFreed, m_chTypeName,
                             pObj, szDump);
    }
    else
    {
        DWORD_PTR* pBlock;
        BYTE* pNear = FindItem(pItem, &pBlock);
        if (pNear)
        {
            IMEMORY_DUMP(szDump, 200, "original memory dump\n", pNear, nObjSize);
            bOk = BSAssertDialog(LINE_INST_WRONGPOOL, s_szIMemoryFile, s_szInstWrongPool,
                                 m_chTypeName, this, pObj, pNear, pBlock, szDump);
        }
        else
        {
            IMEMORY_DUMP(szDump, 200, "arg buff memory dump\n", (const BYTE*)pObj, nObjSize);
            bOk = BSAssertDialog(LINE_INST_NOTINPOOL, s_szIMemoryFile, s_szInstNotInPool,
                                 m_chTypeName, this, pObj, 0, pBlock, szDump);
        }
    }
#ifndef SRO_CLIENT
    if (!bOk)
        DebugBreak();
#else
    (void)bOk;
#endif
}

#ifdef SRO_CLIENT
void CAllocPool::FreeAll(BOOL bArg)
#else
void CAllocPool::FreeAll()
#endif
{
    DWORD_PTR* pBlock = m_pFirstBlock;
    while (pBlock)
    {
        DWORD_PTR* pFree = pBlock;
        pBlock = (DWORD_PTR*)pBlock[0];
        free(pFree);
    }
    m_pLastBlock = NULL;
    m_pFirstBlock = NULL;
    m_nBlock = 0;
    m_pFreeTail = NULL;
    m_pFreeHead = NULL;
    m_nFree = 0;
    m_nAlloc = 0;
    m_dw08 = 0;
}

void CAllocPool::PushFree(void* pObj)
{
    *(DWORD*)pObj = 0xFEEEFEEE;
    DWORD_PTR* pItem = (DWORD_PTR*)pObj - 2;
    pItem[1] = 0;
    ++m_nFree;
    pItem[0] = 0;
    if (m_pFreeHead)
        *m_pFreeTail = (DWORD_PTR)pItem;
    else
        m_pFreeHead = pItem;
    m_pFreeTail = pItem;
    if (--m_nAlloc == 0)
#ifdef SRO_CLIENT
        FreeAll(FALSE);
#else
        FreeAll();
#endif
}

// Inline in sub_9AE300 (CInstPool<..>::~CInstPool): PushFree without the poisoning. The
// client's CAllocPoolAlign16<..>::Free (0xBBEAC0) is CheckFree and this.
void CAllocPool::ReleaseItem(void* pObj)
{
    DWORD_PTR* pItem = (DWORD_PTR*)pObj - 2;
    pItem[1] = 0;
    ++m_nFree;
    pItem[0] = 0;
    if (m_pFreeHead)
        *m_pFreeTail = (DWORD_PTR)pItem;
    else
        m_pFreeHead = pItem;
    m_pFreeTail = pItem;
    if (--m_nAlloc == 0)
#ifdef SRO_CLIENT
        FreeAll(FALSE);
#else
        FreeAll();
#endif
}

#ifdef SRO_CLIENT
// 0x4258B0. The CRT's secure string functions instead of the server's strsafe ones; a header
// that does not fit leaves an empty text.
void CAllocPool::DumpMemory(char* pszOut, size_t cchOut, const char* pszHeader,
                            const BYTE* pData, int nCount, int nPerLine)
{
    if (cchOut < 2 || cchOut >= STRSAFE_MAX_CCH)
        return;
    if (pszHeader)
    {
        if (strlen(pszHeader) + 1 > cchOut)
        {
            *pszOut = 0;
            return;
        }
        strcpy_s(pszOut, cchOut, pszHeader);
    }
    else
    {
        *pszOut = 0;
    }
    for (int i = 0; i < nCount; ++i)
    {
        char szByte[128];
        sprintf_s(szByte, 0x80, " %02X", pData[i]);
        if (nPerLine && i % nPerLine == nPerLine - 1)
            strcat_s(szByte, 0x80, "\n");
        if (strlen(pszOut) + strlen(szByte) + 1 > cchOut)
            break;
        strcat_s(pszOut, cchOut, szByte);
    }
}
#else
void CAllocPool::DumpMemory(char* pszOut, size_t cchOut, const char* pszHeader,
                            const BYTE* pData, int nCount)
{
    if (cchOut >= STRSAFE_MAX_CCH)
        return;
    if (pszHeader)
    {
        if (strlen(pszHeader) + 1 > cchOut)
        {
            *pszOut = 0;
            return;
        }
        StringCchCopyA(pszOut, cchOut, pszHeader);
    }
    else
    {
        *pszOut = 0;
    }
    for (int i = 0; i < nCount; ++i)
    {
        char szByte[128];
        sprintf_s(szByte, 0x80, " %02X", pData[i]);
        if (i % 16 == 15)
            StringCchCatA(szByte, 0x80, "\n");
        if (strlen(szByte) + strlen(pszOut) + 1 > cchOut)
            break;
        StringCchCatA(pszOut, cchOut, szByte);
    }
}
#endif
