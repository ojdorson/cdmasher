#!/bin/sh
# Builds and runs the record test, on Haiku, from the source folder, after make:
#   sh tools/recordtest/run.sh
cd "$(dirname "$0")/../.." || exit 1
O=$(ls objects.*/*.o | grep -v '/App.o')
g++ -std=c++17 -O1 -I. -o /tmp/recordtest tools/recordtest/recordtest.cpp $O \
	-lbe -ltracker -ltranslation -llocalestub -lcolumnlistview -lshared -ltag \
	-lcdio_paranoia -lcdio_cdda -lcdio -lnetwork -lbnetapi || exit 1
/tmp/recordtest
