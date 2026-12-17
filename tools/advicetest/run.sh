#!/bin/sh
# Builds and runs the advice tests, from the source folder:  sh tools/advicetest/run.sh
cd "$(dirname "$0")/../.." || exit 1
g++ -std=c++17 -O1 -I. -o /tmp/advicetest tools/advicetest/advicetest.cpp || exit 1
/tmp/advicetest
