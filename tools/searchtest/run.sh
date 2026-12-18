#!/bin/sh
# Builds and runs the live name-search test, on Haiku, from the source folder, after make:
#   sh tools/searchtest/run.sh
cd "$(dirname "$0")/../.." || exit 1
O=$(ls objects.*/*.o | grep -v '/App.o')
g++ -std=c++17 -O1 -I. -o /tmp/searchtest tools/searchtest/searchtest.cpp $O \
	-lbe -ltracker -ltranslation -llocalestub -lcolumnlistview -lshared -ltag \
	-lcdio_paranoia -lcdio_cdda -lcdio -lnetwork -lbnetapi || exit 1
/tmp/searchtest
