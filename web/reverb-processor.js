// AudioWorklet of the page: the dry sounds (dsp/demo.dsp) and the input of the node, into dsp/vibereverb*.dsp.
import { FaustWasmDsp } from "./faust-wasm-dsp.js";

const BLOCK = 128, STEP = 1 / (0.02 * sampleRate);

registerProcessor("vibereverb", class extends AudioWorkletProcessor {
  constructor({ processorOptions: { reverb, demo } }) {
    super();
    this.demo = new FaustWasmDsp(demo, sampleRate, BLOCK);
    this.controls = new Map();
    this.install(reverb);
    this.fade = 1;
    this.next = null;
    this.wait = 0;
    this.peak = new Array(8).fill(0);
    this.port.onmessage = ({ data }) => {
      if (data.reverb) this.next = data.reverb;           // another format, after a fade: one is computed at a time
      for (const [key, value] of data.set ?? []) { this.controls.set(key, value); this.reverb.set(key, value); }
      for (const [key, value] of data.demo ?? []) this.demo.set(key, value);
    };
  }
  install(compiled) {
    this.reverb = new FaustWasmDsp(compiled, sampleRate, BLOCK);
    for (const [key, value] of this.controls) this.reverb.set(key, value);
    this.decay = [...this.reverb.controls.keys()].filter((key) => key.includes("Decay_time_"));
    this.decay.sort((a, b) => Number(a.match(/\d+$/)[0]) - Number(b.match(/\d+$/)[0]));
  }
  process([input], [output]) {
    if (this.next && this.fade <= 0) { this.install(this.next); this.next = null; }
    const n = output[0].length, { demo, reverb } = this;
    demo.compute(n);
    for (let c = 0; c < 2; c += 1) {
      const into = reverb.input(c), dry = demo.output(c), played = input[c] ?? input[0];
      for (let i = 0; i < n; i += 1) into[i] = dry[i] + (played ? played[i] : 0);
    }
    reverb.compute(n);
    const way = this.next ? -STEP : STEP, from = this.fade;
    // The channels the program has: 2, or 8 in surround. The others of the output stay silent.
    for (let c = 0; c < Math.min(output.length, reverb.outputs); c += 1) {
      const out = reverb.output(c), to = output[c];
      this.fade = from;
      for (let i = 0; i < n; i += 1) {
        this.fade = Math.min(1, Math.max(0, this.fade + way));
        to[i] = this.fade * out[i];
        this.peak[c] = Math.max(this.peak[c], Math.abs(to[i]));
      }
    }
    if ((this.wait -= n) <= 0) {
      this.wait += sampleRate / 25;
      this.port.postMessage({ decay: this.decay.map((key) => reverb.get(key)), peak: this.peak });
      this.peak = new Array(8).fill(0);
    }
    return true;
  }
});
