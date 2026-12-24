// AudioWorklet of the page: the dry sounds (dsp/demo.dsp) and the input of the node, into dsp/vibereverb*.dsp. The Ambisonic one goes
// through dsp/ambisonics_decoder.dsp, to the second output (32 points of a sphere, for headphones) or to 5.1 and 7.1, or through
// the matrix of layout.js: its gains come from a file while the page runs, where those of a Faust program are known when it is compiled.
import { FaustWasmDsp } from "./faust-wasm-dsp.js";

const BLOCK = 128, STEP = 1 / (0.02 * sampleRate);

registerProcessor("vibereverb", class extends AudioWorkletProcessor {
  constructor({ processorOptions: { reverb, demo, decoder, decoded, matrix } }) {
    super();
    this.demo = new FaustWasmDsp(demo, sampleRate, BLOCK);
    this.controls = new Map();
    this.head = new Map();
    this.install({ reverb, decoder, decoded, matrix });
    this.fade = 1;
    this.next = null;
    this.wait = 0;
    this.peak = new Array(32).fill(0);
    this.port.onmessage = ({ data }) => {
      if (data.reverb) this.next = data;                  // another format, after a fade: one is computed at a time
      for (const [key, value] of data.set ?? []) { this.controls.set(key, value); this.reverb.set(key, value); }
      for (const [key, value] of data.demo ?? []) this.demo.set(key, value);
      for (const [key, value] of data.head ?? []) { this.head.set(key, value); this.decoder?.set(key, value); }
    };
  }
  // decoded: "" for the channels of the program, "sphere" or "loudspeakers" for those of the decoder, "layout" for those of the matrix.
  // first: controls of the new program.
  install({ reverb, decoder, decoded, matrix, first }) {
    if (reverb !== this.compiled) { this.compiled = reverb; this.reverb = new FaustWasmDsp(reverb, sampleRate, BLOCK); }
    this.decoded = decoded;
    this.matrix = matrix;
    if (decoder && !this.decoder) this.decoder = new FaustWasmDsp(decoder, sampleRate, BLOCK);
    for (const [key, value] of this.head) this.decoder?.set(key, value);
    for (const [key, value] of first ?? []) this.controls.set(key, value);
    for (const [key, value] of this.controls) this.reverb.set(key, value);
    this.decay = [...this.reverb.controls.keys()].filter((key) => key.includes("Decay_time_"));
    this.decay.sort((a, b) => Number(a.match(/\d+$/)[0]) - Number(b.match(/\d+$/)[0]));
  }
  process([input], [output, sphere]) {
    if (this.next && this.fade <= 0) { this.install(this.next); this.next = null; }
    const n = output[0].length, { demo, reverb, decoder, decoded } = this;
    demo.compute(n);
    for (let c = 0; c < 2; c += 1) {
      const into = reverb.input(c), dry = demo.output(c), played = input[c] ?? input[0];
      for (let i = 0; i < n; i += 1) into[i] = dry[i] + (played ? played[i] : 0);
    }
    reverb.compute(n);
    if (decoded === "layout") { this.play(output, n); return this.tell(n); }
    if (decoded) {
      for (let c = 0; c < decoder.inputs; c += 1) decoder.input(c).set(reverb.output(c));
      decoder.compute(n);
    }
    const way = this.next ? -STEP : STEP, from = this.fade, last = decoded ? decoder : reverb, to = decoded === "sphere" ? sphere : output;
    const skipped = decoded === "loudspeakers" ? sphere.length : 0;
    // The channels the program has: 2, 8 in surround, or those of the decoder. The others of the output stay silent.
    for (let c = 0; c < Math.min(to.length, last.outputs - skipped); c += 1) {
      const out = last.output(skipped + c), channel = to[c];
      this.fade = from;
      for (let i = 0; i < n; i += 1) {
        this.fade = Math.min(1, Math.max(0, this.fade + way));
        channel[i] = this.fade * out[i];
        this.peak[c] = Math.max(this.peak[c], Math.abs(channel[i]));
      }
    }
    return this.tell(n);
  }
  play(output, n) {
    const way = this.next ? -STEP : STEP, from = this.fade;
    for (const { output: o, gains } of this.matrix) {
      const channel = output[o];
      if (!channel) continue;
      for (let c = 0; c < gains.length; c += 1) { const g = gains[c], x = this.reverb.output(c); if (g) for (let i = 0; i < n; i += 1) channel[i] += g * x[i]; }
      this.fade = from;
      for (let i = 0; i < n; i += 1) { this.fade = Math.min(1, Math.max(0, this.fade + way)); channel[i] *= this.fade; this.peak[o] = Math.max(this.peak[o], Math.abs(channel[i])); }
    }
  }
  tell(n) {
    if ((this.wait -= n) <= 0) {
      this.wait += sampleRate / 25;
      this.port.postMessage({ decay: this.decay.map((key) => this.reverb.get(key)), peak: this.peak });
      this.peak = new Array(32).fill(0);
    }
    return true;
  }
});
