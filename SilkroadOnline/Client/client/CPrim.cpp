#include "CPrim.h"
#include "GFXFileManager/JArchiveFm.h"   // real CJArchiveFm (Write/Refill); pulls in IFileManager
#include "EngineCommon/AllocPool.h"      // real CAllocPool (CheckFree/FreeAll)
#include "EngineCommon/MemPool.h"        // CMemPool: the per-format node pools
#include "CPrimMtrl.h"
#include "CPrimBone.h"
#include "CPrimDummy.h"
#include "ResourceMgr.h"                     // ExtractFileName / ExtractDirectory (0xBEAFD0 / 0xBEB090)

// Per-format child-node pools (globals at 0x1113208 / 0x1113260 / 0x11132B8). Only their addresses
// are taken; the layout accessed is the AllocPool view below.
// (static initialisers 0xD79180 / 0xD791D0 / 0xD79210)
CMemPool<0x5330303033380000ui64, CPrimMtrl,  1000, 1> g_PrimNodePool0;   // 0x1113208 "S00038"
CMemPool<0x5330303033390000ui64, CPrimBone,  1000, 1> g_PrimNodePool1;   // 0x1113260 "S00039"
CMemPool<0x5330303034300000ui64, CPrimDummy, 1000, 1> g_PrimNodePool2;   // 0x11132B8 "S00040"

extern "C" size_t __cdecl _mbstrlen(const char* s);   // 0xCC8378

namespace {

// Reproduce the original's in-word signature byte-swap exactly (bit-for-bit).
inline DWORD SwapSignature(DWORD x)
{
    return (((x << 16) | (x & 0xFF00)) << 8) | (((x >> 16) | (x & 0xFF0000)) >> 8);
}

// Shared body of the three identical node-return copies (0xBC5BE0 / 0xBC5CE0 / 0xBC5DE0). The per-format
// node pools are real CAllocPool instances (m_nAlloc +0x0C, m_pFreeHead +0x44, m_pFreeTail +0x48,
// m_nFree +0x4C): this is the inlined tail of CAllocPool::PushFree (poison + relink + FreeAll at zero).
int* ReleaseNodeToPool(void* pPool, void*** pNode)
{
    CAllocPool* pool = (CAllocPool*)pPool;

    pool->CheckFree(pNode);                             // validate the block against the pool

    typedef void (__thiscall* FnNodeDtor)(void*, int);
    ((FnNodeDtor)(**pNode))(pNode, 0);                  // node's non-deleting destructor (flags 0)

    pool->PushFree(pNode);
    return NULL;                                        // (the original left the item or FreeAll's eax; callers ignore it)
}

} // namespace

// ------------------------------------------------------------------------------------------------
// Lifecycle
// ------------------------------------------------------------------------------------------------

// 0xBC6A00
CPrim::CPrim()
{
    // vptr installed by the compiler. m_name and m_elements default-construct empty (their proxy words
    // at +0x0C / +0x28 are left untouched, as the original). Only the two scalars remain to set.
    m_formatType = 0xFFFF;
    m_nRefCount = 0;
}

// 0xBC63F0 (scalar deleting destructor thunk 0xBC64A0)
CPrim::~CPrim()
{
    // The vftable reinstall at entry and the trailing IPrim-vptr store are the compiler-emitted base
    // destructor sequence. EAX in the original is the last sized-deallocator residue; a direct destructor
    // call discards it (the scalar deleting thunk sets EAX = this), so it is not reproduced. ClearElements
    // releases every child handle; m_elements' and m_name's heap buffers are then freed by their implicit
    // destructors (m_elements before m_name, reverse member order), matching the original's free order.
    ClearElements();
}

// ------------------------------------------------------------------------------------------------
// Virtuals
// ------------------------------------------------------------------------------------------------

// 0xBC65A0 (vtable slot 1)
int CPrim::OnQueryName(void* pNarrowString, int /*a2*/)
{
    // The asm is `m_name.assign(*pName, 0, npos)` (0x425BF0): ECX = this+0xC (&m_name) is the
    // destination and the argument is the source name.
    m_name.assign(*static_cast<const LString*>(pNarrowString), 0, LString::npos);
    return 1;
}

// 0xBC6320 (vtable slot 2)
void CPrim::ClearElements()
{
    for (LVector<int>::Type::iterator it = m_elements.begin(); it != m_elements.end(); ++it)
        ReleaseElement(*it);
    // The original then runs an erase of [first,last) whose move count is 0; it only collapses the live
    // range to the front (capacity kept) - i.e. clear().
    m_elements.clear();
}

// 0xBC64C0 (vtable slot 3)
int CPrim::WriteToArchive(CJArchiveFm* pAr, int /*nFlags*/)
{
    // Write the name's mbcs length (4 bytes) followed by its bytes. The original first materializes a
    // throwaway std::string copy of the name via GetName()+assign; that copy is behaviourally inert, so
    // it is dropped and the name is read in place.
    const char* name = m_name.c_str();
    size_t length = _mbstrlen(name);
    CJArchiveFm* ar = pAr;
    ar->Write((const char*)&length, 4);
    ar->Write(name, (UINT)length);
    return 1;
}

// 0xBC4A80 (vtable slot 4)
int CPrim::ReadFromArchive(CJArchiveFm* /*pAr*/, BOOL /*bKeepData*/)
{
    return 1;
}

// ------------------------------------------------------------------------------------------------
// Header verification
// ------------------------------------------------------------------------------------------------

// 0xBC5690
bool CPrim::CheckFileSignature(void* pLoader)
{
    CJArchiveFm* ldr = static_cast<CJArchiveFm*>(pLoader);

    char path[1024];
    void** readerObj  = reinterpret_cast<void**>(ldr->m_pFileManager);
    void** readerVtbl = (void**)readerObj[0];
    typedef void (__thiscall* FnGetPath)(void*, void*, char*, int);
    typedef int  (__thiscall* FnRemaining)(void*, void*, int);
    ((FnGetPath)readerVtbl[34])(readerObj, ldr->m_hFile, path, 1024);          // reader vtable +0x88
    if ((unsigned int)((FnRemaining)readerVtbl[35])(readerObj, ldr->m_hFile, 0) < 0xC)
        return false;                                                          // fewer than 12 header bytes

    if (ldr->m_pCur + 12 > ldr->m_pEnd)
        ldr->Refill((UINT)(ldr->m_pCur + 12 - ldr->m_pEnd));

    const int* src = reinterpret_cast<const int*>(ldr->m_pCur);
    DWORD signature = (DWORD)src[1];
    DWORD version   = (DWORD)src[2];
    ldr->m_pCur += 12;

    DWORD wantSignature, wantVersion;
    switch (m_formatType & 0xFFFF)
    {
    case 0: wantSignature = 0x424D5420; wantVersion = 0x30313032; break;
    case 1: wantSignature = 0x424D5320; wantVersion = 0x30313130; break;
    case 2: wantSignature = 0x42534B20; wantVersion = 0x30313031; break;
    case 3: wantSignature = 0x42414E20; wantVersion = 0x30313032; break;
    default:
        return true;   // base 0xFFFF: no format bound, always accepts
    }

    // BUG(CL-PRIM-VER): on a signature or version mismatch the original pops a BSAssertDialog and
    // __debugbreak per format (objengine\Prim.cpp lines 191/207/217/227/237/248), and the version path
    // first calls ReadBigEndianField(header). In retail those dialogs are suppressed; the net result is
    // the pass/fail returned here, so the assert side effects are not reproduced.
    return SwapSignature(signature) == wantSignature
        && SwapSignature(version)   == wantVersion;
}

// ------------------------------------------------------------------------------------------------
// Free dispatch helpers (Prim.obj, index owner = CPrim)
// ------------------------------------------------------------------------------------------------

// 0xBC60E0
int CPrim::ReleaseElement(int hElement)
{
    void* node = (void*)hElement;
    // 0xBC4990: the node's format word (the low word of CSubPrim::m_field04).
    int format = static_cast<short>(reinterpret_cast<CSubPrim*>(node)->m_field04);
    switch (format)
    {
    case 0: return (int)ReturnToNodePool0(&g_PrimNodePool0, (void***)node);
    case 1: return (int)ReturnToNodePool1(&g_PrimNodePool1, (void***)node);
    case 2: return (int)ReturnToNodePool2(&g_PrimNodePool2, (void***)node);
    default:
        if (node)
        {
            typedef int (__thiscall* FnDeletingDtor)(void*, int);
            return ((FnDeletingDtor)(*(void***)node)[0])(node, 1);   // virtual scalar-deleting destructor
        }
        return format - 2;   // residue of the original's (type-1-1) fallthrough
    }
}

// 0xBC5650
int CPrim::CreatePrimByFormat(int format, int /*nOwner*/)
{
    switch ((short)format)
    {
    // 0xBC52B0 / 0xBC5320 / 0xBC5390: a constructed node from the format's pool (NULL when the pool
    // has none); nOwner is not read.
    case 0: return reinterpret_cast<int>(g_PrimNodePool0.New());
    case 1: return reinterpret_cast<int>(g_PrimNodePool1.New());
    case 2: return reinterpret_cast<int>(g_PrimNodePool2.New());
    default: return 0;
    }
}

// 0xBC5BE0 / 0xBC5CE0 / 0xBC5DE0
int* CPrim::ReturnToNodePool0(void* pPool, void*** pNode) { return ReleaseNodeToPool(pPool, pNode); }
int* CPrim::ReturnToNodePool1(void* pPool, void*** pNode) { return ReleaseNodeToPool(pPool, pNode); }
int* CPrim::ReturnToNodePool2(void* pPool, void*** pNode) { return ReleaseNodeToPool(pPool, pNode); }

// 0x446D50
int CPrim::ReadBigEndianField(int pHeader)
{
    // Byte-level big-endian decode of the 32-bit field at +0x08 (byte arithmetic is inherent here).
    unsigned int  w   = *(const unsigned int*)(pHeader + 8);
    unsigned char b9  = *(const unsigned char*)(pHeader + 9);
    unsigned char b10 = *(const unsigned char*)(pHeader + 10);
    return (int)((w >> 24) | ((b10 | (((w << 8) | b9) << 8)) << 8));
}

// 0xBC4A40
void CPrim::GetFileName(LString& strOut) const
{
    ExtractFileName(m_name, strOut);
}

// 0xBC4A60
void CPrim::GetDirectory(LString& strOut) const
{
    ExtractDirectory(m_name, strOut);
}
