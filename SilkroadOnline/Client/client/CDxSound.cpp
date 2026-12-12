#include "CDxSound.h"
#include "BSLib/BSDebug.h"   // BSAssertDialog (0x49E490), BSDebugOutput (0x49D640)
#include "CGlobalObj.h"      // g_GlobalObj: the audio device (LogDirectSoundError)
#include <objbase.h>   // CoInitialize / CoUninitialize
#include <strsafe.h>   // StringCchPrintfA (0x49EBF0)

// 0x49D620 (nullsub_1): the debug trace of the release build; its body is empty.
static void SoundDebugPrint(const char* /*pszMsg*/)
{
}

static const char s_szDxSoundFile[] = "DxSound.cpp";

// 0xBF7AC0: the IDxSound base and the embedded listener/pose construct first; then the pose basis is
// seeded and the device pointer cleared. m_pose.vPos, m_fDistanceMin/Max and m_reserved are left
// uninitialised exactly as the original (operator new does not zero).
CDxSound::CDxSound()
{
    // m_pose: its constructor (0xBF7A40) seeds the basis.
    m_pDirectSound = NULL;
}

// 0xBF7C20.
CDxSound::~CDxSound()
{
    Release();
    CoUninitialize();   // quirk: unconditional, but CoInitialize only runs inside Create (unbalanced)
    // m_listener destroys itself (member); the base dtor restores the IDxSound vftable afterwards.
}

// 0xBF7840 (slot 2).
void CDxSound::Release()
{
    m_listener.Release();
    if (m_pDirectSound)
    {
        m_pDirectSound->Release();
        m_pDirectSound = NULL;
    }
}

// 0xBF81B0 (slot 1).
BOOL CDxSound::Create(HWND hWnd, DWORD dwCoopLevel, int nRateCode,
                      WORD wBitsPerSample, WORD wChannels, float fDistanceFactor)
{
    Release();
    CoInitialize(NULL);

    if (DirectSoundCreate8(NULL, &m_pDirectSound, NULL))
    {
        SoundDebugPrint("Couldn't create DirectSound8 Object!");
        return FALSE;
    }
    if (m_pDirectSound->SetCooperativeLevel(hWnd, dwCoopLevel))
    {
        Release();
        SoundDebugPrint("SetCooperativeLevel() Failed!");
        return FALSE;
    }
    if (dwCoopLevel != DSSCL_NORMAL)
        SetPrimaryBufferFormat(nRateCode, wBitsPerSample, wChannels);   // result ignored

    if (!m_listener.Create(this))
        return FALSE;   // quirk: DirectSound object left created (freed only by Release/dtor)

    HRESULT hr = DS_OK;
    if (m_listener.m_p3DListener)
        hr = m_listener.m_p3DListener->SetDistanceFactor(fDistanceFactor, DS3D_IMMEDIATE);
    return hr == DS_OK;
}

// 0xBF7FF0: create the primary buffer and set its PCM format (private).
BOOL CDxSound::SetPrimaryBufferFormat(int nRateCode, WORD wBitsPerSample, WORD wChannels)
{
    DSBUFFERDESC desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.dwSize  = offsetof(DSBUFFERDESC, guid3DAlgorithm);   // 36: DSBUFFERDESC1 (pre-DX8) layout (40 on x64)
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRLVOLUME;   // 0x81

    IDirectSoundBuffer* pPrimary = NULL;
    if (m_pDirectSound->CreateSoundBuffer(&desc, &pPrimary, NULL))   // nonzero = fail
    {
        if (!BSAssertDialog(73, s_szDxSoundFile, "Failed to create DirectSound primary buffer"))
            __debugbreak();
        return FALSE;
    }

    DWORD dwRate = (nRateCode == 8)  ? 8000
                 : (nRateCode == 11) ? 11025
                 : (nRateCode == 44) ? 44100
                 :                     22050;

    WAVEFORMATEX wf;
    ZeroMemory(&wf, sizeof(wf));
    wf.wFormatTag      = WAVE_FORMAT_PCM;
    wf.nChannels       = wChannels;
    wf.nSamplesPerSec  = dwRate;
    wf.wBitsPerSample  = wBitsPerSample;
    wf.nBlockAlign     = (WORD)(wChannels * (wBitsPerSample >> 3));
    wf.nAvgBytesPerSec = dwRate * wf.nBlockAlign;
    wf.cbSize          = 0;

    HRESULT hr = pPrimary->SetFormat(&wf);
    if (hr < 0)
    {
        LogDirectSoundError(hr);
        pPrimary->Release();
        return FALSE;
    }
    pPrimary->Release();
    return TRUE;
}

// 0xBF7890.
BOOL CDxSound::Get3DListenerInterface(IDirectSound3DListener8** ppListener)
{
    if (!ppListener)
        return FALSE;
    if (!m_pDirectSound)
        return FALSE;
    *ppListener = NULL;

    DSBUFFERDESC desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.dwSize  = offsetof(DSBUFFERDESC, guid3DAlgorithm);
    // quirk: 0xC1 lacks DSBCAPS_CTRL3D, so the QueryInterface below normally fails and the 3D
    // listener stays NULL, yet the function still returns TRUE.
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN;   // 0xC1

    IDirectSoundBuffer* pPrimary = NULL;
    if (m_pDirectSound->CreateSoundBuffer(&desc, &pPrimary, NULL) < 0)
    {
        if (!BSAssertDialog(153, s_szDxSoundFile, "Get3DListenerInterface() -  Failed to create PrimaryBuffer"))
            __debugbreak();
        return FALSE;
    }
    pPrimary->QueryInterface(IID_IDirectSound3DListener8, (void**)ppListener);   // result ignored
    if (pPrimary)
        pPrimary->Release();
    return TRUE;
}

// 0xBF79F0 (slot 3).
void CDxSound::SetDistanceRange(float fMin, float fMax)
{
    m_fDistanceMin = fMin;
    m_fDistanceMax = fMax;
}

// 0xBF7B40 (slot 4).
void CDxSound::SetListenerTransform(const D3DXVECTOR3* pPos, D3DXVECTOR3* pFront, D3DXVECTOR3* pUp)
{
    m_listener.SetPosition(pPos, DS3D_DEFERRED);
    m_pose.vPos = *pPos;

    m_listener.SetOrientation(pFront, pUp, DS3D_DEFERRED);
    m_pose.vFront = *pFront;
    m_pose.vUp    = *pUp;

    // right = front x up
    m_pose.vRight.x = pFront->y * pUp->z - pFront->z * pUp->y;
    m_pose.vRight.y = pFront->z * pUp->x - pFront->x * pUp->z;
    m_pose.vRight.z = pFront->x * pUp->y - pFront->y * pUp->x;
    D3DXVec3Normalize(&m_pose.vRight, &m_pose.vRight);
    // quirk: the deferred settings are never committed here (no CommitDeferredSettings call).
}

// 0xBF7B30 (slot 5).
IDirectSound8* CDxSound::GetDirectSound()
{
    return m_pDirectSound;
}

// 0xBF7D60
void LogDirectSoundError(HRESULT hr)
{
    const char* pszName;
    switch (hr)
    {
    case DSERR_ALLOCATED:          pszName = "DSERR_ALLOCATED";          break;
    case DSERR_CONTROLUNAVAIL:     pszName = "DSERR_CONTROLUNAVAIL";     break;
    case DSERR_INVALIDPARAM:       pszName = "DSERR_INVALIDPARAM";       break;
    case DSERR_INVALIDCALL:        pszName = "DSERR_INVALIDCALL";        break;
    case DSERR_GENERIC:            pszName = "DSERR_GENERIC";            break;
    case DSERR_PRIOLEVELNEEDED:    pszName = "DSERR_PRIOLEVELNEEDED";    break;
    case DSERR_OUTOFMEMORY:        pszName = "DSERR_OUTOFMEMORY";        break;
    case DSERR_BADFORMAT:          pszName = "DSERR_BADFORMAT";          break;
    case DSERR_UNSUPPORTED:        pszName = "DSERR_UNSUPPORTED";        break;
    case DSERR_NODRIVER:           pszName = "DSERR_NODRIVER";           break;
    case DSERR_ALREADYINITIALIZED: pszName = "DSERR_ALREADYINITIALIZED"; break;
    case DSERR_NOAGGREGATION:      pszName = "DSERR_NOAGGREGATION";      break;
    case DSERR_BUFFERLOST:         pszName = "DSERR_BUFFERLOST";         break;
    case DSERR_OTHERAPPHASPRIO:    pszName = "DSERR_OTHERAPPHASPRIO";    break;
    case DSERR_UNINITIALIZED:      pszName = "DSERR_UNINITIALIZED";      break;
    default:                       pszName = "Unknown Error";            break;
    }

    char szBuffer[1024];
    StringCchPrintfA(szBuffer, sizeof(szBuffer), pszName);   // the name is used as the format

    const CDxSound* pDevice = static_cast<const CDxSound*>(g_GlobalObj.GetAudioDevice());
    if (pDevice)
        BSDebugOutput("DirectSound Error: %s (%d / %d)", szBuffer, pDevice->m_dw98, pDevice->m_dw94);
    else
        BSDebugOutput("DirectSound Error: %s", szBuffer);
}
