#!/bin/sh
# Writes the unit-test coverage of the hand-written flight code of CameraManager.
# usage: [GCOV=<gcov of the compiler used>] run.sh <unit-test build directory> ; run the unit-test executable first.
# The generated register table data and the libusb call table (UsbCallsLibusb.cpp) are not counted: see SDD section 8.
set -e
BUILD="$1"
HERE="$(cd "$(dirname "$0")" && pwd)"
COMPONENT="$(cd "$HERE/../.." && pwd)"
ROOT="$(cd "$COMPONENT/../.." && pwd)"
COMMON="-r $ROOT --object-directory $BUILD/Blackfly/CameraManager --gcov-executable ${GCOV:-/usr/bin/gcov-11} \
  -f $COMPONENT/[A-Za-z]*\.(cpp|hpp)$ -e .*RegisterTableData.* -e .*UsbCallsLibusb.* --exclude-throw-branches"
gcovr $COMMON --txt "$HERE/lines.txt" --html-details "$HERE/index.html" --json-summary "$HERE/summary.json" --json-summary-pretty
gcovr $COMMON --txt-metric branch --txt "$HERE/branches.txt"
gcovr $COMMON --txt-summary > "$HERE/summary.txt"
# The figure without the generated parameter file
gcovr $COMMON -e '.*CameraManagerParams.*' --txt-summary > "$HERE/summary-without-params.txt"
# What the figures leave out, at the top of lines.txt
{
  echo "Not counted in this report (SDD section 8):"
  echo "  UsbCallsLibusb.cpp, $(wc -l < "$COMPONENT/UsbCallsLibusb.cpp") source lines: hand-written flight code, 0 percent unit coverage; covered on a camera by CM-1"
  echo "  RegisterTableData.cpp, $(wc -l < "$COMPONENT/RegisterTableData.cpp") source lines: generated constant data, no statements"
  echo "Counted: CameraManagerParams.cpp is generated from the parameter table; the figure without it:"
  sed 's/^/  /' "$HERE/summary-without-params.txt"
  echo
  cat "$HERE/lines.txt"
} > "$HERE/lines.tmp"
mv "$HERE/lines.tmp" "$HERE/lines.txt"
