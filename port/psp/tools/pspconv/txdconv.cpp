#include "txdconv.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

namespace txdconv {

namespace {

const uint32_t RW_STRUCT = 0x01, RW_TEXTURENATIVE = 0x15, RW_TEXDICTIONARY = 0x16;
const uint32_t PLATFORM_D3D8 = 8, PLATFORM_D3D9 = 9, PLATFORM_PSP = 0x00505350;
const uint32_t FMT_1555 = 0x100, FMT_565 = 0x200, FMT_4444 = 0x300, FMT_LUM8 = 0x400, FMT_8888 = 0x500,
               FMT_888 = 0x600, FMT_MASK = 0xf00, FMT_PAL8 = 0x2000, FMT_PAL4 = 0x4000, FMT_MIPMAP = 0x8000;
const uint32_t DXT1 = 0x31545844, DXT2 = 0x32545844, DXT3 = 0x33545844, DXT4 = 0x34545844, DXT5 = 0x35545844;
const int PSM_T4 = 4, PSM_T8 = 5, PSM_8888 = 3;

uint32_t U32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t U16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
void Put32(std::vector<uint8_t> &v, uint32_t x)
{
    for (int i = 0; i < 4; i++)
        v.push_back((uint8_t)(x >> (8 * i)));
}
void Put16(std::vector<uint8_t> &v, uint32_t x)
{
    v.push_back((uint8_t)x);
    v.push_back((uint8_t)(x >> 8));
}

struct Bad {
    std::string why;
};

// ---- a PC texture decoded ----

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    uint8_t *at(int x, int y) { return &rgba[(size_t)(y * w + x) * 4]; }
    const uint8_t *at(int x, int y) const { return &rgba[(size_t)(y * w + x) * 4]; }
};

void Rgb565(uint16_t c, uint8_t *out)
{
    int r = c >> 11 & 31, g = c >> 5 & 63, b = c & 31;
    out[0] = (uint8_t)(r << 3 | r >> 2);
    out[1] = (uint8_t)(g << 2 | g >> 4);
    out[2] = (uint8_t)(b << 3 | b >> 2);
}

void DecodeDxt(const uint8_t *data, size_t size, int w, int h, uint32_t kind, Image &img)
{
    int bw = std::max(1, (w + 3) / 4), bh = std::max(1, (h + 3) / 4);
    int blockBytes = kind == DXT1 ? 8 : 16;
    if (size < (size_t)bw * bh * blockBytes)
        throw Bad{"DXT data too short"};
    img.w = w;
    img.h = h;
    img.rgba.assign((size_t)w * h * 4, 0);
    for (int by = 0; by < bh; by++)
        for (int bx = 0; bx < bw; bx++) {
            const uint8_t *b = data + ((size_t)by * bw + bx) * blockBytes;
            const uint8_t *col = b + blockBytes - 8;
            uint16_t c0 = U16(col), c1 = U16(col + 2);
            uint8_t pal[4][4];
            Rgb565(c0, pal[0]);
            Rgb565(c1, pal[1]);
            pal[0][3] = pal[1][3] = pal[2][3] = pal[3][3] = 255;
            bool four = kind != DXT1 || c0 > c1;
            for (int k = 0; k < 3; k++) {
                if (four) {
                    pal[2][k] = (uint8_t)((2 * pal[0][k] + pal[1][k]) / 3);
                    pal[3][k] = (uint8_t)((pal[0][k] + 2 * pal[1][k]) / 3);
                } else {
                    pal[2][k] = (uint8_t)((pal[0][k] + pal[1][k]) / 2);
                    pal[3][k] = 0;
                }
            }
            if (!four)
                pal[3][3] = 0;
            uint32_t bits = U32(col + 4);
            uint8_t alpha[16];
            if (kind == DXT3 || kind == DXT2) {
                for (int i = 0; i < 16; i++)
                    alpha[i] = (uint8_t)((b[i / 2] >> (4 * (i & 1)) & 15) * 17);
            } else if (kind == DXT5 || kind == DXT4) {
                int a0 = b[0], a1 = b[1];
                int table[8] = {a0, a1};
                if (a0 > a1)
                    for (int k = 1; k < 7; k++)
                        table[k + 1] = ((7 - k) * a0 + k * a1) / 7;
                else {
                    for (int k = 1; k < 5; k++)
                        table[k + 1] = ((5 - k) * a0 + k * a1) / 5;
                    table[6] = 0;
                    table[7] = 255;
                }
                uint64_t abits = 0;
                for (int i = 0; i < 6; i++)
                    abits |= (uint64_t)b[2 + i] << (8 * i);
                for (int i = 0; i < 16; i++)
                    alpha[i] = (uint8_t)table[abits >> (3 * i) & 7];
            } else
                for (int i = 0; i < 16; i++)
                    alpha[i] = 255;
            for (int i = 0; i < 16; i++) {
                int x = bx * 4 + (i & 3), y = by * 4 + (i >> 2);
                if (x >= w || y >= h)
                    continue;
                const uint8_t *p = pal[bits >> (2 * i) & 3];
                uint8_t *o = img.at(x, y);
                o[0] = p[0];
                o[1] = p[1];
                o[2] = p[2];
                o[3] = (uint8_t)(kind == DXT1 ? p[3] : alpha[i]);
            }
        }
}

// a D3D9 or D3D8 native texture's struct: its first level as RGBA; false for a platform this doesn't convert
bool DecodePc(const uint8_t *s, size_t n, uint32_t &filterAddr, char name[32], char mask[32], Image &img,
              bool &hasAlpha)
{
    if (n < 88)
        throw Bad{"texture struct too short"};
    uint32_t platform = U32(s);
    if (platform != PLATFORM_D3D9 && platform != PLATFORM_D3D8)
        return false;
    filterAddr = U32(s + 4);
    memcpy(name, s + 8, 32);
    memcpy(mask, s + 40, 32);
    uint32_t fmt = U32(s + 72);
    uint32_t d3dFormat = 0, flagAlpha = 0;
    bool compressed = false;
    int w, h;
    if (platform == PLATFORM_D3D9) {
        d3dFormat = U32(s + 76);
        w = U16(s + 80);
        h = U16(s + 82);
        uint8_t flags = s[87];
        flagAlpha = flags & 1;
        compressed = (flags & 8) != 0 || d3dFormat == DXT1 || d3dFormat == DXT2 || d3dFormat == DXT3 ||
                     d3dFormat == DXT4 || d3dFormat == DXT5;
    } else {
        flagAlpha = U32(s + 76);
        w = U16(s + 80);
        h = U16(s + 82);
        uint8_t dxt = s[87];
        if (dxt) {
            compressed = true;
            d3dFormat = 0x30545844 + ((uint32_t)dxt << 24);
        }
    }
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
        throw Bad{"bad size"};
    size_t pos = 88;
    const uint8_t *palette = NULL;
    int entries = 0;
    if (fmt & (FMT_PAL8 | FMT_PAL4)) {
        entries = fmt & FMT_PAL4 ? 32 : 256;
        if (pos + entries * 4 > n)
            throw Bad{"palette too short"};
        palette = s + pos;
        pos += entries * 4;
    }
    if (pos + 4 > n)
        throw Bad{"no level"};
    size_t size = U32(s + pos);
    pos += 4;
    if (pos + size > n)
        throw Bad{"level too short"};
    const uint8_t *data = s + pos;
    size_t count = (size_t)w * h;
    if (compressed) {
        DecodeDxt(data, size, w, h, d3dFormat, img);
    } else {
        img.w = w;
        img.h = h;
        img.rgba.assign(count * 4, 255);
        if (palette) {
            bool packed = size < count;
            if (packed && size < (count + 1) / 2)
                throw Bad{"palette indices too short"};
            for (size_t i = 0; i < count; i++) {
                int idx = packed ? (data[i / 2] >> (4 * (i & 1))) & 15 : data[i];
                if (idx >= entries)
                    idx = 0;
                memcpy(&img.rgba[i * 4], palette + idx * 4, 4);
            }
        } else {
            uint32_t pixel = fmt & FMT_MASK;
            int bpp = pixel == FMT_8888 || pixel == FMT_888 ? 4 : pixel == FMT_LUM8 ? 1 : 2;
            if (size < count * bpp)
                throw Bad{"pixels too short"};
            for (size_t i = 0; i < count; i++) {
                uint8_t *o = &img.rgba[i * 4];
                if (bpp == 4) {
                    const uint8_t *p = data + i * 4;
                    o[0] = p[2];
                    o[1] = p[1];
                    o[2] = p[0];
                    o[3] = pixel == FMT_888 ? 255 : p[3];
                } else if (bpp == 1) {
                    o[0] = o[1] = o[2] = data[i];
                    o[3] = 255;
                } else {
                    uint16_t p = U16(data + i * 2);
                    if (pixel == FMT_565) {
                        Rgb565(p, o);
                        o[3] = 255;
                    } else if (pixel == FMT_1555) {
                        o[0] = (uint8_t)((p >> 10 & 31) << 3);
                        o[1] = (uint8_t)((p >> 5 & 31) << 3);
                        o[2] = (uint8_t)((p & 31) << 3);
                        o[3] = p & 0x8000 ? 255 : 0;
                    } else if (pixel == FMT_4444) {
                        o[0] = (uint8_t)((p >> 8 & 15) * 17);
                        o[1] = (uint8_t)((p >> 4 & 15) * 17);
                        o[2] = (uint8_t)((p & 15) * 17);
                        o[3] = (uint8_t)((p >> 12) * 17);
                    }
                }
            }
        }
    }
    hasAlpha = flagAlpha != 0;
    for (size_t i = 0; i < count && !hasAlpha; i++)
        hasAlpha = img.rgba[i * 4 + 3] != 255;
    return true;
}

// ---- resizing (an area average, the colours weighted by their alpha so transparent pixels don't darken edges) ----

void Shrink(const Image &src, int tw, int th, Image &dst)
{
    dst.w = tw;
    dst.h = th;
    dst.rgba.assign((size_t)tw * th * 4, 0);
    double sx = (double)src.w / tw, sy = (double)src.h / th;
    std::vector<double> acc(4);
    for (int y = 0; y < th; y++) {
        double y0 = y * sy, y1 = (y + 1) * sy;
        for (int x = 0; x < tw; x++) {
            double x0 = x * sx, x1 = (x + 1) * sx;
            double r = 0, g = 0, b = 0, a = 0, weight = 0;
            for (int yy = (int)y0; yy < src.h && yy < y1; yy++) {
                double wy = std::min<double>(yy + 1, y1) - std::max<double>(yy, y0);
                if (wy <= 0)
                    continue;
                for (int xx = (int)x0; xx < src.w && xx < x1; xx++) {
                    double wx = std::min<double>(xx + 1, x1) - std::max<double>(xx, x0);
                    if (wx <= 0)
                        continue;
                    double wgt = wx * wy;
                    const uint8_t *p = src.at(xx, yy);
                    double pa = p[3] * wgt;
                    r += p[0] * pa;
                    g += p[1] * pa;
                    b += p[2] * pa;
                    a += pa;
                    weight += wgt;
                }
            }
            uint8_t *o = dst.at(x, y);
            if (a > 0) {
                o[0] = (uint8_t)std::min(255.0, r / a + 0.5);
                o[1] = (uint8_t)std::min(255.0, g / a + 0.5);
                o[2] = (uint8_t)std::min(255.0, b / a + 0.5);
            } else {
                // (all transparent: the plain average, for the filtering at its edges)
                const uint8_t *p = src.at(std::min(src.w - 1, (int)x0), std::min(src.h - 1, (int)y0));
                o[0] = p[0];
                o[1] = p[1];
                o[2] = p[2];
            }
            o[3] = (uint8_t)std::min(255.0, weight > 0 ? a / weight + 0.5 : 0);
        }
    }
}

int Pow2Floor(int x)
{
    int p = 1;
    while (p * 2 <= x)
        p *= 2;
    return p;
}

// ---- quantising (median cut, then a few rounds of k-means) ----

struct Quantiser {
    bool alpha;
    int channels() const { return alpha ? 4 : 3; }

    static int Dist(const uint8_t *a, const uint8_t *b, bool alpha)
    {
        int dr = a[0] - b[0], dg = a[1] - b[1], db = a[2] - b[2];
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (alpha) {
            int da = a[3] - b[3];
            d += da * da * 6;
        }
        return d;
    }

    static int Nearest(const uint8_t *p, const std::vector<uint8_t> &pal, int n, bool alpha)
    {
        int best = 0, bestD = 0x7fffffff;
        for (int i = 0; i < n; i++) {
            int d = Dist(p, &pal[i * 4], alpha);
            if (d < bestD) {
                bestD = d;
                best = i;
                if (d == 0)
                    break;
            }
        }
        return best;
    }

    // the palette (n entries, RGBA) of these pixels
    std::vector<uint8_t> Palette(const Image &img, int n)
    {
        size_t count = (size_t)img.w * img.h;
        // the distinct colours with their counts
        std::vector<uint32_t> colours(count);
        for (size_t i = 0; i < count; i++) {
            const uint8_t *p = &img.rgba[i * 4];
            colours[i] = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)(alpha ? p[3] : 255) << 24;
        }
        std::sort(colours.begin(), colours.end());
        struct C {
            uint8_t c[4];
            uint32_t n;
        };
        std::vector<C> distinct;
        for (size_t i = 0; i < count;) {
            size_t j = i;
            while (j < count && colours[j] == colours[i])
                j++;
            C c;
            for (int k = 0; k < 4; k++)
                c.c[k] = (uint8_t)(colours[i] >> (8 * k));
            c.n = (uint32_t)(j - i);
            distinct.push_back(c);
            i = j;
        }
        std::vector<uint8_t> pal((size_t)n * 4, 0);
        if ((int)distinct.size() <= n) {
            for (size_t i = 0; i < distinct.size(); i++)
                memcpy(&pal[i * 4], distinct[i].c, 4);
            for (int i = (int)distinct.size(); i < n; i++)
                memcpy(&pal[i * 4], distinct[0].c, 4);
            return pal;
        }
        // median cut over the distinct colours, weighted by their counts
        struct Box {
            size_t begin, end;
            uint64_t weight;
            int axis, range;
        };
        auto measure = [&](Box &b) {
            int lo[4] = {255, 255, 255, 255}, hi[4] = {0, 0, 0, 0};
            b.weight = 0;
            for (size_t i = b.begin; i < b.end; i++) {
                for (int k = 0; k < channels(); k++) {
                    lo[k] = std::min<int>(lo[k], distinct[i].c[k]);
                    hi[k] = std::max<int>(hi[k], distinct[i].c[k]);
                }
                b.weight += distinct[i].n;
            }
            static const int scale[4] = {3, 4, 2, 5};
            b.range = -1;
            for (int k = 0; k < channels(); k++)
                if ((hi[k] - lo[k]) * scale[k] > b.range) {
                    b.range = (hi[k] - lo[k]) * scale[k];
                    b.axis = k;
                }
        };
        std::vector<Box> boxes(1);
        boxes[0].begin = 0;
        boxes[0].end = distinct.size();
        measure(boxes[0]);
        while ((int)boxes.size() < n) {
            int pick = -1;
            double best = 0;
            for (size_t i = 0; i < boxes.size(); i++) {
                if (boxes[i].end - boxes[i].begin < 2 || boxes[i].range <= 0)
                    continue;
                double score = (double)boxes[i].range * sqrt((double)boxes[i].weight);
                if (score > best) {
                    best = score;
                    pick = (int)i;
                }
            }
            if (pick < 0)
                break;
            Box b = boxes[pick];
            int axis = b.axis;
            std::sort(distinct.begin() + b.begin, distinct.begin() + b.end,
                      [axis](const C &x, const C &y) { return x.c[axis] < y.c[axis]; });
            uint64_t half = b.weight / 2, run = 0;
            size_t cut = b.begin + 1;
            for (size_t i = b.begin; i < b.end - 1; i++) {
                run += distinct[i].n;
                cut = i + 1;
                if (run >= half)
                    break;
            }
            Box l = {b.begin, cut, 0, 0, 0}, r = {cut, b.end, 0, 0, 0};
            measure(l);
            measure(r);
            boxes[pick] = l;
            boxes.push_back(r);
        }
        int used = (int)boxes.size();
        for (int i = 0; i < used; i++) {
            double sum[4] = {0, 0, 0, 0}, wsum = 0;
            for (size_t j = boxes[i].begin; j < boxes[i].end; j++) {
                for (int k = 0; k < 4; k++)
                    sum[k] += distinct[j].c[k] * (double)distinct[j].n;
                wsum += distinct[j].n;
            }
            for (int k = 0; k < 4; k++)
                pal[i * 4 + k] = (uint8_t)(sum[k] / wsum + 0.5);
        }
        // k-means over the distinct colours: each entry the mean of the colours nearest it
        for (int round = 0; round < 3; round++) {
            std::vector<double> sum((size_t)used * 4, 0.0), wsum(used, 0.0);
            for (const C &c : distinct) {
                int i = Nearest(c.c, pal, used, alpha);
                for (int k = 0; k < 4; k++)
                    sum[i * 4 + k] += c.c[k] * (double)c.n;
                wsum[i] += c.n;
            }
            for (int i = 0; i < used; i++)
                if (wsum[i] > 0)
                    for (int k = 0; k < 4; k++)
                        pal[i * 4 + k] = (uint8_t)(sum[i * 4 + k] / wsum[i] + 0.5);
        }
        for (int i = used; i < n; i++)
            memcpy(&pal[i * 4], &pal[0], 4);
        if (!alpha)
            for (int i = 0; i < n; i++)
                pal[i * 4 + 3] = 255;
        return pal;
    }
};

// whether an image has no more than n distinct colours
bool FewColours(const Image &img, bool alpha, int n)
{
    uint32_t seen[256];
    int count = 0;
    for (size_t i = 0; i < img.rgba.size() / 4; i++) {
        const uint8_t *p = &img.rgba[i * 4];
        uint32_t c = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)(alpha ? p[3] : 255) << 24;
        int k = 0;
        while (k < count && seen[k] != c)
            k++;
        if (k == count) {
            if (count == n)
                return false;
            seen[count++] = c;
        }
    }
    return true;
}

// each pixel's nearest palette entry (a cache of the colours already looked up: most textures repeat theirs. A slot is
// used only once filled: its empty mark was 0xffffffff, which is opaque white's own key, and white looked up first
// found the empty slot's 0, palette entry 0: the fonts' letters (opaque white inside, softer at the edges) lost their
// insides and drew as hollow outlines, and any texture's opaque white took its palette's first colour)
std::vector<uint8_t> Indices(const Image &l, const std::vector<uint8_t> &pal, int colours, bool hasAlpha)
{
    std::vector<uint8_t> idx((size_t)l.w * l.h);
    std::vector<uint32_t> keys(4096, 0);
    std::vector<uint8_t> vals(4096), filled(4096, 0);
    for (size_t i = 0; i < idx.size(); i++) {
        const uint8_t *p = &l.rgba[i * 4];
        uint32_t key = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)(hasAlpha ? p[3] : 255) << 24;
        uint32_t slot = (key * 2654435761u) >> 20;
        if (filled[slot] && keys[slot] == key) {
            idx[i] = vals[slot];
            continue;
        }
        uint8_t v = (uint8_t)Quantiser::Nearest(p, pal, colours, hasAlpha);
        keys[slot] = key;
        vals[slot] = v;
        filled[slot] = 1;
        idx[i] = v;
    }
    return idx;
}

// sixteenWhenClose's test: the 256-colour picture (as the game would have it) against its own 16-colour version: the
// RMS difference per channel (Dist's weights; alpha counted when it has alpha, pixels clear in both left out) and
// the share of pixels off by more than 24 in a channel. The 16 colours come from the 256-colour picture, as measured
bool CloseInSixteen(const Image &l, const std::vector<uint8_t> &pal256, bool hasAlpha, bool binaryAlpha,
                    float limit, std::vector<uint8_t> &pal16)
{
    std::vector<uint8_t> idx = Indices(l, pal256, 256, hasAlpha);
    Image eight = l;
    for (size_t i = 0; i < idx.size(); i++)
        memcpy(&eight.rgba[i * 4], &pal256[idx[i] * 4], 4);
    Quantiser q;
    q.alpha = hasAlpha;
    pal16 = q.Palette(eight, 16);
    if (binaryAlpha)
        for (int i = 0; i < 16; i++)
            pal16[i * 4 + 3] = pal16[i * 4 + 3] >= 128 ? 255 : 0;
    std::vector<uint8_t> idx16 = Indices(eight, pal16, 16, hasAlpha);
    double sum = 0;
    size_t off = 0, n = idx.size();
    for (size_t i = 0; i < n; i++) {
        const uint8_t *a = &eight.rgba[i * 4], *b = &pal16[idx16[i] * 4];
        if (hasAlpha && a[3] == 0 && b[3] == 0)
            continue;
        sum += Quantiser::Dist(a, b, hasAlpha) / (hasAlpha ? 15.0 : 9.0);
        int m = std::max(abs(a[0] - b[0]), std::max(abs(a[1] - b[1]), abs(a[2] - b[2])));
        if (hasAlpha)
            m = std::max(m, abs(a[3] - b[3]));
        if (m > 24)
            off++;
    }
    return n > 0 && sqrt(sum / n) <= limit && off * 50 <= n;
}

// a level's indices as the GE reads them: rows padded to the buffer width, the height to 8 rows, swizzled
std::vector<uint8_t> PackLevel(const std::vector<uint8_t> &idx, int w, int h, int bits)
{
    int row = std::max(16, (w * bits / 8 + 15) / 16 * 16);
    int rows = (h + 7) / 8 * 8;
    std::vector<uint8_t> linear((size_t)row * rows, 0);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t v = idx[(size_t)y * w + x];
            if (bits == 8)
                linear[(size_t)y * row + x] = v;
            else
                linear[(size_t)y * row + x / 2] |= (uint8_t)((v & 15) << (4 * (x & 1)));
        }
    std::vector<uint8_t> out(linear.size());
    size_t o = 0;
    for (int by = 0; by < rows / 8; by++)
        for (int bx = 0; bx < row / 16; bx++)
            for (int r = 0; r < 8; r++) {
                memcpy(&out[o], &linear[(size_t)(by * 8 + r) * row + bx * 16], 16);
                o += 16;
            }
    return out;
}

// a level's RGBA as the GE's 8888 reads it (R, G, B, A in memory): rows padded to 16 bytes, the height to 8 rows,
// swizzled
std::vector<uint8_t> PackLevel32(const std::vector<uint8_t> &rgba, int w, int h)
{
    int row = std::max(16, (w * 4 + 15) / 16 * 16);
    int rows = (h + 7) / 8 * 8;
    std::vector<uint8_t> linear((size_t)row * rows, 0);
    for (int y = 0; y < h; y++)
        memcpy(&linear[(size_t)y * row], &rgba[(size_t)y * w * 4], (size_t)w * 4);
    std::vector<uint8_t> out(linear.size());
    size_t o = 0;
    for (int by = 0; by < rows / 8; by++)
        for (int bx = 0; bx < row / 16; bx++)
            for (int r = 0; r < 8; r++) {
                memcpy(&out[o], &linear[(size_t)(by * 8 + r) * row + bx * 16], 16);
                o += 16;
            }
    return out;
}

// a native texture's struct made the PSP's (empty: kept as it is)
std::vector<uint8_t> ConvertTexture(const uint8_t *s, size_t n, const Settings &set, Stats &stats)
{
    uint32_t filterAddr;
    char name[32], mask[32];
    Image src;
    bool hasAlpha;
    if (!DecodePc(s, n, filterAddr, name, mask, src, hasAlpha)) {
        stats.kept++;
        return std::vector<uint8_t>();
    }
    // its alpha only 0 or 255: a cutout, kept so after the shrinking and the palette
    bool binaryAlpha = hasAlpha;
    for (size_t i = 0; i < src.rgba.size() / 4 && binaryAlpha; i++)
        binaryAlpha = src.rgba[i * 4 + 3] == 0 || src.rgba[i * 4 + 3] == 255;

    // one the game edits as 32-bit pixels: kept 32-bit
    bool trueColour = set.trueColourAll;
    int trueMax = -1;
    {
        std::string lower(name, strnlen(name, 32));
        for (auto &c : lower)
            c = (char)tolower((unsigned char)c);
        for (const auto &t : set.trueColour)
            if (t.first == lower) {
                trueColour = true;
                trueMax = t.second;
            }
    }

    bool font = false;
    if (set.fontSize > 0 && !trueColour) {
        std::string lower(name, strnlen(name, 32));
        for (auto &c : lower)
            c = (char)tolower((unsigned char)c);
        font = lower == "font1" || lower == "font2";
    }
    int tw = Pow2Floor(src.w), th = Pow2Floor(src.h);
    int maxSize = font ? std::max(set.maxSize, set.fontSize) : set.maxSize;
    if (font) {
        binaryAlpha = false;                        // (blended, so the filtering's in-between alpha shows)
        filterAddr = (filterAddr & ~0xffu) | 0x02;  // rwFILTERLINEAR
    }
    if (trueMax == 0) {
        // PC's size and shape exactly (the code finds the letters by where they are)
        tw = src.w;
        th = src.h;
        maxSize = std::max(tw, th);
    } else if (trueMax > 0)
        maxSize = trueMax;
    size_t len = strnlen(name, 32);
    if (len >= 4) {
        std::string end(name + len - 4, name + len);
        for (auto &c : end)
            c = (char)tolower((unsigned char)c);
        if (end == "icon" && set.iconSize > maxSize)
            maxSize = set.iconSize;
    }
    while (tw > maxSize || th > maxSize) {
        tw = std::max(1, tw / 2);
        th = std::max(1, th / 2);
    }
    std::vector<Image> levels(1);
    if (tw != src.w || th != src.h) {
        Shrink(src, tw, th, levels[0]);
        // A font's letters at half size: their thin strokes' alpha is in between, and cut at 128 they broke up (the
        // menus' small letters lost pieces, the gothic titles went jagged). Kept, blended, they stay whole
        if (set.softShrunkAlpha && !trueColour)
            binaryAlpha = false;
    } else
        levels[0] = src;
    if (trueColour) {
        std::vector<uint8_t> out;
        Put32(out, PLATFORM_PSP);
        Put32(out, filterAddr);
        out.insert(out.end(), name, name + 32);
        out.insert(out.end(), mask, mask + 32);
        out[8 + 31] = 0;
        out[40 + 31] = 0;
        Put32(out, FMT_8888);
        Put16(out, (uint32_t)tw);
        Put16(out, (uint32_t)th);
        out.push_back((uint8_t)PSM_8888);
        out.push_back(1);
        out.push_back(1);  // swizzled
        out.push_back((uint8_t)(!hasAlpha ? 0 : binaryAlpha ? 2 : 1));
        Put32(out, 0);  // no palette
        for (size_t i = 0; i < levels[0].rgba.size() / 4; i++) {
            uint8_t &a = levels[0].rgba[i * 4 + 3];
            a = !hasAlpha ? 255 : binaryAlpha ? (a >= 128 ? 255 : 0) : a;
        }
        std::vector<uint8_t> d = PackLevel32(levels[0].rgba, tw, th);
        Put32(out, (uint32_t)d.size());
        out.insert(out.end(), d.begin(), d.end());
        stats.textures++;
        return out;
    }
    if (set.mips)
        while (levels.size() < 4 && std::min(levels.back().w, levels.back().h) >= 16) {
            Image next;
            Shrink(levels.back(), levels.back().w / 2, levels.back().h / 2, next);
            levels.push_back(next);
        }
    if (binaryAlpha)
        for (Image &l : levels)
            for (size_t i = 0; i < l.rgba.size() / 4; i++)
                l.rgba[i * 4 + 3] = l.rgba[i * 4 + 3] >= 128 ? 255 : 0;

    Quantiser q;
    q.alpha = hasAlpha;
    // 16 colours when it has no more than that, whatever was asked
    int colours = set.colours <= 16 || font ? 16 : 256;
    std::vector<uint8_t> pal;
    if (colours == 256 && FewColours(levels[0], hasAlpha, 16)) {
        colours = 16;
        pal = q.Palette(levels[0], 16);
    } else
        pal = q.Palette(levels[0], colours);
    if (binaryAlpha)
        for (int i = 0; i < colours; i++)
            pal[i * 4 + 3] = pal[i * 4 + 3] >= 128 ? 255 : 0;
    // 16 colours where they look the same as the 256 (sixteenWhenClose)
    if (colours == 256 && set.sixteenWhenClose > 0.0f && levels[0].w >= 8 && levels[0].h >= 8) {
        std::vector<uint8_t> pal16;
        if (CloseInSixteen(levels[0], pal, hasAlpha, binaryAlpha, set.sixteenWhenClose, pal16)) {
            colours = 16;
            pal.swap(pal16);
            stats.sixteen++;
        }
    }
    int psm = colours == 16 ? PSM_T4 : PSM_T8, bits = colours == 16 ? 4 : 8;

    std::vector<std::vector<uint8_t>> data;
    for (Image &l : levels)
        data.push_back(PackLevel(Indices(l, pal, colours, hasAlpha), l.w, l.h, bits));

    std::vector<uint8_t> out;
    Put32(out, PLATFORM_PSP);
    Put32(out, filterAddr);
    out.insert(out.end(), name, name + 32);
    out.insert(out.end(), mask, mask + 32);
    out[8 + 31] = 0;
    out[40 + 31] = 0;
    Put32(out, FMT_8888 | (psm == PSM_T4 ? FMT_PAL4 : FMT_PAL8) | (levels.size() > 1 ? FMT_MIPMAP : 0));
    Put16(out, (uint32_t)tw);
    Put16(out, (uint32_t)th);
    out.push_back((uint8_t)psm);
    out.push_back((uint8_t)levels.size());
    out.push_back(1);  // swizzled
    bool anyTransparent = false;
    for (int i = 0; i < colours; i++)
        anyTransparent |= pal[i * 4 + 3] != 255;
    out.push_back((uint8_t)(!hasAlpha || !anyTransparent ? 0 : binaryAlpha ? 2 : 1));
    Put32(out, (uint32_t)colours);
    out.insert(out.end(), pal.begin(), pal.begin() + colours * 4);
    for (auto &d : data) {
        Put32(out, (uint32_t)d.size());
        out.insert(out.end(), d.begin(), d.end());
    }
    stats.textures++;
    return out;
}

}  // namespace

const std::vector<std::pair<std::string, int>> &RuntimeTrueColour()
{
    static const std::vector<std::pair<std::string, int>> list = {
        {"vehiclegrunge256", 64},  // CCarFXRenderer::InitialiseDirtTexture: 16 copies, faded from white
        {"platecharset", 0},       // CCustomCarPlateMgr: the number plates' letters
        {"roadsignfont", 0},       // CCustomRoadsignMgr: the road signs' letters
    };
    return list;
}

namespace {

void PutChunk(std::vector<uint8_t> &out, uint32_t kind, uint32_t version, const std::vector<uint8_t> &payload)
{
    Put32(out, kind);
    Put32(out, (uint32_t)payload.size());
    Put32(out, version);
    out.insert(out.end(), payload.begin(), payload.end());
}

// a native texture's name, lower case ("" when it can't tell)
std::string NativeName(const uint8_t *p, size_t n)
{
    // its first child is the struct: platform, filter, then the name
    if (n < 12 + 40 || U32(p) != RW_STRUCT)
        return std::string();
    std::string name((const char *)p + 12 + 8, strnlen((const char *)p + 12 + 8, 32));
    for (auto &c : name)
        c = (char)tolower((unsigned char)c);
    return name;
}

bool Kept(const Settings &set, const std::string &name)
{
    if (set.keepOnly.empty())
        return true;
    for (const std::string &k : set.keepOnly) {
        std::string l = k;
        for (auto &c : l)
            c = (char)tolower((unsigned char)c);
        if (l == name)
            return true;
    }
    return false;
}

// a chunk's children, rebuilt; a TextureNative's struct converted (and, with keepOnly, the dictionary's other
// textures left out and its count made to match)
std::vector<uint8_t> Children(const uint8_t *p, size_t n, uint32_t parent, const Settings &set, Stats &stats)
{
    std::vector<uint8_t> out;
    size_t pos = 0, countAt = (size_t)-1;
    int kept = 0;
    while (pos + 12 <= n) {
        uint32_t kind = U32(p + pos), size = U32(p + pos + 4), version = U32(p + pos + 8);
        if (pos + 12 + size > n)
            throw Bad{"chunk past its parent's end"};
        const uint8_t *body = p + pos + 12;
        if (parent == RW_TEXDICTIONARY && kind == RW_TEXTURENATIVE) {
            if (!Kept(set, NativeName(body, size))) {
                pos += 12 + size;
                continue;
            }
            kept++;
        }
        if (parent == RW_TEXDICTIONARY && kind == RW_STRUCT && size >= 2)
            countAt = out.size() + 12;
        std::vector<uint8_t> payload;
        if (kind == RW_TEXTURENATIVE)
            payload = Children(body, size, kind, set, stats);
        else if (kind == RW_STRUCT && parent == RW_TEXTURENATIVE) {
            payload = ConvertTexture(body, size, set, stats);
            if (payload.empty())
                payload.assign(body, body + size);
        } else
            payload.assign(body, body + size);
        PutChunk(out, kind, version, payload);
        pos += 12 + size;
    }
    if (pos != n)
        out.insert(out.end(), p + pos, p + n);  // (trailing bytes kept)
    if (!set.keepOnly.empty() && countAt != (size_t)-1) {
        out[countAt] = (uint8_t)kept;
        out[countAt + 1] = (uint8_t)(kept >> 8);
    }
    return out;
}

}  // namespace

bool convert(const uint8_t *data, size_t size, const Settings &settings, std::vector<uint8_t> &out, Stats &stats,
             std::string &error)
{
    if (size < 12 || U32(data) != RW_TEXDICTIONARY) {
        error = "not a texture dictionary";
        return false;
    }
    uint32_t chunkSize = U32(data + 4), version = U32(data + 8);
    if (12 + (size_t)chunkSize > size) {
        error = "cut short";
        return false;
    }
    try {
        Stats local;
        std::vector<uint8_t> body = Children(data + 12, chunkSize, RW_TEXDICTIONARY, settings, local);
        std::vector<uint8_t> result;
        PutChunk(result, RW_TEXDICTIONARY, version, body);
        if (12 + (size_t)chunkSize < size)  // (what follows the dictionary, as it is)
            result.insert(result.end(), data + 12 + chunkSize, data + size);
        out.swap(result);
        stats.textures += local.textures;
        stats.kept += local.kept;
        stats.sixteen += local.sixteen;
        stats.bytesIn += (int64_t)size;
        stats.bytesOut += (int64_t)out.size();
        return true;
    } catch (const Bad &b) {
        error = b.why;
        return false;
    }
}

}  // namespace txdconv
