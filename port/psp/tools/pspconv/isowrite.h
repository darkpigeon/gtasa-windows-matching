// The game as a PSP disc image (ISO), or a compressed one (CSO), for CFWs
// that start games from ISOs (ARK, PRO, ME).
//
// The image is laid out as a UMD game: UMD_DATA.BIN (the game's ID),
// PSP_GAME/PARAM.SFO (a game's, made from the EBOOT.PBP's), ICON0.PNG and
// PIC1.PNG (the EBOOT.PBP's), PSP_GAME/SYSDIR/EBOOT.BIN (the EBOOT.PBP's
// program) and the game files in PSP_GAME/USRDIR. ISO 9660, names in upper
// case (the EBOOT asks for them that way when it runs from a disc).
//
// CSO: CISO version 1, 2 KB blocks each compressed on its own with raw
// deflate (deflate.h), stored as they are where that isn't smaller.
#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace iso {

// the parts of an EBOOT.PBP that go into the image
struct Pbp {
	std::vector<uint8_t> sfo, icon0, icon1, pic0, pic1, snd0, program;	// (icon1: the animated icon, snd0: the music)
	std::string title;
	bool memsize = false;	// MEMSIZE 1: wants the PSP-2000's extra memory
};
bool readPbp(const std::string &path, Pbp &pbp, std::string &error);

// the PARAM.SFO of a UMD game with this ID, title and the PBP's MEMSIZE
std::vector<uint8_t> umdSfo(const Pbp &pbp, const char *discId);

struct File {
	std::string path;	// in the image, '/' between the parts ("PSP_GAME/USRDIR/DATA/MAIN.SCM")
	std::string src;	// read from this file...
	std::vector<uint8_t> data;	// ...or these bytes (src empty)
	int64_t size = 0;	// (src: filled in by write)
};

struct Listener {
	virtual ~Listener() {}
	virtual void progress(int64_t done, int64_t total) = 0;	// bytes of the files
	virtual bool cancelled() { return false; }
};

// the image of these files: an ISO, or a CSO when cso. Names are upper
// cased; a part longer than 31 characters, or two files with the same
// name but for case, is an error.
bool write(std::vector<File> &files, const std::string &out, bool cso, const char *volumeId,
	Listener &listener, std::string &error);

}
