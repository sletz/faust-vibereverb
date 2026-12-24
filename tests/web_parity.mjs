// The WebAssembly programs of the page against the C++ of the plugin (its output, written by tests/render.cpp), and their cost.
//   node tests/web_parity.mjs PROGRAM raw.f64 [LABEL=VALUE]...
import fs from "node:fs";
import { controlKey, FaustWasmDsp, uiItems } from "../web/faust-wasm-dsp.js";

const [name, raw, ...settings] = process.argv.slice(2), worst = -100, root = new URL("..", import.meta.url), BLOCK = 128, RATE = 48000;
const module = new WebAssembly.Module(fs.readFileSync(new URL(`web/wasm/${name}.wasm`, root)));
const json = JSON.parse(fs.readFileSync(new URL(`web/wasm/${name}.json`, root))), dsp = new FaustWasmDsp({ module, json }, RATE, BLOCK);
for (const [label, value] of settings.map((s) => s.split("="))) dsp.set(controlKey(uiItems(json.ui).find((i) => i.label === label).address), Number(value));
const bytes = fs.readFileSync(raw), theirs = new Float64Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.length));
const blocks = theirs.length / dsp.outputs / BLOCK;
let e = 0, s = 0, seed = 1, t0 = 0;
for (let b = 0; b < blocks; b += 1) {
  if (b === Math.floor(blocks / 2)) t0 = performance.now();
  for (let i = 0; i < BLOCK; i += 1) for (let c = 0; c < 2; c += 1) { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; dsp.input(c)[i] = 0.2 * (seed / 2147483648 - 1); }
  dsp.compute(BLOCK);
  for (let i = 0; i < BLOCK; i += 1) for (let c = 0; c < dsp.outputs; c += 1) { const y = theirs[dsp.outputs * (b * BLOCK + i) + c]; e += (y - dsp.output(c)[i]) ** 2; s += y * y; }
}
const load = (performance.now() - t0) / (((blocks - Math.floor(blocks / 2)) * BLOCK * 10) / RATE), db = 10 * Math.log10(e / s);
console.log(`${[name, ...settings].join(" ")}: web against plugin ${db.toFixed(1)} dB, ${load.toFixed(1)} % of real time`);
process.exit(db <= worst ? 0 : 1);
