// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the ESPER LINK (firmware/src/esper_link.c) over Web MIDI. Find the keyboard, ask who it is, take
// and give back its backup (../fm1backup.js, Felucca's archive: validated before the first write, the live music
// restored last). A transport is anything with request([cmd, args], {timeout, retries}) -> the reply's arguments
// (the bytes after F0 7D 46 4C cmd), and close(): Web MIDI (BackupConnection) or a simulated device (mockdevice.js).
import { BackupConnection, captureBackup, restoreBackup, readBackup } from "../fm1backup.js";

export const CMD = { INFO: 1, HELLO: 2, NO: 3, PING: 25, GET: 84, SET: 85, DESC: 86, WATCH: 87, CHANGED: 88, EVENT: 89, HANDS: 90 };
export const CAP = { BACKUP: 1, MIRROR: 2, KNOBS: 4, PLACES: 8, HANDS: 16, WATCH: 32 };  // INFO's capability bits
// link v3 (web/ESPER_LINK.md): HELLO's features, by id; a place's spaces; NO's reasons
export const FEATURE = { BACKUP: 1, MIRROR: 2, KNOBS: 3, PLACES: 4, WATCH: 5, HANDS: 6 };
// WATCH's events (a bit each in its mask; EVENT's first byte)
export const EV = { TRANSPORT: 0, PAGE: 1, TRACK: 2, SONG: 3, POS: 4 };
export const WATCH_MAX = 16;
export const SPACE = { TRACK: 0, GLOBAL: 1, MENU: 2, KNOB: 3 };
export const NO_WHY = ["unknown", "length", "busy", "hands off", "no such place"];
export const FMT = { INT: 0, PCT: 1, BIPCT: 2, TIME: 3, LFOHZ: 4, CUTOFF: 5, DB: 6, SEMI: 7, ENUM: 8, BPM: 9, NOTE: 10, ONOFF: 11, OCT: 12, STEPS: 13, DTIME: 14 };

// v14: two 7-bit bytes, low first, the value + 8192 (as Felucca's editor)
export const v14 = (v) => { const u = Math.max(-8192, Math.min(8191, Math.round(v))) + 8192; return [u & 127, u >> 7]; };
export const r14 = (a, i = 0) => (a[i] | a[i + 1] << 7) - 8192;
export const placeKey = (p) => `${p.s}.${p.a}.${p.b}`;
const cstr = (a, at) => { let s = ""; let i = at.i; while (i < a.length && a[i]) s += String.fromCharCode(a[i++]); at.i = i + 1; return s; };

// HELLO's arguments: "ESPER <v>" 0, link, board, knobs, tracks, P_COUNT, P_E0, G_COUNT, frame max (v14 unsigned),
// then the features: id, version .. 0
export function parseHello(a) {
  const at = { i: 0 }, text = cstr(a, at), i = at.i;
  const h = {
    text, esper: (/ESPER (\S+)/.exec(text) || [])[1] || null, link: a[i], board: a[i + 1] === 2 ? "SMK-37" : a[i + 1] === 1 ? "FM-1" : "?",
    knobs: a[i + 2], tracks: a[i + 3], pCount: a[i + 4], pE0: a[i + 5], gCount: a[i + 6], frameMax: a[i + 7] | a[i + 8] << 7, features: {},
  };
  for (let j = i + 9; j + 1 < a.length && a[j]; j += 2) h.features[a[j]] = a[j + 1];
  return h;
}
// DESC's arguments: place, format, min, max, default, label 0, unit 0, then an F_ENUM's names (as many as fit)
export function parseDesc(a) {
  const at = { i: 10 };
  const d = { place: { s: a[0], a: a[1], b: a[2] }, fmt: a[3], min: r14(a, 4), max: r14(a, 6), def: r14(a, 8) };
  d.label = cstr(a, at); d.unit = cstr(a, at); d.names = [];
  while (at.i < a.length) d.names.push(cstr(a, at));
  return d;
}
// EVENT's arguments: kind, then its own
export function parseEvent(a) {
  const k = a[0];
  if (k === EV.TRANSPORT) return { kind: "transport", playing: !!a[1], bpm: r14(a, 2) };
  if (k === EV.PAGE) { const at = { i: 1 }; return { kind: "page", title: cstr(a, at) }; }
  if (k === EV.TRACK) return { kind: "track", track: a[1] };
  if (k === EV.SONG) return { kind: "song", running: !!a[1], section: a[2] };
  if (k === EV.POS) return { kind: "pos", track: a[1], step: r14(a, 2) };
  return { kind: "?" };
}
// a value as the phone shows it (the keyboard's own formats are richer: its PAGE says them for the page's knobs)
export function showValue(d, v) {
  if (!d) return String(v);
  if (d.fmt === FMT.ENUM && d.names[v - d.min] !== undefined) return d.names[v - d.min];
  if (d.fmt === FMT.ONOFF) return v ? "ON" : "OFF";
  if (d.fmt === FMT.BIPCT || d.fmt === FMT.SEMI) return (v > 0 ? "+" : "") + v + (d.unit ? " " + d.unit : "");
  return String(v) + (d.unit ? " " + d.unit : "");
}

// the ports a keyboard may show up as (other gear is never sent anything): the FM-1 / SMK models and firmwares
export const PORT_RE = /fm-1|smk|elite|mke-p37|starry|felucca|esper|composite|usb-midi/i;
// a port's name without its in / out part (Windows: "MIDIIN2 (X)" / "MIDIOUT2 (X)")
export const portBase = (n) => n.replace(/^MIDI(?:IN|OUT)(\d*) \((.*)\)$/i, "$2 $1")
  .replace(/[ -](?:in|out|input|output)$/i, "").trim().toLowerCase();

// INFO's reply: "FELUCCA <v> ESPER <v>" 0, tracks, the link's version, its capabilities (older ESPER, a Felucca or a
// GHOULBOX: the string alone, or the editor's longer reply)
export function parseInfo(a) {
  const z = a.indexOf(0);
  if (z < 0) throw new Error("Not a Felucca-family keyboard");
  const text = String.fromCharCode(...a.slice(0, z));
  const esper = /\bESPER (\S+)/.exec(text), felucca = /^FELUCCA (\S+)/.exec(text);
  if (!felucca) throw new Error("Not a Felucca-family keyboard");
  return {
    text, felucca: felucca[1], esper: esper ? esper[1] : null,
    tracks: esper ? a[z + 1] ?? 0 : 0, link: esper ? a[z + 2] ?? 0 : 0, caps: esper ? a[z + 3] ?? 0 : 0,
  };
}

// the input / output pairs that may be a keyboard, the output named alike (an FM-1 and an SMK both plugged in: two)
export function findPorts(access) {
  const outs = [...access.outputs.values()].filter((o) => PORT_RE.test(o.name));
  const pairs = [];
  for (const i of access.inputs.values()) {
    if (!PORT_RE.test(i.name)) continue;
    const o = outs.find((x) => portBase(x.name) === portBase(i.name)) || (outs.length === 1 ? outs[0] : null);
    if (o) pairs.push({ input: i, output: o, name: portBase(i.name) });
  }
  return pairs;
}

export class EsperLink {
  constructor(transport, name = "") { this.t = transport; this.name = name; this.device = null; }
  static midi(input, output) { return new EsperLink(new BackupConnection(input, output), portBase(input.name)); }
  request(r, o = {}) { return this.t.request(r, o); }
  async info() {
    this.device = parseInfo(await this.request([CMD.INFO, []], { timeout: 1500, retries: 0 }));
    this.hello = null;
    if (this.device.link >= 3) try { this.hello = parseHello(await this.ask(CMD.HELLO)); } catch { /* (v3 without HELLO: none) */ }
    return this.device;
  }
  has(feature) { return !!(this.hello && this.hello.features[feature]); }
  // link v3: a request answered by its own cmd, or refused by NO naming it; one at a time, in turn
  ask(cmd, args = [], timeout = 900) {
    const go = () => new Promise((resolve, reject) => {
      let timer = 0;
      const off = this.onSysex((c, a) => {
        if (c === cmd) done(() => resolve(Array.from(a)));
        else if (c === CMD.NO && a[0] === cmd) done(() => reject(Object.assign(new Error(`refused: ${NO_WHY[a[1]] || a[1]}`), { no: a[1] })));
      });
      const done = (f) => { off(); clearTimeout(timer); f(); };
      timer = setTimeout(() => done(() => reject(Object.assign(new Error("no answer"), { no: -1 }))), timeout);
      this.sysex(cmd, args);
    });
    const p = (this.queue || Promise.resolve()).then(go, go);
    this.queue = p.catch(() => {});
    return p;
  }
  // places: {s, a, b}. get: {place (the page's knob: the place it stands for), value}; desc: parseDesc's
  async get(p) { const a = await this.ask(CMD.GET, [p.s, p.a, p.b]); return { place: { s: a[0], a: a[1], b: a[2] }, value: r14(a, 3) }; }
  async desc(p) { return parseDesc(await this.ask(CMD.DESC, [p.s, p.a, p.b])); }
  async setWait(p, v, how = 0) { const a = await this.ask(CMD.SET, [p.s, p.a, p.b, ...v14(v), how]); return r14(a, 3); }
  set(p, v, how = 0) { this.sysex(CMD.SET, [p.s, p.a, p.b, ...v14(v), how]); }   // (no wait: its reply comes as a frame)
  // hands: {hands, lock}. on: undefined asks; false takes them away; true gives them back (not past the keyboard's lock)
  async hands(on) { const a = await this.ask(CMD.HANDS, on === undefined ? [] : [on ? 1 : 0]); return { hands: !!a[0], lock: !!a[1] }; }
  // watch places (at most WATCH_MAX) and events (EV bits); none: stop. The keyboard then sends CHANGED and EVENT frames
  async watch(places = [], events = []) {
    if (!places.length && !events.length) { await this.ask(CMD.WATCH, []); return; }
    const mask = events.reduce((m, e) => m | 1 << e, 0);
    await this.ask(CMD.WATCH, [...places.slice(0, WATCH_MAX).flatMap((p) => [p.s, p.a, p.b]), mask]);
  }
  async ping() { await this.request([CMD.PING, []], { timeout: 1000 }); return true; }
  can(cap) { return !!(this.device && this.device.caps & cap); }
  async backup(onProgress) {
    if (!this.can(CAP.BACKUP)) throw new Error("This firmware has no backup over the link");
    const file = await captureBackup((r, o) => this.request(r, o), this.device.text, onProgress);
    file.device = this.name;
    return file;
  }
  async restore(file, onProgress) {
    if (!this.can(CAP.BACKUP)) throw new Error("This firmware has no backup over the link");
    return restoreBackup((r, o) => this.request(r, o), file, onProgress);
  }
  // the keyboard's own channel messages (its keys' notes come out over USB): fn([status, d1, d2]) for each, SysEx not
  // included. Returns a function that stops listening.
  listen(fn) {
    if (this.t.listen) return this.t.listen(fn);                 // (a simulated keyboard)
    const input = this.t.input;
    if (!input) return () => {};
    const h = (e) => { const d = e.data; if (d[0] >= 0x80 && d[0] < 0xf0) fn(Array.from(d)); };
    input.addEventListener("midimessage", h);
    return () => input.removeEventListener("midimessage", h);
  }
  // a channel message to the keyboard (the XY pad's CCs)
  send(bytes) {
    if (this.t.send) return this.t.send(bytes);
    if (this.t.output && !this.t.closed) this.t.output.send(bytes);
  }
  cc(channel, cc, value) { this.send([0xb0 | (channel & 15), cc & 127, Math.max(0, Math.min(127, Math.round(value)))]); }
  // link v2 (the SÉANCE): frames sent without waiting for a reply, and the ones the keyboard sends unasked
  sysex(cmd, args = []) { this.send([0xf0, 0x7d, 0x46, 0x4c, cmd, ...args, 0xf7]); }
  onSysex(fn) {                                                   // fn(cmd, args) for every link frame that comes in
    if (this.t.onSysex) return this.t.onSysex(fn);
    const input = this.t.input;
    if (!input) return () => {};
    const h = (e) => {
      const d = e.data;
      if (d.length >= 6 && d[0] === 240 && d[1] === 125 && d[2] === 70 && d[3] === 76 && d[d.length - 1] === 247) fn(d[4], d.subarray(5, -1));
    };
    input.addEventListener("midimessage", h);
    return () => input.removeEventListener("midimessage", h);
  }
  mirror(on) { this.sysex(80, [on]); }                             // 1 start afresh, 2 still here (now and then), 0 stop
  askPage() { this.sysex(82); }
  knob(k, steps) {                                                  // k 0..7 as the ring's; steps -63..63 clicks
    for (let s = Math.round(steps); s;) { const d = Math.max(-63, Math.min(63, s)); this.sysex(83, [k & 7, 64 + d]); s -= d; }
  }
  close() { this.t.close(); }
}

// ask Web MIDI for the keyboard: every likely port pair asked INFO in turn; the first that answers as ESPER (else the
// first Felucca-family one, for a clear message)
export async function connect(nav = globalThis.navigator) {
  if (!nav || !nav.requestMIDIAccess) throw Object.assign(new Error("This browser has no Web MIDI (use Chrome on Android, or Chrome / Edge on a computer)"), { code: "nomidi" });
  let access;
  try { access = await nav.requestMIDIAccess({ sysex: true }); }
  catch { throw Object.assign(new Error("MIDI access was not allowed"), { code: "denied" }); }
  const pairs = findPorts(access);
  if (!pairs.length) throw Object.assign(new Error("No keyboard found. Plug it in over USB and try again."), { code: "notfound" });
  let other = null;
  for (const p of pairs) {
    const link = EsperLink.midi(p.input, p.output);
    try {
      const d = await link.info();
      if (d.esper) return link;
      other = other || d;
    } catch { /* not answering: the next */ }
    link.close();
  }
  if (other) throw Object.assign(new Error(`This keyboard runs ${other.text}, not ESPER`), { code: "other" });
  throw Object.assign(new Error("The keyboard did not answer. Is ESPER installed and the keyboard switched on?"), { code: "silent" });
}

export { readBackup };
