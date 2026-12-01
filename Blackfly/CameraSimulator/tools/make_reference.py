#!/usr/bin/env python3
"""Make the reference pictures of the SlotsDiffer unit test.

Runs `blackfly-camsim --render` once per slot (RGB8Packed, 1920 by 1200, index 42,
time 12345.678 s), writes test/ut/reference/slot-N.png and checksums.txt (FNV-1a, 64 bits,
of the rendered bytes). A person looks at each picture before the checksums are committed.

Usage: make_reference.py <path to blackfly-camsim>
"""
import os
import struct
import subprocess
import sys
import tempfile
import zlib

WIDTH = 1920
HEIGHT = 1200
INDEX = 42
TIMESTAMP_NS = 12345678000000
SLOTS = 10


def fnv1a64(data):
    value = 0xCBF29CE484222325
    for byte in data:
        value = ((value ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return value


def png(rgb, width, height):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    rows = b"".join(b"\x00" + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "test", "ut", "reference")
    lines = []
    for slot in range(SLOTS):
        with tempfile.TemporaryDirectory() as directory:
            raw = os.path.join(directory, "image.raw")
            subprocess.run([sys.argv[1], "--slot", str(slot), "--render", raw, "--pixel-format", "RGB8Packed",
                            "--width", str(WIDTH), "--height", str(HEIGHT), "--index", str(INDEX),
                            "--timestamp-ns", str(TIMESTAMP_NS)], check=True)
            with open(raw, "rb") as handle:
                data = handle.read()
        if len(data) != WIDTH * HEIGHT * 3:
            sys.exit("slot %d: %d bytes" % (slot, len(data)))
        with open(os.path.join(out_dir, "slot-%d.png" % slot), "wb") as handle:
            handle.write(png(data, WIDTH, HEIGHT))
        lines.append("%d %016x\n" % (slot, fnv1a64(data)))
    with open(os.path.join(out_dir, "checksums.txt"), "w") as handle:
        handle.writelines(lines)


if __name__ == "__main__":
    main()
