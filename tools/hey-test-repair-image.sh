#!/bin/sh
# Like hey-test-repair.sh but rips only the whole-disc image (FLAC + cue) with damaged sectors,
# then checks that the tracks inside the decoded image have the database's CRC-32s.
# Written for MC Ren - Ruthless for Life: TOC and expected CRCs are below.
APP=application/x-vnd.OJDorson-CDMasher
HERE=$(cd "$(dirname "$0")/.." && pwd)
SCRATCH=$HOME/cdm-hey-repair-image
SPEC=${1:-"6:100,101;8:3000,3001"}
get() { hey $APP GET "$1" of Window 0 2>&1 | grep result | sed 's/.*) : //; s/"//g'; }
set_() { hey $APP SET "$1" of Window 0 to "$2" >/dev/null 2>&1; }
if hey $APP COUNT Window >/dev/null 2>&1; then echo "quit CD Masher first"; exit 1; fi
rm -rf "$SCRATCH"; mkdir -p "$SCRATCH"
BIN=$(ls "$HERE"/objects.*/CDMasher 2>/dev/null | head -1)
CDMASHER_DAMAGE="$SPEC" "$BIN" >/dev/null 2>&1 &
sleep 15
OLD_LOSSY=$(get Lossy); OLD_LOSSLESS=$(get Lossless); OLD_IMAGE=$(get Image)
OLD_IDIR=$(get ImageFolder); OLD_CAREFUL=$(get Careful); OLD_EJECT=$(get EjectWhenDone)
cleanup() {
	set_ Lossy "$OLD_LOSSY"; set_ Lossless "$OLD_LOSSLESS"; set_ Image "$OLD_IMAGE"
	set_ ImageFolder "${OLD_IDIR:-none}"
	set_ Careful "$OLD_CAREFUL"; set_ EjectWhenDone "$OLD_EJECT"; set_ Replace false
	hey $APP quit >/dev/null 2>&1; sleep 3
	rm -rf "$SCRATCH"
}
fail() { echo "FAIL: $1"; cleanup; exit 1; }
set_ Lossy false; set_ Lossless false; set_ Image true; set_ Careful false
set_ EjectWhenDone false; set_ ImageFolder "$SCRATCH"; set_ Replace true; set_ Selection all
[ "$(get ImageFolder)" = "$SCRATCH" ] || fail "couldn't set the folder"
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
python3 - "$SCRATCH" <<'PY'
import sys, os, subprocess, zlib
root = sys.argv[1]
f = [os.path.join(d, x) for d, _, fs in os.walk(root) for x in fs if x.endswith('.flac')][0]
raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-f', 's16le', '-'], capture_output=True).stdout
starts = [0,19860,38200,56657,75882,95732,111015,132060,151752,167445,189002,208122,227550]
want = "d4c5a86d a12fb89c f3d1d109 c0f19867 e773cd33 1d7bd554 d27d7f68 4cd01840 3b4bca3b f18b79d6 1c0f90f8 b85cba44".split()
print(len(raw) // 2352, "sectors")
for i in range(12):
    got = '%08x' % (zlib.crc32(raw[starts[i]*2352:starts[i+1]*2352]) & 0xffffffff)
    print(i + 1, got, 'ok' if got == want[i] else 'DIFFERS')
PY
cleanup
