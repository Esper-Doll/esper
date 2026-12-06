// SPDX-License-Identifier: GPL-3.0-only
// A simulated ESPER keyboard at the link's level (firmware/src/esper_link.c, editor_backup.c): INFO, PING and the
// backup, the objects in memory. For the tests and the companion's demo mode (no keyboard needed).
import { BACKUP_IDS_ESPER, BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";
import { parsePage, encodePage } from "./seance.js";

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
  }
  info() { return [..."FELUCCA WEB ESPER ".split("").map((c) => c.charCodeAt(0)), ...[...this.version].map((c) => c.charCodeAt(0)), 0, 4, ...(this.recording ? [2, 7] : [1, 1])]; }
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
    else if (cmd === 82 && this.page) this.emit(82, encodePage(this.page));
    else if (cmd === 83 && this.page) this.turn(a[0], a[1] - 64);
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
