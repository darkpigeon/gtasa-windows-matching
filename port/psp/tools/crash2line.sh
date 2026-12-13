#!/bin/sh
# Where in the code did the game crash?
#
#   port/psp/tools/crash2line.sh gta_sa_log.txt gta_sa [gta_sa_crash.txt | address...]
#
# gta_sa_log.txt   the log of the crashed run (log 1 or 2 in psp_settings.txt):
#                its "code base:" line says where the game's code was loaded
# gta_sa         the ELF of the same build (CI artifact gta_sa-elf, or
#                build/psp/gta_sa); the "build" in the log line must match
# gta_sa_crash.txt the crash catcher's report on a real PSP: epc, ra and the
#                code addresses found on the stack are looked up
# address...     or addresses as hex, e.g. the PC in PPSSPP's crash message
# memory         or the word "memory": the log's refused allocations, where
#                they were asked for (the caller and the stack's callers)
#
# Needs psp-addr2line, psp-nm and psp-readelf (pspdev), or ADDR2LINE / NM /
# READELF set to a binutils that reads MIPS ELF files.
set -e
if [ $# -lt 3 ]; then
	sed -n '2,19p' "$0" | sed 's/^# \{0,1\}//'
	exit 1
fi
LOG=$1; ELF=$2; shift 2
ADDR2LINE=${ADDR2LINE:-psp-addr2line}
READELF=${READELF:-psp-readelf}

line=$(grep -a 'code base: text' "$LOG" | tail -1)
if [ -z "$line" ]; then
	echo "no 'code base: text' line in $LOG (log written with by this build or later?)" >&2
	exit 1
fi
base=$(echo "$line" | sed 's/.*code base: text \([0-9a-fA-F]*\) size \([0-9a-fA-F]*\).*/\1/')
size=$(echo "$line" | sed 's/.*code base: text \([0-9a-fA-F]*\) size \([0-9a-fA-F]*\).*/\2/')
echo "$line" | sed 's/^/log: /'
# Anchor: logCodeBase's address in the log and in the ELF. (The module's
# "text" address isn't where the ELF's first byte lands: PPSSPP's is 0x20 past
# it, and every lookup came out 0x20 short.) Without it, the ELF's first
# LOAD segment (0 for a PRX) is taken to be at the text address.
NM=${NM:-$(echo "$ADDR2LINE" | sed 's/addr2line$/nm/')}
lcb=$(echo "$line" | sed -n 's/.*logCodeBase at \([0-9a-fA-F]*\).*/\1/p')
elflcb=$($NM "$ELF" 2>/dev/null | awk '$3 ~ /[Ll]ogCodeBase/ { print $1; exit }')
if [ -n "$lcb" ] && [ -n "$elflcb" ]; then
	shift_by=$(( $(printf '%d' "0x$elflcb") - $(printf '%d' "0x$lcb") ))
else
	elfbase=$($READELF -lW "$ELF" | awk '$1 == "LOAD" { print $3; exit }')
	shift_by=$(( $(printf '%d' "${elfbase:-0x0}") - $(printf '%d' "0x$base") ))
	echo "(no logCodeBase anchor: assuming the text starts at the ELF's first byte)"
fi

lookup() {	# $1: label, $2: hex address (no 0x)
	a=$(printf '%d' "0x$2")
	b=$(printf '%d' "0x$base")
	s=$(printf '%d' "0x$size")
	if [ "$a" -lt "$b" ] || [ "$a" -ge $((b + s)) ]; then
		[ "$1" = "stack" ] || echo "$1 $2: not in the game's code"
		return
	fi
	off=$(printf '0x%x' $((a + shift_by)))
	echo "$1 $2 (ELF $off):"
	$ADDR2LINE -f -C -i -e "$ELF" "$off" | sed 's/^/    /'
}

if [ "$1" = memory ]; then
	grep -a 'memory: .* refused\|memory: stack:' "$LOG" | while read -r l; do
		echo "$l"
		case "$l" in
		*"called from"*)
			lookup "called from" "$(echo "$l" | sed 's/.*called from \([0-9a-f]\{8\}\).*/\1/')" ;;
		*"stack:"*)
			for w in $(echo "$l" | sed 's/.*stack://'); do lookup stack "$w"; done ;;
		esac
	done
elif [ -f "$1" ]; then
	crash=$1
	epc=$(sed -n 's/.*epc \([0-9a-f]\{8\}\).*/\1/p' "$crash" | head -1)
	ra=$(sed -n 's/.* ra \([0-9a-f]\{8\}\).*/\1/p' "$crash" | head -1)
	sed -n '1p' "$crash" | sed 's/^/crash: /'
	[ -n "$epc" ] && lookup "crashed at (epc)" "$epc"
	[ -n "$ra" ] && lookup "called from (ra)" "$ra"
	# words on the stack that point into the code: likely return addresses,
	# the callers further up (some may be stale values)
	echo "code addresses on the stack (callers, newest first; may include stale ones):"
	sed -n '/^stack:/,$p' "$crash" | tail -n +2 | tr ' ' '\n' | grep -E '^[0-9a-f]{8}$' | while read w; do
		lookup stack "$w"
	done
else
	for a in "$@"; do
		lookup address "$(echo "$a" | sed 's/^0[xX]//')"
	done
fi
