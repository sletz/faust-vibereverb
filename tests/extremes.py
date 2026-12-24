#!/usr/bin/env python3
"""The whole program on white noise, each control at its two bounds, then all of them but the equalizers together at random
bounds: the output stays finite, and bounded when one control moves. (The suite "extremes" of faustcheck gives a silent
input, which says little of an effect.) ONLY=random does the second part alone.

  python3 tests/extremes.py [PROGRAM.dsp] [sample rate]
"""
import csv, json, math, os, random, subprocess, sys, tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PROBE = os.environ.get("FAUSTPROBE", "faustprobe")
dsp = os.path.join(ROOT, "dsp", sys.argv[1] if len(sys.argv) > 1 else "vibereverb.dsp")
rate = sys.argv[2] if len(sys.argv) > 2 else "48000"
run = lambda *a: subprocess.run([PROBE, "--double", "-I", os.path.join(ROOT, "dsp"), *a, dsp], capture_output=True, text=True)

ONLY = os.environ.get("ONLY")   # "random": those alone
listed = [l.split() for l in run("--list-params").stdout.splitlines() if l.startswith("/")]
controls = [(l[0], float(l[2]), float(l[3]), float(l[4])) for l in listed if l[1] != "bargraph" and len(l) >= 5]
usual = [c[1] for c in controls]
points, names = [usual], ["usual values"]
for i, (path, _, low, high) in enumerate(controls if ONLY != "random" else []):
    for bound in {low, high} - {usual[i]}:
        points.append(usual[:i] + [bound] + usual[i + 1:]); names.append(f"{path} = {bound:g}")
draw = random.Random(1)
for k in range(60):
    # the bands of the equalizers stay off: twelve of them at +24 dB in a row are loud, not wrong
    points.append([c[1] if "_EQ_" in c[0] else draw.choice(c[2:]) for c in controls]); names.append(f"random bounds {k}")
with tempfile.TemporaryDirectory() as tmp:
    file = os.path.join(tmp, "points.csv")
    with open(file, "w") as f:
        csv.writer(f, lineterminator="\n").writerows([[c[0] for c in controls], *points])
    r = run("--in", "white:1", "--sr", rate, "-n", str(int(rate)), "--block", "512", "--non-finite", "report", "--points", file, "--reduce", "peak", "--format", "json")
if r.returncode and not r.stdout.startswith("{"):
    sys.exit(r.stderr[:2000])
runs = json.loads(r.stdout)["runs"]
assert len(runs) == len(points)
bad, highest = [], (0, "")
for name, out in zip(names, runs):
    peak = max(map(float, out["peak"])) if out["peak"] and not out.get("non_finite") else float("nan")
    # All at random bounds, the filters fitted to twelve bands at opposite extremes may have an enormous gain, here as in
    # VibeReverb (README, "Known limits"): there the output only has to stay finite.
    if not peak < (math.inf if name.startswith("random") else 200):
        bad.append(f"{name}: {peak:g}")
    highest = max(highest, (peak, name))
print("\n".join(bad))
print(f"{os.path.basename(dsp)} at {rate} Hz: {len(controls)} controls, {len(points)} settings on white noise, {len(bad)} failed; highest peak {highest[0]:.3g} ({highest[1]})")
sys.exit(bool(bad))
