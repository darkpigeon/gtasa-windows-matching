#include "worldscan.h"
// the original's file works out Camera.h's MIN_HORIZONTAL_ACCEL at startup (855550, #383)
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Maths/Maths.h"

// real name unknown: named from its use in CWorldScan::ScanWorld, as Android's worldscan.cpp names it (was 4)
#define MAX_EXTRA_BLOCKS 4

Int32 NumExtraBlocks;
Int32 ExtraBlocksX[MAX_EXTRA_BLOCKS];
Int32 ExtraBlocksY[MAX_EXTRA_BLOCKS];

float CalcNewDeltaVal(RwV2d *pStartPoint, RwV2d *pEndPoint)
{
    return (pEndPoint->x - pStartPoint->x) / (pEndPoint->y - pStartPoint->y);
}

// Matched (asm13, 2026-11-16) with brackets round the i == iHighestY arm's Floor argument (was FAKEMATCH #2749): the
// bracket's pseudo-instruction stops that arm's sunk match at its fsub, so the outer else's two arms merge first and
// this copy keeps its own fld/fsub, sharing only from `sub esp, 8` on, as near4 below found the original does.
// (asm12, 2026-11-16) SecuROM patched one instruction here, `mov byte ptr [esp+38h], 0` at 72caf4 (a `jmp` to its stub
// in the cracked exe, tools/securom/rewritten.csv 72caf4-72caf9), and this draft already gives our base's restored bytes for
// it; a patched function is cl's everywhere else (#2526), so the sunk-merge order below is the source's (no
// --equivalent).
// (asm5, 2026-11-15) Gotos don't delay the i == iHighestY arm's sunk: its copy ending in `goto` a label after the
// outer else, or the copy written after the outer else and reached by a goto, all give 485 bytes (order regs keeps
// the copy right after the loop).
// (asm3, 2026-11-15) An invented debug reader as #2550's shared statement (`bool bDebug = false;` and `if (bDebug)
// HitFunc(tempLeftValue, i);`) after the i == iHighestY arm's if/else, in its else arm, after the outer else's, or two
// of those: all 485 bytes as before, so the flag folds before cross-jumping and leaves no join.
// (steamdr, 2026-11-15) VC10 against Steam's 75f180 (a likely pair) from this text: 1 byte, after the edge copies Steam
// loads the local ([ebp-28h]) before the global, VC10 the other way round. No form tested.
// (fresh2, 2026-11-15) line-diff (libGTASA rows) has the four nested `if (delta test) { if (temp test) ... }` blocks
// (the two before the loop and the two after each edge's walk) as one `if (delta test && temp test)` line each, as
// Android writes them. They now are, and the code is the same (4 masked). The last difference is still the order of the
// two `merge sunk`s, and the late layout pass (#2602) does nothing in ours (no pull, move or copy line). #2550's lever
// (a shared statement after an inner if/else delays that arm's `sunk` by a pass) is the only known way to swap two sunk
// merges, so the i == iHighestY branch's `sunk` would have to wait for the outer else's. A dead statement there
// (`difference = 0.0f;`, `left = left;`) leaves no block and changes nothing, and the branch has no natural shared
// statement. Kept as before: the `i == Floor(...)` loop tests (Android's `Floor(...) == i` is 5-6 masked).
// (idajmp, 2026-11-14) sunk (1075353a) matches the two regions from their ends in any order; a region runs back from
// the jmp and from its label to the previous jcc (or 30 instructions), through labels and unconditional jmps. So the
// i == iHighestY arm's jmp, first in the walk, takes `fld; fsub` with the rest whenever the end label's region ends in
// the minus arm; a `?:` or a local for the Floor argument still gives n=9, and with the plain arm falling in instead
// the two `fld; fsub; jmp` copies tail-merge (the arm's copy is after the loop's exit jmp, so it's always the one
// deleted). The original's layout needs the L side to end at `sub esp, 8` when that jump's sunk runs: not found.
// (w8g, 2026-11-14) The original's tail (72d376-72d3a8): the i == iHighestY copy keeps `fld; fsub; jmp 72d395`, then
// the outer else's `<` arm is `fld; jmp 72d395` and its other arm falls through (`fld; fsub; 72d395: sub esp, 8; ...`),
// so that arm took the plain arm's tail first. Y5e's arm orders, none of which gets there: the outer else as `if
// (leftDelta >= 0.0f) minus else plain` (7 masked: test ah, 1 / jne, the minus arm first and the i == iHighestY copy
// still merged whole) or `if (!(leftDelta < 0.0f))` (7: test ah, 5 / jnp, the same layout); the i == iHighestY arm as
// `if (leftDelta >= 0.0f) copy else loop` (6: test ah, 1 / je). Every form with the original's layout has the i ==
// iHighestY jmp first in instruction order, so the merge order isn't an arm order.
// (near4, 2026-11-14) The last difference is the order of two `merge sunk` cross-jumps (block-layout log). The jump
// optimiser (10755fcc) walks the instructions in order and tries `sunk` (1075353a) on each jmp; that matches backwards
// from the jump and from its label, each walk running through labels (10753652 stops at C2's kinds 23, 24, 26 and 16,
// some calls, or after 30 instructions). Here the jmp ending the i == iHighestY arm (line 292) comes first and takes
// the whole `Floor(leftValue - leftDelta)` copy before the end label (n=9, into the outer else's minus arm); the
// original instead first merges the outer else's two arms (our n=6 at@296), and the i == iHighestY copy then only
// shares from `sub esp, 8` on. So presumably its jump was skipped on the first pass (its label not yet the end label,
// or a label with nothing before it) and merged on a later one. The right side merges as ours does, so the left side's
// source differs from the right's there. Not fixed: the outer else as `else if`, the general case's last test as one
// `&&`, `;` after the outer else, the outer if's arms swapped (28 masked).
// (steam3, 2026-11-14) Steam's VC10 build (75f180, `likely` pair: same calls and shape, 1027 against VC10's 1026
// instructions) settles (1) and (3) below: VC10 68 -> 2 differing instructions against Steam, cl 13 25 -> 4 masked.
// Steam increments count at the top of each edge loop's body (`xor eax, eax` before the loop, `inc eax` at its top,
// stored to the slot and compared after the Floor test), so `count++;` first in the body and `count < NumHullPoints`
// in the test; Steam copies lowest into a register for nextRight before the left loop, so nextRight = lowest is set
// next to nextLeft = lowest (both loops then are Steam's, and cl 13's count is the original's); and Steam compares the
// row counter's own slot with no copy from iLowestY, so the row loop's counter is the Floor of lowestY itself (i here).
// libGTASA's rows still have Android's `iLowestY = ` (line 223) and `++count` in the test (238, 249), so the PC source
// differs from Android's there. Left (cl 13): only (2) below, the i == iHighestY arm's `Floor(leftValue - leftDelta)`
// merged whole into the outer else's copy where the original keeps its own fld/fsub (the right side's twin merges as
// the original does). Not fixed by swapping the outer else's arms, the inner arm's, the first arm's, or the outer else
// as one Floor of a ternary.
// (tri5, 2026-11-13: source) The first difference is NumHullPoints' slot, but what's left is the shape of the do-while
// tests below (front end), not a back-end stage.
// Android's, and its shape, but for the first loop: the original copies the points down with C3 < NumPoints - 1 and
// only then decrements NumPoints (its loop bound NumPoints - 1 kept in edi and decremented with it, NumPoints stored back
// to its argument slot), where Android decrements first. That took it from 2284 bytes (0xae0) to 1764 (0xaf0 against
// the original's 0xb00), with the first 0x170 bytes matching, the convex hull's loops included.
// (solo25, 2026-11-14) 1764 bytes (195 instructions by shape, masked) to 1001 (26), the frame and the block order now
// the original's, from four changes the original's code and libGTASA's line table show:
// - the edge-walking do-whiles test with && (two branches in the original, the Floor compare first: a bitwise & gives
//   neg/sbb/setl here), with ++count in the test, where libGTASA's line table has the increment (line 238);
// - in the row loop the general case comes first, `if (i != iHighestY)`: libGTASA has it on lines 315-335 and the
//   i == iHighestY case on 341-351, and this binary lays them out in that order;
// - leftValue (rightValue) = HullPoints[left].x is inside the do-while, as libGTASA's line 326 loads it into leftValue's
//   register there and this binary stores it to leftValue's slot in the loop, and not after it;
// - the clamps compare the running value first, `if (tempLeftValue > (int32)Floor(x)) tempLeftValue = Floor(x)` and
//   `while (i == ...)`, as this binary's compares have it (cl keeps a compare's source order); MIN(Floor(x), temp)
//   gave cmp eax, [temp].
// Left: (1) count: the original keeps it in eax from 0 and increments it at the top of each edge loop, stored to its slot,
// where this increments it in the test; count++ at the top of the body (and count < NumHullPoints in the test) gives
// the original's placement but count takes edi from lowest and the frame grows to 0x64 (1613 bytes). (2) In the
// i == iHighestY case, Floor(leftValue - leftDelta) is merged whole into the outer else's copy (merge sunk n=9), where the
// original keeps its own fld/fsub and shares only the floor call; the outer else as one Floor(leftDelta < 0.0f ? ...)
// changes nothing. (3) i = iLowestY is a load and store through eax where the original has no copy (same slot); a for
// loop changes nothing, and i = iLowestY next to iLowestY's Floor gives i a slot of its own (941 bytes, frame 0x64).
// (4) NumPoints' reload is scheduled after the copy-down loop's last instruction, before it in the original.
void CWorldScan::ScanWorld(RwV2d *Points, Int32 NumPoints, void (*HitFunc)(Int32, Int32))
{
    bool bFrustumPointAllreadyFound[MAX_WORLDSCAN_POINTS] = {false, false, false, false, false};
    Int32 C2, C3, C, NumHullPoints;
    RwV2d HullPoints[MAX_WORLDSCAN_POINTS];

    // remove points that are on top of each other
    for (C = 0; C < NumPoints - 1; C++)
    {
        for (C2 = C + 1; C2 < NumPoints; C2++)
        {
            if (Points[C].x == Points[C2].x && Points[C].y == Points[C2].y)
            {
                for (C3 = C2; C3 < NumPoints - 1; C3++)
                {
                    Points[C3].x = Points[C3 + 1].x;
                    Points[C3].y = Points[C3 + 1].y;
                }

                NumPoints--;
                C2--;
            }
        }
    }

    // find the convex hull, starting with the point with the smallest y
    Int32 CurrentIndex = 0;
    float SmallestY = Points[0].y;

    for (C = 1; C < NumPoints; C++)
    {
        if (Points[C].y < SmallestY)
        {
            SmallestY = Points[C].y;
            CurrentIndex = C;
        }
    }

    HullPoints[0].x = Points[CurrentIndex].x;
    HullPoints[0].y = Points[CurrentIndex].y;
    bFrustumPointAllreadyFound[CurrentIndex] = true;
    NumHullPoints = 1;

    float CurrentAngle = 0.0f;

    while (true)
    {
        float SmallestAngleDiff = WORLDSCAN_ANGLE_DIFF_INIT;
        Int32 CandidateIndex;

        for (C = 0; C < NumPoints; C++)
        {
            if (C != CurrentIndex)
            {
                float Angle =
                    CGeneral::GetATanOfXY(Points[C].x - Points[CurrentIndex].x, Points[C].y - Points[CurrentIndex].y);
                float AngleDiff = Angle - CurrentAngle;
                while (AngleDiff < 0.0f)
                    AngleDiff += TWOPI;
                while (AngleDiff >= TWOPI)
                    AngleDiff -= TWOPI;
                if (AngleDiff < SmallestAngleDiff)
                {
                    SmallestAngleDiff = AngleDiff;
                    CandidateIndex = C;
                }
            }
        }

        if (bFrustumPointAllreadyFound[CandidateIndex])
            break;

        HullPoints[NumHullPoints].x = Points[CandidateIndex].x;
        HullPoints[NumHullPoints].y = Points[CandidateIndex].y;
        bFrustumPointAllreadyFound[CandidateIndex] = true;
        NumHullPoints++;
        CurrentAngle += SmallestAngleDiff;
        CurrentIndex = CandidateIndex;
    }

    if (NumHullPoints < 3)
        return;

    // scan the hull
    int32 lowest = 0, highest = 0;
    int32 left, right, nextLeft, nextRight;
    float lowestY = HullPoints[0].y;
    float highestY = HullPoints[0].y;
    int32 iHighestY;
    float leftDelta, rightDelta;
    float leftValue, rightValue;
    int32 tempLeftValue = WORLDSCAN_EXTENT_INIT, tempRightValue = -WORLDSCAN_EXTENT_INIT;
    int32 count;
    float difference;
    int32 i;

    for (i = 1; i < NumHullPoints; i++)
    {
        if (HullPoints[i].y < lowestY)
        {
            lowest = i;
            lowestY = HullPoints[i].y;
        }
        else if (HullPoints[i].y > highestY)
        {
            highest = i;
            highestY = HullPoints[i].y;
        }
    }

    i = CMaths::Floor(lowestY);
    iHighestY = CMaths::Floor(highestY);

    nextLeft = lowest;
    nextRight = lowest;
    count = 0;
    do
    {
        count++;
        left = nextLeft;
        nextLeft = left - 1;
        if (nextLeft < 0)
            nextLeft = NumHullPoints - 1;
        if (HullPoints[left].x < tempLeftValue)
            tempLeftValue = CMaths::Floor(HullPoints[left].x);
    } while ((int32)CMaths::Floor(HullPoints[left].y) == (int32)CMaths::Floor(HullPoints[nextLeft].y) &&
             count < NumHullPoints);

    count = 0;
    do
    {
        count++;
        right = nextRight;
        nextRight = right + 1;
        if (nextRight == NumHullPoints)
            nextRight = 0;
        if (HullPoints[right].x > tempRightValue)
            tempRightValue = CMaths::Floor(HullPoints[right].x);
    } while ((int32)CMaths::Floor(HullPoints[right].y) == (int32)CMaths::Floor(HullPoints[nextRight].y) &&
             count < NumHullPoints);

    difference = CMaths::Ceil(HullPoints[right].y) - HullPoints[right].y;
    rightValue = HullPoints[right].x;
    rightDelta = CalcNewDeltaVal(&HullPoints[right], &HullPoints[nextRight]);
    rightValue += difference * rightDelta;
    difference = CMaths::Ceil(HullPoints[left].y) - HullPoints[left].y;
    leftValue = HullPoints[left].x;
    leftDelta = CalcNewDeltaVal(&HullPoints[left], &HullPoints[nextLeft]);
    leftValue += difference * leftDelta;

    if (i != iHighestY)
    {
        if (leftDelta < 0.0f && tempLeftValue > (int32)CMaths::Floor(leftValue))
            tempLeftValue = CMaths::Floor(leftValue);
        if (rightDelta >= 0.0f && tempRightValue < (int32)CMaths::Floor(rightValue))
            tempRightValue = CMaths::Floor(rightValue);
    }

    while (i <= iHighestY)
    {
        for (C = tempLeftValue; C <= tempRightValue; C++)
        {
            HitFunc(C, i);

            for (Int32 Ex = 0; Ex < NumExtraBlocks; Ex++)
            {
                if (C == ExtraBlocksX[Ex] && i == ExtraBlocksY[Ex])
                {
                    for (Int32 R = Ex; R < NumExtraBlocks - 1; R++)
                    {
                        ExtraBlocksX[R] = ExtraBlocksX[R + 1];
                        ExtraBlocksY[R] = ExtraBlocksY[R + 1];
                    }
                    NumExtraBlocks--;
                    Ex = MAX_EXTRA_BLOCKS;
                }
            }
        }

        rightValue += rightDelta;
        leftValue += leftDelta;
        i++;

        if (i == (int32)CMaths::Floor(HullPoints[nextLeft].y))
        {
            if (i != iHighestY)
            {
                if (leftDelta < 0.0f)
                    tempLeftValue = CMaths::Floor(HullPoints[nextLeft].x);
                else
                    tempLeftValue = CMaths::Floor(leftValue - leftDelta);

                do
                {
                    left = nextLeft;
                    nextLeft = left - 1;
                    if (nextLeft < 0)
                        nextLeft = NumHullPoints - 1;
                    leftValue = HullPoints[left].x;
                    if (tempLeftValue > (int32)CMaths::Floor(leftValue))
                        tempLeftValue = CMaths::Floor(leftValue);
                } while (i == (int32)CMaths::Floor(HullPoints[nextLeft].y));

                leftDelta = CalcNewDeltaVal(&HullPoints[left], &HullPoints[nextLeft]);
                difference = CMaths::Ceil(HullPoints[left].y) - HullPoints[left].y;
                leftValue += difference * leftDelta;

                if (leftDelta < 0.0f && tempLeftValue > (int32)CMaths::Floor(leftValue))
                    tempLeftValue = CMaths::Floor(leftValue);
            }
            else
            {
                if (leftDelta < 0.0f)
                {
                    do
                    {
                        tempLeftValue = CMaths::Floor(HullPoints[nextLeft].x);
                        left = nextLeft;
                        nextLeft = left - 1;
                        if (nextLeft < 0)
                            nextLeft = NumHullPoints - 1;
                    } while (tempLeftValue > (int32)CMaths::Floor(HullPoints[nextLeft].x));
                }
                else
                {
                    // the brackets keep this copy's fld/fsub out of the first sunk merge
                    tempLeftValue = CMaths::Floor((leftValue - leftDelta));
                }
            }
        }
        else
        {
            if (leftDelta < 0.0f)
                tempLeftValue = CMaths::Floor(leftValue);
            else
                tempLeftValue = CMaths::Floor(leftValue - leftDelta);
        }

        if (i == (int32)CMaths::Floor(HullPoints[nextRight].y))
        {
            if (i != iHighestY)
            {
                if (rightDelta >= 0.0f)
                    tempRightValue = CMaths::Floor(HullPoints[nextRight].x);
                else
                    tempRightValue = CMaths::Floor(rightValue - rightDelta);

                do
                {
                    right = nextRight;
                    nextRight = right + 1;
                    if (nextRight == NumHullPoints)
                        nextRight = 0;
                    rightValue = HullPoints[right].x;
                    if (tempRightValue < (int32)CMaths::Floor(rightValue))
                        tempRightValue = CMaths::Floor(rightValue);
                } while (i == (int32)CMaths::Floor(HullPoints[nextRight].y));

                rightDelta = CalcNewDeltaVal(&HullPoints[right], &HullPoints[nextRight]);
                difference = CMaths::Ceil(HullPoints[right].y) - HullPoints[right].y;
                rightValue += difference * rightDelta;

                if (rightDelta >= 0.0f && tempRightValue < (int32)CMaths::Floor(rightValue))
                    tempRightValue = CMaths::Floor(rightValue);
            }
            else
            {
                if (rightDelta >= 0.0f)
                {
                    do
                    {
                        tempRightValue = CMaths::Floor(HullPoints[nextRight].x);
                        right = nextRight;
                        nextRight = right + 1;
                        if (nextRight == NumHullPoints)
                            nextRight = 0;
                    } while (tempRightValue < (int32)CMaths::Floor(HullPoints[nextRight].x));
                }
                else
                {
                    tempRightValue = CMaths::Floor(rightValue - rightDelta);
                }
            }
        }
        else
        {
            if (rightDelta >= 0.0f)
                tempRightValue = CMaths::Floor(rightValue);
            else
                tempRightValue = CMaths::Floor(rightValue - rightDelta);
        }
    }

    for (Int32 E = 0; E < NumExtraBlocks; E++)
    {
        HitFunc(ExtraBlocksX[E], ExtraBlocksY[E]);
    }

    NumExtraBlocks = 0;
}

void CWorldScan::SetExtraRectangleToScan(float MinX, float MaxX, float MinY, float MaxY)
{
    Int32 X, Y;

    for (X = CMaths::Floor(MinX); X < (Int32)CMaths::Ceil(MaxX); X++)
    {
        for (Y = CMaths::Floor(MinY); Y < (Int32)CMaths::Ceil(MaxY); Y++)
        {
            ExtraBlocksX[NumExtraBlocks] = X;
            ExtraBlocksY[NumExtraBlocks] = Y;
            NumExtraBlocks++;
        }
    }
}
