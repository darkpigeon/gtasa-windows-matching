#include "conv.h"
#include "dffconv.h"
#include "audioconv.h"
#include "fsutil.h"
#include "ifpconv.h"
#include "imgarchive.h"
#include "isowrite.h"
#include "txdconv.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace conv {

namespace {

// sixteenWhenClose's bar (txdconv.h): the RMS difference per channel a 16-colour texture may have from its 256-colour
// one. Set from a study of a PSP-1000 conversion's 25578 8-bit textures (64 px): at 5 85% of them pass, 51% of their
// memory saved, the passing ones hard to tell apart side by side; DXT1 would have added 2% more
const float kSixteenWhenClose = 5.0f;

struct Stop {};  // thrown to stop (the error already reported, or cancelled)

// the disc image's IDs (the ISO's save folder, port/psp/platform/paths_psp.cpp, is GTSA00001SYS)
const char DISC_ID[] = "GTSA00001";
const char UMD_DATA[] = "GTSA-00001|0000000000000001|0001|G";

std::string Lower(const std::string &s) { return fs::lower(s); }

bool StartsWith(const std::string &s, const char *prefix) { return s.compare(0, strlen(prefix), prefix) == 0; }

struct Item {
    std::string from;  // the source file
    std::string rel;   // its path in the game, '/' between the parts, the source's case
    int64_t size;
};

enum Kind { COPY, IMG, TXD, IFP, AUDIO_SFX, AUDIO_STREAM, SKIP };

Kind KindOf(const std::string &relLower)
{
    static const char *const audioConfig[] = {"audio/config/banklkup.dat", "audio/config/bankslot.dat",
                                              "audio/config/pakfiles.dat", "audio/config/traklkup.dat",
                                              "audio/config/strmpaks.dat", "audio/config/sfxadpcm.dat"};
    for (const char *a : audioConfig)
        if (relLower == a)
            return SKIP;  // (written by the audio's conversion)
    if (StartsWith(relLower, "audio/sfx/"))
        return AUDIO_SFX;
    if (StartsWith(relLower, "audio/streams/"))
        return AUDIO_STREAM;
    if (fs::endsWithNoCase(relLower, ".img") && (StartsWith(relLower, "models/") || StartsWith(relLower, "anim/")))
        return IMG;
    if (fs::endsWithNoCase(relLower, ".txd"))
        return TXD;
    if (fs::endsWithNoCase(relLower, ".ifp"))
        return IFP;
    return COPY;
}

void Walk(const std::string &dir, const std::string &rel, std::vector<Item> &items)
{
    std::vector<fs::Entry> entries;
    fs::list(dir, entries);
    for (const fs::Entry &e : entries) {
        std::string r = rel.empty() ? e.name : rel + "/" + e.name;
        if (e.isDir)
            Walk(fs::join(dir, e.name), r, items);
        else
            items.push_back(Item{fs::join(dir, e.name), r, e.size});
    }
}

struct Job {
    const Options &opt;
    Listener &out;
    int64_t total = 0, done = 0;
    double lastShown = -1, scale = 1.0;
    std::string work;   // where the files are made: the output folder, or the image's folder
    bool made = false;  // work is the image's folder, made here
    std::vector<std::pair<std::string, std::string>> direct;  // image: files that go in as they are (path, file)
    txdconv::Stats textures;
    ifpconv::Stats anims;
    std::vector<std::pair<int64_t, std::string>> bigTxds;  // the IMGs' largest dictionaries, made (the report's)
    std::mutex bigTxdsLock;
    int dictionaries = 0, dictionariesKept = 0;
    std::vector<std::string> keptNames;
    int filesCopied = 0;
    int threads = 1;

    Job(const Options &o, Listener &l) : opt(o), out(l) {}

    void say(const char *fmt, ...)
    {
        char b[2048];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(b, sizeof(b), fmt, ap);
        va_end(ap);
        out.line(b);
    }
    void fail(const char *fmt, ...)
    {
        char b[2048];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(b, sizeof(b), fmt, ap);
        va_end(ap);
        out.line(std::string("ERROR: ") + b);
        throw Stop();
    }
    void checkCancel()
    {
        if (out.cancelled()) {
            out.line(opt.output == OUT_FOLDER ? "Cancelled. The output folder is incomplete." : "Cancelled.");
            throw Stop();
        }
    }
    void advance(int64_t bytes)
    {
        done += bytes;
        double f = total > 0 ? (double)done / (double)total : 0;
        if (f > 1)
            f = 1;
        f *= scale;
        if (f - lastShown >= 0.002 || f >= scale) {
            lastShown = f;
            out.progress(f);
        }
        checkCancel();
    }
    static void onCopied(void *job, int64_t n) { ((Job *)job)->advance(n); }

    std::string target(const std::string &rel) { return fs::join(work, rel); }
    void makeParent(const std::string &path)
    {
        size_t cut = path.find_last_of("/\\");
        if (cut != std::string::npos)
            fs::makeDirs(path.substr(0, cut));
    }
    void write(const std::string &path, const std::vector<uint8_t> &data)
    {
        makeParent(path);
        if (!fs::writeAll(path, data))
            fail("can't write %s (disk full or no permission?)", path.c_str());
    }

    txdconv::Settings worldSettings() const
    {
        txdconv::Settings s;
        s.maxSize = opt.worldSize;
        s.colours = opt.lowColours ? 16 : 256;
        s.sixteenWhenClose = opt.sixteenWhenClose ? kSixteenWhenClose : 0.0f;
        s.mips = opt.mips;
        s.iconSize = std::max(opt.worldSize, 128);
        s.trueColour = txdconv::RuntimeTrueColour();
        return s;
    }
    txdconv::Settings uiSettings() const
    {
        txdconv::Settings s;
        s.maxSize = opt.uiSize;
        s.colours = 256;
        s.mips = false;  // (drawn at their size on the screen)
        s.softShrunkAlpha = true;
        s.fontSize = opt.uiSize;
        s.iconSize = opt.uiSize;
        s.trueColour = txdconv::RuntimeTrueColour();
        return s;
    }

    // a texture dictionary's bytes converted (kept as they are when they can't be read)
    void txd(const std::string &name, std::vector<uint8_t> &data, const txdconv::Settings &s, txdconv::Stats &stats,
             std::vector<std::string> &kept)
    {
        std::vector<uint8_t> conv;
        std::string err;
        if (txdconv::convert(data.data(), data.size(), s, conv, stats, err))
            data.swap(conv);
        else
            kept.push_back(name + " (" + err + ")");
    }

    void finishTxdReport(txdconv::Stats &stats, std::vector<std::string> &kept, int count)
    {
        textures.textures += stats.textures;
        textures.kept += stats.kept;
        textures.bytesIn += stats.bytesIn;
        textures.bytesOut += stats.bytesOut;
        textures.sixteen += stats.sixteen;
        dictionaries += count;
        dictionariesKept += (int)kept.size();
        for (auto &k : kept)
            if (keptNames.size() < 12)
                keptNames.push_back(k);
    }

    // an IMG archive with its texture dictionaries converted (in parallel, written in order)
    void convertImg(const Item &item)
    {
        img::Reader reader;
        std::string err;
        if (!reader.open(item.from, err))
            fail("%s", err.c_str());
        bool any = false;
        bool hasIfp = false;
        // the models' geometry packed (dffconv.h): every archive's but player.img's (CJ's clothes, which
        // CClothesBuilder takes apart triangle by triangle)
        bool models = opt.packModels && Lower(item.rel) != "models/player.img";
        for (auto &e : reader.entries) {
            bool isIfp = fs::endsWithNoCase(e.name, ".ifp");
            hasIfp |= isIfp;
            any |= fs::endsWithNoCase(e.name, ".txd") || isIfp || (models && fs::endsWithNoCase(e.name, ".dff"));
        }
        if (!any) {
            copy(item);
            return;
        }
        std::string dst = target(item.rel);
        makeParent(dst);
        img::Writer writer;
        if (!writer.open(dst, reader.entries.size(), err))
            fail("%s", err.c_str());
        bool cuts = Lower(item.rel) == "anim/cuts.img";
        say(cuts     ? "%s: %d files, delta-compressing cutscene animations..."
            : models ? "%s: %d files, converting textures, animations and packing models..."
                     : "%s: %d files, converting textures and animations...",
            item.rel.c_str(), (int)reader.entries.size());
        // a model's textures in the world's settings, the radar's (radarNN.txd) at least 128
        txdconv::Settings world = worldSettings(), radar = world;
        radar.maxSize = std::max(world.maxSize, 128);
        radar.mips = false;
        // player.img: CJ's clothes, which CClothesBuilder blends and lays over each other as PC's 32-bit pixels (the
        // same size for all, as PC's are)
        if (Lower(item.rel) == "models/player.img") {
            world.trueColourAll = true;
            world.mips = false;
            if (!opt.lowColours)
                world.maxSize = std::max(world.maxSize, 128);
        }
        dffconv::Stats imgModels;
        ifpconv::Stats imgAnims;
        const size_t BATCH = 256;
        int64_t perEntry = reader.entries.empty() ? 0 : item.size / (int64_t)reader.entries.size();
        for (size_t first = 0; first < reader.entries.size(); first += BATCH) {
            size_t n = std::min(BATCH, reader.entries.size() - first);
            std::vector<std::vector<uint8_t>> blobs(n);
            for (size_t i = 0; i < n; i++)
                if (!reader.read(reader.entries[first + i], blobs[i]))
                    fail("can't read %s", item.from.c_str());
            std::vector<txdconv::Stats> stats(threads);
            std::vector<ifpconv::Stats> animStats(threads);
            std::vector<std::vector<std::string>> kept(threads), animKept(threads);
            std::vector<dffconv::Stats> modelStats(threads);
            std::atomic<size_t> next(0);
            int count = 0;
            for (size_t i = 0; i < n; i++)
                count += fs::endsWithNoCase(reader.entries[first + i].name, ".txd");
            auto worker = [&](int t) {
                for (;;) {
                    size_t i = next++;
                    if (i >= n)
                        return;
                    const std::string &name = reader.entries[first + i].name;
                    if (fs::endsWithNoCase(name, ".ifp") && !blobs[i].empty()) {
                        std::string why;
                        std::vector<uint8_t> conv;
                        if (ifpconv::convert(blobs[i].data(), blobs[i].size(), conv, animStats[t], why))
                            blobs[i].swap(conv);
                        else
                            animKept[t].push_back(name + " (" + why + ")");
                        continue;
                    }
                    if (models && fs::endsWithNoCase(name, ".dff") && !blobs[i].empty()) {
                        std::vector<uint8_t> conv;
                        std::string why;
                        dffconv::Settings ds;
                        ds.lod = StartsWith(Lower(name), "lod");
                        if (dffconv::convert(blobs[i].data(), blobs[i].size(), conv, modelStats[t], why, ds))
                            blobs[i].swap(conv);
                        continue;
                    }
                    if (!fs::endsWithNoCase(name, ".txd") || blobs[i].empty())
                        continue;
                    bool isRadar = StartsWith(Lower(name), "radar");
                    txd(name, blobs[i], isRadar ? radar : world, stats[t], kept[t]);
                    {
                        std::lock_guard<std::mutex> lock(bigTxdsLock);
                        bigTxds.push_back(std::make_pair((int64_t)blobs[i].size(), Lower(name)));
                        std::sort(bigTxds.begin(), bigTxds.end(), std::greater<std::pair<int64_t, std::string>>());
                        if (bigTxds.size() > 8)
                            bigTxds.resize(8);
                    }
                }
            };
            std::vector<std::thread> pool;
            for (int t = 1; t < threads; t++)
                pool.emplace_back(worker, t);
            worker(0);
            for (auto &t : pool)
                t.join();
            for (int t = 0; t < threads; t++) {
                finishTxdReport(stats[t], kept[t], 0);
                for (auto &k : animKept[t])
                    say("%s: %s kept as it is", item.rel.c_str(), k.c_str());
                imgAnims.files += animStats[t].files;
                imgAnims.kept += animStats[t].kept;
                imgAnims.bytesIn += animStats[t].bytesIn;
                imgAnims.bytesOut += animStats[t].bytesOut;
                imgAnims.keysIn += animStats[t].keysIn;
                imgAnims.keysOut += animStats[t].keysOut;
                imgModels.files += modelStats[t].files;
                imgModels.kept += modelStats[t].kept;
                imgModels.geometries += modelStats[t].geometries;
                imgModels.packed += modelStats[t].packed;
                imgModels.nativeRigid += modelStats[t].nativeRigid;
                imgModels.nativeSkinned += modelStats[t].nativeSkinned;
                imgModels.colour16 += modelStats[t].colour16;
                imgModels.lodCompact += modelStats[t].lodCompact;
                imgModels.bytesIn += modelStats[t].bytesIn;
                imgModels.bytesOut += modelStats[t].bytesOut;
            }
            dictionaries += count;
            for (size_t i = 0; i < n; i++)
                if (!writer.add(reader.entries[first + i].name, blobs[i]))
                    fail("can't write %s (disk full?)", dst.c_str());
            advance(perEntry * (int64_t)n);
        }
        if (!writer.close(err))
            fail("%s: %s", dst.c_str(), err.c_str());
        if (imgAnims.files) {
            anims.files += imgAnims.files;
            anims.kept += imgAnims.kept;
            anims.bytesIn += imgAnims.bytesIn;
            anims.bytesOut += imgAnims.bytesOut;
            anims.keysIn += imgAnims.keysIn;
            anims.keysOut += imgAnims.keysOut;
            say("%s: %d of %d animations delta-compressed (%.1f MB to %.1f MB)", item.rel.c_str(),
                imgAnims.files - imgAnims.kept, imgAnims.files, imgAnims.bytesIn / 1048576.0,
                imgAnims.bytesOut / 1048576.0);
        }
        if (imgModels.files)
            say("%s: %d of %d models converted (%d GE-native rigid, %d of them with 16-bit colours and %d LODs with "
                "16-bit positions past 64 m; %d GE-native skinned; %lld MB to %lld MB)",
                item.rel.c_str(), imgModels.files - imgModels.kept, imgModels.files, imgModels.nativeRigid,
                imgModels.colour16, imgModels.lodCompact, imgModels.nativeSkinned,
                (long long)(imgModels.bytesIn >> 20), (long long)(imgModels.bytesOut >> 20));
        if (hasIfp || imgModels.files)
            say("%s: %lld MB (was %lld MB)", item.rel.c_str(), (long long)(fs::size(dst) >> 20),
                (long long)(item.size >> 20));
    }

    void convertLooseIfp(const Item &item)
    {
        std::vector<uint8_t> data;
        if (!fs::readAll(item.from, data))
            fail("can't read %s", item.from.c_str());
        ifpconv::Stats st;
        std::vector<uint8_t> conv;
        std::string why;
        if (ifpconv::convert(data.data(), data.size(), conv, st, why)) {
            say("%s: delta-compressed (%.1f KB -> %.1f KB)", item.rel.c_str(), data.size() / 1024.0,
                conv.size() / 1024.0);
            data.swap(conv);
        } else {
            say("%s: kept as it is (%s)", item.rel.c_str(), why.c_str());
        }
        anims.files += st.files;
        anims.kept += st.kept;
        anims.bytesIn += st.bytesIn;
        anims.bytesOut += st.bytesOut;
        anims.keysIn += st.keysIn;
        anims.keysOut += st.keysOut;
        write(target(item.rel), data);
        advance(item.size);
    }

    void convertLooseTxd(const Item &item)
    {
        std::vector<uint8_t> data;
        if (!fs::readAll(item.from, data))
            fail("can't read %s", item.from.c_str());
        txdconv::Stats stats;
        std::vector<std::string> kept;
        txdconv::Settings s = uiSettings();
        // the PSP's button pictures: the PS3 family's only (the PSP's pad is that one, PadGlyphs.cpp)
        if (Lower(item.rel) == "models/padbtns.txd")
            s.keepOnly.push_back("ps3");
        txd(item.rel, data, s, stats, kept);
        finishTxdReport(stats, kept, 1);
        write(target(item.rel), data);
        advance(item.size);
    }

    void copy(const Item &item)
    {
        if (opt.output != OUT_FOLDER) {
            // (goes into the image from where it is)
            direct.push_back(std::make_pair(item.rel, item.from));
            advance(item.size);
            return;
        }
        std::string dst = target(item.rel);
        makeParent(dst);
        if (!fs::copy(item.from, dst, onCopied, this))
            fail("can't copy %s to %s (disk full?)", item.from.c_str(), dst.c_str());
        filesCopied++;
    }
};

void ListTree(const std::string &dir, const std::string &rel, std::vector<iso::File> &out)
{
    std::vector<fs::Entry> entries;
    fs::list(dir, entries);
    for (const fs::Entry &e : entries) {
        std::string r = rel.empty() ? e.name : rel + "/" + e.name;
        if (e.isDir)
            ListTree(fs::join(dir, e.name), r, out);
        else {
            iso::File f;
            f.path = "PSP_GAME/USRDIR/" + r;
            f.src = fs::join(dir, e.name);
            out.push_back(f);
        }
    }
}

// the converted files (in job.work), the ones that go in as they are and the EBOOT.PBP's parts into the ISO or CSO;
// then the folder is deleted
void MakeImage(Job &job, const iso::Pbp &pbp)
{
    const Options &opt = job.opt;
    bool cso = opt.output == OUT_CSO;
    std::vector<iso::File> files;
    ListTree(job.work, "", files);
    for (auto &d : job.direct) {
        iso::File f;
        f.path = "PSP_GAME/USRDIR/" + d.first;
        f.src = d.second;
        files.push_back(f);
    }
    auto bytes = [&](const char *path, const std::vector<uint8_t> &data) {
        iso::File f;
        f.path = path;
        f.data = data;
        files.push_back(f);
    };
    bytes("UMD_DATA.BIN", std::vector<uint8_t>(UMD_DATA, UMD_DATA + sizeof(UMD_DATA) - 1));
    bytes("PSP_GAME/PARAM.SFO", iso::umdSfo(pbp, DISC_ID));
    if (!pbp.icon0.empty()) bytes("PSP_GAME/ICON0.PNG", pbp.icon0);
    if (!pbp.icon1.empty()) bytes("PSP_GAME/ICON1.PMF", pbp.icon1);
    if (!pbp.pic0.empty()) bytes("PSP_GAME/PIC0.PNG", pbp.pic0);
    if (!pbp.pic1.empty()) bytes("PSP_GAME/PIC1.PNG", pbp.pic1);
    if (!pbp.snd0.empty()) bytes("PSP_GAME/SND0.AT3", pbp.snd0);
    bytes("PSP_GAME/SYSDIR/EBOOT.BIN", pbp.program);

    struct L : iso::Listener {
        Job &job;
        explicit L(Job &j) : job(j) {}
        void progress(int64_t done, int64_t total) override
        {
            job.out.progress(job.scale + (1.0 - job.scale) * (total > 0 ? (double)done / total : 1.0));
        }
        bool cancelled() override { return job.out.cancelled(); }
    } l(job);
    job.say("writing the %s: %d files%s...", cso ? "CSO" : "ISO", (int)files.size(), cso ? " (compressing)" : "");
    std::string err;
    if (!iso::write(files, opt.dst, cso, "GTA_SA", l, err)) {
        if (err == "cancelled") {
            job.out.line("Cancelled.");
            throw Stop();
        }
        job.fail("%s", err.c_str());
    }
    fs::removeTree(job.work);
    job.made = false;
    int64_t size = fs::size(opt.dst);
    job.out.progress(1.0);
    job.say("Done: %s (%.0f MB). Put it in the ISO folder of the Memory Stick (ms0:/ISO/) and start it from Game > "
            "Memory Stick, with a custom firmware that starts ISOs (ARK-4, PRO, ME).",
            opt.dst.c_str(), size / 1048576.0);
    job.say("The game keeps its saves, settings and log in PSP/SAVEDATA/GTSA00001SYS (\"Settings and saves\" in "
            "Saved Data). The first time it starts, it moves an EBOOT version's \"User Files\" (its saves, "
            "settings, psp_settings.txt, screenshots and gallery, from PSP/GAME/<folder>/User Files) there.");
    if (pbp.memsize)
        job.say("This version uses the PSP-2000/3000/Go's extra memory, which a custom firmware only gives a game "
                "started from an ISO when told to: turn on \"Use Extra Memory\" (ARK-4) or \"Force High Memory "
                "Layout\" (PRO) for it.");
}

}  // namespace

void defaultsFor(Target target, Options &opt)
{
    opt.target = target;
    if (target == PSP_1000) {
        opt.worldSize = 64;
        opt.uiSize = 256;
        opt.lowColours = false;  // (16 colours where they look the same: sixteenWhenClose)
        opt.sixteenWhenClose = true;
        opt.mips = false;
        opt.bitrate = 64;
        opt.sfxHalfRate = true;
    } else {
        opt.worldSize = 128;
        opt.uiSize = 256;
        opt.lowColours = false;
        opt.sixteenWhenClose = true;
        opt.mips = true;
        opt.bitrate = 96;
        opt.sfxHalfRate = false;
    }
}

std::string checkFolders(const Options &opt)
{
    bool image = opt.output != OUT_FOLDER;
    const char *kind = opt.output == OUT_CSO ? "CSO" : "ISO";
    if (opt.src.empty())
        return "Choose your GTA San Andreas folder.";
    if (opt.dst.empty())
        return image ? std::string("Choose where to save the ") + kind + " file." : "Choose an output folder.";
    if (image) {
        if (opt.eboot.empty())
            return std::string("Choose the EBOOT.PBP that goes into the ") + kind + " (the SA PSP port's).";
        if (fs::isDir(opt.dst))
            return std::string("The ") + kind + " file's name is a folder's: choose a file name (like sanandreas." +
                   (opt.output == OUT_CSO ? "cso" : "iso") + ").";
    }
    if (!opt.eboot.empty() && (!fs::exists(opt.eboot) || fs::isDir(opt.eboot)))
        return "The EBOOT.PBP file doesn't exist.";
    if (!fs::isDir(opt.src))
        return "The GTA San Andreas folder doesn't exist.";
    if (fs::resolveNoCase(opt.src, "models/gta3.img").empty() || fs::resolveNoCase(opt.src, "data/gta.dat").empty() ||
        fs::resolveNoCase(opt.src, "data/script/main.scm").empty() ||
        fs::resolveNoCase(opt.src, "audio/CONFIG").empty())
        return "That folder isn't GTA San Andreas for PC: it needs models\\gta3.img, data\\gta.dat, "
               "data\\script\\main.scm and audio\\CONFIG.";
    if (fs::samePath(opt.src, opt.dst) || fs::isInside(opt.dst, opt.src))
        return image ? std::string("The ") + kind + " file can't go inside the game folder: choose another place."
                     : "The output folder can't be the game folder or inside it: choose another one.";
    if (fs::isInside(opt.src, opt.dst))
        return "The game folder can't be inside the output folder: choose another one.";
    if (opt.worldSize != 64 && opt.worldSize != 128 && opt.worldSize != 256)
        return "The texture size is 64, 128 or 256.";
    return "";
}

bool run(const Options &opt, Listener &listener)
{
    Job job(opt, listener);
    try {
        std::string err = checkFolders(opt);
        if (!err.empty())
            job.fail("%s", err.c_str());
        job.threads = opt.threads > 0 ? opt.threads : std::max(1u, std::thread::hardware_concurrency());
        bool image = opt.output != OUT_FOLDER;
        iso::Pbp pbp;
        if (!opt.eboot.empty()) {
            std::string e;
            if (!iso::readPbp(opt.eboot, pbp, e))
                job.fail("%s", e.c_str());
            if (opt.target == PSP_1000 && pbp.memsize)
                job.say("WARNING: that EBOOT.PBP is the PSP-2000/3000/Go/Street build: a PSP-1000 can't run it (use "
                        "EBOOT-PSP1000.PBP)");
            if (opt.target == PSP_2000 && !pbp.memsize)
                job.say("note: that EBOOT.PBP is the PSP-1000 build (it runs on every PSP, with less memory)");
        }
        if (image) {
            job.say("%s: %s, with %s", opt.output == OUT_CSO ? "CSO" : "ISO", opt.dst.c_str(), opt.eboot.c_str());
            job.scale = 0.75;  // (writing the image is the rest)
            for (int i = 1;; i++) {
                job.work = opt.dst + (i == 1 ? std::string(".files") : ".files" + std::to_string(i));
                if (!fs::exists(job.work))
                    break;
            }
            job.made = true;
        } else
            job.work = opt.dst;
        if (!fs::makeDirs(job.work))
            job.fail("can't make %s", job.work.c_str());
        job.say("GTA San Andreas for the PSP%s: textures %d px (%s%s), menus and fonts %d px, %s; %d threads",
                opt.target == PSP_1000 ? "-1000" : "-2000/3000/Go/Street", opt.worldSize,
                opt.lowColours         ? "16 colours"
                : opt.sixteenWhenClose ? "16 colours where they look the same, else 256"
                                       : "256 colours",
                opt.mips ? "" : ", no mipmaps", opt.uiSize,
                opt.audio == AUDIO_ALL ? "all the sound (streams as MP3s)" : "sound effects only (silent streams)",
                job.threads);

        // what the game uses: anim, audio, data, models, text and stream.ini (not the .exe, DLLs, movies, mods)
        std::vector<Item> items;
        std::vector<fs::Entry> top;
        fs::list(opt.src, top);
        for (const fs::Entry &e : top) {
            std::string l = Lower(e.name);
            if (e.isDir && (l == "anim" || l == "audio" || l == "data" || l == "models" || l == "text"))
                Walk(fs::join(opt.src, e.name), e.name, items);
            else if (!e.isDir && l == "stream.ini")
                items.push_back(Item{fs::join(opt.src, e.name), e.name, e.size});
        }
        std::string srcAudio = fs::resolveNoCase(opt.src, "audio");
        for (const Item &it : items)
            if (KindOf(Lower(it.rel)) != SKIP)
                job.total += it.size;

        // the files
        for (const Item &it : items) {
            switch (KindOf(Lower(it.rel))) {
            case IMG: job.convertImg(it); break;
            case TXD: job.convertLooseTxd(it); break;
            case IFP: job.convertLooseIfp(it); break;
            case COPY: job.copy(it); break;
            default: break;
            }
        }
        // the port's own: the PSP's button pictures (models/padbtns.txd)
        if (!opt.assets.empty()) {
            std::vector<Item> assets;
            if (fs::isDir(opt.assets))
                Walk(opt.assets, "", assets);
            // (an asset takes the place of the game's own file: sa_data_files' fixed data/timecyc.dat and the rest,
            // the built text/*.gxt; under the game's own name, whatever its case, and out of the image's list of
            // files that go in as they are)
            std::map<std::string, std::string> gameNames;
            for (const Item &it : items)
                gameNames[Lower(it.rel)] = it.rel;
            for (Item a : assets) {
                auto same = gameNames.find(Lower(a.rel));
                if (same != gameNames.end())
                    a.rel = same->second;
                for (size_t d = 0; d < job.direct.size(); d++)
                    if (Lower(job.direct[d].first) == Lower(a.rel)) {
                        job.direct.erase(job.direct.begin() + d);
                        break;
                    }
                if (fs::endsWithNoCase(a.rel, ".txd"))
                    job.convertLooseTxd(a);
                else {
                    std::vector<uint8_t> data;
                    if (fs::readAll(a.from, data))
                        job.write(job.target(a.rel), data);
                }
            }
            if (assets.empty())
                job.say("WARNING: no %s: the menus show PC's key names instead of the PSP's buttons",
                        opt.assets.c_str());
        } else
            job.say("note: the port's assets (models/padbtns.txd) left out: the menus show PC's key names");
        job.say("textures: %d dictionaries, %d textures converted (%.0f MB -> %.0f MB)%s", job.dictionaries,
                job.textures.textures, job.textures.bytesIn / 1048576.0, job.textures.bytesOut / 1048576.0,
                job.dictionariesKept ? ", some kept as they were:" : "");
        for (auto &k : job.keptNames)
            job.say("  %s", k.c_str());
        if (job.textures.sixteen)
            job.say("textures: %d of them made 16 colours, looking the same as with 256 (half their memory)",
                    job.textures.sixteen);
        if (!job.bigTxds.empty()) {
            std::string line = "textures: the largest dictionaries:";
            for (size_t i = 0; i < job.bigTxds.size(); i++) {
                char b[96];
                snprintf(b, sizeof(b), "%s %s %lld KB", i ? "," : "", job.bigTxds[i].second.c_str(),
                         (long long)(job.bigTxds[i].first >> 10));
                line += b;
            }
            job.say("%s", line.c_str());
        }
        if (job.anims.files)
            job.say("animations: %d of %d files delta-compressed (%.1f MB -> %.1f MB), %.0f%% of the keyframes kept "
                    "(the rest come back within a quarter of a degree and half a millimetre)",
                    job.anims.files - job.anims.kept, job.anims.files, job.anims.bytesIn / 1048576.0,
                    job.anims.bytesOut / 1048576.0,
                    job.anims.keysIn ? 100.0 * job.anims.keysOut / job.anims.keysIn : 100.0);

        // the sound
        if (!srcAudio.empty()) {
            audioconv::Report report;
            report.line = [&](const std::string &t) { job.out.line(t); };
            report.advance = [&](int64_t n) { job.advance(n); };
            report.cancelled = [&]() { return job.out.cancelled(); };
            std::string dstAudio = job.target("audio");
            audioconv::SfxStats sfx;
            job.say(opt.sfxHalfRate ? "sound effects: making them 4-bit ADPCM at half their sample rate..."
                                    : "sound effects: making them 4-bit ADPCM...");
            if (!audioconv::convertSfx(srcAudio, dstAudio, report, sfx, err, opt.sfxHalfRate)) {
                if (err == "cancelled")
                    job.checkCancel();
                job.fail("sound effects: %s", err.c_str());
            }
            job.say("sound effects: %d banks, %d sounds, %.0f MB -> %.0f MB; the game's sound memory %.1f MB -> %.1f MB",
                    sfx.banks, sfx.sounds, sfx.pcmBytes / 1048576.0, sfx.adpcmBytes / 1048576.0,
                    sfx.slotsBefore / 1048576.0, sfx.slotsAfter / 1048576.0);
            audioconv::StreamSettings ss;
            ss.bitrate = opt.bitrate;
            ss.silent = opt.audio == AUDIO_SFX_ONLY;
            ss.threads = job.threads;
            job.say(ss.silent ? "streams: silent tracks..." : "streams: making the tracks MP3s (%d kbit/s; the longest step)...",
                    opt.bitrate);
            if (!audioconv::convertStreams(srcAudio, dstAudio, ss, report, err)) {
                if (err == "cancelled")
                    job.checkCancel();
                job.fail("streams: %s", err.c_str());
            }
        }

        if (image) {
            MakeImage(job, pbp);
        } else {
            if (!opt.eboot.empty()) {
                if (!fs::copy(opt.eboot, job.target("EBOOT.PBP")))
                    job.fail("can't copy %s", opt.eboot.c_str());
            }
            job.out.progress(1.0);
            job.say("Done: %s. Copy that folder into PSP/GAME/ on the Memory Stick (for example PSP/GAME/GTASA/)%s.",
                    opt.dst.c_str(), opt.eboot.empty() ? ", with the port's EBOOT.PBP in it" : "");
            job.say("The saves, settings, psp_settings.txt and the log go in its \"User Files\" folder.");
        }
        return true;
    } catch (const Stop &) {
        if (job.made)
            fs::removeTree(job.work);
        return false;
    }
}

}  // namespace conv
