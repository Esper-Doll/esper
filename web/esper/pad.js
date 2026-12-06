// SPDX-License-Identifier: GPL-3.0-only
// ESPER companion: the XY pad. A touch surface that moves two of the keyboard's controls at once by MIDI CC, the ones
// ESPER already answers (firmware/src/midi_control.c MIDI_CC_MAP): the sound's four HOME knobs, the track's own
// controls, the master filter, the effects. Channels 1..4 reach tracks 1..4 (ROUT as it comes); a CC sets the control
// as turning its knob does (motion recording captures it too).
export const TARGETS = [
  { cc: 21, name: "KNOB 1", hint: "the sound's first HOME knob" },
  { cc: 22, name: "KNOB 2", hint: "the sound's second HOME knob" },
  { cc: 23, name: "KNOB 3", hint: "the sound's third HOME knob" },
  { cc: 24, name: "KNOB 4", hint: "the sound's fourth HOME knob" },
  { cc: 74, name: "FILTER", hint: "master: low-pass below the middle, high-pass above", global: true },
  { cc: 71, name: "RES", hint: "the engine's resonance, where it has one" },
  { cc: 7, name: "LEVEL", hint: "the track's level" },
  { cc: 10, name: "PAN", hint: "the track's pan" },
  { cc: 5, name: "GLIDE", hint: "the track's glide" },
  { cc: 91, name: "REVERB", hint: "the track's reverb send" },
  { cc: 94, name: "DELAY", hint: "the track's delay send" },
  { cc: 93, name: "CHORUS", hint: "the track's chorus send" },
  { cc: 92, name: "DRIVE", hint: "the track's distortion send" },
  { cc: 76, name: "LFO", hint: "the LFO's rate" },
  { cc: 77, name: "VIBE", hint: "the LFO's pitch depth" },
  { cc: 85, name: "CRUSH", hint: "global bit crush", global: true },
  { cc: 86, name: "TAPE", hint: "global tape", global: true },
  { cc: 102, name: "ROOM", hint: "the reverb's size", global: true },
  { cc: 104, name: "TIME", hint: "the delay's time", global: true },
  { cc: 105, name: "FDBK", hint: "the delay's feedback", global: true },
];
export const targetOf = (cc) => TARGETS.find((t) => t.cc === cc) || TARGETS[0];

export const defaultSlots = () => [
  { x: { cc: 21, track: 1 }, y: { cc: 22, track: 1 }, hold: true, home: [64, 64] },
  { x: { cc: 74, track: 1 }, y: { cc: 91, track: 1 }, hold: false, home: [64, 0] },
  { x: { cc: 23, track: 2 }, y: { cc: 24, track: 2 }, hold: true, home: [64, 64] },
  { x: { cc: 104, track: 1 }, y: { cc: 105, track: 1 }, hold: false, home: [64, 0] },
];

export class XYPad {
  // onMove(x, y): 0..127 each, at most once a frame and only when a value changes
  constructor(canvas, onMove) {
    this.cv = canvas; this.onMove = onMove;
    this.x = 64; this.y = 64; this.trail = []; this.down = false; this.colors = null;
    this.sentX = -1; this.sentY = -1; this.raf = 0; this.home = [64, 64]; this.hold = true;
    const at = (e) => {
      const r = canvas.getBoundingClientRect();
      if (!r.width || !r.height) return;
      this.x = Math.max(0, Math.min(127, Math.round((e.clientX - r.left) / r.width * 127)));
      this.y = Math.max(0, Math.min(127, Math.round((1 - (e.clientY - r.top) / r.height) * 127)));
      this.trail.push([this.x, this.y, performance.now()]);
      this.kick();
    };
    canvas.addEventListener("pointerdown", (e) => { this.down = true; canvas.setPointerCapture(e.pointerId); at(e); });
    canvas.addEventListener("pointermove", (e) => { if (this.down) at(e); });
    const up = () => {
      if (!this.down) return;
      this.down = false;
      if (!this.hold) { [this.x, this.y] = this.home; this.kick(); }
    };
    canvas.addEventListener("pointerup", up);
    canvas.addEventListener("pointercancel", up);
    new ResizeObserver(() => this.draw()).observe(canvas);
  }
  set(x, y) { this.x = x; this.y = y; this.sentX = this.sentY = -1; this.draw(); }
  place(x, y) { this.x = this.sentX = x; this.y = this.sentY = y; this.draw(); }   // (moved, nothing sent)
  kick() {
    if (this.raf) return;
    this.raf = requestAnimationFrame(() => {
      this.raf = 0;
      if (this.x !== this.sentX || this.y !== this.sentY) { this.sentX = this.x; this.sentY = this.y; this.onMove(this.x, this.y); }
      this.draw();
      if (this.trail.length) this.kick();
    });
  }
  draw() {
    const cv = this.cv, dpr = devicePixelRatio || 1, w = cv.clientWidth, h = cv.clientHeight;
    if (!w || !this.colors) return;
    if (cv.width !== Math.round(w * dpr)) { cv.width = Math.round(w * dpr); cv.height = Math.round(h * dpr); }
    const g = cv.getContext("2d"), c = this.colors, P = Math.max(2, Math.round(3 * dpr));   // (one "pixel")
    if (this.clear) g.clearRect(0, 0, cv.width, cv.height);        // (laid over the screen: see-through)
    else { g.fillStyle = c.bg; g.fillRect(0, 0, cv.width, cv.height); }
    const W = cv.width, H = cv.height, X = (v) => v / 127 * (W - P), Y = (v) => (1 - v / 127) * (H - P);
    g.fillStyle = c.line;                                          // the dot grid, eight by eight
    for (let i = 0; i <= 8; i++) for (let j = 0; j <= 8; j++) g.fillRect(X(i * 127 / 8), Y(j * 127 / 8), P, P);
    g.fillStyle = c.dim;                                            // the cross through the point
    for (let x = 0; x < W; x += P * 3) g.fillRect(x, Y(this.y), P, P);
    for (let y = 0; y < H; y += P * 3) g.fillRect(X(this.x), y, P, P);
    const now = performance.now();                                  // the trail: fading pixels
    this.trail = this.trail.filter((t) => now - t[2] < 700);
    for (const [tx, ty, t0] of this.trail) {
      g.globalAlpha = 1 - (now - t0) / 700;
      g.fillStyle = c.t2; g.fillRect(X(tx), Y(ty), P * 2, P * 2);
    }
    g.globalAlpha = 1;
    g.fillStyle = c.t1;                                             // the point: a square with a hole, as the cursor
    const px = X(this.x) - P * 2, py = Y(this.y) - P * 2;
    g.fillRect(px, py, P * 5, P * 5);
    g.fillStyle = c.bg; g.fillRect(px + P, py + P, P * 3, P * 3);
    g.fillStyle = c.tx; g.fillRect(px + P * 2, py + P * 2, P, P);
  }
}
