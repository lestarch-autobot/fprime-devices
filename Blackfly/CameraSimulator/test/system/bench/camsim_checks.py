"""File checks of the CameraSimulator system tests.

Every function here works on files: the simulator's log, CameraManager's control trace, a stored
image product. None needs a running deployment, so `../kat/test_camsim_checks.py` tests them at a desk.
"""
import re
import struct

# --- simulator log -----------------------------------------------------------------------------

MSG_LINE = re.compile(
    r"^(?P<us>\d+) MSG control DATA (?P<size>\d+) 0x(?P<command>[0-9A-F]{4}) (?P<request>\d+) "
    r"0x(?P<address>[0-9A-F]+) (?P<count>\d+) (?P<verdict>ACCEPTED|UNMODELLED|REJECTED) "
    r"0x(?P<status>[0-9A-F]{4}) (?P<ack>\d+)")
ACQUISITION_START = 0xC0004
ACQUISITION_STOP = 0xC0024
WRITEMEM = 0x0802


def read_log(path):
    """Lines of a simulator log, each as (microseconds, text); a line without a time is kept as (None, line)."""
    lines = []
    with open(path, "r", encoding="ascii", errors="replace") as handle:
        for line in handle:
            line = line.rstrip("\n")
            head, _, text = line.partition(" ")
            if head.isdigit():
                lines.append((int(head), text))
            elif line.strip():
                lines.append((None, line))
    return lines


def start_wall(lines):
    """Wall clock time (Unix seconds) of the START line that begins the lines; None without one."""
    if not lines or not lines[0][1].startswith("START "):
        return None
    match = re.search(r" wall (\d+(?:\.\d+)?)$", lines[0][1])
    return float(match.group(1)) if match else None


def last_start(lines):
    """The lines of the newest simulator process of a log: from its last START line on.

    The simulators of every boot of a run append to the same file, so the whole file holds the
    lines of earlier boots (and of earlier tests).
    """
    begin = 0
    for index, (_, text) in enumerate(lines):
        if text.startswith("START "):
            begin = index
    return lines[begin:]


def log_faults(lines):
    """Problems of a simulator log as evidence: rejected or unmodelled messages, lateness."""
    problems = []
    for at, text in lines:
        if at is None:
            problems.append("FAULT line without a time: " + text)  # not the simulator's log format
        elif " REJECTED " in text or " UNMODELLED " in text:
            problems.append(text)
        elif text.startswith("FRAME ") and " LATE " in text:
            problems.append(text)  # the simulator was late: the run is no evidence
        elif text.startswith("FAULT") or text.startswith("CLIENT BACKLOG"):
            problems.append(text)
    return problems


def count_frames(lines):
    """FRAME lines of frames sent whole."""
    marks = (" LATE ", " DROPPED", " ABANDONED")
    return sum(1 for _, text in lines if text.startswith("FRAME ") and not any(mark in text for mark in marks))


def count_leaders(lines):
    """LEADER lines: frames begun, sent whole or not."""
    return sum(1 for _, text in lines if text.startswith("LEADER "))


def starts_accepted(lines):
    """AcquisitionStart writes the simulator answered with success."""
    count = 0
    for _, text in lines:
        match = MSG_LINE.match("0 " + text)
        if (match and int(match.group("command"), 16) == WRITEMEM and int(match.group("address"), 16) == ACQUISITION_START
                and match.group("verdict") == "ACCEPTED" and int(match.group("status"), 16) == 0):
            count += 1
    return count


def leaders_after_stop(lines):
    """LEADER lines after the acknowledgement of the last AcquisitionStop write."""
    stop_at = None
    for index, (_, text) in enumerate(lines):
        match = MSG_LINE.match("0 " + text)
        if match and int(match.group("command"), 16) == WRITEMEM and int(match.group("address"), 16) == ACQUISITION_STOP:
            stop_at = index
    if stop_at is None:
        return None
    return [text for _, text in lines[stop_at + 1:] if text.startswith("LEADER ")]


# --- control traces ----------------------------------------------------------------------------

TRACE_LINE = re.compile(
    r"^\s*\d+ command (?P<command>0x[0-9A-Fa-f]+) address (?P<address>0x[0-9A-Fa-f]+) length (?P<length>\d+) "
    r"status (?P<status>\d+) gencp (?P<gencp>0x[0-9A-Fa-f]+) waited \d+ pending (?P<pending>\d+)\s*$")


def parse_trace(text):
    """Exchanges of a control trace: list of [command, address, length, status, GenCP status, pending count].

    The text is what CameraManager's DUMP_CONTROL_TRACE writes, one exchange per line:
    `<n> command 0x.. address 0x.. length <n> status <n> gencp 0x.. waited <ms> pending <n>`.
    The waited time is not kept: it is a measured time. A line of another form raises ValueError.
    """
    exchanges = []
    for line in text.splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        match = TRACE_LINE.match(line)
        if not match:
            raise ValueError("not a control trace line: %r" % line)
        exchanges.append([int(match.group("command"), 16), int(match.group("address"), 16), int(match.group("length")),
                          int(match.group("status")), int(match.group("gencp"), 16), int(match.group("pending"))])
    return exchanges


START_LINE = re.compile(r"command 0x0802 address 0x000C0004 length \d+ status (\d+) gencp (0x[0-9A-Fa-f]+) waited (\d+) "
                        r"pending (\d+)\s*$", re.IGNORECASE)


def acquisition_starts(text):
    """AcquisitionStart writes of a control trace: list of [status, GenCP status, waited ms, pending count]."""
    found = (START_LINE.search(line) for line in text.splitlines())
    return [[int(m.group(1)), int(m.group(2), 16), int(m.group(3)), int(m.group(4))] for m in found if m]


def read_reference_trace(path):
    """Exchanges of a control trace file (parse_trace)."""
    with open(path, "r", encoding="ascii") as handle:
        return parse_trace(handle.read())


# --- image products ----------------------------------------------------------------------------

# Container layout of nasa/fprime 433db6e, default configuration (Fw/Dp/docs/sdd.md): header of
# 63 bytes, header hash of 4 bytes, then the records. A deployment that changes FwSizeStoreType,
# the user data size or the hash changes these three numbers.
DP_HEADER_BYTES = 63
DP_HASH_BYTES = 4
DP_SIZE_BYTES = 8
RECORD_INFO = 0
RECORD_PIXELS = 1
INFO_FORMAT = ">BII HBII IIII"  # slot, sequence, imageIndex, captureTime, width, height, offsets


def read_product(data, enum_bytes=4):
    """Info and pixels of an image product (CameraManager SDD, section 4).

    Record IDs are the component's base ID plus 0 (Info) and 1 (Pixels): the first record is
    Info, the second Pixels. `enum_bytes` is the stored size of Blackfly.PixelFormat
    (4 in the Ldc deployment, read from a stored product).
    """
    at = DP_HEADER_BYTES + DP_HASH_BYTES
    at += 4  # Info record ID
    names = ("slot", "sequence", "imageIndex", "timeBase", "timeContext", "seconds", "microseconds", "width",
             "height", "offsetX", "offsetY")
    size = struct.calcsize(INFO_FORMAT.replace(" ", ""))
    info = dict(zip(names, struct.unpack_from(INFO_FORMAT.replace(" ", ""), data, at)))
    at += size + enum_bytes
    info["pixelFormatCode"], info["blockId"], info["cameraTimestamp"] = struct.unpack_from(">IQQ", data, at)
    at += 20
    at += 4  # Pixels record ID
    (count,) = struct.unpack_from(">Q" if DP_SIZE_BYTES == 8 else ">H", data, at)
    at += DP_SIZE_BYTES
    pixels = data[at:at + count]
    if len(pixels) != count:
        raise ValueError("product cut short: %d of %d pixel bytes" % (len(pixels), count))
    return info, pixels


MONO8 = 0x01080001
BAYER_RG8 = 0x01080009
BAYER_RG16 = 0x0110002F
BAYER_RG10P = 0x010A0058
BAYER_RG12P = 0x010C0059
RGB8_PACKED = 0x02180014


def to_levels(pixels, pixel_format, width, height):
    """One brightness per pixel, 0 to 255, row by row (colour pictures: the mean of the three)."""
    count = width * height
    if pixel_format in (MONO8, BAYER_RG8):
        return bytes(pixels[:count])
    if pixel_format == BAYER_RG16:
        return bytes(pixels[1:2 * count:2])  # little-endian: the high byte
    if pixel_format == RGB8_PACKED:
        return bytes((pixels[3 * i] + pixels[3 * i + 1] + pixels[3 * i + 2]) // 3 for i in range(count))
    if pixel_format in (BAYER_RG10P, BAYER_RG12P):
        bits = 10 if pixel_format == BAYER_RG10P else 12
        # one bit stream, least significant bit first: a group of 4 (10p) or 2 (12p) pixels fills whole bytes
        group_pixels = 4 if bits == 10 else 2
        group_bytes = group_pixels * bits // 8
        out = bytearray(count)
        mask = (1 << bits) - 1
        for i in range(0, count, group_pixels):
            start = (i // group_pixels) * group_bytes
            value = int.from_bytes(pixels[start:start + group_bytes], "little")
            for k in range(min(group_pixels, count - i)):
                out[i + k] = ((value >> (k * bits)) & mask) >> (bits - 8)
        return bytes(out)
    raise ValueError("pixel format 0x%08X" % pixel_format)


# The checker's own copy of the 5 by 7 font: rows from the top, bit 4 is the left dot.
FONT = {
    "0": (14, 17, 19, 21, 25, 17, 14), "1": (4, 12, 4, 4, 4, 4, 14), "2": (14, 17, 1, 2, 4, 8, 31),
    "3": (31, 2, 4, 2, 1, 17, 14), "4": (2, 6, 10, 18, 31, 2, 2), "5": (31, 16, 30, 1, 1, 17, 14),
    "6": (6, 8, 16, 30, 17, 17, 14), "7": (31, 1, 2, 4, 8, 8, 8), "8": (14, 17, 17, 14, 17, 17, 14),
    "9": (14, 17, 17, 15, 1, 2, 12), "S": (15, 16, 16, 14, 1, 1, 30), "L": (16, 16, 16, 16, 16, 16, 31),
    "O": (14, 17, 17, 17, 17, 17, 14), "T": (31, 4, 4, 4, 4, 4, 4), "I": (14, 4, 4, 4, 4, 4, 14),
    "D": (30, 17, 17, 17, 17, 17, 30), "X": (17, 17, 10, 4, 10, 17, 17), ".": (0, 0, 0, 0, 0, 12, 12),
    " ": (0, 0, 0, 0, 0, 0, 0),
}
STAMP_MARGIN = 8
CELL_COLUMNS = 6
CELL_ROWS = 8
STAMP_COLUMNS = 13
STAMP_LINES = 3


def stamp_dot(width):
    """Dot size of the stamp for an image width (SDD, Image)."""
    return max(10, min(32, width // 80))


def stamp_box(width):
    """Width and height of the stamp box in pixels."""
    dot = stamp_dot(width)
    return STAMP_COLUMNS * CELL_COLUMNS * dot + 2 * STAMP_MARGIN, STAMP_LINES * CELL_ROWS * dot + 2 * STAMP_MARGIN


def read_stamp(levels, width, height):
    """The three stamp lines read from the picture, and the character height measured in it.

    Every dot of a character cell is sampled at its centre: light is a set dot. A cell that
    matches no character reads as '?'. The height is that of the first line of text: the rows
    from the first row of the stamp box holding a light pixel to the last row before a row of
    the box without one (0 for a box without a light pixel).
    """
    dot = stamp_dot(width)
    lines = []
    for line in range(STAMP_LINES):
        text = ""
        for column in range(STAMP_COLUMNS):
            rows = []
            for row in range(7):
                bits = 0
                for bit in range(5):
                    x = STAMP_MARGIN + (column * CELL_COLUMNS + bit) * dot + dot // 2
                    y = STAMP_MARGIN + (line * CELL_ROWS + row) * dot + dot // 2
                    lit = (x < width) and (y < height) and (levels[y * width + x] >= 128)
                    bits = (bits << 1) | (1 if lit else 0)
                rows.append(bits)
            matches = [name for name, shape in FONT.items() if shape == tuple(rows)]
            text += matches[0] if matches else "?"
        lines.append(text.rstrip())
    return lines, character_height(levels, width, height)


def character_height(levels, width, height):
    """Rows of the first run of rows of the stamp box that hold a light pixel."""
    box_width, box_height = stamp_box(width)
    lit = [max(levels[y * width:y * width + min(box_width, width)], default=0) >= 128 for y in range(min(box_height, height))]
    if True not in lit:
        return 0
    top = lit.index(True)
    run = 0
    while top + run < len(lit) and lit[top + run]:
        run += 1
    return run


def fraction_different(levels_a, levels_b, width, height):
    """Share of the pixels outside the stamp box in which two pictures of one size differ."""
    box_width, box_height = stamp_box(width)
    different = 0
    total = 0
    for y in range(height):
        start = y * width + (min(box_width, width) if y < box_height else 0)
        end = (y + 1) * width
        row_a = levels_a[start:end]
        row_b = levels_b[start:end]
        total += end - start
        if row_a != row_b:
            different += sum(1 for a, b in zip(row_a, row_b) if a != b)
    return (different / total) if total else 0.0
