// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the firmament drawn. graph.js's chart on a canvas in ESPER's pixels: threads as her eight-pointed
// stars (bigger the more they hold), papers as small square points, the highlights between as lines; what is on
// the altar glows; papers speaking to each other (the oracle's pairs) flicker; the Hearth's suggestions are faint
// dotted lines. Drag to move, pinch to zoom, tap a star to choose it, double tap to see it all again.
import { nearest } from "./graph.js";

const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim() || "#f00";

export class Firmament {
  // on: {select(node|null)}
  constructor(cv, on = {}) {
    this.cv = cv; this.on = on; this.graph = { nodes: [], edges: [] }; this.pos = {}; this.sel = null;
    this.view = { s: 1, x: 0, y: 0 }; this.raf = 0; this.t = 0; this.live = false;
    this.ro = new ResizeObserver(() => this.size());
    this.ro.observe(cv);
    this.gestures();
  }
  set(graph, pos) {
    this.graph = graph; this.pos = pos; this.byId = new Map(graph.nodes.map((n) => [n.id, n]));
    if (this.sel && !this.byId.has(this.sel)) this.sel = null;
    this.size();
  }
  start() { this.live = true; this.size(); const tick = (t) => { if (!this.live) return; if (t - this.t > 90) { this.t = t; this.draw(t); } this.raf = requestAnimationFrame(tick); }; this.raf = requestAnimationFrame(tick); }
  stop() { this.live = false; cancelAnimationFrame(this.raf); }
  size() {
    const r = this.cv.getBoundingClientRect(), d = Math.min(devicePixelRatio || 1, 3);
    if (!r.width) return;
    this.cv.width = Math.round(r.width * d); this.cv.height = Math.round(r.height * d);
    this.d = d; this.px = Math.max(2, Math.round(2 * d));           // (one of ESPER's pixels, in canvas pixels)
    this.draw(performance.now());
  }
  reset() { this.view = { s: 1, x: 0, y: 0 }; this.draw(performance.now()); }
  // a node's place on the canvas: the chart's -1..1 fitted to the shorter side, then the view
  at(id) {
    const [u, v] = this.pos[id] || [0, 0], W = this.cv.width, H = this.cv.height, [Rx, Ry] = this.radii();
    return [W / 2 + (u * Rx + this.view.x * this.d) * this.view.s, H / 2 + (v * Ry + this.view.y * this.d) * this.view.s];
  }
  // the chart's reach across and down: a tall phone's height used too, not stretched past half again the width
  radii() {
    const W = this.cv.width, H = this.cv.height, Rx = Math.min(W, H * 1.2) * 0.40;
    return [Rx, Math.min(H * 0.36, Rx * 1.5)];
  }
  unproject(cx, cy) {                                              // (client px -> chart units)
    const r = this.cv.getBoundingClientRect(), W = this.cv.width, H = this.cv.height, [Rx, Ry] = this.radii();
    const X = (cx - r.left) * this.d, Y = (cy - r.top) * this.d;
    return [((X - W / 2) / this.view.s - this.view.x * this.d) / Rx, ((Y - H / 2) / this.view.s - this.view.y * this.d) / Ry];
  }
  neighbours(id) {
    const s = new Set();
    for (const e of this.graph.edges) { if (e.a === id) s.add(e.b); if (e.b === id) s.add(e.a); }
    return s;
  }

  draw(t) {
    const c = this.cv.getContext("2d"), W = this.cv.width, H = this.cv.height, P = this.px;
    if (!W) return;
    const col = { bg: css("--bg"), fr: css("--fr"), tx: css("--tx"), line: css("--line"), dim: css("--dim"), mid: css("--mid"), rose: css("--rose1"), t1: css("--t1"), t2: css("--t2"), rose2: css("--rose2") };
    c.fillStyle = col.bg; c.fillRect(0, 0, W, H);
    // dust: the same few pixels each time, a few of them breathing
    let a = 1234567;
    const r = () => ((a = (a * 1103515245 + 12345) >>> 0) / 4294967296);
    for (let i = 0; i < Math.round((W * H) / (9000 * this.d * this.d)); i++) {
      const x = Math.floor((r() * W) / P) * P, y = Math.floor((r() * H) / P) * P, k = r();
      c.fillStyle = k < 0.06 && Math.sin(t / 700 + i) > 0.6 ? col.mid : col.line;
      c.fillRect(x, y, P, P);
    }
    const near = this.sel ? this.neighbours(this.sel) : null, lit = (id) => !this.sel || id === this.sel || near.has(id);
    // the lines
    for (const e of this.graph.edges) {
      const [x1, y1] = this.at(e.a), [x2, y2] = this.at(e.b), on = this.sel && (e.a === this.sel || e.b === this.sel);
      if (e.kind === "lends") this.line(c, x1, y1, x2, y2, on ? col.fr : this.sel ? col.line : col.mid, 1, Math.min(3, e.n));
      else if (e.kind === "pair") this.line(c, x1, y1, x2, y2, Math.sin(t / 260 + x1) > 0 ? col.t1 : col.dim, 3, 1);
      else this.line(c, x1, y1, x2, y2, on ? col.t2 : col.mid, 5, 1);
    }
    // the points and stars
    const labels = [];
    for (const n of this.graph.nodes) {
      const [x, y] = this.at(n.id), L = lit(n.id), S = n.id === this.sel;
      if (n.kind === "thread") {
        const rad = Math.min(7, 2 + Math.round(Math.sqrt(n.n) * 1.3));
        if (n.offered) this.halo(c, x, y, rad + 3, Math.sin(t / 400 + rad) > -0.3 ? col.t1 : col.dim);
        this.star(c, x, y, rad, S ? col.tx : L ? col.t2 : col.dim, S || n.offered ? col.fr : null);
        if (L) labels.push([n.label, x, y + (rad + 3) * P, S ? col.tx : col.t2, true]);
      } else {
        const s = n.n > 6 ? 2 : 1;
        if (n.offered) this.halo(c, x, y, s + 2, Math.sin(t / 400 + x) > -0.3 ? col.t1 : col.dim);
        c.fillStyle = S ? col.tx : L ? col.rose : col.line;
        c.fillRect(Math.round(x / P - s) * P, Math.round(y / P - s) * P, s * 2 * P, s * 2 * P);
        if (S || (this.sel && near.has(n.id)) || this.graph.nodes.length <= 14) labels.push([short(n.label), x, y + (s + 2) * P, S ? col.tx : col.rose2, false]);
      }
    }
    c.textAlign = "center"; c.textBaseline = "top";
    for (const [s, x, y, colr, big] of labels) {
      c.font = `${big ? 600 : 400} ${Math.round((big ? 12 : 11) * this.d)}px "Pixelify Sans", sans-serif`;
      c.fillStyle = col.bg; const w = c.measureText(s).width;
      c.fillRect(x - w / 2 - 2 * this.d, y - this.d, w + 4 * this.d, (big ? 14 : 13) * this.d);
      c.fillStyle = colr; c.fillText(s, x, y);
    }
  }
  // a pixel line: dotted every `gap` pixels (1: solid); thicker for a paper that lends more
  line(c, x1, y1, x2, y2, colr, gap, w) {
    const P = this.px, n = Math.max(1, Math.round(Math.hypot(x2 - x1, y2 - y1) / P)), q = w > 2 ? P : Math.max(1, Math.round(P / 2));
    c.fillStyle = colr;
    for (let i = 0; i <= n; i += gap) { const k = i / n; c.fillRect(Math.round((x1 + (x2 - x1) * k) / q) * q, Math.round((y1 + (y2 - y1) * k) / q) * q, q, q); }
  }
  // her {8/2} star in pixels: a cross and a saltire, a box at the heart
  star(c, x, y, r, colr, core) {
    const P = this.px, X = Math.round(x / P), Y = Math.round(y / P);
    c.fillStyle = colr;
    for (let i = -r; i <= r; i++) {
      c.fillRect((X + i) * P, Y * P, P, P); c.fillRect(X * P, (Y + i) * P, P, P);
      const j = Math.round(i * 0.7);
      c.fillRect((X + j) * P, (Y + j) * P, P, P); c.fillRect((X + j) * P, (Y - j) * P, P, P);
    }
    c.fillRect((X - 1) * P, (Y - 1) * P, 3 * P, 3 * P);
    if (core) { c.fillStyle = core; c.fillRect(X * P, Y * P, P, P); }
  }
  halo(c, x, y, r, colr) {
    const P = this.px, X = Math.round(x / P), Y = Math.round(y / P);
    c.fillStyle = colr;
    for (let k = 0; k < 16; k++) { const a = (k / 16) * Math.PI * 2; c.fillRect(Math.round(X + Math.cos(a) * r) * P, Math.round(Y + Math.sin(a) * r) * P, P, P); }
  }

  gestures() {
    const cv = this.cv, pts = new Map();
    let pinch = null, moved = false, last = null;
    cv.addEventListener("pointerdown", (e) => {
      pts.set(e.pointerId, { x: e.clientX, y: e.clientY, x0: e.clientX, y0: e.clientY });
      try { cv.setPointerCapture(e.pointerId); } catch { /* (gone) */ }
      if (pts.size === 1) moved = false;
      if (pts.size === 2) { const [a, b] = [...pts.values()]; pinch = { d: Math.hypot(a.x - b.x, a.y - b.y), s: this.view.s }; }
    });
    cv.addEventListener("pointermove", (e) => {
      const p = pts.get(e.pointerId);
      if (!p) return;
      const dx = e.clientX - p.x, dy = e.clientY - p.y;
      p.x = e.clientX; p.y = e.clientY;
      if (Math.hypot(p.x - p.x0, p.y - p.y0) > 8) moved = true;
      if (pinch && pts.size === 2) {
        const [a, b] = [...pts.values()];
        this.view.s = Math.min(6, Math.max(0.6, pinch.s * Math.hypot(a.x - b.x, a.y - b.y) / pinch.d));
      } else if (pts.size === 1 && moved) { this.view.x += dx / this.view.s; this.view.y += dy / this.view.s; }
      this.draw(performance.now());
    });
    const up = (e) => {
      const had = pts.has(e.pointerId);
      pts.delete(e.pointerId);
      if (pts.size < 2) pinch = null;
      if (!had || pts.size || moved || e.type === "pointercancel") return;
      const now = e.timeStamp;
      if (last && now - last.t < 330 && Math.hypot(e.clientX - last.x, e.clientY - last.y) < 30) { last = null; this.reset(); this.choose(null); return; }
      last = { t: now, x: e.clientX, y: e.clientY };
      const [Rx, Ry] = this.radii(), p = this.unproject(e.clientX, e.clientY), sq = {};
      for (const [id, [x, y]] of Object.entries(this.pos)) sq[id] = [x * Rx, y * Ry];
      this.choose(nearest(sq, p[0] * Rx, p[1] * Ry, (26 * this.d) / this.view.s));
    };
    cv.addEventListener("pointerup", up);
    cv.addEventListener("pointercancel", up);
    cv.addEventListener("wheel", (e) => { e.preventDefault(); this.view.s = Math.min(6, Math.max(0.6, this.view.s * Math.exp(-e.deltaY / 400))); this.draw(performance.now()); }, { passive: false });
  }
  choose(id) {
    this.sel = id;
    this.draw(performance.now());
    this.on.select?.(id ? this.byId.get(id) : null);
  }
}
const short = (s) => { const t = String(s || "").split(/[:.?!]/)[0].trim(); return t.length > 28 ? t.slice(0, 27) + "…" : t; };
