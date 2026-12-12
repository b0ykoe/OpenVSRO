#pragma once

#include <windows.h>

#include "BSLib/PoolStl.h"
#include "GFXFileManager/JArchiveFm.h"
#include "IEESaveArchive.h"
#include "CEEBlend.h"

class CPrimAnimation;

// EESerialize: the archive operators of the easy-effect parameter values (EASYFXLIB; the values of
// SEEParameter<T> / SEERefreshParameter<T> / SEEConvertParameter<In,Out> and the controller graphs).
// The binary keeps the plain-value operators inline (Write of the value bytes, the inline
// CJArchiveFm read) and the container ones out of line:
//   n_vector<T> (a DWORD count, then the elements)  << / >>:  Vector 0xC9AAC0 / 0xC9ABA0,
//     unsigned long 0xC9AE40 / 0xC9AF90, Matrix 0xC9C2B0 / 0xC9C380, Vector4 0xC9C540 / 0xC9C610,
//     CPrimAnimation* 0xC9A3B0 / 0xC9B5F0;
//   CEEBlend<T,B> (the time range, the key count, then time / value per key): see CEEBlend.h;
//   CPrimAnimation* (by its file name) 0xC9A300 / 0xC9A580.

// A plain value: its bytes.
template <class T>
inline IEESaveArchive& operator<<(IEESaveArchive& archive, const T& value)
{
    archive.Write(&value, sizeof(T));
    return archive;
}

template <class T>
inline CJArchiveFm& operator>>(CJArchiveFm& archive, T& value)
{
    return archive.ReadValue(value);
}

// A graph pointer ("BlendScaleGraphPointer") lies in the effect files as the 4 bytes the x86 program
// wrote; the value means nothing (Evaluate looks the graph up again).
template <class T>
inline IEESaveArchive& operator<<(IEESaveArchive& archive, T* const& /*value*/)
{
    DWORD dwSlot = 0;
    archive.Write(&dwSlot, sizeof(dwSlot));
    return archive;
}

template <class T>
inline CJArchiveFm& operator>>(CJArchiveFm& archive, T*& value)
{
    DWORD dwSlot;
    value = NULL;
    return archive.ReadValue(dwSlot);
}

// 0xC9A300: an animation by its file name (GetEFAnimationName).
IEESaveArchive& operator<<(IEESaveArchive& archive, CPrimAnimation* const& pAnimation);
// 0xC9A580: an animation by its file name, acquired from the effect caches (AcquireEFAnimationByName).
CJArchiveFm& operator>>(CJArchiveFm& archive, CPrimAnimation*& pAnimation);

// An n_vector: the element count, then every element.
template <class T, class A>
IEESaveArchive& operator<<(IEESaveArchive& archive, const std::vector<T, A>& values)
{
    int nCount = (int)values.size();
    archive << nCount;
    for (int i = 0; i < nCount; ++i)
        archive << values[i];
    return archive;
}

// The vector is resized to the count (new elements default-constructed: identity matrices, NULL
// animations, 0 colours) and every element read.
template <class T, class A>
CJArchiveFm& operator>>(CJArchiveFm& archive, std::vector<T, A>& values)
{
    int nCount;
    archive >> nCount;
    values.resize(nCount, T());
    for (int i = 0; i < nCount; ++i)
        archive >> values[i];
    return archive;
}

// A blend: the time range, the key count, then the time and the value of every key.
template <class T, class B>
IEESaveArchive& operator<<(IEESaveArchive& archive, const CEEBlend<T, B>& blend)
{
    archive << blend.m_fMinTime << blend.m_fMaxTime;
    int nCount = (int)blend.m_keys.size();
    archive << nCount;
    for (typename CEEBlend<T, B>::KeyMap::const_iterator it = blend.m_keys.begin(); it != blend.m_keys.end(); ++it)
        archive << it->first << it->second;
    return archive;
}

// The keys are added to the ones already there (the map is not cleared first).
template <class T, class B>
CJArchiveFm& operator>>(CJArchiveFm& archive, CEEBlend<T, B>& blend)
{
    archive >> blend.m_fMinTime >> blend.m_fMaxTime;
    int nCount;
    archive >> nCount;
    for (; nCount; --nCount)
    {
        float fTime;
        T value;
        archive >> fTime >> value;
        blend.m_keys[fTime] = value;
    }
    return archive;
}
