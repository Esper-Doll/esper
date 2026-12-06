// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the reader. A PDF drawn by pdf.js (vendor/pdfjs, Mozilla, Apache-2.0; loaded only when a paper is
// opened), page by page as they scroll near, with its text laid over each page to select. A selection becomes a mark
// (a highlight): its page, its text, its rects in the page's own PDF units (origin bottom left), as Zotero keeps
// annotations (zotero.js annotationOf). Pages far from view are let go (a phone's memory).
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

export class Reader {
  // root: the scrolling element; on: {select(sel|null), tapMark(mark), page(i, n)}
  constructor(root, on = {}) {
    this.root = root; this.on = on; this.pdf = null; this.pages = []; this.marks = []; this.live = new Set();
    this.io = new IntersectionObserver((es) => {
      for (const e of es) {
        const i = Number(e.target.dataset.i);
        if (e.isIntersecting) this.draw(i); else this.forget(i);
      }
    }, { root, rootMargin: "800px 0px" });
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
  }
  async open(bytes, marks = [], at = 0) {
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
      this.root.append(d);
      this.pages.push({ el: d, label: labels ? labels[i] : String(i + 1), w: v1.width, h: v1.height, text: "" });
      this.io.observe(d); this.seen.observe(d);
    }
    if (at > 0) requestAnimationFrame(() => this.go(at));
    return { pages: this.pdf.numPages, info: (await this.pdf.getMetadata().catch(() => null))?.info || {} };
  }
  close() {
    this.io.disconnect(); this.seen.disconnect();
    if (this.task) this.task.destroy();                  // (the document, its worker: let go)
    this.task = null;
    this.pdf = null; this.pages = []; this.live.clear(); this.vis.clear(); this.at = -1; this.root.textContent = "";
  }
  go(i) { const p = this.pages[i]; if (p) this.root.scrollTop = p.el.offsetTop - 8; }
  async draw(i) {
    const p = this.pages[i];
    if (!p || this.live.has(i) || !this.pdf) return;
    this.live.add(i);
    const P = await pdfjs(), page = await this.pdf.getPage(i + 1), v1 = page.getViewport({ scale: 1 });
    if (!this.live.has(i)) return;
    p.w = v1.width, p.h = v1.height, p.el.style.aspectRatio = `${v1.width} / ${v1.height}`;
    const scale = p.el.clientWidth / v1.width, vp = page.getViewport({ scale }), dpr = Math.min(devicePixelRatio || 1, 2.5);
    p.vp = vp, p.scale = scale;
    const cv = document.createElement("canvas");
    cv.width = Math.floor(vp.width * dpr), cv.height = Math.floor(vp.height * dpr);
    p.el.prepend(cv);
    await page.render({ canvasContext: cv.getContext("2d"), viewport: vp, transform: dpr !== 1 ? [dpr, 0, 0, dpr, 0, 0] : null }).promise.catch(() => {});
    const tl = document.createElement("div");
    tl.className = "textLayer";
    tl.style.setProperty("--total-scale-factor", String(scale)); tl.style.setProperty("--scale-factor", String(scale));
    p.el.insertBefore(tl, p.el.querySelector(".mk"));
    const content = await page.getTextContent();
    p.text = content.items.map((t) => t.str).join(" ");
    await new P.TextLayer({ textContentSource: content, container: tl, viewport: vp }).render().catch(() => {});
    this.paintMarks(i);
  }
  forget(i) {
    const p = this.pages[i];
    if (!p || !this.live.has(i)) return;
    this.live.delete(i);
    p.el.querySelector("canvas")?.remove(); p.el.querySelector(".textLayer")?.remove();
  }
  paintMarks(i) {
    const p = this.pages[i];
    if (!p || !p.vp) return;
    const mk = p.el.querySelector(".mk");
    mk.textContent = "";
    for (const m of this.marks.filter((x) => x.page === i)) for (const r of m.rects) {
      const [a, b] = [p.vp.convertToViewportPoint(r[0], r[3]), p.vp.convertToViewportPoint(r[2], r[1])];
      const d = document.createElement("button");
      d.className = "hl" + (m.fromZotero ? " z" : "");
      d.style.cssText = `left:${Math.min(a[0], b[0])}px;top:${Math.min(a[1], b[1])}px;width:${Math.abs(b[0] - a[0])}px;height:${Math.abs(b[1] - a[1])}px;--c:${m.color || "#ffd400"}`;
      d.setAttribute("aria-label", `highlight: ${m.text.slice(0, 60)}`);
      d.onclick = (e) => { e.stopPropagation(); this.on.tapMark?.(m); };
      mk.append(d);
    }
  }
  setMarks(marks) { this.marks = marks; for (const i of this.live) this.paintMarks(i); }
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
