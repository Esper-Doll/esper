// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the reader. A PDF drawn by pdf.js (vendor/pdfjs, Mozilla, Apache-2.0; loaded only when a paper is
// opened), page by page as they scroll near, with its text laid over each page to select. A selection becomes a mark
// (a highlight): its page, its text, its rects in the page's own PDF units (origin bottom left), as Zotero keeps
// annotations (zotero.js annotationOf). Pages far from view are let go (a phone's memory).
// Zoom is the reader's own (pinch, or setZoom): the pages laid out wider and drawn again sharp at the new size, so the
// bars over them never zoom with them. A double tap off the text: on.tap2(); the contents and search are here too.
const BASE = new URL("./vendor/pdfjs/", import.meta.url).href;
let lib = null;
async function pdfjs() {
  if (!lib) {
    lib = await import("./vendor/pdfjs/pdf.min.mjs");
    lib.GlobalWorkerOptions.workerSrc = BASE + "pdf.worker.min.mjs";
  }
  return lib;
}

// the colours a mark may take: ESPER's names, Zotero's own colours (so they mean the same there)
export const COLOURS = [
  { name: "yellow", hex: "#ffd400" }, { name: "rose", hex: "#e56eee" },
  { name: "cyan", hex: "#2ea8e5" }, { name: "green", hex: "#5fb236" },
];
export const ZOOM_MIN = 1, ZOOM_MAX = 5;
const PIXELS = 10e6;                                       // (the most canvas pixels one page may take: a phone's memory)

// a selection's client rects on one page as PDF rects, one a line: [x1, y1, x2, y2], x1 < x2, y1 < y2
export function lineRects(rects) {
  const lines = [];
  for (const r of [...rects].sort((a, b) => b[3] - a[3] || a[0] - b[0])) {
    const l = lines.find((q) => Math.min(q[3], r[3]) - Math.max(q[1], r[1]) > 0.5 * Math.min(q[3] - q[1], r[3] - r[1]));
    if (l) l[0] = Math.min(l[0], r[0]), l[1] = Math.min(l[1], r[1]), l[2] = Math.max(l[2], r[2]), l[3] = Math.max(l[3], r[3]);
    else lines.push([...r]);
  }
  return lines.filter((r) => r[2] - r[0] > 0.5 && r[3] - r[1] > 0.5).sort((a, b) => b[3] - a[3]);
}

// how sharp a page may be drawn: the screen's own density, less if the page would take more than `budget` pixels
export function density(cssW, cssH, dpr, budget = PIXELS) {
  const d = Math.max(1, dpr || 1);
  return cssW * cssH * d * d <= budget ? d : Math.max(0.5, Math.sqrt(budget / (cssW * cssH)));
}

// a page's text, for search: one string (items joined by spaces, folded to lower case) and where each item starts
export function pageText(items) {
  let s = "";
  const at = [];
  for (const t of items) { at.push(s.length); s += (t.str || "") + (t.hasEOL ? "\n" : " "); }
  return { s: s.toLowerCase().replace(/\s/g, " "), at };
}
// every place q is found in a page's text: [{from, to}] (char offsets), at most `max`
export function findIn(text, q, max = 200) {
  const out = [], n = q.toLowerCase().replace(/\s+/g, " ").trim();
  if (n.length < 2) return out;
  for (let i = text.s.indexOf(n); i >= 0 && out.length < max; i = text.s.indexOf(n, i + n.length)) out.push({ from: i, to: i + n.length });
  return out;
}
// the PDF rects of chars from..to of a page's text: one per item it crosses, cut in proportion to the chars
export function hitRects(items, text, from, to) {
  const out = [];
  for (let k = 0; k < items.length; k++) {
    const a = text.at[k], len = (items[k].str || "").length, b = a + len;
    if (b <= from || a >= to || !len) continue;
    const t = items[k].transform, h = items[k].height || Math.hypot(t[2], t[3]) || 10, w = items[k].width || 0;
    const x = t[4], y = t[5], u = Math.max(0, from - a) / len, v = Math.min(len, to - a) / len;
    out.push([x + w * u, y - h * 0.22, x + w * v, y + h * 0.95]);
  }
  return out;
}

export class Reader {
  // root: the scrolling element; on: {select(sel|null), tapMark(mark), page(i, n), tap2(), zoom(z), scrolled(dy)}
  constructor(root, on = {}) {
    this.root = root; this.on = on; this.pdf = null; this.pages = []; this.marks = []; this.live = new Set();
    this.zoom = 1; this.hits = []; this.flash = null; this.texts = new Map(); this.gap = 8; this.hush = 0;   // (gap: room left above a page gone to; hush: scrolls of its own, not the reader's)
    this.box = document.createElement("div");
    this.box.className = "pages";
    root.append(this.box);
    this.io = new IntersectionObserver((es) => {
      for (const e of es) {
        const i = Number(e.target.dataset.i);
        if (e.isIntersecting) this.draw(i); else this.forget(i);
      }
    }, { root, rootMargin: "800px 400px" });
    this.vis = new Map();                                // (page -> how much of it shows: the page is the one most in view)
    this.seen = new IntersectionObserver((es) => {
      for (const e of es) this.vis.set(Number(e.target.dataset.i), e.isIntersecting ? e.intersectionRatio : 0);
      let best = -1, r = 0;
      for (const [i, v] of this.vis) if (v > r) best = i, r = v;
      if (best >= 0 && best !== this.at) { this.at = best; this.on.page?.(best, this.pages.length); }
    }, { root, threshold: [0, 0.1, 0.25, 0.5, 0.75, 1] });
    document.addEventListener("selectionchange", () => {
      clearTimeout(this.selT);
      this.selT = setTimeout(() => this.on.select?.(this.selection()), 250);
    });
    // the width changed (turned, resized): the pages drawn again for it
    let w = 0;
    new ResizeObserver(() => {
      if (root.clientWidth === w) return;
      w = root.clientWidth;
      clearTimeout(this.rsT); this.rsT = setTimeout(() => this.redraw(), 200);
    }).observe(root);
    let y = 0;
    root.addEventListener("scroll", () => { const d = root.scrollTop - y; y = root.scrollTop; if (!this.pinch && performance.now() > this.hush) this.on.scrolled?.(d); }, { passive: true });
    this.gestures();
  }

  /* ------------------------------------------------ touch: pinch to zoom, a double tap off the text */
  gestures() {
    const root = this.root, pts = new Map();
    let tap = null, moved = false, many = false;
    const mid = () => { const [a, b] = [...pts.values()], r = root.getBoundingClientRect(); return { x: (a.x + b.x) / 2 - r.left, y: (a.y + b.y) / 2 - r.top, d: Math.hypot(a.x - b.x, a.y - b.y) }; };
    root.addEventListener("pointerdown", (e) => {
      if (this.area && e.isPrimary && this.boxStart(e)) return;
      pts.set(e.pointerId, { x: e.clientX, y: e.clientY, x0: e.clientX, y0: e.clientY });
      if (pts.size === 1) moved = false, many = false;
      if (pts.size === 2 && e.pointerType === "touch") {
        many = true;
        const m = mid();
        this.pinch = { ...m, px: root.scrollLeft + m.x - this.box.offsetLeft, py: root.scrollTop + m.y - this.box.offsetTop, s: 1 };
        this.box.style.transformOrigin = `${this.pinch.px}px ${this.pinch.py}px`;
        getSelection().removeAllRanges();
      }
    });
    root.addEventListener("pointermove", (e) => {
      if (this.drag) { this.boxMove(e); return; }
      const p = pts.get(e.pointerId);
      if (!p) return;
      p.x = e.clientX, p.y = e.clientY;
      if (Math.hypot(p.x - p.x0, p.y - p.y0) > 12) moved = true;
      if (this.pinch && pts.size === 2) {
        const z = Math.min(ZOOM_MAX, Math.max(ZOOM_MIN, this.zoom * mid().d / this.pinch.d));
        this.pinch.s = z / this.zoom;
        this.box.style.transform = `scale(${this.pinch.s})`;
      }
    });
    const up = (e) => {
      if (this.drag) { this.boxEnd(e.type !== "pointercancel"); return; }
      const p = pts.get(e.pointerId);
      pts.delete(e.pointerId);
      if (this.pinch && pts.size < 2) {
        const { x, y, s } = this.pinch;
        this.pinch = null;
        this.box.style.transform = "";
        this.setZoom(this.zoom * s, x, y);
        return;
      }
      if (!p || pts.size || many || moved || e.type === "pointercancel") return;
      const off = !e.target.closest?.(".textLayer span, button, a, input, textarea");
      const now = e.timeStamp;
      if (off && tap && now - tap.t < 330 && Math.hypot(e.clientX - tap.x, e.clientY - tap.y) < 40) { tap = null; this.on.tap2?.(); }
      else tap = off ? { t: now, x: e.clientX, y: e.clientY } : null;
    };
    root.addEventListener("pointerup", up);
    root.addEventListener("pointercancel", up);
    // (a pinch the browser would take for its own zoom: the reader's instead; ctrl + wheel on a computer too)
    root.addEventListener("touchmove", (e) => { if (e.touches.length > 1) e.preventDefault(); }, { passive: false });
    root.addEventListener("wheel", (e) => {
      if (!e.ctrlKey) return;
      e.preventDefault();
      const r = root.getBoundingClientRect();
      this.setZoom(this.zoom * Math.exp(-e.deltaY / 300), e.clientX - r.left, e.clientY - r.top);
    }, { passive: false });
  }
  // area mode: a drag on a page draws a box (a figure, a table) and hands it on as a mark to be: on.area(sel)
  setArea(on) { this.area = !!on; this.root.classList.toggle("area", this.area); if (!on && this.drag) this.boxEnd(false); }
  boxStart(e) {
    const pg = e.target.closest?.(".pg"), i = pg ? Number(pg.dataset.i) : -1, p = this.pages[i];
    if (!p?.vp) return false;
    const b = pg.getBoundingClientRect();
    this.drag = { i, x0: e.clientX - b.left, y0: e.clientY - b.top, x: e.clientX - b.left, y: e.clientY - b.top, el: document.createElement("div") };
    this.drag.el.className = "draft";
    pg.querySelector(".mk").append(this.drag.el);
    try { this.root.setPointerCapture(e.pointerId); } catch { /* (a pointer that has gone) */ }
    e.preventDefault();
    this.boxMove(e);
    return true;
  }
  boxMove(e) {
    const d = this.drag, b = this.pages[d.i].el.getBoundingClientRect();
    d.x = Math.max(0, Math.min(b.width, e.clientX - b.left)); d.y = Math.max(0, Math.min(b.height, e.clientY - b.top));
    d.el.style.cssText = `left:${Math.min(d.x, d.x0)}px;top:${Math.min(d.y, d.y0)}px;width:${Math.abs(d.x - d.x0)}px;height:${Math.abs(d.y - d.y0)}px`;
  }
  boxEnd(keep) {
    const d = this.drag;
    this.drag = null;
    d.el.remove();
    const p = this.pages[d.i], l = Math.min(d.x, d.x0), t = Math.min(d.y, d.y0), w = Math.abs(d.x - d.x0), h = Math.abs(d.y - d.y0);
    if (!keep || w < 14 || h < 14 || !p?.vp) return;
    const [x1, y1] = p.vp.convertToPdfPoint(l, t + h), [x2, y2] = p.vp.convertToPdfPoint(l + w, t);
    let thumb = "";
    const cv = p.el.querySelector("canvas");
    if (cv) try {
      const k = cv.width / p.el.clientWidth, out = document.createElement("canvas"), f = Math.min(1, 360 / (w * k));
      out.width = Math.max(1, Math.round(w * k * f)); out.height = Math.max(1, Math.round(h * k * f));
      out.getContext("2d").drawImage(cv, l * k, t * k, w * k, h * k, 0, 0, out.width, out.height);
      thumb = out.toDataURL("image/jpeg", 0.75);
    } catch { /* (no picture: the box is kept all the same) */ }
    this.on.area?.({ page: d.i, pageLabel: p.label, pageHeight: p.h, rects: [[Math.min(x1, x2), Math.min(y1, y2), Math.max(x1, x2), Math.max(y1, y2)]], text: "", offset: 0, type: "image", thumb });
  }
  // zoom to z (1: the page fits the width), the point fx, fy (in the reader's box) kept where it is
  setZoom(z, fx = this.root.clientWidth / 2, fy = this.root.clientHeight / 2) {
    z = Math.min(ZOOM_MAX, Math.max(ZOOM_MIN, Math.round(z * 100) / 100));
    const s = z / this.zoom;
    if (Math.abs(s - 1) < 0.005) return;
    this.hush = performance.now() + 400;
    const bx = this.box.offsetLeft, by = this.box.offsetTop;
    const px = this.root.scrollLeft + fx - bx, py = this.root.scrollTop + fy - by;
    this.zoom = z;
    this.box.style.setProperty("--z", String(z));
    this.root.scrollLeft = px * s + bx - fx;
    this.root.scrollTop = py * s + by - fy;
    this.redraw();
    this.on.zoom?.(z);
  }
  redraw() { for (const i of this.live) this.draw(i, true); }

  /* ------------------------------------------------ the document */
  async open(bytes, marks = [], at = 0, y = null) {
    this.close();
    const P = await pdfjs();
    this.task = P.getDocument({
      data: bytes.slice(0), standardFontDataUrl: BASE + "standard_fonts/", cMapUrl: BASE + "cmaps/", cMapPacked: true,
      wasmUrl: BASE + "wasm/", iccUrl: BASE + "iccs/", isEvalSupported: false, enableScripting: false,
    });
    this.pdf = await this.task.promise;
    const labels = await this.pdf.getPageLabels().catch(() => null), first = await this.pdf.getPage(1);
    const v1 = first.getViewport({ scale: 1 });
    this.marks = marks;
    for (let i = 0; i < this.pdf.numPages; i++) {
      const d = document.createElement("div");
      d.className = "pg"; d.dataset.i = i;
      d.style.aspectRatio = `${v1.width} / ${v1.height}`;
      d.innerHTML = '<div class="tint"></div><div class="mk"></div>';
      this.box.append(d);
      this.pages.push({ el: d, label: labels ? labels[i] : String(i + 1), w: v1.width, h: v1.height, text: "", gen: 0 });
      this.io.observe(d); this.seen.observe(d);
    }
    if (at > 0 || y != null) requestAnimationFrame(() => this.go(at, y));
    return { pages: this.pdf.numPages, info: (await this.pdf.getMetadata().catch(() => null))?.info || {} };
  }
  close() {
    this.io.disconnect(); this.seen.disconnect();
    for (const p of this.pages) p.job?.cancel();
    if (this.task) this.task.destroy();                  // (the document, its worker: let go)
    this.task = null;
    this.pdf = null; this.pages = []; this.live.clear(); this.vis.clear(); this.texts.clear(); this.at = -1;
    this.hits = []; this.flash = null; this.box.textContent = "";
    this.zoom = 1; this.box.style.setProperty("--z", "1"); this.root.scrollLeft = 0;
  }
  // to page i; y (PDF units from the bottom, as marks keep them) put near the top of the view
  go(i, y = null) {
    const p = this.pages[i];
    if (!p) return;
    this.hush = performance.now() + 400;
    const top = this.box.offsetTop + p.el.offsetTop, inside = y == null ? 0 : (1 - y / p.h) * p.el.clientHeight;
    this.root.scrollTop = top + inside - (y == null ? this.gap : this.root.clientHeight * 0.3);
  }
  async draw(i, again = false) {
    const p = this.pages[i];
    if (!p || !this.pdf || (this.live.has(i) && !again)) return;
    this.live.add(i);
    const gen = ++p.gen;
    const P = await pdfjs(), page = await this.pdf.getPage(i + 1), v1 = page.getViewport({ scale: 1 });
    if (!this.live.has(i) || p.gen !== gen) return;
    p.w = v1.width, p.h = v1.height, p.el.style.aspectRatio = `${v1.width} / ${v1.height}`;
    const scale = p.el.clientWidth / v1.width, vp = page.getViewport({ scale });
    const dpr = density(vp.width, vp.height, devicePixelRatio);
    const cv = document.createElement("canvas");
    cv.width = Math.floor(vp.width * dpr), cv.height = Math.floor(vp.height * dpr);
    p.job?.cancel();
    p.job = page.render({ canvasContext: cv.getContext("2d"), viewport: vp, transform: dpr !== 1 ? [dpr, 0, 0, dpr, 0, 0] : null });
    try { await p.job.promise; } catch { return; }       // (cancelled: a newer drawing is on its way)
    if (!this.live.has(i) || p.gen !== gen) return;
    p.el.querySelector("canvas")?.remove();              // (the old drawing kept until the new one is ready: no flash)
    p.el.prepend(cv);
    p.vp = vp, p.scale = scale;
    const content = p.content || (p.content = await page.getTextContent());
    if (!this.live.has(i) || p.gen !== gen) return;
    p.text = content.items.map((t) => t.str).join(" ");
    const tl = document.createElement("div");
    tl.className = "textLayer";
    tl.style.setProperty("--total-scale-factor", String(scale)); tl.style.setProperty("--scale-factor", String(scale));
    await new P.TextLayer({ textContentSource: content, container: tl, viewport: vp }).render().catch(() => {});
    if (p.gen !== gen) return;
    p.el.querySelector(".textLayer")?.remove();
    p.el.insertBefore(tl, p.el.querySelector(".mk"));
    this.paintMarks(i);
  }
  forget(i) {
    const p = this.pages[i];
    if (!p || !this.live.has(i)) return;
    this.live.delete(i);
    p.gen++; p.job?.cancel(); p.content = null;
    p.el.querySelector("canvas")?.remove(); p.el.querySelector(".textLayer")?.remove();
  }
  box1(p, r) {                                           // (a PDF rect as left/top/width/height on its page)
    const [a, b] = [p.vp.convertToViewportPoint(r[0], r[3]), p.vp.convertToViewportPoint(r[2], r[1])];
    return `left:${Math.min(a[0], b[0])}px;top:${Math.min(a[1], b[1])}px;width:${Math.abs(b[0] - a[0])}px;height:${Math.abs(b[1] - a[1])}px`;
  }
  paintMarks(i) {
    const p = this.pages[i];
    if (!p || !p.vp) return;
    const mk = p.el.querySelector(".mk");
    mk.textContent = "";
    for (const m of this.marks.filter((x) => x.page === i)) for (const r of m.rects) {
      const d = document.createElement("button");
      d.className = "hl" + (m.type === "image" ? " box" : "") + (m.fromZotero ? " z" : "") + (this.flash === m.id ? " flash" : "");
      d.style.cssText = `${this.box1(p, r)};--c:${m.color || "#ffd400"}`;
      d.setAttribute("aria-label", m.type === "image" ? "a figure you boxed" : `highlight: ${(m.text || "").slice(0, 60)}`);
      d.onclick = (e) => { e.stopPropagation(); this.on.tapMark?.(m); };
      mk.append(d);
    }
    for (const h of this.hits.filter((x) => x.page === i)) for (const r of h.rects) {
      const d = document.createElement("div");
      d.className = "hit" + (h === this.hit ? " now" : "");
      d.style.cssText = this.box1(p, r);
      mk.append(d);
    }
  }
  setMarks(marks) { this.marks = marks; for (const i of this.live) this.paintMarks(i); }
  // a mark shown: its page, it near the top, a pulse on it
  show(m) {
    this.flash = m.id;
    this.go(m.page, m.rects?.[0]?.[3] ?? null);
    for (const i of this.live) this.paintMarks(i);
    clearTimeout(this.flT); this.flT = setTimeout(() => { this.flash = null; for (const i of this.live) this.paintMarks(i); }, 2600);
  }

  /* ------------------------------------------------ contents, search */
  // the PDF's own contents: [{title, page, depth}] (empty if it has none)
  async outline() {
    if (!this.pdf) return [];
    const raw = await this.pdf.getOutline().catch(() => null), out = [];
    const walk = async (list, depth) => {
      for (const o of list || []) {
        let page = -1;
        try {
          const dest = typeof o.dest === "string" ? await this.pdf.getDestination(o.dest) : o.dest;
          if (Array.isArray(dest) && dest[0] != null) page = typeof dest[0] === "number" ? dest[0] : await this.pdf.getPageIndex(dest[0]);
        } catch { /* (a link out, or a broken one) */ }
        out.push({ title: (o.title || "").trim() || "(untitled)", page, depth });
        if (out.length < 400) await walk(o.items, depth + 1);
      }
    };
    await walk(raw, 0);
    return out;
  }
  async textOf(i) {
    if (!this.texts.has(i)) {
      const c = await (await this.pdf.getPage(i + 1)).getTextContent();
      this.texts.set(i, { items: c.items.filter((t) => "str" in t), text: null });
      const t = this.texts.get(i);
      t.text = pageText(t.items);
    }
    return this.texts.get(i);
  }
  // every place q is found: [{page, label, rects, snippet}], found page by page (onProgress(i, n)); a newer search stops this one
  async search(q, onProgress) {
    const run = this.searchRun = {}, out = [];
    this.hits = []; this.hit = null;
    for (const i of this.live) this.paintMarks(i);
    if (!this.pdf || q.trim().length < 2) return out;
    for (let i = 0; i < this.pages.length && out.length < 500; i++) {
      const t = await this.textOf(i);
      if (this.searchRun !== run || !this.pdf) return null;
      for (const f of findIn(t.text, q)) {
        const s = t.text.s;
        out.push({ page: i, label: this.pages[i].label, rects: hitRects(t.items, t.text, f.from, f.to), snippet: [s.slice(Math.max(0, f.from - 40), f.from), s.slice(f.from, f.to), s.slice(f.to, f.to + 60)] });
      }
      if (i % 8 === 7) onProgress?.(i + 1, this.pages.length);
    }
    this.hits = out;
    for (const i of this.live) this.paintMarks(i);
    return out;
  }
  showHit(h) {
    this.hit = h;
    this.go(h.page, h.rects[0]?.[3] ?? null);
    for (const i of this.live) this.paintMarks(i);
  }
  clearHits() { this.searchRun = {}; this.hits = []; this.hit = null; for (const i of this.live) this.paintMarks(i); }

  // what is selected on the pages, as a mark to be: {page, pageLabel, pageHeight, rects, text, offset} or null
  selection() {
    const sel = getSelection();
    if (!sel || sel.isCollapsed || !sel.rangeCount || !this.root.contains(sel.anchorNode)) return null;
    const text = sel.toString().replace(/\s+/g, " ").trim();
    if (text.length < 2) return null;
    const cr = [...sel.getRangeAt(0).getClientRects()].filter((r) => r.width > 0.5 && r.height > 0.5);
    if (!cr.length) return null;
    const pageOf = (r) => this.pages.findIndex((p) => { const b = p.el.getBoundingClientRect(); const y = r.top + r.height / 2; return y >= b.top && y <= b.bottom; });
    const i = pageOf(cr[0]), p = this.pages[i];
    if (!p || !p.vp) return null;
    const b = p.el.getBoundingClientRect(), rects = [];
    for (const r of cr) {
      if (pageOf(r) !== i) continue;
      const [x1, y1] = p.vp.convertToPdfPoint(r.left - b.left, r.bottom - b.top), [x2, y2] = p.vp.convertToPdfPoint(r.right - b.left, r.top - b.top);
      rects.push([Math.min(x1, x2), Math.min(y1, y2), Math.max(x1, x2), Math.max(y1, y2)]);
    }
    const at = p.text.indexOf(text.slice(0, 24));
    return { page: i, pageLabel: p.label, pageHeight: p.h, rects: lineRects(rects), text, offset: at < 0 ? 0 : at };
  }
}
