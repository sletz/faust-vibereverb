// The loudspeakers of a room, from a CSV file, and the matrix that decodes an Ambisonic sound of order 4 (AmbiX) for them.
//
// The file: a line of names, then a line for each loudspeaker; commas, semicolons (then with decimal commas) or tabs.
//   X, Y, Z   position in metres: to the right, ahead, and above the floor
//   A, E      or azimuth and elevation in degrees seen by the listener, the azimuth to the right; when X, Y, Z are not there
//   Name      optional: a name that starts with SW, SUB or LFE is a subwoofer, which is left silent
// The first column that holds a number is the output, from 1; without one, the lines are the outputs in order.
//
// The matrix: All-Round Ambisonic Decoding (Zotter and Frank). The sound is decoded on a dense sphere, then each of its points goes to
// the three loudspeakers around it (VBAP). Inverting the harmonics of an irregular dome would ask for enormous gains instead.
// Where no loudspeaker is below, or above, an imaginary one closes the dome, and its sound is shared by its neighbours.
const ORDER = 4, CHANNELS = 25;
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], minus = (a, b) => a.map((x, i) => x - b[i]);

// Directions are [ahead, left, up], as in AmbiX.
export function readLayout(text, ears = 1.2) {
  const lines = text.replace(/^\uFEFF/, "").split(/\r?\n/).filter((l) => l.trim());
  const mark = [";", "\t", ","].find((m) => (lines[0] ?? "").includes(m));
  if (!mark) throw new Error("this is not a CSV file");
  const cells = (line) => line.split(mark).map((c) => c.trim().replace(/^"(.*)"$/, "$1"));
  const names = cells(lines[0]).map((n) => n.toLowerCase()), column = (...of) => names.findIndex((n) => of.includes(n));
  const x = column("x"), y = column("y"), z = column("z"), a = column("a", "azimuth", "azimut"), e = column("e", "elevation", "élévation"), called = column("name", "nom");
  const xyz = x >= 0 && y >= 0 && z >= 0;
  if (!xyz && (a < 0 || e < 0)) throw new Error("the first line must name the columns X, Y, Z or A, E");
  const number = (c, line) => { const v = Number(mark === ";" ? c.replace(",", ".") : c); if (!c || !Number.isFinite(v)) throw new Error(`"${c}" is not a number, line ${line}`); return v; };
  const numbered = column("", "n", "output", "sortie", "channel", "canal");
  const speakers = lines.slice(1).map((line, i) => {
    const c = cells(line), name = called >= 0 ? c[called] : String(i + 1), output = numbered >= 0 && /^\d+$/.test(c[numbered]) ? Number(c[numbered]) : i + 1;
    let to;
    if (xyz) to = [number(c[y], i + 2), -number(c[x], i + 2), number(c[z], i + 2) - ears];
    else { const az = (-number(c[a], i + 2) * Math.PI) / 180, el = (number(c[e], i + 2) * Math.PI) / 180; to = [Math.cos(el) * Math.cos(az), Math.cos(el) * Math.sin(az), Math.sin(el)]; }
    const r = Math.hypot(...to);
    if (r < 0.01) throw new Error(`${name} is at the place of the listener`);
    return { name, output, direction: to.map((v) => v / r) };
  }).filter(({ name }) => !/^(sw|sub|lfe)/i.test(name));
  if (new Set(speakers.map((s) => s.output)).size < speakers.length) throw new Error("two loudspeakers have the same output");
  if (speakers.some((s) => s.output < 1 || s.output > 32)) throw new Error("the outputs go from 1 to 32, the most a browser plays");
  return speakers;
}

// The 32 directions of dsp/ambisonics_decoder.dsp, in its order: an icosahedron and its dual.
export const POINTS = (() => {
  const g = (1 + Math.sqrt(5)) / 2, s = (i, k) => 1 - 2 * ((i >> k) & 1), turned = (k, [a, b, c]) => [[a, b, c], [c, a, b], [b, c, a]][k], of = (n, f) => Array.from({ length: n }, (_, i) => f(i));
  const all = [...of(12, (i) => turned(i >> 2, [0, s(i, 0), s(i, 1) * g])), ...of(8, (i) => [s(i, 0), s(i, 1), s(i, 2)]), ...of(12, (i) => turned(i >> 2, [0, s(i, 0) * g, s(i, 1) / g]))];
  return all.map((p) => p.map((x) => x / Math.hypot(...p)));
})();

// The spherical harmonics, ACN order, SN3D norm.
export function harmonics([ahead, left, up]) {
  const azimuth = Math.atan2(left, ahead), flat = Math.sqrt(Math.max(0, 1 - up * up)), all = [];
  const legendre = (l, m) => {
    let low = 1;
    for (let i = 1; i <= m; i += 1) low *= (2 * i - 1) * flat;
    if (l === m) return low;
    let high = up * (2 * m + 1) * low;
    for (let n = m + 2; n <= l; n += 1) [low, high] = [high, ((2 * n - 1) * up * high - (n + m - 1) * low) / (n - m)];
    return high;
  };
  for (let l = 0; l <= ORDER; l += 1) for (let m = -l; m <= l; m += 1) {
    const k = Math.abs(m);
    let norm = m ? 2 : 1;
    for (let i = l - k + 1; i <= l + k; i += 1) norm /= i;
    all.push(Math.sqrt(norm) * legendre(l, k) * (m < 0 ? Math.sin(k * azimuth) : Math.cos(k * azimuth)));
  }
  return all;
}

// The triangles of loudspeakers around the listener: the faces of the convex hull of their directions.
function triangles(points) {
  const faces = [], n = points.length;
  for (let i = 0; i < n; i += 1) for (let j = i + 1; j < n; j += 1) for (let k = j + 1; k < n; k += 1) {
    const normal = cross(minus(points[j], points[i]), minus(points[k], points[i])), size = Math.hypot(...normal);
    if (size < 1e-9) continue;
    const sides = points.map((p) => dot(normal, minus(p, points[i])) / size);
    if (sides.some((s) => s > 1e-9) && sides.some((s) => s < -1e-9)) continue;
    const volume = dot(points[i], cross(points[j], points[k]));
    if (Math.abs(volume) > 1e-6) faces.push({ of: [i, j, k], rows: [cross(points[j], points[k]), cross(points[k], points[i]), cross(points[i], points[j])].map((r) => r.map((v) => v / volume)) });
  }
  return faces;
}

// The matrix: for each loudspeaker, its output from 0 and its gains for the 25 channels. imaginary: how much of the sound of the imaginary
// loudspeakers the neighbours get, from 0 (lost, as in the publication) to 1.
export function decoderMatrix(speakers, imaginary = 1) {
  const points = speakers.map((s) => s.direction), real = points.length;
  if (!points.some((p) => p[2] < -0.7)) points.push([0, 0, -1]);
  if (!points.some((p) => p[2] > 0.7)) points.push([0, 0, 1]);
  const faces = triangles(points), beside = points.map((_, p) => [...new Set(faces.filter((f) => f.of.includes(p)).flatMap((f) => f.of))].filter((q) => q < real));
  const matrix = Array.from({ length: real }, () => new Float64Array(CHANNELS));
  // The dense sphere: rings at the nodes of Gauss and Legendre, exact far above the degrees in use.
  const RINGS = 24, ROUND = 48;
  for (let r = 0; r < RINGS; r += 1) {
    let up = Math.cos((Math.PI * (r + 0.75)) / (RINGS + 0.5)), slope = 1;
    for (let turn = 0; turn < 20; turn += 1) {
      let low = 1, high = up;
      for (let n = 2; n <= RINGS; n += 1) [low, high] = [high, ((2 * n - 1) * up * high - (n - 1) * low) / n];
      slope = (RINGS * (up * high - low)) / (up * up - 1);
      up -= high / slope;
    }
    const weight = 1 / ((1 - up * up) * slope * slope) / ROUND, flat = Math.sqrt(1 - up * up);
    for (let a = 0; a < ROUND; a += 1) {
      const angle = (2 * Math.PI * (a + 0.5)) / ROUND, to = [flat * Math.cos(angle), flat * Math.sin(angle), up];
      let best = null, least = -1e-6;
      for (const f of faces) { const g = f.rows.map((row) => dot(row, to)), worst = Math.min(...g); if (worst > least) { least = worst; best = { of: f.of, g }; } }
      if (!best) throw new Error("the loudspeakers must surround the listener");
      const size = Math.hypot(...best.g), y = harmonics(to);
      best.of.forEach((p, i) => {
        const near = p < real ? [p] : beside[p], gain = ((p < real ? 1 : imaginary) * weight * Math.max(0, best.g[i])) / size / Math.sqrt(near.length);
        for (const q of near) for (let c = 0; c < CHANNELS; c += 1) { const l = Math.floor(Math.sqrt(c)); matrix[q][c] += gain * (2 * l + 1) * Math.cos((l * Math.PI) / (2 * ORDER + 2)) * y[c]; }
      });
    }
  }
  // A diffuse field keeps its power.
  let power = 0;
  for (const row of matrix) row.forEach((g, c) => { power += (g * g) / (2 * Math.floor(Math.sqrt(c)) + 1); });
  for (const row of matrix) for (let c = 0; c < CHANNELS; c += 1) row[c] /= Math.sqrt(power);
  return matrix.map((gains, i) => ({ output: speakers[i].output - 1, gains }));
}
