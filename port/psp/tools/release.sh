#!/bin/sh
# Builds both EBOOTs (the full build and the PSP-1000's) at the current commit and packs them into the converter's
# package, so GTASA-PSP-converter.zip always carries the EBOOTs of the build it's named for. Checks the result: each
# EBOOT in the zip must be byte for byte the one just built and carry the commit's hash, and BUILD.txt must name the
# commit; otherwise it stops with an error and no zip is left behind.
#
#   port/psp/tools/release.sh [OUT]
#
# OUT (default /home/claude/out) holds:
#   pkg/GTASA-PSP/          the package's folder (README, converters, assets, licenses, BUILD.txt)
#   eboot/EBOOT.PBP         the full build's EBOOT on its own
#   eboot1000/EBOOT.PBP     the PSP-1000's on its own
#   GTASA-PSP-converter.zip the package, made again
# Environment: PSPDEV (the toolchain; default /home/claude/toolchain/pspdev); the build directories build/psp and
# build/psp-lite, already configured. Converters: CONVERTERS=1 also copies build-pspconv-win's SAPSPConverter.exe and
# pspconv.exe and build-pspconv's pspconv into the package.
set -eu

REPO=$(cd "$(dirname "$0")/../../.." && pwd)
OUT=${1:-/home/claude/out}
PKG="$OUT/pkg/GTASA-PSP"
ZIP="$OUT/GTASA-PSP-converter.zip"
export PSPDEV=${PSPDEV:-/home/claude/toolchain/pspdev}
export PATH="$PATH:$PSPDEV/bin"

cd "$REPO"
H=$(git rev-parse --short=10 HEAD)
[ -d "$PKG" ] || { echo "release: no package folder at $PKG" >&2; exit 1; }

for b in psp psp-lite; do
    cmake "build/$b" >/dev/null
    if ! cmake --build "build/$b" -j2 >"/tmp/release-$b.log" 2>&1; then
        tail -30 "/tmp/release-$b.log" >&2
        echo "release: build/$b failed" >&2
        exit 1
    fi
    n=$(strings "build/$b/EBOOT.PBP" | grep -c "$H" || true)
    [ "$n" -ge 1 ] || { echo "release: build/$b/EBOOT.PBP doesn't carry $H" >&2; exit 1; }
done

mkdir -p "$OUT/eboot" "$OUT/eboot1000"
cp build/psp/EBOOT.PBP "$OUT/eboot/EBOOT.PBP"
cp build/psp/EBOOT.PBP "$PKG/EBOOT.PBP"
cp build/psp-lite/EBOOT.PBP "$OUT/eboot1000/EBOOT.PBP"
cp build/psp-lite/EBOOT.PBP "$PKG/EBOOT-PSP1000.PBP"
if [ -f "$PKG/BUILD.txt" ]; then
    sed -i "1s/.*/psp branch, commit $H/" "$PKG/BUILD.txt"
else
    echo "psp branch, commit $H" >"$PKG/BUILD.txt"
fi
if [ "${CONVERTERS:-0}" = 1 ]; then
    cp /home/claude/build-pspconv-win/SAPSPConverter.exe /home/claude/build-pspconv-win/pspconv.exe "$PKG/"
    mkdir -p "$PKG/linux"
    cp /home/claude/build-pspconv/pspconv "$PKG/linux/"
fi

rm -f "$ZIP"
(cd "$OUT/pkg" && zip -qr "$ZIP" .)

# the check: what's in the zip is what was built
CHECK=$(mktemp -d)
trap 'rm -rf "$CHECK"' EXIT
(cd "$CHECK" && unzip -q "$ZIP")
fail=0
for pair in "psp:EBOOT.PBP" "psp-lite:EBOOT-PSP1000.PBP"; do
    b=${pair%%:*}
    f=${pair#*:}
    if ! cmp -s "build/$b/EBOOT.PBP" "$CHECK/GTASA-PSP/$f"; then
        echo "release: $f in the zip isn't build/$b's" >&2
        fail=1
    fi
done
head -1 "$CHECK/GTASA-PSP/BUILD.txt" | grep -q "$H" || { echo "release: BUILD.txt doesn't name $H" >&2; fail=1; }
if [ "$fail" != 0 ]; then
    rm -f "$ZIP"
    exit 1
fi
echo "release: $H: $ZIP ($(wc -c <"$ZIP") bytes) has both EBOOTs of this commit"
