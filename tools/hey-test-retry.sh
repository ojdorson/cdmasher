#!/bin/sh
# Tests "Retry failed encodes": rips one track while the encoder is made to fail (the test
# switch /tmp/cdmasher-fail-encode), checks the audio was kept and nothing was saved, then
# retries without the disc and checks the file. Run on Haiku:
#     sh tools/hey-test-retry.sh [track number]
# It starts CD Masher if it isn't running, and quits it again if it started it.
# Needs lame (the MP3 is checked with ffmpeg). Never touches your music folders.

TRACK=${1:-6}
CAREFUL=false
FLAG=/tmp/cdmasher-fail-encode
RETRY=$HOME/config/cache/CDMasher/retry
# the kept audio is in a folder for the drive it came from (ls fails when one pattern matches nothing)
kept_audio() { ls "$RETRY"/*/*.wav "$RETRY"/*.wav 2>/dev/null | grep -q .; }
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
	rm -rf "$SCRATCH" "$FLAG"
	[ $STARTED = yes ] && hey $APP quit >/dev/null 2>&1
}

# wait for a disc and its details
n=0
while :; do
	state=$(get State)
	status=$(get Status)
	[ "$state" = ready ] && [ "$status" = "Ready." ] && break
	[ "$state" = ready ] && case "$status" in "gnudb has no match."|"Ready."*) break;; esac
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

wait_rip() {
	n=0
	while :; do
		state=$(get State)
		case "$state" in ripping|stopping) ;; *) break;; esac
		n=$((n + 1)); [ $n -gt 450 ] && { hey $APP DO Stop of Window 0 >/dev/null; fail "timed out"; }
		sleep 2
	done
}

touch "$FLAG"
out=$(hey $APP DO Rip of Window 0 2>&1)
echo "$out" | grep -q started || fail "rip didn't start: $out"
wait_rip
last=$(get Last)
echo "first rip: $last"
case "$last" in "problems saved=0 failed=1"*"retryable=1 image=no") ;; *) fail "expected one failed, retryable encode";; esac
[ -z "$(find "$SCRATCH" -name '*.mp3')" ] || fail "a file was saved despite the failure"
# kept audio is in a folder for the drive it came from
kept_audio || fail "the audio wasn't kept"

rm -f "$FLAG"
out=$(hey $APP DO Retry of Window 0 2>&1)
echo "$out" | grep -q started || fail "retry didn't start: $out"
wait_rip
last=$(get Last)
echo "retry: $last"
echo "stats: $(get Stats)"
file=$(find "$SCRATCH" -name '*.mp3' | head -1)
ok=yes
case "$last" in "done saved=1 failed=0"*"retryable=0 image=no") ;; *) ok=no; echo "FAIL: retry result";; esac
[ -n "$file" ] || { ok=no; echo "FAIL: no mp3 after the retry"; }
if [ -n "$file" ]; then
	ffmpeg -hide_banner -i "$file" -f null - 2>&1 | grep -E "Duration|Error" | head -2
	catattr Rip:CRC "$file" 2>/dev/null
	catattr Rip:AccurateRip "$file" 2>/dev/null
fi
kept_audio && { ok=no; echo "FAIL: kept audio not cleaned up"; }
out=$(hey $APP DO Retry of Window 0 2>&1)
echo "$out" | grep -q "no failed encodes" || { ok=no; echo "FAIL: second retry should be refused: $out"; }
cleanup
[ $ok = yes ] && echo "PASS" || { echo "FAILED"; exit 1; }
