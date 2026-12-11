#!/bin/sh
# Runs the drive test on a Haiku machine over SSH and keeps the result.
#
#   tools/drivetest/run.sh <ssh host> "<label>"
#
# The label says what you can't read off the drive: where it came from, how it's
# connected, anything odd. Put an audio CD in first, and close CD Masher. Results go
# to $DRIVETEST_RESULTS (default ~/Claude Projects/Haiku/drive-tests), and the summary
# there is rebuilt.
set -e
host=${1:?usage: run.sh <ssh host> "<label>"}
label=${2:-}
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
results=${DRIVETEST_RESULTS:-"$HOME/Claude Projects/Haiku/drive-tests"}
mkdir -p "$results"

echo "== $host: sending and building the test"
tar cf - -C "$root" Album.cpp Album.h Disc.cpp Disc.h DriveInfo.cpp DriveInfo.h DriveOffsets.cpp \
	DriveOffsets.h Process.cpp Process.h Reader.cpp Reader.h Layout.cpp Layout.h Version.h -C "$here" DriveTest.cpp \
	| ssh -o BatchMode=yes "$host" 'rm -rf /tmp/drivetest && mkdir -p /tmp/drivetest && cd /tmp/drivetest && tar xf -'
ssh -o BatchMode=yes "$host" 'cd /tmp/drivetest && g++ -std=c++17 -w -I. -I/boot/system/develop/headers/private/storage -I/boot/system/develop/headers/private/shared -I/boot/system/develop/headers/private/netservices -o drivetest DriveTest.cpp Album.cpp Disc.cpp DriveInfo.cpp DriveOffsets.cpp Process.cpp Reader.cpp Layout.cpp -lbe -llocalestub -lshared -lbnetapi -lnetwork'

echo "== $host: running (about six minutes; leave the drive alone)"
ssh -o BatchMode=yes -o ServerAliveInterval=30 "$host" "cd /tmp/drivetest && LC_ALL=en_US.UTF-8 ./drivetest /tmp/drivetest/result.json '$label'"

stamp=$(date +%Y%m%d-%H%M%S)
tmp=$(mktemp)
scp -q "$host:/tmp/drivetest/result.json" "$tmp"
name=$(python3 -I -c 'import json,sys,re; j=json.load(open(sys.argv[1])); print(re.sub(r"[^A-Za-z0-9]+","-",(j["vendor"]+" "+j["model"]).strip()).strip("-"))' "$tmp")
mv "$tmp" "$results/$stamp-$name.json"
ssh -o BatchMode=yes "$host" 'rm -rf /tmp/drivetest'
echo "== saved $results/$stamp-$name.json"
python3 -I "$here/summarize.py" "$results"
