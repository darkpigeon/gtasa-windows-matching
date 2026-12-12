#!/usr/bin/env python3
"""pspconv_sa: GTA San Andreas PC 1.0's data made into the PSP port's (port/psp, docs/psp-port.md).

usage: pspconv_sa.py GAME_FOLDER OUT_FOLDER [--world N] [--low] [--no-mips] [--no-audio] [--bitrate KBPS] [--jobs N]

GAME_FOLDER is a copy of the PC game's folder (models\\gta3.img, data\\, audio\\ ...). OUT_FOLDER gets the files that
change, at their paths in the game's folder; copy them over the copy that goes on the Memory Stick.

What it makes:
  - models\\gta3.img (and every other .img under models\\): each texture dictionary (.txd) in it converted, the rest
    as it is. The textures are shrunk (--world, 128 pixels by default: the PSP's screen is 480x272 and its memory
    32 or 64 MB), quantised to 256 colours (--low: 16, half the memory) and swizzled, the way the GE reads them
    fastest, with smaller mip levels (--no-mips: none);
  - the loose texture dictionaries (models\\*.txd, models\\generic\\*.txd, txd\\*.txd: fonts, the HUD, the menus,
    the particles, the loading screens): shrunk to 256 (fonts and menus) and quantised the same way;
  - audio\\streams\\* and audio\\CONFIG\\TRAKLKUP.DAT: every track of the radio, the cutscenes' music and the
    missions' streams made an MP3 (--bitrate, 96 kbit/s CBR by default; ffmpeg must be on the PATH), which the
    PSP's Media Engine decodes; PC's are Ogg Vorbis. --no-audio leaves them out.

It needs Python 3.8 or later with numpy and Pillow (pip install numpy pillow) and, for the audio, ffmpeg.

The PSP's native texture (the "PSP" platform), which port/psp/renderer/rwpsp_raster.cpp reads:
  struct chunk: u32 platform 0x00505350 ("PSP\\0"), u32 filter and addressing, char name[32], char mask[32],
  u32 RenderWare raster format, u16 width, u16 height (powers of two), u8 GE pixel format (4: 4-bit palette, 5:
  8-bit palette, 0/1/2/3: 5650/5551/4444/8888), u8 levels, u8 swizzled, u8 has alpha, u32 palette entries,
  the palette (RGBA bytes), then for each level u32 size and its data (rows of max(16, width * bits / 8) bytes,
  height rounded up to 8 rows, swizzled in the GE's 16 byte by 8 row blocks).
"""
import argparse
import concurrent.futures
import io
import os
import shutil
import struct
import subprocess
import sys

try:
    import numpy as np
    from PIL import Image
except ImportError:
    sys.exit("pspconv_sa needs numpy and Pillow: pip install numpy pillow")

RW_STRUCT = 0x01
RW_EXTENSION = 0x03
RW_TEXTURENATIVE = 0x15
RW_TEXDICTIONARY = 0x16

PSP_PLATFORM = 0x00505350
D3D9_PLATFORM = 9

PSM_5650, PSM_5551, PSM_4444, PSM_8888, PSM_T4, PSM_T8 = 0, 1, 2, 3, 4, 5

FMT_1555, FMT_565, FMT_4444, FMT_LUM8, FMT_8888, FMT_888 = 0x100, 0x200, 0x300, 0x400, 0x500, 0x600
FMT_MASK = 0xF00
FMT_AUTOMIPMAP, FMT_PAL8, FMT_PAL4, FMT_MIPMAP = 0x1000, 0x2000, 0x4000, 0x8000

DXT1, DXT3, DXT5 = 0x31545844, 0x33545844, 0x35545844

# PC's stream key (src/Game/Audio/AEStreamTransformer.cpp)
STREAM_KEY = bytes(b ^ i for i, b in enumerate(
    [0xea, 0x3b, 0xc6, 0xa2, 0x9e, 0xad, 0x12, 0xf4, 0x40, 0xb9, 0xdd, 0x28, 0x91, 0xe5, 0xf1, 0xfe]))
TRACK_HEADER_SIZE = 8068  # sizeof(tTrackHeader): 1000 beats of 8 bytes, 8 streams of 8, a short, padded

# ---------------------------------------------------------------------------------------------------- RenderWare


def read_chunk(data, pos):
    kind, size, version = struct.unpack_from("<III", data, pos)
    return kind, size, version, pos + 12


def chunk(kind, payload, version):
    return struct.pack("<III", kind, len(payload), version) + payload


# ---------------------------------------------------------------------------------------------------- decoding PC's


def rgb565(c):
    r = ((c >> 11) & 0x1f).astype(np.uint16)
    g = ((c >> 5) & 0x3f).astype(np.uint16)
    b = (c & 0x1f).astype(np.uint16)
    return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], -1).astype(np.uint8)


def decode_dxt(data, width, height, kind):
    bw, bh = max(1, (width + 3) // 4), max(1, (height + 3) // 4)
    block_bytes = 8 if kind == DXT1 else 16
    blocks = np.frombuffer(data, np.uint8, bw * bh * block_bytes).reshape(bh * bw, block_bytes)
    colour = blocks[:, -8:]
    c0 = colour[:, 0].astype(np.uint16) | (colour[:, 1].astype(np.uint16) << 8)
    c1 = colour[:, 2].astype(np.uint16) | (colour[:, 3].astype(np.uint16) << 8)
    p0, p1 = rgb565(c0).astype(np.int32), rgb565(c1).astype(np.int32)
    four = kind != DXT1
    opaque = (c0 > c1) | four
    p2 = np.where(opaque[:, None], (2 * p0 + p1) // 3, (p0 + p1) // 2)
    p3 = np.where(opaque[:, None], (p0 + 2 * p1) // 3, 0)
    palette = np.stack([p0, p1, p2, p3], 1)  # (blocks, 4, 3)
    alpha_pal = np.full((len(blocks), 4), 255, np.int32)
    alpha_pal[:, 3] = np.where(opaque, 255, 0)
    bits = colour[:, 4:8].astype(np.uint32)
    indices = bits[:, 0] | (bits[:, 1] << 8) | (bits[:, 2] << 16) | (bits[:, 3] << 24)
    idx = np.stack([(indices >> (2 * i)) & 3 for i in range(16)], 1)  # (blocks, 16)
    rgb = np.take_along_axis(palette, idx[:, :, None].repeat(3, 2), 1)
    if kind == DXT1:
        a = np.take_along_axis(alpha_pal, idx, 1)
    elif kind == DXT3:
        ab = blocks[:, :8]
        a = np.stack([((ab[:, i // 2] >> (4 * (i & 1))) & 0xf) * 17 for i in range(16)], 1)
    else:
        a0, a1 = blocks[:, 0].astype(np.int32), blocks[:, 1].astype(np.int32)
        table = np.zeros((len(blocks), 8), np.int32)
        table[:, 0], table[:, 1] = a0, a1
        big = a0 > a1
        for k in range(1, 7):
            table[:, k + 1] = np.where(big, ((7 - k) * a0 + k * a1) // 7, 0)
        for k in range(1, 5):
            table[:, k + 1] = np.where(big, table[:, k + 1], ((5 - k) * a0 + k * a1) // 5)
        table[:, 6] = np.where(big, table[:, 6], 0)
        table[:, 7] = np.where(big, table[:, 7], 255)
        ab = blocks[:, 2:8].astype(np.uint64)
        abits = sum(ab[:, i] << np.uint64(8 * i) for i in range(6))
        aidx = np.stack([((abits >> np.uint64(3 * i)) & np.uint64(7)).astype(np.int64) for i in range(16)], 1)
        a = np.take_along_axis(table, aidx, 1)
    pixels = np.concatenate([rgb, a[:, :, None]], 2).astype(np.uint8).reshape(bh, bw, 4, 4, 4)
    image = pixels.transpose(0, 2, 1, 3, 4).reshape(bh * 4, bw * 4, 4)
    return image[:height, :width]


def decode_d3d9(native):
    """A PC (D3D9) native texture's struct: (name, mask, filter/addressing, RGBA array, has alpha, raster format)."""
    (platform, filter_addr) = struct.unpack_from("<II", native, 0)
    name = native[8:40].split(b"\0")[0]
    mask = native[40:72].split(b"\0")[0]
    fmt, d3d_fmt, width, height, depth, levels, rtype, flags = struct.unpack_from("<IIHHBBBB", native, 72)
    pos = 88
    palette = None
    if fmt & (FMT_PAL8 | FMT_PAL4):
        entries = 32 if fmt & FMT_PAL4 else 256
        palette = np.frombuffer(native, np.uint8, entries * 4, pos).reshape(entries, 4)
        pos += entries * 4
    (size,) = struct.unpack_from("<I", native, pos)
    pos += 4
    data = native[pos:pos + size]
    count = width * height
    if flags & 8 or d3d_fmt in (DXT1, DXT3, DXT5):
        rgba = decode_dxt(data, width, height, d3d_fmt)
    elif palette is not None:
        if size >= count:
            idx = np.frombuffer(data, np.uint8, count)
        else:
            packed = np.frombuffer(data, np.uint8, (count + 1) // 2)
            idx = np.stack([packed & 0xf, packed >> 4], 1).reshape(-1)[:count]
        rgba = palette[idx].reshape(height, width, 4)
    else:
        pixel = fmt & FMT_MASK
        if pixel in (FMT_8888, FMT_888):
            bgra = np.frombuffer(data, np.uint8, count * 4).reshape(height, width, 4)
            rgba = bgra[:, :, [2, 1, 0, 3]].copy()
            if pixel == FMT_888:
                rgba[:, :, 3] = 255
        elif pixel == FMT_LUM8:
            lum = np.frombuffer(data, np.uint8, count).reshape(height, width)
            rgba = np.stack([lum, lum, lum, np.full_like(lum, 255)], -1)
        else:
            p = np.frombuffer(data, "<u2", count).reshape(height, width).astype(np.uint32)
            if pixel == FMT_565:
                rgba = np.concatenate([rgb565(p), np.full((height, width, 1), 255, np.uint8)], -1)
            elif pixel == FMT_1555:
                r, g, b = (p >> 10) & 0x1f, (p >> 5) & 0x1f, p & 0x1f
                a = np.where(p & 0x8000, 255, 0)
                rgba = np.stack([r << 3, g << 3, b << 3, a], -1).astype(np.uint8)
            elif pixel == FMT_4444:
                rgba = np.stack([((p >> 8) & 0xf) * 17, ((p >> 4) & 0xf) * 17, (p & 0xf) * 17, (p >> 12) * 17],
                                -1).astype(np.uint8)
            else:
                rgba = np.full((height, width, 4), 255, np.uint8)
    has_alpha = bool(flags & 1) or bool((rgba[:, :, 3] != 255).any())
    return name, mask, filter_addr, np.ascontiguousarray(rgba), has_alpha, fmt


# ---------------------------------------------------------------------------------------------------- the GE's


def pow2_floor(x):
    p = 1
    while p * 2 <= x:
        p *= 2
    return p


def swizzle(linear, width_bytes, rows):
    a = linear.reshape(rows // 8, 8, width_bytes // 16, 16)
    return a.transpose(0, 2, 1, 3).tobytes()


def level_layout(width, height, bits):
    row = max(16, (width * bits // 8 + 15) // 16 * 16)
    rows = (height + 7) // 8 * 8
    return row, rows


def pack_level(indices_or_pixels, width, height, bits):
    """A level's bytes as the GE reads them: rows padded to the buffer width, padded to 8 rows, swizzled."""
    row, rows = level_layout(width, height, bits)
    out = np.zeros((rows, row), np.uint8)
    if bits == 4:
        idx = indices_or_pixels.astype(np.uint8)
        if width % 2:
            idx = np.concatenate([idx, np.zeros((height, 1), np.uint8)], 1)
        packed = (idx[:, 0::2] & 0xf) | ((idx[:, 1::2] & 0xf) << 4)
        out[:height, :packed.shape[1]] = packed
    elif bits == 8:
        out[:height, :width] = indices_or_pixels
    else:
        raw = indices_or_pixels.reshape(height, -1).view(np.uint8)
        out[:height, :raw.shape[1]] = raw
    return swizzle(out, row, rows)


def nearest(rgba, palette, alpha):
    """Each pixel's nearest palette entry (RGB, and alpha when the texture has it)."""
    channels = 4 if alpha else 3
    pixels = rgba.reshape(-1, 4)[:, :channels].astype(np.int32)
    pal = palette[:, :channels].astype(np.int32)
    out = np.empty(len(pixels), np.uint8)
    for start in range(0, len(pixels), 4096):
        block = pixels[start:start + 4096]
        d = ((block[:, None, :] - pal[None, :, :]) ** 2).sum(-1)
        out[start:start + 4096] = d.argmin(1)
    return out.reshape(rgba.shape[:2])


def convert_texture(native, max_size, colours, mips):
    """A PC texture native struct made the PSP's; the PSP's left as it is."""
    (platform,) = struct.unpack_from("<I", native, 0)
    if platform != D3D9_PLATFORM:
        return native
    name, mask, filter_addr, rgba, has_alpha, fmt = decode_d3d9(native)
    h, w = rgba.shape[:2]
    # a power of two each side, at most max_size, the aspect ratio kept
    tw, th = pow2_floor(w), pow2_floor(h)
    while tw > max_size or th > max_size:
        tw, th = max(1, tw // 2), max(1, th // 2)
    image = Image.fromarray(rgba, "RGBA")
    if (tw, th) != (w, h):
        image = image.resize((tw, th), Image.LANCZOS if tw < w else Image.NEAREST)
    levels = [image]
    if mips:
        while len(levels) < 4 and min(levels[-1].size) >= 16:
            lw, lh = levels[-1].size
            levels.append(levels[-1].resize((lw // 2, lh // 2), Image.BOX))
    psm = PSM_T4 if colours <= 16 else PSM_T8
    bits = 4 if psm == PSM_T4 else 8
    if has_alpha:
        quantised = image.quantize(colors=colours, method=Image.Quantize.FASTOCTREE)
    else:
        quantised = image.convert("RGB").quantize(colors=colours, method=Image.Quantize.MEDIANCUT)
    palette_rgb = np.array(quantised.getpalette()[:colours * 3] + [0] * max(0, colours * 3 - len(quantised.getpalette())),
                           np.uint8).reshape(colours, 3)
    palette = np.full((colours, 4), 255, np.uint8)
    palette[:, :3] = palette_rgb
    if has_alpha:
        # each entry's alpha: the mean of its pixels' (FASTOCTREE keeps the colours' alpha in its palette mode RGBA)
        idx = np.asarray(quantised)
        alpha = np.asarray(image)[:, :, 3]
        for i in range(colours):
            sel = idx == i
            if sel.any():
                palette[i, 3] = int(alpha[sel].mean() + 0.5)
    data_levels = []
    for i, level in enumerate(levels):
        if i == 0:
            idx = np.asarray(quantised)
        else:
            idx = nearest(np.asarray(level.convert("RGBA")), palette, has_alpha)
        lw, lh = level.size
        data_levels.append(pack_level(idx, lw, lh, bits))
    raster_format = FMT_8888 | (FMT_PAL4 if psm == PSM_T4 else FMT_PAL8) | (FMT_MIPMAP if len(levels) > 1 else 0)
    out = struct.pack("<II32s32sIHHBBBBI", PSP_PLATFORM, filter_addr, name[:31], mask[:31], raster_format, tw, th,
                      psm, len(levels), 1, 1 if has_alpha else 0, colours)
    out += palette.tobytes()
    for level in data_levels:
        out += struct.pack("<I", len(level)) + level
    return out


def convert_txd(data, max_size, colours, mips):
    """A texture dictionary's chunks with every native texture converted."""
    kind, size, version, pos = read_chunk(data, 0)
    if kind != RW_TEXDICTIONARY:
        return data
    end = pos + size
    out = b""
    while pos < end:
        kind, size, ver, body = read_chunk(data, pos)
        payload = data[body:body + size]
        if kind == RW_TEXTURENATIVE:
            inner, ipos = b"", 0
            while ipos < size:
                k2, s2, v2, b2 = read_chunk(payload, ipos)
                p2 = payload[b2:b2 + s2]
                if k2 == RW_STRUCT:
                    p2 = convert_texture(p2, max_size, colours, mips)
                inner += chunk(k2, p2, v2)
                ipos = b2 + s2
            payload = inner
        out += chunk(kind, payload, ver)
        pos = body + size
    return chunk(RW_TEXDICTIONARY, out, version)


# ---------------------------------------------------------------------------------------------------- IMG archives


def read_img(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"VER2":
        raise SystemExit(f"{path}: not an SA (VER2) image")
    (count,) = struct.unpack_from("<I", data, 4)
    entries = []
    for i in range(count):
        offset, streaming, archive, name = struct.unpack_from("<IHH24s", data, 8 + 32 * i)
        sectors = streaming or archive
        entries.append((name.split(b"\0")[0].decode("latin-1"), data[offset * 2048:(offset + sectors) * 2048]))
    return entries


def write_img(path, entries):
    count = len(entries)
    header = 8 + 32 * count
    first = (header + 2047) // 2048
    directory, blobs, sector = b"", [], first
    for name, blob in entries:
        sectors = (len(blob) + 2047) // 2048
        blob = blob + b"\0" * (sectors * 2048 - len(blob))
        directory += struct.pack("<IHH24s", sector, sectors, 0, name.encode("latin-1")[:23])
        blobs.append(blob)
        sector += sectors
    with open(path, "wb") as f:
        f.write(b"VER2" + struct.pack("<I", count) + directory)
        f.write(b"\0" * (first * 2048 - header))
        for blob in blobs:
            f.write(blob)


def convert_img_entry(item, max_size, colours, mips):
    name, blob = item
    if name.lower().endswith(".txd") and blob:
        try:
            return name, convert_txd(blob, max_size, colours, mips)
        except Exception as e:  # a damaged or modded dictionary is kept as it is
            print(f"  {name}: kept as it is ({e})")
    return name, blob


# ---------------------------------------------------------------------------------------------------- the streams


def transform(data, offset):
    """PC's stream XOR at the file offset of data's first byte (its own inverse)."""
    key = np.frombuffer(STREAM_KEY * ((len(data) + offset % 16 + 31) // 16 + 1), np.uint8)
    start = offset % 16
    return (np.frombuffer(data, np.uint8) ^ key[start:start + len(data)]).tobytes()


def ogg_to_mp3(ogg, bitrate):
    result = subprocess.run(["ffmpeg", "-v", "error", "-i", "pipe:0", "-ac", "2", "-ar", "44100", "-codec:a",
                             "libmp3lame", "-b:a", f"{bitrate}k", "-write_xing", "0", "-id3v2_version", "0",
                             "-f", "mp3", "pipe:1"], input=ogg, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode or not result.stdout:
        raise RuntimeError(result.stderr.decode(errors="replace")[-300:])
    return result.stdout


def find(folder, *parts):
    """A path in the game's folder, its names matched without case (as Windows')."""
    path = folder
    for part in parts:
        names = {n.lower(): n for n in os.listdir(path)} if os.path.isdir(path) else {}
        path = os.path.join(path, names.get(part.lower(), part))
    return path


def convert_streams(game, out, bitrate, jobs):
    if not shutil.which("ffmpeg"):
        print("audio: ffmpeg isn't on the PATH: the streams are left out (the game plays them as PC's Ogg Vorbis, "
              "slowly) - install ffmpeg, or use --no-audio")
        return
    config = find(game, "audio", "CONFIG")
    with open(find(config, "STRMPAKS.DAT"), "rb") as f:
        packs_data = f.read()
    packs = [packs_data[i:i + 9].split(b"\0")[0].decode("latin-1") for i in range(0, len(packs_data), 16)]
    with open(find(config, "TRAKLKUP.DAT"), "rb") as f:
        lookup_data = f.read()
    tracks = [struct.unpack_from("<BxxxII", lookup_data, i) for i in range(0, len(lookup_data) - 11, 12)]
    os.makedirs(os.path.join(out, "audio", "STREAMS"), exist_ok=True)
    os.makedirs(os.path.join(out, "audio", "CONFIG"), exist_ok=True)
    new_lookup = list(tracks)
    for pack_index, pack in enumerate(packs):
        source = find(game, "audio", "STREAMS", pack)
        if not os.path.exists(source):
            print(f"audio: no {pack}, skipped")
            continue
        with open(source, "rb") as f:
            pack_data = f.read()
        members = [(i, t) for i, t in enumerate(tracks) if t[0] == pack_index]
        print(f"audio: {pack}: {len(members)} tracks")

        def job(member):
            i, (_, offset, size) = member
            header = transform(pack_data[offset:offset + TRACK_HEADER_SIZE], offset)
            start = offset + TRACK_HEADER_SIZE
            ogg = transform(pack_data[start:start + size], start)
            try:
                return i, header, ogg_to_mp3(ogg, bitrate)
            except Exception as e:
                print(f"  track {i}: kept as Ogg ({e})")
                return i, header, ogg

        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            results = sorted(pool.map(job, members))
        target = os.path.join(out, "audio", "STREAMS", os.path.basename(source))
        with open(target, "wb") as f:
            position = 0
            for i, header, mp3 in results:
                f.write(transform(header, position))
                f.write(transform(mp3, position + TRACK_HEADER_SIZE))
                new_lookup[i] = (pack_index, position, len(mp3))
                position += TRACK_HEADER_SIZE + len(mp3)
                # each track on a 2048 byte boundary, as PC's packs have them
                pad = (-position) % 2048
                f.write(b"\0" * pad)
                position += pad
    with open(os.path.join(out, "audio", "CONFIG", os.path.basename(find(config, "TRAKLKUP.DAT"))), "wb") as f:
        for pack_index, offset, size in new_lookup:
            f.write(struct.pack("<BxxxII", pack_index, offset, size))


# ---------------------------------------------------------------------------------------------------- the start


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("game")
    parser.add_argument("out")
    parser.add_argument("--world", type=int, default=128, help="the largest side of a model's texture (64, 128, 256)")
    parser.add_argument("--low", action="store_true", help="16 colours for the models' textures (half the memory)")
    parser.add_argument("--no-mips", action="store_true", help="no smaller levels (less memory, more shimmer)")
    parser.add_argument("--no-audio", action="store_true", help="leave the streams as they are")
    parser.add_argument("--bitrate", type=int, default=96, help="the streams' MP3 bit rate in kbit/s")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    args = parser.parse_args()

    colours = 16 if args.low else 256
    converted = 0
    models = find(args.game, "models")
    for name in sorted(os.listdir(models)):
        path = os.path.join(models, name)
        if name.lower().endswith(".img"):
            print(f"{name}: converting its texture dictionaries")
            entries = read_img(path)
            with concurrent.futures.ProcessPoolExecutor(args.jobs) as pool:
                entries = list(pool.map(convert_img_entry, entries, [args.world] * len(entries),
                                        [colours] * len(entries), [not args.no_mips] * len(entries), chunksize=16))
            os.makedirs(os.path.join(args.out, "models"), exist_ok=True)
            write_img(os.path.join(args.out, "models", name), entries)
            converted += 1
    # the loose dictionaries: the HUD, fonts, menus, particles (256, all their colours kept at 256), loading screens
    loose = []
    for folder in (("models",), ("models", "generic"), ("txd",)):
        base = find(args.game, *folder)
        if os.path.isdir(base):
            for name in sorted(os.listdir(base)):
                if name.lower().endswith(".txd"):
                    loose.append((folder, name))
    for folder, name in loose:
        source = os.path.join(find(args.game, *folder), name)
        with open(source, "rb") as f:
            data = f.read()
        size = 256 if folder != ("txd",) else 256
        try:
            data = convert_txd(data, size, 256, False)
        except Exception as e:
            print(f"{'/'.join(folder)}/{name}: kept as it is ({e})")
        target = os.path.join(args.out, *folder)
        os.makedirs(target, exist_ok=True)
        with open(os.path.join(target, name), "wb") as f:
            f.write(data)
        print(f"{'/'.join(folder)}/{name}")
    if not args.no_audio:
        convert_streams(args.game, args.out, args.bitrate, args.jobs)
    print(f"done: {converted} images and {len(loose)} loose dictionaries converted into {args.out}")


if __name__ == "__main__":
    main()
