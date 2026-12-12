/* The Linux port's stand-in for <direct.h>: the CRT's directory calls, in POSIX's spelling. */
#ifndef GTASA_LINUX_DIRECT_H
#define GTASA_LINUX_DIRECT_H
#include <sys/stat.h>
#include <unistd.h>
#define _mkdir(path) mkdir((path), 0755)
#define _chdir chdir
#define _getcwd getcwd
#endif
