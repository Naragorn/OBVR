#!/usr/bin/env python3
"""Makes assets/sounds/shutter.wav, the camera's snap on the Mirror tab
(docs/mirror-spec.md 16; played by game::PlayPluginWave when a photo is
taken).

Synthesised, so there is no recording and no licence to carry: a mechanical
shutter's two clicks 70 ms apart ("ka-chick") - each a burst of band-limited
noise that dies away within milliseconds, a low thump under the first, a short
metallic ring on the second. The same bytes every run (a fixed-seed generator,
no library but the standard one), 16-bit mono 48 kHz like slap.wav.

    python3 tools/make-shutter-sound.py            writes the file
    python3 tools/make-shutter-sound.py --check    fails if the file differs
                                                   (on the machine it was made on:
                                                   another C library may round a
                                                   sample differently)
"""

import math
import struct
import sys
from pathlib import Path

RATE = 48000
SECONDS = 0.16
PEAK = 0.8          # of full scale, a little under the slap's 0.95: a quiet click
FADE_SECONDS = 0.02

OUT = Path(__file__).resolve().parent.parent / "assets" / "sounds" / "shutter.wav"


def noise(count, seed):
    """White noise in -1..1 from a linear congruential generator (Numerical Recipes' constants)."""
    out = []
    state = seed
    for _ in range(count):
        state = (1664525 * state + 1013904223) & 0xFFFFFFFF
        out.append(state / 2147483648.0 - 1.0)
    return out


def band(samples, low_hz, high_hz):
    """One-pole high-pass at low_hz, then one-pole low-pass at high_hz."""
    out = []
    a_high = math.exp(-2.0 * math.pi * low_hz / RATE)
    a_low = math.exp(-2.0 * math.pi * high_hz / RATE)
    last_in = 0.0
    high = 0.0
    low = 0.0
    for x in samples:
        high = a_high * (high + x - last_in)
        last_in = x
        low = (1.0 - a_low) * high + a_low * low
        out.append(low)
    return out


def click(mix, at_seconds, seed, low_hz, high_hz, decay_seconds, level):
    """A noise burst from at_seconds on, dying away by exp(-t / decay), added to mix."""
    start = int(at_seconds * RATE)
    count = min(len(mix) - start, int(8.0 * decay_seconds * RATE))
    burst = band(noise(count, seed), low_hz, high_hz)
    for i in range(count):
        t = i / RATE
        attack = min(1.0, t / 0.0004)  # 0.4 ms in: no step at the first sample
        mix[start + i] += level * attack * math.exp(-t / decay_seconds) * burst[i]


def tone(mix, at_seconds, hz, decay_seconds, level):
    """A damped sine from at_seconds on, added to mix."""
    start = int(at_seconds * RATE)
    count = min(len(mix) - start, int(8.0 * decay_seconds * RATE))
    for i in range(count):
        t = i / RATE
        mix[start + i] += level * math.exp(-t / decay_seconds) * math.sin(2.0 * math.pi * hz * t)


def make():
    mix = [0.0] * int(SECONDS * RATE)
    # The first click: the mirror going up - duller, with a thump.
    click(mix, 0.005, 20261202, 900.0, 4500.0, 0.006, 0.8)
    tone(mix, 0.005, 170.0, 0.014, 0.35)
    # The second: the shutter closing - brighter, louder, with a ring.
    click(mix, 0.075, 16032006, 1800.0, 9000.0, 0.008, 1.0)
    tone(mix, 0.075, 3200.0, 0.010, 0.18)
    tone(mix, 0.075, 5100.0, 0.007, 0.12)
    fade = int(FADE_SECONDS * RATE)
    for i in range(fade):
        mix[len(mix) - 1 - i] *= i / fade
    top = max(abs(x) for x in mix)
    data = b"".join(struct.pack("<h", int(round(x / top * PEAK * 32767.0))) for x in mix)
    header = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " + struct.pack(
        "<IHHIIHH", 16, 1, 1, RATE, RATE * 2, 2, 16) + b"data" + struct.pack("<I", len(data))
    return header + data


def main():
    wave = make()
    if "--check" in sys.argv[1:]:
        if not OUT.is_file() or OUT.read_bytes() != wave:
            print(f"{OUT} is not what this script makes - run it without --check", file=sys.stderr)
            return 1
        print(f"{OUT.name}: as made ({len(wave)} bytes)")
        return 0
    OUT.write_bytes(wave)
    print(f"wrote {OUT} ({len(wave)} bytes, {SECONDS:.2f} s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
