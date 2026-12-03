#!/usr/bin/env python3
"""Makes the camera's sounds on the Mirror tab (docs/mirror-spec.md 20):
assets/sounds/shutter.wav, the snap when a photo is taken, and
assets/sounds/timer-tick.wav, the self-timer's tick once a second; both played
by game::PlayPluginWave.

Synthesised, so there is no recording and no licence to carry. The snap is a
phone camera's mechanical shutter, "ch-chk": two clicks 62 ms apart - the
shutter opening, then closing, a little brighter and louder. Each click is a
struck small metal part: a set of damped resonances (modal synthesis, 1.6 to
9.6 kHz, dying in 3.5 to 17 ms) set ringing by a 1.5 ms burst of noise, with a
short low knock under it for body (a damped 160-230 Hz sine). Between the two,
a faint whirr of the mechanism (band-limited noise). Two early reflections a
few milliseconds late give it a small case to sound in; a gentle low-pass at
11 kHz keeps it from sounding digital. The tick is one such click, smaller,
higher and quieter.

Loudness is matched to slap.wav, OBVR's other sound: the loudest 50 ms of the
snap aimed at 0.55 of the slap's and held at 0.16 against 0.32 RMS by the
peak's limit, 0.9 of full scale (the first snap of 2026-12-02 was 0.11), the
tick at 0.25 of it (0.08). Both end within 0.12 s and 0.04 s.

The same bytes every run (fixed seeds, the standard library only), 16-bit mono
48 kHz like slap.wav.

    python3 tools/make-shutter-sound.py            writes both files
    python3 tools/make-shutter-sound.py --check    fails if a file differs
                                                   (on the machine it was made on:
                                                   another C library may round a
                                                   sample differently)
"""

import math
import struct
import sys
from pathlib import Path

RATE = 48000
SOUNDS = Path(__file__).resolve().parent.parent / "assets" / "sounds"
SLAP_RMS = 0.32       # slap.wav's loudest 50 ms (measured 2026-12-03: 0.321)
PEAK_LIMIT = 0.9


def noise(count, seed):
    """White noise in -1..1 from a linear congruential generator (Numerical Recipes' constants)."""
    out = []
    state = seed
    for _ in range(count):
        state = (1664525 * state + 1013904223) & 0xFFFFFFFF
        out.append(state / 2147483648.0 - 1.0)
    return out


def high_pass(samples, hz):
    a = math.exp(-2.0 * math.pi * hz / RATE)
    out, last_in, y = [], 0.0, 0.0
    for x in samples:
        y = a * (y + x - last_in)
        last_in = x
        out.append(y)
    return out


def low_pass(samples, hz):
    a = math.exp(-2.0 * math.pi * hz / RATE)
    out, y = [], 0.0
    for x in samples:
        y = (1.0 - a) * x + a * y
        out.append(y)
    return out


def resonator(excitation, hz, decay_seconds):
    """A two-pole resonance at hz whose ring dies by exp(-t / decay), driven by excitation."""
    r = math.exp(-1.0 / (decay_seconds * RATE))
    c = 2.0 * r * math.cos(2.0 * math.pi * hz / RATE)
    out, y1, y2 = [], 0.0, 0.0
    for x in excitation:
        y = x + c * y1 - r * r * y2
        y2, y1 = y1, y
        out.append(y)
    return out


def add(mix, at_seconds, samples, level):
    start = int(at_seconds * RATE)
    for i, x in enumerate(samples):
        if start + i < len(mix):
            mix[start + i] += level * x


def click(mix, at_seconds, seed, modes, knock_hz, knock_level, level):
    """A struck small metal part: `modes` (hz, decay seconds, weight) rung by a 1.5 ms noise burst, a knock under it."""
    length = int(0.04 * RATE)
    burst_length = int(0.0015 * RATE)
    burst = high_pass(noise(burst_length, seed), 1500.0)
    burst = [x * 0.5 * (1.0 - math.cos(math.pi * i / burst_length)) for i, x in enumerate(burst)]  # no step
    excitation = burst + [0.0] * (length - burst_length)
    out = [0.0] * length
    for hz, decay, weight in modes:
        ring = resonator(excitation, hz, decay)
        top = max(abs(x) for x in ring) or 1.0
        for i in range(length):
            out[i] += weight * ring[i] / top
    for i in range(burst_length):
        out[i] += 0.2 * burst[i]  # the strike's own crack
    for i in range(length):
        t = i / RATE
        attack = min(1.0, t / 0.001)
        out[i] += knock_level * attack * math.exp(-t / 0.016) * math.sin(2.0 * math.pi * knock_hz * t)
    add(mix, at_seconds, out, level)


def whirr(mix, from_seconds, to_seconds, seed, level):
    """The mechanism between the clicks: band-limited noise under a raised cosine."""
    count = int((to_seconds - from_seconds) * RATE)
    band = low_pass(high_pass(noise(count, seed), 500.0), 2500.0)
    shaped = [x * 0.5 * (1.0 - math.cos(2.0 * math.pi * i / count)) for i, x in enumerate(band)]
    add(mix, from_seconds, shaped, level)


def loudest_rms(samples, seconds=0.05):
    window = int(seconds * RATE)
    return max(
        math.sqrt(sum(x * x for x in samples[i:i + window]) / window)
        for i in range(0, max(1, len(samples) - window), window // 8)
    )


def finish(mix, target_rms, fade_seconds):
    """Reflections, the low-pass, a fade out, scaled to target_rms over its loudest 50 ms; 16-bit WAV bytes."""
    wet = list(mix)
    for delay, gain in ((0.007, 0.16), (0.013, 0.08)):
        add(wet, delay, mix, gain)
    wet = low_pass(wet, 11000.0)
    fade = int(fade_seconds * RATE)
    for i in range(fade):
        wet[len(wet) - 1 - i] *= i / fade
    scale = target_rms / loudest_rms(wet)
    peak = max(abs(x) for x in wet) * scale
    if peak > PEAK_LIMIT:
        scale *= PEAK_LIMIT / peak
    data = b"".join(struct.pack("<h", max(-32767, min(32767, int(round(x * scale * 32767.0))))) for x in wet)
    header = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " + struct.pack(
        "<IHHIIHH", 16, 1, 1, RATE, RATE * 2, 2, 16) + b"data" + struct.pack("<I", len(data))
    return header + data


def make_shutter():
    mix = [0.0] * int(0.17 * RATE)
    # The shutter opening: darker, a little softer.
    click(mix, 0.004, 20261203, [(1650.0, 0.014, 0.7), (2850.0, 0.010, 1.0), (4300.0, 0.007, 0.7),
                                 (6150.0, 0.005, 0.45), (8300.0, 0.0035, 0.25)], 160.0, 0.55, 0.6)
    whirr(mix, 0.010, 0.064, 31415926, 0.08)
    # The shutter closing: brighter, louder, the case's knock firmer.
    click(mix, 0.066, 16032006, [(2050.0, 0.017, 0.8), (3350.0, 0.011, 1.0), (4950.0, 0.008, 0.8),
                                 (7050.0, 0.0055, 0.5), (9600.0, 0.004, 0.3)], 230.0, 0.7, 1.0)
    return finish(mix, 0.55 * SLAP_RMS, 0.025)


def make_tick():
    mix = [0.0] * int(0.06 * RATE)
    click(mix, 0.002, 27182818, [(3100.0, 0.005, 1.0), (4800.0, 0.0035, 0.6), (1900.0, 0.006, 0.4)],
          420.0, 0.3, 1.0)
    return finish(mix, 0.25 * SLAP_RMS, 0.015)


FILES = (("shutter.wav", make_shutter), ("timer-tick.wav", make_tick))


def main():
    check = "--check" in sys.argv[1:]
    failed = 0
    for name, make in FILES:
        wave = make()
        out = SOUNDS / name
        seconds = (len(wave) - 44) / 2 / RATE
        if check:
            if not out.is_file() or out.read_bytes() != wave:
                print(f"{out} is not what this script makes - run it without --check", file=sys.stderr)
                failed = 1
            else:
                print(f"{name}: as made ({len(wave)} bytes)")
            continue
        out.write_bytes(wave)
        print(f"wrote {out} ({len(wave)} bytes, {seconds:.3f} s)")
    return failed


if __name__ == "__main__":
    sys.exit(main())
