#include "audioconv.h"
#include "fsutil.h"

#include "../../common/sfxadpcm.h"

#define STB_VORBIS_HEADER_ONLY
#include "thirdparty/stb_vorbis.c"
#include "thirdparty/shine/shine.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace audioconv {

namespace {

uint32_t U32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
void Set32(uint8_t *p, uint32_t x)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(x >> (8 * i));
}

bool Seek(FILE *f, int64_t pos)
{
#ifdef _WIN32
    return _fseeki64(f, pos, SEEK_SET) == 0;
#else
    return fseeko(f, (off_t)pos, SEEK_SET) == 0;
#endif
}

bool ReadAt(FILE *f, int64_t pos, uint8_t *dst, size_t n) { return Seek(f, pos) && fread(dst, 1, n, f) == n; }

std::string Config(const std::string &audio, const char *name) { return fs::resolveNoCase(audio, std::string("CONFIG/") + name); }

// ---- the sound effects ----

const size_t BANK_HEADER = 4804;  // sizeof(tBankHeader): s16 NumSounds (+2), 400 sounds of 12 bytes
const size_t BANK_SLOT = 4820;    // sizeof(tBankSlot)
const size_t PAK_ENTRY = 52;      // sizeof(tSfxPackFile)
const int MAX_SOUNDS = 400;

struct Bank {
    int index;
    uint8_t pack;
    uint32_t offset, bytes;      // in the source
    uint32_t newOffset, newBytes;
};

std::vector<std::string> PackNames(const std::vector<uint8_t> &paks)
{
    std::vector<std::string> names;
    for (size_t i = 0; i + PAK_ENTRY <= paks.size(); i += PAK_ENTRY) {
        char name[10];
        memcpy(name, &paks[i], 9);
        name[9] = 0;
        names.push_back(name);
    }
    return names;
}

// ---- the streams ----

const size_t TRACK_HEADER = 8068;  // sizeof(tTrackHeader)
const uint8_t STREAM_KEY_RAW[16] = {0xea, 0x3b, 0xc6, 0xa2, 0x9e, 0xad, 0x12, 0xf4,
                                    0x40, 0xb9, 0xdd, 0x28, 0x91, 0xe5, 0xf1, 0xfe};

// PC's stream XOR at the file position of data's first byte (its own inverse)
void Transform(uint8_t *data, size_t n, int64_t position)
{
    for (size_t i = 0; i < n; i++) {
        int k = (int)((position + (int64_t)i) & 15);
        data[i] ^= (uint8_t)(STREAM_KEY_RAW[k] ^ k);
    }
}

struct Encoder {
    shine_t shine = nullptr;
    int perPass = 1152;
    std::vector<int16_t> pending;   // interleaved stereo waiting for a whole frame
    std::vector<uint8_t> out;

    bool open(int bitrate)
    {
        shine_config_t config;
        memset(&config, 0, sizeof(config));
        shine_set_config_mpeg_defaults(&config.mpeg);
        config.wave.channels = 2;
        config.wave.samplerate = 44100;
        config.mpeg.mode = SHINE_JOINT_STEREO;
        config.mpeg.bitrate = bitrate;
        if (shine_check_config(44100, bitrate) < 0)
            return false;
        shine = shine_initialise(&config);
        if (!shine)
            return false;
        perPass = shine_samples_per_pass(shine);
        return true;
    }
    void push(const int16_t *stereo, size_t frames)
    {
        pending.insert(pending.end(), stereo, stereo + frames * 2);
        size_t pass = (size_t)perPass * 2, at = 0;
        while (pending.size() - at >= pass) {
            int written = 0;
            unsigned char *data = shine_encode_buffer_interleaved(shine, &pending[at], &written);
            out.insert(out.end(), data, data + written);
            at += pass;
        }
        pending.erase(pending.begin(), pending.begin() + at);
    }
    void finish()
    {
        if (!pending.empty()) {
            pending.resize((size_t)perPass * 2, 0);
            int written = 0;
            unsigned char *data = shine_encode_buffer_interleaved(shine, pending.data(), &written);
            out.insert(out.end(), data, data + written);
            pending.clear();
        }
        int written = 0;
        unsigned char *data = shine_flush(shine, &written);
        out.insert(out.end(), data, data + written);
        shine_close(shine);
        shine = nullptr;
    }
    ~Encoder()
    {
        if (shine)
            shine_close(shine);
    }
};

// an Ogg Vorbis track as an MP3 (44.1 kHz stereo; another rate resampled, one channel doubled); empty when the Ogg
// can't be read
std::vector<uint8_t> OggToMp3(const uint8_t *ogg, size_t n, int bitrate, std::string &why)
{
    int err = 0;
    stb_vorbis *v = stb_vorbis_open_memory(ogg, (int)n, &err, nullptr);
    if (!v) {
        why = "not an Ogg Vorbis stream (" + std::to_string(err) + ")";
        return std::vector<uint8_t>();
    }
    stb_vorbis_info info = stb_vorbis_get_info(v);
    Encoder enc;
    if (!enc.open(bitrate)) {
        stb_vorbis_close(v);
        why = "the MP3 encoder refused " + std::to_string(bitrate) + " kbit/s";
        return std::vector<uint8_t>();
    }
    const int CHUNK = 4096;
    std::vector<short> buf(CHUNK * 2);
    std::vector<int16_t> res;
    double step = (double)info.sample_rate / 44100.0, pos = 0.0;  // the resampler's position in the input
    int16_t last[2] = {0, 0};
    bool resample = info.sample_rate != 44100 && info.sample_rate > 0;
    for (;;) {
        int got = stb_vorbis_get_samples_short_interleaved(v, 2, buf.data(), CHUNK * 2);
        if (got <= 0)
            break;
        if (!resample) {
            enc.push(buf.data(), (size_t)got);
            continue;
        }
        // linear: pos counts from the last sample of the previous piece (index -1 here)
        res.clear();
        while (pos < got - 1 + 1e-9) {
            int i = (int)floor(pos);
            double f = pos - i;
            for (int c = 0; c < 2; c++) {
                int a = i < 0 ? last[c] : buf[i * 2 + c];
                int b = buf[(i + 1) * 2 + c];
                res.push_back((int16_t)(a + (b - a) * f));
            }
            pos += step;
        }
        pos -= got;
        last[0] = buf[(got - 1) * 2];
        last[1] = buf[(got - 1) * 2 + 1];
        enc.push(res.data(), res.size() / 2);
    }
    stb_vorbis_close(v);
    enc.finish();
    if (enc.out.empty())
        why = "no audio in it";
    return enc.out;
}

// an Ogg stream's real length: its pages up to the one that ends it. The PC's TRAKLKUP.DAT gives some tracks more
// bytes than they have (each pack's last track counts its 8068-byte header twice and runs past the file's end; a few
// before it run into the next track's header): what follows the Ogg isn't the track's
size_t OggLength(const uint8_t *data, size_t n)
{
    size_t pos = 0;
    while (pos + 27 <= n && memcmp(data + pos, "OggS", 4) == 0) {
        uint8_t flags = data[pos + 5];
        int segments = data[pos + 26];
        if (pos + 27 + segments > n)
            break;
        size_t body = 0;
        for (int i = 0; i < segments; i++)
            body += data[pos + 27 + i];
        size_t page = 27 + segments + body;
        if (pos + page > n)
            break;
        pos += page;
        if (flags & 4)  // (the last page)
            break;
    }
    return pos ? pos : n;
}

int64_t FileSize(FILE *f)
{
#ifdef _WIN32
    if (_fseeki64(f, 0, SEEK_END) != 0)
        return -1;
    return _ftelli64(f);
#else
    if (fseeko(f, 0, SEEK_END) != 0)
        return -1;
    return (int64_t)ftello(f);
#endif
}

std::vector<uint8_t> SilentMp3(int bitrate)
{
    Encoder enc;
    if (!enc.open(bitrate))
        return std::vector<uint8_t>();
    std::vector<int16_t> zero(44100 * 2, 0);
    enc.push(zero.data(), 44100);
    enc.finish();
    return enc.out;
}

}  // namespace

int64_t sfxBytes(const std::string &srcAudio)
{
    std::string sfx = fs::resolveNoCase(srcAudio, "SFX");
    std::vector<fs::Entry> entries;
    int64_t total = 0;
    if (!sfx.empty() && fs::list(sfx, entries))
        for (auto &e : entries)
            if (!e.isDir)
                total += e.size;
    return total;
}

int64_t streamBytes(const std::string &srcAudio)
{
    std::string dir = fs::resolveNoCase(srcAudio, "streams");
    std::vector<fs::Entry> entries;
    int64_t total = 0;
    if (!dir.empty() && fs::list(dir, entries))
        for (auto &e : entries)
            if (!e.isDir)
                total += e.size;
    return total;
}

bool convertSfx(const std::string &srcAudio, const std::string &dstAudio, Report &report, SfxStats &stats,
                std::string &error, bool halfRate)
{
    std::vector<uint8_t> paks, lookup, slots;
    std::string pakPath = Config(srcAudio, "PAKFILES.DAT"), lookupPath = Config(srcAudio, "BANKLKUP.DAT"),
                slotPath = Config(srcAudio, "BANKSLOT.DAT");
    if (pakPath.empty() || lookupPath.empty() || slotPath.empty() || !fs::readAll(pakPath, paks) ||
        !fs::readAll(lookupPath, lookup) || !fs::readAll(slotPath, slots)) {
        error = "audio/CONFIG needs PAKFILES.DAT, BANKLKUP.DAT and BANKSLOT.DAT";
        return false;
    }
    std::vector<std::string> packs = PackNames(paks);
    std::vector<Bank> banks;
    for (size_t i = 0; i + 12 <= lookup.size(); i += 12) {
        Bank b;
        b.index = (int)(i / 12);
        b.pack = lookup[i];
        b.offset = U32(&lookup[i + 4]);
        b.bytes = U32(&lookup[i + 8]);
        b.newOffset = b.newBytes = 0;
        banks.push_back(b);
    }
    std::string dstSfx = fs::join(dstAudio, "SFX"), dstConfig = fs::join(dstAudio, "CONFIG");
    fs::makeDirs(dstSfx);
    fs::makeDirs(dstConfig);
    // what fits in a slot before and after: every bank's data and every sound, PCM and ADPCM
    std::vector<std::pair<uint32_t, uint32_t>> sizes;
    for (size_t p = 0; p < packs.size(); p++) {
        std::string src = fs::resolveNoCase(srcAudio, "SFX/" + packs[p]);
        if (src.empty()) {
            report.line("sound effects: no " + packs[p] + " (left out)");
            continue;
        }
        FILE *in = fs::open(src, "rb");
        FILE *out = fs::open(fs::join(dstSfx, packs[p]), "wb");
        if (!in || !out) {
            if (in) fclose(in);
            if (out) fclose(out);
            error = "can't read " + src + " or write its copy";
            return false;
        }
        uint32_t position = 0;
        std::vector<uint8_t> header(BANK_HEADER), data, adpcm;
        std::vector<int16_t> pcm;
        bool failed = false;
        for (Bank &b : banks) {
            if (b.pack != p)
                continue;
            if (report.cancelled && report.cancelled()) {
                fclose(in);
                fclose(out);
                error = "cancelled";
                return false;
            }
            data.resize(b.bytes);
            if (!ReadAt(in, b.offset, header.data(), BANK_HEADER) ||
                (b.bytes && !ReadAt(in, (int64_t)b.offset + BANK_HEADER, data.data(), b.bytes))) {
                report.line("sound effects: bank " + std::to_string(b.index) + " of " + packs[p] +
                            " is cut short (left empty)");
                data.clear();
            }
            int numSounds = (int16_t)(header[0] | header[1] << 8);
            if (numSounds < 0 || numSounds > MAX_SOUNDS)
                numSounds = 0;
            adpcm.clear();
            for (int s = 0; s < numSounds; s++) {
                uint8_t *sound = &header[4 + 12 * s];
                uint32_t start = U32(sound);
                uint32_t end = s + 1 < numSounds ? U32(&header[4 + 12 * (s + 1)]) : (uint32_t)data.size();
                if (start > data.size()) start = (uint32_t)data.size();
                if (end > data.size() || end < start) end = start;
                uint32_t samples = (end - start) / 2;
                pcm.resize(samples ? samples : 1);
                if (samples)
                    memcpy(pcm.data(), &data[start], samples * 2);  // (little-endian, as the PC's)
                else
                    pcm[0] = 0;
                // half the rate: each two samples averaged (a simple low-pass before dropping every other one), the
                // header's frequency (bytes 8-9) and loop start in samples (4-7, -1 none) halved with it
                uint16_t rate = (uint16_t)(sound[8] | sound[9] << 8);
                if (halfRate && samples >= 2 && rate > 16000) {
                    uint32_t half = samples / 2;
                    for (uint32_t k = 0; k < half; k++)
                        pcm[k] = (int16_t)(((int32_t)pcm[2 * k] + pcm[2 * k + 1]) / 2);
                    samples = half;
                    rate = (uint16_t)(rate / 2);
                    sound[8] = (uint8_t)rate;
                    sound[9] = (uint8_t)(rate >> 8);
                    int32_t loop = (int32_t)U32(sound + 4);
                    if (loop > 0)
                        Set32(sound + 4, (uint32_t)(loop / 2));
                    stats.halved++;
                }
                size_t at = adpcm.size();
                adpcm.resize(at + SfxaSoundBytes(samples));
                SfxaEncodeSound(pcm.data(), samples, &adpcm[at]);
                Set32(sound, (uint32_t)at);
                sizes.push_back(std::make_pair(end - start, (uint32_t)(adpcm.size() - at)));
                stats.sounds++;
                stats.pcmBytes += end - start;
            }
            sizes.push_back(std::make_pair((uint32_t)data.size(), (uint32_t)adpcm.size()));
            b.newOffset = position;
            b.newBytes = (uint32_t)adpcm.size();
            if (fwrite(header.data(), 1, BANK_HEADER, out) != BANK_HEADER ||
                (!adpcm.empty() && fwrite(adpcm.data(), 1, adpcm.size(), out) != adpcm.size()))
                failed = true;
            position += (uint32_t)(BANK_HEADER + adpcm.size());
            // (each bank on a 4-byte boundary)
            static const uint8_t zero[4] = {0, 0, 0, 0};
            size_t pad = (4 - position % 4) % 4;
            if (pad && fwrite(zero, 1, pad, out) != pad)
                failed = true;
            position += (uint32_t)pad;
            stats.banks++;
            stats.adpcmBytes += adpcm.size();
            if (report.advance)
                report.advance(BANK_HEADER + b.bytes);
        }
        // the end to a 2048-byte sector and two more: the game's bank loader reads two sectors past a bank's end
        {
            static const uint8_t zero[2048] = {0};
            size_t pad = (size_t)((2048 - position % 2048) % 2048) + 2 * 2048;
            while (pad > 0 && !failed) {
                size_t n = pad < sizeof(zero) ? pad : sizeof(zero);
                if (fwrite(zero, 1, n, out) != n)
                    failed = true;
                pad -= n;
                position += (uint32_t)n;
            }
        }
        fclose(in);
        if (fclose(out) != 0 || failed) {
            error = "can't write " + fs::join(dstSfx, packs[p]) + " (disk full?)";
            return false;
        }
    }
    for (const Bank &b : banks) {
        Set32(&lookup[b.index * 12 + 4], b.newOffset);
        Set32(&lookup[b.index * 12 + 8], b.newBytes);
    }
    // the slots: each as big as the largest ADPCM bank or sound whose PCM fitted it
    std::sort(sizes.begin(), sizes.end());
    if (slots.size() >= 2) {
        int count = slots[0] | slots[1] << 8;
        for (int i = 0; i < count && 2 + (i + 1) * BANK_SLOT <= slots.size(); i++) {
            uint8_t *slot = &slots[2 + i * BANK_SLOT];
            uint32_t capacity = U32(slot + 4), most = 0;
            for (auto &s : sizes) {
                if (s.first > capacity)
                    break;
                most = std::max(most, s.second);
            }
            if (most == 0)
                most = capacity / 3 + SFXA_HEADER + SFXA_BYTES;
            most = std::min(capacity, (most + 15) & ~15u);
            stats.slotsBefore += capacity;
            stats.slotsAfter += most;
            Set32(slot + 4, most);
        }
    }
    static const char marker[] =
        "The sound effect packs (audio/SFX) are the PSP port's 4-bit ADPCM (port/psp/common/sfxadpcm.h).\r\n";
    if (!fs::writeAll(fs::join(dstConfig, "BANKLKUP.DAT"), lookup) ||
        !fs::writeAll(fs::join(dstConfig, "BANKSLOT.DAT"), slots) ||
        !fs::writeAll(fs::join(dstConfig, "PAKFILES.DAT"), paks) ||
        !fs::writeAll(fs::join(dstConfig, "SFXADPCM.DAT"), (const uint8_t *)marker, sizeof(marker) - 1)) {
        error = "can't write " + dstConfig;
        return false;
    }
    return true;
}

bool convertStreams(const std::string &srcAudio, const std::string &dstAudio, const StreamSettings &settings,
                    Report &report, std::string &error)
{
    std::vector<uint8_t> paks, lookup;
    std::string pakPath = Config(srcAudio, "STRMPAKS.DAT"), lookupPath = Config(srcAudio, "TRAKLKUP.DAT");
    if (pakPath.empty() || lookupPath.empty() || !fs::readAll(pakPath, paks) || !fs::readAll(lookupPath, lookup)) {
        error = "audio/CONFIG needs STRMPAKS.DAT and TRAKLKUP.DAT";
        return false;
    }
    std::vector<std::string> packs;
    for (size_t i = 0; i + 16 <= paks.size(); i += 16) {
        char name[17];
        memcpy(name, &paks[i], 16);
        name[16] = 0;
        packs.push_back(name);
    }
    struct Track {
        int index;
        uint8_t pack;
        uint32_t offset, size;
    };
    std::vector<Track> tracks;
    for (size_t i = 0; i + 12 <= lookup.size(); i += 12)
        tracks.push_back(Track{(int)(i / 12), lookup[i], U32(&lookup[i + 4]), U32(&lookup[i + 8])});
    std::string dstStreams = fs::join(dstAudio, "streams"), dstConfig = fs::join(dstAudio, "CONFIG");
    fs::makeDirs(dstStreams);
    fs::makeDirs(dstConfig);
    std::vector<uint8_t> silence;
    if (settings.silent) {
        silence = SilentMp3(settings.bitrate);
        if (silence.empty()) {
            error = "the MP3 encoder refused " + std::to_string(settings.bitrate) + " kbit/s";
            return false;
        }
    }
    int keptOgg = 0, clipped = 0;
    for (size_t p = 0; p < packs.size(); p++) {
        std::vector<Track> members;
        for (const Track &t : tracks)
            if (t.pack == p)
                members.push_back(t);
        if (packs[p].empty() || members.empty())
            continue;  // (the PC's STRMPAKS.DAT has an unnamed entry with no tracks)
        std::string src = fs::resolveNoCase(srcAudio, "streams/" + packs[p]);
        if (src.empty() || fs::isDir(src)) {
            report.line("streams: no " + packs[p] + " (left out)");
            continue;
        }
        FILE *in = fs::open(src, "rb");
        int64_t packSize = in ? FileSize(in) : -1;
        std::string dst = fs::join(dstStreams, packs[p]);
        FILE *out = fs::open(dst, "wb");
        if (!in || !out) {
            if (in) fclose(in);
            if (out) fclose(out);
            error = "can't read " + src + " or write " + dst;
            return false;
        }
        report.line("streams: " + packs[p] + ", " + std::to_string(members.size()) + " tracks" +
                    (settings.silent ? " (silent)" : ""));
        // the tracks read in order (one file, one reader), made MP3s by the threads, written in order
        std::mutex lock;
        std::condition_variable changed;
        struct Result {
            bool done = false;
            std::vector<uint8_t> header, audio;
            bool ogg = false;
            std::string why;
        };
        std::vector<Result> results(members.size());
        size_t nextRead = 0;
        std::atomic<bool> stop(false);
        bool readFailed = false;
        std::string readError;
        auto worker = [&]() {
            for (;;) {
                size_t i;
                std::vector<uint8_t> header(TRACK_HEADER), ogg;
                {
                    std::unique_lock<std::mutex> l(lock);
                    if (stop || nextRead >= members.size())
                        return;
                    i = nextRead++;
                    const Track &t = members[i];
                    // (a track's bytes past the pack's end aren't there: TRAKLKUP.DAT's last track of each pack)
                    int64_t start = (int64_t)t.offset + TRACK_HEADER;
                    int64_t size = t.size;
                    if (packSize >= 0 && start + size > packSize) {
                        size = packSize > start ? packSize - start : 0;
                        clipped++;
                    }
                    ogg.resize((size_t)size);
                    if (!ReadAt(in, t.offset, header.data(), TRACK_HEADER) ||
                        (size && !ReadAt(in, start, ogg.data(), (size_t)size))) {
                        readFailed = true;
                        readError = "track " + std::to_string(t.index) + " at " + std::to_string(t.offset) + ", " +
                                    std::to_string(t.size) + " bytes, pack " + std::to_string(packSize) + " bytes";
                        stop = true;
                        changed.notify_all();
                        return;
                    }
                }
                const Track &t = members[i];
                Transform(header.data(), header.size(), t.offset);
                Result r;
                r.header = header;
                if (settings.silent)
                    r.audio = silence;
                else {
                    Transform(ogg.data(), ogg.size(), (int64_t)t.offset + TRACK_HEADER);
                    ogg.resize(OggLength(ogg.data(), ogg.size()));
                    r.audio = OggToMp3(ogg.data(), ogg.size(), settings.bitrate, r.why);
                    if (r.audio.empty()) {
                        r.audio.swap(ogg);  // (kept: the game plays an Ogg with the CPU, slowly)
                        r.ogg = true;
                    }
                }
                r.done = true;
                std::unique_lock<std::mutex> l(lock);
                results[i] = std::move(r);
                changed.notify_all();
            }
        };
        int threads = std::max(1, settings.threads);
        std::vector<std::thread> pool;
        for (int k = 0; k < threads; k++)
            pool.emplace_back(worker);
        int64_t position = 0;
        bool writeFailed = false;
        for (size_t i = 0; i < members.size() && !stop; i++) {
            Result r;
            {
                std::unique_lock<std::mutex> l(lock);
                changed.wait(l, [&] { return results[i].done || stop; });
                if (!results[i].done)
                    break;
                r = std::move(results[i]);
                results[i] = Result();
            }
            if (r.ogg) {
                keptOgg++;
                report.line("  track " + std::to_string(members[i].index) + ": kept as Ogg (" + r.why + ")");
            }
            Transform(r.header.data(), r.header.size(), position);
            Transform(r.audio.data(), r.audio.size(), position + TRACK_HEADER);
            if (fwrite(r.header.data(), 1, r.header.size(), out) != r.header.size() ||
                (!r.audio.empty() && fwrite(r.audio.data(), 1, r.audio.size(), out) != r.audio.size()))
                writeFailed = true;
            uint8_t *entry = &lookup[members[i].index * 12];
            Set32(entry + 4, (uint32_t)position);
            Set32(entry + 8, (uint32_t)r.audio.size());
            position += TRACK_HEADER + r.audio.size();
            // each track on a 2048-byte boundary, as the PC's packs have them
            static const uint8_t zero[2048] = {0};
            size_t pad = (size_t)((2048 - position % 2048) % 2048);
            if (pad && fwrite(zero, 1, pad, out) != pad)
                writeFailed = true;
            position += pad;
            if (position > 0xffffffffLL)
                writeFailed = true;
            if (report.advance)
                report.advance(TRACK_HEADER + members[i].size);
            if (writeFailed || (report.cancelled && report.cancelled())) {
                std::unique_lock<std::mutex> l(lock);
                stop = true;
                changed.notify_all();
            }
        }
        for (auto &t : pool)
            t.join();
        fclose(in);
        bool closed = fclose(out) == 0;
        if (readFailed) {
            error = "can't read " + src + " (" + readError + ")";
            return false;
        }
        if (writeFailed || !closed) {
            error = "can't write " + dst + " (disk full?)";
            return false;
        }
        if (report.cancelled && report.cancelled()) {
            error = "cancelled";
            return false;
        }
    }
    if (!fs::writeAll(fs::join(dstConfig, "TRAKLKUP.DAT"), lookup) ||
        !fs::writeAll(fs::join(dstConfig, "STRMPAKS.DAT"), paks)) {
        error = "can't write " + dstConfig;
        return false;
    }
    if (clipped)
        report.line("streams: " + std::to_string(clipped) +
                    " tracks were listed longer than their pack (as the PC's TRAKLKUP.DAT has them): read to the end");
    if (keptOgg)
        report.line("streams: " + std::to_string(keptOgg) + " tracks kept as Ogg Vorbis (they play, using more CPU)");
    return true;
}

}  // namespace audioconv
