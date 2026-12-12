#include "imgarchive.h"
#include "fsutil.h"

#include <string.h>

namespace img {

namespace {
const uint32_t SECTOR = 2048;

bool Seek(FILE *f, int64_t pos)
{
#ifdef _WIN32
    return _fseeki64(f, pos, SEEK_SET) == 0;
#else
    return fseeko(f, (off_t)pos, SEEK_SET) == 0;
#endif
}
}  // namespace

Reader::~Reader()
{
    if (f)
        fclose(f);
}

bool Reader::open(const std::string &path, std::string &error)
{
    f = fs::open(path, "rb");
    if (!f) {
        error = "can't open " + path;
        return false;
    }
    uint8_t head[8];
    if (fread(head, 1, 8, f) != 8 || memcmp(head, "VER2", 4) != 0) {
        error = path + " isn't an SA image (VER2)";
        return false;
    }
    uint32_t count = head[4] | head[5] << 8 | head[6] << 16 | (uint32_t)head[7] << 24;
    if (count > 200000) {
        error = path + ": a damaged directory";
        return false;
    }
    std::vector<uint8_t> dir((size_t)count * 32);
    if (count && fread(dir.data(), 1, dir.size(), f) != dir.size()) {
        error = path + ": the directory is cut short";
        return false;
    }
    entries.resize(count);
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *p = &dir[(size_t)i * 32];
        Entry &e = entries[i];
        e.offset = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
        uint32_t streaming = p[4] | p[5] << 8, archive = p[6] | p[7] << 8;
        e.sectors = streaming ? streaming : archive;
        char name[25];
        memcpy(name, p + 8, 24);
        name[24] = 0;
        e.name = name;
    }
    return true;
}

bool Reader::read(const Entry &e, std::vector<uint8_t> &data)
{
    data.resize((size_t)e.sectors * SECTOR);
    if (data.empty())
        return true;
    if (!Seek(f, (int64_t)e.offset * SECTOR))
        return false;
    size_t got = fread(data.data(), 1, data.size(), f);
    data.resize(got);  // (an archive cut short gives what it has)
    return true;
}

Writer::~Writer()
{
    if (f)
        fclose(f);
}

bool Writer::open(const std::string &path, size_t count, std::string &error)
{
    f = fs::open(path, "wb");
    if (!f) {
        error = "can't write " + path;
        return false;
    }
    uint32_t header = 8 + 32 * (uint32_t)count;
    next = (header + SECTOR - 1) / SECTOR;
    std::vector<uint8_t> zero((size_t)next * SECTOR, 0);
    if (fwrite(zero.data(), 1, zero.size(), f) != zero.size()) {
        error = "can't write " + path + " (disk full?)";
        return false;
    }
    return true;
}

bool Writer::add(const std::string &name, const std::vector<uint8_t> &data)
{
    uint32_t sectors = (uint32_t)((data.size() + SECTOR - 1) / SECTOR);
    Entry e;
    e.name = name;
    e.offset = next;
    e.sectors = sectors;
    entries.push_back(e);
    if (!data.empty() && fwrite(data.data(), 1, data.size(), f) != data.size())
        return false;
    size_t pad = (size_t)sectors * SECTOR - data.size();
    if (pad) {
        static const uint8_t zero[SECTOR] = {0};
        if (fwrite(zero, 1, pad, f) != pad)
            return false;
    }
    next += sectors;
    return true;
}

bool Writer::close(std::string &error)
{
    std::vector<uint8_t> dir(8 + 32 * entries.size(), 0);
    memcpy(dir.data(), "VER2", 4);
    uint32_t count = (uint32_t)entries.size();
    for (int k = 0; k < 4; k++)
        dir[4 + k] = (uint8_t)(count >> (8 * k));
    for (size_t i = 0; i < entries.size(); i++) {
        uint8_t *p = &dir[8 + 32 * i];
        const Entry &e = entries[i];
        for (int k = 0; k < 4; k++)
            p[k] = (uint8_t)(e.offset >> (8 * k));
        if (e.sectors > 0xffff) {
            error = e.name + " is too big for an IMG entry";
            return false;
        }
        p[4] = (uint8_t)e.sectors;
        p[5] = (uint8_t)(e.sectors >> 8);
        strncpy((char *)p + 8, e.name.c_str(), 23);
    }
    bool ok = Seek(f, 0) && fwrite(dir.data(), 1, dir.size(), f) == dir.size();
    ok = fclose(f) == 0 && ok;
    f = nullptr;
    if (!ok)
        error = "can't finish the image (disk full?)";
    return ok;
}

}  // namespace img
