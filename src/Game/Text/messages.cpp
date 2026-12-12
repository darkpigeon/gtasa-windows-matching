#include "messages.h"
#include "../Control/script.h"
#include "../Core/Timer.h"
#include "../FrontEnd/hud.h"
#include "../Renderer/font.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h's constants at startup (853360, #383)
#include "../Core/Camera.h"

#include "../Core/controllerconfig.h"

// The numbers left bare in this file (#4452) are Android's literals too: the number buffers' 10 characters, the
// tokens' lengths (~1~ and ~a~ 3, ~k~ and the tilde after the action 4) and the numbers' order after the first

// hud.cpp's big message rows' state (NUM_BIG_MESSAGE_ROWS), declared here as Android's messages.cpp:11 does (C++
// linkage, as hud.cpp defines it)
extern float BigMessageInUse[NUM_BIG_MESSAGE_ROWS];
// Android's (messages.cpp:13-14; libGTASA, messages.cpp:22 and :31): .data 8d3000-8d3038, which nothing in this
// build reads
UInt32 TextColourTable[7] = {0xffb0b0b0, 0xffff0000, 0xff00ff00, 0xff3979a0, 0xffff00ff, 0xffffff00, 0xff000000};
UInt32 BrightTextColourTable[7] = {0xffffffff, 0xffff8080, 0xff80ff80, 0xff8080ff, 0xffff80ff, 0xffffff80, 0xff808080};

CQueuedMessage CMessages::BIGMessages[NUM_BIG_MESSAGE_ROWS][MAX_NUM_BIG_MESSAGES];
CQueuedMessage CMessages::BriefMessages[MAX_NUM_BRIEF_MESSAGES];
CPreviousMessage CMessages::PreviousBriefs[MAX_NUM_PREVIOUS_BRIEFS];

void CMessages::Init()
{
    Int16 C, Counter2;

    for (C = 0; C < NUM_BIG_MESSAGE_ROWS; C++)
    {
        for (Counter2 = 0; Counter2 < MAX_NUM_BIG_MESSAGES; Counter2++)
        {
            BIGMessages[C][Counter2].pMessage = NULL;
            BIGMessages[C][Counter2].pShortMessage = NULL;
        }
    }

    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }

    ClearPreviousBriefArray();
}

UInt16 CMessages::GetGxtStringLength(char *pGxtString)
{
    char *pCurrChar = pGxtString;
    UInt16 StringLength = 0;

    while (*pCurrChar != 0)
    {
        StringLength++;
        pCurrChar++;
    }

    return StringLength;
}

void CMessages::GxtStringCopy(char *pDest, char *pSource, UInt16 MaxLength)
{
    UInt16 loop = 0;

    if (pSource == NULL)
    {
        while (loop < MaxLength - 1)
        {
            pDest[loop] = 0;
            loop++;
        }
    }
    else
    {
        while (loop < MaxLength - 1 && pSource[loop] != 0)
        {
            pDest[loop] = pSource[loop];
            loop++;
        }
    }

    pDest[loop] = 0;
}

Bool8 CMessages::GxtStringCompare(char *pGxtString1, char *pGxtString2, UInt16 NumOfCharsToCompare)
{
    UInt16 loop = 0;
    UInt16 FirstLength, SecondLength;

    FirstLength = GetGxtStringLength(pGxtString1);
    SecondLength = GetGxtStringLength(pGxtString2);

    if (FirstLength != SecondLength && (FirstLength < NumOfCharsToCompare || SecondLength < NumOfCharsToCompare))
        return false;

    while (pGxtString1[loop] != 0 && loop < NumOfCharsToCompare)
    {
        if (pGxtString1[loop] != pGxtString2[loop])
            return false;

        loop++;
    }

    return true;
}

void CMessages::Process()
{
    Int16 CopyIndex;
    UInt16 BigMessageRow;

    for (BigMessageRow = 0; BigMessageRow < NUM_BIG_MESSAGE_ROWS; BigMessageRow++)
    {
        if (BIGMessages[BigMessageRow][0].pMessage != NULL)
        {
            // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() > WhenStarted + Duration` here and
            // for the briefs, so a message on screen when the clock wrapped at 2^32 ms (49.7 days, which a save
            // carries on) stayed until it came back round, holding up the ones queued behind it, and one shown just
            // before it went at once. The time left is now the signed difference, PC's answer below 2^31 ms
            if (CTimer::HasPassed(BIGMessages[BigMessageRow][0].WhenStarted + BIGMessages[BigMessageRow][0].Duration))
            {
                BIGMessages[BigMessageRow][0].pMessage = NULL;

                CopyIndex = 0;
                while (CopyIndex < MAX_NUM_BIG_MESSAGES - 1 &&
                       BIGMessages[BigMessageRow][CopyIndex + 1].pMessage != NULL)
                {
                    BIGMessages[BigMessageRow][CopyIndex] = BIGMessages[BigMessageRow][CopyIndex + 1];
                    CopyIndex++;
                }

                BIGMessages[BigMessageRow][CopyIndex].pMessage = NULL;

                BIGMessages[BigMessageRow][0].WhenStarted = CTimer::GetTimeInMilliseconds();
            }
        }
    }

    if (BriefMessages[0].pMessage != NULL)
    {
        // PC: `GetTimeInMilliseconds() > WhenStarted + Duration` (the big messages' note above, #4427)
        if (CTimer::HasPassed(BriefMessages[0].WhenStarted + BriefMessages[0].Duration))
        {
            BriefMessages[0].pMessage = NULL;

            CopyIndex = 0;
            while (CopyIndex < MAX_NUM_BRIEF_MESSAGES - 1 && BriefMessages[CopyIndex + 1].pMessage != NULL)
            {
                BriefMessages[CopyIndex] = BriefMessages[CopyIndex + 1];
                CopyIndex++;
            }

            BriefMessages[CopyIndex].pMessage = NULL;

            BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();

            if (BriefMessages[0].pMessage != NULL && BriefMessages[0].bAddToPreviousBriefs)
            {
                AddToPreviousBriefArray(BriefMessages[0].pMessage,
                                        BriefMessages[0].NumberToInsert, BriefMessages[0].NumberToInsert2,
                                        BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                                        BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6,
                                        BriefMessages[0].pShortMessage);
            }
        }
    }
}

void CMessages::Display(Bool8 bBeforeFade)
{
    UInt16 BigMessageRow;
    char StringToDisplay[MAX_MESSAGE_LENGTH];

    if (bBeforeFade)
    {
        for (BigMessageRow = 0; BigMessageRow < NUM_BIG_MESSAGE_ROWS; BigMessageRow++)
        {
            InsertNumberInString(
                BIGMessages[BigMessageRow][0].pMessage, BIGMessages[BigMessageRow][0].NumberToInsert,
                BIGMessages[BigMessageRow][0].NumberToInsert2, BIGMessages[BigMessageRow][0].NumberToInsert3,
                BIGMessages[BigMessageRow][0].NumberToInsert4, BIGMessages[BigMessageRow][0].NumberToInsert5,
                BIGMessages[BigMessageRow][0].NumberToInsert6, StringToDisplay);

            InsertStringInString(StringToDisplay, BIGMessages[BigMessageRow][0].pShortMessage);
            InsertPlayerControlKeysInString(StringToDisplay);
            CHud::SetBigMessage(StringToDisplay, BigMessageRow);
        }
    }

    if (bBeforeFade == CTheScripts::bDrawSubtitlesBeforeFade)
    {
        InsertNumberInString(BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                             BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3,
                             BriefMessages[0].NumberToInsert4, BriefMessages[0].NumberToInsert5,
                             BriefMessages[0].NumberToInsert6, StringToDisplay);

        InsertStringInString(StringToDisplay, BriefMessages[0].pShortMessage);
        InsertPlayerControlKeysInString(StringToDisplay);

        CHud::SetMessage(StringToDisplay);
    }
}

Int16 CMessages::CutString(Int16 CharNum, char *pInString, char **ppCutStrings)
{
    Int16 NumStrings = 0;
    Int16 Pos = 0;
    Int16 TotalLength;

    TotalLength = strlen(pInString);

    while (Pos < TotalLength && NumStrings < MAX_CUT_STRINGS)
    {
        ppCutStrings[NumStrings] = &pInString[Pos];
        NumStrings++;

        if (Pos + CharNum < TotalLength)
        {
            Pos += CharNum;
            while (pInString[Pos] != ' ')
            {
                Pos--;
            }

            pInString[Pos] = 0;
            Pos++;
        }
        else
        {
            Pos = TotalLength;
        }
    }

    return NumStrings;
}

void CMessages::AddMessage(char *pText, UInt32 Duration, UInt16 Colour, bool bAddToPrevBriefs)
{
    Int16 Index;
    char TestString[MAX_MESSAGE_LENGTH * 2];

    GxtStringCopy(TestString, pText, MAX_MESSAGE_LENGTH);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    Index = 0;
    while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BRIEF_MESSAGES)
    {
        BriefMessages[Index].pMessage = pText;
        BriefMessages[Index].Colour = Colour;
        BriefMessages[Index].Duration = Duration;
        BriefMessages[Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BriefMessages[Index].NumberToInsert = -1;
        BriefMessages[Index].NumberToInsert2 = -1;
        BriefMessages[Index].NumberToInsert3 = -1;
        BriefMessages[Index].NumberToInsert4 = -1;
        BriefMessages[Index].NumberToInsert5 = -1;
        BriefMessages[Index].NumberToInsert6 = -1;
        BriefMessages[Index].pShortMessage = NULL;
        BriefMessages[Index].bAddToPreviousBriefs = bAddToPrevBriefs;

        if (Index == 0 && bAddToPrevBriefs)
        {
            AddToPreviousBriefArray(
 BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, BriefMessages[0].pShortMessage);
        }
    }
}

void CMessages::AddMessageJumpQ(char *pText, UInt32 Duration, UInt16 Colour, bool bAddToPrevBriefs)
{
    char TestString[MAX_MESSAGE_LENGTH * 2];

    GxtStringCopy(TestString, pText, MAX_MESSAGE_LENGTH);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    BriefMessages[0].pMessage = pText;
    BriefMessages[0].Colour = Colour;
    BriefMessages[0].Duration = Duration;
    BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BriefMessages[0].NumberToInsert = -1;
    BriefMessages[0].NumberToInsert2 = -1;
    BriefMessages[0].NumberToInsert3 = -1;
    BriefMessages[0].NumberToInsert4 = -1;
    BriefMessages[0].NumberToInsert5 = -1;
    BriefMessages[0].NumberToInsert6 = -1;
    BriefMessages[0].pShortMessage = NULL;
    BriefMessages[0].bAddToPreviousBriefs = bAddToPrevBriefs;

    if (bAddToPrevBriefs)
    {
        AddToPreviousBriefArray(pText, -1, -1, -1, -1, -1, -1, NULL);
    }
}

void CMessages::ClearMessages(bool8 bIgnoreMissionTitle)
{
    Int16 C, Counter2;

    for (C = 0; C < NUM_BIG_MESSAGE_ROWS; C++)
    {
        if (!bIgnoreMissionTitle || (C != BIG_MESSAGE_TITLE && C != BIG_MESSAGE_5))
        {
            for (Counter2 = 0; Counter2 < MAX_NUM_BIG_MESSAGES; Counter2++)
            {
                BIGMessages[C][Counter2].pMessage = NULL;
                BIGMessages[C][Counter2].pShortMessage = NULL;
            }
        }
    }

    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

void CMessages::ClearSmallMessagesOnly()
{
    Int16 C;
    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

void CMessages::AddBigMessage(char *pText, UInt32 Duration, UInt16 Row)
{
    char TestString[MAX_MESSAGE_LENGTH * 2];

    GxtStringCopy(TestString, pText, MAX_MESSAGE_LENGTH);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    BIGMessages[Row][0].pMessage = pText;
    BIGMessages[Row][0].Colour = 0;
    BIGMessages[Row][0].Duration = Duration;
    BIGMessages[Row][0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BIGMessages[Row][0].NumberToInsert = -1;
    BIGMessages[Row][0].NumberToInsert2 = -1;
    BIGMessages[Row][0].NumberToInsert3 = -1;
    BIGMessages[Row][0].NumberToInsert4 = -1;
    BIGMessages[Row][0].NumberToInsert5 = -1;
    BIGMessages[Row][0].NumberToInsert6 = -1;
    BIGMessages[Row][0].pShortMessage = NULL;
}

void CMessages::AddBigMessageQ(char *pText, UInt32 Duration, UInt16 Row)
{
    Int16 Index;
    char TestString[MAX_MESSAGE_LENGTH * 2];

    GxtStringCopy(TestString, pText, MAX_MESSAGE_LENGTH);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    Index = 0;
    while (Index < MAX_NUM_BIG_MESSAGES && BIGMessages[Row][Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BIG_MESSAGES)
    {
        BIGMessages[Row][Index].pMessage = pText;
        BIGMessages[Row][Index].Colour = 0;
        BIGMessages[Row][Index].Duration = Duration;
        BIGMessages[Row][Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BIGMessages[Row][Index].NumberToInsert = -1;
        BIGMessages[Row][Index].NumberToInsert2 = -1;
        BIGMessages[Row][Index].NumberToInsert3 = -1;
        BIGMessages[Row][Index].NumberToInsert4 = -1;
        BIGMessages[Row][Index].NumberToInsert5 = -1;
        BIGMessages[Row][Index].NumberToInsert6 = -1;
        BIGMessages[Row][Index].pShortMessage = NULL;
    }
}

void CMessages::AddToPreviousBriefArray(char *pText, Int32 NumToInsert, Int32 NumToInsert2,
                                        Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5, Int32 NumToInsert6,
                                        char *pShortText)
{
    UInt16 NumberOfPreviousBriefs = 0;
    Int16 copy_loop;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The entry is read before the bound is tested, so
    // once the table holds MAX_NUM_PREVIOUS_BRIEFS briefs (soon in any playthrough) every new one reads
    // PreviousBriefs[MAX_NUM_PREVIOUS_BRIEFS], past the table. That read is undefined behaviour, and clang 22 and 23
    // (-O2, -O3) take it as proof that the table is never full: they drop the bound and the full table's test below,
    // scan on into what follows (TheText in the ports) and shift it up a brief, overwriting the game's text tables. The
    // bound first
    while (NumberOfPreviousBriefs < MAX_NUM_PREVIOUS_BRIEFS && PreviousBriefs[NumberOfPreviousBriefs].pMessage != NULL)
    {
        if (PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert == NumToInsert &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert2 == NumToInsert2 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert3 == NumToInsert3 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert4 == NumToInsert4 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert5 == NumToInsert5 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert6 == NumToInsert6 &&
            PreviousBriefs[NumberOfPreviousBriefs].pMessage == pText &&
            PreviousBriefs[NumberOfPreviousBriefs].pShortMessage == pShortText)
        {
            return;
        }

        NumberOfPreviousBriefs++;
    }

    if (NumberOfPreviousBriefs != 0)
    {
        copy_loop = (NumberOfPreviousBriefs - 1);
        if (NumberOfPreviousBriefs == MAX_NUM_PREVIOUS_BRIEFS)
            copy_loop--;

        for (; copy_loop >= 0; copy_loop--)
        {
            PreviousBriefs[copy_loop + 1] = PreviousBriefs[copy_loop];
        }
    }

    PreviousBriefs[0].pMessage = pText;
    PreviousBriefs[0].NumberToInsert = NumToInsert;
    PreviousBriefs[0].NumberToInsert2 = NumToInsert2;
    PreviousBriefs[0].NumberToInsert3 = NumToInsert3;
    PreviousBriefs[0].NumberToInsert4 = NumToInsert4;
    PreviousBriefs[0].NumberToInsert5 = NumToInsert5;
    PreviousBriefs[0].NumberToInsert6 = NumToInsert6;
    PreviousBriefs[0].pShortMessage = pShortText;
}

void CMessages::ClearPreviousBriefArray()
{
    for (Int16 C = 0; C < MAX_NUM_PREVIOUS_BRIEFS; C++)
    {
        PreviousBriefs[C].pMessage = NULL;
        PreviousBriefs[C].pShortMessage = NULL;
    }
}

void CMessages::InsertNumberInString(char *pOriginalString, Int32 NumberToInsert, Int32 NumberToInsert2,
                                     Int32 NumberToInsert3, Int32 NumberToInsert4, Int32 NumberToInsert5,
                                     Int32 NumberToInsert6, char *pNewString)
{
    char NumberAsAsciiString[10];
    char NumberAsGxtString[10];
    UInt32 NumberStringLength, OriginalStringLength, UpdatedStringLength;
    UInt32 CharLoop, NewCharLoop, NumberCharLoop;
    char *pCurrChar;
    UInt8 NumberOfNumbersInserted;

    if (pOriginalString == NULL)
    {
        pNewString[0] = 0;
        return;
    }

    NumberOfNumbersInserted = 0;
    sprintf(NumberAsAsciiString, "%d", NumberToInsert);
    NumberStringLength = (UInt32)strlen(NumberAsAsciiString);
    AsciiToGxtChar(NumberAsAsciiString, NumberAsGxtString);

    OriginalStringLength = 0;
    pCurrChar = pOriginalString;
    while (*pCurrChar != 0)
    {
        OriginalStringLength++;
        pCurrChar++;
    }

    UpdatedStringLength = OriginalStringLength;

    NewCharLoop = 0;
    CharLoop = 0;
    while (CharLoop < UpdatedStringLength)
    {
        if (pOriginalString[CharLoop] == '~' && pOriginalString[CharLoop + 1] == '1' &&
            pOriginalString[CharLoop + 2] == '~')
        {
            CharLoop += 3;
            for (NumberCharLoop = 0; NumberCharLoop < NumberStringLength; NumberCharLoop++)
            {
                pNewString[NewCharLoop++] = NumberAsGxtString[NumberCharLoop];
            }

            NumberOfNumbersInserted++;

            switch (NumberOfNumbersInserted)
            {
            case 1:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert2);
                break;
            case 2:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert3);
                break;
            case 3:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert4);
                break;
            case 4:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert5);
                break;
            case 5:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert6);
                break;
            }

            NumberStringLength = (UInt32)strlen(NumberAsAsciiString);
            AsciiToGxtChar(NumberAsAsciiString, NumberAsGxtString);
        }
        else
        {
            pNewString[NewCharLoop++] = pOriginalString[CharLoop++];
        }
    }

    pNewString[NewCharLoop] = 0;
}

void CMessages::InsertStringInString(char *pBigString, char *pSmallString)
{
    char TotalString[MAX_MESSAGE_LENGTH];
    UInt8 NumberOfSubstringsInserted;
    UInt16 BigStringLength, SmallStringLength, TotalLength;
    UInt16 CharLoop, NewCharLoop, SmallStringCharLoop;
    char *pCurrChar;

    if (pBigString == NULL || pSmallString == NULL)
        return;

    pCurrChar = pBigString;
    BigStringLength = 0;
    SmallStringLength = 0;
    while (*pCurrChar != 0)
    {
        BigStringLength++;
        pCurrChar++;
    }

    pCurrChar = pSmallString;
    while (*pCurrChar != 0)
    {
        SmallStringLength++;
        pCurrChar++;
    }

    TotalLength = (BigStringLength + SmallStringLength);

    NumberOfSubstringsInserted = 0;
    CharLoop = 0;
    NewCharLoop = 0;
    while (NewCharLoop < TotalLength)
    {
        if (pBigString[CharLoop] == '~' && pBigString[CharLoop + 1] == 'a' && pBigString[CharLoop + 2] == '~')
        {
            NumberOfSubstringsInserted++;
            CharLoop += 3;

            for (SmallStringCharLoop = 0; SmallStringCharLoop < SmallStringLength; SmallStringCharLoop++)
            {
                TotalString[NewCharLoop++] = pSmallString[SmallStringCharLoop];
            }
        }
        else
        {
            TotalString[NewCharLoop++] = pBigString[CharLoop++];
        }
    }

    TotalString[NewCharLoop] = 0;

    for (NewCharLoop = 0; NewCharLoop < TotalLength; NewCharLoop++)
    {
        pBigString[NewCharLoop] = TotalString[NewCharLoop];
    }

    while (NewCharLoop < MAX_MESSAGE_LENGTH)
    {
        pBigString[NewCharLoop] = 0;
        NewCharLoop++;
    }
}

void CMessages::InsertPlayerControlKeysInString(char *pString)
{
    char TotalString[MAX_MESSAGE_LENGTH];
    char KeyString[MAX_MESSAGE_LENGTH];
    UInt16 StringLength, TotalLength, KeyLength, NameLength;
    UInt16 CharLoop, NewCharLoop, Action, KeyLoop;
    Bool8 Found;

    if (pString == NULL)
        return;

    char *pCurrChar;
    StringLength = 0;
    pCurrChar = pString;
    while (*pCurrChar != 0)
    {
        StringLength++;
        pCurrChar++;
    }

    memset(KeyString, 0, sizeof(KeyString));

    NewCharLoop = 0;
    CharLoop = 0;
    while (CharLoop < StringLength)
    {
        if (pString[CharLoop] == '~' && pString[CharLoop + 1] == 'k' && pString[CharLoop + 2] == '~')
        {
            CharLoop += 4;
            Found = false;

            for (Action = 0; Action < NUM_OF_CONTROLLER_ACTIONS && !Found; Action++)
            {
                pCurrChar = ControlsManager.m_arrControllerActionName[Action];
                NameLength = 0;
                while (*pCurrChar != 0)
                {
                    NameLength++;
                    pCurrChar++;
                }

                if (NameLength > 0 && GxtStringCompare(&pString[CharLoop], ControlsManager.m_arrControllerActionName[Action], NameLength) &&
                    pString[CharLoop + NameLength] == '~')
                {
                    Found = true;
                    ControlsManager.GetGxtStringOfCommandKeys(Action, KeyString, MAX_MESSAGE_LENGTH);
                    CharLoop += NameLength + 1;
                    KeyLength = GetGxtStringLength(KeyString);

                    for (KeyLoop = 0; KeyLoop < KeyLength; KeyLoop++)
                    {
                        TotalString[NewCharLoop++] = KeyString[KeyLoop];
                        KeyString[KeyLoop] = 0;
                    }
                }
            }
        }
        else
        {
            TotalString[NewCharLoop++] = pString[CharLoop++];
        }
    }

    TotalString[NewCharLoop] = 0;
    TotalLength = GetGxtStringLength(TotalString);

    for (NewCharLoop = 0; NewCharLoop < TotalLength; NewCharLoop++)
    {
        pString[NewCharLoop] = TotalString[NewCharLoop];
    }

    while (NewCharLoop < MAX_MESSAGE_LENGTH)
    {
        pString[NewCharLoop] = 0;
        NewCharLoop++;
    }
}

void CMessages::AddMessageWithNumber(char *pText, UInt32 Duration, UInt16 Colour,
                                     Int32 NumToInsert, Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4,
                                     Int32 NumToInsert5, Int32 NumToInsert6, bool bAddToPrevBriefs)
{
    Int16 Index;
    char TestString[MAX_MESSAGE_LENGTH * 2];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    Index = 0;
    while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BRIEF_MESSAGES)
    {
        BriefMessages[Index].pMessage = pText;
        BriefMessages[Index].Colour = Colour;
        BriefMessages[Index].Duration = Duration;
        BriefMessages[Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BriefMessages[Index].NumberToInsert = NumToInsert;
        BriefMessages[Index].NumberToInsert2 = NumToInsert2;
        BriefMessages[Index].NumberToInsert3 = NumToInsert3;
        BriefMessages[Index].NumberToInsert4 = NumToInsert4;
        BriefMessages[Index].NumberToInsert5 = NumToInsert5;
        BriefMessages[Index].NumberToInsert6 = NumToInsert6;
        BriefMessages[Index].pShortMessage = NULL;
        BriefMessages[Index].bAddToPreviousBriefs = bAddToPrevBriefs;

        if (Index == 0 && bAddToPrevBriefs)
        {
            AddToPreviousBriefArray(
 BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, BriefMessages[0].pShortMessage);
        }
    }
}

void CMessages::AddMessageJumpQWithNumber(char *pText, UInt32 Duration, UInt16 Colour, Int32 NumToInsert,
                                          Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4,
                                          Int32 NumToInsert5, Int32 NumToInsert6, bool bAddToPrevBriefs)
{
    char TestString[MAX_MESSAGE_LENGTH * 2];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    BriefMessages[0].pMessage = pText;
    BriefMessages[0].Colour = Colour;
    BriefMessages[0].Duration = Duration;
    BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BriefMessages[0].NumberToInsert = NumToInsert;
    BriefMessages[0].NumberToInsert2 = NumToInsert2;
    BriefMessages[0].NumberToInsert3 = NumToInsert3;
    BriefMessages[0].NumberToInsert4 = NumToInsert4;
    BriefMessages[0].NumberToInsert5 = NumToInsert5;
    BriefMessages[0].NumberToInsert6 = NumToInsert6;
    BriefMessages[0].pShortMessage = NULL;
    BriefMessages[0].bAddToPreviousBriefs = bAddToPrevBriefs;

    if (bAddToPrevBriefs)
    {
        AddToPreviousBriefArray(pText, NumToInsert, NumToInsert2, NumToInsert3,
                                NumToInsert4, NumToInsert5, NumToInsert6, NULL);
    }
}

void CMessages::AddBigMessageWithNumber(char *pText, UInt32 Duration, UInt16 Row, Int32 NumToInsert,
                                        Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5,
                                        Int32 NumToInsert6)
{
    char TestString[MAX_MESSAGE_LENGTH * 2];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    BIGMessages[Row][0].pMessage = pText;
    BIGMessages[Row][0].Colour = 0;
    BIGMessages[Row][0].Duration = Duration;
    BIGMessages[Row][0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BIGMessages[Row][0].NumberToInsert = NumToInsert;
    BIGMessages[Row][0].NumberToInsert2 = NumToInsert2;
    BIGMessages[Row][0].NumberToInsert3 = NumToInsert3;
    BIGMessages[Row][0].NumberToInsert4 = NumToInsert4;
    BIGMessages[Row][0].NumberToInsert5 = NumToInsert5;
    BIGMessages[Row][0].NumberToInsert6 = NumToInsert6;
    BIGMessages[Row][0].pShortMessage = NULL;
}

void CMessages::AddBigMessageWithNumberQ(char *pText, UInt32 Duration, UInt16 Row, Int32 NumToInsert,
                                         Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5,
                                         Int32 NumToInsert6)
{
    Int16 Index;
    char TestString[MAX_MESSAGE_LENGTH * 2];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    Index = 0;
    while (Index < MAX_NUM_BIG_MESSAGES && BIGMessages[Row][Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BIG_MESSAGES)
    {
        BIGMessages[Row][Index].pMessage = pText;
        BIGMessages[Row][Index].Colour = 0;
        BIGMessages[Row][Index].Duration = Duration;
        BIGMessages[Row][Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BIGMessages[Row][Index].NumberToInsert = NumToInsert;
        BIGMessages[Row][Index].NumberToInsert2 = NumToInsert2;
        BIGMessages[Row][Index].NumberToInsert3 = NumToInsert3;
        BIGMessages[Row][Index].NumberToInsert4 = NumToInsert4;
        BIGMessages[Row][Index].NumberToInsert5 = NumToInsert5;
        BIGMessages[Row][Index].NumberToInsert6 = NumToInsert6;
        BIGMessages[Row][Index].pShortMessage = NULL;
    }
}

void CMessages::AddMessageWithString(char *pText, UInt32 Duration, UInt16 Colour, char *pShortText,
                                     bool bAddToPrevBriefs)
{
    Int16 Index;
    char TestString[MAX_MESSAGE_LENGTH * 2];

    GxtStringCopy(TestString, pText, MAX_MESSAGE_LENGTH);
    InsertStringInString(TestString, pShortText);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    Index = 0;
    while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BRIEF_MESSAGES)
    {
        BriefMessages[Index].pMessage = pText;
        BriefMessages[Index].Colour = Colour;
        BriefMessages[Index].Duration = Duration;
        BriefMessages[Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BriefMessages[Index].NumberToInsert = -1;
        BriefMessages[Index].NumberToInsert2 = -1;
        BriefMessages[Index].NumberToInsert3 = -1;
        BriefMessages[Index].NumberToInsert4 = -1;
        BriefMessages[Index].NumberToInsert5 = -1;
        BriefMessages[Index].NumberToInsert6 = -1;
        BriefMessages[Index].pShortMessage = pShortText;
        BriefMessages[Index].bAddToPreviousBriefs = bAddToPrevBriefs;

        if (Index == 0 && bAddToPrevBriefs)
        {
            AddToPreviousBriefArray(
 BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, BriefMessages[0].pShortMessage);
        }
    }
}

void CMessages::AddMessageJumpQWithString(char *pText, UInt32 Duration, UInt16 Colour, char *pShortText,
                                          bool bAddToPrevBriefs)
{
    char TestString[MAX_MESSAGE_LENGTH * 2];

    GxtStringCopy(TestString, pText, MAX_MESSAGE_LENGTH);
    InsertStringInString(TestString, pShortText);
    InsertPlayerControlKeysInString(TestString);
    GetGxtStringLength(TestString);

    BriefMessages[0].pMessage = pText;
    BriefMessages[0].Colour = Colour;
    BriefMessages[0].Duration = Duration;
    BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BriefMessages[0].NumberToInsert = -1;
    BriefMessages[0].NumberToInsert2 = -1;
    BriefMessages[0].NumberToInsert3 = -1;
    BriefMessages[0].NumberToInsert4 = -1;
    BriefMessages[0].NumberToInsert5 = -1;
    BriefMessages[0].NumberToInsert6 = -1;
    BriefMessages[0].pShortMessage = pShortText;
    BriefMessages[0].bAddToPreviousBriefs = bAddToPrevBriefs;

    if (bAddToPrevBriefs)
    {
        AddToPreviousBriefArray(pText, -1, -1, -1, -1, -1, -1, pShortText);
    }
}

// PC's own form of Android's: the else arm shifts the briefs with CopyIndex copied from Index (the original's
// `mov edx, edi`), which leaves Index free of the rep movsd and keeps it in edi. The loop tests the flag at its top
// (libGTASA's row 1190 at each pass), so it is a while on a flag set first, not a do-while; same bytes
void CMessages::ClearThisPrint(char *pText)
{
    Int16 CopyIndex, Index;
    Bool8 bAStringHasBeenCleared, bStringsMatch;
    char *HandyBriefPointer, *HandyTextToClearPointer;

    bAStringHasBeenCleared = true;

    while (bAStringHasBeenCleared)
    {
        bAStringHasBeenCleared = false;
        bStringsMatch = false;
        Index = 0;

        while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL && !bStringsMatch)
        {
            HandyBriefPointer = BriefMessages[Index].pMessage;
            HandyTextToClearPointer = pText;

            while (*HandyBriefPointer == *HandyTextToClearPointer && !bStringsMatch)
            {
                HandyBriefPointer++;
                HandyTextToClearPointer++;

                if (*HandyTextToClearPointer == 0 && *HandyBriefPointer == 0)
                {
                    bStringsMatch = true;
                    bAStringHasBeenCleared = true;
                }
            }

            if (!bStringsMatch)
                Index++;
        }

        if (bStringsMatch)
        {
            if (Index == 0)
            {
                BriefMessages[0].pMessage = NULL;

                CopyIndex = 0;
                while (CopyIndex < MAX_NUM_BRIEF_MESSAGES - 1 && BriefMessages[CopyIndex + 1].pMessage != NULL)
                {
                    BriefMessages[CopyIndex] = BriefMessages[CopyIndex + 1];
                    CopyIndex++;
                }

                BriefMessages[CopyIndex].pMessage = NULL;

                BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();

                if (BriefMessages[0].pMessage != NULL && BriefMessages[0].bAddToPreviousBriefs)
                {
                    AddToPreviousBriefArray(BriefMessages[0].pMessage,
                                            BriefMessages[0].NumberToInsert, BriefMessages[0].NumberToInsert2,
                                            BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                                            BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6,
                                            BriefMessages[0].pShortMessage);
                }
            }
            else
            {
                BriefMessages[Index].pMessage = NULL;

                CopyIndex = Index;
                while (CopyIndex < MAX_NUM_BRIEF_MESSAGES - 1 && BriefMessages[CopyIndex + 1].pMessage != NULL)
                {
                    BriefMessages[CopyIndex] = BriefMessages[CopyIndex + 1];
                    CopyIndex++;
                }

                BriefMessages[CopyIndex].pMessage = NULL;
            }
        }
    }
}

// PC's own form of Android's: the else arm shifts the row with CopyIndex copied from Index (the original's
// `mov edx, edi`), which leaves Index free of the rep movsd and keeps RowIndex in edx. The loop tests the flag at its
// top (libGTASA's row 1280 at each pass) and the DWARF's flags are const 1, as a while on a flag set first gives; same
// bytes as the do-while
void CMessages::ClearThisBigPrint(char *pText)
{
    Int16 CopyIndex, Index, RowIndex;
    Bool8 bAStringHasBeenCleared, bStringsMatch;
    char *HandyTextToClearPointer, *HandyBIGPointer;

    bAStringHasBeenCleared = true;

    while (bAStringHasBeenCleared)
    {
        bAStringHasBeenCleared = false;
        bStringsMatch = false;
        RowIndex = 0;
        Index = 0;

        while (RowIndex < NUM_BIG_MESSAGE_ROWS && Index < MAX_NUM_BIG_MESSAGES && !bStringsMatch)
        {
            if (BIGMessages[RowIndex][Index].pMessage != NULL)
            {
                HandyBIGPointer = BIGMessages[RowIndex][Index].pMessage;
                HandyTextToClearPointer = pText;

                while (*HandyBIGPointer == *HandyTextToClearPointer && !bStringsMatch)
                {
                    HandyBIGPointer++;
                    HandyTextToClearPointer++;

                    if (*HandyTextToClearPointer == 0 && *HandyBIGPointer == 0)
                    {
                        bStringsMatch = true;
                        bAStringHasBeenCleared = true;
                    }
                }
            }

            if (!bStringsMatch)
            {
                Index++;
                if (Index == MAX_NUM_BIG_MESSAGES)
                {
                    Index = 0;
                    RowIndex++;
                }
            }
        }

        if (bStringsMatch)
        {
            if (Index == 0)
            {
                BIGMessages[RowIndex][0].pMessage = NULL;

                CopyIndex = 0;
                while (CopyIndex < MAX_NUM_BIG_MESSAGES - 1 && BIGMessages[RowIndex][CopyIndex + 1].pMessage != NULL)
                {
                    BIGMessages[RowIndex][CopyIndex] = BIGMessages[RowIndex][CopyIndex + 1];
                    CopyIndex++;
                }

                BIGMessages[RowIndex][CopyIndex].pMessage = NULL;

                BIGMessages[RowIndex][0].WhenStarted = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                BIGMessages[RowIndex][Index].pMessage = NULL;

                CopyIndex = Index;
                while (CopyIndex < MAX_NUM_BIG_MESSAGES - 1 && BIGMessages[RowIndex][CopyIndex + 1].pMessage != NULL)
                {
                    BIGMessages[RowIndex][CopyIndex] = BIGMessages[RowIndex][CopyIndex + 1];
                    CopyIndex++;
                }

                BIGMessages[RowIndex][CopyIndex].pMessage = NULL;
            }
        }
    }
}

void CMessages::ClearThisBigPrintNow(UInt32 Row)
{
    if (BIGMessages[Row][0].pMessage != NULL)
    {
        ClearThisBigPrint(BIGMessages[Row][0].pMessage);
    }

    CHud::m_BigMessage[Row][0] = 0;
    BigMessageInUse[Row] = 0.0f;
}

void CMessages::ClearAllMessagesDisplayedByGame(bool8 bIgnoreMissionTitle)
{
    ClearMessages(bIgnoreMissionTitle);
    ClearPreviousBriefArray();
    CHud::GetRidOfAllHudMessages(bIgnoreMissionTitle);
}
