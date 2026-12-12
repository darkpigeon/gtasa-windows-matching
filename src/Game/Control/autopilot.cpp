#include "autopilot.h"
#include "curves.h"
#include "pathfind.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
// for LANE_WIDTH, in the place of Android's LANEWIDTH (below)
#include "carctrl.h"

// ModifySpeed's TimeToLeaveLink (#4956): truncated as PC's once in this many milliseconds of the game clock, PC's 25 fps
// frame
#define RAILS_LEAVE_TRUNCATE_MS 40

// ModifySpeed's lane offsets use carctrl.h's LANE_WIDTH: libGTASA's columns give them a 10-character name (their `*`
// at column 35), the length of LANE_WIDTH, the same 5.4f (was Android's LANEWIDTH)

// As in the original, FindLinkPointer is called again for each OneWayLaneOffset. Unlike Android, each DirXb * 0.01f
// goes through pathfind.h's link-direction macro, whose brackets cl needs (without them it multiplies by the Int8
// before the 0.01f): libGTASA's rows put the whole product at the macro's one column
void CAutoPilot::ModifySpeed(float NewSpeed)
{
    float Interp;
    float OldDirX, OldDirY, NewDirX, NewDirY;

    NewSpeed = MAX(NewSpeed, AUTOPILOT_MIN_SPEED);

    Interp = (float)(CTimer::GetTimeInMilliseconds() - TimeToLeaveLink) / (float)TimeToGetToNextLink;

    ActualSpeed = NewSpeed;

    if (!ThePaths.IsRegionLoaded(OldLink))
        return;
    if (!ThePaths.IsRegionLoaded(NewLink))
        return;

    CCarPathLink *pOldLink = ThePaths.FindLinkPointer(OldLink);
    CCarPathLink *pNewLink = ThePaths.FindLinkPointer(NewLink);

    OldDirX = DIRB_TO_FLT(pOldLink->DirXb) * InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(pOldLink->DirYb) * InvertDirOldLink;
    NewDirX = DIRB_TO_FLT(pNewLink->DirXb) * InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(pNewLink->DirYb) * InvertDirNewLink;

    float OldLaneOffset = LANE_WIDTH * (OldLane + ThePaths.FindLinkPointer(OldLink)->OneWayLaneOffset());
    float NewLaneOffset = LANE_WIDTH * (NewLane + ThePaths.FindLinkPointer(NewLink)->OneWayLaneOffset());

    TimeToGetToNextLink = (1000.0f / ActualSpeed) *
                          CCurves::CalcSpeedScaleFactor(
                              CVector(pOldLink->GetCoorsX() + OldLaneOffset * OldDirY,
                                      pOldLink->GetCoorsY() - OldLaneOffset * OldDirX, 0.0f),
                              CVector(pNewLink->GetCoorsX() + NewLaneOffset * NewDirY,
                                      pNewLink->GetCoorsY() - NewLaneOffset * NewDirX, 0.0f),
                              DIRB_TO_FLT(pOldLink->DirXb) * InvertDirOldLink,
                              DIRB_TO_FLT(pOldLink->DirYb) * InvertDirOldLink,
                              DIRB_TO_FLT(pNewLink->DirXb) * InvertDirNewLink,
                              DIRB_TO_FLT(pNewLink->DirYb) * InvertDirNewLink);

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). TimeToLeaveLink is whole
    // milliseconds and PC truncates the exact time, which puts the car up to a millisecond of its link further on.
    // SlowCarOnRailsDownForTrafficAndLights calls this every frame while an on-rails car speeds up or slows down, so
    // the higher the frame rate the further such a car got ahead of its own speed: speeding up from a stop it covered
    // 5% more ground at 300 fps than at 25 fps and 8-9% more uncapped. The time is rounded to the nearest
    // millisecond instead, and truncated as PC's only on a frame that starts a new RAILS_LEAVE_TRUNCATE_MS of the game
    // clock (PC's 25 fps frame): every frame at 25 fps, so 25 fps is unchanged and other rates get 25 fps's share
    // (fpsTr) PC works the time out in floats (the x87 in RenderWare's single precision, SSE in the ports), and past
    // 2^24 ms of the game clock (4.7 hours; a save keeps its clock) a float holds it only to 2, 4, then 8 ms. So each
    // frame the speed changed the car was moved up to 4 ms of its link back or on: unseen at 25 fps, where a frame
    // moves it 40 ms, but at 500 fps a frame moves it 2 ms and the cars shook back and forth. And a car that had only
    // just entered its link (within a frame, so at high rates within a millisecond or two) got a time past the clock.
    // Interp's `Now - TimeToLeaveLink` is unsigned, so its Interp was then about 2^32 ms over the link's time: it was
    // put far off its curve, into other cars (both switched to physics, often stuck in each other), or raced through
    // a link a frame. That's "the traffic goes haywire" with the frame limiter off. Between the truncations the car's
    // share of its link is taken off the clock in whole milliseconds, and a time past the clock is the clock
    if (CTimer::IsNewStep(RAILS_LEAVE_TRUNCATE_MS))
        // the ports (#4427, ubG): a time past 2^31 (an Interp far out of 0-1 makes one: 3.8e9 and -8.1e9 were seen)
        // keeps PC's low 32 bits of __ftol2's 64-bit integer (dma.h's ClFtol), where x86's 32-bit conversion gives
        // 0x80000000 and arm64 saturates
        TimeToLeaveLink = (Int32)ClFtol(CTimer::GetTimeInMilliseconds() - Interp * TimeToGetToNextLink);
    else
        TimeToLeaveLink =
            CTimer::GetTimeInMilliseconds() - (Int32)ClFtol(CMaths::Floor(Interp * TimeToGetToNextLink + 0.5f));
    if (!CTimer::HasReached(TimeToLeaveLink))
        TimeToLeaveLink = CTimer::GetTimeInMilliseconds();
}

void CAutoPilot::RemoveOnePathNode()
{
    Int16 C;

    NumPathNodes--;
    for (C = 0; C < NumPathNodes; C++)
        aPathNodeList[C] = aPathNodeList[C + 1];
}
