#!/usr/bin/env python3
"""Makes the self-timer's tick on the Mirror tab (docs/mirror-spec.md 20):
assets/sounds/timer-tick.wav, once a second while the timer counts, played by
game::PlayPluginWave. The snap, assets/sounds/shutter.wav, was made here too
until 2026-12-03 (Nadi: it "muss mehr nach schnappschuss klingen"); it is now a
real shutter recorded under CC0, see assets/sounds/README.txt.

Synthesised, so there is no recording and no licence to carry: a struck small
metal part - a set of damped resonances (modal synthesis) set ringing by a
1.5 ms burst of noise, with a short low knock under it for body. Two early
reflections a few milliseconds late give it a small case to sound in; a gentle
low-pass at 11 kHz keeps it from sounding digital.

Loudness is matched to slap.wav, OBVR's other sound: the loudest 50 ms of the
tick at 0.25 of the slap's (0.08). It ends within 0.04 s.

The same bytes every run (fixed seeds, the standard library only), 16-bit mono
48 kHz like slap.wav.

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


def make_tick():
    mix = [0.0] * int(0.06 * RATE)
    click(mix, 0.002, 27182818, [(3100.0, 0.005, 1.0), (4800.0, 0.0035, 0.6), (1900.0, 0.006, 0.4)],
          420.0, 0.3, 1.0)
    return finish(mix, 0.25 * SLAP_RMS, 0.015)


FILES = (("timer-tick.wav", make_tick),)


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
