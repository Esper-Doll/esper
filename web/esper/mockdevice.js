// SPDX-License-Identifier: GPL-3.0-only
// A simulated ESPER keyboard at the link's level (firmware/src/esper_link.c, editor_backup.c): INFO, PING and the
// backup, the objects in memory. For the tests and the companion's demo mode (no keyboard needed).
import { BACKUP_IDS_ESPER, BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";

const SIZES = { 0: 3840, 1: 572, 9: 3728 };               // the music now, the settings, the user presets' FM6 patches
const fill = (n, seed) => Uint8Array.from({ length: n }, (_, i) => (i * 131 + seed * 17 + (i >> 3)) & 255);

export class MockEsper {
  constructor({ version = "0.1", slots = [2, 4], wheels = [12], latency = 0, playing = false } = {}) {
    this.version = version; this.latency = latency; this.playing = playing; this.log = [];
    this.objs = new Map();
    for (const id of BACKUP_IDS_ESPER) {
      const n = SIZES[id] ?? (slots.includes(id) ? 3840 : wheels.includes(id) ? 1064 : 0);
      this.objs.set(id, fill(n, id + 1));
    }
    this.staged = null;
  }
  info() { return [..."FELUCCA WEB ESPER ".split("").map((c) => c.charCodeAt(0)), ...[...this.version].map((c) => c.charCodeAt(0)), 0, 4, 1, 1]; }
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
  close() { this.closed = true; }
}
