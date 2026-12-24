// The decoder of web/layout.js, for loudspeakers given in a CSV file: where a source is heard (the energy vector of Gerzon) and how loud.
//   node tests/layout.mjs [FILE.csv [HEIGHT OF THE EARS]]        (without a file: a dome, a cube and a ring made here, with their limits)
import fs from "node:fs";
import { decoderMatrix, harmonics, readLayout } from "../web/layout.js";

const degrees = 180 / Math.PI, clip = (x) => Math.min(1, Math.max(-1, x));
function hear(speakers, lowest = -90) {
  const matrix = decoderMatrix(speakers), found = [];
  for (let el = -75; el <= 90; el += 15) for (let az = -180; az < 180; az += 15) {
    if (el < lowest) continue;
    const up = Math.sin(el / degrees), flat = Math.cos(el / degrees), to = [flat * Math.cos(az / degrees), flat * Math.sin(az / degrees), up], y = harmonics(to);
    const e = matrix.map(({ gains }) => gains.reduce((s, g, c) => s + g * y[c], 0) ** 2), power = e.reduce((s, x) => s + x, 0);
    const vector = [0, 1, 2].map((i) => e.reduce((s, x, p) => s + x * speakers[p].direction[i], 0) / power), size = Math.hypot(...vector);
    found.push({ az, el, db: 10 * Math.log10(power), size, error: degrees * Math.acos(clip(vector.reduce((s, v, i) => s + v * to[i], 0) / size)) });
  }
  return { found, largest: Math.max(...matrix.flatMap(({ gains }) => [...gains].map(Math.abs))), outputs: matrix.map((m) => m.output + 1) };
}
const middle = (list) => [...list].sort((a, b) => a - b)[list.length >> 1];
function report(name, speakers, lowest) {
  const { found, largest, outputs } = hear(speakers, lowest), errors = found.map((f) => f.error), db = found.map((f) => f.db);
  console.log(`${name}: ${speakers.length} loudspeakers, outputs ${outputs.join(" ")}\n  from ${lowest} degrees up: error of direction ${middle(errors).toFixed(1)} degrees in the middle, ${Math.max(...errors).toFixed(1)} at most; level from ${Math.min(...db).toFixed(1)} to ${Math.max(...db).toFixed(1)} dB; largest gain ${largest.toFixed(2)}`);
  return { error: Math.max(...errors), spread: Math.max(...db) - Math.min(...db), largest };
}
if (process.argv[2]) {
  const speakers = readLayout(fs.readFileSync(process.argv[2], "utf8"), Number(process.argv[3] ?? 1.2));
  for (const s of speakers) console.log(`  ${String(s.output).padStart(2)} ${s.name.padEnd(8)} azimuth ${(-degrees * Math.atan2(s.direction[1], s.direction[0])).toFixed(1).padStart(7)} (to the right), elevation ${(degrees * Math.asin(s.direction[2])).toFixed(1).padStart(6)}`);
  report(process.argv[2].split("/").pop(), speakers, -90);
  report(process.argv[2].split("/").pop(), speakers, 0);
  process.exit(0);
}
let failed = 0;
const check = (what, value, limit) => { const good = value < limit; failed += !good; console.log(`${good ? "ok  " : "FAIL"} ${what}: ${value.toPrecision(3)} (limit ${limit})`); };
const refused = (what, text) => { try { decoderMatrix(readLayout(text)); check(`${what} is refused`, 1, 0); } catch (e) { check(`${what} is refused (${e.message})`, 0, 1); } };

// A dome of 25: 8 at the height of the ears, 8 at 30 degrees, 4 at 60, one above, 4 below. The same, in angles and in metres.
const dome = [...Array.from({ length: 8 }, (_, i) => [45 * i, 0]), ...Array.from({ length: 8 }, (_, i) => [22.5 + 45 * i, 30]), ...[45, 135, 225, 315].map((a) => [a, 60]), [0, 90], ...[0, 90, 180, 270].map((a) => [a, -35])];
const angles = readLayout(`output,name,A,E\n${dome.map(([a, e], i) => `${i + 1},S${i + 1},${a},${e}`).join("\n")}`);
const metres = readLayout(`\uFEFF;Name;X;Y;Z\r\n${dome.map(([a, e], i) => `${i + 1};S${i + 1};${[3 * Math.cos(e / degrees) * Math.sin(a / degrees), 3 * Math.cos(e / degrees) * Math.cos(a / degrees), 1.2 + 3 * Math.sin(e / degrees)].map((v) => v.toFixed(12).replace(".", ",")).join(";")}`).join("\r\n")}\r\n26;SW1;1;1;0\r\n`);
check("the dome in metres against the dome in angles", Math.max(...angles.flatMap((s, i) => s.direction.map((v, k) => Math.abs(v - metres[i].direction[k])))), 1e-9);
check("its subwoofer is left out: loudspeakers too many", metres.length - 25, 1);
const d = report("dome of 25", metres, -30);
check("dome, error of direction, degrees", d.error, 12); check("dome, spread of the level, dB", d.spread, 3); check("dome, largest gain", d.largest, 1);
const cube = report("cube", readLayout(`A,E\n${[45, 135, 225, 315].flatMap((a) => [`${a},35.264`, `${a},-35.264`]).join("\n")}`), -90);
check("cube, error of direction, degrees", cube.error, 30);
// To the right in the file is to the right in the sound.
const right = decoderMatrix(readLayout("A,E\n0,0\n90,0\n180,0\n-90,0")), y = harmonics([0, -1, 0]), heard = right.map(({ gains }) => gains.reduce((s, g, c) => s + g * y[c], 0));
check("a ring of four, a sound on the right: the others against the loudspeaker on the right", Math.max(...[0, 2, 3].map((i) => Math.abs(heard[i]))) / heard[1], 0.35);
refused("a pair in front", "A,E\n-30,0\n30,0"); refused("a file without columns", "one,two\n1,2"); refused("a word in place of a number", "A,E\n0,zero"); refused("the same output twice", "output,A,E\n1,0,0\n1,90,0");
console.log(`layout: ${failed} failed`);
process.exit(failed ? 1 : 0);
