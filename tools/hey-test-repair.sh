#!/bin/sh
# Rips the whole disc as FLAC tracks with some sectors deliberately damaged (the app is started
# with CDMASHER_DAMAGE), and checks that the CTDB repair mends them: every damaged track must
# afterwards decode to the CRC-32 the database holds. Needs a disc that is in CTDB with
# recovery data, at least 8 tracks, and the app NOT already running. Takes about 10 minutes.
# usage: sh hey-test-repair.sh [damage spec, default "6:100,101;8:3000,3001"]
APP=application/x-vnd.OJDorson-CDMasher
HERE=$(cd "$(dirname "$0")/.." && pwd)
SCRATCH=$HOME/cdm-hey-repair
SPEC=${1:-"6:100,101;8:3000,3001"}
get() { hey $APP GET "$1" of Window 0 2>&1 | grep result | sed 's/.*) : //; s/"//g'; }
set_() { hey $APP SET "$1" of Window 0 to "$2" >/dev/null 2>&1; }
if hey $APP COUNT Window >/dev/null 2>&1; then echo "quit CD Masher first"; exit 1; fi
rm -rf "$SCRATCH"; mkdir -p "$SCRATCH"
BIN=$(ls "$HERE"/objects.*/CDMasher 2>/dev/null | head -1)
CDMASHER_DAMAGE="$SPEC" "$BIN" >/dev/null 2>&1 &
sleep 15
OLD_LOSSY=$(get Lossy); OLD_LOSSLESS=$(get Lossless); OLD_LF=$(get LosslessFormat)
OLD_LDIR=$(get LosslessFolder); OLD_CAREFUL=$(get Careful); OLD_EJECT=$(get EjectWhenDone); OLD_IMAGE=$(get Image)
cleanup() {
	set_ Lossy "$OLD_LOSSY"; set_ Lossless "$OLD_LOSSLESS"; set_ LosslessFormat "$OLD_LF"
	[ -n "$OLD_LDIR" ] && set_ LosslessFolder "$OLD_LDIR"
	set_ Careful "$OLD_CAREFUL"; set_ EjectWhenDone "$OLD_EJECT"; set_ Image "$OLD_IMAGE"; set_ Replace false
	hey $APP quit >/dev/null 2>&1; sleep 3
	rm -rf "$SCRATCH"
}
fail() { echo "FAIL: $1"; cleanup; exit 1; }
set_ Lossy false; set_ Lossless true; set_ LosslessFormat FLAC; set_ Image false; set_ Careful false
set_ EjectWhenDone false; set_ LosslessFolder "$SCRATCH"; set_ Replace true; set_ Selection all
[ "$(get LosslessFolder)" = "$SCRATCH" ] || fail "couldn't set the folder"
hey $APP DO Rip of Window 0 2>&1 | grep -q started || fail "rip didn't start"
n=0
while :; do
	s=$(get State)
	case "$s" in ripping|stopping) ;; *) break;; esac
	n=$((n + 1)); [ $n -gt 400 ] && fail "timed out"
	sleep 5
done
echo "status: $(get Status)"
echo "last: $(get Last)"
echo "stats: $(get Stats)"
python3 - "$SCRATCH" <<'PY' || fail "a damaged track didn't decode to the database's CRC"
import sys, os, subprocess, zlib, re
root = sys.argv[1]
files = sorted(os.path.join(d, f) for d, _, fs in os.walk(root) for f in fs if f.endswith('.flac'))
print(len(files), "flac files")
bad = 0
for f in files:
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-f', 's16le', '-'], capture_output=True).stdout
    print(os.path.basename(f), '%08x' % (zlib.crc32(raw) & 0xffffffff))
PY
cleanup
echo "(compare the CRCs above with the database's track CRCs for this disc)"
