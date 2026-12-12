#include "CPrimSound.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "CDxSound.h"     // LogDirectSoundError (0xBF7D60)
#include <dsound.h>       // IID_IDirectSound3DBuffer (0x00E10910), DS3DALG_DEFAULT
#include <math.h>     // sqrt
#include <stdlib.h>   // malloc, free, rand, abs
#include <string.h>   // memset, memcpy
#include "EngineCommon/EngineMath.h"   // Vector3::Angle (0x45C590)

// Foreign callees resolved through the sro_client coverage index (house style: named typed externs at
// their original address; the real symbols resolve at the final client link). This TU compiles into the
// client lib only. The CPrim base getter (0xBC4A10) and the sound-engine accessors live in other objs.

// -- resource / sound engine -----------------------------------------------------------------------------

// -- globals referenced by address (never raw g_dword_XXXX in code) --------------------------------------

// IDirectSoundBuffer / IDirectSound / IUnknown vtable slot thunks (DirectSound 8). The slot numbers match
// the COM vtables the original calls by offset.
namespace {

typedef ULONG (__stdcall* FnRelease)(void*);                                   // IUnknown::Release  (slot 2, +0x08)
typedef HRESULT (__stdcall* FnQueryInterface)(void*, const void*, void**);     // IUnknown::QueryInterface (slot 0)
typedef HRESULT (__stdcall* FnBufGetStatus)(void*, DWORD*);                     // slot 9  (+0x24)
typedef HRESULT (__stdcall* FnBufPlay)(void*, DWORD, DWORD, DWORD);            // slot 12 (+0x30)
typedef HRESULT (__stdcall* FnBufStop)(void*);                                 // slot 18 (+0x48)
typedef HRESULT (__stdcall* FnBufSetCurrentPosition)(void*, DWORD);            // slot 13 (+0x34)
typedef HRESULT (__stdcall* FnBufSetVolume)(void*, LONG);                       // slot 15 (+0x3C)
typedef HRESULT (__stdcall* FnBufSetFrequency)(void*, DWORD);                   // slot 16 (+0x40)
typedef HRESULT (__stdcall* FnBufLock)(void*, DWORD, DWORD, void**, DWORD*, void**, DWORD*, DWORD); // slot 11 (+0x2C)
typedef HRESULT (__stdcall* FnBufUnlock)(void*, void*, DWORD, void*, DWORD);   // slot 19 (+0x4C)
typedef HRESULT (__stdcall* FnBufRestore)(void*);                              // slot 20 (+0x50)
typedef HRESULT (__stdcall* FnBufGetCaps)(void*, void*);                        // slot 5  (+0x14)

typedef HRESULT (__stdcall* FnDsCreateSoundBuffer)(void*, void*, void**, void*);      // slot 3 (+0x0C)
typedef HRESULT (__stdcall* FnDsDuplicate)(void*, void*, void**);                     // slot 5 (+0x14)
typedef void*   (__thiscall* FnEngineGetDevice)(void*);                               // engine vtable +0x14 (slot 5)
typedef int     (__thiscall* FnEngineReady)(void*);                                   // engine vtable +0x14 (slot 5)

typedef HRESULT (__stdcall* Fn3DGetAllParams)(void*, void*);                          // IDirectSound3DBuffer slot 3  (+0x0C)
typedef HRESULT (__stdcall* Fn3DSetAllParams)(void*, void*, DWORD);                   // slot 12 (+0x30)
typedef HRESULT (__stdcall* Fn3DSetComponent)(void*, DWORD, DWORD);                   // 3D setter (value, DS3D_IMMEDIATE)

inline void** VtblOf(void* p) { return *(void***)p; }

} // namespace

// IPrimSound secondary base: vptr-only. Body only reinstalls the vptr in the original (0xC1E190); the
// compiler emits it from this declaration.
IPrimSound::~IPrimSound()
{
}

// ------------------------------------------------------------------------------------------------
// Lifecycle
// ------------------------------------------------------------------------------------------------

// 0xC1E1E0
CPrimSound::CPrimSound()
{
    // CPrim::CPrim and both base vptrs are installed by the compiler; m_desc constructs itself
    // (SPrimSoundDesc 0xBBDD10). Then default the arrays and scalars.
    m_soundBuffers    = 0;
    m_sound3DBuffers  = 0;
    m_durationMs      = 0;
    m_bufferBytes     = 0;
    m_volumeDistScale = 1.0f;
    m_volume          = 1.0f;
    m_formatType      = 5;   // sound format selector
}

// 0xC1E2A0 (scalar-deleting thunk 0xC1E820 / secondary adjustor thunk 0xC1E290, compiler re-emitted)
CPrimSound::~CPrimSound()
{
    // Release every sound buffer; CPrim::~CPrim then frees m_elements / m_name. The IPrimSound base vptr
    // reinstall is the compiler-emitted base-dtor sequence.
    ClearElements();
}

// 0xC1D980 (primary vtable slot 2)
void CPrimSound::ClearElements()
{
    Stop();   // the original dispatches IPrimSound slot 8 on the secondary subobject

    if (m_sound3DBuffers)
    {
        for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
        {
            if (m_sound3DBuffers[i])
            {
                ((FnRelease)VtblOf(m_sound3DBuffers[i])[2])(m_sound3DBuffers[i]);
                m_sound3DBuffers[i] = 0;
            }
        }
        free(m_sound3DBuffers);
        m_sound3DBuffers = 0;
    }
    if (m_soundBuffers)
    {
        for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
        {
            if (m_soundBuffers[i])
            {
                ((FnRelease)VtblOf(m_soundBuffers[i])[2])(m_soundBuffers[i]);
                m_soundBuffers[i] = 0;
            }
        }
        free(m_soundBuffers);
        m_soundBuffers = 0;
    }
}

// ------------------------------------------------------------------------------------------------
// IPrimSound overrides
// ------------------------------------------------------------------------------------------------

// Primary vtable slot 1 (0xC1EE40 as well): the name and the load context (the sound descriptor).
int CPrimSound::OnQueryName(void* pName, int nContext)
{
    return OnCreateFromArchive(static_cast<const LString*>(pName), reinterpret_cast<const void*>(nContext));
}

// 0xC1EE40 (secondary vtable slot 1; thunk 0xC1EF00)
int CPrimSound::OnCreateFromArchive(const LString* pName, const void* pDesc)
{
    if (!g_GlobalObj.GetAudioDevice())
    {
        // Dev builds pop an "init sound first" message (nullsub); suppressed in retail.
        return 0;
    }

    // Store the base prim name, then copy the 0x30 serialized 3D descriptor and force the flag byte to 0xC0.
    if (!CPrim::OnQueryName((void*)pName, (int)pDesc))
        return 0;
    ClearElements();                       // release any previous buffers (primary slot 2)
    m_desc = *static_cast<const SPrimSoundDesc*>(pDesc);
    m_desc.dwFlags = 0xC0;

    if (!CreateSoundBuffer(pName, 0))
        return 0;

    // Rewind every channel to its start.
    for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
    {
        void* buf = m_soundBuffers[i];
        if (buf)
            ((FnBufSetCurrentPosition)VtblOf(buf)[13])(buf, 0);
    }

    // Build the 3D buffers when the 3D flag bit is set.
    if ((m_desc.dwFlags & 0x10) == 0)
        return 1;
    return CreateSound3DBuffers();
}

// 0xC1ED50 (secondary vtable slot 2)
int CPrimSound::Update3D(int channel, float* pListener)
{
    if (channel < 0 || (unsigned)channel >= m_desc.dwBufferCount || !pListener)
        return 0;

    int rangeHigh = g_GlobalObj.m_nSoundVolumeMax;
    int rangeLow  = g_GlobalObj.m_nSoundVolumeMin;
    int outPan = 0;
    DWORD pan = 0;

    // Map the current registry value into [low, high] as a 0..1 scalar applied to the pan range.
    float scale = (float)(g_GlobalObj.GetSoundVolume() - rangeLow) / (float)(rangeHigh - rangeLow);
    Compute3DPan((float*)this, pListener, &outPan, &pan);

    int freq = (int)((double)(outPan - g_GlobalObj.m_nSoundVolumeMin) * scale * m_volume);
    int finalFreq = g_GlobalObj.m_nSoundVolumeMin + freq;
    if (finalFreq <= g_GlobalObj.m_nSoundVolumeMin)
        return 0;

    SetChannelFrequency(channel, (int)pan);
    SetChannelVolume(channel, finalFreq);
    return 1;
}

// 0xC1E670 (secondary vtable slot 3)
int CPrimSound::Play(int nPriority, int bRestart, int nFlags, const float* pPosition)
{
    if (!m_soundBuffers)
        return -1;
    if (g_GlobalObj.GetSoundVolume() <= g_GlobalObj.m_nSoundVolumeMin)
        return -1;

    int channel = PickChannel();
    if (channel < 0)
        return -1;

    void* buf = m_soundBuffers[channel];
    if (!buf)
        return -1;

    DWORD status = 0;
    char state;
    if (((FnBufGetStatus)VtblOf(buf)[9])(buf, &status))
    {
        state  = 0;
        status = 0;
    }
    else
    {
        state = (char)status;
    }

    if (state & 4)       // DSBSTATUS_BUFFERLOST path forced closed
        return -1;

    if (state & 2)       // buffer lost: restore it and refill from the wave file
    {
        if (RestoreBuffer((int)buf) < 0)
            return -1;

        CWaveFile wave;   // 0xC65E50; its destructor 0xC66580 runs on every way out
        if (!OpenWaveFormat(&wave, &m_name, (char)m_desc.dwFlags))
            return -1;
        if (FillBufferWithSound(this, &wave, (int)buf, 0) < 0)
            return -1;
        ResetChannel(channel);
    }
    else if (bRestart)
    {
        ((FnBufStop)VtblOf(buf)[18])(buf);
        ((FnBufSetCurrentPosition)VtblOf(buf)[13])(buf, 0);
    }

    if (!pPosition || Update3D(channel, const_cast<float*>(pPosition)))
        ((FnBufPlay)VtblOf(buf)[12])(buf, 0, nPriority, nFlags);
    return channel;
}

// 0xC1E270 (secondary vtable slot 4)
void CPrimSound::SetVolumeDistanceScale(float scale)
{
    m_volumeDistScale = scale;
}

// 0xC1DDA0 (secondary vtable slot 5)
int CPrimSound::IsPlaying()
{
    if (!m_soundBuffers)
        return 0;
    int result = 0;
    for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
        result |= IsChannelPlaying((int)i);
    return result;
}

// 0xC1E280 (secondary vtable slot 6; the compiler emits the this-adjustor to the CPrim base)
const LString* CPrimSound::GetName()
{
    return &m_name;   // 0xBC4A10
}

// 0xC1DE50 (secondary vtable slot 7)
void CPrimSound::SetAttenuation(LONG lVolume)
{
    if (!m_soundBuffers)
        return;
    if ((m_desc.dwFlags & 0x80) == 0)   // apply only when the volume-control flag bit is set (char < 0)
        return;
    m_desc.lVolume = lVolume;
    for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
    {
        void* buf = m_soundBuffers[i];
        if (buf)
            ((FnBufSetVolume)VtblOf(buf)[15])(buf, lVolume);   // vtable +60 = SetVolume
    }
}

// 0xC1DC30 (secondary vtable slot 8)
int CPrimSound::Stop()
{
    int result = (int)g_GlobalObj.GetAudioDevice();
    if (!result)
        return result;

    void* engine = g_GlobalObj.GetAudioDevice();
    result = ((FnEngineReady)VtblOf(engine)[5])(engine);
    if (!result)
        return result;

    if (m_soundBuffers)
    {
        for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
        {
            void* buf = m_soundBuffers[i];
            if (buf)
                result = (int)((FnBufStop)VtblOf(buf)[18])(buf);   // vtable +72 = Stop
        }
    }
    return result;
}

// 0xC1DBE0 (secondary vtable slot 9)
BOOL CPrimSound::IsValid()
{
    return m_soundBuffers != 0;
}

// 0xC1DBF0 (secondary vtable slot 10)
void CPrimSound::SetVolume(float v)
{
    if (v < 0.0f)
        v = 0.0f;
    else if (v >= 1.0f)
        v = 1.0f;
    m_volume = v;
}

// ------------------------------------------------------------------------------------------------
// Channel helpers
// ------------------------------------------------------------------------------------------------

// 0xC1DDE0
void CPrimSound::SetPan(float left, float right)
{
    if (!m_sound3DBuffers)
        return;
    if ((m_desc.dwFlags & 0x10) == 0)
        return;
    m_desc.fMinDistance = left;
    m_desc.fMaxDistance = right;
    for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
    {
        void* buf = m_sound3DBuffers[i];
        if (buf)
        {
            // IDirectSound3DBuffer components (vtable +68 / +64) with the DS3D_IMMEDIATE flag.
            ((Fn3DSetComponent)VtblOf(buf)[17])(buf, *(DWORD*)&left, 1);
            ((Fn3DSetComponent)VtblOf(buf)[16])(buf, *(DWORD*)&right, 1);
        }
    }
}

// 0xC1DB70
int CPrimSound::PickChannel()
{
    if (!m_soundBuffers)
        return -1;
    int channel = 0;
    // BUG(CL-SND-PICK0): when m_desc.dwBufferCount is 0 the original returns rand() % 0; count is non-zero in
    // practice (a created sound always has at least one channel), so the path is never taken.
    if (!m_desc.dwBufferCount)
        return (int)((unsigned)rand() % m_desc.dwBufferCount);
    for (;;)
    {
        void* buf = m_soundBuffers[channel];
        if (buf)
        {
            DWORD status = 0;
            ((FnBufGetStatus)VtblOf(buf)[9])(buf, &status);
            if ((status & 1) == 0)      // not DSBSTATUS_PLAYING -> this channel is free
                break;
        }
        if ((unsigned)++channel >= m_desc.dwBufferCount)
            return (int)((unsigned)rand() % m_desc.dwBufferCount);
    }
    return channel;
}

// 0xC1DC90
int CPrimSound::StopChannel(int channel)
{
    if (channel >= 0 && (unsigned)channel < m_desc.dwBufferCount)
    {
        void* buf = m_soundBuffers[channel];
        if (buf)
            return (int)((FnBufStop)VtblOf(buf)[18])(buf);
    }
    return channel;
}

// 0xC1DD60
int CPrimSound::IsChannelPlaying(int channel)
{
    if (channel < 0 || (unsigned)channel >= m_desc.dwBufferCount)
        return 0;
    void* buf = m_soundBuffers[channel];
    if (!buf)
        return 0;
    DWORD status = 0;
    ((FnBufGetStatus)VtblOf(buf)[9])(buf, &status);
    return status & 1;   // DSBSTATUS_PLAYING
}

// 0xC1DD00
int CPrimSound::ResetChannel(int channel)
{
    if (channel >= 0 && (unsigned)channel < m_desc.dwBufferCount)
    {
        void* buf = m_soundBuffers[channel];
        if (buf)
            return (int)((FnBufSetCurrentPosition)VtblOf(buf)[13])(buf, 0);
    }
    return channel;
}

// 0xC1DFD0
int CPrimSound::SetChannelFrequency(int channel, int value)
{
    void* buf = m_soundBuffers[channel];
    if (buf && (m_desc.dwFlags & 0x40) != 0)
        return (int)((FnBufSetFrequency)VtblOf(buf)[16])(buf, (DWORD)value);
    return channel;
}

// 0xC1E000
int CPrimSound::SetChannelVolume(int channel, int value)
{
    void* buf = m_soundBuffers[channel];
    if (buf && (m_desc.dwFlags & 0x80) != 0)
        return (int)((FnBufSetVolume)VtblOf(buf)[15])(buf, (LONG)value);
    return channel;
}

// ------------------------------------------------------------------------------------------------
// 3D buffer creation / sound buffer creation
// ------------------------------------------------------------------------------------------------

// 0xC1E310
int CPrimSound::CreateSound3DBuffers()
{
    m_sound3DBuffers = (void**)malloc(sizeof(void*) * (size_t)m_desc.dwBufferCount);
    memset(m_sound3DBuffers, 0, sizeof(m_sound3DBuffers[0]) * (size_t)m_desc.dwBufferCount);

    for (unsigned i = 0; i < m_desc.dwBufferCount; ++i)
    {
        void* buf = m_soundBuffers[i];
        if (!buf)
            continue;

        // QueryInterface(IID_IDirectSound3DBuffer) on the sound buffer.
        if (((FnQueryInterface)VtblOf(buf)[0])(buf, &IID_IDirectSound3DBuffer, &m_sound3DBuffers[i]) < 0)
        {
            // Dev assert "DirectSound3DBuffer QueryInterface Failed"; suppressed in retail. Release & fail.
            ClearElements();   // the original dispatches primary slot 2 on `this`
            return 0;
        }

        void* buf3d = m_sound3DBuffers[i];
        if (!buf3d)
            continue;

        // Read the current 3D parameters, overlay this prim's position/params, then write them back.
        DWORD params[16] = {0};
        ((Fn3DGetAllParams)VtblOf(buf3d)[3])(buf3d, params);
        *(float*)&params[13] = m_desc.fMinDistance;
        *(float*)&params[14] = m_desc.fMaxDistance;
        params[15] = m_desc.dwMode;
        ((Fn3DSetAllParams)VtblOf(buf3d)[12])(buf3d, params, 0);
    }
    return 1;
}

// 0xC1E840
int CPrimSound::CreateSoundBuffer(const LString* pName, int nLoop)
{
    if (!g_GlobalObj.GetAudioDevice())
        return 0;
    {
        void* engine = g_GlobalObj.GetAudioDevice();
        if (!((FnEngineReady)VtblOf(engine)[5])(engine))
            return 0;
    }

    CWaveFile wave;   // 0xC65E50; its destructor 0xC66580 runs on every way out
    if (!OpenWaveFormat(&wave, pName, (char)m_desc.dwFlags))
        return 0;

    m_soundBuffers = (void**)malloc(sizeof(void*) * (size_t)m_desc.dwBufferCount);
    memset(m_soundBuffers, 0, sizeof(m_soundBuffers[0]) * (size_t)m_desc.dwBufferCount);

    // Derive the playback length (ms) from the data size and the sample rate (wfx->nSamplesPerSec).
    int dataSize = wave.GetSize();
    m_bufferBytes = dataSize;
    double size = (double)dataSize;
    if (dataSize < 0)
        size += 4294967300.0;
    m_durationMs = (int)(size / (double)wave.GetFormat()->nSamplesPerSec * 1000.0);

    // Fill a DSBUFFERDESC block: dwSize, dwFlags, dwBufferBytes, dwReserved, lpwfxFormat, then the 3D
    // parameter block (or the module default when the 3D flag bit is clear).
    DWORD desc[9] = {0};
    desc[0] = 36;                        // dwSize
    desc[1] = m_desc.dwFlags;            // dwFlags
    desc[2] = (DWORD)dataSize;           // dwBufferBytes
    desc[3] = 0;                         // dwReserved
    desc[4] = (DWORD)(DWORD_PTR)wave.GetFormat(); // lpwfxFormat
    const GUID* pAlgorithm = &m_desc.guid3DAlgorithm;   // DSBUFFERDESC::guid3DAlgorithm
    if ((m_desc.dwFlags & 0x10) == 0)
        pAlgorithm = &DS3DALG_DEFAULT;     // 0x00E12930 (GUID_NULL) of a non-3D buffer
    memcpy(&desc[5], pAlgorithm, sizeof(GUID));

    void* engine = g_GlobalObj.GetAudioDevice();
    void* device = (void*)((FnEngineReady)VtblOf(engine)[5])(engine);
    HRESULT hr = ((FnDsCreateSoundBuffer)VtblOf(device)[3])(device, desc, &m_soundBuffers[0], 0);
    if (hr < 0)
    {
        if (hr != (HRESULT)0x88780034 && (m_desc.dwFlags & 0x10) != 0)
            LogDirectSoundError(hr);   // 0xBF7D60
        return 0;
    }

    void* buf0 = m_soundBuffers[0];
    if (buf0)
    {
        ((FnBufSetVolume)VtblOf(buf0)[15])(buf0, (LONG)g_GlobalObj.GetSoundVolume());

        // Duplicate the primary buffer into the remaining channels.
        for (unsigned ch = 1; ch < m_desc.dwBufferCount; ++ch)
        {
            void* dev = (void*)((FnEngineReady)VtblOf(g_GlobalObj.GetAudioDevice())[5])(g_GlobalObj.GetAudioDevice());
            if (((FnDsDuplicate)VtblOf(dev)[5])(dev, m_soundBuffers[0], &m_soundBuffers[ch]) < 0)
            {
                // Dev assert "DuplicateSoundBuffer Failed"; suppressed in retail.
                return 0;
            }
        }

        if (!FillBufferWithSound(this, &wave, (int)m_soundBuffers[0], nLoop))
        {
            // Dev assert "Sound Buffer Fill Failed"; suppressed in retail.
            return 0;
        }
    }
    return 1;
}

// 0xC1EBB0
void CPrimSound::Compute3DPan(float* pSelf, float* pListenerPos, int* pOutRange, DWORD* pOutPan)
{
    CPrimSound* self = (CPrimSound*)pSelf;

    float* camera = (float*)g_GlobalObj.GetAudioDevice();
    float* cam = camera + 44;   // camera position / 3D params block

    float dx = pListenerPos[0] - camera[44];
    float dy = pListenerPos[1] - camera[45];
    float dz = pListenerPos[2] - camera[46];
    float distance = (float)sqrt((double)(dx * dx + dy * dy + dz * dz)) * self->m_volumeDistScale;

    if (camera[56] < (double)distance)
    {
        if (camera[57] > (double)distance)
        {
            float t = (float)((1.0 - (distance - camera[56]) / (camera[57] - camera[56]))
                              * (double)(g_GlobalObj.m_nSoundVolumeMax - g_GlobalObj.m_nSoundVolumeMin));
            *pOutRange = g_GlobalObj.m_nSoundVolumeMin + (int)t;
        }
        else
        {
            *pOutRange = g_GlobalObj.m_nSoundVolumeMin;
        }
    }
    else
    {
        *pOutRange = g_GlobalObj.m_nSoundVolumeMax;
    }

    // Pan value from the 2D geometry (slope of the camera forward vector).
    float panValue;
    if (0.0f == cam[3] || cam[5] / cam[3] == 0.0f)
    {
        panValue = cam[0] - pListenerPos[0];
    }
    else
    {
        float slope = cam[5] / cam[3];
        float num   = pListenerPos[0] * slope - pListenerPos[2] + cam[2] - slope * cam[0];
        panValue    = num / (float)sqrt((double)(1.0f + slope * slope));
    }

    *pOutPan = (DWORD)abs((int)(panValue / cam[13] * 10000.0f));
    // 0x45C590 (Vector3::Angle, receiver cam + 9: the camera's direction vector).
    Vector3 probe = { dx, dy, dz };
    if (Vector3::Angle(reinterpret_cast<const Vector3*>(&cam[9]), &probe) < 1.570796370506287)
        *pOutPan = (DWORD)(-(int)*pOutPan);
}

// 0xC1E460
int CPrimSound::FillBufferWithSound(CPrimSound* pSelf, CWaveFile* pWaveFile, int pBuffer, int loop)
{
    void* buffer = (void*)pBuffer;
    if (!pBuffer)
        return 0;

    if (!RestoreBuffer(pBuffer))
        return 0;   // dev assert "Failed to Restore buffer!" suppressed

    void*  locked = 0;
    size_t lockedSize = 0;
    size_t read = 0;

    // Lock the whole buffer (m_bufferBytes bytes from offset 0).
    if (((FnBufLock)VtblOf(buffer)[11])(buffer, 0, (DWORD)pSelf->m_bufferBytes,
                                        &locked, (DWORD*)&lockedSize, 0, 0, 0) < 0)
        return 0;   // dev assert "Failed to lock buffer!" suppressed

    pWaveFile->ResetFile();   // 0xC66050: rewind the wave file
    if (pWaveFile->ReadFromData(static_cast<BYTE*>(locked), (DWORD)lockedSize, (DWORD*)&read) < 0)   // 0xC66260
        return 0;   // dev assert "Failed to read!" suppressed

    const WAVEFORMATEX* wfx = pWaveFile->GetFormat();
    BYTE silence = (wfx->wBitsPerSample != 8) ? 0 : 0x80;

    size_t filled = read;
    if (read == 0)
    {
        memset(locked, silence, lockedSize);
    }
    else if (read < lockedSize)
    {
        if (!loop)
        {
            memset((char*)locked + read, silence, lockedSize - read);
        }
        else
        {
            // Loop the wave until the buffer is full.
            for (;;)
            {
                HRESULT hr = pWaveFile->ResetFile();   // 0xC66050
                if (hr < 0)
                    return 0;   // dev assert "Failed to ResetFile()!" suppressed
                if (pWaveFile->Read(static_cast<BYTE*>(locked) + filled, (DWORD)(lockedSize - filled), (DWORD*)&read) < 0)   // 0xC66100
                    return 0;   // dev assert "Failed to read from wavefile()!" suppressed
                filled += read;
                if (filled >= lockedSize)
                    break;
            }
        }
    }

    ((FnBufUnlock)VtblOf(buffer)[19])(buffer, locked, (DWORD)lockedSize, 0, 0);
    return 1;
}

// ------------------------------------------------------------------------------------------------
// Embedded CWaveFile reader (Dx3DSoundBuffer.obj)
// ------------------------------------------------------------------------------------------------

// 0xC1DA40
int CPrimSound::OpenWaveFormat(CWaveFile* pWaveFile, const LString* pName, char flags)
{
    if (pWaveFile->OpenFromArchive(*pName, NULL, CWaveFile::WAVEFILE_READ) < 0)   // 0xC66770
        return 0;
    if (!pWaveFile->GetSize())
        return 0;   // dev assert "Blank Wave!" suppressed
    const WAVEFORMATEX* wfx = pWaveFile->GetFormat();
    if (!wfx)
        return 0;   // dev assert "Invalid Wave File Format." suppressed
    if ((flags & 0x10) == 0)
        return 1;                       // not 3D: any format accepted
    if (wfx->nChannels > 1)
        return 0;   // 3D requires mono; dev assert suppressed
    if (wfx->wFormatTag == WAVE_FORMAT_PCM)
        return 1;
    return 0;        // dev assert suppressed
}

// 0xC1DB10
int CPrimSound::RestoreBuffer(int pBuffer)
{
    void* buffer = (void*)pBuffer;
    DWORD status = 0;
    if (!pBuffer || ((FnBufGetStatus)VtblOf(buffer)[9])(buffer, &status) < 0)
        return 0;
    if (status & 2)   // DSBSTATUS_BUFFERLOST: restore, retrying while it is still restoring
    {
        HRESULT hr;
        do
        {
            while ((hr = ((FnBufRestore)VtblOf(buffer)[20])(buffer)) == (HRESULT)0x88780096)
                Sleep(10);
        }
        while (hr);
    }
    return 1;
}

