#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string>
#include <stdlib.h>                               // _mbstrlen
#include "BSLib/WireCheck.h"                      // (the files are read by both builds, too)
#ifdef SRO_CLIENT
#include "BSLib/PoolStl.h"                      // LString (the client's pooled string)
#endif

#include "GFXFileManager/GFXFileManager.h"      // Skip (IFileManager::Seek)

// JArchiveFm.h: CJArchiveFm (vftable 0xB43420, 1 slot, 0x1028 bytes; jmx_library\enginecommon),
// a file of the file manager read or written through a 4 KB buffer. The callers build it on
// the stack (inline constructor: no file manager, no handle, flags clear, read position 0, end
// of data at the end of the buffer) and IFileManager::OpenArchive opens the file for it.

class CJArchiveFm
{
public:
    CJArchiveFm()
        : m_pFileManager(NULL), m_hFile(INVALID_HANDLE_VALUE), m_bWrite(false),
          m_bOwnHandle(false), m_pCur(NULL), m_pEnd(m_abBuffer + sizeof(m_abBuffer))
    {
    }
    // sub_9974F0 (deleting CJArchiveFm::scalar_deleting_dtor 0x997530, chunk 123): Flush; an
    // own handle is flushed again and closed.
    virtual ~CJArchiveFm();                                                     // 0

    // sub_997380 (archive in esi): writing, the buffered bytes go to the file; reading, the
    // file position moves back over the unread buffered bytes.
    void Flush();
    // sub_9973E0 (archive in esi): nSize bytes into pDst - the buffered ones, whole 4 KB pages
    // straight from the file, then the rest through the refilled buffer; the bytes read.
    UINT Read(char* pDst, UINT nSize);
    // sub_99DD30 (archive in esi): reading, when the read position is past the start of the
    // buffer, the unread bytes move to the start and the rest of the buffer is filled from the
    // file until a read returns nothing, the buffer is full or nMissing bytes are buffered.
    // eax: the new end of data, or the old read position when nothing moved.
    BYTE* Refill(UINT nMissing);
    // sub_9A74F0 (size in eax, archive in ecx; the COMDAT copy in the RTNavEdgeGlobal.obj range):
    // nSize bytes from pSrc into the buffer; what does not fit is flushed, whole 4 KB pages go
    // straight to the file (abort() when the file manager writes fewer) and the rest into the
    // buffer. eax: memcpy's destination (void here).
    void Write(const char* pSrc, UINT_PTR nSize);
    // sub_99ED70 (archive in eax): a DWORD length, then that many bytes skipped: in the buffer
    // when reading and they are all buffered, else Flush and a seek from the current position
    // (slot 38 of the file manager). The new read position or the seek's result.
    DWORD SkipBlock();
    // sub_99EDD0 (string in eax, archive in ecx): a DWORD length, the string resized to it (grown
    // with 0 characters) and the characters read into it. Returns the archive.
    CJArchiveFm& ReadString(std::string& str);
#ifdef SRO_CLIENT
    // sro_client 0x43C250: ReadString into the client's pooled string (the same steps: a DWORD
    // length, the string resized with 0 characters, the characters read into it).
    CJArchiveFm& ReadString(LString& str)
    {
        UINT nSize;
        ReadValue(nSize);
        str.resize(nSize, '\0');
        if (nSize)
            Read(&str[0], nSize);
        return *this;
    }
    // The inline string save of the objengine savers (SndTrack::Save, ModDataSound::Serialize; no repo
    // name in the binary): a DWORD length (_mbstrlen of the characters), then that many bytes.
    void WriteString(const LString& str)
    {
        int nLength = (int)::_mbstrlen(str.c_str());
        WriteValue(nLength);
        Write(str.c_str(), (UINT)nLength);
    }
#endif
    // The inline reads of the loaders (name ours): refill when fewer than sizeof(T) bytes are
    // buffered, then copy the value and move on. Returns the archive: the client's out-of-line
    // COMDAT copies return it in eax (sro_client 0x410F50 for a DWORD, objengine callers; 0x43CE60
    // for the 12-byte file signature, CMapLoader 0x429780); the server callers ignore it.
    template <class T>
    CJArchiveFm& ReadValue(T& value)
    {
        BS_WIRE_TYPE(T);
        if (m_pCur + sizeof(T) > m_pEnd)
            Refill((UINT)(m_pCur - m_pEnd + sizeof(T)));
        value = *reinterpret_cast<const T*>(m_pCur);
        m_pCur += sizeof(T);
        return *this;
    }
    // The inline writes of the savers (rewrite helper; CRTNavMeshObj::Save): Flush when fewer
    // than sizeof(T) bytes are free in the buffer (with no file the value still goes behind the
    // buffer end, as in the binary), then the value.
    template <class T>
    void WriteValue(const T& value)
    {
        BS_WIRE_TYPE(T);
        if (m_pCur + sizeof(T) > m_pEnd)
            Flush();
        *reinterpret_cast<T*>(m_pCur) = value;
        m_pCur += sizeof(T);
    }
    // The inline skip of the loaders (CMapLoader::FindNvmObject, _SDunBlock::Load; out-of-line
    // COMDAT copy in sro_client 0x43CE10, called by CTga::LoadFromArchive): inside the buffer
    // only the read position moves; otherwise (or when writing) the buffer is flushed and the
    // file position moves. Returns the new read position (as a number) or the seek's result;
    // the server callers do not read it.
    DWORD Skip(int nSize)
    {
        if (m_bWrite || nSize < 0 || nSize > m_pEnd - m_pCur)
        {
            Flush();
            return m_pFileManager->Seek(m_hFile, nSize, FILE_CURRENT);
        }
        m_pCur += nSize;
        return (DWORD)(DWORD_PTR)m_pCur;
    }
    // sro_client 0x43C440: the buffer flushed, then the file position moved (IFileManager::Seek).
    DWORD Seek(LONG lDistance, DWORD dwMoveMethod)
    {
        Flush();
        return m_pFileManager->Seek(m_hFile, lDistance, dwMoveMethod);
    }

public:
    // GFXFileManager.dll fills +04 / +08 / +14 / +15 / +20 when it opens the file for the archive
    // (OpenArchive 0x1000B84F, CreateWriteArchive 0x100069DB; CW 0x1000CDE6 / 0x1000CE77): the
    // manager, the handle, the write flag ((dwAccess & GENERIC_WRITE) != 0; 1 for
    // CreateWriteArchive), m_bOwnHandle = 1, and m_pCur = m_pEnd (reading: nothing buffered) or
    // m_abBuffer (writing). The offsets below are the ones the DLL writes.
    IFileManager*    m_pFileManager; // +04
    HANDLE              m_hFile;        // +08
    DWORD               m_dwWritten;    // +0C
    DWORD               m_dw10;         // +10
    bool                m_bWrite;       // +14
    bool                m_bOwnHandle;   // +15 close the file in the destructor
    BYTE                m_ab16[0x0A];   // +16
    BYTE*               m_pCur;         // +20
    BYTE*               m_pEnd;         // +24
    BYTE                m_abBuffer[0x1000]; // +28
};

C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_pFileManager) == 0x04);
C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_hFile) == 0x08);
C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_bWrite) == 0x14);
C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_bOwnHandle) == 0x15);
C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_pCur) == 0x20);
C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_pEnd) == 0x24);
C_ASSERT(FIELD_OFFSET(CJArchiveFm, m_abBuffer) == 0x28);
C_ASSERT(sizeof(CJArchiveFm) == 0x1028);
