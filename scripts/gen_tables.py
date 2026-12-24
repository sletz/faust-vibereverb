#!/usr/bin/env python3
"""Write dsp/roomtables.lib: the numbers that VibeReverb computes once, and that Faust cannot compute in its signals.

- the taps of the early diffuse field, drawn as EarlyDiffuse::Prepare draws them;
- the lengths of the delay lines (Fdn::SetOrder), distinct prime numbers of samples at the usual sample rates.

Usage: python3 scripts/gen_tables.py > dsp/roomtables.lib
"""
state = 0x9E3779B9


def draw():
    global state
    state = (state * 1664525 + 1013904223) & 0xFFFFFFFF
    return (state >> 8) / 16777216


def scatter():
    times, groups, signs, deck = [], [], [], []
    t = draw() * 0.0004
    while t < 1.6:
        if not deck:
            deck = list(range(8))
            for m in range(7, 0, -1):
                k = int(draw() * (m + 1))
                deck[m], deck[k] = deck[k], deck[m]
        times.append(t)
        groups.append(deck.pop(0))
        signs.append(-1 if draw() < 0.5 else 1)
        t += (0.0004 + 0.006 * t) * (0.5 + draw())
    return times, groups, signs


def prime(n):
    return n > 1 and all(n % d for d in range(2, int(n**0.5) + 1))


def lines(order, rate):
    """The lengths, from 11 to 41 ms, dealt so that each group of 4 lines holds short and long ones."""
    out, last = [0] * order, 0
    for j in range(order):
        n = max(int(11 * (41 / 11) ** (j / (order - 1)) * 0.001 * rate), last + 1)
        while not prime(n):
            n += 1
        out[(j % (order // 4)) * 4 + j // (order // 4)] = last = n
    return out


ORDERS = (4, 8, 12, 16, 24, 32)
RATES = (44100, 48000, 88200, 96000, 176400, 192000)
times, groups, signs = scatter()
print("// Written by scripts/gen_tables.py, do not edit: tables of roomreverb.lib.")
print()
print("// Early diffuse field. Random times (s), denser at the start; the taps are dealt into 8 groups and have random signs.")
print(f"taps = {len(times)};")
print("times = waveform {" + ", ".join(f"{a:.17g}" for a in times) + "};")
print("signs = waveform {" + ", ".join(f"{s}.0" for s in signs) + "};")
for g in range(8):
    members = [i for i in range(len(times)) if groups[i] == g]
    print(f"members({g}) = {len(members)}; member({g}) = ({', '.join(map(str, members))});")
for i, a in enumerate(times):
    print(f"time({i}) = {a:.17g};")
print()
print("// Delay lines: lengths in samples. One row of 32 for each sample rate, then for each order (0 where there is no line).")
print(f"orders = {len(ORDERS)};")
rows = [lines(o, r) + [0] * (32 - o) for r in RATES for o in ORDERS]
print("lengths = waveform {" + ",\n  ".join(", ".join(f"{n}.0" for n in row) for row in rows) + "};")
print("means = waveform {" + ", ".join(f"{sum(row) / sum(n > 0 for n in row):.17g}" for row in rows) + "};")
print("shortest = waveform {" + ", ".join(f"{min(n for n in row if n)}.0" for row in rows) + "};")
print("longest = waveform {" + ", ".join(f"{max(row)}.0" for row in rows) + "};")
