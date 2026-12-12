// The PSP port's folders (docs/psp-port.md): the game's folder is the EBOOT.PBP's (ms0:/PSP/GAME/<name>/, or ef0: on a
// PSP Go), with the converted PC data beside it (models\, data\, anim\, text\, audio\ ...). The user folder, which
// holds what the PC game keeps in "My Documents\GTA San Andreas User Files" (the saves, gta_sa.set, settings.ini,
// psp_settings.txt and the log), is "User Files" in the game's folder: the Memory Stick's FAT has no per-user home.
//
// The game keeps its paths in fixed buffers (CFileMgr's root and current folder are 128 bytes, a save's name 100):
// the game's folder is given to it as the working directory's path, which on the PSP is short.
#include "platform.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#undef chdir
#undef mkdir
#undef getcwd

namespace {

std::string gameFolder;  // the EBOOT's folder, no trailing slash
std::string userFolder;

std::string FolderOf(const char *path)
{
    std::string text(path ? path : "");
    size_t slash = text.find_last_of("/\\");
    if (slash == std::string::npos)
        return std::string();
    return text.substr(0, slash);
}

}  // namespace

// From main: argv[0] is the EBOOT's path ("ms0:/PSP/GAME/GTASA/EBOOT.PBP"); the game works relative to its folder
bool PortSelectDataDirectory(int *argc, char **argv)
{
    if (*argc > 0 && argv[0])
        gameFolder = FolderOf(argv[0]);
    if (gameFolder.empty()) {
        char cwd[256];
        if (getcwd(cwd, sizeof(cwd)))
            gameFolder = cwd;
    }
    if (!gameFolder.empty())
        chdir(gameFolder.c_str());
    userFolder = gameFolder + "/User Files";
    mkdir(userFolder.c_str(), 0777);
    return true;
}

const char *PortUserDirectory()
{
    if (userFolder.empty()) {
        char cwd[256];
        userFolder = std::string(getcwd(cwd, sizeof(cwd)) ? cwd : ".") + "/User Files";
        mkdir(userFolder.c_str(), 0777);
    }
    return userFolder.c_str();
}

const char *PortCacheDirectory() { return PortUserDirectory(); }
const char *PortGameUserDirectory() { return PortUserDirectory(); }
const char *PortStartDirectory() { return gameFolder.c_str(); }
std::string PortStartPath(const char *name) { return gameFolder + "/" + name; }

extern "C" char *gtasa_getcwd(char *buffer, size_t size) { return getcwd(buffer, size); }
