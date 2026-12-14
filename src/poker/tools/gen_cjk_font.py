"""Generate the 32x32 grayscale Chinese glyph header used by the poker UI.

Only Windows GDI is required (no third-party Python packages). Run from anywhere:
    py -3 poker/tools/gen_cjk_font.py

The glyph set is collected from the Chinese text used in src/*.cpp and src/*.h,
so adding a new UI string and re-running this script is enough.
"""
from __future__ import annotations

import ctypes
import pathlib
import sys
from ctypes import wintypes

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
GENERATED = SRC / "cjk_font.h"
FONT_PATH = pathlib.Path(r"C:\Windows\Fonts\simhei.ttf")
FONT_FACE = "SimHei"
GGO_GRAY8_BITMAP = 4
FR_PRIVATE = 0x10
GLYPH_ERROR = 0xFFFFFFFF
GLYPH_SIZE = 96


class POINT(ctypes.Structure):
    _fields_ = [("x", wintypes.LONG), ("y", wintypes.LONG)]


class GLYPHMETRICS(ctypes.Structure):
    _fields_ = [
        ("gmBlackBoxX", wintypes.UINT),
        ("gmBlackBoxY", wintypes.UINT),
        ("gmptGlyphOrigin", POINT),
        ("gmCellIncX", wintypes.SHORT),
        ("gmCellIncY", wintypes.SHORT),
    ]


class FIXED(ctypes.Structure):
    _fields_ = [("value", wintypes.LONG)]


class MAT2(ctypes.Structure):
    _fields_ = [
        ("eM11", FIXED),
        ("eM12", FIXED),
        ("eM21", FIXED),
        ("eM22", FIXED),
    ]


def wanted(cp: int) -> bool:
    # Printable ASCII (digits, letters, punctuation) so card ranks and key
    # hints render with the smooth SimHei outlines too.
    if 0x21 <= cp <= 0x7E:
        return True
    if 0x3000 <= cp <= 0x9FFF:
        return True
    if 0xFF00 <= cp <= 0xFFEF:
        return True
    if cp in (0x00B7, 0x00D7, 0x2013, 0x2014, 0x2018, 0x2019,
              0x201C, 0x201D, 0x2026):
        return True
    if 0x2190 <= cp <= 0x2193:
        return True
    return False


def utf8_chars(paths: list[pathlib.Path]) -> set[int]:
    result: set[int] = set()
    for path in paths:
        text = path.read_text(encoding="utf-8")
        for unit in text:
            cp = ord(unit)
            if wanted(cp):
                result.add(cp)
    return result


def load_font():
    gdi = ctypes.WinDLL("gdi32", use_last_error=True)
    gdi.AddFontResourceExW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.LPVOID]
    gdi.AddFontResourceExW.restype = ctypes.c_int
    gdi.RemoveFontResourceExW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.LPVOID]
    gdi.RemoveFontResourceExW.restype = ctypes.c_int
    gdi.CreateFontW.argtypes = [ctypes.c_int] * 8 + [wintypes.DWORD] * 5 + [wintypes.LPCWSTR]
    gdi.CreateFontW.restype = wintypes.HFONT
    gdi.CreateCompatibleDC.argtypes = [wintypes.HDC]
    gdi.CreateCompatibleDC.restype = wintypes.HDC
    gdi.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
    gdi.SelectObject.restype = wintypes.HGDIOBJ
    gdi.GetGlyphOutlineW.argtypes = [
        wintypes.HDC,
        wintypes.UINT,
        wintypes.UINT,
        ctypes.POINTER(GLYPHMETRICS),
        wintypes.DWORD,
        wintypes.LPVOID,
        ctypes.POINTER(MAT2),
    ]
    gdi.GetGlyphOutlineW.restype = ctypes.c_uint
    gdi.DeleteDC.argtypes = [wintypes.HDC]
    gdi.DeleteDC.restype = wintypes.BOOL
    gdi.DeleteObject.argtypes = [wintypes.HGDIOBJ]
    gdi.DeleteObject.restype = wintypes.BOOL

    if not gdi.AddFontResourceExW(str(FONT_PATH), FR_PRIVATE, None):
        raise RuntimeError("AddFontResourceExW failed for " + str(FONT_PATH))
    font = gdi.CreateFontW(GLYPH_SIZE, 0, 0, 0, 400, 0, 0, 0, 1, 4, 0, 0, 0, FONT_FACE)
    if not font:
        gdi.RemoveFontResourceExW(str(FONT_PATH), FR_PRIVATE, None)
        raise RuntimeError("CreateFontW failed for " + FONT_FACE)
    dc = gdi.CreateCompatibleDC(None)
    old_font = gdi.SelectObject(dc, font)
    return gdi, dc, font, old_font


def glyph_pixels(gdi, dc, cp: int) -> list[int]:
    metrics = GLYPHMETRICS()
    matrix = MAT2(FIXED(1 << 16), FIXED(0), FIXED(0), FIXED(1 << 16))
    size = gdi.GetGlyphOutlineW(
        dc, cp, GGO_GRAY8_BITMAP, ctypes.byref(metrics), 0, None, ctypes.byref(matrix))
    if size in (0, GLYPH_ERROR):
        return [0] * (GLYPH_SIZE * GLYPH_SIZE)
    buffer = ctypes.create_string_buffer(size)
    result = gdi.GetGlyphOutlineW(
        dc, cp, GGO_GRAY8_BITMAP, ctypes.byref(metrics), size, buffer, ctypes.byref(matrix))
    if result in (0, GLYPH_ERROR):
        return [0] * (GLYPH_SIZE * GLYPH_SIZE)

    width = metrics.gmBlackBoxX
    height = metrics.gmBlackBoxY
    stride = ((width + 3) // 4) * 4
    x0 = (GLYPH_SIZE - width) // 2
    y0 = (GLYPH_SIZE - height) // 2
    pixels = [0] * (GLYPH_SIZE * GLYPH_SIZE)
    data = buffer.raw
    for y in range(height):
        dy = y0 + y
        if dy < 0 or dy >= GLYPH_SIZE:
            continue
        row_start = y * stride
        for x in range(width):
            dx = x0 + x
            if dx < 0 or dx >= GLYPH_SIZE:
                continue
            pixels[dy * GLYPH_SIZE + dx] = data[row_start + x]
    return pixels


def main() -> int:
    if sys.platform != "win32":
        print("This generator requires Windows GDI.", file=sys.stderr)
        return 1
    if not FONT_PATH.exists():
        raise RuntimeError("font not found: " + str(FONT_PATH))

    sources = [p for p in sorted(SRC.glob("*.cpp"))]
    sources += [p for p in sorted(SRC.glob("*.h")) if p != GENERATED]
    codepoints = sorted(utf8_chars(sources))
    if not codepoints:
        print("no Chinese text found in", SRC, file=sys.stderr)
        return 1

    gdi, dc, font, old_font = load_font()
    lines = [
        "#ifndef R36S_POKER_CJK_FONT_H",
        "#define R36S_POKER_CJK_FONT_H",
        "",
        "/* Generated %dx%d grayscale Chinese glyphs for the game UI. */" % (GLYPH_SIZE, GLYPH_SIZE),
        "#define CJK_GLYPH_SIZE %d" % GLYPH_SIZE,
        "",
        "struct CjkGlyph {",
        "    unsigned int codepoint;",
        "    unsigned char pixels[CJK_GLYPH_SIZE * CJK_GLYPH_SIZE];",
        "};",
        "",
        "static const CjkGlyph kCjkGlyphs[] = {",
    ]
    raw_glyphs: list[tuple[int, list[int]]] = []
    try:
        for cp in codepoints:
            raw_glyphs.append((cp, glyph_pixels(gdi, dc, cp)))
    finally:
        gdi.SelectObject(dc, old_font)
        gdi.DeleteObject(font)
        gdi.DeleteDC(dc)
        gdi.RemoveFontResourceExW(str(FONT_PATH), FR_PRIVATE, None)

    peak = max(1, max(max(pixels) for _, pixels in raw_glyphs))
    for cp, pixels in raw_glyphs:
        values = ", ".join(str(min(255, value * 255 // peak)) for value in pixels)
        lines.append("    {0x%04X, {%s}}," % (cp, values))

    lines.extend([
        "};",
        "",
        "#define CJK_GLYPH_COUNT ((int)(sizeof(kCjkGlyphs) / sizeof(kCjkGlyphs[0])))",
        "",
        "#endif",
        "",
    ])
    GENERATED.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print("Generated %d glyphs into %s" % (len(codepoints), GENERATED))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
