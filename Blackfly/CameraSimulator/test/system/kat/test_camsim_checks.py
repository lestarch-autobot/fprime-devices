"""Known-answer tests of the file checks (bench/camsim_checks.py): no deployment, only the simulator program.

Run: CAMSIM_BINARY=<path to blackfly-camsim> python3 -m pytest kat -q
Without CAMSIM_BINARY the tests that render with the simulator skip; the pictures drawn here with the checker's font
still try every picture check with a passing and a failing input. The run that counts sets CAMSIM_BINARY (README).
"""
import os
import struct
import subprocess

import pytest

import camsim_checks as checks

BINARY = os.environ.get("CAMSIM_BINARY")
needs_binary = pytest.mark.skipif(not BINARY, reason="CAMSIM_BINARY not set")
FORMATS = {"Mono8": checks.MONO8, "BayerRG8": checks.BAYER_RG8, "BayerRG16": checks.BAYER_RG16,
           "BayerRG10p": checks.BAYER_RG10P, "BayerRG12p": checks.BAYER_RG12P, "RGB8Packed": checks.RGB8_PACKED}


def render(tmp_path, slot, index, timestamp_ns, name="BayerRG8", width=1920, height=1200):
    path = tmp_path / ("slot%d-%s.raw" % (slot, name))
    subprocess.run([BINARY, "--slot", str(slot), "--render", str(path), "--index", str(index), "--timestamp-ns",
                    str(timestamp_ns), "--pixel-format", name, "--width", str(width), "--height", str(height)],
                   check=True)
    return path.read_bytes()


@needs_binary
@pytest.mark.parametrize("name", sorted(FORMATS))
def test_stamp_read_back(tmp_path, name):
    pixels = render(tmp_path, 7, 1234567890123, 98765432123456789, name)
    levels = checks.to_levels(pixels, FORMATS[name], 1920, 1200)
    lines, character_height = checks.read_stamp(levels, 1920, 1200)
    assert lines == ["SLOT 7", "IDX 567890123", "T 8765432.123"]
    assert character_height == 7 * checks.stamp_dot(1920) == 168  # measured in the picture


@needs_binary
def test_slots_differ(tmp_path):
    levels = [checks.to_levels(render(tmp_path, slot, 3, 5000000000), checks.BAYER_RG8, 1920, 1200)
              for slot in range(10)]
    for a in range(10):
        for b in range(a + 1, 10):
            assert checks.fraction_different(levels[a], levels[b], 1920, 1200) >= 0.25, (a, b)
    assert checks.fraction_different(levels[0], levels[0], 1920, 1200) == 0.0


@needs_binary
def test_product_layout(tmp_path):
    pixels = render(tmp_path, 2, 9, 1000000, "Mono8", 800, 256)
    info = struct.pack(">BIIHBIIIIII", 2, 4, 0, 1, 0, 100, 200, 800, 256, 0, 0) + struct.pack(">I", 0) + struct.pack(
        ">IQQ", checks.MONO8, 9, 1000000)
    product = (bytes(checks.DP_HEADER_BYTES + checks.DP_HASH_BYTES) + struct.pack(">I", 0x1000) + info +
               struct.pack(">IQ", 0x1001, len(pixels)) + pixels + bytes(4))
    read, payload = checks.read_product(product)
    assert payload == pixels
    assert (read["slot"], read["width"], read["height"], read["blockId"], read["cameraTimestamp"]) == (2, 800, 256, 9, 1000000)
    assert read["pixelFormatCode"] == checks.MONO8
    with pytest.raises(ValueError):
        checks.read_product(product[:-1000])


def test_log_checks(tmp_path):
    log = tmp_path / "sim.log"
    log.write_text(
        "10 START slot 1 socket /tmp/x zip - wall 1.0\n"
        "20 MSG control DATA 24 0x0800 1 0x00081084 4 ACCEPTED 0x0000 16\n"
        "30 MSG control DATA 28 0x0802 2 0x000C0004 4 ACCEPTED 0x0000 16\n"
        "40 LEADER 0 123\n"
        "50 FRAME 0 24472000 0x0000\n"
        "60 MSG control DATA 28 0x0802 3 0x000C0024 4 ACCEPTED 0x0000 16\n")
    lines = checks.read_log(str(log))
    assert checks.log_faults(lines) == []
    assert checks.count_frames(lines) == 1
    assert checks.leaders_after_stop(lines) == []
    bad = lines + [(70, "LEADER 1 456"), (80, "MSG control DATA 24 0x0800 4 0x00000BAD 4 UNMODELLED 0x8003 12"),
                   (90, "FRAME 2 0 0x0000 LATE 1")]
    assert len(checks.log_faults(bad)) == 2
    for line in ("MSG control DATA 24 0x0802 1 0x00086008 4 REJECTED 0x8002 16", "FAULT stream write", "CLIENT BACKLOG 3"):
        assert checks.log_faults(lines + [(70, line)]) == [line]
    assert checks.count_leaders(lines) == 1 and checks.count_leaders(bad) == 2 and checks.count_frames(bad) == 1
    assert checks.start_wall(lines) == 1.0 and checks.start_wall(lines[1:]) is None
    log.write_text("10 START slot 1 socket /tmp/x zip - wall 2.5\nterminate called after throwing\n")
    crashed = checks.read_log(str(log))
    assert crashed[1] == (None, "terminate called after throwing") and len(checks.log_faults(crashed)) == 1
    assert checks.leaders_after_stop(bad) == ["LEADER 1 456"]
    assert checks.leaders_after_stop(lines[:2]) is None


def test_trace_compare(tmp_path):
    trace = tmp_path / "start-stop.trace"
    trace.write_text("# reference camera\n"
                     "0 command 0x0800 address 0x00081084 length 4 status 0 gencp 0x0000 waited 1 pending 0\n"
                     "1 command 0x0802 address 0x000C0004 length 4 status 0 gencp 0x0000 waited 31 pending 1\n")
    reference = checks.read_reference_trace(str(trace))
    assert reference == [[0x0800, 0x81084, 4, 0, 0, 0], [0x0802, 0xC0004, 4, 0, 0, 1]]
    assert checks.acquisition_starts(trace.read_text()) == [[0, 0, 31, 1]]
    assert checks.acquisition_starts("0 command 0x0800 address 0x000C0004 length 4 status 0 gencp 0x0000 waited 1 pending 0\n") == []
    with pytest.raises(ValueError):
        checks.parse_trace("0x0800 0x81084 0x0000 16\n")  # the old four-number form is refused, not half read


def test_starts_accepted():
    lines = [(1, "MSG control DATA 16 0x0802 7 0x000C0004 4 ACCEPTED 0x0000 12"),
             (2, "MSG control DATA 16 0x0802 8 0x000C0004 4 ACCEPTED 0x8007 12"),
             (3, "MSG control DATA 16 0x0802 9 0x000C0024 4 ACCEPTED 0x0000 12")]
    assert checks.starts_accepted(lines) == 1


def test_last_start_keeps_newest_process_only():
    lines = [(1, "START slot 1 a"), (2, "MSG control DATA 24 0x0802 1 0x00086008 4 REJECTED 0x8002 16"), (3, "EXIT"),
             (1, "START slot 1 b"), (2, "LISTENING")]
    assert checks.last_start(lines) == [(1, "START slot 1 b"), (2, "LISTENING")]
    assert checks.last_start([(5, "LISTENING")]) == [(5, "LISTENING")]
    assert checks.last_start([]) == []


def draw(lines, width, height, dot=None, level=255):
    """A picture with the stamp drawn from the checker's font, dark elsewhere."""
    dot = dot or checks.stamp_dot(width)
    levels = bytearray(width * height)
    for line, text in enumerate(lines):
        for column, character in enumerate(text):
            for row, bits in enumerate(checks.FONT[character]):
                for bit in range(5):
                    if bits & (16 >> bit):
                        x0 = checks.STAMP_MARGIN + (column * checks.CELL_COLUMNS + bit) * dot
                        y0 = checks.STAMP_MARGIN + (line * checks.CELL_ROWS + row) * dot
                        for y in range(y0, y0 + dot):
                            levels[y * width + x0:y * width + x0 + dot] = bytes([level]) * dot
    return bytes(levels)


def test_stamp_height_is_measured():
    text = ["SLOT 7", "IDX 567890123", "T 8765432.123"]
    lines, character_height = checks.read_stamp(draw(text, 1920, 1200), 1920, 1200)
    assert (lines, character_height) == (text, 7 * 24)
    lines, character_height = checks.read_stamp(draw(text, 800, 400), 800, 400)
    assert (lines, character_height) == (text, 70)
    half = checks.read_stamp(draw(text, 800, 400, dot=5), 800, 400)  # characters of half the size
    assert half[1] == 35 and half[0] != text
    assert checks.read_stamp(bytes(800 * 400), 800, 400)[1] == 0
    assert checks.read_stamp(draw(text, 800, 400, level=100), 800, 400) == (["", "", ""], 0)  # too dark to be read


def test_to_levels():
    assert checks.to_levels(bytes([1, 2, 3, 4]), checks.MONO8, 2, 2) == bytes([1, 2, 3, 4])
    assert checks.to_levels(bytes([0, 9, 0, 8]), checks.BAYER_RG16, 2, 1) == bytes([9, 8])
    assert checks.to_levels(bytes([3, 6, 9, 30, 30, 30]), checks.RGB8_PACKED, 2, 1) == bytes([6, 30])
    assert checks.to_levels(bytes([0xFF, 0x0F, 0x00]), checks.BAYER_RG12P, 2, 1) == bytes([0xFF, 0])
    assert checks.to_levels(bytes([0xFF, 0x03, 0, 0, 0]), checks.BAYER_RG10P, 4, 1) == bytes([0xFF, 0, 0, 0])
    with pytest.raises(ValueError):
        checks.to_levels(bytes(4), 0x01080008, 2, 2)  # BayerGR8 is not rendered


def test_differing_is_fraction_different():
    numpy = pytest.importorskip("numpy")
    import camsim_bench
    width, height = 1000, 400  # box 952 by 304
    a = bytes(width * height)
    b = bytearray(a)
    b[0:500] = bytes([9]) * 500  # inside the stamp box: not counted
    b[399 * width:399 * width + 250] = bytes([9]) * 250  # outside
    want = checks.fraction_different(a, bytes(b), width, height)
    assert want == 250 / (width * height - 952 * 304)
    assert camsim_bench.differing(numpy, a, bytes(b), width, height) == want
    assert camsim_bench.differing(numpy, a, a, width, height) == 0.0
