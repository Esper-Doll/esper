// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the Toiler at home. Her dollhouse is the firmware's own (firmware/src/esper_house.c), recorded by
// tools/gen_toiler_clips.c into art/toiler.bin.gz: per room and activity, 12 s of her floor as palette indices, so it
// plays here pixel for pixel and takes any theme's colours. And the goddess's altar, drawn here in the same pixels.
import { housePalette } from "./themes.js";

export const ROOMS = ["attic", "conservatory", "library", "music room", "bedroom", "dressing room", "bathroom",
  "parlour", "doll workshop", "kitchen", "cellar"];
export const R = { ATTIC: 0, CONS: 1, LIB: 2, MUSIC: 3, BED: 4, DRESS: 5, BATH: 6, PARLOUR: 7, SHOP: 8, KITCHEN: 9, CELLAR: 10 };
// what she is doing (esper_house.c DH_ACTS, in its order), and how often she picks it (its weight there)
export const ACTS = [
  [["looking at her reflection", 3], ["doing a ritual", 2], ["reading the forbidden book", 2]],
  [["watering the plants", 3], ["feeding the flytrap", 2], ["in the wicker chair", 2]],
  [["up the library ladder", 2], ["writing letters", 3], ["at the ouija board", 2]],
  [["playing the keyboard", 3], ["headbanging", 1], ["by the amp", 1]],
  [["asleep", 3], ["reading in bed", 2], ["playing with her dolls", 2], ["smoking in bed", 2]],
  [["pulling on her boots", 2], ["twirling at the mirror", 3], ["in the wardrobe", 2]],
  [["in the bath", 3], ["reading on the loo", 2], ["brushing her hair", 2]],
  [["watching the static", 3], ["dancing", 2], ["dozing", 1], ["doing jumping jacks", 1]],
  [["sewing", 3], ["painting a doll's face", 2], ["having a tea party", 2]],
  [["stirring the cauldron", 3], ["making soup", 2], ["at the fridge", 1], ["sitting on the table", 2]],
  [["holding a seance", 3], ["sweeping", 2], ["bowing", 2], ["lounging in the coffin", 2]],
];
export const actName = (room, act) => ACTS[room]?.[act]?.[0] ?? "";

export async function loadClips(url = new URL("./art/toiler.bin.gz", import.meta.url)) {
  const res = await fetch(url);
  if (!res.ok) throw new Error("The dollhouse did not load");
  let b = new Uint8Array(await res.arrayBuffer());
  if (b[0] === 0x1f && b[1] === 0x8b)                // (gzip, unless the server already unpacked it on the way)
    b = new Uint8Array(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
  return parseClips(b);
}

export function parseClips(b) {
  const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (String.fromCharCode(b[0], b[1], b[2], b[3]) !== "TOIL" || b[4] !== 1) throw new Error("Not a dollhouse file");
  const W = b[5], H = b[6], n = b[7], step = dv.getUint16(8, true), clips = new Map();
  for (let k = 0; k < n; k++) {
    const o = 10 + k * 8;
    clips.set(`${b[o]}:${b[o + 1]}`, { room: b[o], act: b[o + 1], frames: dv.getUint16(o + 2, true), off: dv.getUint32(o + 4, true) });
  }
  return { W, H, step, clips, b, dv };
}

// a clip's frames, one at a time, into one buffer of palette indices
export function* frames(set, clip) {
  const { W, H, b, dv } = set, cur = b.slice(clip.off, clip.off + W * H);
  let p = clip.off + W * H;
  yield cur;
  for (let f = 1; f < clip.frames; f++) {
    let i = 0;
    for (;;) {
      const skip = dv.getUint16(p, true); p += 2;
      if (skip === 0xffff) break;
      i += skip;
      const m = b[p++];
      cur.set(b.subarray(p, p + m), i); p += m; i += m;
    }
    yield cur;
  }
}

export class HousePlayer {
  constructor(canvas, set) {
    this.cv = canvas; this.set = set;
    canvas.width = set.W; canvas.height = set.H;
    this.ctx = canvas.getContext("2d");
    this.img = this.ctx.createImageData(set.W, set.H);
    this.pal = null; this.gen = null; this.timer = 0; this.onEnd = null; this.now = null;
  }
  theme(t) { this.pal = housePalette(t); if (this.last) this.paint(this.last); }
  paint(px) {
    const d = this.img.data;
    for (let i = 0; i < px.length; i++) {
      const c = this.pal[px[i]];
      d[i * 4] = c[0]; d[i * 4 + 1] = c[1]; d[i * 4 + 2] = c[2]; d[i * 4 + 3] = 255;
    }
    this.ctx.putImageData(this.img, 0, 0);
    this.last = px;
  }
  play(room, act) {
    const clip = this.set.clips.get(`${room}:${act}`) || this.set.clips.get("4:0");
    this.now = { room: clip.room, act: clip.act };
    this.gen = frames(this.set, clip);
    clearTimeout(this.timer);
    const tick = () => {
      const r = this.gen.next();
      if (r.done) { if (this.onEnd) this.onEnd(this.now); return; }
      this.paint(r.value);
      this.timer = setTimeout(tick, this.set.step);
    };
    tick();
  }
  stop() { clearTimeout(this.timer); }
}

// the goddess's altar: her icon (the {8/2} star of ESPER's HOME ring) over a draped table, five candles. favour 0..100
// lights the candles; cold (dormant): the icon in the dim line, the candles out
// a sigil: her {8/2} star's eight points crossed by straight strokes (a path from point to point, never to the next
// one), with ticks off its ends, a point boxed, a dot at the heart: sharp, pixel lines. Pixel offsets around its
// middle; rnd: a 0..1 source.
export function makeSigil(rnd = Math.random, r = 5) {
  const P = (i) => [Math.round(r * Math.cos(i * Math.PI / 4 - Math.PI / 2)), Math.round(r * Math.sin(i * Math.PI / 4 - Math.PI / 2))];
  const set = new Set(), put = (x, y) => set.add(`${x},${y}`);
  const line = ([x0, y0], [x1, y1]) => {
    const n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0)) || 1;
    for (let k = 0; k <= n; k++) put(Math.round(x0 + (x1 - x0) * k / n), Math.round(y0 + (y1 - y0) * k / n));
  };
  let a = Math.floor(rnd() * 8);
  const ends = [a], strokes = 4 + Math.floor(rnd() * 3);
  for (let s = 0; s < strokes; s++) {                        // the path: crossings through the star
    const b = (a + 2 + Math.floor(rnd() * 5)) % 8;
    line(P(a), P(b));
    a = b; ends.push(b);
  }
  for (const e of [ends[0], ends.at(-1)]) {                  // ticks off the two ends, outward or across
    const [x, y] = P(e), [ox, oy] = [Math.sign(x), Math.sign(y)];
    if (rnd() < 0.5) line([x, y], [x + ox * 2, y + oy * 2]);
    else line([x - oy, y + ox], [x + oy, y - ox]);
  }
  if (rnd() < 0.5) { const [x, y] = P(ends[Math.floor(rnd() * ends.length)]); line([x - 1, y - 1], [x + 1, y - 1]); line([x + 1, y - 1], [x + 1, y + 1]); line([x + 1, y + 1], [x - 1, y + 1]); line([x - 1, y + 1], [x - 1, y - 1]); }
  if (rnd() < 0.5) put(0, 0);
  if (rnd() < 0.35) { const k = Math.floor(rnd() * 8); line(P(k), P((k + 4) % 8)); }   // (a bar straight through)
  return [...set].map((k) => k.split(",").map(Number));
}

export class Altar {
  constructor(canvas) {
    this.cv = canvas; this.W = 120; this.H = 52;
    canvas.width = this.W; canvas.height = this.H;
    this.ctx = canvas.getContext("2d");
    this.img = this.ctx.createImageData(this.W, this.H);
    this.px = new Uint8Array(this.W * this.H);
    this.favour = 0; this.cold = false; this.pal = null; this.t = 0; this.sigils = [];
    this.timer = setInterval(() => { this.t++; this.tick(); this.draw(); }, 140);
  }
  theme(t) { this.pal = housePalette(t); this.draw(); }
  set(favour, cold) { this.favour = favour; this.cold = cold; if (cold) this.sigils = []; this.draw(); }
  dot(x, y, c) { x = Math.round(x); y = Math.round(y); if (x >= 0 && y >= 0 && x < this.W && y < this.H) this.px[y * this.W + x] = c; }
  line(x0, y0, x1, y1, c) {
    const n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0)) || 1;
    for (let i = 0; i <= n; i++) this.dot(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, c);
  }
  // happy (favour 60 and up): sigils come and go around her, more the happier, drifting up as they fade
  tick() {
    this.sigils = this.sigils.filter((g) => g.age++ < g.life);
    const most = this.cold || this.favour < 60 ? 0 : this.favour >= 90 ? 5 : this.favour >= 75 ? 3 : 2;
    if (this.sigils.length >= most || Math.random() > 0.12) return;
    for (let tries = 0; tries < 8; tries++) {
      const left = Math.random() < 0.5, x = left ? 9 + Math.random() * 22 : 89 + Math.random() * 22;
      const y = 7 + Math.random() * 17;             // (above the candles)
      if (this.sigils.some((g) => Math.hypot(g.x - x, g.y - y) < 15)) continue;
      this.sigils.push({ x, y, age: 0, life: 34 + Math.floor(Math.random() * 20), pts: makeSigil() });
      return;
    }
  }
  draw() {
    if (!this.pal) return;
    const { px } = this, lit = this.cold ? 0 : Math.min(5, Math.ceil(this.favour / 20)), cx = 60, cy = 20;
    px.fill(0);
    // rays, slowly turning, when she is warm
    if (!this.cold && this.favour >= 50)
      for (let i = 0; i < 8; i++) {
        const a = i * Math.PI / 4 + this.t * 0.01;
        for (let r = 22; r < 30; r += 2) if ((r + this.t) % 6) this.dot(cx + r * Math.cos(a), cy + r * Math.sin(a), 1);
      }
    // the glow: dotted rings, more as favour grows
    const rings = this.cold ? 0 : this.favour >= 80 ? 3 : this.favour >= 50 ? 2 : this.favour >= 20 ? 1 : 0;
    for (let k = 0; k < rings; k++) {
      const r = 14 + k * 3, n = 44 + k * 10;
      for (let i = 0; i < n; i++) if ((i + this.t + k) % 3) this.dot(cx + r * Math.cos(i * 2 * Math.PI / n), cy + r * Math.sin(i * 2 * Math.PI / n), k ? 2 : 3);
    }
    // the {8/2} star: two squares
    const ic = this.cold ? 2 : 6, r = 11;
    for (const a0 of [0, Math.PI / 4]) {
      const pts = [0, 1, 2, 3].map((i) => [cx + r * Math.cos(a0 + i * Math.PI / 2), cy + r * Math.sin(a0 + i * Math.PI / 2)]);
      for (let i = 0; i < 4; i++) this.line(pts[i][0], pts[i][1], pts[(i + 1) % 4][0], pts[(i + 1) % 4][1], ic);
    }
    this.dot(cx, cy, this.cold ? 2 : 8);
    // the sigils: in, held, out (dim, bright, dim), rising a pixel every 10 ticks
    for (const g of this.sigils) {
      const f = g.age / g.life, c = f < 0.12 ? 2 : f < 0.25 ? 3 : f < 0.7 ? (f > 0.4 && f < 0.48 ? 7 : 6) : f < 0.85 ? 3 : 2;
      const y = g.y - Math.floor(g.age / 10);
      for (const [dx, dy] of g.pts) this.dot(g.x + dx, y + dy, c);
    }
    // the table and its drape
    const T = 38;
    for (let x = 22; x <= 98; x++) { this.dot(x, T, 6); this.dot(x, T + 1, 4); }
    for (let y = T + 2; y <= 51; y++) { this.dot(26, y, 4); this.dot(94, y, 4); }
    for (let x = 28; x <= 92; x += 4) this.line(x, T + 2, x + 1, T + 6 + ((x >> 2) & 1), 2);
    // five candles: wax, wick, a flame that flickers
    [32, 44, 60, 76, 88].forEach((x, i) => {
      const h = i === 2 ? 2 : i % 2 ? 6 : 4, top = T - 1 - h;
      for (let y = top; y <= T - 1; y++) { this.dot(x, y, 5); this.dot(x + 1, y, 4); }
      this.dot(x, top - 1, 1);
      const on = [2, 1, 3, 0, 4].indexOf(i) < lit;
      if (on) {
        const f = (this.t + i * 3) % 4;
        this.dot(x + (f === 1 ? 1 : 0), top - 2, 7); this.dot(x, top - 3, f === 3 ? 8 : 7);
        if (f !== 2) this.dot(x + (f === 0 ? 1 : 0), top - 4, 8);
      }
    });
    const d = this.img.data;
    for (let i = 0; i < px.length; i++) {
      const c = this.pal[px[i]];
      d[i * 4] = c[0]; d[i * 4 + 1] = c[1]; d[i * 4 + 2] = c[2]; d[i * 4 + 3] = 255;
    }
    this.ctx.putImageData(this.img, 0, 0);
  }
}
