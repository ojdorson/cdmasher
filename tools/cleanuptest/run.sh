#!/bin/sh
# Builds and runs the cleanup test, on Haiku, from the source folder, after make:
#   sh tools/cleanuptest/run.sh
cd "$(dirname "$0")/../.." || exit 1
O=$(ls objects.*/*.o | grep -v '/App.o' | grep -v '/Cleanup.o')
g++ -std=c++17 -O1 -I. -o /tmp/cleanuptest tools/cleanuptest/cleanuptest.cpp Cleanup.cpp $O \
	-lbe -ltracker -ltranslation -llocalestub -lcolumnlistview -lshared -ltag \
	-lcdio_paranoia -lcdio_cdda -lcdio -lnetwork -lbnetapi || exit 1
/tmp/cleanuptest
