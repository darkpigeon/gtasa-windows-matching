// Functions the matching build gave another function's code (config/aliases/, until #4873: a name of the game's,
// linked to the label of a function it shares an address with). The port has no labels, so each is a call to the function whose
// code it is. The one the port's link asks for:
//  - CMessages::AddMessage's GxtChar overload is the char one (69f0b0, once config/aliases/Game/Control/phones.csv): PC's
//    text is 8-bit, phones.cpp's strings are only typed GxtChar.
// (CAEMP3BankLoader's constructor and destructor were here too, until #4819 defined them in the game's own source, and
// CPed::GetWantedLevel, until #5305 removed its declaration: nothing calls it, 41be60 is CPlayerPed's.)
#include "Text/messages.h"

void CMessages::AddMessage(GxtChar *pText, UInt32 Duration, UInt16 Colour, bool bAddToPrevBriefs)
{
    AddMessage((char *)pText, Duration, Colour, bAddToPrevBriefs);
}

