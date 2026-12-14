"""Compile a word CSV into a precompiled R36S word-bank plugin (.wbp v2).

Each entry contains UTF-8 word/meaning text, a 32x32 grayscale Chinese glyph
atlas, and optional embedded pronunciation audio. MP3 files are decoded once
by the local `wordpet_mp3_to_wav` helper (minimp3) into 22.05 kHz mono WAV,
so the handheld only needs SDL2 audio and no MP3 decoder.

Usage:
    py -3 wordpet/tools/csv_to_wbp.py wordpet/banks/builtin.csv \
        --out wordpet/banks/builtin.wbp --name "内置词库" \
        --audio-dir D:/Projects/Android/word-atlas-android/public/atlas/audio \
        --audio-lang uk

CSV format (header optional):
    word,meaning[,audio]
    apple,苹果
    library,图书馆,uk/library.mp3
"""
from __future__ import annotations

import argparse
import csv
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile

from gen_cjk_font import FR_PRIVATE, FONT_PATH, glyph_pixels, load_font

MAGIC = b"WBP1"
VERSION = 2
HEADER_SIZE = 48
ENTRY_SIZE = 24
GLYPH_SIZE = 8
PIXELS_PER_GLYPH = 32 * 32
MAX_ENTRIES = 512


def read_csv(path: pathlib.Path) -> tuple[list[tuple[str, str, str]], str]:
    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        rows = [row for row in csv.reader(handle) if row]

    start = 0
    if rows:
        first = [cell.strip().lower() for cell in rows[0][:2]]
        if "word" in first or "单词" in first or "meaning" in first or "中文" in first:
            start = 1
    entries: list[tuple[str, str, str]] = []
    for row in rows[start:]:
        if len(row) < 2:
            continue
        word = row[0].strip()
        meaning = row[1].strip()
        audio = row[2].strip() if len(row) > 2 else ""
        if word and meaning:
            entries.append((word, meaning, audio))
    if not (4 <= len(entries) <= MAX_ENTRIES):
        raise ValueError("CSV must contain between 4 and %d word rows" % MAX_ENTRIES)
    return entries, path.stem


def chars_for_glyphs(name: str, entries: list[tuple[str, str, str]]) -> list[int]:
    chars: set[int] = set()
    for unit in name + "".join(meaning for _, meaning, _ in entries):
        cp = ord(unit)
        if 0x2000 <= cp <= 0xFFFF:
            chars.add(cp)
    return sorted(chars)


def find_mp3_tool(explicit: str | None) -> pathlib.Path | None:
    if explicit:
        path = pathlib.Path(explicit)
        return path if path.exists() else None
    root = pathlib.Path(__file__).resolve().parent.parent
    for candidate in (root / "build" / "Release" / "wordpet_mp3_to_wav.exe",
                      root / "build" / "wordpet_mp3_to_wav",
                      root / "build-arm64" / "wordpet_mp3_to_wav"):
        if candidate.exists():
            return candidate
    return None


def resolve_audio(word: str, explicit: str, csv_dir: pathlib.Path,
                  audio_dir: pathlib.Path | None, langs: list[str]) -> pathlib.Path | None:
    if explicit:
        path = pathlib.Path(explicit)
        if not path.is_absolute():
            base = audio_dir if audio_dir else csv_dir
            path = base / path
        return path if path.exists() else None
    if not audio_dir:
        return None
    for lang in langs:
        candidate = audio_dir / lang / (word.lower().replace(" ", "_") + ".mp3")
        if candidate.exists():
            return candidate
    return None


def decode_mp3(tool: pathlib.Path, mp3: pathlib.Path, temp_dir: pathlib.Path) -> bytes:
    wav = temp_dir / (mp3.stem + "_" + str(abs(hash(str(mp3)))) + ".wav")
    result = subprocess.run([str(tool), str(mp3), str(wav)],
                            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    if result.returncode != 0 or not wav.exists():
        raise RuntimeError("mp3 decode failed for %s: %s" %
                           (mp3, result.stderr.decode("utf-8", "replace").strip()))
    data = wav.read_bytes()
    wav.unlink(missing_ok=True)
    return data


def u32(value: int) -> bytes:
    return struct.pack("<I", value)


def build_plugin(name: str, entries: list[tuple[str, str, str]],
                 codepoints: list[int], audio_blobs: list[bytes]) -> bytes:
    strings = bytearray()
    name_bytes = name.encode("utf-8")
    strings.extend(name_bytes)

    entry_records: list[tuple[int, int, int, int, int, int]] = []
    audio_offset = 0
    for (word, meaning, _), audio in zip(entries, audio_blobs):
        word_bytes = word.encode("utf-8")
        meaning_bytes = meaning.encode("utf-8")
        word_off = len(strings)
        strings.extend(word_bytes)
        meaning_off = len(strings)
        strings.extend(meaning_bytes)
        entry_records.append((word_off, len(word_bytes), meaning_off,
                              len(meaning_bytes), audio_offset, len(audio)))
        audio_offset += len(audio)

    entries_off = HEADER_SIZE
    glyphs_off = entries_off + ENTRY_SIZE * len(entries)
    strings_off = glyphs_off + GLYPH_SIZE * len(codepoints)
    pixels_off = strings_off + len(strings)
    audio_off = pixels_off + PIXELS_PER_GLYPH * len(codepoints)
    total_size = audio_off + audio_offset

    out = bytearray(total_size)
    out[0:4] = MAGIC
    out[4:8] = u32(VERSION)
    out[8:12] = u32(len(entries))
    out[12:16] = u32(len(codepoints))
    out[16:20] = u32(0)
    out[20:24] = u32(len(name_bytes))
    out[24:28] = u32(entries_off)
    out[28:32] = u32(glyphs_off)
    out[32:36] = u32(strings_off)
    out[36:40] = u32(pixels_off)
    out[40:44] = u32(total_size)
    out[44:48] = u32(audio_off)

    for i, record in enumerate(entry_records):
        offset = entries_off + i * ENTRY_SIZE
        out[offset:offset + ENTRY_SIZE] = b"".join(u32(v) for v in record)

    for i, cp in enumerate(codepoints):
        offset = glyphs_off + i * GLYPH_SIZE
        out[offset:offset + GLYPH_SIZE] = u32(cp) + u32(i * PIXELS_PER_GLYPH)

    out[strings_off:strings_off + len(strings)] = strings
    audio_cursor = audio_off
    for audio in audio_blobs:
        if audio:
            out[audio_cursor:audio_cursor + len(audio)] = audio
        audio_cursor += len(audio)
    return bytes(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=pathlib.Path)
    parser.add_argument("--out", type=pathlib.Path, required=True)
    parser.add_argument("--name", default=None)
    parser.add_argument("--audio-dir", type=pathlib.Path, default=None)
    parser.add_argument("--audio-lang", default="uk")
    parser.add_argument("--mp3tool", default=None)
    args = parser.parse_args()

    entries, default_name = read_csv(args.csv)
    name = args.name or default_name
    codepoints = chars_for_glyphs(name, entries)

    tool = find_mp3_tool(args.mp3tool)
    langs = []
    for lang in [args.audio_lang, "uk", "us", "ex", "uk2", "us2"]:
        if lang and lang not in langs:
            langs.append(lang)

    audio_blobs: list[bytes] = []
    missing = 0
    with tempfile.TemporaryDirectory(prefix="wordpet_audio_") as temp:
        temp_dir = pathlib.Path(temp)
        for word, _, explicit in entries:
            mp3 = resolve_audio(word, explicit, args.csv.parent, args.audio_dir, langs)
            if not mp3:
                audio_blobs.append(b"")
                missing += 1
                continue
            if mp3.suffix.lower() in (".wav", ".wave"):
                audio_blobs.append(mp3.read_bytes())
                continue
            if not tool:
                raise RuntimeError(
                    "audio found but wordpet_mp3_to_wav is missing; build it first "
                    "or pass --mp3tool")
            audio_blobs.append(decode_mp3(tool, mp3, temp_dir))

    raw_glyphs: list[tuple[int, list[int]]] = []
    if codepoints:
        gdi, dc, font, old_font = load_font()
        try:
            for cp in codepoints:
                raw_glyphs.append((cp, glyph_pixels(gdi, dc, cp)))
        finally:
            gdi.SelectObject(dc, old_font)
            gdi.DeleteObject(font)
            gdi.DeleteDC(dc)
            gdi.RemoveFontResourceExW(str(FONT_PATH), FR_PRIVATE, None)

    peak = max(1, max((max(pixels) for _, pixels in raw_glyphs), default=0))
    normalized = [(cp, bytes(min(255, value * 255 // peak) for value in pixels))
                  for cp, pixels in raw_glyphs]

    plugin = bytearray(build_plugin(name, entries, codepoints, audio_blobs))
    pixels_off = struct.unpack_from("<I", plugin, 36)[0]
    for i, (_, pixels) in enumerate(normalized):
        out_offset = pixels_off + i * PIXELS_PER_GLYPH
        plugin[out_offset:out_offset + PIXELS_PER_GLYPH] = pixels

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(plugin)
    audio_count = sum(1 for audio in audio_blobs if audio)
    print("compiled %s: %d words, %d glyphs, %d/%d audio, %d bytes" %
          (args.out, len(entries), len(codepoints), audio_count,
           len(entries), len(plugin)))
    if missing:
        print("warning: %d entries have no pronunciation audio" % missing)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print("csv_to_wbp failed: %s" % exc, file=sys.stderr)
        raise SystemExit(1)
