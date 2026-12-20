#include "localisation.h"
#include "../FrontEnd/Frontend.h"
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif

bool8 CLocalisation::frenchGame;
bool8 CLocalisation::germanGame;
bool8 CLocalisation::nastyGame;

void CLocalisation::Initialise()
{
    nastyGame = true;
    germanGame = false;
    frenchGame = false;
}

void CLocalisation::SetNormalGame()
{
    nastyGame = true;
    frenchGame = false;
    germanGame = false;
}

void CLocalisation::SetFrenchGame()
{
    frenchGame = true;
    germanGame = false;
    nastyGame = true;
}

void CLocalisation::SetGermanGame()
{
    germanGame = true;
    frenchGame = false;
    nastyGame = false;
}

// The getters return their flags as 0 or 1 (the bool8 is compared with 0)
bool8 CLocalisation::GermanGame()
{
    if (germanGame)
        return true;
    return false;
}

bool8 CLocalisation::FrenchGame()
{
    if (frenchGame)
        return true;
    return false;
}

bool8 CLocalisation::Metric()
{
    if (FrontEndMenuManager.m_PrefsLanguage == LANGUAGE_ENGLISH)
        return false;
    return true;
}

bool8 CLocalisation::Blood()
{
    return true;
}

bool8 CLocalisation::Porn()
{
    return true;
}

bool8 CLocalisation::ScreamsFromKills()
{
    if (germanGame)
        return false;
    return true;
}

bool8 CLocalisation::Prostitutes()
{
    return true;
}

// unlike the rest, this one's true here whatever nastyGame is
bool8 CLocalisation::KickingWhenDown()
{
    return true;
}

bool8 CLocalisation::ShootLimbs()
{
    if (!nastyGame)
        return false;
#ifdef PLATFORM_PSP
    if (pspTune.gore == 0)  // (gore in psp_settings.txt)
        return false;
#endif
    return true;
}

bool8 CLocalisation::KnockDownPeds()
{
    if (!nastyGame)
        return false;
    return true;
}

bool8 CLocalisation::KillFrenzy()
{
    if (!nastyGame)
        return false;
    return true;
}

bool8 CLocalisation::StealFromDeadPed()
{
    if (!nastyGame)
        return false;
    return true;
}

bool8 CLocalisation::KillPeds()
{
    if (!nastyGame)
        return false;
    return true;
}

bool8 CLocalisation::PedsOnFire()
{
    if (!nastyGame)
        return false;
    return true;
}
