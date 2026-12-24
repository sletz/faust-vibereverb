// The Faust decoder that scripts/layout_decoder.mjs writes, compiled and played: its gains against those of web/layout.js.
//   node tests/layout_decoder.mjs [FILE.csv [EARS [OUTPUTS [BELOW]]]]        (needs faustprobe; without a file, a dome with a subwoofer)
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { decoderMatrix, readLayout } from "../web/layout.js";

const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decoder-")), root = fileURLToPath(new URL("..", import.meta.url)), START = 48000;
const [given, ears = "1.2", outputs = "32", below = "1"] = process.argv.slice(2), file = given ?? path.join(dir, "dome.csv"), dsp = path.join(dir, "decoder.dsp");
if (!given) {
  const ring = (n, elevation, first) => Array.from({ length: n }, (_, i) => [first + (360 * i) / n, elevation]);
  const lines = [...ring(8, 0, 0), ...ring(8, 30, 22.5), ...ring(4, 60, 45), [0, 90], ...ring(4, -35, 0)].map(([a, e], i) => `${i + 1 + (i > 19)},S${i + 1},${a},${e}`);
  fs.writeFileSync(file, `output,name,A,E\n${lines.join("\n")}\n21,SUB,0,0\n`);
}
console.log(execFileSync(process.execPath, [path.join(root, "scripts/layout_decoder.mjs"), file, dsp, ears, outputs, below], { encoding: "utf8" }).trim());
// Channel c is 1 at the frame START + c, once the smoothing of the gain has settled: each frame is a column of the matrix.
fs.writeFileSync(path.join(dir, "columns.dsp"), `import("stdfaust.lib");\nprocess = par(c, 25, (ba.time == ${START} + c)) : component("decoder.dsp").process;\n`);
const text = execFileSync(process.env.FAUSTPROBE ?? "faustprobe", ["--double", "-I", dir, "--sr", "48000", "-n", String(START + 25), "--skip", String(START), "--in", "zero", path.join(dir, "columns.dsp")], { encoding: "utf8", maxBuffer: 1 << 28, stdio: ["ignore", "pipe", "pipe"] });
const columns = text.split("\n").filter((l) => /^\d/.test(l)).map((l) => l.split(",").slice(1).map(Number));
const matrix = decoderMatrix(readLayout(fs.readFileSync(file, "utf8"), Number(ears)).filter((s) => s.output <= Number(outputs)), Number(below));
let worst = columns.length === 25 ? 0 : 1;
columns.forEach((column, c) => column.forEach((g, o) => { worst = Math.max(worst, Math.abs(g - (matrix.find((m) => m.output === o)?.gains[c] ?? 0))); }));
const good = worst < 1e-9 && columns[0].length === Math.max(...matrix.map((m) => m.output)) + 1;
// The gains alone, for a library.
const lib = path.join(dir, "gains.lib");
execFileSync(process.execPath, [path.join(root, "scripts/layout_decoder.mjs"), file, lib, ears, outputs, below]);
const rows = [...fs.readFileSync(lib, "utf8").matchAll(/^gains\((\d+)\) = \((.*)\);$/gm)].map(([, o, gains]) => [Number(o), gains.split(",").map(Number)]);
const same = rows.length === matrix.length && rows.every(([o, gains], i) => o === matrix[i].output && gains.length === 25 && gains.every((g, c) => Math.abs(g - matrix[i].gains[c]) < 1e-12));
console.log(`${same ? "ok  " : "FAIL"} the gains alone against the matrix, ${rows.length} loudspeakers`);
console.log(`${good ? "ok  " : "FAIL"} the Faust decoder against the matrix, ${columns[0].length} outputs: ${worst.toPrecision(2)} (limit 1e-9)`);
process.exit(good && same ? 0 : 1);
