#!/usr/bin/env python3
"""Decompiles the game's GXT texts (text/*.gxt) into editable text sources, and compiles them back.

usage: gxt.py decompile FILE.gxt OUTDIR [--names DIR ...]
       gxt.py compile SRCDIR OUT.gxt
       gxt.py build TEXTDIR OUTDIR
       gxt.py hash NAME ...

The format is our own src/Game/Text/text.cpp's (CText::Load, LoadMissionText, CKeyArray, CData,
CMissionTextOffsets) and src/Game/Core/KeyGen.cpp's (CKeyGen::GetUppercaseKey):

- a header of two UInt16s, 4 and 8 (PC's text is a byte a character; CText::Load skips them);
- a TABL chunk: the tables, each an 8-byte name (7 characters and the 0) and the offset of its block in the file,
  MAIN first and the mission tables after it in name order;
- MAIN's block, right after TABL: a TKEY chunk, the keys, 8 bytes each (the text's offset in TDAT and the key's hash),
  in hash order (CKeyArray::BinarySearch); then a TDAT chunk, the texts, each ending in a 0;
- each mission table's block (LoadMissionText seeks to its offset): its name again, 8 bytes, then TKEY and TDAT;
- each block after MAIN starts at a multiple of 4, after zeros; nothing follows the last one.

A key's hash is CKeyGen::GetUppercaseKey's: the CRC-32 of the upper-case name without the final inversion. The game
only ever looks a text up by its name's hash, so the file has no names; the sources give the names where we know them
(the game's code, the scripts and the data files use them: `--names`).

The sources are one file per table, SRCDIR/<TABLE>.txt (MAIN.txt, AMBULAE.txt...), UTF-8, one text a line in TDAT's
order:

    0x9D525600 CDERROR = Error reading the~n~Grand Theft Auto: San Andreas disc
    0x0F2A1B3C         = a text whose key's name we don't know

`0x<hash>` and the name, or either one alone (a new text needs only its name: the hash is worked out); when both are
there they have to agree. The text is everything after "= ". A character above 0x7f is the GXT font's: CFont's
foreign_table (src/Game/Renderer/font.cpp) maps Latin-1 to the font's codes, and the sources hold the Latin-1
character (Spanish ñ, ¿, á; French ç, é, à; German ä, ö, ü, ß; Italian à, è, ì, ò, ù...). A byte the table hasn't is
written `\\xNN`, a backslash `\\\\`. The game's own Spanish texts write ¡ as `^`, which the font draws as ¡ (new texts do
the same). Lines starting with # are comments.

The languages are PC's five, in the game's LANGUAGE order and with CText::Load's file names: american, french, german,
italian, spanish. `build` compiles TEXTDIR/<language>/ into OUTDIR/<language>.gxt for each language whose MAIN.txt is
there; a language with only texts to add (TEXTDIR/<language>/additions.txt, kept until its base sources exist) is
skipped.
"""
import argparse
import os
import re
import struct
import sys
import zlib

LANGUAGES = ("american", "french", "german", "italian", "spanish")
MAIN = "MAIN"
TABLE_NAME_LENGTH = 8  # MISSION_TEXT_NAME_LENGTH: 7 characters and the 0
HEADER = struct.pack("<HH", 4, 8)  # the version, and 8 bits a character
ADDITIONS = "additions.txt"

# CFont's foreign_table (src/Game/Renderer/font.cpp): Latin-1 0x80 + i -> the font's code (0 for none)
FOREIGN_TABLE = (
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0xB0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0xB1, 0, 0, 0, 0, 0, 0x5F, 0, 0, 0, 0, 0xAF,
    0x80, 0x81, 0x82, 0, 0x83, 0, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D,
    0, 0xAD, 0x8E, 0x8F, 0x90, 0, 0x91, 0, 0, 0x92, 0x93, 0x94, 0x95, 0, 0, 0x96,
    0x97, 0x98, 0x99, 0, 0x9A, 0, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4,
    0, 0xAE, 0xA5, 0xA6, 0xA7, 0, 0xA8, 0, 0, 0xA9, 0xAA, 0xAB, 0xAC, 0, 0, 0,
)
# character -> byte, and the font's codes above 0x7f back to their characters (º's 0x5f stays '_')
TO_GXT = {chr(0x80 + i): code for i, code in enumerate(FOREIGN_TABLE) if code}
FROM_GXT = {code: ch for ch, code in TO_GXT.items() if code >= 0x80}

NAME = re.compile(r"[A-Za-z0-9_]{1,7}$")
LINE = re.compile(r"(?:0x([0-9A-Fa-f]{8}))?[ \t]*([A-Za-z0-9_]+)?[ \t]*= (.*)$")
TOKEN = re.compile(rb"[A-Za-z0-9_]{1,7}")


class GxtError(Exception):
    pass


def key_hash(name):
    """CKeyGen::GetUppercaseKey: CRC-32 of the upper-case name, without the final inversion."""
    return ~zlib.crc32(name.upper().encode("ascii")) & 0xFFFFFFFF


# --- the binary file ---------------------------------------------------------------------------------------------


def chunk(data, pos, kind):
    if data[pos:pos + 4] != kind:
        raise GxtError(f"no {kind.decode()} chunk at {pos:#x}")
    size = struct.unpack_from("<I", data, pos + 4)[0]
    return data[pos + 8:pos + 8 + size], pos + 8 + size


def read_gxt(data):
    """{table: [(hash, text bytes)] in TDAT's order}, MAIN first and the rest in the file's order."""
    if data[:4] != HEADER:
        raise GxtError(f"not a PC GXT (header {data[:4].hex()}, expected {HEADER.hex()})")
    tabl, _ = chunk(data, 4, b"TABL")
    tables = {}
    for i in range(len(tabl) // 12):
        raw, offset = struct.unpack_from("<8sI", tabl, i * 12)
        name = raw.split(b"\0", 1)[0].decode("ascii")
        pos = offset
        if name != MAIN:
            if data[pos:pos + 8] != raw:
                raise GxtError(f"table {name}'s block at {offset:#x} starts with {data[pos:pos + 8]!r}")
            pos += 8
        tkey, pos = chunk(data, pos, b"TKEY")
        tdat, pos = chunk(data, pos, b"TDAT")
        entries = []
        for j in range(len(tkey) // 8):
            text_offset, hash_ = struct.unpack_from("<II", tkey, j * 8)
            end = tdat.index(b"\0", text_offset)
            entries.append((text_offset, hash_, tdat[text_offset:end]))
        entries.sort()
        tables[name] = [(hash_, text) for _, hash_, text in entries]
    return tables


def write_gxt(tables):
    """tables: {table: [(hash, text bytes)] in TDAT's order}; MAIN goes first, the rest in name order."""
    if MAIN not in tables:
        raise GxtError("no MAIN table")
    names = [MAIN] + sorted((n for n in tables if n != MAIN), key=lambda n: n.encode("ascii"))
    seen = {}
    blocks = []
    for name in names:
        if not NAME.match(name):
            raise GxtError(f"table name {name!r}: 1 to 7 letters, digits or _")
        entries = tables[name]
        tdat = bytearray()
        keys = []
        for hash_, text in entries:
            if hash_ in seen:
                raise GxtError(f"key {hash_:#010x} twice ({seen[hash_]} and {name})")
            seen[hash_] = name
            if b"\0" in text:
                raise GxtError(f"key {hash_:#010x}: a 0 inside the text")
            keys.append((hash_, len(tdat)))
            tdat += text + b"\0"
        keys.sort()
        tkey = b"".join(struct.pack("<II", offset, hash_) for hash_, offset in keys)
        block = b"" if name == MAIN else name.encode("ascii").ljust(TABLE_NAME_LENGTH, b"\0")
        block += b"TKEY" + struct.pack("<I", len(tkey)) + tkey + b"TDAT" + struct.pack("<I", len(tdat)) + tdat
        blocks.append(block)
    out = bytearray(HEADER)
    out += b"TABL" + struct.pack("<I", 12 * len(names))
    start = len(out) + 12 * len(names)
    offsets = []
    for block in blocks:
        start += -start % 4
        offsets.append(start)
        start += len(block)
    for name, offset in zip(names, offsets):
        out += name.encode("ascii").ljust(TABLE_NAME_LENGTH, b"\0") + struct.pack("<I", offset)
    for block, offset in zip(blocks, offsets):
        out += bytes(offset - len(out))
        out += block
    return bytes(out)


# --- the sources ---------------------------------------------------------------------------------------------------


def decode_text(raw):
    out = []
    for b in raw:
        if b == 0x5C:
            out.append("\\\\")
        elif 0x20 <= b < 0x7F:
            out.append(chr(b))
        elif b in FROM_GXT:
            out.append(FROM_GXT[b])
        else:
            out.append(f"\\x{b:02X}")
    text = "".join(out)
    # a space at either end would be lost to an editor
    if text.startswith(" "):
        text = "\\x20" + text[1:]
    if text.endswith(" "):
        text = text[:-1] + "\\x20"
    return text


def encode_text(text, where):
    out = bytearray()
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == "\\":
            if text[i + 1:i + 2] == "\\":
                out.append(0x5C)
                i += 2
                continue
            m = re.match(r"x([0-9A-Fa-f]{2})", text[i + 1:i + 4])
            if not m or int(m.group(1), 16) == 0:
                raise GxtError(f"{where}: a backslash is \\\\ or \\xNN (not 00)")
            out.append(int(m.group(1), 16))
            i += 4
            continue
        if 0x20 <= ord(ch) < 0x7F:
            out.append(ord(ch))
        elif ch in TO_GXT:
            out.append(TO_GXT[ch])
        else:
            raise GxtError(f"{where}: {ch!r} (U+{ord(ch):04X}) isn't in the GXT font (CFont's foreign_table)")
        i += 1
    return bytes(out)


def format_table(language, table, entries, names):
    lines = [
        f"# {language}.gxt, table {table}: {len(entries)} texts, in the file's order (TDAT)",
        "# each line: 0x<key hash> <key name, where known> = <text>; tools/gxt.py (sa_modern) compiles these back",
        "",
    ]
    for hash_, text in entries:
        name = names.get(hash_, "")
        lines.append(f"0x{hash_:08X} {name:<7} = {decode_text(text)}")
    return "\n".join(lines) + "\n"


def parse_table(path):
    """[(hash, text bytes, name or None)] of a table's source."""
    entries = []
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.rstrip("\r\n")
            if not line.strip() or line.startswith("#"):
                continue
            where = f"{path}:{number}"
            m = LINE.match(line)
            if not m or not (m.group(1) or m.group(2)):
                raise GxtError(f"{where}: not '0x<hash> <name> = <text>'")
            hash_text, name, text = m.groups()
            if name is not None and not NAME.match(name):
                raise GxtError(f"{where}: key name {name!r}: 1 to 7 letters, digits or _")
            if hash_text is None:
                hash_ = key_hash(name)
            else:
                hash_ = int(hash_text, 16)
                if name is not None and key_hash(name) != hash_:
                    raise GxtError(f"{where}: {name}'s hash is {key_hash(name):#010x}, not {hash_:#010x}")
            entries.append((hash_, encode_text(text, where), name))
    return entries


def read_sources(srcdir):
    tables = {}
    for entry in sorted(os.listdir(srcdir)):
        if not entry.endswith(".txt") or entry == ADDITIONS:
            continue
        table = entry[:-4]
        if not NAME.match(table):
            raise GxtError(f"{os.path.join(srcdir, entry)}: a table's name is 1 to 7 letters, digits or _")
        tables[table] = [(h, t) for h, t, _ in parse_table(os.path.join(srcdir, entry))]
    return tables


def compile_dir(srcdir):
    return write_gxt(read_sources(srcdir))


def collect_names(roots, hashes):
    """{hash: NAME} for the words in the files under roots whose hash is a key of the GXT."""
    names = {}
    for root in roots:
        for dirpath, dirnames, filenames in os.walk(root):
            dirnames[:] = sorted(d for d in dirnames if d != ".git")
            for filename in sorted(filenames):
                try:
                    with open(os.path.join(dirpath, filename), "rb") as f:
                        data = f.read()
                except OSError:
                    continue
                for word in set(TOKEN.findall(data)):
                    name = word.decode("ascii").upper()
                    hash_ = key_hash(name)
                    if hash_ in hashes:
                        if hash_ in names and names[hash_] != name:
                            raise GxtError(f"{name} and {names[hash_]} both hash to {hash_:#010x}")
                        names[hash_] = name
    return names


def decompile(path, outdir, roots):
    with open(path, "rb") as f:
        tables = read_gxt(f.read())
    language = os.path.splitext(os.path.basename(path))[0].lower()
    hashes = {h for entries in tables.values() for h, _ in entries}
    names = collect_names(roots, hashes)
    os.makedirs(outdir, exist_ok=True)
    for table, entries in tables.items():
        with open(os.path.join(outdir, f"{table}.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.write(format_table(language, table, entries, names))
    known = sum(1 for h in hashes if h in names)
    print(f"{path}: {len(tables)} tables, {len(hashes)} texts ({known} keys named) in {outdir}")


def build(textdir, outdir, log=print, languages=LANGUAGES):
    built = []
    os.makedirs(outdir, exist_ok=True)
    for language in languages:
        srcdir = os.path.join(textdir, language)
        if not os.path.exists(os.path.join(srcdir, f"{MAIN}.txt")):
            if os.path.isdir(srcdir):
                additions = os.path.join(srcdir, ADDITIONS)
                count = len(parse_table(additions)) if os.path.exists(additions) else 0  # still checked
                log(f"{language}: no base sources ({MAIN}.txt), not built ({count} texts waiting in {ADDITIONS})")
            continue
        out = os.path.join(outdir, f"{language}.gxt")
        with open(out, "wb") as f:
            f.write(compile_dir(srcdir))
        built.append(out)
        log(f"{language}: {out}")
    return built


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("decompile", help="a .gxt into one source a table")
    p.add_argument("gxt")
    p.add_argument("outdir")
    p.add_argument("--names", action="append", default=[], metavar="DIR",
                   help="look for the keys' names in the files under DIR (repeatable)")
    p = sub.add_parser("compile", help="a language's sources into a .gxt")
    p.add_argument("srcdir")
    p.add_argument("out")
    p = sub.add_parser("build", help="every language with base sources: TEXTDIR/<language>/ -> OUTDIR/<language>.gxt")
    p.add_argument("textdir")
    p.add_argument("outdir")
    p = sub.add_parser("hash", help="the keys' hashes")
    p.add_argument("names", nargs="+")
    args = parser.parse_args()
    try:
        if args.command == "decompile":
            decompile(args.gxt, args.outdir, args.names)
        elif args.command == "compile":
            data = compile_dir(args.srcdir)
            with open(args.out, "wb") as f:
                f.write(data)
        elif args.command == "build":
            build(args.textdir, args.outdir)
        else:
            for name in args.names:
                print(f"0x{key_hash(name):08X} {name.upper()}")
    except GxtError as e:
        sys.exit(f"gxt.py: {e}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
