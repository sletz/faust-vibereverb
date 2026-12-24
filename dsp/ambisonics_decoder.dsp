// The decoder of the web page: an Ambisonic sound of order 4 (25 channels, AmbiX) for headphones and for loudspeakers.
// Outputs 0 to 31: loudspeakers on a sphere around the listener, that the page plays through the heads of the browser.
// Outputs 32 to 39: 5.1 or 7.1 (left, right, centre, nothing, rear pair, side pair).
declare name "Ambisonics decoder";
declare author "Grame";
declare license "GPL-3.0-only";
declare version "0.6.0";

import("stdfaust.lib");
rr = library("roomreverb.lib");

N = 4;
C = (N + 1) * (N + 1);
P = 32;

head = hslider("[0]Head angle[unit:deg]", 0, -180, 180, 0.1) : ma.deg2rad : si.smoo; // to the left when positive
sevenOne = checkbox("[1]7.1");

// The 12 vertices of an icosahedron and the 20 of its dual. With these weights they integrate the harmonics exactly up to
// the degree 9, where the order 4 needs 8, and a node of Web Audio has 32 channels at most.
golden = (1 + sqrt(5)) / 2;
s(i, k) = 1 - 2 * (int(i / (1 << k)) % 2);
turned(0, a, b, c) = a, b, c;
turned(1, a, b, c) = c, a, b;
turned(2, a, b, c) = b, c, a;
vertex(0, i) = turned(int(i / 4), 0, s(i, 0), s(i, 1) * golden);
vertex(1, i) = s(i, 0), s(i, 1), s(i, 2);
vertex(2, i) = turned(int(i / 4), 0, s(i, 0) * golden, s(i, 1) / golden);
kind(i) = (i >= 12) + (i >= 20);
first(0) = 0; first(1) = 12; first(2) = 20;
direction(i) = vertex(kind(i), i - first(kind(i))) : \(x, y, z).(x / r, y / r, z / r with { r = sqrt(x * x + y * y + z * z); });
weight(i) = ba.if(i < 12, 5 / 168, 9 / 280);
azimuth(i) = direction(i) : \(x, y, z).(atan2(y, x)) : ma.rad2deg;

// The head turns: the sound turns the other way around it. In each degree, ho.rotate sees the pairs of a flat sound.
turn = par(l, N + 1, degree(l)) with {
  degree(0) = _;
  degree(l) = route(M, M, par(m, l, (l - m, 2 * m + 2), (l + m + 2, 2 * m + 3)), (l + 1, 1)) : ho.rotate(l, 0 - head)
            : route(M, M, par(m, l, (2 * m + 2, l - m), (2 * m + 3, l + m + 2)), (1, l + 1)) with { M = 2 * l + 1; };
};

// ho.decoder3D has equal weights, and its version 1.5 another sign in the odd degrees: ambisonicGains follows both versions.
sphere = si.bus(C) <: par(i, P, (si.bus(C), (direction(i) : rr.ambisonicGains(N) : par(c, C, *((2 * int(sqrt(c)) + 1) * weight(i))))) : si.dot(C));

// The sphere on the real loudspeakers: each of its points goes to the pair around its azimuth.
ring(angles) = par(i, P, ho.circularScaledVBAP(angles, azimuth(i))) :> si.bus(outputs(angles));
surround = si.bus(P) <: (ring((0, 30, 110, 250, 330)) : \(c, l, bl, br, r).(l, r, c, 0, bl, br, 0, 0)),
                        (ring((0, 30, 90, 150, 210, 270, 330)) : \(c, l, sl, bl, br, sr, r).(l, r, c, 0, bl, br, sl, sr))
         : ro.interleave(8, 2) : par(o, 8, select2(sevenOne));

// The weights max rE keep the sum of the points, not their power, which loses 4.9 dB. The ear adds the points up to some 2 kHz,
// and their powers above: measured on the heads of Chrome, the treble of a source lost 5 to 6 dB without this shelf.
treble = fi.svf.hs(2000, 0.7, 4.9);

process = turn : ho.optimMaxRe3D(N) : sphere <: par(i, P, treble), surround;
