"""Convert the SAPI-generated phrase WAVs into an embedded PCM header.

Input : poker/tmp/voice/voice_00.wav .. voice_38.wav (gen_voice.exe output)
Output: poker/src/voice_data.h  (kVoiceClips, order = VoiceId enum in audio.h)
"""
from __future__ import annotations

import math
import pathlib
import wave

SR = 22050
ROOT = pathlib.Path(__file__).resolve().parent.parent
VOICE_DIR = ROOT / "tmp" / "voice"
GENERATED = ROOT / "src" / "voice_data.h"

NAMES = [
    "不要", "不叫", "一分", "两分", "三分", "叫地主",
    "一个3", "一个4", "一个5", "一个6", "一个7", "一个8", "一个9",
    "一个10", "一个J", "一个Q", "一个K", "一个A", "一个2",
    "小王", "大王",
    "对3", "对4", "对5", "对6", "对7", "对8", "对9",
    "对10", "对J", "对Q", "对K", "对A", "对2",
    "顺子", "连对", "飞机", "炸弹", "王炸",
]


def load_wav(path: pathlib.Path) -> list[int]:
    with wave.open(str(path), "rb") as w:
        nch = w.getnchannels()
        width = w.getsampwidth()
        fr = w.getframerate()
        frames = w.readframes(w.getnframes())
    if width != 2:
        raise RuntimeError("%s: expected 16-bit samples" % path.name)
    samples = [int.from_bytes(frames[i:i + 2], "little", signed=True)
               for i in range(0, len(frames), 2)]
    if nch == 2:
        samples = [(samples[i] + samples[i + 1]) // 2
                   for i in range(0, len(samples) - 1, 2)]
    if fr != SR:
        count = int(len(samples) * SR / fr)
        out = []
        for i in range(count):
            pos = i * fr / SR
            i0 = int(pos)
            frac = pos - i0
            a = samples[i0]
            b = samples[i0 + 1] if i0 + 1 < len(samples) else a
            out.append(int(round(a + (b - a) * frac)))
        samples = out
    return samples


def trim_pad(samples: list[int], thresh: int = 350, pad: float = 0.02) -> list[int]:
    first = 0
    while first < len(samples) and abs(samples[first]) < thresh:
        first += 1
    last = len(samples) - 1
    while last > first and abs(samples[last]) < thresh:
        last -= 1
    if first >= last:
        return samples
    core = samples[max(0, first - int(SR * 0.01)):last + int(SR * 0.01) + 1]
    pad_n = int(SR * pad)
    return [0] * pad_n + core + [0] * pad_n


def convert(path: pathlib.Path, peak_target: float = 21000.0) -> list[int]:
    samples = load_wav(path)
    samples = trim_pad(samples)
    peak = max(abs(v) for v in samples) or 1
    k = peak_target / peak
    out = []
    for v in samples:
        x = int(round(v * k))
        if x > 32767:
            x = 32767
        if x < -32767:
            x = -32767
        out.append(x)
    return out


def main() -> int:
    clips = []
    for idx in range(len(NAMES)):
        path = VOICE_DIR / ("voice_%02d.wav" % idx)
        if not path.exists():
            raise RuntimeError("missing %s - run gen_voice.exe first" % path)
        clips.append(convert(path))

    lines = [
        "#ifndef POKER_VOICE_DATA_H",
        "#define POKER_VOICE_DATA_H",
        "",
        "/* SAPI TTS phrases converted to 16-bit mono PCM at 22050 Hz",
        "   (tools/gen_voice.exe + tools/gen_voice.py). Order must match",
        "   the VoiceId enum in src/audio.h. Clips: %s */" % " ".join(NAMES),
        "",
    ]
    total = 0
    for idx, data in enumerate(clips):
        total += len(data)
        lines.append("static const short kVoice%d[] = {" % idx)
        for i in range(0, len(data), 12):
            chunk = ", ".join(str(v) for v in data[i:i + 12])
            lines.append("    " + chunk + ",")
        lines.append("};")
        lines.append("")
    lines.append("#define VOICE_COUNT %d" % len(clips))
    lines.append("")
    lines.append("/* SfxClip comes from sfx_data.h; include that header first. */")
    lines.append("static const SfxClip kVoiceClips[VOICE_COUNT] = {")
    for idx, data in enumerate(clips):
        lines.append("    {kVoice%d, %d}," % (idx, len(data)))
    lines.append("};")
    lines.append("")
    lines.append("#endif")
    lines.append("")

    GENERATED.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print("Generated %d clips, %d samples (%.2f s) into %s"
          % (len(clips), total, total / SR, GENERATED))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
