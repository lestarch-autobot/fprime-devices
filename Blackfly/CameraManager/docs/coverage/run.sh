#!/bin/sh
# Writes the unit-test coverage of the hand-written flight code of CameraManager.
# usage: run.sh <unit-test build directory> ; run the unit-test executable first.
# The generated register table data and the libusb call table (UsbCallsLibusb.cpp) are not counted: see SDD section 8.
set -e
BUILD="$1"
HERE="$(cd "$(dirname "$0")" && pwd)"
COMPONENT="$(cd "$HERE/../.." && pwd)"
ROOT="$(cd "$COMPONENT/../.." && pwd)"
COMMON="-r $ROOT --object-directory $BUILD/Blackfly/CameraManager --gcov-executable /usr/bin/gcov-11 \
  -f $COMPONENT/[A-Za-z]*\.(cpp|hpp)$ -e .*RegisterTableData.* -e .*UsbCallsLibusb.* --exclude-throw-branches"
gcovr $COMMON --txt "$HERE/lines.txt" --html-details "$HERE/index.html" --json-summary "$HERE/summary.json" --json-summary-pretty
gcovr $COMMON --txt-metric branch --txt "$HERE/branches.txt"
gcovr $COMMON --txt-summary > "$HERE/summary.txt"
