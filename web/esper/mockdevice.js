// SPDX-License-Identifier: GPL-3.0-only
// A simulated ESPER keyboard at the link's level (firmware/src/esper_link.c, editor_backup.c): INFO, PING and the
// backup, the objects in memory. For the tests and the companion's demo mode (no keyboard needed).
import { BACKUP_IDS_ESPER, BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";
import { parsePage, encodePage } from "./seance.js";
import { v14, r14 } from "./esperlink.js";

// link v3's places, simulated: a few parameters a track, the globals, a MENU setting; the page's K1..K4 are the
// selected track's first four (as on HOME)
const MOCK_P = [
  { label: "LVL", fmt: 6, min: 0, max: 127, def: 100 }, { label: "PAN", fmt: 2, min: -64, max: 63, def: 0 },
  { label: "CUT", fmt: 5, min: 0, max: 127, def: 90 }, { label: "RES", fmt: 1, min: 0, max: 127, def: 20 },
  { label: "WAVE", fmt: 8, min: 0, max: 3, def: 0, names: ["SAW", "SQR", "TRI", "SIN"] },
  { label: "ATK", fmt: 3, min: 0, max: 127, def: 4 }, { label: "REL", fmt: 3, min: 0, max: 127, def: 40 },
  { label: "OCT", fmt: 12, min: -3, max: 3, def: 0 },
];
const MOCK_G = [{ label: "BPM", fmt: 9, min: 40, max: 240, def: 120 }, { label: "SWNG", fmt: 1, min: 0, max: 100, def: 0 }];
const MOCK_MENU = { 23: { label: "TUNE", fmt: 0, min: -50, max: 50, def: 0, unit: "ct" } };

const SIZES = { 0: 3840, 1: 572, 9: 3728 };               // the music now, the settings, the user presets' FM6 patches
const fill = (n, seed) => Uint8Array.from({ length: n }, (_, i) => (i * 131 + seed * 17 + (i >> 3)) & 255);

export class MockEsper {
  constructor({ version = "0.1", slots = [2, 4], wheels = [12], latency = 0, playing = false, recording = null } = {}) {
    this.version = version; this.latency = latency; this.playing = playing; this.log = [];
    this.recording = recording;                         // (a promise of a séance recording: link v2, else link 1)
    this.objs = new Map();
    for (const id of BACKUP_IDS_ESPER) {
      const n = SIZES[id] ?? (slots.includes(id) ? 3840 : wheels.includes(id) ? 1064 : 0);
      this.objs.set(id, fill(n, id + 1));
    }
    this.staged = null;
    this.tp = [0, 1, 2, 3].map(() => MOCK_P.map((d) => d.def));
    this.gv = MOCK_G.map((d) => d.def); this.menu = { 23: 0 }; this.sel = 0;
    this.handsOn = true; this.lock = false; this.watched = []; this.wmask = 0;
  }
  // the keyboard's lock (OCT- + OCT+ held a second), for tests and the demo
  toggleLock() { this.lock = !this.lock; this.handsOn = !this.lock; this.emit(90, [this.handsOn ? 1 : 0, this.lock ? 1 : 0]); }
  // a value changed: every watched place that is it, told
  told() {
    for (const w of this.watched) {
      const q = this.place(...w);
      if (!q) continue;
      const v = q.h[0][q.h[1]], k = q.p.join();
      if (this.wlast.get(w.join()) !== k + "=" + v) { this.wlast.set(w.join(), k + "=" + v); this.emit(88, [...q.p, ...v14(v)]); }
    }
  }
  turnValue(t, b, d) {                                  // (a knob on the keyboard: the demo's "someone turned it")
    const p = MOCK_P[b]; this.tp[t][b] = Math.max(p.min, Math.min(p.max, this.tp[t][b] + d)); this.told();
  }
  // link v3: a place's descriptor and its value's holder ([array, index]); the page's knob resolved (null: none)
  place(s, a, b) {
    if (s === 3) return a === 0 && b < 4 ? this.place(0, this.sel, b) : null;
    if (s === 0 && a < 4 && MOCK_P[b]) return { p: [0, a, b], d: MOCK_P[b], h: [this.tp[a], b] };
    if (s === 1 && a === 0 && MOCK_G[b]) return { p: [1, 0, b], d: MOCK_G[b], h: [this.gv, b] };
    if (s === 2 && a === 0 && MOCK_MENU[b]) return { p: [2, 0, b], d: MOCK_MENU[b], h: [this.menu, b] };
    return null;
  }
  v3(cmd, a) {
    const no = (why) => this.emit(3, [cmd, why]);
    if (cmd === 2) {
      const t = [..."ESPER 0.1"].map((c) => c.charCodeAt(0));
      return this.emit(2, [...t, 0, 3, 2, 8, 4, MOCK_P.length, 4, MOCK_G.length, 640 & 127, 640 >> 7, 1, 1, 2, 1, 3, 1, 4, 1, 5, 1, 6, 1, 0]);
    }
    if (cmd === 90) {
      if (a.length && !a[0]) this.handsOn = false; else if (a.length && !this.lock) this.handsOn = true;
      return this.emit(90, [this.handsOn ? 1 : 0, this.lock ? 1 : 0]);
    }
    if (cmd === 87) {
      this.watched = []; this.wlast = new Map();
      for (let i = 0; i + 3 < a.length; i += 3) this.watched.push([a[i], a[i + 1], a[i + 2]]);
      this.wmask = a.length ? a[a.length - 1] : 0;
      this.emit(87, [this.watched.length, this.wmask]);
      this.told();
      if (this.wmask & 1) this.emit(89, [0, this.playing ? 1 : 0, ...v14(this.gv[0])]);
      if (this.wmask & 4) this.emit(89, [2, this.sel]);
      return;
    }
    if (cmd !== 84 && cmd !== 85 && cmd !== 86) return no(0);
    if (a.length < 3) return no(1);
    const q = this.place(a[0], a[1], a[2]);
    if (!q) return no(4);
    const [arr, i] = q.h, d = q.d;
    if (cmd === 86) {
      const out = [...q.p, d.fmt, ...v14(d.min), ...v14(d.max), ...v14(d.def)], str = (s) => { for (const c of s || "") out.push(c.charCodeAt(0)); out.push(0); };
      str(d.label); str(d.unit); for (const n of d.names || []) str(n);
      return this.emit(86, out);
    }
    if (cmd === 85) {
      if (a.length < 5) return no(1);
      if (!this.handsOn) return no(3);
      if ((a[5] || 0) > 1) return no(0);
      const v = r14(a, 3) + (a[5] === 1 ? arr[i] : 0);
      arr[i] = Math.max(d.min, Math.min(d.max, v));
      if (a[0] === 3 || (a[0] === 0 && a[1] === this.sel && a[2] < 4)) this.knobMoved(a[0] === 3 ? a[2] : a[2]);
    }
    this.emit(cmd, [...q.p, ...v14(arr[i])]);
    if (cmd === 85) { this.told(); if (a[0] === 1 && a[2] === 0 && this.wmask & 1) this.emit(89, [0, this.playing ? 1 : 0, ...v14(this.gv[0])]); }
  }
  knobMoved(k) {                                        // (a page's knob moved by a place: the page says so)
    if (!this.page || !this.page.knobs[k]) return;
    const d = MOCK_P[k], v = this.tp[this.sel][k];
    this.page.knobs[k].ratio = Math.round((v - d.min) / (d.max - d.min) * 1000);
    this.page.knobs[k].val = String(v);
    this.emit(82, encodePage(this.page));
  }
  info() { return [..."FELUCCA WEB ESPER ".split("").map((c) => c.charCodeAt(0)), ...[...this.version].map((c) => c.charCodeAt(0)), 0, 4, ...(this.recording ? [3, 63] : [1, 1])]; }
  async request([cmd, a]) {
    if (this.latency) await new Promise((r) => setTimeout(r, this.latency));
    if (this.closed) throw new Error("closed");
    this.log.push(cmd);
    if (cmd === 1) return this.info();
    if (cmd === 25) return [0];
    if (cmd === BACKUP_CMD.LIST) {
      const out = [1, 0, BACKUP_IDS_ESPER.length];
      for (const id of BACKUP_IDS_ESPER) { const v = this.objs.get(id); out.push(id, ...bkU32(v.length), ...bkU32(v.length ? bkCrc(v) : 0)); }
      return out;
    }
    if (cmd === BACKUP_CMD.GET) {
      const id = a[0], off = bkR32(a, 1), n = a[6] | a[7] << 7, v = this.objs.get(id);
      if (this.playing) return [id, 3, ...bkU32(off), 0, 0];
      return [id, 0, ...bkU32(off), n & 127, n >> 7, ...bkPack(v.subarray(off, off + n))];
    }
    if (cmd === BACKUP_CMD.PUT) {
      const op = a[0], id = a[1];
      if (op === 0) { this.staged = { id, len: bkR32(a, 2), crc: bkR32(a, 7), buf: new Uint8Array(bkR32(a, 2)), pos: 0 }; return [op, id, 0]; }
      if (!this.staged || this.staged.id !== id) return [op, id, 5];
      if (op === 1) {
        const off = bkR32(a, 2), bytes = bkUnpack(a.slice(7), Math.min(256, this.staged.len - off));
        this.staged.buf.set(bytes, off), this.staged.pos = off + bytes.length;
        return [op, id, 0];
      }
      if (op === 2) {
        const s = this.staged; this.staged = null;
        if (s.pos !== s.len || bkCrc(s.buf) !== s.crc) return [op, id, 2];
        this.objs.set(id, s.buf);
        return [op, id, 0];
      }
      this.staged = null;
      return [op, id, 0];
    }
    return [];                                           // (the editor's other frames: unanswered on a keyboard)
  }
  // its keys (the companion's demo: a phrase played to the Toiler) and what it was sent (the pad's CCs and KNOBs)
  listen(fn) { (this.ears ||= new Set()).add(fn); return () => this.ears.delete(fn); }
  onSysex(fn) { (this.sx ||= new Set()).add(fn); return () => this.sx.delete(fn); }
  emit(cmd, args) { for (const f of this.sx || []) f(cmd, args); }
  send(bytes) {
    (this.sent ||= []).push(bytes); if (this.sent.length > 500) this.sent.splice(0, 250);
    if (bytes[0] !== 0xf0 || bytes[1] !== 0x7d || this.closed) return;
    const cmd = bytes[4], a = bytes.slice(5, -1);
    if (cmd === 80) this.mirror(a[0]);
    else if (cmd === 82) this.askedPage();
    else if (cmd === 83 && !this.handsOn) this.emit(3, [83, 3]);
    else if (cmd === 83 && this.page) this.turn(a[0], a[1] - 64);
    else if (cmd === 2 || cmd >= 84 || (cmd > 25 && cmd < 65)) this.v3(cmd, a);
  }
  // PAGE asked (as the firmware, mirroring or not): the page now; none yet, the recording's first
  askedPage() {
    if (this.page) { this.emit(82, encodePage(this.page)); return; }
    if (!this.recording) return;
    this.recording.then((rec) => {
      const m = rec.find((r) => r.cmd === 82);
      if (!this.page && m) { this.over ||= new Map(); this.page = parsePage(m.args); this.apply(); }
      if (this.page && !this.closed) this.emit(82, encodePage(this.page));
    });
  }
  // the SÉANCE (link v2), from a recorded session (seance.js loadRecording): MIRROR 1 plays it from the top, looping;
  // its pages say what the knobs are, and a KNOB moves the knob's number (the recorded screen does not follow)
  mirror(on) {
    this.seen = Date.now();
    if (!on || on === 1) { clearInterval(this.timer); this.timer = 0; }   // (1: from the top, as the keyboard does)
    if (!on || this.timer || !this.recording) return;
    this.over = new Map();
    this.recording.then((rec) => {
      if (this.timer || this.closed) return;
      let at = 0, t0 = Date.now();
      const end = rec.at(-1).ms + 800;
      this.timer = setInterval(() => {
        if (Date.now() - this.seen > 6000) { this.mirror(0); return; }    // (the phone went quiet)
        const ms = Date.now() - t0;
        for (; at < rec.length && rec[at].ms <= ms; at++) {
          const m = rec[at];
          if (m.cmd === 82) { this.page = parsePage(m.args); this.apply(); this.emit(82, encodePage(this.page)); }
          else this.emit(m.cmd, m.args);
        }
        if (ms >= end) at = 0, t0 = Date.now();
      }, 30);
    });
  }
  apply() { this.page.knobs.forEach((q, k) => { const o = this.over.get(`${this.page.title}.${k}`); if (o) Object.assign(q, o); }); }
  turn(k, s) {
    const q = this.page.knobs[k];
    if (!q || !q.used) return;
    if (q.ratio >= 0) q.ratio = Math.max(0, Math.min(1000, q.ratio + s * 8)), q.val = String(Math.round(q.ratio / 10));
    else q.val = String((Number(q.val) || 0) + s);
    this.over.set(`${this.page.title}.${k}`, { ratio: q.ratio, val: q.val });
    this.emit(82, encodePage(this.page));
  }
  play(notes, gap = 260) {                              // notes: MIDI numbers, one every gap ms
    notes.forEach((n, i) => setTimeout(() => {
      for (const f of this.ears || []) f([0x90, n, 100]);
      setTimeout(() => { for (const f of this.ears || []) f([0x80, n, 0]); }, gap * 0.8);
    }, i * gap));
  }
  close() { this.closed = true; }
}
