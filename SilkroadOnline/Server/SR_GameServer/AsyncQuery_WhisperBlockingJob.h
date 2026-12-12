#pragma once
#include <list>
#include <string>
#include <vector>
#include "SR_GameServer/AsyncQuery_LogWriter.h"

class CGObjPC;

// AQ_WhisperBlockingJob (vftable of RTTI AQ_WhisperBlockingJob, 0xD4 bytes): adds or removes a
// name of the player's blocked whisperers.
class AQ_WhisperBlockingJob : public AQ_Base
{
    AQ_JOB_PARTS(AQ_WhisperBlockingJob)
public:
    // AQ_WhisperBlockingJob::ctor (0x44dfa0)
    AQ_WhisperBlockingJob();
    // AQ_WhisperBlockingJob::dtor (0x44e030): the members only.
    virtual ~AQ_WhisperBlockingJob() {}                                     // 0

    // AQ_WhisperBlockingJob::vf02 (0x44e0c0)
    virtual void ReleaseId();                                               // 2
    // AQ_WhisperBlockingJob::vf06 (0x44e250): m_strQuery on connection 0 with the return value;
    // true when it is above 0. False without a JID or a statement.
    virtual bool Execute();                                                 // 6
    // sub_44E310 / sub_44E340 / sub_44E370 / sub_44E390 (shared with AQ_AvatarSpecial and the
    // timed jobs): the player of the JID gets the answer (slot 373) / is busy and free again
    // (slot 342).
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    virtual void OnPost();                                                  // 9
    virtual void OnUnpost();                                                // 10

    // sub_44E0F0 (kind in ecx, name in edx, player in ebx, job on the stack): kind 1
    // _BlockedWhisperer_Add, 2 _BlockedWhisperer_Remove of the name (shorter than 0x80) for the
    // player's CharID. FALSE (asserted) for a non-player, CharID 0, no name or a statement that
    // does not fit.
    BOOL Init(INT_PTR nKind, const char* pszName, CGObjPC* pPC);

public:
    __int64         m_nResult;      // +28
    DWORD           m_dwJID;        // +30
    char            m_szName[0x80]; // +34
    std::string     m_strQuery;     // +B4
    int             m_nKind;        // +D0 1 add, 2 remove
};

C_ASSERT(FIELD_OFFSET(AQ_WhisperBlockingJob, m_dwJID) == 0x30);

C_ASSERT(FIELD_OFFSET(AQ_WhisperBlockingJob, m_strQuery) == 0xB4);

C_ASSERT(FIELD_OFFSET(AQ_WhisperBlockingJob, m_nKind) == 0xD0);

// BUILD: 0xD8 (was 0xD4): the __int64 at +28 makes the class 8-byte aligned; the ctor (0x44DFA0)
// writes +28 and +2C, and the last member +D0 is a DWORD. No allocation size in the dumps.
C_ASSERT(sizeof(AQ_WhisperBlockingJob) == 0xD8);
