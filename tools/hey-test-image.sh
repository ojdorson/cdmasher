#!/bin/sh
# Rips the whole disc as an image (FLAC + cue) into a scratch folder through `hey`, then checks the
# files: the cue sheet, the image's length, and that track 6's slice of it has the CRC-32 the
# rip log and AccurateRip agree on (1D7BD554 for the MC Ren test disc). Takes several minutes,
# as every track is read. Run on Haiku:   sh tools/hey-test-image.sh [track number] [crc]
# It restores every setting, deletes the scratch folder, and quits CD Masher if it started it.

TRACK=${1:-6}
WANT=${2:-1D7BD554}
APP=application/x-vnd.OJDorson-CDMasher
SCRATCH=$HOME/cdm-hey-image
HERE=$(cd "$(dirname "$0")/.." && pwd)

get() {
	hey $APP GET "$1" of Window 0 2>/dev/null | awk '
		/^   "result"/ { sub(/^[^:]*: /, ""); body = $0; on = 1; next }
		/^   "error"/ { on = 0 }
		on { body = body "\n" $0 }
		END { gsub(/^"|"$/, "", body); print body }'
}
set_() {
	out=$(hey $APP SET "$1" of Window 0 to "$2" 2>&1)
	echo "$out" | grep -q '"error".*: 0 ' || { echo "SET $1 failed: $out"; return 1; }
}
fail() { echo "FAIL: $1"; cleanup; exit 1; }

STARTED=no
# hey answering is the only test: `ps` can't see a packaged app, and a second copy would follow
if ! hey $APP COUNT Window >/dev/null 2>&1; then
	BIN=$(ls "$HERE"/objects.*/CDMasher 2>/dev/null | head -1)
	[ -n "$BIN" ] || { echo "no build found"; exit 1; }
	("$BIN" >/dev/null 2>&1 &)
	STARTED=yes
fi

cleanup() {
	[ -n "$OLD_LOSSY" ] && set_ Lossy "$OLD_LOSSY" >/dev/null
	[ -n "$OLD_LOSSLESS" ] && set_ Lossless "$OLD_LOSSLESS" >/dev/null
	[ -n "$OLD_IMAGE" ] && set_ Image "$OLD_IMAGE" >/dev/null
	[ -n "$OLD_CAREFUL" ] && set_ Careful "$OLD_CAREFUL" >/dev/null
	[ -n "$OLD_EJECT" ] && set_ EjectWhenDone "$OLD_EJECT" >/dev/null
	[ -n "$GOT_OLD" ] && hey $APP SET ImageFolder of Window 0 to "$OLD_FOLDER" >/dev/null 2>&1
	set_ Replace false >/dev/null
	rm -rf "$SCRATCH" /tmp/cdm-image.raw
	[ $STARTED = yes ] && hey $APP quit >/dev/null 2>&1
}

n=0
while :; do
	state=$(get State); status=$(get Status)
	[ "$state" = ready ] && case "$status" in "gnudb has no match."|"Ready."*) break;; esac
	n=$((n + 1)); [ $n -gt 60 ] && fail "no disc ready (state '$state', status '$status')"
	sleep 2
done
echo "disc: $(get Disc)"

OLD_LOSSY=$(get Lossy); OLD_LOSSLESS=$(get Lossless); OLD_IMAGE=$(get Image)
OLD_CAREFUL=$(get Careful); OLD_EJECT=$(get EjectWhenDone); OLD_FOLDER=$(get ImageFolder); GOT_OLD=yes
rm -rf "$SCRATCH"; mkdir -p "$SCRATCH"
set_ Lossless false && set_ Lossy false && set_ Image true && set_ Careful false \
	&& set_ EjectWhenDone false && set_ ImageFolder "$SCRATCH" && set_ Replace true \
	&& set_ Selection "$TRACK" || fail "couldn't set up"

out=$(hey $APP DO Rip of Window 0 2>&1)
echo "$out" | grep -q started || fail "rip didn't start: $out"
n=0
while :; do
	state=$(get State)
	case "$state" in ripping|stopping) ;; *) break;; esac
	n=$((n + 1)); [ $n -gt 600 ] && { hey $APP DO Stop of Window 0 >/dev/null; fail "timed out"; }
	sleep 5
done
last=$(get Last)
echo "last rip: $last"
echo "stats: $(get Stats)"

ok=yes
case "$last" in "done saved=1 failed=0"*"image=yes") ;; *) ok=no; echo "FAIL: rip result";; esac
flac=$(find "$SCRATCH" -name '*.flac' | head -1)
cue="${flac%.flac}.cue"
[ -n "$flac" ] || { ok=no; echo "FAIL: no image"; }
if [ -n "$flac" ]; then
	echo "image: $flac"; ls -la "$flac"
	[ -f "$cue" ] && { echo "--- cue"; head -30 "$cue"; } || { ok=no; echo "FAIL: no cue sheet"; }
	ffmpeg -loglevel error -y -i "$flac" -f s16le -ac 2 -ar 44100 /tmp/cdm-image.raw
	python3 - "$cue" /tmp/cdm-image.raw "$TRACK" "$WANT" <<'PY' || ok=no
import re, sys, zlib
cue, raw, track, want = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
text = open(cue, encoding="utf-8").read()
idx = {int(m.group(1)): m.group(2) for m in re.finditer(r"TRACK (\d+) AUDIO(?:.|\n)*?INDEX 01 (\d+:\d+:\d+)", text)}
def frames(t):
    m, s, f = map(int, t.split(":")); return (m * 60 + s) * 75 + f
data = open(raw, "rb").read()
print("image holds", len(data) // 2352, "sectors; the cue lists", len(idx), "tracks")
start = frames(idx[track]) * 2352
end = frames(idx[track + 1]) * 2352 if track + 1 in idx else len(data)
crc = "%08X" % (zlib.crc32(data[start:end]) & 0xffffffff)
print("track", track, "slice CRC-32", crc, "(want", want + ")")
sys.exit(0 if crc == want else 1)
PY
fi
cleanup
[ $ok = yes ] && echo "PASS" || { echo "FAILED"; exit 1; }
