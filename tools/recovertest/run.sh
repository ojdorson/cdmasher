#!/bin/sh
# Builds and runs the Recover tests on Haiku, from the source folder:  sh tools/recovertest/run.sh
cd "$(dirname "$0")/../.." || exit 1
g++ -std=c++17 -O1 -Wno-multichar -I. -o /tmp/recovertest tools/recovertest/recovertest.cpp \
	-Wl,--unresolved-symbols=ignore-all -lbe -ltranslation -lstdc++ || exit 1
/tmp/recovertest
