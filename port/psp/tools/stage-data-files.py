#!/usr/bin/env python3
"""Stages Almamu/sa_data_files' fixed data files and built texts as the PSP converter's assets.

usage: stage-data-files.py SOURCES OUT

SOURCES is a checkout of https://github.com/Almamu/sa_data_files at port/psp/data-files-commit's commit. Its files go
under OUT at their game paths (OUT/data/timecyc.dat, OUT/data/maps/..., OUT/models/effects.fxp, OUT/stream.ini...),
and its texts' sources are compiled by gxt.py (sa_modern's tools/gxt.py) into OUT/text/<language>.gxt. The converter
copies its assets over the PC game's own files, so the PSP gets what sa_modern's releases ship: timecyc.dat with
every line's directional light multiplier (PC 1.0's has none: the models had no sunlight), the rainy countryside
evening that isn't red, and the menus' and stats' texts this code asks for (FED_VSY, FED_SMG, FED_DRP, FEC_VIB,
FET_STF, GOODBOY).
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gxt  # noqa: E402

# the repository's own files and the texts' sources, not the game's
OWN = {"README.md", ".gitattributes", "originals.sha256", ".gitmodules", ".github", ".git", "text"}


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__.split("\n\n")[1])
    sources, out = sys.argv[1], sys.argv[2]
    copied = 0
    for top in sorted(os.listdir(sources)):
        if top in OWN:
            continue
        path = os.path.join(sources, top)
        if os.path.isdir(path):
            for root, dirs, files in os.walk(path):
                dirs.sort()
                for name in sorted(files):
                    src = os.path.join(root, name)
                    rel = os.path.relpath(src, sources)
                    dst = os.path.join(out, rel)
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    shutil.copyfile(src, dst)
                    copied += 1
        else:
            os.makedirs(out, exist_ok=True)
            shutil.copyfile(path, os.path.join(out, top))
            copied += 1
    gxt.build(os.path.join(sources, "text"), os.path.join(out, "text"))
    print(f"{copied} data files and the texts of sa_data_files in {out}")


if __name__ == "__main__":
    main()
