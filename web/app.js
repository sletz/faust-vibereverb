// The page: the controls of dsp/vibereverb.dsp and of its other formats, by name, in the tabs of the plugin.
import { controlKey, uiItems } from "./faust-wasm-dsp.js";
import { decibels } from "./eq-curve.js";
import { decoderMatrix, POINTS, readLayout } from "./layout.js";
import { BANDS, EVERY, MATERIALS, SPACES, TONES } from "./presets.js";

const $ = (id) => document.getElementById(id), css = getComputedStyle(document.documentElement);
const color = (name) => css.getPropertyValue(`--${name}`).trim();
const el = (tag, props = {}, ...children) => { const e = Object.assign(document.createElement(tag), props); e.append(...children); return e; };
const clamp = (x, lo, hi) => Math.min(hi, Math.max(lo, x));
const numbered = (format, n) => format.replace("%", String(n).padStart(2));
const twelve = (format) => BANDS.map((_, b) => numbered(format, b + 1));
const shown = (v, unit = "") => (Math.abs(v) >= 100 ? v.toFixed(0) : Math.abs(v) >= 10 ? v.toFixed(1) : v.toFixed(2)) + (unit && ` ${unit}`);

// ---- The controls of the programs. The code of a program is fetched the first time its format is chosen.
const reverbs = ["vibereverb", "vibereverb_surround", "vibereverb_binaural", "vibereverb_ambisonics"], names = [...reverbs, "ambisonics_decoder", "demo"];
const jsons = Object.fromEntries(await Promise.all(names.map(async (name) => [name, await (await fetch(`wasm/${name}.json`)).json()])));
const compiled = {};
const program = (name) => (compiled[name] ??= (async () => {
  const answer = await fetch(`wasm/${name}.wasm`);
  if (!answer.ok) throw new Error(`${name}.wasm: ${answer.status}`);
  return { json: jsons[name], module: await WebAssembly.compile(await answer.arrayBuffer()) };
})().catch((e) => { delete compiled[name]; throw e; }));
const formats = { stereo: "vibereverb", "5.1": "vibereverb_surround", "7.1": "vibereverb_surround", binaural: "vibereverb_binaural", sphere: "vibereverb_ambisonics", loudspeakers: "vibereverb_ambisonics", raw: "vibereverb_ambisonics" };
const controls = new Map();
for (const name of reverbs) for (const item of uiItems(jsons[name].ui)) {
  if (item.type.endsWith("bargraph")) continue;
  const known = controls.get(item.label);
  if (known) { known.max = Math.max(known.max, item.max ?? 1); continue; } // 8 output channels in surround, 25 in Ambisonics
  const meta = Object.assign({}, ...(item.meta ?? [])), toggle = item.type === "checkbox";
  const choices = [...(meta.style ?? "").matchAll(/'([^']*)':/g)].map((m) => m[1]);
  controls.set(item.label, { key: controlKey(item.address), min: item.min ?? 0, max: item.max ?? 1, step: item.step ?? 1, init: item.init ?? 0, unit: meta.unit ?? "", log: meta.scale === "log", toggle, choices, value: item.init ?? 0, seen: [] });
}
const get = (name) => controls.get(name).value;
let node = null, pending = [], redraw = true;
function set(name, value, changes = pending) {
  const c = controls.get(name);
  value = clamp(Math.round(value / c.step) * c.step, c.min, c.max);
  if (value === c.value) return;
  c.value = value;
  changes.push([c.key, value]);
  redraw = true;
  for (const f of c.seen) f(value);
}
const send = (message) => node?.port.postMessage(message);

// ---- Widgets
const SVG = "http://www.w3.org/2000/svg";
function knob(name, title = name) {
  const c = controls.get(name), svg = document.createElementNS(SVG, "svg"), label = el("div", { textContent: title }), number = el("button", { title: "Type a value" });
  const position = (v) => (c.log ? Math.log(v / c.min) / Math.log(c.max / c.min) : (v - c.min) / (c.max - c.min));
  const at = (p) => (c.log ? c.min * (c.max / c.min) ** p : c.min + p * (c.max - c.min));
  const point = (p, r) => { const a = ((-135 + 270 * p) * Math.PI) / 180; return `${22 + r * Math.sin(a)} ${22 - r * Math.cos(a)}`; };
  const arc = (a, b) => `M${point(a, 18)}A18 18 0 ${b - a > 2 / 3 ? 1 : 0} 1 ${point(b, 18)}`;
  svg.setAttribute("viewBox", "0 0 44 44");
  svg.setAttribute("tabindex", "0");
  for (const [k, v] of Object.entries({ role: "slider", "aria-label": name, "aria-valuemin": c.min, "aria-valuemax": c.max })) svg.setAttribute(k, v);
  const middle = c.min < 0 && c.max > 0 && c.min > -70 ? position(0) : 0;
  const draw = () => {
    const p = position(c.value), text = c.unit === "dB" && c.min === -70 && c.value <= -70 ? "off" : c.step >= 1 ? `${c.value.toFixed(0)} ${c.unit}` : shown(c.value, c.unit);
    svg.innerHTML = `<g fill="none" stroke-width="4"><path d="${arc(0, 1)}" stroke="${color("line")}"/><path d="${arc(Math.min(middle, p), Math.max(middle, p))}" stroke="${color("accent")}"/></g><path d="M${point(p, 4)}L${point(p, 13)}" stroke="${color("accent")}" stroke-width="2"/>`;
    number.textContent = text;
    svg.setAttribute("aria-valuenow", c.value);
    svg.setAttribute("aria-valuetext", text);
  };
  let from = 0, start = 0;
  svg.onpointerdown = (e) => { svg.setPointerCapture(e.pointerId); from = e.clientY; start = position(c.value); };
  svg.onpointermove = (e) => { if (svg.hasPointerCapture(e.pointerId)) set(name, at(clamp(start + (from - e.clientY) / (e.shiftKey ? 1200 : 200), 0, 1))); };
  svg.ondblclick = () => set(name, c.init);
  const nudge = (d) => { const wide = c.step >= 1 && c.max - c.min <= 40; set(name, wide ? c.value + d * c.step : at(clamp(position(c.value) + d / 50, 0, 1))); };
  svg.onkeydown = (e) => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 5, PageDown: -5 }[e.key]; if (d) { nudge(d); e.preventDefault(); } };
  svg.addEventListener("wheel", (e) => { e.preventDefault(); nudge(-Math.sign(e.deltaY)); }, { passive: false });
  const box = el("div", { className: "knob" }, label, svg, number);
  number.onclick = () => {
    const input = el("input", { value: String(+c.value.toFixed(3)) });
    const close = (keep) => { if (!input.isConnected) return; const v = parseFloat(input.value.replace(",", ".")); input.replaceWith(number); if (keep && Number.isFinite(v)) set(name, v); };
    input.onkeydown = (e) => { if (e.key === "Enter") close(true); if (e.key === "Escape") close(false); };
    input.onblur = () => close(true);
    number.replaceWith(input); input.select();
  };
  c.seen.push(draw); draw();
  return box;
}
function choice(name, title = name, chosen = null) {
  const c = controls.get(name), select = el("select", { ariaLabel: name }, ...c.choices.map((t, i) => el("option", { textContent: t, value: i })));
  select.value = c.value;
  select.onchange = () => { set(name, Number(select.value)); chosen?.(Number(select.value)); };
  c.seen.push((v) => { select.value = v; });
  return el("label", { className: "choice" }, title, select);
}
function toggle(name, title = name) {
  const c = controls.get(name), input = el("input", { type: "checkbox", checked: c.value > 0 });
  input.onchange = () => set(name, input.checked ? 1 : 0);
  c.seen.push((v) => { input.checked = v > 0; });
  return el("label", { className: "toggle" }, title, input);
}
const grid = (...items) => el("div", { className: "grid" }, ...items);
const card = (...items) => el("div", { className: "card" }, ...items);
const heading = (text) => el("h2", { textContent: text });

// ---- Graphs: a canvas that is drawn again when a control or a decay time has changed
const graphs = [];
class Graph {
  constructor(label) {
    this.canvas = el("canvas", { className: "graph", ariaLabel: label });
    this.canvas.setAttribute("role", "img");
    const where = (f) => (e) => { const r = this.canvas.getBoundingClientRect(); f(e.clientX - r.left, e.clientY - r.top, e); redraw = true; };
    this.canvas.onpointerdown = where((x, y, e) => { this.canvas.setPointerCapture(e.pointerId); this.down?.(x, y, e); });
    this.canvas.onpointermove = where((x, y, e) => { if (this.canvas.hasPointerCapture(e.pointerId)) this.drag?.(x, y, e); });
    this.canvas.onpointerup = where(() => this.up?.());
    this.canvas.ondblclick = where((x, y) => this.twice?.(x, y));
    graphs.push(this);
  }
  render() {
    const { clientWidth: w, clientHeight: h } = this.canvas, scale = devicePixelRatio || 1;
    if (!w) return;
    if (this.canvas.width !== Math.round(w * scale) || this.canvas.height !== Math.round(h * scale)) { this.canvas.width = Math.round(w * scale); this.canvas.height = Math.round(h * scale); }
    const g = this.canvas.getContext("2d");
    g.setTransform(scale, 0, 0, scale, 0, 0);
    g.clearRect(0, 0, w, h);
    g.font = "11px system-ui, sans-serif"; g.textAlign = "center"; g.textBaseline = "middle"; g.lineWidth = 1;
    this.w = w; this.h = h;
    this.draw(g);
  }
  line(g, x0, y0, x1, y1, stroke = "line", width = 1) { g.strokeStyle = color(stroke); g.lineWidth = width; g.beginPath(); g.moveTo(x0, y0); g.lineTo(x1, y1); g.stroke(); }
  dot(g, x, y, r, fill, text) { g.fillStyle = color(fill); g.beginPath(); g.arc(x, y, r, 0, 7); g.fill(); if (text) { g.fillStyle = "#fff"; g.textAlign = "center"; g.fillText(text, x, y + 0.5); } }
  text(g, t, x, y, align = "center", fill = "soft") { g.fillStyle = color(fill); g.textAlign = align; g.fillText(t, x, y); }
  /** Frequencies, across the area. */
  axis(g, lo, hi) {
    const { l, r, t, b } = this.area();
    this.X = (f) => l + ((r - l) * Math.log(f / lo)) / Math.log(hi / lo);
    this.F = (x) => lo * (hi / lo) ** clamp((x - l) / (r - l), 0, 1);
    for (const [f, name] of [[50, "50"], [100, "100"], [200, "200"], [500, "500"], [1000, "1k"], [2000, "2k"], [5000, "5k"], [10000, "10k"]]) { this.line(g, this.X(f), t, this.X(f), b); this.text(g, name, this.X(f), b + 10); }
  }
}

class Plan extends Graph {
  constructor() { super("Plan of the room, seen from above"); }
  place() {
    const w = get("Room width"), l = get("Room length");
    this.s = Math.min((this.w - 16) / w, (this.h - 30) / l);
    this.left = (this.w - w * this.s) / 2;
    this.X = (x) => this.left + x * this.s;
    this.Y = (y) => 8 + y * this.s;
  }
  /** The plans of rr.reverb, before "Size". */
  outline() {
    const w = get("Room width"), l = get("Room length"), nave = clamp(get("Nave width"), 1, w), turn = (n, f) => Array.from({ length: n }, (_, i) => f(i));
    switch (get("Room shape")) {
      case 1: return turn(get("Polygon corners"), (i) => [(get(numbered("Corner % X", i + 1)) / 100) * w, (get(numbered("Corner % Y", i + 1)) / 100) * l]);
      case 2: { const r = nave / 2, f = Math.min(r, 0.45 * l); return [[0, f], ...turn(6, (i) => [w / 2 - r * Math.cos((Math.PI * i) / 5), f - f * Math.sin((Math.PI * i) / 5)]), [w, f], [w, l], [0, l]]; }
      case 3: { const t = clamp(get("Transept depth"), 1, Math.max(1, 0.6 * l)), a = Math.min(nave, l - t - 1), x0 = (w - nave) / 2, x1 = (w + nave) / 2; return [[x0, 0], [x1, 0], [x1, a], [w, a], [w, a + t], [x1, a + t], [x1, l], [x0, l], [x0, a + t], [0, a + t], [0, a], [x0, a]]; }
      case 4: { const n = get("Rotunda sides"); return turn(n, (i) => { const a = (2 * Math.PI * (i + 0.5)) / n; return [(w / 2) * (1 - Math.sin(a)), (l / 2) * (1 - Math.cos(a))]; }); }
      default: return [[0, 0], [w, 0], [w, l], [0, l]];
    }
  }
  draw(g) {
    this.place();
    const w = get("Room width"), l = get("Room length"), { X, Y } = this, step = [0.5, 1, 2, 5, 10, 20, 50].find((s) => s * this.s >= 28) ?? 50;
    for (let x = step; x < w; x += step) this.line(g, X(x), Y(0), X(x), Y(l));
    for (let y = step; y < l; y += step) this.line(g, X(0), Y(y), X(w), Y(y));
    if (get("Room shape")) { g.strokeStyle = color("line"); g.strokeRect(X(0), Y(0), w * this.s, l * this.s); }
    const points = this.outline();
    g.beginPath(); points.forEach(([x, y], i) => (i ? g.lineTo(X(x), Y(y)) : g.moveTo(X(x), Y(y)))); g.closePath();
    g.fillStyle = "#1f2f5c10"; g.fill(); g.strokeStyle = color("soft"); g.lineWidth = 2; g.stroke();
    if (get("Room shape") === 1) for (const [x, y] of points) { g.fillStyle = "#fff"; g.lineWidth = 1; g.strokeStyle = color("accent"); g.fillRect(X(x) - 4, Y(y) - 4, 8, 8); g.strokeRect(X(x) - 4, Y(y) - 4, 8, 8); }
    this.text(g, "Front", X(w / 2), Y(0) + 9);
    this.text(g, `Room ${shown(w)} x ${shown(l, "m")}, grid ${step} m`, 4, this.h - 8, "left");
    const half = get("Mono source") ? 0 : (get("Source width") / 2) * this.s, a = (get("Source angle") * Math.PI) / 180, sx = X(get("Source X")), sy = Y(get("Source Y"));
    if (half) { const dx = half * Math.cos(a), dy = half * Math.sin(a); this.line(g, sx - dx, sy - dy, sx + dx, sy + dy, "warm"); this.dot(g, sx - dx, sy - dy, 3, "warm"); this.dot(g, sx + dx, sy + dy, 3, "warm"); }
    for (const who of ["Source", "Listener"]) {
      const [x, y] = this.at(who), [tx, ty] = this.tip(who), directed = who === "Listener" || get("Source directivity") > 0, c = who === "Source" ? "warm" : "accent";
      this.line(g, x, y, tx, ty, directed ? c : "line", 2); this.dot(g, tx, ty, 3.5, directed ? c : "line"); this.dot(g, x, y, 10, c, who[0]);
    }
  }
  at(who) { return [this.X(get(`${who} X`)), this.Y(get(`${who} Y`))]; }
  tip(who) { const a = ((get(`${who} angle`) + (who === "Source" ? 180 : 0)) * Math.PI) / 180, [x, y] = this.at(who); return [x + 26 * Math.sin(a), y - 26 * Math.cos(a)]; }
  down(x, y) {
    let nearest = 16;
    this.held = null;
    const test = (what, [px, py]) => { const d = Math.hypot(x - px, y - py); if (d < nearest) { nearest = d; this.held = what; } };
    for (const who of ["Source", "Listener"]) { test([who, "place"], this.at(who)); test([who, "angle"], this.tip(who)); }
    if (get("Room shape") === 1) this.outline().forEach(([px, py], i) => test([i + 1, "corner"], [this.X(px), this.Y(py)]));
  }
  drag(x, y) {
    if (!this.held) return;
    const [who, what] = this.held, w = get("Room width"), l = get("Room length"), rx = clamp((x - this.left) / this.s, 0, w), ry = clamp((y - 8) / this.s, 0, l);
    if (what === "place") { set(`${who} X`, rx); set(`${who} Y`, ry); }
    else if (what === "corner") { set(numbered("Corner % X", who), (100 * rx) / w); set(numbered("Corner % Y", who), (100 * ry) / l); }
    else { const [cx, cy] = this.at(who); let a = (Math.atan2(x - cx, cy - y) * 180) / Math.PI; if (who === "Source") a += a > 0 ? -180 : 180; set(`${who} angle`, a); }
  }
}

const absorptionAt = (alpha, f) => { const x = clamp(Math.log2(f / 125), 0, 5), k = Math.min(4, Math.floor(x)); return alpha[k] + (x - k) * (alpha[k + 1] - alpha[k]); };
const setMaterial = (surface, m) => twelve(`${surface} absorption %`).forEach((name, b) => set(name, absorptionAt(MATERIALS[m].alpha, get(numbered("Band % freq", b + 1)))));
class Bars extends Graph {
  constructor(surface) {
    super(`Absorption of the ${surface.toLowerCase()} in twelve bands`);
    this.names = twelve(`${surface} absorption %`);
    this.menu = el("select", { ariaLabel: `Material of the ${surface.toLowerCase()}` }, el("option", { value: -1, textContent: "Custom", hidden: true }), ...MATERIALS.map((m, i) => el("option", { value: i, textContent: m.name })));
    this.menu.onchange = () => setMaterial(surface, Number(this.menu.value));
  }
  area() { return { l: 30, r: this.w - 4, t: 10, b: this.h - 40 }; }
  draw(g) {
    const { l, r, t, b } = this.area(), w = (r - l) / 12, freqs = twelve("Band % freq").map(get);
    this.menu.value = MATERIALS.findIndex((m) => this.names.every((n, k) => Math.abs(absorptionAt(m.alpha, freqs[k]) - get(n)) < 0.005));
    for (let k = 0; k <= 4; k += 1) { const y = b - ((b - t) * k) / 4; this.line(g, l, y, r, y); this.text(g, 25 * k, l - 5, y, "right"); }
    this.names.forEach((n, k) => {
      g.fillStyle = color("accent"); g.globalAlpha = k === this.hot ? 1 : 0.75; g.fillRect(l + k * w + 1.5, b - (b - t) * get(n), w - 3, (b - t) * get(n)); g.globalAlpha = 1;
      g.font = "9.5px system-ui, sans-serif"; this.text(g, freqs[k] >= 1000 ? `${+(freqs[k] / 1000).toFixed(1)}k` : freqs[k], l + (k + 0.5) * w, b + 10); g.font = "11px system-ui, sans-serif";
    });
    this.text(g, this.hot === undefined ? "Absorption (%) by frequency (Hz)" : `Absorption: ${shown(100 * get(this.names[this.hot]), "%")}`, (l + r) / 2, this.h - 10);
  }
  down(x, y) { this.drag(x, y); }
  drag(x, y) { const { l, r, t, b } = this.area(); this.hot = clamp(Math.floor(((x - l) / (r - l)) * 12), 0, 11); set(this.names[this.hot], clamp((b - y) / (b - t), 0, 1)); }
  up() { this.hot = undefined; }
}

let decay = Array(12).fill(0);
class Decay extends Graph {
  constructor() { super("Reverberation time in twelve bands"); this.freqs = twelve("Band % freq"); }
  area() { return { l: 40, r: this.w - 8, t: 30, b: this.h - 44 }; }
  draw(g) {
    this.axis(g, 30, 16000);
    const { l, r, t, b } = this.area(), top = Math.log(300);
    this.Y = (s) => b - (b - t) * clamp(Math.log(Math.max(s, 0.01) / 0.1) / top, 0, 1);
    this.T = (y) => 0.1 * Math.exp(top * clamp((b - y) / (b - t), 0, 1));
    for (const s of [0.1, 0.2, 0.5, 1, 2, 5, 10, 20]) { this.line(g, l, this.Y(s), r, this.Y(s)); this.text(g, s, l - 6, this.Y(s), "right"); }
    this.text(g, "Reverberation time (s) by frequency (Hz)", 4, 10, "left", "text");
    const help = ["Physical: from the room, its materials and the air", "Manual: drag the points", "Hybrid: the time of the room, trimmed by dragging the points"][get("Decay mode")], k = this.held;
    this.text(g, !node ? "Start the audio to see the decay of the room" : k === undefined ? help : `${shown(get(this.freqs[k]), "Hz")}, ${shown(decay[k], "s")}`, 4, this.h - 10, "left");
    if (!node) return;
    const points = this.freqs.map((n, i) => [this.X(get(n)), this.Y(decay[i])]);
    g.beginPath(); points.forEach((p, i) => (i ? g.lineTo(...p) : g.moveTo(...p))); g.strokeStyle = color("accent"); g.lineWidth = 2; g.stroke();
    points.forEach(([x, y], i) => { this.dot(g, x, y, 6, "accent"); g.fillStyle = i === k ? color("warm") : "#fff"; g.beginPath(); g.arc(x, y, 4.5, 0, 7); g.fill(); });
  }
  down(x, y) {
    if (!node) return;
    const d = this.freqs.map((n, i) => Math.hypot(x - this.X(get(n)), y - this.Y(decay[i]))), k = d.indexOf(Math.min(...d));
    if (d[k] < 18) { this.held = k; this.grab = y - this.Y(decay[k]); this.start = decay[k]; this.trim = get(numbered("Band % trim", k + 1)); }
  }
  drag(x, y) {
    const k = this.held;
    if (k === undefined) return;
    set(this.freqs[k], this.F(x));
    if (get("Decay mode") === 1) set(numbered("Band % RT60", k + 1), this.T(y - this.grab));
    if (get("Decay mode") === 2) set(numbered("Band % trim", k + 1), (this.trim * this.T(y - this.grab)) / Math.max(0.01, this.start));
  }
  up() { this.held = undefined; }
}

class Equalizer extends Graph {
  constructor(prefix) {
    super(`Response of the ${prefix} equalizer`);
    this.prefix = prefix; this.chosen = -1;
    const type = controls.get(`${prefix} EQ  1 Type`), slope = controls.get(`${prefix} EQ  1 Slope`);
    this.type = el("select", { ariaLabel: "Type of the band" }, ...type.choices.map((t, i) => el("option", { value: i, textContent: t })));
    this.slope = el("select", { ariaLabel: "Slope of the band" }, ...slope.choices.map((t, i) => el("option", { value: i, textContent: t })));
    this.type.onchange = () => this.set(this.chosen, "Type", Number(this.type.value));
    this.slope.onchange = () => this.set(this.chosen, "Slope", Number(this.slope.value));
    this.canvas.addEventListener("wheel", (e) => {
      const r = this.canvas.getBoundingClientRect(), k = this.nearest(e.clientX - r.left, e.clientY - r.top);
      if (k >= 0) { e.preventDefault(); this.chosen = k; this.set(k, "Q", this.band(k).q * 1.12 ** -Math.sign(e.deltaY)); }
    }, { passive: false });
  }
  name(k, field) { return `${numbered(`${this.prefix} EQ %`, k + 1)} ${field}`; }
  set(k, field, v) { if (k >= 0) set(this.name(k, field), v); }
  band(k) { const f = (n) => get(this.name(k, n)); return { on: f("On") > 0, kind: f("Type"), freq: f("Freq"), gain: f("Gain"), q: f("Q"), slope: f("Slope") }; }
  area() { return { l: 30, r: this.w - 6, t: 8, b: this.h - 40 }; }
  draw(g) {
    this.axis(g, 20, 20000);
    const { l, r, t, b } = this.area(), bands = BANDS.map((_, k) => this.band(k));
    this.Y = (d) => (t + b) / 2 - ((d / 27) * (b - t)) / 2;
    this.D = (y) => clamp((((t + b) / 2 - y) / ((b - t) / 2)) * 27, -24, 24);
    for (let d = -24; d <= 24; d += 6) { this.line(g, l, this.Y(d), r, this.Y(d)); if (d % 12 === 0) this.text(g, d, l - 5, this.Y(d), "right"); }
    g.beginPath();
    for (let x = l; x <= r; x += 2) { const y = this.Y(clamp(bands.reduce((s, e) => s + decibels(e, this.F(x)), 0), -27, 27)); if (x === l) g.moveTo(x, y); else g.lineTo(x, y); }
    g.strokeStyle = color("accent"); g.lineWidth = 2; g.stroke();
    bands.forEach((e, k) => { if (e.on) this.dot(g, ...this.point(e), 8, k === this.chosen ? "warm" : "accent", k + 1); });
    const e = bands[this.chosen], live = Boolean(e?.on);
    this.type.disabled = !live; this.slope.disabled = !live || (e.kind !== 3 && e.kind !== 4);
    if (live) { this.type.value = e.kind; this.slope.value = e.slope; }
    this.text(g, live ? `${shown(e.freq, "Hz")}, ${shown(e.gain, "dB")}, Q ${shown(e.q)}` : "Double click: add or remove a band. Wheel: Q", 4, this.h - 10, "left");
  }
  point(e) { return [this.X(Math.max(20, e.freq)), this.Y(e.kind < 3 || e.kind === 7 ? e.gain : 0)]; }
  nearest(x, y) { let least = 15, found = -1; BANDS.forEach((_, k) => { const e = this.band(k); if (!e.on) return; const [px, py] = this.point(e), d = Math.hypot(x - px, y - py); if (d < least) { least = d; found = k; } }); return found; }
  down(x, y) { this.chosen = this.nearest(x, y); }
  drag(x, y) { if (this.chosen < 0) return; this.set(this.chosen, "Freq", this.F(x)); const { kind } = this.band(this.chosen); if (kind < 3 || kind === 7) this.set(this.chosen, "Gain", this.D(y)); }
  twice(x, y) {
    const there = this.nearest(x, y), free = BANDS.findIndex((_, k) => !this.band(k).on);
    if (there >= 0) { this.set(there, "On", 0); this.chosen = -1; }
    else if (free >= 0) { for (const [f, v] of [["Type", 0], ["Freq", this.F(x)], ["Gain", this.D(y)], ["Q", 0.71], ["On", 1]]) this.set(free, f, v); this.chosen = free; }
  }
}

// ---- The tabs
const arrays = [[60, 0, 1], [0, 90, 0.5], [17, 110, 0.5], [30, 90, 0.5], [0, 90, 0], [200, 0, 1], [0, 0, 0.5]]; // spacing (cm), angle, pattern: as in VibeReverb
const surface = (name) => { const bars = new Bars(name); return card(heading(name), bars.menu, bars.canvas); };
const equalizer = (title, prefix) => { const e = new Equalizer(prefix); return card(heading(title), el("div", { style: "position:absolute;top:8px;right:12px" }, e.type, " ", e.slope), e.canvas); };
const panes = {
  Room: ["two", card(new Plan().canvas), card(grid(choice("Room shape"), knob("Size"), knob("Room width", "Width"), knob("Room length", "Length"), knob("Room height", "Height"), knob("Nave width"), knob("Transept depth", "Transept"),
    knob("Vault rise"), knob("Rotunda sides"), knob("Polygon corners", "Corners"), knob("Source X"), knob("Source Y"), knob("Source height"), knob("Source width"), knob("Source angle"), knob("Source directivity", "Directivity"),
    knob("Listener X"), knob("Listener Y"), knob("Listener height"), knob("Listener angle"), knob("Temperature"), knob("Humidity"), toggle("Mono source")))],
  Materials: ["three", surface("Walls"), surface("Ceiling"), surface("Floor")],
  Microphones: ["three", card(heading("Stereo"), grid(choice("Mic array", "Array", (a) => ["Mic spacing", "Mic angle", "Mic pattern"].forEach((n, i) => set(n, arrays[a][i]))), knob("Mic spacing", "Spacing"), knob("Mic angle", "Angle"),
    knob("Mic pattern", "Pattern"), knob("Centre mic forward", "Centre forward"), knob("Centre mic level", "Centre level"))),
  card(heading("5.1 and 7.1"), grid(knob("Front spacing"), knob("Front centre forward", "Centre forward"), knob("Side spacing"), knob("Rear spacing"), knob("Rear distance"), knob("Rear pattern"), knob("Rear angle"),
    knob("LFE low-pass"), knob("LFE level"), toggle("LFE"))),
  card(heading("Binaural"), grid(knob("Head radius"), knob("Pinna size"), knob("Pinna amount"), toggle("Pinna echoes", "Pinna"), toggle("No torso echo", "No torso")))],
  "Late field": ["wide", card(new Decay().canvas), card(grid(choice("Decay mode"), choice("RT60 formula", "Formula"), choice("FDN order", "Network"), choice("Matrix"), knob("Decay"), knob("Diffusion"), knob("Line diffusion"),
    knob("Mod rate"), knob("Mod depth"), knob("Matrix mod"), knob("Matrix rate")))],
  Equalizers: ["two", equalizer("Dry", "Dry"), equalizer("Reverb", "Wet")],
};
const tabs = Object.entries(panes).map(([name, [layout, ...cards]], i) => {
  const pane = el("div", { className: `pane ${layout}`, hidden: i > 0 }, ...cards), button = el("button", { textContent: name, role: "tab", ariaSelected: String(i === 0) });
  button.onclick = () => { for (const t of tabs) { t.pane.hidden = t.pane !== pane; t.button.ariaSelected = String(t.pane === pane); } redraw = true; };
  $("tabs").append(button); $("panes").append(pane);
  return { pane, button };
});
$("levels").append(...["Input", "Dry", "Wet", "Pre-delay", "Early", "Late", "Diffuse", "Scattering", "Width", "Spatialization", "Output"].map((n) => knob(n)), choice("Dry signal"), toggle("Direct in wet"));
addEventListener("resize", () => { redraw = true; });

// ---- Presets
$("preset").append(el("option", { textContent: "Presets", value: "", hidden: true }), ...SPACES.flatMap((s) => Object.keys(TONES).map((tone) => el("option", { textContent: `${s.name} (${tone})` }))));
$("preset").onchange = ({ target }) => {
  const [, name, tone] = target.value.match(/^(.*) \((.*)\)$/), space = SPACES.find((s) => s.name === name);
  BANDS.forEach((f, b) => { set(numbered("Band % freq", b + 1), f); set(numbered("Band % trim", b + 1), TONES[tone][b]); });
  ["Walls", "Ceiling", "Floor"].forEach((s, i) => setMaterial(s, space.materials[i]));
  for (const [n, v] of Object.entries({ ...EVERY, ...space.controls })) set(n, v);
};
$("bypass").onchange = ({ target }) => set("Bypass", target.checked ? 1 : 0);

// ---- Audio
let context = null, source = null, starting = null, channels = 2, outputs = 2, playing = "";
const pressed = (button) => document.querySelectorAll("nav button, nav .button").forEach((b) => { if (b.id !== "audio") b.setAttribute("aria-pressed", String(b === button)); });
function start() {
  starting ??= (async () => {
    $("status").textContent = "Starting…";
    const demo = await program("demo");
    context = new AudioContext({ latencyHint: "playback" });
    // Loudspeakers for 5.1 or 7.1, in the order left, right, centre, low frequencies, rear pair, side pair; or 2 channels.
    const most = context.destination.maxChannelCount;
    channels = most >= 8 ? 8 : most >= 6 ? 6 : 2;
    // More for the loudspeakers of a file, or, from 25, for the Ambisonic channels as they are and a decoder after the page.
    outputs = most > 8 ? Math.min(32, most) : channels;
    fit();
    $("raw").hidden = $("raw").disabled = outputs < 25;
    if (outputs > 2) Object.assign(context.destination, { channelCount: outputs, channelInterpretation: "discrete" });
    await context.audioWorklet.addModule("reverb-processor.js");
    chooseFormat();
    const chosen = await programs();
    playing = chosen.id;
    node = new AudioWorkletNode(context, "vibereverb", { numberOfOutputs: 2, outputChannelCount: [outputs, 32], processorOptions: { ...chosen, demo } });
    node.port.onmessage = ({ data }) => { if (data.decay.some((d, i) => Math.abs(d - decay[i]) > 1e-4)) { decay = data.decay; redraw = true; } peak = data.peak; };
    node.onprocessorerror = () => { $("status").textContent = "The audio has stopped: load the page again"; };
    node.connect(context.destination, 0);
    if (chosen.decoded === "sphere") heads(true);
    send({ set: [...controls.values()].map((c) => [c.key, c.value]) });
    turn();
    if (!source) sound(0);
    redraw = true;
    if (chosen.format !== $("format").value) $("format").onchange(); // chosen while the audio started
  })().catch((e) => { starting = null; $("status").textContent = `No audio: ${e.message}`; throw e; });
  return starting;
}
const stopSource = () => { source?.stop?.(); source?.disconnect(); source?.mediaStream?.getTracks().forEach((t) => t.stop()); source = null; };
function sound(i) { stopSource(); pressed(document.querySelector(`[data-sound="${i}"]`)); send({ demo: [["Sound", i], ["Play", 1]].map(([n, v]) => [demoKey(n), v]) }); }
const demoKey = (label) => controlKey(uiItems(jsons.demo.ui).find((i) => i.label === label).address);
function play(next, button) { stopSource(); send({ demo: [[demoKey("Play"), 0]] }); source = next; source.connect(node); pressed(button); }
const state = () => { const on = context?.state === "running"; $("audio").textContent = on ? "Stop audio" : "Start audio"; $("audio").classList.toggle("lit", !on); $("status").textContent = on ? `${(context.sampleRate / 1000).toFixed(1)} kHz${heard() < speakers() ? `, ${$("format").value} played on ${heard()} channels` : ""}${$("format").value === "loudspeakers" && note ? `, ${note}` : ""}` : "Audio is off"; };
$("audio").onclick = async () => { if (context?.state === "running") await context.suspend(); else { await start(); await context.resume(); } state(); };
document.querySelectorAll("[data-sound]").forEach((b) => { b.onclick = async () => { await start(); await context.resume(); state(); sound(Number(b.dataset.sound)); }; });
$("mic").onclick = async ({ currentTarget }) => {
  try {
    await start(); await context.resume(); state();
    play(context.createMediaStreamSource(await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } })), currentTarget);
  } catch (e) { $("status").textContent = `No microphone: ${e.message}`; }
};
$("file").onchange = async ({ target }) => {
  try {
    await start(); await context.resume(); state();
    const buffer = await context.decodeAudioData(await target.files[0].arrayBuffer()), player = new AudioBufferSourceNode(context, { buffer, loop: true });
    play(player, target.parentElement); player.start();
  } catch (e) { $("status").textContent = `This file cannot be read: ${e.message}`; }
  target.value = "";
};
// The channels of the format, and those heard: with fewer outputs, the program itself folds the surround down.
const speakers = () => ({ "5.1": 6, "7.1": 8, loudspeakers: fitted ? Math.max(...fitted.map((s) => s.output)) + 1 : channels, raw: 25 })[$("format").value] ?? 2;
const heard = () => Math.min(speakers(), $("format").value.endsWith(".1") ? channels : outputs);
// The loudspeakers of a file that have an output here, and the matrix that decodes for them.
let layout = null, fitted = null, fits = 0, note = "";
function fit() {
  fitted = null; note = ""; fits += 1;
  if (!layout) return;
  const there = layout.filter((s) => !context || s.output <= outputs), without = layout.length - there.length;
  try { fitted = decoderMatrix(there); note = `${there.length} loudspeakers${without ? `, ${without} more without an output` : ""}`; }
  catch (e) { note = without ? `the file has ${layout.length} loudspeakers, ${there.length} of them with an output here` : e.message; }
}
let file = null;
async function readFile() {
  if (!file) return;
  try { layout = readLayout(file, Number($("ears").value)); fit(); await $("format").onchange(); if (!node) $("status").textContent = note; }
  catch (e) { $("status").textContent = `This file cannot be used: ${e.message}`; }
}
$("csv").onchange = async ({ target }) => { file = await target.files[0].text(); target.value = ""; await readFile(); };
$("ears").onchange = readFile;
// Ambisonics go through a decoder of the page, but for two loudspeakers: the program itself makes an XY pair.
const decoding = () => { const format = $("format").value; return format === "loudspeakers" ? (fitted ? "layout" : channels > 2 ? format : "") : format === "sphere" ? format : ""; };
const ambisonic = () => formats[$("format").value] === "vibereverb_ambisonics";
const chooseFormat = (changes) => { set("7.1", speakers() === 8 ? 1 : 0, changes); set("Output channels", ambisonic() ? (decoding() || $("format").value === "raw" ? 25 : 2) : speakers() > 2 ? heard() : 8, changes); };
async function programs() {
  const format = $("format").value, decoded = decoding();
  const [reverb, decoder] = await Promise.all([program(formats[format]), ["sphere", "loudspeakers"].includes(decoded) ? program("ambisonics_decoder") : undefined]);
  return { format, reverb, decoder, decoded, matrix: decoded === "layout" ? fitted : undefined, id: `${formats[format]} ${decoded === "layout" ? fits : ""} ${format === "raw" ? format : decoded}` };
}
// The points of dsp/ambisonics_decoder.dsp, each heard through the heads of the browser.
let sphere = null, ears = [];
function heads(on) {
  if (!sphere) {
    if (!on) return;
    sphere = new ChannelSplitterNode(context, { numberOfOutputs: POINTS.length });
    const both = new GainNode(context, { channelCount: 2, channelCountMode: "explicit" }), sides = new ChannelSplitterNode(context, { numberOfOutputs: 2 });
    POINTS.forEach(([ahead, left, up], i) => {
      sphere.connect(new PannerNode(context, { panningModel: "HRTF", positionX: -left, positionY: up, positionZ: -ahead }), i).connect(both);
    });
    both.connect(context.destination);
    both.connect(sides);
    ears = [0, 1].map((side) => { const ear = new AnalyserNode(context, { fftSize: 2048 }); sides.connect(ear, side); return ear; });
  }
  if (on) node.connect(sphere, 1); else node.disconnect(sphere, 1);
}
const inEar = new Float32Array(2048);
const earPeak = (ear) => { ear.getFloatTimeDomainData(inEar); return inEar.reduce((m, x) => Math.max(m, Math.abs(x)), 0); };
// The head, to the right when positive. Only the decoder moves: the room is not computed again.
const decoderKey = (label) => controlKey(uiItems(jsons.ambisonics_decoder.ui).find((i) => i.label === label).address);
function turn() {
  const angle = Number($("head").value);
  $("angle").textContent = angle ? `${Math.abs(angle)}° ${angle > 0 ? "right" : "left"}` : "ahead";
  send({ head: [[decoderKey("Head angle"), $("format").value === "sphere" ? -angle : 0], [decoderKey("7.1"), channels === 8 ? 1 : 0]] });
}
$("head").oninput = turn;
$("head").ondblclick = () => { $("head").value = 0; turn(); };
$("format").onchange = async () => {
  const format = $("format").value, first = [];
  $("heading").hidden = format !== "sphere";
  $("room").hidden = format !== "loudspeakers";
  chooseFormat(first);                                   // these controls are for the program to come
  if (!node) return;
  try {
    if (!compiled[formats[format]]) $("status").textContent = "Loading…";
    const next = await programs();
    if (next.format !== $("format").value) return;        // another one was chosen meanwhile
    if (next.id === playing) send({ set: first });
    else {
      const before = playing.endsWith("sphere"), now = next.decoded === "sphere";
      playing = next.id;
      if (now && !before) heads(true);
      send({ ...next, first });
      if (before && !now) setTimeout(() => { if (!playing.endsWith("sphere")) heads(false); }, 300);
    }
    turn();
    state();
  } catch (e) { $("status").textContent = `No ${format}: ${e.message}`; }
};

// ---- Every frame: what has changed goes to the audio thread and to the graphs
let peak = new Array(32).fill(0), level = new Array(32).fill(0);
(function frame() {
  if (pending.length) { send({ set: pending }); pending = []; }
  if (redraw) { redraw = false; for (const g of graphs) g.render(); }
  const g = $("meter").getContext("2d");
  g.clearRect(0, 0, 220, 44);
  const now = playing.endsWith("sphere") ? ears.map(earPeak) : peak;
  level = level.map((l, c) => Math.max(now[c] ?? 0, l * 0.93));
  const bars = heard(), gap = bars > 8 ? 0.5 : 3, high = (43 + gap - gap * bars) / bars;
  level.slice(0, bars).forEach((l, c) => { const db = 20 * Math.log10(Math.max(l, 1e-4)); g.fillStyle = color("line"); g.fillRect(0, (high + gap) * c, 220, high); g.fillStyle = db > 0 ? "#aa322d" : color("accent"); g.fillRect(0, (high + gap) * c, 220 * clamp((db + 60) / 66, 0, 1), high); });
  requestAnimationFrame(frame);
})();
