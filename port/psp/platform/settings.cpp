// Settings in an ini file where the Windows game uses the registry (platform.h), in the port's user folder (paths.cpp).
//
// osw.cpp keeps its values under HKCU\SOFTWARE\Rockstar North Ltd\GTA:San Andreas (OpenSettingsRegistryKey, and
// ReadRegistryValue / WriteRegistryString / WriteRegistryDword on top of it), and reads the user's documents folder
// from Explorer's "Shell Folders" key (InitUserDirectories). Here the first is settings.ini's [GTA:San Andreas]
// section and the second is the user folder itself (paths.cpp). The file is plain "name=value" lines under
// "[section]" headers, rewritten whole on each change: the game sets a handful of values, rarely.
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>

// the compat header's renames: this file works on real paths
#undef fopen

extern "C" int PortRenameReplacing(const char *source, const char *target);  // (win32.cpp)

namespace {

typedef std::map<std::string, std::string> Section;
typedef std::map<std::string, Section> Ini;

bool loaded;
Ini settings;

std::string SettingsPath() { return std::string(PortUserDirectory()) + "/settings.ini"; }

std::string Trim(const std::string &text)
{
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return "";
    size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

void Load()
{
    if (loaded)
        return;
    loaded = true;
    FILE *file = fopen(SettingsPath().c_str(), "r");
    if (!file)
        return;
    char line[1024];
    std::string section;
    while (fgets(line, sizeof(line), file)) {
        std::string text = Trim(line);
        if (text.empty() || text[0] == ';' || text[0] == '#')
            continue;
        if (text[0] == '[') {
            size_t end = text.find(']');
            section = Trim(text.substr(1, end == std::string::npos ? std::string::npos : end - 1));
            continue;
        }
        size_t equals = text.find('=');
        if (equals != std::string::npos)
            settings[section][Trim(text.substr(0, equals))] = Trim(text.substr(equals + 1));
    }
    fclose(file);
}

void Save()
{
    std::string path = SettingsPath();
    std::string temporary = path + ".new";
    FILE *file = fopen(temporary.c_str(), "w");
    if (!file)
        return;
    fputs("; GTA: San Andreas (Linux port): what the Windows game keeps in the registry\n", file);
    for (Ini::const_iterator section = settings.begin(); section != settings.end(); ++section) {
        fprintf(file, "\n[%s]\n", section->first.c_str());
        for (Section::const_iterator value = section->second.begin(); value != section->second.end(); ++value)
            fprintf(file, "%s=%s\n", value->first.c_str(), value->second.c_str());
    }
    fclose(file);
    // (the PSP's rename won't replace settings.ini: win32.cpp's PortRenameReplacing moves the old one aside first)
    PortRenameReplacing(temporary.c_str(), path.c_str());
}

}  // namespace

bool PortSettingsGetString(const char *section, const char *name, char *value, unsigned size)
{
    Load();
    Ini::const_iterator found = settings.find(section);
    if (found == settings.end())
        return false;
    Section::const_iterator entry = found->second.find(name);
    if (entry == found->second.end() || size == 0)
        return false;
    strncpy(value, entry->second.c_str(), size - 1);
    value[size - 1] = '\0';
    return true;
}

bool PortSettingsGetInt(const char *section, const char *name, int *value)
{
    char text[32];
    if (!PortSettingsGetString(section, name, text, sizeof(text)))
        return false;
    *value = (int)strtol(text, NULL, 0);
    return true;
}

void PortSettingsSetString(const char *section, const char *name, const char *value)
{
    Load();
    settings[section][name] = value;
    Save();
}

void PortSettingsSetInt(const char *section, const char *name, int value)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    PortSettingsSetString(section, name, text);
}
