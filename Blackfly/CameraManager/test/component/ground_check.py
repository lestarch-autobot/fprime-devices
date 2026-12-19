#!/usr/bin/env python3
"""Reads the RAW products a CameraManager test stored with the ground package and compares them with what the
camera simulator sent.

    ground_check.py <manifest.json>

The manifest is written by test/ut/SimTests.cpp: one entry per product with the product file, the compressed
product file made of it (or none), the simulator's frame log file of the image and the simulator's log. For each:

  - the RAW product loads with ldc_ground (hashes, records, strict) with no warning
  - its pixel bytes equal the image bytes the simulator sent (frame log), and the frame log file has the SHA-256
    of the simulator's IMAGE log line
  - its mosaic equals the samples unpacked here by SDD Table 10, not by the package
  - slot, sequence, index, geometry, pixel format, block ID, camera timestamp, exposure time and gain equal the
    leader and the IMAGE log line of the simulator
  - the compressed product loads, is marked, and its records equal those of the RAW product byte for byte; it
    holds compression records, or (data zlib cannot shorten) the records as they were and one warning of that

Exit status 0 when every entry passes, 1 otherwise; every mismatch is printed with its numbers.
"""
import hashlib
import json
import struct
import sys

import numpy as np

import ldc_ground as lg

GAIN_DB_PER_COUNT = 0.0003674682564086914
FORMAT_BITS = {0x01080009: 8, 0x010C0059: 12, 0x0110002F: 16}


def image_lines(path):
    """IMAGE lines of a simulator log by block ID: (sha256, exposure us, gain register, scene)."""
    found = {}
    with open(path, encoding="ascii", errors="replace") as log:
        for line in log:
            words = line.split()
            if len(words) == 7 and words[1] == "IMAGE":
                found[int(words[2])] = (words[3], int(words[4]), int(words[5]), words[6])
    return found


def unpack(code, data, width, height):
    """Samples by Table 10, written here on purpose."""
    raw = np.frombuffer(data, dtype=np.uint8)
    if code == 0x01080009:
        return raw.reshape(height, width)
    if code == 0x010C0059:
        b = raw.reshape(-1, 3).astype(np.uint16)
        out = np.empty((b.shape[0], 2), dtype=np.uint16)
        out[:, 0] = b[:, 0] | ((b[:, 1] & 0x0F) << 8)
        out[:, 1] = (b[:, 1] >> 4) | (b[:, 2] << 4)
        return out.reshape(height, width)
    return raw.view("<u2").reshape(height, width)


def scene_samples(scene, exposure, gain, black, width, height):
    """Samples of a scene by Table 13 of the simulator design; None for a scene with no stated value."""
    factor = exposure * 10.0 ** (gain * GAIN_DB_PER_COUNT / 20.0)
    if scene == "ramp":
        index = np.arange(width * height, dtype=np.float64) % 4096
        value = black + (index - black) * factor / 10000.0
    elif scene.startswith("flat_"):
        value = np.full(width * height, black + 3673.5 * factor / float(scene[5:]))
    else:
        return None
    return np.clip(np.floor(value + 0.5), 0, 4095).reshape(height, width)


def check(entry, logs):
    problems = []
    scene_checked = False

    def expect(what, got, wanted):
        if got != wanted:
            problems.append(f"{what}: {got!r}, expected {wanted!r}")

    raw = lg.load_product(entry["raw"])
    expect("kind", raw.kind, lg.RAW)
    expect("warnings", list(raw.warnings), [])
    expect("compressed", raw.compressed, False)
    info = raw.info
    frame = open(entry["frame"], "rb").read()
    leader_size = struct.unpack_from("<H", frame, 6)[0]
    block, = struct.unpack_from("<Q", frame, 8)
    timestamp, = struct.unpack_from("<Q", frame, 20)
    code, width, height, offset_x, offset_y = struct.unpack_from("<5I", frame, 28)
    size = (width * height * FORMAT_BITS[code] + 7) // 8
    image = frame[leader_size:leader_size + size]
    expect("pixel byte count", len(raw.pixel_bytes), size)
    if raw.pixel_bytes != image:
        x = np.frombuffer(raw.pixel_bytes, dtype=np.uint8)
        y = np.frombuffer(image, dtype=np.uint8)
        where = np.nonzero(x != y)[0] if len(x) == len(y) else []
        problems.append(f"pixel bytes differ from those sent: {len(where)} of {len(y)}, first at {where[0] if len(where) else '-'}")
    if raw.pixels is None:
        problems.append("the package did not decode the pixels")
    elif not np.array_equal(np.asarray(raw.pixels), unpack(code, image, width, height)):
        problems.append("mosaic of the package differs from the samples unpacked by Table 10")
    log = logs.setdefault(entry["log"], image_lines(entry["log"]))
    if block not in log:
        problems.append(f"no IMAGE log line of block {block}")
    else:
        sha, exposure, gain, scene = log[block]
        expect("sha256 of the frame log file", hashlib.sha256(frame).hexdigest(), sha)
        expect("exposure_time_us", info["exposure_time_us"], float(exposure))
        if abs(info["gain_db"] - gain * GAIN_DB_PER_COUNT) > 1e-6:
            problems.append(f"gain_db {info['gain_db']}, expected {gain * GAIN_DB_PER_COUNT}")
        if "scene" in entry:
            expect("scene", scene, entry["scene"])
        # The sample values themselves, from the scene, the exposure and the gain the simulator logged: a reading
        # of Table 10 shared by the package and unpack() above does not pass here
        if FORMAT_BITS[code] != 8 and len(image) == size:
            wanted = scene_samples(scene, exposure, gain, round(4095 * info["black_level_percent"] / 100.0),
                                   width, height)
            if wanted is not None:
                got = unpack(code, image, width, height).astype(np.float64)
                if FORMAT_BITS[code] == 16:
                    got = (got - 4) / 16
                # One count for a value that falls on a rounding edge
                off = int(np.count_nonzero(np.abs(got - wanted) > 1))
                if off:
                    problems.append(f"{off} samples are not the {scene} value of exposure {exposure} gain {gain}")
                scene_checked = True
    for key, wanted in (("slot", entry["slot"]), ("sequence", entry["sequence"]), ("image_index", entry["index"]),
                        ("width", width), ("height", height), ("offset_x", offset_x), ("offset_y", offset_y),
                        ("pixel_format_code", code), ("block_id", block), ("camera_timestamp_ns", timestamp),
                        ("definition", 2)):
        expect(key, info[key], wanted)
    for key, wanted in entry.get("info", {}).items():
        expect(key, info[key], wanted)
    compressed = None
    if entry.get("rawz"):
        packed = lg.load_product(entry["rawz"])
        expect("compressed kind", packed.kind, lg.COMPRESSED_RAW)
        # Data the compressor cannot shorten is stored as it was, with the mark: the package says so, once
        expect("compressed warnings", len(packed.warnings), 0 if packed.compressed else 1)
        expect("marked", packed.compression.marked, True)
        comparison = lg.compare_raw(packed, raw)
        if not comparison:
            problems.append(f"compressed product differs: {list(comparison.differences)}")
        if packed.pixel_bytes != image:
            problems.append("pixel bytes of the compressed product differ from those sent")
        if lg.decompress(entry["rawz"])[67:67 + len(raw.data)] != raw.data:
            problems.append("decompressed file does not hold the records of the RAW product")
        compressed = packed.compressed
        if "compressed" in entry:
            expect("holds compression records", compressed, entry["compressed"])
        if not compressed:
            expect("stored size of a product left uncompressed", len(packed.data), len(raw.data))
    return problems, compressed, scene_checked


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    entries = json.load(open(argv[1]))["products"]
    logs = {}
    failed = 0
    with_compressed = 0
    shortened = 0
    scenes = 0
    for entry in entries:
        try:
            problems, compressed, scene_checked = check(entry, logs)
        except lg.LdcGroundError as error:  # a file that does not read is a finding; anything else is a fault
            problems, compressed, scene_checked = [f"{type(error).__name__}: {error}"], None, False
        scenes += 1 if scene_checked else 0
        with_compressed += 1 if compressed is not None else 0
        shortened += 1 if compressed else 0
        if problems:
            failed += 1
            for problem in problems:
                print(f"GROUND_CHECK FAIL {entry['raw']}: {problem}")
    print(f"GROUND_CHECK products {len(entries)} failed {failed} compressed_forms {with_compressed} "
          f"holding_compression_records {shortened} scene_values {scenes} ldc_ground {lg.__version__ if hasattr(lg, '__version__') else '?'}")
    return 1 if (failed or not entries) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
