#include "GenericGameStorage.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/pickups.h"
#include "../Control/script.h"
#include "../Control/tag.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/ropes.h"
#include "../Core/zones.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../Text/text.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851b70-851c10, #383)
#include "../Vehicles/handlingMgr.h"

// the file's .data (8d2bd4-8d2be4), Android's, in its order
UInt32 TimeToStayFadedBeforeFadeOut = 1750;  // #4452: in ms, Android's literal
char CGenericGameStorage::ms_BlockTagName[SAVE_BLOCK_TAG_LENGTH + 1] = "BLOCK";
uint32 CGenericGameStorage::ms_WorkBufferSize = SAVE_WORK_BUFFER_SIZE;

// the file's .bss (c15f60-c16f18). Under the precompiled header its plain globals come out in the reverse of the order
// they're first touched, and GenericGameStorage.h's inline bodies touch ms_Slots, ms_SlotFileName and ms_SlotSaveDate
// first; the zero-initialised ones come after the plain ones, in the order they're defined here. Both together give
// the original's order (the zero initialisers are class K, #3296)
UInt32 CGenericGameStorage::ms_CheckSum;
char CGenericGameStorage::ms_SaveFileNameJustSaved[MAX_PATH];
char CGenericGameStorage::ms_LoadFileName[SAVE_FILE_NAME_LENGTH];
char CGenericGameStorage::ms_LoadFileNameWithPath[SAVE_FILE_NAME_LENGTH];
char CGenericGameStorage::ms_SlotFileName[NUM_SAVE_SLOTS][MAX_PATH];
char CGenericGameStorage::ms_SlotSaveDate[NUM_SAVE_SLOTS][SAVE_SLOT_DATE_LENGTH];
// Android's (9 slots there), which nothing reads here either
char SlotSaveDate[NUM_SAVE_SLOTS][SAVE_SLOT_DATE_LENGTH] = {0};
char CGenericGameStorage::ms_ValidSaveName[MAX_PATH] = {0};
int32 CGenericGameStorage::ms_Slots[NUM_SAVE_SLOTS] = {0};
bool JustLoadedDontFadeInYet = false;
bool StillToFadeOut = false;
uint32 TimeStartedCountingForFade = 0;
int32 genericGameStorageUnreferencedWord = 0; // real name unknown: nothing refers to it, named from its place (was c16ee4)
uint8 *CGenericGameStorage::ms_WorkBuffer = NULL;
uint32 CGenericGameStorage::ms_WorkBufferPos = 0;
s_native CGenericGameStorage::ms_FileHandle = 0;
UInt32 CGenericGameStorage::ms_FilePos = 0;
UInt32 CGenericGameStorage::ms_FileSize = 0;
bool CGenericGameStorage::ms_bFailed = false;
bool CGenericGameStorage::ms_bLoading = false;

// libGTASA's DWARF has the call to GetSlotSaveDatePC here (line 109), where Android's text reads the array
char *GetSavedGameDateAndTime(int SlotNumber)
{
    return CGenericGameStorage::GetSlotSaveDatePC(SlotNumber);
}

CDate::CDate()
{
    Sec = 0;
    Min = 0;
    Hour = 0;
    Day = 0;
    Month = 0;
    Year = 0;
}

bool CDate::operator>(const CDate &RhsDate) const
{
    if (Year > RhsDate.Year)
    {
        return true;
    }
    else if (Year == RhsDate.Year)
    {
        if (Month > RhsDate.Month)
        {
            return true;
        }
        else if (Month == RhsDate.Month)
        {
            if (Day > RhsDate.Day)
            {
                return true;
            }
            else if (Day == RhsDate.Day)
            {
                if (Hour > RhsDate.Hour)
                {
                    return true;
                }
                else if (Hour == RhsDate.Hour)
                {
                    if (Min > RhsDate.Min)
                    {
                        return true;
                    }
                    else if (Min == RhsDate.Min)
                    {
                        if (Sec > RhsDate.Sec)
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CDate::operator<(const CDate &RhsDate) const
{
    if (Year < RhsDate.Year)
    {
        return true;
    }
    else if (Year == RhsDate.Year)
    {
        if (Month < RhsDate.Month)
        {
            return true;
        }
        else if (Month == RhsDate.Month)
        {
            if (Day < RhsDate.Day)
            {
                return true;
            }
            else if (Day == RhsDate.Day)
            {
                if (Hour < RhsDate.Hour)
                {
                    return true;
                }
                else if (Hour == RhsDate.Hour)
                {
                    if (Min < RhsDate.Min)
                    {
                        return true;
                    }
                    else if (Min == RhsDate.Min)
                    {
                        if (Sec < RhsDate.Sec)
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CDate::operator==(const CDate &RhsDate) const
{
    if (Year == RhsDate.Year && Month == RhsDate.Month && Day == RhsDate.Day && Hour == RhsDate.Hour &&
        Min == RhsDate.Min && Sec == RhsDate.Sec)
        return true;
    return false;
}

void CDate::PopulateDateFields(const char &SecPara, const char &MinPara, const char &HourPara, const char &DayPara,
                               const char &MonthPara, const short YearPara)
{
    Sec = SecPara;
    Min = MinPara;
    Hour = HourPara;
    Day = DayPara;
    Month = MonthPara;
    Year = YearPara;
}

void CGenericGameStorage::InitRadioStationPositionList()
{
}

UInt32 CGenericGameStorage::GetSavedRadioStationPosition(Int32 i)
{
    return 0;
}

void CGenericGameStorage::DoGameSpecificStuffAfterSucessLoad()
{
    TheText.Load(false);
    CCollision::SortOutCollisionAfterLoad();
    CStreaming::LoadSceneCollision(TheCamera.GetPosition());
    CStreaming::LoadScene(TheCamera.GetPosition());
    CStreaming::LoadAllRequestedModels(false);
    CGame::TidyUpMemory(true, false);
    JustLoadedDontFadeInYet = true;
    StillToFadeOut = true;
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    CTheScripts::Process();
    CTagManager::UpdateNumTagged();
    CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
    CPopCycle::Update();
    CStreaming::RemoveInappropriatePedModels();
    CGangWars::ClearSpecificZonesToTriggerGangWar();
    CGangWars::bTrainingMission = false;

    // libGTASA's DWARF has bSwitchOff here (no location: folded into the call), and its row 356:20 is the initialiser
    // after `\tbool bSwitchOff = `, with the call on the next line. Android's is bGangWarsActive != true; PC passes
    // bGangWarsActive itself
    bool bSwitchOff = CGangWars::bGangWarsActive;
    CTheZones::FillZonesWithGangColours(bSwitchOff);
}

void CGenericGameStorage::DoGameSpecificStuffBeforeSave()
{
    CRopes::Shutdown();
    CPickups::RemovePickupObjects();
    CWorld::Players[0].pPed->m_nHealth = MIN(CWorld::Players[0].MaxHealth, SAVE_PLAYER_HEALTH_CAP);
    CGangWars::EndGangWar(false);
    CStats::IncrementStat(TIMES_SAVED, 1.0f);
    CGameLogic::PassTime(SAVE_TIME_PASSED);
    CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;
    FindPlayerPed()->ResetSprintEnergy();
    FindPlayerPed()->SetWantedLevel(0);
    CGame::TidyUpMemory(true, false);
}

void CGenericGameStorage::InitNewSettingsAfterLoad()
{
}

bool CGenericGameStorage::RestoreForStartLoad()
{
    return false;
}
