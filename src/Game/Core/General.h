#pragma once

#include <stdlib.h>
#include <string.h>
#include "dma.h"

// Android's calls strcasecmp, the POSIX name. Here it's the CRT's old name, which OLDNAMES gives: the original's files
// before AnimManager.cpp, its first direct reference to _stricmp, call it so (#3752), and the files after it call
// _stricmp itself
#define strcasecmp stricmp

// The numbers left bare in this file (#4452): align4bytes' rounding up to 4, rand()'s 15 bits (0x7fff, RAND_MAX, and
// GetRandomNumber16's 0xffff) and the random floats' 32767.0f and 1/32768, as Android has them
inline int32 align4bytes(int32 value)
{
    return (value + 3) & ~3;
}

class CGeneral
{
public:
    static void SetRandomSeed(uint32 seed) { srand(seed); }
    static int32 GetRandomNumber16() { return rand() & 0xffff; }
    static int32 GetRandomNumber() { return rand(); }
    // Fix from SilentPatch (MIT, by Silent): a random number from 0 to 0x7fffffff, the range of the PS2's rand() that
    // some of the game's tests were written for. PC's rand() stops at RAND_MAX, 0x7fff (the ports' too), so those
    // tests never or always pass. Three draws: 15, 15 and 1 bits
    static int32 GetRandomNumber31()
    {
        int32 low = rand() & 0x7fff;
        int32 middle = rand() & 0x7fff;
        return low | (middle << 15) | ((rand() & 1) << 30);
    }
    // PC's test (Android's is `& 1`), as an if and else: a stored result then goes through al as the original's
    // (setl al; mov), which Process_DW_PlaneSpotterCam and Process_DW_HeliChaseCam need, where a ternary sets the byte in
    // memory or in cl (#2103). As a bare comparison CFireManager::Update calls an out-of-line copy (#1261)
    static bool GetRandomTrueFalse()
    {
        if (GetRandomNumber() < RAND_MAX / 2)
            return true;
        else
            return false;
    }
    static float GetRandomNumberInRange(float min, float max)
    {
        float num = GetRandomNumber() / 32767.0f;
        return (num * (max - min)) + min;
    }
    // Android's form, with PC's multiply. CPostEffects::HeatHazeFXInit's hpS needs it (#40): this used to subtract
    // num * (min - max) from min, which every caller accepted before also matches with
    // The return's order is libGTASA's general.h:145: the conversion at :16, the multiply at :21 and (max - min) at
    // :23/:28 put the cast first and `+ min` after it, as in the float overload. An exact r15c splice gives every
    // column; `min + (int32)(...)` puts them 6 later, and dropping the cast makes the add a float one.
    static int32 GetRandomNumberInRange(int32 min, int32 max)
    {
        float num = GetRandomNumber16() * (1.0f / 32768.0f);
        return (int32)(num * (max - min)) + min;
    }
    static float GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float LimitAngle(float fLimitAngle);
    static float LimitRadianAngle(float fLimitAngle);
    static float GetATanOfXY(float X, float Y);
    static uint16 GetNodeHeadingFromVector(float x, float y);
    static int faststrcmp(const char *pString1, const char *pString2) { return strcmp(pString1, pString2); }
    static int faststrncmp(const char *pString1, const char *pString2, UInt32 Num)
    {
        return strncmp(pString1, pString2, Num);
    }
    // Android's calls strcasecmp
    static int faststricmp(const char *pString1, const char *pString2) { return stricmp(pString1, pString2); }
    static bool SolveQuadratic(const float a, const float b, const float c, float &xminus, float &xplus);
};
