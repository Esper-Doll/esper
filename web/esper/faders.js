// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the fader bank (link v3's places, web/ESPER_LINK.md). The page's knobs as faders, following
// whatever page is up on the keyboard, and faders pinned to any parameter of any track, a global or a MENU setting,
// which stay whatever the page. A fader sets its value exactly (SET), not by clicks.
import { SPACE, FEATURE, placeKey, showValue } from "./esperlink.js";

export const MAX_PINS = 8;
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };

// the places a picker offers for a source: "t0".."t3" (a track's parameters), "g" (globals), "m" (MENU settings)
export function placesOf(src, hello) {
  if (src === "g") return Array.from({ length: hello.gCount }, (_, b) => ({ s: SPACE.GLOBAL, a: 0, b }));
  if (src === "m") return Array.from({ length: 32 }, (_, b) => ({ s: SPACE.MENU, a: 0, b }));
  const t = Number(src.slice(1));
  return Array.from({ length: hello.pCount }, (_, b) => ({ s: SPACE.TRACK, a: t, b }));
}
export const placeName = (p, d) => (p.s === SPACE.TRACK ? `T${p.a + 1} ` : "") + (d ? d.label : "?");

export class FaderBank {
  // root: the panel; state(): the saved {pins: [place], follow: bool}; save(): keep it; link(): the link or null
  // watched(places): the places now on faders, to WATCH (link 3, step 3: their changes come unasked)
  constructor(root, { state, save, link, watched = null }) {
    this.root = root; this.state = state; this.save = save; this.link = link; this.watched = watched; this.handsOn = true;
    this.descs = new Map(); this.rows = new Map(); this.lists = new Map();
    this.pagePlaces = []; this.busy = false; this.due = 0;
    this.build();
  }
  build() {
    const r = this.root;
    r.replaceChildren();
    const head = el("div", "fhead");
    this.followBtn = el("button", "ghost", "follow the page");
    this.followBtn.onclick = () => { const s = this.state(); s.follow = !s.follow; this.save(); this.refresh(); };
    head.append(this.followBtn);
    this.pageBox = el("div", "fbank"); this.pinBox = el("div", "fbank");
    const add = el("div", "fadd");
    this.src = el("select"); this.src.setAttribute("aria-label", "fader source");
    this.param = el("select"); this.param.setAttribute("aria-label", "parameter");
    this.addBtn = el("button", "", "+ fader");
    this.src.onchange = () => this.fillParams();
    this.addBtn.onclick = () => this.pin();
    add.append(this.src, this.param, this.addBtn);
    this.hint = el("p", "quiet small");
    r.append(head, this.pageBox, this.pinBox, add, this.hint);
  }
  on() { const l = this.link(); return !!(l && l.has(FEATURE.PLACES)); }
  // the panel shown or not; the sources for this keyboard
  show() {
    const on = this.on();
    (this.root.closest("details") || this.root).hidden = !on;
    if (!on) return false;
    const h = this.link().hello;
    if (this.src.options.length !== h.tracks + 2) {
      this.src.replaceChildren();
      for (let t = 0; t < h.tracks; t++) this.src.append(new Option(`TRACK ${t + 1}`, `t${t}`));
      this.src.append(new Option("GLOBAL", "g"), new Option("MENU", "m"));
      this.lists.clear();
      this.fillParams();
    }
    return true;
  }
  async describe(p) {
    const k = placeKey(p);
    if (!this.descs.has(k)) this.descs.set(k, await this.link().desc(p));
    return this.descs.get(k);
  }
  // the picker's parameters for its source: every place it has, described (cached for the session)
  async fillParams() {
    const src = this.src.value, sel = this.param;
    if (!this.lists.has(src)) {
      sel.replaceChildren(new Option("reading…", "")); this.addBtn.disabled = true;
      const out = [];
      for (const p of placesOf(src, this.link().hello)) {
        try { const d = await this.describe(p); if (d.label && d.max > d.min) out.push([p, d]); }
        catch (e) { if (e.no === -1) break; }              // (no answer: the keyboard went; NO: not a place)
      }
      this.lists.set(src, out);
      if (this.src.value !== src) return;
    }
    sel.replaceChildren(...this.lists.get(src).map(([p, d]) => new Option(d.label, placeKey(p))));
    this.addBtn.disabled = !sel.options.length;
  }
  pin() {
    const s = this.state(), [sp, a, b] = this.param.value.split(".").map(Number);
    if (this.param.value === "" || s.pins.length >= MAX_PINS) return;
    if (!s.pins.some((p) => p.s === sp && p.a === a && p.b === b)) s.pins.push({ s: sp, a, b });
    this.save(); this.refresh();
  }
  unpin(p) { const s = this.state(); s.pins = s.pins.filter((q) => placeKey(q) !== placeKey(p)); this.save(); this.refresh(); }
  // a fader's row (made once per place and box)
  row(box, p, pinned) {
    const k = `${box === this.pageBox ? "page" : "pin"}:${placeKey(p)}`;
    let r = this.rows.get(k);
    if (!r) {
      const node = el("div", "fader"), name = el("span", "fn"), val = el("span", "fv"), input = el("input");
      input.type = "range"; input.step = 1;
      node.append(name, val, input);
      r = { node, name, val, input, p, drag: false, sent: 0, timer: 0 };
      if (pinned) { const x = el("button", "ghost fx", "×"); x.setAttribute("aria-label", "remove this fader"); x.onclick = () => this.unpin(p); node.append(x); }
      input.onpointerdown = () => { r.drag = true; };
      input.onpointerup = input.onpointercancel = () => { r.drag = false; };
      input.oninput = () => this.move(r, Number(input.value));
      this.rows.set(k, r);
    }
    box.append(r.node);
    return r;
  }
  // hands off (the phone's switch, or the keyboard's lock): the faders still show, and can't move
  setHands(on) {
    this.handsOn = on;
    for (const r of this.rows.values()) r.input.disabled = !on || !r.d;
  }
  // a fader moved: shown at once; SET at most every 40 ms, the last value always sent
  move(r, v) {
    if (!this.handsOn) return;
    r.val.textContent = showValue(r.d, v);
    r.want = v;
    const send = () => { r.timer = 0; r.sent = performance.now(); const l = this.link(); if (l) l.set(r.p, r.want); };
    if (performance.now() - r.sent >= 40) send();
    else if (!r.timer) r.timer = setTimeout(send, 40);
  }
  paint(r, d, v) {
    r.d = d;
    r.name.textContent = placeName(r.p, d);
    r.input.min = d.min; r.input.max = d.max;
    r.input.setAttribute("aria-label", placeName(r.p, d));
    r.input.disabled = !this.handsOn;
    if (!r.drag && !r.timer) { r.input.value = v; r.val.textContent = showValue(d, v); }
  }
  // everything read again: the page's knobs (which places they stand for now) and the pins' values
  async refresh() {
    if (!this.show()) return;
    if (this.busy) { this.due = 1; return; }
    this.busy = true;
    const s = this.state(), l = this.link(), h = l.hello;
    this.followBtn.setAttribute("aria-pressed", String(!!s.follow));
    try {
      const page = [];
      if (s.follow) for (let k = 0; k < Math.min(4, h.knobs); k++) {
        try { const g = await l.get({ s: SPACE.KNOB, a: 0, b: k }); page.push({ ...g, d: await this.describe(g.place) }); }
        catch (e) { if (e.no === -1) throw e; }
      }
      const pins = [];
      for (const p of s.pins) {
        try { const g = await l.get(p); pins.push({ ...g, d: await this.describe(p) }); }
        catch (e) { if (e.no === -1) throw e; pins.push({ place: p, value: 0, d: null }); }
      }
      this.pageBox.replaceChildren(); this.pinBox.replaceChildren();
      for (const g of page) this.paint(this.row(this.pageBox, g.place, false), g.d, g.value);
      for (const g of pins) {
        const r = this.row(this.pinBox, g.place, true);
        if (g.d) this.paint(r, g.d, g.value); else { r.name.textContent = "gone"; r.input.disabled = true; }
      }
      this.pagePlaces = page.map((g) => placeKey(g.place));
      if (this.watched) this.watched([...page.map((g) => g.place), ...pins.filter((g) => g.d).map((g) => g.place)]);
      this.hint.textContent = s.follow && !page.length ? "this page's knobs aren't values (actions, steps). pin anything below."
        : s.pins.length >= MAX_PINS ? `${MAX_PINS} faders, the most.` : "pin any parameter: it stays whatever page is up.";
      this.pinBox.hidden = !pins.length;
      this.pageBox.hidden = !page.length;
      this.addBtn.disabled = this.addBtn.disabled || s.pins.length >= MAX_PINS;
    } catch { this.hint.textContent = "the keyboard isn't answering."; }
    this.busy = false;
    if (this.due) { this.due = 0; this.refresh(); }
  }
  // a SET's reply (anyone's): the faders on that place show it
  heard(place, value) {
    for (const r of this.rows.values()) if (placeKey(r.p) === placeKey(place) && r.d && r.node.isConnected) this.paint(r, r.d, value);
  }
  forget() { this.descs.clear(); this.lists.clear(); this.rows.clear(); this.src.replaceChildren(); }
}
