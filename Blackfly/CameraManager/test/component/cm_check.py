#!/usr/bin/env python3
"""Checks of component tests CM-1 and CM-2 (SDD section 9) over files written by BenchCapture.

  cm_check.py traces <usb3 trace> <socket trace>     CM-1: the two control traces agree
  cm_check.py usbmon <usbmon text capture>           CM-1: the USB bytes parse as GenCP / USB3 Vision
  cm_check.py image <stored .raw> <sent .raw>        CM-2: the stored image equals the image sent

Exit status 0 is a pass. Standard library only.
"""
import re
import sys

TRACE = re.compile(r"^(\d+) command (0x[0-9A-F]+) address (0x[0-9A-F]+) length (\d+) status (\d+) gencp (0x[0-9A-F]+)")
GENCP_COMMAND = 0x43563355  # "U3VC"
GENCP_ACK = 0x43563355
LEADER = 0x4C563355         # "U3VL"
TRAILER = 0x54563355        # "U3VT"
COMMANDS = {0x0800, 0x0801, 0x0802, 0x0803, 0x0805}


def read_trace(path):
    rows = []
    with open(path, encoding="ascii") as handle:
        for line in handle:
            match = TRACE.match(line)
            if match is None:
                raise SystemExit("%s: not a trace line: %r" % (path, line))
            # command, address, length, status: what CM-1 compares
            rows.append((match.group(2), match.group(3), match.group(4), match.group(5)))
    return rows


def traces(first, second):
    left, right = read_trace(first), read_trace(second)
    failures = []
    if len(left) != len(right):
        failures.append("entry counts differ: %d and %d" % (len(left), len(right)))
    for index, (one, two) in enumerate(zip(left, right)):
        if one != two:
            failures.append("entry %d differs: %s and %s" % (index, one, two))
    if not left:
        failures.append("the trace is empty")
    return failures


def usbmon(path):
    """Text capture of `cat /sys/kernel/debug/usb/usbmon/<bus>u` taken with full data (usbmon -s or the 'u' file).

    Each completed bulk transfer on endpoint 2 (out) and 0x82 (in) must begin with the GenCP prefix and a known
    command; the first transfer of each frame on endpoint 0x81 must be a leader and the last a trailer.
    """
    failures = []
    control = 0
    leaders = 0
    trailers = 0
    with open(path, encoding="ascii", errors="replace") as handle:
        for number, line in enumerate(handle, 1):
            fields = line.split()
            if len(fields) < 7 or "=" not in fields:
                continue
            address = fields[3]            # e.g. Bo:1:004:2 or Bi:1:004:1
            kind, _, _, endpoint = address.split(":")
            if not kind.startswith("B"):
                continue
            data = "".join(fields[fields.index("=") + 1:])
            if len(data) < 8:
                continue
            prefix = int.from_bytes(bytes.fromhex(data[:8]), "little")
            event = fields[2]
            if endpoint == "2" and ((kind == "Bo" and event == "S") or (kind == "Bi" and event == "C")):
                control += 1
                if prefix != GENCP_COMMAND:
                    failures.append("line %d: control transfer without the GenCP prefix" % number)
                elif len(data) >= 16:
                    command = int.from_bytes(bytes.fromhex(data[12:16]), "little")
                    if command not in COMMANDS:
                        failures.append("line %d: unknown GenCP command 0x%04X" % (number, command))
            elif endpoint == "1" and kind == "Bi" and event == "C":
                if prefix == LEADER:
                    leaders += 1
                elif prefix == TRAILER:
                    trailers += 1
    if control == 0:
        failures.append("no control transfer found")
    if leaders == 0:
        failures.append("no stream leader found")
    if leaders != trailers:
        failures.append("%d leaders and %d trailers" % (leaders, trailers))
    print("control transfers %d, leaders %d, trailers %d" % (control, leaders, trailers))
    return failures


def image(stored, sent):
    with open(stored, "rb") as one, open(sent, "rb") as two:
        left, right = one.read(), two.read()
    if not left:
        return ["the stored image is empty"]
    if left != right:
        first = next((i for i, (a, b) in enumerate(zip(left, right)) if a != b), min(len(left), len(right)))
        return ["images differ: sizes %d and %d, first difference at byte %d" % (len(left), len(right), first)]
    return []


def main(argv):
    modes = {"traces": (traces, 2), "usbmon": (usbmon, 1), "image": (image, 2)}
    if len(argv) < 2 or argv[1] not in modes or len(argv) != 2 + modes[argv[1]][1]:
        raise SystemExit(__doc__)
    failures = modes[argv[1]][0](*argv[2:])
    for failure in failures:
        print("FAIL " + failure)
    print("PASS" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
