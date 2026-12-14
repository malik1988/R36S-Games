"""Convert the SDL screenshot BMP to PNG using only the Python standard library."""
from __future__ import annotations

import pathlib
import struct
import sys
import zlib


def read_bmp32(path: pathlib.Path) -> tuple[int, int, list[bytes]]:
    data = path.read_bytes()
    if data[:2] != b"BM":
        raise ValueError("not a BMP file")
    pixel_offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    compression = struct.unpack_from("<I", data, 30)[0]
    if bpp != 32 or compression not in (0, 3):
        raise ValueError("only 32-bit BMP is supported")

    if compression == 3:
        masks = struct.unpack_from("<IIII", data, 54)
    else:
        masks = (0x00FF0000, 0x0000FF00, 0x000000FF, 0)

    def shift(mask: int) -> int:
        return (mask & -mask).bit_length() - 1 if mask else 0

    r_shift, g_shift, b_shift, a_shift = (shift(mask) for mask in masks)
    stride = width * 4
    rows: list[bytes] = []
    for y in range(height):
        src = data[pixel_offset + (height - 1 - y) * stride:
                   pixel_offset + (height - y) * stride]
        rgba = bytearray()
        for x in range(width):
            pixel = struct.unpack_from("<I", src, x * 4)[0]
            r = (pixel & masks[0]) >> r_shift if masks[0] else 255
            g = (pixel & masks[1]) >> g_shift if masks[1] else 255
            b = (pixel & masks[2]) >> b_shift if masks[2] else 255
            a = (pixel & masks[3]) >> a_shift if masks[3] else 255
            rgba.extend((r, g, b, a))
        rows.append(bytes(rgba))
    return width, height, rows


def png_chunk(tag: bytes, payload: bytes) -> bytes:
    return (struct.pack(">I", len(payload)) + tag + payload +
            struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF))


def write_png(path: pathlib.Path, width: int, height: int, rows: list[bytes]) -> None:
    raw = b"".join(b"\x00" + row for row in rows)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    png = (b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) +
           png_chunk(b"IDAT", zlib.compress(raw, 9)) + png_chunk(b"IEND", b""))
    path.write_bytes(png)


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: bmp_to_png.py input.bmp output.png", file=sys.stderr)
        return 2
    width, height, rows = read_bmp32(pathlib.Path(sys.argv[1]))
    write_png(pathlib.Path(sys.argv[2]), width, height, rows)
    print("wrote %dx%d PNG" % (width, height))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
