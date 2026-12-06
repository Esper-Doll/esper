// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the SÉANCE. The keyboard's screen mirrored (ESPER LINK v2, firmware/src/esper_link.c: MIRROR,
// ROWS, PAGE, KNOB), the page's eight knobs as the ring shows them, and the XY pad laid over the screen to turn two of
// them. Pure parts here (the decoders, the knob follower); the page's wiring is in app.js.

export const W = 240, H = 240;
export const LINK = { MIRROR: 80, ROWS: 81, PAGE: 82, KNOB: 83 };
export const CAP2 = { MIRROR: 2, KNOBS: 4 };

// the screen, rebuilt from ROWS: RGBA, ready for putImageData
export class Screen {
  constructor() { this.img = new ImageData(W, H); this.pal = new Uint32Array(64); this.reset(); }
  reset() {                                             // (MIRROR 1: an empty palette, a black screen)
    this.pal.fill(0); this.dirty = true;
    new Uint32Array(this.img.data.buffer).fill(0xff000000);
  }
  // one ROWS message's arguments: x, y, w (7 bits each, two bytes), then the tokens (esper_link.c's header comment)
  rows(a) {
    const x = a[0] << 7 | a[1], y = a[2] << 7 | a[3], w = a[4] << 7 | a[5];
    const px32 = new Uint32Array(this.img.data.buffer), pal = this.pal;
    let i = 6, p = 0, last = 0;
    while (p < w && i < a.length) {
      const t = a[i++];
      if (t === 64) {
        const c = a[i + 1] << 9 | a[i + 2] << 2 | a[i + 3];
        const r = (c >> 11 & 31) * 255 / 31 | 0, g = (c >> 5 & 63) * 255 / 63 | 0, b = (c & 31) * 255 / 31 | 0;
        pal[a[i] & 63] = 0xff000000 | b << 16 | g << 8 | r;   // (little-endian RGBA)
        i += 4;
        continue;
      }
      let n;
      if (t < 64) last = t, n = 1;
      else if (t === 127) n = a[i++];
      else n = t - 64;
      const c = pal[last], end = Math.min(w, p + n);
      for (; p < end; p++) if (y < H && x + p < W) px32[y * W + x + p] = c;
    }
    this.dirty = true;
  }
}

// PAGE's arguments: its name, the selected track, the eight knobs {used, ratio (0..1000, -1 none), label, val}
export function parsePage(a) {
  let i = 0;
  const str = () => { let s = ""; while (i < a.length && a[i]) s += String.fromCharCode(a[i++]); i++; return s; };
  const title = str(), track = a[i++] ?? 0, knobs = [];
  for (let k = 0; k < 8 && i < a.length; k++) {
    const used = !!a[i++], ratio = (a[i] << 7 | a[i + 1]) - 1;
    i += 2;
    knobs.push({ used, ratio, label: str(), val: str() });
  }
  while (knobs.length < 8) knobs.push({ used: false, ratio: -1, label: "", val: "" });
  return { title, track, knobs };
}
export function encodePage({ title, track = 0, knobs }) {        // (the simulated keyboard's)
  const out = [], str = (s) => { for (const c of s) out.push(c.charCodeAt(0) & 127); out.push(0); };
  str(title); out.push(track);
  for (const q of knobs) {
    const r = q.used && q.ratio >= 0 ? Math.min(1000, q.ratio) + 1 : 0;
    out.push(q.used ? 1 : 0, r >> 7, r & 127); str(q.used ? q.label : ""); str(q.used ? q.val : "");
  }
  return out;
}

// a pad axis turning one knob by clicks, as a hand would: toward where the pad points (its ratio, from PAGE), learning
// how far a click goes; a knob with no ratio (a choice: a waveform, a mode) moves a click per 6 pad steps
export class Follower {
  constructor(send) { this.send = send; this.k = -1; this.per = 10; this.want = -1; this.wait = 0; this.prev = -1; }
  aim(k, v, ratio) {                                    // pad value v (0..127) for knob k, its ratio as PAGE last said
    if (k !== this.k) { this.k = k; this.per = 10; this.wait = 0; this.prev = v; this.sent = 0; this.at = ratio; }
    this.want = v;
    if (ratio < 0) {                                     // (no ratio: relative)
      const d = Math.trunc((v - this.prev) / 6);
      if (d) { this.prev += d * 6; this.send(k, d); }
      return;
    }
    this.step(ratio, performance.now());
  }
  // PAGE came: what the knob is now; the last clicks' worth learned
  heard(k, ratio, t = performance.now()) {
    if (k !== this.k || ratio < 0) return;
    if (this.sent && ratio !== this.at) {
      const per = Math.abs((ratio - this.at) / this.sent);
      if (per > 0.2 && per < 500) this.per = this.per * 0.5 + per * 0.5;
      this.sent = 0; this.wait = 0;
    }
    this.at = ratio;
    if (this.want >= 0) this.step(ratio, t);
  }
  step(ratio, t) {
    if (this.wait && t - this.wait < 180) return;        // (clicks on their way: their PAGE first, or 180 ms)
    const goal = this.want / 127 * 1000, err = goal - ratio;
    if (Math.abs(err) < Math.max(4, this.per * 0.6)) return;
    const s = Math.max(-40, Math.min(40, Math.round(err / this.per) || Math.sign(err)));
    this.send(this.k, s); this.sent = s; this.at = ratio; this.wait = t;
  }
}

// the recorded session the demo plays (tests/seance_test.c RECORD): "SEAN", then [ms u32, n u16, the SysEx]
export async function loadRecording(url = "art/seance.bin.gz") {
  const r = await fetch(url, { cache: "no-cache" });             // (revalidated: a new recording shows at once)
  if (!r.ok) throw new Error(`${url}: ${r.status}`);
  let b = new Uint8Array(await r.arrayBuffer());
  if (b[0] === 0x1f && b[1] === 0x8b) b = new Uint8Array(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
  if (String.fromCharCode(...b.subarray(0, 4)) !== "SEAN") throw new Error("not a séance recording");
  const out = [];
  for (let i = 4; i + 6 <= b.length;) {
    const ms = b[i] | b[i + 1] << 8 | b[i + 2] << 16 | b[i + 3] << 24, n = b[i + 4] | b[i + 5] << 8;
    out.push({ ms, cmd: b[i + 6 + 4], args: b.subarray(i + 6 + 5, i + 6 + n - 1) });
    i += 6 + n;
  }
  return out;
}
