#include "CRTModSound.h"
#include "CPrimSound.h"           // the ported 3D-sound primitive (Play / StopChannel)
#include "ModDataSound.h"        // ModDataSound::FindSndSet
#include "BSLib/BSDebug.h"        // BSAssertDialog
#include "CCompoundObj.h"         // the context
#include "CAniMixer.h"

extern "C" void __cdecl _invalid_parameter_noinfo(void);   // CRT: _SECURE_SCL range-check trap

// Source compiland the original asserts name (used as the BSAssertDialog file argument).
static const char kSrcFile[] =
    "D:\\Project\\SilkroadOnline\\TOOLS & PLUGINS\\SimpleViewer\\objengine\\RTModSound.cpp";

// ---- unported foreign helpers this modifier calls (addresses in comments) --------------------------

// The animated mesh/material subobject m_field04 points to (only the listener parameter is read).
// m_desc.fReserved14 (+0x44), read as an int: listener parameter / flags (bit0 gates channel stop in slot 7).
typedef ModDataSound SoundMeshView;
static int SoundParam(const SoundMeshView* pMesh)
{
    int nParam;
    memcpy(&nParam, &pMesh->m_desc.fReserved14, sizeof(nParam));
    return nParam;
}

// The 3D-sound manager reached through context -> device(+0xF8) -> manager(+0x14); slot 0 primes a track.
struct SoundManagerVtbl
{
    int (__thiscall* PrepareTrack)(void* self, int a, int pDesc, int b);   // slot 0
};
struct SoundManager { SoundManagerVtbl* vtbl; };

// The context/descriptor object m_context08 points to. Holds the sound device, the sound-set key (an empty
// key means no sound set) and the set name (used only in the oversize-assert message).
// (the CCompoundObj: m_generalInfo's name, m_pMixer, m_animationNames[0])
typedef CCompoundObj SoundContextView;

// A checked pointer-vector iterator image ({container, cursor}) used by AdvanceIterator.
struct CheckedIter
{
    void* container;   // +0x00
    char* cursor;      // +0x04
};

// 0xC83E60
CRTModSound::CRTModSound()
{
    // CRTMod::CRTMod ran first; the compiler installs the CRTModSound vftable.
    m_pSndSet = 0;
    for (int i = 0; i < MAX_SOUND_TRACK_PER_ANI; ++i)
    {
        m_active[i]   = 0;
        m_channels[i] = -1;
    }
    m_field18 = 6;    // mod-type id
}

// 0xC83EC0 (real dtor; scalar-deleting thunk 0xC83FA0 is compiler-generated).
CRTModSound::~CRTModSound() {}

// 0xC83FC0 (vslot 1)
int CRTModSound::Initialize(int param0C, int context08, int param10, int param04, int param14)
{
    if (!CRTMod::Initialize(param0C, context08, param10, param04, param14))
        return 0;

    SoundContextView* pCtx = reinterpret_cast<SoundContextView*>(context08);
    if (pCtx->m_animationNames[0].empty())
        return 0;

    m_pSndSet = reinterpret_cast<ModDataSound*>(param04)->FindSndSet(pCtx->m_animationNames[0], 1);
    if (!m_pSndSet)
        return 0;

    // Debug guard: the Tracks vector must fit the fixed per-animation channel arrays.
    if (m_pSndSet->Tracks.size() > (size_t)MAX_SOUND_TRACK_PER_ANI
        && !BSAssertDialog(46, kSrcFile, "(%s) m_pSndSet->Tracks.size()(%d) <= MAX_SOUND_TRACK_PER_ANI",
                           pCtx->m_generalInfo.name.c_str(), (int)m_pSndSet->Tracks.size()))
    {
        __debugbreak();
    }
    return 1;
}

// 0xC84170 (vslot 2)
int CRTModSound::Reserved02(int)
{
    if (!MeetsContextThreshold() || !m_field14)
        return 0;

    const SoundMeshView* pMesh = reinterpret_cast<const SoundMeshView*>(m_field04);
    int k = 0;
    for (LVector<SndTrack*>::Type::iterator it = m_pSndSet->Tracks.begin();
         it != m_pSndSet->Tracks.end(); ++it, ++k)
    {
        SndTrack* pTrack = *it;
        if (pTrack && pTrack->m_pSound
            && !pTrack->m_pSound->IsChannelPlaying(m_channels[k]))
        {
            m_channels[k] = pTrack->m_pSound->Play(0, 1, SoundParam(pMesh), 0);
        }
    }
    return 0;
}

// 0xC840C0 (vslot 7)
int CRTModSound::Reserved07()
{
    const SoundMeshView* pMesh = reinterpret_cast<const SoundMeshView*>(m_field04);
    int k = 0;
    for (LVector<SndTrack*>::Type::iterator it = m_pSndSet->Tracks.begin();
         it != m_pSndSet->Tracks.end(); ++it, ++k)
    {
        m_active[k] = 1;
        if ((SoundParam(pMesh) & 1) != 0)
        {
            SndTrack* pTrack = *it;
            if (pTrack)
                pTrack->m_pSound->StopChannel(m_channels[k]);
            m_channels[k] = -1;
        }
    }
    return 0;
}

// 0xC83ED0 (vslot 8)
int CRTModSound::Reserved08(int index)
{
    if ((unsigned)index >= (unsigned)MAX_SOUND_TRACK_PER_ANI
        && !BSAssertDialog(83, kSrcFile, "index < MAX_SOUND_TRACK_PER_ANI"))
    {
        __debugbreak();
    }
    if ((unsigned)index >= m_pSndSet->Tracks.size()
        && !BSAssertDialog(84, kSrcFile, "index < m_pSndSet->Tracks.size()"))
    {
        __debugbreak();
    }

    SoundContextView* pCtx = reinterpret_cast<SoundContextView*>(m_context08);
    SoundManager* pMgr = reinterpret_cast<SoundManager*>(pCtx->m_pMixer->m_pEventSink);
    SndTrack* pTrack = m_pSndSet->Tracks[index];          // _SECURE_SCL range-checked

    int result = reinterpret_cast<int>(&*m_pSndSet->Tracks.begin());
    if (pMgr)
    {
        result = pMgr->vtbl->PrepareTrack(pMgr, 0, reinterpret_cast<int>(&pTrack->m_name), 0);
        if (pTrack->m_pSound)
        {
            const SoundMeshView* pMesh = reinterpret_cast<const SoundMeshView*>(m_field04);
            result = pTrack->m_pSound->Play(0, 1, SoundParam(pMesh), 0);
            m_channels[index] = result;
        }
    }
    return result;
}

// 0xC84240 (vslot 9)
int CRTModSound::Reserved09(CRTModRegistry* pRegistry)
{
    DWORD index = 0;
    for (LVector<SndTrack*>::Type::iterator it = m_pSndSet->Tracks.begin();
         it != m_pSndSet->Tracks.end(); ++it, ++index)
    {
        SndTrack* pTrack = *it;
        if (pTrack)
        {
            SRTModRegistryEntry entry;
            entry.modifier = this;
            entry.index = index;
            pRegistry->insert(CRTModRegistry::value_type(pTrack->m_id, entry));   // 0xC77470
        }
    }
    return 0;
}

// 0xC83EB0 (vslot 11)
int CRTModSound::Reserved11(int param)
{
    m_pSndSet->SetAttenuation(param);
    return 0;
}

// 0xC84080
void* CRTModSound::AdvanceIterator(void* self, void* out, int /*unused*/)
{
    CheckedIter* pSelf = reinterpret_cast<CheckedIter*>(self);
    CheckedIter* pOut  = reinterpret_cast<CheckedIter*>(out);
    pOut->container = pSelf->container;
    pOut->cursor    = pSelf->cursor;
    if (!pSelf->container)
        _invalid_parameter_noinfo();
    // container+8 is the vector's end pointer; the cursor must not be past it.
    if (pSelf->cursor >= *reinterpret_cast<char**>(static_cast<char*>(pSelf->container) + 2 * sizeof(void*)))
        _invalid_parameter_noinfo();
    pSelf->cursor += sizeof(void*);
    return pOut;
}
