// The curves that the page and the plugin draw (web/eq-curve.js, plugin/EqCurve.h) against the response of the filter, rr.equalizerBand.
import { execFileSync } from "node:child_process";
import { mkdirSync } from "node:fs";
import { decibels } from "../web/eq-curve.js";

process.chdir(new URL("..", import.meta.url).pathname);
mkdirSync("build/parity", { recursive: true });
execFileSync("c++", ["-std=c++17", "-Iplugin", "tests/eq_curve.cpp", "-o", "build/parity/eq_curve"]);
const BANDS = [[0, 300, 9, 0.71, 0], [0, 14000, -12, 3, 0], [1, 200, 12, 0.71, 0], [2, 6000, -9, 1, 0], [3, 80, 0, 0.9, 0], [3, 150, 0, 1, 2], [4, 5000, 0, 0.71, 1], [4, 9000, 0, 1, 3], [5, 1000, 0, 4, 0], [6, 2000, 0, 2, 0], [7, 800, 10, 0.5, 0]];
let worst = 0;
for (const [kind, freq, gain, q, slope] of BANDS) {
  const set = Object.entries({ On: 1, Type: kind, Freq: freq, Gain: gain, Q: q, Slope: slope }).flatMap(([k, v]) => ["--set", `${k}=${v}`]);
  const rows = execFileSync(process.env.FAUSTPROBE ?? "faustprobe", ["--double", "--sr", "48000", "-n", "32768", "--settle", "48000", "-I", "dsp", "--in", "impulse:0", ...set, "--freqresp", "40:25:20000", "tests/equalizer.dsp"], { encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] });
  for (const row of rows.split("\n").filter((l) => /^\d/.test(l))) {
    const [hz, db] = row.split(",").map(Number);
    if (db < -60) continue;
    const page = decibels({ on: true, kind, freq, gain, q, slope }, hz), plugin = Number(execFileSync("build/parity/eq_curve", [kind, freq, gain, q, slope, hz].map(String)));
    worst = Math.max(worst, Math.abs(page - db), Math.abs(plugin - db));
  }
}
console.log(`equalizer: the drawn curves are within ${worst.toExponential(1)} dB of the filter, ${BANDS.length} bands`);
process.exit(worst < 0.01 ? 0 : 1);
