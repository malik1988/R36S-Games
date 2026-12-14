"""Pre-generate the poker UI sound effects as 16-bit mono PCM.

No third-party packages required (pure stdlib). Run from anywhere:
    py -3 poker/tools/gen_sfx.py

Writes src/sfx_data.h with one clip per sound index used by audioPlay():
    1 card flick   2 win    3 lose   4 error  5 tick
    6 hint         7 bomb   8 deal   9 fanfare (landlord / trump call)
"""
from __future__ import annotations

import math
import pathlib
import random

SR = 22050
ROOT = pathlib.Path(__file__).resolve().parent.parent
GENERATED = ROOT / "src" / "sfx_data.h"
RNG = random.Random(20261213)


def silence(dur: float) -> list[float]:
    return [0.0] * int(SR * dur)


def mix_into(dst: list[float], clip: list[float], at: float) -> None:
    start = int(SR * at)
    for i, v in enumerate(clip):
        j = start + i
        if 0 <= j < len(dst):
            dst[j] += v


def card_flick(dur: float = 0.05, amp: float = 1.0, body: float = 170.0) -> list[float]:
    """Short snap: high-passed noise burst with a small wooden thump."""
    n = int(SR * dur)
    buf = [RNG.uniform(-1.0, 1.0) for _ in range(n)]
    attack = max(1, int(SR * 0.002))
    out = [0.0] * n
    lp = 0.0
    for i in range(n):
        t = i / SR
        e = min(1.0, i / attack) * math.exp(-t * 110.0)
        buf[i] *= e
        lp += 0.18 * (buf[i] - lp)
        out[i] = (buf[i] - lp) * 2.2 * amp
    for i in range(min(n, int(SR * 0.02))):
        t = i / SR
        out[i] += body * 0.012 * amp * math.sin(2 * math.pi * body * t) * math.exp(-t * 180.0)
    return out


def deal_cards(dur: float = 0.55) -> list[float]:
    """Riffle: a run of flicks with falling emphasis."""
    buf = silence(dur)
    count = 9
    for k in range(count):
        at = 0.02 + k * (dur - 0.09) / count
        amp = 0.95 - 0.5 * k / count
        mix_into(buf, card_flick(0.04, amp), at)
    return buf


def tick(dur: float = 0.05) -> list[float]:
    n = int(SR * dur)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        e = min(1.0, i / max(1, int(SR * 0.001))) * math.exp(-t * 60.0)
        out[i] = 0.4 * e * math.sin(2 * math.pi * 1250.0 * t)
    return out


def hint(dur: float = 0.28) -> list[float]:
    n = int(SR * dur)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        e = min(1.0, i / max(1, int(SR * 0.003))) * math.exp(-t * 14.0)
        s = math.sin(2 * math.pi * 1320.0 * t)
        s += 0.3 * math.sin(2 * math.pi * 2640.0 * t)
        out[i] = 0.34 * e * s
    return out


def error(dur: float = 0.22) -> list[float]:
    n = int(SR * dur)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        e = min(1.0, i / max(1, int(SR * 0.004))) * math.exp(-t * 12.0)
        f = 170.0 - 80.0 * (t / dur)
        phase = 2 * math.pi * (f * t - 40.0 * t * t / dur)
        s = math.sin(phase) + 0.35 * math.sin(2 * phase) + 0.18 * RNG.uniform(-1, 1)
        out[i] = 0.4 * e * s
    return out


def bomb(dur: float = 0.62) -> list[float]:
    n = int(SR * dur)
    out = [0.0] * n
    brown = 0.0
    for i in range(n):
        t = i / SR
        white = RNG.uniform(-1.0, 1.0)
        brown = (brown + 0.03 * white) * 0.994
        crack = white * math.exp(-t * 150.0)
        rumble = brown * 9.0 * math.exp(-t * 7.0)
        boom = 0.55 * math.sin(2 * math.pi * (58.0 - 20.0 * t / dur) * t) * math.exp(-t * 8.0)
        out[i] = 1.15 * (crack * 0.8 + rumble * 0.45 + boom)
    return out


def note(freq: float, dur: float, amp: float, bright: float = 0.3) -> list[float]:
    n = int(SR * dur)
    out = [0.0] * n
    attack = max(1, int(SR * 0.004))
    for i in range(n):
        t = i / SR
        e = min(1.0, i / attack) * math.exp(-t * 5.5)
        s = math.sin(2 * math.pi * freq * t)
        s += bright * math.sin(4 * math.pi * freq * t)
        s += bright * 0.4 * math.sin(6 * math.pi * freq * t)
        out[i] = amp * e * s / 1.7
    return out


def win(dur: float = 0.95) -> list[float]:
    buf = silence(dur)
    seq = [(523.25, 0.0), (659.25, 0.13), (783.99, 0.26), (1046.50, 0.39)]
    for freq, at in seq:
        mix_into(buf, note(freq, 0.24, 0.42), at)
    chord = silence(0.42)
    for freq in (523.25, 659.25, 783.99, 1046.50):
        mix_into(chord, note(freq, 0.42, 0.34, 0.2), 0.0)
    mix_into(buf, chord, 0.53)
    return buf


def lose(dur: float = 0.85) -> list[float]:
    buf = silence(dur)
    seq = [(329.63, 0.0), (261.63, 0.18), (220.0, 0.36), (174.61, 0.54)]
    for freq, at in seq:
        mix_into(buf, note(freq, 0.26, 0.4, 0.18), at)
    return buf


def fanfare(dur: float = 0.62) -> list[float]:
    buf = silence(dur)
    seq = [(392.0, 0.0), (523.25, 0.1), (659.25, 0.2)]
    for freq, at in seq:
        mix_into(buf, note(freq, 0.14, 0.4, 0.35), at)
    chord = silence(0.34)
    for freq in (523.25, 659.25, 783.99):
        mix_into(chord, note(freq, 0.34, 0.3, 0.3), 0.0)
    mix_into(buf, chord, 0.28)
    return buf


def to_pcm(buf: list[float], peak_target: float = 24000.0) -> list[int]:
    peak = max(abs(v) for v in buf) or 1.0
    k = peak_target / peak
    out = []
    for v in buf:
        x = int(round(v * k))
        if x > 32767:
            x = 32767
        if x < -32767:
            x = -32767
        out.append(x)
    return out


def main() -> int:
    clips = [
        (1, "card", to_pcm(card_flick(), 21000.0)),
        (2, "win", to_pcm(win(), 22000.0)),
        (3, "lose", to_pcm(lose(), 22000.0)),
        (4, "error", to_pcm(error(), 17000.0)),
        (5, "tick", to_pcm(tick(), 13000.0)),
        (6, "hint", to_pcm(hint(), 13000.0)),
        (7, "bomb", to_pcm(bomb(), 27000.0)),
        (8, "deal", to_pcm(deal_cards(), 21000.0)),
        (9, "fanfare", to_pcm(fanfare(), 21000.0)),
    ]

    lines = [
        "#ifndef POKER_SFX_DATA_H",
        "#define POKER_SFX_DATA_H",
        "",
        "/* Pre-generated 16-bit mono PCM at 22050 Hz (tools/gen_sfx.py).",
        "   Index matches audioPlay() kind: 1 card, 2 win, 3 lose, 4 error,",
        "   5 tick, 6 hint, 7 bomb, 8 deal, 9 fanfare. Index 0 is unused. */",
        "",
        "struct SfxClip {",
        "    const short *data;",
        "    int samples;",
        "};",
        "",
    ]
    for idx, name, data in clips:
        lines.append("static const short kSfx%d[] = {" % idx)
        for i in range(0, len(data), 12):
            chunk = ", ".join(str(v) for v in data[i:i + 12])
            lines.append("    " + chunk + ",")
        lines.append("};")
        lines.append("")
    lines.append("#define SFX_COUNT 9")
    lines.append("")
    lines.append("static const SfxClip kSfxClips[SFX_COUNT + 1] = {")
    lines.append("    {0, 0},")
    for idx, name, data in clips:
        lines.append("    {kSfx%d, %d}," % (idx, len(data)))
    lines.append("};")
    lines.append("")
    lines.append("#endif")
    lines.append("")

    GENERATED.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    total = sum(len(data) for _, _, data in clips)
    print("Generated %d clips, %d samples (%.2f s) into %s"
          % (len(clips), total, total / SR, GENERATED))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
