// A Faust program that decodes an Ambisonic sound of order 4 (25 channels, AmbiX) for the loudspeakers of a CSV file.
//   node scripts/layout_decoder.mjs FILE.csv OUT.dsp|OUT.lib [EARS [OUTPUTS [BELOW]]]
// OUT.lib: the gains alone, gains(0) for the output 1 and so on, for a library of your own.
// EARS: height of the ears above the floor, 1.2 m by default. OUTPUTS: the outputs of the interface; the loudspeakers beyond are left out.
// BELOW: how much of the sound from below (or above) the loudspeakers goes to the nearest ones, from 0 to 1, 1 by default. On a dome with few
// loudspeakers near the floor, 1 gives them much of the reverberation: try 0 too.
// The file and the method are those of the web page: see web/layout.js. The program needs the Faust libraries, and nothing of this project.
import fs from "node:fs";
import path from "node:path";
import { decoderMatrix, readLayout } from "../web/layout.js";

const [file, out, height = "1.2", most = "32", below = "1"] = process.argv.slice(2), ears = Number(height), outputs = Number(most), imaginary = Number(below);
const stop = (message) => { console.error(message); process.exit(1); };
const library = Boolean(out?.endsWith(".lib"));
if (!out || !(library || out.endsWith(".dsp")) || !Number.isFinite(ears) || !Number.isInteger(outputs) || !(imaginary >= 0 && imaginary <= 1)) stop("Usage: node scripts/layout_decoder.mjs FILE.csv OUT.dsp|OUT.lib [EARS [OUTPUTS [BELOW]]]");
try {
  const all = readLayout(fs.readFileSync(file, "utf8"), ears), speakers = all.filter((s) => s.output <= outputs), matrix = decoderMatrix(speakers, imaginary);
  const last = Math.max(...speakers.map((s) => s.output)), degrees = 180 / Math.PI, plain = (s) => s.replace(/[^\p{L}\p{N} .+_-]/gu, " ");
  const rows = Array.from({ length: last }, (_, o) => {
    const i = speakers.findIndex((s) => s.output === o + 1);
    if (i < 0) return library ? `// ${o + 1}: silent` : `speaker(${o}) = si.block(C) : 0; // ${o + 1}: silent`;
    const [ahead, left, up] = speakers[i].direction, azimuth = -degrees * Math.atan2(left, ahead) + 0, elevation = degrees * Math.asin(up);
    // Gains under 1e-12 are rounding errors of the symmetries.
    const gains = `(${[...matrix[i].gains].map((g) => (Math.abs(g) < 1e-12 ? "0" : String(g))).join(", ")})`;
    return `// ${o + 1}: ${plain(speakers[i].name)}, azimuth ${azimuth.toFixed(1)} (to the right), elevation ${elevation.toFixed(1)}\n${library ? `gains(${o}) = ${gains}` : `speaker(${o}) = decode(${gains})`};`;
  });
  fs.writeFileSync(out, `// Written by scripts/layout_decoder.mjs of faust-vibereverb from ${plain(path.basename(file))}, for ears at ${ears} m: do not edit, write it again.
// ${library ? "gains(o): the gains of the output o + 1 for" : "In:"} an Ambisonic sound of order 4, 25 channels, AmbiX (ACN order, SN3D norm).${library ? "" : ` Out: the outputs of the interface, 1 to ${last}.`}
// Method: All-Round Ambisonic Decoding (Zotter and Frank), weights max rE; a diffuse field keeps its power.
// Sound from below or above all the loudspeakers: ${imaginary ? `a share of ${imaginary} to the nearest ones` : "left out"}.
// The distances of the loudspeakers are not corrected: set their levels and delays after this program.
${library ? `
${rows.join("\n")}
` : `declare name "Ambisonic decoder, ${speakers.length} loudspeakers";

import("stdfaust.lib");

C = 25;
gain = hslider("Gain[unit:dB]", 0, -60, 12, 0.1) : ba.db2linear : si.smoo;
decode(gains) = (si.bus(C), gains) : si.dot(C) : *(gain);

${rows.join("\n")}

process = si.bus(C) <: par(o, ${last}, speaker(o));
`}`);
  const silent = Array.from({ length: last }, (_, o) => o + 1).filter((o) => !speakers.some((s) => s.output === o));
  console.log(`${out}: ${speakers.length} loudspeakers, ${last} outputs${silent.length ? `, silent: ${silent.join(" ")}` : ""}${all.length > speakers.length ? `; left out: ${all.filter((s) => s.output > outputs).map((s) => s.name).join(" ")}` : ""}`);
} catch (e) { stop(`${file}: ${e.message}`); }
