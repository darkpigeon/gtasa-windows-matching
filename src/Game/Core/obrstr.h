#pragma once

#include "dma.h"

// defined in obrstr.cpp; which header declares them isn't in the DWARF (this one, unconfirmed)
extern char obrstr[128];  // #4452: two 128-byte strings, as obrstr.cpp's note says
extern char obrstr2[128];
void IntToStr(Int32 InNum, char *pString);
void ObrInt(Int32 Num);
void ObrInt2(Int32 Num1, Int32 Num2);
void ObrInt3(Int32 Num1, Int32 Num2, Int32 Num3);
void ObrInt4(Int32 Num1, Int32 Num2, Int32 Num3, Int32 Num4);
void ObrInt5(Int32 Num1, Int32 Num2, Int32 Num3, Int32 Num4, Int32 Num5);
void ObrInt6(Int32 Num1, Int32 Num2, Int32 Num3, Int32 Num4, Int32 Num5, Int32 Num6);
