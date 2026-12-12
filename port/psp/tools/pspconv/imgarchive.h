// SA's IMG archives (VER2): "VER2", u32 count, then count entries of 32 bytes (u32 offset in 2048-byte sectors, u16
// streaming size in sectors, u16 archive size (0), char name[24]) and the files, each on a sector boundary. Read an
// entry at a time and written as they come, so a 1 GB gta3.img never has to fit in memory.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace img {

struct Entry {
    std::string name;
    uint32_t offset;   // sectors
    uint32_t sectors;
};

struct Reader {
    FILE *f = nullptr;
    std::vector<Entry> entries;
    ~Reader();
    bool open(const std::string &path, std::string &error);
    bool read(const Entry &e, std::vector<uint8_t> &data);
};

struct Writer {
    FILE *f = nullptr;
    std::vector<Entry> entries;
    uint32_t next = 0;   // the next file's sector
    ~Writer();
    // count: how many files it will have (the directory comes first)
    bool open(const std::string &path, size_t count, std::string &error);
    bool add(const std::string &name, const std::vector<uint8_t> &data);
    bool close(std::string &error);
};

}  // namespace img
