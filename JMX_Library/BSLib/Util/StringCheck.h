#pragma once

#include <windows.h>

#include "BSLib/StdextHash.h"
#include <list>
#include <string>

#ifdef SRO_CLIENT
#include "BSLib/PoolStl.h"          // the client's containers use the pooled allocator
class IFileManager;                 // GFXFileManager/FileManager.h (the client's filter file reader)
#endif

// Name filter of the August 2011 library (SR_ShardManager 0x6df010..0x6e1df0): a table of the
// characters allowed in names (the "#allow_id_table" lines of a UTF-16 filter file) and per
// column of the file a list of forbidden parts and a set of forbidden words. The text is read
// with a small line and token reader (CStringProcess).

// The game client (sro_client) has the same CStringProcess / CStringLineReader / separator set,
// but its copies keep the full parameter lists of the original source (the narrow twin of the
// client's CStringProcessW, gfx/gfxmainframe/StringProcessW.h): bSkipBlanks / pbValid arguments,
// ReadInt64 / ReadFloat / ReadFloatHex, a terminating ReadToken into a pooled LString and the
// separator Add with an include flag (client 0x401060..0x401AE0). The servers' copies are the
// LTCG-specialised forms (constant arguments folded in). Those client members are under
// SRO_CLIENT, the server forms under !SRO_CLIENT; IsBlank / IsDigit / SkipBlanks and the line
// reader are the same code in both (client 0x4012A0 / 0x401370 / 0x4012C0, 0x401B10 / 0x401B80
// / 0x401E10).

// Separator set of CStringProcess::ReadToken (0xD0 bytes).
struct STRING_SEPARATORS
{
#ifdef SRO_CLIENT
    // Client 0x401060 (out-of-line copy, no caller): an empty set.
    STRING_SEPARATORS()
    {
        nCount = 0;
        chLast = 0;
    }

    // Client 0x401070: adds ch with its flag (0: ends a token; otherwise it ends the token and
    // belongs to it). FALSE when the set is full (100) or already holds ch (then chLast = ch).
    bool Add(char ch, BYTE byIncludeFlag)
    {
        int nUsed = nCount;
        if (nUsed >= 100)
            return false;
        for (int i = 0; i < nUsed; ++i)
        {
            if (szChar[i] == ch)
            {
                chLast = ch;
                return false;
            }
        }
        szChar[nUsed] = ch;
        byInclude[nCount++] = byIncludeFlag;
        return true;
    }
#else
    // 0x6e1760 (formerly StringSeparators_Add): adds ch as a separator that ends a token
    // without belonging to it, unless the set is full (100) or has it already (then
    // chLast = ch); FALSE in both cases.
    bool Add(char ch);
#endif

    char    chLast;         // +00 the separator ReadToken stopped at
    char    szChar[100];    // +01
    BYTE    byInclude[100]; // +65 nonzero: the separator ends the token and belongs to it
    int     nCount;         // +CC
};

C_ASSERT(sizeof(STRING_SEPARATORS) == 0xD0);

// A line of text with a read position (vftable 0x79ad94).
class CStringProcess
{
public:
    // Client: ctor 0x411290, dtor 0x4112B0, scalar deleting dtor 0x4112C0 (vftable 0xD87890).
    CStringProcess() : m_pszLine(NULL), m_nPos(0), m_nLen(0) {}                 // 0x6e1810
    virtual ~CStringProcess() {}                                                // 0

    // Steps over blanks (space and 1..0x10); TRUE when it moved.
    bool SkipBlanks();                                                          // 0x6e1880
#ifdef SRO_CLIENT
    // Client 0x401230 (out-of-line copy): steps up to the next ch (and over it with bStepOver).
    // FALSE at the end or at a terminator; the position then stays there.
    bool SkipTo(char ch, bool bStepOver)
    {
        int nLen = m_nLen;
        for (;;)
        {
            int nPos = m_nPos;
            if (nPos >= nLen)
                return false;
            char c = m_pszLine[nPos];
            if (!c)
                return false;
            if (c == ch)
            {
                if (bStepOver && nPos < nLen)
                    m_nPos = nPos + 1;
                return true;
            }
            m_nPos = nPos + 1;
        }
    }
    // Client 0x4012F0: a number follows (an optional sign, then a digit); the position is kept.
    bool IsNumberAhead(bool bSkipBlanks);
    // Client 0x4013B0: a decimal or 0x hexadecimal number with an optional sign; 0 when none
    // follows. *pbValid (when not NULL) receives IsNumberAhead.
    int ReadInt(bool* pbValid, bool bSkipBlanks);
    // Client 0x401510: a decimal 64-bit number with an optional sign (no hexadecimal).
    __int64 ReadInt64(bool* pbValid, bool bSkipBlanks);
    // Client 0x401650: a real number follows (an optional sign, then a digit); position kept.
    bool IsRealAhead(bool bSkipBlanks);
    // No own body in the client: inlined into ReadFloat 0x4016D0. <int>[.<digits>[E<int>]];
    // -1.0 when no number follows (*pbValid untouched).
    double ReadDouble(bool* pbValid, bool bSkipBlanks);
    // Client 0x4016D0
    float ReadFloat(bool* pbValid, bool bSkipBlanks);
    // Client 0x401820 (no caller): the 4 bytes of a float from 8 upper-case hex digits (first
    // byte first); *pbValid FALSE when fewer than 8 digits follow.
    float ReadFloatHex(bool* pbValid);
    // Client 0x401AE0 (no caller): ReadFloat with blanks skipped; -1.0 when no number follows.
    static float ReadFloatOrMinusOne(CStringProcess* pLine);
    // Client 0x4018D0: the characters up to a separator (or the end) into *pstrToken when not
    // NULL (cleared first); a separator with its include flag ends the token after it. Every
    // separator met becomes pSeparators->chLast. With bTerminate the character after the token
    // is overwritten with 0 and stepped over. Always TRUE.
    BOOL ReadToken(LString* pstrToken, STRING_SEPARATORS* pSeparators, bool bSkipBlanks,
                   bool bTerminate);
    // Client 0x4019B0 (no caller): the next token (separators ' ' and 0) equals psz, ignoring
    // case (_stricmp).
    BOOL ReadTokenEquals(const char* psz);
#else
    // A number follows the blanks (an optional sign, then a digit); the position is kept.
    bool IsNumberAhead();                                                       // 0x6e18b0
    // A decimal or 0x hexadecimal number with an optional sign; 0 when none follows.
    int ReadInt();                                                              // 0x6e1970
    // Characters up to a separator (or the end) into *pstrToken when it is not NULL.
    BOOL ReadToken(std::string* pstrToken, STRING_SEPARATORS* pSeparators);     // 0x6e1ac0
    // Steps over nCount tab-separated columns (inline in CStringCheck::LoadFromFile).
    void SkipColumns(int nCount);
#endif
    // Inline in the navigation data loaders (SR_GameServer RegionManagerBody / MapLoader):
    // steps past the next ch; stops at the end or at a terminator (not stepped over).
    void SkipPast(char ch)
    {
        while (m_nPos < m_nLen)
        {
            char c = m_pszLine[m_nPos];
            if (!c)
                return;
            ++m_nPos;
            if (c == ch)
                return;
        }
    }
    // Inline in SR_GameServer MapLoader: the character at the position (stepped over), 0 at
    // the end.
    char GetData()
    {
        if (m_nPos >= m_nLen)
            return 0;
        return m_pszLine[m_nPos++];
    }

    static bool IsBlank(char ch);                                               // 0x6e1860
    static BOOL IsDigit(char ch, bool bHex);                                    // 0x6e1930

public:
    char*   m_pszLine;      // +04
    int     m_nPos;         // +08
    int     m_nLen;         // +0C
    bool    m_bPositive;    // +10 sign of the last ReadInt
};

C_ASSERT(sizeof(CStringProcess) == 0x14);

// Splits a text buffer into lines in place (no vftable; the name is not known).
class CStringLineReader
{
public:
#ifdef SRO_CLIENT
    // Client 0x4112E0: the two line options come from the caller (the server ctor sets both
    // FALSE: its copy is the LTCG-specialised form).
    CStringLineReader(BOOL bSingleBreaks, BOOL bSkipBlanks);
#else
    CStringLineReader();                                                        // 0x6e17a0
#endif

    // The buffer (nSize characters plus a terminator) is changed while reading.
    void Attach(char* pszText, int nSize);
    // The next line with "//" comments and "/* */" blocks removed; NULL at the end.
    CStringProcess* ReadLine();                                                 // 0x6e1be0
    // The next line with something on it.
    CStringProcess* NextNonEmptyLine();                                         // 0x6e1df0

private:
    char* NextLineEnd(char* psz);                                               // 0x6e1b70

public:
    char*           m_pszText;          // +00
    char*           m_pszCursor;        // +04
    int             m_nSize;            // +08
    int             m_nRemain;          // +0C
    DWORD           m_dw10;             // +10
    CStringProcess  m_Line;             // +14
    bool            m_bEnd;             // +28
    bool            m_bInComment;       // +29 inside "/* */"
    int             m_nLine;            // +2C
    bool            m_bCommentAtStart;  // +30 "//" only before anything else on the line
    BOOL            m_bSingleBreaks;    // +34 a lone CR or LF ends a line, CRLF / LFCR is a tab
    BOOL            m_bSkipBlanks;      // +38 NextNonEmptyLine ignores leading blanks
};

C_ASSERT(FIELD_OFFSET(CStringLineReader, m_Line) == 0x14);
C_ASSERT(FIELD_OFFSET(CStringLineReader, m_bEnd) == 0x28);
C_ASSERT(sizeof(CStringLineReader) == 0x3C);

// Lower-cases A..Z of a multibyte string into *pstrOut, double-byte characters as they are.
void String_ToLowerMbcs(const char* psz, std::string* pstrOut);                // 0x6df010
#ifdef SRO_CLIENT
// Client 0x8C1660 (cdecl): *pstrOut = psz with A..Z lower-cased (the wide twin of the above).
void AssignLowercase(LWString* pstrOut, const wchar_t* psz);
#endif

// The containers of CStringCheck. The game client's copy (sro_client 0x8C2720..0x8C5330,
// vftable 0xDDF324) has the same layout but wide strings in pooled containers: list node 0x24
// (LWString, capacity 7 when empty), hash node 0x28 (pair<const LWString, bool>).
#ifdef SRO_CLIENT
typedef LWString                                StringCheckString;
typedef LList<LWString>::Type                   StringCheckList;
typedef LHashMap<LWString, bool>::Type          StringCheckWordMap;
#else
typedef std::string                             StringCheckString;
typedef std::list<std::string>                  StringCheckList;
typedef stdext::hash_map<std::string, bool>     StringCheckWordMap;
#endif

// CStringCheck (vftable 0x79ad8c).
class CStringCheck
{
public:
    // The words of a name split at spaces.
    class CWordList
    {
    public:
        CWordList() { Clear(); }                                                // 0x6df080 (client 0x8C2720)
        void Clear();                                                           // 0x6df0e0 (client 0x8C1730)

    public:
        int                     m_nCount;       // +0
        StringCheckList         m_listWord;     // +4
    };

#ifdef SRO_CLIENT
    // Client 0x8C46A0: the language column set comes from the caller (the server sets 0).
    explicit CStringCheck(int nLanguage);
#else
    CStringCheck();                                                             // 0x6df100
#endif
    virtual ~CStringCheck();                                                    // 0 0x6df2d0 (client 0x8C47D0, scalar deleting 0x8C5330)

    // Clears the word list, the first two part lists and the first two word sets.
    void Reset();                                                               // 0x6df400 (client 0x8C3C10)
#ifdef SRO_CLIENT
    // Client 0x8C4A10 (CGame::LoadGameData): reads the filter file pszFile of pFileManager
    // (textdata\abusefilter.txt of Media.pk2; a plain file when pFileManager is NULL) into the
    // character table and the part / word lists of the language columns. The same file format as
    // the server's LoadFromFile below, read as UTF-16 with CStringProcessW (no ANSI conversion, no
    // lower-casing); the character table holds UTF-16 code units. FALSE when the file does not open.
    BOOL LoadFromFile(const char* pszFile, IFileManager* pFileManager);
#endif
#ifdef SRO_CLIENT
    // The client's name / text checks: wide strings, A..Z lower-cased first (AssignLowercase),
    // one column of the filter file each (the server checks column 0 only, IsAllowedName below).
    // Client 0x8C0760: no character of psz is outside the allowed character table.
    BOOL AreCharsAllowed(const wchar_t* psz);
    // Client 0x8C3060: the words of psz (split at spaces) into *pList (m_WordList for NULL).
    BOOL ParseWords(const wchar_t* psz, CWordList* pList);
    // Client 0x8C3200 (__stdcall, no object): strName contains one of the parts (case as stored).
    static bool ContainsForbiddenPart(StringCheckList& listPart, const LWString& strName);
    // Client 0x8C38C0: clears m_WordList and splits the text into it.
    CWordList* SetWords(const LWString& strText);
    // Client 0x8C3AE0: one of the words of strName is in mapWord (m_WordList is overwritten).
    bool ContainsForbiddenWord(const LWString& strName, StringCheckWordMap& mapWord);
    // Client 0x8C3CB0: a character name (column 0): allowed characters only, no forbidden part, no
    // forbidden word.
    bool IsAllowedName(const LWString& strName);
    // Client 0x8C3DE0: a guild or guild nick name (column 2), the same checks.
    bool IsAllowedGuildName(const LWString& strName);
    // Client 0x8C3F10: a free text (column 3, the stall title): no forbidden part or word; any
    // character.
    bool IsAllowedText(const LWString& strText);
    // Client 0x8C4020: a chat text (column 1) holds a forbidden word or part.
    bool IsBannedText(const LWString& strText);
#endif
#ifndef SRO_CLIENT
    // The client reads and checks with wide-string versions of these (CStringProcessW, a later
    // client layer); only the members above are the same code.
    // Reads the filter file (UTF-16 with a BOM, converted to the ANSI code page). A line is
    // "#allow_id_table <first> <last>" (allowed character codes) or "<word> <c1> <c2> <c3> <c4>"
    // (1: the word is forbidden, 2: names may not contain it, per column); m_nLanguage
    // skips 6 columns per language first. FALSE when the file cannot be opened.
    BOOL LoadFromFile(const char* pszFile);                                     // 0x6dfa00
    CStringCheck* SetLanguage(int nLanguage);                                  // 0x6df4b0
    // Allowed characters only, no forbidden part, no forbidden word (first column).
    bool IsAllowedName(const std::string& strName);                             // 0x6df4c0

    BOOL AreCharsAllowed(const char* psz);                                      // 0x6df7f0
    bool ContainsForbiddenPart(std::list<std::string>& listPart,
                               const std::string& strName);                     // 0x6df850
    bool ContainsForbiddenWord(const std::string& strName,
                               stdext::hash_map<std::string, bool>& mapWord);   // 0x6df970
    // Clears m_WordList and splits the text into it.
    CWordList* SetWords(const std::string& strText);                            // 0x6df620
    // The words of psz into *pList (m_WordList for NULL).
    BOOL ParseWords(const char* psz, CWordList* pList);                         // 0x6df660
#endif

public:
    CWordList                           m_WordList;                 // +0004
    int                                 m_nLanguage;                // +0014
    BYTE                                m_byCharTable[0x2000];      // +0018 set = not allowed
    StringCheckList                     m_listForbiddenPart[4];     // +2018
    StringCheckWordMap                  m_mapForbiddenWord[4];      // +2048
};

C_ASSERT(sizeof(CStringCheck::CWordList) == 0x10);
C_ASSERT(FIELD_OFFSET(CStringCheck, m_byCharTable) == 0x18);
C_ASSERT(FIELD_OFFSET(CStringCheck, m_listForbiddenPart) == 0x2018);
C_ASSERT(FIELD_OFFSET(CStringCheck, m_mapForbiddenWord) == 0x2048);
C_ASSERT(sizeof(CStringCheck) == 0x20E8);
