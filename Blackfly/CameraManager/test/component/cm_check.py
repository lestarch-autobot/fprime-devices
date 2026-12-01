#!/usr/bin/env python3
"""Checks of component tests CM-1 and CM-2 (SDD section 9) over files written by BenchCapture.

  cm_check.py traces <usb3 trace> <socket trace>     CM-1: the two control traces agree
  cm_check.py usbmon <usbmon text capture> [<usb3 trace>]
                                                     CM-1: the USB bytes parse as GenCP / USB3 Vision and,
                                                     with the trace, carry the commands the trace lists
  cm_check.py image <stored .raw> <sent .raw>        CM-2: the stored image equals the image sent

  cm_check.py selftest                               the checkers against the fixtures in fixtures/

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


def usbmon(path, trace=None):
    """Text capture of `cat /sys/kernel/debug/usb/usbmon/<bus>u`.

    Every bulk transfer on the control endpoints (2 out, 0x82 in) must begin with the GenCP prefix and a known
    command. On the stream endpoint (0x81) a leader, then payload, then a trailer must follow each other.
    A line of those endpoints that does not parse is a failure. With a control trace, the commands sent
    (command and address, in order) must equal the trace entries.
    """
    failures = []
    control = 0
    leaders = 0
    trailers = 0
    in_frame = False
    sent = []
    with open(path, encoding="ascii", errors="replace") as handle:
        for number, line in enumerate(handle, 1):
            fields = line.split()
            if len(fields) < 4 or fields[3].count(":") != 3:
                failures.append("line %d: not a usbmon line" % number)
                continue
            kind, _, _, endpoint = fields[3].split(":")
            event = fields[2]
            if kind not in ("Bo", "Bi") or endpoint not in ("1", "2"):
                continue
            # Data is with the submission of an out transfer and the completion of an in transfer
            if not ((kind == "Bo" and event == "S") or (kind == "Bi" and event == "C")):
                continue
            if "=" not in fields:
                if len(fields) > 5 and fields[5] == "0":
                    continue  # a transfer of no bytes (a time limit, a cancelled transfer)
                failures.append("line %d: transfer with no data words" % number)
                continue
            data = "".join(fields[fields.index("=") + 1:])
            try:
                raw = bytes.fromhex(data)
            except ValueError:
                failures.append("line %d: data words are not hexadecimal" % number)
                continue
            prefix = int.from_bytes(raw[:4], "little") if len(raw) >= 4 else None
            if endpoint == "2":
                control += 1
                if prefix != GENCP_COMMAND or len(raw) < 12:
                    failures.append("line %d: control transfer without a GenCP header" % number)
                    continue
                command = int.from_bytes(raw[6:8], "little")
                if command not in COMMANDS:
                    failures.append("line %d: unknown GenCP command 0x%04X" % (number, command))
                elif kind == "Bo":
                    if len(raw) < 16:
                        failures.append("line %d: command without an address" % number)
                    else:
                        sent.append(("0x%04X" % command, "0x%08X" % int.from_bytes(raw[12:16], "little")))
            elif kind == "Bi":
                if prefix == LEADER:
                    leaders += 1
                    if in_frame:
                        failures.append("line %d: leader inside a frame" % number)
                    in_frame = True
                elif prefix == TRAILER:
                    trailers += 1
                    if not in_frame:
                        failures.append("line %d: trailer with no leader" % number)
                    in_frame = False
                elif not in_frame:
                    failures.append("line %d: stream data outside a frame" % number)
    if control == 0:
        failures.append("no control transfer found")
    if leaders == 0:
        failures.append("no stream leader found")
    if leaders != trailers:
        failures.append("%d leaders and %d trailers" % (leaders, trailers))
    if trace is not None:
        traced = [(row[0], row[1]) for row in read_trace(trace)]
        if len(traced) != len(sent):
            failures.append("%d commands on the bus and %d trace entries" % (len(sent), len(traced)))
        for index, (one, two) in enumerate(zip(sent, traced)):
            if one != two:
                failures.append("command %d: bus %s, trace %s" % (index, one, two))
                break
    print("control transfers %d, commands %d, leaders %d, trailers %d" % (control, len(sent), leaders, trailers))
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


def selftest():
    """Known answers: each checker passes its good fixture and fails each bad one."""
    import os
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fixtures")

    def at(name):
        return os.path.join(here, name)

    cases = [
        ("traces equal", traces, (at("trace_a.txt"), at("trace_a_copy.txt")), True),
        ("traces differ in an address", traces, (at("trace_a.txt"), at("trace_other_address.txt")), False),
        ("traces differ in length", traces, (at("trace_a.txt"), at("trace_short.txt")), False),
        ("usbmon good", usbmon, (at("usbmon_good.txt"), at("trace_a.txt")), True),
        ("usbmon bad prefix", usbmon, (at("usbmon_bad_prefix.txt"),), False),
        ("usbmon unknown command", usbmon, (at("usbmon_bad_command.txt"),), False),
        ("usbmon trailer missing", usbmon, (at("usbmon_no_trailer.txt"),), False),
        ("usbmon unparsable line", usbmon, (at("usbmon_garbage.txt"),), False),
        ("usbmon against another trace", usbmon, (at("usbmon_good.txt"), at("trace_other_address.txt")), False),
        ("image equal", image, (at("image_a.raw"), at("image_a_copy.raw")), True),
        ("image one byte changed", image, (at("image_a.raw"), at("image_changed.raw")), False),
        ("image shorter", image, (at("image_a.raw"), at("image_short.raw")), False),
    ]
    failures = []
    for name, check, arguments, expect_pass in cases:
        try:
            passed = not check(*arguments)
        except SystemExit:
            passed = False
        if passed != expect_pass:
            failures.append("selftest %s: %s, expected %s" % (name, "passed" if passed else "failed",
                                                             "a pass" if expect_pass else "a failure"))
    print("selftest: %d cases" % len(cases))
    return failures


def main(argv):
    modes = {"traces": (traces, (2,)), "usbmon": (usbmon, (1, 2)), "image": (image, (2,)), "selftest": (selftest, (0,))}
    if len(argv) < 2 or argv[1] not in modes or (len(argv) - 2) not in modes[argv[1]][1]:
        raise SystemExit(__doc__)
    failures = modes[argv[1]][0](*argv[2:])
    for failure in failures:
        print("FAIL " + failure)
    print("PASS" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
