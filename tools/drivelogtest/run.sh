#!/bin/sh
# Builds and runs the drive log test, on Haiku, from the source folder:
#   sh tools/drivelogtest/run.sh
cd "$(dirname "$0")/../.." || exit 1
g++ -std=c++17 -O1 -I. -o /tmp/drivelogtest tools/drivelogtest/drivelogtest.cpp DriveLog.cpp -lbe || exit 1
/tmp/drivelogtest
