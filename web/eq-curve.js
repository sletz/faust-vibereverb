// The response of a band of the equalizers, to draw it: the formulas of equalizerBand in dsp/roomreverb.lib, as plugin/EqCurve.h.
export function decibels({ on, kind, freq, gain, q, slope }, at, rate = 48000) {
  if (!on) return 0;
  const w = (2 * Math.PI * Math.min(freq, 0.49 * rate)) / rate, s = Math.sin(w), c = Math.cos(w);
  const t = (2 * Math.PI * Math.min(at, 0.499 * rate)) / rate, c1 = Math.cos(t), s1 = Math.sin(t), c2 = Math.cos(2 * t), s2 = Math.sin(2 * t);
  const norm = (x, y, z) => (x + y * c1 + z * c2) ** 2 + (y * s1 + z * s2) ** 2;
  const ratio = (b0, b1, b2, a0, a1, a2) => norm(b0, b1, b2) / norm(a0, a1, a2);
  const shelf = (db, side) => { // side: 1 low, -1 high
    const A = 10 ** (db / 40), k = (Math.sqrt(A) * s) / q, d = side * c;
    return ratio(A * (A + 1 - (A - 1) * d + k), side * 2 * A * (A - 1 - (A + 1) * d), A * (A + 1 - (A - 1) * d - k),
      A + 1 + (A - 1) * d + k, side * -2 * (A - 1 + (A + 1) * d), A + 1 + (A - 1) * d - k);
  };
  const wide = s * Math.sinh((Math.asinh(1 / (2 * q)) * w) / s);
  let power = 1;
  if (kind === 0) { const A = 10 ** (gain / 40); power = ratio(1 + wide * A, -2 * c, 1 - wide * A, 1 + wide / A, -2 * c, 1 - wide / A); }
  else if (kind === 1) power = shelf(gain, 1);
  else if (kind === 2) power = shelf(gain, -1);
  else if (kind < 5) {
    for (let i = 0; i <= slope; i += 1) {
      const Q = slope < 1 ? q : 1 / (2 * Math.sin(((2 * i + 1) * Math.PI) / (4 * (slope + 1)))), a = s / (2 * Q), m = kind === 3 ? 1 + c : 1 - c;
      power *= ratio(m / 2, kind === 3 ? -m : m, m / 2, 1 + a, -2 * c, 1 - a);
    }
  } else if (kind === 5) power = ratio(1, -2 * c, 1, 1 + wide, -2 * c, 1 - wide);
  else if (kind === 6) power = ratio(wide, 0, -wide, 1 + wide, -2 * c, 1 - wide);
  else power = shelf(-gain / 2, 1) * shelf(gain / 2, -1);
  return 10 * Math.log10(Math.max(1e-12, power));
}
