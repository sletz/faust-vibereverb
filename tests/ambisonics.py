#!/usr/bin/env python3
"""The Ambisonic format, which VibeReverb does not have: against the theory of AmbiX, and against the stereo format.

  - the gains of `ambisonicGains`, and those of the direct sound of a source around the listener: the spherical harmonics,
    computed here by the recurrence of the Legendre functions (ACN order, SN3D norm);
  - the direct sound and the reflections: two cardioids made of the first four channels give what the XY pair of the stereo
    format hears;
  - the late field: a diffuse field gives the channels of the degree d a power of 1 / (2 d + 1), and no two channels are alike;
  - the whole program: fewer channels are those of a lower order, two are an XY pair, and the bypass is the raw input.

  python3 tests/ambisonics.py        (needs numpy; 5 minutes)
"""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from math import atan2, cos, factorial, hypot, log10, pi, radians, sin, sqrt
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PROBE = os.environ.get("FAUSTPROBE", "faustprobe")
RATE, ORDER = 48000, 4
WHOLE, PARTS, STEREO, STEREO_PARTS = "dsp/vibereverb_ambisonics.dsp", "tests/reverb_parts_ambisonics.dsp", "dsp/vibereverb.dsp", "tests/reverb_parts.dsp"
XY = {"Mic_array": 1, "Mic_spacing": 0, "Mic_angle": 90, "Mic_pattern": 0.5}
failed = 0


def check(what, value, limit, unit=""):
    global failed
    good = value < limit
    failed += not good
    print(f"{'ok  ' if good else 'FAIL'} {what}: {value:.3g}{unit} (limit {limit:g}{unit})", flush=True)


def legendre(l, m, x):   # without the sign of Condon and Shortley
    low = 1.0
    for i in range(1, m + 1):
        low *= (2 * i - 1) * sqrt(1 - x * x)
    if l == m:
        return low
    high = x * (2 * m + 1) * low
    for n in range(m + 2, l + 1):
        low, high = high, ((2 * n - 1) * x * high - (n + m - 1) * low) / (n - m)
    return high


def ambix(azimuth, elevation):
    return np.array([sqrt((2 if m else 1) * factorial(l - abs(m)) / factorial(l + abs(m))) * legendre(l, abs(m), sin(elevation))
                     * (cos(m * azimuth) if m >= 0 else sin(-m * azimuth)) for l in range(ORDER + 1) for m in range(-l, l + 1)])


def level(a, b):   # of the difference of two sounds, dB
    return 10 * log10(((a - b) ** 2).sum() / (b ** 2).sum() + 1e-40)


def render(tmp, name, dsp, controls):
    out = os.path.join(tmp, name + ".npy")
    r = subprocess.run([PROBE, "--double", "-I", "dsp", "--sr", str(RATE), "-n", str(3 * RATE), "--in", "white:1", "--quiet", "--out", out,
                        *(a for k, v in {"Spatialization": 100, **controls}.items() for a in ("--set", f"{k}={v}")), dsp], capture_output=True, text=True, cwd=ROOT)
    if r.returncode:
        sys.exit(f"{name}: {r.stderr[:2000]}")
    return np.load(out)[3 * RATE // 2:]


for a, e in ((0.3, 0.2), (2.5, -1.1), (-1.7, 0.9)):
    direction = f"{cos(a) * cos(e)!r}, {sin(a) * cos(e)!r}, {sin(e)!r}"
    r = subprocess.run([PROBE, "--double", "-n", "1", "--in", "zero", "-I", "dsp", "--eval", f"ambisonicGains({ORDER}, {direction})", "dsp/roomreverb.lib"], capture_output=True, text=True, cwd=ROOT)
    if r.returncode:
        sys.exit(r.stderr[:2000])
    row = next(l for l in r.stdout.splitlines() if l.startswith("0,"))
    check(f"ambisonicGains, azimuth {a}, elevation {e}, worst channel", abs(np.array([float(v) for v in row.split(",")[1:]]) - ambix(a, e)).max(), 1e-12)

rooms = {"usual": {}, "turned": {"Listener_angle": 35, "Source_X": 6, "Source_height": 4, "Source_directivity": 60, "Source_angle": -20},
         "basilica": {"Room_shape": 2, "Room_length": 50, "Room_width": 30}, "near": {"Source_X": 10.7, "Source_Y": 17, "Mono_source": 1, "Listener_angle": -120}}
places = {"front left, above": (6, 6, 9, 0), "behind": (14, 25, 1.2, 0), "right, listener turned": (16, 15, 3, 50), "overhead": (10, 18, 8, 0)}   # x, y, height, angle
no_late = {"Late": -70, "Diffuse": -70}
jobs = {}
for n, s in rooms.items():
    jobs["room " + n] = (PARTS, s)
    jobs["pair " + n] = (STEREO_PARTS, {**s, **XY})
for n, (x, y, z, angle) in places.items():
    jobs["place " + n] = (PARTS, {"Mono_source": 1, "Source_X": x, "Source_Y": y, "Source_height": z, "Listener_X": 10, "Listener_Y": 18, "Listener_height": 1.2, "Listener_angle": angle})
for n, s in {"whole": {}, **{f"{c} channels": {"Output_channels": c} for c in (24, 16, 9, 6, 4)}, "2 channels": {**no_late, "Output_channels": 2},
             "raw": {"Dry_signal": 1, "Wet": -70}, "bypass": {"Bypass": 1}}.items():
    jobs[n] = (WHOLE, s)
jobs["pair"] = (STEREO, {**no_late, **XY})
with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(3) as pool:   # a program takes 1 to 3 GB to compile
    sound = dict(zip(jobs, pool.map(lambda n: render(tmp, n.replace(" ", "_"), *jobs[n]), jobs)))

C = (ORDER + 1) ** 2
for n in rooms:
    a, b = sound["room " + n], sound["pair " + n]
    for part, name in enumerate(("direct sound", "reflections")):
        w, y, _, x = a[:, part * C:part * C + 4].T
        made = np.stack([0.5 * w + sqrt(0.125) * (x + y), 0.5 * w + sqrt(0.125) * (x - y)], 1)
        check(f"room {n}, {name}, XY pair against the stereo format", level(made, b[:, 2 * part:2 * part + 2]), -200, " dB")
    late = a[:, 2 * C:]
    power = (late ** 2).mean(0)
    check(f"room {n}, late field, power of each degree against 1 / (2 d + 1)",
          max(abs(10 * log10(power[l * l:(l + 1) ** 2].mean() / power[0] * (2 * l + 1))) for l in range(ORDER + 1)), 0.5, " dB")
    check(f"room {n}, late field, highest correlation of two channels", abs(np.corrcoef(late.T) - np.eye(C)).max(), 0.12)
    heard = 10 * log10(((0.5 * late[:, 0] + 0.5 * late[:, 3]) ** 2).mean() / (b[:, 4:6] ** 2).mean())
    check(f"room {n}, late field, level of a cardioid against the stereo format", abs(heard), 0.5, " dB")
for n, (x, y, z, angle) in places.items():
    a, turn = sound["place " + n][:, :C], radians(angle)
    dx, dy, dz = x - 10, y - 18, z - 1.2
    ahead, left = dx * sin(turn) - dy * cos(turn), -dx * cos(turn) - dy * sin(turn)
    check(f"source {n}, gain of the direct sound, worst channel", abs((a * a[:, :1]).sum(0) / (a[:, 0] ** 2).sum() - ambix(atan2(left, ahead), atan2(dz, hypot(dx, dy)))).max(), 1e-10)
whole = sound["whole"]
check("channels missing", C - whole.shape[1], 1)
for c, kept in ((24, 16), (16, 16), (9, 9), (6, 4), (4, 4)):
    a = sound[f"{c} channels"]
    check(f"{c} channels, the first {kept} against the whole", level(a[:, :kept], whole[:, :kept]), -200, " dB")
    check(f"{c} channels, peak of the others", abs(a[:, kept:]).max(), 1e-12)
check("2 channels against the XY pair", level(sound["2 channels"][:, :2], sound["pair"]), -200, " dB")
check("2 channels, peak of the others", abs(sound["2 channels"][:, 2:]).max(), 1e-12)
check("bypass against the raw input", level(sound["bypass"], sound["raw"]), -200, " dB")
print(f"Ambisonics: {failed} failed")
sys.exit(bool(failed))
