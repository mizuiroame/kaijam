"""Makes a PNG of each .ppm in a folder, with Python alone.

Usage: python3 topng.py FOLDER OUT
"""
import struct
import sys
import zlib
from pathlib import Path


def chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def png(ppm: bytes) -> bytes:
    _, size, _, pixels = ppm.split(b"\n", 3)
    w, h = (int(v) for v in size.split())
    rows = b"".join(b"\0" + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))
    header = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b"")


def main() -> None:
    source, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for path in sorted(source.glob("*.ppm")):
        (out / (path.stem + ".png")).write_bytes(png(path.read_bytes()))


if __name__ == "__main__":
    main()
