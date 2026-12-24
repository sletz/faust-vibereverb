// The Ambisonics of the page, run by node: the gains of dsp/ambisonics_decoder.dsp against the harmonics, then what the AudioWorklet plays
// against the 25 channels of the program.
//   node tests/processor.mjs
import fs from "node:fs";
import { controlKey, FaustWasmDsp, uiItems } from "../web/faust-wasm-dsp.js";
import { decoderMatrix, harmonics, POINTS, readLayout } from "../web/layout.js";

const RATE = 48000, BLOCK = 128, root = new URL("..", import.meta.url);
let Processor = null;
globalThis.sampleRate = RATE;
globalThis.AudioWorkletProcessor = class { port = { postMessage() {} }; };
globalThis.registerProcessor = (_, c) => { Processor = c; };
await import("../web/reverb-processor.js");
const program = (name) => ({ json: JSON.parse(fs.readFileSync(new URL(`web/wasm/${name}.json`, root))), module: new WebAssembly.Module(fs.readFileSync(new URL(`web/wasm/${name}.wasm`, root))) });
const reverb = program("vibereverb_ambisonics"), decoder = program("ambisonics_decoder"), demo = program("demo");
const matrix = decoderMatrix(readLayout("A,E\n" + [0, 60, 120, 180, 240, 300].map((a) => `${a},0`).join("\n") + "\n0,90"));
const make = (options) => new Processor({ processorOptions: { reverb, demo, ...options } });
const players = { raw: make({ decoded: "" }), sphere: make({ decoded: "sphere", decoder }), loudspeakers: make({ decoded: "loudspeakers", decoder }), layout: make({ decoded: "layout", matrix }) };
const cost = {}, played = Object.fromEntries(Object.keys(players).map((k) => [k, []]));
let seed = 1;
for (let b = 0; b < 750; b += 1) {
  const input = [0, 1].map(() => Float32Array.from({ length: BLOCK }, () => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return 0.2 * (seed / 2147483648 - 1); }));
  for (const [name, p] of Object.entries(players)) {
    const outputs = [32, 32].map((n) => Array.from({ length: n }, () => new Float32Array(BLOCK))), t = performance.now();
    p.process([input], outputs);
    if (b >= 375) { cost[name] = (cost[name] ?? 0) + performance.now() - t; played[name].push(outputs); }
  }
}
let failed = 0;
const check = (what, value, limit) => { const good = value < limit; failed += !good; console.log(`${good ? "ok  " : "FAIL"} ${what}: ${value.toFixed(1)} dB (limit ${limit})`); };
// The difference, in dB, of what is played on the channels of one output and of what a matrix makes of the raw channels.
function against(name, side, rows) {
  let e = 0, s = 0;
  played[name].forEach((outputs, b) => rows.forEach(({ output, gains }) => { for (let i = 0; i < BLOCK; i += 1) { let y = 0; for (let c = 0; c < 25; c += 1) y += gains[c] * played.raw[b][0][c][i]; e += (outputs[side][output][i] - y) ** 2; s += y * y; } }));
  return 10 * Math.log10(e / s + 1e-30);
}
const power = (name, side, channels) => 10 * Math.log10(played[name].reduce((s, o) => s + channels.reduce((q, c) => q + o[side][c].reduce((r, x) => r + x * x, 0), 0), 0) + 1e-30);
check("a file of loudspeakers, against the matrix", against("layout", 0, matrix), -120);
check("a file of loudspeakers, the other outputs", power("layout", 0, [7, 8, 20, 31]) - power("layout", 0, [0]), -200);
// The decoder, by the sum of the harmonics of a sound that does not move (its shelf leaves the lowest frequencies as they are)
const degrees = Math.PI / 180, at = (azimuth, elevation) => [Math.cos(elevation * degrees) * Math.cos(azimuth * degrees), Math.cos(elevation * degrees) * Math.sin(azimuth * degrees), Math.sin(elevation * degrees)];
function decoded(to, settings = {}) {
  const d = new FaustWasmDsp(decoder, RATE, BLOCK), items = uiItems(decoder.json.ui);
  for (const [label, value] of Object.entries(settings)) d.set(controlKey(items.find((i) => i.label === label).address), value);
  harmonics(to).forEach((y, c) => d.input(c).fill(y));
  for (let b = 0; b < RATE / BLOCK; b += 1) d.compute(BLOCK);
  return Array.from({ length: d.outputs }, (_, o) => d.output(o)[BLOCK - 1]);
}
let far = 0;
for (const [azimuth, elevation, head] of [[0, 0, 0], [40, 10, 0], [-100, -35, 0], [170, 60, 0], [40, 10, 70], [-100, -35, -120]]) {
  const heard = decoded(at(azimuth, elevation), { "Head angle": head }), y = harmonics(at(azimuth - head, elevation));
  POINTS.forEach((point, i) => {
    const there = harmonics(point), gain = y.reduce((s, v, c) => { const l = Math.floor(Math.sqrt(c)); return s + (2 * l + 1) * Math.cos((l * Math.PI) / 10) * v * there[c]; }, 0) * (i < 12 ? 5 / 168 : 9 / 280);
    far = Math.max(far, Math.abs(gain - heard[i]));
  });
}
check("the sphere, the head turned or not, against the harmonics", 20 * Math.log10(far + 1e-30), -200);
// The loudspeakers of 5.1 and 7.1: a sound at the place of each is the loudest there
for (const [name, places] of [["5.1", { 0: 30, 1: -30, 2: 0, 4: 110, 5: -110 }], ["7.1", { 0: 30, 1: -30, 2: 0, 4: 150, 5: -150, 6: 90, 7: -90 }]]) {
  const wrong = Object.entries(places).filter(([o, azimuth]) => { const heard = decoded(at(azimuth, 0), { "7.1": name === "7.1" ? 1 : 0 }).slice(32).map(Math.abs); return heard.indexOf(Math.max(...heard)) !== Number(o); });
  check(`${name}, a sound at the place of a loudspeaker is not the loudest there`, wrong.length ? 0 : -300, -200);
}
check("5.1, the low frequencies channel and the side pair", power("loudspeakers", 0, [3, 6, 7]) - power("loudspeakers", 0, [0]), -200);
check("5.1, nothing for headphones", power("loudspeakers", 1, [0, 31]), -200);
check("headphones, nothing for loudspeakers", power("sphere", 0, [0, 1, 2]), -200);
for (const [name, ms] of Object.entries(cost)) console.log(`     ${name}: ${((100 * ms) / ((375 * BLOCK * 1000) / RATE)).toFixed(1)} % of real time`);
console.log(`processor: ${failed} failed`);
process.exit(failed ? 1 : 0);
