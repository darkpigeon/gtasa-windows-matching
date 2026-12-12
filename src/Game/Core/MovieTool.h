#pragma once

// The movie tool's command names, in a table nothing reads (PC has no movie tool code). Real names unknown: the
// header's, as no Android or libGTASA file has the movie tool, and the table's (was asm/data's 008cc312, 008ccff3 and
// 008cd468). It's static, so each unit that includes this header has its own copy, first in its .data: the original
// has three, Camera.cpp's (8cc318, ahead of gPlayerPedVisible), Game.cpp's (8ccff8) and LoadMonitor.cpp's (8cd468).
// The second and third are between Fire.cpp's .data and Globals.cpp's, and between KeyGen.cpp's and Main.cpp's
// function statics, in the original's object order (Fire, Game, General, Globals, KeyGen, LoadMonitor, Main): Game.cpp
// rather than General.cpp, whose .rdata has none of the shared header constants the others have, so it read few
// headers; LoadMonitor.cpp rather than Main.cpp, which is open (the two bytes of 1 after the third copy, 8cd4d0, are
// Main.cpp's since #4235; either file fits them). The names are string literals: the linker keeps Camera.cpp's copies,
// the first in its order, and they come out after Camera.cpp's own .rdata constants, the last first (862f98-8630dc)
static const char *gapszMovieToolCommands[] = {
    "do-nothing",
    "New Actor",
    "Move Actor",
    "Select Actor",
    "Delete Actor",
    "New Vehicle",
    "Move Vehicle",
    "Select Vehicle",
    "Delete Vehicle",
    "Give Weapon",
    "Goto",
    "Goto (wait)",
    "Get In Car",
    "Get Out Car",
    "Kill",
    "Flee",
    "Wait",
    "Position Camera",
    "Set Camera Target",
    "Select Camera Mode",
    "Save Movie",
    "Load Movie",
    "Play Movie",
    "END",
    "Action",
    "Selected",
};
