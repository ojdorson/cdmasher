#!/bin/sh
# Rips one track of the disc in the drive through CD Masher's `hey` scripting, into a scratch
# folder, checks the outcome and puts every setting back. Run on Haiku:
#     sh tools/hey-test-rip.sh [track number] [careful]
# It starts CD Masher if it isn't running, and quits it again if it started it.
# Needs lame (the MP3 is checked with ffmpeg). Never touches your music folders.

TRACK=${1:-6}
CAREFUL=false
[ "$2" = careful ] && CAREFUL=true
APP=application/x-vnd.OJDorson-CDMasher
SCRATCH=$HOME/cdm-hey-test
HERE=$(cd "$(dirname "$0")/.." && pwd)

# prints a property's value; strings can span lines, so read up to the "error" line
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
	[ -n "$OLD_SEL" ] && set_ Selection "$OLD_SEL" >/dev/null
	[ -n "$OLD_LOSSLESS" ] && set_ Lossless "$OLD_LOSSLESS" >/dev/null
	[ -n "$OLD_CAREFUL" ] && set_ Careful "$OLD_CAREFUL" >/dev/null
	[ -n "$OLD_EJECT" ] && set_ EjectWhenDone "$OLD_EJECT" >/dev/null
	[ -n "$OLD_FOLDER" ] && set_ LossyFolder "$OLD_FOLDER" >/dev/null
	set_ Replace false >/dev/null
	rm -rf "$SCRATCH"
	[ $STARTED = yes ] && hey $APP quit >/dev/null 2>&1
}

# wait for a disc and its details
n=0
while :; do
	state=$(get State)
	status=$(get Status)
	[ "$state" = ready ] && [ "$status" = "Ready." ] && break
	[ "$state" = ready ] && case "$status" in "gnudb has no match."|"Couldn't reach gnudb."|"Ready."*) break;; esac
	n=$((n + 1)); [ $n -gt 60 ] && fail "no disc ready (state '$state', status '$status')"
	sleep 2
done
echo "disc: $(get Disc)"

OLD_SEL=$(get Selection); OLD_LOSSY=$(get Lossy); OLD_LOSSLESS=$(get Lossless); OLD_CAREFUL=$(get Careful)
OLD_EJECT=$(get EjectWhenDone); OLD_FOLDER=$(get LossyFolder)
rm -rf "$SCRATCH"; mkdir -p "$SCRATCH"
set_ Lossless false && set_ Lossy true && set_ Careful $CAREFUL && set_ EjectWhenDone false \
	&& set_ LossyFolder "$SCRATCH" && set_ Replace true && set_ Selection "$TRACK" \
	|| fail "couldn't set up"
[ "$(get Selection)" = "$TRACK" ] || fail "selection is '$(get Selection)'"

out=$(hey $APP DO Rip of Window 0 2>&1)
echo "$out" | grep -q started || fail "rip didn't start: $out"

n=0
while :; do
	state=$(get State)
	case "$state" in ripping|stopping) ;; *) break;; esac
	n=$((n + 1)); [ $n -gt 450 ] && { hey $APP DO Stop of Window 0 >/dev/null; fail "timed out"; }
	sleep 2
done
last=$(get Last)
echo "last rip: $last"
echo "stats: $(get Stats)"
echo "tracks:"; get Tracks | grep '\[x\]'

file=$(find "$SCRATCH" -name '*.mp3' | head -1)
ok=yes
case "$last" in "done saved=1 failed=0"*) ;; *) ok=no; echo "FAIL: rip result";; esac
[ -n "$file" ] || { ok=no; echo "FAIL: no mp3 in the scratch folder"; }
if [ -n "$file" ]; then
	echo "file: $file"
	ffmpeg -hide_banner -i "$file" -f null - 2>&1 | grep -E "Duration|Error" | head -2
	catattr Rip:AccurateRip "$file" 2>/dev/null
	catattr Rip:AccurateRipConfidence "$file" 2>/dev/null
fi
cleanup
[ $ok = yes ] && echo "PASS" || { echo "FAILED"; exit 1; }
